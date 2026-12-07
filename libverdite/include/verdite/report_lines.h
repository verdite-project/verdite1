#ifndef VERDITE_REPORT_LINES_H
#define VERDITE_REPORT_LINES_H
// What a program tells the program that started it (a launcher running the
// game to import a disc), on stdout among whatever else it prints: one fact a
// line, "@key value". The key is lower-case letters, digits and '-'; the value
// is the rest of the line. A value keeps to one line: a newline in it travels
// as "\n" and a backslash as "\\".
//
// Progress is the key "progress" with a value "0.40 Copying the game files":
// how much is done, from 0 to 1, then what is being done.
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace verdite {

struct ReportLine {
    std::string key;
    std::string value;
};

// The line for a fact, ending in '\n'.
[[nodiscard]] std::string report_line(std::string_view key, std::string_view value);
// The fact in a line (without or with its "\n" or "\r\n"); nothing for a line
// that is not one ("@" missing, no key, a key with other characters).
[[nodiscard]] std::optional<ReportLine> parse_report_line(std::string_view line);

struct Progress {
    float done = 0;   // 0 to 1
    std::string doing;
};

[[nodiscard]] std::string progress_line(float done, std::string_view doing);
// A "progress" value's parts; nothing when it does not start with a number
// from 0 to 1.
[[nodiscard]] std::optional<Progress> parse_progress(std::string_view value);

// A stream's bytes, as they come, cut into whole lines (without their ends).
class LineSplitter {
public:
    [[nodiscard]] std::vector<std::string> feed(std::string_view bytes);
    // What is left without a newline at the stream's end.
    [[nodiscard]] std::optional<std::string> finish();

private:
    std::string partial_;
};

} // namespace verdite

#endif // VERDITE_REPORT_LINES_H
