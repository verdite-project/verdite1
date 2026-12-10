#include <verdite/save_state.h>
#include <verdite/state_trace.h>

#include <algorithm>
#include <cstring>

namespace verdite {
namespace {

// The file: game, format, layout, companion, update, body size, body hash; then the body, chunks
// of tag, size and bytes. Fields are in the machine's byte order: a state is this build's.
constexpr std::size_t header_bytes = 8 + 4 + 8 * 5;
constexpr std::size_t chunk_head_bytes = 4 + 8;

template <typename T>
void put(std::vector<std::byte> &out, const T &value) {
    const auto bytes = std::as_bytes(std::span(&value, 1));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

template <typename T>
void put_at(std::vector<std::byte> &out, std::size_t at, const T &value) {
    std::memcpy(out.data() + at, &value, sizeof value);
}

// Reads a T at `at` and moves past it; the caller has checked there is room.
template <typename T>
T take(std::span<const std::byte> in, std::size_t &at) {
    T value{};
    std::memcpy(&value, in.data() + at, sizeof value);
    at += sizeof value;
    return value;
}

} // namespace

SaveStateWriter::SaveStateWriter(const SaveStateHeader &header) {
    out_.reserve(1 << 17);
    put(out_, header.game);
    put(out_, header.format);
    put(out_, header.layout);
    put(out_, header.companion);
    put(out_, header.update);
    put(out_, std::uint64_t{0});   // the body's size, at finish
    put(out_, std::uint64_t{0});   // its hash
}

void SaveStateWriter::close_chunk() {
    if (chunk_size_at_ == 0)
        return;
    const std::uint64_t size = out_.size() - chunk_size_at_ - sizeof(std::uint64_t);
    put_at(out_, chunk_size_at_, size);
    chunk_size_at_ = 0;
}

void SaveStateWriter::chunk(StateTag tag) {
    close_chunk();
    put(out_, tag);
    chunk_size_at_ = out_.size();
    put(out_, std::uint64_t{0});
}

void SaveStateWriter::bytes(std::span<const std::byte> bytes) {
    out_.insert(out_.end(), bytes.begin(), bytes.end());
}

std::vector<std::byte> SaveStateWriter::finish() {
    close_chunk();
    const auto body = std::span(out_).subspan(header_bytes);
    put_at(out_, header_bytes - 16, std::uint64_t{body.size()});
    put_at(out_, header_bytes - 8, trace_hash(body));
    return std::move(out_);
}

std::optional<SaveStateReader> SaveStateReader::open(std::span<const std::byte> file, std::array<char, 8> game) {
    if (file.size() < header_bytes)
        return std::nullopt;
    std::size_t at = 0;
    SaveStateHeader header;
    header.game = take<std::array<char, 8>>(file, at);
    header.format = take<std::uint32_t>(file, at);
    header.layout = take<std::uint64_t>(file, at);
    header.companion = take<std::uint64_t>(file, at);
    header.update = take<std::uint64_t>(file, at);
    const auto body_size = take<std::uint64_t>(file, at);
    const auto body_hash = take<std::uint64_t>(file, at);
    const auto body = file.subspan(header_bytes);
    if (header.game != game || body_size != body.size() || trace_hash(body) != body_hash)
        return std::nullopt;

    std::vector<Chunk> chunks;
    for (std::size_t offset = 0; offset < body.size();) {
        if (body.size() - offset < chunk_head_bytes)
            return std::nullopt;
        const auto tag = take<StateTag>(body, offset);
        const auto size = take<std::uint64_t>(body, offset);
        if (size > body.size() - offset)
            return std::nullopt;
        chunks.push_back({tag, body.subspan(offset, size)});
        offset += size;
    }
    return SaveStateReader(header, std::move(chunks));
}

SaveStateReader::SaveStateReader(const SaveStateHeader &header, std::vector<Chunk> chunks)
    : header_(header), chunks_(std::move(chunks)) {}

bool SaveStateReader::chunk(StateTag tag) {
    const auto found = std::ranges::find(chunks_, tag, &Chunk::tag);
    failed_ = found == chunks_.end();
    left_ = failed_ ? std::span<const std::byte>{} : found->body;
    return !failed_;
}

bool SaveStateReader::bytes(std::span<std::byte> out) {
    if (failed_ || out.size() > left_.size()) {
        failed_ = true;
        return false;
    }
    std::ranges::copy(left_.first(out.size()), out.begin());
    left_ = left_.subspan(out.size());
    return true;
}

std::span<const std::byte> SaveStateReader::rest() {
    if (failed_)
        return {};
    const auto left = left_;
    left_ = {};
    return left;
}

bool SaveStateReader::chunk_done() const {
    return !failed_ && left_.empty();
}

std::uint64_t save_state_layout(std::span<const std::uint64_t> sizes) {
    return trace_hash(std::as_bytes(sizes));
}

} // namespace verdite
