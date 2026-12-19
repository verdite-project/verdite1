#ifndef VERDITE_RECOMPLAUNCHER_H
#define VERDITE_RECOMPLAUNCHER_H
// RecompLauncher (recomplauncher.com), a launcher that installs, sets up, updates and starts
// recomps: what it tells a program it starts, through the environment, and the lines it reads on
// stdout from a program's windowless setup step. Its guide is docs/DEVELOPERS.md in
// github.com/elripalda/RecompLauncher.
#include <string>
#include <string_view>

namespace verdite {

struct RecompLauncher {
    bool started = false;       // it started this program, and installs its releases: no self-update
    bool big_picture = false;   // from its full-screen mode, played from a couch with a controller
    std::string data_folder;    // where everything the program writes goes; empty when it named none
};

// What the environment says. `lookup` is getenv's shape, and gives UTF-8 (SDL_getenv does, on
// Windows too); it is called only during the call.
using EnvironmentLookup = const char *(*)(const char *name);
[[nodiscard]] RecompLauncher recomplauncher_read(EnvironmentLookup lookup);

// The setup step's lines, ending in '\n'. Newlines in the text become spaces: each is one line.
// How much is done, from 0 to 1, and what is being done.
[[nodiscard]] std::string recomplauncher_progress_line(float done, std::string_view doing);
// The file the player gave for an input cannot be used, and why; the step then exits with an error
// and the launcher asks for that input again. `input` is its id in recomplauncher.json.
[[nodiscard]] std::string recomplauncher_wrong_input_line(std::string_view input, std::string_view why);

} // namespace verdite

#endif // VERDITE_RECOMPLAUNCHER_H
