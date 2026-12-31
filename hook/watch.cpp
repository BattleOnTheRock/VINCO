// The watcher: which natives the game's own scripts call, with which arguments and results, or how often each of them is called.
// For the menu's page Signals and for research.
//
// Every watched native gets a detour to a small piece of code of its own, which puts the address of the native's entry into rdx and
// jumps to watched(). That one runs on all script threads of the game at once: it only counts, or writes one line for each different
// call, at most kMostLines for a native. Nothing is ever freed, because a thread may still be inside when the watching ends.
// Everything but watched() and watchNext() runs on the tick thread.
#include "inner.h"
#include "ticks.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <malloc.h>
#include <memory>
#include <new>
#include <vector>

namespace vinco {
namespace {

constexpr int kMostNatives = 1000, kMostLines = 40, kMostSeconds = 300;
constexpr int kMostCells = 64, kMostResults = 16;  // of one call that are looked at
constexpr int kUnlisted = 32;                      // entries for natives that are not in the name table
constexpr size_t kPieceBytes = 32;
constexpr uint64_t kThreadId = 0x9410969FAAADA3CBull;  // GET_ID_OF_THIS_THREAD

enum What : int { kNothing, kLines, kCount };

#pragma warning(push)
#pragma warning(disable : 4324)  // filled up on purpose: two entries never share a line of the processor's cache
struct alignas(64) Entry {
    std::atomic<int> what{kNothing};      // set after the detour is on, so nothing counts as watched that is not
    std::atomic<uint32_t> written{0};
    std::atomic<uint64_t> calls{0};
    NativeHandler original = nullptr;     // set by Detours::prepare, before the first call can come
    uint64_t id = 0;
    const NativeLine* line = nullptr;     // null: not in the name table
    NativeHandler target = nullptr;
    bool prepared = false, refused = false, async = false;
    std::atomic<VincoAnswerFn> answer{nullptr};  // of a plugin, asked before and after the native
    std::atomic<void*> with{nullptr};
    std::atomic<int> asking{0};                  // threads in it now
    char idText[20] = {};
    SRWLOCK lock = SRWLOCK_INIT;          // for the calls seen so far
    std::unique_ptr<uint64_t[]> seen;     // checksums, `written` of them

    const char* name() const { return line ? line->name : idText; }
};
#pragma warning(pop)

// In which frames of a count each native was called: one bit for a frame, from the frame the count began in. The row behind the last entry
// belongs to the hook's own two ways into a tick (mayTick), which are not watched.
int bitsOf(uint64_t x) { return static_cast<int>(__popcnt64(x)); }
constexpr int kFrameWords = 32, kFrames = kFrameWords * 64;
std::unique_ptr<std::atomic<uint64_t>[]> g_frames;
std::atomic<int32_t> g_firstFrame{0};

Entry* g_entries = nullptr;
int g_entryCount = 0, g_listed = 0;
uint8_t* g_pieces = nullptr;
NativeHandler g_threadId = nullptr;  // the native that tells it
constexpr int kMostFaults = 3;
std::atomic<int> g_threadIdFaults{0};  // of that native, all threads together: at kMostFaults nobody asks any more in this run

std::atomic<int> g_state{kNothing};
// Goes up when a watching ends. A call is still in its native then, maybe for seconds: its line belongs to the old round and is dropped.
std::atomic<uint64_t> g_round{1};
int g_natives = 0;                 // watched now
uint64_t g_since = 0;              // GetTickCount64
int g_seconds = 0;                 // of a count
thread_local bool t_asking = false;  // watched() asks for the thread's id itself

// ---- the lines ----------------------------------------------------------------------------------------------------------

// The last lines, numbered from 1, for plugins that show them live (watchNext). A reader that falls further behind misses the older ones.
constexpr size_t kRecentLines = 256;
SRWLOCK g_linesLock = SRWLOCK_INIT;  // guards the three below, the file and the order of the lines in it
std::string g_recent[kRecentLines];
uint64_t g_recentSeq = 0;            // number of the newest line
HANDLE g_file = INVALID_HANDLE_VALUE;
bool g_fileFailed = false;

struct Locked {
    SRWLOCK& lock;
    explicit Locked(SRWLOCK& l) : lock(l) { AcquireSRWLockExclusive(&lock); }
    ~Locked() { ReleaseSRWLockExclusive(&lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
};

void add(std::string& out, _Printf_format_string_ const char* format, ...) {
    char part[200];
    va_list a;
    va_start(a, format);
    const int n = vsnprintf(part, sizeof(part), format, a);
    va_end(a);
    if (n > 0) out.append(part, std::min<size_t>(static_cast<size_t>(n), sizeof(part) - 1));
}
void addStamped(std::string& out, const std::string& line) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    add(out, "[%02u:%02u:%02u.%03u] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    out += line, out += "\r\n";
}
void toFile(const std::string& text) {  // under g_linesLock
    if (g_file == INVALID_HANDLE_VALUE && !g_fileFailed) {
        const std::wstring path = runFile("VINCO_Trace");
        if (!path.empty())
            g_file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_file == INVALID_HANDLE_VALUE) {
            g_fileFailed = true;
            say("watch: the file VINCO_Trace cannot be written (%lu), the lines only go to the menu", path.empty() ? 0ul : GetLastError());
        }
    }
    DWORD done = 0;
    if (g_file != INVALID_HANDLE_VALUE) WriteFile(g_file, text.data(), static_cast<DWORD>(text.size()), &done, nullptr);
}
// All of them stand in the file, the first `live` also in the lines for watchNext. Nothing is written when `round` is over; 0: always.
void writeLines(const std::vector<std::string>& lines, size_t live, uint64_t round = 0) {
    std::string text;
    for (const std::string& line : lines) addStamped(text, line);
    const Locked l(g_linesLock);
    if (round && round != g_round.load()) return;
    for (size_t i = 0; i < std::min(live, lines.size()); ++i) g_recent[(g_recentSeq + 1) % kRecentLines] = lines[i], ++g_recentSeq;
    toFile(text);
}
void closeFile() {
    const Locked l(g_linesLock);
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_file = INVALID_HANDLE_VALUE, g_fileFailed = false;
}

void answer(std::string_view text, char* out, uint32_t size) {  // always closed, cut to fit
    if (!out || !size) return;
    const size_t n = std::min<size_t>(text.size(), size - 1);
    std::memcpy(out, text.data(), n);
    out[n] = 0;
}

// ---- values as text -------------------------------------------------------------------------------------------------------

float lowFloat(uint64_t cell) {
    const auto low = static_cast<uint32_t>(cell);
    float f;
    std::memcpy(&f, &low, sizeof(f));
    return f;
}
float highFloat(uint64_t cell) { return lowFloat(cell >> 32); }

// What a cell points to when that is a text: at least two printable letters and a 0 behind them; of a long one the first 64.
std::string textAt(uint64_t cell) {
    constexpr size_t kLongest = 64;
    if (cell < 0x10000 || cell > 0x7FFFFFFEFFFFull) return {};
    char part[kLongest + 1];
    size_t have = 0;
    while (have < sizeof(part)) {  // page by page: the text may end right before memory that cannot be read
        const uint64_t at = cell + have;
        const size_t n = std::min<size_t>(sizeof(part) - have, 0x1000 - (at & 0xFFF));
        if (!readMemory(reinterpret_cast<const void*>(static_cast<uintptr_t>(at)), part + have, n)) return {};
        have += n;
        const size_t end = static_cast<size_t>(std::find(part, part + have, '\0') - part);
        for (size_t i = 0; i < std::min(end, kLongest); ++i)
            if (part[i] < 0x20 || part[i] > 0x7E) return {};
        if (end < have) return end >= 2 ? std::string(part, end) : std::string();
    }
    return std::string(part, kLongest) + "...";
}
void anyText(std::string& out, uint64_t cell) {
    add(out, cell <= 0xFFFF ? "%llu" : "0x%llX", static_cast<unsigned long long>(cell));
    const std::string text = textAt(cell);
    if (!text.empty()) out += " \"" + text + "\"";
    const float f = lowFloat(cell), amount = std::fabs(f);
    if (amount >= 0.0001f && amount <= 1e7f) add(out, " (%g)", f);
}
int cellsFor(char letter) { return letter == 'e' || letter == 'v' ? 2 : 1; }

// ---- one watched call -------------------------------------------------------------------------------------------------------

struct Call {  // as it came: some natives write into their arguments
    uint64_t cells[kMostCells];
    int count;
    const uint64_t* results;
    int resultCount;
};

DWORD callThreadId(NativeCall* ask) {  // the code of a caught fault, 0: none
    DWORD code = 0;
    t_asking = true;
    __try {
        g_threadId(ask);
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
    }
    if (code == static_cast<DWORD>(EXCEPTION_STACK_OVERFLOW)) _resetstkoflw();  // a native ran: the stack must be able to say so again
    t_asking = false;
    return code;
}
// Of the game's script this thread carries now; 0: cannot tell. A fault leaves the game's lock taken like that of any other native, and it
// is a thread of the game that would keep it. Three faults are enough, not only three in a row: threads that get an answer must not keep
// those going that never do.
int threadId() {
    if (!g_threadId || g_threadIdFaults.load(std::memory_order_relaxed) >= kMostFaults) return 0;
    alignas(16) uint64_t none[4] = {}, result[kMostResults] = {};
    NativeCall ask{none, result, 0, 4};
    const uint32_t depth = lockDepth();
    const DWORD code = callThreadId(&ask);
    if (!code) return static_cast<int>(result[0]);
    giveLockBack(depth, "watch: asking for the script's thread");
    const int n = ++g_threadIdFaults;
    if (n == 1) say("watch: fault %08lX while asking for the script's thread, the line says thread 0", code);
    if (n == kMostFaults) say("watch: %d faults, the thread is not asked for any more in this run: all lines say thread 0", n);
    return 0;
}
uint64_t taskKind(const uint64_t* results) {  // the task a native has started: task, record of its type, hash of the type
    uint64_t task = 0, record = 0, hash = 0;
    if (!readMemory(results, &task, 8) || task < 0x10000 || !readMemory(reinterpret_cast<const void*>(task), &record, 8)) return 0;
    return record >= 0x10000 && readMemory(reinterpret_cast<const void*>(record + 0x10), &hash, 8) ? hash : 0;
}
uint64_t checksum(const uint64_t* cells, int count, uint64_t sum) {
    for (int i = 0; i < count; ++i) sum = (sum ^ cells[i]) * 0x100000001B3ull, sum ^= sum >> 29;
    return (sum ^ static_cast<uint64_t>(count)) * 0x100000001B3ull;
}
bool isNew(Entry& e, uint64_t sum, uint64_t round) {
    const Locked l(e.lock);
    if (round != g_round.load()) return false;  // what was seen belongs to a later watching
    const uint32_t n = e.written.load(std::memory_order_relaxed);
    if (!e.seen || n >= kMostLines || std::find(e.seen.get(), e.seen.get() + n, sum) != e.seen.get() + n) return false;
    e.seen[n] = sum;
    e.written.store(n + 1, std::memory_order_relaxed);
    return true;
}
void writeCall(Entry& e, const Call& c, uint64_t round) {
    // What the native gives back is what the table says, a call without a result leaves cells of an earlier one behind; but never more
    // cells than the game passed, whatever the table says.
    const std::string_view gives = e.line ? e.line->gives : "";
    const int wanted = !e.line ? 4 : gives.empty() ? 0 : cellsOf(e.line->gives);
    const int passed = c.results ? std::clamp(c.resultCount, 0, kMostResults) : 0;
    uint64_t results[kMostResults] = {};
    const int have = std::min(wanted, passed);
    if (have > 0) std::memcpy(results, c.results, static_cast<size_t>(have) * 8);
    if (!isNew(e, checksum(results, have, checksum(c.cells, c.count, 0xCBF29CE484222325ull)), round)) return;

    std::string line;
    add(line, "thread %d  ", threadId());
    line += e.name();
    line += '(' + valuesText(e.line ? e.line->takes : "", c.cells, c.count) + ')';
    if (have > 0) line += " = " + valuesText(gives, results, have);
    if (e.async && passed)
        if (const uint64_t kind = taskKind(c.results)) add(line, "  task type 0x%016llX", static_cast<unsigned long long>(kind));
    writeLines({line}, 1, round);
}
__declspec(noinline) void watchLines(NativeCall* call, Entry& e) {
    const uint64_t round = g_round.load();
    if (e.what.load() != kLines) return e.original(call);  // asked after the round: unmark() changes them the other way about
    Call c;
    c.count = call->cells ? std::min(call->count, kMostCells) : 0;
    std::memcpy(c.cells, call->cells, static_cast<size_t>(c.count) * 8);
    c.results = call->results, c.resultCount = call->resultCount;
    e.original(call);
    try {
        writeCall(e, c, round);
    } catch (const std::bad_alloc&) {  // one line less, but never an exception into the game
    }
}
void markFrame(int row) {
    const int64_t at = static_cast<int64_t>(frameNow()) - g_firstFrame.load(std::memory_order_relaxed);
    if (at >= 0 && at < kFrames) g_frames[static_cast<size_t>(row) * kFrameWords + static_cast<size_t>(at / 64)].fetch_or(1ull << (at % 64), std::memory_order_relaxed);
}
thread_local const Entry* t_answering = nullptr;  // whose answer this thread is in
// Asks the plugin's function. Never while the native itself runs, which may take seconds: so whoever takes the function away can wait for this.
void ask(Entry& e, uint64_t* cells, NativeCall* call, int after) {
    const Entry* const before = t_answering;
    ++e.asking;
    t_answering = &e;
    __try {
        if (const VincoAnswerFn answer = e.answer.load()) answer(e.with.load(), cells, call->count, call->results, call->resultCount, after);
    } __finally {
        t_answering = before;
        --e.asking;  // also when a fault leaves through here: or answerNative(id, null) would wait for good
    }
}
__declspec(noinline) void answered(NativeCall* call, Entry& e) {
    alignas(16) uint64_t cells[kMostCells] = {}, given[kMostCells] = {};  // some natives use whole vectors, or read more cells than are listed
    uint64_t* const theirs = call->cells;
    const size_t bytes = static_cast<size_t>(call->count) * 8;
    std::memcpy(cells, theirs, bytes);
    ask(e, cells, call, 0);
    std::memcpy(given, cells, bytes);
    call->cells = cells;
    __try {
        e.original(call);
    } __finally {
        call->cells = theirs;  // never leave the game with cells on a stack that is gone
    }
    for (int i = 0; i < call->count; ++i)
        if (cells[i] != given[i]) theirs[i] = cells[i];  // some natives write into their arguments
    ask(e, given, call, 1);
}
void watched(NativeCall* call, Entry* e) {
    if (e->answer.load(std::memory_order_relaxed) && call->count >= 0 && call->count <= kMostCells && (call->cells || !call->count) && !ours && !t_asking) return answered(call, *e);
    const int what = e->what.load(std::memory_order_relaxed);
    if (what != kNothing && call->count >= 0 && !ours && !t_asking) {  // below 0 a native is asked for its id
        e->calls.fetch_add(1, std::memory_order_relaxed);
        if (what == kCount) markFrame(static_cast<int>(e - g_entries));
        if (what == kLines && e->written.load(std::memory_order_relaxed) < kMostLines) return watchLines(call, *e);
    }
    e->original(call);
}

// ---- switching ---------------------------------------------------------------------------------------------------------------

// mov rdx, entry; mov rax, watched; jmp rax. For all entries in one go: written first, then only to be read and run.
bool ready() {
    if (g_entries) return true;
    int lines = 0;
    const NativeLine* const line = nativeLines(&lines);
    const int count = lines + kUnlisted;
    const size_t bytes = static_cast<size_t>(count) * kPieceBytes;
    Entry* const entries = new (std::nothrow) Entry[static_cast<size_t>(count)];
    auto* const code = entries ? static_cast<uint8_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) : nullptr;
    DWORD before = 0;
    bool ok = code != nullptr;
    if (ok) {
        std::memset(code, 0xCC, bytes);
        for (int i = 0; i < count; ++i) {
            uint8_t* const p = code + static_cast<size_t>(i) * kPieceBytes;
            const uint64_t entry = reinterpret_cast<uint64_t>(&entries[i]), to = reinterpret_cast<uint64_t>(&watched);
            p[0] = 0x48, p[1] = 0xBA, std::memcpy(p + 2, &entry, 8);
            p[10] = 0x48, p[11] = 0xB8, std::memcpy(p + 12, &to, 8);
            p[20] = 0xFF, p[21] = 0xE0;
        }
        ok = VirtualProtect(code, bytes, PAGE_EXECUTE_READ, &before) && FlushInstructionCache(GetCurrentProcess(), code, bytes);
    }
    if (!ok) {
        say("watch: no memory for %d natives (%lu)", count, GetLastError());
        if (code) VirtualFree(code, 0, MEM_RELEASE);
        delete[] entries;
        return false;
    }
    for (int i = 0; i < lines; ++i) {
        entries[i].id = line[i].id, entries[i].line = &line[i];
        entries[i].async = std::strstr(line[i].name, "_ASYNC") != nullptr;
    }
    g_entries = entries, g_entryCount = count, g_listed = lines, g_pieces = code, g_threadId = handlerOf(kThreadId);
    return true;
}
Entry* unlisted(uint64_t id) {  // the entry of a native that is not in the name table
    for (int i = g_listed; i < g_entryCount; ++i) {
        Entry& e = g_entries[i];
        if (e.id == id) return &e;
        if (e.id) continue;
        e.id = id;
        snprintf(e.idText, sizeof(e.idText), "0x%016llX", static_cast<unsigned long long>(id));
        return &e;
    }
    return nullptr;
}
bool canWatch(Entry& e) {
    if (!e.target) e.target = handlerOf(e.id);
    return e.target && !e.refused && !ownDetourOn(e.id);
}

// The detours of all of these with one commit. Only what is on afterwards counts as watched. The answer: how many.
int switchOn(const std::vector<Entry*>& list, What what) {
    Detours& d = detours();
    for (Entry* e : list) {
        if (!e->prepared) {
            Place p{};
            p.name = e->name();
            p.target = reinterpret_cast<void*>(e->target);
            p.replacement = g_pieces + static_cast<size_t>(e - g_entries) * kPieceBytes;
            p.original = reinterpret_cast<void**>(&e->original);
            p.listed = false;
            e->prepared = d.prepare(p);
            e->refused = !e->prepared;
        }
        e->calls.store(0);
        {
            const Locked l(e->lock);
            e->written.store(0);
        }
        if (e->prepared) d.wish(reinterpret_cast<void*>(e->target), true);
    }
    d.commit();
    int on = 0;
    for (Entry* e : list)
        if (e->prepared && d.isOn(reinterpret_cast<void*>(e->target))) e->what.store(what), ++on;
    return on;
}
void ownWay() { markFrame(g_entryCount); }
bool switchedOn(const Entry& e) { return e.prepared && detours().isOn(reinterpret_cast<void*>(e.target)); }
void unmark() {
    watch::wayCame.store(nullptr);
    for (int i = 0; i < g_entryCount; ++i) g_entries[i].what.store(kNothing);
    {
        const Locked l(g_linesLock);  // so that no line is half way when a reload closes the file
        ++g_round;
    }
    g_state.store(kNothing), g_natives = 0;
}
void switchOff() {
    unmark();
    Detours& d = detours();
    bool any = false;
    for (int i = 0; i < g_entryCount; ++i) {
        Entry& e = g_entries[i];
        if (e.prepared && !e.answer.load() && d.isOn(reinterpret_cast<void*>(e.target))) d.wish(reinterpret_cast<void*>(e.target), false), any = true;
    }
    if (const int stuck = any ? d.commit() : 0) say("watch: %d detours could not be taken away, they only pass the calls on", stuck);
}

// ---- totals ----------------------------------------------------------------------------------------------------------------------

struct Totals {
    uint64_t calls = 0;
    int natives = 0;  // that were called
    int seconds = 0;
};
// Writes how often each watched native was called, the most called first. Before unmark().
Totals writeTotals(const char* why) {
    struct Sum { uint64_t calls; const char* name; int frames, between; };  // in how many frames; in how many of those that our own ways left out
    const bool framed = g_state.load() == kCount && g_frames;
    const int all = framed ? static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(frameNow()) - g_firstFrame.load(), 0, kFrames)) : 0;
    const auto word = [](int row, int k) { return g_frames[static_cast<size_t>(row) * kFrameWords + static_cast<size_t>(k)].load(); };
    const auto of = [all](int k) { return all >= (k + 1) * 64 ? ~0ull : all <= k * 64 ? 0ull : (1ull << (all - k * 64)) - 1; };  // the frames of the count
    int left = 0;
    for (int k = 0; framed && k < kFrameWords; ++k) left += bitsOf(of(k) & ~word(g_entryCount, k));
    std::vector<Sum> sums;
    Totals t;
    int watchedNow = 0;
    for (int i = 0; i < g_entryCount; ++i) {
        if (g_entries[i].what.load() == kNothing) continue;
        ++watchedNow;
        const uint64_t n = g_entries[i].calls.load();
        int frames = 0, between = 0;
        for (int k = 0; framed && n && k < kFrameWords; ++k)
            frames += bitsOf(of(k) & word(i, k)), between += bitsOf(of(k) & word(i, k) & ~word(g_entryCount, k));
        if (n) sums.push_back({n, g_entries[i].name(), frames, between}), t.calls += n;
    }
    std::stable_sort(sums.begin(), sums.end(), [](const Sum& a, const Sum& b) { return a.calls > b.calls; });
    const double seconds = std::max(0.001, static_cast<double>(GetTickCount64() - g_since) / 1000.0);
    t.natives = static_cast<int>(sums.size()), t.seconds = static_cast<int>(std::lround(seconds));
    std::vector<std::string> lines(1);
    add(lines[0], "%s after %.1f s: %llu calls, %d of %d natives were called", why, seconds, static_cast<unsigned long long>(t.calls), t.natives, watchedNow);
    if (framed) add(lines[0], "; %d frames, our own ways left out %d", all, left);
    say("watch: %s", lines[0].c_str());
    if (framed) {  // the ones that would fill the gaps, for the log
        std::vector<Sum> best = sums;
        std::stable_sort(best.begin(), best.end(), [](const Sum& a, const Sum& b) { return a.between != b.between ? a.between > b.between : a.calls < b.calls; });
        for (size_t i = 0; i < std::min<size_t>(best.size(), 25); ++i)
            say("watch: in %d of %d frames, in %d of the %d left out, %llu calls: %s", best[i].frames, all, best[i].between, left, static_cast<unsigned long long>(best[i].calls), best[i].name);
    }
    for (const Sum& s : sums) {
        std::string line;
        add(line, "%10llu calls %9.1f per second  ", static_cast<unsigned long long>(s.calls), static_cast<double>(s.calls) / seconds);
        if (framed) add(line, "%5d frames %4d left out  ", s.frames, s.between);
        lines.push_back(line + s.name);
    }
    writeLines(lines, 101);  // for the menu the head and the first hundred: more would push the most called ones out
    return t;
}

const char* s(int n) { return n == 1 ? "" : "s"; }
int secondsSoFar() { return static_cast<int>((GetTickCount64() - g_since) / 1000); }

// PATTERN in capitals: a name, the beginning of names with a * behind it, or 0x and an id. False: it is none of these.
bool find(const std::string& pattern, std::vector<Entry*>& out) {
    if (pattern.size() > 2 && pattern[0] == '0' && pattern[1] == 'X') {
        if (pattern.size() > 18 || pattern.find_first_not_of("0123456789ABCDEF", 2) != std::string::npos) return false;
        const uint64_t id = std::strtoull(pattern.c_str() + 2, nullptr, 16);
        for (int i = 0; i < g_listed; ++i)
            if (g_entries[i].id == id) return out.push_back(&g_entries[i]), true;
        if (Entry* const e = id && handlerOf(id) ? unlisted(id) : nullptr) out.push_back(e);
        return !out.empty();
    }
    const bool begins = pattern.back() == '*';
    const size_t n = pattern.size() - (begins ? 1 : 0);
    for (int i = 0; i < g_listed; ++i) {
        const char* const name = g_entries[i].line->name;
        size_t k = 0;
        while (k < n && name[k] && (name[k] >= 'a' && name[k] <= 'z' ? name[k] - 32 : name[k]) == pattern[k]) ++k;
        if (k == n && (begins || !name[n])) out.push_back(&g_entries[i]);
    }
    return !out.empty();
}
std::string startNames(const char* pattern) {
    std::string p = pattern ? pattern : "";
    p.erase(0, std::min(p.find_first_not_of(" \t"), p.size()));
    p.erase(p.find_last_not_of(" \t") + 1);
    for (char& c : p)
        if (c >= 'a' && c <= 'z') c -= 32;
    if (p.empty()) return "no name given";
    if (g_state.load() == kCount) return "a count is running, stop it first";
    if (!ready()) return "nothing could be watched, see the log";
    std::vector<Entry*> fits, fresh;
    if (!find(p, fits)) return "no native fits this name";
    int room = kMostNatives - g_natives, wanted = 0;
    for (Entry* e : fits) {
        if (e->what.load() == kLines) continue;  // watched already
        ++wanted;
        if (room <= 0 || !canWatch(*e)) continue;
        if (!e->seen) e->seen.reset(new uint64_t[kMostLines]);
        fresh.push_back(e), --room;
    }
    if (!fresh.empty()) {
        if (!g_natives) g_since = GetTickCount64();
        g_natives += switchOn(fresh, kLines);
        if (g_natives) g_state.store(kLines);
    }
    int added = 0;
    for (const Entry* e : fresh) added += e->what.load() == kLines;
    say("watch: %d native%s, %d new, %d left out", g_natives, s(g_natives), added, wanted - added);
    if (!g_natives) return "nothing could be watched, see the log";
    std::string text;
    add(text, "%d native%s watched (%d new, %d left out)", g_natives, s(g_natives), added, wanted - added);
    return text;
}
std::string startCount(int seconds) {
    if (g_state.load() == kCount) return "a count is running, stop it first";
    if (g_state.load() == kLines) writeTotals("watching ended");
    unmark();  // the detours that are on already are needed again
    if (!ready()) return "nothing could be watched, see the log";
    std::vector<Entry*> all;
    for (int i = 0; i < g_listed; ++i)
        if (canWatch(g_entries[i])) all.push_back(&g_entries[i]);
    if (!g_frames) g_frames.reset(new (std::nothrow) std::atomic<uint64_t>[static_cast<size_t>(g_entryCount + 1) * kFrameWords]);
    if (!g_frames) return "no memory for the frames of a count";
    for (size_t i = 0; i < static_cast<size_t>(g_entryCount + 1) * kFrameWords; ++i) g_frames[i].store(0);
    g_firstFrame.store(INT32_MAX);  // nothing is marked until all of them are on
    const int on = all.empty() ? 0 : switchOn(all, kCount);
    if (!on) return switchOff(), "nothing could be watched, see the log";
    g_natives = on, g_since = GetTickCount64(), g_seconds = std::clamp(seconds, 1, kMostSeconds);
    g_state.store(kCount);
    g_firstFrame.store(frameNow() + 2);
    watch::wayCame.store(ownWay);
    std::string text;
    add(text, "counting %d native%s for %d s", on, s(on), g_seconds);
    say("watch: %s", text.c_str());
    return text;
}
std::string stop() {
    if (g_state.load() == kNothing) return "nothing is being watched";
    const Totals t = writeTotals(g_state.load() == kCount ? "count stopped" : "watching ended");
    switchOff();
    std::string text;
    add(text, "stopped after %d s, calls: %llu", t.seconds, static_cast<unsigned long long>(t.calls));
    return text;
}
}  // namespace

// Letters of the name table: i h f b one cell, e v two, everything else a cell as it is. With no letters, with c and a number, or when
// letters and cells do not fit together, every cell is shown as it is.
std::string valuesText(std::string_view letters, const uint64_t* cells, int count) {
    std::string out;
    if (!cells || count <= 0) return out;
    int fit = 0;
    for (const char c : letters) fit += cellsFor(c);
    const bool typed = !letters.empty() && letters[0] != 'c' && fit == count;
    for (int at = 0, i = 0; at < count; ++i) {
        if (at) out += ", ";
        const char letter = typed ? letters[static_cast<size_t>(i)] : 'a';
        const uint64_t cell = cells[at], next = cellsFor(letter) == 2 ? cells[at + 1] : 0;
        const auto whole = static_cast<unsigned long long>(cell);
        switch (letter) {
            case 'i': add(out, "%d", static_cast<int32_t>(cell)); break;
            case 'h': add(out, cell >> 32 ? "0x%016llX" : "0x%08llX", whole); break;
            case 'f': add(out, "%g", lowFloat(cell)); break;
            case 'b': out += (cell & 0xFF) ? "true" : "false"; break;
            case 'e':
                if (cell | next) add(out, "0x%llX:0x%llX", whole, static_cast<unsigned long long>(next));
                else out += "none";
                break;
            case 'v': add(out, "(%.2f, %.2f, %.2f)", lowFloat(cell), highFloat(cell), lowFloat(next)); break;
            default: anyText(out, cell);
        }
        at += cellsFor(letter);
    }
    return out;
}

// A native that is answered is not shown by the watcher: what it would tell is not what the game asked.
int answerNative(uint64_t id, VincoAnswerFn answer, void* with) {
    if (!answer) {
        for (int i = 0; i < g_entryCount; ++i) {
            Entry& e = g_entries[i];
            if (e.id != id || !e.answer.load()) continue;
            e.answer.store(nullptr);
            const int mine = t_answering == &e ? 1 : 0;  // taken away from inside itself: not waiting for that
            while (e.asking.load() > mine) Sleep(0);
            if (e.what.load() == kNothing) detours().wish(reinterpret_cast<void*>(e.target), false), detours().commit();
            return 1;
        }
        return 0;
    }
    if (!handlerOf(id) || !ready()) return 0;
    Entry* e = nullptr;
    for (int i = 0; i < g_listed && !e; ++i)
        if (g_entries[i].id == id) e = &g_entries[i];
    if (!e || e->answer.load() || !canWatch(*e)) return 0;
    if (!switchedOn(*e)) switchOn({e}, kNothing);
    if (!switchedOn(*e)) return say("answers: %s cannot be reached", e->name()), 0;
    e->with.store(with), e->answer.store(answer);
    say("answers: %s", e->name());
    return 1;
}
void watchNames(const char* pattern, char* out, uint32_t size) { answer(startNames(pattern), out, size); }
void watchCount(int seconds, char* out, uint32_t size) { answer(startCount(seconds), out, size); }
void watchStop(char* out, uint32_t size) { answer(stop(), out, size); }
int watchText(char* out, uint32_t size) {
    const int state = g_state.load();
    if (!out || !size) return state;
    std::string text;
    if (state == kNothing) text = "off";
    else if (state == kLines) add(text, "%d native%s watched for %d s", g_natives, s(g_natives), secondsSoFar());
    else add(text, "counting %d native%s, %d of %d s", g_natives, s(g_natives), std::min(secondsSoFar(), g_seconds), g_seconds);
    answer(text, out, size);
    return state;
}
uint64_t watchNext(uint64_t after, char* out, uint32_t size) {
    const Locked l(g_linesLock);
    if (after >= g_recentSeq) return 0;
    const uint64_t next = g_recentSeq - after > kRecentLines ? g_recentSeq - kRecentLines + 1 : after + 1;
    answer(g_recent[next % kRecentLines], out, size);
    return next;
}
void watchTick() {
    if (g_state.load(std::memory_order_relaxed) != kCount || GetTickCount64() - g_since < static_cast<uint64_t>(g_seconds) * 1000) return;
    const Totals t = writeTotals("count finished");
    switchOff();
    std::string text;
    add(text, "Count finished, calls: %llu", static_cast<unsigned long long>(t.calls));
    text += ". The list is on the Signals page and in VINCO_Trace";
    overlay::notify(text.c_str());
}
void watch::resetAfterPlugin() {
    for (int i = 0; i < g_entryCount; ++i)
        if (g_entries[i].answer.load()) answerNative(g_entries[i].id, nullptr, nullptr);
    if (g_state.load() != kNothing) stop();
    closeFile();
    const Locked l(g_linesLock);
    for (std::string& line : g_recent) line.clear();
    g_recentSeq = 0;  // the next plugin asks from 0 on
}

}  // namespace vinco
