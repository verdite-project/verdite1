// Telling the player about a new release (verdite/update_check.h): asked once a launch on a thread
// of its own, and shown once, at the title, never in play. A desktop draws a window here and a badge
// in the overlay's menu bar. Where this copy can put a release in place (update_install.h: the desktop
// launcher, Android's installer), the first button is Update, and the notice follows the install;
// otherwise it opens the release's page.
#include "internal.hpp"
#include "update_install.h"

#include <kf/platform/patch_archive.h>
#include <kf/platform/title.h>
#include <kf/platform/user_folder.h>

#include <verdite/update_check.h>

#include "menu_input.h"
#include "shell.h"

#include <verdite/ui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

namespace kf::ext {
namespace {
constexpr const char *latest_release_url = "https://api.github.com/repos/Voicedrew11/verdite1/releases/latest";
constexpr const char *state_file_name = "update.json";

// The check's thread leaves what it found here. Shared, since the thread may outlive the game's exit.
struct Found {
    std::mutex lock;
    std::optional<verdite::UpdateRelease> release;
};

std::shared_ptr<Found> found;
std::optional<verdite::UpdateRelease> release;   // what the player is told about
bool badge_hidden = false;                       // until the next launch
bool notice_shown = false;                       // once a launch
bool notice_open = false;
bool installing = false;   // Update was chosen: the notice shows the install
int notice_button = 0;     // the button with the focus, in the state's buttons
MenuInputs notice_inputs;
constexpr const char *notice_path = "notice.rml";

std::filesystem::path state_file() { return user_folder() / state_file_name; }

std::int64_t now_s() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// On the update check's own thread.
void run_check(const std::shared_ptr<Found> &into, std::filesystem::path file, verdite::UpdatePace pace,
               std::string url) {
    auto fetch = [&url]() -> std::optional<std::string> {
        std::string error;
        const auto bytes = patch_archive_download(url.c_str(), &error);
        if (!bytes) {
            std::printf("[update] cannot reach the releases\n");
            return std::nullopt;
        }
        return std::string(bytes->begin(), bytes->end());
    };
    auto result = verdite::update_check_run({KF_VERSION, std::move(file), now_s(), pace, fetch});
    if (result)
        std::printf("[update] %s is available (running %s)\n", result->tag.c_str(), KF_VERSION);
    std::lock_guard guard(into->lock);
    into->release = std::move(result);
}

void skip_release() {
    if (release)
        verdite::update_check_skip(state_file(), release->tag);
    badge_hidden = true;
}

void open_page() {
    if (release && !SDL_OpenURL(release->page_url.c_str()))
        std::printf("[update] cannot open %s: %s\n", release->page_url.c_str(), SDL_GetError());
}

// The tag as a player reads a version.
std::string shown_version() {
    if (!release)
        return {};
    const std::string &tag = release->tag;
    return tag.starts_with('v') || tag.starts_with('V') ? tag.substr(1) : tag;
}

std::string available_line() { return std::string(product_name) + " " + shown_version() + " is available."; }

// The notice's buttons (notice.rml), and the ones each state shows, in order.
constexpr std::array<const char *, 4> button_names = {"download", "page", "skip", "later"};
struct NoticeState {
    std::array<const char *, 3> buttons; // nullptr after the last
    const char *download_label;          // what "download" says, when shown
};
constexpr NoticeState offer_page = {{"download", "skip", "later"}, "Download page"};
constexpr NoticeState offer_update = {{"download", "skip", "later"}, "Update"};
constexpr NoticeState working = {{"later", nullptr, nullptr}, ""};
constexpr NoticeState failed = {{"download", "page", "later"}, "Try again"};

const NoticeState &notice_state() {
    if (!installing)
        return update_install_offered() ? offer_update : offer_page;
    return update_install_view().state == UpdateInstallView::State::failed ? failed : working;
}

int button_count(const NoticeState &state) {
    return static_cast<int>(std::count_if(state.buttons.begin(), state.buttons.end(), [](const char *b) { return b; }));
}

verdite::ui::Document *notice_document() {
    verdite::ui::Screen *screen = interface_screen();
    return screen ? screen->load(notice_path) : nullptr;
}

void show_notice() {
    verdite::ui::Document *page = notice_document();
    if (!page)
        return;
    notice_open = true;
    notice_button = 0;
    notice_inputs.reset();
    page->set_text("available", available_line());
    page->set_text("running", std::string("You have ") + KF_VERSION + ".");
    page->show();
    page->raise();
}

void close_notice() {
    notice_open = false;
    if (verdite::ui::Document *page = notice_document())
        page->hide();
}

void start_install() {
    if (!release)
        return;
    installing = true;
    notice_button = 0;
    update_install_start(release->tag);
}

void press_button(std::string_view name) {
    const bool offered = update_install_offered();
    if (name == "download" && offered) {
        start_install();
        return;   // the notice stays, showing the install
    }
    if (name == "download" || name == "page")
        open_page();
    else if (name == "skip")
        skip_release();
    else if (name != "later")
        return;
    close_notice();
}

void notice_input(verdite::MenuInput input) {
    using verdite::MenuInput;
    const NoticeState &state = notice_state();
    const int last = button_count(state) - 1;
    notice_button = std::min(notice_button, last);
    switch (input) {
    case MenuInput::Left: case MenuInput::Up: notice_button = std::max(notice_button - 1, 0); break;
    case MenuInput::Right: case MenuInput::Down: notice_button = std::min(notice_button + 1, last); break;
    case MenuInput::Confirm: press_button(state.buttons[static_cast<std::size_t>(notice_button)]); break;
    case MenuInput::Back: press_button("later"); break;
    default: break;
    }
}

// While installing: what it is doing, or why it failed.
void show_install(verdite::ui::Document &page) {
    if (!installing)
        return;
    const UpdateInstallView view = update_install_view();
    switch (view.state) {
    case UpdateInstallView::State::working:
        page.set_text("running", view.stage + "...");
        break;
    case UpdateInstallView::State::failed:
        page.set_text("running", view.why);
        break;
    case UpdateInstallView::State::idle:
        break;   // (handed over: update_notice_poll closes the notice)
    }
}
} // namespace

void update_notice_start() {
    if (recomplauncher().started)
        return;   // it installs the releases itself
    const char *env = std::getenv("KF_UPDATE_CHECK");
    if (env && std::strcmp(env, "0") == 0)
        return;
    const bool forced = env && std::strcmp(env, "force") == 0;
    if (!forced && !(KF_RELEASE && settings().update_check))
        return;
    if (user_folder().empty())
        return;
    const char *url = std::getenv("KF_TEST_UPDATE_URL");
    found = std::make_shared<Found>();
    std::thread(run_check, found, state_file(), forced ? verdite::UpdatePace::Now : verdite::UpdatePace::Hourly,
                std::string(url ? url : latest_release_url))
        .detach();
}

void update_notice_poll() {
    if (installing && update_install_view().state == UpdateInstallView::State::idle) {
        installing = false;   // handed to what installs it
        close_notice();
    }
    if (found && !release) {
        std::lock_guard guard(found->lock);
        release = std::move(found->release);
    }
    if (!release || notice_shown || !title_is_open() || overlay_open() || mods_pause_requested())
        return;
    notice_shown = true;
    std::printf("[update] telling the player about %s\n", release->tag.c_str());
    show_notice();
}

bool update_notice_open() { return notice_open; }

bool update_notice_event(const SDL_Event &event) {
    if (!notice_open)
        return false;
    const bool pad = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP ||
                     event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    if (!pad && event.type != SDL_EVENT_KEY_DOWN && event.type != SDL_EVENT_KEY_UP)
        return false;
    if (const std::optional<verdite::MenuInput> input = notice_inputs.take(event))
        notice_input(*input);
    return true;
}

void update_notice_action(const verdite::ui::Action &action) {
    if (action.kind != verdite::ui::ActionKind::Press)
        return;
    if (action.document == notice_path && notice_open) {
        press_button(action.value);
        return;
    }
    if (action.name == "update" && release)   // the F1 menu's badge
        show_notice();
}

void update_notice_frame() {
    if (!notice_open)
        return;
    if (const std::optional<verdite::MenuInput> input = notice_inputs.repeat())
        notice_input(*input);
    verdite::ui::Document *page = notice_document();
    if (!page || !notice_open)
        return;
    show_install(*page);
    const NoticeState &state = notice_state();
    page->set_text("download", state.download_label);
    page->set_text("later", installing ? "Hide" : "Later");
    for (const char *name : button_names) {
        const auto shown = std::find_if(state.buttons.begin(), state.buttons.end(),
                                        [name](const char *b) { return b && std::strcmp(b, name) == 0; });
        const bool focused = shown != state.buttons.end() && shown - state.buttons.begin() == notice_button;
        page->set_classes(name, shown == state.buttons.end() ? "hidden" : focused ? "focused" : "");
    }
}

std::string update_notice_badge_rml() {
    if (!release || badge_hidden)
        return {};
    return "<badge data-action=\"update\">Update available</badge>";
}

std::string update_notice_setting_note() { return release && !badge_hidden ? available_line() : std::string(); }
} // namespace kf::ext

