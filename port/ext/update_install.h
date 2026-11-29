// Putting a release in place of this copy, for the update notice (update_notice.cpp, docs/PACKAGING.md "Telling the
// player about a new release"). One implementation per way of being installed, picked by the build:
// update_install_launcher.cpp (the desktop launcher installs once the game has quit, docs/LAUNCHER.md "Updates") and
// update_install_android.cpp (the APK, checked here, then Android's own installer asks the player).
#pragma once

#include <string>

namespace kf::ext {

struct UpdateInstallView {
    enum class State { idle, working, failed };
    State state = State::idle;
    std::string stage; // working: what it is doing, for the player
    std::string why;   // failed: why, for the player
};

// Whether this copy can put a release in place itself; the notice offers Update only then.
[[nodiscard]] bool update_install_offered();

// Starts installing the release `tag` (plain: verdite::release_tag_is_plain). Nothing while one is working. It ends
// in the game quitting (the launcher's way) or in the system asking the player (Android's), or in failed.
void update_install_start(const std::string &tag);

// What it is doing. Idle again once it has handed the release to what installs it.
[[nodiscard]] UpdateInstallView update_install_view();

} // namespace kf::ext
