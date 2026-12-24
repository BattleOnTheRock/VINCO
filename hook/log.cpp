// Every line goes out with one WriteFile of its own, so a crash loses nothing. No file of the C runtime and no heap: the crash report
// writes through here, too.
#include "log.h"

#include "inner.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace vinco {
namespace {

constexpr size_t kBuffer = 4096;      // on the stack; the longest line seen in 139,303 had 1,501 letters
constexpr ULONGLONG kLockWait = 250;  // ms: whoever holds the lock longer has died with it
constexpr size_t kMostName = 127;

std::atomic<HANDLE> g_file{nullptr};
SRWLOCK g_lock = SRWLOCK_INIT;
std::atomic<bool> g_lockDead{false};  // somebody has waited in vain: nobody waits any more until the lock has been taken once more
INIT_ONCE g_stampOnce = INIT_ONCE_STATIC_INIT;
char g_profile[1024];  // the player's folder in UTF-8 with / between its parts, "C:/Users/Ann"; set before the file is open. Empty: not known
size_t g_ownerSize = 0;  // of its last part
wchar_t g_stamp[32];  // YYYY-MM-DD_hh-mm-ss: tools/log_evidence.py reads it from the names

const wchar_t* stamp(const SYSTEMTIME* loaded = nullptr) {
    InitOnceExecuteOnce(&g_stampOnce, [](PINIT_ONCE, void* given, void**) -> BOOL {
        SYSTEMTIME t;
        if (given) t = *static_cast<const SYSTEMTIME*>(given);
        else GetLocalTime(&t);
        swprintf_s(g_stamp, L"%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        return TRUE;
    }, const_cast<SYSTEMTIME*>(loaded), nullptr);
    return g_stamp;
}

bool takeLock() {
    const ULONGLONG end = GetTickCount64() + kLockWait;
    for (int tries = 0; !TryAcquireSRWLockExclusive(&g_lock); ++tries) {
        if (g_lockDead.load(std::memory_order_relaxed)) return false;  // the system still puts single writes one behind the other
        if (tries < 50) {
            YieldProcessor();
            continue;
        }
        if (GetTickCount64() >= end) g_lockDead.store(true, std::memory_order_relaxed);
        else Sleep(tries < 100 ? 0 : 1);
    }
    if (g_lockDead.load(std::memory_order_relaxed)) g_lockDead.store(false, std::memory_order_relaxed);
    return true;
}

void put(HANDLE file, const char* bytes, size_t count) {
    DWORD done = 0;
    WriteFile(file, bytes, static_cast<DWORD>(count), &done, nullptr);
}

// Players attach the log to public reports, and a path below their own folder holds their name. So no line has it: <user> stands there.
// This is the one place all lines come through, those of the menu and of mods, too. No memory is taken, as everywhere here.
bool parts(char c) { return c == '\\' || c == '/'; }
bool letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
char small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

// What stands behind `words` when the text at `at` begins with them: capitals do not count, and a / is one or more of \ and /. Else null.
const char* behind(const char* at, const char* end, const char* words) {
    for (; *words; ++words) {
        if (at == end) return nullptr;
        if (*words == '/') {
            if (!parts(*at)) return nullptr;
            while (at < end && parts(*at)) ++at;
        } else if (small(*at++) != small(*words)) {
            return nullptr;
        }
    }
    return at;
}

struct Owner {
    const char *from, *to;
};
// The first name of an owner in the text; at its end when there is none. A name may have blanks in it, so it ends at the next \ or / or at a
// letter that no name can have: rather too much is taken out than a half name left in.
Owner ownerIn(const char* text, const char* end) {
    for (const char* at = text; at < end; ++at) {
        const char* from = nullptr;
        const bool drive = *at == ':' && at > text && letter(at[-1]) && (at - 1 == text || !letter(at[-2]));  // "C:" and not "https:"
        if (drive)  // the last two: Linux, seen through a drive of Wine
            for (const char* place : {":/users/", ":/home/", ":/run/media/"})
                if ((from = behind(at, end, place)) != nullptr) break;
        if (!from && g_profile[0] && (from = behind(at, end, g_profile)) != nullptr) return {from - g_ownerSize, from};  // a folder somewhere else
        if (!from) continue;
        const char* to = from;
        while (to < end && !parts(*to) && !std::strchr("\":<>|?*", *to)) ++to;
        if (to > from) return {from, to};
    }
    return {end, end};
}

void learnOwner() {
    wchar_t folder[512];
    const DWORD length = GetEnvironmentVariableW(L"USERPROFILE", folder, static_cast<DWORD>(std::size(folder)));
    if (!length || length >= std::size(folder)) return;
    PlainText out(g_profile, sizeof g_profile);
    size_t last = 0;
    std::string text = utf8Of(std::wstring_view(folder, length));
    while (!text.empty() && parts(text.back())) text.pop_back();
    for (size_t i = 0; i < text.size(); ++i) {
        if (!parts(text[i])) out.add(text[i]);
        else if (!i || !parts(text[i - 1])) out.add('/'), last = out.size();
    }
    g_ownerSize = out.size() - last;
    if (!last || !g_ownerSize) g_profile[0] = 0;  // a drive or a bare word is nobody's folder
}

void writeLine(HANDLE file, const SYSTEMTIME& now, const char* text, const char* end) {
    char line[kBuffer];
    PlainText head(line, sizeof line);
    head.add('[').number(now.wHour, 2).add(':').number(now.wMinute, 2).add(':').number(now.wSecond, 2).add('.').number(now.wMilliseconds, 3).add("] ");
    size_t used = head.size();
    const auto add = [&](const char* from, size_t length) {
        for (;;) {  // once, but for a line that is longer than the buffer
            const size_t part = std::min(length, sizeof line - used);
            std::memcpy(line + used, from, part);
            used += part, from += part, length -= part;
            if (!length) return;
            put(file, line, used);
            used = 0;
        }
    };
    while (text < end) {
        const Owner owner = ownerIn(text, end);
        add(text, static_cast<size_t>(owner.from - text));
        if (owner.from < owner.to) add("<user>", 6);
        text = owner.to;
    }
    add("\r\n", 2);
    put(file, line, used);
}

void writeText(const char* text, size_t length) {
    const HANDLE file = g_file.load(std::memory_order_acquire);
    if (!file) return;
    SYSTEMTIME now;
    GetLocalTime(&now);
    const char* const end = text + length;
    bool locked = false;
    __try {  // a script that calls itself without end may run out of stack in here. The hook catches that and goes on
        locked = takeLock();
        do {
            const void* found = std::memchr(text, '\n', static_cast<size_t>(end - text));
            const char* const stop = found ? static_cast<const char*>(found) : end;
            writeLine(file, now, text, stop > text && stop[-1] == '\r' ? stop - 1 : stop);
            text = stop < end ? stop + 1 : end;
        } while (text < end);
    } __finally {
        if (locked) ReleaseSRWLockExclusive(&g_lock);
    }
}

bool makeFolder(const std::wstring& path) {
    const auto made = [&] { return CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS; };
    if (made()) return true;
    const DWORD why = GetLastError();
    const size_t cut = path.find_last_of(L"\\/");
    return why == ERROR_PATH_NOT_FOUND && cut != std::wstring::npos && cut >= 3 && makeFolder(path.substr(0, cut)) && made();
}

}  // namespace

bool openLog(const SYSTEMTIME* loaded) {
    if (g_file.load()) return true;
    stamp(loaded);
    const std::wstring path = runFile("VINCOHook");
    if (path.empty()) return false;
    // Only ever added to: a second copy of the hook, started within the same second, writes into the same file.
    const HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    learnOwner();
    g_file.store(file, std::memory_order_release);
    return true;
}

void say(_Printf_format_string_ const char* format, ...) {
    if (!g_file.load(std::memory_order_acquire)) return;
    char text[kBuffer];
    va_list values, again;
    va_start(values, format);
    va_copy(again, values);
    const int need = std::vsnprintf(text, sizeof text, format, values);
    if (need < 0) {  // a value that cannot be written: better the bare line than none
        writeText(format, std::strlen(format));
    } else if (static_cast<size_t>(need) < sizeof text) {
        writeText(text, static_cast<size_t>(need));
    } else {  // pages of its own instead of the heap
        const size_t bytes = static_cast<size_t>(need) + 1;
        char* const all = static_cast<char*>(VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (all) std::vsnprintf(all, bytes, format, again);
        writeText(all ? all : text, all ? bytes - 1 : sizeof text - 1);
        if (all) VirtualFree(all, 0, MEM_RELEASE);
    }
    va_end(again);
    va_end(values);
}

void sayText(const char* utf8) {
    if (utf8) writeText(utf8, std::strlen(utf8));
}

std::wstring runFile(const char* baseName) {
    if (!baseName || !*baseName) return {};
    for (const char* c = baseName; *c; ++c)
        if (static_cast<unsigned char>(*c) < 0x20 || std::strchr("\\/:*?\"<>|", *c)) return {};
    wchar_t name[kMostName + 1];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, baseName, -1, name, static_cast<int>(std::size(name)))) return {};
    if (logFolder().empty()) return {};
    makeFolder(logFolder());
    return logFolder() + L"\\" + name + L"_" + stamp() + L".log";
}

uint32_t logPath(const char* baseName, char* out, uint32_t size) {
    const std::wstring path = runFile(baseName);
    return path.empty() ? 0 : giveText(utf8Of(path), out, size);
}

void test::holdLogLock() { AcquireSRWLockExclusive(&g_lock); }
void test::giveLogLock() { ReleaseSRWLockExclusive(&g_lock); }
bool test::logLockIsFree() { return TryAcquireSRWLockExclusive(&g_lock) && (ReleaseSRWLockExclusive(&g_lock), true); }

}  // namespace vinco
