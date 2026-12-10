#include <kf/platform/update_phase.h>

namespace kf {
namespace {
// Each update shorter than the estimate takes this share off the difference, so one long update
// (a floor loading) is forgotten over a few seconds of updates.
constexpr std::uint64_t held_fall_share = 8;
} // namespace

std::uint64_t UpdatePhase::start_ns(std::uint64_t now_ns, std::uint64_t frame_due_ns, std::uint64_t tick_end_ns) const {
    if (frame_due_ns <= now_ns || held_ns_ == 0)
        return now_ns;
    if (now_ns + held_ns_ <= frame_due_ns)
        return now_ns;   // done before the frame is due
    if (frame_due_ns + held_ns_ >= tick_end_ns)
        return now_ns;   // waiting would carry the update into the next tick
    return frame_due_ns;
}

void UpdatePhase::update_took(std::uint64_t held_ns) {
    if (held_ns >= held_ns_) {
        held_ns_ = held_ns;
        return;
    }
    held_ns_ -= (held_ns_ - held_ns) / held_fall_share;
}

} // namespace kf
