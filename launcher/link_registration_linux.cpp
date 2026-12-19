// Install links on Linux (link_registration.h): a desktop entry of its own in the player's applications folder, made
// the links' handler with xdg-mime. Only for the AppImage: a package's own entry names the links itself.
#include "link_registration.h"

#include <verdite/desktop_entry.h>

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr bool release_build = VERDITE1_RELEASE != 0;
constexpr const char *entry_name = "verdite1-link.desktop";
constexpr const char *link_type = "x-scheme-handler/verdite1";

// $XDG_DATA_HOME, or ~/.local/share; empty when neither names a place.
fs::path data_home() {
    const char *xdg = std::getenv("XDG_DATA_HOME");
    if (xdg && xdg[0] == '/')
        return xdg;
    const char *home = std::getenv("HOME");
    return home && home[0] == '/' ? fs::path(home) / ".local/share" : fs::path();
}

std::string file_text(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool write_text(const fs::path &file, std::string_view text) {
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    return !out.fail();
}

bool run_xdg_mime() {
    const std::array<const char *, 5> line = {"xdg-mime", "default", entry_name, link_type, nullptr};
    SDL_Process *process = SDL_CreateProcess(line.data(), false);
    if (!process)
        return false;
    int code = 1;
    const bool ended = SDL_WaitProcess(process, true, &code);
    SDL_DestroyProcess(process);
    return ended && code == 0;
}

} // namespace

void register_install_links() {
    const char *appimage = std::getenv("APPIMAGE");
    const char *off = std::getenv("KF_ICON_INSTALL"); // (the menu entry's switch: port/platform/desktop_entry.cpp)
    const fs::path home = data_home();
    if (!release_build || !appimage || *appimage == '\0' || home.empty() || (off && std::strcmp(off, "0") == 0))
        return;
    const fs::path entry = home / "applications" / entry_name;
    const std::string text = verdite::link_entry_text({"Verdite1 mod links", "verdite1", appimage, "verdite1"});
    if (file_text(entry) == text)
        return;
    if (write_text(entry, text) && run_xdg_mime()) {
        std::fprintf(stderr, "[launcher] install links open %s\n", appimage);
        return;
    }
    std::error_code error;
    fs::remove(entry, error); // (so the next start tries again)
    std::fprintf(stderr, "[launcher] install links could not be registered\n");
}

} // namespace launcher
