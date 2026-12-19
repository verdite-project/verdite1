// The mods site's install links, verdite1://install/<id>, opened by this copy (docs/LAUNCHER.md, "Install links").
// One file per system: link_registration_linux.cpp and link_registration_windows.cpp.
#pragma once

namespace launcher {

// Makes this launcher what the player's system gives the links to, for this player only. Nothing when it already is,
// and nothing in a developer's build. A failure is logged: the links are a convenience. At every start, since the
// player may have moved the file.
void register_install_links();

} // namespace launcher
