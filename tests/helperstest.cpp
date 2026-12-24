// menu/file_core.h, menu/shape_core.h and menu/util/windows_help.h. No game.
// The clipboard is tried on a window station of the test's own, so what the person at this PC has copied stays.
#include "../menu/file_core.h"
#include "../menu/shape_core.h"
#include "../menu/util/windows_help.h"

#include "support/check.h"
#include "support/temp_folder.h"

#include <winioctl.h>

#include <limits>
#include <vector>

namespace fs = std::filesystem;

namespace {

using filecore::Read;

HANDLE hold(const fs::path& file, DWORD share) {  // somebody else has the file open
    return CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, share, nullptr, OPEN_EXISTING, 0, nullptr);
}
std::size_t entries(const fs::path& folder) {
    return static_cast<std::size_t>(std::distance(fs::directory_iterator(folder), fs::directory_iterator()));
}

void files() {
    const vtest::TempFolder folder("helperstest");
    const fs::path target = folder.path() / L"Zeug \u00FC.ini", part = fs::path(target).concat(L".part");
    std::string text = "old";
    check("no file: not there", filecore::readWhole(target, text) == Read::notThere && text.empty());
    check("no folder: not there", filecore::readWhole(folder.path() / "a" / "b", text) == Read::notThere);
    check("no path", filecore::readWhole({}, text) == Read::notThere && !filecore::writeWhole({}, "x"));

    const std::string first("one\r\ntwo\n\0three", 15);
    check("a new file is written", filecore::writeWhole(target, first) && !fs::exists(part));
    check("and read, byte for byte", filecore::readWhole(target, text) == Read::done && text == first);
    std::string big;
    for (int i = 0; i < 200000; ++i) big += static_cast<char>(i * 7 + i / 251);
    check("a big one over it", filecore::writeWhole(target, big) && filecore::readWhole(target, text) == Read::done && text == big);
    check("too big for the reader", filecore::readWhole(target, text, big.size() - 1) == Read::tooBig && text.empty());
    check("just big enough", filecore::readWhole(target, text, big.size()) == Read::done && text.size() == big.size());
    check("an empty text is a text", filecore::writeWhole(target, "") && fs::exists(target) && filecore::readWhole(target, text) == Read::done && text.empty());

    folder.put(part.filename(), "rubbish of a crash, longer than the text");
    check("an old .part does no harm", filecore::writeWhole(target, "good") && folder.read(target.filename()) == "good" && !fs::exists(part));

    HANDLE other = hold(target, 0);
    check("a held file is not a missing one", filecore::readWhole(target, text) == Read::held && text.empty());
    check("a held file is not written", !filecore::writeWhole(target, "bad") && !fs::exists(part));
    CloseHandle(other);
    check("the old text is still there", folder.read(target.filename()) == "good");

    other = hold(target, FILE_SHARE_READ | FILE_SHARE_WRITE);
    check("an open file that others may read is read", filecore::readWhole(target, text) == Read::done && text == "good");
    LockFile(other, 0, 0, 100, 0);
    check("a locked part counts as held", filecore::readWhole(target, text) == Read::held && text.empty());
    UnlockFile(other, 0, 0, 100, 0);
    CloseHandle(other);

    std::FILE* busy = _wfsopen(part.c_str(), L"wb", _SH_DENYRW);
    check("two writers at once: the second one says no and touches nothing", !filecore::writeWhole(target, "second") && fs::exists(part));
    std::fclose(busy);
    fs::remove(part);

    SetFileAttributesW(target.c_str(), FILE_ATTRIBUTE_READONLY);
    const bool wrote = filecore::writeWhole(target, "over it");
    SetFileAttributesW(target.c_str(), FILE_ATTRIBUTE_NORMAL);
    check("a write-protected file: whole answer, whole file", folder.read(target.filename()) == (wrote ? "over it" : "good") && !fs::exists(part));

    check("a folder is no file", filecore::readWhole(folder.path(), text) == Read::held);
    fs::create_directory(folder.path() / "sub");
    check("nor can it be written over", !filecore::writeWhole(folder.path() / "sub", "x") && !fs::exists(folder.path() / "sub.part"));
    check("no folder is made", !filecore::writeWhole(folder.path() / "new" / "a.ini", "x") && !fs::exists(folder.path() / "new"));
    check("nothing is left behind", entries(folder.path()) == 2);
}

// A file larger than any memory (8 TB, all of it a hole, so it takes no room on the disk): an answer, no exception, and nothing stays open.
void hugeFile() {
    const vtest::TempFolder folder("helperstest-huge");
    const fs::path file = folder.path() / "huge.tsv";
    const HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    DWORD n = 0;
    LARGE_INTEGER size;
    size.QuadPart = 8LL << 40;
    const bool made = DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &n, nullptr) && SetFilePointerEx(h, size, nullptr, FILE_BEGIN) && SetEndOfFile(h);
    CloseHandle(h);
    if (!made) return (void)std::puts("note  this disk makes no file with holes: the huge file was not tried");
    std::string text = "old";
    Read got = Read::done;
    bool thrown = false;
    DWORD before = 0, after = 0;
    GetProcessHandleCount(GetCurrentProcess(), &before);
    for (int i = 0; i < 20; ++i) try { got = filecore::readWhole(file, text); } catch (const std::exception&) { thrown = true; }
    GetProcessHandleCount(GetCurrentProcess(), &after);
    check("no memory for a file: an answer, no exception", !thrown && got == Read::tooBig && text.empty());
    check("and it is not left open", after < before + 10, std::to_string(before) + " -> " + std::to_string(after));
    thrown = false;
    try { check("the line reader says so too", textcore::Lines(file).state() == Read::tooBig && !textcore::Lines(file).opened()); } catch (const std::exception&) { thrown = true; }
    check("without an exception", !thrown);
    std::error_code ec;
    check("the file can be deleted", fs::remove(file, ec) && !ec, ec.message());

    // One that fits into memory, but is no text of ours: the line reader does not even begin.
    const HANDLE big = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    size.QuadPart = static_cast<LONGLONG>(textcore::Lines::kMost) + 1;
    const bool grown = DeviceIoControl(big, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &n, nullptr) && SetFilePointerEx(big, size, nullptr, FILE_BEGIN) && SetEndOfFile(big);
    CloseHandle(big);
    check("the line reader has a limit", grown && textcore::Lines(file).state() == Read::tooBig);
}

void colours() {
    using namespace shapecore;
    check("the start", blend(0x10203040, 0xF0E0D0C0, 0.f) == 0x10203040);
    check("the end", blend(0x10203040, 0xF0E0D0C0, 1.f) == 0xF0E0D0C0);
    check("the middle, up and down, rounded", blend(0x00FF0001, 0xFF000200, 0.5f) == 0x80800101);
    check("outside of 0 to 1", blend(0x10203040, 0xF0E0D0C0, -3.f) == 0x10203040 && blend(0x10203040, 0xF0E0D0C0, 7.f) == 0xF0E0D0C0);
    const float none = std::numeric_limits<float>::quiet_NaN();
    check("no number counts as 0", blend(0x10203040, 0xF0E0D0C0, none) == 0x10203040 && pack(none, 1.f, none, 1.f) == 0x00FF00FF);
    check("mixing keeps the opacity", mixColour(0x000000AB, 0xFFFFFF00, 1.f) == 0xFFFFFFAB && mixColour(0x000000AB, 0xFFFFFF00, 0.f) == 0x000000AB);
    check("packing", pack(1.f, 0.5f, 0.f, 1.f) == 0xFF8000FF && pack(9.f, -1.f, 0.2f, 0.f) == 0xFF003300);
}

void corners() {
    using shapecore::roundPath;
    constexpr float kAway = 1234.f;
    const auto near2 = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
    for (int steps = 2; steps <= 16; ++steps) {
        std::vector<float> p(8 * static_cast<std::size_t>(steps) + 2, kAway);
        const int n = roundPath(p.data(), 0.1f, 0.2f, 0.4f, 0.3f, 0.04f, steps);
        bool good = n == 4 * steps && p[2 * static_cast<std::size_t>(n)] == kAway;
        float area = 0.f;
        for (int i = 0; i < n; ++i) {
            const float x = p[2 * i], y = p[2 * i + 1], x2 = p[2 * ((i + 1) % n)], y2 = p[2 * ((i + 1) % n) + 1];
            good = good && x >= 0.1f - 1e-6f && x <= 0.5f + 1e-6f && y >= 0.2f - 1e-6f && y <= 0.5f + 1e-6f;
            const float turn = (x2 - x) * (p[2 * ((i + 2) % n) + 1] - y2) - (y2 - y) * (p[2 * ((i + 2) % n)] - x2);
            good = good && turn >= -1e-9f;  // round one way, never back
            area += x * y2 - x2 * y;
        }
        check("outline with " + std::to_string(steps) + " points a corner", good && area > 0.f && area / 2 < 0.12f && area / 2 > 0.1175f);
    }
    float p[shapecore::kMostCornerFloats];
    roundPath(p, 0.1f, 0.2f, 0.4f, 0.3f, 0.04f, 6);
    const float rx = 0.04f * 9.f / 16.f;
    check("the corners begin and end on the sides", near2(p[0], 0.1f) && near2(p[1], 0.24f) && near2(p[10], 0.1f + rx) && near2(p[11], 0.2f) &&
          near2(p[12], 0.5f - rx) && near2(p[13], 0.2f) && near2(p[22], 0.5f) && near2(p[23], 0.24f) && near2(p[24], 0.5f) && near2(p[25], 0.46f) &&
          near2(p[36], 0.1f + rx) && near2(p[37], 0.5f) && near2(p[46], 0.1f) && near2(p[47], 0.46f));
    bool round = true;
    for (int i = 0; i < 6; ++i) {
        const float dx = (p[2 * i] - (0.1f + rx)) * 16.f / 9.f, dy = p[2 * i + 1] - 0.24f;
        round = round && near2(std::sqrt(dx * dx + dy * dy), 0.04f);
    }
    check("a corner is round on 16:9", round);

    roundPath(p, 0.f, 0.f, 0.4f, 0.1f, 5.f, 6);
    check("the radius stops at half the height", near2(p[1], 0.05f) && near2(p[10], 0.05f * 9.f / 16.f));
    roundPath(p, 0.f, 0.f, 0.09f, 0.8f, 5.f, 6);
    check("and at half the width", near2(p[10], 0.045f) && near2(p[1], 0.08f));
    check("no radius: the four corners", roundPath(p, 0.f, 0.f, 1.f, 1.f, 0.f, 2) == 8 && p[0] == 0.f && p[1] == 0.f && p[4] == 1.f && p[5] == 0.f && p[8] == 1.f && p[9] == 1.f);
    check("a radius below 0 or no number", roundPath(p, 0.f, 0.f, 1.f, 1.f, -1.f, 2) == 8 && p[1] == 0.f &&
          roundPath(p, 0.f, 0.f, 1.f, 1.f, std::numeric_limits<float>::quiet_NaN(), 2) == 8 && p[1] == 0.f);
    check("steps out of range", roundPath(p, 0.f, 0.f, 1.f, 1.f, 0.1f, 1) == 0 && roundPath(p, 0.f, 0.f, 1.f, 1.f, 0.1f, 99) == 64 && roundPath(nullptr, 0.f, 0.f, 1.f, 1.f, 0.1f, 6) == 0);

    float in[shapecore::kMostCornerFloats];
    const int outer = roundPath(p, 0.1f, 0.1f, 0.5f, 0.5f, 0.05f, 8), inner = roundPath(in, 0.11f, 0.12f, 0.48f, 0.46f, 0.04f, 8);
    bool pairs = outer == inner;
    for (int i = 0; i < outer; ++i) pairs = pairs && std::fabs(p[2 * i] - in[2 * i]) < 0.02f && std::fabs(p[2 * i + 1] - in[2 * i + 1]) < 0.03f;
    check("two outlines go together point by point", pairs);
}

void keys() {
    using winhelp::vkName;
    check("no key", vkName(0) == "none");
    check("no such key", vkName(-1) == "key -1" && vkName(1000) == "key 1000" && vkName(0xFF) == "key 255");
    check("a letter", vkName('G') == "G", vkName('G'));
    check("a function key", vkName(VK_F4) == "F4", vkName(VK_F4));
    // The pairs that share a scan code: the name must not be that of the number pad.
    const std::pair<int, int> twins[] = {{VK_LEFT, VK_NUMPAD4}, {VK_RIGHT, VK_NUMPAD6}, {VK_UP, VK_NUMPAD8}, {VK_DOWN, VK_NUMPAD2}, {VK_HOME, VK_NUMPAD7},
        {VK_END, VK_NUMPAD1}, {VK_PRIOR, VK_NUMPAD9}, {VK_NEXT, VK_NUMPAD3}, {VK_INSERT, VK_NUMPAD0}, {VK_DELETE, VK_DECIMAL}, {VK_DIVIDE, VK_OEM_2},
        {VK_PAUSE, VK_NUMLOCK}, {VK_DIVIDE, VK_MULTIPLY}, {VK_ADD, VK_SUBTRACT}, {VK_ADD, VK_OEM_PLUS}, {VK_SUBTRACT, VK_OEM_MINUS}};
    for (const auto& [one, two] : twins)
        check("told apart: " + vkName(one) + " / " + vkName(two), vkName(one) != vkName(two) && !vkName(one).empty() && vkName(one).rfind("key ", 0) != 0);
    // What the German layout says for Num * and Num /, tried on every layout: a name without its sign is none.
    const std::string lost = " (ZEHNERTASTATUR)";
    check("a name that lost its sign", winhelp::readableName(lost, VK_MULTIPLY) == "Num *" && winhelp::readableName(lost, VK_DIVIDE) == "Num /" &&
          winhelp::readableName(lost, 'G').empty());
    check("any other name stays Windows' own", winhelp::readableName("+ (ZEHNERTASTATUR)", VK_ADD) == "+ (ZEHNERTASTATUR)" && winhelp::readableName("", VK_ADD).empty());
    std::string blank;
    for (int vk = 1; vk <= 0xFF; ++vk)
        if (const std::string name = vkName(vk); name.empty() || name.front() == ' ' || name.back() == ' ') blank += " " + std::to_string(vk);
    check("no name begins or ends with a blank", blank.empty(), blank);
    // Windows answers for a media key with the letter on the same scan code (volume up: "B"). Only the key itself may be called so.
    std::string wrong;
    for (int vk = 1; vk <= 0xFF; ++vk)
        for (int plain = '0'; plain <= 'Z'; ++plain)
            if ((plain <= '9' || plain >= 'A') && vk != plain && vkName(vk) == vkName(plain)) wrong += " " + std::to_string(vk) + "=" + vkName(vk);
    check("no key has the name of a letter or a digit", wrong.empty(), wrong);
    for (int vk = VK_BROWSER_BACK; vk <= VK_LAUNCH_APP2; ++vk) {
        const std::string name = vkName(vk);  // a keyboard driver may know a real name; one sign alone is none
        check("a media key: " + name, name == "key " + std::to_string(vk) || name.size() > 2);
    }
    check("Print Screen has its name", vkName(VK_SNAPSHOT).rfind("key ", 0) != 0 && vkName(VK_SNAPSHOT) != vkName(VK_MULTIPLY), vkName(VK_SNAPSHOT));
}

int somewhere() { return 7; }  // a place in this program

void places() {
    using winhelp::placeInCode;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    char wanted[40];
    std::snprintf(wanted, sizeof wanted, "game+0x%llX", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(&somewhere) - base));
    check("the program itself", placeInCode(reinterpret_cast<const void*>(&somewhere)) == wanted, placeInCode(reinterpret_cast<const void*>(&somewhere)));
    const HMODULE system = GetModuleHandleW(L"kernel32.dll");
    const std::string there = placeInCode(reinterpret_cast<const char*>(system) + 0x1A2B);
    check("a module by its file name, capital hex", _strnicmp(there.c_str(), "kernel32.dll", 12) == 0 && there.size() == 19 && there.substr(12) == "+0x1A2B", there);
    const int local = 0;
    check("no module", placeInCode(&local) == "?" && placeInCode(nullptr) == "?");
}

std::wstring pasted(HWND window) {
    std::wstring out;
    if (!OpenClipboard(window)) return L"(closed)";
    if (const HANDLE data = GetClipboardData(CF_UNICODETEXT)) out = static_cast<const wchar_t*>(GlobalLock(data)), GlobalUnlock(data);
    CloseClipboard();
    return out;
}
void clipboard() {
    using winhelp::copyToClipboard;
    const HWINSTA own = CreateWindowStationW(nullptr, 0, GENERIC_ALL, nullptr);
    const HDESK desk = own && SetProcessWindowStation(own) ? CreateDesktopW(L"helperstest", nullptr, nullptr, 0, GENERIC_ALL, nullptr) : nullptr;
    const HWND window = desk && SetThreadDesktop(desk) ? CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr) : nullptr;
    if (!window) {
        std::puts("note  no window station of our own here: the clipboard was not tried");
        return;
    }
    check("a text into the clipboard", copyToClipboard(window, "Menü € 😀") && pasted(window) == L"Men\u00FC \u20AC \xD83D\xDE00");
    const DWORD before = GetClipboardSequenceNumber();
    check("no UTF-8: refused", !copyToClipboard(window, "a\xC3"));
    check("and what was there stays", GetClipboardSequenceNumber() == before && pasted(window) == L"Men\u00FC \u20AC \xD83D\xDE00");
    check("an empty text", copyToClipboard(window, "") && pasted(window).empty());
    copyToClipboard(window, "kept");
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr), done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread other([&] {  // another thread holds it
        SetThreadDesktop(desk);
        const HWND its = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
        const BOOL got = OpenClipboard(its);
        SetEvent(ready);
        WaitForSingleObject(done, 5000);
        if (got) CloseClipboard();
        DestroyWindow(its);
    });
    WaitForSingleObject(ready, 5000);
    const bool refused = !copyToClipboard(window, "too late");
    SetEvent(done);
    other.join();
    check("held by somebody else: refused, nothing changed", refused && pasted(window) == L"kept");
    CloseHandle(ready);
    CloseHandle(done);
    DestroyWindow(window);
}

}  // namespace

int main() {
    files();
    hugeFile();
    colours();
    corners();
    keys();
    places();
    clipboard();
    return vtest::finish("helperstest");
}
