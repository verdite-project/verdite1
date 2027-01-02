#include <kf/platform/user_folder.h>

#include <SDL3/SDL.h>

#include <verdite/portable_folder.h>
#include <verdite/recomplauncher.h>

#include <cstdlib>
#include <string>
#include <system_error>

namespace kf {
namespace {
std::string note;
bool portable = false;

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

// RecompLauncher's folder for the game, made if missing; empty when it named none.
std::filesystem::path launcher_folder() {
    const std::string &told = recomplauncher().data_folder;
    const std::filesystem::path folder(std::u8string(told.begin(), told.end()));
    std::error_code error;
    if (!folder.empty())
        std::filesystem::create_directories(folder, error);
    if (error)
        note = "Cannot make RecompLauncher's folder " + told + ": " + error.message();
    return folder;
}

// The portable folder beside the game, which the note names; empty when there is none to use.
std::filesystem::path find_portable_folder() {
#if defined(__ANDROID__) || defined(KF_IOS) || defined(__EMSCRIPTEN__)
    return {};
#else
    const auto path_of = [](const char *text) {
        return text ? std::filesystem::path(reinterpret_cast<const char8_t *>(text)) : std::filesystem::path();
    };
    const verdite::PortableFolder found = verdite::portable_folder(path_of(SDL_GetBasePath()), path_of(std::getenv("APPIMAGE")));
    if (!found.folder.empty())
        note = "Portable: settings, saves and mods are in " + utf8(found.folder);
    else if (!found.why_not.empty())
        note = "Not portable: " + found.why_not;
    return found.folder;
#endif
}

std::filesystem::path pref_path() {
#ifdef KF_IOS
    // Files/Finder expose Documents, so the player can import data and back up saves.
    const char *documents = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    return documents ? std::filesystem::path(documents) : std::filesystem::path{};
#else
    char *pref = SDL_GetPrefPath("Verdite", "Verdite1");
    if (!pref)
        return {};
    std::filesystem::path path(reinterpret_cast<const char8_t *>(pref));
    SDL_free(pref);
    return path;
#endif
}

// SDL's pref paths are <base>/<org>/<app>/ on every desktop platform, so the earlier
// builds' folder is two levels up. Copied, not moved: those builds still read it.
void copy_earlier_folder(const std::filesystem::path &folder) {
    std::error_code error;
    if (!std::filesystem::is_empty(folder, error) || error)
        return;
    const auto app = folder.has_filename() ? folder : folder.parent_path();   // SDL ends it with a separator
    const auto earlier = app.parent_path().parent_path() / "KingsField" / "SLPS00017";
    if (!std::filesystem::is_directory(earlier, error))
        return;
    std::filesystem::copy(earlier, folder, std::filesystem::copy_options::recursive, error);
    if (error)
        note = "Cannot copy " + utf8(earlier) + " into " + utf8(folder) + ": " + error.message();
    else
        note = "Copied the settings, saves and mods of King's Field Enhanced from " + utf8(earlier);
}

} // namespace

const verdite::RecompLauncher &recomplauncher() {
    static const verdite::RecompLauncher told =
        verdite::recomplauncher_read([](const char *name) { return SDL_getenv(name); });
    return told;
}

const std::filesystem::path &user_folder() {
    // The first call is on the main thread at startup, before any other thread runs.
    static const std::filesystem::path folder = [] {
        if (auto given = launcher_folder(); !given.empty())
            return given;
        if (auto beside = find_portable_folder(); !beside.empty()) {
            portable = true;
            return beside;
        }
        auto path = pref_path();
        if (!path.empty())
            copy_earlier_folder(path);
        return path;
    }();
    return folder;
}

bool user_folder_portable() {
    user_folder();
    return portable;
}

const std::string &user_folder_note() {
    user_folder();
    return note;
}
}
