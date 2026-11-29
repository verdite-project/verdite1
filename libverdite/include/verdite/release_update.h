#ifndef VERDITE_RELEASE_UPDATE_H
#define VERDITE_RELEASE_UPDATE_H
// What a launcher needs to trust a release before it puts it in place of itself: the release's
// file for this way of installing, picked from GitHub's answer about the release; the checksum
// its SHA256SUMS gives that file; and SHA256SUMS's Ed25519 signature by the project's release key
// (SHA256SUMS.sig, 128 hex digits). Everything here comes from the network and is checked here.
//
// And the request the game leaves its launcher when the player chooses Update: the release's tag,
// in a small file the launcher reads once the game has quit.
//
// Game-agnostic: the caller names the files, the key and where URLs must point.
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace verdite {

using ReleaseKey = std::array<std::uint8_t, 32>; // an Ed25519 public key

inline constexpr std::string_view release_sums_name = "SHA256SUMS";
inline constexpr std::string_view release_signature_name = "SHA256SUMS.sig";

struct ReleaseAsset {
    std::string name;            // a plain file name, never a path
    std::string url;
    std::uint64_t size_bytes = 0; // as GitHub gives it; 0 when it does not
};

// From GitHub's answer about one release (/releases/tags/<tag>): the one file whose name is
// `name`, or, for a `name` starting with '-', ends in it ("-x86_64.AppImage"). Nothing when the
// answer is not about `tag`, no file or more than one matches, or its URL does not start with
// `url_prefix` ("https://github.com/").
[[nodiscard]] std::optional<ReleaseAsset> release_asset(std::string_view release_json, std::string_view tag,
                                                        std::string_view name, std::string_view url_prefix);

// The SHA-256 (lower-case hex) that SHA256SUMS's text gives `file_name`, from sha256sum's lines
// ("<64 hex>  <name>", or "<64 hex> *<name>").
[[nodiscard]] std::optional<std::string> release_sums_digest(std::string_view sums, std::string_view file_name);

// Whether `signature_hex` (128 hex digits, white space around them allowed) is `text`'s Ed25519
// signature by `key`.
[[nodiscard]] bool release_signed_by(const ReleaseKey &key, std::string_view text, std::string_view signature_hex);

// 64 hex digits as a key (a test's key, given in the environment).
[[nodiscard]] std::optional<ReleaseKey> release_key_from_hex(std::string_view hex);

// Whether `tag` reads as a release's tag (v1.2.3, 1.2.3-rc1): what may go into a URL.
[[nodiscard]] bool release_tag_is_plain(std::string_view tag);

// The request for the update to `tag`, as update_request_take reads it. False when `tag` is not
// plain or the file cannot be written.
[[nodiscard]] bool update_request_write(const std::filesystem::path &file, std::string_view tag);
// The tag of the update asked for, the file removed; nothing when there is none or it is not one.
[[nodiscard]] std::optional<std::string> update_request_take(const std::filesystem::path &file);

} // namespace verdite

#endif // VERDITE_RELEASE_UPDATE_H
