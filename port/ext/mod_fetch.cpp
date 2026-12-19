#include "mod_fetch.h"

#include <kf/platform/user_folder.h>

#include <verdite/curl_download.h>
#include <verdite/mod_link.h>
#include <verdite/sha256.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>
#include <utility>

namespace kf::ext {
namespace {
namespace fs = std::filesystem;
using verdite::DownloadProtocols;

constexpr const char *site_url = "https://verdite.org/mods/verdite1/";
constexpr const char *site_game = "verdite1";
constexpr const char *user_agent = "verdite1/" KF_VERSION;

struct ModSite {
    verdite::ModListSource list;
    DownloadProtocols protocols = DownloadProtocols::https_only;
};

const char *test_site() {
    const char *url = std::getenv("KF_MODS_URL");
    return url && *url ? url : nullptr;
}

ModSite mod_site() {
    const char *test_key = std::getenv("KF_MODS_KEY");
    const char *key_hex = test_site() ? (test_key ? test_key : "") : VERDITE1_MOD_LIST_KEY_HEX;
    // (a key that does not read is all zeros: nothing is trusted)
    const auto key = verdite::release_key_from_hex(key_hex).value_or(verdite::ReleaseKey{});
    if (test_site())
        return {{mod_site_url(), site_game, "file://", key}, DownloadProtocols::https_and_file};
    return {{mod_site_url(), site_game, "https://", key}, DownloadProtocols::https_only};
}

std::string path_text(const fs::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

// The download, gone once the package is read.
struct TemporaryFile {
    fs::path path;
    explicit TemporaryFile(fs::path path_) : path(std::move(path_)) {}
    TemporaryFile(const TemporaryFile &) = delete;
    TemporaryFile &operator=(const TemporaryFile &) = delete;
    ~TemporaryFile() {
        std::error_code error;
        fs::remove(path, error);
    }
};

std::optional<std::string> read_text(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return in.bad() ? std::nullopt : std::optional<std::string>(std::move(text));
}
} // namespace

std::string mod_site_url() {
    std::string url = test_site() ? test_site() : site_url;
    if (!url.ends_with('/'))
        url += '/';
    return url;
}

ModFetch::ModFetch(std::string id) {
    stage("Reading its listing", 0);
    thread_ = std::thread([this, id = std::move(id)] { run(id); });
}

ModFetch::~ModFetch() {
    stopping_ = true;
    thread_.join();
}

ModFetchView ModFetch::view() const {
    std::lock_guard guard(lock_);
    return view_;
}

void ModFetch::stage(std::string what, std::uint64_t total_bytes) {
    std::lock_guard guard(lock_);
    view_ = {ModFetchView::State::working, std::move(what), 0, total_bytes, {}};
}

void ModFetch::fail(std::string why) {
    std::printf("[mods] not installed from the site: %s\n", why.c_str());
    std::lock_guard guard(lock_);
    view_ = {ModFetchView::State::failed, {}, 0, 0, std::move(why)};
}

bool ModFetch::downloaded(std::uint64_t done_bytes) {
    std::lock_guard guard(lock_);
    view_.done_bytes = done_bytes;
    return !stopping_;
}

// On the fetch's own thread.
void ModFetch::run(const std::string &id) {
    const ModSite site = mod_site();
    const TemporaryFile small(user_folder() / "mod-listing.download");
    const TemporaryFile zip(user_folder() / "mod-package.download");
    const verdite::ReleaseFetch fetch = [&](const std::string &url, std::uint64_t most_bytes) -> std::optional<std::string> {
        const std::string why = verdite::curl_download({url, small.path, most_bytes, user_agent, site.protocols},
                                                       [this](std::uint64_t) { return !stopping_; });
        if (why.empty())
            return read_text(small.path);
        std::printf("[mods] %s: %s\n", url.c_str(), why.c_str());
        return std::nullopt;
    };
    const verdite::ModListEntryOrWhy listed = verdite::mod_list_entry(site.list, id, fetch);
    if (!listed.entry)
        return fail(listed.why);
    const verdite::ModListEntry &entry = *listed.entry;

    stage("Downloading " + entry.name, entry.size_bytes);
    const std::string why = verdite::curl_download({entry.url, zip.path, entry.size_bytes, user_agent, site.protocols},
                                                   [this](std::uint64_t done_bytes) { return downloaded(done_bytes); });
    if (!why.empty())
        return fail("The download failed: " + why + ".");

    stage("Checking " + entry.name, 0);
    if (verdite::file_sha256(zip.path) != entry.sha256)
        return fail("The download is not the file the site lists (its checksum differs).");
    package_ = mod_package_read(path_text(zip.path));
    if (!package_.plan.refusal.empty())
        return fail(package_.plan.refusal);
    if (package_.plan.folder != entry.folder)
        return fail("The download holds another mod than the site lists.");
    std::lock_guard guard(lock_);
    view_ = {ModFetchView::State::ready, {}, 0, 0, {}};
}

} // namespace kf::ext
