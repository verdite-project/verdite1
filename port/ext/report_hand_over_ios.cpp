// iOS's hand-over (report_hand_over.h): the user folder is the app's Documents, which the Files app
// shows (Info.plist's UIFileSharingEnabled), so Safari's file picker reaches the zip where it was
// written.
#include "report_hand_over.h"

#include <SDL3/SDL.h>

#include <cstdio>

namespace kf::ext {

std::string report_hand_over(const std::filesystem::path &zip, const std::string &url) {
    if (!SDL_OpenURL(url.c_str()))
        std::fprintf(stderr, "[report] the browser did not open: %s\n", SDL_GetError());
    const std::u8string name = zip.filename().u8string();
    return "Report saved: " + std::string(name.begin(), name.end()) +
           ", in the Files app under On My iPhone, Verdite1, reports. Attach it in the GitHub form "
           "in your browser.";
}

const char *report_hand_over_how() {
    return "opens a form on GitHub in your browser. The file is in the Files app (On My iPhone, "
           "Verdite1, "
           "reports): say what happened in the form and attach the file.";
}

} // namespace kf::ext
