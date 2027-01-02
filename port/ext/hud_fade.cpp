#include <kf/platform/hands.h>
#include <kf/platform/host.h>

#include "hands_state.h"
#include "hud_fade_rule.h"

namespace kf {
namespace {

struct HudFadeState {
    HudFade fade = HudFade::Off;
    ext::HudTrack track;
};
HudFadeState state;

} // namespace

void hud_fade_set(HudFade fade) {
    if (fade == state.fade)
        return;
    state.fade = fade;
    state.track = {};
}

HudFade hud_fade() { return state.fade; }

float hud_fade_update(const HudSighting &seen) {
    const std::uint64_t slot_key_ns = hands_enabled() ? ext::hands_touched_ns() : 0;
    state.track = ext::hud_fade_step(state.track, {seen, slot_key_ns, host_clock_ns()}, state.fade);
    return state.track.opacity;
}

float hud_fade_opacity() { return state.track.opacity; }

} // namespace kf
