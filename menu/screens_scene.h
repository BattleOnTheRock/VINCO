// The stage of the look "hall" (screens_core.h): what a mod draws there, as a list of things in pixels of a stage of 1520 x 720, and how each
// of them moves. A mod says once where a thing ends up, from where it comes, when and how long; the menu moves it with every picture. So a
// wheel turns smoothly although the mod is asked once a second. The clock of the stage begins anew when the mod gives another `clock`.
//
// No Windows, no game: tests/scenedrawtest.cpp runs it, tools/screens_preview.cpp draws it at any moment.
#pragma once
#include "notes_core.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace vhhall {
constexpr float kWide = 1520.f, kTall = 720.f;
constexpr size_t kThings = 700, kParts = 64, kPoints = 16;  // points: numbers of a shape, two for each corner
using Picture = std::function<bool(const std::string& what, float x, float y, float w, float h)>;  // draws a picture there; false: there is none

enum Kind { BOX, RING, DISC, WEDGE, LINE, TEXT, GLOW, CARD, CHIP, WHEEL, REEL, SIGN, DICE, PERSON, BURST, IMAGE, SHAPE, kKinds };
inline int kindOf(const std::string& word) {
    static const char* const kWords[kKinds] = {"box", "ring", "disc", "wedge", "line", "text", "glow", "card", "chip", "wheel", "reel", "sign", "dice", "person", "burst", "image", "shape"};
    for (int i = 0; i < kKinds; ++i) if (word == kWords[i]) return i;
    return -1;
}
enum Ease { SLOWING, EVEN, IN_OUT, BOUNCE };
inline int easeOf(const std::string& word) { return word == "even" ? EVEN : word == "both" ? IN_OUT : word == "bounce" ? BOUNCE : SLOWING; }
inline float eased(int how, float t) {
    t = std::clamp(t, 0.f, 1.f);
    if (how == EVEN) return t;
    if (how == IN_OUT) return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f;
    if (how == BOUNCE) { const float u = t - 1.f; return 1.f + 2.70158f * u * u * u + 1.70158f * u * u; }  // a little too far, and back
    return 1.f - std::pow(1.f - t, 3.f);
}

struct Part { std::string text; uint32_t colour = 0; };  // of a wheel: a field; of a reel: a sign
struct Thing {
    int kind = BOX;
    float x = 0, y = 0, w = 0, h = 0, r = 0;       // box, ring, reel: the corner at the left and top; everything else: its middle
    float x2 = 0, y2 = 0, thick = 2.f, size = 24.f;
    float turn = 0, a0 = 0, a1 = 360.f, inner = 0;  // degrees, clockwise from the top
    uint32_t colour = 0xFFFFFFFFu, to = 0;          // to: a second colour, 0: none
    float alpha = 1.f;
    int align = 0, rank = 0, suit = 0, count = 1, value = 0, seed = 1;
    bool down = false, raw = false;
    std::string text, name;
    std::vector<Part> parts;
    std::vector<float> points;                       // of a shape: x, y of each corner, one after the other, bent outwards everywhere
    // how it moves
    float at = 0, ms = 0, until = -1.f, flip = -1.f;  // until: it is gone from then on; flip: a card turns face up
    int ease = SLOWING;
    bool early = false;                              // it stands at its beginning before it moves; else it is not there yet
    bool has[5] = {};                                // which of these the way begins with
    float fx = 0, fy = 0, fturn = 0, fscale = 1.f, falpha = 1.f;
    float pulse = 0;                                 // ms: it breathes, for as long as it is there
    bool rolls = false;                              // a text that counts from FVALUE to VALUE
    int fvalue = 0;
    float ball = -1.f, fball = 0;                    // of a wheel: where the ball lies, and where it began, degrees; below 0: none
};
struct Scene {
    bool there = false;
    int clock = 0;
    float deckW = 0, deckH = 0;                      // above 0: no hall but a card of glass over the game, this is the room on it
    int deckTone = 0;                               // vhnote::Tone: the point before what stands at the right of its head
    bool deck() const { return deckW > 0.f; }
    std::vector<Thing> things;
    float length() const {  // ms until everything stands
        float last = 0;
        for (const Thing& t : things) last = std::max(last, std::max(t.at + t.ms, t.flip >= 0 ? t.flip + 260.f : 0.f));
        return last;
    }
};

struct Pose { bool shown = true; float x, y, turn, scale, alpha, along; };
inline Pose poseOf(const Thing& t, float ms, uint64_t now) {
    Pose p{true, t.x, t.y, t.turn, 1.f, t.alpha, 1.f};
    if (t.until >= 0 && ms >= t.until) return p.shown = false, p;
    if (ms < t.at && !t.early) return p.shown = false, p;
    p.along = t.ms > 0 ? eased(t.ease, (ms - t.at) / t.ms) : ms < t.at ? 0.f : 1.f;
    const auto mix = [&p](float a, float b) { return a + (b - a) * p.along; };
    if (t.has[0]) p.x = mix(t.fx, t.x);
    if (t.has[1]) p.y = mix(t.fy, t.y);
    if (t.has[2]) p.turn = mix(t.fturn, t.turn);
    if (t.has[3]) p.scale = std::max(0.f, mix(t.fscale, 1.f));
    if (t.has[4]) p.alpha = std::clamp(mix(t.falpha, t.alpha), 0.f, 1.f);
    if (t.pulse > 0) {
        const float s = 0.5f + 0.5f * std::sin(static_cast<float>(static_cast<double>(now % 3600000ull) / t.pulse * 6.2831853));
        p.alpha *= 0.55f + 0.45f * s;
    }
    return p;
}
inline std::string money(int v) {
    std::string s = std::to_string(std::abs(v));
    for (int at = static_cast<int>(s.size()) - 3; at > 0; at -= 3) s.insert(static_cast<size_t>(at), ",");
    return (v < 0 ? "-$" : "$") + s;
}
inline uint32_t faded(uint32_t rgba, float alpha) { return (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(std::lround(static_cast<float>(rgba & 0xFFu) * std::clamp(alpha, 0.f, 1.f))); }
inline uint32_t shade(uint32_t rgba, float by) {  // by below 1: darker, above: lighter
    uint32_t out = rgba & 0xFFu;
    for (const int s : {24, 16, 8}) {
        const float v = static_cast<float>((rgba >> s) & 0xFF);
        out |= static_cast<uint32_t>(std::clamp(by <= 1.f ? v * by : v + (255.f - v) * (by - 1.f), 0.f, 255.f)) << s;
    }
    return out;
}

// Draws things of a stage whose left top corner lies at OX, OY of the 1920 x 1080 layout.
class Artist {
public:
    Artist(const vhlaunchui::Canvas& c, float ox, float oy, Picture picture = nullptr) : c_(c), ox_(ox), oy_(oy), picture_(std::move(picture)) {}

    void draw(const Scene& s, float ms, uint64_t now) {
        now_ = now, ms_ = ms;
        for (const Thing& t : s.things) {
            const Pose p = poseOf(t, ms, now);
            if (p.shown && p.alpha > 0.004f && p.scale > 0.004f) one(t, p);
        }
    }
    void stroke(float x1, float y1, float x2, float y2, float thick, uint32_t k) const { line(x1, y1, x2, y2, thick, k); }
    void sign(const std::string& name, float cx, float cy, float r, uint32_t k) const {
        if (r < 0.5f) return;
        const float a = static_cast<float>(k & 0xFF) / 255.f;
        const auto col = [a](uint32_t rgb) { return faded((rgb << 8) | 0xFFu, a); };
        const uint32_t dark = col(0x10181C);
        if (name == "heart" || name == "diamonds" || name == "spade" || name == "club") return suit(name == "spade" ? 1 : name == "heart" ? 2 : name == "diamonds" ? 3 : 4, cx, cy, r, k);
        if (name == "seven") {
            const auto stroke = [&](float th, uint32_t c, float o) { line(cx - r * .62f, cy - r * .62f + o, cx + r * .60f, cy - r * .62f + o, th, c), line(cx + r * .58f, cy - r * .60f + o, cx - r * .16f, cy + r * .78f + o, th, c); };
            stroke(r * .54f, col(0x5C0F16), r * .06f), stroke(r * .44f, col(0xF7C948), 0), stroke(r * .30f, col(0xE5383B), 0);
        } else if (name == "bar") {
            box(cx - r * .95f, cy - r * .42f, r * 1.9f, r * .84f, r * .16f, col(0xF7C948)), box(cx - r * .87f, cy - r * .34f, r * 1.74f, r * .68f, r * .12f, col(0x1B2733));
            text("BAR", cx, cy, r * .58f, col(0xF6F2E6), 1);
        } else if (name == "cherry") {
            line(cx - r * .38f, cy + r * .3f, cx + r * .2f, cy - r * .75f, r * .09f, col(0x4C9A52)), line(cx + r * .42f, cy + r * .4f, cx + r * .2f, cy - r * .75f, r * .09f, col(0x4C9A52));
            ellipse(cx + r * .5f, cy - r * .66f, r * .32f, r * .15f, col(0x5FBF66));
            for (const float d : {-1.f, 1.f}) { const float x = cx + d * r * .42f, y = cy + r * (d < 0 ? .42f : .5f); disc(x, y, r * .40f, col(0xA9152B)), disc(x - r * .03f, y - r * .04f, r * .34f, col(0xE02E45)), disc(x - r * .13f, y - r * .15f, r * .09f, col(0xFFC2CA)); }
        } else if (name == "bell") {
            disc(cx, cy + r * .62f, r * .17f, col(0xA86A12));
            sector(cx, cy - r * .02f, 0, r * .60f, 270, 450, col(0xF7C948));
            quad(cx - r * .60f, cy - r * .04f, cx + r * .60f, cy - r * .04f, cx + r * .80f, cy + r * .5f, cx - r * .80f, cy + r * .5f, col(0xF7C948));
            box(cx - r * .88f, cy + r * .42f, r * 1.76f, r * .18f, r * .09f, col(0xD9982A)), disc(cx, cy - r * .66f, r * .13f, col(0xD9982A));
            ellipse(cx - r * .26f, cy - r * .12f, r * .09f, r * .26f, col(0xFFF0B8));
        } else if (name == "gem") {
            const float top = cy - r * .55f, mid = cy - r * .14f, low = cy + r * .8f;
            quad(cx - r * .55f, top, cx + r * .55f, top, cx + r * .92f, mid, cx - r * .92f, mid, col(0x9BE7FF));
            tri(cx - r * .92f, mid, cx - r * .36f, mid, cx, low, col(0x2C9BE8)), tri(cx - r * .36f, mid, cx + r * .36f, mid, cx, low, col(0x5CC8FF)), tri(cx + r * .36f, mid, cx + r * .92f, mid, cx, low, col(0x1F78C8));
            tri(cx - r * .55f, top, cx - r * .92f, mid, cx - r * .36f, mid, col(0x6FD2FF)), tri(cx + r * .55f, top, cx + r * .92f, mid, cx + r * .36f, mid, col(0x4DB6F2)), tri(cx, top, cx - r * .36f, mid, cx + r * .36f, mid, col(0xE2F9FF));
        } else if (name == "star") {
            star(cx, cy + r * .04f, r * .95f, col(0xB9781A)), star(cx, cy, r * .84f, col(0xFFD25A));
        } else if (name == "coin") {
            disc(cx, cy, r * .88f, col(0xB9781A)), disc(cx, cy, r * .78f, col(0xFFD25A)), ringAt(cx, cy, r * .62f, r * .06f, col(0xD9982A)), text("$", cx, cy, r * 1.0f, col(0x9A5F0E), 1);
        } else if (name == "palm") {
            disc(cx, cy, r * .92f, col(0xFF7A59)), sector(cx, cy, 0, r * .92f, 90, 270, col(0x7B2D8B));
            line(cx + r * .02f, cy + r * .74f, cx - r * .08f, cy - r * .18f, r * .13f, col(0x2B1B3D));
            for (const float d : {-1.f, 1.f}) for (const float up : {.02f, .34f, .56f}) { const float x = cx - r * .08f, y = cy - r * .2f; line(x, y, x + d * r * (.66f - up * .45f), y + r * (.24f - up), r * .12f, col(0x2B1B3D)); }
        } else if (name == "sun") {
            for (int i = 0; i < 12; ++i) { const float g = static_cast<float>(i) * 30.f; const auto [ax, ay] = way(g, r * .66f); const auto [bx, by] = way(g, r * .94f); line(cx + ax, cy + ay, cx + bx, cy + by, r * .11f, col(0xFFB13D)); }
            disc(cx, cy, r * .56f, col(0xFFD25A));
        } else if (name == "crown") {
            quad(cx - r * .72f, cy + r * .5f, cx - r * .86f, cy - r * .38f, cx - r * .28f, cy + r * .1f, cx + r * .1f, cy + r * .5f, col(0xF7C948)), quad(cx + r * .72f, cy + r * .5f, cx + r * .86f, cy - r * .38f, cx + r * .28f, cy + r * .1f, cx - r * .1f, cy + r * .5f, col(0xF7C948));
            tri(cx - r * .42f, cy + r * .5f, cx, cy - r * .66f, cx + r * .42f, cy + r * .5f, col(0xFFDB74)), box(cx - r * .74f, cy + r * .44f, r * 1.48f, r * .26f, r * .07f, col(0xD9982A));
            disc(cx - r * .86f, cy - r * .42f, r * .11f, col(0xE5383B)), disc(cx, cy - r * .7f, r * .12f, col(0x5CC8FF)), disc(cx + r * .86f, cy - r * .42f, r * .11f, col(0xE5383B));
        } else if (name == "trophy") {
            ringAt(cx - r * .5f, cy - r * .3f, r * .28f, r * .1f, col(0xD9982A)), ringAt(cx + r * .5f, cy - r * .3f, r * .28f, r * .1f, col(0xD9982A));
            box(cx - r * .52f, cy - r * .74f, r * 1.04f, r * .5f, r * .05f, col(0xFFD25A)), sector(cx, cy - r * .28f, 0, r * .52f, 90, 270, col(0xFFD25A));
            box(cx - r * .09f, cy + r * .16f, r * .18f, r * .36f, 0, col(0xD9982A)), box(cx - r * .46f, cy + r * .5f, r * .92f, r * .24f, r * .06f, col(0xB9781A));
        } else if (name == "gift") {
            box(cx - r * .74f, cy - r * .16f, r * 1.48f, r * .92f, r * .08f, col(0xF08A24)), box(cx - r * .84f, cy - r * .42f, r * 1.68f, r * .34f, r * .07f, col(0xFFB13D));
            box(cx - r * .13f, cy - r * .42f, r * .26f, r * 1.18f, 0, col(0xE5383B)), ringAt(cx - r * .26f, cy - r * .6f, r * .22f, r * .1f, col(0xE5383B)), ringAt(cx + r * .26f, cy - r * .6f, r * .22f, r * .1f, col(0xE5383B));
        } else if (name == "ticket") {
            box(cx - r * .95f, cy - r * .56f, r * 1.9f, r * 1.12f, r * .14f, col(0xFFD25A)), box(cx - r * .8f, cy - r * .42f, r * 1.6f, r * .84f, r * .08f, col(0x7B2D8B));
            star(cx - r * .42f, cy, r * .3f, col(0xFFD25A)), star(cx + r * .42f, cy, r * .3f, col(0xFFD25A)), disc(cx, cy, r * .16f, col(0x4FF0C0));
        } else if (name == "arrows") {
            line(cx - r * .4f, cy + r * .6f, cx - r * .4f, cy - r * .5f, r * .17f, col(0x57E2A5)), tri(cx - r * .82f, cy - r * .28f, cx + r * .02f, cy - r * .28f, cx - r * .4f, cy - r * .84f, col(0x57E2A5));
            line(cx + r * .4f, cy - r * .6f, cx + r * .4f, cy + r * .5f, r * .17f, col(0xFF6574)), tri(cx - r * .02f, cy + r * .28f, cx + r * .82f, cy + r * .28f, cx + r * .4f, cy + r * .84f, col(0xFF6574));
        } else if (name == "cards") {
            tilted(cx - r * .28f, cy + r * .06f, r * .95f, r * 1.32f, -12, r * .1f, col(0xD9DEDF)), tilted(cx + r * .28f, cy, r * .95f, r * 1.32f, 10, r * .1f, col(0xFAFAF5)), suit(1, cx + r * .28f, cy, r * .30f, dark);
        } else if (name == "wheel") {
            for (int i = 0; i < 12; ++i) sector(cx, cy, 0, r * .92f, static_cast<float>(i) * 30.f, static_cast<float>(i) * 30.f + 30.5f, col(i % 2 ? 0xD7263D : 0x1C262E));
            ringAt(cx, cy, r * .92f, r * .12f, col(0xD9982A)), disc(cx, cy, r * .36f, col(0x7A4A1E)), disc(cx, cy, r * .16f, col(0xFFD25A));
        } else if (name == "reels") {
            box(cx - r * .96f, cy - r * .62f, r * 1.92f, r * 1.24f, r * .16f, col(0xF7C948));
            for (int i = -1; i < 2; ++i) box(cx + static_cast<float>(i) * r * .6f - r * .26f, cy - r * .46f, r * .52f, r * .92f, r * .06f, col(0xFAFAF5)), sign("seven", cx + static_cast<float>(i) * r * .6f, cy, r * .3f, k);
        } else {
            disc(cx, cy, r * .6f, k);
        }
    }

private:
    static std::pair<float, float> way(float deg, float r) { const float a = (deg - 90.f) * 0.01745329f; return {std::cos(a) * r, std::sin(a) * r}; }
    float X(float x) const { return (ox_ + x) / vhnote::kW; }
    float Y(float y) const { return (oy_ + y) / vhnote::kH; }
    void poly(const float* xy, int n, uint32_t k) const {
        if (!c_.poly || !(k & 0xFF)) return;
        float p[2 * 72];
        for (int i = 0; i < n && i < 72; ++i) p[2 * i] = X(xy[2 * i]), p[2 * i + 1] = Y(xy[2 * i + 1]);
        c_.poly(p, std::min(n, 72), k);
    }
    void quad(float a, float b, float c, float d, float e, float f, float g, float h, uint32_t k) const { const float p[8] = {a, b, c, d, e, f, g, h}; poly(p, 4, k); }
    void tri(float a, float b, float c, float d, float e, float f, uint32_t k) const { const float p[6] = {a, b, c, d, e, f}; poly(p, 3, k); }
    void box(float x, float y, float w, float h, float r, uint32_t k, uint32_t to = 0) const {
        if (w <= 0 || h <= 0) return;
        r = std::min(r, std::min(w, h) / 2);
        if (to) vhlaunchui::roundedBlend(c_, X(x), Y(y), w / vhnote::kW, h / vhnote::kH, r / vhnote::kH, k, to);
        else vhlaunchui::rounded(c_, X(x), Y(y), w / vhnote::kW, h / vhnote::kH, r / vhnote::kH, k);
    }
    void line(float x1, float y1, float x2, float y2, float thick, uint32_t k) const {
        const float dx = x2 - x1, dy = y2 - y1, l = std::max(0.001f, std::sqrt(dx * dx + dy * dy)), nx = -dy / l * thick / 2, ny = dx / l * thick / 2;
        quad(x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, k);
        if (thick > 5.f && (k & 0xFF) == 0xFF) disc(x1, y1, thick / 2, k), disc(x2, y2, thick / 2, k);
    }
    void ellipse(float cx, float cy, float rx, float ry, uint32_t k) const {
        const int n = std::clamp(static_cast<int>(std::max(rx, ry) * 0.5f) + 12, 14, 64);
        float p[2 * 72];
        for (int i = 0; i < n; ++i) { const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(n); p[2 * i] = cx + std::cos(a) * rx, p[2 * i + 1] = cy + std::sin(a) * ry; }
        poly(p, n, k);
    }
    void disc(float cx, float cy, float r, uint32_t k) const { ellipse(cx, cy, r, r, k); }
    void sector(float cx, float cy, float r0, float r1, float a0, float a1, uint32_t k) const {  // a piece of a ring as one shape: no seams
        if (a1 - a0 > 200.f) { const float m = (a0 + a1) / 2; return sector(cx, cy, r0, r1, a0, m, k), sector(cx, cy, r0, r1, m, a1, k); }
        const int n = std::clamp(static_cast<int>((a1 - a0) / 7.f) + 1, 1, 28);
        float p[2 * 60];
        int c = 0;
        const auto put = [&](float deg, float r) { const auto [x, y] = way(deg, r); p[2 * c] = cx + x, p[2 * c + 1] = cy + y, ++c; };
        for (int i = 0; i <= n; ++i) put(a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(n), r1);
        if (r0 < 0.5f) put(0, 0);
        else for (int i = n; i >= 0; --i) put(a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(n), r0);
        poly(p, c, k);
    }
    void ringAt(float cx, float cy, float r, float thick, uint32_t k) const { sector(cx, cy, r - thick / 2, r + thick / 2, 0, 360, k); }
    void star(float cx, float cy, float r, uint32_t k) const {
        float p[20];
        for (int i = 0; i < 10; ++i) { const auto [x, y] = way(36.f * static_cast<float>(i), i % 2 ? r * .42f : r); p[2 * i] = cx + x, p[2 * i + 1] = cy + y; }
        poly(p, 10, k);
    }
    void text(const std::string& s, float x, float yMid, float size, uint32_t k, int align, float width = 0) const {
        if (!s.empty() && (k & 0xFF)) vhlaunchui::label(c_, s.c_str(), X(x), Y(yMid), size / vhnote::kH, k, align, width / vhnote::kW);
    }
    // A box that is turned: its corners are cut, which at the size of a card looks round.
    void tilted(float cx, float cy, float w, float h, float deg, float cut, uint32_t k) const {
        const float a = deg * 0.01745329f, c = std::cos(a), s = std::sin(a), x = w / 2, y = h / 2, m = cut * .3f;
        const float q[24] = {-x + cut, -y, x - cut, -y, x - m, -y + m, x, -y + cut, x, y - cut, x - m, y - m, x - cut, y, -x + cut, y, -x + m, y - m, -x, y - cut, -x, -y + cut, -x + m, -y + m};
        float p[24];
        for (int i = 0; i < 12; ++i) p[2 * i] = cx + q[2 * i] * c - q[2 * i + 1] * s, p[2 * i + 1] = cy + q[2 * i] * s + q[2 * i + 1] * c;
        poly(p, 12, k);
    }
    void suit(int which, float cx, float cy, float r, uint32_t k) const {
        if (which == 3) return quad(cx, cy - r, cx + r * .74f, cy, cx, cy + r, cx - r * .74f, cy, k);
        if (which < 3) {  // two round shoulders and a point: 1 the point up, 2 down
            const float d = which == 2 ? 1.f : -1.f, m = which == 2 ? -.34f : .22f;
            float p[2 * 24];
            int c = 0;
            const auto put = [&](float x, float y) { p[2 * c] = cx + x * r, p[2 * c + 1] = cy + y * r, ++c; };
            for (int i = 0; i <= 9; ++i) { const float a = (200.f - 22.f * static_cast<float>(i)) * 0.01745329f; put(-.45f + std::cos(a) * .47f, m - d * std::sin(a) * .47f); }
            for (int i = 0; i <= 9; ++i) { const float a = (178.f - 22.f * static_cast<float>(i)) * 0.01745329f; put(.45f + std::cos(a) * .47f, m - d * std::sin(a) * .47f); }
            put(0, which == 2 ? .95f : -.98f);
            poly(p, c, k);
            if (which == 2) return;
        } else {
            disc(cx, cy - r * .48f, r * .43f, k), disc(cx - r * .48f, cy + r * .18f, r * .43f, k), disc(cx + r * .48f, cy + r * .18f, r * .43f, k), disc(cx, cy, r * .3f, k);
        }
        tri(cx, cy + r * .1f, cx + r * .36f, cy + r * .95f, cx - r * .36f, cy + r * .95f, k);
    }
    void card(const Thing& t, const Pose& p) const {
        const float w = (t.w > 0 ? t.w : 96.f) * p.scale, h = w * 1.42f;
        float flat = 1.f;
        bool down = t.down;
        if (t.flip >= 0) {
            const float f = std::clamp((ms_ - t.flip) / 260.f, 0.f, 1.f);
            down = f < 0.5f, flat = std::max(0.04f, std::fabs(1.f - 2.f * f));
        }
        const float cut = w * .09f, fw = w * flat;
        const auto k = [&p](uint32_t rgb) { return faded((rgb << 8) | 0xFFu, p.alpha); };
        tilted(p.x + 2.f, p.y + w * .05f, fw + 2.f, h, p.turn, cut, faded(0x00000055u, p.alpha));
        tilted(p.x, p.y, fw, h, p.turn, cut, k(down ? 0xF2F4F2 : 0xFBFAF5));
        const float a = p.turn * 0.01745329f, c = std::cos(a), s = std::sin(a);
        const auto at = [&](float x, float y) { return std::pair<float, float>{p.x + x * flat * c - y * s, p.y + x * flat * s + y * c}; };
        if (down) {
            const uint32_t back = t.to ? faded(t.to, p.alpha) : k(0x0F5A52);
            tilted(p.x, p.y, fw * .88f, h * .92f, p.turn, cut * .7f, back);
            if (flat > .6f) for (int i = -2; i < 3; ++i) for (int j = -1; j < 2; ++j) { const auto [x, y] = at(static_cast<float>(j) * w * .25f, static_cast<float>(i) * h * .16f); suit(3, x, y, w * .075f, faded(0xFFFFFF55u, p.alpha)); }
            return;
        }
        if (flat < .35f) return;
        static const char* const kNames[] = {"", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
        const int rank = std::clamp(t.rank, 1, 13), su = std::clamp(t.suit, 1, 4);
        const uint32_t ink = k(su == 2 || su == 3 ? 0xCC2036 : 0x151B20);
        const auto [nx, ny] = at(-w * .33f, -h * .38f);
        text(kNames[rank], nx, ny, w * (rank == 10 ? .25f : .30f), ink, 1);
        const auto [sx, sy] = at(-w * .33f, -h * .22f);
        suit(su, sx, sy, w * .095f, ink);
        const auto [mx, my] = at(w * .06f, h * .10f);
        if (rank > 10) {
            tilted(mx, my, w * .56f * flat, h * .56f, p.turn, cut * .6f, faded(ink, .12f)), sign("crown", mx, my - w * .20f, w * .15f, k(0xFFFFFF)), suit(su, mx, my + w * .12f, w * .19f, ink);
        } else {
            suit(su, mx, my, w * (rank == 1 ? .33f : .25f), ink);
        }
    }
    void chip(const Thing& t, const Pose& p) const {
        const float r = (t.r > 0 ? t.r : 26.f) * p.scale;
        const int n = std::clamp(t.count, 1, 12);
        const uint32_t main = faded(t.colour, p.alpha), pale = faded(0xF4F6F2FFu, p.alpha), low = faded(shade(t.colour | 0xFFu, .55f), p.alpha);
        ellipse(p.x + r * .08f, p.y + r * .22f, r * 1.06f, r * .98f, faded(0x00000050u, p.alpha));
        for (int i = 0; i < n; ++i) {
            const float y = p.y - static_cast<float>(i) * r * .20f;
            disc(p.x, y + r * .13f, r, low);
            if (i + 1 < n) { disc(p.x, y, r, main); continue; }
            disc(p.x, y, r, main);
            for (int s = 0; s < 6; ++s) sector(p.x, y, r * .76f, r * .99f, static_cast<float>(s) * 60.f - 12.f + p.turn, static_cast<float>(s) * 60.f + 12.f + p.turn, pale);
            ringAt(p.x, y, r * .66f, r * .06f, pale), disc(p.x, y, r * .60f, faded(shade(t.colour | 0xFFu, .82f), p.alpha));
            if (!t.text.empty()) text(t.text, p.x, y, r * (t.text.size() > 3 ? .46f : .58f), pale, 1);
        }
    }
    void wheel(const Thing& t, const Pose& p) const {
        const float r = t.r * p.scale;
        const int n = static_cast<int>(t.parts.size());
        if (n < 2) return;
        const float each = 360.f / static_cast<float>(n), inner = t.inner > 0 ? t.inner * p.scale : r * .3f;
        const auto k = [&p](uint32_t rgb) { return faded((rgb << 8) | 0xFFu, p.alpha); };
        disc(p.x + r * .03f, p.y + r * .06f, r * 1.13f, faded(0x00000066u, p.alpha));
        disc(p.x, p.y, r * 1.12f, k(0x3A2212)), disc(p.x, p.y, r * 1.09f, k(0x7A4A1E)), disc(p.x, p.y, r * 1.02f, k(0xD9A441)), disc(p.x, p.y, r, k(0x14100C));
        for (int i = 0; i < n; ++i) sector(p.x, p.y, inner, r * .985f, p.turn + (static_cast<float>(i) - .5f) * each, p.turn + (static_cast<float>(i) + .5f) * each + .15f, faded(t.parts[static_cast<size_t>(i)].colour, p.alpha));
        for (int i = 0; i < n; ++i) {
            const float a = p.turn + (static_cast<float>(i) - .5f) * each;
            const auto [ax, ay] = way(a, inner);
            const auto [bx, by] = way(a, r * .985f);
            line(p.x + ax, p.y + ay, p.x + bx, p.y + by, 1.6f, k(0xD9A441));
            const auto [tx, ty] = way(p.turn + static_cast<float>(i) * each, n > 24 ? r * .88f : r * .74f);
            text(t.raw ? t.parts[static_cast<size_t>(i)].text : vhnote::say(t.parts[static_cast<size_t>(i)].text), p.x + tx, p.y + ty, t.size * p.scale, k(0xFFFFFF), 1);
        }
        if (n > 24) ringAt(p.x, p.y, r * .77f, 2.f, k(0xD9A441));
        disc(p.x, p.y, inner, k(0x5B3414)), disc(p.x, p.y, inner * .94f, k(0x8A5A2B)), disc(p.x, p.y, inner * .62f, k(0x6B4119));
        for (int i = 0; i < 4; ++i) { const auto [x, y] = way(p.turn + 45.f + static_cast<float>(i) * 90.f, inner * .74f); line(p.x, p.y, p.x + x, p.y + y, inner * .10f, k(0xE8BE62)), disc(p.x + x, p.y + y, inner * .10f, k(0xFFE1A0)); }
        disc(p.x, p.y, inner * .30f, k(0xE8BE62)), disc(p.x - inner * .06f, p.y - inner * .06f, inner * .17f, k(0xFFF0C4));
        if (t.ball >= 0) {  // it runs on the rim, and falls into its field near the end
            const float a = t.fball + (t.ball - t.fball) * p.along, fall = std::clamp((p.along - .82f) / .18f, 0.f, 1.f), hop = std::fabs(std::sin(fall * 9.42f)) * (1.f - fall) * r * .05f;
            const auto [x, y] = way(a, r * (1.03f - .37f * fall) + hop);
            disc(p.x + x + 2.f, p.y + y + 3.f, r * .042f, k(0x101010)), disc(p.x + x, p.y + y, r * .042f, k(0xF7F7F2)), disc(p.x + x - r * .012f, p.y + y - r * .012f, r * .014f, k(0xFFFFFF));
        }
    }
    // The strip runs down behind a window. What stands out above and below is covered in the colour of the machine (TO), so nothing has to be cut.
    void reel(const Thing& t, const Pose& p) const {
        const int n = static_cast<int>(t.parts.size());
        if (n < 3) return;
        const float cell = t.h / static_cast<float>(std::max(1, t.count));
        const float at = static_cast<float>(t.fvalue) + static_cast<float>(t.value - t.fvalue) * p.along;  // which part of the strip stands in the middle
        const uint32_t cover = t.to ? t.to : 0x10181CFFu;
        box(t.x, t.y, t.w, t.h, 0, faded(0xF6F3EAFFu, p.alpha), faded(0xD8D3C6FFu, p.alpha));
        const float whole = std::floor(at), rest = at - whole;
        const int reach = t.count / 2 + 1;
        for (int i = -reach; i <= reach; ++i) {
            const float y = t.y + t.h / 2 + (static_cast<float>(i) + rest) * cell;
            if (y < t.y - cell * .5f || y > t.y + t.h + cell * .5f) continue;
            const int which = ((static_cast<int>(whole) - i) % n + n) % n;
            sign(t.parts[static_cast<size_t>(which)].text, t.x + t.w / 2, y, std::min(cell, t.w) * .38f, faded(0xFFFFFFFFu, p.alpha));
        }
        box(t.x, t.y, t.w, t.h * .22f, 0, 0x000000A0u, 0x00000001u), box(t.x, t.y + t.h * .78f, t.w, t.h * .22f, 0, 0x00000001u, 0x000000A0u);
        box(t.x - 1.f, t.y - cell, t.w + 2.f, cell, 0, cover), box(t.x - 1.f, t.y + t.h, t.w + 2.f, cell, 0, cover);
    }
    void dice(const Thing& t, const Pose& p) const {
        const float w = (t.w > 0 ? t.w : 90.f) * p.scale;
        const bool rolls = t.ms > 0 && p.along < .97f && ms_ >= t.at;
        const int value = rolls ? static_cast<int>(static_cast<uint32_t>(ms_ / 70.f) * 7u + static_cast<uint32_t>(t.seed)) % 6 + 1 : std::clamp(t.value, 1, 6);
        const float turn = p.turn, a = turn * 0.01745329f, c = std::cos(a), s = std::sin(a);
        tilted(p.x + 4.f, p.y + w * .09f, w, w, turn, w * .16f, faded(0x00000055u, p.alpha)), tilted(p.x, p.y, w, w, turn, w * .16f, faded(shade(t.colour, .8f), p.alpha)), tilted(p.x, p.y - w * .02f, w * .94f, w * .94f, turn, w * .16f, faded(t.colour, p.alpha));
        const uint32_t ink = faded(t.to ? t.to : 0x151B20FFu, p.alpha);
        const auto dot = [&](float x, float y) { disc(p.x + (x * c - y * s) * w * .27f, p.y + (x * s + y * c) * w * .27f, w * .085f, ink); };
        if (value % 2) dot(0, 0);
        if (value > 1) dot(-1, -1), dot(1, 1);
        if (value > 3) dot(1, -1), dot(-1, 1);
        if (value == 6) dot(-1, 0), dot(1, 0);
    }
    // Somebody at the table, seen from the front, down to the chest. COLOUR: what they wear, TO: the skin, SUIT: 1 a dealer with a bow tie.
    void person(const Thing& t, const Pose& p) const {
        const float r = t.r * p.scale;
        const uint32_t skin = faded(t.to ? t.to : 0xC98F6BFFu, p.alpha), cloth = faded(t.colour, p.alpha), hair = faded((t.seed % 4 == 0 ? 0x1A1512u : t.seed % 4 == 1 ? 0x4A2E1Au : t.seed % 4 == 2 ? 0x9A6B34u : 0x2C2A33u) << 8 | 0xFFu, p.alpha);
        const float hy = p.y - r * .62f;
        if (t.seed % 2) box(p.x - r * .44f, hy - r * .34f, r * .88f, r * 1.02f, r * .34f, hair);  // long hair lies behind
        box(p.x - r * .16f, hy + r * .2f, r * .32f, r * .5f, r * .1f, shade(skin, .82f));
        const float q[12] = {p.x - r * .95f, p.y + r, p.x - r * .86f, p.y + r * .22f, p.x - r * .42f, p.y - r * .06f, p.x + r * .42f, p.y - r * .06f, p.x + r * .86f, p.y + r * .22f, p.x + r * .95f, p.y + r};
        if (t.suit == 1) {
            poly(q, 6, faded(0xEDEFEAFFu, p.alpha));
            quad(p.x - r * .5f, p.y - r * .04f, p.x - r * .18f, p.y - r * .06f, p.x - r * .02f, p.y + r * .62f, p.x - r * .56f, p.y + r, cloth), quad(p.x + r * .5f, p.y - r * .04f, p.x + r * .18f, p.y - r * .06f, p.x + r * .02f, p.y + r * .62f, p.x + r * .56f, p.y + r, cloth);
            quad(p.x - r * .56f, p.y + r, p.x, p.y + r * .55f, p.x + r * .56f, p.y + r, p.x, p.y + r, cloth);
            tri(p.x, p.y + r * .04f, p.x - r * .22f, p.y - r * .07f, p.x - r * .22f, p.y + r * .15f, faded(0x151B20FFu, p.alpha)), tri(p.x, p.y + r * .04f, p.x + r * .22f, p.y - r * .07f, p.x + r * .22f, p.y + r * .15f, faded(0x151B20FFu, p.alpha));
        } else {
            poly(q, 6, cloth), tri(p.x - r * .2f, p.y - r * .06f, p.x + r * .2f, p.y - r * .06f, p.x, p.y + r * .28f, skin);
        }
        ellipse(p.x, hy, r * .34f, r * .42f, skin);
        sector(p.x, hy - r * .06f, r * .02f, r * .40f, 278, 442, hair);
        for (const float d : {-1.f, 1.f}) disc(p.x + d * r * .13f, hy + r * .02f, r * .035f, faded(0x1A1512FFu, p.alpha));
        line(p.x - r * .08f, hy + r * .22f, p.x + r * .08f, hy + r * .22f, r * .03f, shade(skin, .6f));
    }
    void burst(const Thing& t, const Pose& p) const {  // coins and coloured paper, thrown up and falling
        const float s = (ms_ - t.at) / 1000.f, life = t.ms > 0 ? t.ms / 1000.f : 1.8f;
        if (s < 0 || s > life) return;
        const int n = std::clamp(t.count, 1, 90);
        static constexpr uint32_t kInks[] = {0xFFD25AFFu, 0x4FF0C0FFu, 0xFF6574FFu, 0x5CC8FFFFu, 0xF6F2E6FFu};
        uint32_t dice = static_cast<uint32_t>(t.seed) * 2654435761u + 12345u;
        const auto next = [&dice] { dice = dice * 1664525u + 1013904223u; return static_cast<float>(dice >> 16) / 65535.f; };
        for (int i = 0; i < n; ++i) {
            const float a = (next() - .5f) * 2.6f, v = (.55f + next() * .75f) * t.r * 2.4f, spin = next() * 720.f - 360.f, sz = 5.f + next() * 7.f;
            const float x = p.x + std::sin(a) * v * s, y = p.y - std::cos(a) * v * s + t.r * 1.9f * s * s, fade = std::clamp((life - s) * 2.f, 0.f, 1.f) * p.alpha;
            const uint32_t ink = faded(kInks[i % 5], fade);
            if (x < 4.f || x > kWide - 4.f || y < 4.f || y > kTall - 4.f) continue;
            if (i % 5 == 0) disc(x, y, sz, ink), disc(x, y, sz * .66f, faded(0xD9982AFFu, fade));
            else tilted(x, y, sz * 1.7f, sz * std::max(.2f, std::fabs(std::cos(s * 6.f + a))), spin * s, 0.5f, ink);
        }
    }
    void one(const Thing& t, const Pose& p) const {
        const uint32_t k = faded(t.colour, p.alpha), to = t.to ? faded(t.to, p.alpha) : 0;
        const float w = t.w * p.scale, h = t.h * p.scale, x = p.x + (t.w - w) / 2, y = p.y + (t.h - h) / 2;
        switch (t.kind) {
            case BOX: return box(x, y, w, h, t.r, k, to);
            case RING: return vhlaunchui::ring(c_, X(x), Y(y), w / vhnote::kW, h / vhnote::kH, t.r / vhnote::kH, t.thick / vhnote::kH, k);
            case DISC: return ellipse(p.x, p.y, w / 2, h / 2, k);
            case WEDGE: return sector(p.x, p.y, t.inner * p.scale, t.r * p.scale, t.a0 + p.turn, t.a1 + p.turn, k);
            case LINE: return line(p.x, p.y, t.x2, t.y2, t.thick, k);
            case TEXT: {
                std::string s = t.rolls ? money(t.fvalue + static_cast<int>(std::lround(static_cast<float>(t.value - t.fvalue) * p.along))) : t.raw ? t.text : vhnote::say(t.text);
                if (t.h > 0) {  // several lines
                    float ly = p.y;
                    for (const auto& l : vhnote::lines(s, t.w, t.size, 8)) text(l, p.x, ly, t.size * p.scale, k, t.align), ly += t.size * 1.36f;
                    return;
                }
                return text(s, p.x, p.y, t.size * p.scale, k, t.align, t.w);
            }
            case GLOW: for (int i = 7; i >= 1; --i) ellipse(p.x, p.y, w / 2 * static_cast<float>(i) / 7.f, h / 2 * static_cast<float>(i) / 7.f, faded(t.colour, p.alpha * .11f)); return;
            case CARD: return card(t, p);
            case CHIP: return chip(t, p);
            case WHEEL: return wheel(t, p);
            case REEL: return reel(t, p);
            case SIGN: return sign(t.name, p.x, p.y, t.r * p.scale, k);
            case DICE: return dice(t, p);
            case PERSON: return person(t, p);
            case BURST: return burst(t, p);
            case IMAGE:  // without its picture, or before it has come: the plain ground of one
                if (w < 1.f || h < 1.f || (!t.name.empty() && picture_ && picture_(t.name, X(x), Y(y), w / vhnote::kW, h / vhnote::kH))) return;
                return box(x, y, w, h, t.r, k, to);
            case SHAPE: {
                if (!c_.poly || t.points.size() < 6) return;
                float q[kPoints];
                const size_t n = std::min(t.points.size() / 2, kPoints / 2);
                for (size_t i = 0; i < n; ++i) q[2 * i] = X(p.x + t.points[2 * i] * p.scale), q[2 * i + 1] = Y(p.y + t.points[2 * i + 1] * p.scale);
                return c_.poly(q, static_cast<int>(n), k);
            }
            default: return;
        }
    }
    const vhlaunchui::Canvas& c_;
    float ox_, oy_, ms_ = 0;
    Picture picture_;
    uint64_t now_ = 0;
};
}  // namespace vhhall
