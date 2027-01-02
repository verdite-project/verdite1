#include <verdite/portable_folder.h>

#include <fstream>
#include <system_error>

namespace verdite {
namespace {

namespace fs = std::filesystem;

// The folder the player keeps the program in.
fs::path kept_in(const fs::path &program_folder, const fs::path &appimage) {
    if (!appimage.empty())
        return appimage.parent_path();
    for (fs::path inside = program_folder; inside.has_relative_path(); inside = inside.parent_path())
        if (inside.filename() == "Contents" && inside.parent_path().extension() == ".app")
            return inside.parent_path().parent_path();
    return program_folder;
}

bool can_write(const fs::path &folder) {
    const fs::path probe = folder / ".write-test";
    std::ofstream file(probe);
    const bool made = file.is_open();
    file.close();
    std::error_code error;
    if (made)
        fs::remove(probe, error);
    return made;
}

std::string utf8(const fs::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

PortableFolder portable_folder(const fs::path &program_folder, const fs::path &appimage) {
    const fs::path beside = kept_in(program_folder, appimage);
    if (beside.empty())
        return {};
    std::error_code error;
    if (!fs::is_regular_file(beside / "portable.txt", error))
        return {};
    const fs::path folder = fs::absolute(beside, error) / "data";
    if (!error)
        fs::create_directories(folder, error);
    if (error)
        return {{}, "cannot make " + utf8(folder) + ": " + error.message()};
    if (!can_write(folder))
        return {{}, utf8(folder) + " cannot be written"};
    return {folder, {}};
}

} // namespace verdite
