#pragma once
// The story in a coop room (docs/COOP_PLAN.md, "The story is the world's"): the game's script flags
// that a script on one floor raises and a script on another reads, as one set the whole room holds.
// A flag is only ever raised, so the room's story is the union of what every machine holds. The
// rules alone, with no game state and no network.
#include <cstdint>
#include <optional>

namespace kf::ext {

// Each is a flag the game raises once and never lowers. A new one is an entry here and a row in
// coop_floor.cpp's table of what the world keeps of it and what raising it does to a loaded floor.
enum class CoopStoryFlag : std::uint8_t {
    Floor1ObjectsRemoved,   // floor 1's two-step triggers, once complete
    Floor1ActorWoken,
    Floor1PassageOpened,
    Floor1RevivalEnabled,   // read on every floor, by a death
    FairyArrived,           // raised on floor 2, read on floor 5
    WeaponTransformed,      // raised on floor 5, read on floors 1, 2, 3 and 5
    BossEncounterStarted,
    BossDefeated,           // read on floors 1 and 5, by the ending
    Count
};

struct CoopStory {
    std::uint16_t bits = 0;
    bool operator==(const CoopStory &) const = default;
};

// Whether `bits` name only flags there are.
bool coop_story_valid(std::uint16_t bits);
bool coop_story_has(CoopStory story, CoopStoryFlag flag);
CoopStory coop_story_with(CoopStory story, CoopStoryFlag flag);
// Every flag in either.
CoopStory coop_story_union(CoopStory a, CoopStory b);

// What one machine has told the room, so that each raised flag is told once. A guest tells the
// host; the host tells everyone the whole story whenever it grows, a guest's flags with it.
class CoopStoryTold {
public:
    // The story to tell when `held`, this machine's, has a flag not told yet; nothing otherwise.
    std::optional<CoopStory> tell(CoopStory held);
    // Flags the room already holds (a guest heard them from the host): not told back.
    void known(CoopStory story);

private:
    CoopStory told_;
};

}
