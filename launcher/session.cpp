// One run of the launcher (session.h)
#include "session.h"

#include "game_process.h"
#include "installation.h"
#include "link_registration.h"
#include "setup_flow.h"
#include "setup_pages.h"
#include "stopped_page.h"
#include "update_page.h"
#include "window.h"

#include <SDL3/SDL.h>

#include <verdite/mod_link.h>
#include <verdite/portable_folder.h>
#include <verdite/recomplauncher.h>
#include <verdite/release_update.h>
#include <verdite/running_lock.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>

#ifndef VERDITE1_VERSION
#define VERDITE1_VERSION ""
#endif

namespace launcher {
namespace {

enum class Closing { play, closed };

std::string version_text() {
    const std::string version = VERDITE1_VERSION;
    return version.empty() ? "Developer's build" : "Version " + version;
}

// The setup's pages, in order: a new page is a line here (setup_pages.h).
std::vector<std::unique_ptr<SetupPage>> first_start_pages(DataStatus &status, const std::string &disc) {
    std::vector<std::unique_ptr<SetupPage>> pages;
    pages.push_back(make_disc_page(status, disc.empty() ? status.disc_beside : disc));
    pages.push_back(make_english_page(status));
    return pages;
}

std::string dots_rml(const SetupFlow &flow) {
    std::string rml;
    for (std::size_t i = 0; i < flow.page_count(); ++i)
        rml += i == flow.page_number() ? R"(<span class="dot here"></span>)" : R"(<span class="dot"></span>)";
    return rml;
}

// The pages in setup.rml until each has answered: play, or closed when the player closed the window.
Closing run_setup(Window &window, std::vector<std::unique_ptr<SetupPage>> pages) {
    SetupFlow flow(std::move(pages));
    while (!flow.finished()) {
        if (!window.begin_frame())
            return Closing::closed;
        window.show_page("setup.rml");
        window.set_text("version", version_text());
        // (a page with nothing to ask answers at once: the next one is drawn in the same frame)
        PageAnswer answer = PageAnswer::next;
        while (!flow.finished() && (answer = flow.page().draw(window)) == PageAnswer::next)
            flow.answer(answer);
        window.set_rml("dots", flow.page_count() > 1 ? dots_rml(flow) : "");
        window.end_frame();
    }
    return Closing::play;
}

const char *languages_text(const DataStatus &status) {
    if (status.japanese && status.english)
        return "English and Japanese";
    return status.english ? "English" : "Japanese";
}

// home.rml: Play, English when it is missing, the player's folder.
Closing run_home(Window &window, DataStatus &status) {
    for (;;) {
        if (!window.begin_frame())
            return Closing::closed;
        window.show_page("home.rml");
        window.set_text("languages", languages_text(status));
        window.set_classes("add-english", status.english || !status.japanese ? "button hidden" : "button");
        window.set_text("version", version_text());
        if (window.take_action("play"))
            return Closing::play;
        if (window.take_action("open-folder"))
            open_folder(status.user_folder);
        if (window.take_action("add-english")) {
            std::vector<std::unique_ptr<SetupPage>> pages;
            pages.push_back(make_english_page(status));
            if (run_setup(window, std::move(pages)) == Closing::closed)
                return Closing::closed;
            continue;
        }
        window.end_frame();
    }
}

// The game played once; then, when it stopped by a crash, a hang or a kill, the stopped page.
int play_once(std::span<const std::string> args) {
    const int code = play_game(args);
    if (!launcher_tells_crashes())
        return code;
    if (std::optional<GameStopped> stopped = game_stopped(code, take_crash_report()))
        show_game_stopped(*stopped, version_text());
    return code;
}

// A file of the player's folder, which must not be "".
std::filesystem::path user_file(const std::string &user_folder, const char *name) {
    return std::filesystem::path(std::u8string(user_folder.begin(), user_folder.end())) / name;
}

// The release the player chose Update for in the game (update-request.json in their folder), once.
std::optional<std::string> take_update_request(const std::string &user_folder) {
    if (user_folder.empty())
        return std::nullopt;
    return verdite::update_request_take(user_file(user_folder, "update-request.json"));
}

// The mod an install link named, left for the game (port/ext/mod_link.cpp takes it within a second).
void leave_mod_request(const std::string &user_folder, const std::string &id) {
    if (id.empty())
        return;
    if (user_folder.empty() || !verdite::mod_request_write(user_file(user_folder, "mod-request.txt"), id))
        std::fprintf(stderr, "[launcher] the game could not be asked to install %s\n", id.c_str());
}

bool game_running(const std::string &user_folder) {
    return !user_folder.empty() && verdite::RunningLock::held(user_file(user_folder, "game.running"));
}

// The game played; when the player chose Update in it, the update, and the game again if the player plays this
// version after all.
int play(const LaunchOptions &options, const FoundInstallation &found, const std::string &user_folder,
         std::span<const std::string> args) {
    leave_mod_request(user_folder, options.mod_id);
    for (;;) {
        const int code = play_once(args);
        const std::optional<std::string> tag = take_update_request(user_folder);
        if (!tag)
            return code;
        if (!found.installation) {
            std::fprintf(stderr, "[launcher] cannot update to %s: %s\n", tag->c_str(), found.why_not.c_str());
            return code;
        }
        if (run_update(*found.installation, *tag, options.launcher_args, version_text()) != UpdateEnd::play)
            return 0;
    }
}

// A portable copy, which writes only in its own folders (the game works out the same: port/platform/user_folder.cpp).
bool runs_portable() {
    const auto path_of = [](const char *text) {
        return text ? std::filesystem::path(reinterpret_cast<const char8_t *>(text)) : std::filesystem::path();
    };
    return !verdite::portable_folder(path_of(SDL_GetBasePath()), path_of(std::getenv("APPIMAGE"))).folder.empty();
}

// This copy made the one install links open (not a portable one), then its way of updating itself, its last update's leftovers removed; the game told it may offer Update
// (port/ext/update_notice.cpp), through the C environment the game's is made from (game_process.cpp). Before any
// thread starts.
FoundInstallation prepare_installation() {
    if (verdite::recomplauncher_read([](const char *name) { return SDL_getenv(name); }).started)
        return {nullptr, "RecompLauncher installs the updates"};
    if (!runs_portable())
        register_install_links();
    FoundInstallation found = this_installation();
    if (!found.installation)
        return found;
    found.installation->remove_leftovers();
    if (SDL_setenv_unsafe("KF_LAUNCHER_UPDATES", "1", 1) != 0)
        std::fprintf(stderr, "[launcher] the game will offer the download page only: %s\n", SDL_GetError());
    return found;
}

} // namespace

int run_session(const LaunchOptions &options) {
    const FoundInstallation updates = prepare_installation();
    std::optional<DataStatus> status = read_data_status();
    if (!status) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Verdite1",
                                 "The launcher could not start the game. Is verdite1 beside it?", nullptr);
        return 1;
    }
    // (a link clicked while the game runs: that game installs the mod)
    if (!options.mod_id.empty() && game_running(status->user_folder)) {
        leave_mod_request(status->user_folder, options.mod_id);
        return 0;
    }
    std::vector<std::string> game_args = options.game_args;
    // (a file dropped on the launcher once there are game files: the game takes it as it always has, another
    // language's disc or the English patch)
    if (status->any() && !options.disc.empty())
        game_args.insert(game_args.begin(), options.disc);
    if (status->any() && !options.show_launcher)
        return play(options, updates, status->user_folder, game_args);
    Closing closing = Closing::play;
    {
        std::unique_ptr<Window> window = Window::open("Verdite1");
        if (!window) {
            // (no window: the game asks for the disc itself, with the system's pop-ups)
            std::fprintf(stderr, "[launcher] no window of its own: the game starts as it is\n");
            if (!status->any() && !options.disc.empty())
                game_args.insert(game_args.begin(), options.disc);
            return play(options, updates, status->user_folder, game_args);
        }
        closing = status->any() ? run_home(*window, *status) : run_setup(*window, first_start_pages(*status, options.disc));
    }
    if (closing == Closing::closed)
        return 0;
    return play(options, updates, status->user_folder, game_args);
}

} // namespace launcher
