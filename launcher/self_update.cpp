// Updating Verdite1 in place (self_update.h)
#include "self_update.h"

#include "curl_download.h"
#include "release_key.h"

#include <verdite/release_update.h>
#include <verdite/sha256.h>

#include <SDL3/SDL.h>

#include <cstdio>
#include <fstream>
#include <optional>
#include <system_error>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr const char *repository = "Voicedrew11/verdite1";
constexpr std::uint64_t answer_most_bytes = 1024 * 1024;
constexpr std::uint64_t sums_most_bytes = 64 * 1024;
constexpr std::uint64_t update_most_bytes = std::uint64_t{512} * 1024 * 1024; // the packages are ~14 MB

// Where an update comes from: GitHub's release, or a test's (VERDITE1_UPDATE_URL with VERDITE1_UPDATE_KEY).
struct UpdateSource {
    std::string release_url; // the answer about the one release (.../releases/tags/<tag>)
    std::string url_prefix;  // what every file's URL in it must start with
    Protocols protocols = Protocols::https_only;
    verdite::ReleaseKey key{}; // what SHA256SUMS must be signed with
};

UpdateSource update_source(std::string_view tag) {
    const char *test_url = SDL_getenv("VERDITE1_UPDATE_URL");
    if (test_url && *test_url) {
        const char *test_key = SDL_getenv("VERDITE1_UPDATE_KEY");
        // (no key: nothing is signed by all zeros, so nothing is put in place)
        const auto key = verdite::release_key_from_hex(test_key ? test_key : "");
        return {test_url, "file://", Protocols::https_and_file, key.value_or(verdite::ReleaseKey{})};
    }
    return {"https://api.github.com/repos/" + std::string(repository) + "/releases/tags/" + std::string(tag),
            "https://github.com/", Protocols::https_only, release_key};
}

std::optional<std::string> read_text(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad())
        return std::nullopt;
    return text;
}

void remove_quietly(const fs::path &file) {
    std::error_code error;
    fs::remove(file, error);
}

// A small file of the release (its answer, SHA256SUMS and its .sig), through `through` beside the download.
std::optional<std::string> fetch_small(const UpdateSource &source, const std::string &url, const fs::path &through,
                                       std::uint64_t most_bytes) {
    const std::string why = curl_download({url, through, most_bytes, source.protocols}, nullptr);
    if (!why.empty()) {
        std::fprintf(stderr, "[update] %s: %s\n", url.c_str(), why.c_str());
        return std::nullopt;
    }
    std::optional<std::string> text = read_text(through);
    remove_quietly(through);
    return text;
}

struct Checked {
    verdite::ReleaseAsset asset;
    std::string sha256;
};

struct CheckedOrWhy {
    std::optional<Checked> checked;
    std::string why;
};

// The release's file for `installation`, with the digest its signed SHA256SUMS gives it.
CheckedOrWhy check_release(const UpdateSource &source, const Installation &installation, std::string_view tag) {
    fs::path small = installation.download_path();
    small += ".small";
    const auto release = fetch_small(source, source.release_url, small, answer_most_bytes);
    if (!release)
        return {std::nullopt, "GitHub could not be reached (no network?)."};
    const std::string suffix(installation.asset_suffix());
    const auto asset = verdite::release_asset(*release, tag, suffix, source.url_prefix);
    const auto sums_asset = verdite::release_asset(*release, tag, verdite::release_sums_name, source.url_prefix);
    const auto signature_asset =
        verdite::release_asset(*release, tag, verdite::release_signature_name, source.url_prefix);
    if (!asset)
        return {std::nullopt, "The release " + std::string(tag) + " has no file for this computer (" + suffix + ")."};
    if (!sums_asset || !signature_asset)
        return {std::nullopt, "The release " + std::string(tag) + " is not signed, so it cannot be installed from here."};
    const auto sums = fetch_small(source, sums_asset->url, small, sums_most_bytes);
    const auto signature = fetch_small(source, signature_asset->url, small, sums_most_bytes);
    if (!sums || !signature)
        return {std::nullopt, "The release's list of checksums could not be downloaded."};
    if (!verdite::release_signed_by(source.key, *sums, *signature))
        return {std::nullopt, "The release's signature is not good: it was not made by Verdite1's release key. "
                              "Nothing was changed."};
    auto digest = verdite::release_sums_digest(*sums, asset->name);
    if (!digest)
        return {std::nullopt, "The release's checksums do not list " + asset->name + "."};
    return {Checked{*asset, std::move(*digest)}, {}};
}

} // namespace

std::string release_page_url(std::string_view tag) {
    return "https://github.com/" + std::string(repository) + "/releases/tag/" + std::string(tag);
}

UpdateRun::UpdateRun(const Installation &installation, std::string tag) : installation_(installation) {
    thread_ = std::thread([this, tag = std::move(tag)] { run(tag); });
}

UpdateRun::~UpdateRun() {
    stopping_ = true;
    if (thread_.joinable())
        thread_.join();
}

// On the update's own thread.
void UpdateRun::run(const std::string &tag) {
    auto finish = [this](fs::path update, std::string why) {
        std::lock_guard lock(mutex_);
        view_.state = update.empty() ? State::failed : State::ready;
        view_.why = std::move(why);
        update_ = std::move(update);
    };
    const UpdateSource source = update_source(tag);
    stage("Checking the release " + tag);
    const CheckedOrWhy release = check_release(source, installation_, tag);
    if (!release.checked) {
        finish({}, release.why);
        return;
    }
    const Checked &checked = *release.checked;
    const fs::path to = installation_.download_path();
    stage("Downloading " + checked.asset.name);
    const std::uint64_t total = checked.asset.size_bytes;
    const std::string why = curl_download({checked.asset.url, to, update_most_bytes, source.protocols},
                                          [this, total](std::uint64_t done) { return bytes(done, total); });
    if (!why.empty()) {
        finish({}, "The download stopped: " + why + ".");
        return;
    }
    stage("Checking the download");
    if (verdite::file_sha256(to).value_or("") != checked.sha256) {
        remove_quietly(to);
        finish({}, "The download is not the release's file (its checksum differs). Nothing was changed.");
        return;
    }
    finish(to, {});
}

UpdateRun::View UpdateRun::view() const {
    std::lock_guard lock(mutex_);
    return view_;
}

std::string UpdateRun::install(std::span<const std::string> args) {
    if (view().state != State::ready)
        return "The update is not ready.";
    if (thread_.joinable())
        thread_.join();
    std::string why = installation_.replace_and_start(update_, args);
    if (!why.empty())
        remove_quietly(update_);
    return why;
}

void UpdateRun::stage(std::string_view what) {
    std::lock_guard lock(mutex_);
    view_.stage = what;
    view_.done_bytes = view_.total_bytes = 0;
}

bool UpdateRun::bytes(std::uint64_t done_bytes, std::uint64_t total_bytes) {
    std::lock_guard lock(mutex_);
    view_.done_bytes = done_bytes;
    view_.total_bytes = total_bytes;
    return !stopping_;
}

} // namespace launcher
