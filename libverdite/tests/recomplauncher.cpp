#include <verdite/recomplauncher.h>

#include <doctest/doctest.h>

#include <string_view>

using namespace verdite;

TEST_CASE("a program started without RecompLauncher is told nothing") {
    const RecompLauncher told = recomplauncher_read([](const char *) -> const char * { return nullptr; });
    CHECK_FALSE(told.started);
    CHECK_FALSE(told.big_picture);
    CHECK(told.data_folder.empty());
}

TEST_CASE("RecompLauncher's variables are read") {
    const RecompLauncher told = recomplauncher_read([](const char *name) -> const char * {
        const std::string_view asked = name;
        if (asked == "RECOMPLAUNCHER")
            return "1";
        if (asked == "RECOMPLAUNCHER_MODE")
            return "bigpicture";
        return asked == "RECOMPLAUNCHER_DATA" ? "/games/Verdite1/recompdata" : nullptr;
    });
    CHECK(told.started);
    CHECK(told.big_picture);
    CHECK(told.data_folder == "/games/Verdite1/recompdata");
}

TEST_CASE("empty, off and desktop values are not taken for the other thing") {
    const RecompLauncher desktop = recomplauncher_read([](const char *name) -> const char * {
        const std::string_view asked = name;
        if (asked == "RECOMPLAUNCHER")
            return "1";
        return asked == "RECOMPLAUNCHER_MODE" ? "desktop" : "";
    });
    CHECK(desktop.started);
    CHECK_FALSE(desktop.big_picture);
    CHECK(desktop.data_folder.empty());
    const RecompLauncher off = recomplauncher_read([](const char *name) -> const char * {
        return std::string_view(name) == "RECOMPLAUNCHER_MODE" ? "bigpicture" : "0";
    });
    CHECK_FALSE(off.started);
    CHECK_FALSE(off.big_picture);
}

TEST_CASE("the setup step's lines are one line each") {
    CHECK(recomplauncher_progress_line(0.4f, "Copying the game files") == "progress 0.40 Copying the game files\n");
    CHECK(recomplauncher_progress_line(7.0f, "Ready") == "progress 1.00 Ready\n");
    CHECK(recomplauncher_wrong_input_line("game", "Not King's Field.\nUse the Japanese disc.") ==
          "wrong-input game Not King's Field. Use the Japanese disc.\n");
}
