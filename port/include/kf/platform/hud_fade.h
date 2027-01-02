#ifndef KF_PLATFORM_HUD_FADE_H
#define KF_PLATFORM_HUD_FADE_H
// PC extension: the HUD's fade when idle, from the Holyland port (docs/verdite-port.md, "HUD fade").
// The gauges, the status icon, the compass and the quick slots' cards fade together after a few seconds
// in which nothing they show happened, and come back when something does. Walking and looking about do
// not bring them back. Off by default; the game's own state is only read. Game thread only.
// Kept by port/ext/hud_fade.cpp.
#include <kf/lib/types.h>

namespace kf {

// Dim: down to a quarter. Hide: down to nothing.
enum class HudFade : u8 { Off, Dim, Hide, count };

// Shows the HUD for a while, so a change is seen.
void hud_fade_set(HudFade fade);
HudFade hud_fade();

// What the HUD shows, as one frame finds it.
struct HudSighting {
    s32 hp = 0, hp_most = 0, mp = 0;
    s32 attack_charge = 0, magic_charge = 0;
    bool attacking = false;   // a swing is under way
    bool ailing = false;      // a status icon shows
};
// Once per game frame, before its HUD is drawn: how opaque the HUD is, 0 to 1. Always 1 when off.
float hud_fade_update(const HudSighting &seen);
// The same, as last worked out.
float hud_fade_opacity();

} // namespace kf

#endif // KF_PLATFORM_HUD_FADE_H
