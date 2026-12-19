#include <verdite/running_lock.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <utility>

using namespace verdite;

TEST_CASE("a running lock is held until it goes, by one holder") {
    const auto file = std::filesystem::temp_directory_path() / "verdite_running_lock_test";
    std::filesystem::remove(file);
    CHECK_FALSE(RunningLock::held(file));
    CHECK_FALSE(std::filesystem::exists(file));
    {
        std::optional<RunningLock> lock = RunningLock::take(file);
        REQUIRE(lock.has_value());
        CHECK(RunningLock::held(file));
        CHECK_FALSE(RunningLock::take(file).has_value());
        const std::optional<RunningLock> moved = std::move(lock);
        CHECK(RunningLock::held(file));
    }
    CHECK_FALSE(RunningLock::held(file));
    CHECK(RunningLock::take(file).has_value());
    std::filesystem::remove(file);
}

TEST_CASE("a running lock where no file can be made is not had") {
    const auto file = std::filesystem::temp_directory_path() / "verdite_no_such_folder" / "lock";
    CHECK_FALSE(RunningLock::take(file).has_value());
    CHECK_FALSE(RunningLock::held(file));
}
