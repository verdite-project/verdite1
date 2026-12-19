#ifndef VERDITE_MOD_LINK_H
#define VERDITE_MOD_LINK_H
// A mod installed from its page on the mods site (verdite.org, its docs/MODS.md). The page's Install
// button is a link, <scheme>://install/<id>. The system gives it to the launcher, which leaves the id
// for the game in a small file; the game fetches the site's entry for that mod and its signature,
// trusts the entry only when the mod list key signed it, and downloads the package it names.
//
// Links and everything fetched come from outside and are checked here. Game-agnostic: the caller
// names the scheme, the site, the game and the key. Any thread.
#include <verdite/release_update.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace verdite {

// The mod's id in "<scheme>://install/<id>", a '/' after it allowed. An id is the site's: 2 to 40
// lower-case letters, digits and dashes, no dash first. Nothing for anything else.
[[nodiscard]] std::optional<std::string> mod_link_id(std::string_view link, std::string_view scheme);

// Where a game's entries come from, and who must have signed them.
struct ModListSource {
    std::string site;       // the game's mods on the site, ending in '/': <site><id>/ is a mod's page
    std::string game;       // the site's name for the game, as its entries give it
    std::string url_prefix; // what a package's URL must start with ("https://")
    ReleaseKey key{};
};

// A mod as the site lists it.
struct ModListEntry {
    std::string name;             // for the player
    std::string url;              // the package, a .zip
    std::string sha256;           // the package's, lower-case hex
    std::string folder;           // the one folder in the package
    std::uint64_t size_bytes = 0; // the package's; at most mod_archive_bytes_most
};

struct ModListEntryOrWhy {
    std::optional<ModListEntry> entry;
    std::string why; // without `entry`: why not, for the player
};

// The mod `id`'s entry: entry.json and entry.json.sig got through `fetch` from under the mod's page,
// trusted once the .sig is the key's signature over entry.json's exact bytes, and taken only when it
// is about this game and this id.
[[nodiscard]] ModListEntryOrWhy mod_list_entry(const ModListSource &source, std::string_view id,
                                               const ReleaseFetch &fetch);

// The request the launcher leaves the game: install the mod `id`. Written whole or not at all, in
// place of one already waiting. False when `id` is not one or the file cannot be written.
[[nodiscard]] bool mod_request_write(const std::filesystem::path &file, std::string_view id);
// The id asked for, the file removed; nothing when there is none, it is not an id, or it is older
// than ten minutes (the game it was for never started).
[[nodiscard]] std::optional<std::string> mod_request_take(const std::filesystem::path &file);

} // namespace verdite

#endif // VERDITE_MOD_LINK_H
