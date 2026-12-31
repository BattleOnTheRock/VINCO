// Parts of a vehicle: finding the game's routines, listing, putting on, taking off. See parts.h.
//
// Only on the thread of the running tick, and everything that touches the game's lists while the game's own lock is held.
#include "parts.h"

#include <malloc.h>
#include <windows.h>

#include <algorithm>
#include <cstring>

#include "inner.h"

namespace vinco::parts {
namespace {

// ---- finding the addresses ------------------------------------------------------------------------------------------
constexpr uint32_t kLook = 0x110;  // bytes of a function that are looked at

struct Game {
    uint64_t base, size;
    bool has(uint64_t at, uint64_t bytes) const { return at >= base && at - base < size && size - (at - base) >= bytes; }
};

struct Function {
    uint64_t at = 0;
    uint8_t code[kLook] = {};

    bool read(const Game& game, uint64_t address) {
        at = address;
        return game.has(at, kLook) && readMemory(reinterpret_cast<const void*>(at), code, kLook);
    }
    uint32_t number(int i) const {
        uint32_t v;
        std::memcpy(&v, code + i, 4);
        return v;
    }
    uint64_t target(int i) const { return at + i + 4 + static_cast<int64_t>(static_cast<int32_t>(number(i))); }  // of the distance at i
    // Where the bytes begin, searched from `from` to before `end`; -1 is any byte. -1: not there.
    template <size_t N>
    int find(const int (&bytes)[N], int from, int end) const {
        for (int i = from; i < end; ++i) {
            size_t n = 0;
            while (n < N && (bytes[n] < 0 || code[i + n] == bytes[n])) ++n;
            if (n == N) return i;
        }
        return -1;
    }
    bool detoured() const { return code[0] == 0xE9 || code[0] == 0xFF; }
};

bool aligned(uint64_t p) { return (p & 7) == 0; }

}  // namespace

bool decode(uint64_t add, uint64_t remove, uint64_t base, uint64_t size, Code* out, const char** why) {
    const Game game{base, size};
    const auto no = [&](const char* reason) { return *why = reason, false; };
    Code c;
    Function f;
    int i = 0;

    if (!f.read(game, add)) return no("the native that adds a part is not there");
    if (f.detoured()) return no("a detour sits on the native that adds a part; is somebody watching it?");
    i = f.find({0x48, 0x8D, 0x3D}, 0, 0x30);
    if (i < 0 || f.code[i + 7] != 0x48 || f.code[i + 10] != 0xE8) return no("add: the lock");
    c.lock = f.target(i + 3), c.take = f.target(i + 11);
    if (!game.has(c.lock, 0x20) || !aligned(c.lock) || !game.has(c.take, 16)) return no("add: the lock leads out of the game");
    if ((i = f.find({0xC5, 0xF8, 0x29, 0x01, 0xE8}, 0, 0x50)) < 0) return no("add: the call of the routine");
    const uint64_t a = f.target(i + 5);
    if ((i = f.find({0x5F, 0x5E, 0xE9}, 0, 0x60)) < 0) return no("add: giving the lock back");
    c.give = f.target(i + 3);
    if (!game.has(c.give, 16)) return no("add: giving the lock back leads out of the game");

    if (!f.read(game, a)) return no("routine A is not in the game");
    if ((i = f.find({0x89, 0xD6, 0xE8}, 0, 0x30)) < 0) return no("A: from the entity to its object");
    c.objectOf = f.target(i + 3);
    i = f.find({0x8B, 0x88, -1, -1, -1, -1, 0xE8}, 0, 0x40);
    if (i < 0) return no("A: from the object to its parts");
    c.componentId = f.number(i + 2), c.componentOf = f.target(i + 7);
    if (c.componentId > 0x10000 || !game.has(c.objectOf, 16) || !game.has(c.componentOf, 16)) return no("A: leads out of the game");
    if ((i = f.find({0x89, 0xF2, 0x48, 0x83, 0xC4, -1, 0x5E, 0xE9}, 0, 0x50)) < 0) return no("A: the way to B");
    const uint64_t b = f.target(i + 8);

    if (!f.read(game, b)) return no("routine B is not in the game");
    if (f.find({0x48, 0x8B, 0x05}, 2, 3) < 0) return no("B: the catalogue");
    c.catalogue = f.target(5);
    if ((i = f.find({0x4C, 0x8B, 0x15}, 0, 0x50)) < 0) return no("B: the records");
    c.records = f.target(i + 3);
    if (!game.has(c.catalogue, 8) || !aligned(c.catalogue) || !game.has(c.records, 8) || !aligned(c.records))
        return no("B: the catalogue leads out of the game");
    if (f.find({0x44, 0x8B, 0x40, 0x14}, 0, 0x40) < 0) return no("B: the number of parts in the catalogue");
    if (f.find({0x4C, 0x8B, 0x48, 0x18}, 0, 0x40) < 0) return no("B: the list of the catalogue");
    if (f.find({0x39, 0x56, 0x20}, 0, 0x60) < 0) return no("B: the id in a record");
    if (f.find({0x80, 0x78, 0x19, 0x01}, 0, 0xD0) < 0) return no("B: the mark in a record");
    if ((i = f.find({0x41, 0xB1, 0x01, 0x5F, 0x5E, 0xE9}, 0, 0xD0)) < 0) return no("B: the way to putting on");
    c.putOn = f.target(i + 6);

    if (!f.read(game, c.putOn)) return no("putting on is not in the game");
    if ((i = f.find({0x8B, 0x89}, 0, 0x40)) < 0) return no("putting on: the number of parts");
    c.count = f.number(i + 2);
    if ((i = f.find({0x48, 0x8B, 0x96}, 0, 0x40)) < 0) return no("putting on: the parts");
    c.list = f.number(i + 3);
    if ((i = f.find({0x48, 0x8B, 0x86}, 0, 0x50)) < 0) return no("putting on: what waits to come off");
    c.off = f.number(i + 3);
    if ((i = f.find({0x48, 0x8B, 0x86}, i + 1, i + 0x51)) < 0) return no("putting on: what waits to go on");
    c.on = f.number(i + 3);
    if (c.list != c.count + 4 || c.off != c.on + 8 || c.list > 0x10000 || c.off > 0x10000 || !aligned(c.list) || !aligned(c.on))
        return no("putting on: the lists do not lie as expected");

    if (!f.read(game, remove)) return no("the native that removes a part is not there");
    if (f.detoured()) return no("a detour sits on the native that removes a part; is somebody watching it?");
    if ((i = f.find({0xC5, 0xF8, 0x29, 0x01, 0xE8}, 0, 0x50)) < 0) return no("remove: the call of the routine");
    const uint64_t d = f.target(i + 5);
    if (!f.read(game, d)) return no("routine D is not in the game");
    if ((i = f.find({0x89, 0xF2, 0x45, 0x31, 0xC0, 0x48, 0x83, 0xC4, -1, 0x5E, 0xE9}, 0, 0x50)) < 0) return no("D: the way to taking off");
    c.takeOff = f.target(i + 11);
    if (!f.read(game, c.takeOff)) return no("taking off is not in the game");
    if (f.find({0x41, 0x57, 0x41, 0x56}, 0, 1) < 0) return no("taking off does not begin as expected");
    *out = c;
    return true;
}

namespace {

// ---- what lasts -----------------------------------------------------------------------------------------------------
struct Area {
    uint64_t from = 0, to = 0;
};
struct Part {
    bool decided = false, usable = false;
    bool placeSaid = false, readOnlySaid = false;
    int faults = 0;  // in a row
    Code code;
    Area writable[4];  // memory of the catalogue that Windows called writable
    int nextArea = 0;
};
Part part;
constexpr int kMostFaults = 3;

// Too big for the stack of a script. One tick at a time, so one of each is enough.
uint32_t ids[2 * kMostParts];
// All volatile: after a fault only the order in which these were written tells which bytes are ours to put back, and the compiler keeps
// the order of volatile writes.
volatile uint8_t* volatile marked[kMostParts + 1];
volatile uint8_t before[kMostParts + 1];  // what stood in the marked ones
volatile int marks = 0;

// ---- the game's objects. Called with the lock held and under the guard of underLock() -------------------------------
bool plausible(uint64_t p) { return p > 0xFFFF && p < 0x7FFFFFFF0000ull && aligned(p); }
template <class T>
T at(uint64_t p) {
    return *reinterpret_cast<const volatile T*>(p);
}
uint32_t idOf(uint64_t record) { return at<uint32_t>(record + 0x20); }
volatile uint8_t* markOf(uint64_t record) { return reinterpret_cast<volatile uint8_t*>(record + 0x19); }

uint64_t componentOf(const VincoRef& vehicle) {
    alignas(16) VincoRef entity = vehicle;  // the game reads it as one value of 16 bytes
    const uint64_t object = reinterpret_cast<uint64_t (*)(VincoRef*)>(part.code.objectOf)(&entity);
    if (!plausible(object)) return 0;
    const uint32_t id = at<uint32_t>(object + part.code.componentId);
    if (!id) return 0;  // no entry, a vehicle that is being removed; the lookup would answer with another one's
    const uint64_t component = reinterpret_cast<uint64_t (*)(uint32_t)>(part.code.componentOf)(id);
    return plausible(component) ? component : 0;
}

struct List {
    uint64_t first = 0;  // of the pointers to records
    uint32_t count = 0;
    uint64_t operator[](uint32_t i) const { return at<uint64_t>(first + uint64_t{i} * 8); }
    bool has(uint64_t record) const {
        for (uint32_t i = 0; i < count; ++i)
            if ((*this)[i] == record) return true;
        return false;
    }
};
bool partsOf(uint64_t component, List* out) {
    out->count = at<uint32_t>(component + part.code.count);
    out->first = at<uint64_t>(component + part.code.list);
    return out->count == 0 || (out->count <= kMostParts && plausible(out->first));
}
bool waitingOf(uint64_t component, uint32_t offset, List* out) {
    const uint64_t list = at<uint64_t>(component + offset);
    *out = {};
    if (!list) return true;
    if (!plausible(list)) return false;
    out->count = at<uint32_t>(list + 0xC), out->first = list + 0x10;
    return out->count <= kMostParts;
}

uint64_t recordOf(uint32_t id) {
    const uint64_t catalogue = at<uint64_t>(part.code.catalogue), base = at<uint64_t>(part.code.records);
    if (!id || !plausible(catalogue) || !plausible(base)) return 0;
    const uint32_t count = at<uint32_t>(catalogue + 0x14);
    const uint64_t offsets = at<uint64_t>(catalogue + 0x18);
    if (!count || count > 0x1000000 || offsets < 0x10000 || (offsets & 3)) return 0;
    const auto record = [&](uint32_t i) -> uint64_t {
        const uint32_t offset = at<uint32_t>(offsets + uint64_t{i} * 4);
        return offset ? base + offset : 0;
    };
    // First by halves, which is quick when the ids happen to be in order. Nothing promises that they are, so a miss says nothing.
    for (uint32_t low = 0, high = count; low < high;) {
        const uint32_t middle = low + (high - low) / 2;
        const uint64_t r = record(middle);
        if (!r) break;
        const uint32_t there = idOf(r);
        if (there == id) return r;
        if (there < id) low = middle + 1;
        else high = middle;
    }
    for (uint32_t i = 0; i < count; ++i)
        if (const uint64_t r = record(i); r && idOf(r) == id) return r;
    return 0;
}

// Windows is asked once for each area of memory; the whole catalogue lies in one.
bool writable(uint64_t p) {
    for (const Area& a : part.writable)
        if (p >= a.from && p < a.to) return true;
    MEMORY_BASIC_INFORMATION m = {};
    if (!VirtualQuery(reinterpret_cast<const void*>(p), &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) ||
        !(m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
        return false;
    const uint64_t from = reinterpret_cast<uint64_t>(m.BaseAddress);
    part.writable[part.nextArea++ % 4] = {from, from + m.RegionSize};
    return true;
}

void forgetWritable() {  // it is not any more: Windows is asked again
    for (Area& a : part.writable) a = {};
}

// The game takes a part off only when the mark in its record is 1 ("stands alone"), also when another part takes its place. The record
// belongs to all vehicles of the game, so the mark is set for one call and then put back, whatever happens in between.
void mark(uint64_t record) {
    volatile uint8_t* const m = markOf(record);
    const uint8_t was = *m;
    if (was == 1) return;
    const int n = marks;
    marked[n] = m;
    before[n] = was;
    *m = 1;         // may fault, and then there is nothing to put back
    marks = n + 1;  // so it counts only now
}
bool write(volatile uint8_t* to, uint8_t value) {
    __try {
        *to = value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Each byte by itself: one that cannot be written must not keep the others from being put back. Memory that was closed to writing since
// the mark was set is opened for that moment, from the first fault on before each write, so that there is only that one fault.
// Answers how many could not be put back.
int putMarksBack() {
    int lost = 0;
    bool closed = false;
    while (marks > 0) {
        const int n = marks - 1;
        marks = n;
        if (!closed && write(marked[n], before[n])) continue;
        closed = true;
        void* const place = const_cast<uint8_t*>(marked[n]);
        DWORD was = 0, now = 0;
        const bool opened = VirtualProtect(place, 1, PAGE_READWRITE, &was) != 0;
        if (!write(marked[n], before[n])) ++lost;
        if (opened) VirtualProtect(place, 1, was, &now);
    }
    if (closed) forgetWritable();
    return lost;
}

// ---- one job under the game's lock ----------------------------------------------------------------------------------
struct Job {
    VincoRef vehicle = {};
    uint32_t id = 0;
    int answer = 0;
    bool readOnly = false;
};
struct Fault {
    uint32_t code = 0;
    uint64_t place = 0;
};
int note(const EXCEPTION_POINTERS* e, Fault* f) {
    f->code = e->ExceptionRecord->ExceptionCode, f->place = reinterpret_cast<uint64_t>(e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
// After a fault in code of the game: a stack that ran out once must be able to say so again (as afterFault in crash.h).
bool faulted(const Fault* f) {
    if (f->code == static_cast<uint32_t>(EXCEPTION_STACK_OVERFLOW)) _resetstkoflw();
    return false;
}
bool callLock(uint64_t function, Fault* fault) {
    __try {
        reinterpret_cast<void (*)(uint64_t)>(function)(part.code.lock);
        return true;
    } __except (note(GetExceptionInformation(), fault)) {
    }
    return faulted(fault);
}
bool callJob(void (*work)(Job&), Job& job, Fault* fault) {
    __try {
        work(job);
        return true;
    } __except (note(GetExceptionInformation(), fault)) {
    }
    return faulted(fault);
}

bool underLock(void (*work)(Job&), Job& job, const char* what) {
    const uint32_t depth = lockDepth();
    Fault fault;
    const bool taken = callLock(part.code.take, &fault);
    const bool counted = lockDepth() > depth;  // false: the lock guard is off, so only our own turn can be given back
    const bool worked = taken && callJob(work, job, &fault);
    const int lost = putMarksBack();
    if (!worked) forgetWritable();  // the fault may have been a mark
    Fault later;
    if (worked || (taken && !counted)) callLock(part.code.give, &later);
    if (!worked && counted) giveLockBack(depth, what);
    if (lost) say("parts: %s: marks in the catalogue that could not be put back: %d", what, lost);
    if (worked && !later.code) return part.faults = 0, true;
    if (worked) fault = later, giveLockBack(depth, what);
    const uint64_t base = reinterpret_cast<uint64_t>(gameBase());
    say("parts: %s: fault %08X at game+0x%llX", what, fault.code, static_cast<unsigned long long>(fault.place - base));
    if (++part.faults >= kMostFaults) {
        part.usable = false;
        say("parts: %d faults one after the other, so vehicle parts are off for this run", kMostFaults);
    }
    return worked;
}

void listJob(Job& job) {
    job.answer = -1;
    const uint64_t component = componentOf(job.vehicle);
    List now, off, on;
    if (!component || !partsOf(component, &now) || !waitingOf(component, part.code.off, &off) || !waitingOf(component, part.code.on, &on)) return;
    int n = 0;
    const auto put = [&](uint64_t record) {
        if (!plausible(record)) return false;
        const uint32_t id = idOf(record);
        if (std::find(ids, ids + n, id) == ids + n) ids[n++] = id;
        return true;
    };
    for (uint32_t i = 0; i < now.count; ++i)
        if (const uint64_t record = now[i]; !off.has(record) && !put(record)) return;
    for (uint32_t i = 0; i < on.count; ++i)
        if (!put(on[i])) return;
    job.answer = n;
}

void addJob(Job& job) {
    const uint64_t component = componentOf(job.vehicle);
    const uint64_t record = component ? recordOf(job.id) : 0;
    List now;
    if (!record || !partsOf(component, &now)) return;
    const uint32_t expand = *markOf(record) == 1 ? 1u : 0u;
    for (uint32_t i = 0; i < now.count; ++i)
        if (const uint64_t r = now[i]; !plausible(r)) return;
        else if (!writable(r + 0x19)) return void(job.readOnly = true);
    for (uint32_t i = 0; i < now.count; ++i) mark(now[i]);
    reinterpret_cast<void (*)(uint64_t, uint64_t, uint32_t, uint32_t)>(part.code.putOn)(component, record, 0, expand);
    job.answer = 1;
}

void dropJob(Job& job) {
    const uint64_t component = componentOf(job.vehicle);
    const uint64_t record = component ? recordOf(job.id) : 0;
    if (!record) return;
    if (!writable(record + 0x19)) return void(job.readOnly = true);
    mark(record);
    reinterpret_cast<void (*)(uint64_t, uint32_t, uint32_t)>(part.code.takeOff)(component, job.id, 0);
    job.answer = 1;
}

bool may(const VincoRef* vehicle) {
    if (!part.usable || !vehicle || !(vehicle->a | vehicle->b)) return false;
    if (inScript()) return true;
    if (!part.placeSaid) say("parts: asked for outside of a script");
    part.placeSaid = true;
    return false;
}
int change(void (*work)(Job&), const VincoRef* vehicle, uint32_t id, const char* what) {
    if (!id || !may(vehicle)) return 0;
    Job job;
    job.vehicle = *vehicle, job.id = id;
    if (!underLock(work, job, what)) return 0;
    if (job.readOnly && !part.readOnlySaid) {
        say("parts: the game's catalogue cannot be written to, so nothing is changed");
        part.readOnlySaid = true;
    }
    return job.answer;
}

}  // namespace

void decide() {
    if (part.decided) return;
    part.decided = true;
    const char* why = "";
    part.usable = decode(reinterpret_cast<uint64_t>(handlerOf(kAddNative)), reinterpret_cast<uint64_t>(handlerOf(kRemoveNative)),
                         reinterpret_cast<uint64_t>(gameBase()), gameSize(), &part.code, &why);
    if (!part.usable) return say("parts: vehicle parts are off for this run, not found: %s", why);
    say("parts: vehicle parts are ready (list at 0x%X, waiting at 0x%X and 0x%X)", part.code.list, part.code.on, part.code.off);
}

int list(const VincoRef* vehicle, uint32_t* out, int most) {
    if (!may(vehicle)) return -1;
    Job job;
    job.vehicle = *vehicle;
    if (!underLock(listJob, job, "listing")) return -1;
    if (out && most > 0 && job.answer > 0) std::memcpy(out, ids, sizeof *ids * static_cast<size_t>(std::min(job.answer, most)));
    return job.answer;
}
int add(const VincoRef* vehicle, uint32_t id) { return change(addJob, vehicle, id, "putting on"); }
int drop(const VincoRef* vehicle, uint32_t id) { return change(dropJob, vehicle, id, "taking off"); }

void forgetAll() { part = Part{}; }

}  // namespace vinco::parts
