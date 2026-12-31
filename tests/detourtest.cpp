// hook/detour.cpp without the game: machine code of every form with the detour on and off, what is refused, how often all threads are
// stopped, places that others change or that go away, the 13 functions of Windows that the input side takes, and, prepared only, every
// exported function of five system libraries. Of the game's own file (VINCO_GAME_EXE) every handler is switched in a copy.
#include "../hook/detour.h"

#include <windows.h>
#include <tlhelp32.h>
#include <xinput.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../hook/image.h"
#include "../hook/natives.h"
#include "support/check.h"
#include "support/imports.h"

using namespace vinco;

static std::mutex g_linesLock;
static std::vector<std::string> g_lines;
namespace vinco {
void say(const char* format, ...) {
    char text[2000];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    const std::lock_guard<std::mutex> hold(g_linesLock);
    g_lines.emplace_back(text);
}
bool inScript() { return false; }
const char* doing() { return ""; }
}  // namespace vinco

static int said(const std::string& part, const std::string& also = "") {
    int n = 0;
    for (const std::string& l : g_lines) n += l.find(part) != std::string::npos && l.find(also) != std::string::npos;
    return n;
}
static std::string lastLine() { return g_lines.empty() ? "no line" : g_lines.back(); }
static std::string number(long long v) { return std::to_string(v); }
static double msSince(std::chrono::steady_clock::time_point from) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count(); }
static std::string inList(const std::string& name) {  // the line of this name, "" when there is none
    const std::string all = "\n" + detours().list();
    const size_t at = all.find("\n" + name + "\t");
    return at == std::string::npos ? "" : all.substr(at + 1, all.find('\n', at + 1) - at - 1);
}

// ---- the list of threads that is asked for at each stop: counted, and at will only the threads we name ----------------------------------
static decltype(&CreateToolhelp32Snapshot) g_snapshot;
static decltype(&Thread32First) g_first;
static decltype(&Thread32Next) g_next;
static std::atomic<int> g_stops{0};
static std::vector<DWORD> g_named;  // empty: all of the system, as it really is
static size_t g_at = 0;
static void (*g_whileStopping)() = nullptr;
static HANDLE WINAPI countedSnapshot(DWORD flags, DWORD process) {
    ++g_stops;
    if (g_whileStopping) g_whileStopping();
    return g_named.empty() ? g_snapshot(flags, process) : CreateEventW(nullptr, TRUE, FALSE, nullptr);
}
static BOOL WINAPI namedNext(HANDLE list, THREADENTRY32* e) {
    if (g_named.empty()) return g_next(list, e);
    if (g_at >= g_named.size()) return SetLastError(ERROR_NO_MORE_FILES), FALSE;  // as the system ends its list: MinHook looks at it since 1.3.4
    e->dwSize = sizeof *e, e->th32OwnerProcessID = GetCurrentProcessId(), e->th32ThreadID = g_named[g_at++];
    return TRUE;
}
static BOOL WINAPI namedFirst(HANDLE list, THREADENTRY32* e) { return g_named.empty() ? g_first(list, e) : (g_at = 0, namedNext(list, e)); }
static void watchStops() {
    const HMODULE self = GetModuleHandleW(nullptr);
    const bool all = vtest::redirectImport(self, "kernel32.dll", "CreateToolhelp32Snapshot", reinterpret_cast<void*>(countedSnapshot), reinterpret_cast<void**>(&g_snapshot)) &&
                     vtest::redirectImport(self, "kernel32.dll", "Thread32First", reinterpret_cast<void*>(namedFirst), reinterpret_cast<void**>(&g_first)) &&
                     vtest::redirectImport(self, "kernel32.dll", "Thread32Next", reinterpret_cast<void*>(namedNext), reinterpret_cast<void**>(&g_next));
    check("stops can be counted", all);
}
// Memory that nobody may change, for the library and for the look beforehand, or for the library alone.
static decltype(&VirtualProtect) g_protect;
static std::set<uint8_t*> g_denied;  // targets
static bool g_onlyLibrary = false;
static BOOL WINAPI deniedProtect(void* from, SIZE_T bytes, DWORD wanted, DWORD* old) {
    const auto first = g_denied.lower_bound(static_cast<uint8_t*>(from));
    const bool library = bytes == 5;  // the size of its jump
    if (first != g_denied.end() && *first < static_cast<uint8_t*>(from) + bytes && (library || !g_onlyLibrary)) return SetLastError(ERROR_INVALID_ADDRESS), FALSE;
    return g_protect(from, bytes, wanted, old);
}
static int commitStops(int& failed) {
    const int before = g_stops;
    failed = detours().commit();
    return g_stops - before;
}

// ---- machine code: int f(int) -----------------------------------------------------------------------------------------------------------
using Fn = int (*)(int);
constexpr int kMost = 40;
static void* g_original[kMost];
static std::atomic<int> g_calls[kMost];
template <int N>
static int instead(int x) {
    ++g_calls[N];
    return reinterpret_cast<Fn>(g_original[N])(x) + 1000;
}
template <int... N>
static void* insteadOf(int n, std::integer_sequence<int, N...>) {
    static void* const all[] = {reinterpret_cast<void*>(&instead<N>)...};
    return all[n];
}
static void* replacement(int n) { return insteadOf(n, std::make_integer_sequence<int, kMost>{}); }

struct Code {
    uint8_t* page;
    explicit Code(uint8_t* at = nullptr) : page(static_cast<uint8_t*>(VirtualAlloc(at, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))) {
        if (page) std::memset(page, 0xCC, 0x1000);
    }
    uint8_t* put(uint32_t at, std::initializer_list<int> bytes) {
        uint8_t* p = page + at;
        for (const int b : bytes) *p++ = static_cast<uint8_t>(b);
        return page + at;
    }
    void lead(uint32_t at, uint32_t to) {
        const int32_t distance = static_cast<int32_t>(to) - static_cast<int32_t>(at + 4);
        std::memcpy(page + at, &distance, 4);
    }
};
static int call(const void* f, int x) { return reinterpret_cast<Fn>(const_cast<void*>(f))(x); }
static bool prepared(const char* name, void* target, int n, bool listed = true) { return detours().prepare({name, target, replacement(n), &g_original[n], nullptr, 0, listed}); }

static void forms() {
    Code c;
    constexpr uint32_t kPlain = 0x800, kNumber = 0xF00, kSlot = 0xF10;
    c.put(kPlain, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3});  // x + 5
    const int seventeen = 17;
    const uint64_t plain = reinterpret_cast<uint64_t>(c.page + kPlain);
    std::memcpy(c.page + kNumber, &seventeen, 4), std::memcpy(c.page + kSlot, &plain, 8);
    struct Form { const char* name; uint32_t at; };
    std::vector<Form> all;
    const auto add = [&](const char* name, std::initializer_list<int> bytes) {
        const uint32_t at = 0x40 + static_cast<uint32_t>(all.size()) * 0x40;
        c.put(at, bytes), all.push_back({name, at});
        return at;
    };
    add("nothing relative", {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3});
    add("as the game's handlers begin", {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x89, 0xC8, 0x83, 0xC0, 0x07, 0x48, 0x83, 0xC4, 0x30, 0x5B, 0x5F, 0x5E, 0xC3});
    uint32_t at = add("relative operand", {0x8B, 0x05, 0, 0, 0, 0, 0x01, 0xC8, 0xC3});
    c.lead(at + 2, kNumber);
    at = add("a call", {0x48, 0x83, 0xEC, 0x28, 0xE8, 0, 0, 0, 0, 0x48, 0x83, 0xC4, 0x28, 0xC3});
    c.lead(at + 5, kPlain);
    at = add("a jump, as a detour of somebody else", {0xE9, 0, 0, 0, 0});
    c.lead(at + 1, kPlain);
    at = add("a short jump", {0xEB, 0x10});
    c.put(at + 0x12, {0x89, 0xC8, 0x83, 0xC0, 0x09, 0xC3});
    add("a short condition", {0x85, 0xC9, 0x74, 0x08, 0x89, 0xC8, 0x83, 0xC0, 0x03, 0xC3, 0xCC, 0xCC, 0xB8, 0x63, 0, 0, 0, 0xC3});
    at = add("a long condition", {0x85, 0xC9, 0x0F, 0x84, 0, 0, 0, 0, 0x89, 0xC8, 0x83, 0xC0, 0x04, 0xC3});
    c.put(at + 0x20, {0xB8, 0x64, 0, 0, 0, 0xC3}), c.lead(at + 4, at + 0x20);
    at = add("a jump through memory", {0xFF, 0x25, 0, 0, 0, 0});
    c.lead(at + 2, kSlot);
    at = add("a jump through memory with a prefix", {0x48, 0xFF, 0x25, 0, 0, 0, 0});
    c.lead(at + 3, kSlot);
    at = add("a jump through a register", {0x48, 0x8D, 0x05, 0, 0, 0, 0, 0xFF, 0xE0});
    c.lead(at + 3, kPlain);
    add("shorter than the jump, filling behind it", {0x89, 0xC8, 0xC3});
    add("shorter than the jump, filling before it", {0x89, 0xC8, 0xC3, 0x55, 0x55, 0x55, 0x55});

    const int kValues[] = {0, 1, -7, 123456};
    std::vector<std::vector<int>> wanted(all.size());
    std::vector<uint8_t> before(c.page, c.page + 0x1000);
    int bad = 0;
    for (size_t i = 0; i < all.size(); ++i) {
        for (const int x : kValues) wanted[i].push_back(call(c.page + all[i].at, x));
        g_original[i] = nullptr;
        check(std::string("form: ") + all[i].name + " is prepared", prepared(all[i].name, c.page + all[i].at, static_cast<int>(i)) && g_original[i], lastLine());
    }
    check("form: preparing changes nothing at the targets and stops nobody", !std::memcmp(before.data(), c.page, before.size()) && !g_stops);
    for (const bool on : {false, true, false, true, false}) {
        for (const Form& f : all) detours().wish(c.page + f.at, on);
        int failed = 0;
        const int stops = commitStops(failed);
        check(std::string("form: all switched ") + (on ? "on" : "off") + " in one stop", failed == 0 && stops == (g_calls[0] || on ? 1 : 0), number(failed) + " failed, stops " + number(stops));
        for (size_t i = 0; i < all.size(); ++i) {
            const int calls = g_calls[i];
            bool right = detours().isOn(c.page + all[i].at) == on;
            for (size_t v = 0; v < std::size(kValues); ++v) right = right && call(c.page + all[i].at, kValues[v]) == wanted[i][v] + (on ? 1000 : 0);
            right = right && g_calls[i] == calls + (on ? static_cast<int>(std::size(kValues)) : 0);
            for (size_t v = 0; v < std::size(kValues); ++v) right = right && call(g_original[i], kValues[v]) == wanted[i][v];
            if (!right) ++bad, check(std::string("form: ") + all[i].name + (on ? ", on" : ", off"), false);
        }
    }
    check("form: every one gives the right answers, on and off", !bad, number(bad));
    check("form: off again means every byte as before", !std::memcmp(before.data(), c.page, before.size()));
    check("list: name, how it is, place", inList("a call").rfind("a call\toff\t0x", 0) == 0, inList("a call"));

    // Refused: the target stays, *original stays, the list says off.
    c.put(0xA00, {0x55, 0x55, 0x55, 0x55, 0x55, 0x89, 0xC8, 0xC3, 0x55, 0x55}), c.put(0xA40, {0x89, 0xC8, 0xE2, 0x20, 0xC3}), c.put(0xA80, {0xE3, 0x20, 0x89, 0xC8, 0xC3});
    c.put(0xAC0, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3});
    before.assign(c.page, c.page + 0x1000);
    void* const mark = &seventeen ? static_cast<void*>(&bad) : nullptr;
    auto* data = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    std::memset(data, 0x90, 0x2000);
    DWORD old;
    VirtualProtect(data + 0x1000, 0x1000, PAGE_NOACCESS, &old);
    const uint8_t other[] = {0x89, 0xC8, 0x83, 0xC0, 0x06}, same[] = {0x89, 0xC8, 0x83, 0xC0, 0x05};
    // Code nobody may write to: a second view of the memory, without the right to change it.
    const HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_EXECUTE_READWRITE, 0, 0x1000, nullptr);
    auto* writable = static_cast<uint8_t*>(MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0));
    std::memcpy(writable, c.page + 0xAC0, 0x20);
    void* const fixed = MapViewOfFile(section, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0);
    check("refused: the test's code without the right to write can run", call(fixed, 1) == 6);
    const struct { const char* name; void* target; void* put; bool original; const uint8_t* expected; const char* why; } kBad[] = {
        {"no target", nullptr, replacement(20), true, nullptr, "there is no such function"},
        {"no replacement", c.page + 0xAC0, nullptr, true, nullptr, "nothing to put"},
        {"no original", c.page + 0xAC0, replacement(20), false, nullptr, "nothing to put"},
        {"twice", c.page + all[0].at, replacement(20), true, nullptr, "already"},
        {"other bytes", c.page + 0xAC0, replacement(20), true, other, "other bytes"},
        {"too short", c.page + 0xA05, replacement(20), true, nullptr, "cannot be moved"},
        {"a loop", c.page + 0xA40, replacement(20), true, nullptr, "cannot be moved"},
        {"a condition on rcx", c.page + 0xA80, replacement(20), true, nullptr, "cannot be moved"},
        {"no code", data, replacement(20), true, nullptr, "no code"},
        {"not readable", data + 0x1000, replacement(20), true, nullptr, "cannot be read"},
        {"at the end of the memory", data + 0xFF0, replacement(20), true, nullptr, "cannot be read"},
        {"not writable", fixed, replacement(20), true, nullptr, "cannot be changed"}};
    for (const auto& b : kBad) {
        g_lines.clear();
        void* original = mark;
        const bool refused = !detours().prepare({b.name, b.target, b.put, b.original ? &original : nullptr, b.expected, 5});
        check(std::string("refused: ") + b.name, refused && original == mark && g_lines.size() == 1 && said(b.name, b.why) == 1 && said("bytes ") == 1, lastLine());
        check(std::string("refused: ") + b.name + " stands in the list as off", inList(b.name).rfind(std::string(b.name) + "\toff\t", 0) == 0, inList(b.name));
    }
    check("refused: a target of nothing has no place", inList("no target") == "no target\toff\t-");
    detours().wish(c.page + 0xAC0, true);
    int failed = 0;
    check("refused: a wish for it fails and stops nobody", commitStops(failed) == 0 && failed == 1, number(failed));
    check("refused: and is over then", commitStops(failed) == 0 && failed == 0);
    check("refused: nothing was changed", !std::memcmp(before.data(), c.page, before.size()));
    g_original[20] = nullptr;
    check("expected bytes that are there", detours().prepare({"other bytes", c.page + 0xAC0, replacement(20), &g_original[20], same, 5}) && g_original[20]);
    const std::string list = detours().list();
    check("list: a name has one line, also after a refusal", list.find("other bytes\t") == list.rfind("other bytes\t"));

    // The replacement may run the moment the place is on.
    g_lines.clear();
    detours().wish(c.page + 0xAC0, true), detours().wish(c.page + 0xAC0, false), detours().wish(c.page + 0xAC0, true);
    check("wish: the last one counts", commitStops(failed) == 1 && !failed && call(c.page + 0xAC0, 1) == 1006);
    check("commit: one line with what it did", g_lines.size() == 1 && said("1 switched on, 0 off", "stopped 1 time,") == 1 && said("other bytes") == 1, lastLine());
    detours().wish(c.page + 0xAC0, true);
    check("commit: what is on already stops nobody", commitStops(failed) == 0 && !failed && commitStops(failed) == 0 && !failed);

    // The menu's page asks for the list while the threads are about to be stopped.
    static std::atomic<bool> answered{false};
    static uint8_t* const asked = c.page + 0xAC0;
    g_whileStopping = [] {
        std::atomic<bool>* const done = new std::atomic<bool>{false};
        std::thread([done] { detours().list(), detours().isOn(asked), *done = true; }).detach();
        for (int i = 0; i < 2000 && !*done; ++i) Sleep(1);
        answered = done->load();
    };
    detours().wish(c.page + 0xAC0, false);
    commitStops(failed);
    g_whileStopping = nullptr;
    check("list: does not wait for a commit", answered && !failed);

    // The thousands of the watcher.
    g_lines.clear();
    for (int i = 0; i < 100; ++i) detours().prepare({"watched", data, replacement(21), &g_original[21], nullptr, 0, false});
    check("unlisted: not in the list, and only so many lines", inList("watched").empty() && g_lines.size() >= 10 && g_lines.size() <= 21 && said("not written") == 1, number(static_cast<long long>(g_lines.size())));
    check("summary", detourSummary("a\ton\tx\nb\toff\t-\nc\ton\ty\nd\toff\tz\n") == "2 of 4 on, off: b, d" && detourSummary("a\ton\tx\n") == "1 of 1 on" && detourSummary("") == "0 of 0 on");
}

// ---- others, and places that go away ----------------------------------------------------------------------------------------------------
static void others() {
    Code c;
    int failed = 0;
    c.put(0x800, {0x8D, 0x41, 0x64, 0xC3});  // somebody's: x + 100
    c.put(0x100, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3}), c.put(0x140, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3});
    prepared("other before", c.page + 0x100, 22), prepared("other after", c.page + 0x140, 23);
    detours().wish(c.page + 0x140, true), detours().commit();
    for (const uint32_t at : {0x100u, 0x140u}) c.put(at, {0xE9}), c.lead(at + 1, 0x800);
    g_lines.clear();
    detours().wish(c.page + 0x100, true);
    check("others: a place that somebody took meanwhile is left alone", commitStops(failed) == 0 && failed == 1 && call(c.page + 0x100, 1) == 101 && !detours().isOn(c.page + 0x100) && said("other before", "somebody else") == 1, lastLine());
    detours().wish(c.page + 0x140, false);
    check("others: ours below somebody's stays", commitStops(failed) == 0 && failed == 1 && call(c.page + 0x140, 1) == 101 && detours().isOn(c.page + 0x140) && inList("other after").find("\ton\t") != std::string::npos, lastLine());

    // One in the middle cannot be changed: the others are switched all the same.
    Code a, b, d;
    for (Code* p : {&a, &b, &d}) p->put(0x10, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3});
    const HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_EXECUTE_READWRITE, 0, 0x1000, nullptr);
    std::memcpy(MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0), b.page, 0x1000);
    prepared("first", a.page + 0x10, 24), prepared("middle", b.page + 0x10, 25), prepared("last", d.page + 0x10, 26);
    VirtualFree(b.page, 0, MEM_RELEASE);
    check("middle: the test's own trick", MapViewOfFileEx(section, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0, b.page) == b.page);
    g_lines.clear();
    for (Code* p : {&a, &b, &d}) detours().wish(p->page + 0x10, true);
    failed = detours().commit();
    check("middle: only the one that cannot be changed stays off", failed == 1 && call(a.page + 0x10, 1) == 1006 && call(b.page + 0x10, 1) == 6 && call(d.page + 0x10, 1) == 1006 &&
                                                                      detours().isOn(a.page + 0x10) && !detours().isOn(b.page + 0x10) && detours().isOn(d.page + 0x10), number(failed));
    check("middle: and is named", said("middle", "cannot be changed") == 1 && said("2 switched on") == 1, lastLine());
    for (Code* p : {&a, &d}) detours().wish(p->page + 0x10, false);
    check("middle: the next commit is not hampered", commitStops(failed) == 1 && !failed && call(a.page + 0x10, 1) == 6 && call(d.page + 0x10, 1) == 6);

    // A module that goes and comes back.
    Code m;
    uint8_t* const f = m.page + 0x10;
    const auto module = [&] { m.put(0x10, {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3}); };
    module();
    prepared("module", f, 27), detours().wish(f, true), detours().commit();
    void* const piece = g_original[27];
    detours().forget(f);
    check("forget: while the module is there, our jump is taken away", call(f, 1) == 6 && inList("module").empty() && !detours().isOn(f));
    check("forget: the piece is still there for a thread inside", call(piece, 1) == 6);
    check("forget: and the place can be taken again", prepared("module", f, 27) && (detours().wish(f, true), detours().commit()) == 0 && call(f, 1) == 1006 && g_original[27] == piece);
    detours().wish(f, false), detours().forget(f);
    check("forget: drops an open wish", commitStops(failed) == 0 && !failed);
    check("forget: with another replacement", prepared("module", f, 28) && (detours().wish(f, true), detours().commit()) == 0 && call(f, 1) == 1006 && g_calls[28] == 1);

    const auto away = [&] { VirtualFree(m.page, 0, MEM_RELEASE); };
    const auto back = [&] {
        const Code again(m.page);
        return again.page == m.page;
    };
    away();
    detours().forget(f);
    check("forget: nothing is written where the module was", inList("module").empty());
    check("gone: prepared while nothing is there", !prepared("module", f, 28));
    const bool there = back();
    module();
    check("gone: back at the same place with the same bytes", there && prepared("module", f, 28) && (detours().wish(f, true), detours().commit()) == 0 && call(f, 1) == 1006, lastLine());
    away();
    detours().wish(f, false);
    check("gone: before anybody has told us: off, and no failure", commitStops(failed) == 0 && !failed && !detours().isOn(f), number(failed));
    back(), module();
    detours().wish(f, true);
    check("gone: a new module under an old entry is not touched", commitStops(failed) == 0 && failed == 1 && call(f, 1) == 6, lastLine());
    detours().forget(f);
    m.put(0x10, {0x8D, 0x41, 0x64, 0xC3, 0xCC, 0xCC});
    const std::vector<uint8_t> strange(m.page, m.page + 0x1000);
    check("gone: something else lies there now", !prepared("module", f, 28) && !std::memcmp(strange.data(), m.page, 0x1000) && call(f, 1) == 101, lastLine());
    detours().forget(f), detours().forget(nullptr), detours().forget(c.page);
}

// ---- many places, and some of them cannot be changed ---------------------------------------------------------------------------------------
static int nothing(int) { return 0; }
static void thousands() {
    check("many: memory can be denied", vtest::redirectImport(GetModuleHandleW(nullptr), "kernel32.dll", "VirtualProtect", reinterpret_cast<void*>(deniedProtect), reinterpret_cast<void**>(&g_protect)));
    constexpr int kPlaces = 400, kApart = 32;
    auto* const code = static_cast<uint8_t*>(VirtualAlloc(nullptr, (kPlaces + 1) * kApart, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    std::memset(code, 0xCC, (kPlaces + 1) * kApart);
    static void* originals[kPlaces];
    std::vector<uint8_t*> all;
    int refused = 0, failed = 0;
    for (int i = 0; i < kPlaces; ++i) {
        constexpr uint8_t kAddFive[] = {0x89, 0xC8, 0x83, 0xC0, 0x05, 0xC3};
        all.push_back(code + (i + 1) * kApart);
        std::memcpy(all.back(), kAddFive, sizeof kAddFive);
        refused += !detours().prepare({"one of many", all.back(), reinterpret_cast<void*>(nothing), &originals[i], nullptr, 0, false});
    }
    const auto wish = [&](size_t count, bool on) {
        g_lines.clear();
        for (size_t i = 0; i < count; ++i) detours().wish(all[i], on);
        return commitStops(failed);
    };
    const auto areOn = [&](size_t count) {
        return static_cast<int>(std::count_if(all.begin(), all.begin() + static_cast<ptrdiff_t>(count), [](uint8_t* t) { return detours().isOn(t) && call(t, 1) == 0; }));
    };
    const auto told = [&](int stops) { return number(stops) + " stops, " + number(failed) + " failed, " + number(areOn(kPlaces)) + " on"; };
    g_named = {GetCurrentThreadId()};  // how often is what counts here, not how long
    g_denied = {all[0]};
    int stops = wish(kPlaces, true);
    check("many: the first cannot be changed: all others are switched on with one stop more", !refused && stops == 2 && failed == 1 && areOn(kPlaces) == kPlaces - 1 && !detours().isOn(all[0]) && call(all[0], 1) == 6, told(stops));
    check("many: and the log says so", said("one of many stays off, its memory cannot be changed") == 1 && said("399 switched on, 0 off, 1 not", "stopped 2 times") == 1, lastLine());
    g_denied = {all[7], all[200], all[399]};
    stops = wish(kPlaces, false);
    check("many: three stay on, all others go off", stops == 2 && failed == 3 && areOn(kPlaces) == 3 && detours().isOn(all[7]) && detours().isOn(all[200]) && detours().isOn(all[399]), told(stops));
    g_denied.clear();
    stops = wish(kPlaces, false);
    check("many: with nothing in the way one stop is enough", stops == 1 && !failed && areOn(kPlaces) == 0, told(stops));
    g_denied = std::set<uint8_t*>(all.begin(), all.end());
    stops = wish(kPlaces, true);
    check("many: none can be changed: one stop, and not a line for each", stops == 1 && failed == kPlaces && areOn(kPlaces) == 0 && g_lines.size() <= 24 && said("not written") == 1, told(stops) + ", lines " + number(static_cast<long long>(g_lines.size())));
    // The page in front of the code has another protection, as in front of the first function of a file; one place reaches from page to page.
    const auto protection = [](const void* p) {
        MEMORY_BASIC_INFORMATION m;
        return VirtualQuery(p, &m, sizeof m) ? m.Protect : 0;
    };
    auto* const pages = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));  // the first page stays 0
    uint8_t* const first = pages + 0x1000, * const across = pages + 0x1FFE;
    static void* two[2];
    for (uint8_t* p : {first, across}) std::memcpy(p, all[1], 6);
    bool ready = detours().prepare({"first", first, reinterpret_cast<void*>(nothing), &two[0], nullptr, 0, false}) && detours().prepare({"across", across, reinterpret_cast<void*>(nothing), &two[1], nullptr, 0, false});
    DWORD old;
    VirtualProtect(pages, 0x1000, PAGE_READONLY, &old), VirtualProtect(pages + 0x1000, 0x1000, PAGE_EXECUTE_READ, &old);
    g_denied = {all[0], first, across};  // so the library itself does not touch them
    g_onlyLibrary = true;
    for (void* t : {static_cast<void*>(all[0]), static_cast<void*>(first), static_cast<void*>(across)}) detours().wish(t, true);
    stops = commitStops(failed);
    check("many: looking beforehand leaves every page its own protection", ready && stops >= 2 && failed == 3 && protection(pages) == PAGE_READONLY && protection(first) == PAGE_EXECUTE_READ &&
                                                                               protection(pages + 0x2000) == PAGE_EXECUTE_READWRITE && call(first, 1) == 6 && call(across, 1) == 6,
          told(stops) + ", " + number(protection(pages)) + ", " + number(protection(first)) + ", " + number(protection(pages + 0x2000)));
    // The look beforehand sees nothing wrong with it, the library cannot do it all the same.
    g_onlyLibrary = true, g_denied = {all[3]};
    stops = wish(10, true);
    check("many: a few, and nobody knows which one is wrong: one at a time", stops <= 12 && failed == 1 && areOn(10) == 9 && !detours().isOn(all[3]), told(stops));
    stops = wish(10, false);
    check("many: and off again", stops == 1 && !failed && areOn(10) == 0, told(stops));
    stops = wish(kPlaces, true);
    check("many: hundreds never get a stop each", stops == 2 && failed == kPlaces - areOn(kPlaces) && !detours().isOn(all[3]) && said("left as they are") == 1, told(stops));
    g_onlyLibrary = false, g_denied.clear();
    stops = wish(kPlaces, false);
    check("many: the next commit is not hampered", stops <= 1 && !failed && areOn(kPlaces) == 0 && call(all[3], 1) == 6 && call(all[399], 1) == 6, told(stops));
    g_named.clear();
}

// ---- threads that run through the place while it is switched ------------------------------------------------------------------------------
// 1,000 switches. A thread that is stopped has to be waited for until the machine lets it run, so on a busy one that takes very long: then
// it is as many as go into `ms`, but `least` at the least. That time is up says nothing about the code and is no failure.
constexpr int kSwitches = 1000;
static void busy(const char* name, int least, double ms) {
    static Code c;
    if (!g_original[29]) {
        c.put(0x10, {0x53, 0x50, 0x58, 0x90, 0x90, 0x89, 0xC8, 0x83, 0xC0, 0x05, 0x5B, 0xC3});  // five instructions in the first five bytes
        prepared("busy", c.page + 0x10, 29);
    }
    static std::atomic<bool> stop;
    static std::atomic<long long> wrong, rounds[8];
    stop = false, wrong = 0, g_calls[29] = 0;
    std::vector<std::thread> all;
    std::vector<DWORD> ids;
    for (int t = 0; t < 8; ++t) {
        all.emplace_back([t] {
            for (int x = 0; !stop; ++x) {
                const int r = call(c.page + 0x10, x & 0xFFFF);
                if (r != (x & 0xFFFF) + 5 && r != (x & 0xFFFF) + 1005) ++wrong;
                ++rounds[t];
            }
        });
        ids.push_back(GetThreadId(all.back().native_handle()));
    }
    int failed = 0, i = 0;
    const auto from = std::chrono::steady_clock::now();
    const auto switches = [&](int until, int enough, double limit) {
        constexpr double kStuck = 120000;  // no machine is as busy as that
        for (; i < until && (i < enough || msSince(from) < limit) && msSince(from) < kStuck; ++i) detours().wish(c.page + 0x10, i % 2 == 0), failed += detours().commit();
    };
    switches(std::min(20, least), 2, ms / 5);  // with the list of all threads of the system, some 30 ms each
    std::printf("      %s: %d switches with the system's own list of threads, %.0f ms\n", name, i, msSince(from));
    g_named = ids;  // the rest with the list of just these eight: the list is what takes the time
    switches(kSwitches, least, ms);
    g_named.clear();
    std::printf("      %s: %d switches in all, %.0f ms\n", name, i, msSince(from));
    const std::string what = std::string(name) + ": ";
    check(what + "switched again and again under 8 threads", i >= least && !failed && !wrong, number(i) + " switches, " + number(failed) + " failed, " + number(wrong) + " wrong answers");
    int asleep = 0, idle = 8;
    for (std::thread& t : all) asleep += SuspendThread(t.native_handle()) != 0, ResumeThread(t.native_handle());
    long long seen[8];
    for (int t = 0; t < 8; ++t) seen[t] = rounds[t];
    for (const auto then = std::chrono::steady_clock::now(); idle && msSince(then) < 30000;) {
        Sleep(10), idle = 0;
        for (int t = 0; t < 8; ++t) idle += rounds[t] == seen[t];
    }
    check(what + "no thread was left standing", !asleep && !idle, number(asleep) + ", " + number(idle));
    check(what + "both ways were used", g_calls[29] > 0);
    stop = true;
    for (std::thread& t : all) t.join();
    detours().wish(c.page + 0x10, false), detours().commit();
}

// ---- the functions of the input side ------------------------------------------------------------------------------------------------------
struct Taken {
    const char* name;
    void* target;
    void* put;
    void** original;
    std::atomic<int>* calls;
    bool called;  // the original is called too. Not the two that would act on the user's own mouse: their moved code is compared
};
template <int N, class R, class... A>
struct Through {
    static inline void* original = nullptr;
    static inline std::atomic<int> calls{0};
    static R WINAPI put(A... a) { return ++calls, reinterpret_cast<R(WINAPI*)(A...)>(original)(a...); }
};
template <int N, class R, class... A>
static Taken take(R(WINAPI*)(A...), const wchar_t* dll, const char* name, bool called = true) {
    using T = Through<N, R, A...>;
    const HMODULE module = LoadLibraryExW(dll, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return {name, module ? reinterpret_cast<void*>(GetProcAddress(module, name)) : nullptr, reinterpret_cast<void*>(&T::put), &T::original, &T::calls, called};
}
static bool g_ran = false;
template <class F>
static F at(const Taken& t) { return reinterpret_cast<F>(t.target); }

static void windowsOwn() {
    static const Taken all[] = {
        take<0>(GetKeyState, L"user32.dll", "GetKeyState"),         take<1>(GetAsyncKeyState, L"user32.dll", "GetAsyncKeyState"),
        take<2>(PeekMessageW, L"user32.dll", "PeekMessageW"),       take<3>(PeekMessageA, L"user32.dll", "PeekMessageA"),
        take<4>(GetMessageW, L"user32.dll", "GetMessageW"),         take<5>(GetMessageA, L"user32.dll", "GetMessageA"),
        take<6>(GetCursorPos, L"user32.dll", "GetCursorPos"),       take<7>(ShowCursor, L"user32.dll", "ShowCursor"),
        take<8>(GetRawInputData, L"user32.dll", "GetRawInputData"), take<9>(GetRawInputBuffer, L"user32.dll", "GetRawInputBuffer"),
        take<10>(static_cast<DWORD(WINAPI*)(DWORD, XINPUT_STATE*)>(nullptr), L"xinput1_4.dll", "XInputGetState"),
        take<11>(SetCursorPos, L"user32.dll", "SetCursorPos", false), take<12>(ClipCursor, L"user32.dll", "ClipCursor", false)};
    const auto useAll = [] {  // nothing here reaches beyond this process
        MSG m{};
        POINT p{};
        UINT size = 0;
        bool right = true;
        at<decltype(&GetKeyState)>(all[0])(VK_F24), at<decltype(&GetAsyncKeyState)>(all[1])(VK_F24);
        at<decltype(&PeekMessageW)>(all[2])(&m, nullptr, 0, 0, PM_NOREMOVE);
        for (const auto& [post, value] : {std::pair{PostThreadMessageW, 11}, std::pair{PostThreadMessageA, 12}})
            right = right && post(GetCurrentThreadId(), WM_APP, static_cast<WPARAM>(value), 0);
        right = right && at<decltype(&PeekMessageA)>(all[3])(&m, reinterpret_cast<HWND>(-1), WM_APP, WM_APP, PM_NOREMOVE) && m.wParam == 11;
        right = right && at<decltype(&GetMessageW)>(all[4])(&m, reinterpret_cast<HWND>(-1), WM_APP, WM_APP) > 0 && m.wParam == 11;
        right = right && at<decltype(&GetMessageA)>(all[5])(&m, reinterpret_cast<HWND>(-1), WM_APP, WM_APP) > 0 && m.wParam == 12;
        at<decltype(&GetCursorPos)>(all[6])(&p);  // no without a desktop of one's own
        const auto show = at<decltype(&ShowCursor)>(all[7]);
        const int shown = show(TRUE);
        right = right && show(FALSE) == shown - 1;
        right = right && at<decltype(&GetRawInputData)>(all[8])(nullptr, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1);
        right = right && at<decltype(&GetRawInputBuffer)>(all[9])(nullptr, &size, sizeof(RAWINPUTHEADER)) == 0;
        XINPUT_STATE pad{};
        if (all[10].target) right = right && at<DWORD(WINAPI*)(DWORD, XINPUT_STATE*)>(all[10])(9, &pad) == ERROR_BAD_ARGUMENTS;  // there is no tenth pad
        return right;
    };
    check("windows: the calls of the test work", useAll());
    std::map<const char*, std::vector<uint8_t>> before;
    int ready = 0, there = 0;
    for (const Taken& t : all) {
        there += t.target != nullptr;
        if (t.target) before[t.name].assign(static_cast<uint8_t*>(t.target), static_cast<uint8_t*>(t.target) + 32);
        ready += detours().prepare({t.name, t.target, t.put, t.original});
    }
    check("windows: every one of the 13 that this Windows has is prepared", ready == there && there >= 12, number(ready) + " of " + number(there));
    for (const Taken& t : all) {
        if (t.called || !t.target) continue;
        // FF 25 distance: the same place in memory from the moved code
        const auto through = [](const void* code) {
            const auto* b = static_cast<const uint8_t*>(code);
            const int prefix = b[0] == 0x48;
            int32_t distance;
            std::memcpy(&distance, b + prefix + 2, 4);
            return b[prefix] == 0xFF && b[prefix + 1] == 0x25 ? b + prefix + 6 + distance : nullptr;
        };
        if (through(t.target)) check(std::string("windows: ") + t.name + ", the moved jump leads to the same place", through(*t.original) == through(t.target));
        else std::printf("      %s begins in another way here, its moved code was not compared\n", t.name);
    }
    for (const Taken& t : all) detours().wish(t.target, t.target != nullptr);
    int failed = 0;
    const int stops = commitStops(failed);
    const int counted = *all[2].calls;
    const bool right = useAll();
    int quiet = 0;
    for (const Taken& t : all) quiet += t.called && t.target && !*t.calls;
    check("windows: all on with one stop", stops == 1 && !failed, number(stops) + ", " + number(failed));
    check("windows: they work, and our side sees every call", right && !quiet && *all[2].calls > counted, number(quiet));
    for (const Taken& t : all) detours().wish(t.target, false);
    commitStops(failed);
    int changed = 0, calls = 0;
    for (const Taken& t : all) calls += *t.calls, changed += t.target && std::memcmp(before[t.name].data(), t.target, 32) != 0;
    check("windows: off again, every byte as before", !failed && !changed && useAll(), number(changed));
    for (const Taken& t : all) calls -= *t.calls;
    check("windows: our side sees nothing any more", !calls);
}

// ---- prepared only: everything there is -----------------------------------------------------------------------------------------------------
static void exported() {
    int all = 0, ready = 0, changed = 0;
    std::map<std::string, std::vector<std::string>> refused;
    static void* original;
    for (const wchar_t* dll : {L"user32.dll", L"kernelbase.dll", L"ntdll.dll", L"xinput1_4.dll", L"d3d11.dll"}) {
        const HMODULE module = LoadLibraryExW(dll, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) {
            std::printf("      %ls is not here\n", dll);
            continue;
        }
        auto* const base = reinterpret_cast<uint8_t*>(module);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        const auto* e = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + dir.VirtualAddress);
        const auto* names = reinterpret_cast<const uint32_t*>(base + e->AddressOfNames);
        const auto* order = reinterpret_cast<const uint16_t*>(base + e->AddressOfNameOrdinals);
        const auto* places = reinterpret_cast<const uint32_t*>(base + e->AddressOfFunctions);
        std::set<uint32_t> done;
        for (uint32_t i = 0; i < e->NumberOfNames; ++i) {
            const uint32_t rva = places[order[i]];
            if (!rva || (rva >= dir.VirtualAddress && rva < dir.VirtualAddress + dir.Size) || !done.insert(rva).second) continue;  // led on to another DLL
            if (detours().isOn(base + rva)) continue;
            const char* const name = reinterpret_cast<const char*>(base + names[i]);
            uint8_t before[16] = {}, after[16] = {};
            readMemory(base + rva, before, sizeof before);
            ++all;
            Place p{name, base + rva, reinterpret_cast<void*>(nothing), &original, nullptr, 0, false};
            if (detours().prepare(p)) ++ready;
            else {
                g_lines.clear();
                p.listed = true;  // once more, to hear why
                detours().prepare(p);
                const std::string line = lastLine();
                const size_t from = line.find("stays off, ");
                refused[from == std::string::npos ? "no reason" : line.substr(from + 11, line.find(" (", from) - from - 11)].push_back(name);
            }
            readMemory(base + rva, after, sizeof after);
            changed += std::memcmp(before, after, sizeof before) != 0;
        }
    }
    int strange = 0;
    for (const auto& r : refused) {
        std::printf("      refused, %s: %zu,", r.first.c_str(), r.second.size());
        for (size_t i = 0; i < std::min<size_t>(r.second.size(), 6); ++i) std::printf(" %s", r.second[i].c_str());
        std::printf("%s\n", r.second.size() > 6 ? " ..." : "");
        strange += r.first == "no reason";
    }
    std::printf("      %d of %d exported functions prepared\n", ready, all);
    check("exported: each is prepared or refused with a reason", all > 3000 && !strange && ready > all * 9 / 10, number(ready) + " of " + number(all));
    check("exported: none was changed", !changed, number(changed));
}

static int handlers(const wchar_t* path) {
    const HMODULE file = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!file) {
        std::printf("cannot open %ls (error %lu)\n", path, GetLastError());
        return 2;
    }
    const auto module = reinterpret_cast<HMODULE>(reinterpret_cast<uintptr_t>(file) & ~static_cast<uintptr_t>(3));  // the lowest bits are flags
    useImage(module);
    const NativeScan found = scanNatives(gameImage());
    // A copy that may run and be changed, of the pages with handlers only.
    const uint8_t* const from = gameBase();
    auto* const copy = static_cast<uint8_t*>(VirtualAlloc(nullptr, gameSize(), MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    std::vector<uint8_t*> targets;
    std::set<size_t> pages;
    for (const FoundNative& n : found.natives) {
        const size_t rva = static_cast<size_t>(reinterpret_cast<uint8_t*>(n.handler) - from);
        for (const size_t page : {rva & ~size_t{0xFFF}, (rva + 0x40) & ~size_t{0xFFF}})
            if (pages.insert(page).second && VirtualAlloc(copy + page, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) std::memcpy(copy + page, from + page, 0x1000);
        targets.push_back(copy + rva);
    }
    const auto same = [&] { return std::all_of(pages.begin(), pages.end(), [&](size_t page) { return !std::memcmp(copy + page, from + page, 0x1000); }); };
    std::vector<void*> originals(targets.size());
    std::map<int, int> covered;
    std::set<uint8_t*> refused;
    size_t wrong = 0, strange = 0;
    const auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < targets.size(); ++i) {
        uint8_t* const t = targets[i];
        // All handlers begin with pushes and room on the stack, four go on with the look at the count. How many bytes of whole instructions cover the five of the jump?
        int n = 0;
        for (int length = 1; n < 5 && length; n += length)
            length = t[n] >= 0x50 && t[n] < 0x58 ? 1 : t[n] == 0x41 && t[n + 1] >= 0x50 && t[n + 1] < 0x58 ? 2 : t[n] == 0x48 && t[n + 1] == 0x83 && t[n + 2] == 0xEC ? 4 : t[n] == 0x83 && t[n + 1] == 0x79 ? 4
                     : t[n] == 0x48 && t[n + 1] == 0x81 && t[n + 2] == 0xEC ? 7 : 0;
        ++covered[n];
        if (!detours().prepare({"a handler", t, reinterpret_cast<void*>(nothing), &originals[i], nullptr, 0, false})) {
            refused.insert(t);
            strange += t[n] != 0xC5;  // the library reads one instruction more than it moves, and does not know the ones that begin so
            continue;
        }
        // The moved code: the same first instructions, then a jump to what follows them.
        const auto* piece = static_cast<const uint8_t*>(originals[i]);
        constexpr uint8_t kJump[] = {0xFF, 0x25, 0, 0, 0, 0};
        uint64_t to = 0;
        std::memcpy(&to, piece + n + 6, 8);
        wrong += std::memcmp(piece, t, static_cast<size_t>(n)) || std::memcmp(piece + n, kJump, sizeof kJump) || to != reinterpret_cast<uint64_t>(t) + static_cast<uint64_t>(n);
    }
    std::printf("      %zu handlers prepared, %zu refused, in %.0f ms\n", targets.size() - refused.size(), refused.size(), msSince(start));
    check("the game's file: how the 6,820 handlers begin", covered == std::map<int, int>{{5, 1053}, {6, 5274}, {7, 391}, {8, 37}, {9, 43}, {10, 11}, {11, 11}});
    check("the game's file: 122 are refused, for one and the same reason", refused.size() == 122 && !strange, number(static_cast<long long>(refused.size())) + ", " + number(static_cast<long long>(strange)));
    check("the game's file: all others are prepared, nothing changed", same());
    check("the game's file: the same instructions, then on behind them", !wrong, number(static_cast<long long>(wrong)));
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](uint8_t* t) { return refused.count(t) != 0; }), targets.end());
    int failed = 0;
    for (const bool on : {true, false}) {
        const auto then = std::chrono::steady_clock::now();
        for (uint8_t* t : targets) detours().wish(t, on);
        const int stops = commitStops(failed);
        std::printf("      all %s: %.0f ms\n", on ? "on" : "off", msSince(then));
        const auto right = std::count_if(targets.begin(), targets.end(), [&](uint8_t* t) { return detours().isOn(t) == on && (*t == 0xE9) == on; });
        check(std::string("the game's file: all ") + (on ? "on" : "off") + " with one stop", stops == 1 && !failed && right == static_cast<long long>(targets.size()), number(stops) + ", " + number(failed) + ", " + number(right));
    }
    check("the game's file: every byte as before", same());
    // The places that are no natives: render phases and mirror (known build only, the first bytes are compared).
    const struct { uint32_t rva; std::vector<uint8_t> first; } kPlaces[] = {
        {0x43C3890, {0x8B, 0x51, 0x18, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0x49, 0x10, 0x48, 0xFF, 0xE0}}, {0xE43A60, {0x48, 0x83, 0xEC, 0x28, 0xE8}}, {0xCDFF20, {0x8A, 0x05}},
        {0x1336F70, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC}}, {0x329B720, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC}}};
    for (const auto& p : kPlaces) {
        for (const size_t page : {size_t{p.rva} & ~size_t{0xFFF}, (size_t{p.rva} + 0x40) & ~size_t{0xFFF}})
            if (pages.insert(page).second && VirtualAlloc(copy + page, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) std::memcpy(copy + page, from + page, 0x1000);
        static void* original;
        char name[40];
        std::snprintf(name, sizeof name, "game+0x%X", p.rva);
        check(std::string("the game's file: ") + name + " can be taken", detours().prepare({"no native", copy + p.rva, reinterpret_cast<void*>(nothing), &original, p.first.data(), static_cast<int>(p.first.size()), false}), lastLine());
    }
    FreeLibrary(file);
    return 0;
}

int main(int argc, char** argv) {
    std::wstring file;
    if (argc > 1) file.assign(argv[1], argv[1] + std::strlen(argv[1]));
    else if (const wchar_t* named = _wgetenv(L"VINCO_GAME_EXE")) file = named;
    watchStops();
    forms();
    others();
    thousands();
    busy("busy", 100, 5000);
    busy("busy, no time left", 20, 0);
    windowsOwn();
    exported();
    if (file.empty()) std::puts("SKIPPED: the handlers in the game's own file (no path as argument, and VINCO_GAME_EXE names none)");
    else if (const int bad = handlers(file.c_str())) return bad;
    return vtest::finish("detourtest");
}
