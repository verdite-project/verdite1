#include <kf/platform/fast_forward.h>

#include <doctest/doctest.h>

using namespace kf;

namespace {
constexpr FastForwardInput idle{false, false, true};
constexpr FastForwardInput key_down{true, false, true};
constexpr FastForwardInput pad_down{false, true, true};
constexpr FastForwardInput key_down_no_pad{true, false, false};
constexpr FastForwardInput idle_no_pad{false, false, false};

// One press and release of the pad's button; whether the game then runs fast.
bool tap_pad(FastForward *state) {
    static_cast<void>(fast_forward_update(state, pad_down));
    return fast_forward_update(state, idle);
}
} // namespace

TEST_CASE("a key fast forwards while it is down") {
    FastForward state;
    CHECK_FALSE(fast_forward_update(&state, idle));
    CHECK(fast_forward_update(&state, key_down));
    CHECK(fast_forward_update(&state, key_down));
    CHECK_FALSE(fast_forward_update(&state, idle));
    CHECK(fast_forward_update(&state, key_down_no_pad));
    CHECK_FALSE(fast_forward_update(&state, idle_no_pad));
}

TEST_CASE("a pad button toggles fast forward when it is let go") {
    FastForward state;
    CHECK_FALSE(fast_forward_update(&state, pad_down));
    CHECK_FALSE(fast_forward_update(&state, pad_down));
    CHECK(fast_forward_update(&state, idle));
    CHECK(fast_forward_update(&state, idle));
    CHECK(fast_forward_update(&state, pad_down));
    CHECK_FALSE(fast_forward_update(&state, idle));
}

TEST_CASE("a key held over the pad's toggle leaves the toggle as it was") {
    FastForward state;
    CHECK(tap_pad(&state));
    CHECK(fast_forward_update(&state, key_down));
    CHECK(fast_forward_update(&state, idle));
    CHECK_FALSE(tap_pad(&state));
}

TEST_CASE("a cancelled pad press does not toggle, and keeps a toggle that is on") {
    FastForward state;
    CHECK_FALSE(fast_forward_update(&state, pad_down));
    fast_forward_cancel_press(&state);
    CHECK_FALSE(fast_forward_update(&state, idle));

    CHECK(tap_pad(&state));
    CHECK(fast_forward_update(&state, pad_down));
    fast_forward_cancel_press(&state);
    CHECK(fast_forward_update(&state, idle));
}

TEST_CASE("the toggle goes off when no pad control has the action any more") {
    FastForward state;
    CHECK(tap_pad(&state));
    CHECK_FALSE(fast_forward_update(&state, idle_no_pad));
    CHECK_FALSE(fast_forward_update(&state, idle));
}
