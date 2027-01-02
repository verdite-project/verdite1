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

void mark_portable(const fs::path &folder) { std::ofstream(folder / "portable.txt").close(); }

} // namespace

TEST_CASE("portable.txt puts everything in data beside it") {
    const TestFolder games;
    CHECK(portable_folder(games.path, {}).folder.empty());
    CHECK(fs::is_empty(games.path));   // not portable: nothing made
    mark_portable(games.path);
    CHECK(portable_folder(games.path, {}).folder == games.path / "data");
    CHECK(fs::is_empty(games.path / "data"));
}

TEST_CASE("what is in data already stays") {
    const TestFolder games;
    mark_portable(games.path);
    fs::create_directories(games.path / "data" / "en");
    CHECK(portable_folder(games.path, {}).folder == games.path / "data");
    CHECK(fs::is_directory(games.path / "data" / "en"));
}

TEST_CASE("a folder named portable.txt is not the file") {
    const TestFolder games;
    fs::create_directory(games.path / "portable.txt");
    CHECK(portable_folder(games.path, {}).folder.empty());
    CHECK(portable_folder(games.path, {}).why_not.empty());
}

TEST_CASE("an AppImage and a Mac app look beside themselves, not inside") {
    const TestFolder games;
    mark_portable(games.path);
    const fs::path mount = games.path / "mount" / "usr" / "bin";
    fs::create_directories(mount);
    CHECK(portable_folder(mount, {}).folder.empty());
    CHECK(portable_folder(mount, games.path / "Verdite1.AppImage").folder == games.path / "data");
    const fs::path resources = games.path / "Verdite1.app" / "Contents" / "Resources" / "";   // SDL ends it with a separator
    fs::create_directories(resources);
    CHECK(portable_folder(resources, {}).folder == games.path / "data");
}

TEST_CASE("a data folder that cannot be made or written is not used, and says so") {
    const TestFolder games;
    mark_portable(games.path);
    std::ofstream(games.path / "data") << "a file";
    CHECK(portable_folder(games.path, {}).folder.empty());
    CHECK_FALSE(portable_folder(games.path, {}).why_not.empty());
    fs::remove(games.path / "data");
    fs::create_directories(games.path / "data" / ".write-test");   // the probe's name taken by a folder
    CHECK(portable_folder(games.path, {}).folder.empty());
    CHECK_FALSE(portable_folder(games.path, {}).why_not.empty());
}

TEST_CASE("no program folder is not portable") { CHECK(portable_folder({}, {}).folder.empty()); }
