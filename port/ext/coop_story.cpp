#include "coop_story.h"

namespace kf::ext {
namespace {

constexpr std::uint16_t all_bits = (1U << static_cast<unsigned>(CoopStoryFlag::Count)) - 1U;
static_assert(static_cast<unsigned>(CoopStoryFlag::Count) <= 16);

std::uint16_t bit(CoopStoryFlag flag) {
    return static_cast<std::uint16_t>(1U << static_cast<unsigned>(flag));
}

} // namespace

bool coop_story_valid(std::uint16_t bits) {
    return (bits & ~all_bits) == 0;
}

bool coop_story_has(CoopStory story, CoopStoryFlag flag) {
    return (story.bits & bit(flag)) != 0;
}

CoopStory coop_story_with(CoopStory story, CoopStoryFlag flag) {
    return {static_cast<std::uint16_t>(story.bits | bit(flag))};
}

CoopStory coop_story_union(CoopStory a, CoopStory b) {
    return {static_cast<std::uint16_t>(a.bits | b.bits)};
}

std::optional<CoopStory> CoopStoryTold::tell(CoopStory held) {
    if ((held.bits & ~told_.bits) == 0)
        return std::nullopt;
    told_ = coop_story_union(told_, held);
    return told_;
}

void CoopStoryTold::known(CoopStory story) {
    told_ = coop_story_union(told_, story);
}

}
