# Problem reports

**Report** (a tab of the F1 menu, after Online; its row: Make a report) saves a report file and opens the
repository's issue form in the browser, filled in, with the folder that holds the file. Holyland's Report an Issue,
carried over: a link can fill in an issue's text but cannot attach a file, so the player drags the zip into the form,
whose "Report file (.zip)" box is required. The game sends nothing itself.

Code: the game-agnostic parts are libverdite's (`verdite/problem_report.h`: redaction, the link, the bundle;
`verdite/zip_archive.h`: the zip and the PNG, on the vendored miniz with its deflate built; `verdite/pc_facts.h`: the
machine), KF1's are `port/ext/problem_report.cpp` (the flow), `port/ext/report_hand_over.h` (where the zip goes,
one file a platform) and `port/ext/report_facts.cpp` (SDL's, the renderer's
and the game's facts), the page `port/ui/report_page.cpp`, the saves `save_files_for_report` (`kf/platform/saves.h`),
the game's state `verdite::crash_state_text` (the crash report's own sections), the quick save where the player
stands (`save_system_quick_card`, a patch, and `save_state_take`), and the form
`.github/ISSUE_TEMPLATE/report.yml` (GitHub reads it from the default branch only; until then the link's plain body
carries the same text).

On a phone the zip goes where the browser's file picker finds it, and the player attaches it in the form:

| Platform | The zip | Opened |
|---|---|---|
| Linux, Windows, macOS (`report_hand_over_desktop.cpp`) | `<user folder>/reports/` | the form and the zip's folder, to drag it from |
| Android (`report_hand_over_android.cpp`) | copied into `Download/Verdite1/` by `VerditeActivity.saveReportToDownloads` (MediaStore: no permission asked) | the form |
| iOS (`report_hand_over_ios.cpp`) | `Documents/reports/`, which the Files app shows (On My iPhone, Verdite1, reports) | the form |

## What happens

1. On the game's thread, when the row is chosen: the game's picture as last drawn (`host_capture_frame`: the game's,
   not the menu over it), the game's state, the quick save where the player stands, the facts, the settings file and
   the list of saves are taken. The menu
   stays open; its page says "Making a report: a few seconds...".
2. On a thread of its own: everything is read, redacted and zipped into
   `<user folder>/reports/verdite1-report-<time>.zip` (written beside and put in place), and the link is made.
3. Back on the game's thread (`problem_report_poll`): the zip is handed over and the form opened (`SDL_OpenURL`;
   above), and the page says where the zip is. A report takes about 0.1 s.

## From the launcher

The launcher's "The game stopped" page has **Report the problem** (`LAUNCHER.md`): it runs `verdite1 --make-report
[FOLDER]` (`problem_report_after_run`), which makes the same zip of what the run left (its log, the crash report, the
settings, the saves, the machine) without a picture, the game's state or a quick save, as the game has ended (the
crash report has its state), and prints the zip and the link. The launcher opens both.

## The form

Its boxes: What happened (required), How to make it happen, What kind of problem and How often (required lists),
Where in the game, Since when, Screenshots or video, Report file (.zip) (required), Details, Anything else. The link
fills in, by the boxes' ids:

- **Where in the game**: "Floor 1, Entrance, at 31000, -11530, 5902. Level 1, HP 30/30, MP 20/20" (the place by
  `place_name_at`), or "Not in play (...)" on the title screen, the opening or a movie;
- **Details**: the zip's name, the whole of `system.txt` and `game.txt`'s run.

The same texts go in a plain issue's body too, for when the form is not on the default branch; that body is cut first
when the link would pass 8000 bytes, then Details, Where and What.

## What the zip holds

| File | What |
|---|---|
| `system.txt` | the build (version, commit, release or not, build type, compiler), SDL, the system and session (Wayland or X11, desktop, AppImage, Flatpak, gamescope, Wine), CPU and its instruction sets, memory (the machine's and the game's), free space, the GPU with its kind, ids, Vulkan version, video memory and driver, each display (size, refresh, scale), the window, sound, controllers |
| `game.txt` | where in the game, how long it has run, frames presented, the language and its data folder, what the game is doing, the picture's tier, online play, the mods running; and what the report could not take |
| `game_state.txt` | what a crash report says of the game: the last 64 events, the game, the player, the actor and effect last updated, the settings that change play, the `KF_` variables |
| `settings.json` | the settings file as it is |
| `environment.txt` | the command line and the variables that change the game, SDL, the Vulkan loader, a GPU driver or the session (`KF_`, `SDL_`, `VK_`, `RADV_`, `MESA_`, `DXVK_`, `WINE`, `LD_PRELOAD`, ...) |
| `logs/kf.log` | this run's log: its first 300 lines and last 3 MB |
| `crash/` | the newest crash or hang report, when from the last day (`report.txt`, and its copy of the log of the run it ended: 1 MB of its end) |
| `screenshot.png` | the game's picture at the render target's size |
| `saves/at-report/` | a quick save taken where the player stood, as F2 would write it but kept in memory (`BISLPS-00017KF.quick` and `quick.kf1state`, its exact state): put both in a save folder and F4 loads that very moment. Only in play, where F2 would save, and not in a coop world; the player's own quick save is not touched |
| `saves/` | the save cards and what is kept beside them (mods' data, the exact state, the automap), their backups, the earlier builds' slots, coop worlds, and `quicksaves/` (the slots and the history); 8 MB a file, 32 MB in all |

Left out of `saves/`: everything else of the user folder, above all `message_key` (the messages' signing key) and
`coop.id`.

## Privacy

Reports are posted on a public issue. Every text in the zip and the link goes through `verdite::redact`: the home
folder becomes `~`, the user's name `<user>` and the computer's name `<computer>` (whole words, case ignored; a name
the system gives every such computer, such as Fedora's `fedora`, is left, or it would take the system's own name out),
e-mail addresses `<e-mail>`. The saves hold the player's character and a coop world the names of its players; the
page says the saves go in as they are.

## Testing

- `KF_TEST_REPORT=<gameplay polls>` makes one report then; `KF_REPORT_NO_OPEN=1` opens nothing and writes the link to
  `<zip>.url.txt` (the launcher logs it instead).
- `scripts/check_report.py desktop|android|ios PATH`: the game makes a report with no disc (`verdite1 --make-report`,
  and on a phone `--make-report --hand-over`, which hands it over as the Report page does) of files planted in its
  user folder: a save, a crash report, a log naming the home folder, and the message key and coop id, which must stay
  out. It checks the zip (what is in it, what is not, the home folder and user name taken out, the machine's facts),
  the link (GitHub's form, at most 8000 bytes, naming the zip), Android's copy in `Download/Verdite1` and iOS's zip
  in `Documents/reports`. `ci.yml` runs it on Linux, the Mac, an iOS simulator and an Android emulator, on every pull
  request; `release.yml` on Windows, on the installed game. Locally on Linux it uses a scratch user folder; elsewhere
  it uses the real one, so it runs only where `CI` is set.
- The launcher's: its stopped page's check (`LAUNCHER.md`, "The window") with `VERDITE1_LAUNCHER_PRESS=report
  KF_REPORT_NO_OPEN=1`.
- A run with a real picture, without a window: `SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy`, as
  `scripts/smoke.py --renderer vulkan` starts it, with those two set and `XDG_DATA_HOME` a scratch folder.
- `verdite_tests`: redaction, the link and its cutting, a log's start and end, a zip read back, a PNG, a bundle's
  redaction and saves budget, the machine's facts, and `crash_state_text`.

## Not checked

- The Report page's row on a phone: CI's emulator and simulator run the same report and hand-over through
  `--make-report --hand-over` (`check_report.py`), which is the check for phones; the row itself needs a disc.
