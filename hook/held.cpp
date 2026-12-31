// VINCO: pictures and lights of the game that the game draws for a plugin in every one of its frames. What it is for stands in held.h.
#include "held.h"

#include <cmath>
#include <cstring>
#include <initializer_list>
#include <iterator>

#include "crash.h"
#include "natives.h"
#include "shots.h"
#include "ticks.h"

namespace vinco::onhold {
std::atomic<bool> any{false};

namespace {
constexpr uint64_t kDrawByKey = 0x9F47B86CD5A28148ull;  // VI_DRAW_SPRITE_BY_KEY
constexpr uint64_t kSetOrder = 0xE374C7EB303387C6ull;   // SET_SCRIPT_GFX_DRAW_ORDER
constexpr uint64_t kDrawLight = 0xF206D80B2D261FB3ull;  // DRAW_LIGHT_WITH_RANGE
constexpr uint64_t kShooting = 0x32F80E5ECB9E97D7ull;   // IS_PED_SHOOTING
constexpr uint64_t kSinceShot = 0x38D4FA96D7A2C93Aull;  // TIME_SINCE_PED_LAST_SHOT, in seconds
constexpr uint64_t kFrameTime = 0xEB31C3C7A18DFDD6ull;  // GET_FRAME_TIME
// DISABLE_CONTROL_ACTION for one frame: the trigger and what belongs to it. Measured in the game on 2026-12-28 with the trigger held for a second: no
// round with it, 10 without; the trigger alone does not lock (11), DISABLE_PLAYER_FIRING does nothing. Aiming stays.
constexpr uint64_t kShutControl = 0xF863094301664992ull;
constexpr uint32_t kAttack = 0x07CE1E61;
constexpr int kUsualOrder = 4;                          // where the game's list stands by itself

struct Held {  // one kind of what is held
    const char* name;
    int count = 0;
    uint64_t until = 0;
    bool first = false, broken = false;
    int32_t last = 0;
    VincoHeldCount seen = {};
};
SRWLOCK g_lock = SRWLOCK_INIT;  // of all below but g_drawn
VincoHeld g_list[VINCO_MOST_HELD];
VincoLight g_shining[VINCO_MOST_LIGHTS];
Held g_pictures{"held pictures"}, g_lights{"held lights"}, g_limit{"shots a pull"};
struct Limit {
    VincoRef ped = {};
    int most = 0;
    bool finish = false, holds = false, stops = false;
    shots::Pull pull;
    shots::Shot shot;
} g_shots;
Also g_also = nullptr;
std::atomic<int64_t> g_drawn{INT64_MIN};  // the frame

uint64_t bits(float value) {
    uint32_t raw;
    std::memcpy(&raw, &value, sizeof raw);
    return raw;
}
void call(NativeHandler handler, const uint64_t* cells, int count) {
    alignas(16) uint64_t taken[kMostCells] = {}, given[kResultCells] = {};
    std::memcpy(taken, cells, static_cast<size_t>(count) * sizeof *cells);
    NativeCall it = {taken, given, count, kPassedResults};
    handler(&it);
}
uint64_t ask(uint64_t id, const uint64_t* cells, int count) {
    alignas(16) uint64_t taken[kMostCells] = {}, given[kResultCells] = {};
    std::memcpy(taken, cells, static_cast<size_t>(count) * sizeof *cells);
    NativeCall it = {taken, given, count, kPassedResults};
    handlerOf(id)(&it);
    return given[0];
}
float number(uint64_t cell) {
    const uint32_t raw = static_cast<uint32_t>(cell);
    float value;
    std::memcpy(&value, &raw, sizeof value);
    return value;
}
void setOrder(int order) {
    const uint64_t cell = static_cast<uint32_t>(order);
    call(handlerOf(kSetOrder), &cell, 1);
}
void drawPictures() {
    for (int i = 0; i < g_pictures.count; ++i) {
        const VincoHeld& p = g_list[i];
        setOrder(p.order);
        const uint64_t cells[] = {p.store, p.picture, bits(p.x), bits(p.y), bits(p.width), bits(p.height), bits(p.degrees), p.rgba >> 24, p.rgba >> 16 & 255,
                                  p.rgba >> 8 & 255, p.rgba & 255, bits(0), bits(0), bits(1), bits(1)};
        call(handlerOf(kDrawByKey), cells, static_cast<int>(std::size(cells)));
    }
}
void drawLights() {
    for (int i = 0; i < g_lights.count; ++i) {
        const VincoLight& l = g_shining[i];
        const uint64_t cells[] = {bits(l.x) | bits(l.y) << 32, bits(l.z), static_cast<uint32_t>(l.r), static_cast<uint32_t>(l.g), static_cast<uint32_t>(l.b), bits(l.range), bits(l.intensity)};
        call(handlerOf(kDrawLight), cells, static_cast<int>(std::size(cells)));
    }
}
void holdOn(bool on) {
    if (g_shots.holds != on) trigger.hold(g_shots.holds = on);
}
void stopShots() {
    Limit& l = g_shots;
    const uint64_t ped[] = {l.ped.a, l.ped.b}, none[2] = {}, stop[] = {0, kAttack, 1};
    const float since = number(ask(kSinceShot, ped, 2)), frame = number(ask(kFrameTime, none, 0));
    const bool fell = l.shot.fell((ask(kShooting, ped, 2) & 0xFF) != 0, since, frame);
    const shots::Order o = l.pull.step({GetTickCount64(), trigger.held(), fell, l.most, l.finish && trigger.canHold()});
    holdOn(o.hold), l.stops = o.stop;
    if (o.stop) ask(kShutControl, stop, 3);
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
bool sound(const VincoHeld& p) {
    for (const float f : {p.x, p.y, p.width, p.height, p.degrees})
        if (!std::isfinite(f)) return false;
    return p.order >= 0 && p.order <= 11;
}
bool sound(const VincoLight& l) {
    for (const float f : {l.x, l.y, l.z, l.range, l.intensity})
        if (!std::isfinite(f)) return false;
    for (const int32_t c : {l.r, l.g, l.b})
        if (c < 0 || c > 255) return false;
    return l.range >= 0 && l.range <= 60 && l.intensity >= 0 && l.intensity <= 100000;
}
void lookWhatIsHeld() { any.store(g_pictures.count || g_lights.count || g_limit.count || g_also, std::memory_order_relaxed); }
void letGo(Held& h) {
    h.count = 0, lookWhatIsHeld();
    if (&h == &g_limit && trigger.hold) holdOn(false), g_shots.stops = false, g_shots.pull.step({});
}

// One kind, for this frame. `after` runs also when the drawing faulted; it may be null.
void drawKind(Held& h, int32_t frame, void (*all)(), void (*after)()) {
    if (!h.count) return;
    if (GetTickCount64() > h.until) return letGo(h);
    const int64_t step = static_cast<int64_t>(frame) - h.last;
    if (!h.first && step > 1 && step < Gate::kJump) h.seen.missed += static_cast<uint32_t>(step - 1);
    h.first = false, h.last = frame, ++h.seen.frames;
    const uint32_t depth = lockDepth();
    const bool before = ours;
    ours = true;  // the watcher counts the game's own calls only
    Fault fault, second;
    const bool good = guarded(all, fault);
    if (!good) giveLockBack(depth, h.name);
    const bool back = !after || guarded(after, second);
    if (!back) giveLockBack(depth, h.name);
    ours = before;
    if (good && back) return;
    h.broken = true, letGo(h);
    char text[512];
    PlainText line(text, sizeof text);
    tellFault(good ? second : fault, line);
    say("%s: %s. None any more in this run", h.name, text);
}

template <class T, int Most>
int take(Held& h, T (&list)[Most], const T* from, int count, int ms, bool drawable, VincoHeldCount* out) {
    if (out) *out = {};
    if (tickThread() != GetCurrentThreadId() || count < 0 || count > Most || (count && (!from || ms <= 0))) return 0;
    for (int i = 0; i < count; ++i)
        if (!sound(from[i])) return 0;
    if (count && !drawable) return 0;
    AcquireSRWLockExclusive(&g_lock);
    const bool can = !h.broken || !count;
    if (can && count) {
        if (!h.count) h.seen = {}, h.first = true;
        std::memcpy(list, from, static_cast<size_t>(count) * sizeof *from);
        h.count = count, h.until = GetTickCount64() + static_cast<uint64_t>(ms < VINCO_LONGEST_HOLD ? ms : VINCO_LONGEST_HOLD);
        any.store(true, std::memory_order_relaxed);
    } else if (can) {
        letGo(h);
    }
    if (out) *out = h.seen;
    ReleaseSRWLockExclusive(&g_lock);
    return can;
}
}  // namespace

bool wants(int32_t frame) { return g_drawn.load(std::memory_order_relaxed) != frame; }

void draw(int32_t frame) {
    if (!TryAcquireSRWLockExclusive(&g_lock)) return;  // the next call in this frame does it
    if (any.load(std::memory_order_relaxed) && wants(frame)) {
        g_drawn.store(frame, std::memory_order_relaxed);
        drawKind(g_pictures, frame, drawPictures, [] { setOrder(kUsualOrder); });  // the game's scripts draw from here on
        drawKind(g_lights, frame, drawLights, nullptr);
        drawKind(g_limit, frame, stopShots, nullptr);
        if (g_also && !g_also(frame)) g_also = nullptr, lookWhatIsHeld();
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void also(Also step) {
    AcquireSRWLockExclusive(&g_lock);
    g_also = step, lookWhatIsHeld();
    ReleaseSRWLockExclusive(&g_lock);
}

int hold(const VincoHeld* pictures, int count, int ms, VincoHeldCount* out) {
    return take(g_pictures, g_list, pictures, count, ms, handlerOf(kDrawByKey) && handlerOf(kSetOrder), out);
}
int limitShots(const VincoRef* ped, int most, int finish, int ms, VincoShots* out) {
    if (out) *out = {};
    const bool wants = most > 0;
    if (tickThread() != GetCurrentThreadId() || most < 0 || (wants && (!ped || !ped->a || ms <= 0))) return 0;
    if (wants && !(trigger.held && trigger.canHold && trigger.hold && handlerOf(kShooting) && handlerOf(kSinceShot) && handlerOf(kFrameTime) && handlerOf(kShutControl))) return 0;
    AcquireSRWLockExclusive(&g_lock);
    const bool can = !g_limit.broken || !wants;
    if (can && wants) {
        if (!g_limit.count) g_limit.first = true;
        g_shots.ped = *ped, g_shots.most = most, g_shots.finish = finish != 0;
        g_limit.count = 1, g_limit.until = GetTickCount64() + static_cast<uint64_t>(ms < VINCO_LONGEST_HOLD ? ms : VINCO_LONGEST_HOLD);
        any.store(true, std::memory_order_relaxed);
    } else if (can && g_limit.count) {
        letGo(g_limit);
    }
    if (out) *out = {static_cast<uint32_t>(g_shots.pull.pulls()), static_cast<uint32_t>(g_shots.pull.count()), g_shots.stops, g_shots.holds};
    ReleaseSRWLockExclusive(&g_lock);
    return can;
}
int light(const VincoLight* lights, int count, int ms, VincoHeldCount* out) { return take(g_lights, g_shining, lights, count, ms, handlerOf(kDrawLight) != nullptr, out); }

}  // namespace vinco::onhold
