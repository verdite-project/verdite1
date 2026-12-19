#ifndef VERDITE_RUNNING_LOCK_H
#define VERDITE_RUNNING_LOCK_H
// How a launcher knows the game is running: the game holds a lock on a file for as long as its
// process lives. The system lets go of it however the process ends, so a crash leaves nothing stale.
#include <cstdint>
#include <filesystem>
#include <optional>

namespace verdite {

class RunningLock {
public:
    // The lock on `file`, made if missing; nothing when another holds it or it cannot be taken.
    [[nodiscard]] static std::optional<RunningLock> take(const std::filesystem::path &file);
    // Whether someone holds it now. False when that cannot be told.
    [[nodiscard]] static bool held(const std::filesystem::path &file);

    RunningLock(RunningLock &&other) noexcept;
    RunningLock &operator=(RunningLock &&other) noexcept;
    RunningLock(const RunningLock &) = delete;
    RunningLock &operator=(const RunningLock &) = delete;
    ~RunningLock();

private:
    explicit RunningLock(std::intptr_t handle) : handle_(handle) {}
    std::intptr_t handle_; // the open, locked file: a descriptor, or Windows' HANDLE; -1 for none
};

} // namespace verdite

#endif // VERDITE_RUNNING_LOCK_H
