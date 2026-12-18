#ifndef VERDITE_PC_FACTS_H
#define VERDITE_PC_FACTS_H
// What a problem report (verdite/problem_report.h) says about the machine the game runs on, a
// fact a line, without SDL or the game. Not redacted: the report's bundle redacts what goes in
// with private_words.
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <verdite/problem_report.h>

namespace verdite {

// The system (and on Linux the session: Wayland or X11, the desktop, an AppImage, Flatpak,
// gamescope; Wine under Windows), the CPU and its instruction sets, the memory, this process's
// memory, and the free space where `data_folder` is.
std::string pc_facts(const std::filesystem::path &data_folder);

// The command line, then every variable set that changes the game (its own, starting with
// game_prefix: "KF_"), SDL, the Vulkan loader, a GPU driver or the session.
std::string environment_facts(std::string_view game_prefix);

// The words that would say who the player is: the home folder, the user's name, the computer's
// name (not one the system gives every such computer: "fedora", "steamdeck").
std::vector<Redaction> private_words();

} // namespace verdite

#endif // VERDITE_PC_FACTS_H
