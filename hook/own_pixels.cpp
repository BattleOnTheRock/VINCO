// VINCO: an area with points of ours, drawn by the game itself out of the hook (2026-12-26). A test: question 421, own_pixels.h.
//
// Read in the program of build 1794606036, never seen working before this test:
//   game+0x33A6160  how the game shows a moving picture whose points come from the processor: a texture that is made with its first points, and for each
//                   next picture opened, copied row by row, and closed. Exactly that is done here, with the same arguments, only in full colour.
//   game+0x3C34710  puts one picture into the list the natives for drawing fill. It takes the texture itself and only notes its address, so a texture
//                   must live on for some pictures after it was drawn for the last time.
//   game+0x699250   gives a texture back, at once. So that waits until nobody can be reading any more.
// Nothing of the game is changed or detoured, and nothing of its films is touched: these textures are ours alone.
//
// Why not a film: a film has half the colour points and needs either an own name in the game's list of films or
// detours in the library that also plays the game's own. Here is full colour, a see-through part, and no film can lose anything.
#include "own_pixels.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <vector>

#include "crash.h"
#include "held.h"
#include "natives.h"
#include "own_pixels_card.h"
#include "ticks.h"

namespace vinco::ownpixels {
namespace {
constexpr uint64_t kSetOrder = 0xE374C7EB303387C6ull;  // SET_SCRIPT_GFX_DRAW_ORDER
constexpr int kUsualOrder = 4;                         // where the game's list stands by itself
constexpr uint8_t kPlain = 0x1C, kScreen = 0x1D;       // R8G8B8A8, the points as plain numbers or as what a screen shows (sRGB)

constexpr uintptr_t kDescribeRva = 0x501F4A0, kMakeRva = 0x5204E60, kOpenRva = 0x5121690, kCloseRva = 0x4E8ABE0, kGiveBackRva = 0x699250, kAddRva = 0x3C34710;
constexpr uintptr_t kTakeRva = 0x4B40, kGiveRva = 0x4D9DAB0, kLockRva = 0xAAD44E0;
struct Expect { uintptr_t rva; uint8_t bytes[24]; size_t count; };
const Expect kExpect[] = {
    {kDescribeRva, {0x56, 0x53, 0x44, 0x0F, 0xB7, 0x5C, 0x24, 0x50, 0x8A, 0x44, 0x24, 0x40, 0x44, 0x8A, 0x54, 0x24, 0x58, 0x8A, 0x5C, 0x24, 0x38}, 21},
    {kMakeRva, {0xE9, 0x4B, 0x70, 0x14, 0xFB}, 5},  // on to game+0x34BEB0
    {0x34BEB0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x68, 0x49, 0x89, 0xCC, 0x48, 0x89, 0xD1}, 22},
    {kOpenRva, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xF8, 0x06, 0x00, 0x00, 0x4C, 0x8B, 0x51, 0x30}, 23},
    {kCloseRva, {0x49, 0x89, 0xC8, 0x48, 0x8B, 0x49, 0x10, 0x48, 0x85, 0xC9, 0x75, 0x01, 0xC3, 0x49, 0x8B, 0x50, 0x30}, 17},
    {kGiveBackRva, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x85, 0xC0, 0x75, 0x06, 0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3}, 19},
    {0x4FB0380, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x66, 0xB8, 0xFF, 0xFF, 0x66, 0xF0, 0x0F, 0xC1, 0x41, 0x46}, 15},  // which counts down and lets go at none
    {kAddRva, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00}, 19},
    // How the game's own player calls them: the arguments behind the fourth, and that the second number of an opened texture is the length of a row.
    {0x33A63BA, {0xC6, 0x44, 0x24, 0x30, 0x01, 0xC7, 0x44, 0x24, 0x28, 0x08, 0x00, 0x00, 0x00, 0xE8, 0x94, 0xEA, 0xE5, 0x01}, 18},
    {0x33A6359, {0x8B, 0x84, 0x24, 0x88, 0x00, 0x00, 0x00}, 7},
    // A native for drawing: the lock it takes and with what, then what gives it back. The distances in the code name all three.
    {0x3C07B41, {0x48, 0x8D, 0x35, 0x98, 0xC9, 0xEC, 0x06, 0x48, 0x89, 0xF1, 0xE8, 0xF0, 0xCF, 0x3F, 0xFC}, 15},
    {0x3C07C00, {0xE9, 0xAB, 0x5E, 0x19, 0x01}, 5},
    {kTakeRva, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19}, 18},
    {kGiveRva, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A}, 8},
};

enum class Now { nothing, shown, rests, broken };
SRWLOCK g_lock = SRWLOCK_INIT;  // of all below. Taken inside the one of held.cpp, never the other way round
Now g_now = Now::nothing;
Game g_game;
int g_here = 0;  // 0 not looked, 1 all as read, -1 not on this build, 2 as read, but the game or the guard of its lock said no: none in this run
VincoOwnPixels g_how;
uint64_t g_until = 0, g_restAt = 0;
uint32_t g_rested = 0, g_picture = 0;
int32_t g_frame = 0;
bool g_first = true;
std::vector<uint32_t> g_card;  // the points; empty while there is no area
uint32_t* g_points = nullptr;  // of g_card, for the steps under a guard
void* g_texture[kRing];
int g_made = 0;
uint32_t g_wrongRow = 0;       // a texture that does not look as expected: the length of its rows
VincoOwnPixelsCount g_seen;

double millis(LONGLONG ticks) {
    static const double each = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1000.0 / static_cast<double>(f.QuadPart); }();
    return static_cast<double>(ticks) * each;
}
LONGLONG tellTime() { LARGE_INTEGER n; return QueryPerformanceCounter(&n), n.QuadPart; }
void setOrder(int order) {
    alignas(16) uint64_t taken[kMostCells] = {static_cast<uint32_t>(order)}, given[kResultCells] = {};
    NativeCall it = {taken, given, 1, kPassedResults};
    handlerOf(kSetOrder)(&it);
}

// ---- the steps in the game, each under a guard. No object that wants to be taken apart may stand in them
bool g_good = false;  // what the step says when it did not fault
void makeOne() {
    alignas(16) uint8_t description[0x20] = {};
    alignas(16) const float none[4] = {};
    alignas(16) struct { const void* points; uint64_t bytes, memory, size; uint32_t a; uint8_t b; } first = {g_points, card::kPoints * 4ull, 0, 0, 0, 0};
    g_good = false;
    g_game.describe(description, g_how.plain ? kPlain : kScreen, card::kWidth, card::kHeight, 1, 0, 0, 1, 1);
    void* const made = g_game.make(nullptr, description, 3, 2, &first, 8, 1, none, nullptr, nullptr);
    if (made) g_texture[g_made++] = made, g_good = true;
}
void drawOne() {
    g_good = false;
    card::bar(g_points, g_picture);
    void* const texture = g_texture[g_picture % kRing];
    alignas(16) Opened o;
    o.texture = texture;
    if (!g_game.open(&o)) return;
    constexpr uint32_t kRow = card::kWidth * 4;
    if (!o.at || o.row < kRow || o.row > 4 * kRow) {
        g_wrongRow = o.row ? o.row : 1;
        return g_game.close(&o);
    }
    for (int y = 0; y < card::kHeight; ++y) std::memcpy(o.at + static_cast<size_t>(y) * o.row, g_points + y * card::kWidth, kRow);
    _mm_sfence();
    g_seen.held = static_cast<uint64_t>(o.row) * card::kHeight * kRing;
    g_game.close(&o);
    g_seen.copied += card::kPoints * 4ull;
    ++g_picture;
    setOrder(g_how.order);
    static const float from[2] = {0, 0}, to[2] = {1, 1};
    g_game.take(g_game.lock);
    g_game.add(texture, g_how.x, g_how.y, g_how.width, g_how.height, 0, 255, 255, 255, 255, 0, from, to);
    g_game.give(g_game.lock);
    g_good = true;
}
void usualOrder() { setOrder(kUsualOrder); }
void giveBackAll() {
    while (g_made > 0) {
        const int at = g_made - 1;
        void* one = g_texture[at];
        g_texture[at] = nullptr, g_made = at;  // before the call: one that faults is not given back twice
        g_game.giveBack(&one);
    }
}
bool guarded(void (*step)(), Fault& fault) {
    __try {
        step();
        return true;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    return false;
}
// A fault ends the test for this run. What it had made stays with the game: whoever reads it may still be at it.
bool run(void (*step)(), const char* what) {
    Fault fault;
    const uint32_t depth = lockDepth();
    const bool before = ours;
    ours = true;  // the watcher counts the game's own calls only
    const bool good = guarded(step, fault);
    if (!good) giveLockBack(depth, "own pixels");
    ours = before;
    if (good) return true;
    g_now = Now::broken;
    char text[512];
    PlainText line(text, sizeof text);
    tellFault(fault, line);
    say("own pixels: %s: %s. None any more in this run, %d textures stay where they are", what, text, g_made);
    return false;
}

// A fault in the middle of drawing would leave the game's lock taken, and half a minute later the game would end. So the guard has to count it.
uint32_t g_deep = 0;
void tryLock() {
    const uint32_t before = lockDepth();
    g_game.take(g_game.lock);
    g_deep = lockDepth() - before;
    g_game.give(g_game.lock);
}
bool guardCounts() {
    if (run(tryLock, "the game's lock") && g_deep == 1) return true;
    return say("own pixels: the guard of the game's lock is off, so nothing is drawn"), false;
}

void rest(uint64_t now) { g_now = Now::rests, g_rested = 0, g_restAt = now; }
void refuse(uint64_t now, const char* why) {  // no fault: the game said no. What there is goes back in the usual way
    say("own pixels: %s", why);
    g_here = 2, rest(now);
}
bool step(int32_t frame) {  // once in each frame of the game, on a script thread of it. False: there is nothing left to do
    AcquireSRWLockExclusive(&g_lock);
    const uint64_t now = GetTickCount64();
    if (g_now == Now::shown && now > g_until) rest(now);
    if (g_now == Now::shown) {
        const int64_t gone = static_cast<int64_t>(frame) - g_frame;
        if (!g_first && gone > 1 && gone < Gate::kJump) g_seen.missed += static_cast<uint32_t>(gone - 1);
        g_frame = frame;
        const LONGLONG from = tellTime();
        if (g_made < kRing) {  // one in each frame, so that no frame has to wait for all of them
            if (run(makeOne, "making a texture") && !g_good) refuse(now, "the game makes no such texture");
            g_seen.making = std::max(g_seen.making, static_cast<float>(millis(tellTime() - from)));
        } else {
            const bool drawn = run(drawOne, "writing and drawing");
            const bool back = run(usualOrder, "the usual layer");  // the game's scripts draw from here on
            const float took = static_cast<float>(millis(tellTime() - from));
            if (drawn && back && g_good) {
                g_first = false, ++g_seen.frames;
                g_seen.all += took, g_seen.longest = std::max(g_seen.longest, took);
            } else if (drawn && back) {
                if (g_wrongRow) say("own pixels: a row of the texture is %u bytes long", g_wrongRow);
                refuse(now, "the texture could not be written");
            }
        }
    } else if (g_now == Now::rests && ++g_rested > kRestPictures && now - g_restAt > kRestMs) {
        const int had = g_made;
        if (run(giveBackAll, "giving the textures back")) {
            g_now = Now::nothing;
            say("own pixels: over, %d textures given back", had);
        }
    }
    g_seen.textures = static_cast<uint32_t>(g_made);
    const bool more = g_now == Now::shown || g_now == Now::rests;
    if (!more) std::vector<uint32_t>().swap(g_card), g_points = nullptr;
    ReleaseSRWLockExclusive(&g_lock);
    return more;
}
bool sound(const VincoOwnPixels& p) {
    for (const float f : {p.x, p.y, p.width, p.height})
        if (!std::isfinite(f)) return false;
    return p.order >= 0 && p.order <= 11 && p.width > 0 && p.height > 0;
}
int ask(const VincoOwnPixels* how, int most, bool& begins) {  // under the lock
    if (!how) {
        if (g_now == Now::shown) rest(GetTickCount64());
        return 1;
    }
    if (!g_here) g_here = !handlerOf(kSetOrder) || !find(g_game) ? -1 : guardCounts() ? 1 : 2;
    if (g_now == Now::broken || g_here == 2) return 0;
    if (g_here < 0) return -1;
    if (g_now == Now::shown && (g_how.plain != 0) != (how->plain != 0)) rest(GetTickCount64());  // other textures: these have to go first
    if (g_now == Now::rests) return 2;
    if (g_now == Now::nothing) {
        g_card.resize(card::kPoints), g_points = g_card.data();
        card::paint(g_points);
        g_seen = {}, g_first = true, g_picture = 0, g_wrongRow = 0, g_now = Now::shown, begins = true;
    }
    g_how = *how, g_until = GetTickCount64() + static_cast<uint64_t>(most < VINCO_LONGEST_HOLD ? most : VINCO_LONGEST_HOLD);
    return 1;
}
}  // namespace

// The program that runs the game puts jumps of its own on the opening and the closing (seen in the running game, 2026-12-27): the first bytes
// are a jump, filled up with CC, and all behind them is still what we read. The game itself goes through these jumps with every texture it
// opens, so we may too, as long as they lead into that program and to nobody else.
bool jumpOfTheHost(const uint8_t* is, const Expect& e, uint64_t at) {
    if ((e.rva != kOpenRva && e.rva != kCloseRva) || is[0] != 0xE9) return false;
    size_t same = 5;
    while (same < 10 && is[same] == 0xCC) ++same;
    if (e.count < same + 8 || std::memcmp(is + same, e.bytes + same, e.count - same) != 0) return false;
    int32_t away = 0, slot = 0;
    std::memcpy(&away, is + 1, sizeof away);
    uint64_t to = at + 5 + static_cast<int64_t>(away);
    uint8_t next[6];
    if (!readMemory(reinterpret_cast<const void*>(to), next, sizeof next)) return false;
    if (next[0] == 0xFF && next[1] == 0x25) {  // on over a written address
        std::memcpy(&slot, next + 2, sizeof slot);
        const uint64_t from = to + 6 + static_cast<int64_t>(slot);
        if (!readMemory(reinterpret_cast<const void*>(from), &to, sizeof to)) return false;
    }
    const auto host = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(host);
    const uint64_t size = reinterpret_cast<const IMAGE_NT_HEADERS*>(host + dos->e_lfanew)->OptionalHeader.SizeOfImage;
    return to >= host && to < host + size;
}
bool findInGame(Game& out) {
    uint8_t* const base = gameBase();
    if (!base || !knownBuild()) return say("own pixels: not on this build, nothing was done"), false;
    for (const Expect& e : kExpect) {
        uint8_t is[sizeof e.bytes];
        if (readMemory(base + e.rva, is, e.count) && std::memcmp(is, e.bytes, e.count) == 0) continue;
        if (readMemory(base + e.rva, is, e.count) && jumpOfTheHost(is, e, reinterpret_cast<uint64_t>(base) + e.rva)) {
            say("own pixels: game+0x%llX goes through the program that runs the game", static_cast<unsigned long long>(e.rva));
            continue;
        }
        say("own pixels: not on this build: other bytes at game+0x%llX. Nothing was done", static_cast<unsigned long long>(e.rva));
        return false;
    }
    const auto at = [base](auto& function, uintptr_t rva) { function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(base + rva); };
    at(out.describe, kDescribeRva), at(out.make, kMakeRva), at(out.open, kOpenRva), at(out.close, kCloseRva), at(out.giveBack, kGiveBackRva);
    at(out.add, kAddRva), at(out.take, kTakeRva), at(out.give, kGiveRva), at(out.lock, kLockRva);
    return true;
}

int hold(const VincoOwnPixels* how, int ms, VincoOwnPixelsCount* out) {
    if (out) *out = {};
    if (tickThread() != GetCurrentThreadId() || (how && (ms <= 0 || !sound(*how)))) return 0;
    AcquireSRWLockExclusive(&g_lock);
    bool begins = false;
    const int answer = ask(how, ms, begins);
    if (out) *out = g_seen, out->state = static_cast<int32_t>(g_now);
    ReleaseSRWLockExclusive(&g_lock);
    if (begins) say("own pixels: begins"), onhold::also(step);
    return answer;
}

}  // namespace vinco::ownpixels
