// The quick saves' slots and history (kf/platform/quick_saves.h): copies of the current quick save's
// files, made after each quick save and put back before each quick load.
#include "internal.hpp"
#include "place_names.h"

#include <kf/game/player.h>
#include <kf/platform/automap.h>
#include <kf/platform/host.h>
#include <kf/platform/input.h>
#include <kf/platform/quick_saves.h>
#include <kf/platform/saves.h>
#include <verdite/quick_history.h>

#include <cJSON.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace kf {
namespace {

using Kind = QuickPlace::Kind;

struct QuickSaves {
    bool settled = false;                      // a slot 0 from before the slots was made
    std::optional<unsigned> history_asked;     // the entry a menu's load asked for
    std::string taken = "the quick save";      // what the last load took, for its message
};
QuickSaves quick;

QuickPlace slot_place(int slot) { return {Kind::Slot, static_cast<unsigned>(slot)}; }
QuickPlace history_place(unsigned number) { return {Kind::History, number}; }
constexpr QuickPlace current_place{Kind::Current, 0};

bool any_kept() {
    if (!quick_history_numbers().empty())
        return true;
    for (int slot = 0; slot < quick_slot_count; ++slot)
        if (quick_place_holds_save(slot_place(slot)))
            return true;
    return false;
}

// The quick save from before the slots is slot 0's. Once any slot or history entry is kept, the
// current quick save is a copy of one of them, not one from before.
void settle() {
    if (quick.settled)
        return;
    quick.settled = true;
    if (!any_kept() && quick_place_holds_save(current_place))
        quick_place_copy(current_place, slot_place(0));
}

// ---- descriptions

using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

std::string info_json(const QuickSaveInfo &info) {
    const Json json(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(json.get(), "time", static_cast<double>(info.time_s));
    cJSON_AddNumberToObject(json.get(), "floor", info.floor);
    cJSON_AddStringToObject(json.get(), "place", info.place.c_str());
    cJSON_AddNumberToObject(json.get(), "level", info.level);
    cJSON_AddNumberToObject(json.get(), "hp", info.hp);
    cJSON_AddNumberToObject(json.get(), "hp_max", info.hp_max);
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(json.get()), cJSON_free);
    return text ? std::string(text.get()) : std::string();
}

double number_in(const cJSON *json, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, key);
    return cJSON_IsNumber(item) ? item->valuedouble : 0;
}

QuickSaveInfo info_from_json(const std::string &text) {
    QuickSaveInfo info;
    const Json json(cJSON_ParseWithLength(text.data(), text.size()), cJSON_Delete);
    if (!cJSON_IsObject(json.get()))
        return info;
    info.time_s = static_cast<std::int64_t>(number_in(json.get(), "time"));
    info.floor = static_cast<int>(number_in(json.get(), "floor"));
    if (const cJSON *place = cJSON_GetObjectItemCaseSensitive(json.get(), "place"); cJSON_IsString(place))
        info.place = place->valuestring;
    info.level = static_cast<int>(number_in(json.get(), "level"));
    info.hp = static_cast<u32>(std::max(number_in(json.get(), "hp"), 0.0));
    info.hp_max = static_cast<u32>(std::max(number_in(json.get(), "hp_max"), 0.0));
    return info;
}

QuickSaveInfo info_now() {
    QuickSaveInfo info;
    info.time_s = static_cast<std::int64_t>(std::time(nullptr));
    info.floor = kf_enum_encode<int>(player_state.progress_state.current_floor);
    info.place = ext::place_name_at(automap_snapshot());
    info.level = player_state.progress_state.level;
    info.hp = player_state.vitals.current_hp;
    info.hp_max = player_state.vitals.maximum_hp;
    return info;
}

// A place's description; an empty one (time 0) for a save from before them.
std::optional<QuickSaveInfo> place_info(QuickPlace place) {
    if (!quick_place_holds_save(place))
        return std::nullopt;
    std::string json;
    if (quick_place_info_read(place, json) != SaveFileResult::Ok)
        return QuickSaveInfo{};
    return info_from_json(json);
}

// ---- the history

std::vector<unsigned> history_newest_first() {
    std::vector<unsigned> numbers = quick_history_numbers();
    std::ranges::sort(numbers, std::greater<>());
    return numbers;
}

void history_thin() {
    const std::vector<unsigned> numbers = history_newest_first();
    std::vector<verdite::QuickHistoryEntry> entries;
    for (const unsigned number : numbers) {
        const QuickSaveInfo info = place_info(history_place(number)).value_or(QuickSaveInfo{});
        entries.push_back({info.time_s, info.floor});
    }
    const std::vector<bool> keep = verdite::quick_history_keep(entries);
    for (std::size_t i = 0; i < numbers.size(); ++i)
        if (!keep[i])
            quick_place_remove(history_place(numbers[i]));
}

void history_add(const std::string &info) {
    const std::vector<unsigned> numbers = history_newest_first();
    const QuickPlace entry = history_place(numbers.empty() ? 1 : numbers.front() + 1);
    if (quick_place_copy(current_place, entry) != SaveFileResult::Ok
        || quick_place_info_write(entry, info) != SaveFileResult::Ok) {
        std::printf("[quicksave] the history's copy was not written\n");
        quick_place_remove(entry);
        return;
    }
    history_thin();
}

// "Just now", "12 min ago", "2 h ago", "2 h 5 min ago", "1 day ago", "3 days ago": holyland's.
std::string age_text(std::int64_t time_s) {
    constexpr long long minutes_per_hour = 60;
    constexpr long long minutes_per_day = 24 * minutes_per_hour;
    if (time_s <= 0)
        return "Long ago";
    const long long minutes = std::max<long long>(0, (static_cast<long long>(std::time(nullptr)) - time_s) / 60);
    if (minutes < 1)
        return "Just now";
    if (minutes < minutes_per_hour)
        return std::to_string(minutes) + " min ago";
    if (minutes < minutes_per_day && minutes % minutes_per_hour == 0)
        return std::to_string(minutes / minutes_per_hour) + " h ago";
    if (minutes < minutes_per_day)
        return std::to_string(minutes / minutes_per_hour) + " h " + std::to_string(minutes % minutes_per_hour)
            + " min ago";
    if (minutes < 2 * minutes_per_day)
        return "1 day ago";
    return std::to_string(minutes / minutes_per_day) + " days ago";
}

} // namespace

// ---- the game's side

void quick_saves_keep() {
    // The current quick save was just written: it is this save, not one from before the slots.
    quick.settled = true;
    const std::string info = info_json(info_now());
    const QuickPlace slot = slot_place(quick_slot());
    if (quick_place_copy(current_place, slot) != SaveFileResult::Ok || quick_place_info_write(slot, info) != SaveFileResult::Ok)
        std::printf("[quicksave] slot %d was not written\n", quick_slot());
    history_add(info);
}

bool quick_saves_take() {
    settle();
    const std::optional<unsigned> asked = std::exchange(quick.history_asked, std::nullopt);
    const QuickPlace place = asked ? history_place(*asked) : slot_place(quick_slot());
    const std::string name = asked ? "the earlier save" : "slot " + std::to_string(quick_slot());
    if (!quick_place_holds_save(place)) {
        host_show_message(asked ? "That earlier save is gone" : ("Slot " + std::to_string(quick_slot()) + " is empty").c_str());
        return false;
    }
    if (quick_place_copy(place, current_place) != SaveFileResult::Ok) {
        host_show_message(("Could not read " + name).c_str());
        return false;
    }
    quick.taken = name;
    return true;
}

bool quick_saves_ready() {
    settle();
    return quick_place_holds_save(quick.history_asked ? history_place(*quick.history_asked) : slot_place(quick_slot()));
}

std::string quick_saves_taken() { return quick.taken; }

// ---- the menu's side

int quick_slot() { return std::clamp(ext::settings().quick_slot, 0, quick_slot_count - 1); }

void quick_slot_choose(int slot) {
    ext::settings().quick_slot = std::clamp(slot, 0, quick_slot_count - 1);
    ext::settings_mark_dirty();
}

std::optional<QuickSaveInfo> quick_slot_info(int slot) {
    settle();
    return place_info(slot_place(slot));
}

int quick_history_count() { return static_cast<int>(quick_history_numbers().size()); }

std::optional<QuickSaveInfo> quick_history_info(int index) {
    const std::vector<unsigned> numbers = history_newest_first();
    if (index < 0 || static_cast<std::size_t>(index) >= numbers.size())
        return std::nullopt;
    return place_info(history_place(numbers[static_cast<std::size_t>(index)]));
}

std::string quick_save_age(const QuickSaveInfo &info) { return age_text(info.time_s); }

void quick_saves_request_save() {
    if (!host_request_quick(QuickRequest::Save))
        host_show_message("Quick save works in play only");
}

void quick_saves_request_load() {
    quick.history_asked.reset();
    if (!host_request_quick(QuickRequest::Load))
        host_show_message("Quick load works in play and on the title screen");
}

void quick_saves_request_history_load(int index) {
    const std::vector<unsigned> numbers = history_newest_first();
    if (index < 0 || static_cast<std::size_t>(index) >= numbers.size())
        return;
    quick.history_asked = numbers[static_cast<std::size_t>(index)];
    if (!host_request_quick(QuickRequest::Load)) {
        quick.history_asked.reset();
        host_show_message("Quick load works in play and on the title screen");
    }
}

} // namespace kf
