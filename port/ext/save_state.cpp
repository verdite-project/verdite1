// The quick save's exact state (kf/platform/save_state.h). The card the quick save writes holds the
// game's own save; the state holds the rest of the running game, taken at the same moment, and is
// laid over the card's game once that has loaded. The floor's live part (actors, effects, events,
// objects) goes through coop's floor snapshot, which checks every index in it; the rest is
// checked here. Pointers are written as indices, and drawing's animation caches are rebuilt.
#include "coop_floor.h"

#include <kf/game/actor.h>
#include <kf/game/effect.h>
#include <kf/game/graphics.h>
#include <kf/game/player.h>
#include <kf/game/render.h>
#include <kf/lib/map.h>
#include <kf/lib/map_data.h>
#include <kf/lib/random.h>
#include <kf/platform/host.h>
#include <kf/platform/save_state.h>
#include <kf/platform/saves.h>
#include <verdite/save_state.h>
#include <verdite/state_trace.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

namespace kf {
namespace {

constexpr std::array<char, 8> state_game = {'K', 'F', '1', 'S', 'T', 'A', 'T', 'E'};
constexpr std::uint32_t state_format = 1;

constexpr verdite::StateTag tag_player = {'P', 'L', 'Y', 'R'};
constexpr verdite::StateTag tag_floor = {'F', 'L', 'O', 'R'};
constexpr verdite::StateTag tag_actors = {'A', 'C', 'T', 'R'};
constexpr verdite::StateTag tag_effects = {'E', 'F', 'C', 'T'};
constexpr verdite::StateTag tag_events = {'E', 'V', 'N', 'T'};
constexpr verdite::StateTag tag_grids = {'G', 'R', 'I', 'D'};
constexpr verdite::StateTag tag_random = {'R', 'A', 'N', 'D'};
constexpr verdite::StateTag tag_lighting = {'L', 'I', 'T', 'E'};

// A pointer as an index into its table: 0 for none, 1 + the index otherwise.
using PointerIndex = std::uint32_t;

// std::less orders any two pointers, where < is unspecified for those into different objects.
template <typename T>
PointerIndex index_in(const T *pointer, const T *first, std::size_t count) {
    const std::less<const T *> before;
    if (!pointer || before(pointer, first) || !before(pointer, first + count))
        return 0;
    return static_cast<PointerIndex>(pointer - first) + 1;
}

template <typename T, std::size_t N>
PointerIndex index_of(const T *pointer, const std::array<T, N> &table) {
    return index_in(pointer, table.data(), N);
}

template <typename T, std::size_t N>
PointerIndex index_of(const T *pointer, const T (&table)[N]) {
    return index_in(pointer, table, N);
}

template <std::size_t N>
bool index_valid(PointerIndex index) {
    return index <= N;
}

template <typename T, std::size_t N>
T *pointer_at(PointerIndex index, std::array<T, N> &table) {
    return index == 0 ? nullptr : &table[index - 1];
}

template <typename T, std::size_t N>
T *pointer_at(PointerIndex index, T (&table)[N]) {
    return index == 0 ? nullptr : &table[index - 1];
}

struct ActorParts {
    VECTOR player_position;
    SVECTOR player_rotation;
    u16 current_index;
    u16 current_definition_id;
    PointerIndex current_definition;
    PointerIndex current;
    PointerIndex player_target;
};

struct EffectParts {
    PointerIndex current_magic;
    PointerIndex current_record;
    std::array<KfEffectSource, KF_EFFECT_CAPACITY> sources;
};

struct EventParts {
    PointerIndex current_event;
    PointerIndex in_conversation;
};

struct Grids {
    KfMapCollisionGrid collision;
    KfMapGrid collision_flags;
    KfMapGrid floor_height;
    KfMapAttributeGrid attributes;
    KfMapOrientationGrid orientation;
};

// What colours and lights the picture with: the fades, darkness and spell tints in progress.
struct Lighting {
    std::array<MATRIX, KF_GAME_COLOR_PRESET_COUNT> color_matrices;
    std::array<MATRIX, KF_RENDER_LIGHT_COUNT> light_matrices;
    KfRenderState render_state;
    CVECTOR active_render_color;
    u8 hud_brightness;
    MATRIX map_event_light_matrix;
    MATRIX hud_model_color_matrix;
    std::array<MATRIX, KF_VIEW_QUADRANT_COUNT> light_quadrant_matrices;
};

struct PlayerParts {
    KfPlayerState player;
    VECTOR position_snapshot;
    SVECTOR rotation_snapshot;
};

// Everything a state holds, read and checked before any of it is used.
struct StateParts {
    PlayerParts player;
    std::vector<std::uint8_t> floor;   // coop_floor_capture's bytes
    ActorParts actors;
    EffectParts effects;
    EventParts events;
    Grids grids;
    u32 random = 0;
    Lighting lighting;
};
static_assert(std::is_trivially_copyable_v<PlayerParts> && std::is_trivially_copyable_v<ActorParts>
    && std::is_trivially_copyable_v<EffectParts> && std::is_trivially_copyable_v<EventParts>
    && std::is_trivially_copyable_v<Grids> && std::is_trivially_copyable_v<Lighting>);

std::uint64_t layout() {
    const std::array<std::uint64_t, 9> sizes = {state_format, sizeof(PlayerParts), sizeof(ActorParts),
        sizeof(EffectParts), sizeof(EventParts), sizeof(Grids), sizeof(Lighting), sizeof(KfActorState),
        sizeof(KfEffectState)};
    return verdite::save_state_layout(sizes);
}

// The quick save's card as it is on disk now; nothing when there is none.
std::optional<std::uint64_t> card_hash() {
    std::array<u8, save_card_bytes> card{};
    if (save_card_read(SaveCard::Quick, card) != SaveFileResult::Ok)
        return std::nullopt;
    return verdite::trace_hash(std::as_bytes(std::span(card)));
}

// ---- taking a state ----

PlayerParts player_parts() {
    PlayerParts parts{player_state, player_position_snapshot, player_rotation_snapshot};
    // Found again from the ids the card keeps, or rebuilt by drawing.
    auto &p = parts.player;
    p.selected_magic_record = nullptr;
    p.equipped_weapon_record = nullptr;
    p.weapon_asset_buffer = nullptr;
    p.weapon_animation_cache = nullptr;
    p.equipped_head_armor_record = nullptr;
    p.equipped_body_armor_record = nullptr;
    p.equipped_shield_record = nullptr;
    p.equipped_arm_armor_record = nullptr;
    p.equipped_leg_armor_record = nullptr;
    return parts;
}

ActorParts actor_parts() {
    const auto &s = actor_state;
    return {s.player_position, s.player_rotation, s.current_index, s.current_definition_id,
        index_of(s.current_definition, s.definitions.entries), index_of(s.current, s.actors),
        index_of(s.player_target, s.actors)};
}

EffectParts effect_parts() {
    return {index_of(effect_state.current_magic, effect_state.magic.entries),
        index_of(effect_state.current_record, effect_state.records), effect_sources};
}

EventParts event_parts() {
    return {index_of(map_runtime_state.current_event, map_runtime_state.events),
        index_of(map_event_in_conversation, map_runtime_state.events)};
}

Lighting lighting_parts() {
    const auto &g = game_graphics_runtime;
    return {color_matrix_table, render_light_matrices, g.render_state, g.active_render_color, g.hud_brightness,
        g.map_event_light_matrix, g.hud_model_color_matrix, g.light_quadrant_matrices};
}

std::vector<std::byte> encode(std::uint64_t companion) {
    verdite::SaveStateHeader header;
    header.game = state_game;
    header.format = state_format;
    header.layout = layout();
    header.companion = companion;
    header.update = host_clock_tick();
    verdite::SaveStateWriter out(header);
    out.chunk(tag_player);
    out.value(player_parts());
    out.chunk(tag_floor);
    const auto floor = ext::coop_floor_capture();
    out.bytes(std::as_bytes(std::span(floor)));
    out.chunk(tag_actors);
    out.value(actor_parts());
    out.chunk(tag_effects);
    out.value(effect_parts());
    out.chunk(tag_events);
    out.value(event_parts());
    out.chunk(tag_grids);
    out.value(Grids{map_collision_grid, map_collision_flag_grid, map_floor_height_grid, map_cell_attribute_grid,
        map_cell_orientation_grid});
    out.chunk(tag_random);
    out.value(random_peek());
    out.chunk(tag_lighting);
    out.value(lighting_parts());
    return out.finish();
}

// ---- reading one ----

template <typename T>
bool read_chunk(verdite::SaveStateReader &in, verdite::StateTag tag, T &out) {
    return in.chunk(tag) && in.value(out) && in.chunk_done();
}

// The floor snapshot is the rest of its chunk, whatever its size; coop_floor_restore checks it.
bool read_floor(verdite::SaveStateReader &in, std::vector<std::uint8_t> &out) {
    if (!in.chunk(tag_floor))
        return false;
    const auto rest = in.rest();
    out.resize(rest.size());
    std::ranges::transform(rest, out.begin(), [](std::byte b) { return static_cast<std::uint8_t>(b); });
    return in.chunk_done();
}

std::optional<std::unique_ptr<StateParts>> read_parts(verdite::SaveStateReader &in) {
    auto parts = std::make_unique<StateParts>();
    if (!read_chunk(in, tag_player, parts->player) || !read_floor(in, parts->floor)
        || !read_chunk(in, tag_actors, parts->actors) || !read_chunk(in, tag_effects, parts->effects)
        || !read_chunk(in, tag_events, parts->events) || !read_chunk(in, tag_grids, parts->grids)
        || !read_chunk(in, tag_random, parts->random) || !read_chunk(in, tag_lighting, parts->lighting))
        return std::nullopt;
    return parts;
}

// ---- checking it against the card's game ----

// The card was written at the same moment: what it keeps of the player is the state's too.
bool player_matches_card(const KfPlayerState &saved) {
    const auto &now = player_state;
    return saved.progress_state.current_floor == now.progress_state.current_floor
        && saved.motion_state.map_cell.x == now.motion_state.map_cell.x
        && saved.motion_state.map_cell.z == now.motion_state.map_cell.z
        && saved.equipped_weapon_id == now.equipped_weapon_id && saved.selected_magic_id == now.selected_magic_id
        && saved.equipped_head_armor_id == now.equipped_head_armor_id
        && saved.equipped_body_armor_id == now.equipped_body_armor_id
        && saved.equipped_shield_id == now.equipped_shield_id
        && saved.equipped_arm_armor_id == now.equipped_arm_armor_id
        && saved.equipped_leg_armor_id == now.equipped_leg_armor_id
        && saved.equipped_accessory_id == now.equipped_accessory_id && saved.gold == now.gold
        && saved.experience == now.experience;
}

bool source_valid(KfEffectSource source) {
    return source == KfEffectSource::Other || source == KfEffectSource::Actor || source == KfEffectSource::Player;
}

bool attributes_valid(const KfMapAttributeGrid &grid) {
    return std::ranges::all_of(grid.cells, [](const auto &row) {
        return std::ranges::all_of(row, [](KfMapAttribute attribute) {
            return attribute == KF_MAP_ATTRIBUTE_NONE || kf_enum_encode<std::size_t>(attribute) < KF_MAP_ATTRIBUTE_COUNT;
        });
    });
}

struct PartsCheck {
    const char *name;
    bool (*holds)(const StateParts &parts);
};

// What a state's values must be before any is used; the floor's are coop_floor_restore's.
constexpr std::array<PartsCheck, 6> parts_checks = {{
    // A quick save is only taken in the player's normal update.
    {"player update", [](const StateParts &p) { return p.player.player.update_state == KF_PLAYER_UPDATE_NORMAL; }},
    {"actors", [](const StateParts &p) {
         const auto &a = p.actors;
         // No actor bound: actor_bind_current stores -1.
         const bool index_ok = a.current_index < KF_ACTOR_CAPACITY || a.current_index == static_cast<u16>(-1);
         return index_ok && a.current_definition_id < KF_ACTOR_DEFINITION_COUNT
             && index_valid<KF_ACTOR_DEFINITION_COUNT>(a.current_definition)
             && index_valid<KF_ACTOR_CAPACITY>(a.current) && index_valid<KF_ACTOR_CAPACITY>(a.player_target);
     }},
    {"effects", [](const StateParts &p) {
         const auto &e = p.effects;
         return index_valid<KF_MAGIC_RECORD_COUNT>(e.current_magic) && index_valid<KF_EFFECT_CAPACITY>(e.current_record)
             && std::ranges::all_of(e.sources, source_valid);
     }},
    {"events", [](const StateParts &p) {
         return index_valid<KF_MAP_EVENT_CAPACITY>(p.events.current_event)
             && index_valid<KF_MAP_EVENT_CAPACITY>(p.events.in_conversation);
     }},
    {"grids", [](const StateParts &p) { return attributes_valid(p.grids.attributes); }},
    {"floor size", [](const StateParts &p) { return !p.floor.empty(); }},
}};

// The first check the parts fail; nothing when they pass them all.
std::optional<const char *> parts_refusal(const StateParts &parts) {
    for (const auto &check : parts_checks)
        if (!check.holds(parts))
            return check.name;
    return std::nullopt;
}

// ---- laying it over the card's game ----

void put_player(const PlayerParts &parts) {
    KfPlayerState player = parts.player;
    // What the card's load found from the ids and loaded for the weapon.
    const auto &loaded = player_state;
    player.selected_magic_record = loaded.selected_magic_record;
    player.equipped_weapon_record = loaded.equipped_weapon_record;
    player.weapon_asset_buffer = loaded.weapon_asset_buffer;
    player.weapon_animation_cache = nullptr;
    player.equipped_head_armor_record = loaded.equipped_head_armor_record;
    player.equipped_body_armor_record = loaded.equipped_body_armor_record;
    player.equipped_shield_record = loaded.equipped_shield_record;
    player.equipped_arm_armor_record = loaded.equipped_arm_armor_record;
    player.equipped_leg_armor_record = loaded.equipped_leg_armor_record;
    player_state = player;
    player_position_snapshot = parts.position_snapshot;
    player_rotation_snapshot = parts.rotation_snapshot;
}

// The collision flags but their occupant counts, which the floor snapshot has put in place.
void put_grids(const Grids &grids) {
    map_collision_grid = grids.collision;
    map_floor_height_grid = grids.floor_height;
    map_cell_attribute_grid = grids.attributes;
    map_cell_orientation_grid = grids.orientation;
    for (std::size_t z = 0; z < KF_MAP_ROWS; ++z)
        for (std::size_t x = 0; x < KF_MAP_COLUMNS; ++x) {
            u8 &cell = map_collision_flag_grid.cells[z][x];
            const u8 saved = grids.collision_flags.cells[z][x];
            cell = static_cast<u8>((saved & ~KF_CELL_OCCUPANT_COUNT_MASK) | (cell & KF_CELL_OCCUPANT_COUNT_MASK));
        }
}

void put_rest(const StateParts &parts) {
    auto &a = actor_state;
    a.player_position = parts.actors.player_position;
    a.player_rotation = parts.actors.player_rotation;
    a.current_index = parts.actors.current_index;
    a.current_definition_id = parts.actors.current_definition_id;
    a.current_definition = pointer_at(parts.actors.current_definition, a.definitions.entries);
    a.current = pointer_at(parts.actors.current, a.actors);
    a.player_target = pointer_at(parts.actors.player_target, a.actors);

    effect_state.current_magic = pointer_at(parts.effects.current_magic, effect_state.magic.entries);
    effect_state.current_record = pointer_at(parts.effects.current_record, effect_state.records);
    effect_sources = parts.effects.sources;   // the snapshot made the player's spells another's

    map_runtime_state.current_event = pointer_at(parts.events.current_event, map_runtime_state.events);
    map_event_in_conversation = pointer_at(parts.events.in_conversation, map_runtime_state.events);

    random_seed(parts.random);

    const auto &l = parts.lighting;
    auto &g = game_graphics_runtime;
    color_matrix_table = l.color_matrices;
    render_light_matrices = l.light_matrices;
    g.render_state = l.render_state;
    g.active_render_color = l.active_render_color;
    g.hud_brightness = l.hud_brightness;
    g.map_event_light_matrix = l.map_event_light_matrix;
    g.hud_model_color_matrix = l.hud_model_color_matrix;
    g.light_quadrant_matrices = l.light_quadrant_matrices;
}

SaveStateLoad refused(const char *why) {
    std::printf("[quicksave] the exact state was refused: %s\n", why);
    return SaveStateLoad::Refused;
}

} // namespace

bool save_state_write_quick() {
    const auto companion = card_hash();
    if (!companion)
        return false;
    const auto file = encode(*companion);
    const auto bytes = std::span(reinterpret_cast<const u8 *>(file.data()), file.size());
    const auto result = save_state_write(bytes);
    if (result != SaveFileResult::Ok) {
        std::printf("[quicksave] the exact state was not written (%d)\n", static_cast<int>(result));
        return false;
    }
    std::printf("[quicksave] exact state: %zu bytes\n", file.size());
    return true;
}

std::vector<std::byte> save_state_take(std::span<const u8, save_card_bytes> card) {
    return encode(verdite::trace_hash(std::as_bytes(card)));
}

SaveStateLoad save_state_load_quick() {
    std::vector<u8> file;
    if (save_state_read(file) != SaveFileResult::Ok)
        return SaveStateLoad::None;
    auto in = verdite::SaveStateReader::open(std::as_bytes(std::span(file)), state_game);
    if (!in)
        return refused("not a whole state");
    const auto companion = card_hash();
    const auto &header = in->header();
    if (header.format != state_format || header.layout != layout()) {
        std::printf("[quicksave] the exact state is another build's\n");
        return SaveStateLoad::Mismatch;
    }
    if (!companion || header.companion != *companion) {
        std::printf("[quicksave] the exact state was taken with another save\n");
        return SaveStateLoad::Mismatch;
    }
    auto parts = read_parts(*in);
    if (!parts)
        return refused("a part is missing or cut short");
    if (const auto refusal = parts_refusal(**parts))
        return refused(*refusal);
    if (!player_matches_card((*parts)->player.player)) {
        std::printf("[quicksave] the exact state's player is not the save's\n");
        return SaveStateLoad::Mismatch;
    }
    // The floor first: it is checked whole and changes nothing when refused. It puts this player in
    // the collision grid where the card's load stood them, the state's cell too.
    if (!ext::coop_floor_restore((*parts)->floor))
        return refused("the floor");
    put_grids((*parts)->grids);
    put_player((*parts)->player);
    put_rest(**parts);
    return SaveStateLoad::Exact;
}

} // namespace kf
