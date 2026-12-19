#include "mod_link.h"

#include "call_checks.h"
#include "internal.hpp"
#include "menu_input.h"
#include "mod_fetch.h"
#include "shell.h"

#include <kf/platform/user_folder.h>

#include <verdite/mod_link.h>
#include <verdite/running_lock.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kf::ext {
namespace {
constexpr const char *page_path = "mod_link.rml";
constexpr const char *request_name = "mod-request.txt";   // the launcher's (launcher/session.cpp)
constexpr const char *running_name = "game.running";
constexpr Uint64 look_every_ms = 1000;
constexpr std::size_t shown_text_most = 80;   // a mod names itself

enum class Page { closed, getting, offer, installed, failed };

struct ModLink {
    Page page = Page::closed;
    std::string id;                    // the mod's on the site
    std::unique_ptr<ModFetch> fetch;   // kept until the page closes: the offer is its package
    std::string outcome;               // installed and failed: what the page says
    int button = 0;                    // the one with the focus, among the page's
    MenuInputs inputs;
    Uint64 next_look_ms = 0;
    std::optional<verdite::RunningLock> running;
};
ModLink link;

// The page's buttons, and what each state shows, in order: nullptr is not shown.
constexpr std::array<const char *, 3> button_names = {"go", "site", "close"};
using ButtonLabels = std::array<const char *, button_names.size()>;

ButtonLabels labels() {
    switch (link.page) {
    case Page::getting: return {nullptr, nullptr, "Cancel"};
    case Page::offer: return {"Install", nullptr, "Cancel"};
    case Page::failed: return {"Try again", "Mod page", "Close"};
    case Page::installed: case Page::closed: break;
    }
    return {nullptr, nullptr, "Close"};
}

// KF_TEST_MOD_LINK=1: presses Install by itself, for a test with no window.
bool test_confirms() {
    static const char *const env = std::getenv("KF_TEST_MOD_LINK");
    return env && std::strcmp(env, "1") == 0;
}

// Whether this run can ask the player; a headless one takes no links.
bool can_ask() { return (interface_screen() || test_confirms()) && !user_folder().empty(); }

// Cut between characters, not inside one.
std::string shortened(std::string text) {
    if (text.size() <= shown_text_most)
        return text;
    std::size_t end = shown_text_most;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U)
        --end;
    return text.substr(0, end) + "...";
}

std::string megabytes(std::uint64_t bytes) {
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), "%.1f", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text.data();
}

std::string shown_name(const verdite::ModInstallPlan &plan) {
    return shortened(plan.name) + (plan.version.empty() ? "" : " " + shortened(plan.version));
}

std::optional<verdite::ModInfo> installed_mod(std::string_view id) {
    for (verdite::ModInfo &mod : mods_list())
        if (mod.id == id)
            return std::move(mod);
    return std::nullopt;
}

verdite::ui::Document *page_document() {
    verdite::ui::Screen *screen = interface_screen();
    return screen ? screen->load(page_path) : nullptr;
}

void show(Page page) {
    link.page = page;
    link.button = 0;
    link.inputs.reset();
}

void close_page() {
    show(Page::closed);
    link.fetch.reset();
    if (verdite::ui::Document *page = page_document())
        page->hide();
}

void get_mod() {
    link.fetch = std::make_unique<ModFetch>(link.id);
    show(Page::getting);
    if (verdite::ui::Document *page = page_document()) {
        page->show();
        page->raise();
    }
}

void fail(std::string why) {
    link.outcome = std::move(why);
    show(Page::failed);
}

// How the mod does now that it is in place and switched on.
std::string installed_outcome(const verdite::ModInstallPlan &plan) {
    const std::optional<verdite::ModInfo> mod = installed_mod(plan.folder);
    if (!mod)
        return shown_name(plan) + " is in the mods folder. Turn it on under MODS on the title screen.";
    if (mod->state == verdite::ModState::Failed)
        return shown_name(plan) + " is installed, but stopped with an error. Mods in the F1 menu says what.";
    if (mod->held)
        return shown_name(plan) + " is installed. It is off while Classic mode is on.";
    return shown_name(plan) + " is installed and on.";
}

void install() {
    const ModPackage &package = link.fetch->package();
    const ModInstalled done = mod_package_install(package);
    if (!done.why.empty()) {
        fail(done.why);
        return;
    }
    mods_enable_installed(package.plan.folder);
    link.outcome = installed_outcome(package.plan);
    std::printf("[mods] from the site: %s\n", link.outcome.c_str());
    show(Page::installed);
}

void open_site() {
    const std::string url = mod_site_url() + link.id + "/";
    if (!SDL_OpenURL(url.c_str()))
        std::printf("[mods] cannot open %s: %s\n", url.c_str(), SDL_GetError());
}

void press_button(std::string_view name) {
    if (name == "close")
        close_page();
    else if (name == "site")
        open_site();
    else if (name == "go" && link.page == Page::offer)
        install();
    else if (name == "go" && link.page == Page::failed)
        get_mod();
}

// The names of the buttons shown, in order.
std::vector<const char *> shown_buttons() {
    const ButtonLabels shown = labels();
    std::vector<const char *> names;
    for (std::size_t i = 0; i < shown.size(); ++i)
        if (shown[i])
            names.push_back(button_names[i]);
    return names;
}

void page_input(verdite::MenuInput input) {
    using verdite::MenuInput;
    const std::vector<const char *> names = shown_buttons();
    const int last = static_cast<int>(names.size()) - 1;
    switch (input) {
    case MenuInput::Left: case MenuInput::Up: link.button = std::max(link.button - 1, 0); break;
    case MenuInput::Right: case MenuInput::Down: link.button = std::min(link.button + 1, last); break;
    case MenuInput::Confirm: press_button(names[static_cast<std::size_t>(link.button)]); break;
    case MenuInput::Back: press_button("close"); break;
    default: break;
    }
}

struct PageText {
    std::string title, line, dim_line;
};

PageText getting_text() {
    const ModFetchView view = link.fetch->view();
    PageText text{"Getting a mod", view.stage + "...", "From verdite.org"};
    if (view.total_bytes > 0)
        text.dim_line = megabytes(view.done_bytes) + " of " + megabytes(view.total_bytes) + " MB";
    return text;
}

PageText offer_text() {
    const verdite::ModInstallPlan &plan = link.fetch->package().plan;
    std::string line = plan.author.empty() ? "From verdite.org." : "By " + shortened(plan.author) + ", from verdite.org.";
    const std::optional<verdite::ModInfo> earlier = installed_mod(plan.folder);
    if (!earlier)
        return {"Install " + shown_name(plan) + "?", std::move(line), "It is turned on at once."};
    const std::string version = earlier->version.empty() ? "" : " " + shortened(earlier->version);
    return {"Install " + shown_name(plan) + "?", std::move(line),
            "Replaces " + shortened(earlier->name) + version + ", which moves to mods_removed."};
}

PageText page_text() {
    switch (link.page) {
    case Page::getting: return getting_text();
    case Page::offer: return offer_text();
    case Page::installed: return {"Mod installed", link.outcome, ""};
    case Page::failed: return {"Mod not installed", link.outcome, ""};
    case Page::closed: break;
    }
    return {};
}

// The request the launcher left, once a second.
void take_request() {
    const Uint64 now_ms = SDL_GetTicks();
    if (now_ms < link.next_look_ms)
        return;
    link.next_look_ms = now_ms + look_every_ms;
    if (!link.running)   // (after a restart the game before may hold it for a moment)
        link.running = verdite::RunningLock::take(user_folder() / running_name);
    if (setup_open() || update_notice_open())
        return;
    const std::optional<std::string> id = verdite::mod_request_take(user_folder() / request_name);
    if (!id)
        return;
    std::printf("[mods] asked to install %s from %s\n", id->c_str(), mod_site_url().c_str());
    if (SDL_Window *shown = window())
        SDL_RaiseWindow(shown);
    if (mods_off_in_room()) {
        show_message("Leave the room to install a mod.");
        return;
    }
    link.id = *id;
    get_mod();
}

void follow_fetch() {
    const ModFetchView view = link.fetch->view();
    if (view.state == ModFetchView::State::failed)
        fail(view.why);
    else if (view.state == ModFetchView::State::ready)
        show(Page::offer);
}
} // namespace

void mod_link_start() {
    if (can_ask())
        link.running = verdite::RunningLock::take(user_folder() / running_name);
}

void mod_link_poll() {
    if (!can_ask() || kf_call_running())
        return;
    if (link.page == Page::closed)
        take_request();
    else if (link.page == Page::getting)
        follow_fetch();
    else if (link.page == Page::offer && test_confirms())
        install();
    else if (test_confirms())
        close_page();
}

void mod_link_stop() {
    link.fetch.reset();
    link.page = Page::closed;
}

bool mod_link_open() { return link.page != Page::closed; }

bool mod_link_event(const SDL_Event &event) {
    if (!mod_link_open())
        return false;
    const bool pad = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP ||
                     event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    if (!pad && event.type != SDL_EVENT_KEY_DOWN && event.type != SDL_EVENT_KEY_UP)
        return false;
    if (const std::optional<verdite::MenuInput> input = link.inputs.take(event))
        page_input(*input);
    return true;
}

void mod_link_action(const verdite::ui::Action &action) {
    if (action.kind == verdite::ui::ActionKind::Press && action.document == page_path && mod_link_open())
        press_button(action.value);
}

void mod_link_frame() {
    if (!mod_link_open())
        return;
    if (const std::optional<verdite::MenuInput> input = link.inputs.repeat())
        page_input(*input);
    verdite::ui::Document *page = page_document();
    if (!page || !mod_link_open())
        return;
    const PageText text = page_text();
    page->set_text("title", text.title);
    page->set_text("line", text.line);
    page->set_text("dim-line", text.dim_line);
    const ButtonLabels shown = labels();
    const std::vector<const char *> names = shown_buttons();
    const std::string_view focused = names[static_cast<std::size_t>(link.button)];
    for (std::size_t i = 0; i < shown.size(); ++i) {
        page->set_text(button_names[i], shown[i] ? shown[i] : "");
        page->set_classes(button_names[i], !shown[i] ? "hidden" : focused == button_names[i] ? "focused" : "");
    }
}

} // namespace kf::ext
