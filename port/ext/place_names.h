#pragma once
// The names of KF1's places (Light's Shop, the Dragon Temple, ...), for the Discord presence and the
// quick saves' descriptions. On the game's thread.
#include <kf/platform/automap.h>

#include <string>

namespace kf::ext {

// The place the player stands in on the floor the snapshot shows; empty where none is near, and on a
// floor of a mod's.
std::string place_name_at(const AutomapSnapshot &map);

} // namespace kf::ext
