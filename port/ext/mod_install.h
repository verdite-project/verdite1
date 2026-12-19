#pragma once
// A mod installed from a .zip: one the player picks (Settings > Mods > Install mod...), the way in on
// a phone, whose mods folder no file manager reaches, or one from the mods site (mod_link.h). The mod
// host finds the new folder on its next scan.
#include <verdite/mod_archive.h>

#include <string>

namespace kf::ext {

// An archive read and checked, nothing installed yet.
struct ModPackage {
    verdite::ModInstallPlan plan;   // its refusal says why it cannot be installed; empty when it can
};

// Reads the archive at `picked` (a path, or Android's content:// URI) and checks it
// (verdite::mod_install_plan). Slow for a large one. Any thread.
[[nodiscard]] ModPackage mod_package_read(const std::string &picked);

struct ModInstalled {
    std::string why = {};    // why it was not, for the player; empty when it was
    bool replaced = false;   // an earlier copy moved to mods_removed
};

// Writes a package with no refusal into the mods folder. An earlier copy of its folder moves to
// mods_removed beside it rather than being deleted. Refused while another folder's mod has its id.
[[nodiscard]] ModInstalled mod_package_install(const ModPackage &package);

// Both, for a file the player picked: what happened, for the player.
std::string mod_install_from_archive(const std::string &picked);

} // namespace kf::ext
