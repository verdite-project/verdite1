// Verdite1's launcher (docs/LAUNCHER.md): sets up the game files from the player's disc in a window of its own,
// then plays the game beside it.
//
//   verdite1-launcher [--launcher] [--disc PATH | PATH] [-- game options...]
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstring>

#include "session.h"

namespace {

void usage() {
    std::printf("verdite1-launcher [--launcher] [--disc PATH | PATH] [-- game options...]\n"
                "  --launcher    show the launcher (English, the player's folder) instead of starting the game\n"
                "  --disc PATH   the disc image to set the game files up from, when there are none yet\n"
                "  --version     print the version\n"
                "  -- ...        everything after is passed to the game (verdite1 --help lists it)\n");
}

} // namespace

int main(int argc, char **argv) {
    launcher::LaunchOptions options;
    options.launcher_args.assign(argv + 1, argv + argc);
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
