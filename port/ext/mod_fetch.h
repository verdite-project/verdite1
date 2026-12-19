#pragma once
// A mod got from the mods site (verdite.org/mods/verdite1/): its entry, trusted by the mod list key's
// signature (verdite/mod_link.h), then its package, downloaded, checked against the entry and read.
// Nothing is installed here. KF_MODS_URL with KF_MODS_KEY is a test's site (docs/MODDING.md).
#include "mod_install.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace kf::ext {

// The mods site's page for this game, ending in '/'; a mod's page is its id after that.
[[nodiscard]] std::string mod_site_url();

struct ModFetchView {
    enum class State { working, ready, failed };
    State state = State::working;
    std::string stage;              // working: what it is doing, for the player
    std::uint64_t done_bytes = 0;   // of the download, when total_bytes is not 0
    std::uint64_t total_bytes = 0;
    std::string why;                // failed: why, for the player
};

// One mod's fetch, on a thread of its own. The rest on the game's thread.
class ModFetch {
public:
    explicit ModFetch(std::string id);
    ~ModFetch();   // stops it, within about a tenth of a second while it downloads
    ModFetch(const ModFetch &) = delete;
    ModFetch &operator=(const ModFetch &) = delete;

    [[nodiscard]] ModFetchView view() const;
    // Once ready: the package, which the fetch no longer touches.
    [[nodiscard]] const ModPackage &package() const { return package_; }

private:
    void run(const std::string &id);
    void stage(std::string what, std::uint64_t total_bytes);
    void fail(std::string why);
    bool downloaded(std::uint64_t done_bytes);

    mutable std::mutex lock_;
    ModFetchView view_;                    // under lock_
    ModPackage package_;                   // the thread's until the view is ready
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

} // namespace kf::ext
