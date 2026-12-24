// The symbols of places (menu/place_icons.h) without the game: each one draws something, stays in its square and is made of
// convex shapes (the overlay fills no others). With a file name it writes a sheet for tools/launch_preview.py.
#include "../menu/place_icons.h"
#include "../tools/preview_records.h"

#include <cstdio>

static int g_bad = 0, g_all = 0, g_shapes = 0;
static float g_l, g_t, g_r, g_b;
static bool g_in = true, g_convex = true;
static void expect(bool ok, const char* icon, const char* what) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL  %s: %s\n", icon, what);
}
static void rect(float x, float y, float w, float h, uint32_t c) { if (preview::g_file) preview::rect(x, y, w, h, c); }
static void poly(const float* p, int n, uint32_t c) {
    ++g_shapes;
    float sign = 0.f;
    for (int i = 0; i < n; ++i) {
        const float x = p[2 * i], y = p[2 * i + 1];
        g_in &= x >= g_l && x <= g_r && y >= g_t && y <= g_b;
        const int j = (i + 1) % n, k = (i + 2) % n;
        const float turn = (p[2 * j] - x) * (p[2 * k + 1] - p[2 * j + 1]) - (p[2 * j + 1] - y) * (p[2 * k] - p[2 * j]);
        if (std::fabs(turn) < 1e-9f) continue;
        g_convex &= sign == 0.f || (turn > 0.f) == (sign > 0.f);
        sign = turn;
    }
    if (preview::g_file) preview::shape(p, n, c);
}
static void text(const char* s, float x, float y, float size, uint32_t c, int align) { if (preview::g_file) preview::text(s, x, y, size, c, align); }

int main(int argc, char** argv) {
    if (argc > 1 && fopen_s(&preview::g_file, argv[1], "wb")) return 2;
    const vhplace::Canvas c{rect, poly, text, nullptr};
    rect(0, 0, 1, 0.5f, 0x9FB6C8FF), rect(0, 0.5f, 1, 0.5f, 0x4A4640FF);
    const uint32_t plates[] = {0xE5484DFF, 0x3B82F6FF, 0xF28C28FF, 0x2EA66FFF, 0x8B5CF6FF};
    int i = 0;
    for (const char* name : vhplace::kIcons) {
        const float x = 0.06f + (i % 10) * 0.097f, y = 0.09f + static_cast<float>(i / 10) * 0.19f, size = 0.1f;
        const float half = size * 0.56f;  // the ends of the lines may reach a little further than the square
        g_l = x - half * vhplace::kAspect, g_r = x + half * vhplace::kAspect, g_t = y - half, g_b = y + half;
        g_in = g_convex = true, g_shapes = 0;
        expect(vhplace::symbol(c, name, x, y, size, preview::g_file ? 0 : 0xFFFFFFFF) && g_shapes > 0, name, "draws nothing");
        expect(g_in, name, "leaves its square");
        expect(g_convex, name, "has a shape that is not convex");
        expect(vhplace::draw(c, name, x, y, size, 0xFFFFFFFF, plates[i % 5]) && g_in, name, "on its plate");
        vhplace::draw(c, name, x + 0.034f, y + 0.07f, 0.034f, 0xFFFFFFFF, plates[i % 5]);
        text(name, x - 0.012f, y + 0.055f, 0.018f, 0xFFFFFFFF, 1);
        ++i;
    }
    g_shapes = 0;
    expect(!vhplace::draw(c, "nothing", 0.5f, 0.5f, 0.1f, 0xFFFFFFFF) && !vhplace::draw(c, "pin", NAN, 0.5f, 0.1f, 0xFFFFFFFF) && !vhplace::draw(c, "pin", 0.5f, 0.5f, 0.f, 0xFFFFFFFF) &&
               !vhplace::draw({rect, nullptr, text, nullptr}, "pin", 0.5f, 0.5f, 0.1f, 0xFFFFFFFF) && !g_shapes, "-", "a wrong name, place or size draws nothing");
    if (preview::g_file) std::fclose(preview::g_file);
    std::printf("placeiconstest: %s, %d checks, %d failed\n", g_bad ? "FAIL" : "PASS", g_all, g_bad);
    return g_bad ? 1 : 0;
}
