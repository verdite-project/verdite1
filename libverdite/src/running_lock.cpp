#include <verdite/running_lock.h>

#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace verdite {
namespace {
constexpr std::intptr_t no_file = -1; // INVALID_HANDLE_VALUE too

enum class Missing { make, leave };
enum class Locked { yes, held_by_another, failed };

#ifdef _WIN32
HANDLE as_handle(std::intptr_t file) {
    return reinterpret_cast<HANDLE>(file); // NOLINT(performance-no-int-to-ptr): what Windows' handles are
}

std::intptr_t open_file(const std::filesystem::path &file, Missing missing) {
    // (shared, so a virus scanner reading it is never taken for a game)
    return reinterpret_cast<std::intptr_t>(
        CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, missing == Missing::make ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
}

Locked lock_file(std::intptr_t file) {
    OVERLAPPED at{};
    if (LockFileEx(as_handle(file), LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &at))
        return Locked::yes;
    return GetLastError() == ERROR_LOCK_VIOLATION ? Locked::held_by_another : Locked::failed;
}

void close_file(std::intptr_t file) {
    OVERLAPPED at{};
    UnlockFileEx(as_handle(file), 0, 1, 0, &at); // (closing lets go of it too, but only in time)
    CloseHandle(as_handle(file));
}
#else
std::intptr_t open_file(const std::filesystem::path &file, Missing missing) {
    constexpr mode_t own_file = 0644;
    return ::open(file.c_str(), O_RDWR | O_CLOEXEC | (missing == Missing::make ? O_CREAT : 0), own_file);
}

Locked lock_file(std::intptr_t file) {
    if (::flock(static_cast<int>(file), LOCK_EX | LOCK_NB) == 0)
        return Locked::yes;
    return errno == EWOULDBLOCK ? Locked::held_by_another : Locked::failed;
}

void close_file(std::intptr_t file) { ::close(static_cast<int>(file)); }
#endif
} // namespace

std::optional<RunningLock> RunningLock::take(const std::filesystem::path &file) {
    const std::intptr_t opened = open_file(file, Missing::make);
    if (opened == no_file)
        return std::nullopt;
    RunningLock lock(opened);
    if (lock_file(opened) != Locked::yes)
        return std::nullopt;
    return lock;
}

bool RunningLock::held(const std::filesystem::path &file) {
    const std::intptr_t opened = open_file(file, Missing::leave);
    if (opened == no_file)
        return false;
    const RunningLock closes(opened);
    return lock_file(opened) == Locked::held_by_another;
}

RunningLock::RunningLock(RunningLock &&other) noexcept : handle_(std::exchange(other.handle_, no_file)) {}

RunningLock &RunningLock::operator=(RunningLock &&other) noexcept {
    std::swap(handle_, other.handle_);
    return *this;
}

RunningLock::~RunningLock() {
    if (handle_ != no_file)
        close_file(handle_);
}

} // namespace verdite
