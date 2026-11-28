#include "../game_process.h"

#include <doctest/doctest.h>

using namespace launcher;

TEST_CASE("a command's report keeps its facts and its last progress") {
    CommandReport report;
    report.take({"language", "ja"});
    report.take({"progress", "0.10 Copying the game files"});
    report.take({"language", "en"});
    report.take({"progress", "0.60 Making the English game files"});
    report.take({"progress", "not a number"});
    CHECK(report.first("language").value_or("") == "ja");
    CHECK(report.all("language") == std::vector<std::string>{"ja", "en"});
    CHECK_FALSE(report.first("error").has_value());
    CHECK_FALSE(report.first("progress").has_value());
    REQUIRE(report.progress().has_value());
    CHECK(report.progress().value_or(verdite::Progress{}).doing == "Making the English game files");
}
