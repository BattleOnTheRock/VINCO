// Reads how the game looks at its map while the map of the pause menu is open: the map's own matrix, so that names sit
// on the map exactly. Only reads, never writes, no search through memory: two fixed places and a short list.
// Build 1.0.2.1 only; on any other build ready() stays false and nothing is read.
//
// The way: the game's list of who listens to channel 0x23 of its events leads to the map's camera, the camera to the context it draws
// with, and there lie the four matrices of the last picture. Tested by tests/mapcameratest.cpp and tests/mapnamestest.cpp over made-up
// memory; in the game the release test's part "World map names" (map_probe.inc) measures it. Who found the places: CREDITS.md.
#pragma once
#include <windows.h>
#include <malloc.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iterator>

#include "game/first_bytes.h"
#include "map_labels.h"

namespace vhmaplabels {

struct Seen {
    bool open = false;       // the map is up
    bool usable = false;     // view can be drawn with
    bool inside = false, opening = false;  // the plan of a building; the map still slides in
    View view;
    float centre[3] = {}, zoom = 0, heading = 0;
    float cursor[2] = {};    // the map's cursor in pixels of view.w x view.h: for checking the projection
    // for the release test: how far the reading came, the size the game states, where the middle of the map comes out in it
    int step = 0;
    float stated[2] = {}, middle[2] = {};
};
// What `step` says. The last two: the map can be drawn on, or it is read but its middle is not the middle of the picture.
enum { NO_MANAGER, CLOSED, NO_HUB, NO_TABLE, NO_CHANNEL, NO_CAMERA, NO_SIZE, CHANGING, READ, STEPS };
inline const char* const kSteps[STEPS] = {"no map manager", "the map is closed", "no event hub", "no table in the hub", "the map's channel is missing", "no map camera in the channel",
    "a camera, but no screen size", "the matrices changed while they were read", "read"};

namespace camera {
constexpr uintptr_t kMapManager = 0x074FC260, kEventHub = 0x07F00518;
constexpr uint32_t kCheckCode = 0x022DA8C0;
static_assert(vinco::image::rowOf(kCheckCode), "the routine that shows the build has no row in game/first_bytes.h");
constexpr uint32_t kChannel = 0x23;


// a x b for matrices of 4 x 4 numbers, columns first. r may be a or b.
inline void times(const float* a, const float* b, float* r) {
    float out[16];
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row) {
            float sum = 0;
            for (int k = 0; k < 4; ++k) sum += a[k * 4 + row] * b[column * 4 + k];
            out[column * 4 + row] = sum;
        }
    std::memcpy(r, out, sizeof out);
}

// ---- Reading. All of this faults on a bad address: only MapCamera calls it, under its guard.
template <class T>
T get(uint64_t address) { return *reinterpret_cast<const volatile T*>(address); }
constexpr bool pointer(uint64_t p) { return p >= 0x10000 && p < (uint64_t{1} << 47) && p % 4 == 0; }

struct Raw { float a[16], b[16], c[16], d[16], centre[3]; };  // what the game may be writing at this moment
inline void copyRaw(uint64_t camera, uint64_t context, Raw& out) {
    std::memcpy(out.a, reinterpret_cast<const void*>(context + 0x1A4E0), 3 * sizeof out.a);  // A, B and C lie one behind the other
    std::memcpy(out.d, reinterpret_cast<const void*>(context + 0x1A6E0), sizeof out.d);
    std::memcpy(out.centre, reinterpret_cast<const void*>(camera + 0x300), sizeof out.centre);
}
// Read twice, the same both times: nobody was writing. The fence keeps the compiler from making one reading out of two.
inline bool steadyRaw(uint64_t camera, uint64_t context, Raw& out) {
    for (int go = 0; go < 8; ++go) {
        if (get<uint8_t>(context + 0x1ABF4) != 1) continue;  // the game says itself that they are not ready
        Raw again;
        copyRaw(camera, context, out);
        std::atomic_thread_fence(std::memory_order_seq_cst);
        copyRaw(camera, context, again);
        if (std::memcmp(&out, &again, sizeof again) == 0) return true;
    }
    return false;
}

inline bool isCamera(uint64_t p) {
    return p % 16 == 0 && pointer(get<uint64_t>(p)) && (get<uint32_t>(p + 0x148) & 0x400) == 0 && get<uint8_t>(p + 0x153) == 1 &&
           get<uint8_t>(p + 0x155) == 1 && pointer(get<uint64_t>(p + 0x1C0));
}
// From the event hub to the map's camera; 0, and `step` says where it ended.
inline uint64_t find(uint64_t game, int& step) {
    const uint64_t hub = get<uint64_t>(game + kEventHub);
    if (!pointer(hub)) return step = NO_HUB, 0;
    const uint64_t table = get<uint64_t>(hub + 0x20);
    const uint32_t places = get<uint32_t>(hub + 0x28);
    if (!pointer(table) || places < 1 || places > 65536) return step = NO_TABLE, 0;
    uint64_t entry = get<uint64_t>(table + uint64_t{kChannel % places} * 8);
    for (int i = 0; i < 32 && pointer(entry) && get<uint32_t>(entry) != kChannel; ++i) entry = get<uint64_t>(entry + 0x28);
    if (!pointer(entry) || get<uint32_t>(entry) != kChannel) return step = NO_CHANNEL, 0;
    uint64_t listener = get<uint64_t>(entry + 0x8);
    for (int i = 0; i < 16 && pointer(listener); ++i, listener = get<uint64_t>(listener + 0x10))
        if (const uint64_t p = listener - 0x2B0; pointer(p) && isCamera(p)) return p;
    return step = NO_CAMERA, 0;
}

inline bool sizeFits(float w, float h) { return w >= 100.f && w <= 16384.f && h >= 100.f && h <= 16384.f; }
// The middle of the map has to come out in the middle of the picture. Now and then the matrix works in another size than the context names:
// then the first of these sizes that fits is the right one. None fits: no names are better than wrong ones.
inline bool settleSize(Seen& s, float winW, float winH) {
    View& v = s.view;
    if (!v.project(s.centre[0], s.centre[1], v.w, v.h, s.middle[0], s.middle[1])) return false;
    const float sizes[][2] = {{v.w, v.h}, {winW, winH}, {3840, 2160}, {2560, 1440}, {1920, 1080}, {3440, 1440}, {1664, 936}, {1280, 720}};
    for (const auto& size : sizes)
        if (sizeFits(size[0], size[1]) && std::fabs(s.middle[0] - size[0] / 2) <= 4.f && std::fabs(s.middle[1] - size[1] / 2) <= 4.f) {
            v.w = size[0], v.h = size[1];
            return true;
        }
    return false;
}

inline void look(uint64_t game, float winW, float winH, Seen& s) {
    const uint64_t manager = get<uint64_t>(game + kMapManager);
    if (!pointer(manager)) return void(s.step = NO_MANAGER);
    if (get<uint8_t>(manager + 0x40D) != 1) return void(s.step = CLOSED);
    s.open = true;
    const uint64_t self = find(game, s.step);
    if (!self) return;
    const uint64_t context = get<uint64_t>(self + 0x1C0);
    s.heading = get<float>(self + 0x238), s.zoom = get<float>(self + 0x314);
    s.inside = get<uint8_t>(self + 0x3CC) != 0, s.opening = get<uint32_t>(self + 0x450) != 0;
    for (int i = 0; i < 3; ++i) s.centre[i] = get<float>(self + 0x300 + static_cast<uint64_t>(i) * 4);
    for (int i = 0; i < 2; ++i) s.stated[i] = get<float>(context + 0x19A44 + static_cast<uint64_t>(i) * 4), s.cursor[i] = get<float>(context + 0x19A58 + static_cast<uint64_t>(i) * 4);
    if (!sizeFits(s.stated[0], s.stated[1])) return void(s.step = NO_SIZE);
    Raw raw;
    if (!steadyRaw(self, context, raw)) return void(s.step = CHANGING);
    s.step = READ;
    std::memcpy(s.centre, raw.centre, sizeof s.centre);
    float all[16];
    times(raw.c, raw.b, all), times(all, raw.a, all), times(raw.d, all, all);
    std::memcpy(s.view.c, all, sizeof all);
    s.view.w = s.stated[0], s.view.h = s.stated[1], s.view.z = s.centre[2];
    s.usable = settleSize(s, winW, winH);
    if (s.usable) s.cursor[0] *= s.view.w / s.stated[0], s.cursor[1] *= s.view.h / s.stated[1];
}
}  // namespace camera

// The map's camera of the running game. Any thread; it keeps nothing but the game's address.
class MapCamera {
public:
    void start(uintptr_t gameBase) { game_ = gameBase && rightBuild(gameBase) ? gameBase : 0; }  // looks at the build, once
    bool ready() const { return game_ != 0; }
    // The view of this moment; winW and winH are the window's size. An empty one after a fault.
    Seen now(float winW, float winH) const {
        Seen s;
        if (game_ && !guarded(game_, winW, winH, s)) s = Seen{};
        return s;
    }

private:
    static bool guarded(uint64_t game, float winW, float winH, Seen& s) {
        DWORD code = 0;
        __try {
            camera::look(game, winW, winH, s);
            return true;
        } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
            return false;
        }
    }
    static bool rightBuild(uintptr_t game) {
        DWORD code = 0;
        __try {
            const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(game);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < static_cast<LONG>(sizeof *dos) || dos->e_lfanew > 0x1000) return false;
            const auto* const head = reinterpret_cast<const IMAGE_NT_HEADERS64*>(game + static_cast<uintptr_t>(dos->e_lfanew));
            return head->Signature == IMAGE_NT_SIGNATURE && head->OptionalHeader.SizeOfImage > 0x07F00520 &&
                   vinco::image::fits(vinco::image::rowOf(camera::kCheckCode)->build[0].first, reinterpret_cast<const uint8_t*>(game + camera::kCheckCode));
        } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();
            return false;
        }
    }

    uintptr_t game_ = 0;
};

// The picture on the screen is a little older than the memory: this keeps the last readings and tells how the map looked a moment ago.
class ViewDelay {
public:
    void add(double seconds, const Seen& s) {
        if (!s.usable || (!kept_.empty() && seconds < kept_.back().at)) kept_.clear();  // the map is gone, or the clock began anew
        if (!s.usable) return;
        if (!kept_.empty() && sameView(kept_.back().seen.view, s.view)) {
            kept_.back().seen = s;  // it stands: the time of the last movement stays
            return;
        }
        kept_.push_back({seconds, s});
        if (kept_.size() > 64) kept_.pop_front();
    }
    bool at(double seconds, Seen& out) const {
        if (kept_.empty()) return false;
        const auto after = std::find_if(kept_.begin(), kept_.end(), [&](const Reading& r) { return r.at > seconds; });
        if (after == kept_.begin() || after == kept_.end()) return out = (after == kept_.end() ? kept_.back() : kept_.front()).seen, true;
        const Reading &from = *std::prev(after), &to = *after;
        out = from.seen;
        const double between = to.at - from.at;
        if (between > 0.15 || from.seen.view.w != to.seen.view.w || from.seen.view.h != to.seen.view.h) return true;  // it stood still, or another picture size
        const float share = static_cast<float>((seconds - from.at) / between);
        const auto mix = [share](float a, float b) { return a + (b - a) * share; };
        for (int column = 0; column < 4; ++column)
            for (int row = 0; row < 4; ++row) out.view.c[column][row] = mix(from.seen.view.c[column][row], to.seen.view.c[column][row]);
        out.view.z = mix(from.seen.view.z, to.seen.view.z);
        return true;
    }

private:
    struct Reading { double at; Seen seen; };
    static bool sameView(const View& a, const View& b) { return std::memcmp(&a, &b, sizeof(View)) == 0; }
    std::deque<Reading> kept_;  // oldest first
};

}  // namespace vhmaplabels
