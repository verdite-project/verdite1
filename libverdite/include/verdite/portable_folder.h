#ifndef VERDITE_PORTABLE_FOLDER_H
#define VERDITE_PORTABLE_FOLDER_H
// Portable mode, as in every Verdite port: with a file named portable.txt beside the program, all it writes
// goes in "data" beside that, so the program and its saves move together (a USB stick) and the usual folders
// are left alone. Only the file's name matters.
#include <filesystem>
#include <string>

namespace verdite {

struct PortableFolder {
    std::filesystem::path folder;   // empty: not portable
    std::string why_not;            // there is a portable.txt, but "data" cannot be used
};

// program_folder: where the program runs from. Beside means beside what the player starts: the AppImage
// (appimage: $APPIMAGE, empty without one), not the mount it runs from, and the Mac's .app, not the
// folders inside it. Makes "data" if missing, and writes and removes a file there to see that it can. Any thread.
[[nodiscard]] PortableFolder portable_folder(const std::filesystem::path &program_folder, const std::filesystem::path &appimage);

} // namespace verdite

#endif // VERDITE_PORTABLE_FOLDER_H
