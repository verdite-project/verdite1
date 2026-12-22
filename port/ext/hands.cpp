// Quick slots (kf/platform/hands.h): the swaps and the hotkeys in play, done as the game's own menu
// does them, and the slots kept beside each save.
#include "hands_rule.h"
#include "hands_state.h"

#include <kf/game/game.h>
#include <kf/game/magic.h>
#include <kf/game/menu.h>
#include <kf/game/player.h>
#include <kf/platform/coop.h>
#include <kf/platform/host.h>

#include <cstdio>

namespace kf {
namespace {

using ext::HandStep;

constexpr int weapon_wait_most_vblanks = 120;   // how long a weapon swap waits for a swing to end

struct HandsState {
    HandsOptions options;
    ext::Hands hands;
    std::array<ext::HandMoments, hand_kind_count> moments{};
    std::uint64_t touched_ns = 0;
    int weapon_wait_vblanks = 0;   // above 0: a swap waits for the swing
};
HandsState state;

ext::HandMoments &moments_of(HandKind kind) { return state.moments[static_cast<std::size_t>(kind)]; }

HandValue equipped(HandKind kind) {
    if (kind == HandKind::Weapon && player_state.equipped_weapon_id != KF_OBJECT_NONE)
        return {HandHolds::Item, kf_enum_encode<u8>(player_state.equipped_weapon_id)};
    if (kind == HandKind::Spell && player_state.selected_magic_id != KF_MAGIC_NONE)
        return {HandHolds::Magic, kf_enum_encode<u8>(player_state.selected_magic_id)};
    return {};
}

bool magic_learned(u8 id) { return effect_state.magic.entries[id].learned == KF_MAGIC_LEARNED; }

// Whether a slot's value is there to use now. An empty weapon or spell slot is: the bare hand, no spell.
bool usable(HandKind kind, HandValue value) {
    switch (value.holds) {
    case HandHolds::Item: return ext::hands_item_count(value.id) > 0;
    case HandHolds::Magic: return magic_learned(value.id);
    case HandHolds::Nothing: break;
    }
    return kind != HandKind::Hotkey;
}

// The slots in hand take what the game has equipped, and a weapon or spell no longer the player's
// leaves its slot. A hotkey keeps an item used up, for when more are found.
void follow_game() {
    for (const HandKind kind : {HandKind::Weapon, HandKind::Spell}) {
        Hand &hand = state.hands[kind];
        hand = ext::hand_following(hand, kind, equipped(kind));
        for (std::size_t slot = 0; slot < hand_slot_count(kind); ++slot)
            if (slot != hand.in_use && !usable(kind, hand.slots[slot]))
                hand.slots[slot] = {};
    }
}

void refuse(HandKind kind) {
    moments_of(kind).refused_ns = host_clock_ns();
    menu_play_input_sound(MENU_SOUND_CANCEL_OR_ERROR);
}

// The game holds the value as its equipment menu would have it.
void take_in_hand(HandKind kind, HandValue value) {
    if (kind == HandKind::Weapon) {
        const KfObjectId weapon = value.holds == HandHolds::Item ? kf_enum_decode<KfObjectId>(value.id) : KF_OBJECT_NONE;
        player_state.equipped_weapon_id = weapon;
        player_equip_weapon(weapon);
    } else if (kind == HandKind::Spell) {
        player_select_magic(value.holds == HandHolds::Magic ? kf_enum_decode<KfEffectKind>(value.id) : KF_MAGIC_NONE);
    }
}

void step(HandKind kind, HandStep way) {
    Hand &hand = state.hands[kind];
    const auto slot = ext::hand_next_slot(hand, kind, way, [kind](HandValue value) { return usable(kind, value); });
    if (!slot || (hand.slots[*slot] == HandValue{} && hand.slots[hand.in_use] == HandValue{})) {
        refuse(kind);
        return;
    }
    hand.in_use = *slot;
    take_in_hand(kind, hand.slots[*slot]);
    moments_of(kind).changed_ns = host_clock_ns();
    menu_play_input_sound(MENU_SOUND_CURSOR);
}

// The hotkey in use, used as the menu's Use item and Use magic do.
void use_hotkey() {
    const Hand &hand = state.hands[HandKind::Hotkey];
    const HandValue value = hand.slots[hand.in_use];
    if (!usable(HandKind::Hotkey, value)) {
        refuse(HandKind::Hotkey);
        return;
    }
    if (value.holds == HandHolds::Magic) {
        if (menu_cast_magic(kf_enum_decode<KfEffectKind>(value.id)))
            menu_play_input_sound(MENU_SOUND_CONFIRM);
        else
            refuse(HandKind::Hotkey);
        return;
    }
    const auto item = kf_enum_decode<KfObjectId>(value.id);
    menu_play_input_sound(MENU_SOUND_CONFIRM);
    menu_consume_item(item);
    player_use_item(item);
}

// A swap pressed mid-swing waits for its end, as the game opens no menu until then.
void update_weapon_swap(bool pressed) {
    if (pressed)
        state.weapon_wait_vblanks = weapon_wait_most_vblanks;
    if (state.weapon_wait_vblanks <= 0)
        return;
    if (player_state.weapon_attack_phase == KF_WEAPON_ATTACK_INACTIVE) {
        state.weapon_wait_vblanks = 0;
        step(HandKind::Weapon, HandStep::Next);
        return;
    }
    state.weapon_wait_vblanks -= world_update_vblanks;
    if (state.weapon_wait_vblanks <= 0)
        refuse(HandKind::Weapon);
}

} // namespace

namespace ext {

const HandsOptions &hands_options() { return state.options; }
const HandMoments &hands_moments(HandKind kind) { return moments_of(kind); }
std::uint64_t hands_touched_ns() { return state.touched_ns; }

int hands_item_count(u8 item) {
    return item_stock[kf_enum_encode<u8>(KF_ITEM_STOCK_PLAYER)][item] - coop_worn_by_others(item);
}

} // namespace ext

void hands_set_options(const HandsOptions &options) {
    if (options.enabled && !state.options.enabled)
        state.touched_ns = host_clock_ns();
    state.options = options;
}

bool hands_enabled() { return state.options.enabled; }

void hands_update(u32 pressed) {
    if (!hands_enabled()) {
        state.weapon_wait_vblanks = 0;
        return;
    }
    follow_game();
    if (pressed != 0)
        state.touched_ns = host_clock_ns();
    const auto has = [pressed](Action action) { return (pressed & action_bit(action)) != 0; };
    update_weapon_swap(has(Action::weapon_swap));
    if (has(Action::spell_swap))
        step(HandKind::Spell, HandStep::Next);
    if (has(Action::hotkey_next))
        step(HandKind::Hotkey, HandStep::Next);
    if (has(Action::hotkey_previous))
        step(HandKind::Hotkey, HandStep::Previous);
    if (has(Action::hotkey_use))
        use_hotkey();
}

const Hand &hands_hand(HandKind kind) {
    follow_game();
    return state.hands[kind];
}

HandPut hands_put(HandKind kind, std::size_t slot, HandValue value) {
    follow_game();
    if (!ext::hand_value_valid(kind, value))
        return HandPut::Elsewhere;
    Hand &hand = state.hands[kind];
    const HandPut put = ext::hand_put(hand, kind, slot, value);
    hand = ext::hand_after_put(hand, kind, slot, value);
    return put;
}

void hands_save(SaveSlot slot) {
    // Slots never used leave no file, and take away one from a game saved here before.
    if (hands_enabled())
        follow_game();
    const std::string text = state.hands == ext::Hands{} ? std::string() : ext::hands_text(state.hands);
    if (const auto result = save_hands_write(slot, text); result != SaveFileResult::Ok && result != SaveFileResult::Unavailable)
        std::printf("[hands] cannot keep the slots with this save (%d)\n", static_cast<int>(result));
}

void hands_load(SaveSlot slot) {
    hands_reset();
    std::string text;
    if (save_hands_read(slot, text) != SaveFileResult::Ok)
        return;
    if (const auto hands = ext::hands_from_text(text))
        state.hands = *hands;
    else
        std::printf("[hands] this save's slots cannot be read; they start empty\n");
}

void hands_reset() {
    state.hands = {};
    state.moments = {};
    state.weapon_wait_vblanks = 0;
    state.touched_ns = host_clock_ns();
}

} // namespace kf
