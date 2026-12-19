#include <verdite/mod_link.h>

#include <verdite/mod_archive.h>

#include <cJSON.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <memory>
#include <system_error>

namespace verdite {
namespace {
namespace fs = std::filesystem;

constexpr std::size_t id_least_chars = 2;
constexpr std::size_t id_most_chars = 40;
constexpr std::size_t digest_digits = 64;
constexpr std::uint64_t entry_most_bytes = std::uint64_t{64} * 1024;
constexpr std::uint64_t signature_most_bytes = 1024;
constexpr std::chrono::minutes request_life{10};
// What a URL is written with besides letters and digits, less what curl expands ({} and []).
constexpr std::string_view url_marks = "-._~:/?#@!$&()*+,;=%";

struct DocumentFree {
    void operator()(cJSON *document) const { cJSON_Delete(document); }
};
using Document = std::unique_ptr<cJSON, DocumentFree>;

std::string text_of(const cJSON *object, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsString(item) && item->valuestring ? std::string(item->valuestring) : std::string();
}

double number_of(const cJSON *object, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsNumber(item) ? item->valuedouble : 0;
}

bool lower_or_digit(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

bool is_id(std::string_view id) {
    return id.size() >= id_least_chars && id.size() <= id_most_chars && id.front() != '-' &&
           std::ranges::all_of(id, [](char c) { return lower_or_digit(c) || c == '-'; });
}

bool is_digest(std::string_view text) {
    return text.size() == digest_digits &&
           std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool plain_url(std::string_view url) {
    return std::ranges::all_of(url, [](char c) {
        return lower_or_digit(c) || (c >= 'A' && c <= 'Z') || url_marks.find(c) != std::string_view::npos;
    });
}

ModListEntryOrWhy refused(std::string why) { return {std::nullopt, std::move(why)}; }

// A signed entry's fields.
ModListEntryOrWhy read_entry(const ModListSource &source, std::string_view id, std::string_view text) {
    const Document document(cJSON_ParseWithLength(text.data(), text.size()));
    if (!cJSON_IsObject(document.get()))
        return refused("The mod's listing could not be read.");
    if (text_of(document.get(), "game") != source.game)
        return refused("This mod is for another game.");
    if (text_of(document.get(), "id") != id)
        return refused("The site answered with another mod's listing.");
    const cJSON *download = cJSON_GetObjectItemCaseSensitive(document.get(), "download");
    ModListEntry entry;
    entry.name = text_of(document.get(), "name");
    entry.url = text_of(download, "url");
    entry.sha256 = text_of(download, "sha256");
    entry.folder = text_of(download, "folder");
    const double size = number_of(download, "size_bytes");
    if (!entry.url.starts_with(source.url_prefix) || !plain_url(entry.url))
        return refused("The mod's download is not at an address the game takes.");
    if (!is_digest(entry.sha256) || entry.folder.empty())
        return refused("The mod's listing does not say enough about its download to check it.");
    if (size < 1 || size > static_cast<double>(mod_archive_bytes_most))
        return refused("The mod's download is too large, or its size is not given.");
    entry.size_bytes = static_cast<std::uint64_t>(size);
    if (entry.name.empty())
        entry.name = std::string(id);
    return {std::move(entry), {}};
}
} // namespace

std::optional<std::string> mod_link_id(std::string_view link, std::string_view scheme) {
    const std::string prefix = std::string(scheme) + "://install/";
    if (!link.starts_with(prefix))
        return std::nullopt;
    std::string_view id = link.substr(prefix.size());
    if (id.ends_with('/'))
        id.remove_suffix(1);
    return is_id(id) ? std::optional<std::string>(id) : std::nullopt;
}

ModListEntryOrWhy mod_list_entry(const ModListSource &source, std::string_view id, const ReleaseFetch &fetch) {
    if (!is_id(id))
        return refused("That is not a mod's name on the site.");
    const std::string entry_url = source.site + std::string(id) + "/entry.json";
    const auto text = fetch(entry_url, entry_most_bytes);
    if (!text)
        return refused("The mods site could not be reached, or it does not list this mod.");
    const auto signature = fetch(entry_url + ".sig", signature_most_bytes);
    if (!signature)
        return refused("The mod's listing is not signed yet. New and changed mods are signed within half an hour.");
    if (!release_signed_by(source.key, *text, *signature))
        return refused("The mod's listing is not signed by the mods site, so it was not trusted.");
    return read_entry(source, id, *text);
}

bool mod_request_write(const fs::path &file, std::string_view id) {
    if (!is_id(id))
        return false;
    fs::path part = file;
    part += ".new";
    std::error_code error;
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << id << '\n';
        out.close();
        if (out.fail()) {
            fs::remove(part, error);
            return false;
        }
    }
    fs::rename(part, file, error); // (whole, so the game never reads half of it)
    if (!error)
        return true;
    fs::remove(part, error);
    return false;
}

std::optional<std::string> mod_request_take(const fs::path &file) {
    std::error_code error;
    const auto written = fs::last_write_time(file, error);
    if (error)
        return std::nullopt;
    const bool fresh = fs::file_time_type::clock::now() - written < request_life;
    std::string id;
    {
        std::ifstream in(file, std::ios::binary);
        std::string text(id_most_chars + 2, '\0');
        in.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<std::size_t>(in.gcount()));
        id = text.substr(0, text.find('\n'));
    }
    fs::remove(file, error);
    return fresh && is_id(id) ? std::optional<std::string>(id) : std::nullopt;
}

} // namespace verdite
