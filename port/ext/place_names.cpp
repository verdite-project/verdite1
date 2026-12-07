#include "place_names.h"

#include <verdite/places.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace kf::ext {
namespace {

constexpr int place_reach_steps = 10;

// Each name is a seed cell, placed from the 01Nintendo floor maps fitted to the
// collision grid; the walkable cells around it take its name (verdite/places.h).
struct FloorSeed {
    int floor;
    verdite::PlaceSeed seed;
};
constexpr std::array<FloorSeed, 41> place_seeds = {{
    {1, {15, 5, "Entrance"}},
    {1, {92, 94, "Dragon Temple"}},
    {1, {29, 12, "Dragon Spring"}},
    {1, {25, 56, "Arrow Trap Hall"}},
    {1, {69, 92, "Trap Switch"}},
    {1, {25, 41, "Light's Shop"}},
    {1, {8, 59, "Church"}},
    {1, {6, 49, "Ozzy's Chamber"}},
    {1, {78, 24, "Gill's Shop"}},
    {1, {34, 87, "Keeper's Map Room"}},
    {1, {64, 80, "Grave Robber's Tunnel"}},
    {2, {32, 62, "Eric Blair's Room"}},
    {2, {95, 6, "Sage's Cave"}},
    {2, {69, 87, "Heinz's Tunnel"}},
    {2, {33, 9, "Fairy's Grove"}},
    {2, {40, 74, "Iron Ball Trap"}},
    {2, {37, 33, "Dungeon Entrance"}},
    {2, {31, 17, "Portal to Floor 3"}},
    {2, {48, 54, "Treasure Room"}},
    {2, {43, 97, "Earth Seal Room"}},
    {2, {86, 92, "Northeast Save Room"}},
    {3, {65, 76, "Royal Treasury"}},
    {3, {16, 59, "Temple of Prayer"}},
    {3, {98, 58, "Old King's Chamber"}},
    {3, {33, 26, "Eric Blair's Room"}},
    {3, {32, 97, "Harp Bridge"}},
    {3, {43, 92, "Portal to Floor 4"}},
    {3, {33, 77, "Truth Mirror Ledge"}},
    {4, {16, 86, "Spider Room"}},
    {4, {16, 55, "Spider Room"}},
    {4, {85, 84, "Spider Room"}},
    {4, {85, 56, "Spider Room"}},
    {4, {7, 38, "Golem Chamber"}},
    {4, {38, 68, "Portal to Floor 5"}},
    {4, {53, 43, "Dark Magician's Lair"}},
    {4, {53, 69, "Great Hall"}},
    {5, {81, 45, "Dragon's Lair"}},
    {5, {39, 40, "Hall of Reinhardt II"}},
    {5, {37, 11, "King's Chamber"}},
    {5, {14, 32, "Portal Chamber"}},
    {5, {39, 90, "Great Chamber"}},
}};

struct Places {
    int floor = 0;
    verdite::PlaceMap map;
};
Places places;

void build_places(int floor, const AutomapSnapshot &map) {
    std::vector<std::uint8_t> walkable(static_cast<std::size_t>(automap_columns) * automap_rows);
    for (std::size_t i = 0; i < walkable.size(); ++i)
        walkable[i] = map.cells[i] != AutomapCell::Void && map.cells[i] != AutomapCell::Wall;
    std::vector<verdite::PlaceSeed> seeds;
    for (const auto &entry : place_seeds)
        if (entry.floor == floor)
            seeds.push_back(entry.seed);
    places.map = verdite::PlaceMap(automap_columns, automap_rows, walkable, seeds, place_reach_steps);
    places.floor = floor;
}

} // namespace

std::string place_name_at(const AutomapSnapshot &map) {
    if (map.floor < 1 || map.floor > automap_floor_count)
        return {};
    if (map.floor != places.floor)
        build_places(map.floor, map);
    return std::string(places.map.at(static_cast<int>(std::floor(map.player_x)), static_cast<int>(std::floor(map.player_z))));
}

} // namespace kf::ext
