// The overlay's lists, how they reach the painting thread, and which parts of the window are painted again: pure logic.
// What paints and what reads pictures is tested in paintertest.cpp.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../hook/damage.h"
#include "../hook/draw_list.h"
#include "support/check.h"

using namespace vinco;

static std::atomic<int> g_requests{0};  // of memory, by the whole program
void* operator new(size_t bytes) {
    ++g_requests;
    if (void* p = std::malloc(bytes ? bytes : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();

double ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

const float kCorners[] = {0.1f, 0.1f, 0.2f, 0.1f, 0.25f, 0.15f, 0.2f, 0.2f, 0.1f, 0.2f, 0.05f, 0.17f, 0.05f, 0.13f};  // seven

// One of each kind; `change` alters one single thing.
void fillAll(List& l, int change = 0) {
    float corners[14];
    std::memcpy(corners, kCorners, sizeof corners);
    if (change == 1) corners[9] += 1e-4f;
    l.clear();
    l.rect(0.1f, change == 2 ? 0.1001f : 0.1f, 0.2f, 0.3f, change == 3 ? 0x10203041u : 0x10203040u);
    l.text(change == 4 ? "Glovez" : "Gloves", 0.1f, 0.2f, 0.02f, 0xFFFFFFFF, change == 5 ? 1 : 0, change == 6 ? 1 : 0, change == 7 ? 700 : 0);
    l.name("Kelly", 0.5f, 0.5f, 0.02f, 0xFFFFFFFF, change == 8 ? 0x000000FEu : 0x000000FFu, change == 9 ? 31.f : 30.f, 0, change == 10 ? 1 : 0);
    l.shape(corners, 7, 0xFF0000FF);
    l.blend(corners, 7, 0xFF0000FF, change == 11 ? 0x00FF0100u : 0x00FF0000u, 0, 0, 1, change == 12 ? 0.9f : 1.f);
    l.picture(change == 13 ? 4 : 3, 0.1f, 0.1f, 0.2f, 0, change == 14 ? 0.5f : 1.f);
    l.part(3, 0.1f, 0.1f, 0.2f, 0.1f, change == 15 ? 1 : 0, 0, 240, 135, 1);
}

void refused() {
    List l;
    int added = 0;
    const auto no = [&](const char* what, bool did) {
        if (did || !l.empty()) ++added, std::printf("      not refused: %s\n", what), l.clear();
    };
    for (const float bad : {kNan, kInf, -kInf}) {
        no("rectangle, number", l.rect(bad, 0, 1, 1, 0xFF) || l.rect(0, bad, 1, 1, 0xFF) || l.rect(0, 0, bad, 1, 0xFF) || l.rect(0, 0, 1, bad, 0xFF));
        no("text, number", l.text("a", bad, 0, 0.1f, 0xFF, 0) || l.text("a", 0, bad, 0.1f, 0xFF, 0) || l.text("a", 0, 0, bad, 0xFF, 0));
        no("name, number", l.name("a", bad, 0, 0.1f, 0xFF, 0, 0, 0, 0) || l.name("a", 0, bad, 0.1f, 0xFF, 0, 0, 0, 0) || l.name("a", 0, 0, bad, 0xFF, 0, 0, 0, 0) ||
                               l.name("a", 0, 0, 0.1f, 0xFF, 0, bad, 0, 0));
        no("picture, number", l.picture(0, bad, 0, 1, 1, 1) || l.picture(0, 0, bad, 1, 1, 1) || l.picture(0, 0, 0, bad, 1, 1) || l.picture(0, 0, 0, 1, bad, 1));
        no("part, number", l.part(0, bad, 0, 1, 1, 0, 0, 1, 1, 1) || l.part(0, 0, 0, 1, bad, 0, 0, 1, 1, 1));
        no("opacity, number", l.picture(0, 0, 0, 1, 1, kNan) || l.part(0, 0, 0, 1, 1, 0, 0, 1, 1, kNan));
        const float xy[] = {0, 0, 1, bad, 1, 1};
        no("shape, number", l.shape(xy, 3, 0xFF) || l.blend(xy, 3, 0xFF, 0xFF, 0, 0, 1, 1));
        no("blend, line", l.blend(kCorners, 7, 0xFF, 0xFF, 0, bad, 1, 1) || l.blend(kCorners, 7, 0xFF, 0xFF, 0, 0, bad, 1));
    }
    no("alpha 0", l.rect(0, 0, 1, 1, 0xFFFFFF00) || l.text("a", 0, 0, 0.1f, 0xFFFFFF00, 0) || l.name("a", 0, 0, 0.1f, 0xFFFFFF00, 0xFF, 0, 0, 0) || l.shape(kCorners, 7, 0xFFFFFF00) ||
                      l.blend(kCorners, 7, 0xFFFFFF00, 0x11223300, 0, 0, 1, 1));
    no("no text", l.text(nullptr, 0, 0, 0.1f, 0xFF, 0) || l.text("", 0, 0, 0.1f, 0xFF, 0) || l.name(nullptr, 0, 0, 0.1f, 0xFF, 0, 0, 0, 0) || l.name("", 0, 0, 0.1f, 0xFF, 0, 0, 0, 0));
    no("name of 401 bytes", l.name(std::string(401, 'x').c_str(), 0, 0, 0.1f, 0xFF, 0, 0, 0, 0));
    no("name without size or far off", l.name("a", 0, 0, 0, 0xFF, 0, 0, 0, 0) || l.name("a", 0, 0, -1, 0xFF, 0, 0, 0, 0) || l.name("a", 5.01f, 0, 0.1f, 0xFF, 0, 0, 0, 0) ||
                                           l.name("a", 0, -4.01f, 0.1f, 0xFF, 0, 0, 0, 0));
    no("no corners, two of them", l.shape(nullptr, 7, 0xFF) || l.shape(kCorners, 2, 0xFF) || l.shape(kCorners, -1, 0xFF) || l.blend(nullptr, 7, 0xFF, 0xFF, 0, 0, 1, 1) ||
                                      l.blend(kCorners, 2, 0xFF, 0xFF, 0, 0, 1, 1));
    std::vector<float> many(65 * 2, 0.5f);
    no("too many corners", l.shape(many.data(), 33, 0xFF) || l.blend(many.data(), 65, 0xFF, 0xFF, 0, 0, 1, 1));
    const float far1[] = {0, 0, 1, 0, 1, 1e9f}, far2[] = {0, 0, 1, 0, -4.01f, 1};
    no("corner far off", l.shape(far1, 3, 0xFF) || l.shape(far2, 3, 0xFF));
    no("picture: opacity 0, wrong number", l.picture(0, 0, 0, 1, 1, 0) || l.picture(0, 0, 0, 1, 1, -1) || l.picture(0, 0, 0, 1, 1, 0.001f) || l.picture(-1, 0, 0, 1, 1, 1));
    no("part: no size, before the edge, wrong number", l.part(0, 0, 0, 1, 1, 0, 0, 0, 1, 1) || l.part(0, 0, 0, 1, 1, 0, 0, 1, 0, 1) || l.part(0, 0, 0, 1, 1, -1, 0, 1, 1, 1) ||
                                                           l.part(0, 0, 0, 1, 1, 0, -1, 1, 1, 1) || l.part(-2, 0, 0, 1, 1, 0, 0, 1, 1, 1));
    check("nonsense adds nothing", !added && l.dropped() == 0, std::to_string(added));

    bool all = l.rect(0, 0, 1, 1, 1) && l.shape(many.data(), 32, 0xFF) && l.blend(many.data(), 64, 0xFF, 0, 0, 0, 1, 1) && l.shape(kCorners, 3, 0xFF) && l.shape(kCorners, 7, 0xFF);
    all = all && l.name(std::string(400, 'x').c_str(), 5, -4, 0.1f, 0xFF, 0, -720, 0, 0) && l.picture(0, 0, 0, 1, 0, 0.002f) && l.part(0, 0, 0, 1, -1, 5, 5, 1, 1, 7);
    check("what is just allowed is taken, also alpha 1 of 255", all && l.items().size() == 8);
}

void contents() {
    List a, b;
    fillAll(a), fillAll(b);
    check("the same calls give the same list", a.items().size() == 7 && a.check() == b.check() && a == b);
    int alike = 0;
    for (int change = 1; change <= 15; ++change) {
        fillAll(b, change);
        if (a.check() == b.check() || a == b) ++alike, std::printf("      not noticed: change %d\n", change);
    }
    check("one changed letter, corner, colour or number gives another list", !alike);
    a.clear(), b.clear();
    a.rect(0, 0, 1, 1, 0xFF), a.rect(0, 0, 0.5f, 1, 0xFF);
    b.rect(0, 0, 0.5f, 1, 0xFF), b.rect(0, 0, 1, 1, 0xFF);
    check("the order matters", a.check() != b.check() && a != b);
    check("the same item at another place in the list is the same", sameItem(a, a.items()[0], b, b.items()[1]) && !sameItem(a, a.items()[0], b, b.items()[0]));
    a.clear(), b.clear();
    a.rect(0.f, 0, 1, 1, 0xFF), b.rect(-0.f, 0, 1, 1, 0xFF);
    check("0 and -0 are the same place", a == b);

    a.clear();
    a.text("x", 0, 0, 0.1f, 0xFF, 7, 9, 5000), a.text("x", 0, 0, 0.1f, 0xFF, -1, -3, -5), a.text("x", 0, 0, 0.1f, 0xFF, 2, 1, 1), a.name("x", 0, 0, 0.1f, 0xFF, 0, 725, 0, 0), a.picture(0, 0, 0, 1, 1, 9.f);
    const std::vector<Item>& i = a.items();
    check("alignment, family, weight, degrees and opacity are limited",
          i.size() == 5 && i[0].align == 0 && i[0].family == 2 && i[0].weight == 900 && i[1].align == 0 && i[1].family == 0 && i[1].weight == 0 && i[2].align == 2 && i[2].weight == 100 &&
              i[3].weight == 600 && i[3].n[3] == 5.f && (i[4].colour & 0xFF) == 255);

    a.clear();
    a.text("\xC3\xA4\xE2\x82\xAC", 0, 0, 0.1f, 0xFF, 0);       // a letter with dots, the euro sign
    a.text("a\xFF\xC3", 0, 0, 0.1f, 0xFF, 0);                  // broken in the middle and at the end
    a.text("\xF0\x9F\x98", 0, 0, 0.1f, 0xFF, 0);
    check("letters outside of English arrive", i.size() == 3 && i[0].count == 2 && !std::memcmp(a.letters(i[0]), L"\u00E4\u20AC", 4));
    check("broken bytes break nothing", i.size() == 3 && i[1].count == 3 && a.letters(i[1])[0] == L'a' && a.letters(i[1])[1] == 0xFFFD && a.letters(i[2])[0] == 0xFFFD);
}

void limits() {
    List l;
    size_t took = 0;
    for (size_t k = 0; k < List::kMostItems + 50; ++k) took += l.rect(0, 0, 1, 1, 0xFF);
    check("16,384 items, the rest is dropped and counted", took == List::kMostItems && l.items().size() == List::kMostItems && l.dropped() == 50);
    l.clear();
    check("an emptied list takes items again", l.empty() && !l.dropped() && !l.check() && l.rect(0, 0, 1, 1, 0xFF));
    l.clear();
    const std::string text(1000, 'q');
    took = 0;
    for (int k = 0; k < 200; ++k) took += l.text(text.c_str(), 0, 0, 0.1f, 0xFF, 0);
    check("256 KB of letters, the rest is dropped and counted", took == List::kMostLetters / 1000 && l.dropped() == 200 - took);
    check("a rectangle still fits then", l.rect(0, 0, 1, 1, 0xFF));
    l.clear();
    check("one text that is longer than all room is dropped", !l.text(std::string(3 << 20, 'q').c_str(), 0, 0, 0.1f, 0xFF, 0) && l.empty() && l.dropped() == 1);
}

// ---- hand-over ----------------------------------------------------------------------------------------------------------
void handOver() {
    Source s;
    check("an empty list to begin with is nothing new", (s.begin(), !s.hand()) && !s.take() && s.now().empty());
    const auto fill = [&](int n) { s.begin().rect(static_cast<float>(n), 0, 1, 1, 0xFF); };
    fill(1);
    check("a list arrives", s.hand() && s.take() && s.now().items()[0].n[0] == 1.f && s.shown().empty() && !s.take());
    fill(1);
    check("the same list again wakes nobody", !s.hand() && !s.take());
    s.painted();
    check("what was painted is what is shown", s.shown() == s.now() && s.shown().items().size() == 1);
    fill(2), s.hand(), fill(2);
    check("the same as one that nobody took yet wakes nobody", !s.hand());
    fill(3);
    check("the latest list wins", s.hand() && s.take() && s.now().items()[0].n[0] == 3.f && s.shown().items()[0].n[0] == 1.f && !s.take());
    fill(4), s.hand(), s.take();
    check("a list that could not be painted is replaced, the shown one stays", s.now().items()[0].n[0] == 4.f && s.shown().items()[0].n[0] == 1.f);
    s.begin();
    check("an emptied list is news", s.hand() && s.take() && s.now().empty());
    s.painted();
    fill(4);
    check("and so is the old one after it", s.hand() && s.take() && s.now().items().size() == 1 && s.shown().empty());
}

void threads() {
    constexpr int kHandOvers = 50000;  // by each of the two that fill
    Source sources[2];
    std::atomic<int> running{2}, waits{0};
    const auto fill = [&](Source& s, unsigned seed) {
        std::mt19937 random(seed);
        for (int n = 1; n <= kHandOvers; ++n) {
            List& l = s.begin();
            const int items = static_cast<int>(random() % 40) + 1;
            for (int k = 0; k < items; ++k) {
                const float xy[] = {static_cast<float>(n % 5), 0, 0, 0, 0, static_cast<float>(items) / 40.f};
                if (random() & 1) l.rect(static_cast<float>(n), static_cast<float>(items), 0, 0, 0xFF);
                else l.shape(xy, 3, static_cast<uint32_t>(n) << 8 | 0xFF);
            }
            s.hand();
            if (random() % 64 == 0) std::this_thread::yield();
        }
        --running;
    };
    std::thread a(fill, std::ref(sources[0]), 1u), b(fill, std::ref(sources[1]), 2u);
    int torn = 0, back = 0, taken = 0;
    float last[2] = {}, shown[2] = {};
    const auto number = [](const Item& i) { return i.kind == Kind::rect ? i.n[0] : static_cast<float>(i.colour >> 8); };
    const auto look = [&](const List& l, float& n) {
        if (l.empty()) return;
        n = number(l.items()[0]);
        for (const Item& i : l.items()) {
            const float items = i.kind == Kind::rect ? i.n[1] : l.corners(i)[5] * 40.f;
            if (number(i) != n || std::fabs(items - static_cast<float>(l.items().size())) > 0.01f) ++torn;
        }
    };
    std::mt19937 random(3);
    for (bool more = true; more;) {
        more = running > 0;
        for (int k = 0; k < 2; ++k) {
            if (!sources[k].take()) { ++waits; continue; }
            ++taken;
            float n = 0;
            look(sources[k].now(), n);
            if (n <= last[k]) ++back;
            last[k] = n, n = 0;
            look(sources[k].shown(), n);  // still whole while the new one is there
            if (n != shown[k]) ++torn;
            if (random() % 8) sources[k].painted(), shown[k] = last[k];
        }
    }
    a.join(), b.join();
    std::printf("      %d hand-overs, %d of them taken\n", 2 * kHandOvers, taken);
    check("no list is ever seen half, none comes twice or late", !torn && !back && taken > 100);
    check("the last list always arrives", last[0] == kHandOvers && last[1] == kHandOvers);
}

// ---- changed areas ------------------------------------------------------------------------------------------------------
constexpr int kW = 160, kH = 90;

struct PlainBoxes : Boxes {  // rectangles and pictures as the painter does it
    int w = kW, h = kH;
    bool box(const List&, const Item& i, const Use* use, float out[4]) override {
        if (i.kind == Kind::picture) {
            if (!use) return false;
            out[0] = use->left, out[1] = use->top, out[2] = use->right, out[3] = use->bottom;
            return use->known;
        }
        const float to[4] = {i.n[0], i.n[1], i.n[0] + i.n[2], i.n[1] + i.n[3]};
        for (int k = 0; k < 4; ++k) out[k] = static_cast<float>(edgeAt(to[k], k & 1 ? h : w));
        return true;
    }
};

// Each pixel holds a number that depends on everything painted over it and on the order.
using Screen = std::vector<uint32_t>;
void plainPaint(const Layer* layers, size_t count, Boxes& boxes, Screen& s) {
    s.assign(size_t{kW} * kH, 0);
    for (size_t l = 0; l < count; ++l)
        for (const Item& i : layers[l].list->items()) {
            float b[4];
            Area a;
            boxes.box(*layers[l].list, i, nullptr, b);
            if (!onWindow(b, kW, kH, a)) continue;
            for (int y = a.top; y < a.bottom; ++y)
                for (int x = a.left; x < a.right; ++x) {
                    uint32_t& p = s[static_cast<size_t>(y) * kW + static_cast<size_t>(x)];
                    p = (p ^ i.colour) * 2654435761u + 1;
                }
        }
}

struct Thing { float x, y, w, h; uint32_t colour; };
Thing anyThing(std::mt19937& r) {
    const auto f = [&](float most) { return static_cast<float>(r() % 1000) / 1000.f * most; };
    return {f(1.2f) - 0.1f, f(1.2f) - 0.1f, f(0.12f), f(0.12f), static_cast<uint32_t>(r()) | 1u};
}
void fillThings(List& l, const std::vector<Thing>& things) {
    l.clear();
    for (const Thing& t : things) l.rect(t.x, t.y, t.w, t.h, t.colour);
}

void changedAreas() {
    PlainBoxes boxes;
    Damage damage;
    std::mt19937 r(7);
    int outside = 0, touching = 0, parts = 0, wholes = 0, empty = 0, most = 0;
    Screen before, after;
    for (int round = 0; round < 3000; ++round) {
        std::vector<Thing> under(r() % 6), a(r() % 40), over(r() % 4);
        for (auto* v : {&under, &a, &over})
            for (Thing& t : *v) t = anyThing(r);
        if (a.size() > 4 && round % 3 == 0) a[1] = a[3];  // the same thing twice
        std::vector<Thing> b = a;
        for (int n = static_cast<int>(r() % 4); n >= 0; --n) {
            const size_t at = b.empty() ? 0 : r() % b.size();
            switch (r() % 5) {
                case 0: b.insert(b.begin() + static_cast<std::ptrdiff_t>(at), anyThing(r)); break;
                case 1: if (!b.empty()) b.erase(b.begin() + static_cast<std::ptrdiff_t>(at)); break;
                case 2: if (!b.empty()) b[at].x += 0.05f; break;
                case 3: if (!b.empty()) b[at].colour ^= 0x100; break;
                default: if (!b.empty() && r() % 4 == 0) std::swap(b[at], b[0]); break;
            }
        }
        List l[4];
        fillThings(l[0], under), fillThings(l[1], a), fillThings(l[2], b), fillThings(l[3], over);
        std::vector<Layer> old{{0, &l[0], {}}, {1, &l[1], {}}}, now{{0, &l[0], {}}, {1, &l[2], {}}};
        if (round % 5 == 0) old.push_back({9, &l[3], {}});  // a source that goes, that comes, that stays
        if (round % 7 == 0) now.push_back({9, &l[3], {}});
        const Change what = damage.find(old.data(), old.size(), now.data(), now.size(), kW, kH, boxes);
        plainPaint(old.data(), old.size(), boxes, before), plainPaint(now.data(), now.size(), boxes, after);
        ++(what == Change::nothing ? empty : what == Change::areas ? parts : wholes);
        if (what == Change::everything) continue;
        const std::vector<Area>& areas = damage.areas();
        most = std::max(most, static_cast<int>(areas.size()));
        for (size_t i = 0; i < areas.size(); ++i) {
            if (areas[i].left < 0 || areas[i].top < 0 || areas[i].right > kW || areas[i].bottom > kH || areas[i].left >= areas[i].right || areas[i].top >= areas[i].bottom) ++touching;
            for (size_t k = i + 1; k < areas.size(); ++k)
                if (areas[i].left < areas[k].right && areas[k].left < areas[i].right && areas[i].top < areas[k].bottom && areas[k].top < areas[i].bottom) ++touching;
        }
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const size_t at = static_cast<size_t>(y) * kW + static_cast<size_t>(x);
                if (before[at] == after[at]) continue;
                bool in = false;
                for (const Area& c : areas) in |= x >= c.left && x < c.right && y >= c.top && y < c.bottom;
                outside += !in;
            }
    }
    std::printf("      3,000 pairs: %d in parts, %d whole, %d without a change; at most %d areas\n", parts, wholes, empty, most);
    check("every changed pixel of 3,000 random pairs lies in an area", !outside && parts > 1000, std::to_string(outside));
    check("areas lie on the window, none on another, at most 16", !touching && most <= 16);
}

void changedRules() {
    PlainBoxes boxes;
    boxes.w = 1600, boxes.h = 900;
    Damage damage;
    List a, b;
    const auto find = [&](const Layer& x, const Layer& y) { return damage.find(&x, 1, &y, 1, 1600, 900, boxes); };
    const auto rows = [](List& l, int from, int to, int extra) {
        l.clear();
        for (int k = from; k < to; ++k) {
            if (k == extra) l.rect(0.5f, 0.5f, 0.05f, 0.02f, 0x01020304);
            l.rect(0.1f, 0.001f * static_cast<float>(k), 0.2f, 0.001f, 0x80 + static_cast<uint32_t>(k) * 256);
        }
    };
    rows(a, 0, 800, -1), rows(b, 0, 800, -1);
    check("equal lists: nothing", find({0, &a, {}}, {0, &b, {}}) == Change::nothing);
    check("no list and an empty one: nothing", damage.find(nullptr, 0, nullptr, 0, 1600, 900, boxes) == Change::nothing);
    rows(b, 0, 800, 100);
    check("an item that comes marks only itself, not all after it",
          find({0, &a, {}}, {0, &b, {}}) == Change::areas && damage.areas().size() == 1 && damage.areas()[0] == Area{800, 450, 880, 468});
    check("and the same when it goes", find({0, &b, {}}, {0, &a, {}}) == Change::areas && damage.areas().size() == 1 && damage.areas()[0] == Area{800, 450, 880, 468});

    a.clear(), b.clear();
    for (int k = 0; k < 4; ++k) a.rect(0, 0, 0.1f, 0.1f, 0xFF + static_cast<uint32_t>(k) * 256), b.rect(0, 0, 0.1f, 0.1f, 0xFF + static_cast<uint32_t>(k ^ 1) * 256);
    check("another order: everything", find({0, &a, {}}, {0, &b, {}}) == Change::everything);
    rows(a, 0, 401, -1), b.clear();
    check("401 changed items: everything", find({0, &a, {}}, {0, &b, {}}) == Change::everything);
    rows(a, 0, 400, -1);
    check("400: still areas", find({0, &a, {}}, {0, &b, {}}) == Change::areas);
    a.clear(), a.rect(0, 0, 1, 0.71f, 0xFF);
    check("more than 70 % of the window: everything", find({0, &a, {}}, {0, &b, {}}) == Change::everything);
    a.clear(), a.rect(0, 0, 1, 0.69f, 0xFF);
    check("less: an area", find({0, &a, {}}, {0, &b, {}}) == Change::areas);
    a.clear(), a.rect(1.5f, 0, 1, 1, 0xFF);
    check("a change beside the window: nothing", find({0, &a, {}}, {0, &b, {}}) == Change::nothing);

    const auto pixels = [](int v, int all) { return static_cast<float>(v) / static_cast<float>(all); };
    const auto two = [&](int x, int y, int w, int h) {
        a.clear();
        a.rect(pixels(100, 1600), pixels(100, 900), pixels(20, 1600), pixels(20, 900), 0xFF), a.rect(pixels(x, 1600), pixels(y, 900), pixels(w, 1600), pixels(h, 900), 0xFF);
        find({0, &a, {}}, {0, &b, {}});
        return damage.areas().size();
    };
    check("areas closer than 8 pixels become one", two(127, 100, 20, 20) == 1 && two(100, 127, 20, 20) == 1 && two(127, 127, 20, 20) == 1 && two(131, 131, 20, 20) == 2);
    check("so do two whose joining adds less than a tenth", two(122, 100, 400, 20) == 1 && two(129, 100, 400, 20) == 1 && two(140, 100, 60, 20) == 2);
    a.clear();
    for (int k = 0; k < 300; ++k) a.rect(pixels(k % 20 * 80, 1600), pixels(k / 20 * 60, 900), pixels(4, 1600), pixels(4, 900), 0xFF);
    const Change spread = find({0, &a, {}}, {0, &b, {}});
    check("300 far apart: at most 16 areas or everything", spread == Change::everything || (spread == Change::areas && damage.areas().size() <= 16));

    // pictures: what they are painted with counts too
    const auto copy = [](uint64_t serial) { return std::make_shared<const Copy>(Copy{nullptr, serial}); };
    a.clear(), a.picture(0, 0.1f, 0.1f, 0.1f, 0, 1);
    Use use{0, true, true, 160, 90, 320, 180, 0, 0, 10, 10, copy(5)};
    Layer x{0, &a, {use}}, y{0, &a, {use}};
    check("a picture with the same copy: nothing", find(x, y) == Change::nothing);
    y.uses[0].copy = copy(6);
    check("with another copy: its box", find(x, y) == Change::areas && damage.areas().size() == 1 && damage.areas()[0] == Area{160, 90, 320, 180});
    y.uses[0] = use, y.uses[0].bottom = 200;
    check("with a height that is known by now: both boxes", find(x, y) == Change::areas && damage.areas()[0] == Area{160, 90, 320, 200});
    y.uses[0] = use, y.uses[0].known = false;
    check("a height nobody knows: everything", find(x, y) == Change::everything && find(y, x) == Change::everything);
    check("unless nothing changed", find(y, y) == Change::nothing);

    // sources
    List base, one, other;
    rows(base, 0, 500, -1), one.rect(0.5f, 0.5f, 0.1f, 0.1f, 0xFF), other.rect(0.8f, 0.8f, 0.1f, 0.1f, 0xFF);
    const Layer all[] = {{0, &base, {}}, {4, &one, {}}, {7, &other, {}}}, swapped[] = {{0, &base, {}}, {7, &other, {}}, {4, &one, {}}}, less[] = {{0, &base, {}}, {7, &other, {}}};
    check("a source that ends marks only its own items", damage.find(all, 3, less, 2, 1600, 900, boxes) == Change::areas && damage.areas().size() == 1 && damage.areas()[0] == Area{800, 450, 960, 540});
    check("one that begins as well", damage.find(less, 2, all, 3, 1600, 900, boxes) == Change::areas && damage.areas().size() == 1);
    check("sources in another order: everything", damage.find(all, 3, swapped, 3, 1600, 900, boxes) == Change::everything);
}

// ---- costs --------------------------------------------------------------------------------------------------------------
void menuList(List& l, int moved) {
    l.clear();
    for (int k = 0; k < 2100; ++k) l.rect(0.1f, 0.0004f * static_cast<float>(k + (k == 1000 ? moved : 0)), 0.2f, 0.001f, 0x202020C0u + static_cast<uint32_t>(k % 9) * 0x01010100u);
    for (int k = 0; k < 220; ++k) l.text("A line of the menu", 0.1f, 0.004f * static_cast<float>(k), 0.02f, 0xFFFFFFFF, k % 3, k % 2, 0);
    for (int k = 0; k < 60; ++k) l.blend(kCorners, 7, 0xFF0000FF, 0x0000FFFF, 0, 0, 1, static_cast<float>(k));
}

void costs() {
    Source s;
    PlainBoxes boxes;
    boxes.w = 1707, boxes.h = 960;
    Damage damage;
    List kept;
    double fill = 1e9, compare = 1e9;
    int requests = 0;
    for (int n = 0; n < 60; ++n) {
        const int had = g_requests;
        double t = ms();
        menuList(s.begin(), n % 7);
        s.hand();
        fill = std::min(fill, ms() - t);
        s.take();
        const Layer old{0, &s.shown(), {}}, now{0, &s.now(), {}};
        t = ms();
        const Change what = damage.find(&old, 1, &now, 1, 1707, 960, boxes);
        if (n > 10) compare = std::min(compare, ms() - t), requests += g_requests - had, requests += what == Change::everything;
        s.painted();
    }
    std::printf("      2,380 items: filled and handed over in %.3f ms (wanted 0.5), compared in %.3f ms (wanted 0.3)\n", fill, compare);
    check("filling, handing over and comparing asks for no memory once the lists have grown", requests == 0, std::to_string(requests));
    check("both take far less than a tick", fill < 5 && compare < 3);  // loose on purpose: another machine may be slow
}

}  // namespace

int main() {
    refused();
    contents();
    limits();
    handOver();
    threads();
    changedAreas();
    changedRules();
    costs();
    return vtest::finish("overlaytest");
}
