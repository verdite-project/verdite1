#ifndef VERDITE_ZIP_ARCHIVE_H
#define VERDITE_ZIP_ARCHIVE_H
// A zip archive made in memory: a problem report's one file to attach (verdite/problem_report.h).
// Each entry deflated, or stored when that is no smaller. No ZIP64: an entry or the archive past
// 4 GB is refused, which a report (tens of MB at most) never comes near.
#include <cstdint>
#include <ctime>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace verdite {

struct ZipEntry {
    std::string name;                  // its path in the archive, '/' between folders, UTF-8
    std::vector<std::uint8_t> bytes;
};

// The archive's bytes, every entry dated `made` (local time); nothing past the format's 4 GB or
// 65535 entries.
std::optional<std::vector<std::uint8_t>> zip_archive(std::span<const ZipEntry> entries, std::time_t made);

// An archive's entries read back: nothing when it is not one zip_archive could have made. For tests.
std::optional<std::vector<ZipEntry>> zip_entries(std::span<const std::uint8_t> archive);

// A picture as a PNG file's bytes: rgba is width x height pixels, top row first, 4 bytes each.
// Empty when the sizes do not match.
std::vector<std::uint8_t> png_image(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height);

} // namespace verdite

#endif // VERDITE_ZIP_ARCHIVE_H
