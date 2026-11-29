// Windows' ways of updating (installation.h): by the installer (packaging/windows/verdite1.iss), whose new release
// runs silently over this one, or from the zip, whose new release is unpacked beside this one and put in place file
// by file. A running program, or a DLL it has loaded, can be renamed but not written over: what is in use is moved
// aside to *.old first, and removed at the next start. From holyland's launcher/platform/windows.cpp.
#include "installation.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <system_error>
#include <vector>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr bool release_build = VERDITE1_RELEASE != 0;

constexpr DWORD unpack_timeout_ms = 5 * 60 * 1000;

std::wstring widen(std::string_view utf8) {
    if (utf8.empty())
        return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0)
        return {};
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), size);
    return wide;
}

std::string utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::string last_error() { return std::to_string(GetLastError()); }

// One argument as CommandLineToArgvW reads it back.
void append_quoted(std::wstring &line, const std::wstring &arg) {
    if (!line.empty())
        line += L' ';
    line += L'"';
    std::size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        line.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
        backslashes = 0;
        line += c;
    }
    line.append(backslashes * 2, L'\\');
    line += L'"';
}

struct Started {
    HANDLE process = nullptr; // the caller's to close; nullptr when it did not start
    std::string why_not;
};

Started start_program(const fs::path &program, const std::vector<std::wstring> &args, const fs::path &folder) {
    std::wstring line;
    append_quoted(line, program.wstring());
    for (const std::wstring &arg : args)
        append_quoted(line, arg);
    const std::wstring dir = folder.wstring();
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW,
                        nullptr, dir.c_str(), &startup, &info))
        return {nullptr, "cannot start " + utf8(program) + " (" + last_error() + ")"};
    CloseHandle(info.hThread);
    return {info.hProcess, {}};
}

// A program left to run on its own, outliving the launcher.
std::string start_on_its_own(const fs::path &program, const std::vector<std::wstring> &args) {
    const Started started = start_program(program, args, program.parent_path());
    if (started.process)
        CloseHandle(started.process);
    return started.why_not;
}

bool move_replacing(const fs::path &from, const fs::path &to) {
    return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

fs::path with_old(const fs::path &file) {
    fs::path old = file;
    old += ".old";
    return old;
}

bool move_aside(const fs::path &file) {
    std::error_code error;
    if (!fs::exists(file, error))
        return true;
    fs::remove_all(with_old(file), error);
    return move_replacing(file, with_old(file));
}

void move_back(const fs::path &file) {
    std::error_code error;
    if (!fs::exists(with_old(file), error))
        return;
    fs::remove_all(file, error);
    move_replacing(with_old(file), file);
}

void remove_old_files(const fs::path &dir) {
    std::error_code error;
    for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
        if (it->path().extension() != ".old")
            continue;
        std::error_code ignored;
        fs::remove_all(it->path(), ignored);
    }
}

// What the launcher has open while it runs.
std::vector<fs::path> running_files(const fs::path &dir, const fs::path &exe) { return {exe, dir / "SDL3.dll"}; }

// Installed by the installer (its uninstaller beside the launcher): the new release's installer runs silently over
// this one, and starts the new launcher when it is done (verdite1.iss, /VERDITE1RELAUNCH).
class InstallerInstallation final : public Installation {
public:
    InstallerInstallation(fs::path dir, fs::path exe) : dir_(std::move(dir)), exe_(std::move(exe)) {}

    std::string_view asset_suffix() const override { return "-win-x64-setup.exe"; }
    fs::path download_path() const override { return dir_ / "update-setup.exe"; }

    std::string replace_and_start(const fs::path &downloaded, std::span<const std::string>) const override {
        const std::vector<fs::path> running = running_files(dir_, exe_);
        for (const fs::path &file : running) {
            if (move_aside(file))
                continue;
            const std::string why = "cannot move " + utf8(file) + " aside (" + last_error() + ")";
            for (const fs::path &back : running)
                move_back(back);
            return why;
        }
        const std::string why = start_on_its_own(
            downloaded, {L"/VERYSILENT", L"/SUPPRESSMSGBOXES", L"/NORESTART", L"/VERDITE1RELAUNCH"});
        if (!why.empty())
            for (const fs::path &file : running)
                move_back(file);
        return why;
    }

    void remove_leftovers() const override {
        remove_old_files(dir_);
        std::error_code error;
        fs::remove(download_path(), error);
    }

private:
    fs::path dir_, exe_;
};

// Unpacked from the zip: the new zip is unpacked beside with Windows' own tar.exe (Windows 10 1803 and later), and
// each of its files and folders put in place of the old ones, which are moved aside first. What the zip does not
// hold (the game's data\) is left as it is.
class ZipInstallation final : public Installation {
public:
    ZipInstallation(fs::path dir, fs::path exe) : dir_(std::move(dir)), exe_(std::move(exe)) {}

    std::string_view asset_suffix() const override { return "-win-x64.zip"; }
    fs::path download_path() const override { return dir_ / "update.zip"; }

    std::string replace_and_start(const fs::path &downloaded, std::span<const std::string> args) const override {
        std::error_code error;
        std::string why = unpack(downloaded);
        fs::remove(downloaded, error);
        if (!why.empty()) {
            fs::remove_all(staged_path(), error);
            return why;
        }
        const fs::path release = release_folder();
        why = release.empty() ? "the zip does not hold " + utf8(exe_.filename()) : put_in_place(release);
        fs::remove_all(staged_path(), error);
        if (!why.empty())
            return why;
        std::vector<std::wstring> wide;
        for (const std::string &arg : args)
            wide.push_back(widen(arg));
        return start_on_its_own(exe_, wide);
    }

    void remove_leftovers() const override {
        remove_old_files(dir_);
        std::error_code error;
        fs::remove_all(staged_path(), error);
        fs::remove(download_path(), error);
    }

private:
    fs::path staged_path() const { return dir_ / "update.partial"; }

    // The zip unpacked into staged_path(), made empty first; "" or why not.
    std::string unpack(const fs::path &zip) const {
        std::error_code error;
        fs::remove_all(staged_path(), error);
        if (!fs::create_directory(staged_path(), error))
            return "cannot make " + utf8(staged_path()) + ": " + error.message();
        wchar_t system[MAX_PATH] = {};
        const UINT length = GetSystemDirectoryW(system, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
            return "cannot find Windows' folder (" + last_error() + ")";
        const fs::path tar = fs::path(system) / L"tar.exe";
        const Started started =
            start_program(tar, {L"-xf", zip.wstring(), L"-C", staged_path().wstring()}, staged_path());
        if (!started.process)
            return started.why_not + " (Windows 10 1803 or later has it)";
        const DWORD waited = WaitForSingleObject(started.process, unpack_timeout_ms);
        DWORD code = 1;
        if (waited != WAIT_OBJECT_0 || !GetExitCodeProcess(started.process, &code))
            TerminateProcess(started.process, 1);
        CloseHandle(started.process);
        return code == 0 ? std::string() : "Windows' tar could not unpack the zip (" + std::to_string(code) + ")";
    }

    // The unpacked release's folder: the zip's one top folder (Verdite1-<version>-win-x64), holding the launcher.
    fs::path release_folder() const {
        std::error_code error;
        std::vector<fs::path> top;
        for (fs::directory_iterator it(staged_path(), error), end; !error && it != end; it.increment(error))
            top.push_back(it->path());
        if (error)
            return {};
        fs::path folder = top.size() == 1 && fs::is_directory(top.front(), error) ? top.front() : staged_path();
        return fs::is_regular_file(folder / exe_.filename(), error) ? folder : fs::path();
    }

    // Each of `release`'s files and folders in place of this folder's, the old ones moved aside; all moved back on a
    // failure.
    std::string put_in_place(const fs::path &release) const {
        std::error_code error;
        std::vector<fs::path> names;
        for (fs::directory_iterator it(release, error), end; !error && it != end; it.increment(error))
            names.push_back(it->path().filename());
        if (error)
            return "cannot read the unpacked release: " + error.message();
        std::vector<fs::path> moved;
        for (const fs::path &name : names) {
            moved.push_back(name);
            if (move_aside(dir_ / name) && move_replacing(release / name, dir_ / name))
                continue;
            const std::string why = "cannot put " + utf8(name) + " in place (" + last_error() + ")";
            for (const fs::path &back : moved)
                move_back(dir_ / back);
            return why;
        }
        return {};
    }

    fs::path dir_, exe_;
};

fs::path program_path() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0)
            return {};
        if (length < buffer.size())
            return fs::path(std::wstring(buffer.data(), length));
        buffer.resize(buffer.size() * 2);
    }
}

bool folder_writable(const fs::path &dir) {
    const fs::path probe = dir / "update.write-test";
    const HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(file);
    return true;
}

} // namespace

FoundInstallation this_installation() {
    if (!release_build)
        return {nullptr, "a developer's build does not update itself"};
    const fs::path exe = program_path();
    const fs::path dir = exe.parent_path();
    std::error_code error;
    if (exe.empty() || !fs::is_regular_file(dir / "verdite1.exe", error))
        return {nullptr, "the game is not beside the launcher"};
    if (fs::is_regular_file(dir / "unins000.exe", error))
        return {std::make_unique<InstallerInstallation>(dir, exe), {}};
    if (!folder_writable(dir))
        return {nullptr, utf8(dir) + " cannot be written"};
    return {std::make_unique<ZipInstallation>(dir, exe), {}};
}

} // namespace launcher
