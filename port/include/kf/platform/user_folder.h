#ifndef KF_PLATFORM_USER_FOLDER_H
#define KF_PLATFORM_USER_FOLDER_H

#include <verdite/recomplauncher.h>

#include <filesystem>
#include <string>

namespace kf {
// The name players see: window title, dialogs, the release's files.
inline constexpr const char *product_name = "Verdite1";

// What RecompLauncher told this run; nothing set when it did not start it.
const verdite::RecompLauncher &recomplauncher();

// The player's folder (SDL's pref path for Verdite/Verdite1): settings, saves, mods, the log,
// crash reports, and the game files when the game's own folder cannot be written. Created if
// missing. The first time it is empty, the folder of the builds named King's Field Enhanced
// (KingsField/SLPS00017 beside it) is copied in, and left as it was. Empty when the platform
// has no such folder.
// Started by RecompLauncher: the folder it gives the game instead, with nothing copied in, and the
// game files in it too.
// With a portable.txt beside what the player starts: "data" there (verdite/portable_folder.h), the game
// files in it too, with nothing copied in. RecompLauncher's comes before it. Desktops only.
const std::filesystem::path &user_folder();

// Whether that is the portable folder: nothing is then written outside it and the game's own.
bool user_folder_portable();

// What the first user_folder() call did besides naming the usual folder (copied the earlier one, found
// a portable.txt) or could not do, for the log once it is open, as kf.log does not exist yet. Else empty.
const std::string &user_folder_note();

// Run from an AppImage on Linux: puts the game in the desktop's menu, with its icon, in the player's
// ~/.local/share, naming the file it runs from now. Does nothing elsewhere, with KF_ICON_INSTALL=0,
// in portable mode, or when a packager wrote the entry. Not an error if it cannot.
void desktop_entry_install();
}

#endif // KF_PLATFORM_USER_FOLDER_H
