// The AppImage's way of updating (installation.h): one file, $APPIMAGE, that the new release's AppImage replaces. A
// running AppImage can be renamed over: its mount keeps the old file's data until it exits.
#include "installation.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <system_error>
#include <vector>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr bool release_build = VERDITE1_RELEASE != 0;
constexpr int most_fds = 4096;

class AppImageInstallation final : public Installation {
public:
    explicit AppImageInstallation(fs::path appimage) : appimage_(std::move(appimage)) {}

    std::string_view asset_suffix() const override { return "-x86_64.AppImage"; }

    fs::path download_path() const override {
        fs::path partial = appimage_;
        partial += ".partial";
        return partial;
    }

    std::string replace_and_start(const fs::path &downloaded, std::span<const std::string> args) const override {
        if (chmod(downloaded.c_str(), 0755) != 0)
            return std::string("cannot make the new AppImage runnable: ") + std::strerror(errno);
        if (std::rename(downloaded.c_str(), appimage_.c_str()) != 0)
            return "cannot put the new AppImage in place of " + appimage_.string() + ": " + std::strerror(errno);
        return start_new(args);
    }

    void remove_leftovers() const override {
        std::error_code error;
        fs::remove(download_path(), error);
    }

private:
    // The new one in a session of its own, so that this one's ending (and its mount's) does not end it.
    std::string start_new(std::span<const std::string> args) const {
        std::vector<std::string> words = {appimage_.string()};
        words.insert(words.end(), args.begin(), args.end());
        std::vector<char *> argv;
        argv.reserve(words.size() + 1);
        for (std::string &word : words)
            argv.push_back(word.data());
        argv.push_back(nullptr);
        const pid_t pid = fork();
        if (pid < 0)
            return std::string("the new AppImage is in place, but could not be started (start it again): ") +
                   std::strerror(errno);
        if (pid == 0) {
            setsid();
            // (nothing of this one's kept open: the old AppImage's runtime unmounts only once its pipe is closed)
            if (close_range(3, ~0U, 0) != 0)
                for (int fd = 3; fd < most_fds; ++fd)
                    close(fd);
            execv(argv[0], argv.data());
            _exit(127);
        }
        return {};
    }

    fs::path appimage_;
};

bool folder_writable(const fs::path &folder) { return access(folder.c_str(), W_OK) == 0; }

} // namespace

FoundInstallation this_installation() {
    if (!release_build)
        return {nullptr, "a developer's build does not update itself"};
    const char *appimage = std::getenv("APPIMAGE");
    if (!appimage || *appimage == '\0')
        return {nullptr, "only the AppImage updates itself on Linux"};
    const fs::path file(appimage);
    std::error_code error;
    if (!fs::is_regular_file(file, error))
        return {nullptr, "the AppImage is not where $APPIMAGE says"};
    if (!folder_writable(file.parent_path()))
        return {nullptr, "the AppImage's folder cannot be written"};
    return {std::make_unique<AppImageInstallation>(file), {}};
}

} // namespace launcher
