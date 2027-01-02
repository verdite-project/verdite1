# Verdite1 on the decomp

Branch `decomp` of `Voicedrew11/verdite1`: Verdite1's features carried onto
[sushi-shi/kings-field-decomp](https://github.com/sushi-shi/kings-field-decomp)
(`port`), starting from [acranon/kf1-enhanced](https://github.com/acranon/kf1-enhanced)
(`enhanced`). Both are CC0. Started 2026-10-22.

`main` is the RecompOne recompilation and shares no files with this branch.
Nothing from `main` is merged; features are rewritten here in C/C++.

The rendering plan (API, platforms, tiers, picture quality) is
[RENDERER_PLAN.md](RENDERER_PLAN.md). What the port does in place of the
console's hardware, and why it draws fewer frames than the recompilations, is
[RUNTIME.md](RUNTIME.md). Online play (messages, bloodstains, coop) is
[NETWORKING_PLAN.md](NETWORKING_PLAN.md), a draft.

## Direction: every Verdite port becomes a decomp

Decided 2026-10-22: in the long run every Verdite port is built on a
decompilation, not on RecompOne, because a source port has the least overhead.
There is nothing to emulate and nothing to recover from a packet stream, and
each new platform costs only a renderer backend, an audio output and a
platform layer.

A matching decomp is half of what a port needs. The other half is the source
port, which replaces the GTE, GPU packets, ordering tables and libgpu with a
real renderer and platform layer. sushi-shi did that for KF1 (`port`).

| port | game | decomp (2026-10-22) | port layer | state |
|---|---|---|---|---|
| Verdite1 | KF1 JP `SLPS-00017` | sushi-shi, 98.7% matching | yes (`port`, kf1-enhanced) | **move now** (this branch) |
| Verdite2 | KF2 US `SLUS-00158` | sushi-shi's JP `SLPS-00069`; our US fork (`../kings-field-2-decomp`, `us-port`) in progress | none: matching branches and `docs/port-plan` only | finish the US decomp, then write a port layer |
| Verdite3 | KF3 US `SLUS-00255` | **none exists** | none | start a decomp (decomp.wtf can import the disc and run helper agents) |
| kfiv | KF4 PS2 `SLUS-20318` | ours (`../kfiv-decomp`): the image matches byte for byte; the game code is still assembly | none | long way off |

Until a game's decomp and port layer exist, its recompiled Verdite stays the
shipping build. RecompOne goes into maintenance, not retirement.

### libverdite: the C++ core

The C# Verdite Core and the RecompOne fork are replaced by a **shared,
game-agnostic C++ library** kept as a subtree, under the same rules as now:
nothing game-specific in it, its edits in their own commits, and no change to
it may move another game. It holds:

- platform: SDL3 window and input, analog tuning, rumble, gyro, focus pause,
  crash reports, hang watchdog;
- settings and the F1 menu, Discord IPC, state beacon and command channel,
  the fuzz harness, the profiler;
- the renderer frontend and its backends ([RENDERER_PLAN.md](RENDERER_PLAN.md)).

Each game supplies an adapter: its decomp, plus "here is the camera, the map
cells, the models." KF1-KF3 share one evolving engine (TMD models, map-cell
grids, the same lighting), so the renderer interface should hold for all three.
It is first built inside Verdite1, then extracted into the subtree.

It is named **libverdite**, so that it is not confused with the C# Verdite
Core (`Voicedrew11/verdite-core`), which stays with the recompiled builds for
as long as they ship. It lives in this repo, in `libverdite/` (started
2026-10-23), until a second game uses it; then it becomes
`Voicedrew11/libverdite`. Nothing in `libverdite/` includes a `kf/` or decomp
header: the game hands in its tag, port, state and commands. The first tenant
is the agent channel; its KF1 half is `port/platform/agent.cpp`.

### Things to plan for

- **Faithfulness risk changes shape.** A recompilation runs the original
  instructions; a source port is rewritten C++ and can diverge, and
  `docs/port-notes.md` already lists deliberate deviations. Keep the recompiled
  build as an **oracle**: replay one input recording on both and compare game
  RAM (Verdite Core's `Differential.cs` is the idea). The fuzzer then also
  checks the two engines against each other.
- **Region.** The decomps are JP; Verdite2 and Verdite3 are US releases. Each
  needs its US relink adapted (as the KF2 fork does), with its text encoding
  and fonts.
- **Saves.** Players coming from a Verdite build want their saves. KF1 now
  writes the PlayStation's own save file (`BISLPS-00017KF`, the card file's
  40960 bytes, done 2026-10-24): a save taken out of a C# Verdite1 card
  (`carda.sav`) loads, and one written here loads in the C# build. The earlier
  per-slot `.kfs` files are brought in once on start. Still to do: importing
  and exporting whole cards (`verdite/memory_card.h` reads and writes them) from
  the game, for the C# builds and emulators (`.mcd`, `.mcr`).
- **Following upstream.** sushi-shi moves fast and regenerates source. Keep
  Verdite features behind the core and small hooks rather than edits spread
  through the decomp's files, the same discipline as the fork patches.
- **Agent tooling first.** The beacon, command channel, headless/turbo mode and
  fuzzer are what let an agent measure without the user, so they come before
  the visual features.
- **Language handling.** The two menu fonts share cells: the English patch draws its capitals
  over kana, so the Japanese font has no A to Z and the English one no kana. Text the players
  write (coop names) is A to Z and digits, drawn the same in either language: in Japanese the
  capitals come from the English font, its page and palette copied from the English
  `KF/COM/MIX.TIM` to a 4-bit page (x 64, y 0) and a palette row (x 128, y 0) that none of the
  disc's 436 TIMs touches (`menu_latin_font`, `MenuTextFont::Latin`; checked 2026-10-28 against
  both languages' files). So coop needs the English files: joining a room without them fails
  (`OnlineFailure::NeedsEnglish`) and starts adding them, from the translation built in or the
  download, and the title says when they are ready. A player still plays in the language chosen.
  Android, the 3DS and the web need a way to get the patch before they have coop.
- **Licensing is simpler.** The decomps are CC0; nothing from the disc ships.

## Layout

Holyland's (`../holyland`, `docs/port/README.md` there), set up 2026-10-22:

```
decomp/        submodule: Voicedrew11/kings-field-decomp (our fork of sushi-shi), pinned on `port`
patches/       Verdite's edits to the decomp's game code, one diff per copied directory
port/          platform layer, renderer, interface (port/ui/), settings, mods: ours, edited in place
libverdite/    the game-agnostic C++ library the ports share (agent channel so far): ours, knows no game
third_party/   RmlUi, FreeType, Lua, cJSON, the GLES headers and loader (kf1-enhanced's vendor/)
tools/         patches.py, from holyland
work/          (gitignored) the editable copy patches.py makes
```

- **The decomp is read-only.** Configure copies its game code (`codecs`,
  `src/{audio,cutscene,game,lib}`, `include/kf/{audio,cutscene,game,lib}`; the
  list is `KF_COPIED` in `CMakeLists.txt` and `COPIED` in `tools/patches.py`),
  applies `patches/`, and compiles the read-only copy in
  `build/<preset>/decomp_src/`. It fails if `decomp/` has local changes.
- **Game-code edits**: `python3 tools/patches.py apply`, edit `work/`,
  `python3 tools/patches.py save`, commit `patches/`.
- **The decomp's platform layer and renderer are not used.** `src/platform`,
  `src/renderer`, `include/kf/platform` and `include/kf/renderer` are replaced
  by `port/`, which is where the Vulkan renderer and the C++ core will grow.
  `port/include` comes first on the include path.
- **The pin is `7bd4567c`**, `sushi-shi/port`'s head on 2026-10-23. The first
  layout pinned `150ae354`, the commit kf1-enhanced is based on, so that it
  reproduced kf1-enhanced exactly. Upstream's changes to the platform layer
  and renderer are carried into `port/` by hand, as a 3-way merge with the old
  pin as the base (`git merge-file`). The submodule's
  `upstream` remote is sushi-shi; `python3 tools/patches.py upgrade <commit>`
  moves the pin. The decomp has no `config/symbol_addrs.txt`, so unlike
  holyland's, renames are not followed: they come up as conflicts or compile
  errors. Move the pin often and in small steps.
- **The fork is a fork** so that pinned commits survive sushi-shi's
  regenerations. It carries only upstream commits.
- kf1-enhanced's tests (`tests/`) were not carried: its CMake never built them.
  Its WebAssembly build (`web/`) was dropped.

How kf1-enhanced's tree was split (from `ac147450` against the pin): its
`src/{platform,renderer,ext}` and `include/kf/{platform,renderer,ext}` went to
`port/`, `vendor/` to `third_party/`, `mods/` and its docs as they were; its
edits to the game code became `patches/` (36 files, seven patch files, 2,081
lines). The scripts the build uses (`english_patch.py`, the layout table) were
unchanged from sushi-shi's, so the build reads them from `decomp/scripts/`.

**Checked**: the new layout's binary has the same 3,939 symbols, with the same
names, sizes and types, as kf1-enhanced's built from its own tree. Its
read-only strings differ only in the source paths and in the order two strings
were laid out. It boots as before. `patches.py apply` then `save` changes
nothing, and configure refuses an edited `decomp/`.

## Remotes

| where | remote | repo | role |
|---|---|---|---|
| this repo | `origin` | Voicedrew11/verdite1 | `decomp` (this branch) |
| this repo | `kf1-enhanced` | acranon/kf1-enhanced | where `port/` came from; read for later changes |
| `decomp/` | `origin` | Voicedrew11/kings-field-decomp | the fork the submodule pins |
| `decomp/` | `upstream` | sushi-shi/kings-field-decomp | what the fork follows (`port`) |

At the branch point `enhanced` was 23 commits ahead of `sushi-shi/port` and 37
behind it. Nothing goes upstream to either: no pull requests, no issues.

## Build and run (Linux)

SDL3 is not a system package here; the flake's dev shell supplies the
toolchain and the English delta. A flake does not see submodule files, so it
fetches the decomp's scripts from the fork at the pin; **moving the pin means
updating the `rev` and `hash` in `flake.nix` too**
(`nix flake prefetch github:Voicedrew11/kings-field-decomp/<rev>`).

```bash
git submodule update --init decomp
nix develop -c cmake --preset linux
nix develop -c cmake --build --preset linux
```

The binary takes the disc and keeps extracted files under `--data`:
`--disc <cue|bin|iso|chd>`, `--english-patch <ppf|rar>`, `--language ja|en`,
`--saves DIR`, `--skip-intro`, `--extract-only`. The disc is the one
`main` uses, `../verdite1/disc/KingsField1.cue`; it is already the English
v1.0 image (extraction verified 428 English files), so it went to `data/en`:

```bash
mkdir -p data && nix develop -c build/linux/verdite1 \
  --disc ../verdite1/disc/KingsField1.cue --extract-to data/en --extract-only
```

Run with `scripts/run-linux.sh`, not inside `nix develop`: nix's libglvnd
does not see Fedora's Mesa ("Could not get EGL display"), so the script points
`__EGL_VENDOR_LIBRARY_DIRS` at `/usr/share/glvnd/egl_vendor.d` and puts
`/usr/lib64` on the library path. With that it booted (2026-10-22): 960x720
target, overlay ready, "Starting King's Field (English v1.0)". User files go
to `~/.local/share/Verdite/Verdite1/`. The `offscreen` SDL driver finds no
EGL device even so, so there is no headless run yet.

Without `--data` or `--disc` the game takes the release path, as on Windows:
game files in `data/ja` and `data/en` beside the game, or under the user folder when that
folder cannot be written. An AppImage always uses the user folder, since it is one file often
left in Downloads, and moves a `data` from beside it (from `$APPIMAGE`, not the mount) there, or
keeps using it when the move fails (another drive); otherwise a `.cue`, `.bin`, `.iso` or `.chd` beside the game
is copied there once, otherwise a file dialog asks for one.

English is added on its own when only the Japanese files are there (any start but `--language
ja`): from the translation built in, if any, or else the translator's archive downloaded from the
Internet Archive (6 MB, checked against its SHA-256), its PPF applied and the result checked as
English v1.0, written as `en` beside `ja` in the library (made if missing). It is fetched once. When
the download fails the game starts in Japanese; in the release flow, the dialog then offers the
patch file. Checked 2026-10-27 from the user's Japanese disc: the built-in delta, `--english-patch`
with the archive (also under ASan and UBSan) and the download each give a tree byte-identical to
`data/en`; offline, the game starts in Japanese. Nothing from the translation is in the repository
or a release build: the translator's release has no licence.

A `.chd` is read through libverdite's `verdite/disc_image.h` (libchdr, vendored in
`third_party/libchdr`), which hands the importer the same bytes as the `.bin`, so the checks, the
English patch and the extracted folders are unchanged. Checked 2026-10-24: `chdman createcd` of
`KingsField1.cue` (one `MODE2_RAW` track, 12,916 frames, 7.4 MB, 98.6% of hunks LZMA) extracts
the same 428 files as the `.bin`, 0.3 s slower. chdman 0.289 writes, for some tiny images, a map
that fails its own CRC in chdman and libchdr alike (`tools/make_disc_fixtures.py` avoids those
sizes); such a CHD fails `chdman verify` too. For the 3DS, libchdr's `CHDR_LOWRAM_TARGET` is to be
measured once a build runs there.

## Releases

The packages (AppImage, Windows zip and installer, APK), the tag as the version, cutting a release,
previews and the update notice are in [PACKAGING.md](PACKAGING.md).

## Driving the game

For an agent or a script, without a person or a screen:

- **`--headless`**: SDL's dummy video and audio drivers and the null backend;
  the renderer keeps its state (texture store, target size) but draws nothing, the
  overlay loads settings and mods without the interface, frame smoothing is off.
  Runs inside `nix develop`, since nothing needs the host's EGL.
- **`--turbo`**: the game clock jumps to each wait's deadline instead of
  sleeping, so the game runs as fast as the CPU allows: about 100 game seconds
  per second headless (1,400 frames a second). Sound follows the game clock.
  With a window it also works, and draws every game frame.
- **`KF_AGENT=1`**: the beacon, `[KF1-AGENT] {...}` on stdout about once a
  real second: `context` (opening, gameplay, menu, scripted), `inGame`,
  `clockMs` (game clock), `frames`, and in game `hp`, `maxHp`, `mp`, `maxMp`,
  `area` (floor 1-5), `level`, `gold`, `pos` (camera position), `pitch`, `yaw`.
  The names follow `main`'s beacon.
- **`KF_SHELL=1`** (or a port): the command channel on `127.0.0.1:27901`, one
  request a line, one JSON line back, run on the game thread at the next host
  poll (a reply times out after 5 s if the game is not polling). `help`,
  `state`, `press <button>[+<button>...] [holdMs]` (the game's buttons: up,
  down, left, right, strafe_left, strafe_right, look_up, look_down, attack,
  magic, confirm, back, start, select; held for game-clock milliseconds, so a
  hold means the same under turbo), `release`, `quit`. In a menu, `menu` (the
  rows on screen: widget, row, box in game pixels, cursor, input), `point <x>
  <y>` and `click <x> <y>` / `click right` drive the mouse on the menus.

```bash
KF_AGENT=1 KF_SHELL=1 nix develop -c build/linux/verdite1 --data data/en \
  --saves /tmp/kf-saves --headless --turbo --skip-intro
```

`KF_TEST_STICK=<lx>,<ly>,<rx>,<ry>` holds the gamepad's sticks (-1..1, right
and down positive) with no pad connected. Checked 2026-10-23 from `--skip-intro`,
at 15 updates a second: the right stick full right turns 28 an update (the
D-pad's rate), half right 8.5 (the curve predicts 8.45), full down pitches 10 an
update (L2/R2's limit); the left stick forward walks about 181 an update, and
centred sticks move nothing.

`KF_TEST_INPUT=<poll>:<action>:<polls>,...` holds an action from that read of the buttons for that
many reads: `up`, `down`, `left`, `right`, `confirm`, `back`, `inventory`, and `run` and `map`
(`full_map`), which only mods read, and `weapon`, `spell`, `next`, `previous`, `use` (the quick slots'). `0:run:100000000` holds run throughout; checked 2026-10-31 with a run mod, since removed,
the player walks 1.58 times as far in 1.5 seconds from the start.

`KF_TEST_NO_PAUSE=1` keeps the game running while its window is unfocused, which it otherwise
pauses: for two windows on one machine in an online room, so each shows the other moving.

`KF_TEST_CRASH=fault|abort|soft|hang@<gameplay polls>` crashes the game once on purpose,
to check crash reports ([CRASH_REPORTS.md](CRASH_REPORTS.md)).

`KF_TEST_BACKGROUND=<polls>` sends Android's "going to the background" event once,
on any platform: the renderer drops its surface and makes it again at the next
present ([ANDROID_PLAN.md](ANDROID_PLAN.md) B2).

`KF_TEST_NO_HOSTING=1` refuses hosting as Android does, so the rule and its menu can be tried on the
desktop ([COOP_PLAN.md](COOP_PLAN.md), "Fixed").

`--skip-intro` starts a new game straight away (area 1, HP 30/30, at
(31000, -11500, 4000)). Checked 2026-10-23: `press up 5000` walks to z 22302,
`press right 1000` turns, `quit` exits. Use a separate `--saves` folder; the
settings file is the player's, and is saved on exit.

Also `actors` (the awake actors on the floor: slot, definition, action, HP, position and the
player each goes after, 0 for this one, else the online id) and `move <cell_x> <cell_z>` (puts the
player on a cell of this floor at the next update, as the fuzzer's goto does), and `players` (the
other players in the online room on this floor, as drawn: id, cell position, feet height, attack
phase, stride), `give <item> <count>` (changes the pack, item 255 the purse, at the next update, as
a pickup or use would) and `coop` (the coop session: role, whether its world is in play, the pack,
purse, what this player and the others wear, the pickup feed's lines, floor and cell, and whether
this machine runs its floor, draws another's or waits for the host's order), `warp <floor>` (changes
floor as a warp does, onto the first open cell, at the next update) and `object <slot> [take]` (an
object slot's id on this floor, 255 for none; `take` empties it as a pickup does) ([COOP_PLAN.md](COOP_PLAN.md),
"Floor ownership"). `hit <slot> [aim]` strikes an actor as the sword does at full charge, or aims a
spell at it, and `effects` lists the effects in flight, this machine's and those it draws from the
floor's owner; `coop` also counts the swings and hits this player felt from other machines
([COOP_PLAN.md](COOP_PLAN.md), "Hits across machines"). `hurt <hp>` takes HP at the next update as
poison does, dying at 0, and `coop` also says whether this player is down, whose eyes it sees
through, whether it is in a fight and how many times the party went back to its last save; `move`,
`warp` and `hurt` are refused while down ([COOP_PLAN.md](COOP_PLAN.md), "Death"). `cast` launches
a Fire Ball as the magic button does, without its cost; `effects` also names this player's spells
(`player`) and the other players' it draws (`another player`), and `coop` counts the knight's
sounds this player made (`soundsMade`) and the others' it played (`soundsHeard`), in
`kf::OnlineSound`'s order ([COOP_PLAN.md](COOP_PLAN.md), "Other players' spells and sounds").
`title` reads the title menu as English text (whether it is up, the page's heading, code, note and
rows) and `title type <digits>` types a room code on its join page ([COOP_PLAN.md](COOP_PLAN.md),
"The title menu").
`KF_TEST_WORLD_RUNS_WHILE_HELD=1` keeps the world running in menus and scripted loops as it does
in an online room ([COOP_PLAN.md](COOP_PLAN.md), "The spikes").

Not yet: `main`'s `peek`/`poke`/`dump` (there is no guest RAM; the decomp's
named globals take their place, command by command), `stick`, `view`.

## Fuzzing

`scripts/fuzz.py` plays the game many times at once, headless and seeded, and sorts what
went wrong by where it went wrong: `main`'s fuzzer (2026-10-21), carried 2026-10-25. The
plan and what comes next are [FUZZING_PLAN.md](FUZZING_PLAN.md).

```bash
nix develop -c cmake --build --preset linux        # fuzz.py refuses a stale build
python3 scripts/fuzz.py --runs 36                  # half the CPUs at a time, 20 game minutes each
python3 scripts/fuzz.py --budget 3600 --mix --vary # an hour of seeds, each started and set up differently
python3 scripts/fuzz.py --replay fuzz/runs/000117 [--windowed]
python3 scripts/fuzz.py --check-determinism --runs 6
python3 scripts/fuzz.py --compare-setting          # every visual setting must leave play unchanged
python3 scripts/fuzz.py --minimise fuzz/runs/000117
python3 scripts/fuzz.py --preset fuzz --runs 12    # under ASan, UBSan and checked containers
python3 scripts/fuzz.py --targets --seconds 600    # the libFuzzer targets (fuzz preset)
python3 scripts/fuzz.py --preset fuzz --call 6000  # random in-range calls through kf.call; invariants off, a frame reached in a call is a finding
python3 scripts/fuzz.py --preset fuzz --hook 10   # answers every kf.hook point as a mod might: arguments changed, functions replaced; invariants off
python3 scripts/fuzz.py --preset fuzz --content 6 # a mod adds items, kinds and floors, 6 of them mutants of the disc's; invariants off
python3 scripts/fuzz.py --preset fuzz --raw 3000   # random in-range writes through kf.raw; invariants off
```

Every flag is in `python3 scripts/fuzz.py --help`; the switches they set, `KF_FUZZ_*` and
`KF_TRACE`, are in `port/include/kf/platform/fuzz.h`. It writes `fuzz/report.md` and
`report.json` (gitignored): outcome counts, a heading per signature with its seeds, the
command that reruns it and the one that replays it, and the floors, cells and items the runs
reached.

- **The pieces.** libverdite's `verdite/fuzz.h` is the policy (weighted presses held for a
  while, a release between them so each is an edge, a menu table, escape presses when no update
  comes), the macros, the invariants, the recording and the `[KF1-FUZZ] {...}` lines;
  `verdite/state_trace.h` hashes named state per update and compares two traces. KF1's half,
  `port/platform/fuzz.cpp`, is tables: the presses (main's weights, in 60 Hz ticks), the macros,
  the invariants and the trace regions. Game-code patches: `random_seed` and `random_peek`
  (`src/lib/random.cpp`), `host_between_updates()` in the main loop, and
  `host_allows_power_off()` in the system menu's Quit.
- **A run** is `verdite1 --headless --turbo --skip-intro` with `KF_FUZZ=<seed>` in its own
  directory under `fuzz/runs/`, with its own saves folder and its own user folder
  (`XDG_DATA_HOME`), so settings, crash reports and mods are the run's, not the player's. The
  seed seeds the policy and the game's `rand`. It is **crash** (a signal, an assertion or a
  sanitizer report; the signature is the crash report's top frames), **fail** (`host_fail`),
  **violation**, **timeout** or **ok**.
- **Macros**, a few per ten thousand updates, run between updates: `warp <floor>`
  (`player_warp_change_floor`, then a move to an open cell two updates later, since the warp
  keeps the cell), `goto <x> <z>` (an open cell from the automap's snapshot: floor with four
  floor neighbours; floor 5 by its own teleport, the others by moving the player as it does,
  since only floor 5 has `CHR<variant>.MIM`), `save` and `load` (the quick save, through
  `host_take_quick_request`), and, at the start, `kit` and `strong`. A run whose position has
  not moved for 600 updates is moved to an open cell.
- **Invariants**, between updates, resting 60 updates after a death, a floor change or a warp:
  `vitals` (HP and MP within their maxima, the maxima within 9999 and 999), `progress` (floor 1-5,
  highest floor at least the current, level non-zero), `position` (inside the grid), `cell`
  (`motion_state.map_cell` is the cell of the position), `in-rock` (the player's cell is not
  `KF_MAP_CELL_BLOCKED`), `items` (counts at most 99, the unused ids 0), `equipment`, `actors`
  and `effects` (every record pointer null or inside its table; each live actor's definition and
  tile in range), and `stall` (an update within 6000 ticks).
- **Exact replay.** Under turbo the game clock moves only with the game's waits and the game
  thread does all the work, so a run is a function of its seed. Checked 2026-10-25: seed 7 run
  twice, and its recording replayed, gave equal traces in every region for all 4,147 updates. So
  `--replay` reproduces a finding exactly, and `--minimise` cuts its recording down by delta
  debugging. A recording replays the build that made it; one made before a change to the game
  or the fuzzer may not.
- **Speed**: 48 runs of 72,000 ticks (16 game hours) took 307 s eight at a time
  (2026-10-25), about 1,400 ticks (300 updates) a second each.

**The system menu's Quit is answered No** under the fuzzer: Yes shows the power-off screen,
`menu_system_panel`'s loop that draws until the console is switched off, with no pad read and no
way back (the original's design). Seed 104 sat there for the rest of its run (a `stall`, its
stack taken with gdb from the exact replay, 2026-10-25). `main` found the same on its load screen.
The decline is a `note`, `quit-declined`.

**What it found** (2026-10-25):

- Only the fuzzer's own mistakes so far, each fixed: a `goto` by the same-floor teleport on floor
  1 failed on `B1/CHR0.MIM` (that teleport is floor 5's); a quick save between a floor warp and
  the move to an open cell saved the player in rock (`in-rock` after the load, seed 100 of
  `--mix --vary`).
- 48 runs of `--mix --vary` reached all five floors, 7,844 cells (floor 1: 2,016, 2: 1,550,
  3: 1,299, 4: 1,086, 5: 1,893) and 69 kinds of item; `main`'s first 12 barely left floor 1.
- The libFuzzer targets ran three minutes each under ASan, UBSan and `_GLIBCXX_ASSERTIONS`
  without a finding: `memory_card` (seeded with the C# build's `carda.sav`), `save_card` (with
  a quick save the fuzzer wrote), `disc_image` (the made-up test discs) and the decomp's own
  `codecs`.

## What changes in kind

- **No recompiler.** The game is native C/C++ from the decomp. Everything on
  `main` that exists to watch or replace recompiled MIPS (the `Literal` draw
  routines, the retained scene, the GPU census, VBlank and loop pacing, the
  dozens of probes, `PictureDepth`, `RetainedMap`, the fork patches) has no
  counterpart and is not carried.
- **No C#.** Verdite Core and the C# patches cannot be linked in. A feature
  is ported by re-implementing it against the decomp's named functions and
  globals. Hooks become plain calls at the right place in the source.
- **Mods are Lua** (`docs/MODDING.md`), not C# runtime mods. A Verdite debug
  tool that only reads and writes game state can be a Lua mod instead of code.
- **Settings are kf1-enhanced's** `settings.json` and F1 overlay, not `KF1_*`
  variables. Ported features add settings there; env switches only for
  diagnostics.

## Feature inventory

From `main`'s `docs/ENV_VARS.md` and `patches/`, against `enhanced` at the
branch point.

### Already in kf1-enhanced (compare, do not port)

| Verdite1 | kf1-enhanced | to check |
|---|---|---|
| widescreen, HUD/menu/tints widened, cull cone | aspect setting | the widened cull, tints at the edge. HUD at the screen edges done (2026-10-24): Display > *HUD at edges* (`display.hud_at_edges`, on; off in Classic mode, dimmed at 4:3). `render_hud_sprites` and `render_hud_models` draw each record moved out by the widescreen columns, left of X 160 to the left and right of it to the right, by X and not the middle because the gauges change width; the records are not touched, so nothing needs putting back. At 16:9 (54 columns) the gauges land at -23, the attack/magic gauges at 75, the panels at -44 and 40, the compass dial at 323 and its needle at 340, as main's RAM dump had them. Not judged by eye. The menu's background tiled into the margin done (2026-10-24), as main's `Widescreen.BeforeMenuPresent`: `menu_enqueue_background` also submits each of its four 160 x 120 quads 320 columns left and right (and further while a copy still reaches the margin), skipping copies wholly outside the picture; at 4:3 and in Classic mode there are no columns and nothing changes. Every page's background goes through it, where main had to find four routines. Probed at 16:9 (54 columns): two copies a side, at X -160..0 and 320..480. Not judged by eye |
| frame pacing, view/model/HUD smoothing | frame smoothing | carried on Vulkan: models, poses, the arm, HUD bars, item display, compass (`RENDERER_PLAN.md`) |
| no dither, true colour, perspective, sub-pixel | `true_color`, `perspective`, `subpixel` | |
| Z-buffer | `depth_buffer` | |
| AO, per-pixel lighting | dynamic lights, AO, shadows, flame glow | different designs: judge, do not merge blindly. AO and the game's lighting per pixel are done on Vulkan (`RENDERER_PLAN.md`); dynamic lights, shadows and glow were drawn only by GL and are not drawn yet |
| mouse look, free look | mouse look, `look_limit` | |
| English translation | language switch, ppf/rar import | fetched at start from the Japanese files (2026-10-27, "Build and run (Linux)"). Coop needs it, for the players' names ("Language handling"). Not yet: a LANGUAGE row in the game's menu; 3DS and the web have no curl or bsdtar, so they cannot download or open the `.rar` |
| keyboard layout | controls | done (2026-11-21): rebinding in F1 > Settings > Controls; see "Control bindings" below |
| settings UI (Verdite Core) | F1 overlay | the settings in the game's own menu done (2026-10-26), as Verdite2's and Verdite3's PORT SETTINGS: see "The settings page in the game's menu" below |

### Missing: port

| Verdite1 | where on `main` | notes |
|---|---|---|
| Discord Rich Presence, 41 place names | `DiscordIpc.cs`, `DiscordPresence.cs`, `DiscordPlaces.cs` | done (2026-10-23): `verdite/discord.h` and `verdite/places.h` in libverdite, the text and place table in `port/ext/discord.cpp`; the walkable cells come from the automap snapshot, the menu, shop and save screens from `kf/platform/screen.h`; no "Loading", which was guessed from a stalled tick |
| render distance + fade, models past the game's reach | `RenderDistance.cs`, `CullCone.cs` | the decomp's stencil/cell loop can be widened directly |
| distance fog, anisotropic, mipmaps, enhance distance | `KF1_FOG`, `KF1_ANISO`, `KF1_MIPMAPS`, `KF1_ENHANCEDIST` | done on Vulkan (2026-10-23, `RENDERER_PLAN.md`); enhanced distance leaves dynamic lights alone |
| analog tuning: curves, deadzones, ease, accel, tank, inverts | `Analog.cs` | done (2026-10-23): the shaping in libverdite (`verdite/stick.h`), the options and per-axis state in `port/platform/analog.cpp`, and a line in each of the player update's four velocity branches asking it for the velocity (`host_analog_velocity`), so nothing is pre-loaded to steer the game's own branch; centred, the D-pad's branches run. Twin stick by default; off in Classic mode. Not carried: `AnalogProbe` |
| pad layout `jp`/`west` | `PadLayout.cs` | done (2026-10-23): two face-button tables, chosen by `controls.pad_layout` (West by default); only the gamepad's bindings change, so the keyboard, mouse and agent need no subtraction. Since 2026-11-21 the tables are in `port/platform/bindings.cpp` and set only the face buttons' defaults: pad actions the player changed keep their lists, and the unchanged ones follow the layout ("Control bindings" below) |
| mouse on the menus | Verdite2's `patches/MenuMouse.cs` (KF2; KF1's main had none) | done (2026-10-25): `verdite/menu_pointer.h` in libverdite (game-agnostic, unit-tested), `port/platform/menu_pointer.cpp` (SDL to game pixels, the presses into `host_read_buttons`), Controls > *Mouse in menus* (`controls.menu_pointer`, on, kept in Classic mode as mouse look is). See "The mouse on the menus" below |
| quick slots | Holyland's `game/hands.c` | done (2026-12-21): see "Quick slots" below |
| HUD fade | Holyland's `port/platform/hud_fade.c`, Citadel, Zeptar | done (2027-01-01): see "HUD fade" below |
| reload on death | Verdite2's `AutoReload.cs`, Verdite3's `patches/AutoReload.cs` | done (2026-11-06): see "Reload on death" below |
| enemy turn speed | Verdite2's `EnemyTurn.cs` (KF2, `81c02db` there) | done (2026-10-23), reworked for KF1: its enemies already turn 60-80 a tick (32, 48 and 10 for a few) against the D-pad's 28, so the turn rate alone was not what let a player circle them; the pursuit re-aims at the player on only one update in eight, and a retreat only as it starts. Gameplay > *Enemy turn speed* (x1-x4, x1.5 by default, x1 in Classic mode, `gameplay.enemy_turn`; since 2026-10-26 the Fixed mode beside the default Automatic, "Automatic enemy turn" below) multiplies the turn of a pursuit or a retreat, not a wander or the way home; above x1 the enemy keeps the player in sight (no setting since 2026-11-03), re-aiming both every update, the random draw kept so the sequence is the game's. Staged on floor 1 (an enemy of turn 80 put 2,500 ahead, the player strafing round it at 180 a tick, three runs each): at x1 it lost the player in every run and wandered off, with 4-5 melee attacks; at x1.5 with tracking it stayed at about 2,550 and started 8-10, at x2 7-15; x1.5 without tracking lost the player too. Not carried: V2's tracking while standing, since a KF1 enemy near the player is pursuing, not standing |
| rumble, gyro aim | Verdite Core `Rumble.cs`, `GyroAim.cs` | SDL3 has both |
| debug: flight, noclip, god mode, infinite MP, peaceful, speed, warp, editors | `Menu/`, `Warp.cs` | done as `mods/debug` (Lua), on a par with Verdite3's `mods/kf3debug` (2026-11-04) |
| minimap and full floor map | the host's map, moved into a mod | done as `mods/map` (2026-10-31), dropped 2026-11-02, back as `mods/automap` (2026-12-07, issues #20 and #27): the same drawing on API 2.0, its settings the mod's `mod.json` menu (so they show in F1, the title's MODS page and the pause menu), opened doors drawn green. A new id, as a player's old `map` copy was set aside and `map` is in the `.examples` list, which would keep the new one from being offered. On by default, held in Classic mode, paused in coop as every mod is |
| message text (dialogue pictures as glyph text) | `Text/` | may be moot if the decomp's English resources are text already |
| crash reports, hang watchdog, focus pause | Verdite Core | crash reports done (2026-10-24, [CRASH_REPORTS.md](CRASH_REPORTS.md)): `verdite/crash.h` in libverdite, the stack named by a helper process with cpptrace, KF1's sections (player, the actor being updated, the last effect, settings), the last 64 events and copies of the saves from `port/platform/crash.cpp`. The crash window, the hang watchdog and Android's share sheet 2026-11-05. Not yet: focus pause |
| report an issue: a zip of the facts and the issue form filled in | holyland's `port/report/` | done (2026-12-18, [PROBLEM_REPORTS.md](PROBLEM_REPORTS.md)): the F1 menu's Report page; `verdite/problem_report.h`, `verdite/zip_archive.h` and `verdite/pc_facts.h` in libverdite, KF1's facts, state, picture and saves in `port/ext/`. Not yet: the launcher's "Report the problem", phones |
| modding API (Verdite's C# runtime mods) | Verdite Core | done (2026-11-02): Lua API 1.0, [MODDING.md](MODDING.md#api-10): whole game reachable, sandboxed, host in libverdite |
| state beacon + command channel (port 27901) | `AgentBeacon.cs`, `AgentServer.cs` | what lets an agent drive and measure the game |
| fuzzer: seeded headless turbo play, invariants, report | `Fuzz.cs`, `scripts/fuzz.py` | done (2026-10-25, "Fuzzing" above): `verdite/fuzz.h` and `verdite/state_trace.h` in libverdite, KF1's tables in `port/platform/fuzz.cpp`, exact replay, a state trace, the `fuzz` preset and libFuzzer targets ([FUZZING_PLAN.md](FUZZING_PLAN.md)) |
| frame profiler | Verdite Core | |

### Not carried

Everything that measures or replaces recompiled code: `Literal`, `GpuWorld`,
`Retained*`, `*Probe`, `*Census`, `VBlankPacing`, `OpenPacing`, `LoopPacing`,
`FramelessWaits`, `PictureDepth`, `PacketMatch`, `ProfilerKnown`, `Prejit`.

## The mouse on the menus

Done 2026-10-25. Point at a menu row and the game's own cursor goes there (the
`selection_cursor` sprite in a window or prompt, the selected tile in a list);
click it to confirm; right click, or a click more than 8 game pixels clear of
every row, backs out; the wheel steps the cursor. While the button is held on a
window row or a prompt choice, it is drawn with the game's confirmed background.

KF2's version (`patches/MenuMouse.cs` on `main`'s history) met each widget from
outside: a stepper's return value, a descriptor's bytes, a synthetic Up into the
pad read for the prompt whose cursor lives in a register. With the source, the
game says what it draws instead:

- **The drawing names the rows.** `menu_draw_window`, `menu_list_render` and
  `menu_draw_two_option` call `host_menu_widget` and then `host_menu_row` for
  each row, with the box the row's sprite covers. A frame's rows become the
  ones the pointer is tested against when `host_present_frame` shows it; a
  frame with none (play, a message page) ends any press.
- **The widget drawn last takes input**, as a prompt is drawn over the list or
  window it asks about. A loop asks for its own widget kind, so a list's loop
  does not take a row from the prompt it just closed.
- **Hover is the one per-loop line**: an `else if` after each loop's Back arm
  moves its cursor (seven windows, three prompts), and `menu_list_handle_navigation`
  does it for all seven lists. Only a move or a press takes the cursor, so a
  resting mouse never takes it back from the keyboard.
- **Confirm, Back and the wheel are pad presses** in `host_read_buttons`, so each
  loop's own arm runs: its sound, "confirming Return cancels", the screens with
  no cancel, "any button" panels. A click's Confirm waits until the cursor is
  drawn on the clicked row (up to three frames), so a click that arrives with
  its move cannot confirm the row the cursor was on. Each press is one read, and
  never two reads in a row, since the loops detect edges.
- The left click still sends Attack, so a message page or the status panel
  advances on a click as before.

Touch is the same pointer with no hover: a finger landing on a row takes the
cursor, sliding moves it, lifting on the row it landed on confirms, and a tap
clear of the rows backs out. SDL's mouse events made from touches are ignored
here; the touch controls feed `MenuPointer` themselves (`ANDROID_PLAN.md`, C).

Driven through the command channel (`menu`, `point`, `click`): the root menu,
Status and out, Use Item and its Use/Cancel prompt, Equipment and the weapon
list, a click clear of the list, one within the margin, right clicks out to play.
The window-to-game conversion (the letterbox, the widescreen columns, the pixel
density) is not exercised by that and is the user's to judge in play.

## Control bindings

Done 2026-11-21. F1 > Settings > Controls ends with two sections, *Keyboard and mouse* and
*Gamepad buttons*, each listing the 26 actions with their controls, up to four a group, and a
row that resets the group. A control is added by [+] and pressing it, and removed from its
chip's popup.

- **Changes over defaults.** `controls.bindings` in `settings.json` holds only the actions the
  player changed, `keys` and `pad` each mapping an action's name (the mods' names) to its
  controls; `[]` is a deliberate none, and an absent action has its default. A changed list takes
  its controls from the unchanged actions' defaults, so the taking leaves no trace in the file
  and undoes itself when the taker is reset. The pad's defaults follow `controls.pad_layout`, so
  switching PAD BUTTONS moves the unchanged face buttons and keeps every changed list. The data,
  the resolve and the names are `kf/platform/bindings.h` (kf_support, no SDL in the header,
  unit-tested); the rows are `port/ext/binding_rows.cpp`, the capture
  `port/ext/binding_overlay.cpp`. Loading bounds-checks every entry once and logs what it leaves
  out; a list with entries but none usable keeps its default, so a typo does not unbind, and so
  does one whose every control an earlier action's list also has.
- **One-word names**, readable as one agent argument and joinable with ",": letters by their US
  place ("Q" is the key there on any layout, as the game binds letters by scancode), other keys
  from SDL's static scancode names with spaces dropped ("LeftShift", "KeypadComma"), "MouseLeft"
  to "MouseX2", and PlayStation names for the pad ("Square", "R2", "DpadUp"). Reading ignores
  case and spaces. `SDL_GetKeyFromName` and `SDL_GetKeyName` are never used for names, since they
  go through the current keymap; only the chips' labels use the keymap, so a stored "Q" shows as A
  on AZERTY.
- **Fixed and reserved.** Escape and Android's Back stay on Pause / back, and the left stick's
  four directions on walking and turning; they are bound first and have no bindable name. Escape
  is the capture's cancel and the overlay's close, so it could never be captured back, and keeps a
  way out on the keyboard. F1, F11 and Alt+Enter stay the overlay's and fullscreen's; Guide is not
  bindable. A note row on the page names the reserved keys.
- **Room proved at build time.** Six fixed bindings plus 2 groups × 26 actions × 4 controls is
  214, within the input table's 224 (a `static_assert` in `bindings.cpp`). A new table replaces
  the old in one step (`input_set_bindings`): a control held through the change stays held only
  if it keeps its action, so a key held while rebinding neither sticks nor presses its new action.
- **Capture.** Keys rows take a key down (not a repeat), normalised as the game matches it, or a
  mouse button 1-5; a lone modifier binds on its release, so Alt+Enter still toggles fullscreen
  and binds nothing. Pad rows take a button other than Guide, or L2 or R2 crossing 16000. Escape,
  F1, closing the overlay, focus loss, a row no longer drawn, and 5 s with nothing pressed all
  cancel. Pad navigation is off while a capture waits and until the captured button is released
  (2 s at most), so the press that binds does not also activate a widget.
- **Warnings, not refusals.** Nothing a player sets is refused for leaving no way round the menus;
  instead the row shows a warning while it applies (nothing on the keyboard that confirms on the
  title's name pages, no key for the menu, no pad button to confirm, back out or open the menu).
  Reset and Escape are always there.
- **No new option kind in libverdite.** Each binding row is a Status row whose value is its text
  ("Space,MouseLeft" or "none"), and the port's `option_change` sets binding ids from that text
  before anything else. So Android shows the pad rows read-only and truthfully (its Reset works),
  the agent and `scripts/smoke.py` can read and set every row
  (`option controls.bindings.pad.attack Square,R2`), and no frontend's switch over the kinds
  changes.

Mods' `kf.key_*` hotkeys are by scancode and are not checked against the bindings
([MODDING.md](MODDING.md)).

## The settings page in the game's menu

Done 2026-10-26. PORT SETTINGS, a row in the top menu between Config and Return (where the user asked
for it; first under System), opens pages of the port's settings drawn with the menu's own boxes,
cursor, font and sounds, as Verdite2's and Verdite3's PORT SETTINGS. Laid out as the CONFIG
panel: the title box at (12, 19) with the page number at its right end, rows from (26, 41) 22
apart, each label in a row box and its value centred in an option box at X 180, stretched to
110 and lit on the cursor's row; no detail panel on the right.

- **One model.** `verdite/menu_settings.h` in libverdite (unit-tested) is one more view of the
  option table: rows are option ids, it keeps the cursor, the page and the visit's changes, and
  holds no text. KF1's pages, labels and values are `port/ext/settings_page.cpp`; the loop and the
  drawing are a patch (`menu_settings_panel` in `work/src/game/menu_settings.cpp`).
- **What is on it** (2026-11-03, Verdite2's rule): a row is there when a player would choose it for
  their hardware or taste, not because the port has a switch, and what can be inferred is not asked.
  Technical names where one exists.

  | page | rows |
  |---|---|
  | DISPLAY | FULLSCREEN, RESOLUTION, ASPECT, HUD AT EDGES, FRAME RATE, ANTIALIASING, CLASSIC MODE, RUN SETUP |
  | GRAPHICS | WIGGLE, TRUE COLOUR, FILTER, ANISO, PER PIXEL LIGHT, AO, FOG, FAR WALLS |
  | CONTROLS | CONTROLS, PAD BUTTONS, INVERT CAMERA, HEAD BOB, STICK SENS, ENEMY TURN |
  | GAMEPLAY | ON DEATH, HIT FLASH, DEATH FADE |
  | SOUND | VOLUME |

  Left off the page for now (2026-11-05), kept in the overlay: tick rate (15; a host still sets the
  room's), auto keys, item text, dynamic light (with its shadows) and flame glow. GAMEPLAY came back
  (2026-11-16) with HIT FLASH and DEATH FADE, and ON DEATH moved there from CONTROLS. With them gone the
  WORLD and GAMEPLAY pages had too little to stand alone: FOG and DETAILED MAP (FAR WALLS since 2026-12-07, as players took it for the automap) joined GRAPHICS,
  CLASSIC MODE joined DISPLAY. ENEMY TURN is on CONTROLS, as its Auto follows the turn speed.
  CONTROLS steps 2D, 2D ACCEL and 3D, Verdite2's; D-pad is the overlay's alone.

  In a coop world a MULTIPLAYER row of its own sits under PORT SETTINGS, with its own pages
  ([COOP_PLAN.md](COOP_PLAN.md), "Multiplayer settings").
- **One row per decision.** `port/ext/setting_rows.h` reads and writes several saved keys as one
  choice, for the page, the overlay and Android alike: ANISO (mipmaps, anisotropy), AO (on, quality),
  DYNAMIC LIGHT (lights, shadows), CONTROLS (analog, stick mode, acceleration), ENEMY TURN (auto, speed),
  WIGGLE and, in Fine tuning, Look response. The keys stay, so no file is converted;
  `settings_tidy` settles an old file's mixtures at load. Smoothing has no row: FRAME RATE carries it,
  and Unlimited turns VSync off.
- **The bug fixes are not a choice** (2026-11-04): the ceiling fall and the sound panning are on, with
  Classic mode the one thing that turns them off. A settings file's old `fix_*` keys are ignored, so a
  player who had turned them off is not left without a way back.
- **Gone, not asked** (2026-11-03): Mouse in menus (on), Left stick moves and Right stick looks (on
  with analog), Walls block light (on), Enemies keep you in sight (above x1), the light, glow, shadow
  and occlusion strengths (100, 100, 70, 100). Their keys are no longer read, so a saved
  `analog.move: false` cannot leave a stick dead with no row to bring it back. Overlay and Android
  only: Depth buffer, Enhanced distance, Show FPS and the stick's Fine tuning.
- **It fits.** At start, `[settings page] check: N rows, M problem(s)` measures each label (120 pixels)
  and value (94) in both languages with the menu's own widths, counts rows (8 a page), and reports a
  character the font lacks. The font has no `.` or `-`, so STICK SENS writes Verdite2's stops (X1/2 to X3) in
  halves and quarters, ENEMY TURN has whole steps, and a quarter step from the overlay reads CUSTOM. A custom stick pair is put back
  on discard by the page itself, as no row value holds it.
- **RUN SETUP** is an action row: Right or Confirm presses it, after putting back what is staged.
- **Pad.** Up/Down the row, Left/Right or Confirm the value (round its ends), L1/R1 the page,
  Back leaves; with changes it asks SAVE CHANGES or DISCARD first, and Back there returns to the
  page. A dimmed row (Classic mode, or needing another setting on) refuses with the cancel sound.
- **Staged.** Steps apply live; while they differ from what the page opened with, settings.json is
  not written. Discard, or quitting with the page open, puts them back. Measured headless through
  the command channel (2026-10-26): ASPECT stepped 4:3 to 16:9 and saved held 16:9 in the file;
  stepped again and discarded went back to 16:9; stepped and quit with the page open left 4:3 in
  the file, and nothing was written while staged.
- **The text is the menu font's own, re-cut.** KF1's label font is not an alphabet the way
  KF2's and KF3's are: the English translation's font page holds the 26 individual capitals among
  its word pieces (one per 14 x 12 cell, the ones LANGUAGE is spelled with), and the Japanese
  one kana (hiragana from 0x40, katakana from 0x00, ー at 0x2d). `menu_spell` turns text into those
  codes and `menu_draw_text` draws them at their own widths (each capital's ink measured off the
font page, 2 pixels apart; kana 13 apart),
  with digits and '/' from the number font, so a row is not held to the font's 10 cells. In
  Japanese the page is in kana: no small kana or を were seen, so none are used, and the Japanese
  wording was not checked by a native speaker nor seen drawn (no Japanese data here).
- **Boxes.** `menu_blit_box_translucent` draws a box sprite at any width: its 8-pixel ends as
  they are and the middle stretched (two overlapping copies, first tried, showed a seam). Labels
  are kept to the row box's 120 pixels inside.
- **Item names use the disc's thin lettering.** The disc's item names are drawn from word pieces
  (MEDICINE, HERB) in thinner letters than the 26 individual capitals, so a name spelled from those
  capitals stood out beside them. The thin letters were mapped off the English font page
  (`little_letters`, `MenuTextFont::Little`): 24 of them, 9 pixels high, each cut from a word by its
  pixels, 1 pixel apart. The disc has no thin J or Q on any page, so those two are drawn
  (`drawn_little_letters`): J is the U without its left stem, Q the O with a tail, their pixels taken
  from the thin I's stem so the colour is the font's. The Message Stone's and mods' item names use
  this lettering. Other spelled text (settings, titles, menus' words) keeps the big capitals.

## The interface (RmlUi)

Since 2026-11-28 everything Verdite1 draws over the game is RmlUi, on every platform; Dear ImGui and
Android's Material panels are gone. The game-agnostic half is libverdite's, for holyland to take
next: `verdite/ui.h` (a `Screen` of `Document`s: fonts, assets, a mod's folder, the pointer, fingers
and typing, the presses as `Action`s), `verdite/ui_frame.h` (what a renderer draws: premultiplied
triangles, textures, clips), `verdite/ui_canvas.h` (shapes and text on a back and a front layer),
`verdite/menu_model.h` and `verdite/option_menu.h` (pad and key focus over rows; the option table
as tabs of rows). KF1's half is `port/ui/`: `shell.cpp` (the one Screen and its input),
`menu.cpp` (F1: the option table's pages; Online is a `MenuPage` with its settings beneath),
`setup_screen.cpp`, `mod_ui.cpp` (the mods' `ui` table), `binding_capture.cpp`, and the documents
and `kf1.rcss` in `res/`, carried in the binary (`cmake/ui_assets.cmake`). The windows are laid out
as holyland's player menu: a framed window with iron corners, the Verdite¹ logo over the pages in the
sidebar, the page's title over its rows, the help column; the logo and corners are alpha masks
(`port/ui/art/*.png` to `res/*.alpha` by `tools/ui_masks.py`; `verdite/ui.h`: `alpha_mask`), coloured
by the style sheet. With the player's disc, the F1 menu and the setup wear KF1's own gold window
frame instead of the rules and corners (`port/ui/game_window_art.cpp`: the status window's tile from
`COM/STAT.DAT` and `COM/MIX.TIM`, served as images and never carried). Vulkan draws the frame
last, in the swapchain's pass (`vulkan_ui.cpp`); a deko3d or citro3d backend draws the same frame.

- **On a phone or a tablet** (`has_touch_screen()`: Android and iOS) the F1 menu is `touch_menu.cpp`
  over `res/touch.rml` and `touch.rcss`, since 2026-12-27: a first screen with Resume, quick save and
  load (load asks for a second tap), the volume and a tile for each page; the pages' rows as switches,
  sliders and buttons with their help always shown; and a long list's choices beside the game, applied
  as they are tapped. `MenuTabs` (`menu_tabs.h`) gives both menus the same tabs, so a new option page
  needs nothing here but, if wanted, an icon in `page_looks`. The Touch controls page draws the
  controls behind it (`TouchCover::Preview`) so its sliders show on them. A slider is `data-slide`
  (`verdite/ui.h`): sideways slides it, up and down scrolls the page. The icons are
  `port/ui/art/icons/*.svg`. `KF_TEST_PHONE=1` gives a computer a phone's settings and menus, worked
  with the mouse. The first-run setup has its phone screen in the same style (`res/setup_touch.rml`),
  with Back and Next outside what scrolls. `port/tests/touch_layout.cpp` taps the documents all over at phone sizes.
- **A new page of the F1 menu** is an option table page (rows in `port/ext/options.cpp`, which
  the agent and every platform get too), or, for what is not a setting, a `MenuPage`
  (`port/ui/menu_page.h`): rows for the pad, and a part written once when its tab shows, where its
  fields live so the typing survives. A row's RML follows `option_menu.h`'s convention
  (`row-N`, `data-action`), which `menu_press` reads.
- **What the recorder draws**: colours, borders, radii, straight gradients and images. No
  transforms, masks, filters or shaders (`libverdite/src/ui_recorder.h`). RmlUi has no default
  style sheet, and a scroll area's bar needs a size or it covers the area.
- **Testing**: `libverdite/tests/ui.cpp`, `menu_model.cpp` and `option_menu.cpp`. On the game,
  `KF_TEST_SETTINGS=<page>` opens the menu on a page, and SDL's offscreen driver with
  `KF_VK_VALIDATION=1` draws it under the validation layers. How it looks and moves is the
  user's call.

## The first-run setup

Built 2026-10-26 and redrawn 2026-11-03 after Verdite2's onboarding, in C++. libverdite's
`verdite/setup.h` holds the steps and what is staged; KF1's pages are `port/ext/setup.cpp`, and
its screen, on every platform, the RmlUi page `port/ui/setup_screen.cpp` (`res/setup.rml`), since
2026-11-28: one list moved about as the F1 menu is, the presets as cards and Back, Next, Finish
and Skip as its last rows.

- **Welcome**: Original, Balanced and Modern as cards side by side, each with what it does and the
  display it picks, and Custom under them. Each is a starting point: it fills the pages, and the
  player walks every page to a summary before anything is set.
- **Pages**: Display (window, resolution, aspect, frame rate; suggested for the monitor), Controls,
  Presentation, Turning and difficulty. A group is one row with a choice per tier; Controls and
  Presentation offer "Set everything to".
- **Only what the SETTINGS page shows.** Since 2026-11-05 the setup leaves out what left that page
  (above): the Gameplay page (auto keys, item text) is gone, Lighting and fog no longer sets dynamic
  light, and the Controls list has no D-pad, so Original picks tank controls (3D). Those settings keep
  their defaults or what the overlay set. A group the settings match no choice of offers
  "Keep as is".
- **Verdite2's rows KF1 has no setting for are left out**: Water, Motion (the frame rate covers it),
  Sound, Rumble and gyro (the phone has Vibration in its place), Comparing gear. On death is a SETTINGS row but not asked by the setup. Movement is
  part of the turning page's Controls list, and Enemy turn speed one list there. There is no
  run key or map in the setup: both were mods, and neither ships.
- **Summary** ("Ready"): every answer, page by page, not only what changes.
- **Presets write ordinary settings.** Finish sets each value through the option table, so all of
  it can be changed afterwards. Classic mode is not a preset: every preset turns it off.
- **Shown** while `overlay.setup_seen` in settings.json is below the spec's version (2); Finish and
  Skip write it, closing the window does not. Again from Settings > Interface > *Run setup again*,
  where Skip reads Cancel. Both set nothing.
- **Each platform draws it its own way** (`SetupScreen`).
  - The desktop's follows the window: below 44 lines of width the cards stack and labels sit over
    their controls, and a short window scrolls. Left and right step a focused list or slider; Enter or
    A selects; Escape or B goes back, never off the welcome; Page Down or Start goes on. The foot names
    the device used last.
  - Android's is laid out for a landscape phone's short screen: a fixed head and foot, a scrolling page,
    chips in place of steppers (a list behind a button past four choices, as the resolution has) and
    the summary in two columns. Back and B step back; Start goes on.
- The agent channel's `setup` drives either (`setup start`, `preset <id>`, `choose <group> <n|keep>`,
  `tier <id>`, `option <id> <value>`, `next`, `back`, `finish`, `skip`), and `scripts/smoke.py` walks it
  with Modern.
- At start, `[setup] check: N value(s), M problem(s)` holds the spec to the option table.

What each tier picks is a first judgement, to be played: Balanced keeps the original's lighting model
on smoothed pixels, with no AO or anti-aliasing, and its HUD in the 4:3 box; Modern is the
defaults. Android's defaults are still to be measured on the phones (`ANDROID_PLAN.md`, B6).

## Automatic enemy turn

Gameplay > *Enemy turn speed* (`gameplay.enemy_turn_speed`): Automatic (default) or a fixed multiple. The fights
were built on the D-pad's fixed turn; what lets a player circle an enemy is turning faster than
that, not the device. Automatic follows the input that last turned the view
(`port/platform/enemy_turn.cpp`): the D-pad and keys x1; a stick its turn speed times its look
acceleration's top (x1 at the defaults); the mouse and a touch look drag, which have no top speed,
x3. Held to x1..x3, keeping the player in sight above x1. Of the inputs that turned in one update the
fastest counts, applied between updates, so keys and the mouse together do not flip it each
update. Checked headless 2026-10-26: the D-pad stays x1, `KF_TEST_SPIN` goes to x3 with tracking,
and the two at once switch once. The x3 is not judged in play.

## Save states

The quick save (F2, F4; the touch Save and Load buttons; the F1 menu's Quick Save rows, "Quick saves"
below) is exact: F4 puts the game back as it was
at F2, monsters where they stood and in the middle of what they were doing, spells in flight, doors
part-way open, the scripts' timers, the light's fades and the random stream, so play goes on from
the very update it was taken at. Holyland's save states were the model (`../holyland`,
`port/platform/savestate.c`: the safe point, a state tied to its build, the game's own save beside
it, and the check that a loaded run steps as the saved one did).

Not a copy of memory. Holyland copies the PS2's RAM and the game's globals as raw bytes, which works
because the game lives in emulated RAM at a fixed address. Here the game's globals are C++ objects
that own heap memory (the animation caches' vectors, the arena and the sound banks), so bytes copied
back would point at freed memory. The state is every variable of the running game the save leaves
out, pointers written as indices; what was loaded from the disc is loaded again, not copied.

How. F2 writes the game's own save to the quick card (`BISLPS-00017KF.quick`) and, beside it,
`quick.kf1state`: tagged chunks in libverdite's state file (`verdite/save_state.h`, a header naming
the game, the format, a fingerprint of the structs' sizes and a hash of the card it goes with, then
the chunks and a hash of them all). `port/ext/save_state.cpp` writes the chunks:

| chunk | what |
|---|---|
| `PLYR` | `player_state` whole but its pointers (found again from the ids), the position snapshots |
| `FLOR` | coop's floor snapshot (`coop_floor_capture`): actors, effects, events, objects, the occupants |
| `ACTR`, `EFCT`, `EVNT` | the pools' cursors and the effects' sources, pointers as indices |
| `GRID` | the five map grids, which doors and the floor's deformation change |
| `RAND` | the random stream |
| `LITE` | the colour and light matrices, the render state |

F4 loads the card as before (`player_replace_game(save_system_quick_read)`: the floor, its files,
the weapon, the automap, the mods' data), then lays the state over it. Everything is read and
checked before any of it is used: the player's ids, floor and cell must be the card's, the cursors
and grid values in range, and the floor goes through coop's checks of every index, which leave the
game untouched when they refuse. A state of another layout, or one beside a save it was not taken
with (an F2 whose state could not be written), is passed over: the card loads alone and says
"Quick loaded, not exact: the state does not match"; a damaged one says "... the state was damaged".

Left out, rebuilt or the card's: the animation caches (drawn afresh), the sound (the floor's music
starts again), the mods' live Lua variables (their `save` tables come with the card, as in
holyland, and `on_load_game` runs before the state is laid over), the online players' targets,
notifications in progress, and the update in which F2 is refused (anything but the player's normal
update, as before). Reload on death still loads the quick save's card alone.

Checked 2026-12-07 with `scripts/save_state_check.py` (two seeds, floors 1-5, the save at update
1500, the fuzzer playing): a save and load in the same update stepped as the plain run for
1565-2329 updates after it, and another process loading the state held, region by region, what the
first held when it saved (the floor trace's regions: random, player, actors, effects, events,
objects, grids, items). A load of the card alone fails both on six regions. The fuzzer's hooks are
`KF_STATE_SAVE` and `KF_STATE_LOAD` (`kf/platform/fuzz.h`).

Checked wider 2026-12-10: seeds 3-5 and 7, floors 1-5, the save at updates 200, 900 and 2600, and
seeds 8-13 with the full kit and max HP, 30 000 ticks a run; every round trip stayed equal (1 600 to
7 000 updates after the load) and every fresh-process load held the state as saved. The check runs
with reload on death off, since with a quick save on disk a death rightly reloads it where the plain
run restarts. A seed whose fuzzing opens the settings panel hangs there, paused, as on `main`; it is
the fuzzer's, not the save's. Damaged states (cut short, a chunk dropped, grown or overwritten, 2 MiB of
noise, another game's, format or companion), and 260 forged ones with their hash made good, under ASan
and UBSan: each was laid over and played on, or refused with the card loading alone; no report.

## Quick saves

As holyland's (`port/include/port/quicksave.h` and `quick_history.h` there): ten slots and a history,
on the F1 menu's General page under Quick Save (`port/ext/options.cpp`, `quick_saves()`):

| row | what |
|---|---|
| Quick save slot | Slot 0 to Slot 9, the one F2 and F4 use (`saves.quick_slot`); shown as "Slot 3: level 5, HP 30/40" or "Slot 3: empty" |
| Quick save | saves to the slot when the menu closes, in play only |
| Quick load | loads the slot when the menu closes, in play or on the title screen; dimmed for an empty slot |
| Earlier save | the history, newest first, shown by age ("12 min ago"), with "Floor 2, Light's Shop. Level 5, HP 30/40." under it |
| Load earlier save | loads that one when the menu closes; the slot stays as chosen |

All are locked in Classic mode, which has no quick save. The messages say which: "Quick saved to
slot 3", "Quick loaded slot 3", "Quick loaded the earlier save", "Slot 3 is empty".

How (`kf/platform/quick_saves.h`, `port/ext/quick_saves.cpp`). F2 writes where it always did: the
quick card and every file beside it (the exact state, the mods' data, the mod list, the mods'
content, Windows' automap file). That set, the current quick save, is what F4 loads and reload on
death reloads. After each quick save the set is copied to `quicksaves/slot<N>/` and to
`quicksaves/history/<n>/`, each with a `quick.info` saying when, where (the floor and the Discord
presence's place names, now `port/ext/place_names.cpp`), the level and HP. Before each quick load
the chosen slot's, or the asked-for history entry's, set is copied back over the current one. A
quick save from before the slots (no slot or history entry kept yet) becomes slot 0 the first time
the slots are used; an F2 first replaces it, as F2 always did.

The history is thinned after each save by holyland's rule, now libverdite's
(`verdite/quick_history.h`, tested with holyland's cases): the newest 3, the newest of each of the
last 6 ten-minute spans, and the last save on a floor before a save on another, for the last 4. KF1
keeps no play time, so the spans are the computer's clock, not play time as in holyland.

The menu asks the game through `host_request_quick`, as if F2 or F4 were pressed: in play the next
update takes it; on the intro and title a load is F4 there; anywhere else it is refused with a
message. The rows' values read as holyland's through libverdite's `OptionRow::describe`.

Checked 2026-12-07 through the command channel (headless): slot 3 chosen, two saves from the menu a
walk apart, then Quick load put the player back at the second, and Load earlier save (the older)
at the first, both exact; the history held both with their notes; a saves folder with only an old
quick save loaded it as slot 0.

## Reload on death

Gameplay > *Reload on death* (`gameplay.reload_on_death`, on; off in Classic mode),
ON DEATH (RELOAD / RESTART) on the game menu's GAMEPLAY page. At the end of the death fade the game's
`player_death_restart` does one of two things: with the Dragon Fountain flowing
(`world_state.floor1.revival_enabled`) and a Dragon Tree Fruit carried, it uses one and revives the
player at the fountain with everything else kept; otherwise it starts a New Game. The patch leaves
the fruit's branch first and untouched, a rule of play as Verdite3 leaves its DRAGON CRYSTAL, and
puts `kf::death_reload_last_save()` (`port/ext/death_reload.cpp`) in front of the New Game:

| at the end of the death fade | result |
|---|---|
| the fountain flows and a fruit is carried | the game's revival at the fountain |
| setting off, Classic mode, or a coop world in play | the game's New Game (coop has its own death) |
| no save made or loaded since the game started | the game's New Game |
| otherwise | the last save made or loaded (slot 1-3 or the quick save), faded in from black |
| that save fails to load | the game's New Game and "That save could not be loaded." |

The save is noted where the save system writes or reads one (`save_system_write_slot`, `_read_slot`,
`quick_write`, `quick_read`), forgotten by `game_state_initialize`, and loaded through
`player_replace_game`, as the quick load is, so the automap and the mods' `on_load_game` follow. The
timing is the game's own: the fall and the fade run, and the reload lands where the restart would,
so there is no delay to set (Verdite3 has one because it holds its death clock). The rule is
`port/ext/death_reload_rule.cpp`, tested in `port/tests/death_reload.cpp`.

Checked headless 2026-11-06 (`hurt 100`): with no save, the game's restart at (31000, 5000); after a
menu Load of slot 1, walking off and dying put the player back at the save's place, HP and MP
(16/20), and walking worked after the fade-in; a fruit carried with the fountain dry reloads too (the
game alone would start over); with the fountain flowing (set from a test mod's `on_death`) the fruit
revived at (64000, 20000) with MP full, the fruit gone from the pack and nothing reloaded, and the
next death without a fruit reloaded. Not run: a death after a quick save (F2 has no agent command).
The fade is not judged by eye.

## Enemy hit flash and death fade

Gameplay > Enemies > *Hit flash* and *Death fade* (`gameplay.enemy_hit_flash`, `gameplay.enemy_death_fade`, on;
off in Classic mode; HIT FLASH and DEATH FADE on the game menu's GAMEPLAY page; setup's Presentation page,
*Enemies*, turns both on for Modern and off for Original and Balanced). From the later games, at the
user's word (2026-11-16): in King's Field III a struck monster turns red; in II and III a slain one's body
fades out instead of vanishing. Verdite2 and Verdite3 keep those games' own effects and record nothing of how
they are drawn, and neither game's decomp has the code yet, so the timings here are ours, not measured from
them.

- **Watched, not told.** `render_entities` hands `kf::creature_look` (`port/ext/creature_feedback.cpp`)
  each actor slot every drawn update: occupant, health, awake, and whether its death has played out. A
  fall in health for the same occupant is a blow, wherever it came from (the player, a spell, a coop
  puppet's health, a mod's `set_hp`). The game's state is never written; floor loads forget everything.
- **The flash** lights the monster toward the game's own damage red (`KF_GAME_COLOR_DAMAGE`, the matrix the
  game tints the world with when the player is hurt) through its colour matrix, so the corner lighting and
  per-pixel lighting both show it: all of it at the blow, gone over 18 vblanks (0.3 s).
- **The body** is held 18 vblanks after the death animation ends (post-death), then faded over 54 (0.9 s).
  The game lets the slot go after 7 updates of post-death; the body is drawn on from the slot as left,
  until the fade ends or the slot is woken again. Floor 4's creature that rises as another is left whole.
- **The fade** is `DrawFace::keep`: a face below 255 is drawn through the average pipeline with its share
  as alpha (`frame_batch.cpp`, `world.frag`), its own STP translucency set aside while it fades, and without
  writing depth, so the model's far side shows through as it goes, in the game's back-to-front order. The
  surface pass (ambient occlusion) drops it once under half.

The rule is `port/ext/creature_feedback_rule.cpp`, tested in `port/tests/creature_feedback.cpp`. Not judged
in play: the red's strength and length, the hold and fade times, and how the see-through body looks in
motion. The share changes once per game update, not per displayed frame.

## Quick slots

Gameplay > *Quick slots* (`hands.*` in `settings.json`; off, and off in Classic mode; QUICK SLOTS on the
game menu's GAMEPLAY page). Holyland's hands: two weapons, two spells and five hotkeys, swapped and used
without opening the menu, shown as three cards. The interface is `kf/platform/hands.h`.

- **The slot in hand is what the game has equipped.** Every update the slot in use takes the game's weapon
  and spell, so the menu, a save or a script changing them changes the slot. Equipping what the other slot
  holds trades the two. A weapon or spell the player no longer has leaves its slot; a hotkey keeps an item
  used up, for when more are found.
- **Controls.** 1 and 2 swap weapon and spell, 3 and 4 step the hotkeys, E uses the one shown. On a pad, in
  play only, the d-pad's right, left, down and up do the first four and Select the last
  (`bindings_with_hands`), so Select no longer pauses and the d-pad no longer walks; the left stick does. A
  button the player rebound keeps the player's action. Touch gets four buttons. On an AZERTY keyboard the
  digits need Shift and want rebinding: the game matches letters by their place, digits by what they type.
- **In play.** Presses count only while the player is in control; those made in a message, a scene or while
  dying are dropped. A weapon swap in mid-swing waits for its end, 2 s at most. A refused press flashes the
  card red with the menu's error sound.
- **Hotkeys** run the ends of the game's own Use item and Use magic (`menu_consume_item`,
  `menu_cast_magic`, taken out of their panels). Maps, mods' items and the port's own are not offered.
- **"Put in"** (`menu_put_box`) takes the place of Use / No and Equip / No in the Use, Weapon and Magic
  lists. A slot already holding the thing elsewhere refuses it; choosing a hotkey that holds it takes it out.
- **Saves.** `slot1.hands`, `quick.hands`, `aside.hands`: one line of text beside the save
  (`hands_rule.h`), read whole or not at all. No file, empty slots. A coop world's character starts with
  empty slots, and they are not kept with the party's world.
- **The cards** (`hands_hud.cpp`) are the menu's box sprite cut in nine round the item's own model, read
  once as it comes to hand and drawn flat to the HUD. The disc's spell pictures are pages of text, so a
  spell shows a sprite from the effects page instead (`spell_sprites`). They fade to a quarter after 4 s.

The rules and the layout are tested in `port/tests/hands.cpp`. `hands` on the command channel shows the
slots and presses their keys. Not judged in play: the cards' size, place and brightness, the pose of the
models, the sprite chosen for each spell, and the "Put in" box.

## HUD fade

Display > *HUD fade* (`display.hud_fade`: 0 off, 1 dim, 2 hide; off, and off in Classic mode; HUD FADE on the
game menu's GAMEPLAY page), after Holyland's. After 4 s in which nothing the HUD shows happened, the gauges,
status icon, compass, the other players' dots on it and the quick slots' cards fade together over 0.8 s, to a
quarter (Dim) or to nothing (Hide), and are back in an eighth of a second. The interface is
`kf/platform/hud_fade.h`; the rule is `port/ext/hud_fade_rule.cpp`, tested in `port/tests/hud_fade.cpp`.

- **What brings it back**: HP or MP moving by more than a point (slow healing and draining armour move one at a
  time), either charge gauge moving, a quick slot's key, and play going on after a menu or a load. KF1's gauges
  move only for a swing or a spell, so watching them keeps the HUD until they are full again.
- **What holds it**: a swing, a status icon, HP at a quarter or less (the last two are Zeptar's).
- **Drawing**: the HUD is enqueued with `render_model_keep`, the share a slain monster's body fades by, so it
  is real alpha. It is worked out once per game update, not per displayed frame, as the cards' fade is.
- **The quick slots' own Fade** is set aside while this is on, as the cards go with the HUD.
- Not faded: the item notices, the party feed, messages, and the automap mod's minimap (mods draw their own).

The command channel's `state` has `hudOpacity`. Not judged in play: the times and how dim Dim is.

## 32:9

Display > *Aspect ratio* has 32:9 (2027-01-01, `port/ext/picture_shape.h`), and *Match window* goes as wide; both
stopped at 640 columns (2.67:1). 32:9 is 854 columns, 267 either side of the original 320.

The map is drawn through COM.DAT's 16 yaw windows, merged with their neighbours for a wide picture. Tried against
the disc's windows, for every facing and place in a cell (the most cells in view that are left out):

| picture | half angle | no neighbour | 1 each side | 2 each side |
|---|---|---|---|---|
| 4:3 | 38.7 | 4 | 0 | 0 |
| 16:9 | 46.8 | 9 | 0 | 0 |
| 21:9 | 54.8 | 15 | 3 | 0 |
| 32:9 | 64.9 | 22 | 9 | 0 |

So past 16:9 two neighbours a side are merged, which also mends 21:9. It matters only at the original frame rate:
with frame smoothing every window is merged. Not judged by eye.

## Open questions

- ~~Merge `sushi-shi/port` before porting, or stay on `enhanced`?~~ Merged:
  the pin moved to `sushi-shi/port`'s head on 2026-10-23.
- Whether `decomp` eventually replaces `main` or lives beside it.

Decided 2026-10-22: the platforms are Windows, Linux, macOS, Android, Switch
and 3DS, with Vulkan as the main renderer ([RENDERER_PLAN.md](RENDERER_PLAN.md)).
The branch is pushed to `origin/decomp`.

## Order

1. ~~Build and boot on Linux from the user's disc.~~ Done 2026-10-22. The
   user plays the baseline to judge it by eye.
2. ~~The holyland layout.~~ Done 2026-10-22. ~~Move the pin to
   `sushi-shi/port`'s head and bring `port/` up to its interfaces.~~ Done
   2026-10-23 (`7bd4567c`, 37 commits with the readability pass).
3. Infrastructure the rest leans on: ~~headless/turbo, state beacon + command
   channel~~ (done 2026-10-23, "Driving the game" above), ~~then the fuzzer~~ (done
   2026-10-25, "Fuzzing" above).
4. The renderer frontend and the Vulkan backend, in the order of
   [RENDERER_PLAN.md](RENDERER_PLAN.md). That also fixes the frame-rate gap
   ([RUNTIME.md](RUNTIME.md)).
5. User-facing features, cheapest first: ~~Discord~~ (done 2026-10-23), ~~pad layout~~ (done 2026-10-23), ~~analog tuning~~ (done 2026-10-23),
   debug mod (on the modding API's first two steps), render distance, picture options.
6. Extract the shared parts into the C++ core subtree. Then KF2 on the same
   core once its US decomp and port layer exist; KF3's decomp starts.
