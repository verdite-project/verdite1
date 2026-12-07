#include <verdite/report_lines.h>

#include <doctest/doctest.h>

using namespace verdite;

TEST_CASE("a report line carries its key and value back") {
    const auto line = parse_report_line(report_line("error", "Not King's Field.\nUse the Japanese disc \\ an .iso."));
    REQUIRE(line.has_value());
    CHECK(line.value_or(ReportLine{}).key == "error");
    CHECK(line.value_or(ReportLine{}).value == "Not King's Field.\nUse the Japanese disc \\ an .iso.");
    CHECK(report_line("done", "") == "@done\n");
    CHECK(parse_report_line("@done").value_or(ReportLine{"x", "x"}).value.empty());
}

TEST_CASE("lines that are not reports are passed over") {
    CHECK_FALSE(parse_report_line("Copying game files from /tmp/kf.cue").has_value());
    CHECK_FALSE(parse_report_line("@").has_value());
    CHECK_FALSE(parse_report_line("@ value").has_value());
    CHECK_FALSE(parse_report_line("@Done").has_value());
    CHECK_FALSE(parse_report_line("@do:ne value").has_value());
    CHECK(parse_report_line("@disc-beside /a b.cue\r\n").value_or(ReportLine{}).value == "/a b.cue");
}

TEST_CASE("progress is a fraction and what is being done") {
    const auto line = parse_report_line(progress_line(0.4f, "Copying the game files"));
    REQUIRE(line.has_value());
    CHECK(line.value_or(ReportLine{}).key == "progress");
    const auto progress = parse_progress(line.value_or(ReportLine{}).value);
    REQUIRE(progress.has_value());
    CHECK(progress.value_or(Progress{}).done == doctest::Approx(0.4f));
    CHECK(progress.value_or(Progress{}).doing == "Copying the game files");
    CHECK(parse_progress(parse_report_line(progress_line(7.0f, "x")).value_or(ReportLine{}).value)
              .value_or(Progress{}).done == doctest::Approx(1.0f));
    CHECK_FALSE(parse_progress("1.5 too far").has_value());
    CHECK_FALSE(parse_progress("-0.1 behind").has_value());
    CHECK_FALSE(parse_progress("half done").has_value());
    CHECK(parse_progress("1").value_or(Progress{}).doing.empty());
}

TEST_CASE("a stream is cut into whole lines as it comes") {
    LineSplitter lines;
    CHECK(lines.feed("@progress 0.1 Rea").empty());
    const auto first = lines.feed("ding\r\nplain\n@do");
    REQUIRE(first.size() == 2);
    CHECK(first[0] == "@progress 0.1 Reading");
    CHECK(first[1] == "plain");
    CHECK(lines.finish().value_or("") == "@do");
    CHECK_FALSE(lines.finish().has_value());
}
