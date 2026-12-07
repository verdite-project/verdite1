#include <verdite/release_update.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace verdite;

namespace {
const std::string release = R"({"tag_name":"v0.4.0","assets":[
  {"name":"Verdite1-0.4.0-x86_64.AppImage","size":13842936,
   "browser_download_url":"https://github.com/o/r/releases/download/v0.4.0/Verdite1-0.4.0-x86_64.AppImage"},
  {"name":"Verdite1-0.4.0-win-x64.zip","browser_download_url":"https://github.com/o/r/releases/download/v0.4.0/Verdite1-0.4.0-win-x64.zip"},
  {"name":"SHA256SUMS","browser_download_url":"https://github.com/o/r/releases/download/v0.4.0/SHA256SUMS"}]})";
constexpr std::string_view github = "https://github.com/";

// Made with openssl (genpkey -algorithm ed25519; pkeyutl -sign -rawin) over `signed_sums`.
const std::string signed_sums =
    "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824  Verdite1-0.4.0-x86_64.AppImage\n";
constexpr std::string_view public_key = "2253e93071c39faf3201d23781f5b6439a4a321078bb6998c1c7fa5d88d2e082";
constexpr std::string_view signature = "3662c772509a7758a8e2a4c0b260fb6cf9f42c920d5f35a27a9e337c80d14cf4"
                                       "5f7ce5fccf9f1284d5e0f5d35ef4ce0f9ce5537cdae8baa7831a4703ed014d08";

std::filesystem::path scratch(const char *name) {
    auto path = std::filesystem::temp_directory_path() / name;
    std::filesystem::remove(path);
    return path;
}
} // namespace

TEST_CASE("a release's file is picked by its name's end, from that release only") {
    const auto appimage = release_asset(release, "v0.4.0", "-x86_64.AppImage", github);
    REQUIRE(appimage.has_value());
    CHECK(appimage.value_or(ReleaseAsset{}).name == "Verdite1-0.4.0-x86_64.AppImage");
    CHECK(appimage.value_or(ReleaseAsset{}).size_bytes == 13842936);
    CHECK(release_asset(release, "v0.4.0", "SHA256SUMS", github).has_value());
    CHECK_FALSE(release_asset(release, "v0.4.0", "SHA256SUMS.sig", github).has_value());
    CHECK_FALSE(release_asset(release, "v0.3.0", "-x86_64.AppImage", github).has_value());
    CHECK_FALSE(release_asset(release, "v0.4.0", "-x86_64.AppImage", "https://example.com/").has_value());
    CHECK_FALSE(release_asset("not json", "v0.4.0", "-x86_64.AppImage", github).has_value());
}

TEST_CASE("a release's file named as a path, or matched twice, is not taken") {
    const std::string pathed = R"({"tag_name":"v1.0.0","assets":[
      {"name":"../Verdite1-x86_64.AppImage","browser_download_url":"https://github.com/a"}]})";
    CHECK_FALSE(release_asset(pathed, "v1.0.0", "-x86_64.AppImage", github).has_value());
    const std::string twice = R"({"tag_name":"v1.0.0","assets":[
      {"name":"a-x86_64.AppImage","browser_download_url":"https://github.com/a"},
      {"name":"b-x86_64.AppImage","browser_download_url":"https://github.com/b"}]})";
    CHECK_FALSE(release_asset(twice, "v1.0.0", "-x86_64.AppImage", github).has_value());
}

TEST_CASE("SHA256SUMS gives each file's digest") {
    const std::string sums = "2CF24DBA5FB0A30E26E83B2AC5B9E29E1B161E5C1FA7425E73043362938B9824 *a.zip\r\n" + signed_sums;
    CHECK(release_sums_digest(sums, "Verdite1-0.4.0-x86_64.AppImage").value_or("") ==
          "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
    CHECK(release_sums_digest(sums, "a.zip").value_or("") ==
          "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
    CHECK_FALSE(release_sums_digest(sums, "x86_64.AppImage").has_value());
    CHECK_FALSE(release_sums_digest("zz" + signed_sums.substr(2), "Verdite1-0.4.0-x86_64.AppImage").has_value());
}

TEST_CASE("SHA256SUMS is trusted only with the release key's signature") {
    const auto key = release_key_from_hex(public_key);
    REQUIRE(key.has_value());
    const ReleaseKey good = key.value_or(ReleaseKey{});
    CHECK(release_signed_by(good, signed_sums, std::string(signature) + "\n"));
    CHECK_FALSE(release_signed_by(good, signed_sums + " ", signature));
    std::string other = std::string(signature);
    other[0] = other[0] == '3' ? '4' : '3';
    CHECK_FALSE(release_signed_by(good, signed_sums, other));
    CHECK_FALSE(release_signed_by(good, signed_sums, signature.substr(2)));
    CHECK_FALSE(release_signed_by(ReleaseKey{}, signed_sums, signature));
    CHECK_FALSE(release_key_from_hex("12").has_value());
}

TEST_CASE("a release's file is trusted with the digest its signed SHA256SUMS gives") {
    const std::string answer = R"({"tag_name":"v0.4.0","assets":[
      {"name":"Verdite1-0.4.0-x86_64.AppImage","browser_download_url":"https://github.com/r/a"},
      {"name":"SHA256SUMS","browser_download_url":"https://github.com/r/sums"},
      {"name":"SHA256SUMS.sig","browser_download_url":"https://github.com/r/sig"}]})";
    std::map<std::string, std::string> files = {
        {"https://api/release", answer}, {"https://github.com/r/sums", signed_sums}, {"https://github.com/r/sig", std::string(signature)}};
    const ReleaseFetch fetch = [&files](const std::string &url, std::uint64_t) -> std::optional<std::string> {
        const auto found = files.find(url);
        return found == files.end() ? std::nullopt : std::optional<std::string>(found->second);
    };
    const ReleaseSource source{"https://api/release", std::string(github), release_key_from_hex(public_key).value_or(ReleaseKey{})};

    const TrustedAssetOrWhy good = release_trusted_asset(source, "v0.4.0", "-x86_64.AppImage", fetch);
    REQUIRE(good.trusted.has_value());
    CHECK(good.trusted.value_or(TrustedAsset{}).sha256 == "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
    CHECK(good.why.empty());
    CHECK_FALSE(release_trusted_asset(source, "v0.4.0", "-android-arm64.apk", fetch).trusted.has_value());
    CHECK_FALSE(release_trusted_asset({source.release_url, source.url_prefix, ReleaseKey{}}, "v0.4.0", "-x86_64.AppImage", fetch)
                    .trusted.has_value());
    files["https://github.com/r/sums"] += "\n";
    const TrustedAssetOrWhy changed = release_trusted_asset(source, "v0.4.0", "-x86_64.AppImage", fetch);
    CHECK_FALSE(changed.trusted.has_value());
    CHECK_FALSE(changed.why.empty());
    files.erase("https://api/release");
    CHECK_FALSE(release_trusted_asset(source, "v0.4.0", "-x86_64.AppImage", fetch).trusted.has_value());
}

TEST_CASE("the update's request carries a plain tag once") {
    const auto file = scratch("verdite_update_request_test.json");
    REQUIRE(update_request_write(file, "v0.4.0"));
    CHECK(update_request_take(file).value_or("") == "v0.4.0");
    CHECK_FALSE(std::filesystem::exists(file));
    CHECK_FALSE(update_request_take(file).has_value());
    CHECK_FALSE(update_request_write(file, "v0.4.0/../../x"));
    std::ofstream(file, std::ios::binary) << R"({"tag":"../latest"})";
    CHECK_FALSE(update_request_take(file).has_value());
    CHECK_FALSE(std::filesystem::exists(file));
    CHECK(release_tag_is_plain("0.4.0-rc1"));
    CHECK_FALSE(release_tag_is_plain("v"));
    CHECK_FALSE(release_tag_is_plain("latest"));
}
