#pragma once
// Where the quick slots' three cards are on the HUD and how they look at a moment, with no game state.
// Positions are the original 320 x 240 pixels; the caller adds the widescreen shift.
#include <kf/platform/hands.h>

#include <cstdint>
#include <optional>

namespace kf::ext {

struct CardRect {
    float left = 0, top = 0, right = 0, bottom = 0;
    float width() const { return right - left; }
    float height() const { return bottom - top; }
};

// The spell on the left, the hotkey in the middle, the weapon on the right.
CardRect hands_card_rect(const HandsOptions &options, HandKind kind);

// When a hand last changed, and when a press on it was last refused, on the host's clock.
struct HandMoments {
    std::optional<std::uint64_t> changed_ns, refused_ns;
};
struct CardLook {
    float opacity = 1;   // of everything on the card
    float glow = 0;      // 1 as the hand changes, then gone
    float refusal = 0;   // 1 as a press is refused, then gone
};
// touched_ns: the last press on any slot key, or the moment the cards first came up.
CardLook hands_card_look(const HandMoments &moments, std::uint64_t touched_ns, std::uint64_t now_ns, bool fades);

} // namespace kf::ext
