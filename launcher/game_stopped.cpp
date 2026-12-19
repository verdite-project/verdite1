// The game's end (game_stopped.h)
#include "game_stopped.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <cstdio>

namespace launcher {
namespace {

struct EndName {
    std::uint32_t code; // a signal's number, or an NTSTATUS
    const char *name;
    bool asked; // an end someone asked for, not a fault
};

#ifdef _WIN32
// NTSTATUS codes a crashed Windows process ends with.
constexpr std::array<EndName, 6> end_names = {{{0xC0000005u, "access violation", false},
                                               {0xC00000FDu, "stack overflow", false},
                                               {0xC0000409u, "fast fail", false},
                                               {0xC000001Du, "illegal instruction", false},
                                               {0xC0000094u, "division by zero", false},
                                               {0xC000013Au, "Ctrl+C", true}}};
#else
// Linux's numbers; the Mac does not run the launcher (LAUNCHER.md, "Platforms").
constexpr std::array<EndName, 10> end_names = {{{1, "SIGHUP", true},
                                                {2, "SIGINT", true},
                                                {4, "SIGILL", false},
                                                {5, "SIGTRAP", false},
                                                {6, "SIGABRT", false},
                                                {7, "SIGBUS", false},
                                                {8, "SIGFPE", false},
                                                {9, "SIGKILL", false},
                                                {11, "SIGSEGV", false},
                                                {15, "SIGTERM", true}}};
#endif

const EndName *end_name(std::uint32_t code) {
    for (const EndName &end : end_names) {
        if (end.code == code)
            return &end;
    }
    return nullptr;
}

#ifdef _WIN32
// An NTSTATUS error code (0xC...) reads as a negative int.
std::optional<std::uint32_t> fault_code(int exit_code) {
    const auto code = static_cast<std::uint32_t>(exit_code);
    return (code & 0xC0000000u) == 0xC0000000u ? std::optional<std::uint32_t>(code) : std::nullopt;
}

std::string fault_text(std::uint32_t code) {
    std::array<char, 16> hex{};
    std::snprintf(hex.data(), hex.size(), "0x%08X", static_cast<unsigned>(code));
    const EndName *name = end_name(code);
    return std::string("exception ") + hex.data() + (name ? std::string(" (") + name->name + ")" : "");
}
#else
std::optional<std::uint32_t> fault_code(int exit_code) {
    return exit_code < 0 ? std::optional<std::uint32_t>(static_cast<std::uint32_t>(-exit_code)) : std::nullopt;
}

std::string fault_text(std::uint32_t code) {
    const EndName *name = end_name(code);
    return "signal " + std::to_string(code) + (name ? std::string(" (") + name->name + ")" : "");
}
#endif

} // namespace

bool launcher_tells_crashes() {
    return SDL_getenv("KF_CRASH_WINDOW") == nullptr;
}

std::optional<GameStopped> game_stopped(int exit_code, const CommandReport &taken) {
    GameStopped stopped;
    stopped.log = taken.first("log").value_or("");
    stopped.how = describe_exit(exit_code);
    if (std::optional<std::string> folder = taken.first("crash-report")) {
        stopped.report_folder = std::move(*folder);
        stopped.kind = taken.first("crash-kind") == "hang" ? StopKind::hang : StopKind::crash;
        return stopped;
    }
    const std::optional<std::uint32_t> fault = fault_code(exit_code);
    if (!fault)
        return std::nullopt;
    if (const EndName *name = end_name(*fault); name && name->asked)
        return std::nullopt;
    stopped.kind = StopKind::no_report;
    return stopped;
}

CommandReport take_crash_report() {
    const std::array<std::string, 1> args = {"--take-crash-report"};
    FinishedCommand finished = run_game_command(args);
    if (finished.exit_code != 0)
        std::fprintf(stderr, "[launcher] the game could not say how its last run ended\n");
    return std::move(finished.report);
}

std::optional<MadeReport> made_report(const CommandReport &said) {
    constexpr std::string_view form = "https://github.com/";
    std::optional<std::string> zip = said.first("report-zip");
    std::optional<std::string> url = said.first("report-url");
    if (said.first("error") || !said.first("done") || !zip || zip->empty() || !url || !url->starts_with(form))
        return std::nullopt;
    return MadeReport{std::move(*zip), std::move(*url)};
}

std::vector<std::string> make_report_args(const GameStopped &stopped) {
    std::vector<std::string> args = {"--make-report"};
    if (!stopped.report_folder.empty())
        args.push_back(stopped.report_folder);
    return args;
}

std::string describe_exit(int exit_code) {
    if (const std::optional<std::uint32_t> fault = fault_code(exit_code))
        return fault_text(*fault);
    return "exit code " + std::to_string(exit_code);
}

std::string last_lines(std::string_view text, std::size_t count) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
        text.remove_suffix(1);
    if (count == 0)
        return {};
    std::size_t start = text.size();
    for (std::size_t lines = 0; lines < count; ++lines) {
        const std::size_t newline = start == 0 ? std::string_view::npos : text.rfind('\n', start - 1);
        if (newline == std::string_view::npos)
            return std::string(text);
        start = newline; // the newline before the lines kept so far
    }
    return std::string(text.substr(start + 1));
}

} // namespace launcher
