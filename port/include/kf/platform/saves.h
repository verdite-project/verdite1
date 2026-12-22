#ifndef KF_PLATFORM_SAVES_H
#define KF_PLATFORM_SAVES_H

#include <kf/lib/types.h>

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kf {
// The game's three slots, the quick save (F2/F4), and the player's own game set aside in coop.
enum class SaveSlot : u8 { First = 1, Second = 2, Third = 3, Quick = 4, Aside = 5 };
enum class SaveFileResult : int { Ok = 0, Missing = 1, Invalid = 2, IoError = 3, NoSpace = 4, Unavailable = 5 };

// The game's save files, each the bytes the PlayStation keeps on a memory card as
// BISLPS-00017KF: its header, directory and four entries. Game holds the three slots; Quick is
// a second file of the same format holding the quick save as its first slot; Aside a third,
// holding as its first slot the player's own game while they play a coop world.
enum class SaveCard : u8 { Game, Quick, Aside };
inline constexpr std::size_t save_card_bytes = 40960;

bool save_storage_start(const char *directory = nullptr);
void save_storage_shutdown();
SaveFileResult save_card_read(SaveCard card, std::span<u8, save_card_bytes> data);
// Success means the replacement has completed its durable commit, not just a write request.
// An I/O error after native rename may leave the new file visible without proving durability.
SaveFileResult save_card_write(SaveCard card, std::span<const u8, save_card_bytes> data);
// Ok when the file is gone, whether or not it was there.
SaveFileResult save_card_remove(SaveCard card);

// A room's coop world, kept by whoever hosts it (docs/COOP_PLAN.md), in coop-<room>.kfcoop.
// The room is a room code: 1 to 64 letters, digits, - or _.
inline constexpr std::size_t coop_world_capacity = 1 << 20;
SaveFileResult coop_world_read(std::string_view room, std::vector<u8> &data);
SaveFileResult coop_world_write(std::string_view room, std::span<const u8> data);
// Ok when the file is gone, whether or not it was there; any previous copy kept beside it goes too.
SaveFileResult coop_world_remove(std::string_view room);
// The rooms whose worlds are kept here, in no order; empty where files cannot be listed.
std::vector<std::string> coop_world_rooms();

// A slot's file from the builds before the card format (slot1.kfs ..., the quick save), read
// once to bring it into the card files. Desktop only.
inline constexpr std::size_t earlier_save_capacity = 16384;
SaveFileResult save_earlier_read(SaveSlot slot, std::vector<u8> &data);

// The mods' save data kept beside a slot (slot1.mods.json ..., quick.mods.json, aside.mods.json),
// as JSON text (docs/MODDING.md, "save"). Every platform with a save directory.
inline constexpr std::size_t save_mods_capacity = 1 << 20;
SaveFileResult save_mods_read(SaveSlot slot, std::string &json);
SaveFileResult save_mods_write(SaveSlot slot, std::string_view json);

// Which mods a slot's save was made with, beside it (slot1.modlist.json ...; verdite/mod_saved.h), as
// JSON text. Written with every save, so an empty list says "no mods"; a save with no file does not say.
SaveFileResult save_mod_list_read(SaveSlot slot, std::string &json);
SaveFileResult save_mod_list_write(SaveSlot slot, std::string_view json);

// The stock of mods' items and the state of their floors, kept beside a slot (slot1.content ...;
// port/ext/mod_content_save.h). Every platform with a save directory.
inline constexpr std::size_t save_content_capacity = 1 << 17;
SaveFileResult save_content_read(SaveSlot slot, std::vector<u8> &data);
SaveFileResult save_content_write(SaveSlot slot, std::span<const u8> data);

// The quick slots kept beside a slot (slot1.hands ...; port/ext/hands_rule.h's text). An empty text
// removes the file. Every platform with a save directory.
inline constexpr std::size_t save_hands_capacity = 512;
SaveFileResult save_hands_read(SaveSlot slot, std::string &text);
SaveFileResult save_hands_write(SaveSlot slot, std::string_view text);

// The quick save's exact state, beside its card (quick.kf1state; kf/platform/save_state.h). Every
// platform with a save directory.
inline constexpr std::size_t save_state_capacity = 1 << 20;
SaveFileResult save_state_read(std::vector<u8> &data);
SaveFileResult save_state_write(std::span<const u8> data);

// Where a quick save's files are kept (kf/platform/quick_saves.h). Current is where F2 writes them and
// F4 reads them: the quick card and every file beside it. A slot or a history entry is a folder of
// copies of them, quicksaves/slot<N>/ or quicksaves/history/<N>/, with its description. Every
// platform with a save directory.
struct QuickPlace {
    enum class Kind : u8 { Current, Slot, History };
    Kind kind = Kind::Current;
    unsigned number = 0;   // the slot, or the history entry's number
};
// Copies a quick save's files from one place to another, the target's own removed first, so none is
// left from an older save. Ok when the card was copied; a side file the source lacks is not made.
SaveFileResult quick_place_copy(QuickPlace from, QuickPlace to);
// Removes a slot's or entry's files and its folder.
SaveFileResult quick_place_remove(QuickPlace place);
// Whether the place holds a quick save's card.
bool quick_place_holds_save(QuickPlace place);
// A slot's or entry's description (quick.info, JSON).
inline constexpr std::size_t quick_place_info_capacity = 1 << 12;
SaveFileResult quick_place_info_read(QuickPlace place, std::string &json);
SaveFileResult quick_place_info_write(QuickPlace place, std::string_view json);
// The history's entries by number, in no order; empty where files cannot be listed.
std::vector<unsigned> quick_history_numbers();

// A file of the player's saves, for a problem report (port/ext/problem_report.cpp).
struct SaveFileForReport {
    std::string name;              // as it is under the save folder, '/' between folders
    std::filesystem::path path;
};
// Every file of the player's saves: the cards and what is kept beside them, their backups, the
// earlier builds' slots, coop worlds, and the quick saves' slots and history. Nothing else of the
// folder (settings, the log, the message key, the coop id). Empty without a save folder.
std::vector<SaveFileForReport> save_files_for_report();

// PC extension data kept beside a slot (e.g. "slot1.kfs.map"). Desktop Windows only.
SaveFileResult save_side_read(SaveSlot slot, const char *suffix, u8 *data, std::size_t capacity, std::size_t *size);
SaveFileResult save_side_write(SaveSlot slot, const char *suffix, const u8 *data, std::size_t size);
}

#endif // KF_PLATFORM_SAVES_H
