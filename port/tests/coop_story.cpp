#include "../ext/coop_story.h"

#include <doctest/doctest.h>

using namespace kf::ext;

namespace {

CoopStory story_of(std::initializer_list<CoopStoryFlag> flags) {
    CoopStory story;
    for (const CoopStoryFlag flag : flags)
        story = coop_story_with(story, flag);
    return story;
}

} // namespace

TEST_CASE("a story holds the flags raised in it, and the union holds both") {
    const CoopStory fairy = story_of({CoopStoryFlag::FairyArrived});
    CHECK(coop_story_has(fairy, CoopStoryFlag::FairyArrived));
    CHECK_FALSE(coop_story_has(fairy, CoopStoryFlag::WeaponTransformed));
    const CoopStory both = coop_story_union(fairy, story_of({CoopStoryFlag::WeaponTransformed}));
    CHECK(both == story_of({CoopStoryFlag::FairyArrived, CoopStoryFlag::WeaponTransformed}));
}

TEST_CASE("only the flags there are are valid") {
    CHECK(coop_story_valid(story_of({CoopStoryFlag::Floor1ObjectsRemoved, CoopStoryFlag::BossDefeated}).bits));
    CHECK_FALSE(coop_story_valid(static_cast<std::uint16_t>(1U << static_cast<unsigned>(CoopStoryFlag::Count))));
}

TEST_CASE("a flag is told once, and a flag raised later is told with the rest") {
    CoopStoryTold told;
    CHECK_FALSE(told.tell({}).has_value());
    const CoopStory fairy = story_of({CoopStoryFlag::FairyArrived});
    CHECK(told.tell(fairy) == fairy);
    CHECK_FALSE(told.tell(fairy).has_value());
    const CoopStory more = story_of({CoopStoryFlag::FairyArrived, CoopStoryFlag::WeaponTransformed});
    CHECK(told.tell(more) == more);
}

TEST_CASE("a flag freed on one floor while the room knew another is told with what the room knew") {
    // The fairy freed on floor 2 by a guest whose world had not yet heard of the passage on floor 1.
    CoopStoryTold told;
    told.known(story_of({CoopStoryFlag::Floor1PassageOpened}));
    const auto sent = told.tell(story_of({CoopStoryFlag::FairyArrived}));
    REQUIRE(sent.has_value());
    CHECK(coop_story_has(sent.value_or(CoopStory{}), CoopStoryFlag::FairyArrived));
}

TEST_CASE("what the room already holds is not told back") {
    CoopStoryTold told;
    const CoopStory heard = story_of({CoopStoryFlag::BossEncounterStarted});
    told.known(heard);
    CHECK_FALSE(told.tell(heard).has_value());
}

TEST_CASE("a story held that lost a flag tells nothing, since no flag is ever lowered") {
    CoopStoryTold told;
    CHECK(told.tell(story_of({CoopStoryFlag::BossDefeated})).has_value());
    CHECK_FALSE(told.tell({}).has_value());
}
