// The stage of the look "hall" (menu/screens_scene.h): where a thing is at which moment, and that the painter copes with everything a mod can
// give it, at every moment: no broken number, no shape with too many corners, not too many pieces for one picture.
#include "../menu/screens_scene.h"

#include <cstdio>

using namespace vhhall;
namespace {
int g_all = 0, g_bad = 0;
void expect(bool ok, const std::string& what) { ++g_all; if (!ok) ++g_bad, std::printf("FAIL %s\n", what.c_str()); }
struct Counted { int pieces = 0, broken = 0, wide = 0; std::vector<std::string> words; float low = 1e9f, high = -1e9f; } g;
void rect(float x, float y, float w, float h, uint32_t) { ++g.pieces; if (!std::isfinite(x + y + w + h) || w < 0 || h < 0) ++g.broken; }
void poly(const float* xy, int n, uint32_t) {
    ++g.pieces;
    if (n < 3 || n > 64) ++g.wide;
    for (int i = 0; i < 2 * n; ++i) if (!std::isfinite(xy[i])) ++g.broken;
    for (int i = 0; i < n; ++i) g.low = std::min(g.low, xy[2 * i + 1]), g.high = std::max(g.high, xy[2 * i + 1]);
}
void blend(const float* xy, int n, uint32_t a, uint32_t, float, float, float, float) { poly(xy, n, a); }
void text(const char* t, float x, float y, float size, uint32_t, int) { ++g.pieces, g.words.push_back(t); if (!std::isfinite(x + y + size) || size <= 0) ++g.broken; }
void draw(const Scene& s, float ms, uint64_t now = 5000) {
    g = {};
    const vhlaunchui::Canvas window{rect, poly, text, nullptr, false, nullptr, blend};
    const vhlaunchui::Fitting fit(window, vhlaunchui::fitFor(16.f / 9.f, 0));
    Artist(fit.fitted, 360.f, 184.f).draw(s, ms, now);
}
bool said(const std::string& w) { return std::find(g.words.begin(), g.words.end(), w) != g.words.end(); }

void theWay() {
    Thing t;
    t.x = 100, t.y = 50, t.at = 200, t.ms = 100, t.has[0] = true, t.fx = 0, t.ease = EVEN;
    expect(!poseOf(t, 100, 0).shown, "before its time it is not there");
    expect(poseOf(t, 200, 0).x == 0.f && poseOf(t, 250, 0).x == 50.f && poseOf(t, 300, 0).x == 100.f && poseOf(t, 9000, 0).x == 100.f, "from where it comes to where it stays");
    expect(poseOf(t, 250, 0).y == 50.f, "what has no way of its own stands still");
    t.early = true;
    expect(poseOf(t, 0, 0).shown && poseOf(t, 0, 0).x == 0.f, "early: it stands at its beginning");
    t.until = 400;
    expect(poseOf(t, 399, 0).shown && !poseOf(t, 400, 0).shown, "and goes at its end");
    t = {}, t.x = 7, t.at = 100;
    expect(!poseOf(t, 99, 0).shown && poseOf(t, 100, 0).shown && poseOf(t, 100, 0).x == 7.f, "without a length it is simply there");
    Scene s;
    t.at = 300, t.ms = 200, s.things.push_back(t), t.at = 0, t.ms = 0, t.flip = 400, s.things.push_back(t);
    expect(s.length() == 660.f, "the last movement ends the scene");
}
void everything() {
    static const char* const signs[] = {"heart", "diamonds", "spade", "club", "seven", "bar", "cherry", "bell", "gem", "star", "coin", "palm", "sun", "crown", "trophy", "gift", "ticket", "arrows", "cards", "wheel", "reels", "nobody"};
    for (int kind = 0; kind < kKinds; ++kind)
        for (const float size : {0.f, 3.f, 90.f, 700.f}) {
            Scene s;
            for (const char* name : signs) {
                Thing t;
                t.kind = kind, t.x = 300, t.y = 300, t.w = size, t.h = size * 0.7f, t.r = size / 2, t.x2 = 900, t.y2 = 10, t.name = name, t.text = "25", t.rank = 5, t.suit = 2, t.value = 3, t.count = 3, t.inner = size / 4;
                t.a1 = 270, t.at = 100, t.ms = 900, t.flip = 500, t.to = 0x102030FFu, t.has[0] = t.has[2] = t.has[3] = t.has[4] = true, t.fturn = 500, t.fscale = 0, t.falpha = 0, t.pulse = 700, t.ball = 20, t.fball = 900;
                if (kind == WHEEL) for (int i = 0; i < 37; ++i) t.parts.push_back({std::to_string(i), 0xB3202FFFu});
                if (kind == REEL) for (const char* n : signs) t.parts.push_back({n, 0});
                s.things.push_back(t);
            }
            for (int ms = 0; ms <= 1200; ms += 60) {
                draw(s, static_cast<float>(ms));
                expect(!g.broken && !g.wide, "kind " + std::to_string(kind) + ", size " + std::to_string(static_cast<int>(size)) + ", after " + std::to_string(ms) + " ms: " + std::to_string(g.broken) + " broken, " + std::to_string(g.wide) + " with too many corners");
            }
        }
    Scene bare;                                      // nothing given at all
    for (int kind = 0; kind < kKinds; ++kind) { Thing t; t.kind = kind, bare.things.push_back(t); }
    draw(bare, 0);
    expect(!g.broken && !g.wide, "things without any field");
}
void aCard() {
    Scene s;
    Thing t;
    t.kind = CARD, t.x = 700, t.y = 300, t.w = 100, t.rank = 12, t.suit = 1;
    s.things = {t};
    draw(s, 0);
    expect(said("Q"), "a queen says so");
    s.things[0].down = true;
    draw(s, 0);
    expect(!said("Q"), "face down it does not");
    s.things[0].down = false, s.things[0].flip = 500, s.things[0].early = true;
    draw(s, 100);
    expect(!said("Q"), "nor before it is turned");
    draw(s, 1500);
    expect(said("Q"), "then it does");
}
void aNumber() {
    Scene s;
    Thing t;
    t.kind = TEXT, t.x = 700, t.y = 300, t.size = 40, t.value = 1500, t.fvalue = 0, t.rolls = true, t.ms = 1000, t.ease = EVEN;
    s.things = {t};
    draw(s, 500);
    expect(!said("$1,500") && !g.words.empty(), "a sum is on its way");
    draw(s, 1000);
    expect(said("$1,500"), "and arrives");
}
void howMuch() {                                     // a full table and a great win at once
    Scene s;
    for (int i = 0; i < 40; ++i) { Thing t; t.kind = CARD, t.x = 30.f * static_cast<float>(i), t.y = 300, t.w = 90, t.rank = 10, t.suit = 1 + i % 4; s.things.push_back(t); }
    { Thing t; t.kind = BURST, t.x = 700, t.y = 300, t.r = 300, t.count = 80, t.ms = 2600; s.things.push_back(t); }
    int most = 0;
    for (int ms = 0; ms < 2600; ms += 100) draw(s, static_cast<float>(ms)), most = std::max(most, g.pieces);
    expect(most < 9000, "a full stage has " + std::to_string(most) + " pieces, a picture holds 16384");
}
}  // namespace

int main() {
    theWay(), everything(), aCard(), aNumber(), howMuch();
    std::printf("scenedrawtest: %d checks, %d failed\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
