// A program's report to its starter (verdite/report_lines.h)
#include <verdite/report_lines.h>

#include <cctype>
#include <cstdlib>
#include <cstdio>

namespace verdite {
namespace {

bool is_key_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

std::string escaped(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\n')
            out += "\\n";
        else if (c != '\r')
            out += c;
    }
    return out;
}

std::string unescaped(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            out += value[i];
            continue;
        }
        const char next = value[++i];
        out += next == 'n' ? '\n' : next;
    }
    return out;
}

std::string_view without_line_end(std::string_view line) {
    if (!line.empty() && line.back() == '\n')
        line.remove_suffix(1);
    if (!line.empty() && line.back() == '\r')
        line.remove_suffix(1);
    return line;
}

} // namespace

std::string report_line(std::string_view key, std::string_view value) {
    std::string line = "@";
    line += key;
    if (!value.empty()) {
        line += ' ';
        line += escaped(value);
    }
    line += '\n';
    return line;
}

std::optional<ReportLine> parse_report_line(std::string_view line) {
    line = without_line_end(line);
    if (line.size() < 2 || line[0] != '@')
        return std::nullopt;
    line.remove_prefix(1);
    const std::size_t space = line.find(' ');
    const std::string_view key = line.substr(0, space);
    if (key.empty())
        return std::nullopt;
    for (char c : key) {
        if (!is_key_char(c))
            return std::nullopt;
    }
    const std::string_view value = space == std::string_view::npos ? std::string_view() : line.substr(space + 1);
    return ReportLine{std::string(key), unescaped(value)};
}

std::string progress_line(float done, std::string_view doing) {
    if (!(done >= 0))
        done = 0;
    if (done > 1)
        done = 1;
    char number[8] = {};
    std::snprintf(number, sizeof number, "%.2f", static_cast<double>(done));
    std::string value = number;
    value += ' ';
    value += doing;
    return report_line("progress", value);
}

std::optional<Progress> parse_progress(std::string_view value) {
    const std::size_t space = value.find(' ');
    const std::string_view number = value.substr(0, space);
    // (strtof, not from_chars: Android's libc++ has no from_chars for floats)
    const std::string text(number);
    if (text.empty() || std::isspace(static_cast<unsigned char>(text.front())) != 0)
        return std::nullopt;
    char *end = nullptr;
    const float done = std::strtof(text.c_str(), &end);
    if (end != text.c_str() + text.size() || !(done >= 0) || done > 1)
        return std::nullopt;
    const std::string_view doing = space == std::string_view::npos ? std::string_view() : value.substr(space + 1);
    return Progress{done, std::string(doing)};
}

std::vector<std::string> LineSplitter::feed(std::string_view bytes) {
    std::vector<std::string> lines;
    for (char c : bytes) {
        if (c != '\n') {
            partial_ += c;
            continue;
        }
        lines.emplace_back(without_line_end(partial_));
        partial_.clear();
    }
    return lines;
}

std::optional<std::string> LineSplitter::finish() {
    if (partial_.empty())
        return std::nullopt;
    std::string rest = std::move(partial_);
    partial_.clear();
    return rest;
}

} // namespace verdite
