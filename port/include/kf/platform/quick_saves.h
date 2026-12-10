#ifndef KF_PLATFORM_QUICK_SAVES_H
#define KF_PLATFORM_QUICK_SAVES_H
// PC extension: the quick saves' slots and history, as holyland's (docs/verdite-port.md, "Quick saves").
// Ten slots; F2 and F4 use the one chosen on the F1 menu's General page, where Quick Save and Quick
// Load do the same when the menu closes. Every quick save to a slot is also kept in the history,
// thinned by verdite/quick_history.h, so one taken at a bad moment never leaves the player with no way
// back. A quick save's files are written where F2 always wrote them (the current quick save, which
// reload on death reloads) and copied into the slot and the history; a load copies the chosen
// place's back over them first. Each copy keeps the exact state beside its card
// (kf/platform/save_state.h). Kept by port/ext/quick_saves.cpp, on the game's thread.
#include <kf/lib/types.h>

#include <cstdint>
#include <optional>
#include <string>

namespace kf {

inline constexpr int quick_slot_count = 10;

// What a slot or history entry says about itself, written when it was saved.
struct QuickSaveInfo {
    std::int64_t time_s = 0;   // when, seconds since 1970
    int floor = 0;             // 1..5, or a mod's
    std::string place;         // the place's name on that floor, or empty
    int level = 0;
    u32 hp = 0, hp_max = 0;
};

// ---- the game's side

// Just after the quick save's files were all written: copied into the chosen slot and the history.
void quick_saves_keep();
// Before a quick load: the place asked for (the chosen slot, or a history entry the menu asked for)
// put where the load reads it. False, with a message shown, when it holds no save.
bool quick_saves_take();
// The title screen's F4: whether the place a load would take (the chosen slot, or the history entry
// a menu asked for) holds a save.
bool quick_saves_ready();
// What the last quick_saves_take took, for the load's message: "slot 3", "the earlier save".
std::string quick_saves_taken();

// ---- the menu's side

// The slot F2 and F4 use; settings.json's saves.quick_slot.
int quick_slot();
void quick_slot_choose(int slot);
// What a slot holds; nothing for an empty one. One from before the descriptions has none: time 0.
std::optional<QuickSaveInfo> quick_slot_info(int slot);
// The history's saves, newest first: how many, and the index'th.
int quick_history_count();
std::optional<QuickSaveInfo> quick_history_info(int index);
// How long ago it was saved, as holyland says it: "Just now", "12 min ago", "2 h 5 min ago", "3 days ago".
std::string quick_save_age(const QuickSaveInfo &info);
// A quick save or load asked for from a menu: taken by the game when play goes on. A load from the
// history loads that entry once; the slot stays as chosen. In a menu, a message, or on the title
// screen, a save is refused with a message.
void quick_saves_request_save();
void quick_saves_request_load();
void quick_saves_request_history_load(int index);

} // namespace kf

#endif // KF_PLATFORM_QUICK_SAVES_H
