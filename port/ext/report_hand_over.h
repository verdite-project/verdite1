// A problem report's zip handed to the player (problem_report.cpp, docs/PROBLEM_REPORTS.md). A link
// can fill in an issue's text but cannot attach a file, so the player attaches the zip in the issue
// form, and each platform puts it where its browser can pick it. One implementation per platform,
// picked by the build: report_hand_over_desktop.cpp (the form and the zip's folder opened),
// report_hand_over_android.cpp (the zip copied into Downloads, then the form opened),
// report_hand_over_ios.cpp (the zip is in the Files app already: the form opened). On the game's
// thread.
#pragma once

#include <filesystem>
#include <string>

namespace kf::ext {

// Hands the written zip over and opens the issue form at `url`; what the Report page then says.
[[nodiscard]] std::string report_hand_over(const std::filesystem::path &zip,
                                           const std::string &url);

// For the Report page, before a report is made: where the file will be and how it reaches the form.
[[nodiscard]] const char *report_hand_over_how();

} // namespace kf::ext
