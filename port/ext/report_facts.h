#pragma once
// What a problem report (problem_report.cpp) says that SDL, the renderer and the game know, as
// text, a fact a line. Not redacted: the report's bundle redacts all of it. On the game's thread.
#include <string>

namespace kf::ext {

// system.txt: the build, SDL, the machine (verdite/pc_facts.h), the GPU and its driver, each
// display, the window, sound and controllers.
std::string report_system_facts();

// system.txt once the game has ended (the launcher's report, problem_report_after_run): the build and
// the machine. The window, the GPU, sound and controllers are the crash report's.
std::string report_system_facts_after_run();

// game.txt's run: how long the game has run, its language and data, what it is doing, the
// renderer's tier, online play and the mods.
std::string report_run_facts();

// The form's "Where in the game": the floor, the place, the position, the player's level and
// health; or what the game is doing instead ("Not in play: the title screen").
std::string report_where();

} // namespace kf::ext
