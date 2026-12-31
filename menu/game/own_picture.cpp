#include "own_picture.h"
#include <windows.h>
#include <cstdio>
#include <vector>
#include "image.h"

namespace vinco::ownpicture {
namespace {

// What kind of picture it is: written into 20h bytes of ours. For its own ones the game says R8G8B8A8, one size, no samples, kFirstTiles, one layer, kind 1.
using Describe = void (*)(void* out, uint8_t format, uint32_t width, uint32_t height, uint32_t sizes, uint8_t samples, uint8_t tiles, uint32_t layers, uint8_t kind);
// Makes it. With `memory` 0 and no older picture the points are copied into memory of the game at once, on this thread, so ours may go afterwards.
using Make = void* (*)(const char* name, const void* description, uint8_t memory, uint32_t use, const void* first, uint32_t flags, uint8_t one, const float* clear, const void* none, void* old);
using GiveBack = void (*)(void** picture);  // counts one user less and lets go of it at once when there is none
enum Routine : uint32_t { kDescribe = 0x501F4A0, kMake = 0x5204E60, kMakeBody = 0x034BEB0 /* where kMake jumps to */, kGiveBack = 0x0699250 };
constexpr uint8_t kPlainColours = 0x1C, kAnyTiles = 0xFF;
constexpr uint64_t kView = 0x28;  // in the picture: what a drawing is given. The snow takes it from there without a look

struct Waits { uint64_t picture, since; uint32_t ticks; };
std::vector<Waits> g_waiting;
bool g_broken = false;
double g_ms = 0;
std::string g_error;

struct First {  // the points as the game wants them: only the first field is read on this way, the rest has to be nothing
    const void* points;
    uint64_t bytes, memory, size;
    uint32_t a;
    uint8_t b[12];
};
static_assert(sizeof(First) == 0x30);

// The two calls. No object that wants to be taken apart may stand in them.
void callMake(Describe describe, Make making, const uint32_t* points, uint32_t side, void** out) {
    alignas(16) uint8_t description[0x20] = {};
    alignas(16) const float clear[4] = {};
    alignas(16) First first = {points, static_cast<uint64_t>(side) * side * 4, 0, 0, 0, {}};
    describe(description, kPlainColours, side, side, 1, 0, kAnyTiles, 1, 1);
    *out = making(nullptr, description, 0, 2, &first, 8, 0, clear, nullptr, nullptr);
}
uint64_t refuse(const char* why) { return g_error = why, 0; }
uint64_t broke(const char* what, unsigned long code) {
    char b[120];
    snprintf(b, sizeof b, "a fault %08lX while %s: none any more until the game starts anew", code, what);
    g_broken = true;
    return refuse(b);
}

}  // namespace

std::string whyNot() {
    if (g_broken) return g_error;
    if (!image::known()) return "only for game build 1794606036";
    for (const Routine r : {kDescribe, kMake, kMakeBody, kGiveBack})
        if (!image::at(r)) return "the code that makes pictures is not the known one";
    return {};
}
uint64_t make(const uint32_t* points, int side) {
    if (std::string why = whyNot(); !why.empty()) return g_error = std::move(why), 0;
    if (!points || side < 4 || side > kMostSide || (side & (side - 1))) return refuse("not a size for a picture");
    if (g_waiting.size() >= kMostWaiting) return refuse("too many old pictures wait");
    LARGE_INTEGER from, to, rate;
    QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&from);
    void* made = nullptr;
    unsigned long code = 0;
    const auto describe = reinterpret_cast<Describe>(image::at(kDescribe));
    const auto making = reinterpret_cast<Make>(image::at(kMake));
    if (!image::guarded([&] { callMake(describe, making, points, static_cast<uint32_t>(side), &made); }, &code)) return broke("making a picture", code);
    QueryPerformanceCounter(&to);
    g_ms = static_cast<double>(to.QuadPart - from.QuadPart) * 1000 / static_cast<double>(rate.QuadPart);
    const uint64_t picture = reinterpret_cast<uint64_t>(made);
    if (!picture) return refuse("the game made none");
    uint64_t view = 0;
    if (!image::plausible(picture) || !image::read(picture + kView, view) || !image::plausible(view)) {  // nobody may draw with it, and we do not know what it is
        g_broken = true;
        return refuse("what the game made does not look like a picture: none any more until the game starts anew");
    }
    g_error.clear();
    return picture;
}
void giveBack(uint64_t picture, uint64_t now) {
    if (picture) g_waiting.push_back({picture, now, 0});
}
void tick(uint64_t now) {
    if (g_waiting.empty()) return;
    for (Waits& w : g_waiting) ++w.ticks;
    const Waits first = g_waiting.front();  // one in a tick
    if (g_broken || first.ticks < kRestTicks || now < first.since + kRestMs) return;
    g_waiting.erase(g_waiting.begin());     // before the call: one that faults is not given back twice
    const auto back = reinterpret_cast<GiveBack>(image::at(kGiveBack));
    if (!back) return;
    void* one = reinterpret_cast<void*>(first.picture);
    unsigned long code = 0;
    if (!image::guarded([&] { back(&one); }, &code)) broke("giving a picture back", code);
}
std::size_t waiting() { return g_waiting.size(); }
bool roomForAnother() { return !g_broken && g_waiting.size() < kMostWaiting; }
double lastMs() { return g_ms; }
const std::string& lastError() { return g_error; }
void startAnew() { g_waiting.clear(), g_broken = false, g_ms = 0, g_error.clear(); }

}  // namespace vinco::ownpicture
