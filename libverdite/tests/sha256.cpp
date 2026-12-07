#include <verdite/sha256.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace verdite;

TEST_CASE("SHA-256 is sha256sum's") {
    CHECK(sha256_hex({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const std::string_view hello = "hello";
    CHECK(sha256_hex({reinterpret_cast<const std::uint8_t *>(hello.data()), hello.size()}) ==
          "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
    // in parts across a block's end
    const std::string long_text(200, 'a');
    Sha256 parts;
    parts.add({reinterpret_cast<const std::uint8_t *>(long_text.data()), 63});
    parts.add({reinterpret_cast<const std::uint8_t *>(long_text.data()) + 63, long_text.size() - 63});
    CHECK(parts.hex() == sha256_hex({reinterpret_cast<const std::uint8_t *>(long_text.data()), long_text.size()}));

    const auto file = std::filesystem::temp_directory_path() / "verdite_sha256_test";
    std::ofstream(file, std::ios::binary) << "hello";
    CHECK(file_sha256(file).value_or("") == "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");
    std::filesystem::remove(file);
    CHECK_FALSE(file_sha256(file).has_value());
}
