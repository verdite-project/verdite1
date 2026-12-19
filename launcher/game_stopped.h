// The game's end, for the "game stopped" page (docs/LAUNCHER.md). The launcher starts the game with its crash window
// handed over (KF_CRASH_WINDOW=launcher), and once the game has ended asks it for the report no one was told about
// (verdite1 --take-crash-report). A crash or a hang with a report is told; so is an end by a fault or a kill that left
// none (out of memory, the handler itself failing). An end the player or the system asked for is not. Main thread.
#pragma once

#include "game_process.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace launcher {

enum class StopKind { crash, hang, no_report };

struct GameStopped {
    StopKind kind = StopKind::crash;
    std::string report_folder; // "" with no_report
    std::string log;           // the run's kf.log, "" when the game did not say
    std::string how;           // how the process ended: "signal 9 (SIGKILL)", "exception 0xC0000005 (...)"
};

// False when KF_CRASH_WINDOW is set: the game tells the player itself, or no one is told (a test's run).
[[nodiscard]] bool launcher_tells_crashes();

// The game's end to tell, from its exit code (SDL's: negative for a signal, an NTSTATUS for an exception) and what
// --take-crash-report said; nothing when it ended as it meant to.
[[nodiscard]] std::optional<GameStopped> game_stopped(int exit_code, const CommandReport &taken);

// Runs verdite1 --take-crash-report (the report it names is marked told); an empty report when it could not run.
[[nodiscard]] CommandReport take_crash_report();

// How the process ended, from SDL's exit code: "exit code 1", "signal 11 (SIGSEGV)".
[[nodiscard]] std::string describe_exit(int exit_code);

// What the game's --make-report made of the run that stopped: the zip (UTF-8) and the issue form's link.
struct MadeReport {
    std::string zip;
    std::string url;
};
// From what --make-report said; nothing when it said no zip, an error, or a link that is not GitHub's form.
[[nodiscard]] std::optional<MadeReport> made_report(const CommandReport &said);

// The arguments that make a report of the run that stopped: verdite1 --make-report [FOLDER].
[[nodiscard]] std::vector<std::string> make_report_args(const GameStopped &stopped);

// The last `count` lines of `text`, joined by '\n'.
[[nodiscard]] std::string last_lines(std::string_view text, std::size_t count);

} // namespace launcher
