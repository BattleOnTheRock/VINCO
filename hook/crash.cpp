// Written while everything may be broken: a buffer that is there from the start, no memory, no C runtime, no lock that is waited for long.
#include "crash.h"

#include <winternl.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <iterator>
#include <string>

#include "detour.h"
#include "inner.h"
#include "log.h"

namespace vinco {
namespace {

constexpr DWORD kWaitForReport = 3000;  // ms

LONG WINAPI filter(EXCEPTION_POINTERS* e);

LPTOP_LEVEL_EXCEPTION_FILTER g_first = nullptr;               // the filter that was there before ours
std::atomic<LPTOP_LEVEL_EXCEPTION_FILTER> g_next{nullptr};    // the one to call after ours
std::atomic<bool> g_armed{false};
uint32_t g_hookVersion = 0;
wchar_t g_path[1024];             // of the report; set before g_armed
const wchar_t* g_name = L"";       // the file name in it
std::atomic<bool> g_begun{false};  // only the first crash is written
std::atomic<bool> g_written{false};
thread_local int t_inside = 0;     // how often this thread is in our filter now

// ---- the file -----------------------------------------------------------------------------------------------------------------------------
// CreateFileW takes memory from the heap to turn the path into the one the system wants. A damaged heap is what many crashes are about, so
// that part is done while the report is armed, and in the crash the system is asked directly.

using OpenFn = decltype(&NtCreateFile);
OpenFn g_open = nullptr;  // null: CreateFileW after all
wchar_t g_systemPath[1100];
UNICODE_STRING g_systemName{};

template <class F>
F fromNtdll(const char* name) {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(ntdll, name))) : nullptr;
}

void prepareFile() {
    const auto open = fromNtdll<OpenFn>("NtCreateFile");
    const auto convert = fromNtdll<BOOLEAN(NTAPI*)(const wchar_t*, UNICODE_STRING*, wchar_t**, void*)>("RtlDosPathNameToNtPathName_U");
    const auto release = fromNtdll<void(NTAPI*)(UNICODE_STRING*)>("RtlFreeUnicodeString");
    UNICODE_STRING name{};
    if (!open || !convert || !release || !convert(g_path, &name, nullptr, nullptr)) return;
    if (name.Length && name.Length <= sizeof g_systemPath) {
        std::memcpy(g_systemPath, name.Buffer, name.Length);
        g_systemName = {name.Length, name.Length, g_systemPath};
        g_open = open;
    }
    release(&name);
}

HANDLE openReport() {
    if (!g_open) return CreateFileW(g_path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    OBJECT_ATTRIBUTES what;
    InitializeObjectAttributes(&what, &g_systemName, OBJ_CASE_INSENSITIVE, nullptr, nullptr);
    IO_STATUS_BLOCK status;
    HANDLE file = INVALID_HANDLE_VALUE;
    const NTSTATUS answer = g_open(&file, FILE_GENERIC_WRITE, &what, &status, nullptr, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF,
                                   FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, nullptr, 0);
    return answer >= 0 ? file : INVALID_HANDLE_VALUE;
}

// ---- what a plugin is doing ------------------------------------------------------------------------------------------------------------
// Each text is written whole into the next place and shown after that, so a reader never sees half of one.

constexpr size_t kDoing = 256, kPlaces = 16;
char g_doing[kPlaces][kDoing];  // the first one stays empty
std::atomic<uint32_t> g_places{0};
std::atomic<const char*> g_shown{g_doing[0]};

// ---- the detours, as text that can be read at any moment -----------------------------------------------------------------------------------

char g_detours[2][1024];
std::atomic<int> g_detoursShown{0};

void noteDetours() {
    const int next = 1 - g_detoursShown.load(std::memory_order_relaxed);
    PlainText(g_detours[next], sizeof g_detours[next]).add(detourSummary(detours().list()).c_str());
    g_detoursShown.store(next, std::memory_order_release);
}

// ---- the report --------------------------------------------------------------------------------------------------------------------------------

struct Crash {
    const EXCEPTION_RECORD* record;
    const CONTEXT* context;
    DWORD thread;
};

// Where code lies, out of the headers of all modules. The numbers on the stack are compared with that. Windows is not asked about them one by
// one: many are pointers into the game's memory, and for each such question it walks over all pages of the same kind (26 ms for 2 GB).
struct Code {
    uint64_t from, to;
    const uint8_t* module;
};
Code g_code[2048];
size_t g_codes = 0;

void addCodeOf(const uint8_t* module) {
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    if (!readMemory(module, &dos, sizeof dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0) return;
    if (!readMemory(module + dos.e_lfanew, &nt, sizeof nt) || nt.Signature != IMAGE_NT_SIGNATURE) return;
    IMAGE_SECTION_HEADER sections[24];
    const size_t count = std::min<size_t>(nt.FileHeader.NumberOfSections, std::size(sections));
    const uint8_t* const list = module + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
    if (!readMemory(list, sections, count * sizeof *sections)) return;
    for (size_t i = 0; i < count && g_codes < std::size(g_code); ++i) {
        const uint64_t from = reinterpret_cast<uintptr_t>(module) + sections[i].VirtualAddress;
        if (sections[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) g_code[g_codes++] = {from, from + sections[i].Misc.VirtualSize, module};
    }
}

void findCode() {
    g_codes = 0;
    if (gameBase()) addCodeOf(gameBase());  // first, because most of the addresses are its own
    static HMODULE modules[1024];
    DWORD bytes = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes)) return;  // reads the loader's list without its lock
    for (size_t i = 0; i < std::min<size_t>(bytes / sizeof(HMODULE), std::size(modules)); ++i) {
        const auto* const module = reinterpret_cast<const uint8_t*>(modules[i]);
        if (module != gameBase()) addCodeOf(module);
    }
}

const Code* codeAt(uint64_t address) {
    for (size_t i = 0; i < g_codes; ++i)
        if (address >= g_code[i].from && address < g_code[i].to) return &g_code[i];
    return nullptr;
}

// The return addresses are among the numbers on the stack; what else looks like code is shown, too.
void tellStack(uint64_t stack, PlainText& out) {
    constexpr int kMost = 16, kLook = 128;
    int found = 0;
    findCode();
    for (int block = 0; block < kLook && found < kMost; ++block) {
        uint64_t numbers[16];
        if (!readMemory(reinterpret_cast<const void*>(stack + static_cast<uint64_t>(block) * sizeof numbers), numbers, sizeof numbers)) {
            out.add("  (the stack ends here)\r\n");
            return;
        }
        for (const uint64_t n : numbers) {
            const Code* const code = found < kMost ? codeAt(n) : nullptr;
            if (!code) continue;
            out.add("  ");
            const auto* const at = reinterpret_cast<const void*>(n);
            code->module == gameBase() ? placeOf(at, out) : placeInFile(code->module, at, out);
            out.add("\r\n");
            ++found;
        }
    }
}

void tellVersion(uint32_t v, PlainText& out) { out.number(v >> 16).add('.').number(v >> 8 & 0xFF).add('.').number(v & 0xFF); }

// In two parts: another thread may crash meanwhile, and the layer ends the game then. What matters most is in the file before the stack is
// looked at.
void writeReport(const Crash& crash) {
    static char text[6144];
    PlainText out(text, sizeof text);
    SYSTEMTIME t;
    GetLocalTime(&t);
    out.add("VINCO crash report\r\nTime: ").number(t.wYear, 4).add('-').number(t.wMonth, 2).add('-').number(t.wDay, 2).add(' ');
    out.number(t.wHour, 2).add(':').number(t.wMinute, 2).add(':').number(t.wSecond, 2).add("\r\nVINCOHook ");
    tellVersion(g_hookVersion, out);
    out.add(", game build ").number(gameBuild()).add(knownBuild() ? " (1.0.2.1)\r\n" : " (unknown)\r\n");

    static char event[512];
    PlainText what(event, sizeof event);
    if (crash.record) tellFault(faultOf(*crash.record), what);
    else what.add("nothing is known about it");
    out.add("Exception: ").add(event).add("\r\nThread: ").number(crash.thread);
    out.add(crash.thread == tickThread() ? ", the game's script thread in our tick (menu and mods run here)\r\n" : ", another thread than the menu and mods\r\n");
    out.add("Native running: ");
    if (const uint64_t id = runningNative()) {
        const NativeLine* line = nativeLine(id);
        out.add("0x").hex(id, 16).add(' ').add(line ? line->name : "(not in our list)");
    } else {
        out.add("none");
    }
    out.add("\r\nLast action: ").add(*doing() ? doing() : "-").add("\r\nDetours: ").add(g_detours[g_detoursShown.load(std::memory_order_acquire)]).add("\r\n");
    const CONTEXT* const c = crash.context;
    if (c) out.add("Registers: rip 0x").hex(c->Rip).add(" rsp 0x").hex(c->Rsp).add(" rcx 0x").hex(c->Rcx).add(" rdx 0x").hex(c->Rdx).add("\r\n");

    const HANDLE file = openReport();
    size_t written = 0;
    const auto writeOn = [&] {  // what has come to the text since the last time
        const DWORD bytes = static_cast<DWORD>(out.size() - written);
        DWORD done = 0;
        const bool good = file != INVALID_HANDLE_VALUE && WriteFile(file, text + written, bytes, &done, nullptr) && done == bytes;
        written = out.size();
        return good;
    };
    const bool good = writeOn();
    static char line[768];
    PlainText(line, sizeof line).add("CRASH ").add(event).add(good ? ", report: " : ", the report could not be written: ").add(g_name);
    sayText(line);
    if (file == INVALID_HANDLE_VALUE) return;

    if (c) {
        out.add("Code addresses on the stack, the newest first:\r\n");
        tellStack(c->Rsp, out);
    }
    out.add("Please attach this file and the logs of the same time to a bug report.\r\n");
    writeOn();
    FlushFileBuffers(file);
    CloseHandle(file);
}

DWORD WINAPI writeGuarded(void* crash) {
    __try {
        writeReport(*static_cast<const Crash*>(crash));
    } __except (EXCEPTION_EXECUTE_HANDLER) {  // broken so badly that this fails, too: the layer's own report is left
    }
    g_written.store(true, std::memory_order_release);
    return 0;
}

void writeOnce(EXCEPTION_POINTERS* e) {
    if (!g_armed.load(std::memory_order_acquire)) return;
    if (g_begun.exchange(true)) {  // another thread is at it: the layer may end the game as soon as we return
        for (DWORD waited = 0; !g_written.load(std::memory_order_acquire) && waited < kWaitForReport; waited += 10) Sleep(10);
        return;
    }
    static Crash crash;
    crash = {e ? e->ExceptionRecord : nullptr, e ? e->ContextRecord : nullptr, GetCurrentThreadId()};
    if (crash.record && crash.record->ExceptionCode == static_cast<DWORD>(EXCEPTION_STACK_OVERFLOW)) {
        // What is left of the stack is not enough for a report.
        if (const HANDLE other = CreateThread(nullptr, 0, writeGuarded, &crash, 0, nullptr)) {
            WaitForSingleObject(other, kWaitForReport);
            CloseHandle(other);
            return;
        }
    }
    writeGuarded(&crash);
}

LONG WINAPI filter(EXCEPTION_POINTERS* e) {
    // A filter that was put over ours and kept ours as its next one calls us a second time: then the one from before both is next.
    if (t_inside > 1) return EXCEPTION_CONTINUE_SEARCH;
    if (!t_inside) writeOnce(e);
    const LPTOP_LEVEL_EXCEPTION_FILTER next = t_inside ? g_first : g_next.load();
    ++t_inside;
    const LONG answer = next ? next(e) : EXCEPTION_CONTINUE_SEARCH;
    --t_inside;
    return answer;
}

bool arm() {
    static bool failed = false;  // said once
    if (failed) return false;
    const std::wstring path = runFile("VINCO_crash");
    failed = path.empty() || path.size() >= std::size(g_path);
    if (failed) return say("crash report: off, there is no folder for it"), false;
    wcscpy_s(g_path, path.c_str());
    g_name = wcsrchr(g_path, L'\\') + 1;
    prepareFile();
    if (const VincoHook* table = hookTable()) g_hookVersion = table->hookVersion;
    g_next = g_first = SetUnhandledExceptionFilter(&filter);
    g_armed.store(true, std::memory_order_release);
    say("crash report: armed, it is written only if the game crashes");
    return true;
}

void takeBack() {
    noteDetours();
    const LPTOP_LEVEL_EXCEPTION_FILTER before = SetUnhandledExceptionFilter(&filter);
    if (before == &filter) return;
    g_next = before;
    static int told = 0;
    if (told < 5) ++told, say("crash report: another filter had taken the place of ours. Ours is back, that one is called after it");
}

}  // namespace

void keepCrashFilter() {
    // The start calls it, too, and the first tick may already be running: who comes second has nothing to do.
    static SRWLOCK busy = SRWLOCK_INIT;
    if (!TryAcquireSRWLockExclusive(&busy)) return;
    if (g_armed.load() || arm()) takeBack();
    ReleaseSRWLockExclusive(&busy);
}

void setDoing(const char* utf8) {
    if (!utf8 || !*utf8) {
        g_shown.store(g_doing[0], std::memory_order_release);
        return;
    }
    char* const to = g_doing[1 + g_places.fetch_add(1, std::memory_order_relaxed) % (kPlaces - 1)];
    size_t length = strnlen(utf8, kDoing);
    if (length == kDoing)  // cut before a letter, not inside one
        for (--length; length && (static_cast<uint8_t>(utf8[length]) & 0xC0) == 0x80;) --length;
    std::memcpy(to, utf8, length);
    to[length] = 0;
    g_shown.store(to, std::memory_order_release);
}

const char* doing() { return g_shown.load(std::memory_order_acquire); }

uint32_t lastCrash(char* out, uint32_t size) {
    constexpr wchar_t kStart[] = L"VINCO_crash_", kEnd[] = L".log";
    const std::wstring& folder = logFolder();
    if (folder.empty()) return 0;
    WIN32_FIND_DATAW file;
    const HANDLE search = FindFirstFileW((folder + L"\\" + kStart + L"*" + kEnd).c_str(), &file);
    if (search == INVALID_HANDLE_VALUE) return 0;
    std::wstring best;
    FILETIME when{};
    do {
        const std::wstring name = file.cFileName;  // the search also finds names whose short form fits
        const bool fits = name.size() > 16 && _wcsnicmp(name.c_str(), kStart, 12) == 0 && _wcsicmp(name.c_str() + name.size() - 4, kEnd) == 0;
        if (!fits || (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name == g_name) continue;
        if (best.empty() || CompareFileTime(&file.ftLastWriteTime, &when) > 0) best = name, when = file.ftLastWriteTime;
    } while (FindNextFileW(search, &file));
    FindClose(search);
    if (best.empty()) return 0;
    const HANDLE report = CreateFileW((folder + L"\\" + best).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                      OPEN_EXISTING, 0, nullptr);
    if (report == INVALID_HANDLE_VALUE) return 0;
    std::string text(8192, '\0');
    DWORD done = 0;
    if (!ReadFile(report, text.data(), static_cast<DWORD>(text.size()), &done, nullptr)) done = 0;
    CloseHandle(report);
    text.resize(done);
    // VINCO\logs\ and the name, not the whole path: people paste this into public reports, and the whole one holds their Windows name.
    const size_t last = folder.find_last_of(L'\\'), start = last == std::wstring::npos || !last ? 0 : folder.find_last_of(L'\\', last - 1) + 1;
    return giveText("File: " + utf8Of(folder.substr(start)) + "\\" + utf8Of(best) + "\n" + text, out, size);
}

}  // namespace vinco
