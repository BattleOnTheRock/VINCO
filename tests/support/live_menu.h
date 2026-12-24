// The real menu (VINCO.asi in the page renderer, without the game) that goes on running while the test looks at its log and its files:
// for what happens in time, a file that another program holds at the start, for example. A folder of its own for each one; several may run
// at once. What the steps mean: tests/pagerender_script.inc.
#pragma once
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

namespace vtest {

// A wait is over as soon as its thing is there, so this only says when nothing will come any more. ms. The longest one takes some ten seconds; on a
// computer that builds and tests with all it has, everything took up to six times as long.
constexpr ULONGLONG kMost = 120000;

// Also while the menu writes it, and without being in its way: it may put a new file in the place of this one.
inline std::string readAll(const std::filesystem::path& p) {
    const HANDLE file = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    std::string all;
    char part[8192];
    for (DWORD n = 0; ReadFile(file, part, sizeof part, &n, nullptr) && n;) all.append(part, n);
    CloseHandle(file);
    return all;
}
inline void put(const std::filesystem::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }
inline bool until(ULONGLONG most, const std::function<bool()>& done) {
    for (const ULONGLONG end = GetTickCount64() + most; !done(); Sleep(50))
        if (GetTickCount64() > end) return false;
    return true;
}
inline int times(const std::string& text, const std::string& what) {
    int n = 0;
    for (std::size_t at = 0; (at = text.find(what, at)) != std::string::npos; ++at) ++n;
    return n;
}
// As another program does: nobody else reads or writes it meanwhile.
inline HANDLE hold(const std::filesystem::path& p, DWORD share = 0) {
    HANDLE file = INVALID_HANDLE_VALUE;
    until(kMost, [&] { return (file = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, share, nullptr, OPEN_EXISTING, 0, nullptr)) != INVALID_HANDLE_VALUE; });
    return file;
}

class LiveMenu {
public:
    const std::filesystem::path work, menu, out;  // MENU: the menu and its files; OUT: what the renderer writes

    LiveMenu(const std::filesystem::path& folder, const std::filesystem::path& asi) : work(folder), menu(work / "menu"), out(work / "out") {
        std::error_code e;
        std::filesystem::remove_all(work, e);
        std::filesystem::create_directories(menu);
        std::filesystem::copy_file(asi, menu / "VINCO.asi");
        put(menu / "VINCO_Launch.ini", "lang=en\nshow=0\nsetup=1\n");
        put(menu / "VINCO_Theme.ini", "theme=0\nstyle=0\n");
    }
    LiveMenu(const LiveMenu&) = delete;
    LiveMenu& operator=(const LiveMenu&) = delete;
    ~LiveMenu() {
        if (!process_) return;
        TerminateProcess(process_, 0);  // when its steps are done it only waits
        WaitForSingleObject(process_, 10000);
        CloseHandle(process_);
    }
    bool start(const std::filesystem::path& renderer, const std::string& steps) {
        put(work / "steps.txt", "native\t0x6471F11FF69D8A77\t2\nnative\t0xD1F0E9882BD42914\t1\nnative\t0x158C3F087DC97878\t186\nnative\t0x92E8F3C3EA28A89F\t200\n" + steps);  // a player in the world
        SetEnvironmentVariableW(L"VH_RENDER_SCRIPT", (work / "steps.txt").c_str());
        std::wstring line = L"\"" + renderer.wstring() + L"\" \"" + menu.wstring() + L"\" \"" + out.wstring() + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return std::puts("the page renderer does not start"), false;
        CloseHandle(pi.hThread);
        process_ = pi.hProcess;
        return true;
    }
    // A step that waits until the test tells that word; end() is one that nobody tells: the frames go on until this menu goes. A number of
    // frames is no measure for what the menu does by the clock.
    std::string waitsFor(const char* word) const { return "until\t" + (work / word).u8string() + "\t600\n"; }
    std::string end() const { return waitsFor("end"); }
    void tell(const char* word) const { put(work / word, word); }
    bool runs() const { return process_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT; }
    bool noDirect2D() const {
        DWORD code = 0;
        return !runs() && process_ && GetExitCodeProcess(process_, &code) && code == 2;
    }
    std::string log() const { return readAll(out / "render.log"); }
    bool seen(const char* what, int often = 1) const { return times(log(), what) >= often; }
    // False when the menu has ended before DONE, or it takes longer than MOST milliseconds.
    bool wait(ULONGLONG most, const std::function<bool()>& done) const { return until(most, [&] { return done() || !runs(); }) && done(); }
    bool says(ULONGLONG most, const char* what, int often = 1) const { return wait(most, [&] { return seen(what, often); }); }

private:
    HANDLE process_ = nullptr;
};

}  // namespace vtest
