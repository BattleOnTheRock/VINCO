// New people, vehicles, things and weapons: starting the game's tasks, holding them, telling when they are done. See tasks.h.
//
// Who may do what: everything here runs on the thread of the running tick, so nothing needs a lock. That thread may be another one at the
// next tick, so nothing found through the thread's storage is kept but the number of the slot.
#include "tasks.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "crash.h"
#include "inner.h"

namespace vinco::tasks {
namespace {

void* const* windowsSlots() { return reinterpret_cast<void* const*>(__readgsqword(0x58)); }
uint64_t windowsNow() { return GetTickCount64(); }

// ---- log: a script may ask in every tick, so each reason has a limit ------------------------------------------------
enum Reason { kWrongBuild, kNotInScript, kBadRequest, kFull, kNoBlock, kNoType, kNoTask, kNotHeld, kRefused, kTooLate, kLost, kReasons };
constexpr int kLinesAtOnce = 5;
constexpr uint64_t kLinesPer = 10000;  // ms

struct Limit {
    uint64_t since = 0;
    int lines = 0, leftOut = 0;
    char last[300] = {};  // the last one that was left out
};

void report(Reason reason, _Printf_format_string_ const char* format, ...);

// ---- reading the game -----------------------------------------------------------------------------------------------
bool plausible(uint64_t p) { return p > 0xFFFF && p < 0x7FFFFFFF0000ull && (p & 7) == 0; }

bool inGame(uint64_t p) {
    const uint64_t base = reinterpret_cast<uint64_t>(gameBase());
    return base && p >= base && p - base < gameSize();
}

// Under a guard, for pointers that are known to be good: the guard is for the day they are not. No question to Windows.
bool peekBytes(uint64_t from, void* to, size_t bytes) {
    __try {
        std::memcpy(to, reinterpret_cast<const void*>(from), bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
enum class Read { kKnown, kAsk };  // kAsk: Windows is asked first, for pointers nobody has proven
template <class T>
bool get(Read how, uint64_t from, T* to) {
    return how == Read::kAsk ? readMemory(reinterpret_cast<const void*>(from), to, sizeof(T)) : peekBytes(from, to, sizeof(T));
}

// ---- calls into the game: false after a fault, and the game's lock is then back where it was ------------------------
bool callProgram(uint64_t function, uint64_t context, uint64_t* program) {
    const uint32_t before = lockDepth();
    Fault fault;
    __try {
        *program = reinterpret_cast<uint64_t (*)(uint64_t)>(function)(context);
        return true;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);  // code of the game ran: its stack may have run out, and must be able to say so again
    giveLockBack(before, "the running script");
    return false;
}
bool callHold(uint64_t* holder, uint64_t task) {
    const uint32_t before = lockDepth();
    Fault fault;
    __try {
        reinterpret_cast<void (*)(uint64_t*, uint64_t)>(gameBase() + kHold)(holder, task);
        return true;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    giveLockBack(before, "holding a task");
    return false;
}
bool callLetGo(uint64_t* holder) {
    const uint32_t before = lockDepth();
    Fault fault;
    __try {
        reinterpret_cast<void (*)(uint64_t*)>(gameBase() + kLetGo)(holder);
        return true;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    giveLockBack(before, "letting a task go");
    return false;
}

// ---- the game's thread block, and the script that runs --------------------------------------------------------------
constexpr int kSlots = 128;
constexpr uint64_t kBlockHeap = 0x1470, kBlockContext = 0x1478;
constexpr uint64_t kProgramCount = 0x144, kProgramTable = 0x148;

struct Script {
    uint64_t program = 0, table = 0;
    uint32_t count = 0;
};

// Is this the game's block of this thread? With `script`: also which script runs, which calls into the game.
bool isBlock(Read how, uint64_t block, Script* script) {
    uint64_t context = 0, functions = 0, fifth = 0;
    if (!plausible(block) || !get(how, block + kBlockContext, &context) || !plausible(context)) return false;
    if (!get(how, context, &functions) || !inGame(functions) || (functions & 7)) return false;
    if (!get(how, functions + 0x20, &fifth) || !inGame(fifth)) return false;
    if (!script) return true;
    Script s;
    if (!callProgram(fifth, context, &s.program) || !plausible(s.program)) return false;
    if (!get(how, s.program + kProgramCount, &s.count) || !s.count) return false;
    if (!get(how, s.program + kProgramTable, &s.table) || !plausible(s.table)) return false;
    *script = s;
    return true;
}

// ---- the number of a task's type in a script ------------------------------------------------------------------------
struct Entry {  // of the script's table: one for each module it uses
    uint64_t module, unused;
    uint32_t first, end;  // the numbers of the module's types
};
static_assert(sizeof(Entry) == 24);
constexpr uint32_t kMostEntries = 64;
constexpr uint32_t kMostTypes = 1u << 20;  // more in one module: not a table
constexpr uint64_t kModuleTypes = 0x30, kTypeBytes = 136, kTypeHash = 0x10;

struct Known {  // what was found for one script
    Script script;
    uint64_t searched = 0, used = 0;
    struct Type {
        uint32_t token = 0;  // 0: this script has none
        uint32_t entry = 0;
        Entry was = {};
        uint64_t types = 0, record = 0;
    } types[kKinds];
};

// ---- tickets --------------------------------------------------------------------------------------------------------
struct alignas(32) Holder {  // the game writes into it
    uint64_t cells[4] = {};
};
enum class State { kFree, kUnderWay, kDone, kFailed };
struct Ticket {
    uint32_t number = 0;
    State state = State::kFree;
    Kind kind = kObject;
    bool dropped = false;  // its plugin is gone: only looked after until it can be let go
    int faults = 0;
    uint64_t since = 0;  // when it was asked for, later when it ended
    VincoRef made = {};
    Holder* holder = nullptr;  // kept for the next task of this place, or given up for good. Nothing is freed when the process ends
};

struct Part {  // all that lasts
    int slot = -1;
    bool searchedBefore = false;
    uint64_t searched = 0;
    Known known[8];
    Ticket tickets[kAtOnce];
    int inUse = 0;  // tickets that are not free
    uint32_t last = 0;
    Limit limits[kReasons];
    bool wrongBuildSaid = false;
};
Part part;

// How many were left out, as soon as their time is over: also when the same reason never comes again.
void sayLeftOut(Limit& l, uint64_t now) {
    if (!l.leftOut || now - l.since < kLinesPer) return;
    say("tasks: %d more of these were left out, the last one: %s", l.leftOut, l.last);
    l.leftOut = 0;
}
void report(Reason reason, const char* format, ...) {
    const uint64_t now = seams.now();
    Limit& l = part.limits[reason];
    sayLeftOut(l, now);
    if (now - l.since >= kLinesPer) l.since = now, l.lines = 0;
    char text[sizeof l.last];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    if (l.lines >= kLinesAtOnce) {
        ++l.leftOut;
        std::memcpy(l.last, text, sizeof text);
        return;
    }
    // The last one says it at once: the game may end before the number of the rest is written.
    const bool full = ++l.lines == kLinesAtOnce;
    say("tasks: %s%s", text, full ? " (more of these in the next seconds are only counted)" : "");
}

// Finds the block of this thread. The slot is remembered: from then on it is only looked whether it still holds one.
bool findBlock(uint64_t* block, Script* script) {
    void* const* slots = seams.threadSlots();
    if (!slots) return false;
    if (part.slot >= 0) {
        const uint64_t at = reinterpret_cast<uint64_t>(slots + part.slot);
        if (peekBytes(at, block, sizeof *block) && isBlock(Read::kKnown, *block, script)) return true;
    }
    const uint64_t now = seams.now();
    if (part.searchedBefore && now - part.searched < kSearchAgainAfter) return false;  // it is slow, and callers ask again and again
    part.searchedBefore = true, part.searched = now;

    // How many slots there are is not known, so the page behind the first one may be missing.
    uint64_t values[kSlots] = {};
    const uint64_t from = reinterpret_cast<uint64_t>(slots);
    const size_t first = static_cast<size_t>(std::min<uint64_t>(kSlots, (0x1000 - (from & 0xFFF)) / 8));
    if (!readMemory(slots, values, first * 8)) return false;
    if (first < kSlots && !readMemory(slots + first, values + first, (kSlots - first) * 8)) std::fill(values + first, values + kSlots, 0);
    for (int i = 0; i < kSlots; ++i) {
        Script any;
        if (!isBlock(Read::kAsk, values[i], &any)) continue;
        if (part.slot != i) say("tasks: the game's thread block is in slot %d", i);
        part.slot = i, part.searchedBefore = false;
        *block = values[i];
        if (script) *script = any;
        return true;
    }
    return false;
}

// All four types in one pass. A script has several modules; the first one that knows a type counts.
void searchTypes(Known& k, uint64_t now) {
    Entry entries[kMostEntries];
    const uint32_t count = std::min(k.script.count, kMostEntries);
    for (auto& t : k.types) t = {};
    k.searched = now;
    if (!readMemory(reinterpret_cast<const void*>(k.script.table), entries, count * sizeof(Entry))) return;
    int missing = kKinds;
    for (uint32_t e = 0; e < count && missing; ++e) {
        const Entry& entry = entries[e];
        if (!plausible(entry.module) || entry.end <= entry.first || entry.end - entry.first > kMostTypes) continue;
        uint64_t types = 0, hash = 0;
        if (!peekBytes(entry.module + kModuleTypes, &types, sizeof types) || !plausible(types)) continue;
        if (!readMemory(reinterpret_cast<const void*>(types + kTypeHash), &hash, sizeof hash)) continue;  // once for each table
        const uint32_t n = entry.end - entry.first;
        for (uint32_t i = 0; i < n && missing; ++i) {
            const uint64_t record = types + i * kTypeBytes;
            if (!peekBytes(record + kTypeHash, &hash, sizeof hash)) break;
            for (int kind = 0; kind < kKinds; ++kind) {
                Known::Type& t = k.types[kind];
                if (hash != kTypes[kind].type || t.token || entry.first + i == 0) continue;
                t = {entry.first + i, e, entry, types, record}, --missing;
            }
        }
    }
}

// Still the same script behind the same address? Scripts end, and another one may get their memory.
bool stillThere(const Known& k, const Known::Type& t, uint64_t type) {
    Entry entry = {};
    uint64_t types = 0, hash = 0;
    return peekBytes(k.script.table + t.entry * sizeof(Entry), &entry, sizeof entry) && std::memcmp(&entry, &t.was, sizeof entry) == 0 &&
           peekBytes(entry.module + kModuleTypes, &types, sizeof types) && types == t.types &&
           peekBytes(t.record + kTypeHash, &hash, sizeof hash) && hash == type;
}

uint32_t tokenOf(const Script& script, Kind kind) {
    const uint64_t now = seams.now();
    Known* k = nullptr;
    Known* oldest = &part.known[0];
    for (Known& c : part.known) {
        if (c.script.program == script.program) k = &c;
        if (c.used < oldest->used) oldest = &c;
    }
    const bool same = k && k->script.table == script.table && k->script.count == script.count;
    if (same) {
        const Known::Type& t = k->types[kind];
        const bool good = t.token ? stillThere(*k, t, kTypes[kind].type) : now - k->searched < kSearchAgainAfter;
        if (good) {
            k->used = now;
            return t.token;
        }
    }
    if (!k) k = oldest;
    *k = {};
    k->script = script, k->used = now;
    searchTypes(*k, now);
    return k->types[kind].token;
}

// ---- the tasks that are held ----------------------------------------------------------------------------------------
struct Heap {  // where the game keeps its tasks; they move, so the place is worked out at every look
    uint64_t slots = 0;
    uint32_t slotBytes = 0;
};
bool findHeap(Heap* out) {
    uint64_t block = 0, heap = 0;
    return findBlock(&block, nullptr) && peekBytes(block + kBlockHeap, &heap, sizeof heap) && plausible(heap) &&
           peekBytes(heap + 0x1610, &out->slots, sizeof out->slots) && plausible(out->slots) &&
           peekBytes(heap + 0x161C, &out->slotBytes, sizeof out->slotBytes) && out->slotBytes >= 8 && out->slotBytes <= 0x1000;
}

enum class Seen { kUnderWay, kMade, kRefused, kFault };
constexpr uint8_t kStatusDone = 5;   // 3: under way
constexpr int kMostFaults = 3;       // in a row: each one is seen and reported by the layer, so no more are risked

Seen look(const Heap& heap, uint32_t handle, VincoRef* made) {
    __try {
        const auto* slot = reinterpret_cast<const volatile uint64_t*>(heap.slots + uint64_t{(handle >> 4) & 0xFFFFFF} * heap.slotBytes);
        const uint64_t value = *slot;
        const uint64_t task = value & 0x00FFFFFFFFFFFFFFull;
        if (!plausible(task)) return Seen::kUnderWay;  // nothing in it just now
        const uint8_t status = *reinterpret_cast<const volatile uint8_t*>(task + 0x12);
        const uint64_t refused = *reinterpret_cast<const volatile uint64_t*>(task + 0x20);
        const VincoRef thing = {*reinterpret_cast<const volatile uint64_t*>(task + 0x28), *reinterpret_cast<const volatile uint64_t*>(task + 0x30)};
        if (*slot != value || status != kStatusDone) return Seen::kUnderWay;  // moved while we read: the next tick sees it
        *made = thing;
        return refused ? Seen::kRefused : Seen::kMade;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Seen::kFault;
    }
}

void setFree(Ticket& t) {
    t.state = State::kFree, t.number = 0, t.dropped = false, t.made = {};
    --part.inUse;
}
void end(Ticket& t, State state, uint64_t now) {
    t.state = state, t.since = now;
    if (t.dropped) setFree(t);
}
// The game may still work on the task, and letting it go then damages its memory. So it is held for good and its holder is never used again.
void abandon(Ticket& t, uint64_t now) {
    t.holder = nullptr;
    end(t, State::kFailed, now);
}

void visit(Ticket& t, const Heap* heap, uint64_t now) {
    const char* const name = kTypes[t.kind].name;
    VincoRef made = {};
    const Seen seen = heap ? look(*heap, static_cast<uint32_t>(t.holder->cells[0]), &made) : Seen::kUnderWay;
    if (seen == Seen::kFault && ++t.faults >= kMostFaults) {
        report(kLost, "ticket %u: the task of the %s cannot be read any more", t.number, name);
        return abandon(t, now);
    }
    if (seen == Seen::kUnderWay) t.faults = 0;
    if (seen == Seen::kUnderWay || seen == Seen::kFault) {
        if (now - t.since < kGiveUpAfter) return;
        report(kTooLate, "ticket %u: the %s was not there after %u s", t.number, name, static_cast<unsigned>(kGiveUpAfter / 1000));
        return abandon(t, now);
    }
    if (callLetGo(t.holder->cells)) {
        *t.holder = {};
    } else {
        report(kLost, "ticket %u: the game faulted while its task was let go", t.number);
        t.holder = nullptr;
    }
    const bool empty = seen == Seen::kMade && t.kind != kGive && !(made.a | made.b);
    if (seen == Seen::kRefused || empty) {
        report(kRefused, "ticket %u: the game %s the %s", t.number, empty ? "said done but gave nothing for" : "refused", name);
        return end(t, State::kFailed, now);
    }
    if (t.kind != kGive) t.made = made;
    end(t, State::kDone, now);
}

// ---- asking ---------------------------------------------------------------------------------------------------------
bool allowed(const char* name) {
    if (!gameBase() || !knownBuild()) {
        if (!part.wrongBuildSaid) say("tasks: people, vehicles, things and weapons cannot be made in this version of the game (%u)", gameBuild());
        part.wrongBuildSaid = true;
        return false;
    }
    if (inScript()) return true;
    report(kNotInScript, "a %s was asked for outside of a script", name);
    return false;
}
bool goodPlace(const float* at, float heading) {
    return at && std::isfinite(at[0]) && std::isfinite(at[1]) && std::isfinite(at[2]) && std::isfinite(heading);
}
uint32_t bad(const char* name) {
    report(kBadRequest, "a %s was asked for without a model or a place", name);
    return 0;
}

// The checks that come before the cells can be made: a free ticket, and the type's number in the script that runs. Null: refused.
Ticket* prepare(Kind kind, uint32_t* token) {
    const char* const name = kTypes[kind].name;
    Ticket* const behind = part.tickets + kAtOnce;
    Ticket* const t = std::find_if(part.tickets, behind, [](const Ticket& c) { return c.state == State::kFree; });
    if (t == behind) return report(kFull, "no %s: %d requests are open", name, kAtOnce), nullptr;
    uint64_t block = 0;
    Script script;
    if (!findBlock(&block, &script)) return report(kNoBlock, "no %s: the game's thread block was not found", name), nullptr;
    *token = tokenOf(script, kind);
    if (!*token) return report(kNoType, "no %s: the running script of the game does not know this type of task", name), nullptr;
    return t;
}

uint32_t begin(Ticket& t, Kind kind, const uint64_t* cells) {
    const TaskType& type = kTypes[kind];
    uint64_t result[16] = {};
    uint32_t fault = 0;
    const int answer = callNative(type.native, cells, type.cells, result, &fault);
    if (answer != VINCO_CALL_DONE) return report(kNoTask, "no %s: the native could not be called (answer %d, fault %08X)", type.name, answer, fault), 0;
    const uint64_t task = result[0];
    uint8_t bytes[0x38];
    if (!plausible(task) || !readMemory(reinterpret_cast<const void*>(task), bytes, sizeof bytes))
        return report(kNoTask, "no %s: the native gave no task", type.name), 0;
    if (!t.holder) t.holder = new Holder;
    *t.holder = {};
    const bool called = callHold(t.holder->cells, task);
    const uint32_t handle = static_cast<uint32_t>(t.holder->cells[0]);
    if (!called) t.holder = nullptr;  // the game may know this one already
    if (!called || !handle)
        return report(kNotHeld, "no %s: its task could not be held%s", type.name, called ? "" : ", the game faulted"), 0;
    if (!++part.last) ++part.last;
    t.number = part.last, t.state = State::kUnderWay, t.kind = kind, t.dropped = false, t.faults = 0, t.since = seams.now(), t.made = {};
    ++part.inUse;
    return t.number;
}

// ---- cells ----------------------------------------------------------------------------------------------------------
uint64_t cell(float low, float high = 0.f) {
    uint32_t bits[2];
    std::memcpy(&bits[0], &low, 4), std::memcpy(&bits[1], &high, 4);
    return bits[0] | uint64_t{bits[1]} << 32;
}

}  // namespace

Seams seams = {windowsSlots, windowsNow};

void objectCells(uint64_t* out, uint64_t model, const float* at, uint32_t token) {
    std::fill(out, out + kMostCells, 0);
    out[0] = model;
    out[1] = cell(at[0], at[1]), out[2] = cell(at[2]);
    out[4] = 1;
    out[10] = token;
}
void vehicleCells(uint64_t* out, uint64_t model, const float* at, float heading, uint32_t token) {
    std::fill(out, out + kMostCells, 0);
    out[0] = model;
    out[3] = 0xFFFFFFFF00000000ull;
    out[4] = cell(at[0], at[1]), out[5] = cell(at[2]);
    out[6] = cell(heading);
    out[7] = 0x10100;
    out[10] = 0xBF80000000000000ull;
    out[13] = token;
}
void pedCells(uint64_t* out, uint64_t model, const float* at, float heading, uint32_t token) {
    std::fill(out, out + kMostCells, 0);
    out[0] = model;
    out[1] = cell(at[0], at[1]), out[2] = cell(at[2]);
    out[3] = cell(heading);
    out[4] = 1, out[6] = 1;
    out[9] = 0x00000000FF0F0403ull;
    out[10] = 1;
    out[13] = token;
}
void giveCells(uint64_t* out, const VincoRef& ped, uint32_t weapon, uint32_t token) {
    std::fill(out, out + kMostCells, 0);
    out[0] = ped.a, out[1] = ped.b;
    out[4] = weapon;                     // cells 2 to 7 are one block of 48 bytes: +0x10 the weapon
    out[5] = 0xFFFFFFFF00000002ull;      // +0x18 = 2, +0x1C = -1
    out[6] = 0xE4DF46D500000000ull;      // +0x24: joaat of "default"
    out[9] = token;
}

uint32_t startObject(uint64_t model, const float* at) {
    if (!allowed("thing")) return 0;
    if (!model || !goodPlace(at, 0.f)) return bad("thing");
    uint32_t token = 0;
    Ticket* const t = prepare(kObject, &token);
    if (!t) return 0;
    uint64_t cells[kMostCells];
    objectCells(cells, model, at, token);
    return begin(*t, kObject, cells);
}
uint32_t startVehicle(uint64_t model, const float* at, float heading) {
    if (!allowed("vehicle")) return 0;
    if (!model || !goodPlace(at, heading)) return bad("vehicle");
    uint32_t token = 0;
    Ticket* const t = prepare(kVehicle, &token);
    if (!t) return 0;
    uint64_t cells[kMostCells];
    vehicleCells(cells, model, at, heading, token);
    return begin(*t, kVehicle, cells);
}
uint32_t startPed(uint64_t model, const float* at, float heading) {
    if (!allowed("person")) return 0;
    if (!model || !goodPlace(at, heading)) return bad("person");
    uint32_t token = 0;
    Ticket* const t = prepare(kPed, &token);
    if (!t) return 0;
    uint64_t cells[kMostCells];
    pedCells(cells, model, at, heading, token);
    return begin(*t, kPed, cells);
}
uint32_t startGive(const VincoRef* ped, uint32_t weapon) {
    if (!allowed("weapon")) return 0;
    if (!ped || !(ped->a | ped->b) || !weapon) return report(kBadRequest, "a weapon was asked for without its key or a person"), 0;
    uint32_t token = 0;
    Ticket* const t = prepare(kGive, &token);
    if (!t) return 0;
    uint64_t cells[kMostCells];
    giveCells(cells, *ped, weapon, token);
    return begin(*t, kGive, cells);
}

int state(uint32_t ticket, VincoRef* out) {
    if (out) *out = {};
    if (!ticket) return 3;
    for (Ticket& t : part.tickets) {
        if (t.number != ticket || t.dropped) continue;
        if (t.state == State::kUnderWay) return 1;
        const bool done = t.state == State::kDone;
        if (done && out) *out = t.made;
        setFree(t);
        return done ? 2 : 3;
    }
    return 3;
}

void tick() {
    const uint64_t now = seams.now();
    for (Limit& l : part.limits) sayLeftOut(l, now);
    if (!part.inUse) return;
    Heap heap;
    bool asked = false, found = false;
    for (Ticket& t : part.tickets) {
        if (t.state == State::kFree) continue;
        if (t.state == State::kUnderWay) {
            if (!asked) asked = true, found = findHeap(&heap);
            visit(t, found ? &heap : nullptr, now);
        } else if (now - t.since >= (t.kind == kGive ? kWeaponWaits : kThingWaits)) {
            setFree(t);
        }
    }
}

void resetAfterPlugin() {
    for (Ticket& t : part.tickets) {
        if (t.state == State::kUnderWay) t.dropped = true;
        else if (t.state != State::kFree) setFree(t);
    }
}

void forgetAll() {
    part = Part{};
}

}  // namespace vinco::tasks
