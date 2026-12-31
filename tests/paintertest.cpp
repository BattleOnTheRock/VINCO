// The hook's painter and its pictures, without a window and without the game.
//   paintertest                    the checks (CTest)
//   paintertest --times            only the times, and they have to stay under the budgets. By hand, on a machine that has nothing else to do
//   paintertest --lists <folder> [--home <folder>] [--old]
//                                  paints every written list (*.list, below the folder, too) again and compares it with the PNG of the same name
//                                  beside it. --home: where the files of its pictures lie. --old: with the two options of the renderer before 1.0
#include <dwrite.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <random>
#include <thread>

#include "paint_harness.h"
#include "support/check.h"
#include "support/temp_folder.h"

using namespace vinco;
using vtest::Image;
using vtest::Stage;

namespace {

double ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

std::vector<std::string> g_told;
void note(const char* line) { g_told.push_back(line); }
bool toldOnce(const char* part) { return std::count_if(g_told.begin(), g_told.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; }) == 1; }

uint32_t premultiplied(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return a << 24 | r * a / 255 << 16 | g * a / 255 << 8 | b * a / 255; }

Image chequer(int w, int h, int field, uint32_t one, uint32_t other) {
    Image p;
    p.size(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) p.at(x, y) = (x / field + y / field) & 1 ? one : other;
    return p;
}

// ---- the scene: everything a menu shows, and what moves on it -----------------------------------------------------------
struct Pics { int plain = -1, clear = -1, atlas = -1; };
Pics scenePictures(Stage& s) {
    Pics p;
    p.plain = s.memory(), p.clear = s.memory(), p.atlas = s.memory();
    s.fill(p.plain, chequer(320, 180, 9, 0xFF3060C0, 0xFF102040));
    s.fill(p.clear, chequer(97, 61, 5, premultiplied(255, 200, 40, 180), 0));
    s.fill(p.atlas, chequer(488, 278, 139, 0xFFC03030, 0xFF30C060));
    return p;
}

void scene(List& l, int step, const Pics& pics, int rows) {
    l.clear();
    l.rect(0, 0, 1, 1, 0x05070A06);  // hardly visible: keeps the mouse on the window
    l.rect(0.03f, 0.06f, 0.94f, 0.88f, 0x0B0E14E6);
    const int marked = step % rows;
    char text[80];
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < rows; ++r) {
            const float x = 0.05f + 0.31f * static_cast<float>(c), y = 0.09f + 0.8f * static_cast<float>(r) / static_cast<float>(rows), h = 0.72f / static_cast<float>(rows);
            const bool on = c == 1 && r == marked;
            l.rect(x, y, 0.29f, h, on ? 0x3A6EA5FFu : 0x1A2130C8u);
            for (int k = 0; k < 5; ++k) l.rect(x + 0.0006f * static_cast<float>(k), y + h - 0.001f * static_cast<float>(5 - k), 0.29f - 0.0012f * static_cast<float>(k), 0.001f, 0xFFFFFF10u);
            std::snprintf(text, sizeof text, "%s %d.%d \xC3\x84pfel & fjord", c == 2 ? "Glove" : "Row", c, r);
            l.text(text, x + 0.006f, y + h * 0.2f, h * 0.5f, on ? 0xFFFFFFFFu : 0xC8D0DCFFu, 0, r % 7 == 6 ? 1 : 0, r % 5 == 4 ? 400 : 0);
            std::snprintf(text, sizeof text, "%d", r * 37 + (on ? step : 0));
            l.text(text, x + 0.284f, y + h * 0.2f, h * 0.5f, 0x9FB0C4FFu, 2, r % 3, 0);
        }
    for (int k = 0; k < 8; ++k) {  // cards with soft corners and a blend
        float xy[64];
        const float cx = 0.1f + 0.11f * static_cast<float>(k), cy = 0.93f;
        for (int i = 0; i < 32; ++i) xy[i * 2] = cx + 0.045f * std::cos(static_cast<float>(i) * 0.19635f), xy[i * 2 + 1] = cy + 0.04f * std::sin(static_cast<float>(i) * 0.19635f);
        l.blend(xy, 32, 0x2B4C7EFFu, k & 1 ? 0x7E2B4C20u : 0x101820E0u, cx, cy - 0.04f, cx, cy + 0.04f);
    }
    std::snprintf(text, sizeof text, "%d km/h", 40 + step * 3);
    l.text(text, 0.86f, 0.84f, 0.05f, 0xFFFFFFFF, 1, 2, 700);
    const float a = 2.4f + 0.13f * static_cast<float>(step);
    const float needle[] = {0.86f + 0.05f * std::cos(a), 0.8f + 0.09f * std::sin(a), 0.858f, 0.8f, 0.862f, 0.803f};
    l.shape(needle, 3, 0xFF5030FF);
    l.picture(pics.plain, 0.07f + 0.002f * static_cast<float>(step % 3), 0.12f, 0.12f, 0, 1);
    l.picture(pics.clear, 0.4f, 0.3f, 0.2f, 0.2f, 0.4f + 0.05f * static_cast<float>(step % 5));
    for (int k = 0; k < 4; ++k) l.part(pics.atlas, 0.7f + 0.06f * static_cast<float>(k), 0.2f, 0.055f, 0, 244 * (k & 1), 139 * (k >> 1), 240, 135, 1);
    l.name("Vice Beach", 0.3f, 0.4f, 0.03f, 0xFFFFFFFF, 0x000000C0, 0, 0, 0);  // stands still
    l.name("Little Haiti", 0.5f + 0.004f * static_cast<float>(step), 0.55f, 0.024f, 0xFFE0A0FF, 0x000000FF, 31.f + static_cast<float>(step), 700, 1);
    l.name("Port Gellhorn", 0.45f, 0.7f, 0.022f, 0xFFFFFF00u | static_cast<uint32_t>(40 + step * 20 % 200), 0x00000080, 0, 0, 0);
    l.name("I-95", 0.62f, 0.42f, 0.02f, 0xFFFFFFFF, 0x1040A0FF, 312.f, 700, 2);
}

constexpr int kSizes[][2] = {{1707, 960}, {1920, 1080}, {3840, 2160}, {1366, 768}, {1283, 721}};

// Inside the areas as `now`, outside as `before`, not one level off.
size_t wrongPixels(const Image& seen, const Image& before, const Image& now, const std::vector<Area>& areas) {
    size_t wrong = 0;
    std::vector<std::pair<int, int>> spans;
    for (int y = 0; y < seen.h; ++y) {
        spans.clear();
        for (const Area& a : areas)
            if (y >= a.top && y < a.bottom) spans.push_back({a.left, a.right});
        std::sort(spans.begin(), spans.end());
        const auto piece = [&](const Image& want, int from, int to) {
            if (from < to && std::memcmp(&seen.at(0, y) + from, &want.at(0, y) + from, static_cast<size_t>(to - from) * 4))
                for (int x = from; x < to; ++x) wrong += seen.at(x, y) != want.at(x, y);
        };
        int x = 0;
        for (const auto& [from, to] : spans) piece(before, x, from), piece(now, std::max(x, from), to), x = std::max(x, to);
        piece(before, x, seen.w);
    }
    return wrong;
}

// Twelve steps of the scene: what the comparing part finds is painted on top of what is there, and a painter that knows nothing gives the
// measure. That measure only holds while Direct2D itself paints the same list the same way at any time. So at the first difference every list
// of the walk is given to new painters once more: does one of them come out otherwise than before, then Direct2D has `moved` meanwhile, what was
// painted earlier may stand there in its old way, and the walk says nothing about our painter. A place that the comparing part forgot is never
// taken for that: the old lists then come out as before. No difference is let pass here, whoever it belongs to.
struct Walk {
    size_t pixels = 0;
    int parts = 0, wholes = 0;
    bool moved = false;
    std::string where;
};
uint64_t sumOf(const Image& p) {
    uint64_t h = 14695981039346656037ull;
    for (const uint32_t v : p.px) h = (h ^ v) * 1099511628211ull;
    return h;
}
Walk walkAreas(Stage& s, const PainterOptions& o, const Pics& pics, int W, int H, bool forget) {
    Walk walk;
    Damage damage;
    const List none;
    Layer last{0, &none, {}};
    List lists[2];
    Image seen, now, first;
    std::vector<uint64_t> sums;  // of the pictures of the new painters, step by step
    const auto listOf = [&](List& l, int step) { scene(l, step < 9 ? step : step * 5, pics, step < 10 ? 14 : 15); };
    const auto byNew = [&](const List& l, Image& out) {
        Stage fresh;
        fresh.open(o), fresh.size(W, H);
        scenePictures(fresh);
        return fresh.paint(l, out);
    };
    s.painter.startAgain();
    for (int step = 0; step < 12; ++step) {
        List& l = lists[step & 1];
        listOf(l, step);
        s.plan(l);
        const Change what = damage.find(&last, 1, &s.layer, 1, W, H, s.painter);
        const bool part = what == Change::areas && step;
        ++(part ? walk.parts : walk.wholes);
        std::vector<Area> areas;
        if (part) areas = damage.areas();
        if (forget && areas.size() > 1) areas.pop_back();
        s.painter.paint(&s.layer, 1, areas.empty() ? nullptr : areas.data(), areas.size());
        s.read(seen);
        last = s.layer;
        byNew(l, now);
        sums.push_back(sumOf(now));
        if (!step) first = now;
        const vtest::Difference off = vtest::compare(seen, now);
        if (!off.pixels) continue;
        walk.pixels = off.pixels;
        // Who is the odd one out? Two more new painters, this one again with everything, and the lists of all steps so far
        Image other, another, again, then;
        byNew(l, other), byNew(l, another), s.paint(l, again);
        char text[400];
        std::snprintf(text, sizeof text, "\n      %d x %d, step %d, %s: %s; against the first new painter the second differs by %zu px, the third by %zu, this one as a whole by %zu; items:",
                      W, H, step, part ? "in parts" : "whole", off.text().c_str(), vtest::compare(now, other).pixels, vtest::compare(now, another).pixels, vtest::compare(now, again).pixels);
        walk.where = text;
        for (const auto& [kind, difference] : s.explain(seen, now)) walk.where += std::string(" ") + vtest::nameOf(kind) + " " + difference.text() + ";";
        for (const Area& box : areas) walk.where += " (" + std::to_string(box.left) + "," + std::to_string(box.top) + "," + std::to_string(box.right) + "," + std::to_string(box.bottom) + ")";
        // Painted as a whole, this painter gives the very same picture: then no area is at fault, Direct2D paints for an older painter otherwise
        // than for a new one. An area that was forgotten is never put down to that: painted as a whole, it would be there.
        if (!vtest::compare(seen, again).pixels) walk.moved = true, walk.where += " as a whole this painter gives the same, no area is at fault;";
        walk.where += "\n      the same lists by new painters now, against then:";
        List earlier;
        for (int k = 0; k <= step; ++k) {
            listOf(earlier, k);
            const bool same = byNew(earlier, then) && sumOf(then) == sums[static_cast<size_t>(k)];
            if (!same) walk.moved = true;
            walk.where += " " + std::to_string(k) + (same ? " as then" : " OTHERWISE");
            if (!same && !k) walk.where += " (" + vtest::compare(then, first).text() + ")";
        }
        break;  // what was painted since is no longer what the comparing part knows
    }
    return walk;
}
// A walk during which Direct2D moved is walked again with a new painter, five times at most. The log names each. If it never settles, that is a fault.
Walk settledWalk(Stage& s, const PainterOptions& o, const Pics& pics, int W, int H, bool forget) {
    Walk walk;
    for (int attempt = 1; attempt <= 5; ++attempt) {
        if (attempt == 1) walk = walkAreas(s, o, pics, W, H, forget);
        else {
            Stage fresh;
            if (!fresh.open(o) || !fresh.size(W, H)) break;
            walk = walkAreas(fresh, o, scenePictures(fresh), W, H, forget);
        }
        if (!walk.pixels || !walk.moved) break;
        std::printf("      note: Direct2D itself painted one list in two ways during walk %d, %zu px of ours differ:%s\n", attempt, walk.pixels, walk.where.c_str());
    }
    return walk;
}

bool exactAreas(int target, const char* name) {
    std::mt19937 random(11);
    size_t wrong = 0, wrongFound = 0;
    int parts = 0, wholes = 0;
    std::string where;
    for (const auto& size : kSizes) {
        const int W = size[0], H = size[1];
        Stage s;
        PainterOptions o;
        o.target = target;
        if (!s.open(o) || !s.size(W, H)) { ++wrong; continue; }
        const Pics pics = scenePictures(s);
        List a, b;
        Image before, now, seen;
        for (int step = 0; step < 4; ++step) {
            scene(a, step, pics, 14), scene(b, step + 1, pics, 14);
            s.paint(b, now), s.paint(a, before);
            for (int round = 0; round < 10; ++round) {  // 5 sizes x 4 steps x 10 rounds x 2 areas = 400
                std::vector<Area> areas;
                for (int k = 0; k < 2; ++k) {
                    const int w = 1 + static_cast<int>(random() % static_cast<unsigned>(round < 5 ? W / 8 : W)), h = 1 + static_cast<int>(random() % static_cast<unsigned>(round < 5 ? H / 8 : H));
                    const int x = static_cast<int>(random() % static_cast<unsigned>(W)), y = static_cast<int>(random() % static_cast<unsigned>(H));
                    areas.push_back({x, y, std::min(W, x + w), std::min(H, y + h)});
                }
                s.paint(b, seen, areas), wrong += wrongPixels(seen, before, now, areas);
                s.paint(a, seen, areas), wrong += vtest::compare(seen, before).pixels;  // and back again
            }
        }
        const Walk walk = settledWalk(s, o, pics, W, H, false);
        wrongFound += walk.pixels, parts += walk.parts, wholes += walk.wholes, where += walk.where;
        // and it would find a fault of ours: one of the areas is left out on purpose
        if (W == 1283) {
            const Walk forgot = settledWalk(s, o, pics, W, H, true);
            check(std::string(name) + ": an area that is left out is found, and not put down to Direct2D", forgot.pixels > 0 && !forgot.moved, std::to_string(forgot.pixels) + " px" + forgot.where);
        }
    }
    const std::string which = std::string(name) + ": ";
    check(which + "400 random areas at five sizes: every pixel as after painting everything, none changed outside", wrong == 0, std::to_string(wrong));
    check(which + "the areas of the comparing part give the picture a new painter gives", wrongFound == 0 && parts >= 40, std::to_string(wrongFound) + " px, " + std::to_string(parts) + " in parts, " + std::to_string(wholes) + " whole" + where);
    return wrong == 0 && wrongFound == 0;
}

// What Direct2D by itself paints a little differently in each area: blends in plain rectangles, the curves of letters it paints as outlines
// (from 100 pixels on), pictures it has to stretch. None of that may show.
void hardAreas(int target, const char* name) {
    constexpr int W = 1707, H = 960;
    const std::string which = std::string(name) + ": ";
    std::mt19937 random(31);
    const auto f = [&](float low, float high) { return low + (high - low) * static_cast<float>(random() % 100001) / 100000.f; };
    PainterOptions o;
    o.target = target;
    Stage s;
    s.open(o), s.size(W, H);
    Image whole, seen;
    int tried = 0, wrong = 0;
    size_t px = 0;
    int largest = 0;
    const auto start = [&] { tried = wrong = largest = 0, px = 0; };
    const auto look = [&](const List& l, const std::vector<Area>& areas) {
        s.paint(l, seen, areas);
        const vtest::Difference d = vtest::compare(seen, whole);
        ++tried;
        if (d.pixels) ++wrong, px += d.pixels, largest = std::max(largest, d.largest), s.paint(l, seen);
    };
    const auto within = [&](const Area& a, int w, int h) {
        const int x = a.left + static_cast<int>(random() % static_cast<unsigned>(a.right - a.left)), y = a.top + static_cast<int>(random() % static_cast<unsigned>(a.bottom - a.top));
        return Area{x, y, std::min(W, x + 1 + static_cast<int>(random() % static_cast<unsigned>(w))), std::min(H, y + 1 + static_cast<int>(random() % static_cast<unsigned>(h)))};
    };
    const auto result = [&] { return std::to_string(wrong) + " of " + std::to_string(tried) + ", " + std::to_string(px) + " px, largest " + std::to_string(largest); };

    for (int n = 0; n < 40; ++n) {
        const bool all = n % 4 == 0;
        const float w = all ? 1.f : f(0.05f, 0.6f), h = all ? 1.f : f(0.05f, 0.6f), x = all ? 0.f : f(-0.1f, 1.f - w), y = all ? 0.f : f(-0.1f, 1.f - h);
        const float xy[] = {x, y, x + w, y, x + w, y + h, x, y + h, x, y};  // some of them closed by hand
        List l;
        l.blend(xy, n % 3 ? 4 : 5, static_cast<uint32_t>(random()) | 0x80, static_cast<uint32_t>(random()) | 0x40, x, y, n % 5 == 1 ? x : x + w, n % 5 == 2 ? y : y + h);
        s.paint(l, whole);
        const Area at{std::max(0, edgeAt(x, W)), std::max(0, edgeAt(y, H)), edgeAt(x + w, W), edgeAt(y + h, H)};
        for (int k = 0; k < 3; ++k) look(l, {within(at, 400, 200), within(at, 400, 200)});
    }
    check(which + "a blend in a plain rectangle is the same in every area", wrong == 0 && tried == 120, result());

    // places and areas where it showed, by up to 65 levels
    static const struct { const char* text; int x, y, size, align, family, weight; Area area; } kFound[] = {
        {"128 km/h", 839, 305, 1691, 1, 1, 600, {1303, 461, 1494, 516}}, {"fjord", 85, 424, 1400, 0, 2, 200, {139, 546, 242, 619}},     {"fjord", 356, 349, 1876, 0, 0, 800, {726, 390, 774, 471}},
        {"128 km/h", 400, 297, 1267, 0, 2, 500, {893, 411, 1042, 489}},  {"128 km/h", 408, 679, 1566, 2, 1, 100, {296, 808, 495, 873}}, {"3689", 286, 337, 1374, 1, 1, 400, {431, 460, 610, 467}},
        {"fjord", 690, 148, 2533, 1, 0, 900, {992, 274, 1191, 295}},     {"fjord", 210, 468, 2468, 0, 0, 900, {320, 580, 439, 671}},     {"128 km/h", 404, 158, 2786, 1, 1, 400, {102, 429, 237, 488}},
        {"128 km/h", 643, 164, 1334, 2, 1, 300, {667, 290, 836, 374}}};
    start();
    for (const auto& c : kFound) {
        for (const uint32_t colour : {0xFFFFFFFFu, 0x60C0FF90u}) {
            List l;
            if (colour != 0xFFFFFFFF) l.rect(0, 0, 1, 1, 0x304050B0);
            l.text(c.text, static_cast<float>(c.x) / 1000.f, static_cast<float>(c.y) / 1000.f, static_cast<float>(c.size) / 10.f / H, colour, c.align, c.family, c.weight);
            s.paint(l, whole);
            look(l, {c.area});
            float box[4];
            Area at;
            s.painter.box(l, l.items().back(), nullptr, box), onWindow(box, W, H, at);
            for (int k = 0; k < 6; ++k) look(l, {within(at, 200, 100), within(at, 200, 100)});
        }
    }
    check(which + "a text of 100 pixels and more is the same in every area", wrong == 0 && tried == 140, result());

    start();
    for (int n = 0; n < 10; ++n) {
        List l;
        l.rect(0, 0, 1, 1, 0x304050B0);
        l.name(n % 3 ? "Leonida" : std::string(200, 'g').c_str(), f(0.3f, 0.7f), f(0.3f, 0.7f), f(0.1f, 0.22f), 0xFFE0A0FFu, n & 1 ? 0x000000FF : 0x2040A080, n % 5 ? f(-180, 180) : 0.f, 0, n % 4);
        s.paint(l, whole);
        for (int k = 0; k < 4; ++k) look(l, {within({0, 0, W, H}, 300, 300), within({0, 0, W, H}, 300, 300)});
    }
    check(which + "a large name, too", wrong == 0 && tried == 40, result());

    start();
    const int large = s.memory();
    Image noise;
    noise.size(1600, 880);
    for (uint32_t& v : noise.px) v = 0xFF000000u | static_cast<uint32_t>(random());
    s.fill(large, noise);
    for (const float zoom : {1.3f, 1.5f, 2.f, 3.7f, 40.f}) {
        List l;
        l.picture(large, -(zoom - 1.f) * 0.4f, -(zoom - 1.f) * 0.7f, zoom, zoom, zoom > 3.f ? 0.8f : 1.f);
        l.part(large, 0.6f, 0.1f, zoom, zoom, 100, 50, 300, 200, 0.7f);
        s.paint(l, whole);
        for (int k = 0; k < 8; ++k) look(l, {within({0, 0, W, H}, 400, 300), within({0, 0, W, H}, 400, 300)});
    }
    check(which + "a picture larger than the window, too", wrong == 0 && tried == 40, result());
}

// A list is changed at random places again and again, in one of two sources: what is remembered about its items may never show.
void editedLists() {
    constexpr int W = 1000, H = 600;
    std::mt19937 random(77);
    const auto below = [&](size_t n) { return static_cast<size_t>(random()) % n; };
    const auto one = [](List& l, unsigned seed) {
        const float x = 0.01f * static_cast<float>(seed % 89), y = 0.01f * static_cast<float>(seed / 89 % 97);
        const uint32_t colour = seed * 2654435761u | 0x60;
        char text[16];
        std::snprintf(text, sizeof text, "%u gj", seed % 1000);
        const float xy[] = {x, y, x + 0.09f, y + 0.02f, x + 0.03f, y + 0.12f};
        switch (seed % 5) {
            case 0: l.text(text, x, y, 0.02f + 0.0002f * static_cast<float>(seed % 1013), colour, static_cast<int>(seed % 3)); break;
            case 1: l.name(text, x, y, 0.04f, colour, 0xFF, static_cast<float>(seed % 360), 0, 0); break;
            case 2: l.blend(xy, 3, colour, ~colour | 0x40, x, y, x + 0.1f, y + 0.1f); break;
            default: l.rect(x, y, 0.08f, 0.05f, colour);
        }
    };
    Stage s, fresh;
    s.open(), fresh.open(), s.size(W, H);
    std::vector<unsigned> rows[2];
    for (int k = 0; k < 120; ++k) rows[k % 2].push_back(static_cast<unsigned>(random()));
    List lists[2][2];
    Image before, now, seen;
    size_t wrong = 0;
    for (int step = 0; step < 80; ++step) {
        std::vector<unsigned>& at = rows[below(2)];
        for (size_t n = 1 + below(3); n--;) {  // in the middle, at the front, at the end: a few come, go or change
            const size_t place = below(5) ? below(at.size()) : below(2) ? 0 : at.size() - 1;
            const auto where = at.begin() + static_cast<std::ptrdiff_t>(place);
            switch (below(4)) {
                case 0: at.insert(where, static_cast<unsigned>(random())); break;
                case 1: if (at.size() > 10) at.erase(where); break;
                case 2: at.insert(where, 1 + below(4), at[below(at.size())]); break;  // the same one several times
                default: at[place] = static_cast<unsigned>(random());
            }
        }
        std::vector<Layer> layers;
        for (int k = 0; k < 2; ++k) {
            List& l = lists[k][step & 1];
            l.clear();
            for (const unsigned seed : rows[k]) one(l, seed);
            if (k == 0 || step % 9) layers.push_back({k, &l, {}});  // one source is not there now and then
        }
        std::vector<Area> areas;
        for (int k = 0; k < 3 && step; ++k) {
            const int x = static_cast<int>(below(W)), y = static_cast<int>(below(H));
            areas.push_back({x, y, std::min(W, x + 1 + static_cast<int>(below(300))), std::min(H, y + 1 + static_cast<int>(below(300)))});
        }
        fresh.size(W, H + 16), fresh.size(W, H);  // forgets everything
        fresh.paint(layers.data(), layers.size(), now);
        s.plan(layers.data(), layers.size());
        s.painter.paint(layers.data(), layers.size(), areas.data(), areas.size()), s.read(seen);
        wrong += step ? wrongPixels(seen, before, now, areas) : vtest::compare(seen, now).pixels;
        before = seen;
    }
    check("lists changed at random places: areas are painted as a painter does that knows nothing", wrong == 0, std::to_string(wrong));
}

// An item outside of the areas costs one comparison of boxes: nobody asks for its box again, and what is kept of it stays.
void untouched() {
    struct Counting : Painter {
        int asked = 0;
        bool box(const List& list, const Item& item, const Use* use, float out[4]) override { return ++asked, Painter::box(list, item, use, out); }
    } painter;
    painter.open({}), painter.size(1707, 960);
    const auto fill = [](List& l, int changed) {
        l.clear();
        for (int i = 0; i < 1000; ++i) {
            const float x = 0.01f + 0.049f * static_cast<float>(i % 20), y = 0.01f + 0.019f * static_cast<float>(i / 20);
            l.rect(x, y, 0.04f, 0.015f, i == changed ? 0xFF0000FF : 0x304050FF);
            if (i % 4 == 0) l.text(std::to_string(i).c_str(), x, y, 0.012f, 0xFFFFFFFF, 0);
            if (i % 40 == 1) l.name(std::to_string(i).c_str(), x, y, 0.02f, 0xFFFFFFFF, 0xFF, 20, 0, 0);
        }
    };
    List a, b;
    fill(a, -1), fill(b, 500);
    Layer layer{0, &a, {}};
    painter.paint(&layer, 1);
    const size_t texts = painter.counts().layouts;
    const Area corner{0, 0, 16, 16};
    painter.paint(&layer, 1, &corner, 1);
    painter.asked = 0;
    for (int k = 0; k < 3; ++k) painter.paint(&layer, 1, &corner, 1);
    const int same = painter.asked;
    layer.list = &b;
    painter.asked = 0, painter.paint(&layer, 1, &corner, 1);
    check("the box of an item outside the areas is not asked for again, one changed item is asked for alone", same == 0 && painter.asked == 1, std::to_string(same) + ", " + std::to_string(painter.asked));
    for (int k = 0; k < 40; ++k) painter.paint(&layer, 1, &corner, 1);
    check("texts the list holds outside the areas stay kept", texts >= 250 && painter.counts().layouts == texts, std::to_string(texts) + ", " + std::to_string(painter.counts().layouts));
}

void edges(int target, const char* name) {
    Stage s;
    PainterOptions o;
    o.target = target;
    s.open(o), s.size(1283, 721);
    std::mt19937 random(5);
    const auto f = [&](float most) { return static_cast<float>(random() % 100000) / 100000.f * most; };
    size_t half = 0, seenAny = 0;
    Image p;
    for (int n = 0; n < 40; ++n) {
        s.list.clear();
        for (int k = 0; k < 250; ++k) s.list.rect(f(1.02f) - 0.01f, f(1.02f) - 0.01f, f(0.04f), f(0.04f), 0xFFFFFFFF);
        s.paint(p);
        for (const uint32_t v : p.px) half += v != 0 && v != 0xFFFFFFFF, seenAny += v != 0;
    }
    check(std::string(name) + ": 10,000 rectangles at random places have no half covered pixel", half == 0 && seenAny > 100000, std::to_string(half));
    s.list.clear();
    s.list.rect(100.5f / 1283.f, 10.5f / 721.f, 1.f / 1283.f, 1.f / 721.f, 0xFFFFFFFF), s.list.rect(200.2f / 1283.f, 10.f / 721.f, 0.2f / 1283.f, 1.f, 0xFFFFFFFF);
    s.paint(p);
    check(std::string(name) + ": halves are rounded away from zero, each edge on its own", p.at(101, 11) == 0xFFFFFFFF && !p.at(100, 11) && !p.at(102, 11) && !p.at(101, 10) && !p.at(200, 11));
}

void alphas(int target, const char* name) {
    Stage s;
    PainterOptions o;
    o.target = target;
    s.open(o), s.size(320, 200);
    s.list.rect(0, 0, 0.25f, 1, 0x00000001), s.list.rect(0.25f, 0, 0.25f, 1, 0x05070A06), s.list.rect(0.5f, 0, 0.25f, 1, 0x0000001C);
    Image p;
    s.paint(p);
    check(std::string(name) + ": alpha 1, 6 and 0x1C leave exactly that much", p.at(10, 10) >> 24 == 1 && p.at(100, 10) >> 24 == 6 && p.at(200, 10) >> 24 == 0x1C && p.at(300, 10) == 0);
}

// Direct2D alone, simply told to paint: what the painter's pictures are held against.
struct Direct {
    vtest::ComPtr<ID2D1Factory> d2d;
    vtest::ComPtr<IDWriteFactory> write;
    vtest::ComPtr<IWICBitmap> bitmap;
    vtest::ComPtr<ID2D1RenderTarget> target;
    vtest::ComPtr<ID2D1SolidColorBrush> brush;
    int w, h;
    Direct(int width, int height) : w(width), h(height) {
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf());
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write.GetAddressOf()));
        vtest::wicFactory()->CreateBitmap(static_cast<UINT>(w), static_cast<UINT>(h), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap);
        d2d->CreateWicBitmapRenderTarget(bitmap.Get(), D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f), &target);
        target->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0), &brush);
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    void begin() { target->BeginDraw(), target->Clear(D2D1::ColorF(0, 0, 0, 0)); }
    void end(Image& out) {
        target->EndDraw();
        out.size(w, h);
        bitmap->CopyPixels(nullptr, static_cast<UINT>(w) * 4, static_cast<UINT>(out.px.size() * 4), reinterpret_cast<BYTE*>(out.px.data()));
    }
    static D2D1_COLOR_F colour(uint32_t rgba) { return D2D1::ColorF(rgba >> 8, static_cast<float>(rgba & 0xFF) / 255.f); }
    void text(const std::wstring& what, float x, float y, float size, uint32_t rgba, int align, int family, int weight) {
        vtest::ComPtr<IDWriteTextFormat> f;
        write->CreateTextFormat(family ? L"Bahnschrift" : L"Segoe UI", nullptr, static_cast<DWRITE_FONT_WEIGHT>(weight ? weight : 600), DWRITE_FONT_STYLE_NORMAL,
                                family == 2 ? DWRITE_FONT_STRETCH_SEMI_CONDENSED : DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        f->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
        const float W = static_cast<float>(w);
        brush->SetColor(colour(rgba));
        target->DrawText(what.c_str(), static_cast<UINT32>(what.size()), f.Get(), D2D1::RectF(align ? x - W : x, y, align == 2 ? x : x + W, y + size * 2.f), brush.Get());
    }
    void blend(const D2D1_RECT_F& r, uint32_t from, uint32_t to, D2D1_POINT_2F a, D2D1_POINT_2F b) {
        const D2D1_GRADIENT_STOP stops[2] = {{0.f, colour(from)}, {1.f, colour(to)}};
        vtest::ComPtr<ID2D1GradientStopCollection> set;
        vtest::ComPtr<ID2D1LinearGradientBrush> with;
        target->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &set);
        target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), set.Get(), &with);
        target->FillRectangle(&r, with.Get());
    }
};

// Every text as Direct2D paints it when it is simply told to: the numbers of the specification once more, without anything that is kept.
void textsDirect(int target, const char* name) {
    constexpr int W = 1920, H = 1080;
    struct One { float x, y, size; int align, family, weight; };
    std::vector<One> all;
    for (int family = 0; family < 3; ++family)
        for (const int weight : {0, 100, 300, 400, 700, 900})
            for (int align = 0; align < 3; ++align) {
                const float n = static_cast<float>(all.size());
                all.push_back({0.02f + 0.31f * static_cast<float>(align) + 0.00037f * n + (align ? 0.12f * static_cast<float>(align) : 0.f), 0.003f + 0.01797f * n, 0.0131f + 0.000113f * n, align, family, weight});
            }
    Stage s;
    PainterOptions o;
    o.target = target;
    s.open(o), s.size(W, H);
    const char* const words = "Glove \xC3\x84j 0123 \xE2\x82\xAC";
    const std::wstring wide = L"Glove \u00C4j 0123 \u20AC";
    for (const One& t : all) s.list.text(words, t.x, t.y, t.size, 0xE0F0FFD0, t.align, t.family, t.weight);
    Image kept, again, direct;
    s.paint(kept), s.paint(again);

    Direct plain(W, H);
    plain.begin();
    for (const One& t : all) plain.text(wide, t.x * W, t.y * H, std::max(6.f, t.size * H), 0xE0F0FFD0, t.align, t.family, t.weight);
    plain.end(direct);
    size_t inked = 0;
    for (const uint32_t v : direct.px) inked += v != 0;
    const vtest::Difference d = vtest::compare(kept, direct);
    check(std::string(name) + ": kept texts are the ones Direct2D paints directly, in all alignments, families and weights", d.pixels == 0 && inked > 20000, d.text());
    check(std::string(name) + ": and the same a second time", vtest::compare(kept, again).pixels == 0);
}

// Large texts and blended rectangles are painted in a way that makes areas exact. They look as if Direct2D were simply told to.
void looks() {
    constexpr int W = 1920, H = 1080;
    Direct plain(W, H);
    Stage s;
    s.open(), s.size(W, H);
    Image seen, direct;
    size_t off = 0, inked = 0;
    int largest = 0;
    static const struct { const char* text; const wchar_t* wide; } kWords[] = {{"128 km/h", L"128 km/h"}, {"Vice \xC3\x84j", L"Vice \u00C4j"}, {"88", L"88"}};
    for (int n = 0; n < 18; ++n) {
        const auto& word = kWords[n % 3];
        const float x = 700.25f + 13.7f * static_cast<float>(n), y = 100.5f + 17.31f * static_cast<float>(n), size = 100.f + 9.7f * static_cast<float>(n);
        const uint32_t colour = n & 1 ? 0xFFFFFFFFu : 0x40C080A0u;
        s.list.clear(), s.list.text(word.text, x / W, y / H, size / H, colour, n / 3 % 3, n / 6, n % 4 * 200);
        s.paint(seen);
        const Item& item = s.list.items()[0];  // the very numbers the painter gets
        plain.begin(), plain.text(word.wide, item.n[0] * W, item.n[1] * H, item.n[2] * H, colour, n / 3 % 3, n / 6, n % 4 * 200), plain.end(direct);
        for (size_t i = 0; i < seen.px.size(); ++i)
            if (const int d = vtest::levels(seen.px[i], direct.px[i]); direct.px[i] || d) ++inked, off += d > 1, largest = std::max(largest, d);
    }
    check("large texts are the ones Direct2D paints directly, one pixel in a thousand apart by more than a level at most", inked > 200000 && off * 1000 < inked && largest < 64,
          std::to_string(off) + " of " + std::to_string(inked) + " px, largest " + std::to_string(largest));
    size_t inside = 0;
    int edge = 0;
    for (int n = 0; n < 12; ++n) {
        const float x = 100.3f + 31.17f * static_cast<float>(n), y = 80.6f + 23.41f * static_cast<float>(n), w = 90.f + 97.3f * static_cast<float>(n), h = 40.f + 41.9f * static_cast<float>(n);
        const float xy[] = {x / W, y / H, (x + w) / W, y / H, (x + w) / W, (y + h) / H, x / W, (y + h) / H};
        s.list.clear(), s.list.blend(xy, 4, 0x2B4C7EFFu, 0xFFB04040u, x / W, y / H, (x + w) / W, (y + h) / H);
        s.paint(seen);
        const D2D1_RECT_F r{xy[0] * W, xy[1] * H, xy[2] * W, xy[5] * H};
        plain.begin(), plain.blend(r, 0x2B4C7EFFu, 0xFFB04040u, {r.left, r.top}, {r.right, r.bottom}), plain.end(direct);
        for (int py = 0; py < H; ++py)
            for (int px = 0; px < W; ++px)
                if (const int d = vtest::levels(seen.at(px, py), direct.at(px, py))) {
                    const auto fx = static_cast<float>(px), fy = static_cast<float>(py);
                    if (fx >= r.left && fx + 1 <= r.right && fy >= r.top && fy + 1 <= r.bottom) inside += d > 2;
                    else edge = std::max(edge, d);
                }
    }
    check("so are blended rectangles: inside at most 2 levels apart, on an edge between two pixels at most an eighth", inside == 0 && edge <= 36, std::to_string(inside) + " px, edges " + std::to_string(edge));
}

// No item may leave a mark outside of the box the painter names: exact areas hang on it.
void boxes() {
    Stage s;
    s.open(), s.size(1366, 768);
    const Pics pics = scenePictures(s);
    std::mt19937 random(23);
    const auto f = [&](float most) { return static_cast<float>(random() % 100000) / 100000.f * most; };
    const char* const words[] = {"fjord", "\xC3\x84\xCC\x8A Wj", "  spaces  ", "jjjj", "\xE1\xBB\x9A\xE1\xBB\xB0", "WWWW f", "\xF0\x9F\x9A\x97 car"};
    int outside = 0;
    Image p;
    for (int n = 0; n < 500; ++n) {
        List l;
        const char* text = words[random() % std::size(words)];
        switch (n % 5) {
            case 0: case 1: l.text(text, f(1), f(1), f(0.15f), 0xFFFFFFFF, static_cast<int>(random() % 3), static_cast<int>(random() % 3), static_cast<int>(random() % 9) * 100); break;
            case 2: l.name(text, f(1), f(1), f(0.1f) + 0.001f, 0xFFFFFFFF, 0xFF0000FF, n % 3 ? f(720) - 360 : 0, 0, static_cast<int>(random() % 4)); break;
            case 3: {
                const float xy[] = {f(1.2f), f(1.2f), f(1), f(1), f(1), f(1), f(1), f(1)};
                l.blend(xy, 4, 0xFFFFFFFF, 0xFF0000FF, 0, 0, 1, 1);
                break;
            }
            default: l.part(pics.atlas, f(1), f(1), f(0.3f), n & 1 ? f(0.3f) : 0.f, 3, 5, 100, 90, 1); break;
        }
        s.paint(l, p);
        float box[4];
        Area a;
        if (l.empty() || !s.painter.box(l, l.items()[0], s.layer.uses.empty() ? nullptr : &s.layer.uses[0], box)) { outside += !l.empty(); continue; }
        if (!onWindow(box, 1366, 768, a)) a = {};
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w; ++x)
                if (p.at(x, y) && (x < a.left || x >= a.right || y < a.top || y >= a.bottom)) ++outside;
    }
    check("500 texts, names, shapes and pictures stay inside the box the painter names", outside == 0, std::to_string(outside));
}

// ---- failures -------------------------------------------------------------------------------------------------------------
// The plain painter against Direct2D: the same page has to stand there, letter by letter in the same place.
void plainLooks() {
    Stage a, b;
    PainterOptions o;
    a.open(o), o.target = 3, b.open(o);
    a.size(1920, 1080), b.size(1920, 1080);
    const Pics pa = scenePictures(a), pb = scenePictures(b);
    Image x, y;
    for (int step = 0; step < 3; ++step) {
        scene(a.list, step, pa, 20), scene(b.list, step, pb, 20);
        const bool both = a.paint(x) && b.paint(y);
        // averaged over fields of 8 x 8 pixels: letters may be a little softer or sharper, not elsewhere
        size_t fields = 0, off = 0;
        int largest = 0;
        for (int fy = 0; fy + 8 <= 1080; fy += 8)
            for (int fx = 0; fx + 8 <= 1920; fx += 8) {
                int sum[4] = {};
                bool any = false;
                for (int py = 0; py < 8; ++py)
                    for (int px = 0; px < 8; ++px) {
                        const uint32_t v = x.at(fx + px, fy + py), w = y.at(fx + px, fy + py);
                        any |= v || w;
                        for (int c = 0; c < 4; ++c) sum[c] += static_cast<int>(v >> c * 8 & 0xFF) - static_cast<int>(w >> c * 8 & 0xFF);
                    }
                int most = 0;
                for (const int s : sum) most = std::max(most, std::abs(s) / 64);
                fields += any, off += most > 40, largest = std::max(largest, most);
            }
        if (const char* folder = std::getenv("VINCO_PLAIN_PICTURES")) {
            vtest::savePng(std::filesystem::path(folder) / ("d2d-" + std::to_string(step) + ".png"), x);
            vtest::savePng(std::filesystem::path(folder) / ("plain-" + std::to_string(step) + ".png"), y);
        }
        check("plain painter: page " + std::to_string(step) + " looks like Direct2D's", both && b.painter.target() == 3 && fields > 1000 && off * 50 < fields,
              std::to_string(off) + " of " + std::to_string(fields) + " fields apart, largest " + std::to_string(largest));
    }
    double t = ms();
    for (int k = 0; k < 10; ++k) a.paint(x);
    const double d2d = ms() - t;
    t = ms();
    for (int k = 0; k < 10; ++k) b.paint(y);
    std::printf("      a whole page: Direct2D %.1f ms, plain painter %.1f ms\n", d2d / 10, (ms() - t) / 10);
}

int g_fail = 0;
uint64_t g_now = 1000;
void failures() {
    g_told.clear();
    PainterOptions o;
    o.say = note, o.clock = [] { return g_now; };
    o.endOfPass = [](void*, long hr) { return g_fail > 0 ? --g_fail, static_cast<long>(0x8899000C) : hr; };  // D2DERR_RECREATE_TARGET
    Stage s;
    s.open(o), s.size(1283, 721);
    const Pics pics = scenePictures(s);
    List a, b;
    scene(a, 1, pics, 14), scene(b, 2, pics, 14);
    Image wanted, seen;
    s.paint(b, wanted), s.paint(a, seen);
    g_fail = 1;
    const bool first = s.paint(b, seen, {{10, 10, 50, 50}});
    check("a failure at the end of a pass: no picture", !first && !s.painter.view().pixels() && s.painter.counts().pictures == 0);
    check("the next one is complete, although only a part was asked for", s.paint(b, seen, {{10, 10, 50, 50}}) && vtest::compare(seen, wanted).pixels == 0 && s.painter.painted().size() == 1 && s.painter.painted()[0].right == 1283);
    check("the same target goes on, and the failure was told once", s.painter.target() == 1 && g_told.size() == 1);
    g_fail = 3;
    for (int k = 0; k < 3; ++k) s.paint(b, seen);
    const uint64_t wait = s.painter.pause();
    const bool early = s.paint(b, seen);
    g_now += 1000;
    check("three in a row: a second of rest, then it goes on", wait == 1000 && !early && s.painter.pause() == 0 && s.paint(b, seen) && vtest::compare(seen, wanted).pixels == 0);
    check("still told once", g_told.size() == 1 && !s.painter.dead());

    g_told.clear();
    Stage t;  // the first kind never finishes a pass
    t.open(o), t.size(1283, 721);
    const Pics same = scenePictures(t);
    scene(b, 2, same, 14);
    g_fail = 1;
    const bool none = t.paint(b, seen);
    check("the first kind of target fails in its first pass: the second one takes over, one line says so",
          !none && t.paint(b, seen) && t.painter.target() == 2 && toldOnce("a device context is used"));
    const vtest::Difference d = vtest::compare(seen, wanted);
    std::printf("      both kinds of target against each other: %s\n", d.text().c_str());
    g_told.clear();
    Stage u;
    o.target = 2;
    u.open(o), u.size(300, 200);
    g_fail = 100;
    for (int k = 0; k < 8; ++k) u.paint(b, seen), g_now += 1000;
    g_fail = 0;
    check("neither works: drawing is off, told once", u.painter.dead() && !u.paint(b, seen) && toldOnce("nothing will be drawn"));
    g_told.clear();
    Stage v;  // Direct2D never finishes a pass: the plain painter is the last way
    o.target = 0;
    v.open(o), v.size(300, 200);
    g_fail = 4;
    for (int k = 0; k < 5 && !v.paint(b, seen); ++k) g_now += 1000;
    check("Direct2D fails in both ways: the plain painter takes over, one line says so", v.painter.target() == 3 && !v.painter.dead() && toldOnce("the plain painter takes over"));
    check("sizes that are none are refused", !s.painter.size(0, 100) && !s.painter.size(100, 16385) && s.painter.size(1283, 721));
}

void largeNames() {
    Stage s;
    s.open(), s.size(1920, 1080);
    const std::string longest(400, 'H');
    float box[4];
    Image p;
    s.list.name(longest.c_str(), 0.5f, 0.5f, 0.15f, 0xFFFFFFFF, 0xFF, 0, 0, 0);
    s.painter.box(s.list, s.list.items()[0], nullptr, box);
    check("the picture of a name is no longer than two diagonals of the window", box[2] - box[0] > 4000 && box[2] - box[0] < 4500, std::to_string(box[2] - box[0]));
    for (const float turn : {0.f, 29.3f, 90.f, -150.f}) {
        s.list.clear(), s.list.name(longest.c_str(), 0.5f, 0.5f, 0.15f, 0xFFFFFFFF, 0xFF, turn, 0, 0), s.paint(p);
        const float a = turn * 0.0174532925f, reach = std::min(960.f / std::max(1e-4f, std::fabs(std::cos(a))), 540.f / std::max(1e-4f, std::fabs(std::sin(a)))) - 80.f;
        size_t ink[2] = {};
        for (int side = 0; side < 2; ++side)
            for (int y = -30; y < 30; ++y)
                for (int x = -30; x < 30; ++x) ink[side] += p.at(960 + x + static_cast<int>((side ? reach : -reach) * std::cos(a)), 540 + y + static_cast<int>((side ? reach : -reach) * std::sin(a))) != 0;
        check("a longer one still goes from edge to edge, turned by " + std::to_string(static_cast<int>(turn)), ink[0] > 1000 && ink[1] > 1000, std::to_string(ink[0]) + ", " + std::to_string(ink[1]));
    }
    s.list.clear(), s.list.rect(0, 0, 1, 1, 0xFF), s.paint(p);  // forgets the names
    s.list.clear();
    for (int k = 0; k < 50; ++k) s.list.name(std::to_string(k).c_str(), k % 2 ? 2.f : 0.5f, 0.5f, 0.02f, 0xFFFFFFFF, 0xFF, 0, 0, 0);
    s.paint(p);
    check("names beside the window are not made", s.painter.counts().names == 25, std::to_string(s.painter.counts().names));
}

void kept() {
    Stage s;
    PainterOptions o;
    s.open(o), s.size(1920, 1080);
    Image p;
    int next = 0;
    size_t most = 0, mostBlends = 0;
    for (int state = 0; state < 30; ++state) {
        s.list.clear();
        for (int k = 0; k < 600; ++k) s.list.text(std::to_string(next++).c_str(), 0.1f, 0.1f, 0.01f, 0xFFFFFFFF, 0);
        const float xy[] = {0, 0, 0.1f, 0, 0.1f, 0.1f};
        for (int k = 0; k < 100; ++k) s.list.blend(xy, 3, 0xFFFFFFFF, static_cast<uint32_t>(next++) << 8 | 0xFF, 0, 0, 1, 1);
        s.plan(s.list), s.painter.paint(&s.layer, 1);
        most = std::max(most, s.painter.counts().layouts), mostBlends = std::max(mostBlends, s.painter.counts().blends);
    }
    check("at most 3,000 kept texts and 256 blends", most <= 3000 && mostBlends <= 256, std::to_string(most) + ", " + std::to_string(mostBlends));
    s.list.clear();
    for (int k = 0; k < 700; ++k) s.list.name(std::to_string(k).c_str(), 0.5f, 0.5f, 0.02f, 0xFFFFFFFF, 0xFF, 0, 0, 0);
    s.paint(p);
    const size_t names = s.painter.counts().names;
    s.list.clear();
    s.list.rect(0, 0, 1, 1, 0xFF);
    s.paint(p);
    check("at most 600 names, none when no list holds one", names <= 600 && names > 500 && s.painter.counts().names == 0, std::to_string(names));

    s.list.clear();
    s.list.text("Sharp", 0.1f, 0.1f, 0.02f, 0xFFFFFFFF, 0);
    Image alone, after;
    s.paint(alone);
    List near1;
    near1.text("Sharp", 0.1f, 0.1f, 0.01982f, 0xFFFFFFFF, 0);  // 21.4 pixels in place of 21.6: smaller, on the same quarter pixel
    s.paint(near1, p), s.paint(after);
    check("a text looks the same whatever was painted before", vtest::compare(alone, after).pixels == 0 && vtest::compare(p, alone).pixels > 0);
    Stage old;
    o.sharedTextSizes = true;
    old.open(o), old.size(1920, 1080);
    old.paint(near1, p), old.paint(s.list, after);
    check("but for the option of the renderer before 1.0: the size asked for first", vtest::compare(p, after).pixels == 0);
}

// ---- pictures ---------------------------------------------------------------------------------------------------------------
void files() {
    vtest::TempFolder folder("paintertest");
    g_told.clear();
    PictureOptions o;
    o.say = note;
    static std::atomic<int> wakes;
    wakes = 0;
    o.wake = [](void*) { ++wakes; };
    Stage s;
    s.open({}, o), s.size(640, 360);
    Pictures& p = *s.pictures;
    const Image red = chequer(64, 32, 64, 0xFFFF0000, 0xFFFF0000);
    vtest::savePng(folder.path() / "red.png", red);
    folder.put("broken.png", "this is no picture");
    check("a missing file gives -1 and a line with its name, the first number is 0",
          p.fromFile("nowhere.png", folder.path().wstring()) == -1 && toldOnce("nowhere.png") && p.fromFile(nullptr, L"C:\\") == -1 && p.fromFile("red.png", folder.path().wstring()) == 0);
    const int broken = p.fromFile((folder.path() / "broken.png").wstring()), empty = p.fromMemory();
    check("numbers go up", broken == 1 && empty == 2 && p.drawn(0) && p.drawn(2) && !p.drawn(3) && !p.drawn(-1));

    List l;
    l.picture(0, 0.1f, 0.1f, 0.2f, 0, 1);
    Layer layer{0, &l, {}};
    p.plan(&layer, 1, 640, 360);
    check("a file is not read by who asks: nothing yet, its height not known", !layer.uses[0].copy && !layer.uses[0].known);
    Damage damage;
    const Layer before{0, nullptr, {}};
    s.painter.size(640, 360);
    check("a height nobody knows yet: everything is painted", damage.find(&before, 1, &layer, 1, 640, 360, s.painter) == Change::everything);
    p.settle();
    check("when it was read somebody is woken", wakes >= 1);
    p.plan(&layer, 1, 640, 360);
    check("then it is there, in its very size, with the proportions of the file", layer.uses[0].copy && layer.uses[0].exact && layer.uses[0].known && layer.uses[0].right - layer.uses[0].left == 128 && layer.uses[0].bottom - layer.uses[0].top == 64);
    Image seen;
    s.paint(l, seen);
    check("and painted flush with its box", seen.at(64, 36) == 0xFFFF0000 && seen.at(191, 99) == 0xFFFF0000 && !seen.at(63, 36) && !seen.at(192, 99) && !seen.at(191, 100));

    l.clear(), l.picture(broken, 0, 0, 0.1f, 0.1f, 1), l.picture(broken, 0, 0, 0.1f, 0, 1), l.picture(empty, 0, 0, 0.1f, 0.1f, 1), l.picture(77, 0, 0, 0.1f, 0.1f, 1);
    s.paint(l, seen), s.paint(l, seen);
    check("a broken file is told once with its name, and it and an empty picture draw nothing", toldOnce("broken.png") && std::count(seen.px.begin(), seen.px.end(), 0u) == 640 * 360 && p.counts().failed == 1);
    check("their boxes are known to be empty", damage.find(&before, 1, &s.layer, 1, 640, 360, s.painter) != Change::everything);

    const unsigned reads = p.counts().reads;
    l.clear(), l.picture(0, 0.1f, 0.1f, 0.2f, 0, 1);
    s.paint(l, seen), p.giveBack(0);
    s.paint(l, seen);
    check("given back while it is shown: it stays", seen.at(100, 60) == 0xFFFF0000 && p.counts().reads == reads);
    List none;
    s.paint(none, seen), s.paint(none, seen);
    check("not shown any more: its memory goes", p.counts().sourceBytes == 0 && p.counts().copyBytes == 0);
    p.drawn(0);
    s.paint(l, seen);
    check("drawn again: read again, same number", seen.at(100, 60) == 0xFFFF0000 && p.counts().reads == reads + 1);
    p.giveBack(0), p.drawn(0), s.paint(none, seen), s.paint(none, seen);
    check("drawing takes the mark away", p.counts().sourceBytes == 64 * 32 * 4);
    p.forgetAll();
    s.paint(l, seen);
    check("after all plugins have ended old numbers draw nothing, new ones go on", seen.at(100, 60) == 0 && !p.drawn(0) && p.fromMemory() == 3);
}

void memoryPictures() {
    Stage s;
    static std::atomic<int> wakes;
    wakes = 0;
    PictureOptions o;
    o.wake = [](void*) { ++wakes; };
    s.open({}, o), s.size(800, 450);
    Pictures& p = *s.pictures;
    const int id = p.fromMemory();
    Image seen;
    const auto one = [](int w, int h, uint32_t c) { return chequer(w, h, 4096, c, c); };
    const Image red = one(40, 20, 0xFFFF0000), blue = one(20, 20, 0xFF0000FF), green = one(80, 40, 0xFF00FF00);
    s.list.picture(id, 0, 0, 0.5f, 0, 1);
    s.paint(seen);
    check("an empty picture draws nothing", seen.at(5, 5) == 0);
    check("refused: no pixels, no size, too large, a wrong number, a picture from a file",
          !p.fill(id, nullptr, 4, 4) && !p.fill(id, red.px.data(), 0, 4) && !p.fill(id, red.px.data(), 4, -1) && !p.fill(id, red.px.data(), 2049, 1) && !p.fill(9, red.px.data(), 4, 4) && !p.fill(-1, red.px.data(), 4, 4));
    wakes = 0;
    s.fill(id, red);
    check("filled while it is shown: somebody is woken", (p.settle(), wakes) >= 1);
    s.paint(seen);
    check("filled: the proportions of the pixels", seen.at(399, 199) == 0xFFFF0000 && !seen.at(399, 200) && !seen.at(400, 199));
    s.fill(id, blue), s.paint(seen);
    check("filled again, smaller", seen.at(399, 399) == 0xFF0000FF);
    s.fill(id, green), s.paint(seen);
    check("filled again, larger", seen.at(399, 199) == 0xFF00FF00 && !seen.at(399, 201));
    List none;
    s.paint(none, seen);
    wakes = 0;
    s.fill(id, red);
    check("filled while nobody shows it: nobody is woken", (p.settle(), wakes) == 0);
    p.giveBack(id), s.paint(none, seen), s.paint(seen);
    check("given back: empty again", seen.at(5, 5) == 0 && p.drawn(id));
    s.fill(id, blue), s.paint(seen);
    check("filled once more: there again", seen.at(5, 5) == 0xFF0000FF);

    // the old size stays until the new pixels have theirs; the painter never waits
    s.list.clear(), s.list.picture(id, 0, 0, 0.5f, 0.5f, 1);
    s.paint(seen);
    s.fill(id, red);
    Layer layer{0, &s.list, {}};
    p.plan(&layer, 1, 800, 450);
    check("until the new copy is ready there is an older one", layer.uses[0].copy != nullptr);
    s.list.clear(), s.list.picture(id, 0, 0, 0.3f, 0.3f, 1);
    p.settle(), p.plan(&layer, 1, 800, 450);
    check("another size: a finished one is stretched until its own is ready", layer.uses[0].copy && (!layer.uses[0].exact || layer.uses[0].w == 240));
    p.settle(), p.plan(&layer, 1, 800, 450);
    check("then its own", layer.uses[0].exact && layer.uses[0].w == 240 && layer.uses[0].h == 135);
}

// A picture on the screen never goes away because another size is asked for: painted one to one from its own pixels it is a finished copy, too.
void standIns() {
    vtest::TempFolder folder("paintertest-standins");
    const Image red = chequer(800, 440, 4096, 0xFFFF0000, 0xFFFF0000), blue = chequer(1600, 880, 4096, 0xFF0000FF, 0xFF0000FF);
    vtest::savePng(folder.path() / "red.png", red);
    Image seen;
    for (const bool memory : {false, true}) {
        Stage s;
        s.open(), s.size(1600, 900);
        const int id = memory ? s.memory() : s.file(folder.path() / "red.png");
        if (memory) s.fill(id, red);
        s.list.picture(id, 0, 0, 0.5f, 440.f / 900.f, 1);
        s.paint(seen);
        const bool own = s.layer.uses[0].exact && s.pictures->counts().scales == 0;
        int gone = 0, right = 0;
        for (int step = 1; step <= 12; ++step) {  // the box grows, nobody waits
            s.list.clear(), s.list.picture(id, 0, 0, 0.5f + 0.01f * static_cast<float>(step), (440.f + 8.f * static_cast<float>(step)) / 900.f, 1);
            s.pictures->plan(&s.layer, 1, 1600, 900);
            s.painter.paint(&s.layer, 1), s.read(seen);
            const int w = 800 + 16 * step, h = 440 + 8 * step;
            gone += seen.at(400, 200) != 0xFFFF0000;
            right += seen.at(w - 2, h - 2) == 0xFFFF0000 && !seen.at(w, h);
        }
        check(std::string(memory ? "memory" : "file") + " picture shown in its own size: it is there in every repaint while its box grows", own && gone == 0 && right == 12, std::to_string(gone) + " without it");
    }
    for (const bool grows : {false, true}) {
        Stage s;
        s.open(), s.size(1600, 900);
        const int id = s.memory();
        const Image &first = grows ? red : blue, &then = grows ? blue : red;
        s.fill(id, first);
        s.list.picture(id, 0, 0, static_cast<float>(first.w) / 1600.f, static_cast<float>(first.h) / 900.f, 1);
        s.layer.list = &s.list;
        s.pictures->plan(&s.layer, 1, 1600, 900);
        const bool own = s.layer.uses[0].exact;
        int gone = 0;
        for (int k = 0; k < 6; ++k) {  // other pixels in another size, over and over: what is shown meanwhile may not be written over
            s.fill(id, then);
            s.pictures->plan(&s.layer, 1, 1600, 900);
            s.painter.paint(&s.layer, 1), s.read(seen);
            const uint32_t c = seen.at(5, 5);
            gone += !c || c != seen.at(first.w - 5, first.h - 5);
        }
        s.paint(seen);
        check(std::string("filled again ") + (grows ? "twice as large" : "half as large") + ": the old pixels stay until the new ones have their size", own && gone == 0 && seen.at(5, 5) == then.at(0, 0) && s.layer.uses[0].exact, std::to_string(gone) + " without it");
    }
}

// Of a picture much larger than the window only what the window shows is brought to its size, with the good filter like any other.
void largePictures() {
    constexpr int W = 1280, H = 720;
    std::mt19937 random(8);
    Image noise;
    noise.size(1000, 600);
    for (uint32_t& v : noise.px) v = 0xFF000000u | static_cast<uint32_t>(random());
    for (const bool own : {false, true}) {
        const std::string which = own ? "own scaler: " : "scaler of Windows: ";
        PictureOptions o;
        o.ownScaler = own;
        Stage s;
        s.open({}, o), s.size(W, H);
        const int id = s.memory();
        s.fill(id, noise);
        Image seen, moved;
        const auto show = [&](float x, float y, float zoom) { s.list.clear(), s.list.picture(id, x, y, zoom, zoom, 1); };
        show(-0.5f, -0.9f, 2.5f);  // 3200 x 1800 pixels, from 640 and 648 on
        s.paint(seen);
        const Use& use = s.layer.uses[0];
        check(which + "a picture six times the window has a copy in its very size, but only a part of it", use.exact && use.w <= W + 512 && use.h <= H + 512 && s.pictures->counts().copyBytes <= size_t{(W + 512) * (H + 512) * 4});
        size_t apart = 0;
        if (!own) {
            vtest::ComPtr<IWICBitmap> source;
            vtest::ComPtr<IWICBitmapScaler> scaler;
            Image all;
            all.size(3200, 1800);
            vtest::wicFactory()->CreateBitmapFromMemory(1000, 600, GUID_WICPixelFormat32bppPBGRA, 4000, 4000 * 600, reinterpret_cast<BYTE*>(noise.px.data()), &source);
            vtest::wicFactory()->CreateBitmapScaler(&scaler);
            scaler->Initialize(source.Get(), 3200, 1800, static_cast<WICBitmapInterpolationMode>(4));
            scaler->CopyPixels(nullptr, 3200 * 4, static_cast<UINT>(all.px.size() * 4), reinterpret_cast<BYTE*>(all.px.data()));
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) apart += seen.at(x, y) != all.at(x + 640, y + 648);
            check(which + "its pixels are those of the whole one", apart == 0, std::to_string(apart));
        }
        const unsigned made = s.pictures->counts().scales;
        show(-0.5f + 3.f / W, -0.9f + 2.f / H, 2.5f), s.paint(moved);
        apart = 0;
        for (int y = 2; y < H; ++y)
            for (int x = 3; x < W; ++x) apart += moved.at(x, y) != seen.at(x - 3, y - 2);
        check(which + "moved a little it is the same copy", s.pictures->counts().scales == made && apart == 0, std::to_string(apart));
        size_t empty = 0, most = 0;
        for (int k = 0; k < 40; ++k) {  // zoom and move, nobody waits
            show(-0.5f - 0.02f * static_cast<float>(k), -0.9f, 2.5f + 0.05f * static_cast<float>(k));
            s.pictures->plan(&s.layer, 1, W, H);
            s.painter.paint(&s.layer, 1), s.read(moved);
            empty += static_cast<size_t>(std::count_if(moved.px.begin(), moved.px.end(), [](uint32_t v) { return v >> 24 != 0xFF; }));
            s.pictures->settle();
            most = std::max(most, s.pictures->counts().copyBytes);
        }
        check(which + "zoomed and moved without waiting: the window is full all the time", empty == 0, std::to_string(empty));
        check(which + "and the copies do not pile up", most <= size_t{5 * (W + 512) * (H + 512) * 4}, std::to_string(most >> 20) + " MB");
        show(-300.f, -500.f, 700.f), s.paint(moved);
        check(which + "700 times the window", s.layer.uses[0].exact && std::none_of(moved.px.begin(), moved.px.end(), [](uint32_t v) { return v >> 24 != 0xFF; }));
        show(1.5f, 0, 3.f), s.paint(moved);
        check(which + "beside the window: nothing to make, nothing to paint", !s.layer.uses[0].copy && s.layer.uses[0].known);
        show(0.2f, 0.2f, 0.4f), s.pictures->plan(&s.layer, 1, W, H);
        check(which + "small again: something is there at once", s.layer.uses[0].copy != nullptr);
    }
    // a tile of an atlas, enlarged far beyond the window: no neighbour bleeds in
    Stage s;
    s.open(), s.size(W, H);
    const int atlas = s.memory();
    s.fill(atlas, chequer(300, 300, 100, 0xFFFF0000, 0xFF00FF00));
    Image seen;
    s.list.part(atlas, -0.2f, -0.2f, 2.5f, 2.5f, 100, 100, 100, 100, 1);
    s.paint(seen);
    check("a large part shows nothing of its neighbours", s.layer.uses[0].exact && std::count(seen.px.begin(), seen.px.end(), 0xFF00FF00) == W * H);
}

// One thread fills, this one paints: a picture is one whole version, never a mix.
void whileFilled() {
    Stage s;
    s.open(), s.size(400, 200);
    Pictures& p = *s.pictures;
    const int same = p.fromMemory(), scaled = p.fromMemory();
    s.list.picture(same, 0, 0, 0.5f, 1, 1), s.list.picture(scaled, 0.5f, 0, 0.5f, 1, 1);
    std::atomic<bool> over{false};
    std::atomic<int> painted{0};
    std::thread filler([&] {
        std::mt19937 random(9);
        std::vector<uint32_t> px(size_t{260} * 260);
        for (int n = 1; n <= 1000; ++n) {
            const uint32_t c = 0xFF000000u | static_cast<uint32_t>(n) * 2654435u % 0xFFFFFFu;
            std::fill(px.begin(), px.end(), c);
            const int side = n % 3 ? 200 : 260;  // now in its own size, now in another one
            p.fill(same, px.data(), side, side);
            p.fill(scaled, px.data(), 100 + static_cast<int>(random() % 160), 100 + static_cast<int>(random() % 160));
            while (n % 5 == 0 && painted < n / 5) std::this_thread::yield();  // so that both really happen at the same time
        }
        over = true;
    });
    int mixed = 0, gone = 0;
    bool there[2] = {};
    Image seen;
    Layer layer{0, &s.list, {}};
    for (bool more = true; more; ++painted) {
        more = !over;
        p.plan(&layer, 1, 400, 200);
        s.painter.paint(&layer, 1), s.read(seen);
        for (int side = 0; side < 2; ++side) there[side] |= seen.at(side * 200, 0) != 0, gone += there[side] && !seen.at(side * 200, 0);
        for (int side = 0; side < 2; ++side)
            for (int y = 0; y < 200; ++y)
                for (int x = 0; x < 200; ++x) mixed += seen.at(side * 200 + x, y) != seen.at(side * 200, 0);
    }
    filler.join();
    s.paint(seen);
    const uint32_t last = 0xFF000000u | 1000u * 2654435u % 0xFFFFFFu;
    std::printf("      1,000 fills while %d pictures were painted\n", painted.load());
    check("1,000 fills from another thread: every painted picture is one whole version", mixed == 0, std::to_string(mixed));
    check("and once it was there it stays there, whatever size comes", gone == 0, std::to_string(gone));
    check("the last one stays", seen.at(5, 5) == last && seen.at(395, 195) == last);
}

void scaling(bool own) {
    const std::string which = own ? "own scaler: " : "scaler of Windows: ";
    PictureOptions o;
    o.ownScaler = own;
    Stage s;
    s.open({}, o), s.size(1000, 1000);
    // an atlas whose tiles have colours of their own: red against green beside, above and below
    const int atlas = s.memory(), disc = s.memory();
    Image a;
    a.size(400, 300);
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 400; ++x) a.at(x, y) = (x / 100 + y / 100) & 1 ? 0xFFFF0000 : 0xFF00FF00;
    s.fill(atlas, a);
    int neighbour = 0, holes = 0;
    Image seen;
    for (float scale = 0.3f; scale <= 3.01f; scale += 0.17f) {
        s.list.clear();
        const float side = std::round(100.f * scale) / 1000.f;
        s.list.part(atlas, 0.05f, 0.05f, side, side, 100, 100, 100, 100, 1);
        s.paint(seen);
        const int px = static_cast<int>(std::lround(side * 1000.f));
        for (int y = 50; y < 50 + px; ++y)
            for (int x = 50; x < 50 + px; ++x) neighbour += seen.at(x, y) != 0xFF00FF00;
        holes += seen.at(49, 60) != 0 || seen.at(50 + px, 60) != 0;
    }
    check(which + "a tile of an atlas shows nothing of its neighbours at any size from 0.3 to 3", !neighbour && !holes, std::to_string(neighbour));
    Image d;
    d.size(200, 200);
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x) {
            const float r = std::hypot(static_cast<float>(x) - 99.5f, static_cast<float>(y) - 99.5f), cover = std::clamp(90.5f - r, 0.f, 1.f);
            const uint32_t v = static_cast<uint32_t>(std::lround(cover * 255.f));
            d.at(x, y) = v * 0x01010101u;
        }
    s.fill(disc, d);
    int above = 0;
    for (const float scale : {0.35f, 0.5f, 1.f, 1.7f}) {
        s.list.clear();
        s.list.picture(disc, 0.1f, 0.1f, 0.2f * scale, 0, 1);
        s.paint(seen);
        for (const uint32_t v : seen.px) above += (v & 0xFF) > v >> 24 || (v >> 8 & 0xFF) > v >> 24 || (v >> 16 & 0xFF) > v >> 24;
        const int middle = 100 + static_cast<int>(100.f * scale);
        above += seen.at(middle, middle) != 0xFFFFFFFF;
    }
    check(which + "a white disc on nothing has no colour above its alpha at 0.35, 0.5, 1 and 1.7", above == 0, std::to_string(above));
    s.fill(disc, chequer(200, 200, 1, 0xFFFFFFFF, 0xFF000000));
    s.list.clear(), s.list.picture(disc, 0, 0, 0.1f, 0.1f, 1);
    s.paint(seen);
    const uint32_t grey = seen.at(50, 50) & 0xFF;
    check(which + "a fine chequer made half as large is grey", grey > 100 && grey < 155, std::to_string(grey));
}

void keptPictures() {
    static uint64_t now;
    now = 1000;
    PictureOptions o;
    o.clock = [] { return now; };
    o.keepCopies = 1 << 20, o.keepCopiesWide = 4 << 20, o.keepSources = 3 << 20;
    Stage s;
    vtest::TempFolder folder("paintertest-kept");
    s.open({}, o), s.size(1000, 1000);
    std::vector<int> ids;
    for (int k = 0; k < 8; ++k) {
        const std::filesystem::path file = folder.path() / (std::to_string(k) + ".png");
        vtest::savePng(file, chequer(512, 512, 8, 0xFF000000u | static_cast<uint32_t>(k) * 999, 0xFFFFFFFF));  // 1 MB
        ids.push_back(s.file(file));
    }
    Image seen;
    size_t most = 0;
    for (const int id : ids) s.list.clear(), s.list.picture(id, 0, 0, 0.3f, 0.3f, 1), s.paint(seen), now += 700, most = std::max(most, s.pictures->counts().copyBytes);
    // each copy has 360,000 bytes; the limit is 1 MB, what was used in the last 2 seconds stays beyond it
    check("finished copies: the oldest go beyond the limit, not the ones of the last 2 seconds", most >= 3 * 360000 && most <= 5 * 360000, std::to_string(most));
    check("pixels of files stay for 30 seconds", s.pictures->counts().sourceBytes == size_t{8} << 20);
    const unsigned reads = s.pictures->counts().reads;
    now += 31000;
    s.paint(seen);
    check("then the oldest go beyond the limit", s.pictures->counts().sourceBytes <= size_t{4} << 20 && s.pictures->counts().reads == reads, std::to_string(s.pictures->counts().sourceBytes >> 20) + " MB");
    s.list.clear(), s.list.picture(ids[0], 0, 0, 0.3f, 0.3f, 1), s.paint(seen);
    check("and come back when they are drawn again", s.pictures->counts().reads == reads + 1 && seen.at(20, 20) >> 24 == 0xFF);
}

void writtenLists() {
    vtest::TempFolder folder("paintertest-list");
    Stage s;
    s.open(), s.size(1366, 768);
    s.home = folder.path();
    vtest::savePng(folder.path() / "file.png", chequer(100, 80, 7, 0xFF8040C0, 0xFF204060));
    vtest::savePng(folder.path() / "under.png", chequer(300, 200, 11, 0xFF405060, 0xFF103010));
    const Pics pics = scenePictures(s);
    const int file = s.file(folder.path() / "file.png");
    scene(s.list, 3, pics, 14);
    s.list.picture(file, 0.8f, 0.1f, 0.1f, 0.1f, 1);
    Image first, second;
    s.paint(first);
    const bool wrote = s.write(folder.path() / "scene.list", s.list);
    Stage t;
    t.open();
    std::filesystem::create_directory(folder.path() / "moved");
    std::filesystem::rename(folder.path() / "file.png", folder.path() / "moved" / "file.png");
    t.home = folder.path() / "moved";
    t.memory();  // other numbers than then
    const bool same = t.readList(folder.path() / "scene.list", t.list);
    t.paint(second);
    check("a written list is read back and gives the same picture", wrote && same && t.w == 1366 && vtest::compare(first, second).pixels == 0);
    check("nothing lies under it, as in the game", first.at(700, 5) >> 24 < 0x40);
    for (const std::filesystem::path& under : {std::filesystem::path(), folder.path() / "under.png"}) {
        const bool there = s.ground(&under);
        s.paint(first);
        s.write(folder.path() / "ground.list", s.list);
        const bool read = t.readList(folder.path() / "ground.list", t.list);
        t.paint(second);
        check(under.empty() ? "the same on the bands of the page renderer" : "the same on a picture", there && read && first.at(700, 5) >> 24 == 0xFF && vtest::compare(first, second).pixels == 0);
    }
    const std::filesystem::path nowhere = folder.path() / "nowhere.png";
    check("a ground that is not there is told", !s.ground(&nowhere) && s.ground(nullptr));
    s.paint(first);
    check("something else is not taken for one", !t.readList(folder.path() / "under.png", t.list) && !t.readList(folder.path() / "none.list", t.list));
    vtest::savePng(folder.path() / "first.png", first);
    Image back;
    check("a saved picture comes back as it was", vtest::loadImage(folder.path() / "first.png", back) && back.w == 1366 && [&] {
        for (size_t i = 0; i < back.px.size(); ++i)  // alpha exactly; colours as far as a PNG can hold them
            if (back.px[i] >> 24 != first.px[i] >> 24 || vtest::levels(back.px[i], first.px[i]) > 1) return false;
        return true;
    }());
    Image changed = first;
    s.plan(s.list);
    changed.at(200, 90) ^= 0x10;
    const auto why = s.explain(first, changed);
    check("a difference is put down to the item on top of it", why.size() == 1 && why.begin()->second.pixels == 1 && why.begin()->second.largest == 0x10);
}

// ---- times: printed, and judged only when asked for ------------------------------------------------------------------------------
void times(bool judge) {
    for (const auto& size : {std::pair{1707, 960}, std::pair{3840, 2160}}) {
        const int W = size.first, H = size.second;
        Stage s;
        s.open(), s.size(W, H);
        const Pics pics = scenePictures(s);
        const auto full = [&](List& to, int step) {  // as many as the fullest page has, most of the rest being soft corners: strips of one pixel
            scene(to, step, pics, 68);
            for (int i = 0; to.items().size() < 2400; ++i)
                to.rect(0.05f + 0.045f * static_cast<float>(i % 20), 0.1f + 0.02f * static_cast<float>(i / 20), 0.03f, 1.f / static_cast<float>(H), 0xFFFFFF18u);
        };
        List l;
        full(l, 1);
        const size_t items = l.items().size();
        struct Time { double best, middle; };
        const auto measure = [](const auto& what) {
            std::vector<double> t;
            for (int n = 0; n < 40; ++n) {
                const double from = ms();
                what();
                t.push_back(ms() - from);
            }
            std::sort(t.begin(), t.end());
            return Time{t[0], t[t.size() / 2]};
        };
        const auto painting = [&](const std::vector<Area>& areas) { return measure([&] { s.painter.paint(&s.layer, 1, areas.data(), areas.size()); }); };
        s.plan(l);
        const double from = ms();
        s.painter.paint(&s.layer, 1);
        const double first = ms() - from;
        const Time all = painting({}), row = painting({{W / 3, H / 2, W / 3 + W * 18 / 100, H / 2 + H * 3 / 100}}), tiny = painting({{W / 3, H / 2, W / 3 + 32, H / 2 + 32}});
        List moved;
        full(moved, 2);
        const Layer old = s.layer;
        s.plan(moved);
        Damage damage;
        const Time compared = measure([&] { damage.find(&old, 1, &s.layer, 1, W, H, s.painter); });
        const double most = W > 2000 ? 12 : 4;
        std::printf("      %d x %d, %zu items, best and middle of 40 in ms: everything %.2f %.2f (wanted %.0f), a row %.2f %.2f (wanted 0.5), 32 x 32 %.2f %.2f, comparing %.3f %.3f (wanted 0.3); first %.1f\n", W, H,
                    items, all.best, all.middle, most, row.best, row.middle, tiny.best, tiny.middle, compared.best, compared.middle, first);
        if (judge) check("times at " + std::to_string(W) + " pixels", all.middle < most && row.middle < 0.5 && compared.middle < 0.3);
    }
}

// A name is painted 25 times into its picture, once: how long does that hold the thread?
void nameTimes(bool judge) {
    for (const auto& [letters, size] : {std::pair{12, 40.f}, std::pair{12, 100.f}, std::pair{30, 100.f}, std::pair{400, 200.f}}) {
        std::string text;
        while (static_cast<int>(text.size()) < letters) text += "Port Gellhorn Harbour "[text.size() % 22];
        double best = 1e9;
        for (int n = 0; n < 5; ++n) {
            Stage s;
            s.open(), s.size(1920, 1080);
            List warm;
            warm.name("a", 0.5f, 0.5f, 0.02f, 0xFFFFFFFF, 0xFF, 10, 0, 0), s.plan(warm), s.painter.paint(&s.layer, 1);
            s.list.name(text.c_str(), 0.5f, 0.5f, size / 1080.f, 0xFFFFFFFF, 0xFF, 10, 0, 0), s.plan(s.list);
            const double from = ms();
            s.painter.paint(&s.layer, 1);
            best = std::min(best, ms() - from);
        }
        std::printf("      a name of %d letters at %.0f pixels, painted for the first time: %.1f ms, the best of 5\n", letters, size, best);
        if (judge) check("a name of " + std::to_string(letters) + " letters does not hold the thread", best < 16);
    }
}

int replay(const std::filesystem::path& folder, const std::filesystem::path& home, bool old) {
    PainterOptions o;
    PictureOptions p;
    o.sharedTextSizes = p.plain = old;
    std::vector<std::filesystem::path> lists;
    for (const auto& e : std::filesystem::recursive_directory_iterator(folder))
        if (e.path().extension() == L".list") lists.push_back(e.path());
    std::sort(lists.begin(), lists.end());
    size_t items = 0;
    for (std::filesystem::path path : lists) {
        const std::string name = path.lexically_relative(folder).string();
        Stage s;  // a new one for each: a list brings the sizes of texts that were asked for before it
        s.home = home;
        if (!check(name + " can be painted", s.open(o, p))) break;
        List l;
        Image now, then;
        if (!check(name + " can be read", s.readList(path, l)) || !check(name + " is painted", s.paint(l, now)) || !check(name + " has its picture", vtest::loadImage(path.replace_extension(L".png"), then))) continue;
        items += l.items().size();
        const vtest::Difference d = vtest::compare(now, then);
        check(name + " is painted as then", d.pixels == 0, d.text());
        for (const auto& [kind, k] : s.explain(now, then)) std::printf("      %s: %s\n", vtest::nameOf(kind), k.text().c_str());
    }
    std::printf("      %zu lists, %zu items\n", lists.size(), items);
    return vtest::finish("paintertest --lists");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc >= 3 && !wcscmp(argv[1], L"--lists")) {
        std::filesystem::path home;
        bool old = false;
        for (int i = 3; i < argc; ++i)
            if (!wcscmp(argv[i], L"--old")) old = true;
            else if (!wcscmp(argv[i], L"--home") && i + 1 < argc) home = argv[++i];
        return replay(argv[2], home, old);
    }
    const bool onlyTimes = argc == 2 && !wcscmp(argv[1], L"--times");
    if (argc > 1 && !onlyTimes) return std::puts("paintertest [--times | --lists <folder> [--home <folder>] [--old]]"), 2;
    Stage probe;
    if (!probe.open() || !probe.size(64, 64)) return vtest::skip("paintertest", "Direct2D, DirectWrite or WIC is missing");
    if (onlyTimes) return times(true), nameTimes(true), vtest::finish("paintertest --times");
    double from = ms();
    const auto part = [&](const char* name, const std::function<void()>& run) {
        run();
        std::printf("      %s: %.0f ms\n", name, ms() - from), from = ms();
    };
    for (const int target : {1, 2}) {
        const char* const name = target == 1 ? "picture of WIC" : "device context";
        bool same = true;
        part("areas", [&] { same = exactAreas(target, name); });
        if (!same) part("once more, to see whether it belongs to the start", [&] { exactAreas(target, (std::string(name) + ", again").c_str()); });
        part("hard areas", [&] { hardAreas(target, name); });
        part("edges", [&] { edges(target, name); });
        part("alpha", [&] { alphas(target, name); });
        part("texts", [&] { textsDirect(target, name); });
    }
    part("plain areas", [] { exactAreas(3, "plain painter"); });
    part("plain hard areas", [] { hardAreas(3, "plain painter"); });
    part("plain edges", [] { edges(3, "plain painter"); });
    part("plain alpha", [] { alphas(3, "plain painter"); });
    part("plain looks", plainLooks);
    part("edited lists", editedLists);
    part("untouched", untouched);
    part("looks", looks);
    part("boxes", boxes);
    part("failures", failures);
    part("large names", largeNames);
    part("kept", kept);
    part("files", files);
    part("memory pictures", memoryPictures);
    part("stand-ins", standIns);
    part("large pictures", largePictures);
    part("filling", whileFilled);
    part("scaling", [] { scaling(false), scaling(true); });
    part("kept pictures", keptPictures);
    part("written lists", writtenLists);
    part("times", [] { times(false), nameTimes(false); });
    return vtest::finish("paintertest");
}
