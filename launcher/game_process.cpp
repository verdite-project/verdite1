// The game, run by the launcher (game_process.h)
#include "game_process.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <string>

namespace launcher {
namespace {

// The game beside the launcher.
std::string game_path() {
    const char *base = SDL_GetBasePath();
#ifdef _WIN32
    const char *name = "verdite1.exe";
#else
    const char *name = "verdite1";
#endif
    return std::string(base ? base : "") + name;
}

// The game's command line: its path, then `args`, as SDL takes it (ending in nullptr, borrowing `args`).
std::vector<const char *> command_line(const std::string &game, std::span<const std::string> args) {
    std::vector<const char *> line;
    line.push_back(game.c_str());
    for (const std::string &arg : args)
        line.push_back(arg.c_str());
    line.push_back(nullptr);
    return line;
}

// A line the command printed: a report line kept, any other passed on to the launcher's own output.
void take_line(CommandReport &report, const std::string &line) {
    if (std::optional<verdite::ReportLine> fact = verdite::parse_report_line(line)) {
        report.take(std::move(*fact));
        return;
    }
    std::printf("[game] %s\n", line.c_str());
}

} // namespace

void CommandReport::take(verdite::ReportLine line) {
    if (line.key == "progress") {
        if (std::optional<verdite::Progress> progress = verdite::parse_progress(line.value))
            progress_ = std::move(progress);
        return;
    }
    lines_.push_back(std::move(line));
}

std::optional<std::string> CommandReport::first(std::string_view key) const {
    for (const verdite::ReportLine &line : lines_) {
        if (line.key == key)
            return line.value;
    }
    return std::nullopt;
}

std::vector<std::string> CommandReport::all(std::string_view key) const {
    std::vector<std::string> values;
    for (const verdite::ReportLine &line : lines_) {
        if (line.key == key)
            values.push_back(line.value);
    }
    return values;
}

struct GameCommand::Process {
    SDL_Process *process = nullptr;
    SDL_IOStream *output = nullptr; // borrowed from the process

    explicit Process(SDL_Process *started) : process(started) {
        output = static_cast<SDL_IOStream *>(
            SDL_GetPointerProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_STDOUT_POINTER, nullptr));
    }
    ~Process() { SDL_DestroyProcess(process); }
    Process(const Process &) = delete;
    Process &operator=(const Process &) = delete;
};

std::unique_ptr<GameCommand> GameCommand::start(std::span<const std::string> args) {
    const std::string game = game_path();
    std::vector<const char *> line = command_line(game, args);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (!properties) {
        std::fprintf(stderr, "[launcher] cannot start %s: %s\n", game.c_str(), SDL_GetError());
        return nullptr;
    }
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, line.data());
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!process) {
        std::fprintf(stderr, "[launcher] cannot start %s: %s\n", game.c_str(), SDL_GetError());
        return nullptr;
    }
    return std::unique_ptr<GameCommand>(new GameCommand(std::make_unique<Process>(process)));
}

GameCommand::GameCommand(std::unique_ptr<Process> process) : process_(std::move(process)) {}

GameCommand::~GameCommand() {
    if (!exit_code_ && !SDL_KillProcess(process_->process, false))
        std::fprintf(stderr, "[launcher] cannot stop the game's command: %s\n", SDL_GetError());
}

bool GameCommand::poll() {
    if (exit_code_)
        return false;
    std::array<char, 4096> bytes{};
    for (;;) {
        const std::size_t read = process_->output ? SDL_ReadIO(process_->output, bytes.data(), bytes.size()) : 0;
        if (read == 0)
            break;
        for (const std::string &line : lines_.feed(std::string_view(bytes.data(), read)))
            take_line(report_, line);
    }
    int code = 0;
    if (!SDL_WaitProcess(process_->process, false, &code))
        return true;
    // (ended: what it printed last is still in the pipe)
    while (process_->output) {
        const std::size_t read = SDL_ReadIO(process_->output, bytes.data(), bytes.size());
        if (read == 0)
            break;
        for (const std::string &line : lines_.feed(std::string_view(bytes.data(), read)))
            take_line(report_, line);
    }
    if (std::optional<std::string> rest = lines_.finish())
        take_line(report_, *rest);
    exit_code_ = code;
    return false;
}

FinishedCommand run_game_command(std::span<const std::string> args) {
    std::unique_ptr<GameCommand> command = GameCommand::start(args);
    if (!command)
        return {};
    while (command->poll())
        SDL_Delay(5);
    return {command->report(), command->exit_code()};
}

// The launcher's environment, with KF_CRASH_WINDOW=launcher when the launcher tells the player of a crash
// (game_stopped.h); nothing, with the reason logged, when SDL cannot copy it.
struct GameEnvironment {
    SDL_Environment *environment = SDL_CreateEnvironment(true);

    GameEnvironment() {
        if (!environment) {
            std::fprintf(stderr, "[launcher] the game will tell of a crash itself: %s\n", SDL_GetError());
            return;
        }
        if (!SDL_GetEnvironmentVariable(environment, "KF_CRASH_WINDOW") &&
            !SDL_SetEnvironmentVariable(environment, "KF_CRASH_WINDOW", "launcher", true))
            std::fprintf(stderr, "[launcher] the game will tell of a crash itself: %s\n", SDL_GetError());
    }
    ~GameEnvironment() { SDL_DestroyEnvironment(environment); }
    GameEnvironment(const GameEnvironment &) = delete;
    GameEnvironment &operator=(const GameEnvironment &) = delete;
};

int play_game(std::span<const std::string> args) {
    const std::string game = game_path();
    std::vector<const char *> line = command_line(game, args);
    const GameEnvironment environment;
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (!properties) {
        std::fprintf(stderr, "[launcher] cannot start %s: %s\n", game.c_str(), SDL_GetError());
        return 1;
    }
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, line.data());
    if (environment.environment)
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, environment.environment);
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_INHERITED);
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!process) {
        std::fprintf(stderr, "[launcher] cannot start %s: %s\n", game.c_str(), SDL_GetError());
        return 1;
    }
    int code = 1;
    if (!SDL_WaitProcess(process, true, &code))
        std::fprintf(stderr, "[launcher] lost the game: %s\n", SDL_GetError());
    SDL_DestroyProcess(process);
    return code;
}

std::optional<DataStatus> read_data_status() {
    const std::array<std::string, 1> args = {"--data-status"};
    const FinishedCommand finished = run_game_command(args);
    if (finished.exit_code != 0 || !finished.report.first("done")) {
        std::fprintf(stderr, "[launcher] the game did not say what game files it has\n");
        return std::nullopt;
    }
    DataStatus status;
    for (const std::string &language : finished.report.all("language")) {
        status.japanese = status.japanese || language == "ja";
        status.english = status.english || language == "en";
    }
    status.disc_beside = finished.report.first("disc-beside").value_or("");
    status.user_folder = finished.report.first("user-folder").value_or("");
    return status;
}

} // namespace launcher
