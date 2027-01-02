#ifndef VERDITE_PORTABLE_FOLDER_H
#define VERDITE_PORTABLE_FOLDER_H
// Portable mode: a folder named "portable" that the player makes beside the program holds all it writes,
// so the program and its saves move together (a USB stick) and the usual folders are left alone.
#include <filesystem>
#include <string>

namespace verdite {

struct PortableFolder {
    std::filesystem::path folder;   // empty: not portable
    std::string why_not;            // there is one, but it cannot be used
};

// program_folder: where the program runs from. Beside means beside what the player starts: the AppImage
// (appimage: $APPIMAGE, empty without one), not the mount it runs from, and the Mac's .app, not the
// folders inside it. Writes and removes a file there to see that it can. Any thread.
[[nodiscard]] PortableFolder portable_folder(const std::filesystem::path &program_folder, const std::filesystem::path &appimage);

} // namespace verdite

#endif // VERDITE_PORTABLE_FOLDER_H
