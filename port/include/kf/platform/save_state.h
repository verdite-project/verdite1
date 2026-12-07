#ifndef KF_PLATFORM_SAVE_STATE_H
#define KF_PLATFORM_SAVE_STATE_H
// PC extension: the quick save's exact state (docs/verdite-port.md, "Save states"). F2 writes the
// game's own save and, beside it, every part of the running game the save leaves out: the
// monsters where they stand, spells in flight, the scripts' timers, the random stream. F4 loads
// the game's save, then lays the state over it, so play goes on from the very update it was
// taken at. A state is this build's layout and names the save it was taken with: another
// build's, or one left behind by a save it does not match, is passed over and the save alone
// loads. Kept by port/ext/save_state.cpp. Both between updates, from the quick save and load.
#include <kf/lib/types.h>

namespace kf {

// Just after the quick save's card was written: the state beside it. False when it could not be
// written; the card stands and loads alone.
bool save_state_write_quick();

enum class SaveStateLoad : u8 {
    Exact,        // the state was laid over the card's game
    None,         // no state beside the card
    Mismatch,     // written by a build of another layout, or beside another save
    Refused,      // damaged, or a value out of range: nothing of it was used
};
// Just after the quick save's card was loaded (player_replace_game): puts the state over it.
// Anything but Exact leaves the card's game as it loaded.
SaveStateLoad save_state_load_quick();

} // namespace kf

#endif // KF_PLATFORM_SAVE_STATE_H
