// What RecompLauncher tells a program, and reads from its setup step (verdite/recomplauncher.h)
#include <verdite/recomplauncher.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace verdite {
namespace {

std::string_view value_of(EnvironmentLookup lookup, const char *name) {
    const char *value = lookup(name);
    return value ? std::string_view(value) : std::string_view();
}

std::string on_one_line(std::string_view text) {
    std::string line(text);
    std::ranges::replace_if(line, [](char c) { return c == '\n' || c == '\r'; }, ' ');
    return line;
}

} // namespace

RecompLauncher recomplauncher_read(EnvironmentLookup lookup) {
    RecompLauncher told;
    told.started = value_of(lookup, "RECOMPLAUNCHER") == "1";
    told.big_picture = told.started && value_of(lookup, "RECOMPLAUNCHER_MODE") == "bigpicture";
    told.data_folder = value_of(lookup, "RECOMPLAUNCHER_DATA");
    return told;
}

std::string recomplauncher_progress_line(float done, std::string_view doing) {
    std::array<char, 16> fraction{};
    std::snprintf(fraction.data(), fraction.size(), "%.2f", static_cast<double>(std::clamp(done, 0.0f, 1.0f)));
    return std::string("progress ") + fraction.data() + ' ' + on_one_line(doing) + '\n';
}

std::string recomplauncher_wrong_input_line(std::string_view input, std::string_view why) {
    return "wrong-input " + std::string(input) + ' ' + on_one_line(why) + '\n';
}

} // namespace verdite
