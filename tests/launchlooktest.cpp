// Tests the launch screen's look (menu/launch_look.h) without the game, on a canvas that keeps what is drawn:
//   - every text on every page stands at least 4.5 to 1 against what lies under it (the colour is worked out from the
//     shapes drawn before it, blends and see-through ones included)
//   - no shape has more corners than the drawing layer takes, and none lies outside its reach: it would be left out
//     without a word
//   - the fit: on 21:9, 32:9, 16:10 and 4:3 the layout keeps its proportions, nothing leaves the window, the bars span
//     it, and the pointer hits what it points at
//   - motion: off by itself, never with the calm start screen or on the loading page, over after a fifth of a
//     second, and a key counts while a page is still on its way
//   - the measures: outer radii larger than inner ones; held, hot and resting buttons differ
//   - without the blend and without shapes every page still draws the same texts
// It also prints what a frame costs here (time on this canvas, number of calls). What it cannot see: the real overlay.
#include "../menu/launch_ui.h"
#include "support/key_example.h"

#include <chrono>
#include <cstdio>

using namespace vhlaunchui;

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}

// ---- a canvas that keeps everything ------------------------------------------------------------------------------
struct Shape {
    std::vector<float> xy;  // corners; a rectangle has four
    uint32_t from = 0, to = 0;
    float line[4] = {};  // of a blend
    bool blend = false;
    float lo[2] = {9.f, 9.f}, hi[2] = {-9.f, -9.f};  // the box around it
};
struct Text {
    std::string text;
    float x, y, size;
    uint32_t rgba;
    int align;
    size_t under;  // how many shapes were drawn before it
};
static std::vector<Shape> g_shapes;
static std::vector<Text> g_texts;
static int g_most = 0, g_mostBlend = 0, g_far = 0, g_images = 0;
static void keep(const float* xy, int n, uint32_t from, uint32_t to, bool blend, const float* line) {
    Shape s;
    s.xy.assign(xy, xy + 2 * n), s.from = from, s.to = to, s.blend = blend;
    if (line) std::copy(line, line + 4, s.line);
    for (size_t i = 0; i < s.xy.size(); ++i) {
        const float v = s.xy[i];
        if (!std::isfinite(v) || v < -4.f || v > 5.f) ++g_far;
        s.lo[i % 2] = std::min(s.lo[i % 2], v), s.hi[i % 2] = std::max(s.hi[i % 2], v);
    }
    g_shapes.push_back(std::move(s));
}
static void cRect(float x, float y, float w, float h, uint32_t rgba) {
    const float p[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    keep(p, 4, rgba, rgba, false, nullptr);
}
static void cPoly(const float* xy, int n, uint32_t rgba) {
    g_most = std::max(g_most, n);
    if (n < 3) ++g_far;
    keep(xy, n, rgba, rgba, false, nullptr);
}
static void cBlend(const float* xy, int n, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    g_mostBlend = std::max(g_mostBlend, n);
    const float line[4] = {x0, y0, x1, y1};
    keep(xy, n, from, to, true, line);
}
static void cText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) { g_texts.push_back({utf8, x, y, size, rgba, align, g_shapes.size()}); }
static void cImage(int, float, float, float, float, float) { ++g_images; }
static int g_cuts = 0;
static const Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts, cBlend};

static Action run(State& s, const Input& in = Input{}, const Canvas& c = kCanvas) {
    g_shapes.clear(), g_texts.clear();
    return frame(c, s, in);
}

// ---- the colour under a point --------------------------------------------------------------------------------------
static bool holds(const Shape& s, float x, float y) {
    if (x < s.lo[0] || x > s.hi[0] || y < s.lo[1] || y > s.hi[1]) return false;
    bool in = false;
    const size_t n = s.xy.size() / 2;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const float xi = s.xy[2 * i], yi = s.xy[2 * i + 1], xj = s.xy[2 * j], yj = s.xy[2 * j + 1];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
    }
    return in;
}
struct Rgb {
    float r, g, b;
};
static Rgb under(float x, float y, size_t count) {
    Rgb at{0, 0, 0};
    for (size_t i = 0; i < count && i < g_shapes.size(); ++i) {
        const Shape& s = g_shapes[i];
        if (!holds(s, x, y)) continue;
        uint32_t c = s.from;
        if (s.blend) {
            const float dx = s.line[2] - s.line[0], dy = s.line[3] - s.line[1], len = dx * dx + dy * dy;
            c = shapecore::blend(s.from, s.to, len > 0 ? std::clamp(((x - s.line[0]) * dx + (y - s.line[1]) * dy) / len, 0.f, 1.f) : 0.f);
        }
        const float a = static_cast<float>(c & 0xFF) / 255.f;
        at.r += (static_cast<float>((c >> 24) & 0xFF) - at.r) * a, at.g += (static_cast<float>((c >> 16) & 0xFF) - at.g) * a,
            at.b += (static_cast<float>((c >> 8) & 0xFF) - at.b) * a;
    }
    return at;
}
static float light(Rgb c) {
    const auto part = [](float v) {
        v /= 255.f;
        return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * part(c.r) + 0.7152f * part(c.g) + 0.0722f * part(c.b);
}
static float contrast(Rgb a, Rgb b) {
    const float la = light(a), lb = light(b);
    return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}
// The lowest contrast of the texts just drawn, and which text it was. Arrows that cannot be used are left out.
static float g_worst = 99.f;
static std::string g_worstText;
static void measure(const char* where) {
    for (const Text& t : g_texts) {
        if (t.rgba == kText3) continue;  // only marks that are switched off are drawn in it
        if (t.rgba == 0x000000B0) continue;  // the dark edge round the words of a look, drawn before the words themselves
        const float w = textWidth(t.text.c_str(), t.size), left = t.align == 1 ? t.x - w / 2 : t.align == 2 ? t.x - w : t.x;
        const Rgb ink{static_cast<float>((t.rgba >> 24) & 0xFF), static_cast<float>((t.rgba >> 16) & 0xFF), static_cast<float>((t.rgba >> 8) & 0xFF)};
        for (const float part : {0.2f, 0.5f, 0.8f}) {
            const float c = contrast(ink, under(left + w * part, t.y + kCapMid * t.size, t.under));
            if (c < g_worst) g_worst = c, g_worstText = std::string(where) + ": \"" + t.text + "\"";
        }
    }
}

static State fresh(int own = 0) {
    State s;
    s.version = "1.0";
    for (const auto& m : kModTexts) s.mods.push_back({m.id, std::string("Mod ") + m.id, false, ""});
    for (int k = 1; k <= own; ++k) s.mods.push_back({"own-" + std::to_string(k), "Own mod " + std::to_string(k), k % 2 == 0, "A line from this mod's manifest."});
    s.profile = 2, applyProfile(s);
    s.tour = nextTour(s, 0, 1);
    return s;
}
static const char* const kPageNames[] = {"language", "home", "welcome", "how", "see", "place", "profile", "life", "mods", "tour", "keys: the question", "keys: the keyboard", "keys", "settings", "saves", "summary", "loading"};
// Every page in the states that change what lies under a text: focus, pointer, held, notes, the calm screen.
template <class Each>
static void everyState(const Canvas& c, float wide, Each each) {
    static const float points[][2] = {{-1.f, -1.f}, {0.5f, 0.5f}, {0.70f, 0.60f}, {0.30f, 0.33f}, {0.5f, 0.84f}, {0.80f, 0.84f}, {0.20f, 0.84f}, {0.83f, 0.04f}};
    static_assert(std::size(kPageNames) == COVER + 1, "a name for each page");
    for (int page = LANG; page <= COVER; ++page)
        for (int calm = 0; calm < 2; ++calm)
            for (int done = 0; done < (page == HOME ? 2 : 1); ++done)
                for (int sel = 0; sel < 5; ++sel)
                    for (const auto& pt : points)
                        for (int held = 0; held < (pt[0] < 0 ? 1 : 2); ++held) {
                            State s = fresh(page == MODS ? 24 : 0);
                            s.page = page, s.sel = sel, s.calm = calm != 0, s.wide = wide, s.setupDone = done != 0;
                            s.saved = sel == 1, s.newVersion = sel == 2, s.saveFailed = sel == 3, s.modsLate = sel == 4;
                            if (page == SEE) s.hud.choice = vhlayout::choiceOf(sel % 4), s.sel = sel < 3 ? sel : 100 * (sel - 2) + sel;  // a set, or a part
                            if (page == LIFE) s.profile = calm ? kRolePlay : kCreators, s.life.own = calm * 7, s.life.start = sel == 1;
                            if (page == PLACE) s.hud.choice = vhlayout::choiceOf(sel == 2 ? vhlayout::ALL : sel % 2), s.hudPick = sel * 4, s.hudNote = sel == 1;
                            if (page == KEYS_ASK || page == KEYS_BOARD || page == KEYS) {  // chosen, waiting, taken, sure, the pad's cursor
                                static const vhkeyset::Model model = vtest::exampleKeys({});
                                s.keys.model = model, s.keys.board = sel, s.keys.tab = sel ? KeyPage::OF_GAME : KeyPage::OF_MENU;
                                const int horn = vtest::keyFunc(model, vhkeyset::GAME, "Horn");
                                const auto caps = vhboard::capsOf(sel);
                                if (page == KEYS && (sel == 1 || sel == 2)) s.keys.top = 12, keyWait(s, horn, 0);
                                if (page == KEYS && sel == 2) keyTake(s, 'F', caps);
                                if (page == KEYS && sel == 3) s.keys.phase = KeyPage::SURE;
                                if (page == KEYS && !sel && calm) s.keys.open.insert("t:ME / Vitals"), s.keys.top = 14;  // rows: Lab, asks first, none
                                if (page == KEYS && !sel && !calm && held) s.keys.query = "re", s.keys.phase = KeyPage::TYPING;
                                if (page == KEYS && sel == 4) keyWait(s, horn, 0), s.keys.cap = 40;
                            }
                            s.coverWaits = sel % 2 == 1, s.coverLine = "Press any key to play", s.coverKey = "Backspace", s.t = 0.3f * static_cast<float>(sel);
                            Input in;
                            in.mouse = pt[0] >= 0, in.mx = pt[0], in.my = pt[1], in.held = held != 0;
                            run(s, in, c);
                            each(kPageNames[page]);
                        }
}

int main() {
    // ---- the measures
    check("measures: what lies inside is less round than what holds it",
          look::kRoundCard > look::kRoundTile && look::kRoundTile > look::kRoundRow && look::kRoundRow > look::kRoundTick && vhslate::kButton / 2 > look::kRoundCard);
    check("measures: the sizes of type rise in clear steps",
          look::kCaption >= 0.0160f && look::kSmall / look::kCaption > 1.08f && look::kBody / look::kSmall > 1.08f && look::kTitle / look::kBody > 1.2f &&
              look::kLead / look::kTitle > 1.1f && look::kH1 / look::kLead > 1.3f);
    // ---- contrast, corners and reach, with the blend and in bands
    for (int bands = 0; bands < 2; ++bands) {
        Canvas c = kCanvas;
        if (bands) c.blend = nullptr;
        g_worst = 99.f, g_worstText.clear(), g_most = g_mostBlend = g_far = 0, g_cuts = 0;
        int frames = 0;
        everyState(c, 16.f / 9.f, [&](const char* page) { measure(page), ++frames; });
        printf("%s: %d frames, lowest contrast %.2f to 1 at %s; most corners %d (blend %d)\n", bands ? "in bands" : "with the blend", frames, g_worst,
               g_worstText.c_str(), g_most, g_mostBlend);
        check(bands ? "contrast, in bands: every text has 4.5 to 1 or more against what lies under it" : "contrast: every text has 4.5 to 1 or more against what lies under it",
              g_worst >= 4.5f);
        check(bands ? "in bands: no shape has more than 32 corners, none lies out of reach" : "no shape has more than 32 corners, no blend more than 64, none lies out of reach",
              g_most <= 32 && g_mostBlend <= 64 && g_far == 0 && frames > 500);
        check(bands ? "in bands: no text has to be cut" : "no text has to be cut", g_cuts == 0);
    }
    {  // the same texts with the blend, in bands and without shapes
        const auto words = [](const Canvas& c, int page) {
            State s = fresh();
            s.page = page;
            run(s, Input{}, c);
            std::string all;
            for (const Text& t : g_texts) all += t.text + "|";
            return all;
        };
        Canvas bands = kCanvas, bare = kCanvas;
        bands.blend = nullptr, bare.blend = nullptr, bare.poly = nullptr;
        bool same = true;
        for (int page = LANG; page <= COVER; ++page) same = same && !words(kCanvas, page).empty() && words(kCanvas, page) == words(bands, page) && words(bands, page) == words(bare, page);
        check("a hook without the blend or without shapes: every page draws the same texts", same);
    }
    // ---- the fit
    {
        const Fit same = fitFor(16.f / 9.f);
        check("fit: a 16:9 window is drawn on as it is", fitsAsIs(16.f / 9.f) && fitsAsIs(1920.f / 1080.f) && fitsAsIs(3840.f / 2160.f) && same.kx == 1.f && same.ky == 1.f && same.ox == 0.f && same.oy == 0.f);
        check("fit: other windows are not", !fitsAsIs(21.f / 9.f) && !fitsAsIs(3440.f / 1440.f) && !fitsAsIs(16.f / 10.f));
        bool round = true, inside = true, middle = true;
        for (const float wide : {21.f / 9.f, 3440.f / 1440.f, 32.f / 9.f, 16.f / 10.f, 4.f / 3.f, 5.f / 4.f}) {
            const Fit f = fitFor(wide);
            // a square of the layout is a square of the window: kAspect of a width for each height
            round = round && std::fabs(kAspect * f.kx * wide - f.ky) < 1e-4f;
            inside = inside && f.ox >= -1e-5f && f.oy >= -1e-5f && f.kx + f.ox <= 1.f + 1e-5f && f.ky + f.oy <= 1.f + 1e-5f && (f.kx >= 1.f - 1e-4f || f.ky == 1.f);
            middle = middle && std::fabs(0.5f * f.kx + f.ox - 0.5f) < 1e-5f && std::fabs(0.5f * f.ky + f.oy - 0.5f) < 1e-5f;
        }
        check("fit: round stays round on every window", round);
        check("fit: the layout lies inside the window and fills its height or its width", inside);
        check("fit: its middle is the window's middle", middle);
        check("fit: nonsense for the window's proportions counts as 16:9", fitFor(0.f).kx == 1.f && fitFor(-3.f).kx == 1.f && fitFor(1e9f).kx == 1.f);
        const Fit left = fitFor(21.f / 9.f, -1), right = fitFor(21.f / 9.f, 1);
        check("fit: the coast's palms keep to the left edge, its town to the right one", left.ox == 0.f && std::fabs(right.ox + right.kx - 1.f) < 1e-6f);
    }
    for (const float wide : {21.f / 9.f, 32.f / 9.f, 16.f / 10.f, 4.f / 3.f}) {
        int outside = 0, frames = 0;
        bool spans = true;
        g_cuts = 0, g_far = 0, g_most = 0;
        everyState(kCanvas, wide, [&](const char* page) {
            ++frames;
            for (const Text& t : g_texts) {
                const float w = textWidth(t.text.c_str(), t.size) / kAspect / wide, left = t.align == 1 ? t.x - w / 2 : t.align == 2 ? t.x - w : t.x;
                if (left < 0.002f || left + w > 0.998f || t.y < 0.f || t.y + t.size * 1.33f > 1.f) ++outside;
            }
            if (std::string(page) != "loading") {  // the bar's ground reaches both edges of the window
                bool full = false;
                for (const Shape& s : g_shapes) {
                    full = full || (s.lo[0] <= 0.f && s.hi[0] >= 1.f && s.lo[1] > 0.75f && s.lo[1] < 0.97f && s.hi[1] >= 1.f);  // the footer's
                }
                spans = spans && full;
            }
        });
        char what[160];
        snprintf(what, sizeof what, "fit, window %.2f to 1: no text leaves the window, none is cut, the ground spans it, no shape is lost", wide);
        check(what, outside == 0 && g_cuts == 0 && spans && g_far == 0 && g_most <= 32 && frames > 500);
    }
    {  // the pointer on a wide window: it hits what it points at
        State s = fresh();
        s.page = PROFILE, s.sel = 0, s.wide = 21.f / 9.f;
        const Fit f = fitFor(s.wide);
        Input in;
        in.mouse = true, in.mx = 0.70f * f.kx + f.ox, in.my = 0.60f, in.click = true;
        run(s, in);
        check("fit: a click on a wide window chooses the card under the pointer", s.sel == 3);
        State t = fresh();
        t.page = PROFILE, t.sel = 0, t.wide = 21.f / 9.f;
        in.mx = 0.82f;  // inside that card on 16:9; on this window the layout has ended further left
        run(t, in);
        check("fit: and a place beside the layout chooses nothing, though a card lies there on 16:9", t.sel == 0);
    }
    // ---- motion
    {
        const auto places = [] {
            std::string all;
            for (const Text& t : g_texts) all += t.text + "@" + std::to_string(t.x) + "," + std::to_string(t.y) + "," + std::to_string(t.rgba & 0xFF) + "|";
            return all;
        };
        State still = fresh();
        still.page = WELCOME, still.t = 0.f;
        run(still);
        const std::string rest = places();
        still.t = 0.05f, still.page = WELCOME;
        run(still);
        check("motion: off unless the caller asks for it", places() == rest && !moving(still));
        State s = fresh();
        s.page = HOME, s.motion = true, s.setupDone = false;
        run(s);  // the first frame
        check("motion: the first page arrives from below", s.comes == 0 && moving(s));
        Input enter;
        enter.enter = true;
        s.t = 0.02f;
        run(s, enter);
        check("motion: a key counts while the page is still on its way", s.page == WELCOME);
        s.t = 0.04f;
        run(s);
        const std::string early = places();
        check("motion: a page that arrives is fainter and beside its place", early != rest && moving(s));
        bool faint = false, barStands = false;
        for (const Text& t : g_texts) {
            if (t.text == "Welcome to VINC\xC3\x98") faint = (t.rgba & 0xFF) < 0xFF && t.y > 0.f;
            if (t.text == "Continue" && t.align == 2) barStands = (t.rgba & 0xFF) == 0xFF;  // the footer's word
        }
        check("motion: the page fades in, the footer stands", faint && barStands);
        s.t = 0.04f + look::kTurn + 0.001f;
        run(s);
        check("motion: after a fifth of a second everything stands where it belongs", places() == rest && !moving(s) && look::kTurn <= 0.25f);
        s.t += 1.f;
        run(s, enter);  // on to the first question
        run(s);
        check("motion: forwards the next page comes from the right", s.page == HOW && s.comes == 1);
        Input esc;
        esc.esc = true;
        s.t += 1.f;
        run(s, esc);
        run(s);
        check("motion: backwards from the left", s.page == WELCOME && s.comes == -1);
        State calm = fresh();
        calm.page = WELCOME, calm.motion = true, calm.calm = true;
        run(calm);
        State calmStill = fresh();
        calmStill.page = WELCOME, calmStill.calm = true;
        const std::string moved = places();
        run(calmStill);
        check("motion: none with the calm start screen", moved == places() && !moving(calm));
        State cover = fresh();
        cover.page = COVER, cover.motion = true;
        run(cover);
        bool whole = !g_texts.empty();
        for (const Text& t : g_texts) whole = whole && (t.rgba & 0xFF) == 0xFF;
        check("motion: none on the loading page, whatever its clock does", whole && !moving(cover));
        State tour = fresh();
        tour.page = TOUR, tour.motion = true;
        run(tour);
        tour.t = 1.f;
        run(tour);
        Input right;
        right.right = true;
        run(tour, right);
        run(tour);
        check("motion: the tour's next mod comes in like a page", tour.page == TOUR && tour.comes == 1 && moving(tour));
    }
    // ---- states of a button: resting, under the pointer, held
    {
        const auto fills = [](float mx, float my, bool held, uint32_t rgba) {
            State s = fresh();
            s.page = HOME;
            Input in;
            in.mouse = mx >= 0, in.mx = mx, in.my = my, in.held = held;
            run(s, in);
            for (const Shape& sh : g_shapes)
                if (!sh.blend && sh.from == rgba && sh.xy.size() > 8) return true;
            return false;
        };
        check("button: resting mint, lighter under the pointer, darker when held",
              fills(-1, -1, false, kMint) && !fills(-1, -1, false, kMintHot) && fills(0.5f, 0.53f, false, kMintHot) && fills(0.5f, 0.53f, true, kMintDown) &&
                  !fills(0.5f, 0.53f, true, kMintHot));
    }
    {  // the ground: a picture only where it was before, and nothing of the coast on the calm screen
        Canvas pic = kCanvas;
        pic.hasBack = true;
        State s = fresh();
        s.page = HOME;
        g_images = 0;
        run(s, Input{}, pic);
        const int home = g_images;
        s.page = MODS;
        run(s, Input{}, pic);
        State calm = fresh();
        calm.page = HOME, calm.calm = true;
        run(calm);
        size_t blends = 0;
        for (const Shape& sh : g_shapes) blends += sh.blend;
        check("ground: the player's picture on the home page only; the calm screen has no blend and no coast", home == 1 && g_images == 1 && blends == 0 && g_shapes.size() < 60);
    }
    // ---- what a frame costs on this side
    {
        static long long rects, polys, corners, texts;
        const Canvas count{[](float, float, float, float, uint32_t) { ++rects; }, [](const float*, int n, uint32_t) { ++polys, corners += n; },
                           [](const char*, float, float, float, uint32_t, int) { ++texts; }, [](int, float, float, float, float, float) {}, false, nullptr,
                           [](const float*, int n, uint32_t, uint32_t, float, float, float, float) { ++polys, corners += n; }};
        double worst = 0;
        long long most = 0;
        for (int page = LANG; page <= COVER; ++page) {
            State s = fresh();
            s.page = page, s.sel = 1, s.t = 0.7f;
            rects = polys = corners = texts = 0;
            const int frames = 2000;
            const auto t0 = std::chrono::steady_clock::now();
            for (int f = 0; f < frames; ++f) s.page = page, frame(count, s, Input{});
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / frames;
            printf("cost: %-9s %6.1f us a frame, %4lld calls (%lld rectangles, %lld shapes with %lld corners, %lld texts)\n", kPageNames[page], us,
                   (rects + polys + texts) / frames, rects / frames, polys / frames, corners / frames, texts / frames);
            worst = std::max(worst, us), most = std::max(most, (rects + polys + texts) / frames);
        }
        check("cost: no page hands over more than 900 things a frame", most <= 900);
        check("cost: a frame takes less than a millisecond here", worst < 1000.0);
    }
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
