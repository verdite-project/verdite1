#pragma once
// What port/ext/hands.cpp shares with the cards' drawing, port/ext/hands_hud.cpp.
#include "hands_cards.h"

namespace kf::ext {

const HandsOptions &hands_options();
const HandMoments &hands_moments(HandKind kind);
std::uint64_t hands_touched_ns();
// How many of an item the player carries that no one else in the room wears.
int hands_item_count(u8 item);

} // namespace kf::ext
