#include "hands_cards.h"

#include <algorithm>

namespace kf::ext {
namespace {

constexpr float picture_width = 320, picture_height = 240;
constexpr float card_width = 35, tall_height = 40, square_height = 35;
constexpr float card_gap = 1.5f;
constexpr float cards_width = 3 * card_width + 2 * card_gap;
constexpr float cross_drop = 12;      // the middle card below the others
constexpr float side_margin = 10;     // the HP panel's left (hud_sprites)
constexpr float end_margin = 8;
constexpr float hud_bottom = 50;      // the compass, the lowest of the HUD
constexpr float below_hud = 4;

constexpr std::uint64_t ns_per_ms = 1000000;
constexpr std::uint64_t idle_ns = 4000 * ns_per_ms;
constexpr std::uint64_t fade_ns = 800 * ns_per_ms;
constexpr std::uint64_t glow_ns = 150 * ns_per_ms;
constexpr std::uint64_t refusal_ns = 250 * ns_per_ms;
constexpr float faded_opacity = 0.25f;

struct CornerPlace {
    bool right, bottom;
};
constexpr std::array<CornerPlace, static_cast<std::size_t>(HandsCorner::count)> corner_places = {{
    {false, true}, {true, true}, {true, false}, {false, false}}};

int column_of(HandKind kind) {
    switch (kind) {
    case HandKind::Spell: return 0;
    case HandKind::Hotkey: return 1;
    case HandKind::Weapon:
    case HandKind::count: break;
    }
    return 2;
}

// 1 at the moment, down to 0 once length has passed.
float remaining(std::optional<std::uint64_t> at_ns, std::uint64_t now_ns, std::uint64_t length_ns) {
    if (!at_ns || now_ns < *at_ns || now_ns - *at_ns >= length_ns)
        return 0;
    return 1 - static_cast<float>(now_ns - *at_ns) / static_cast<float>(length_ns);
}

float idle_opacity(std::uint64_t touched_ns, std::uint64_t now_ns) {
    const std::uint64_t idle = now_ns > touched_ns ? now_ns - touched_ns : 0;
    if (idle <= idle_ns)
        return 1;
    const float gone = std::min(static_cast<float>(idle - idle_ns) / static_cast<float>(fade_ns), 1.0f);
    return 1 - (1 - faded_opacity) * gone;
}

} // namespace

CardRect hands_card_rect(const HandsOptions &options, HandKind kind) {
    const float scale = std::clamp(options.scale, hands_scale_least, hands_scale_most);
    const float height = options.cards == HandsCards::Tall ? tall_height : square_height;
    const float drop = options.layout == HandsLayout::Cross ? cross_drop : 0;
    const CornerPlace corner = corner_places[static_cast<std::size_t>(options.corner)];
    const float left = corner.right ? picture_width - side_margin - cards_width * scale : side_margin;
    const float top = corner.bottom ? picture_height - end_margin - (height + drop) * scale : hud_bottom + below_hud;
    CardRect card;
    card.left = left + static_cast<float>(column_of(kind)) * (card_width + card_gap) * scale;
    card.top = top + (kind == HandKind::Hotkey ? drop * scale : 0);
    card.right = card.left + card_width * scale;
    card.bottom = card.top + height * scale;
    return card;
}

CardLook hands_card_look(const HandMoments &moments, std::uint64_t touched_ns, std::uint64_t now_ns, bool fades) {
    return {fades ? idle_opacity(touched_ns, now_ns) : 1.0f, remaining(moments.changed_ns, now_ns, glow_ns),
            remaining(moments.refused_ns, now_ns, refusal_ns)};
}

} // namespace kf::ext
