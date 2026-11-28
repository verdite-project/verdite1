# The launcher

Players start **verdite1-launcher** (the AppImage's AppRun, the installer's shortcuts). It sets the game files up
from the player's disc in a window of its own, then plays the game, `verdite1`, beside it. It is holyland's
launcher (`../holyland/launcher/`, its `docs/port/LAUNCHER.md`) in shape and look, without what Verdite1 does not
need: the game is shipped compiled, so there is no build, no build key and no rebuild; and the disc is imported
once (copied into `data/ja`, English made into `data/en`), not passed to the game on every start.

## What it does

1. Asks the game what game files there are: `verdite1 --data-status`.
2. None yet: the window opens on the first start's pages (`launcher/setup_flow.h`, `setup_pages.h`), under the
   Verdite1 logo, one at a time.
   - **The disc.** Dropped on the window, chosen by clicking the drop area (SDL's file chooser: the desktop's
     portal on Linux, the system's own on Windows), or a path typed in. A disc given (`--disc PATH`, or a path
     alone) or a disc image beside the game is taken at once. `verdite1 --import-disc PATH` copies the files out,
     and for the Japanese original adds English (the translation built in, else the translator's patch
     downloaded); its progress shows as a bar. A wrong file says why under the drop area.
   - **English**, only when the import left Japanese alone (offline, or the download failed): Download it, drop or
     choose the translator's patch (`verdite1 --add-english download|PATH`), or Play in Japanese.
   Then the window closes and the game starts, on its own first-run setup (presets, display: in the game).
3. Game files there: straight into the game, the window never opened.
4. The game ended: the window opens on "The game stopped" (`stopped.rml`, `launcher/stopped_page.cpp`) when it
   crashed, hung or was killed, and stays shut otherwise.

## The game stopped

The launcher starts the game with `KF_CRASH_WINDOW=launcher`, so a crash does not become the game's own window
(`CRASH_REPORTS.md`): the crashed process ends, and the launcher tells the player once the game has ended. It then
runs `verdite1 --take-crash-report`, which names the report no one was told about and marks it told, and decides
(`launcher/game_stopped.h`, tested in `launcher/tests/game_stopped.cpp`):

- a crash or a hang report: "The game stopped" or "The game stopped responding", where the report is, **Open the
  report's folder**, **Close**: the game's own window's words, in the launcher's look;
- no report, but the game ended by a fault or a kill (a negative exit code from SDL: a signal on Linux, an exception
  on Windows), as out of memory or a handler that failed leave it: how it ended, where the log is, **Open the log's
  folder**;
- otherwise nothing: a normal exit, an error the game showed in its own box (`host_fail`), a quit by SIGTERM, SIGINT,
  SIGHUP or Ctrl+C.

Each shows the last 10 lines of the run's `kf.log`. Where the window cannot open, the same words go in the system's
pop-up. A `KF_CRASH_WINDOW` already set is left as it is, and the launcher then tells nothing itself.

A new page is a `make_..._page` in `setup_pages.h` and a line in `first_start_pages` (`session.cpp`). A page with
nothing to ask answers at once, so a page needed only sometimes asks itself whether it is.

`verdite1-launcher --launcher` (Start menu: "Verdite1 launcher (English, saves folder)"; the desktop entry's
action) shows the home page instead: Play, Add English (when only Japanese is there), Open saves folder.

Everything after `--` goes to the game, and the game's exit code is the launcher's. A file given to the launcher
once there are game files goes to the game, which takes it as before (another language's disc, the English
patch). Where the launcher's window cannot open, the game starts as it is and asks with its own pop-ups.

## Running it here

`scripts/run-launcher-linux.sh [--launcher] [-- game options...]` runs the nix-built launcher with the host's GPU
driver found, as `run-linux.sh` does for the game; without that, no SDL renderer opens on a non-NixOS host and the
launcher hands over to the game's pop-ups. Its game files go in `build/linux/data`: delete that folder to see the
first start again.

## The game's commands

The launcher does no disc work itself: the game's import code stays in one place (`port/platform/entry.cpp`,
`language_runtime.cpp`), and the launcher runs it. Each command prints report lines on stdout among its other
output (`libverdite/include/verdite/report_lines.h`: `@key value`, one line each), before the game's console would
take stdout, and exits 0 when done.

| Command | Says |
|---|---|
| `--data-status` | `@language ja`, `@language en` for each there; `@disc-beside PATH` when there are none and a disc image is beside the game; `@library`, `@user-folder`; `@done` |
| `--import-disc PATH` | `@progress 0.10 TEXT`...; `@english-failed MESSAGE` when English could not be added; `@done`, or `@error MESSAGE` and exit 1 |
| `--add-english download\|PATH` | `@progress`...; `@done`, or `@error MESSAGE` and exit 1 |
| `--take-crash-report` | `@crash-report FOLDER` and `@crash-kind crash\|hang` for the newest report no one was told about (all marked told); `@log PATH`; `@done` |

The commands' other lines go on to the launcher's output, prefixed `[game]`.

## The window

`launcher/window.h` is holyland's `Window` on libverdite's interface (`verdite/ui.h`, the F1 menu's), drawn by
SDL's own renderer (`verdite/ui_sdl.h`): no Vulkan, so it opens where the game's GPU needs cannot be met. Its pages
are `launcher/res/setup.rml`, `home.rml` and `stopped.rml` with one style sheet, `launcher.rcss`, in the F1 menu's look: its
colours, Cabin, and its logo twice the size. `cmake/ui_assets.cmake` carries them in the launcher with the fonts
and the logo's masks from `port/ui/res/`. Sizes are in dp from SDL's display scale.

SDL 3.4's software renderer draws a premultiplied quad wrongly when its triangles meet on the 1-3 diagonal, as
RmlUi's do (clear texels come out black). `SdlFrameRenderer` draws with straight alpha on that renderer only.

`VERDITE1_LAUNCHER_SHOT=FILE.bmp` saves the window's picture at its tenth frame. With `SDL_VIDEO_DRIVER=offscreen`
no window shows, which is how the pages were checked: the nix build gets SDL's software renderer there, the
AppImage's (run from its folder) SDL's OpenGL one, and both drew the pages the same on 2026-11-28:

```
mkdir /tmp/l && cp build/linux/verdite1 build/linux/verdite1-launcher /tmp/l && cd /tmp/l
SDL_VIDEO_DRIVER=offscreen VERDITE1_LAUNCHER_SHOT=disc.bmp timeout 2 ./verdite1-launcher
SDL_VIDEO_DRIVER=offscreen VERDITE1_LAUNCHER_SHOT=english.bmp timeout 4 unshare -rn ./verdite1-launcher --disc DISC.cue
```

The stopped page was checked the same way on 2026-11-28, with `data` linked beside the copies and a scratch
`XDG_DATA_HOME`: `KF_TEST_CRASH=fault@30 ./verdite1-launcher -- --headless --turbo --skip-intro` for a crash, the
game's process killed with `kill -9` for no report, and with `kill -TERM` for none shown.

## Platforms

Linux and Windows. The game is found beside the launcher (`SDL_GetBasePath`) and run with SDL3's processes, so
there is no code per system. macOS, iOS and Android start the game directly: the Mac app is one bundle, and the
phones have their own first start.

## Not done

- Updating itself, as holyland's does (signed releases, deltas): the game's update notice stays as it is
  (`PACKAGING.md`).
- A "Report the problem" button on the stopped page, as holyland's makes a zip and opens the issue form: Verdite1
  has no issue form or report bundle yet, so the page points at the report's folder.
- A run on Windows: the launcher is built for it by the package's cross-compile only.
