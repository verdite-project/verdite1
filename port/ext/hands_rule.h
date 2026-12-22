#pragma once
// The rules behind kf/platform/hands.h, with no game state: stepping between slots, putting a value
// in one, the slots following what the game has equipped, and the slots as a line of text.
#include <kf/platform/hands.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace kf::ext {

struct Hands {
    std::array<Hand, hand_kind_count> hands{};
    Hand &operator[](HandKind kind) { return hands[static_cast<std::size_t>(kind)]; }
    const Hand &operator[](HandKind kind) const { return hands[static_cast<std::size_t>(kind)]; }
    friend bool operator==(const Hands &, const Hands &) = default;
};

enum class HandStep : u8 { Next, Previous };
using HandUsable = std::function<bool(HandValue)>;

// Whether a slot of this kind may hold the value: the numbers the game's own tables have.
bool hand_value_valid(HandKind kind, HandValue value);

// The next slot round from the one in use that usable takes, or nothing when no other is.
std::optional<std::size_t> hand_next_slot(const Hand &hand, HandKind kind, HandStep step, const HandUsable &usable);

// The slot in hand takes what the game has equipped. If another slot held that, it gets what was in
// hand, so equipping the other weapon in the menu trades the two.
Hand hand_following(Hand hand, HandKind kind, HandValue equipped);

// What putting the value in the slot comes to; hand_after_put is the hand once it is done.
HandPut hand_put(const Hand &hand, HandKind kind, std::size_t slot, HandValue value);
Hand hand_after_put(Hand hand, HandKind kind, std::size_t slot, HandValue value);

// "hands 1 weapon 0 i0 i5 spell 1 m4 - hotkey 0 i43 - - m0 -", a file kept beside a save. Read back
// whole or not at all: it comes from outside the program.
std::string hands_text(const Hands &hands);
std::optional<Hands> hands_from_text(std::string_view text);

} // namespace kf::ext
