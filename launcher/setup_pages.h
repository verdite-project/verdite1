// The setup's pages (setup_flow.h). A new page is a new make_ function here and a line in the session's list of
// pages (session.cpp). Each page runs the game's commands (game_process.h) for its work and shows their progress;
// both keep `status` up to date, and answer next at once when they have nothing to ask. Main thread.
#pragma once

#include <memory>
#include <string>

#include "game_process.h"
#include "setup_flow.h"

namespace launcher {

// The disc: dropped on the window, chosen by clicking the drop area (the system's own file chooser), or a path
// typed in; then its game files copied out (--import-disc). `first_disc`, if given (--disc, or the disc beside the
// game), is imported as the page opens. Answers next once there are game files.
std::unique_ptr<SetupPage> make_disc_page(DataStatus &status, std::string first_disc);

// English, when there is only Japanese: the translator's patch downloaded, or dropped or chosen (--add-english),
// or Japanese alone. Answers next once English is there or the player chose Japanese.
std::unique_ptr<SetupPage> make_english_page(DataStatus &status);

} // namespace launcher
