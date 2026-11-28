// The "game stopped" page (stopped_page.h)
#include "stopped_page.h"

#include "window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <ios>

namespace launcher {
namespace {

constexpr std::size_t log_lines_shown = 10;
constexpr std::streamoff log_tail_bytes = 64 * 1024;

// What the page says, by what stopped the game; as the game's own crash window says it (port/platform/crash.cpp).
struct StoppedText {
    const char *title;
    const char *body; // followed by the folder
    const char *open_label;
};
constexpr const char *report_saved =
    " A report was saved. Sending it, along with what you were doing, helps get this fixed:";

StoppedText stopped_text(StopKind kind) {
    switch (kind) {
    case StopKind::crash:
        return {"The game stopped", "The game ran into an error it could not recover from and has stopped.",
                "Open the report's folder"};
    case StopKind::hang:
        return {"The game stopped responding", "The game stopped responding and had to be closed.",
                "Open the report's folder"};
    case StopKind::no_report:
        break;
    }
    return {"The game stopped", "", "Open the log's folder"}; // (its body names how it ended: body_text)
}

std::filesystem::path path_of(const std::string &utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

// The page's whole text after the title: what happened, and where to look.
std::string body_text(const GameStopped &stopped) {
    const StoppedText text = stopped_text(stopped.kind);
    if (stopped.kind != StopKind::no_report)
        return std::string(text.body) + report_saved;
    return "The game ended suddenly, by " + stopped.how + ", and could not save a report." +
           (stopped.log.empty() ? "" : " Its log is in:");
}

// The folder the page opens: the report's, else the log's.
std::string folder_of(const GameStopped &stopped) {
    if (!stopped.report_folder.empty() || stopped.log.empty())
        return stopped.report_folder;
    return utf8(path_of(stopped.log).parent_path());
}

// The log's last lines; "" when there is none.
std::string log_end(const std::string &log) {
    if (log.empty())
        return {};
    std::ifstream file(path_of(log), std::ios::binary | std::ios::ate);
    if (!file)
        return {};
    const std::streamoff size = file.tellg();
    const std::streamoff start = std::max<std::streamoff>(0, size - log_tail_bytes);
    file.seekg(start);
    std::string tail(static_cast<std::size_t>(std::max<std::streamoff>(0, size - start)), '\0');
    if (!file.read(tail.data(), static_cast<std::streamsize>(tail.size())))
        return {};
    std::erase(tail, '\r');
    return last_lines(tail, log_lines_shown);
}

// Where the launcher's window cannot open.
void show_pop_up(const GameStopped &stopped) {
    const std::string text = body_text(stopped) + "\n\n" + folder_of(stopped);
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, stopped_text(stopped.kind).title, text.c_str(), nullptr))
        std::fprintf(stderr, "[launcher] cannot tell the player the game stopped: %s\n", SDL_GetError());
}

} // namespace

void show_game_stopped(const GameStopped &stopped, const std::string &version_text) {
    std::fprintf(stderr, "[launcher] the game stopped: %s\n", stopped.how.c_str());
    std::unique_ptr<Window> window = Window::open("Verdite1");
    if (!window) {
        show_pop_up(stopped);
        return;
    }
    const StoppedText text = stopped_text(stopped.kind);
    const std::string body = body_text(stopped);
    const std::string folder = folder_of(stopped);
    const std::string log = log_end(stopped.log);
    while (window->begin_frame()) {
        window->show_page("stopped.rml");
        window->set_text("title", text.title);
        window->set_text("body", body);
        window->set_text("folder", folder);
        window->set_text("log", log);
        window->set_classes("log", log.empty() ? "log hidden" : "log");
        window->set_text("open-folder", text.open_label);
        window->set_classes("open-folder", folder.empty() ? "button hidden" : "button");
        window->set_text("version", version_text);
        if (window->take_action("open-folder"))
            open_folder(folder);
        if (window->take_action("close"))
            return;
        window->end_frame();
    }
}

} // namespace launcher
