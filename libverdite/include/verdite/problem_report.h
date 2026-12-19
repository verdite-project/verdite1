#ifndef VERDITE_PROBLEM_REPORT_H
#define VERDITE_PROBLEM_REPORT_H
// A problem report the player makes: a zip of what helps find a problem (the logs, the PC, the
// settings, the saves, a picture) and a link that opens the repository's issue form with parts
// of it filled in. A link can fill in an issue's text but cannot attach a file, so the player
// drags the zip into the form. The game decides what goes in and opens the link; this keeps the
// player's own names out of all of it, keeps the zip a size GitHub takes, and writes it.
// Holyland's (docs/PROBLEM_REPORTS.md). Nothing here sends anything.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <verdite/zip_archive.h>

namespace verdite {

// A private word and what it becomes ("/home/ann" -> "~", "ann" -> "<user>").
struct Redaction {
    std::string word;
    std::string stand_in;
    bool whole_word = false;   // only where no letter, digit or '_' touches it
};

// The text with each word replaced, the longest first (so a home folder goes before the user's
// name in it), and e-mail addresses as <e-mail>. Words compare without case: Windows writes its
// folders either way.
std::string redact(std::string_view text, std::span<const Redaction> words);

// The repository's issue form (.github/ISSUE_TEMPLATE/report.yml), its title and boxes filled in.
struct IssueForm {
    std::string_view repository;   // "owner/name"
    std::string_view title;
    std::string_view what;         // the form's "What happened"
    std::string_view where;        // the form's "Where in the game"
    std::string_view details;      // the form's "Details"
};
// The form's link, at most max_bytes long (GitHub refuses one much past 8000). The boxes' texts
// go in a plain issue's body too, which GitHub shows when the form is not on the default branch.
// Cut to fit, each at a line's end with a note: that body first, then Details, Where, What.
std::string issue_url(const IssueForm &form, std::size_t max_bytes);

// A text's first head_lines lines and last tail_bytes bytes (from a line's start), with a line
// saying how much was left out between; the text as it is when it is that short.
std::string head_and_tail(std::string_view text, std::size_t head_lines, std::size_t tail_bytes);

// A report's files on their way into its zip: texts redacted as they come in, logs cut to their
// start and end, saves kept within a budget (8 MB a file, 32 MB in all).
class ReportBundle {
public:
    explicit ReportBundle(std::vector<Redaction> words);

    void add_text(std::string name, std::string_view text);
    // A text file's first head_lines lines and last tail_bytes, redacted; false when unreadable.
    bool add_log(std::string name, const std::filesystem::path &path, std::size_t head_lines,
                 std::size_t tail_bytes);
    // A picture as name (a .png): rgba as png_image takes it.
    void add_picture(std::string name, std::span<const std::uint8_t> rgba, std::uint32_t width,
                     std::uint32_t height);
    // A save as it is; false when unreadable or past the budget.
    bool add_save(std::string name, const std::filesystem::path &path);
    // A save made in memory, as it is (a quick save taken for the report); false past the budget.
    bool add_save(std::string name, std::span<const std::uint8_t> bytes);

    // The zip, written whole as <folder>/<stem>.zip (written beside and put in place; the folder
    // made): its path, or nothing.
    [[nodiscard]] std::optional<std::filesystem::path> write(const std::filesystem::path &folder,
                                                             std::string_view stem) const;

    [[nodiscard]] std::string redacted(std::string_view text) const;

private:
    std::vector<Redaction> words_;
    std::vector<ZipEntry> entries_;
    std::uintmax_t save_bytes_ = 0;
};

// "20261124-153012", local time: a report's name.
std::string report_timestamp();

} // namespace verdite

#endif // VERDITE_PROBLEM_REPORT_H
