// A zip archive made in memory (verdite/zip_archive.h). The format: PKWARE's APPNOTE.TXT, sections
// 4.3.7 (a local header), 4.3.12 (the central directory) and 4.3.16 (its end).
#include <verdite/zip_archive.h>

#include <cstddef>
#include <memory>

#include <miniz.h>

namespace verdite {
namespace {

constexpr std::uint32_t local_header = 0x04034b50;
constexpr std::uint32_t central_header = 0x02014b50;
constexpr std::uint32_t directory_end = 0x06054b50;
constexpr std::uint16_t zip_version = 20;          // 2.0: deflate, folders
constexpr std::uint16_t utf8_names = 0x0800;       // general purpose bit 11: the names are UTF-8
constexpr std::uint16_t method_stored = 0, method_deflated = 8;
constexpr std::uint64_t most_32 = 0xFFFFFFFFU;
constexpr std::uint64_t most_16 = 0xFFFFU;
constexpr std::uint32_t dos_1980 = 0x00210000;     // 1980-01-01, the format's first day
constexpr int deflate_level = 6;
constexpr std::size_t local_header_bytes = 30, central_header_bytes = 46, directory_end_bytes = 22;

struct Written {
    std::uint16_t method = method_stored;
    std::uint32_t crc = 0, packed_size = 0, size = 0, offset = 0;
};

void put16(std::vector<std::uint8_t> &out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void put32(std::vector<std::uint8_t> &out, std::uint32_t value) {
    put16(out, value & 0xFFFFU);
    put16(out, value >> 16U);
}

// MS-DOS's date and time (the format's own): from 1980, to two seconds.
std::uint32_t dos_date_time(std::time_t made) {
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &made) != 0)
        return dos_1980;
#else
    if (localtime_r(&made, &local) == nullptr)
        return dos_1980;
#endif
    if (local.tm_year < 80)
        return dos_1980;
    const auto date = static_cast<std::uint32_t>(((local.tm_year - 80) << 9) | ((local.tm_mon + 1) << 5) | local.tm_mday);
    const auto time = static_cast<std::uint32_t>((local.tm_hour << 11) | (local.tm_min << 5) | (local.tm_sec / 2));
    return (date << 16U) | time;
}

struct MinizFree {
    void operator()(void *block) const { mz_free(block); }
};

std::uint32_t crc_of(std::span<const std::uint8_t> bytes) {
    return static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, bytes.data(), bytes.size()));
}

// The bytes deflated (raw, as zip wants them), or empty when that gives nothing smaller.
std::vector<std::uint8_t> deflated(std::span<const std::uint8_t> bytes) {
    if (bytes.empty())
        return {};
    std::size_t size = 0;
    const int flags = static_cast<int>(tdefl_create_comp_flags_from_zip_params(deflate_level, -MZ_DEFAULT_WINDOW_BITS,
                                                                               MZ_DEFAULT_STRATEGY));
    const std::unique_ptr<void, MinizFree> packed(tdefl_compress_mem_to_heap(bytes.data(), bytes.size(), &size, flags));
    if (!packed || size >= bytes.size())
        return {};
    const auto *first = static_cast<const std::uint8_t *>(packed.get());
    return {first, first + size};
}

void put_name(std::vector<std::uint8_t> &out, const ZipEntry &entry) {
    out.insert(out.end(), entry.name.begin(), entry.name.end());
}

void put_local_header(std::vector<std::uint8_t> &out, const ZipEntry &entry, const Written &written,
                      std::uint32_t when) {
    put32(out, local_header);
    put16(out, zip_version);
    put16(out, utf8_names);
    put16(out, written.method);
    put32(out, when);
    put32(out, written.crc);
    put32(out, written.packed_size);
    put32(out, written.size);
    put16(out, static_cast<std::uint32_t>(entry.name.size()));
    put16(out, 0);   // no extra field
    put_name(out, entry);
}

void put_central_header(std::vector<std::uint8_t> &out, const ZipEntry &entry, const Written &written,
                        std::uint32_t when) {
    put32(out, central_header);
    put16(out, zip_version);   // made by: MS-DOS's attributes, version 2.0
    put16(out, zip_version);
    put16(out, utf8_names);
    put16(out, written.method);
    put32(out, when);
    put32(out, written.crc);
    put32(out, written.packed_size);
    put32(out, written.size);
    put16(out, static_cast<std::uint32_t>(entry.name.size()));
    put16(out, 0);   // extra field
    put16(out, 0);   // comment
    put16(out, 0);   // disk
    put16(out, 0);   // internal attributes
    put32(out, 0);   // external attributes
    put32(out, written.offset);
    put_name(out, entry);
}

std::uint32_t get16(std::span<const std::uint8_t> in, std::size_t at) {
    return static_cast<std::uint32_t>(in[at]) | (static_cast<std::uint32_t>(in[at + 1]) << 8U);
}

std::uint32_t get32(std::span<const std::uint8_t> in, std::size_t at) {
    return get16(in, at) | (get16(in, at + 2) << 16U);
}

// An entry's bytes from its local header: nothing when anything is out of place.
std::optional<std::vector<std::uint8_t>> entry_bytes(std::span<const std::uint8_t> in, std::size_t local,
                                                     std::uint32_t method, std::uint32_t packed_size,
                                                     std::uint32_t size) {
    if (local + local_header_bytes > in.size() || get32(in, local) != local_header)
        return std::nullopt;
    const std::size_t data_at = local + local_header_bytes + get16(in, local + 26) + get16(in, local + 28);
    if (data_at > in.size() || packed_size > in.size() - data_at)
        return std::nullopt;
    const std::span<const std::uint8_t> packed = in.subspan(data_at, packed_size);
    if (method == method_stored) {
        if (packed_size != size)
            return std::nullopt;
        return std::vector<std::uint8_t>(packed.begin(), packed.end());
    }
    if (method != method_deflated)
        return std::nullopt;
    std::vector<std::uint8_t> bytes(size);
    if (size != 0 && tinfl_decompress_mem_to_mem(bytes.data(), size, packed.data(), packed.size(), 0) != size)
        return std::nullopt;
    return bytes;
}

// One entry read back from its central header at `at`, and where the next header starts.
std::optional<ZipEntry> read_entry(std::span<const std::uint8_t> in, std::size_t &at) {
    if (at + central_header_bytes > in.size() || get32(in, at) != central_header)
        return std::nullopt;
    const std::uint32_t method = get16(in, at + 10);
    const std::uint32_t crc = get32(in, at + 16);
    const std::uint32_t packed_size = get32(in, at + 20);
    const std::uint32_t size = get32(in, at + 24);
    const std::size_t name_size = get16(in, at + 28);
    const std::size_t skip = get16(in, at + 30) + get16(in, at + 32);
    const std::size_t local = get32(in, at + 42);
    if (at + central_header_bytes + name_size + skip > in.size())
        return std::nullopt;
    ZipEntry entry;
    const std::span<const std::uint8_t> name = in.subspan(at + central_header_bytes, name_size);
    entry.name.assign(name.begin(), name.end());
    at += central_header_bytes + name_size + skip;
    std::optional<std::vector<std::uint8_t>> bytes = entry_bytes(in, local, method, packed_size, size);
    if (!bytes || crc_of(*bytes) != crc)
        return std::nullopt;
    entry.bytes = std::move(*bytes);
    return entry;
}

void put_directory_end(std::vector<std::uint8_t> &out, std::size_t count, std::uint64_t directory_at,
                       std::uint64_t directory_size) {
    put32(out, directory_end);
    put16(out, 0);   // this disk
    put16(out, 0);   // the directory's disk
    put16(out, static_cast<std::uint32_t>(count));
    put16(out, static_cast<std::uint32_t>(count));
    put32(out, static_cast<std::uint32_t>(directory_size));
    put32(out, static_cast<std::uint32_t>(directory_at));
    put16(out, 0);   // no comment
}

} // namespace

std::optional<std::vector<std::uint8_t>> zip_archive(std::span<const ZipEntry> entries, std::time_t made) {
    if (entries.size() > most_16)
        return std::nullopt;
    const std::uint32_t when = dos_date_time(made);
    std::vector<std::uint8_t> out;
    std::vector<Written> written;
    written.reserve(entries.size());
    for (const ZipEntry &entry : entries) {
        if (entry.name.size() > most_16 || entry.bytes.size() > most_32 || out.size() > most_32)
            return std::nullopt;
        const std::vector<std::uint8_t> packed = deflated(entry.bytes);
        const bool stored = packed.empty();
        const std::vector<std::uint8_t> &body = stored ? entry.bytes : packed;
        const Written each{stored ? method_stored : method_deflated, crc_of(entry.bytes),
                           static_cast<std::uint32_t>(body.size()), static_cast<std::uint32_t>(entry.bytes.size()),
                           static_cast<std::uint32_t>(out.size())};
        put_local_header(out, entry, each, when);
        out.insert(out.end(), body.begin(), body.end());
        written.push_back(each);
    }
    const std::uint64_t directory_at = out.size();
    for (std::size_t index = 0; index < entries.size(); ++index)
        put_central_header(out, entries[index], written[index], when);
    const std::uint64_t directory_size = out.size() - directory_at;
    if (directory_at > most_32 || directory_size > most_32)
        return std::nullopt;
    put_directory_end(out, entries.size(), directory_at, directory_size);
    return out;
}

std::optional<std::vector<ZipEntry>> zip_entries(std::span<const std::uint8_t> archive) {
    if (archive.size() < directory_end_bytes)
        return std::nullopt;
    const std::size_t end = archive.size() - directory_end_bytes;   // (zip_archive writes no comment)
    if (get32(archive, end) != directory_end)
        return std::nullopt;
    const std::size_t count = get16(archive, end + 10);
    std::size_t at = get32(archive, end + 16);
    std::vector<ZipEntry> entries;
    for (std::size_t index = 0; index < count; ++index) {
        std::optional<ZipEntry> entry = read_entry(archive, at);
        if (!entry)
            return std::nullopt;
        entries.push_back(std::move(*entry));
    }
    return entries;
}

std::vector<std::uint8_t> png_image(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height) {
    constexpr std::uint32_t most_side = 1U << 15U;
    if (width == 0 || height == 0 || width > most_side || height > most_side ||
        rgba.size() != std::size_t{width} * height * 4)
        return {};
    std::size_t size = 0;
    const std::unique_ptr<void, MinizFree> png(tdefl_write_image_to_png_file_in_memory_ex(
        rgba.data(), static_cast<int>(width), static_cast<int>(height), 4, &size, deflate_level, MZ_FALSE));
    if (!png)
        return {};
    const auto *first = static_cast<const std::uint8_t *>(png.get());
    return {first, first + size};
}

} // namespace verdite
