// One run of the launcher (session.h)
#include "session.h"

#include "game_process.h"
#include "setup_flow.h"
#include "setup_pages.h"
#include "window.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <memory>
#include <optional>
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

// The player's folder in the system's file browser.
void open_folder(const std::string &folder) {
    std::string url = "file://";
#ifdef _WIN32
    url += '/';
#endif
    for (char c : folder) {
        if (c == '\\')
            url += '/';
        else if (c == ' ')
            url += "%20";
        else if (c == '%')
            url += "%25";
        else if (c == '#')
            url += "%23";
        else
            url += c;
    }
    if (!SDL_OpenURL(url.c_str()))
        std::fprintf(stderr, "[launcher] cannot open %s: %s\n", url.c_str(), SDL_GetError());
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

} // namespace

int run_session(const LaunchOptions &options) {
    std::optional<DataStatus> status = read_data_status();
    if (!status) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Verdite1",
                                 "The launcher could not start the game. Is verdite1 beside it?", nullptr);
        return 1;
    }
    std::vector<std::string> game_args = options.game_args;
    // (a file dropped on the launcher once there are game files: the game takes it as it always has, another
    // language's disc or the English patch)
    if (status->any() && !options.disc.empty())
        game_args.insert(game_args.begin(), options.disc);
    if (status->any() && !options.show_launcher)
        return play_game(game_args);
    Closing closing = Closing::play;
    {
        std::unique_ptr<Window> window = Window::open("Verdite1");
        if (!window) {
            // (no window: the game asks for the disc itself, with the system's pop-ups)
            std::fprintf(stderr, "[launcher] no window of its own: the game starts as it is\n");
            if (!status->any() && !options.disc.empty())
                game_args.insert(game_args.begin(), options.disc);
            return play_game(game_args);
        }
        closing = status->any() ? run_home(*window, *status) : run_setup(*window, first_start_pages(*status, options.disc));
    }
    if (closing == Closing::closed)
        return 0;
    return play_game(game_args);
}

} // namespace launcher
