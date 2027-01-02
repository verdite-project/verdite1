#include "hud_fade_rule.h"

#include <algorithm>
#include <cstdlib>

namespace kf::ext {
namespace {

// Single points are left out: slow healing and draining armour move one at a time, and the HUD would
// never fade.
bool moved(s32 from, s32 to) { return std::abs(to - from) > 1; }

// What holds the HUD in view for as long as it lasts.
bool held(const HudSighting &seen) { return seen.attacking || seen.ailing || seen.hp * 4 <= seen.hp_most; }

// A gauge's every step counts, so the HUD stays until a swing's or a spell's gauge has filled again.
bool happened(const HudMoment &last, const HudMoment &now) {
    return moved(last.seen.hp, now.seen.hp) || moved(last.seen.mp, now.seen.mp) ||
           last.seen.attack_charge != now.seen.attack_charge || last.seen.magic_charge != now.seen.magic_charge ||
           last.slot_key_ns != now.slot_key_ns;
}

float share(std::uint64_t part_ns, std::uint64_t whole_ns) {
    return static_cast<float>(part_ns) / static_cast<float>(whole_ns);
}

} // namespace

HudTrack hud_fade_step(const HudTrack &before, const HudMoment &moment, HudFade fade) {
    const std::uint64_t now_ns = moment.now_ns;
    HudTrack track{true, moment, now_ns, 1};
    if (fade == HudFade::Off || !before.known || now_ns < before.last.now_ns || now_ns - before.last.now_ns > hud_gap_ns)
        return track;
    if (!held(moment.seen) && !happened(before.last, moment))
        track.woken_ns = before.woken_ns;
    const std::uint64_t elapsed_ns = now_ns - before.last.now_ns;
    const std::uint64_t idle_ns = now_ns - track.woken_ns;
    if (idle_ns <= hud_idle_ns) {
        track.opacity = std::min(1.0f, before.opacity + share(elapsed_ns, hud_rise_ns));
        return track;
    }
    const float least = fade == HudFade::Dim ? hud_dim_opacity : 0.0f;
    const std::uint64_t falling_ns = std::min(elapsed_ns, idle_ns - hud_idle_ns);
    track.opacity = std::max(least, before.opacity - (1 - least) * share(falling_ns, hud_fall_ns));
    return track;
}

} // namespace kf::ext
