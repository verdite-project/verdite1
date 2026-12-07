// The update's pages (docs/LAUNCHER.md, "Updates"): "Updating" (updating.rml) while the release is downloaded and
// checked, and, when it fails, why (update_failed.rml): Try again, Download page, Play this version, Close. Main
// thread.
#pragma once

#include "installation.h"

#include <span>
#include <string>

namespace launcher {

enum class UpdateEnd {
    restarted, // the new launcher has started: this one exits
    play,      // the player chose to play this version
    closed,
};

// The update to `tag` in a window of its own, the new launcher started with `launcher_args`.
[[nodiscard]] UpdateEnd run_update(const Installation &installation, const std::string &tag,
                                   std::span<const std::string> launcher_args, const std::string &version_text);

} // namespace launcher
