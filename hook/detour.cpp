// The detours, made by MinHook (BSD-2, see NOTICE.md). It stops all threads for each call that switches something; here everything that is
// wished goes into one stop.
#include "detour.h"

#include <MinHook.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "crash.h"
#include "log.h"

namespace vinco {
namespace {

constexpr size_t kJump = 5;         // bytes MinHook writes at the target
constexpr size_t kReadAhead = 48;   // MinHook reads the instructions of the first 5 bytes and the one after them
constexpr size_t kShown = 16;       // bytes in the line about a refusal
constexpr uintptr_t kSlot = 64;     // MinHook keeps the moved instructions and the jump to the replacement in one piece of this size
constexpr int kMostUnlistedLines = 20;  // of refusals in a run, of failures in a commit
constexpr size_t kOneByOne = 32;    // as many places may get a stop of all threads for themselves; the hook's own are 24, the watcher's thousands
constexpr DWORD kRuns = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

struct Exclusive {
    explicit Exclusive(SRWLOCK& l) : lock(l) { AcquireSRWLockExclusive(&lock); }
    ~Exclusive() { ReleaseSRWLockExclusive(&lock); }
    Exclusive(const Exclusive&) = delete;
    Exclusive& operator=(const Exclusive&) = delete;
    SRWLOCK& lock;
};
struct Shared {
    explicit Shared(SRWLOCK& l) : lock(l) { AcquireSRWLockShared(&lock); }
    ~Shared() { ReleaseSRWLockShared(&lock); }
    Shared(const Shared&) = delete;
    Shared& operator=(const Shared&) = delete;
    SRWLOCK& lock;
};

struct Entry {
    const char* name = "";
    uint8_t* target = nullptr;
    void* replacement = nullptr;
    void* moved = nullptr;             // the piece with the moved instructions
    uint8_t first[kReadAhead] = {};    // the target as it was
    bool on = false;                   // how it is
    bool engineOn = false;             // what MinHook believes. The two differ when the memory went away: then MinHook must not touch it
    bool wished = false;               // there is a wish that has not been carried out
    bool wish = false;
    bool listed = true;
};
struct Line {  // of the list
    std::string name, place;
    void* target;  // null: refused, never on
};

const char* reason(MH_STATUS s) {
    switch (s) {
        case MH_ERROR_NOT_EXECUTABLE: return "no code lies there";
        case MH_ERROR_UNSUPPORTED_FUNCTION: return "its first instructions cannot be moved";
        case MH_ERROR_MEMORY_ALLOC: return "there is no free memory near it";
        case MH_ERROR_MEMORY_PROTECT: return "its memory cannot be changed";
        default: return MH_StatusToString(s);
    }
}

template <class T>
bool read(const void* from, T& to) {
    return readMemory(from, &to, sizeof to);
}

// Does the jump at `from` lead into the piece of this place?
bool jumpsToOurs(const uint8_t* from, const void* piece) {
    uint8_t code[kJump];
    if (!read(from, code) || code[0] != 0xE9) return false;
    int32_t distance;
    std::memcpy(&distance, code + 1, sizeof distance);
    const uintptr_t to = reinterpret_cast<uintptr_t>(from) + kJump + static_cast<intptr_t>(distance), moved = reinterpret_cast<uintptr_t>(piece);
    return to >= moved && to < moved + kSlot;
}

enum class Now { ours, asSaved, other, unreadable };
Now lookAt(const Entry& e) {
    uint8_t code[kJump];
    if (!read(e.target, code)) return Now::unreadable;
    if (jumpsToOurs(e.target, e.moved)) return Now::ours;
    // A very short function: a jump of two bytes back to a long one in the filling before it.
    if (code[0] == 0xEB && code[1] == 0xF9 && jumpsToOurs(e.target - kJump, e.moved)) return Now::ours;
    return std::memcmp(code, e.first, sizeof code) == 0 ? Now::asSaved : Now::other;
}

// Null: the memory holds code that can be changed. A file that is only mapped for reading cannot; a module always can.
const char* unchangeable(void* target) {
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(target, &m, sizeof m) || m.State != MEM_COMMIT || !(m.Protect & kRuns)) return "no code lies there";
    if (m.Type != MEM_MAPPED) return nullptr;
    DWORD old;
    if (!VirtualProtect(target, kJump, PAGE_EXECUTE_READWRITE, &old)) return "its memory cannot be changed";
    VirtualProtect(target, kJump, old, &old);
    return nullptr;
}

// Would the library be able to write its jump there? The jump may reach into a second page. Each page is asked for by itself, because one
// call for both would give the second one the protection of the first back, and that may be one without the right to run.
bool canBeWritten(uint8_t* target) {
    for (uint8_t* const at : {target, target + kJump - 1}) {
        DWORD old;
        if (!VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &old) || !VirtualProtect(at, 1, old, &old)) return false;
    }
    return true;
}

std::string placeText(const void* target) {
    if (!target) return "-";
    char text[320];
    PlainText out(text, sizeof text);
    placeOf(target, out);
    return text;
}

double msBetween(const LARGE_INTEGER& from, const LARGE_INTEGER& to) {
    LARGE_INTEGER rate;
    QueryPerformanceFrequency(&rate);
    return static_cast<double>(to.QuadPart - from.QuadPart) * 1000 / static_cast<double>(rate.QuadPart);
}

// Two locks. work_: prepare, wish, commit and forget, one at a time. state_: what list() and isOn() read; held for a moment only, so that
// a commit never waits for the menu's page. Changes are made with both, so whoever has one of them may read.
class MinHookDetours final : public Detours {
public:
    bool prepare(const Place& place) override {
        Exclusive work(work_);
        const char* const name = place.name ? place.name : "?";
        uint8_t* const target = static_cast<uint8_t*>(place.target);
        uint8_t first[kReadAhead] = {};
        const char* why = nullptr;
        const size_t expected = static_cast<size_t>(std::max(place.expectedCount, 0));
        if (!target) why = "there is no such function";
        else if (!place.replacement || !place.original) why = "there is nothing to put in its place";
        else if (entries_.count(target)) why = "it has a detour of ours already";
        else if (!read(target, first)) why = "its memory cannot be read";
        else if (place.expected && (expected > sizeof first || std::memcmp(first, place.expected, expected) != 0)) why = "other bytes than expected";
        else if (const char* no = unchangeable(target)) why = no;
        void* moved = nullptr;
        if (!why) why = build(target, place.replacement, first, moved);
        const std::string at = placeText(target);
        if (why) {
            char bytes[kShown * 3 + 1];
            PlainText hex(bytes, sizeof bytes);
            for (size_t i = 0; i < kShown; ++i) hex.add(i ? " " : "").hex(first[i], 2);
            if (mayTell(place.listed, refusedLines_)) say("detours: %s stays off, %s (%s, bytes %s)", name, why, at.c_str(), bytes);
            if (place.listed) refused(name, at);
            return false;
        }
        *place.original = moved;
        Entry e;
        e.name = name, e.target = target, e.replacement = place.replacement, e.moved = moved, e.listed = place.listed;
        std::memcpy(e.first, first, sizeof e.first);
        Exclusive state(state_);
        entries_.emplace(target, e);
        if (place.listed) {
            dropRefused(name);
            lines_.push_back({name, at, target});
        }
        return true;
    }

    void wish(void* target, bool on) override {
        Exclusive work(work_);
        const auto found = entries_.find(target);
        if (found == entries_.end()) {
            unknownWishes_ += on;
            return;
        }
        Entry& e = found->second;
        if (!e.wished) wishes_.push_back(target);
        e.wished = true, e.wish = on;
    }

    int commit() override {
        Exclusive work(work_);
        int failed = std::exchange(unknownWishes_, 0), lines = 0;
        std::vector<Entry*> todo;
        for (void* target : std::exchange(wishes_, {})) {
            const auto found = entries_.find(target);
            if (found == entries_.end() || !found->second.wished) continue;
            Entry& e = found->second;
            e.wished = false;
            if (e.wish == e.on) continue;
            const Now now = e.engineOn != e.on ? Now::unreadable : lookAt(e);
            if (now == (e.wish ? Now::asSaved : Now::ours)) {
                todo.push_back(&e);
                continue;
            }
            const char* why = now == Now::unreadable ? "its module is gone" : "somebody else has changed the place meanwhile";
            if (mayTell(e.listed, lines)) say("detours: %s stays %s, %s", e.name, e.on && now != Now::unreadable ? "on" : "off", why);
            if (now == Now::unreadable) {
                Exclusive state(state_);
                e.on = false;
            }
            failed += e.wish || now != Now::unreadable;
        }
        if (todo.empty()) return failed;

        LARGE_INTEGER from, to;
        QueryPerformanceCounter(&from);
        const int stops = applyAll(todo);
        QueryPerformanceCounter(&to);

        std::string names;
        int on = 0, off = 0, more = 0, stuck = 0;
        {
            Exclusive state(state_);
            for (Entry* e : todo) e->on = e->engineOn = isOnNow(*e);
        }
        for (const Entry* e : todo) {
            if (e->on != e->wish) {
                ++stuck;
                if (mayTell(e->listed, lines)) say("detours: %s stays %s, its memory cannot be changed", e->name, e->on ? "on" : "off");
                continue;
            }
            ++(e->on ? on : off);
            if (e->listed) (names += names.empty() ? "" : ", ") += e->name;
            else ++more;
        }
        if (more) (names += names.empty() ? "" : ", ") += std::to_string(more) + " watched natives";
        say("detours: %d switched on, %d off, %sall threads stopped %d time%s, %.1f ms: %s", on, off, stuck ? (std::to_string(stuck) + " not, ").c_str() : "", stops,
            stops == 1 ? "" : "s", msBetween(from, to), names.c_str());
        return failed + stuck;
    }

    void forget(void* target) override {
        Exclusive work(work_);
        const auto found = entries_.find(target);
        if (found == entries_.end()) return;
        Entry e = found->second;
        e.wished = false;
        // Only our own jump is taken away. Whatever else lies there now belongs to somebody else.
        if (e.engineOn && lookAt(e) == Now::ours && apply(e, false)) e.engineOn = false;
        forgotten_[target] = e;
        Exclusive state(state_);
        entries_.erase(found);
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [&](const Line& l) { return l.target == target; }), lines_.end());
    }

    bool isOn(void* target) override {
        Shared state(state_);
        const auto found = entries_.find(target);
        return found != entries_.end() && found->second.on;
    }

    std::string list() override {
        Shared state(state_);
        std::string all;
        for (const Line& l : lines_) {
            const auto found = l.target ? entries_.find(l.target) : entries_.end();
            const bool on = found != entries_.end() && found->second.on;
            all += l.name + (on ? "\ton\t" : "\toff\t") + l.place + "\n";
        }
        return all;
    }

private:
    static void queue(const Entry& e, bool on) { on ? MH_QueueEnableHook(e.target) : MH_QueueDisableHook(e.target); }
    static bool isOnNow(const Entry& e) { return lookAt(e) == Now::ours; }
    static bool apply(const Entry& e, bool on) {  // one alone
        queue(e, on);
        if (MH_ApplyQueued() == MH_OK) return true;
        queue(e, !on);
        return false;
    }

    // Each place becomes what is wished for it, or stays as it was. How often all threads were stopped: once when nothing is in the way, else
    // twice, however many places there are. A stop takes 30 ms and more, so the thousands of the watcher must never get one each.
    static int applyAll(const std::vector<Entry*>& todo) {
        for (const Entry* e : todo) queue(*e, e->wish);
        if (MH_ApplyQueued() == MH_OK) return 1;
        // It has ended at the first one it could not change. The ones like that are looked for while the threads run, the rest goes on together.
        std::vector<const Entry*> left;
        for (const Entry* e : todo) {
            const bool now = isOnNow(*e);
            queue(*e, now);
            if (now != e->wish && canBeWritten(e->target)) left.push_back(e);
        }
        if (left.empty()) return 1;
        for (const Entry* e : left) queue(*e, e->wish);
        if (MH_ApplyQueued() == MH_OK) return 2;
        int stops = 2;
        for (const Entry* e : left) queue(*e, isOnNow(*e));
        left.erase(std::remove_if(left.begin(), left.end(), [](const Entry* e) { return isOnNow(*e) == e->wish; }), left.end());
        if (left.size() > kOneByOne) {
            say("detours: %zu places are left as they are, because one by one each would stop the game", left.size());
            return stops;
        }
        for (const Entry* e : left) apply(*e, e->wish), ++stops;
        return stops;
    }

    // The places outside of the list may be thousands: only the first ones get a line each.
    static bool mayTell(bool listed, int& lines) {
        if (listed) return true;
        if (lines == kMostUnlistedLines) say("detours: more places outside of the list have a fault, they are not written one by one any more");
        return lines++ < kMostUnlistedLines;
    }

    // The moved instructions and the way to the replacement; the target stays as it is. Null: done, else why not.
    const char* build(uint8_t* target, void* replacement, const uint8_t (&first)[kReadAhead], void*& moved) {
        if (!ready_) {
            const MH_STATUS s = MH_Initialize();
            ready_ = s == MH_OK || s == MH_ERROR_ALREADY_INITIALIZED;
            if (!ready_) return reason(s);
        }
        const auto old = forgotten_.find(target);
        if (old != forgotten_.end()) {
            const Entry e = old->second;
            const bool same = std::memcmp(first, e.first, sizeof first) == 0;
            if (e.engineOn) {
                // The module came back. MinHook still believes that its jump is there: to tell it otherwise it has to write the old
                // bytes, so they must be what lies there now.
                if (std::memcmp(first, e.first, kJump) != 0) return "its module is gone, and something else lies there now";
                if (!apply(e, false)) return "its memory cannot be changed";
            }
            if (same && replacement == e.replacement) {  // a thread may still be in the old piece: it goes on being the right one
                moved = e.moved;
                forgotten_.erase(old);
                return nullptr;
            }
            const MH_STATUS s = MH_RemoveHook(target);
            if (s != MH_OK) return reason(s);
            forgotten_.erase(old);
        }
        const MH_STATUS s = MH_CreateHook(target, replacement, &moved);
        return s == MH_OK ? nullptr : reason(s);
    }

    void dropRefused(const std::string& name) {
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [&](const Line& l) { return !l.target && l.name == name; }), lines_.end());
    }
    void refused(const std::string& name, const std::string& at) {
        Exclusive state(state_);
        if (std::any_of(lines_.begin(), lines_.end(), [&](const Line& l) { return l.target && l.name == name; })) return;  // it has a place
        dropRefused(name);
        lines_.push_back({name, at, nullptr});
    }

    SRWLOCK work_ = SRWLOCK_INIT, state_ = SRWLOCK_INIT;
    std::unordered_map<void*, Entry> entries_;  // by target; an entry keeps its address
    std::vector<Line> lines_;                   // the listed ones, in the order they came
    std::vector<void*> wishes_;                 // in the order they came
    std::unordered_map<void*, Entry> forgotten_;  // MinHook still has them
    int unknownWishes_ = 0, refusedLines_ = 0;
    bool ready_ = false;
};

}  // namespace

Detours& detours() {
    static MinHookDetours& d = *new MinHookDetours;  // never taken down: the detours outlive everything
    return d;
}

}  // namespace vinco
