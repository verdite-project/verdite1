// The "game stopped" page (docs/LAUNCHER.md): what happened, where the report or the log is, and the log's end, in a
// window of its own once the game has ended; in the system's pop-up where the window cannot open. Main thread.
#pragma once

#include "game_stopped.h"

namespace launcher {

// Shown until the player closes it.
void show_game_stopped(const GameStopped &stopped, const std::string &version_text);

} // namespace launcher
