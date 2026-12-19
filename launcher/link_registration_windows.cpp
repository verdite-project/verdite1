// Install links on Windows (link_registration.h): HKEY_CURRENT_USER\\Software\\Classes\\verdite1. The installer writes
// the same keys and removes them (packaging/windows/verdite1.iss); written here too for the zip, and for a folder moved.
#include "link_registration.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <string>

namespace launcher {
namespace {

constexpr bool release_build = VERDITE1_RELEASE != 0;
constexpr DWORD path_most_chars = 32768;

std::wstring program_path() {
    std::wstring path(path_most_chars, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), path_most_chars);
    path.resize(length < path_most_chars ? length : 0);
    return path;
}

// A key's text value; empty when it has none.
std::wstring registry_text(const std::wstring &key, const wchar_t *name) {
    std::wstring text(path_most_chars, L'\0');
    DWORD size_bytes = path_most_chars * sizeof(wchar_t);
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, text.data(), &size_bytes) != ERROR_SUCCESS)
        return {};
    text.resize(size_bytes / sizeof(wchar_t) - 1); // (it counts the ending zero)
    return text;
}

bool set_registry_text(const std::wstring &key, const wchar_t *name, const std::wstring &text) {
    const auto size_bytes = static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t));
    return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, text.c_str(), size_bytes) == ERROR_SUCCESS;
}

} // namespace

void register_install_links() {
    const std::wstring program = program_path();
    if (!release_build || program.empty())
        return;
    const std::wstring scheme = L"Software\\Classes\\verdite1";
    const std::wstring open = scheme + L"\\shell\\open\\command";
    const std::wstring command = L"\"" + program + L"\" \"%1\"";
    if (registry_text(open, nullptr) == command)
        return;
    // (the command last: it is what says the rest is there)
    const bool written = set_registry_text(scheme, nullptr, L"URL:Verdite1 mod install link") &&
                         set_registry_text(scheme, L"URL Protocol", L"") &&
                         set_registry_text(scheme + L"\\DefaultIcon", nullptr, L"\"" + program + L"\",0") &&
                         set_registry_text(open, nullptr, command);
    std::fprintf(stderr, written ? "[launcher] install links open this copy\n"
                                 : "[launcher] install links could not be registered\n");
}

} // namespace launcher
