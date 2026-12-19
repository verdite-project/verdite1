#include <verdite/pc_facts.h>
#include <verdite/problem_report.h>
#include <verdite/zip_archive.h>

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace verdite;

namespace {
constexpr std::time_t some_day = 1795000000;

bool has(std::string_view text, std::string_view part) {
    return text.find(part) != std::string_view::npos;
}

std::string redacted(std::string_view text, std::vector<Redaction> words) {
    return redact(text, words);
}

std::vector<std::uint8_t> read_all(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string long_details() {
    std::string out;
    for (int line = 0; line < 2000; ++line)
        out += "detail line " + std::to_string(line) + "\n";
    return out;
}
} // namespace

TEST_CASE("a report's texts lose the player's names") {
    const std::vector<Redaction> words{{"ann", "<user>", true}, {"/home/ann", "~", false}, {"ann-pc", "<computer>", true}};
    CHECK(redacted("disc /home/ann/games/kf.cue", words) == "disc ~/games/kf.cue");
    CHECK(redacted("user ann logged", words) == "user <user> logged");
    CHECK(redacted("/tmp/-home-x-ann-y", {{"ann", "<user>", true}}) == "/tmp/-home-x-<user>-y");
    CHECK(redacted("annual planning", words) == "annual planning");
    CHECK(redacted("host ann-pc up", words) == "host <computer> up");
    CHECK(redacted(R"(C:\Users\ANN)", {{R"(c:\users\ann)", "~", false}}) == "~");
    CHECK(redacted("mail me: a.b+c@example.org.", {}) == "mail me: <e-mail>.");
    CHECK(redacted("at @ frame 5, x@y, x@y.", {}) == "at @ frame 5, x@y, x@y.");
    CHECK(redacted("plain text", {}) == "plain text");
}

TEST_CASE("the issue form's link carries the boxes") {
    const std::string url = issue_url({"o/r", "", "", "", "line one\nline two"}, 8000);
    CHECK(url.starts_with("https://github.com/o/r/issues/new?template=report.yml&details=line%20one%0Aline%20two&body="));
    CHECK(has(url, "&body=Please%20drag"));
    CHECK(has(url, "%60%60%60%0Aline%20one%0Aline%20two"));
    CHECK(has(issue_url({"o/r", "", "a b\n&=\xC3\xA9", "", ""}, 8000), "&what=a%20b%0A%26%3D%C3%A9"));
    const std::string roomy = issue_url({"o/r", "", "w", "floor 2", "d"}, 8000);
    CHECK(has(roomy, "&body=w%0A%0AWhere%3A%20floor%202"));
}

TEST_CASE("a long link is cut to fit, the plain issue's text first and what happened last") {
    const std::string details = long_details();
    const std::string cut = issue_url({"o/r", "Title", "what", "floor 2", details}, 4000);
    CHECK(cut.size() <= 4000);
    CHECK(has(cut, "&title=Title"));
    CHECK(has(cut, "&what=what"));
    CHECK(has(cut, "%28cut%20short"));
    CHECK_FALSE(has(cut, "&body="));
    CHECK(has(cut, "&where=floor%202"));
    CHECK(issue_url({"o/r", "", std::string(3000, 'w'), "", details}, 300).size() <= 300);
}

TEST_CASE("a log keeps its start and its end") {
    const std::string text = "1\n2\n3\n4\n5\n6\n7\n8\n9\n";
    CHECK(head_and_tail(text, 3, 100) == text);
    const std::string kept = head_and_tail(text, 2, 5);
    CHECK(kept.starts_with("1\n2\n"));
    CHECK(kept.ends_with("8\n9\n"));
    CHECK(has(kept, "bytes left out"));
}

TEST_CASE("a zip reads back as it was written") {
    std::vector<ZipEntry> entries{{"README.txt", {'h', 'i', '\n'}}, {"logs/kf.log", {}}, {"empty.bin", {}}};
    const std::string_view log_line = "[vulkan] a line of the log\n";
    for (std::size_t at = 0; at < 100000; ++at)
        entries[1].bytes.push_back(static_cast<std::uint8_t>(log_line[at % log_line.size()]));
    for (int each = 0; each < 5000; ++each)
        entries.push_back({"many/" + std::to_string(each), {static_cast<std::uint8_t>(each)}});
    const auto archive = zip_archive(entries, some_day);
    REQUIRE(archive.has_value());
    const auto log_only = zip_archive(std::span(entries).subspan(1, 1), some_day);
    REQUIRE(log_only.has_value());
    CHECK(log_only.value_or(std::vector<std::uint8_t>{}).size() < entries[1].bytes.size() / 10);
    const auto back = zip_entries(archive.value_or(std::vector<std::uint8_t>{}));
    REQUIRE(back.has_value());
    const std::vector<ZipEntry> read = back.value_or(std::vector<ZipEntry>{});
    REQUIRE(read.size() == entries.size());
    for (std::size_t at = 0; at < entries.size(); ++at) {
        CHECK(read[at].name == entries[at].name);
        CHECK(read[at].bytes == entries[at].bytes);
    }
    std::vector<std::uint8_t> broken = archive.value_or(std::vector<std::uint8_t>{});
    broken[40] ^= 0xFFU;   // in the first entry's header or data
    CHECK_FALSE(zip_entries(broken).has_value());
    CHECK_FALSE(zip_entries(std::vector<std::uint8_t>(10, 0)).has_value());
}

TEST_CASE("a picture becomes a PNG") {
    const std::vector<std::uint8_t> rgba(std::size_t{4} * 3 * 2, 200);
    const std::vector<std::uint8_t> png = png_image(rgba, 3, 2);
    REQUIRE(png.size() > 8);
    CHECK(png[1] == 'P');
    CHECK(png[2] == 'N');
    CHECK(png[3] == 'G');
    CHECK(png_image(rgba, 4, 2).empty());
    CHECK(png_image({}, 0, 0).empty());
}

TEST_CASE("a bundle redacts its texts, keeps saves within their budget and writes one zip") {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "verdite-problem-report-test";
    std::error_code error;
    fs::remove_all(folder, error);
    fs::create_directories(folder);
    std::ofstream(folder / "a.kfs", std::ios::binary) << "save a";
    std::ofstream(folder / "big.kfs", std::ios::binary) << std::string(std::size_t{9} << 20U, 'x');
    std::ofstream(folder / "kf.log", std::ios::binary) << "line from /home/ann\n";
    ReportBundle bundle({{"/home/ann", "~", false}});
    bundle.add_text("t.txt", "at /home/ann/x");
    CHECK(bundle.add_log("logs/kf.log", folder / "kf.log", 10, 100));
    CHECK_FALSE(bundle.add_log("logs/none.log", folder / "none.log", 10, 100));
    CHECK(bundle.add_save("saves/a.kfs", folder / "a.kfs"));
    CHECK_FALSE(bundle.add_save("saves/big.kfs", folder / "big.kfs"));
    const std::vector<std::uint8_t> made = {1, 2, 3};
    CHECK(bundle.add_save("saves/made.card", made));
    CHECK_FALSE(bundle.add_save("saves/too_big.card", std::vector<std::uint8_t>(std::size_t{9} << 20U, 0)));
    bundle.add_picture("screenshot.png", std::vector<std::uint8_t>(16, 255), 2, 2);
    const auto zip = bundle.write(folder / "out", "r");
    REQUIRE(zip.has_value());
    CHECK(fs::exists(zip.value_or(fs::path{})));
    CHECK_FALSE(fs::exists(folder / "out" / "r.zip.tmp"));
    const auto entries = zip_entries(read_all(zip.value_or(fs::path{}))).value_or(std::vector<ZipEntry>{});
    REQUIRE(entries.size() == 5);
    CHECK(std::string(entries[0].bytes.begin(), entries[0].bytes.end()) == "at ~/x");
    CHECK(std::string(entries[1].bytes.begin(), entries[1].bytes.end()) == "line from ~\n");
    CHECK(entries[2].name == "saves/a.kfs");
    CHECK(entries[3].name == "saves/made.card");
    CHECK(entries[3].bytes == made);
    CHECK(entries[4].name == "screenshot.png");
    fs::remove_all(folder, error);
}

TEST_CASE("the machine's facts and the words that would name the player") {
    const std::string facts = pc_facts(std::filesystem::temp_directory_path());
    CHECK(has(facts, "System: "));
    CHECK(has(facts, "CPU: "));
    CHECK(has(facts, "Memory: "));
    CHECK(has(facts, "Free space in the data folder: "));
    CHECK(has(environment_facts("KF_"), "Command line: "));
    for (const Redaction &word : private_words())
        CHECK_FALSE(word.word.empty());
}
