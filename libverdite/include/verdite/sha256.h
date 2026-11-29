#ifndef VERDITE_SHA256_H
#define VERDITE_SHA256_H
// SHA-256 (FIPS 180-4), as sha256sum prints it: 64 lower-case hex digits. For checking that a
// file is the one expected (a disc's files, a downloaded patch or release), not for secrets.
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

namespace verdite {

// A digest built from bytes given in parts.
class Sha256 {
public:
    void add(std::span<const std::uint8_t> bytes);
    // The digest of everything added so far; more may still be added after.
    [[nodiscard]] std::string hex() const;

private:
    std::array<std::uint32_t, 8> state_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                           0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<std::uint8_t, 64> pending_{};
    std::uint64_t length_bytes_ = 0;
    std::size_t pending_bytes_ = 0;
};

[[nodiscard]] std::string sha256_hex(std::span<const std::uint8_t> bytes);
// The digest of a file's contents; nothing when it cannot be read.
[[nodiscard]] std::optional<std::string> file_sha256(const std::filesystem::path &file);

} // namespace verdite

#endif // VERDITE_SHA256_H
