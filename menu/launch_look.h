// The launch screen's refined look (2026-12-24): rounder, softer, calmer. Nothing new in name, colours, texts or
// steps; this file holds what the pages in launch_ui.h are drawn with since then:
//   - one system of measures: radii (outer larger than inner), spacing, sizes of type
//   - soft depth instead of outlines: a shadow under a surface, a little light on its upper edge
//   - real rings (a stroke, not two shapes on top of each other), so a focus ring also stands on a picture
//   - the ground: a quiet blend, and the coast at night with a far and a near row of houses, a glow and water
//   - fitting: the pages are laid out for 16:9; on a wider or narrower window they keep their proportions in the
//     middle, and what spans the whole layout (bars, ground) spans the whole window
//   - motion: a page glides in for a fifth of a second. Only with State::motion, never with the calm start screen,
//     and never in the way: keys and clicks count from the first frame
// It is included by launch_ui.h between its shapes and its parts, and needs what stands above that place. Only the
// drawing layer's own four calls and, where the hook has it, its blend of two colours are used; without the blend
// the same is drawn in bands, without shapes in rectangles.
#pragma once

namespace vhlaunchui {
namespace look {
// radii in screen heights: what lies inside is rounder by less than what holds it
constexpr float kRoundCard = 0.022f;   // cards and panels
constexpr float kRoundTile = 0.014f;   // what stands in a card: icon tiles, the track of a choice
constexpr float kRoundRow = 0.010f;    // a line in a list, a segment in a track, a key in the footer
constexpr float kRoundTick = 0.0065f;  // a tick box
// spacing: steps of 4 px at 1080
constexpr float kGap = 0.020f;  // between cards
constexpr float kPad = 0.026f;  // from a card's edge to what is in it
// sizes of type
constexpr float kH1 = 0.042f, kLead = 0.030f, kTitle = 0.026f, kBody = 0.0205f, kSmall = 0.0185f, kCaption = 0.0165f;
// motion
constexpr float kTurn = 0.22f;    // seconds a page takes to arrive
constexpr float kSlide = 0.018f;  // how far it comes from, in screen widths of the layout
constexpr float kRise = 0.016f;   // ... or from below, in screen heights
constexpr float kLayout = 16.f / 9.f;
}  // namespace look

// Colours the look adds. kQuiet is the quiet text that still reads (4.5 to 1 and more on ground, bar and surfaces);
// kText3 stays for marks that are no text.
constexpr uint32_t kQuiet = col(0x9BA7A3), kMintDown = col(0x74BFB1), kDeep = col(0x1A2025), kLift = col(0x364046);

constexpr uint32_t seen(uint32_t rgba, uint32_t alpha) { return (rgba & 0xFFFFFF00u) | alpha; }  // the colour, this solid
inline float easeOut(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return 1.f - (1.f - t) * (1.f - t) * (1.f - t);
}

// ---- fitting and motion: a canvas in front of the real one -----------------------------------------------------
// The canvas has no room for a word of its own, so the one in use stands here, for the thread that draws.
struct Fit {
    const Canvas* base = nullptr;
    float kx = 1.f, ox = 0.f, ky = 1.f, oy = 0.f;  // layout to window
    float dx = 0.f, dy = 0.f, alpha = 1.f;         // where the page is on its way in
    bool snap = false;                             // the layout's edges are the window's
};
inline thread_local Fit g_fit;
inline float fitX(float x) {
    const Fit& f = g_fit;
    if (f.snap && x <= 0.f) return 0.f;
    if (f.snap && x >= 1.f) return 1.f;
    return (x + f.dx) * f.kx + f.ox;
}
inline float fitY(float y) {
    const Fit& f = g_fit;
    if (f.snap && y <= 0.f) return 0.f;
    if (f.snap && y >= 1.f) return 1.f;
    return (y + f.dy) * f.ky + f.oy;
}
inline uint32_t fitColour(uint32_t rgba) {
    const float a = g_fit.alpha;
    return a >= 1.f ? rgba : (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(static_cast<float>(rgba & 0xFFu) * a);
}
inline void fitRect(float x, float y, float w, float h, uint32_t rgba) {
    const float x0 = fitX(x), y0 = fitY(y);
    g_fit.base->rect(x0, y0, fitX(x + w) - x0, fitY(y + h) - y0, fitColour(rgba));
}
inline int fitPoints(const float* xy, int count, float* out) {
    count = std::min(count, 64);
    for (int i = 0; i < count; ++i) out[2 * i] = fitX(xy[2 * i]), out[2 * i + 1] = fitY(xy[2 * i + 1]);
    return count;
}
inline void fitPoly(const float* xy, int count, uint32_t rgba) {
    float p[128];
    count = fitPoints(xy, count, p);
    g_fit.base->poly(p, count, fitColour(rgba));
}
inline void fitBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    float p[128];
    count = fitPoints(xy, count, p);
    g_fit.base->blend(p, count, fitColour(from), fitColour(to), fitX(x0), fitY(y0), fitX(x1), fitY(y1));
}
inline void fitText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    g_fit.base->text(utf8, fitX(x), fitY(y), size * g_fit.ky, fitColour(rgba), align);
}
inline void fitImage(int which, float x, float y, float w, float h, float opacity) {
    const float x0 = fitX(x), y0 = fitY(y);
    g_fit.base->image(which, x0, y0, fitX(x + w) - x0, fitY(y + h) - y0, opacity * g_fit.alpha);
}
// While it lives, FITTED draws on BASE through the fit. Fits do not nest: the one before comes back afterwards.
struct Fitting {
    Fit before;
    Canvas fitted;
    Fitting(const Canvas& base, const Fit& fit) : before(g_fit) {
        g_fit = fit, g_fit.base = &base;
        fitted = Canvas{fitRect, base.poly ? fitPoly : nullptr, fitText, fitImage, base.hasBack, base.cuts, base.blend ? fitBlend : nullptr};
    }
    Fitting(Canvas&&, const Fit&) = delete;  // it keeps the address: a canvas made in the same line would be gone
    ~Fitting() { g_fit = before; }
    Fitting(const Fitting&) = delete;
    Fitting& operator=(const Fitting&) = delete;
};
// While it lives, nothing is on its way: for the bars, which stand while the page between them arrives.
struct Still {
    float dx = g_fit.dx, dy = g_fit.dy, alpha = g_fit.alpha;
    Still() { g_fit.dx = g_fit.dy = 0.f, g_fit.alpha = 1.f; }
    ~Still() { g_fit.dx = dx, g_fit.dy = dy, g_fit.alpha = alpha; }
    Still(const Still&) = delete;
    Still& operator=(const Still&) = delete;
};
// The fit for a window that is WIDE times as wide as high: the layout keeps its proportions, in the middle
// (ANCHOR 0), at the left (-1) or at the right edge (1).
inline Fit fitFor(float wide, int anchor = 0) {
    Fit f;
    if (!(wide > 0.2f && wide < 12.f)) wide = look::kLayout;
    const float scale = std::min(1.f, wide / look::kLayout);  // a narrower window: everything smaller
    f.kx = scale * look::kLayout / wide, f.ky = scale;
    f.ox = anchor < 0 ? 0.f : anchor > 0 ? 1.f - f.kx : (1.f - f.kx) / 2;
    f.oy = (1.f - f.ky) / 2;
    f.snap = anchor == 0;
    return f;
}
inline bool fitsAsIs(float wide) { return std::fabs(wide - look::kLayout) < 0.004f; }
// Where the pointer is in the layout.
inline Input fitInput(Input in, const Fit& f) {
    in.mx = (in.mx - f.ox) / f.kx, in.my = (in.my - f.oy) / f.ky;
    return in;
}
// The way back, for a pointer nobody holds (the tests): a point of the layout on a window that is WIDE times as wide as high.
inline Input onWindow(Input in, float wide) {
    if (fitsAsIs(wide)) return in;
    const Fit f = fitFor(wide);
    in.mx = in.mx * f.kx + f.ox, in.my = in.my * f.ky + f.oy;
    return in;
}

// How far the page that is shown has come, 0 to 1; it notes a change of page (or of the tour's mod) by itself.
// Without State::motion, with the calm start screen and on the loading page everything stands at once.
inline float arrival(State& s) {
    const int tour = s.page == TOUR ? s.tour : -1;
    if (s.page != s.shown || tour != s.shownTour) {
        // the pages' numbers are their order: the assistant's pages come from the side they lie on, the others from below
        const auto place = [](int page) { return page == DESIGNS ? SEE * 100 + 50 : page * 100; };  // it came later, and lies behind SEE
        const int was = place(s.shown) + std::max(0, s.shownTour), now = place(s.page) + std::max(0, tour);
        s.comes = s.shown < WELCOME || s.page < WELCOME ? 0 : now >= was ? 1 : -1;
        s.shown = s.page, s.shownTour = tour, s.turnedAt = s.t;
    }
    if (!s.motion || s.calm || s.page == COVER) return 1.f;
    const float gone = s.t - s.turnedAt;
    return gone < 0.f || gone >= look::kTurn ? 1.f : gone / look::kTurn;
}
inline bool moving(const State& s) {  // for the caller: frames follow faster while something moves
    return s.motion && !s.calm && s.page != COVER && (s.page != s.shown || (s.t - s.turnedAt >= 0.f && s.t - s.turnedAt < look::kTurn));
}

// ---- shapes ----------------------------------------------------------------------------------------------------
// A quarter of a circle into P: COUNT points from A0 to A1 degrees around CX, CY. Returns the number of floats written.
inline int arc(float* p, float cx, float cy, float rx, float ry, float a0, float a1, int count) {
    for (int i = 0; i < count; ++i) {
        const float a = (a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(count - 1)) * kRad;
        p[2 * i] = cx + std::cos(a) * rx, p[2 * i + 1] = cy + std::sin(a) * ry;
    }
    return count * 2;
}
// A filled shape with round corners, as box, with all the corners the drawing layer takes: large radii stay round in 4K.
inline void rounded(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t rgba) {
    if (w <= 0.f || h <= 0.f) return;
    if (!c.poly || radius <= 0.f) return c.rect(x, y, w, h, rgba);
    const float ry = std::min(radius, h / 2), rx = std::min(ry * kAspect, w / 2);
    const int k = ry < 0.008f ? 4 : ry < 0.016f ? 6 : 8;  // small corners need fewer: under a third of a pixel off in 4K
    float p[64];
    int n = 0;
    n += arc(p + n, x + w - rx, y + h - ry, rx, ry, 0.f, 90.f, k);
    n += arc(p + n, x + rx, y + h - ry, rx, ry, 90.f, 180.f, k);
    n += arc(p + n, x + rx, y + ry, rx, ry, 180.f, 270.f, k);
    n += arc(p + n, x + w - rx, y + ry, rx, ry, 270.f, 360.f, k);
    c.poly(p, n / 2, rgba);
}
// The same, from one colour at its top to another at its bottom.
inline void roundedBlend(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t top, uint32_t bottom) {
    if (!c.blend || !c.poly) return rounded(c, x, y, w, h, radius, shapecore::blend(top, bottom, 0.5f));
    const float ry = std::min(radius, h / 2), rx = std::min(ry * kAspect, w / 2);
    float p[64];
    int n = 0;
    n += arc(p + n, x + w - rx, y + h - ry, rx, ry, 0.f, 90.f, 8);
    n += arc(p + n, x + rx, y + h - ry, rx, ry, 90.f, 180.f, 8);
    n += arc(p + n, x + rx, y + ry, rx, ry, 180.f, 270.f, 8);
    n += arc(p + n, x + w - rx, y + ry, rx, ry, 270.f, 360.f, 8);
    c.blend(p, n / 2, top, bottom, x, y, x, y + h);
}
// A ring: a stroke of THICK along the inside of the round shape. Two halves, each one shape; nothing is painted in
// its middle, so it needs no colour "under" it and also stands on a picture or a blend.
inline void ring(const Canvas& c, float x, float y, float w, float h, float radius, float thick, uint32_t rgba) {
    if (w <= 0.f || h <= 0.f || thick <= 0.f) return;
    const float tx = thick * kAspect;
    if (!c.poly) {
        c.rect(x, y, w, thick, rgba), c.rect(x, y + h - thick, w, thick, rgba);
        c.rect(x, y + thick, tx, h - 2 * thick, rgba), c.rect(x + w - tx, y + thick, tx, h - 2 * thick, rgba);
        return;
    }
    const float ry = std::min(radius, h / 2), rx = std::min(ry * kAspect, w / 2);
    const float iry = std::max(0.f, ry - thick), irx = std::max(0.f, rx - tx);
    const float mid = y + h / 2, lap = 0.0004f;  // the halves overlap by less than half a pixel: no seam
    float p[64];
    int n = 0;
    p[n++] = x, p[n++] = mid + lap;
    n += arc(p + n, x + rx, y + ry, rx, ry, 180.f, 270.f, 7);
    n += arc(p + n, x + w - rx, y + ry, rx, ry, 270.f, 360.f, 7);
    p[n++] = x + w, p[n++] = mid + lap;
    p[n++] = x + w - tx, p[n++] = mid + lap;
    n += arc(p + n, x + w - tx - irx, y + thick + iry, irx, iry, 360.f, 270.f, 7);
    n += arc(p + n, x + tx + irx, y + thick + iry, irx, iry, 270.f, 180.f, 7);
    p[n++] = x + tx, p[n++] = mid + lap;
    c.poly(p, n / 2, rgba);
    for (int i = 1; i < n; i += 2) p[i] = 2 * mid - p[i];  // the lower half is the upper one, mirrored
    c.poly(p, n / 2, rgba);
}
// The shadow under a surface: a few larger shapes, each a little dark, a little further down. DEPTH is how far it reaches.
inline void shadow(const Canvas& c, float x, float y, float w, float h, float radius, float depth, uint32_t each = 0x0D) {
    if (!c.poly || depth <= 0.f) return;
    for (int i = 4; i >= 1; --i) {
        const float g = depth * static_cast<float>(i) / 4.f;
        rounded(c, x - g * kAspect, y - g + depth * 0.5f, w + 2 * g * kAspect, h + 2 * g, radius + g, each);
    }
}
// A matt surface without an outline: its shadow, a little light on its upper edge, its colour. LIFT 0: it lies flat.
inline void surface(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t fill, float lift = 0.012f) {
    shadow(c, x, y, w, h, radius, lift);
    if (!c.poly) return c.rect(x, y, w, h, fill);
    rounded(c, x, y, w, h, radius, shapecore::blend(fill, 0xFFFFFFFF, 0.085f));
    rounded(c, x, y + vhslate::kHair, w, h - vhslate::kHair, radius, fill);
}
// A hollow in a surface: for the track of a choice and for a tile an icon stands in.
inline void well(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t fill = kDeep) {
    if (!c.poly) return c.rect(x, y, w, h, fill);
    rounded(c, x, y, w, h, radius, shapecore::blend(fill, 0x000000FF, 0.22f));
    rounded(c, x, y + vhslate::kHair, w, h - vhslate::kHair, radius, fill);
}
// From one colour at the top to another at the bottom; in bands where the drawing layer cannot blend.
inline void vblend(const Canvas& c, float x, float y, float w, float h, uint32_t top, uint32_t bottom) {
    if (c.blend) {
        const float p[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
        return c.blend(p, 4, top, bottom, x, y, x, y + h);
    }
    constexpr int kBands = 16;
    for (int i = 0; i < kBands; ++i)
        c.rect(x, y + h * static_cast<float>(i) / kBands, w, h / kBands + 0.0005f, shapecore::blend(top, bottom, (static_cast<float>(i) + 0.5f) / kBands));
}
// A soft light: ellipses on top of each other, each hardly there. RX and RY in screen heights, AX: one height in widths.
inline void glow(const Canvas& c, float cx, float cy, float rx, float ry, uint32_t rgb, int layers, float ax = kAspect, uint32_t each = 2) {
    if (!c.poly) return;
    for (int l = 0; l < layers; ++l) {
        const float k = 1.f - static_cast<float>(l) / static_cast<float>(layers);
        float p[64];
        for (int i = 0; i < 32; ++i) {
            const float a = static_cast<float>(i) * 11.25f * kRad;
            p[2 * i] = cx + std::cos(a) * rx * k * ax, p[2 * i + 1] = cy + std::sin(a) * ry * k;
        }
        c.poly(p, 32, col(rgb, each));
    }
}

// ---- the ground ------------------------------------------------------------------------------------------------
// The coast at night, drawn: sky, a few stars, a glow over the town, a far row of houses in the haze, the near ones
// with their lights and the big wheel at the right, water with their reflections, the shore and its palms at the left.
// Nothing of it is a picture, and nothing moves. C is the real canvas: the sky spans the window, the town keeps to the
// right edge and the palms to the left one, whatever the window's proportions (WIDE).
inline void coast(const Canvas& c, float wide) {
    if (!(wide > 0.2f && wide < 12.f)) wide = look::kLayout;
    const float ax = 1.f / wide, sea = 0.735f;
    const uint32_t skyTop = 0x161B21FF, skyLow = 0x2A3D45FF, haze = 0x24343BFF, dark = 0x12171BFF, waterTop = 0x1F2C32FF;
    vblend(c, 0.f, 0.f, 1.f, sea, skyTop, skyLow);
    {  // stars: a fixed handful, more of them further up
        uint32_t seed = 0x2F6E2B1u;
        for (int i = 0; i < 26; ++i) {
            seed = seed * 1664525u + 1013904223u;
            const float u = static_cast<float>((seed >> 8) & 0xFFFF) / 65535.f;
            seed = seed * 1664525u + 1013904223u;
            const float v = static_cast<float>((seed >> 8) & 0xFFFF) / 65535.f;
            const float size = i % 5 == 0 ? 0.0024f : 0.0016f;
            c.rect(u, 0.090f + v * v * 0.40f, size * ax, size, col(0xDCE8EE, i % 3 == 0 ? 0x78 : 0x44));
        }
    }
    const float townX = 1.f - 0.16f * look::kLayout * ax;  // the middle of the near town
    glow(c, townX, sea + 0.010f, 0.66f, 0.28f, vhslate::kMint, 14, ax);
    glow(c, townX + 0.03f * ax, sea, 0.34f, 0.12f, vhslate::kAmber, 9, ax);
    {  // the far row: all along the water, low, in the colour of the haze
        uint32_t seed = 0x51D7A3u;
        for (float x = -0.02f; x < wide;) {
            seed = seed * 1664525u + 1013904223u;
            const float w = 0.034f + static_cast<float>((seed >> 9) & 0xFF) / 255.f * 0.050f;
            seed = seed * 1664525u + 1013904223u;
            const float h = 0.012f + static_cast<float>((seed >> 9) & 0xFF) / 255.f * 0.042f;
            seed = seed * 1664525u + 1013904223u;
            if ((seed >> 12) % 5 != 0) c.rect(x * ax, sea - h, w * ax + 0.0004f, h + 0.002f, haze);
            x += w + ((seed >> 20) % 4 == 0 ? 0.030f : 0.f);
        }
    }
    {  // the near town and the wheel: laid out at the right edge
        const Fitting right(c, fitFor(wide, 1));
        const Canvas& t = right.fitted;
        const uint32_t warm = 0xE8C27A5C, cool = 0xA9DCE448;
        static const float town[][3] = {{0.705f, 0.016f, 0.040f}, {0.722f, 0.020f, 0.074f}, {0.744f, 0.015f, 0.052f}, {0.760f, 0.024f, 0.128f},
                                        {0.786f, 0.018f, 0.092f}, {0.806f, 0.028f, 0.196f}, {0.836f, 0.017f, 0.110f}, {0.855f, 0.022f, 0.160f},
                                        {0.948f, 0.020f, 0.136f}, {0.969f, 0.035f, 0.214f}};
        int n = 0;
        for (const auto& b : town) {
            const float top = sea - b[2];
            if (t.poly && b[2] > 0.10f) {  // a round shoulder on the tall ones, and a mast on some
                rounded(t, b[0], top, b[1], 0.030f, 0.0045f, dark);
                t.rect(b[0], top + 0.010f, b[1], b[2] - 0.006f, dark);
                if (n % 2) t.rect(b[0] + b[1] * 0.5f - 0.0006f, top - 0.022f, 0.0012f, 0.024f, dark);
            } else {
                t.rect(b[0], top, b[1], b[2] + 0.004f, dark);
            }
            for (int r = 0; 0.016f + static_cast<float>(r) * 0.017f < b[2] - 0.012f; ++r)
                for (int k = 0; 0.004f + static_cast<float>(k) * 0.0048f < b[1] - 0.004f; ++k)
                    if ((n * 7 + r * 13 + k * 29) % 11 < 2)
                        t.rect(b[0] + 0.004f + static_cast<float>(k) * 0.0048f, top + 0.016f + static_cast<float>(r) * 0.017f, 0.0017f, 0.0048f,
                               (n + r + k) % 4 == 0 ? cool : warm);
            ++n;
        }
        if (t.poly) {
            const uint32_t steel = 0x34434BFF;
            const float wx = 0.912f, wy = sea - 0.068f, wr = 0.056f;
            ring(t, wx - wr * kAspect, wy - wr, 2 * wr * kAspect, 2 * wr, wr, 0.0020f, steel);
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 30.f * kRad;
                line(t, wx - std::cos(a) * wr * kAspect, wy - std::sin(a) * wr, wx + std::cos(a) * wr * kAspect, wy + std::sin(a) * wr, 0.0010f, steel);
            }
            for (int i = 0; i < 12; ++i) {  // its gondolas' lights
                const float a = (static_cast<float>(i) * 30.f + 15.f) * kRad;
                disc(t, wx + std::cos(a) * wr * kAspect, wy + std::sin(a) * wr, 0.0016f, i % 3 ? 0xE8C27A70 : 0x8BD3C590);
            }
            line(t, wx, wy, wx - 0.022f * kAspect, sea, 0.0026f, dark), line(t, wx, wy, wx + 0.022f * kAspect, sea, 0.0026f, dark);
            disc(t, wx, wy, 0.0040f, steel);
        }
    }
    // the water: from the haze at the horizon down into the footer's colour, the town's lights in it
    vblend(c, 0.f, sea, 1.f, kFoot + 0.012f - sea, waterTop, col(vhslate::kBar));
    c.rect(0.f, kFoot + 0.010f, 1.f, 1.f - kFoot - 0.010f, col(vhslate::kBar));
    c.rect(0.f, sea, 1.f, 0.0012f, 0x8BD3C51C);
    {
        const Fitting right(c, fitFor(wide, 1));
        const Canvas& t = right.fitted;
        static const float lights[][3] = {{0.724f, 0.016f, 0.050f}, {0.762f, 0.020f, 0.086f}, {0.788f, 0.014f, 0.060f}, {0.808f, 0.024f, 0.120f},
                                          {0.838f, 0.013f, 0.070f}, {0.857f, 0.018f, 0.100f}, {0.905f, 0.014f, 0.060f}, {0.950f, 0.016f, 0.086f},
                                          {0.972f, 0.026f, 0.124f}};
        int n = 0;
        for (const auto& l : lights) {
            const uint32_t light = n++ % 3 == 1 ? 0x8BD3C516 : 0xE8C27A18;
            vblend(t, l[0], sea + 0.002f, l[1], l[2], light, seen(light, 0x00));
        }
        static const float ripples[][3] = {{0.700f, 0.060f, 0.016f}, {0.790f, 0.085f, 0.030f}, {0.740f, 0.040f, 0.046f},
                                           {0.900f, 0.070f, 0.022f}, {0.840f, 0.050f, 0.060f}, {0.930f, 0.060f, 0.040f}};  // x, width, below the horizon
        n = 0;
        for (const auto& r : ripples) t.rect(r[0], sea + r[2], r[1], 0.0011f, n++ % 2 ? 0x8BD3C512 : 0xE8C27A12);
    }
    if (!c.poly) return;
    {  // the shore at the left and its palms
        const Fitting left(c, fitFor(wide, -1));
        const Canvas& t = left.fitted;
        const float shore[8] = {-0.01f, sea - 0.016f, 0.30f, sea + 0.002f, 0.37f, sea + 0.010f, -0.01f, sea + 0.034f};
        t.poly(shore, 4, dark);
        static const float palms[][4] = {{0.062f, 0.350f, 0.014f, 1.f}, {0.150f, 0.222f, -0.010f, 0.80f}, {0.226f, 0.136f, 0.007f, 0.62f}};  // x, height, lean, size
        static const float fronds[9] = {-176.f, -156.f, -134.f, -112.f, -90.f, -68.f, -46.f, -24.f, -4.f};
        for (const auto& p : palms) {
            const float tx = p[0] + p[2], ty = sea - p[1], reach = 0.130f * p[3];
            const float bend = 0.006f * p[3];
            line(t, p[0], sea + 0.006f, p[0] + p[2] * 0.30f + bend, sea - p[1] * 0.36f, 0.0076f * p[3], dark);
            line(t, p[0] + p[2] * 0.30f + bend, sea - p[1] * 0.36f, p[0] + p[2] * 0.70f + bend, sea - p[1] * 0.72f, 0.0064f * p[3], dark);
            line(t, p[0] + p[2] * 0.70f + bend, sea - p[1] * 0.72f, tx, ty, 0.0052f * p[3], dark);
            for (const float deg : fronds) {  // a leaf: wide near the crown, a point at the end, hanging more the further out
                const float ux = std::cos(deg * kRad), uy = std::sin(deg * kRad);
                float px = tx, py = ty, pw = 0.f;
                for (int k = 1; k <= 6; ++k) {
                    const float f = static_cast<float>(k) / 6.f;
                    const float x = tx + ux * reach * f * kAspect, y = ty + uy * reach * f * (1.f - 0.30f * f) + reach * 0.46f * f * f;
                    const float w = reach * 0.060f * std::pow(f, 0.6f) * (1.f - f) * 2.2f;
                    const float dx = (x - px) / kAspect, dy = y - py, len = std::max(1e-6f, std::hypot(dx, dy));
                    const float nx = -dy / len, ny = dx / len;
                    const float q[8] = {px + nx * pw * kAspect, py + ny * pw, px - nx * pw * kAspect, py - ny * pw,
                                        x - nx * w * kAspect,   y - ny * w,   x + nx * w * kAspect,   y + ny * w};
                    t.poly(q, 4, dark);
                    px = x, py = y, pw = w;
                }
            }
        }
    }
}
// The ground of the assistant's pages: the slate, a little lighter at the top than at the bottom, and a breath of
// mint behind the headline. C is the real canvas.
inline void slate(const Canvas& c, float wide) {
    if (!(wide > 0.2f && wide < 12.f)) wide = look::kLayout;
    vblend(c, 0.f, 0.f, 1.f, 1.f, 0x242B31FF, 0x1C2227FF);
    glow(c, 0.5f, kTop + 0.02f, 0.95f, 0.36f, vhslate::kMint, 7, 1.f / wide, 1);
}

// ---- small parts -----------------------------------------------------------------------------------------------
inline thread_local bool g_plainBars = false;  // the top bar (or the loading page) says it, the footer after it follows
// The ground of the top bar (UP) or of the footer. On the plain, calm screen a deeper band; else it melts into the
// ground, so no line cuts the picture.
inline void barGround(const Canvas& c, bool up, bool plain) {
    if (plain || !c.blend) {
        c.rect(0.f, up ? 0.f : kFoot, 1.f, up ? kTop : 1.f - kFoot, kBar);
        c.rect(0.f, up ? kTop : kFoot, 1.f, vhslate::kHair, seen(kLine, plain && c.blend ? 0x70 : 0xFF));
        return;
    }
    if (up) vblend(c, 0.f, 0.f, 1.f, kTop * 1.30f, seen(kBar, 0xE6), seen(kBar, 0x00));
    else vblend(c, 0.f, kFoot - 0.030f, 1.f, 1.f - kFoot + 0.030f, seen(kBar, 0x00), seen(kBar, 0xF0));
}
// A key in the footer: its name on a small raised cap. Returns the cap's width; X is its right edge.
inline float keyCapWidth(const char* key, float size) { return textWidth(key, size) + 0.0125f; }
inline float keyCap(const Canvas& c, const char* key, float right, float yMid) {
    const float size = 0.0155f, w = keyCapWidth(key, size), h = 0.0305f;
    surface(c, right - w, yMid - h / 2, w, h, 0.0075f, kRaised, 0.f);
    label(c, key, right - w / 2, yMid, size, kText, 1);
    return w;
}
// Three dots that breathe one after the other; with PHASE below 0 they stand.
inline void waitDots(const Canvas& c, float cx, float cy, float phase) {
    for (int i = 0; i < 3; ++i) {
        const float lit = phase < 0.f ? 0.f : 0.5f + 0.5f * std::cos((phase - static_cast<float>(i) * 0.22f) * 6.2831853f);
        const float k = lit * lit;
        disc(c, cx + static_cast<float>(i - 1) * 0.040f * kAspect, cy, 0.0056f + 0.0016f * k, shapecore::blend(kMintDim, kMint, k));
    }
}
}  // namespace vhlaunchui
