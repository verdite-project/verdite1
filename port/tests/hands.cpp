#include "../ext/hands_cards.h"
#include "../ext/hands_rule.h"

#include <doctest/doctest.h>

using namespace kf;
using namespace kf::ext;

namespace {

constexpr HandValue nothing{};
constexpr HandValue item(u8 id) { return {HandHolds::Item, id}; }
constexpr HandValue magic(u8 id) { return {HandHolds::Magic, id}; }
Hand hand(std::size_t in_use, std::array<HandValue, hand_slot_capacity> slots) { return {in_use, slots}; }
bool any(HandValue) { return true; }
bool held(HandValue value) { return value != nothing; }

constexpr std::uint64_t second_ns = 1000000000;

} // namespace

TEST_CASE("each kind of slot takes only what the game lets it use") {
    CHECK(hand_value_valid(HandKind::Weapon, item(0)));
    CHECK(hand_value_valid(HandKind::Weapon, item(11)));
    CHECK_FALSE(hand_value_valid(HandKind::Weapon, item(13)));    // a helm
    CHECK_FALSE(hand_value_valid(HandKind::Weapon, magic(4)));
    CHECK(hand_value_valid(HandKind::Spell, magic(4)));
    CHECK(hand_value_valid(HandKind::Spell, magic(8)));
    CHECK_FALSE(hand_value_valid(HandKind::Spell, magic(3)));     // Bless is the menu's
    CHECK_FALSE(hand_value_valid(HandKind::Spell, magic(9)));
    CHECK(hand_value_valid(HandKind::Hotkey, item(43)));
    CHECK(hand_value_valid(HandKind::Hotkey, magic(0)));
    CHECK_FALSE(hand_value_valid(HandKind::Hotkey, item(55)));    // a map
    CHECK_FALSE(hand_value_valid(HandKind::Hotkey, item(48)));    // a ring is worn
    CHECK_FALSE(hand_value_valid(HandKind::Hotkey, item(80)));
    CHECK_FALSE(hand_value_valid(HandKind::Hotkey, magic(4)));
    CHECK(hand_value_valid(HandKind::Hotkey, nothing));
}

TEST_CASE("a weapon swap goes to the empty slot too, the bare hand, and back") {
    const Hand one = hand(0, {item(5)});
    CHECK(hand_next_slot(one, HandKind::Weapon, HandStep::Next, any) == 1);
    CHECK(hand_next_slot(hand(1, {item(5)}), HandKind::Weapon, HandStep::Next, any) == 0);
    CHECK_FALSE(hand_next_slot(one, HandKind::Weapon, HandStep::Next, held));
}

TEST_CASE("stepping the hotkeys goes round, past the empty ones") {
    const Hand keys = hand(1, {item(43), item(44), nothing, magic(2), nothing});
    CHECK(hand_next_slot(keys, HandKind::Hotkey, HandStep::Next, held) == 3);
    CHECK(hand_next_slot(keys, HandKind::Hotkey, HandStep::Previous, held) == 0);
    CHECK(hand_next_slot(hand(3, keys.slots), HandKind::Hotkey, HandStep::Next, held) == 0);
    CHECK_FALSE(hand_next_slot(hand(0, {item(43)}), HandKind::Hotkey, HandStep::Next, held));
}

TEST_CASE("the slot in hand follows the game, and the other weapon equipped trades places") {
    const Hand two = hand(0, {item(5), item(9)});
    CHECK(hand_following(two, HandKind::Weapon, item(5)) == two);
    CHECK(hand_following(two, HandKind::Weapon, item(7)) == hand(0, {item(7), item(9)}));
    CHECK(hand_following(two, HandKind::Weapon, item(9)) == hand(0, {item(9), item(5)}));
    CHECK(hand_following(two, HandKind::Weapon, nothing) == hand(0, {nothing, item(9)}));
    CHECK(hand_following(hand(0, {item(5)}), HandKind::Weapon, nothing) == hand(0, {}));
}

TEST_CASE("putting a weapon in a slot") {
    const Hand two = hand(0, {item(5), item(9)});
    CHECK(hand_put(two, HandKind::Weapon, 0, item(7)) == HandPut::Equip);
    CHECK(hand_put(two, HandKind::Weapon, 0, item(9)) == HandPut::Equip);      // they trade places
    CHECK(hand_put(two, HandKind::Weapon, 1, item(7)) == HandPut::Kept);
    CHECK(hand_put(two, HandKind::Weapon, 1, item(5)) == HandPut::Elsewhere);
    CHECK(hand_put(two, HandKind::Weapon, 1, item(9)) == HandPut::Nothing);
    CHECK(hand_put(two, HandKind::Weapon, 1, nothing) == HandPut::Kept);
    CHECK(hand_put(two, HandKind::Weapon, 2, item(7)) == HandPut::Nothing);
    CHECK(hand_after_put(two, HandKind::Weapon, 1, item(7)) == hand(0, {item(5), item(7)}));
    CHECK(hand_after_put(two, HandKind::Weapon, 0, item(7)) == two);           // the game equips it
}

TEST_CASE("a hotkey is kept even in the slot in use, and putting it there again takes it out") {
    const Hand keys = hand(0, {item(43), magic(0)});
    CHECK(hand_after_put(keys, HandKind::Hotkey, 0, item(45)) == hand(0, {item(45), magic(0)}));
    CHECK(hand_put(keys, HandKind::Hotkey, 1, magic(0)) == HandPut::TakenOut);
    CHECK(hand_after_put(keys, HandKind::Hotkey, 1, magic(0)) == hand(0, {item(43)}));
    CHECK(hand_put(keys, HandKind::Hotkey, 4, item(43)) == HandPut::Elsewhere);
    CHECK(hand_after_put(keys, HandKind::Hotkey, 4, item(43)) == keys);
}

TEST_CASE("the slots read back from their text") {
    Hands hands;
    hands[HandKind::Weapon] = hand(1, {item(0), item(11)});
    hands[HandKind::Spell] = hand(0, {magic(4)});
    hands[HandKind::Hotkey] = hand(4, {item(43), nothing, magic(3), nothing, item(74)});
    const std::string text = hands_text(hands);
    CHECK(text == "hands 1 weapon 1 i0 i11 spell 0 m4 - hotkey 4 i43 - m3 - i74\n");
    CHECK(hands_from_text(text) == hands);
    CHECK(hands_from_text(hands_text({})) == Hands{});
}

TEST_CASE("a text that is not whole or not valid is refused") {
    for (const std::string_view text : {
             "", "hands", "hands 1", "hands 2 weapon 0 - - spell 0 - - hotkey 0 - - - - -",
             "hands 1 weapon 2 - - spell 0 - - hotkey 0 - - - - -",       // no third weapon
             "hands 1 weapon -1 - - spell 0 - - hotkey 0 - - - - -",
             "hands 1 weapon 0 i13 - spell 0 - - hotkey 0 - - - - -",     // a helm in hand
             "hands 1 weapon 0 i256 - spell 0 - - hotkey 0 - - - - -",
             "hands 1 weapon 0 i - spell 0 - - hotkey 0 - - - - -",
             "hands 1 weapon 0 x1 - spell 0 - - hotkey 0 - - - - -",
             "hands 1 spell 0 - - weapon 0 - - hotkey 0 - - - - -",
             "hands 1 weapon 0 - - spell 0 - - hotkey 0 - - - -",         // cut short
             "hands 1 weapon 0 - - spell 0 - - hotkey 0 - - - - - -"}) {  // one too many
        CAPTURE(std::string(text));
        CHECK_FALSE(hands_from_text(text));
    }
}

TEST_CASE("the cards stay on the picture and apart in every corner, size and shape") {
    for (int corner = 0; corner < static_cast<int>(HandsCorner::count); ++corner)
        for (const HandsLayout layout : {HandsLayout::Cross, HandsLayout::Row})
            for (const HandsCards cards : {HandsCards::Tall, HandsCards::Square})
                for (const float scale : {hands_scale_least, 0.7f, hands_scale_most}) {
                    const HandsOptions options{true, true, scale, static_cast<HandsCorner>(corner), layout, cards};
                    const CardRect spell = hands_card_rect(options, HandKind::Spell);
                    const CardRect hotkey = hands_card_rect(options, HandKind::Hotkey);
                    const CardRect weapon = hands_card_rect(options, HandKind::Weapon);
                    CHECK(spell.right < hotkey.left);
                    CHECK(hotkey.right < weapon.left);
                    CHECK(spell.top == weapon.top);
                    CHECK((hotkey.top > spell.top) == (layout == HandsLayout::Cross));
                    for (const CardRect &card : {spell, hotkey, weapon}) {
                        CHECK(card.left >= 0);
                        CHECK(card.right <= 320);
                        CHECK(card.top >= 50);      // below the gauges and the compass
                        CHECK(card.bottom <= 240);
                    }
                }
}

TEST_CASE("the cards fade when left alone, and a change or a refusal shows and passes") {
    CHECK(hands_card_look({}, 0, second_ns, true).opacity == 1);
    CHECK(hands_card_look({}, 0, 60 * second_ns, true).opacity == doctest::Approx(0.25));
    CHECK(hands_card_look({}, 0, 60 * second_ns, false).opacity == 1);
    const float midway = hands_card_look({}, 0, 4400000000, true).opacity;
    CHECK(midway < 1);
    CHECK(midway > 0.25f);
    const HandMoments moments{second_ns, second_ns};
    CHECK(hands_card_look(moments, 0, second_ns, true).glow == 1);
    CHECK(hands_card_look(moments, 0, second_ns, true).refusal == 1);
    CHECK(hands_card_look(moments, 0, 2 * second_ns, true).glow == 0);
    CHECK(hands_card_look(moments, 0, 2 * second_ns, true).refusal == 0);
    CHECK(hands_card_look({}, 0, second_ns, true).glow == 0);
}
