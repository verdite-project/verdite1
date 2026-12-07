// A file fetched with curl (curl_download.h)
#include "curl_download.h"

#include <SDL3/SDL.h>

#include <system_error>
#include <vector>

#ifndef VERDITE1_VERSION
#define VERDITE1_VERSION ""
#endif

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr Uint32 poll_ms = 100;

std::string utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::string curl_program() {
#ifdef _WIN32
    // Windows' own, not whatever else is on PATH
    const char *root = SDL_getenv("SystemRoot");
    return std::string(root ? root : "C:\\Windows") + "\\System32\\curl.exe";
#else
    return "curl";
#endif
}

std::uint64_t size_so_far(const fs::path &file) {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    return error ? 0 : static_cast<std::uint64_t>(size);
}

// What curl's exit code means, for the player.
std::string curl_failure(int code) {
    switch (code) {
    case 6:
    case 7:
    case 28:
        return "the server could not be reached (no network?)";
    case 22:
        return "the server does not have the file";
    case 63:
        return "the file is larger than any release's";
    default:
        return "curl stopped with code " + std::to_string(code);
    }
}

} // namespace

std::string curl_download(const DownloadRequest &request, const DownloadProgress &progress) {
    std::error_code error;
    fs::remove(request.to, error);
    const std::string program = curl_program();
    const std::string to = utf8(request.to);
    const std::string most = std::to_string(request.most_bytes);
    const char *protocols = request.protocols == Protocols::https_only ? "=https" : "=https,file";
    const std::string agent = std::string("verdite1-launcher/") + (VERDITE1_VERSION[0] ? VERDITE1_VERSION : "dev");
    const std::vector<const char *> line = {program.c_str(), "-fsSL", "--proto", protocols, "--proto-redir", "=https",
                                            "--connect-timeout", "20", "--retry", "2", "--max-filesize", most.c_str(),
                                            "-A", agent.c_str(), "-o", to.c_str(), request.url.c_str(), nullptr};
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (!properties)
        return std::string("cannot start curl: ") + SDL_GetError();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                           static_cast<void *>(const_cast<char **>(line.data())));
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!process)
        return std::string("cannot start curl (is it installed?): ") + SDL_GetError();
    int code = 1;
    bool stopped = false;
    while (!SDL_WaitProcess(process, false, &code)) {
        if (!stopped && progress && !progress(size_so_far(request.to))) {
            stopped = true;
            SDL_KillProcess(process, true);
        }
        SDL_Delay(poll_ms);
    }
    SDL_DestroyProcess(process);
    std::string why;
    if (stopped)
        why = "stopped";
    else if (code != 0)
        why = curl_failure(code);
    else if (size_so_far(request.to) > request.most_bytes)
        why = "the file is larger than any release's";
    if (!why.empty())
        fs::remove(request.to, error);
    else if (progress)
        (void)progress(size_so_far(request.to));
    return why;
}

} // namespace launcher
