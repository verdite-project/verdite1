// A problem report's texts, link and zip (verdite/problem_report.h).
#include <verdite/problem_report.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iterator>
#include <utility>

namespace fs = std::filesystem;

namespace verdite {
namespace {

constexpr std::uintmax_t save_file_bytes_most = std::uintmax_t{8} << 20U;   // bigger is not a save
constexpr std::uintmax_t save_bytes_most = std::uintmax_t{32} << 20U;
constexpr std::size_t cut_step_bytes = 64;
constexpr std::string_view cut_note = "\n(cut short: the rest is in the report's zip)";

bool word_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool same_letters(std::string_view text, std::size_t at, std::string_view word) {
    if (word.size() > text.size() - at)
        return false;
    for (std::size_t index = 0; index < word.size(); ++index)
        if (std::tolower(static_cast<unsigned char>(text[at + index])) !=
            std::tolower(static_cast<unsigned char>(word[index])))
            return false;
    return true;
}

// The redaction that starts at `at`, if any; words come longest first.
const Redaction *match_at(std::string_view text, std::size_t at, std::span<const Redaction *const> words) {
    for (const Redaction *each : words) {
        if (!same_letters(text, at, each->word))
            continue;
        const std::size_t end = at + each->word.size();
        const bool touched = (at > 0 && word_char(text[at - 1])) || (end < text.size() && word_char(text[end]));
        if (each->whole_word && touched)
            continue;
        return each;
    }
    return nullptr;
}

bool mail_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '.' || c == '_' || c == '-' || c == '+';
}

// An e-mail address around the '@' at `at`: where it starts and ends.
std::optional<std::pair<std::size_t, std::size_t>> mail_around(std::string_view text, std::size_t at) {
    std::size_t start = at;
    std::size_t end = at + 1;
    while (start > 0 && mail_char(text[start - 1]))
        --start;
    bool dot = false;
    while (end < text.size() && mail_char(text[end])) {
        dot = dot || text[end] == '.';
        ++end;
    }
    while (end > at + 1 && text[end - 1] == '.')   // a sentence's full stop
        --end;
    if (start == at || end == at + 1 || !dot)
        return std::nullopt;
    if (std::string_view(text.substr(at + 1, end - at - 1)).find('.') == std::string_view::npos)
        return std::nullopt;
    return std::pair{start, end};
}

std::string without_mail(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    std::size_t copied = 0;
    for (std::size_t at = text.find('@'); at != std::string_view::npos; at = text.find('@', at + 1)) {
        const auto found = mail_around(text, at);
        if (!found || found->first < copied)
            continue;
        out.append(text.substr(copied, found->first - copied));
        out += "<e-mail>";
        copied = found->second;
        at = found->second - 1;
    }
    out.append(text.substr(copied));
    return out;
}

// A value for a link's query: everything but letters, digits and -_.~ as %XX (UTF-8 bytes).
std::string url_encoded(std::string_view text) {
    static constexpr std::array<char, 16> hex{'0', '1', '2', '3', '4', '5', '6', '7',
                                              '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    std::string out;
    out.reserve(text.size() * 3 / 2);
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) != 0 || c == '-' || c == '_' || c == '.' || c == '~') {
            out += c;
            continue;
        }
        out += '%';
        out += hex[byte >> 4U];
        out += hex[byte & 15U];
    }
    return out;
}

// The parts of the link that can be cut, as they are now.
struct LinkParts {
    std::string what, where, details, body;
};

std::string form_url(const IssueForm &form, const LinkParts &parts) {
    std::string url = "https://github.com/" + std::string(form.repository) + "/issues/new?template=report.yml";
    const std::array<std::pair<std::string_view, std::string_view>, 5> fields{{{"title", form.title},
                                                                              {"what", parts.what},
                                                                              {"where", parts.where},
                                                                              {"details", parts.details},
                                                                              {"body", parts.body}}};
    for (const auto &[id, text] : fields)
        if (!text.empty())
            url += "&" + std::string(id) + "=" + url_encoded(text);
    return url;
}

// A plain issue's text, for when the form is not there (GitHub reads forms from the default branch
// only): the boxes' texts in one. The form ignores it.
std::string plain_body(const IssueForm &form) {
    std::string body;
    if (!form.what.empty())
        body += std::string(form.what) + "\n\n";
    if (!form.where.empty())
        body += "Where: " + std::string(form.where) + "\n\n";
    body += "Please drag the report file (.zip) and a screenshot of the problem in here.\n";
    if (!form.details.empty())
        body += "\n```\n" + std::string(form.details) + "\n```\n";
    return body;
}

// The text's first `bytes`, cut at a line's end, with a note.
std::string cut(std::string_view text, std::size_t bytes) {
    if (bytes >= text.size())
        return std::string(text);
    const std::size_t end = text.rfind('\n', bytes);
    if (end == std::string_view::npos)
        return std::string(cut_note.substr(1));
    return std::string(text.substr(0, end)) + std::string(cut_note);
}

// Cuts `text` (one of the parts) until the link fits or it is gone.
void cut_to_fit(const IssueForm &form, LinkParts &parts, std::string &text, std::string_view whole,
                std::size_t max_bytes, std::string &url) {
    for (std::size_t keep = whole.size(); url.size() > max_bytes && keep > 0;) {
        keep = keep > cut_step_bytes ? keep - cut_step_bytes : 0;
        text = keep > 0 ? cut(whole, keep) : std::string();
        url = form_url(form, parts);
    }
}

std::optional<std::string> file_bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad())
        return std::nullopt;
    return bytes;
}

std::vector<std::uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

bool write_whole(const fs::path &path, std::span<const std::uint8_t> bytes) {
    fs::path part = path;
    part += ".tmp";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out.flush())
            return false;
    }
    std::error_code error;
    fs::rename(part, path, error);
    if (error)
        fs::remove(part, error);
    return !error;
}

} // namespace

std::string redact(std::string_view text, std::span<const Redaction> words) {
    std::vector<const Redaction *> order;
    for (const Redaction &each : words)
        if (!each.word.empty())
            order.push_back(&each);
    std::stable_sort(order.begin(), order.end(),
                     [](const Redaction *a, const Redaction *b) { return a->word.size() > b->word.size(); });
    std::string out;
    out.reserve(text.size());
    for (std::size_t at = 0; at < text.size();) {
        if (const Redaction *found = match_at(text, at, order)) {
            out += found->stand_in;
            at += found->word.size();
        } else {
            out += text[at++];
        }
    }
    return without_mail(out);
}

std::string issue_url(const IssueForm &form, std::size_t max_bytes) {
    const std::string body = plain_body(form);
    LinkParts parts{std::string(form.what), std::string(form.where), std::string(form.details), body};
    std::string url = form_url(form, parts);
    cut_to_fit(form, parts, parts.body, body, max_bytes, url);
    cut_to_fit(form, parts, parts.details, form.details, max_bytes, url);
    cut_to_fit(form, parts, parts.where, form.where, max_bytes, url);
    cut_to_fit(form, parts, parts.what, form.what, max_bytes, url);
    return url;
}

std::string head_and_tail(std::string_view text, std::size_t head_lines, std::size_t tail_bytes) {
    std::size_t head_end = 0;
    for (std::size_t line = 0; line < head_lines && head_end < text.size(); ++line) {
        const std::size_t newline = text.find('\n', head_end);
        head_end = newline == std::string_view::npos ? text.size() : newline + 1;
    }
    if (tail_bytes >= text.size() - head_end)
        return std::string(text);
    std::size_t tail_start = text.size() - tail_bytes;
    if (const std::size_t newline = text.find('\n', tail_start);
        newline != std::string_view::npos && newline + 1 < text.size())
        tail_start = newline + 1;
    std::string out(text.substr(0, head_end));
    out += "\n... (" + std::to_string(tail_start - head_end) + " bytes left out) ...\n\n";
    out += text.substr(tail_start);
    return out;
}

ReportBundle::ReportBundle(std::vector<Redaction> words) : words_(std::move(words)) {}

void ReportBundle::add_text(std::string name, std::string_view text) {
    entries_.push_back({std::move(name), bytes_of(redacted(text))});
}

bool ReportBundle::add_log(std::string name, const fs::path &path, std::size_t head_lines, std::size_t tail_bytes) {
    const std::optional<std::string> log = file_bytes(path);
    if (!log)
        return false;
    add_text(std::move(name), head_and_tail(*log, head_lines, tail_bytes));
    return true;
}

void ReportBundle::add_picture(std::string name, std::span<const std::uint8_t> rgba, std::uint32_t width,
                               std::uint32_t height) {
    std::vector<std::uint8_t> png = png_image(rgba, width, height);
    if (!png.empty())
        entries_.push_back({std::move(name), std::move(png)});
}

bool ReportBundle::add_save(std::string name, const fs::path &path) {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(path, error);
    if (error || size > save_file_bytes_most || size > save_bytes_most - save_bytes_)
        return false;
    const std::optional<std::string> bytes = file_bytes(path);
    return bytes && add_save(std::move(name), bytes_of(*bytes));
}

bool ReportBundle::add_save(std::string name, std::span<const std::uint8_t> bytes) {
    if (bytes.size() > save_file_bytes_most || bytes.size() > save_bytes_most - save_bytes_)
        return false;
    save_bytes_ += bytes.size();
    entries_.push_back({std::move(name), {bytes.begin(), bytes.end()}});
    return true;
}

std::optional<fs::path> ReportBundle::write(const fs::path &folder, std::string_view stem) const {
    const std::optional<std::vector<std::uint8_t>> archive = zip_archive(entries_, std::time(nullptr));
    if (!archive)
        return std::nullopt;
    std::error_code error;
    fs::create_directories(folder, error);
    fs::path zip = folder / fs::path(std::u8string(stem.begin(), stem.end()) + u8".zip");
    if (!write_whole(zip, *archive))
        return std::nullopt;
    return zip;
}

std::string ReportBundle::redacted(std::string_view text) const {
    return redact(text, words_);
}

std::string report_timestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::array<char, 32> text{};
    const std::size_t length = std::strftime(text.data(), text.size(), "%Y%m%d-%H%M%S", &local);
    return {text.data(), length};
}

} // namespace verdite
