#pragma once
// The rule behind kf/platform/hud_fade.h: what wakes the HUD and its timing, with no game state.
#include <kf/platform/hud_fade.h>

#include <cstdint>

namespace kf::ext {

inline constexpr std::uint64_t hud_ns_per_ms = 1000000;
inline constexpr std::uint64_t hud_idle_ns = 4000 * hud_ns_per_ms;    // with nothing happening, then
inline constexpr std::uint64_t hud_fall_ns = 800 * hud_ns_per_ms;     // from shown to gone (Hide) or to Dim's quarter
inline constexpr std::uint64_t hud_rise_ns = 125 * hud_ns_per_ms;     // and back
inline constexpr std::uint64_t hud_gap_ns = 500 * hud_ns_per_ms;      // no frame for this long: a menu or a load
inline constexpr float hud_dim_opacity = 0.25f;

struct HudMoment {
    HudSighting seen;
    std::uint64_t slot_key_ns = 0;   // the last press on a quick slot's key
    std::uint64_t now_ns = 0;        // the host's clock
};

// What is remembered between frames.
struct HudTrack {
    bool known = false;   // a frame has been seen
    HudMoment last;
    std::uint64_t woken_ns = 0;
    float opacity = 1;
};

// The HUD after a frame that found it as moment says.
HudTrack hud_fade_step(const HudTrack &before, const HudMoment &moment, HudFade fade);

} // namespace kf::ext
