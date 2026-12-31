#include "texts.h"
#include <algorithm>
#include <cstdio>
#include <deque>
#include <unordered_map>
#include "../fault_guard.h"
#include "../host.h"
#include "image.h"

namespace vinco::texts {
namespace {

constexpr uint32_t kTextOf = 0x375D280, kLockTake = 0x0004B40, kLockGive = 0x4D9DAB0;
constexpr uint32_t kLock = 0xAB444B8;  // the game's lock round its text tables
constexpr std::size_t kLongest = 512;  // bytes of one text
constexpr int kLookUps = 300;          // in one tick
constexpr double kSpan = 0.001;        // seconds of look-ups in one tick
constexpr int kForPages = kLookUps / 2;  // of these are left for the pages, which ask later in the same tick; the same share of the time, too
constexpr uint64_t kAskAgain = 30000;  // a text the game did not have may come with a file that is loaded later
constexpr uint64_t kLanguage = 10000;  // ms between two looks at the language
constexpr std::size_t kSamples = 100;  // texts compared in one look
constexpr std::size_t kOdd = 5;        // so many of them that read differently are another language

using LockFn = void (*)(void* lock);
using TextFn = const char* (*)(const uint64_t* table, uint32_t hash, uint8_t one);

struct Kept {
    std::string words;
    uint64_t at = 0;  // when it was asked for
};
std::unordered_map<uint32_t, Kept> g_kept;
enum class For { background, page };
std::unordered_map<uint32_t, For> g_noted;
std::vector<uint32_t> g_forPages;   // the last one first: that page is the open one
std::deque<uint32_t> g_background;  // may still hold what a page got meanwhile
bool g_off = false;
unsigned g_changes = 0;
// The language is told by the kept words themselves: some are compared in each look, going round all of them. A single fixed text would
// not do: a maker's name reads the same everywhere, and the file of any other may not be loaded.
std::vector<uint32_t> g_round;  // every text that had words
std::size_t g_roundAt = 0, g_toCompare = 0;
std::size_t g_odd = 0;       // texts of this look that read differently
std::size_t g_sinceOdd = 0;  // texts compared since the first of all that did, that one counted too
uint64_t g_nextLook = 0;
int g_left = kLookUps;
int64_t g_spent = 0, g_window = 0;

int64_t clockNow() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
int64_t clockRate() {
    static const int64_t rate = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }();
    return rate;
}

enum Got : int { kNone, kFound, kFault };
// The call itself. The lock is given back on every way out, also after a fault in the middle. No C++ object in this function.
Got fetch(LockFn take, LockFn give, TextFn text, void* lock, uint32_t hash, char* out, std::size_t room, unsigned long* fault) {
    Got got = kNone;
    __try {
        bool held = false;
        __try {
            take(lock);
            held = true;
            const uint64_t anyTable = 0xFFFFFFFF00000000ull;
            const char* const s = text(&anyTable, hash, 1);
            if (image::plausible(reinterpret_cast<uint64_t>(s))) {
                std::size_t n = 0;
                while (n + 1 < room && s[n]) out[n] = s[n], ++n;
                out[n] = 0;
                if (n) got = kFound;
            }
        } __finally {
            if (held) give(lock);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = GetExceptionCode();
        got = kFault;
    }
    return got;
}
// A text cut at the longest length must not end inside a letter.
void dropHalfLetter(std::string& s) {
    std::size_t start = s.size();
    while (start > 0 && (static_cast<unsigned char>(s[start - 1]) & 0xC0) == 0x80) --start;
    if (start == 0) return;
    const unsigned char lead = static_cast<unsigned char>(s[start - 1]);
    const std::size_t needs = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (s.size() - (start - 1) < needs) s.resize(start - 1);
}
bool ask(uint32_t hash, std::string& out) {  // false: names are off
    out.clear();
    const uint64_t text = image::at(kTextOf), take = image::at(kLockTake), give = image::at(kLockGive), lock = image::place(kLock);
    if (g_off || !text || !take || !give || !lock) return false;
    char buffer[kLongest + 1];
    unsigned long fault = 0;
    const int64_t began = clockNow();
    const Got got = fetch(reinterpret_cast<LockFn>(take), reinterpret_cast<LockFn>(give), reinterpret_cast<TextFn>(text), reinterpret_cast<void*>(lock), hash, buffer,
                          sizeof buffer, &fault);
    g_spent += clockNow() - began, --g_left;
    if (got == kFault) {
        g_off = true, ::vhfault::guard(::vhfault::Guard::gameTexts);
        char line[160];
        snprintf(line, sizeof line, "VINCO: names from the game: fault 0x%08lX at text 0x%08X, the lock was given back - off for this session", fault, hash);
        host::logLine(line);
        host::notify("Names from the game: switched off for this session after a fault (see the VINCOHook log)");
        return false;
    }
    if (got == kFound) {
        out = buffer;
        if (out.size() == kLongest) dropHalfLetter(out);
    }
    return true;
}
// What tick() and everybody who asks between two ticks may use together. Only tick() renews it; a quarter of a second without one does, too.
void renew() { g_window = clockNow(), g_left = kLookUps, g_spent = 0; }
bool roomLeft(int keep = 0) {  // keep: look-ups that stay for others, and the same share of the time
    if (clockNow() - g_window > clockRate() / 4) renew();
    return g_left > keep && static_cast<double>(g_spent) < kSpan * static_cast<double>(clockRate()) * (kLookUps - keep) / kLookUps;
}
void note(uint32_t hash, For whom) {
    const auto [it, isNew] = g_noted.emplace(hash, whom);
    if (whom == For::background) {
        if (isNew) g_background.push_back(hash);
    } else if (isNew || it->second == For::background) {  // somebody wants to show it now: it overtakes the background
        it->second = For::page;
        g_forPages.push_back(hash);
    }
}
const Kept* lookUp(uint32_t hash, uint64_t now) {
    Kept k;
    k.at = now;
    if (!ask(hash, k.words)) return nullptr;
    g_noted.erase(hash);
    Kept& kept = g_kept[hash];
    if (!k.words.empty() && kept.words.empty()) {
        if (g_round.empty()) g_nextLook = now + kLanguage;
        g_round.push_back(hash);
    }
    return &(kept = std::move(k));
}
const Kept* fresh(uint32_t hash, uint64_t now) {  // what we have and may still use
    const auto it = g_kept.find(hash);
    return it != g_kept.end() && (!it->second.words.empty() || now - it->second.at < kAskAgain) ? &it->second : nullptr;
}
// Another language changes many texts at once. A few may also stand in two files of the game, which changes the order in which it searches
// them, and to read some ten thousand anew each time would never end. So few are another language only when all texts have been compared.
void lookAtLanguage(uint64_t now) {
    if (!g_toCompare) {
        if (now < g_nextLook || g_round.empty()) return;
        g_toCompare = std::min(kSamples, g_round.size()), g_odd = 0, g_nextLook = now + kLanguage;
    }
    for (; g_toCompare > 0; --g_toCompare) {
        if (!roomLeft()) return;  // the look goes on in the next tick
        const uint32_t hash = g_round[g_roundAt++ % g_round.size()];
        std::string today;
        if (!ask(hash, today)) return;
        const bool differs = !today.empty() && today != g_kept[hash].words;  // empty: its file has gone, the words stay good
        g_odd += differs, g_sinceOdd += differs || g_sinceOdd;
    }
    if (g_odd < (g_round.size() > kSamples ? kOdd : 1) && g_sinceOdd < g_round.size()) return;
    g_kept.clear(), g_round.clear();
    g_roundAt = g_sinceOdd = 0;
    ++g_changes;
    host::logLine("VINCO: names from the game: another language - all names are read anew");
}
bool serve(uint32_t hash) {  // false: names are off
    const uint64_t now = GetTickCount64();
    return fresh(hash, now) || lookUp(hash, now);
}

}  // namespace

std::string words(uint32_t hash) {
    if (!hash || g_off) return {};
    const uint64_t now = GetTickCount64();
    if (const Kept* k = fresh(hash, now)) return k->words;
    if (!roomLeft()) {
        note(hash, For::page);
        return {};
    }
    const Kept* const k = lookUp(hash, now);
    return k ? k->words : std::string();
}
bool waiting(uint32_t hash) { return !g_off && g_noted.count(hash) != 0; }
void want(const std::vector<uint32_t>& hashes) {
    if (!available()) return;  // nobody could look them up, and who waits for them would wait for nothing
    const uint64_t now = GetTickCount64();
    for (const uint32_t h : hashes)
        if (h && !fresh(h, now)) note(h, For::background);
}
void tick(uint64_t now) {
    if (g_off) return;
    renew();
    lookAtLanguage(now);
    while (!g_forPages.empty() && roomLeft()) {
        const uint32_t hash = g_forPages.back();
        g_forPages.pop_back();
        if (!serve(hash)) return;
    }
    while (!g_background.empty() && roomLeft(kForPages)) {
        const uint32_t hash = g_background.front();
        g_background.pop_front();
        if (!serve(hash)) return;
    }
}
unsigned changes() { return g_changes; }
bool available() { return !g_off && image::at(kTextOf) && image::at(kLockTake) && image::at(kLockGive); }
void startAnew() {
    g_kept.clear(), g_noted.clear(), g_forPages.clear(), g_background.clear(), g_round.clear();
    g_off = false, g_changes = 0, g_roundAt = g_toCompare = g_sinceOdd = g_odd = 0, g_nextLook = 0, g_left = kLookUps, g_spent = 0, g_window = 0;
}

}  // namespace vinco::texts
