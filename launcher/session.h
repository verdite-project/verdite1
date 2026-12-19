// One run of the launcher (docs/LAUNCHER.md, "What it does"): the game files when there are none yet, then the
// game. The window opens only when the player has something to do or see. Main thread.
#pragma once

#include <string>
#include <vector>

namespace launcher {

struct LaunchOptions {
    bool show_launcher = false;         // --launcher: the home page instead of going straight in
    std::string disc;                   // --disc PATH, or a path given alone: imported if there are no game files
    std::string mod_id;                 // verdite1://install/<id>: the mod the game is asked to install
    std::vector<std::string> game_args; // after "--": passed to the game
    std::vector<std::string> launcher_args; // all of them, as given: for the launcher an update starts (less an install link)
};

// The launcher's exit code: the game's, or 0 when the player closed the window, or 1 on an error.
[[nodiscard]] int run_session(const LaunchOptions &options);

} // namespace launcher
