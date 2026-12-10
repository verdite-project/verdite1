#include <kf/platform/update_phase.h>

#include <doctest/doctest.h>

using namespace kf;

namespace {
constexpr std::uint64_t ms = 1'000'000;
constexpr std::uint64_t tick_end = 16 * ms;   // the gate opened at 0

UpdatePhase holding(std::uint64_t held_ns) {
    UpdatePhase phase;
    phase.update_took(held_ns);
    return phase;
}
} // namespace

TEST_CASE("update phase: no hold known yet, or a frame not due, starts at once") {
    CHECK(UpdatePhase{}.start_ns(0, 1 * ms, tick_end) == 0);
    CHECK(holding(5 * ms).start_ns(2 * ms, 2 * ms, tick_end) == 2 * ms);   // due now: the wait already showed it
    CHECK(holding(5 * ms).start_ns(2 * ms, 1 * ms, tick_end) == 2 * ms);
}

TEST_CASE("update phase: done before the frame is due, it starts at once") {
    CHECK(holding(4 * ms).start_ns(0, 4 * ms, tick_end) == 0);
    CHECK(holding(4 * ms).start_ns(0, 7 * ms, tick_end) == 0);
}

TEST_CASE("update phase: a frame due while it would run is shown first") {
    CHECK(holding(5 * ms).start_ns(0, 1 * ms, tick_end) == 1 * ms);
    CHECK(holding(5 * ms).start_ns(0, 4 * ms, tick_end) == 4 * ms);
}

TEST_CASE("update phase: never waits into the next tick") {
    CHECK(holding(10 * ms).start_ns(0, 5 * ms, tick_end) == 5 * ms);
    CHECK(holding(10 * ms).start_ns(0, 6 * ms, tick_end) == 0);   // 6 + 10 reaches the tick's end
    CHECK(holding(20 * ms).start_ns(0, 1 * ms, tick_end) == 0);
}

TEST_CASE("update phase: the hold rises at once and falls slowly") {
    UpdatePhase phase = holding(8 * ms);
    phase.update_took(0);
    CHECK(phase.start_ns(0, 6 * ms, tick_end) == 6 * ms);   // 7 of 8 left: still past the frame
    for (int i = 0; i < 40; ++i)
        phase.update_took(1 * ms);
    CHECK(phase.start_ns(0, 2 * ms, tick_end) == 0);
    phase.update_took(9 * ms);
    CHECK(phase.start_ns(0, 6 * ms, tick_end) == 6 * ms);
}
