#include "../game_stopped.h"

#include <doctest/doctest.h>

using namespace launcher;

namespace {
CommandReport taken_with_report(const char *kind) {
    CommandReport taken;
    taken.take({"crash-report", "/saves/crashes/crash-1"});
    taken.take({"crash-kind", kind});
    taken.take({"log", "/saves/kf.log"});
    taken.take({"done", ""});
    return taken;
}

CommandReport taken_without_report() {
    CommandReport taken;
    taken.take({"log", "/saves/kf.log"});
    taken.take({"done", ""});
    return taken;
}

#ifdef _WIN32
constexpr int fault_exit = static_cast<int>(0xC0000005u);
constexpr int asked_exit = static_cast<int>(0xC000013Au);
#else
constexpr int fault_exit = -11;
constexpr int asked_exit = -15;
#endif
} // namespace

TEST_CASE("a report no one was told about is told, whatever the exit code") {
    const std::optional<GameStopped> crash = game_stopped(fault_exit, taken_with_report("crash"));
    REQUIRE(crash.has_value());
    CHECK(crash.value_or(GameStopped{}).kind == StopKind::crash);
    CHECK(crash.value_or(GameStopped{}).report_folder == "/saves/crashes/crash-1");
    CHECK(crash.value_or(GameStopped{}).log == "/saves/kf.log");
    const std::optional<GameStopped> hang = game_stopped(0, taken_with_report("hang"));
    REQUIRE(hang.has_value());
    CHECK(hang.value_or(GameStopped{}).kind == StopKind::hang);
}

TEST_CASE("a fault without a report is told; an exit or an asked-for end is not") {
    const std::optional<GameStopped> killed = game_stopped(fault_exit, taken_without_report());
    REQUIRE(killed.has_value());
    CHECK(killed.value_or(GameStopped{}).kind == StopKind::no_report);
    CHECK(killed.value_or(GameStopped{}).report_folder.empty());
    CHECK_FALSE(game_stopped(0, taken_without_report()).has_value());
    CHECK_FALSE(game_stopped(1, taken_without_report()).has_value());
    CHECK_FALSE(game_stopped(139, taken_without_report()).has_value()); // (the game's own window told them)
    CHECK_FALSE(game_stopped(asked_exit, taken_without_report()).has_value());
    CHECK_FALSE(game_stopped(fault_exit, CommandReport{}).value_or(GameStopped{}).how.empty());
}

TEST_CASE("an exit is described by its code, a fault by its name") {
    CHECK(describe_exit(1) == "exit code 1");
#ifdef _WIN32
    CHECK(describe_exit(fault_exit) == "exception 0xC0000005 (access violation)");
#else
    CHECK(describe_exit(fault_exit) == "signal 11 (SIGSEGV)");
    CHECK(describe_exit(-40) == "signal 40");
#endif
}

TEST_CASE("the last lines of a log") {
    CHECK(last_lines("a\nb\nc\n", 2) == "b\nc");
    CHECK(last_lines("a\nb\nc", 5) == "a\nb\nc");
    CHECK(last_lines("\nabc", 2) == "\nabc");
    CHECK(last_lines("abc", 1) == "abc");
    CHECK(last_lines("abc", 0).empty());
    CHECK(last_lines("", 3).empty());
}

TEST_CASE("the report the game made of the run that stopped") {
    CommandReport said;
    said.take({"report-zip", "/saves/reports/verdite1-report-1.zip"});
    said.take({"report-url", "https://github.com/verdite-project/verdite1/issues/new?template=report.yml"});
    said.take({"done", ""});
    const std::optional<MadeReport> made = made_report(said);
    REQUIRE(made.has_value());
    CHECK(made.value_or(MadeReport{}).zip == "/saves/reports/verdite1-report-1.zip");

    CommandReport failed;
    failed.take({"error", "The report could not be saved"});
    CHECK_FALSE(made_report(failed).has_value());
    CommandReport cut_short;
    cut_short.take({"report-zip", "/saves/reports/r.zip"});
    cut_short.take({"report-url", "https://github.com/x"});
    CHECK_FALSE(made_report(cut_short).has_value());
    CommandReport elsewhere;
    elsewhere.take({"report-zip", "/saves/reports/r.zip"});
    elsewhere.take({"report-url", "file:///etc/passwd"});
    elsewhere.take({"done", ""});
    CHECK_FALSE(made_report(elsewhere).has_value());
}

TEST_CASE("a report is made of the crash report's folder, or of the run alone") {
    GameStopped crash;
    crash.report_folder = "/saves/crashes/crash-1";
    CHECK(make_report_args(crash) == std::vector<std::string>{"--make-report", "/saves/crashes/crash-1"});
    GameStopped killed;
    killed.kind = StopKind::no_report;
    CHECK(make_report_args(killed) == std::vector<std::string>{"--make-report"});
}
