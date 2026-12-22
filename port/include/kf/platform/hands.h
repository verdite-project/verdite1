#ifndef KF_PLATFORM_HANDS_H
#define KF_PLATFORM_HANDS_H
// PC extension: quick slots, from the Holyland port (docs/verdite-port.md, "Quick slots"). The right
// hand keeps two weapons and the left two spells, swapped with one press in play, and five hotkeys
// each hold an item or a menu spell to use without opening the menu. The slot in hand is always what
// the game itself has equipped, so its menu, its saves and the slots cannot disagree. Off by default;
// off, nothing here changes the game. Everything runs on the game's thread.
// Kept by port/ext/hands.cpp, the cards drawn by port/ext/hands_hud.cpp.
#include <kf/lib/types.h>
#include <kf/platform/saves.h>

#include <array>
#include <cstddef>

namespace kf {

enum class HandKind : u8 { Weapon, Spell, Hotkey, count };
inline constexpr std::size_t hand_kind_count = static_cast<std::size_t>(HandKind::count);

// What a slot holds: an item (KfObjectId) or a spell (KfEffectKind) by its number.
enum class HandHolds : u8 { Nothing, Item, Magic };
struct HandValue {
    HandHolds holds = HandHolds::Nothing;
    u8 id = 0;
    friend bool operator==(const HandValue &, const HandValue &) = default;
};

// Two slots for a weapon or a spell, five for the hotkeys; the slots past them stay empty.
inline constexpr std::size_t hand_slot_capacity = 5;
std::size_t hand_slot_count(HandKind kind);
struct Hand {
    std::size_t in_use = 0;   // the slot in hand; for the hotkeys, the one the use key takes
    std::array<HandValue, hand_slot_capacity> slots{};
    friend bool operator==(const Hand &, const Hand &) = default;
};

// ---- the settings ----

enum class HandsCorner : u8 { BottomLeft, BottomRight, TopRight, TopLeft, count };
enum class HandsLayout : u8 { Cross, Row, count };   // Cross: the hotkey's card, the middle one, lower
enum class HandsCards : u8 { Tall, Square, count };
inline constexpr float hands_scale_least = 0.4f, hands_scale_most = 1.0f;

struct HandsOptions {
    bool enabled = false;
    bool fade = true;   // the cards fade once no slot key has been pressed for a while
    float scale = 1;    // of the cards, hands_scale_least to _most
    HandsCorner corner = HandsCorner::BottomLeft;
    HandsLayout layout = HandsLayout::Cross;
    HandsCards cards = HandsCards::Tall;
};
void hands_set_options(const HandsOptions &options);
bool hands_enabled();

// ---- in play ----

// One update of play in which the player is in control, with the slot keys pressed since the update
// before (action_bit; the host's host_take_hand_presses).
void hands_update(u32 pressed);
// The cards, drawn with the HUD; nothing while the HUD is hidden or the slots are off.
void hands_draw();

// ---- the menus' "Put in" box ----

// What putting a value in a slot comes to. The menu equips on Equip itself; the rest is done.
enum class HandPut : u8 {
    Equip,       // the slot in hand: the game is to equip it
    Kept,        // now in the slot
    TakenOut,    // the hotkey held it already, and is now empty
    Elsewhere,   // refused: another slot holds it
    Nothing      // the slot holds it already
};
const Hand &hands_hand(HandKind kind);
HandPut hands_put(HandKind kind, std::size_t slot, HandValue value);

// ---- the saves ----

// The slots kept beside a save (slot1.hands, quick.hands ...); a save without them empties the slots.
void hands_save(SaveSlot slot);
void hands_load(SaveSlot slot);
// A new game, or another world's character: nothing in any slot.
void hands_reset();

} // namespace kf

#endif // KF_PLATFORM_HANDS_H
