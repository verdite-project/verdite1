#include <verdite/portable_folder.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>

using verdite::portable_folder;
namespace fs = std::filesystem;

namespace {

// A new folder, removed with all in it at the end of the test.
struct TestFolder {
    fs::path path = fs::temp_directory_path() / ("verdite-portable-" + std::to_string(std::random_device{}()));
    TestFolder() { fs::create_directories(path); }
    ~TestFolder() {
        std::error_code error;
        fs::remove_all(path, error);
    }
    TestFolder(const TestFolder &) = delete;
    TestFolder &operator=(const TestFolder &) = delete;
};

} // namespace

TEST_CASE("only a folder named portable makes a program portable") {
    const TestFolder games;
    CHECK(portable_folder(games.path, {}).folder.empty());
    std::ofstream(games.path / "portable") << "a file";
    CHECK(portable_folder(games.path, {}).folder.empty());
    CHECK(portable_folder(games.path, {}).why_not.empty());
    fs::remove(games.path / "portable");
    fs::create_directory(games.path / "portable");
    CHECK(portable_folder(games.path, {}).folder == games.path / "portable");
    CHECK(fs::is_empty(games.path / "portable"));
}

TEST_CASE("an AppImage and a Mac app look beside themselves, not inside") {
    const TestFolder games;
    fs::create_directory(games.path / "portable");
    const fs::path mount = games.path / "mount" / "usr" / "bin";
    fs::create_directories(mount);
    CHECK(portable_folder(mount, {}).folder.empty());
    CHECK(portable_folder(mount, games.path / "Verdite1.AppImage").folder == games.path / "portable");
    const fs::path resources = games.path / "Verdite1.app" / "Contents" / "Resources" / "";   // SDL ends it with a separator
    fs::create_directories(resources);
    CHECK(portable_folder(resources, {}).folder == games.path / "portable");
}

TEST_CASE("a portable folder that cannot be written is not used, and says so") {
    const TestFolder games;
    fs::create_directories(games.path / "portable" / ".write-test");   // the probe's name taken by a folder
    const auto found = portable_folder(games.path, {});
    CHECK(found.folder.empty());
    CHECK_FALSE(found.why_not.empty());
}

TEST_CASE("no program folder is not portable") { CHECK(portable_folder({}, {}).folder.empty()); }
