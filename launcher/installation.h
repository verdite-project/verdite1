// How this copy of Verdite1 was installed, which says how an update replaces it (docs/LAUNCHER.md, "Updates"). One
// implementation per way of installing: the AppImage (installation_linux.cpp), Windows' installer and Windows' zip
// (installation_windows.cpp); CMake compiles the one for the system. From holyland's launcher/platform.h. Any thread.
#pragma once

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace launcher {

class Installation {
public:
    virtual ~Installation() = default;
    // The end of the name of the release's file for this way of installing ("-x86_64.AppImage").
    [[nodiscard]] virtual std::string_view asset_suffix() const = 0;
    // Where the download goes: on the same file system as what it replaces, so a rename puts it in place.
    [[nodiscard]] virtual std::filesystem::path download_path() const = 0;
    // The checked download put in place and the new launcher started with `args`: "" once it has started (this one
    // then exits at once), else why not, with the old install left as it was.
    [[nodiscard]] virtual std::string replace_and_start(const std::filesystem::path &downloaded,
                                                        std::span<const std::string> args) const = 0;
    // What the last update left behind (the old files, a half download). At every start.
    virtual void remove_leftovers() const = 0;
};

struct FoundInstallation {
    std::unique_ptr<Installation> installation; // nothing when this copy cannot update itself
    std::string why_not;
};

// This copy's way of being installed. Nothing for a developer's build, a folder it may not write, or a way of
// installing an update cannot replace.
[[nodiscard]] FoundInstallation this_installation();

} // namespace launcher
