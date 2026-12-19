// Verdite1's launcher (docs/LAUNCHER.md): sets up the game files from the player's disc in a window of its own,
// then plays the game beside it.
//
//   verdite1-launcher [--launcher] [--disc PATH | PATH] [-- game options...]
//   verdite1-launcher verdite1://install/ID
//   verdite1-launcher --prepare [--disc=PATH] [--english-patch=PATH]
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "game_process.h"
#include "session.h"

#include <verdite/mod_link.h>

namespace {

void usage() {
    std::printf("verdite1-launcher [--launcher] [--disc PATH | PATH] [-- game options...]\n"
                "  --launcher    show the launcher (English, the player's folder) instead of starting the game\n"
                "  --disc PATH   the disc image to set the game files up from, when there are none yet\n"
                "  verdite1://install/ID  the game asks to install that mod from verdite.org\n"
                "  --prepare     set the game files up with no window (RecompLauncher's setup step); it takes\n"
                "                --disc=PATH and --english-patch=PATH\n"
                "  --version     print the version\n"
                "  -- ...        everything after is passed to the game (verdite1 --help lists it)\n");
}

constexpr const char *link_scheme = "verdite1";

// An install link taken: false when `argument` is not the scheme's. A link that names no mod is dropped.
bool take_link(const std::string &argument, launcher::LaunchOptions &options) {
    if (!argument.starts_with(std::string(link_scheme) + ":"))
        return false;
    std::erase(options.launcher_args, argument);
    if (const auto id = verdite::mod_link_id(argument, link_scheme))
        options.mod_id = *id;
    else
        std::fprintf(stderr, "[launcher] not an install link: %s\n", argument.c_str());
    return true;
}

} // namespace

int main(int argc, char **argv) {
    launcher::LaunchOptions options;
    options.launcher_args.assign(argv + 1, argv + argc);
    // The game's own command, its lines on this program's stdout: RecompLauncher starts only the launcher.
    if (argc > 1 && std::strcmp(argv[1], "--prepare") == 0)
        return launcher::play_game(options.launcher_args);
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--") == 0) {
            options.game_args.assign(argv + i + 1, argv + argc);
            break;
        }
        if (std::strcmp(argv[i], "--launcher") == 0) {
            options.show_launcher = true;
        } else if (std::strcmp(argv[i], "--disc") == 0 && i + 1 < argc) {
            options.disc = argv[++i];
        } else if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("Verdite1 launcher %s\n", VERDITE1_VERSION);
            return 0;
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            usage();
            return 0;
        } else if (take_link(argv[i], options)) {
            continue;
        } else if (argv[i][0] != '-' && options.disc.empty()) {
            options.disc = argv[i];
        } else {
            std::fprintf(stderr, "verdite1-launcher: unknown option %s\n", argv[i]);
            usage();
            return 2;
        }
    }
    return launcher::run_session(options);
}
