#ifndef KF_PLATFORM_UPDATE_PHASE_H
#define KF_PLATFORM_UPDATE_PHASE_H
// Where the game's update starts against the frames frame smoothing shows
// between updates. An update holds the game thread for a few milliseconds
// (more with a long draw distance); started just before a frame is due, it
// makes that frame late. Started just after the frame is shown instead, it is
// done before the next one. Waiting for the frame never carries the update
// past its tick, so the game's timing is unchanged.
#include <cstdint>

namespace kf {

class UpdatePhase {
public:
    // When the update about to start should start: now_ns, or frame_due_ns once that frame is shown,
    // when the update would otherwise hold the thread past it and waiting still lets the update end
    // before tick_end_ns, the start of the next game clock tick. All on the game clock.
    std::uint64_t start_ns(std::uint64_t now_ns, std::uint64_t frame_due_ns, std::uint64_t tick_end_ns) const;
    // An update held the thread this long.
    void update_took(std::uint64_t held_ns);

private:
    std::uint64_t held_ns_ = 0;   // the recent updates' longest hold: rises at once, falls slowly
};

} // namespace kf

#endif // KF_PLATFORM_UPDATE_PHASE_H
