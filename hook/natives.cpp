#include "natives.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <utility>

#include "crash.h"
#include "log.h"

namespace vinco {
namespace {

constexpr NativeLine kLines[] = {
#include "native_table.inc"
};
constexpr int kLineCount = static_cast<int>(std::size(kLines));

// ---- the table --------------------------------------------------------------------------------------------------------------------
// One slot for each native: everything a call needs is found with one look. The keys are complete after the start and never change.

enum Told : uint8_t { kToldPlace = 1, kToldUnknown = 2, kToldCount = 4, kToldFault = 8 };  // log lines that come once for each native

struct Slot {
    uint64_t id = 0;                 // 0: empty, no native has it
    NativeHandler place = nullptr;   // in the game, a detour may sit in front; null: this game has none
    NativeHandler call = nullptr;    // what we call: the place, or the original behind a detour of our own
    const NativeLine* line = nullptr;
    int faults = 0;                  // in a row; script thread only
    bool ownDetour = false;
    std::atomic<uint8_t> told{0};
};

constexpr size_t kSlots = 16384, kMostKeys = kSlots * 3 / 4;
constexpr size_t kMostUnknown = 4096;  // ids outside of the table that get their line in the log
static_assert(kLineCount < static_cast<int>(kMostKeys) - 2000, "room for natives that are not in the list");

class Table {
public:
    Table() {
        for (int i = 0; i < kLineCount; ++i) {
            if (Slot* s = add(kLines[i].id)) s->line = &kLines[i];
            byName_[i] = static_cast<uint16_t>(i);
        }
        std::sort(byName_, byName_ + kLineCount, [](uint16_t a, uint16_t b) { return std::strcmp(kLines[a].name, kLines[b].name) < 0; });
    }
    Slot* find(uint64_t id) {
        for (size_t at = placeFor(id);; at = (at + 1) % kSlots) {
            if (slots_[at].id == id) return id ? &slots_[at] : nullptr;
            if (!slots_[at].id) return nullptr;
        }
    }
    Slot* add(uint64_t id) {  // null: full, or no id
        if (!id) return nullptr;
        size_t at = placeFor(id);
        while (slots_[at].id && slots_[at].id != id) at = (at + 1) % kSlots;
        if (!slots_[at].id) {
            if (keys_ >= kMostKeys) return nullptr;
            slots_[at].id = id, ++keys_;
        }
        return &slots_[at];
    }
    const NativeLine* named(const char* name) const {
        const auto end = byName_ + kLineCount;
        const auto at = std::lower_bound(byName_, end, name, [](uint16_t i, const char* n) { return std::strcmp(kLines[i].name, n) < 0; });
        return at != end && std::strcmp(kLines[*at].name, name) == 0 ? &kLines[*at] : nullptr;
    }
    Slot* begin() { return slots_; }
    Slot* end() { return slots_ + kSlots; }

private:
    static size_t placeFor(uint64_t id) { return static_cast<size_t>((id ^ id >> 32) % kSlots); }  // ids are as good as random

    Slot slots_[kSlots];
    uint16_t byName_[kLineCount];
    size_t keys_ = 0;
};

// Made at the first question, never taken down: a thread may still ask while the game ends.
Table& table() {
    static Table& t = *new Table;
    return t;
}

// ---- finding the handlers ------------------------------------------------------------------------------------------------------------
// A handler starts by comparing its argument count with 0; for the negative case it has a side path that writes its own id.

constexpr uint32_t kCompareWithin = 0x50, kBranchWithin = 12, kSideBytes = 24, kIdWithin = 14, kShortest = 0x10;

template <class T>
T at(const uint8_t* p) {
    T value;
    std::memcpy(&value, p, sizeof value);
    return value;
}

// The id in the side path at `side`, 0: none there. kSideBytes can be read.
uint64_t idIn(const uint8_t* side) {
    for (uint32_t i = 0; i < kIdWithin; ++i)  // mov r64, imm64
        if ((side[i] == 0x48 || side[i] == 0x49) && side[i + 1] >= 0xB8 && side[i + 1] <= 0xBF) return at<uint64_t>(side + i + 2);
    return 0;
}

uint64_t idOfFunction(const uint8_t* function, uint32_t length, const uint8_t* text, uint64_t textSize) {
    const uint8_t* const textEnd = text + textSize;
    for (uint32_t i = 0; i < kCompareWithin && i + 4 <= length; ++i) {
        if (at<uint32_t>(function + i) != 0x00107983u) continue;  // cmp dword ptr [rcx+10h], 0
        for (uint32_t j = i + 4; j < i + 4 + kBranchWithin && j < length; ++j) {
            const uint8_t* const p = function + j;
            const uint8_t* side;
            if (p[0] == 0x78 && textEnd - p >= 2) side = p + 2 + static_cast<int8_t>(p[1]);  // js
            else if (p[0] == 0x0F && textEnd - p >= 6 && p[1] == 0x88) side = p + 6 + at<int32_t>(p + 2);
            else continue;
            if (side < text || side > textEnd || textEnd - side < static_cast<ptrdiff_t>(kSideBytes)) continue;
            if (const uint64_t id = idIn(side)) return id;
        }
        return 0;  // only the first comparison counts
    }
    return 0;
}

void readCode(const Image& image, NativeScan& out) {
    const uint64_t first = static_cast<uint64_t>(image.text - image.base), last = first + image.textSize;
    for (size_t i = 0; i < image.functionCount; ++i) {
        const RUNTIME_FUNCTION& f = image.functions[i];
        ++out.functions;
        if (f.BeginAddress < first || f.EndAddress > last || f.EndAddress < f.BeginAddress || f.EndAddress - f.BeginAddress < kShortest) continue;
        uint8_t* const function = image.base + f.BeginAddress;
        if (const uint64_t id = idOfFunction(function, f.EndAddress - f.BeginAddress, image.text, image.textSize))
            out.natives.push_back({id, reinterpret_cast<NativeHandler>(function)});
    }
}

uint32_t readCodeGuarded(const Image& image, NativeScan& out) {
    Fault fault;
    __try {
        readCode(image, out);
        return 0;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
        return fault.code;
    }
}

// ---- the game's lock around its natives (native_guard.h) --------------------------------------------------------------------------------
// Found and checked once, by the first thread that asks. Which index the game gives a thread is learnt once on each of them, because the
// watcher asks on all script threads of the game at once. Off for all of them when something does not look as expected.

SRWLOCK g_guardLock = SRWLOCK_INIT;  // while the first one looks
vhguard::Lock g_guard;               // without an index; does not change any more once the state is 1
std::atomic<int> g_guardState{0};    // 0 not looked yet, 1 on, -1 off
std::atomic<uint32_t> g_guardFixes{0}, g_guardMisses{0};  // counted apart: many good ones must not use up the lines about a bad one
thread_local vhguard::Lock t_guard;  // the same with the index of this thread, ready() once it was learnt

bool guardFind(int* agreed) {
    __try {
        return findGameLock(g_guard, *agreed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool guardLearn(vhguard::Lock& lock) {
    __try {
        return vhguard::learnMe(lock);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
int guardStart() {  // the state when it is over
    AcquireSRWLockExclusive(&g_guardLock);
    int state = g_guardState.load();
    if (!state) {
        int agreed = 0;
        state = guardFind(&agreed) ? 1 : -1;
        say(state == 1 ? "native guard: on (lock game+0x%llX, %d handlers agree)" : "native guard: off, the natives' lock was not recognised (game+0x%llX, %d handlers agree)",
            static_cast<unsigned long long>(g_guard.object ? g_guard.object - reinterpret_cast<uintptr_t>(gameBase()) : 0), agreed);
        g_guardState.store(state);
    }
    ReleaseSRWLockExclusive(&g_guardLock);
    return state;
}

// ---- the call ----------------------------------------------------------------------------------------------------------------------------

std::atomic<uint64_t> g_running{0};

bool callGuarded(NativeHandler handler, NativeCall* call, Fault* fault) {
    __try {
        handler(call);
        return true;
    } __except (keepFault(GetExceptionInformation(), fault)) {
        afterFault(*fault);
        return false;
    }
}

// Ids the table does not know have a list of their own.
class UnknownIds {
public:
    enum Answer { kFirst, kAgain, kFull, kFullAgain };
    Answer note(uint64_t id, uint8_t what) {
        const Hold hold(lock_);
        const auto known = told_.find(id);
        if (known == told_.end()) {
            if (told_.size() >= kMostUnknown) return std::exchange(full_, true) ? kFullAgain : kFull;
            told_[id] = what;
            return kFirst;
        }
        if (known->second & what) return kAgain;
        known->second |= what;
        return kFirst;
    }

private:
    struct Hold {
        explicit Hold(SRWLOCK& l) : lock(l) { AcquireSRWLockExclusive(&lock); }
        ~Hold() { ReleaseSRWLockExclusive(&lock); }
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;
        SRWLOCK& lock;
    };
    SRWLOCK lock_ = SRWLOCK_INIT;
    std::unordered_map<uint64_t, uint8_t> told_;
    bool full_ = false;
};

// Is this the first time that this is told about this native?
bool firstTime(Slot* slot, uint64_t id, uint8_t what) {
    if (slot) return !(slot->told.load(std::memory_order_relaxed) & what) && !(slot->told.fetch_or(what) & what);
    static UnknownIds& unknown = *new UnknownIds;
    const UnknownIds::Answer a = unknown.note(id, what);
    if (a == UnknownIds::kFull) say("natives: %zu ids that nobody knows were asked for, more of them are not written any more", kMostUnknown);
    return a == UnknownIds::kFirst;
}

const char* nameOf(uint64_t id, const Slot* slot, char (&text)[128]) {
    PlainText out(text, sizeof text);
    if (slot && slot->line) out.add(slot->line->name);
    else out.add("0x").hex(id, 16);
    return text;
}

int refuse(int answer, Slot* slot, uint64_t id, int count) {
    char name[128];
    if (answer == VINCO_CALL_NOT_HERE && firstTime(slot, id, kToldPlace))
        say("native %s: called outside of a script, so it was not called", nameOf(id, slot, name));
    else if (answer == VINCO_CALL_UNKNOWN && firstTime(slot, id, kToldUnknown))
        say("native %s: this game has none, so calls of it give zeros", nameOf(id, slot, name));
    else if (answer == VINCO_CALL_BAD_COUNT && firstTime(slot, id, kToldCount))
        say("native %s: %d argument cells, 0 to %d are possible, so it was not called", nameOf(id, slot, name), count, kMostCells);
    return answer;
}

}  // namespace

// ---- names ---------------------------------------------------------------------------------------------------------------------------------

const NativeLine* nativeLine(uint64_t id) {
    const Slot* s = table().find(id);
    return s ? s->line : nullptr;
}
const NativeLine* nativeNamed(const char* upperCase) { return upperCase ? table().named(upperCase) : nullptr; }
const NativeLine* nativeLines(int* count) {
    if (count) *count = kLineCount;
    return kLines;
}
int cellsOf(const char* letter) {
    if (!letter || !*letter) return 0;
    if (*letter == 'e' || *letter == 'v') return 2;
    if (*letter != 'c') return 1;
    int cells = 0;
    for (++letter; *letter >= '0' && *letter <= '9' && cells < 1000; ++letter) cells = cells * 10 + (*letter - '0');
    return std::max(cells, 1);
}

// ---- the start -----------------------------------------------------------------------------------------------------------------------------

NativeScan scanNatives(const Image& image) {
    NativeScan scan;
    if (!image.text || !image.functions) return scan;
    scan.natives.reserve(8192);
    scan.fault = readCodeGuarded(image, scan);
    auto& n = scan.natives;
    std::sort(n.begin(), n.end(), [](const FoundNative& a, const FoundNative& b) { return a.id < b.id; });
    size_t kept = 0;
    for (size_t i = 0, next; i < n.size(); i = next) {
        for (next = i + 1; next < n.size() && n[next].id == n[i].id;) ++next;
        if (next == i + 1) n[kept++] = n[i];
        else ++scan.doubles;
    }
    n.resize(kept);
    return scan;
}

void bindNatives(const FoundNative* natives, size_t count) {
    size_t left = 0;
    for (size_t i = 0; i < count; ++i) {
        Slot* const s = table().add(natives[i].id);
        if (s) s->place = s->call = natives[i].handler;
        else ++left;
    }
    if (left) say("natives: no room for %zu that are not in our list", left);
}

bool startNatives(DWORD atMost, DWORD again) {
    const ULONGLONG start = GetTickCount64();
    for (;;) {
        LARGE_INTEGER rate, from, to;
        QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&from);
        const NativeScan scan = scanNatives(gameImage());
        QueryPerformanceCounter(&to);
        const auto has = [&](uint64_t id) {
            return std::any_of(scan.natives.begin(), scan.natives.end(), [&](const FoundNative& n) { return n.id == id; });
        };
        const bool all = has(kPlayerPedId) && has(kGetFrameCount) && has(kGetIdOfThisThread);
        const ULONGLONG gone = GetTickCount64() - start;
        const bool whole = all && !scan.fault, last = gone >= atMost;
        if (whole || (all && last)) bindNatives(scan.natives.data(), scan.natives.size());
        if (whole || last)
            say("natives: %zu found in %zu functions, %zu ids double, %.0f ms (%llu ms after the first look)%s", scan.natives.size(), scan.functions, scan.doubles,
                static_cast<double>(to.QuadPart - from.QuadPart) * 1000 / static_cast<double>(rate.QuadPart), static_cast<unsigned long long>(gone),
                whole        ? ""
                : all        ? ". The game's code could not be read to its end: the natives behind that place are missing in this run"
                : scan.fault ? ". The game's code could not be read to its end: VINCO stays off"
                             : ". The three that the tick needs are not all among them: VINCO stays off");
        if (whole || last) return all;
        Sleep(static_cast<DWORD>(std::min<ULONGLONG>(again, atMost - gone)));
    }
}

void bindOriginal(uint64_t id, NativeHandler original) {
    Slot* const s = table().find(id);
    if (s && s->place && original) s->call = original, s->ownDetour = true;
}

NativeHandler handlerOf(uint64_t id) {
    const Slot* s = table().find(id);
    return s ? s->place : nullptr;
}
int hasNative(uint64_t id) { return handlerOf(id) ? 1 : 0; }
bool ownDetourOn(uint64_t id) {
    const Slot* s = table().find(id);
    return s && s->ownDetour;
}
uint64_t runningNative() { return g_running.load(std::memory_order_relaxed); }

// ---- the lock ------------------------------------------------------------------------------------------------------------------------------

bool findGameLock(vhguard::Lock& lock, int& agreed) {
    const auto lo = reinterpret_cast<uintptr_t>(gameBase());
    const uintptr_t hi = lo + gameSize();
    std::vector<uintptr_t> at;
    for (const Slot& s : table()) {
        if (s.place) at.push_back(reinterpret_cast<uintptr_t>(s.place));
        if (at.size() >= 512) break;
    }
    return lo && vhguard::find(at.size(), [&](size_t i) { return at[i]; }, [&](uintptr_t p, size_t n) { return p >= lo && p < hi && n <= hi - p; }, lock, &agreed);
}

uint32_t lockDepth() {
    int state = g_guardState.load();
    if (state < 0 || !gameBase()) return 0;
    if (!t_guard.ready()) {
        if (!state) state = guardStart();
        if (state != 1) return 0;
        vhguard::Lock mine = g_guard;
        if (!guardLearn(mine)) {  // not the lock it was taken for
            if (g_guardState.exchange(-1) == 1) say("native guard: off, the natives' lock gave no index for a thread");
            return 0;
        }
        t_guard = mine;
    }
    return vhguard::depthOf(t_guard);
}

void giveLockBack(uint32_t before, const char* what) {
    if (g_guardState.load() != 1) return;
    const int n = vhguard::unwind(t_guard, before);  // nothing on a thread that never asked for its depth
    if (!n) return;
    // The guard stops early when the lock does not go down as it should. Then it may still be ours, and the log has to name the reason
    // before the game's watchdog ends the game.
    const uint32_t now = vhguard::depthOf(t_guard);
    if (now == before) {
        if (++g_guardFixes <= 20) say("native guard: %s left the game's lock taken (%dx): given back, the game goes on", what, n);
    } else if (++g_guardMisses <= 20) {
        say("native guard: %s left the game's lock taken: tried to give it back (%dx), but it is held %ux instead of %ux; the game may end within a minute", what, n, now, before);
    }
}

// ---- the call ------------------------------------------------------------------------------------------------------------------------------

int callNative(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault) {
    if (fault) *fault = 0;
    const auto clear = [result] {
        if (result) std::memset(result, 0, kResultCells * sizeof(uint64_t));
    };
    Slot* const slot = table().find(id);
    const int no = !inScript() ? VINCO_CALL_NOT_HERE
                   : count < 0 || count > kMostCells || (count && !cells) ? VINCO_CALL_BAD_COUNT
                   : !slot || !slot->call ? VINCO_CALL_UNKNOWN
                   : slot->faults >= kMostFaults ? VINCO_CALL_CUT_OFF : VINCO_CALL_DONE;
    if (no != VINCO_CALL_DONE) return clear(), refuse(no, slot, id, count);

    // Cells of our own: some handlers read more than their line in the list says, and some write into them. On multiples of 16, because
    // the game stores whole vectors in one go.
    alignas(16) uint64_t taken[kMostCells] = {};
    alignas(16) uint64_t given[kResultCells] = {};
    if (count) std::memcpy(taken, cells, static_cast<size_t>(count) * sizeof(uint64_t));
    clear();  // not before: a plugin may give the same array for the cells and the results
    NativeCall call{taken, given, count, kPassedResults};
    const uint32_t depth = lockDepth();
    const uint64_t outer = g_running.exchange(id, std::memory_order_relaxed);
    Fault what;
    const bool done = callGuarded(slot->call, &call, &what);
    g_running.store(outer, std::memory_order_relaxed);
    if (done) {
        slot->faults = 0;
        if (result) std::memcpy(result, given, sizeof given);
        return VINCO_CALL_DONE;
    }

    char name[128];
    nameOf(id, slot, name);
    giveLockBack(depth, name);
    if (fault) *fault = what.code;
    ++slot->faults;
    if (firstTime(slot, id, kToldFault)) {
        char text[512];
        PlainText out(text, sizeof text);
        tellFault(what, out);
        say("native %s: %s (doing: %s)", name, text, *doing() ? doing() : "-");
    }
    if (slot->faults >= kMostFaults) say("native %s: %d faults in a row, it is not called any more in this run", name, slot->faults);
    return VINCO_CALL_FAULT;
}

}  // namespace vinco
