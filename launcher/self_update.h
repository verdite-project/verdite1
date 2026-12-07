// Updating Verdite1 in place (docs/LAUNCHER.md, "Updates"), as holyland's launcher does: the release's file for this
// way of installing (installation.h) is downloaded, checked against the release's SHA256SUMS, and SHA256SUMS against
// its Ed25519 signature by the project's release key (verdite/release_update.h); then put in place, and the new
// launcher started. The game only asks (update-request.json); the launcher does it once the game has quit.
#pragma once

#include "installation.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>

namespace launcher {

// The release's page, for installing by hand.
[[nodiscard]] std::string release_page_url(std::string_view tag);

// One update: its download and checks on a thread of its own, the rest on the main thread.
class UpdateRun {
public:
    enum class State { working, ready, failed };
    struct View {
        State state = State::working;
        std::string stage = "Starting";
        std::uint64_t done_bytes = 0;
        std::uint64_t total_bytes = 0; // 0 when not known
        std::string why;               // failed: why, for the player
    };

    // Starts the update to `tag`, which must be plain (verdite::release_tag_is_plain). `installation` outlives it.
    UpdateRun(const Installation &installation, std::string tag);
    UpdateRun(const UpdateRun &) = delete;
    UpdateRun &operator=(const UpdateRun &) = delete;
    ~UpdateRun(); // stops the download and waits for it

    [[nodiscard]] View view() const;
    // Once ready: the update put in place and the new launcher started with `args`. "" when it has started (exit
    // now), else why not.
    [[nodiscard]] std::string install(std::span<const std::string> args);

private:
    void run(const std::string &tag); // the update's thread
    void stage(std::string_view what);
    bool bytes(std::uint64_t done_bytes, std::uint64_t total_bytes);

    const Installation &installation_;
    mutable std::mutex mutex_;
    View view_;
    std::filesystem::path update_; // ready: what replace_and_start takes
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

} // namespace launcher
