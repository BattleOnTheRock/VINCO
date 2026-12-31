// The files of a mod's folder (SPEC 2.3, 2.9, 5.8).
#include "inside.h"
#include "foreign_luau.h"
#include "foreign_scripts.h"

#include <windows.h>

#include "../file_core.h"

namespace lh {
namespace {

struct Handle {
    HANDLE it;
    ~Handle() { if (it != INVALID_HANDLE_VALUE) CloseHandle(it); }
    explicit operator bool() const { return it != INVALID_HANDLE_VALUE; }
};

bool endsWith(const std::wstring& name, const wchar_t* end) {
    const size_t n = wcslen(end);
    return name.size() > n && !_wcsicmp(name.c_str() + name.size() - n, end);
}
std::wstring folderOf(const std::wstring& path) { return path.substr(0, path.find_last_of(L'\\')); }

// Files that count for live reload: every .lua but the tests, every .luau, and the manifest of the mod itself.
struct Seen { std::wstring path; uint64_t time, size; };
void lookThrough(const std::wstring& dir, const std::wstring& below, int deep, std::vector<Seen>* files) {
    WIN32_FIND_DATAW f;
    const HANDLE walk = FindFirstFileExW((dir + L"\\" + below + L"*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (walk == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = f.cFileName;
        if (name[0] == L'.') continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (deep < 4 && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) lookThrough(dir, below + name + L"\\", deep + 1, files);
            continue;
        }
        const bool code = (endsWith(name, L".lua") && _wcsicmp(name.c_str(), L"test.lua")) || endsWith(name, L".luau");
        if (!code && (deep || _wcsicmp(name.c_str(), L"manifest.ini"))) continue;
        if (files->size() < 500)
            files->push_back({below + name, static_cast<uint64_t>(f.ftLastWriteTime.dwHighDateTime) << 32 | f.ftLastWriteTime.dwLowDateTime,
                              static_cast<uint64_t>(f.nFileSizeHigh) << 32 | f.nFileSizeLow});
    } while (files->size() < 500 && FindNextFileW(walk, &f));
    FindClose(walk);
}

}  // namespace

Reading readWhole(const std::wstring& path, std::string* text) {
    text->clear();
    if (filecore::Behind* const behind = filecore::g_behind; behind && behind->waits(path, *text)) return Reading::done;  // on its way to the disk
    // Others may read, write, rename and delete meanwhile: the host holds up nobody.
    const Handle file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file) {
        const DWORD why = GetLastError();
        if (why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND) return Reading::notThere;
        const DWORD kind = GetFileAttributesW(path.c_str());
        return kind != INVALID_FILE_ATTRIBUTES && (kind & FILE_ATTRIBUTE_DIRECTORY) ? Reading::notThere : Reading::held;  // anything else: rather too late than lost
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file.it, &size)) return Reading::held;
    if (size.QuadPart > static_cast<LONGLONG>(kFileMost)) return Reading::tooBig;
    text->resize(static_cast<size_t>(size.QuadPart));
    for (size_t at = 0; at < text->size();) {
        DWORD got = 0;
        if (!ReadFile(file.it, &(*text)[at], static_cast<DWORD>(text->size() - at), &got, nullptr)) return text->clear(), Reading::held;
        if (!got) text->resize(at);  // it became shorter
        at += got;
    }
    return Reading::done;
}

bool writeWhole(const std::wstring& path, const std::string& text) {
    // In the menu a thread does it: this runs in the game's script thread, and every mod that stores something would hold up all scripts of
    // the game until the disk has it.
    if (filecore::Behind* const behind = filecore::g_behind) return behind->write(path, text);
    // Somebody holds the file: known here, before the whole text is written and flushed for nothing.
    if (const Handle old{CreateFileW(path.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        !old && GetLastError() == ERROR_SHARING_VIOLATION)
        return false;
    const std::wstring part = path + L".part";
    bool good = false;
    {
        const Handle file{CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
        if (!file) return false;
        good = true;
        for (size_t at = 0; good && at < text.size();) {
            DWORD put = 0;
            good = WriteFile(file.it, text.data() + at, static_cast<DWORD>(std::min<size_t>(text.size() - at, 1u << 20)), &put, nullptr) && put;
            at += put;
        }
        good = good && FlushFileBuffers(file.it);
    }
    good = good && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!good) DeleteFileW(part.c_str());
    return good;
}

namespace {

// Windows opens one of its devices under these names in every folder, whatever ending follows and in any capitals: "nul", "COM3.lua".
bool deviceOfWindows(const std::string& name) {
    static constexpr struct { const char* stem; bool numbered; } kDevices[] = {{"con", false}, {"prn", false}, {"aux", false}, {"nul", false}, {"com", true}, {"lpt", true}};
    const size_t stem = std::min(name.find('.'), name.size());
    return std::any_of(std::begin(kDevices), std::end(kDevices), [&](const auto& device) {
        if (stem != (device.numbered ? 4u : 3u) || _strnicmp(name.c_str(), device.stem, 3)) return false;
        return !device.numbered || (name[3] >= '1' && name[3] <= '9');
    });
}

}  // namespace

bool plainName(const std::string& name) {
    if (name.size() > 64) return false;
    char before = '.';  // so that a dot in front is one dot too many, and a name without a letter none
    for (const char c : name) {
        if (c == '.' ? before == '.' : !letterOrDigit(c) && c != '-' && c != '_') return false;
        before = c;
    }
    return before != '.' && !deviceOfWindows(name);  // Windows drops a dot at the end
}

// Reading may go into folders of the mod ("parts/needs/main.lua", 2026-12-21): each step is a plain name, so never out of it.
std::wstring readPathIn(lua_State* L, int i) {
    size_t length = 0;
    const char* text = textArg(L, i, &length);
    const std::string path(text, length);
    std::wstring out = modIn(L).dir;
    size_t steps = 0;
    for (size_t at = 0; at <= path.size();) {
        const size_t slash = std::min(path.find('/', at), path.size());
        const std::string step = path.substr(at, slash - at);
        if (!plainName(step) || ++steps > 4) refuse(L, "\"%s\" is not a file in the mod's folder (letters, digits, - _ . only; folders with /)", path.c_str());
        out += L"\\" + toWide(step);
        at = slash + 1;
    }
    return out;
}

// Times and sizes only, in the order of the paths, so that two changes cannot cancel each other out.
namespace {

uint64_t stampOf(std::vector<Seen>& files, uint64_t sum = 0xCBF29CE484222325ull) {  // 0: there are none
    if (files.empty()) return 0;
    std::sort(files.begin(), files.end(), [](const Seen& a, const Seen& b) { return a.path < b.path; });
    const auto mix = [&sum](uint64_t v) {
        sum = (sum ^ v) * 0x9E3779B97F4A7C15ull;
        sum ^= sum >> 32;
    };
    for (const Seen& f : files) {
        for (const wchar_t c : f.path) mix(c);
        mix(f.time), mix(f.size);
    }
    return sum ? sum : 1;
}
uint64_t ownFiles(const std::wstring& dir, std::vector<Seen>* files) {  // of the mod itself, and their stamp
    if (foreign::single(dir)) return files->push_back({L"main.lua", 0, 0}), foreign::stampOf(dir);
    return lookThrough(dir, L"", 0, files), stampOf(*files);
}
// What the mod may bring in out of scripts\lib (require, foreign_scripts.cpp): all of it, as soon as its own code calls require, and nothing
// before. Its code is only read again when it has changed: the live reload asks all the time. own: the files of the mod, stamp: of these.
std::vector<Seen> sharedFiles(const std::wstring& dir, const std::vector<Seen>& own, uint64_t stamp) {
    std::vector<Seen> out;
    const bool alone = foreign::single(dir);
    const std::wstring lib = folderOf(alone ? foreign::mainFile(dir) : dir) + L"\\lib";
    const DWORD there = GetFileAttributesW(lib.c_str());
    if (there == INVALID_FILE_ATTRIBUTES || !(there & FILE_ATTRIBUTE_DIRECTORY) || !stamp || !_wcsicmp(lib.c_str(), dir.c_str())) return out;
    struct Asks { uint64_t stamp = 0; bool yes = false; };
    static std::map<std::wstring, Asks> known;
    Asks& asks = known[dir];
    if (asks.stamp != stamp) {
        asks = {stamp, false};
        for (const Seen& f : own) {
            std::string text;
            const Reading got = readWhole(alone ? foreign::mainFile(dir) : dir + L"\\" + f.path, &text);
            if (got == Reading::held) asks.stamp = 0;  // not known yet: it is read again
            if (got == Reading::done && text.find("require") != std::string::npos && foreign::callsWord(text, "require")) { asks.yes = true; break; }
        }
    }
    if (asks.yes) lookThrough(lib, L"", 0, &out);
    out.erase(std::remove_if(out.begin(), out.end(), [](const Seen& f) { return !_wcsicmp(f.path.c_str(), L"manifest.ini"); }), out.end());
    for (Seen& f : out) f.path = (alone ? L"..\\..\\lib\\" : L"..\\lib\\") + f.path;
    return out;
}

}  // namespace

uint64_t fileStamp(const std::wstring& dir) {
    std::vector<Seen> files;
    const uint64_t own = ownFiles(dir, &files);
    std::vector<Seen> shared = sharedFiles(dir, files, own);
    return shared.empty() ? own : stampOf(shared, own);
}

std::vector<std::wstring> codeFiles(const std::wstring& dir) {
    std::vector<Seen> files;
    const uint64_t own = ownFiles(dir, &files);
    std::vector<std::wstring> out;
    for (const Seen& f : sharedFiles(dir, files, own)) out.push_back(f.path);
    for (const Seen& f : files) out.push_back(f.path);
    std::sort(out.begin(), out.end());
    return out;
}

std::wstring toWide(const std::string& utf8) {
    const int from = static_cast<int>(utf8.size());
    std::wstring out(static_cast<size_t>(std::max(0, MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), from, nullptr, 0))), L'\0');
    if (!out.empty()) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), from, &out[0], static_cast<int>(out.size()));
    return out;
}
std::string toUtf8(const std::wstring& wide) {
    const int from = static_cast<int>(wide.size());
    std::string out(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_UTF8, 0, wide.data(), from, nullptr, 0, nullptr, nullptr))), '\0');
    if (!out.empty()) WideCharToMultiByte(CP_UTF8, 0, wide.data(), from, &out[0], static_cast<int>(out.size()), nullptr, nullptr);
    return out;
}

}  // namespace lh
