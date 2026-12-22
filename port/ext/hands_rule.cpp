#include "hands_rule.h"

#include <kf/game/magic.h>
#include <kf/lib/item_types.h>

#include <charconv>
#include <vector>

namespace kf {

std::size_t hand_slot_count(HandKind kind) {
    switch (kind) {
    case HandKind::Weapon:
    case HandKind::Spell: return 2;
    case HandKind::Hotkey: return hand_slot_capacity;
    case HandKind::count: break;
    }
    return 0;
}

} // namespace kf

namespace kf::ext {
namespace {

constexpr std::string_view text_heading = "hands 1";
constexpr std::array<std::string_view, hand_kind_count> kind_names = {"weapon", "spell", "hotkey"};

constexpr int item_number(KfObjectId id) { return static_cast<int>(id); }
constexpr int magic_number(KfEffectKind id) { return static_cast<int>(id); }

bool within(int id, int first, int end) { return id >= first && id < end; }

bool weapon(int item) { return within(item, item_number(KF_ITEM_SHORT_SWORD), item_number(KF_ITEM_IRON_MASK)); }

// The items the Use list confirms: not the maps, which open a screen of their own.
bool usable_item(int item) {
    if (item == item_number(KF_ITEM_WATCHMAN_MAP) || item == item_number(KF_ITEM_SORCERER_MAP))
        return false;
    return within(item, item_number(KF_ITEM_VERDITE), item_number(KF_ITEM_LIGHT_RING)) ||
           within(item, item_number(KF_ITEM_GOLD_CROSS), KF_ITEM_COUNT);
}

bool attack_spell(int magic) { return within(magic, magic_number(KF_MAGIC_LIGHTNING_BOLT), KF_MAGIC_PLAYER_COUNT); }
bool menu_spell(int magic) {
    return within(magic, magic_number(KF_MAGIC_HEALING), magic_number(KF_MAGIC_LIGHTNING_BOLT));
}

std::string value_text(HandValue value) {
    switch (value.holds) {
    case HandHolds::Item: return "i" + std::to_string(value.id);
    case HandHolds::Magic: return "m" + std::to_string(value.id);
    case HandHolds::Nothing: break;
    }
    return "-";
}

template <typename Number> std::optional<Number> number_from(std::string_view text) {
    Number number{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end != text.data() + text.size())
        return std::nullopt;
    return number;
}

std::optional<HandValue> value_from(std::string_view text) {
    if (text == "-")
        return HandValue{};
    if (text.empty() || (text.front() != 'i' && text.front() != 'm'))
        return std::nullopt;
    const std::optional<u8> id = number_from<u8>(text.substr(1));
    if (!id)
        return std::nullopt;
    return HandValue{text.front() == 'i' ? HandHolds::Item : HandHolds::Magic, *id};
}

std::vector<std::string_view> words_of(std::string_view text) {
    constexpr std::string_view blanks = " \r\n";
    std::vector<std::string_view> words;
    for (std::size_t at = text.find_first_not_of(blanks); at != std::string_view::npos;) {
        const std::size_t end = std::min(text.find_first_of(blanks, at), text.size());
        words.push_back(text.substr(at, end - at));
        at = text.find_first_not_of(blanks, end);
    }
    return words;
}

// One hand's words: its name, the slot in use, then its slots.
std::optional<Hand> hand_from(std::span<const std::string_view> words, HandKind kind) {
    if (words[0] != kind_names[static_cast<std::size_t>(kind)])
        return std::nullopt;
    const auto in_use = number_from<std::size_t>(words[1]);
    if (!in_use || *in_use >= hand_slot_count(kind))
        return std::nullopt;
    Hand hand{*in_use, {}};
    for (std::size_t slot = 0; slot < hand_slot_count(kind); ++slot) {
        const auto value = value_from(words[2 + slot]);
        if (!value || !hand_value_valid(kind, *value))
            return std::nullopt;
        hand.slots[slot] = *value;
    }
    return hand;
}

} // namespace

bool hand_value_valid(HandKind kind, HandValue value) {
    const bool item = value.holds == HandHolds::Item;
    const bool magic = value.holds == HandHolds::Magic;
    if (!item && !magic)
        return true;
    switch (kind) {
    case HandKind::Weapon: return item && weapon(value.id);
    case HandKind::Spell: return magic && attack_spell(value.id);
    case HandKind::Hotkey: return item ? usable_item(value.id) : menu_spell(value.id);
    case HandKind::count: break;
    }
    return false;
}

std::optional<std::size_t> hand_next_slot(const Hand &hand, HandKind kind, HandStep step, const HandUsable &usable) {
    const std::size_t count = hand_slot_count(kind);
    const std::size_t stride = step == HandStep::Next ? 1 : count - 1;
    std::size_t slot = hand.in_use;
    for (std::size_t i = 1; i < count; ++i) {
        slot = (slot + stride) % count;
        if (usable(hand.slots[slot]))
            return slot;
    }
    return std::nullopt;
}

Hand hand_following(Hand hand, HandKind kind, HandValue equipped) {
    const HandValue before = hand.slots[hand.in_use];
    if (equipped == before)
        return hand;
    for (std::size_t slot = 0; slot < hand_slot_count(kind); ++slot)
        if (equipped != HandValue{} && hand.slots[slot] == equipped)
            hand.slots[slot] = before;
    hand.slots[hand.in_use] = equipped;
    return hand;
}

HandPut hand_put(const Hand &hand, HandKind kind, std::size_t slot, HandValue value) {
    const bool hotkey = kind == HandKind::Hotkey;
    if (slot >= hand_slot_count(kind))
        return HandPut::Nothing;
    if (hand.slots[slot] == value)
        return hotkey && value != HandValue{} ? HandPut::TakenOut : HandPut::Nothing;
    if (!hotkey && slot == hand.in_use)
        return HandPut::Equip;
    for (std::size_t other = 0; other < hand_slot_count(kind); ++other)
        if (value != HandValue{} && hand.slots[other] == value)
            return HandPut::Elsewhere;
    return HandPut::Kept;
}

Hand hand_after_put(Hand hand, HandKind kind, std::size_t slot, HandValue value) {
    switch (hand_put(hand, kind, slot, value)) {
    case HandPut::Kept: hand.slots[slot] = value; break;
    case HandPut::TakenOut: hand.slots[slot] = {}; break;
    case HandPut::Equip:   // the game's menu equips it, and the slot follows
    case HandPut::Elsewhere:
    case HandPut::Nothing: break;
    }
    return hand;
}

std::string hands_text(const Hands &hands) {
    std::string text(text_heading);
    for (std::size_t k = 0; k < hand_kind_count; ++k) {
        const Hand &hand = hands.hands[k];
        text += " " + std::string(kind_names[k]) + " " + std::to_string(hand.in_use);
        for (std::size_t slot = 0; slot < hand_slot_count(static_cast<HandKind>(k)); ++slot)
            text += " " + value_text(hand.slots[slot]);
    }
    return text + "\n";
}

std::optional<Hands> hands_from_text(std::string_view text) {
    if (!text.starts_with(text_heading))
        return std::nullopt;
    const std::vector<std::string_view> words = words_of(text.substr(text_heading.size()));
    Hands hands;
    std::size_t at = 0;
    for (std::size_t k = 0; k < hand_kind_count; ++k) {
        const auto kind = static_cast<HandKind>(k);
        const std::size_t count = 2 + hand_slot_count(kind);
        if (words.size() - at < count)
            return std::nullopt;
        const auto hand = hand_from(std::span(words).subspan(at, count), kind);
        if (!hand)
            return std::nullopt;
        hands[kind] = *hand;
        at += count;
    }
    return at == words.size() ? std::optional(hands) : std::nullopt;
}

} // namespace kf::ext
