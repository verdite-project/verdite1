#ifndef VERDITE_SAVE_STATE_H
#define VERDITE_SAVE_STATE_H
// A save state's file: the whole running game as tagged chunks, so a load carries on from the
// same update. Game-agnostic: the game names its chunks and writes each as it should come back,
// pointers as indices. The header says which game, format and layout wrote it, and names the
// save it was taken beside; the body is checked against its hash, so a file cut short or damaged
// is refused whole. See docs/verdite-port.md, "Save states".
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace verdite {

using StateTag = std::array<char, 4>;

struct SaveStateHeader {
    std::array<char, 8> game{};       // "KF1STATE"
    std::uint32_t format = 0;         // the game's own version of what its chunks hold
    std::uint64_t layout = 0;         // the game's fingerprint of its structs' sizes
    std::uint64_t companion = 0;      // the hash of the save written beside it (trace_hash), or 0
    std::uint64_t update = 0;         // the game's update count when it was taken, for messages
};

class SaveStateWriter {
  public:
    explicit SaveStateWriter(const SaveStateHeader &header);
    // Starts a chunk; what follows until the next chunk is its body.
    void chunk(StateTag tag);
    void bytes(std::span<const std::byte> bytes);
    template <typename T>
    void value(const T &value) {
        static_assert(std::is_trivially_copyable_v<T>);
        bytes(std::as_bytes(std::span(&value, 1)));
    }
    // The whole file: header, chunks and the body's hash.
    std::vector<std::byte> finish();

  private:
    void close_chunk();
    std::vector<std::byte> out_;
    std::size_t chunk_size_at_ = 0;   // where the open chunk's size goes; 0 for none
};

class SaveStateReader {
  public:
    // Nothing when the file is not a state of `game`, is cut short, or its body does not match
    // its hash. The format, layout and companion are the caller's to check.
    static std::optional<SaveStateReader> open(std::span<const std::byte> file, std::array<char, 8> game);
    const SaveStateHeader &header() const { return header_; }

    // Moves to the chunk with this tag; false when the file has none. Reading starts at its body.
    [[nodiscard]] bool chunk(StateTag tag);
    // False, and `out` untouched, when the chunk has fewer bytes left; every read after fails too.
    [[nodiscard]] bool bytes(std::span<std::byte> out);
    template <typename T>
    [[nodiscard]] bool value(T &out) {
        static_assert(std::is_trivially_copyable_v<T>);
        return bytes(std::as_writable_bytes(std::span(&out, 1)));
    }
    // What is left of the current chunk, all of it read; empty after a failure.
    std::span<const std::byte> rest();
    // Whether the current chunk was read to its end, and nothing failed.
    bool chunk_done() const;

  private:
    struct Chunk {
        StateTag tag;
        std::span<const std::byte> body;
    };
    SaveStateReader(const SaveStateHeader &header, std::vector<Chunk> chunks);
    SaveStateHeader header_;
    std::vector<Chunk> chunks_;
    std::span<const std::byte> left_;
    bool failed_ = true;   // nothing to read until a chunk is chosen
};

// 64-bit FNV-1a over a list of sizes (and anything else the game wants to fold in), for
// SaveStateHeader::layout.
std::uint64_t save_state_layout(std::span<const std::uint64_t> sizes);

} // namespace verdite

#endif // VERDITE_SAVE_STATE_H
