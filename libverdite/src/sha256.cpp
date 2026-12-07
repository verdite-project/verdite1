#include <verdite/sha256.h>

#include <algorithm>
#include <bit>
#include <cstdio>
#include <fstream>
#include <vector>

namespace verdite {
namespace {
constexpr std::size_t round_count = 64;
constexpr std::size_t input_words = 16;
constexpr std::size_t length_offset = 56;
constexpr std::uint8_t padding_marker = 0x80;
constexpr std::size_t file_chunk_bytes = std::size_t{1} << 16;

constexpr std::array<std::uint32_t, round_count> round_constants = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

using State = std::array<std::uint32_t, 8>;

void compress(State &state, std::span<const std::uint8_t, 64> block) {
    std::array<std::uint32_t, round_count> words{};
    for (std::size_t i = 0; i < input_words; ++i)
        words[i] = (std::uint32_t{block[i * 4]} << 24) | (std::uint32_t{block[i * 4 + 1]} << 16) |
                   (std::uint32_t{block[i * 4 + 2]} << 8) | std::uint32_t{block[i * 4 + 3]};
    for (std::size_t i = input_words; i < round_count; ++i) {
        const std::uint32_t a = words[i - 15], b = words[i - 2];
        words[i] = words[i - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3)) + words[i - 7] +
                   (std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10));
    }
    State v = state;
    for (std::size_t i = 0; i < round_count; ++i) {
        const std::uint32_t t1 = v[7] + (std::rotr(v[4], 6) ^ std::rotr(v[4], 11) ^ std::rotr(v[4], 25)) +
                                 ((v[4] & v[5]) ^ (~v[4] & v[6])) + round_constants[i] + words[i];
        const std::uint32_t t2 = (std::rotr(v[0], 2) ^ std::rotr(v[0], 13) ^ std::rotr(v[0], 22)) +
                                 ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v = {t1 + t2, v[0], v[1], v[2], v[3] + t1, v[4], v[5], v[6]};
    }
    for (std::size_t i = 0; i < state.size(); ++i)
        state[i] += v[i];
}
} // namespace

void Sha256::add(std::span<const std::uint8_t> bytes) {
    length_bytes_ += bytes.size();
    while (!bytes.empty()) {
        const std::size_t count = std::min(pending_.size() - pending_bytes_, bytes.size());
        std::copy_n(bytes.begin(), count, pending_.begin() + static_cast<std::ptrdiff_t>(pending_bytes_));
        pending_bytes_ += count;
        bytes = bytes.subspan(count);
        if (pending_bytes_ == pending_.size()) {
            compress(state_, pending_);
            pending_bytes_ = 0;
        }
    }
}

std::string Sha256::hex() const {
    Sha256 last = *this;
    const std::uint64_t bits = length_bytes_ * 8;
    const std::uint8_t marker = padding_marker;
    const std::uint8_t zero = 0;
    last.add({&marker, 1});
    while (last.pending_bytes_ != length_offset)
        last.add({&zero, 1});
    std::array<std::uint8_t, 8> length{};
    for (std::size_t i = 0; i < length.size(); ++i)
        length[i] = static_cast<std::uint8_t>(bits >> ((length.size() - 1 - i) * 8));
    last.add(length);
    std::array<char, 65> text{};
    for (std::size_t i = 0; i < last.state_.size(); ++i)
        std::snprintf(text.data() + i * 8, 9, "%08x", last.state_[i]);
    return {text.data(), 64};
}

std::string sha256_hex(std::span<const std::uint8_t> bytes) {
    Sha256 hash;
    hash.add(bytes);
    return hash.hex();
}

std::optional<std::string> file_sha256(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    Sha256 hash;
    std::vector<char> chunk(file_chunk_bytes);
    while (in) {
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        const auto got = static_cast<std::size_t>(in.gcount());
        hash.add({reinterpret_cast<const std::uint8_t *>(chunk.data()), got});
    }
    if (in.bad())
        return std::nullopt;
    return hash.hex();
}

} // namespace verdite
