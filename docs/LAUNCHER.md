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
5. The player chose Update in the game: the window opens on "Updating" (below, "Updates").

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

Each shows the last 10 lines of the run's `kf.log` and **Report the problem**: the game makes a problem report of
the run (`verdite1 --make-report [FOLDER]`, below; `PROBLEM_REPORTS.md`), and the launcher opens the issue form and
the zip's folder (`made_report` in `game_stopped.h`, tested). Where the window cannot open, the same words go in the system's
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
| `--prepare [--disc=PATH] [--english-patch=PATH]` | not for this launcher: RecompLauncher's setup step, in its own lines (below, "RecompLauncher") |
| `--take-crash-report` | `@crash-report FOLDER` and `@crash-kind crash\|hang` for the newest report no one was told about (all marked told); `@log PATH`; `@done` |
| `--make-report [FOLDER]` | a problem report of the run that ended, with the crash report in FOLDER (else the newest of the last day): `@report-zip PATH`, `@report-url URL` (the issue form), `@done`; or `@error MESSAGE` and exit 1. It opens nothing. `--make-report --hand-over [FOLDER]` also hands the zip over as the Report page does and says `@report-status TEXT`: a phone's check (`scripts/check_report.py`), not the launcher's |

The commands' other lines go on to the launcher's output, prefixed `[game]`.

## The window

`launcher/window.h` is holyland's `Window` on libverdite's interface (`verdite/ui.h`, the F1 menu's), drawn by
SDL's own renderer (`verdite/ui_sdl.h`): no Vulkan, so it opens where the game's GPU needs cannot be met. Its pages
are `launcher/res/setup.rml`, `home.rml` and `stopped.rml` with one style sheet, `launcher.rcss`, in the F1 menu's look: its
colours, Cabin, and its logo twice the size. `cmake/ui_assets.cmake` carries them in the launcher with the fonts
and the logo's masks from `port/ui/res/`. Sizes are in dp from SDL's display scale.

SDL 3.4's software renderer draws a premultiplied quad wrongly when its triangles meet on the 1-3 diagonal, as
RmlUi's do (clear texels come out black). `SdlFrameRenderer` draws with straight alpha on that renderer only.

`VERDITE1_LAUNCHER_SHOT=FILE.bmp` saves the window's picture at its tenth frame; `VERDITE1_LAUNCHER_PRESS=ACTION`
presses the page's button with that `data-action` once, at its third. With `SDL_VIDEO_DRIVER=offscreen`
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

## Install links

`verdite1-launcher verdite1://install/<id>` asks the game to install that mod from verdite.org (`MODDING.md`, "From
verdite.org"). The launcher only checks the link's form and hands the id over in `mod-request.txt` in the user folder
(`verdite/mod_link.h`). With a game running, which the lock it holds on `game.running` there says
(`verdite/running_lock.h`), the launcher then exits; otherwise it starts the game as usual, after the first start's
pages when there are no game files. A request older than ten minutes is dropped.

A release makes itself what the links open at each start, for this player only (`launcher/link_registration.h`):

- Linux, the AppImage only: `verdite1-link.desktop` in `~/.local/share/applications`, set with `xdg-mime`.
  `KF_ICON_INSTALL=0` turns it off, with the menu entry.
- Windows: `HKEY_CURRENT_USER\Software\Classes\verdite1`. The installer writes the same keys and removes them.

A developer's build registers nothing, nor does a portable one ("Portable mode"). Nor does one started by RecompLauncher: its settings and mods are in
RecompLauncher's folder, which a link opened by the system would miss.

## Portable mode

A file named `portable.txt` beside what the player starts (`verdite1-launcher.exe`, the AppImage, `Verdite1.app`) puts
the user folder in `data` beside it: settings, saves, mods, the log and crash reports. Only its name matters. These are
Verdite2's and Verdite3's rules. The game finds it itself (`user_folder()`, by `verdite/portable_folder.h`, tested in
`libverdite/tests/portable_folder.cpp`), since the Mac app has no launcher, and the launcher learns the folder from
`--data-status`. Nothing is copied in.

- **Game files**: in the same `data`, as `ja` and `en`; on Windows they were there already. Or in `data/data`, when the
  player copied an AppImage's usual folder in whole. Updates leave `data` and `portable.txt` alone.
- **Nothing outside**: no menu entry (`desktop_entry_install`) and no install links (`register_install_links`), so a
  mod's Install button on verdite.org does not reach a portable copy.
- RecompLauncher's folder comes before it. A `data` that cannot be written is not used, and the log says so.
- macOS runs a downloaded app from a read-only copy elsewhere until it has been moved in Finder; `portable.txt` is not
  beside that copy.

## Updates

The player can let Verdite1 update itself in one step, as holyland's launcher does (its `docs/port/LAUNCHER.md`,
"Updates"): download, check, put in place, start again. Without deltas: the packages are 12 to 14 MB, not
holyland's 175.

**Finding a release** stays the game's (`PACKAGING.md`, "Telling the player about a new release"), since it also
serves the Mac and Android, which have no launcher. Android updates itself from the game with the same checks
(`PACKAGING.md`, "Updating on Android").

**Asking the player.** The launcher starts the game with `KF_LAUNCHER_UPDATES=1` when this copy can update itself
(below). The game's notice at the title (`port/ext/update_notice.cpp`) then has **Update** where it has Download page
otherwise. Update (`port/ext/update_install_launcher.cpp`) writes `update-request.json` (`{"tag": "v0.4.0"}`) in the user folder and quits the game the way
closing its window does. The F1 menu's badge opens the same notice.

**Updating.** The launcher, which waited for the game, reads and removes the request (`verdite/release_update.h`:
only a plain tag, as it goes into a URL) and opens its window on "Updating" (`launcher/self_update.h`,
`update_page.cpp`, `res/updating.rml`):
1. GitHub's answer about that release (`api.github.com/repos/Voicedrew11/verdite1/releases/tags/<tag>`): this way of
   installing's file, `SHA256SUMS` and `SHA256SUMS.sig`. A release without the two is not installed from here.
2. `SHA256SUMS.sig` must be `SHA256SUMS`'s Ed25519 signature by the release key (`deploy/release-key.pub`, read by
   CMake into `VERDITE1_RELEASE_KEY_HEX`; checked with Monocypher, `third_party/monocypher/`, in
   `verdite::release_trusted_asset`).
3. The file is downloaded beside what it replaces, by the system's curl (`verdite/curl_download.h`, https only),
   and its SHA-256 must be the one `SHA256SUMS` gives.
4. It is put in place and the new launcher started with the same arguments; this one exits. Settings, saves and the
   game files are in the user folder or `data/` and are not touched.

Any failure shows why (`res/update_failed.rml`): Try again, Download page, Play this version, Close. Nothing is
replaced before every check has passed. Stop stops the download.

| Installed as | Found by | The file | Put in place |
|---|---|---|---|
| AppImage (`installation_linux.cpp`) | `$APPIMAGE`, its folder writable | `*-x86_64.AppImage` | downloaded to `<AppImage>.partial`, renamed over the AppImage (the running one's mount keeps the old data), the new one started in a session of its own |
| Windows installer (`installation_windows.cpp`) | `unins000.exe` beside the launcher | `*-win-x64-setup.exe` | the launcher and `SDL3.dll` renamed to `.old` (a running program can be renamed, not overwritten), the installer run with `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /VERDITE1RELAUNCH`; `verdite1.iss` starts the new launcher when given that switch |
| Windows zip (`installation_windows.cpp`) | `verdite1.exe` beside the launcher, the folder writable | `*-win-x64.zip` | unpacked into `update.partial\` with Windows' own `tar.exe` (Windows 10 1803 and later), each file and folder of the zip's top folder put in place after the old one is renamed to `.old`; all moved back if one fails. `data\` is not in the zip and stays |

The next start removes what an update left (`remove_leftovers`: `.old` files, a half download). A developer's build
(`KF_RELEASE` off), the nix build, an AppImage in a folder it cannot write or an extracted one do not update
themselves: the game's notice keeps its Download page.

**Signing a release.** `release.yml` writes `SHA256SUMS` over every file of the draft; CI holds no key. Before
publishing, the owner runs `scripts/release-sign.sh release vX.Y.Z`: it checks that `SHA256SUMS` lists exactly the
draft's files, signs it with the private key (a PEM Ed25519 key, `~/.config/verdite1-release/release-signing-key.pem`
or `RELEASE_SIGNING_KEY_FILE`) and uploads `SHA256SUMS.sig`. A draft published without it is still announced, but
no launcher installs it. The key was made on 2026-11-29 (`release-sign.sh new-key`) and is kept by the owner, outside
the repository; it is not holyland's. A new key: `new-key` with the old one moved away, then `public-key` into
`deploy/release-key.pub`; launchers and Android apps built before it never update to a release signed with it.

**Testing.** `VERDITE1_UPDATE_URL` (a test only; `file://` works) answers instead of GitHub for the update, its
files may then be `file://` too, and they must be signed with `VERDITE1_UPDATE_KEY` (64 hex digits) instead of the
release key (`release-sign.sh` signs with `RELEASE_SIGNING_KEY_FILE`, verifies with `RELEASE_PUBLIC_KEY`). The
game's `KF_TEST_UPDATE_URL` makes it offer a release.

## RecompLauncher

[RecompLauncher](https://github.com/elripalda/RecompLauncher) installs, sets up, updates and starts Verdite1 from its
releases, by `recomplauncher.json` (its guide: that repository's `docs/DEVELOPERS.md`). The file is kept at the top of
this repository; the package scripts put it at the AppImage's root, in the Windows zip beside `verdite1-launcher.exe`
and in the Mac zip beside `Verdite1.app`. What it says to a program is read by `verdite/recomplauncher.h`.

- **The disc.** `dumps` is Redump's "King's Field (Japan)" (30378432 bytes, CRC-32 `54c8f64a`, as libretro's copy of
  Redump's list has it and the owner's dump matches); only a plain `.bin` can match it. The disc has no `SYSTEM.CNF`,
  so RecompLauncher cannot read the serial in `check.ids` from it, and no `check.iso9660` is set because it would refuse
  every `.chd`: a wrong disc is refused by the setup step. The label names no cue sheet by its extension on purpose:
  RecompLauncher then passes the `.bin`, which the dump check needs.
- **The setup step** is `verdite1-launcher --prepare --disc=PATH [--english-patch=PATH]`, which runs the game's command
  of the same name (`run_setup_step`, `entry.cpp`; the Mac app takes it directly). It imports as `--import-disc` does and
  prints `progress 0.40 TEXT` and `wrong-input game|patch WHY` lines. It runs again after every update, without the disc
  (`keeps_copy`): game files already there are kept. `{data}/data/ready` is removed when it starts and written when it
  has finished. A failed download of the translation does not fail it.
- **The data folder.** `RECOMPLAUNCHER_DATA` (`{data}`, `<install>/recompdata`) is `user_folder()`, and the game files go
  in its `data`, never beside the program, where an update replaces files. The usual folder is not read or copied from:
  the guide forbids both, so a player from before copies their saves over (`docs/release/README.txt`). `saves` lists the
  names `save_file_name` (`saves.cpp`) knows, the quick saves, coop's and the messages' identity, and `settings.json`.
  Its entries are matched by position in players' backups: never reorder or remove one, only change it in place.
- **Updates.** With `RECOMPLAUNCHER=1` the launcher does not offer to update (`prepare_updates`), the game asks GitHub
  nothing (`update_notice_start`) and F1 says who keeps it up to date. On Android it is an intent extra, which
  `VerditeActivity` puts in the environment.
- **Big Picture mode** (`RECOMPLAUNCHER_MODE=bigpicture`) opens the game full screen for that run; the setting changes
  only when the player switches it (`display_fullscreen`, `settings.cpp`).
- **Settings** on its game page are written into `settings.json`. Renaming one of those keys, or changing a default in
  `settings_values.h`, means changing `recomplauncher.json` too.

Not done: cloud saves on Android (its save door takes whole folders, and the phone keeps saves beside the game files).

## Platforms

Linux and Windows. The game is found beside the launcher (`SDL_GetBasePath`) and run with SDL3's processes, so
there is no code per system. macOS, iOS and Android start the game directly: the Mac app is one bundle, and the
phones have their own first start.

## Not done

- Delta updates, as holyland's (a few MB instead of the whole file): the packages are small enough without.
- A run on Windows: the launcher is built for it by the package's cross-compile only.
