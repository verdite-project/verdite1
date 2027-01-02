#include "../ext/hud_fade_rule.h"

#include <doctest/doctest.h>

#include <array>

using namespace kf;
using namespace kf::ext;

namespace {

constexpr std::uint64_t frame_ns = 1000 * hud_ns_per_ms / 15;
constexpr HudSighting calm{50, 60, 20, 5000, 5000, false, false};

// The HUD after frames at 15 a second for length_ns that each found it as seen.
HudTrack run(HudTrack track, const HudSighting &seen, std::uint64_t length_ns, HudFade fade = HudFade::Hide) {
    const std::uint64_t end_ns = track.last.now_ns + length_ns;
    while (track.last.now_ns < end_ns)
        track = hud_fade_step(track, {seen, track.last.slot_key_ns, track.last.now_ns + frame_ns}, fade);
    return track;
}

HudTrack faded(HudFade fade = HudFade::Hide) { return run({}, calm, hud_idle_ns + 2 * hud_fall_ns, fade); }

// Whether one frame that found it as seen brings a faded HUD back.
bool wakes(const HudSighting &seen) { return run(faded(), seen, frame_ns).opacity > 0; }

} // namespace

TEST_CASE("an idle HUD stays a while, then fades to the setting's least") {
    CHECK(run({}, calm, hud_idle_ns - frame_ns).opacity == 1.0f);
    const float falling = run({}, calm, hud_idle_ns + hud_fall_ns / 2).opacity;
    CHECK(falling > 0.3f);
    CHECK(falling < 0.7f);
    CHECK(faded(HudFade::Dim).opacity == doctest::Approx(hud_dim_opacity));
    CHECK(faded(HudFade::Hide).opacity == 0.0f);
    CHECK(faded(HudFade::Off).opacity == 1.0f);
}

TEST_CASE("the HUD falls in the same time at any frame rate") {
    HudTrack track = hud_fade_step({}, {calm, 0, 0}, HudFade::Hide);
    const std::uint64_t until_ns = hud_idle_ns + hud_fall_ns / 2;
    for (std::uint64_t now_ns = 0; now_ns <= until_ns; now_ns += 4 * hud_ns_per_ms)
        track = hud_fade_step(track, {calm, 0, now_ns}, HudFade::Hide);
    CHECK(track.opacity == doctest::Approx(0.5f).epsilon(0.02));
}

TEST_CASE("what the gauges show brings a faded HUD back") {
    CHECK_FALSE(wakes(calm));
    HudSighting seen = calm;
    seen.hp = 42;
    CHECK(wakes(seen));
    seen = calm;
    seen.mp = 12;
    CHECK(wakes(seen));
    seen = calm;
    seen.attack_charge = 0;
    CHECK(wakes(seen));
    seen = calm;
    seen.magic_charge = 0;
    CHECK(wakes(seen));
}

TEST_CASE("a point of slow healing does not bring it back") {
    HudSighting seen = calm;
    seen.hp = 51;
    CHECK_FALSE(wakes(seen));
}

TEST_CASE("it stays while the player swings, ails or is nearly dead") {
    constexpr std::array<HudSighting, 3> holding = {{{50, 60, 20, 5000, 5000, true, false},
                                                     {50, 60, 20, 5000, 5000, false, true},
                                                     {15, 60, 20, 5000, 5000, false, false}}};
    for (const HudSighting &seen : holding)
        CHECK(run({}, seen, 3 * hud_idle_ns).opacity == 1.0f);
}

TEST_CASE("a woken HUD rises quickly from where it was and is timed afresh") {
    HudSighting hurt = calm;
    hurt.hp = 30;
    const HudTrack rising = run(faded(), hurt, frame_ns);
    CHECK(rising.opacity > 0.0f);
    CHECK(rising.opacity < 1.0f);
    CHECK(run(rising, hurt, hud_rise_ns).opacity == 1.0f);
    CHECK(run(rising, hurt, hud_idle_ns - 2 * frame_ns).opacity == 1.0f);
    CHECK(run(rising, hurt, hud_idle_ns + 2 * hud_fall_ns).opacity == 0.0f);
}

TEST_CASE("a quick slot's key brings it back") {
    const HudTrack track = faded();
    const std::uint64_t now_ns = track.last.now_ns + frame_ns;
    CHECK(hud_fade_step(track, {calm, now_ns, now_ns}, HudFade::Hide).opacity > 0.0f);
}

TEST_CASE("play going on after a menu or a load starts with the HUD shown") {
    const HudTrack track = faded();
    CHECK(hud_fade_step(track, {calm, 0, track.last.now_ns + 2 * hud_gap_ns}, HudFade::Hide).opacity == 1.0f);
    CHECK(hud_fade_step(track, {calm, 0, 0}, HudFade::Hide).opacity == 1.0f);   // a clock set back
}
