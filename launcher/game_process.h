// The game, run by the launcher: the verdite1 beside it. Either one of the game's commands for the launcher
// (port/platform/entry.cpp: --data-status, --import-disc, --add-english), whose report lines
// (verdite/report_lines.h) the window shows as they come, or the game itself, played to its end. The commands'
// other output goes on to the launcher's own. Main thread.
#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <verdite/report_lines.h>

namespace launcher {

// What a command has said so far.
class CommandReport {
public:
    void take(verdite::ReportLine line);
    // The first value given for `key`, and every one.
    [[nodiscard]] std::optional<std::string> first(std::string_view key) const;
    [[nodiscard]] std::vector<std::string> all(std::string_view key) const;
    // The last progress line.
    [[nodiscard]] const std::optional<verdite::Progress> &progress() const { return progress_; }

private:
    std::vector<verdite::ReportLine> lines_;
    std::optional<verdite::Progress> progress_;
};

// A game command running beside the launcher's window.
class GameCommand {
public:
    // Starts `verdite1 <args>`; nothing, with the reason logged, if it cannot start.
    [[nodiscard]] static std::unique_ptr<GameCommand> start(std::span<const std::string> args);
    // Stops it if it is still running.
    ~GameCommand();
    GameCommand(const GameCommand &) = delete;
    GameCommand &operator=(const GameCommand &) = delete;

    // Takes what it printed since the last call, without waiting. True while it runs.
    bool poll();
    [[nodiscard]] const CommandReport &report() const { return report_; }
    // Once it has ended.
    [[nodiscard]] std::optional<int> exit_code() const { return exit_code_; }

    struct Process; // game_process.cpp: SDL's process and its output

private:
    explicit GameCommand(std::unique_ptr<Process> process);
    std::unique_ptr<Process> process_;
    verdite::LineSplitter lines_;
    CommandReport report_;
    std::optional<int> exit_code_;
};

// A command run to its end, blocking: what it said, and its exit code (nothing when it could not start).
struct FinishedCommand {
    CommandReport report;
    std::optional<int> exit_code;
};
[[nodiscard]] FinishedCommand run_game_command(std::span<const std::string> args);

// The game with `args`, its output the launcher's: its exit code once it ends (SDL's: negative for a signal), or 1
// when it could not start. Also for a command whose own output is for whoever started the launcher. A crash's window is left to the launcher (game_stopped.h) unless KF_CRASH_WINDOW is set.
[[nodiscard]] int play_game(std::span<const std::string> args);

// The game files there are (--data-status).
struct DataStatus {
    bool japanese = false;
    bool english = false;
    std::string disc_beside;   // a disc image beside the game, when there are no game files
    std::string user_folder;   // settings, saves, the log
    std::string english_failed; // why the disc's import could not add English, when it tried (not from the game's
                                // status: the disc page keeps it for the English page)
    [[nodiscard]] bool any() const { return japanese || english; }
};
[[nodiscard]] std::optional<DataStatus> read_data_status();

} // namespace launcher
