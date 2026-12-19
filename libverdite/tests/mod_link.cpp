#include <verdite/mod_link.h>

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace verdite;

namespace {
struct Signed {
    std::string text;
    std::string signature;
};

// Each signed with openssl (pkeyutl -sign -rawin) by the key whose public half is `public_key`.
constexpr std::string_view public_key = "8a9d4dca26b410165f2a9bcf39782a30c2d6887d8bc0769b97b3cad5204d7687";
const Signed good = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "f5a773bb60abdd23a3db71a41bf6fb1255aadb8fec29ac6b19e154d2869cc657b6efbacf67da9a80e8ae5c9412f15d22e5489dbc52142e0a0795c7066e8d9e0d"};
const Signed other_game = {
    R"({"id":"crypt","game":"holyland","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "1d9ba5378f1f8540d47de59c28600d0285464815f08a2a492583972a728d33a2eb761c19c174fafe48964132037669c120090b46b33f1d908123e98040cbbe0b"};
const Signed other_mod = {
    R"({"id":"tomb","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "7083082c8803b0091009dbb097dbc9f4893efcc3422dfa3cc12bfbf2c1b1c1211b2ec7d3b3ed7cf3bd4365d62f9bc7b3af1d1bd19c435a42bd928b23c62c650e"};
const Signed other_site = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"file:///etc/x.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "c41e0dda03bc1bd21760ac6ee98e3df4e27aa48c9625075d9ec81e7dc4edf8f33a4be5d1638a1c1500e58546262d6277095f3b046030e67ab565e9206a7f1907"};
const Signed globbed_url = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/{a,b}.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "a61dfe302b06510f09f4b9820a8b1f3e613c26eefd88e6a10266ee2b482af3a61da0b347b1e042b96f7d169b9a5e4a93b02b74cd45c20d19c4f0ca2e92e22f0f"};
const Signed quoted_url = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/a'b.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "61110c26487e0ea1e2c96761943d406628a80630406ebf159191cf6cdad7a502dd2e2619e48f9f570f86a2b01931263a85d9d2aa2f7e0313de9b6fc5390d8d05"};
const Signed no_digest = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":1234,"sha256":"","folder":"crypt"}})",
    "30bdedbe9971036ebdb8c05bf1a8450368a7ecb499dfe922a0c1df9d03d9eb1c4a5a8310f1897f7772770c3b1ec776072c1ea045db0e608554063aa24865d506"};
const Signed no_folder = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":1234,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":""}})",
    "698a329568db1ee4fdc6a1a74fd91ad94d3a67176f6c8bb5a999ea8a68dcbc2f68dd19bdfa1e8f911d14a52a89a4a1cb51408008ddaa2d3a7881031acebd7506"};
const Signed too_large = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":67108865,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "b539da41953151a63a3f01a235d854426fc022d7a88ac542620ffc180dfc3bc83c8cd29e2b1d97d360f52a005fa1606fbb388d7b27c80e3329051fbdfd410e06"};
const Signed no_size = {
    R"({"id":"crypt","game":"verdite1","name":"The Crypt","download":{"url":"https://github.com/o/r/crypt-1.0.zip","size_bytes":0,"sha256":"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824","folder":"crypt"}})",
    "73e05c287778deaa6beb586e7695234ccba347804e41dddb871f685a0f59062afa2b355b2b1165a3a63d0f407bb83805cbb61a7881dbcc70a206603f6d192e08"};
const Signed not_json = {
    R"([])",
    "c25e7fc5b9c92e264cc77b5a2b70d90ac44218f3eee0a133b304ca1b09d4763cf791af1711d5255a7f901af5c282656d5983c1a50720c2b9b7e4803cbe6afb02"};

ModListSource source() {
    return {"https://site/mods/verdite1/", "verdite1", "https://", release_key_from_hex(public_key).value_or(ReleaseKey{})};
}

// The site answering with `entry` for the mod "crypt".
ReleaseFetch serving(const Signed &entry) {
    const std::map<std::string, std::string> files = {
        {"https://site/mods/verdite1/crypt/entry.json", entry.text},
        {"https://site/mods/verdite1/crypt/entry.json.sig", entry.signature + "\n"}};
    return [files](const std::string &url, std::uint64_t) -> std::optional<std::string> {
        const auto found = files.find(url);
        return found == files.end() ? std::nullopt : std::optional<std::string>(found->second);
    };
}

bool refuses(const Signed &entry) {
    const ModListEntryOrWhy answer = mod_list_entry(source(), "crypt", serving(entry));
    return !answer.entry && !answer.why.empty();
}

std::filesystem::path scratch(const char *name) {
    auto path = std::filesystem::temp_directory_path() / name;
    std::filesystem::remove(path);
    return path;
}
} // namespace

TEST_CASE("an install link names one mod, by the site's rule for ids") {
    CHECK(mod_link_id("verdite1://install/crypt", "verdite1").value_or("") == "crypt");
    CHECK(mod_link_id("verdite1://install/the-crypt-2/", "verdite1").value_or("") == "the-crypt-2");
    for (const char *bad : {"holyland://install/crypt", "verdite1://open/crypt", "verdite1://install/", "verdite1://install/a",
                            "verdite1://install/../x", "verdite1://install/a/b", "verdite1://install/Crypt",
                            "verdite1://install/-crypt", "verdite1://install/crypt?x=1", "verdite1://install/crypt\n", ""})
        CHECK_FALSE_MESSAGE(mod_link_id(bad, "verdite1").has_value(), bad);
    CHECK_FALSE(mod_link_id("verdite1://install/" + std::string(41, 'a'), "verdite1").has_value());
}

TEST_CASE("a signed entry gives the package to download and how to check it") {
    const ModListEntryOrWhy answer = mod_list_entry(source(), "crypt", serving(good));
    REQUIRE_MESSAGE(answer.entry.has_value(), answer.why);
    const ModListEntry entry = answer.entry.value_or(ModListEntry{});
    CHECK(entry.name == "The Crypt");
    CHECK(entry.url == "https://github.com/o/r/crypt-1.0.zip");
    CHECK(entry.size_bytes == 1234);
    CHECK(entry.folder == "crypt");
    CHECK(entry.sha256 == "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
}

TEST_CASE("an entry changed, unsigned or signed by another key is refused") {
    CHECK(refuses({good.text + " ", good.signature}));
    CHECK(refuses({good.text, other_mod.signature}));
    CHECK(refuses({good.text, ""}));
    ModListSource other_key = source();
    other_key.key = ReleaseKey{};
    CHECK_FALSE(mod_list_entry(other_key, "crypt", serving(good)).entry.has_value());
    const ReleaseFetch nothing = [](const std::string &, std::uint64_t) { return std::optional<std::string>(); };
    CHECK_FALSE(mod_list_entry(source(), "crypt", nothing).entry.has_value());
    CHECK_FALSE(mod_list_entry(source(), "../crypt", serving(good)).entry.has_value());
}

TEST_CASE("a signed entry the game cannot use is refused") {
    for (const Signed *entry : {&other_game, &other_mod, &other_site, &globbed_url, &quoted_url, &no_digest, &no_folder,
                                &too_large, &no_size, &not_json})
        CHECK_MESSAGE(refuses(*entry), entry->text);
}

TEST_CASE("the request to install a mod is taken once") {
    const auto file = scratch("verdite_mod_request_test.txt");
    CHECK_FALSE(mod_request_take(file).has_value());
    REQUIRE(mod_request_write(file, "tomb"));
    REQUIRE(mod_request_write(file, "crypt"));
    CHECK(mod_request_take(file).value_or("") == "crypt");
    CHECK_FALSE(mod_request_take(file).has_value());
    CHECK_FALSE(mod_request_write(file, "../crypt"));
    CHECK_FALSE(std::filesystem::exists(file));
}

TEST_CASE("a request that is old or no id is dropped") {
    const auto file = scratch("verdite_mod_request_old_test.txt");
    REQUIRE(mod_request_write(file, "crypt"));
    std::filesystem::last_write_time(file, std::filesystem::file_time_type::clock::now() - std::chrono::minutes(11));
    CHECK_FALSE(mod_request_take(file).has_value());
    CHECK_FALSE(std::filesystem::exists(file));
    std::ofstream(file) << std::string(4096, 'a');
    CHECK_FALSE(mod_request_take(file).has_value());
    CHECK_FALSE(std::filesystem::exists(file));
}
