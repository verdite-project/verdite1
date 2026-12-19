// What a problem report says about the machine (verdite/pc_facts.h).
#include <verdite/pc_facts.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <sys/sysctl.h>
extern char **environ;   // (glibc's and bionic's unistd.h declare it; Apple's does not)
#endif

namespace verdite {
namespace {

constexpr int megabyte_shift = 20;

// The variables, beside the game's own, that change how the game, SDL, the Vulkan loader, a GPU
// driver or the session run.
constexpr std::array<std::string_view, 32> telling_prefixes{
    "SDL_",   "VK_",          "RADV_",     "MESA_",   "AMD_",     "ACO_",       "NV_",
    "__GL_",  "__NV_",        "__VK_",     "DXVK_",   "VKD3D_",   "WINE",       "PROTON_",
    "ENABLE_", "DISABLE_",    "LD_PRELOAD", "LD_LIBRARY_PATH", "XDG_SESSION_TYPE", "XDG_CURRENT_DESKTOP",
    "WAYLAND_DISPLAY", "DISPLAY", "GAMESCOPE", "STEAM_COMPAT", "SteamDeck", "APPIMAGE", "APPDIR",
    "FLATPAK_ID", "LANG",     "LC_ALL",    "DRI_PRIME", "MANGOHUD"};

// Computer names a system gives every such computer, which say nothing of who has it.
constexpr std::array<std::string_view, 3> default_computer_names{"localhost", "localhost.localdomain", "steamdeck"};

std::string env_or(const char *name, std::string_view otherwise) {
    const char *value = std::getenv(name);
    return value != nullptr && value[0] != 0 ? std::string(value) : std::string(otherwise);
}

std::string lower(std::string_view text) {
    std::string out;
    for (const char c : text)
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

#ifdef _WIN32
std::string narrow(const wchar_t *text) {
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0)
        return {};
    std::string out(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), bytes, nullptr, nullptr);
    out.resize(static_cast<std::size_t>(bytes - 1));
    return out;
}
#endif

#if !defined(_WIN32) && !defined(__APPLE__)
// What follows `key` on the first line of a file that starts with it; "" when none.
std::string line_after(const char *path, std::string_view key) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line))
        if (line.compare(0, key.size(), key) == 0)
            return line.substr(key.size());
    return {};
}

std::string unquoted(std::string text) {
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
        return text.substr(1, text.size() - 2);
    return text;
}

long long megabytes_after(const char *path, std::string_view key) {
    constexpr long long kilobytes_per_megabyte = 1024;
    return std::atoll(line_after(path, key).c_str()) / kilobytes_per_megabyte;
}
#endif

#ifdef __APPLE__
std::string sysctl_text(const char *name) {
    std::array<char, 256> text{};
    std::size_t size = text.size() - 1;
    if (sysctlbyname(name, text.data(), &size, nullptr, 0) != 0)
        return {};
    return text.data();
}

std::uint64_t sysctl_number(const char *name) {
    std::uint64_t value = 0;
    std::size_t size = sizeof value;
    return sysctlbyname(name, &value, &size, nullptr, 0) == 0 ? value : 0;
}
#endif

#if defined(__x86_64__) || defined(__i386__) || defined(__linux__)
std::string trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(' ');
    if (first == std::string_view::npos)
        return {};
    return std::string(text.substr(first, text.find_last_not_of(' ') - first + 1));
}
#endif

std::string cpu_name() {
#if defined(__x86_64__) || defined(__i386__)
    std::array<unsigned int, 12> regs{};
    if (__get_cpuid_max(0x80000000U, nullptr) >= 0x80000004U) {
        for (std::size_t part = 0; part < 3; ++part)
            __get_cpuid(0x80000002U + static_cast<unsigned int>(part), &regs[part * 4], &regs[part * 4 + 1],
                        &regs[part * 4 + 2], &regs[part * 4 + 3]);
        std::array<char, sizeof regs + 1> name{};
        std::memcpy(name.data(), regs.data(), sizeof regs);
        return trimmed(name.data());
    }
#elif defined(__APPLE__)
    if (std::string name = sysctl_text("machdep.cpu.brand_string"); !name.empty())
        return name;
#elif defined(__linux__)
    if (std::string name = trimmed(line_after("/proc/cpuinfo", "Hardware\t: ")); !name.empty())
        return name;
#endif
    return "?";
}

const char *instruction_sets() {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_cpu_init();
    if (__builtin_cpu_supports("avx512f"))
        return "AVX2, AVX-512";
    if (__builtin_cpu_supports("avx2"))
        return "AVX2";
    if (__builtin_cpu_supports("avx"))
        return "AVX, no AVX2";
    return __builtin_cpu_supports("sse4.2") ? "SSE4.2, no AVX" : "no SSE4.2";
#elif defined(__aarch64__)
    return "ARM64";
#else
    return "not x86";
#endif
}

std::string line(const char *format, auto... values) {
    std::array<char, 512> text{};
    const int length = std::snprintf(text.data(), text.size(), format, values...);
    if (length < 0)
        return {};
    return {text.data(), std::min(static_cast<std::size_t>(length), text.size() - 1)};
}

std::string os_facts() {
#ifdef _WIN32
    std::string out = "System: Windows";
    using RtlGetVersionFn = LONG(WINAPI *)(OSVERSIONINFOW *);
    using WineVersionFn = const char *(CDECL *)();
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto get_version =
        ntdll ? reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void *>(GetProcAddress(ntdll, "RtlGetVersion")))
              : nullptr;
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof info;
    if (get_version != nullptr && get_version(&info) == 0)
        out += line(" %lu.%lu build %lu", info.dwMajorVersion, info.dwMinorVersion, info.dwBuildNumber);
    const auto wine =
        ntdll ? reinterpret_cast<WineVersionFn>(reinterpret_cast<void *>(GetProcAddress(ntdll, "wine_get_version")))
              : nullptr;
    if (wine != nullptr)
        out += line(" (Wine %s)", wine());
    return out + "\n";
#else
#ifdef __APPLE__
    std::string out = "System: " + sysctl_text("kern.osproductversion");
#else
    std::string out = "System: " + unquoted(line_after("/etc/os-release", "PRETTY_NAME="));
#endif
    utsname name{};
    if (uname(&name) == 0)
        out += line(" (%s %s %s)", name.sysname, name.release, name.machine);
#ifdef __linux__
    out += "\nSession: " + env_or("XDG_SESSION_TYPE", "?") + ", desktop " + env_or("XDG_CURRENT_DESKTOP", "?");
    if (std::getenv("GAMESCOPE_WAYLAND_DISPLAY") != nullptr)
        out += ", gamescope";
    if (std::getenv("APPIMAGE") != nullptr)
        out += ", from the AppImage";
    if (std::getenv("FLATPAK_ID") != nullptr)
        out += ", in a Flatpak";
#endif
    return out + "\n";
#endif
}

std::string cpu_facts() {
    return "CPU: " + cpu_name() + line(" (%u threads; %s)\n", std::thread::hardware_concurrency(), instruction_sets());
}

std::string memory_facts() {
#ifdef _WIN32
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof status;
    std::string out = GlobalMemoryStatusEx(&status)
                          ? line("Memory: %llu MB, %llu MB free\n", status.ullTotalPhys >> megabyte_shift,
                                 status.ullAvailPhys >> megabyte_shift)
                          : "Memory: ?\n";
    PROCESS_MEMORY_COUNTERS counters{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters))
        out += line("The game: %llu MB now, %llu MB at most\n",
                    static_cast<unsigned long long>(counters.WorkingSetSize >> megabyte_shift),
                    static_cast<unsigned long long>(counters.PeakWorkingSetSize >> megabyte_shift));
    return out;
#elif defined(__APPLE__)
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return line("Memory: %llu MB\nThe game: %lld MB at most\n",
                static_cast<unsigned long long>(sysctl_number("hw.memsize") >> megabyte_shift),
                static_cast<long long>(usage.ru_maxrss >> megabyte_shift));
#else
    return line("Memory: %lld MB, %lld MB free\nThe game: %lld MB now, %lld MB at most\n",
                megabytes_after("/proc/meminfo", "MemTotal:"), megabytes_after("/proc/meminfo", "MemAvailable:"),
                megabytes_after("/proc/self/status", "VmRSS:"), megabytes_after("/proc/self/status", "VmHWM:"));
#endif
}

std::string disk_facts(const std::filesystem::path &folder) {
    std::error_code error;
    const std::filesystem::space_info space = std::filesystem::space(folder, error);
    if (error)
        return "Free space in the data folder: ?\n";
    return line("Free space in the data folder: %llu MB\n",
                static_cast<unsigned long long>(space.available >> megabyte_shift));
}

std::string command_line() {
#ifdef _WIN32
    return narrow(GetCommandLineW());
#else
    std::ifstream in("/proc/self/cmdline", std::ios::binary);
    std::string out;
    std::string arg;
    while (std::getline(in, arg, '\0')) {
        if (!out.empty())
            out += ' ';
        out += arg.find(' ') != std::string::npos ? "\"" + arg + "\"" : arg;
    }
    return out.empty() ? "?" : out;
#endif
}

bool telling_variable(std::string_view entry, std::string_view game_prefix) {
    if (!game_prefix.empty() && entry.starts_with(game_prefix))
        return true;
    for (const std::string_view prefix : telling_prefixes)
        if (entry.starts_with(prefix))
            return true;
    return false;
}

bool default_computer_name(std::string_view host) {
    const std::string name = lower(host);
    for (const std::string_view each : default_computer_names)
        if (name == each)
            return true;
#if defined(__linux__)
    return name == lower(unquoted(line_after("/etc/os-release", "ID=")));   // Fedora's "fedora"
#else
    return false;
#endif
}

} // namespace

std::string pc_facts(const std::filesystem::path &data_folder) {
    return os_facts() + cpu_facts() + memory_facts() + disk_facts(data_folder);
}

std::string environment_facts(std::string_view game_prefix) {
    std::string out = "Command line: " + command_line() + "\n\nVariables:\n";
#ifdef _WIN32
    wchar_t *block = GetEnvironmentStringsW();
    for (const wchar_t *at = block; at != nullptr && *at != 0; at += wcslen(at) + 1) {
        const std::string entry = narrow(at);
        if (telling_variable(entry, game_prefix))
            out += entry + "\n";
    }
    if (block != nullptr)
        FreeEnvironmentStringsW(block);
#else
    for (char **at = environ; at != nullptr && *at != nullptr; ++at)
        if (telling_variable(*at, game_prefix))
            out += std::string(*at) + "\n";
#endif
    return out;
}

std::vector<Redaction> private_words() {
    std::vector<Redaction> words;
#ifdef _WIN32
    const std::string home = env_or("USERPROFILE", "");
    const std::string user = env_or("USERNAME", "");
    std::array<char, MAX_COMPUTERNAME_LENGTH + 1> computer{};
    DWORD size = computer.size();
    const std::string host = GetComputerNameA(computer.data(), &size) ? computer.data() : "";
    if (!home.empty()) {   // Windows writes it with either slash
        std::string forward = home;
        std::replace(forward.begin(), forward.end(), '\\', '/');
        words.push_back({forward, "~", false});
    }
#else
    const std::string home = env_or("HOME", "");
    const std::string user = env_or("USER", env_or("LOGNAME", ""));
    std::array<char, 256> computer{};
    const std::string host = gethostname(computer.data(), computer.size() - 1) == 0 ? computer.data() : "";
#endif
    if (home.size() > 1)
        words.push_back({home, "~", false});
    if (!user.empty())
        words.push_back({user, "<user>", true});
    if (!host.empty() && !default_computer_name(host))
        words.push_back({host, "<computer>", true});
    return words;
}

} // namespace verdite
