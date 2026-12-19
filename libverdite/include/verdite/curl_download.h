#ifndef VERDITE_CURL_DOWNLOAD_H
#define VERDITE_CURL_DOWNLOAD_H
// A file fetched with curl, the system's (Windows 10 and later carry one), run through SDL's
// processes: no shell, so a URL is only ever an argument. Blocks the calling thread until the file is
// there or it stops; any thread. Desktops only: a phone has no curl. Its own library,
// verdite_download, since the rest of libverdite does not need SDL.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace verdite {

enum class DownloadProtocols { https_only, https_and_file }; // file:// only for a test's site

struct DownloadRequest {
    std::string url;
    std::filesystem::path to;
    std::uint64_t most_bytes = 0;
    std::string user_agent;
    DownloadProtocols protocols = DownloadProtocols::https_only;
};

// Asked about ten times a second with the bytes so far; false stops the download.
using DownloadProgress = std::function<bool(std::uint64_t done_bytes)>;

// "" once the whole file is at `to`; else why not, with nothing left there.
[[nodiscard]] std::string curl_download(const DownloadRequest &request, const DownloadProgress &progress);

} // namespace verdite

#endif // VERDITE_CURL_DOWNLOAD_H
