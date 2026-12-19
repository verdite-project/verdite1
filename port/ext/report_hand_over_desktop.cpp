// A desktop's hand-over (report_hand_over.h): the form in the browser, and the zip's folder beside
// it to drag the file from.
#include "report_hand_over.h"

#include <verdite/crash.h>

#include <SDL3/SDL.h>

#include <cstdio>

namespace kf::ext {
namespace {
std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}
} // namespace

std::string report_hand_over(const std::filesystem::path &zip, const std::string &url) {
    if (!SDL_OpenURL(url.c_str()))
        std::fprintf(stderr, "[report] the browser did not open: %s\n", SDL_GetError());
    if (!SDL_OpenURL(verdite::crash_file_url(utf8(zip.parent_path())).c_str()))
        std::fprintf(stderr, "[report] the folder did not open: %s\n", SDL_GetError());
    return "Report saved: " + utf8(zip.filename()) +
           ". Drag it into the GitHub form in your browser (its folder is open too).";
}

const char *report_hand_over_how() {
    return "opens a form on GitHub in your browser, with the folder that holds the file. Say what "
           "happened in the "
           "form and drag the file into it.";
}

} // namespace kf::ext
