// Problem reports (internal.hpp, docs/PROBLEM_REPORTS.md): what needs the game is taken on its
// thread, the zip is made on a thread of its own, and it is handed to the player with the form
// opened (report_hand_over.h) back on the game's thread once it is written.
#include "internal.hpp"
#include "report_facts.h"
#include "report_hand_over.h"

#include <kf/game/player.h>
#include <kf/game/save.h>
#include <kf/lib/map.h>
#include <kf/platform/assets.h>
#include <kf/platform/coop.h>
#include <kf/platform/host.h>
#include <kf/platform/input.h>
#include <kf/platform/save_state.h>
#include <kf/platform/saves.h>
#include <kf/platform/user_folder.h>

#include <verdite/crash.h>
#include <verdite/pc_facts.h>
#include <verdite/problem_report.h>


#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;

namespace kf::ext {
namespace {

constexpr std::string_view issue_repository = "verdite-project/verdite1";
constexpr std::size_t link_bytes_most = 8000;           // GitHub refuses a much longer link
constexpr std::size_t log_head_lines = 300;             // a log's start: the build, the GPU, the options
constexpr std::size_t log_tail_bytes = std::size_t{3} << 20U;   // and its end: what happened last
constexpr std::size_t crash_log_tail_bytes = std::size_t{1} << 20U;
constexpr auto crash_report_age = std::chrono::hours(24);
constexpr std::uint8_t opaque = 255;

constexpr const char *readme =
    "A Verdite1 problem report, made by the game's menu (Report) or by the launcher once the game had\n"
    "stopped (then without the screenshot, the game's state and the quick save: crash/ has its state).\n\n"
    "system.txt       the build, the system, the CPU, memory, the GPU, displays, window, sound, controllers\n"
    "game.txt         where in the game, how long it ran, its language, renderer, online play and mods\n"
    "game_state.txt   the game's state as a crash report would give it: the last events, the player,\n"
    "                 the actor and effect last updated, the settings that change play\n"
    "settings.json    the settings file\n"
    "environment.txt  the command line and the variables that change the game, SDL or the GPU's driver\n"
    "logs/kf.log      this run's log (its start and its end)\n"
    "crash/           the newest crash or hang report of the last day, and the log of the run it ended\n"
    "screenshot.png   the game's last picture, without the menu\n"
    "saves/           the save slots, the quick saves and their history, coop worlds\n"
    "saves/at-report/ a quick save taken where the player stood when the report was made (in play\n"
    "                 only): put both files in a save folder to load it with F4\n\n"
    "The home folder, the user's and the computer's names and e-mail addresses are taken out of the texts.\n";

// A quick save as F2 would write it where the player stands: its card and its exact state.
struct QuickSaveHere {
    std::vector<std::uint8_t> card;
    std::vector<std::uint8_t> state;
};

// What the game's thread took, for the report's thread.
struct Taken {
    std::string stamp;
    fs::path reports;
    std::string system, run, where, environment, state;
    std::optional<std::string> settings;
    fs::path log;
    std::optional<fs::path> crash;   // the newest crash report's folder, if from the last day
    std::vector<SaveFileForReport> saves;
    std::optional<Image> picture;
    std::optional<QuickSaveHere> here;
    std::vector<verdite::Redaction> words;
    std::string missing;   // what could not be taken, a line each, for game.txt
};

// What the report's thread made, for the game's thread to open.
struct Made {
    std::optional<fs::path> zip;
    std::string url;
};

// Between the game's thread and the report's.
struct Shared {
    std::mutex lock;
    std::optional<Made> made;   // set by the report's thread once, taken by the game's
};

struct Reports {
    std::shared_ptr<Shared> shared;   // while one is being made
    std::string status;
};
Reports reports;

std::optional<std::string> file_text(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool newer(const fs::path &a, const fs::path &b) {
    std::error_code error;
    return fs::last_write_time(a, error) > fs::last_write_time(b, error);
}

// The newest crash or hang report's folder, when written in the last day.
std::optional<fs::path> recent_crash_report() {
    std::optional<fs::path> newest;
    std::error_code error;
    for (const auto &entry : fs::directory_iterator(user_dir() / "crashes", error))
        if (entry.is_directory(error) && (!newest || newer(entry.path(), *newest)))
            newest = entry.path();
    if (!newest)
        return std::nullopt;
    const auto written = fs::last_write_time(*newest / "report.txt", error);
    if (error || fs::file_time_type::clock::now() - written > crash_report_age)
        return std::nullopt;
    return newest;
}

// The game's picture as last drawn, without the menu over it, made opaque for the PNG.
std::optional<Image> game_picture() {
    Image picture{};
    if (!host_capture_frame(picture) || picture.rgba.empty())
        return std::nullopt;
    for (std::size_t alpha = 3; alpha < picture.rgba.size(); alpha += 4)
        picture.rgba[alpha] = opaque;
    return picture;
}

// The quick save F2 would make now, kept in memory so the player's own stays as it is; only where
// F2 would take one, and not in a coop world, whose saves are the party's.
std::optional<QuickSaveHere> quick_save_here() {
    if (host_input_context() != InputContext::Gameplay || player_state.update_state != KF_PLAYER_UPDATE_NORMAL ||
        coop_world_in_play())
        return std::nullopt;
    map_world_state_persist();
    std::array<u8, save_card_bytes> card{};
    if (!save_system_quick_card(card))
        return std::nullopt;
    const std::vector<std::byte> state = save_state_take(card);
    const auto *first = reinterpret_cast<const std::uint8_t *>(state.data());
    return QuickSaveHere{{card.begin(), card.end()}, {first, first + state.size()}};
}

Taken take() {
    Taken taken;
    taken.stamp = verdite::report_timestamp();
    taken.reports = user_dir() / "reports";
    taken.system = report_system_facts();
    taken.run = report_run_facts();
    taken.where = report_where();
    taken.environment = verdite::environment_facts("KF_");
    taken.state = verdite::crash_state_text();
    taken.settings = file_text(user_dir() / "settings.json");
    taken.log = user_dir() / "kf.log";
    taken.crash = recent_crash_report();
    taken.saves = save_files_for_report();
    taken.picture = game_picture();
    if (!taken.picture)
        taken.missing += "A screenshot: the renderer gave no picture\n";
    taken.here = quick_save_here();
    taken.words = verdite::private_words();
    return taken;
}

// ---- the report's thread ------------------------------------------------------------------------

std::string game_text(const Taken &taken, std::string_view missing) {
    std::string out = "Where: " + taken.where + "\n" + taken.run;
    if (!missing.empty())
        out += "\nNot in this report:\n" + std::string(missing);
    return out;
}

void add_crash_report(verdite::ReportBundle &bundle, const fs::path &folder) {
    if (const std::optional<std::string> report = file_text(folder / "report.txt"))
        bundle.add_text("crash/report.txt", *report);
    static_cast<void>(bundle.add_log("crash/kf.log", folder / "kf.log", log_head_lines, crash_log_tail_bytes));
}

verdite::ReportBundle gather(const Taken &taken) {
    std::string missing = taken.missing;
    verdite::ReportBundle bundle(taken.words);
    bundle.add_text("README.txt", readme);
    bundle.add_text("system.txt", taken.system);
    if (!taken.state.empty())
        bundle.add_text("game_state.txt", taken.state);
    bundle.add_text("environment.txt", taken.environment);
    if (taken.settings)
        bundle.add_text("settings.json", *taken.settings);
    if (!bundle.add_log("logs/kf.log", taken.log, log_head_lines, log_tail_bytes))
        missing += "The log: kf.log could not be read\n";
    if (taken.crash)
        add_crash_report(bundle, *taken.crash);
    if (taken.picture)
        bundle.add_picture("screenshot.png", taken.picture->rgba, taken.picture->width, taken.picture->height);
    if (taken.here && !(bundle.add_save("saves/at-report/BISLPS-00017KF.quick", taken.here->card) &&
                        bundle.add_save("saves/at-report/quick.kf1state", taken.here->state)))
        missing += "The quick save where you stood: too big for the report\n";
    for (const SaveFileForReport &save : taken.saves)
        if (!bundle.add_save("saves/" + save.name, save.path))
            missing += "A save: " + save.name + " (unreadable, or past the saves' 32 MB)\n";
    bundle.add_text("game.txt", game_text(taken, missing));
    return bundle;
}

// On the report's thread: the zip and the link.
Made make_report(const Taken &taken) {
    const auto started = std::chrono::steady_clock::now();
    const verdite::ReportBundle bundle = gather(taken);
    Made made;
    made.zip = bundle.write(taken.reports, "verdite1-report-" + taken.stamp);
    if (!made.zip)
        return made;
    const std::u8string zip_name = made.zip->filename().u8string();
    const std::string details = "Report file: " + std::string(zip_name.begin(), zip_name.end()) + "\n\n" +
                                taken.system + "\n" + taken.run;
    const std::string where = bundle.redacted(taken.where);
    const std::string shown_details = bundle.redacted(details);
    made.url = verdite::issue_url({issue_repository, "", "", where, shown_details}, link_bytes_most);
    std::printf("[report] made in %.1f s\n",
                std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
    return made;
}

// ---- back on the game's thread ------------------------------------------------------------------

std::string utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

void set_status(std::string text) {
    std::printf("[report] %s\n", text.c_str());
    reports.status = std::move(text);
}

// KF_REPORT_NO_OPEN=1: nothing opened; the link goes to <zip>.url.txt. True when it did that.
bool keep_link_instead(const fs::path &zip, const std::string &url) {
    const char *no_open = std::getenv("KF_REPORT_NO_OPEN");
    if (no_open == nullptr || std::strcmp(no_open, "1") != 0)
        return false;
    fs::path file = zip;
    file += ".url.txt";
    std::ofstream(file) << url << "\n";
    return true;
}

void finish(const Made &made) {
    if (!made.zip) {
        set_status("The report could not be saved in " + utf8(user_dir() / "reports") + ".");
        return;
    }
    if (keep_link_instead(*made.zip, made.url)) {
        set_status("Report saved: " + utf8(made.zip->filename()) + ". Its link is beside it.");
        return;
    }
    set_status(report_hand_over(*made.zip, made.url));
}

// KF_TEST_REPORT=<gameplay polls>: one report at that poll.
void test_report() {
    static const char *at = std::getenv("KF_TEST_REPORT");
    static long polls = 0;
    if (at == nullptr || host_input_context() != InputContext::Gameplay)
        return;
    if (++polls == std::atol(at))
        problem_report_start();
}

} // namespace

void problem_report_start() {
    if (reports.shared) {
        set_status("A report is already being made.");
        return;
    }
    set_status("Making a report: a few seconds...");
    auto shared = std::make_shared<Shared>();
    reports.shared = shared;
    try {
        std::thread([shared, taken = take()] {
            Made made = make_report(taken);
            const std::scoped_lock hold(shared->lock);
            shared->made = std::move(made);
        }).detach();
    } catch (const std::system_error &error) {
        reports.shared.reset();
        set_status(std::string("The report could not start: ") + error.what());
    }
}

std::optional<ReportAfterRun> problem_report_after_run(const std::string &crash_folder) {
    Taken taken;
    taken.stamp = verdite::report_timestamp();
    taken.reports = user_dir() / "reports";
    taken.system = report_system_facts_after_run();
    taken.crash = crash_folder.empty() ? recent_crash_report()
                                       : std::optional(fs::path(std::u8string(crash_folder.begin(), crash_folder.end())));
    const bool hang = taken.crash && verdite::crash_report_kind(utf8(*taken.crash)) == verdite::CrashReportKind::Hang;
    const char *ended = !taken.crash ? "ended without a crash report" : hang ? "stopped responding" : "crashed";
    taken.where = std::string("Not known: the game had ") + ended + " (the report was made by the launcher)";
    taken.run = std::string("Made by the launcher after the game ") + ended + "\n";
    taken.environment = verdite::environment_facts("KF_");
    taken.settings = file_text(user_dir() / "settings.json");
    taken.log = user_dir() / "kf.log";
    taken.saves = save_files_for_report();
    taken.words = verdite::private_words();
    taken.missing = "The screenshot, the game's state and a quick save: the game had ended\n";
    const Made made = make_report(taken);
    if (!made.zip)
        return std::nullopt;
    return ReportAfterRun{utf8(*made.zip), made.url};
}

std::string problem_report_hand_over(const ReportAfterRun &made) {
    return report_hand_over(fs::path(std::u8string(made.zip.begin(), made.zip.end())), made.url);
}

std::string problem_report_status() {
    return reports.status;
}

void problem_report_poll() {
    test_report();
    if (!reports.shared)
        return;
    std::optional<Made> made;
    {
        const std::scoped_lock hold(reports.shared->lock);
        made = std::move(reports.shared->made);
    }
    if (!made)
        return;
    reports.shared.reset();
    finish(*made);
}

} // namespace kf::ext
