// A file fetched with curl, the system's (Windows 10 and later carry one; the English patch's download uses it
// too), run through SDL's processes. On the calling thread, which it blocks until the file is there or it stops.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace launcher {

enum class Protocols { https_only, https_and_file }; // file:// only for a test's release

struct DownloadRequest {
    std::string url;
    std::filesystem::path to;
    std::uint64_t most_bytes = 0;
    Protocols protocols = Protocols::https_only;
};

// Asked about ten times a second with the bytes so far; false stops the download.
using DownloadProgress = std::function<bool(std::uint64_t done_bytes)>;

// "" once the whole file is at `to`; else why not, with nothing left there.
[[nodiscard]] std::string curl_download(const DownloadRequest &request, const DownloadProgress &progress);

} // namespace launcher
