// How the game looks at its map (menu/map_camera.h, View in map_labels.h), read out of made-up memory: every step on the way, wrong sizes,
// matrices that change while they are read, bad pointers, and the delay behind the picture. mapnamestest tries the same with whole maps.
#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <thread>

#include "../menu/map_camera.h"
#include "support/check.h"

namespace {

using namespace vhmaplabels;

bool about(float a, float b, float off = 0.01f) { return std::fabs(a - b) <= off; }

// The map from straight above: `metres` a pixel of w x h, the middle at (cx, cy), turned by `turn`. As one matrix.
void above(float cx, float cy, float metres, float turn, float w, float h, float out[16]) {
    const float c = std::cos(turn) / metres, s = std::sin(turn) / metres;
    const float m[16] = {c, s, 0, 0, s, -c, 0, 0, 0, 0, 1, 0, w / 2 - c * cx - s * cy, h / 2 - s * cx + c * cy, 0, 1};
    std::memcpy(out, m, sizeof m);
}

struct Game {
    static constexpr std::size_t kSize = 0x7F10000;
    uint8_t *base = nullptr, *heap = nullptr;
    uint8_t *manager, *hub, *table, *entry, *listener, *camera, *context;
    template <class T>
    static void put(uint8_t* p, T v) { std::memcpy(p, &v, sizeof v); }
    Game() {
        base = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_READWRITE));
        for (const uintptr_t at : {uintptr_t{0}, camera::kMapManager, camera::kEventHub, uintptr_t{camera::kCheckCode}}) VirtualAlloc(base + at, 16, MEM_COMMIT, PAGE_READWRITE);
        put<uint16_t>(base, IMAGE_DOS_SIGNATURE), put<uint32_t>(base + 0x3C, 0x80), put<uint32_t>(base + 0x80, IMAGE_NT_SIGNATURE);
        put<uint32_t>(base + 0x80 + offsetof(IMAGE_NT_HEADERS64, OptionalHeader.SizeOfImage), kSize);
        std::memcpy(base + camera::kCheckCode, vinco::image::rowOf(camera::kCheckCode)->build[0].first.byte, vinco::image::kFirstBytes);
        heap = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x40000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        manager = heap, hub = heap + 0x1000, table = heap + 0x2000, entry = heap + 0x3100, listener = heap + 0x3800, camera = heap + 0x4000, context = heap + 0x8000;
        put(base + camera::kMapManager, manager), put(base + camera::kEventHub, hub);
        manager[0x40D] = 1;
        put(hub + 0x20, table), put<uint32_t>(hub + 0x28, 16);
        put(table + camera::kChannel % 16 * 8, heap + 0x3000);
        put<uint32_t>(heap + 0x3000, 0x13), put(heap + 0x3028, entry);  // another channel first
        put<uint32_t>(entry, camera::kChannel), put(entry + 0x8, listener), put(listener + 0x10, camera + 0x2B0);  // a listener that is no camera first
        put(camera, heap), put(camera + 0x1C0, context), camera[0x153] = camera[0x155] = 1;
        context[0x1ABF4] = 1;
        for (const uint32_t at : {0x1A4E0, 0x1A520, 0x1A560, 0x1A6E0})
            for (int i = 0; i < 4; ++i) put(context + at + i * 20, 1.f);  // each the matrix that changes nothing
        show(100, 200, 5, 0.3f, 1920, 1080);
    }
    ~Game() { VirtualFree(base, 0, MEM_RELEASE), VirtualFree(heap, 0, MEM_RELEASE); }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    void stated(float w, float h) { put(context + 0x19A44, w), put(context + 0x19A48, h); }
    void show(float cx, float cy, float metres, float turn, float w, float h) {
        float m[16];
        above(cx, cy, metres, turn, w, h, m);
        std::memcpy(context + 0x1A6E0, m, sizeof m);
        put(camera + 0x300, cx), put(camera + 0x304, cy), put(camera + 0x308, 12.f);
        stated(w, h);
    }
    MapCamera reader() const { MapCamera c; c.start(reinterpret_cast<uintptr_t>(base)); return c; }
    Seen now(float w = 1920, float h = 1080) const { return reader().now(w, h); }
};

void matrices() {
    float a[16], b[16], ab[16];
    for (int i = 0; i < 16; ++i) a[i] = static_cast<float>(i + 1), b[i] = static_cast<float>((i * 7) % 5 - 2);
    camera::times(a, b, ab);
    bool right = true;
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row) {
            float want = 0;
            for (int k = 0; k < 4; ++k) want += a[k * 4 + row] * b[column * 4 + k];
            right = right && ab[column * 4 + row] == want;
        }
    check("times: columns first", right);
    float left[16], other[16];
    std::memcpy(left, a, sizeof a), std::memcpy(other, b, sizeof b);
    camera::times(left, b, left), camera::times(a, other, other);
    check("times: into one of its own", std::memcmp(left, ab, sizeof ab) == 0 && std::memcmp(other, ab, sizeof ab) == 0);

    View v;
    float x = -1, y = -2;
    check("view: an empty one shows nothing and leaves the numbers", !v.project(0, 0, 100, 100, x, y) && x == -1 && y == -2);
    float m[16];
    above(100, 200, 5, 0, 1920, 1080, m);
    std::memcpy(v.c, m, sizeof m), v.w = 1920, v.h = 1080;
    check("view: the middle", v.project(100, 200, 1920, 1080, x, y) && about(x, 960) && about(y, 540));
    check("view: 50 m north and 100 m east, in a picture of half the size", v.project(200, 250, 960, 540, x, y) && about(x, 490) && about(y, 265), std::to_string(x) + " " + std::to_string(y));
    v.c[2][0] = 2.f, v.z = 10.f;
    check("view: the height of the plane counts", v.project(100, 200, 1920, 1080, x, y) && about(x, 980));
    for (const float depth : {0.f, -1.f, 0.0001f, std::numeric_limits<float>::quiet_NaN()}) v.c[3][3] = depth, check("view: behind the viewer, " + std::to_string(depth), !v.project(100, 200, 1920, 1080, x, y));
    v.c[3][3] = 2.f, v.z = 0;
    check("view: twice as deep, half as far", v.project(100, 200, 1920, 1080, x, y) && about(x, 480) && about(y, 270));
    v.c[3][0] = std::numeric_limits<float>::infinity();
    check("view: no finite number", !v.project(100, 200, 1920, 1080, x, y));
    v.c[3][0] = 0, v.h = 0.5f;
    check("view: no size", !v.project(100, 200, 1920, 1080, x, y));
}

void way() {
    Game g;
    const auto step = [&] { return g.now().step; };
    {
        const Seen s = g.now();
        float x = 0, y = 0;
        s.view.project(100, 200, 1920, 1080, x, y);
        check("way: read, and the middle is the middle", s.open && s.usable && s.step == READ && about(x, 960, 0.05f) && about(y, 540, 0.05f), kSteps[s.step]);
        check("way: what it says besides", s.centre[0] == 100 && s.centre[1] == 200 && s.view.z == 12 && s.stated[0] == 1920 && s.stated[1] == 1080 && about(s.middle[0], 960, 0.05f) && !s.inside && !s.opening);
    }
    Game::put(g.camera + 0x238, 1.5f), Game::put(g.camera + 0x314, 0.25f), g.camera[0x3CC] = 7, Game::put<uint32_t>(g.camera + 0x450, 1);
    Game::put(g.context + 0x19A58, 300.f), Game::put(g.context + 0x19A5C, 400.f);
    Seen s = g.now();
    check("way: heading, zoom, cursor, a building's plan, it slides in", s.heading == 1.5f && s.zoom == 0.25f && s.cursor[0] == 300 && s.cursor[1] == 400 && s.inside && s.opening);

    // from the end of the way to its beginning, each step breaks alone
    g.context[0x1ABF4] = 0;
    s = g.now();
    check("way: the game says the matrices are not ready", s.step == CHANGING && s.open && !s.usable && s.zoom == 0.25f);
    g.context[0x1ABF4] = 1;
    for (const float w : {0.f, 99.f, 16385.f, std::numeric_limits<float>::quiet_NaN()}) g.stated(w, 1080), check("way: no size, " + std::to_string(w), step() == NO_SIZE && !g.now().usable);
    g.stated(1920, 1080);
    const auto noCamera = [&](const char* what, uint8_t* at, auto broken, auto good) {
        Game::put(at, broken);
        check(std::string("way: no camera: ") + what, step() == NO_CAMERA);
        Game::put(at, good);
        check(std::string("way: and again with it: ") + what, step() == READ);
    };
    noCamera("bit 0x400", g.camera + 0x148, uint32_t{0x400}, uint32_t{0x3FF});
    noCamera("+0x153", g.camera + 0x153, uint8_t{0}, uint8_t{1});
    noCamera("+0x155", g.camera + 0x155, uint8_t{2}, uint8_t{1});
    noCamera("the context", g.camera + 0x1C0, uint64_t{0x10002}, g.context);
    noCamera("its table", g.camera, uint64_t{0}, g.heap);
    noCamera("not at a multiple of 16", g.listener + 0x10, g.camera + 0x2B4, g.camera + 0x2B0);
    noCamera("nobody listens", g.entry + 0x8, uint64_t{0}, g.listener);
    Game::put(g.listener + 0x10, g.listener);
    check("way: listeners in a circle end", step() == NO_CAMERA);
    Game::put(g.listener + 0x10, g.camera + 0x2B0);
    Game::put(g.heap + 0x3028, g.heap + 0x3000);
    check("way: channels in a circle end", step() == NO_CHANNEL);
    Game::put(g.heap + 0x3028, uint64_t{0});
    check("way: no such channel", step() == NO_CHANNEL);
    Game::put(g.heap + 0x3028, g.entry);
    for (const uint32_t n : {0u, 65537u}) Game::put(g.hub + 0x28, n), check("way: a table of " + std::to_string(n), step() == NO_TABLE);
    Game::put<uint32_t>(g.hub + 0x28, 16), Game::put(g.hub + 0x20, uint64_t{0xFFFF});
    check("way: no table", step() == NO_TABLE);
    Game::put(g.hub + 0x20, g.table), Game::put(g.base + camera::kEventHub, uint64_t{0});
    check("way: no hub", step() == NO_HUB);
    Game::put(g.base + camera::kEventHub, uint64_t{0x700000000000});
    s = g.now();
    check("way: a pointer to nowhere is an empty answer, no crash", !s.open && !s.usable && s.step == NO_MANAGER);
    Game::put(g.base + camera::kEventHub, g.hub), g.manager[0x40D] = 0;
    check("way: closed", step() == CLOSED && !g.now().open);
    g.manager[0x40D] = 1, Game::put(g.base + camera::kMapManager, uint64_t{0});
    check("way: no manager", step() == NO_MANAGER);
    Game::put(g.base + camera::kMapManager, g.manager);
    check("way: all of it again", step() == READ && g.now().usable);
}

void sizes() {
    Game g;
    const auto used = [&](float winW, float winH) { const Seen s = g.now(winW, winH); return s.usable ? s.view.w : 0.f; };
    g.stated(3440, 1440);
    check("size: the window's, when the game names a wrong one", used(1920, 1080) == 1920);
    check("size: a known one, when the window's is wrong as well", used(2000, 1000) == 1920);
    Game::put(g.context + 0x19A58, 1720.f), Game::put(g.context + 0x19A5C, 720.f);
    const Seen s = g.now();
    check("size: the cursor in the pixels of the view", about(s.cursor[0], 960) && about(s.cursor[1], 540) && s.stated[0] == 3440);
    constexpr float kSizes[][2] = {{3840, 2160}, {2560, 1440}, {3440, 1440}, {1664, 936}, {1280, 720}};
    for (const auto& size : kSizes) {
        g.show(100, 200, 5, 0.3f, size[0], size[1]), g.stated(500, 500);
        check("size: " + std::to_string(size[0]), used(0, 0) == size[0]);
    }
    g.show(100, 200, 5, 0, 1920, 1080), Game::put(g.camera + 0x300, 119.f);
    check("size: 3.8 pixels beside the middle", used(1920, 1080) == 1920);
    Game::put(g.camera + 0x300, 121.f);
    const Seen off = g.now();
    check("size: 4.2 pixels: no names are better than wrong ones", !off.usable && off.open && off.step == READ && about(off.middle[0], 964.2f, 0.05f), std::to_string(off.middle[0]));
}

// Another thread writes the matrix as the game does. A reading that is half of one and half of the other may never come out.
void changing() {
    Game g;
    std::atomic<bool> stop{false};
    std::atomic<int> written{0};
    g.show(100, 100, 5, 0, 1920, 1080);
    std::thread writer([&] {
        for (int i = 0; !stop; ++i) {
            const float to = i & 1 ? 100.f : 4000.f;
            g.show(to, to, 5, 0, 1920, 1080);
            written = i;
        }
    });
    const MapCamera reader = g.reader();
    int good = 0, refused = 0, wrong = 0;
    float a[16], b[16];
    above(100, 100, 5, 0, 1920, 1080, a), above(4000, 4000, 5, 0, 1920, 1080, b);
    while (written < 1000) Sleep(0);
    for (int i = 0; i < 200000; ++i) {
        const Seen s = reader.now(1920, 1080);
        if (!s.usable) ++refused;
        else if (std::memcmp(s.view.c, s.centre[0] == 100.f ? a : b, sizeof a) == 0) ++good;
        else ++wrong;
    }
    stop = true;
    writer.join();
    check("changing: no view of two halves", good > 0 && wrong == 0, std::to_string(good) + " whole, " + std::to_string(refused) + " refused, " + std::to_string(wrong) + " wrong");
    g.show(100, 100, 5, 0, 1920, 1080);
    check("changing: and it is quiet afterwards", reader.now(1920, 1080).usable);
}

void builds() {
    Game g;
    check("build: this one", g.reader().ready());
    MapCamera none;
    check("build: nothing before start", !none.ready() && none.now(1920, 1080).step == NO_MANAGER && !none.now(1920, 1080).open);
    none.start(0);
    check("build: no game", !none.ready());
    none.start(0x700000000000);
    check("build: an address of nothing", !none.ready());
    g.base[camera::kCheckCode + 7] ^= 1;
    check("build: other code", !g.reader().ready() && !g.now().open);
    g.base[camera::kCheckCode + 7] ^= 1;
    Game::put<uint32_t>(g.base + 0x80 + offsetof(IMAGE_NT_HEADERS64, OptionalHeader.SizeOfImage), 0x07F00520);
    check("build: an image that is too small", !g.reader().ready());
}

Seen at(float x, float w = 1920) {
    Seen s;
    s.usable = true, s.view.w = w, s.view.h = 1080;
    for (int i = 0; i < 4; ++i) s.view.c[i][i] = 1;
    s.view.c[3][0] = x, s.view.z = x / 10, s.zoom = x;
    return s;
}
void delay() {
    ViewDelay d;
    Seen out;
    const auto x = [&](double t) { return d.at(t, out) ? out.view.c[3][0] : -1.f; };
    check("delay: nothing kept", x(1) == -1);
    d.add(1.00, at(100)), d.add(1.10, at(200));
    check("delay: before the first, after the last", x(0.5) == 100 && x(1.0) == 100 && x(1.1) == 200 && x(9) == 200);
    check("delay: mixed in proportion", about(x(1.025), 125, 0.01f) && about(out.view.z, 12.5f, 0.001f) && out.zoom == 100);
    d.add(1.12, at(200)), d.add(1.30, at(200)), d.add(1.31, at(300));
    check("delay: it stood still, then it moved: no gliding through the pause", x(1.2) == 200 && x(1.309) == 200 && x(1.31) == 300);
    d.add(1.33, at(400, 2560));
    check("delay: another picture size is not mixed", x(1.32) == 300 && out.view.w == 1920 && x(1.33) == 400 && out.view.w == 2560);
    d.add(1.34, Seen{});
    check("delay: one that is not usable empties it", x(1.33) == -1);
    for (int i = 0; i < 100; ++i) d.add(i * 0.01, at(static_cast<float>(i)));
    check("delay: 64 at most", x(0) == 36 && x(0.99) == 99, std::to_string(x(0)));
    d.add(0.2, at(7));
    check("delay: a clock that began anew", x(0.2) == 7 && x(0.99) == 7);
}

}  // namespace

int main() {
    matrices();
    way();
    sizes();
    changing();
    builds();
    delay();
    return vtest::finish("mapcameratest");
}
