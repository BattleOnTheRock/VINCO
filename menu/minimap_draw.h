// How the menu's own minimap looks (2026-12-24): one picture from a list of what is there (Scene), in the six looks of the widgets.
// Everything is drawn: ground, water, roads, route, signs. No picture of the game is used, and nothing here asks the game.
// menu/minimap_widget.inc fills the scene in the game, tests/minimaptest.cpp with a made-up town, so the pictures are the real ones.
#pragma once
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "../sdk/vinco/calls.h"
#include "font_widths.h"
#include "minimap_core.h"
#include "minimap_follow.h"
#include "place_icons.h"
#include "shape_core.h"

namespace vhminimap {

enum Look { L_VINCO, L_GAME_DARK, L_GAME_LIGHT, L_CLEAR, L_GLASS, L_PULSE, L_SLATE, L_MODERN, kLooks };  // as the widgets' designs (game_state.inc checks it); Slate is not offered for the map and never asked for

struct Skin {
    uint32_t top, bottom;       // the ground, from the top to the bottom; alpha 0: none
    uint32_t water, casing;     // casing: the dark (or light) edge along every road
    uint32_t road[kClasses];
    uint32_t glow, from, to;    // the route: what shines around it, and its colour from you to the far end
    uint32_t turn;              // the piece round the next turn
    uint32_t rim, rimLow, shade;  // the fine edge at its top and bottom, the shadow outside
    uint32_t text, soft, edge;  // names; edge: what keeps them readable on the roads
    uint32_t accent, cone, north;
    uint32_t plate, plateText;  // the sign of the next turn, the line below
    int font;
};
inline const Skin& skinOf(int look) {
    static const Skin kSkins[] = {
        // VINCO: night blue, the menu's mint
        {0x16202EE8, 0x0C131DEE, 0x123A5AFF, 0x080D14FF, {0x334154FF, 0x4A5C77FF, 0x677D9CFF, 0x90A5C3FF}, 0x7CF0B434, 0x7CF0B4FF, 0x7CF0B4FF, 0xF2FFF8FF, 0xFFFFFF3C, 0xFFFFFF14, 0x00000048,
         0xE8EEF6FF, 0xAEB6C2FF, 0x0C131DE0, 0x7CF0B4FF, 0x7CF0B470, 0x7CF0B4FF, 0x0E1520F0, 0xF2F5F8FF, VINCO_FONT_USUAL},
        // Game dark: the slate of its banners, its cyan
        {0x34303FE8, 0x28252FEE, 0x234F6AFF, 0x1C1A22FF, {0x4E495DFF, 0x6B6680FF, 0x8983A1FF, 0xB3ACCBFF}, 0x35C4E834, 0x35C4E8FF, 0x35C4E8FF, 0xFFFFFFFF, 0xFFFFFF30, 0xFFFFFF14, 0x00000048,
         0xF4F3F8FF, 0xB9B5C6FF, 0x25222CE0, 0x35C4E8FF, 0x35C4E870, 0x35C4E8FF, 0x2B2838F4, 0xFFFFFFFF, VINCO_FONT_USUAL},
        // Game light: paper
        {0xEEEEF3E6, 0xE3E4ECEC, 0xA7D0E8FF, 0xBFC2CEFF, {0xF6F7FAFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFE09AFF}, 0x0E7FA32C, 0x1186ACFF, 0x1186ACFF, 0x0B3E50FF, 0xFFFFFFD0, 0xFFFFFF90, 0x00000030,
         0x2B2838FF, 0x5D5A6CFF, 0xF4F4F8E8, 0x0E7FA3FF, 0x0E7FA36C, 0xD2453FFF, 0xF2F2F6F0, 0x2B2838FF, VINCO_FONT_USUAL},
        // No background: only the lines, each with a shadow
        {0, 0, 0x4FB3E850, 0x0000008C, {0xC3CAD4FF, 0xEAEEF3FF, 0xFFFFFFFF, 0xFFFFFFFF}, 0x00000050, 0x35C4E8FF, 0x35C4E8FF, 0xFFFFFFFF, 0, 0, 0,
         0xFFFFFFFF, 0xDCE2EAFF, 0x000000C8, 0x35C4E8FF, 0x35C4E858, 0x35C4E8FF, 0x000000A0, 0xFFFFFFFF, VINCO_FONT_USUAL},
        // Glass: the game shows through
        {0x0A0E1578, 0x080B1184, 0x3E9BD078, 0x05070B70, {0x76818FFF, 0x9CA8B7FF, 0xBFC9D5FF, 0xE4EAF1FF}, 0x7CF0B440, 0x7CF0B4FF, 0x7CF0B4FF, 0xFFFFFFFF, 0xFFFFFF48, 0xFFFFFF18, 0x00000028,
         0xFFFFFFFF, 0xD3DAE3FF, 0x080B11C8, 0x7CF0B4FF, 0x7CF0B464, 0x7CF0B4FF, 0x080B11B8, 0xF2F5F8FF, VINCO_FONT_USUAL},
        // Pulse: violet glass, pink to orange
        {0x241E3EE8, 0x0C0E1AF0, 0x1B3C6CFF, 0x090A14FF, {0x37305AFF, 0x51477EFF, 0x7466ACFF, 0x9F8EDEFF}, 0xFF3E9A40, 0xFF3E9AFF, 0xFF9A4DFF, 0xFFF1E6FF, 0xFFFFFF60, 0xFFFFFF12, 0x00000050,
         0xF6F2FFFF, 0xB9B3D6FF, 0x120F20E0, 0xFF3E9AFF, 0x8B6BFF80, 0xFF9A4DFF, 0x1A162CF4, 0xFFFFFFFF, VINCO_FONT_NARROW},
        // Modern: night blue with cooler streets, the route and the rim in its cyan
        {0x0F1F2EE8, 0x08131DEE, 0x0D3959FF, 0x060D14FF, {0x244053FF, 0x345A76FF, 0x487B9AFF, 0x65A2C1FF}, 0x2EE6DC34, 0x2EE6DCFF, 0x2EE6DCFF, 0xF2FFF8FF, 0x2EE6DC90, 0x2EE6DC90, 0x00000048,
         0xE8EEF6FF, 0x7AB2C0FF, 0x08131DE0, 0x2EE6DCFF, 0x2EE6DC70, 0x2EE6DCFF, 0x0A1520F0, 0xF2F5F8FF, VINCO_FONT_USUAL}};
    static_assert(std::size(kSkins) == kLooks - 1);
    return kSkins[look == L_MODERN ? L_SLATE : look == L_SLATE ? L_VINCO : std::clamp(look, 0, static_cast<int>(L_PULSE))];
}

enum What : uint8_t { PERSON, VEHICLE, FRIEND, OFFICER, POLICE_CAR, ENEMY, PLACE, MARK, GOAL };  // later ones lie over earlier ones
struct Sign {
    uint8_t what = PERSON;
    Spot at, way{0.f, 1.f};      // way: where it faces
    float above = 0.f;           // metres higher than you, 0: about the same or not known
    float shown = 1.f;           // 0 to 1, on its way in or out
    bool stays = false;          // outside the map it goes to the edge and does not vanish
    bool sees = false;           // an officer who has you in view
    float sight = 0.f;           // metres an officer sees, 0: not drawn
    uint32_t colour = 0;         // of a mark or place
    const char* icon = nullptr;  // place_icons.h
    std::string text;            // a distance, at the edge
    float room = 1.f;            // 1 it has its place, 0 another one lies there (minimap_follow.h, Crowd): a dot, or nothing at the edge
    int more = 0;                // so many more places are behind it at the edge
};
struct NameOf { uint32_t street; std::string text; };

struct Scene {
    int look = L_VINCO;
    bool square = false, radar = false;
    View view;
    Spot facing{0.f, 1.f}, seeing{0.f, 1.f};  // where you go, where you look
    bool cone = true, north = true;
    float light = 1.f;           // 1 day, 0 night: at night the ground is a little darker
    bool blue = false;           // which of the two police colours is lit now
    const std::vector<Road>* roads = nullptr;
    const std::vector<std::vector<Spot>>* water = nullptr;
    std::vector<Spot> route, turn;  // from you on; the piece round the next turn
    int turnKind = -1;              // as the navigation's kinds: 0 straight, 1 to 3 right, 4 back, 5 to 7 left, 8 there
    std::string turnIn;             // "120 m"
    std::vector<Label> labels;
    std::vector<NameOf> names;
    std::vector<Sign> signs;
    std::string ring[2];            // what the two rings of the radar mean
    float ringAt[2] = {0.f, 0.f};   // metres
    std::string street, area;       // the line below
    // where and how strong
    float x = 0.f, y = 0.f, tall = 0.25f;  // the square the map lies in, shares of the window; it is tall * 9 / 16 wide
    float op = 1.f, textOp = 1.f;
};
constexpr float kLineGap = 0.022f, kLineTall = 0.036f;  // between the map and the line below, for a map of kTall
constexpr float kTall = 0.236f;

class Picture {
public:
    explicit Picture(const Scene& scene) : s(scene), k(skinOf(scene.look)), ry(scene.tall / 2.f), rx(scene.tall * 9.f / 32.f), cx(scene.x + rx), cy(scene.y + ry), edge_(outline(scene.square)), numbers_(numbers()) {}

    void draw() {
        ground();
        if (s.radar) rings();
        else {
            if (s.water && k.water & 0xFF) water();
            if (!s.roads || s.roads->empty()) rings();  // out at sea, or nothing known yet: then the rings give you a measure
            else roads();
        }
        if (s.cone) cone();
        sights();
        route();
        names();
        for (int what = PERSON; what <= GOAL; ++what)
            for (const Sign& g : s.signs) if (g.what == what) sign(g);
        rim();
        if (s.north) north();
        me();
        turn();
        line();
    }
    int shapes() const { return shapes_; }

private:
    const Scene& s;
    const Skin& k;
    const float ry, rx, cx, cy;
    const std::vector<Spot> edge_;
    const std::vector<Taken> numbers_;  // for each sign the room of its distance; no width: it says none
    int shapes_ = 0;

    float px() const { return 1.f / (1080.f * ry); }  // one pixel of a picture 1080 high, in half maps
    uint32_t faded(uint32_t c, float by = 1.f) const { return (c & 0xFFFFFF00) | static_cast<uint32_t>(std::clamp(static_cast<float>(c & 0xFF) * s.op * by, 0.f, 255.f) + 0.5f); }
    uint32_t inked(uint32_t c, float by = 1.f) const { return (c & 0xFFFFFF00) | static_cast<uint32_t>(std::clamp(static_cast<float>(c & 0xFF) * s.textOp * by, 0.f, 255.f) + 0.5f); }

    // A filled shape in half maps. FROM and TO: a blend between two places of the map.
    void put(const std::vector<Spot>& p, uint32_t c) { put(p, c, c, {0.f, -1.f}, {0.f, 1.f}); }
    void put(const std::vector<Spot>& p, uint32_t from, uint32_t to, Spot a, Spot b) {
        if (p.size() < 3 || ((from | to) & 0xFF) == 0) return;
        float xy[128];
        const size_t skip = p.size() / 64 + (p.size() % 64 ? 1 : 0);  // more than 64 corners: every second one
        int n = 0;
        for (size_t i = 0; i < p.size() && n < 64; i += skip) xy[2 * n] = cx + p[i].x * rx, xy[2 * n + 1] = cy + p[i].y * ry, ++n;
        ++shapes_;
        if (n <= 32 && from == to) vinco::draw::polygon(xy, n, from);
        else vinco::draw::polygonBlend(xy, n, from, to, cx + a.x * rx, cy + a.y * ry, cx + b.x * rx, cy + b.y * ry);
    }
    void putInside(std::vector<Spot>& p, uint32_t c) { putInside(p, c, c, {0.f, -1.f}, {0.f, 1.f}); }
    void putInside(std::vector<Spot>& p, uint32_t from, uint32_t to, Spot a, Spot b) {  // cut at the edge of the map
        bool out = false;
        for (const Spot& q : p) out = out || outness(s.square, q.x, q.y) > 0.99f;
        if (out) crop(p, edge_);
        put(p, from, to, a, b);
    }
    // A piece of a road, as ribbon() makes it: from the middle of its one end to the middle of its other the ground takes it back.
    void piece(std::vector<Spot>& p, uint32_t c) {
        const size_t n = p.size();
        const Spot a = (p.front() + p.back()) * 0.5f, b = (p[n / 2 - 1] + p[n / 2]) * 0.5f;
        putInside(p, faded(towardEdge(c, outness(s.square, a.x, a.y))), faded(towardEdge(c, outness(s.square, b.x, b.y))), a, b);
    }
    void disc(float u, float v, float r, uint32_t c, int corners = 24) {
        std::vector<Spot> p;
        for (int i = 0; i < corners; ++i) p.push_back({u + r * std::cos(6.2831853f * static_cast<float>(i) / static_cast<float>(corners)), v + r * std::sin(6.2831853f * static_cast<float>(i) / static_cast<float>(corners))});
        put(p, c);
    }
    // The strip between two outlines of the map, from A at the top to B at the bottom.
    void band(float inner, float outer, uint32_t a, uint32_t b) {
        const std::vector<Spot> in = outline(s.square, inner), out = outline(s.square, outer);
        const size_t n = in.size(), step = 16;
        for (size_t from = 0; from < n; from += step) {
            std::vector<Spot> p;
            const size_t to = std::min(from + step, n);
            for (size_t i = from; i <= to; ++i) p.push_back(out[i % n]);
            for (size_t i = to + 1; i-- > from;) p.push_back(in[i % n]);
            put(p, a, b, {0.f, -1.f}, {0.f, 1.f});
        }
    }
    void words(const char* t, float u, float v, float size, uint32_t c, uint32_t rimmed, int weight = 600, float turned = 0.f) {
        vinco::draw::Look look(size * s.tall / kTall, inked(c));
        look.around(turned).font(k.font, weight);
        if (rimmed) look.rim(inked(rimmed));
        vinco::draw::text(t, cx + u * rx, cy + v * ry, look);
    }
    float wide(const std::string& t, float size) const {  // in half maps
        return vhfont::width(t, size * s.tall / kTall) / ry * (k.font == VINCO_FONT_NARROW ? 0.95f : 1.f);
    }

    // ---- the ground ------------------------------------------------------------------------------------------------------
    void ground() {
        if (k.shade & 0xFF)
            for (int i = 0; i < 3; ++i) band(0.f, -0.012f * static_cast<float>(i + 1), faded(k.shade, 0.55f), faded(k.shade, 0.55f));
        if (!(k.top & 0xFF)) return;
        const uint32_t night = 0x00000000 | (k.top & 0xFF);
        const float dark = s.look == L_GAME_LIGHT ? 0.10f * (1.f - s.light) : 0.22f * (1.f - s.light);
        put(edge_, faded(shapecore::mixColour(k.top, night, dark)), faded(shapecore::mixColour(k.bottom, night, dark)), {0.f, -1.f}, {0.f, 1.f});
    }
    void water() {
        const float away = s.view.metres * 5.f;
        for (const std::vector<Spot>& w : *s.water) {
            if (apart(w[0], s.view.me) > away + 2000.f) continue;
            std::vector<Spot> p;
            bool all = true, any = false;
            Spot low{9.f, 9.f}, high{-9.f, -9.f};
            for (const Spot& at : w) {
                float u, v, size;
                if (!s.view.place(at, u, v, size)) { all = false; break; }
                p.push_back({u, v}), any = any || outness(s.square, u, v) < 1.f;
                low = {std::min(low.x, u), std::min(low.y, v)}, high = {std::max(high.x, u), std::max(high.y, v)};
            }
            if (!all) {  // a long strip that reaches behind you: its pieces
                if (w.size() == 4 && apart(w[0], w[1]) > Water::kStep * 1.5f) halves(w, 0);
                continue;
            }
            if (!any && (low.x > 1.f || high.x < -1.f || low.y > 1.f || high.y < -1.f)) continue;
            shore(p);
        }
    }
    void halves(const std::vector<Spot>& w, int depth) {
        const Spot m = (w[0] + w[1]) * 0.5f, n = (w[3] + w[2]) * 0.5f;
        for (const std::vector<Spot>& part : {std::vector<Spot>{w[0], m, n, w[3]}, std::vector<Spot>{m, w[1], w[2], n}}) {
            std::vector<Spot> p;
            float u, v, size;
            for (const Spot& at : part) if (s.view.place(at, u, v, size)) p.push_back({u, v});
            if (p.size() == 4) shore(p);
            else if (!p.empty() && depth < 5) halves(part, depth + 1);
        }
    }
    void shore(std::vector<Spot>& p) {
        // A hair wider than it is, so that no line shows between two pieces. Not in the looks one can see through: there it would show as a line.
        if ((k.water & 0xFF) == 0xFF) {
            Spot m;
            for (const Spot& q : p) m = m + q * (1.f / static_cast<float>(p.size()));
            for (Spot& q : p) q = q + Spot{q.x > m.x ? 0.6f * px() : -0.6f * px(), q.y > m.y ? 0.6f * px() : -0.6f * px()};
        }
        putInside(p, faded(shapecore::mixColour(k.water, 0x000000FF, s.look == L_GAME_LIGHT ? 0.f : 0.25f * (1.f - s.light))));
    }

    // ---- the roads ---------------------------------------------------------------------------------------------------------
    struct Run { std::vector<Bead> line; uint8_t kind; };
    // The pieces of a line of the world that show on the map. HALF: metres, LEAST: half maps.
    template <class Each>
    void onMap(const std::vector<Spot>& line, float half, float least, Each each) const {
        std::vector<Bead> run;
        float u0 = 0, v0 = 0, s0 = 0;
        bool have = false;
        const auto finish = [&] {
            if (run.size() > 1) each(run);
            run.clear();
        };
        for (size_t i = 0; i < line.size(); ++i) {
            float u, v, size;
            if (!s.view.place(line[i], u, v, size)) {
                have = false, finish();
                continue;
            }
            const float w = std::max(least * (0.4f + 0.6f * size), half / s.view.metres * size);
            if (have) {
                const float m = 1.1f;
                if ((u > m && u0 > m) || (u < -m && u0 < -m) || (v > m && v0 > m) || (v < -m && v0 < -m)) finish(), run.clear();
                else {
                    if (run.empty()) run.push_back({{u0, v0}, std::max(least * (0.4f + 0.6f * s0), half / s.view.metres * s0)});
                    const int parts = std::clamp(static_cast<int>(std::hypot(u - u0, v - v0) / 0.33f), 1, 6);  // so that a long one can fade towards the edge
                    for (int p = 1; p <= parts; ++p) {
                        const float t = static_cast<float>(p) / static_cast<float>(parts), was = run.back().half;
                        run.push_back({{u0 + (u - u0) * t, v0 + (v - v0) * t}, p == parts ? w : was + (w - was) * (1.f / static_cast<float>(parts - p + 1))});
                    }
                }
            }
            u0 = u, v0 = v, s0 = size, have = true;
        }
        finish();
    }
    uint32_t towardEdge(uint32_t c, float out) const {  // the ground takes it back near the edge
        const float t = std::clamp((out - 0.62f) / 0.38f, 0.f, 1.f), by = std::round(t * t * 16.f) / 16.f;
        if (by <= 0.f) return c;
        if (!(k.top & 0xFF) || (c & 0xFF) < 0xF0) return (c & 0xFFFFFF00) | static_cast<uint32_t>(static_cast<float>(c & 0xFF) * (1.f - 0.62f * by));
        return shapecore::mixColour(c, shapecore::blend(k.top, k.bottom, 0.4f), 0.55f * by);
    }
    static float outOf(const std::vector<Spot>& p, bool square) {
        Spot m;
        for (const Spot& q : p) m = m + q;
        return outness(square, m.x / static_cast<float>(p.size()), m.y / static_cast<float>(p.size()));
    }
    void roads() {
        std::vector<Run> runs;
        const float reach = s.view.reach() * 1.1f;
        const bool wideView = s.view.metres > 330.f;
        static constexpr float kLeast[kClasses] = {0.55f, 0.95f, 1.35f, 1.7f};  // half, in pixels of 1080
        for (const Road& r : *s.roads) {
            if (r.low.x > s.view.me.x + reach || r.high.x < s.view.me.x - reach || r.low.y > s.view.me.y + reach || r.high.y < s.view.me.y - reach) continue;
            if (wideView && r.kind == LANE) continue;  // from far off the yards only blur the picture
            const uint8_t kind = std::min<uint8_t>(r.kind, kClasses - 1);
            onMap(r.at, kWide[kind] * 0.5f, kLeast[kind] * px(), [&](const std::vector<Bead>& line) { runs.push_back({line, kind}); });
        }
        const float more = (s.view.metres > 330.f ? 0.7f : 1.1f) * px();
        // Two pieces overlap by a hair. Where one can see through, what lies double would show as a line: there it is just enough for the soft ends.
        const auto lapOf = [&](uint32_t c) {
            return [this, c](Spot at) { return ((towardEdge(c, outness(s.square, at.x, at.y)) & 0xFF) == 0xFF && s.op > 0.97f ? 0.5f : 0.09f) * px(); };
        };
        std::vector<Bead> wider;
        for (const Run& r : runs) {
            wider = r.line;
            for (Bead& b : wider) b.half += more;
            ribbon(wider, lapOf(k.casing), 8, [&](std::vector<Spot>& p) { piece(p, k.casing); });
        }
        for (int kind = 0; kind < kClasses; ++kind)
            for (const Run& r : runs)
                if (r.kind == kind)
                    ribbon(r.line, lapOf(k.road[kind]), 8, [&](std::vector<Spot>& p) { piece(p, k.road[kind]); });
    }

    // ---- the radar: rings instead of roads ------------------------------------------------------------------------------------
    void rings() {
        const auto stroke = [&](Spot a, Spot b, uint32_t c) {
            float u0, v0, s0, u1, v1, s1;
            if (!s.view.place(a, u0, v0, s0) || !s.view.place(b, u1, v1, s1)) return;
            ribbon({{{u0, v0}, 0.45f * px()}, {{u1, v1}, 0.45f * px()}}, 0.f, 4, [&](std::vector<Spot>& p) { putInside(p, faded(c)); });
        };
        const uint32_t faint = (k.soft & 0xFFFFFF00) | 0x2C, clear = (k.soft & 0xFFFFFF00) | 0x5A;
        const float away = s.view.metres * 1.6f;
        for (const Spot d : {Spot{1.f, 0.f}, Spot{0.f, 1.f}}) stroke(s.view.me + d * -away, s.view.me + d * away, faint);
        for (int i = 0; i < 2; ++i) {
            if (s.ringAt[i] <= 0.f) continue;
            std::vector<Bead> line;
            for (int a = 0; a <= 48; ++a) {
                const float t = 6.2831853f * static_cast<float>(a) / 48.f;
                float u, v, size;
                if (s.view.place(s.view.me + Spot{std::cos(t), std::sin(t)} * s.ringAt[i], u, v, size)) line.push_back({{u, v}, 0.55f * px()});
            }
            ribbon(line, 0.f, 24, [&](std::vector<Spot>& p) { putInside(p, faded(clear)); });
            float u, v, size;
            const Spot side{s.view.up.y, -s.view.up.x};
            if (!s.ring[i].empty() && s.view.place(s.view.me + side * (s.ringAt[i] * 0.7071f) - s.view.up * (s.ringAt[i] * 0.7071f), u, v, size) && outness(s.square, u, v) < 0.86f)
                words(s.ring[i].c_str(), u, v, 0.0100f, k.soft, k.edge, 500);
        }
    }

    // ---- what you see, what they see ---------------------------------------------------------------------------------------------
    void fan(Spot from, Spot way, float metres, float half, uint32_t c) {  // a sector that fades away from its point
        std::vector<Spot> p;
        float u, v, size;
        if (!s.view.place(from, u, v, size)) return;
        const Spot tip{u, v};
        p.push_back(tip);
        Spot away = tip;
        for (int i = 0; i <= 14; ++i) {
            const float a = (static_cast<float>(i) / 7.f - 1.f) * half, ca = std::cos(a), sa = std::sin(a);
            const Spot d{way.x * ca - way.y * sa, way.x * sa + way.y * ca};
            if (!s.view.place(from + d * metres, u, v, size)) return;
            p.push_back({u, v});
            if (i == 7) away = {u, v};
        }
        bool out = false;
        for (const Spot& q : p) out = out || outness(s.square, q.x, q.y) > 0.99f;
        if (out) crop(p, edge_);
        put(p, faded(c), faded(c & 0xFFFFFF00), tip, away);
    }
    void cone() { fan(s.view.me, s.seeing, s.view.metres * 0.62f, 0.52f, k.cone); }
    void sights() {
        for (const Sign& g : s.signs)
            if (g.sight > 0.f) fan(g.at, g.way, g.sight, 1.309f, g.sees ? 0xFF4B4B90 : (s.look == L_GAME_LIGHT ? 0x3B6FD460 : 0x5C97FF5C));
    }

    // ---- the route ---------------------------------------------------------------------------------------------------------------
    void route() {
        const float half = std::max(1.7f * px(), 3.4f / s.view.metres);
        for (int pass = 0; pass < 3; ++pass) {
            const float more = pass == 0 ? 3.2f * px() : pass == 1 ? 1.0f * px() : 0.f;
            if (pass == 0 && s.radar && !(k.glow & 0xFF)) continue;
            onMap(s.route, half * s.view.metres, 1.7f * px(), [&](std::vector<Bead> line) {
                for (Bead& b : line) b.half += more;
                ribbon(line, pass ? 0.5f * px() : 0.f, 12, [&](std::vector<Spot>& p) {
                    if (pass < 2) return putInside(p, faded(pass ? shapecore::mixColour(k.casing, 0x000000FF, 0.2f) : k.glow));
                    const float away = std::clamp(outOf(p, s.square), 0.f, 1.f);
                    putInside(p, faded(shapecore::blend(k.from, k.to, std::round(away * 10.f) / 10.f)));
                });
            });
        }
        if (s.turn.size() < 2) return;
        // the piece round the next turn, with a head
        std::vector<Bead> last;
        onMap(s.turn, half * s.view.metres * 0.62f, 1.2f * px(), [&](const std::vector<Bead>& line) {
            last = line;
            ribbon(line, 0.5f * px(), 16, [&](std::vector<Spot>& p) { putInside(p, faded(k.turn)); });
        });
        if (last.size() < 2) return;
        const Spot at = last.back().at, way = unit(at - last[last.size() - 2].at), side{-way.y, way.x};
        if (outness(s.square, at.x, at.y) > 0.92f) return;
        const float r = std::max(4.6f * px(), last.back().half * 2.6f);
        put({at + way * (r * 1.25f), at + side * r - way * (r * 0.25f), at - side * r - way * (r * 0.25f)}, faded(k.turn));
    }

    // ---- names of the streets ------------------------------------------------------------------------------------------------------
    void names() {
        for (const Label& l : s.labels) {
            const auto it = std::find_if(s.names.begin(), s.names.end(), [&](const NameOf& n) { return n.street == l.street; });
            float u, v, size;
            if (it == s.names.end() || !s.view.place(l.at, u, v, size)) continue;
            Label turned = l;
            words(it->text.c_str(), u, v, kNameTall, l.kind >= MAIN || onRoute(l.at) ? k.text : k.soft, k.edge, 600, std::round(labelAngle(turned, s.view) * 4.f) / 4.f);
        }
    }
    bool onRoute(Spot p) const {
        for (size_t i = 0; i + 1 < s.route.size(); ++i) {
            const Spot d = s.route[i + 1] - s.route[i];
            if (apart(p, s.route[i] + d * std::clamp(dot(p - s.route[i], d) / std::max(dot(d, d), 0.01f), 0.f, 1.f)) < 9.f) return true;
        }
        return false;
    }

public:
    static constexpr float kNameTall = 0.0112f, kFarTall = 0.0118f;
    // What no name of a street may cover: you, the signs with their distances, the route up to the next turn and that turn. For labels().
    // Behind the turn a name may lie on the route: it is the street you turn into.
    std::vector<Taken> kept() const {
        std::vector<Taken> t{{0.f, s.view.down, 0.16f, 0.16f}};
        for (const Sign& g : s.signs) {
            if (g.what < PLACE) continue;  // people and cars pass
            float u, v, size;
            if (!s.view.place(g.at, u, v, size)) {
                if (!g.stays) continue;
                const Spot d = unit(g.at - s.view.me);
                u = (d.x * s.view.up.y - d.y * s.view.up.x) * 3.f, v = s.view.down - dot(d, s.view.up) * 3.f;
            }
            const bool edge = toEdge(s.square, u, v, 0.105f);
            if (edge && !g.stays) continue;
            if (g.what == GOAL && !edge) { t.push_back({u, v - 0.11f, 0.10f, 0.14f}); continue; }  // the pin
            t.push_back({u, v, 0.10f, 0.10f});
        }
        for (const Taken& n : distances()) t.push_back(n);
        Spot low{9.f, 9.f}, high{-9.f, -9.f};
        for (const Spot& p : s.turn)
            if (float u, v, size; s.view.place(p, u, v, size)) low = {std::min(low.x, u), std::min(low.y, v)}, high = {std::max(high.x, u), std::max(high.y, v)};
        if (low.x <= high.x) t.push_back({(low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f, (high.x - low.x) * 0.5f + 0.02f, (high.y - low.y) * 0.5f + 0.02f});
        const float each = s.view.metres * 0.06f;
        for (size_t i = 0; i + 1 < s.route.size() && t.size() < 60; ++i) {
            const Spot d = s.route[i + 1] - s.route[i];
            const int parts = std::clamp(static_cast<int>(length(d) / each) + 1, 1, 40);
            for (int n = 0; n < parts; ++n) {
                const Spot p = s.route[i] + d * (static_cast<float>(n) / static_cast<float>(parts));
                if (!s.turn.empty() && apart(p, s.turn.front()) < std::max(each, 6.f)) return t;
                if (float u, v, size; s.view.place(p, u, v, size) && outness(s.square, u, v) < 1.f) t.push_back({u, v, 0.03f, 0.03f});
                else return t;
            }
        }
        return t;
    }

    // Where a sign goes, as a CrowdMark. False: it is nowhere on this map.
    bool spotOf(const Sign& g, CrowdMark& m) const {
        float size;
        if (!position(g, m.at.x, m.at.y, size)) return false;
        m.edge = toEdge(s.square, m.at.x, m.at.y, kEdgeIn);
        if (m.edge && !g.stays) return false;
        m.first = g.what == GOAL, m.metres = apart(g.at, s.view.me);
        m.r = g.what == GOAL ? 0.092f : 0.097f * (m.edge ? 0.86f : 1.f);
        if (g.what == GOAL && !m.edge) m.at.y -= 0.110f;  // the pin stands on its spot
        return true;
    }

    // The room of each distance that is written at the edge. No two of them lie on each other.
    std::vector<Taken> distances() const {
        std::vector<Taken> t;
        for (const Taken& n : numbers_) if (n.w > 0.f) t.push_back(n);
        return t;
    }

private:
    // ---- signs -----------------------------------------------------------------------------------------------------------------------
    static constexpr float kEdgeIn = 0.105f;  // so far inside of the edge a place waits
    // False: straight behind you, where the map has no place, and it does not wait at the edge.
    bool position(const Sign& g, float& u, float& v, float& size) const {
        if (s.view.place(g.at, u, v, size)) return true;
        const Spot d = unit(g.at - s.view.me);
        u = (d.x * s.view.up.y - d.y * s.view.up.x) * 3.f, v = s.view.down - dot(d, s.view.up) * 3.f;
        return g.stays;
    }
    void sign(const Sign& g) {
        float u, v, size;
        const bool placed = s.view.place(g.at, u, v, size);
        if (!placed && !position(g, u, v, size)) return;  // straight behind you
        const Spot to{u, v};
        const float in = g.what == GOAL || g.what == MARK ? kEdgeIn : 0.055f;
        const bool edge = toEdge(s.square, u, v, in);
        if (edge && !g.stays) {
            if (outness(s.square, to.x, to.y) > 1.02f) return;
            u = to.x, v = to.y;
        }
        const float o = g.shown * (edge ? g.room : 1.f) * (edge || g.stays ? 1.f : std::clamp((1.02f - outness(s.square, u, v)) / 0.10f, 0.f, 1.f));
        if (o <= 0.004f) return;
        const uint32_t dark = s.look == L_GAME_LIGHT ? 0xFFFFFFF0 : 0x0A0E15E8;
        const Spot out = unit(Spot{u, v});
        const auto away = [&](float r, uint32_t c) {  // a small head that points out of the map
            if (!edge) return;
            const Spot side{-out.y, out.x}, tip = Spot{u, v} + out * (r + 0.040f), foot = Spot{u, v} + out * (r - 0.004f);
            put({tip, foot + side * 0.034f, foot - side * 0.034f}, faded(c, o));
        };
        const auto height = [&](float r, uint32_t c) {  // higher or lower than you
            if (std::fabs(g.above) < 3.5f) return;
            const float y = g.above > 0.f ? v - 0.012f : v + 0.012f, d = g.above > 0.f ? -1.f : 1.f, x = u + r + 0.030f;
            put({{x, y + d * 0.030f}, {x + 0.022f, y - d * 0.006f}, {x - 0.022f, y - d * 0.006f}}, faded(c, o));
        };
        const Spot ahead = [&] {
            float u2, v2, s2;
            if (!s.view.place(g.at + g.way * 5.f, u2, v2, s2) || !placed) return Spot{0.f, -1.f};
            return unit(Spot{u2, v2} - to);
        }();
        const Spot beside{-ahead.y, ahead.x};
        const uint32_t police = s.blue ? 0x4C8DFFFF : 0xFF4B4BFF, second = s.blue ? 0xFF4B4BFF : 0x4C8DFFFF;
        switch (g.what) {
            case PERSON: {
                disc(u, v, 0.026f, faded(dark, o * 0.7f), 12);
                disc(u, v, 0.018f, faded(s.look == L_GAME_LIGHT ? 0x6B6880FF : 0xC4CDD9FF, o), 12);
                break;
            }
            case VEHICLE:
            case POLICE_CAR: {  // a short bar that lies as the car does
                const bool law = g.what == POLICE_CAR;
                const float l = law ? 0.052f : 0.040f, w = law ? 0.030f : 0.023f;
                const auto box = [&](float more, float from, float to2, uint32_t c) {
                    const Spot m{u, v};
                    put({m + ahead * (to2 + more) + beside * (w + more), m + ahead * (to2 + more) - beside * (w + more), m + ahead * (from - more) - beside * (w + more), m + ahead * (from - more) + beside * (w + more)}, faded(c, o));
                };
                box(0.010f, -l, l, dark);
                if (law) box(0.f, -l, 0.f, second), box(0.f, 0.f, l, police);
                else box(0.f, -l, l, s.look == L_GAME_LIGHT ? 0x8A879CFF : 0x93A1B5FF);
                if (law) away(0.05f, police);
                height(l, k.text);
                break;
            }
            case FRIEND:
                disc(u, v, 0.046f, faded(dark, o));
                disc(u, v, 0.035f, faded(g.colour ? g.colour : 0x4FA8FFFF, o));
                away(0.046f, g.colour ? g.colour : 0x4FA8FFFF), height(0.040f, k.text);
                break;
            case OFFICER:
                disc(u, v, 0.046f, faded(0xFFFFFFFF, o));
                disc(u, v, 0.035f, faded(g.sees ? 0xFF3B3BFF : 0x2F6FE8FF, o));
                away(0.046f, 0x4C8DFFFF), height(0.040f, k.text);
                break;
            case ENEMY:
                disc(u, v, 0.050f, faded(0xFF4B4B4C, o)), disc(u, v, 0.038f, faded(dark, o));
                disc(u, v, 0.029f, faded(0xFF4B4BFF, o));
                away(0.044f, 0xFF4B4BFF), height(0.040f, 0xFF8A8AFF);
                break;
            case PLACE:
            case MARK: {
                const float r = (g.what == MARK ? 0.084f : 0.068f) * (edge ? 0.86f : 0.36f + 0.64f * g.room);
                const uint32_t c = g.colour ? g.colour : k.accent;
                const bool light = shapecore::blend(c, 0, 0.f) >> 8 != 0 && ((c >> 24 & 0xFF) * 3 + (c >> 16 & 0xFF) * 6 + (c >> 8 & 0xFF)) > 1650;
                away(r, c);
                disc(u, v, r + 0.013f, faded(g.what == MARK ? 0xFFFFFFFF : dark, o * (g.what == MARK ? 0.95f : 0.8f)), 28);
                disc(u, v, r, faded(c, o), 28);
                if (edge || g.room > 0.55f) symbol(g.icon ? g.icon : "pin", u, v, r * 1.30f, faded(light ? 0x10141AFF : 0xFFFFFFFF, o));
                if (g.room > 0.5f) height(r + 0.004f, k.text);
                behind(g, edge, u, v, o);
                atEdge(g, edge, o);
                break;
            }
            case GOAL: {
                const uint32_t c = s.look == L_PULSE ? 0xFF9A4DFF : k.accent;
                if (edge) {
                    away(0.080f, c);
                    disc(u, v, 0.092f, faded(0xFFFFFFFF, o), 28), disc(u, v, 0.078f, faded(c, o), 28);
                    disc(u, v, 0.030f, faded(0x10141AFF, o), 16);
                } else {  // a pin that stands on its spot
                    const float r = 0.080f, y = v - 0.150f;
                    disc(u, v, 0.020f, faded(0x00000080, o), 12);
                    for (int pass = 0; pass < 2; ++pass) {
                        const float q = pass ? r : r + 0.015f;
                        const uint32_t ink = pass ? c : 0xFFFFFFFF;
                        std::vector<Spot> p;
                        for (int i = 0; i <= 22; ++i) {
                            const float a = 0.55f + (6.2831853f - 1.10f) * static_cast<float>(i) / 22.f;  // open at the bottom
                            p.push_back({u + q * std::sin(a), y + q * std::cos(a)});
                        }
                        p.push_back({u, v + (pass ? -0.012f : 0.010f)});
                        put(p, faded(ink, o));
                    }
                    disc(u, y, 0.031f, faded(0x10141AFF, o), 16);
                }
                behind(g, edge, u, v, o);
                atEdge(g, edge, o);
                break;
            }
            default: break;
        }
    }
    void behind(const Sign& g, bool edge, float u, float v, float o) {  // "+2": more places lie in the same direction
        if (!edge || g.more < 1) return;
        const std::string n = "+" + std::to_string(std::min(g.more, 9));
        const bool upright = std::fabs(u) > std::fabs(v);  // beside it along the edge, towards the middle of that edge: the distance stands on its inner side
        const Spot at{u + (upright ? 0.f : u > 0.f ? -0.125f : 0.125f), v + (upright ? v > 0.f ? -0.125f : 0.125f : 0.f)};
        disc(at.x, at.y, 0.052f, faded(k.plate | 0xFF, o), 16);
        words(n.c_str(), at.x, at.y - 0.002f, 0.0112f, shapecore::blend(k.plateText & 0xFFFFFF00, k.plateText, o), 0, 700);
    }
    static Spot textAt(Spot sign, float r, Spot out, float half) {  // where its distance stands: on the inner side of it
        return sign - out * (r + 0.03f + std::fabs(out.x) * half + std::fabs(out.y) * 0.055f);
    }
    // Where the distances of the signs at the edge stand: that of your goal, and of the three nearest marks. A number that would lie on another
    // one or on another sign is left out: the nearer one keeps its place.
    std::vector<Taken> numbers() const {
        struct AtEdge { size_t sign; Spot at; float r, metres; };
        std::vector<AtEdge> all;
        for (size_t i = 0; i < s.signs.size(); ++i) {
            const Sign& g = s.signs[i];
            float u, v, size;
            if (!g.stays || g.room < 0.5f || (g.what != MARK && g.what != GOAL)) continue;
            position(g, u, v, size);
            if (!toEdge(s.square, u, v, kEdgeIn)) continue;
            all.push_back({i, {u, v}, g.what == GOAL ? 0.080f : 0.072f, g.what == GOAL ? -1.f : apart(g.at, s.view.me)});
        }
        std::stable_sort(all.begin(), all.end(), [](const AtEdge& a, const AtEdge& b) { return a.metres < b.metres; });
        std::vector<Taken> out(s.signs.size(), Taken{});
        int marks = 0;
        const auto touches = [](const Taken& a, const Taken& b) { return std::fabs(a.u - b.u) < a.w + b.w && std::fabs(a.v - b.v) < a.h + b.h; };
        for (const AtEdge& e : all) {
            const std::string& t = s.signs[e.sign].text;
            if (t.empty() || (e.metres >= 0.f && marks >= 3)) continue;
            const float half = wide(t, kFarTall) * 0.5f;
            const Spot at = textAt(e.at, e.r, unit(e.at), half);
            const Taken box{at.x, at.y, half + 0.02f, 0.06f};
            bool free = true;
            for (const Taken& n : out) free = free && !(n.w > 0.f && touches(box, n));
            for (const AtEdge& o : all) free = free && (o.sign == e.sign || !touches(box, {o.at.x, o.at.y, o.r * 0.7f, o.r * 0.7f}));
            if (free) out[e.sign] = box, marks += e.metres >= 0.f;
        }
        return out;
    }
    void atEdge(const Sign& g, bool edge, float o) {  // how far: inside of the edge
        const Taken& at = numbers_[static_cast<size_t>(&g - s.signs.data())];
        if (!edge || at.w <= 0.f) return;
        words(g.text.c_str(), at.u, at.v, kFarTall, shapecore::blend(k.text & 0xFFFFFF00, k.text, o), k.edge, 700);
    }
    void symbol(const char* name, float u, float v, float size, uint32_t ink) {  // size: half maps, the whole symbol
        const vhlaunchui::Canvas canvas{[](float x, float y, float w, float h, uint32_t c) { vinco::draw::fill({x, y, w, h}, c); },
                                        [](const float* xy, int n, uint32_t c) { vinco::draw::polygon(xy, n, c); }, nullptr, nullptr, false, nullptr};
        vhplace::symbol(canvas, name, cx + u * rx, cy + v * ry, size * ry, ink);
        shapes_ += 4;
    }

    // ---- the edge, north, you ---------------------------------------------------------------------------------------------------------
    void rim() {
        if (!(k.rim & 0xFF)) return;
        band(1.3f * px(), 0.f, faded(k.rim), faded(k.rimLow));
        if (s.look == L_PULSE) {  // the light comes from the upper left
            const std::vector<Spot> in = outline(s.square, 2.6f * px()), out = outline(s.square, 0.f);
            const size_t n = in.size();
            for (size_t part = 0; part < 2; ++part) {
                std::vector<Spot> p;
                const size_t from = n / 2 - n / 16 + part * (n / 8);
                for (size_t i = from; i <= from + n / 8; ++i) p.push_back(out[i % n]);
                for (size_t i = from + n / 8 + 1; i-- > from;) p.push_back(in[i % n]);
                put(p, faded(part ? 0xFF3E9AB0 : 0xFF3E9A10), faded(part ? 0xFF9A4D20 : 0xFF3E9AB0), p.front(), p[n / 8]);
            }
        }
    }
    void north() {
        float u = -s.view.up.x, v = -s.view.up.y;  // north, seen from the middle: right = x * up.y - y * up.x
        u *= 2.f, v *= 2.f;
        toEdge(s.square, u, v, 0.f);
        const float r = 0.066f;
        disc(u, v, r + 0.010f, faded(k.top & 0xFF ? (k.plate | 0xFF) : 0x000000B0));
        words("N", u, v - 0.002f, 0.0128f, k.north, 0, 700);
    }
    void me() {
        float u, v, size, u2, v2, s2;
        if (!s.view.place(s.view.me, u, v, size) || !s.view.place(s.view.me + s.facing * 5.f, u2, v2, s2)) return;
        const Spot way = unit(Spot{u2 - u, v2 - v}), side{-way.y, way.x}, at{u, v};
        const auto arrow = [&](float r, uint32_t left, uint32_t right) {
            const Spot tip = at + way * (r * 1.05f), notch = at - way * (r * 0.42f), l = at - side * (r * 0.78f) - way * (r * 0.86f), q = at + side * (r * 0.78f) - way * (r * 0.86f);
            if (left == right) return put({tip, q, notch, l}, left);
            put({tip, q, notch}, right), put({tip, notch, l}, left);
        };
        const bool paper = s.look == L_GAME_LIGHT;
        disc(u, v, 0.150f, faded((k.accent & 0xFFFFFF00) | 0x22), 28);
        arrow(0.128f, faded(paper ? 0xFFFFFFFF : 0x070B11E8), faded(paper ? 0xFFFFFFFF : 0x070B11E8));
        arrow(0.104f, faded(paper ? 0x14566CFF : 0xFFFFFFFF), faded(paper ? 0x0E7FA3FF : 0xC9D6E4FF));
    }

    // ---- the next turn, the line below ---------------------------------------------------------------------------------------------------
    void plate(float u, float v, float w, float h, float round) {  // half maps; round: a share of the height
        float p[128];
        const float x = cx + (u - w / 2) * rx, y = cy + (v - h / 2) * ry, ww = w * rx, hh = h * ry;
        if (s.look == L_PULSE) {
            const int n = shapecore::roundPath(p, x, y, ww, hh, hh * round, 8);
            vinco::draw::polygonBlend(p, n, faded(0x2A2444F4), faded(0x100E1CF6), x, y, x, y + hh);
        } else vinco::draw::polygon(p, shapecore::roundPath(p, x, y, ww, hh, hh * round, 8), faded(k.plate));
        ++shapes_;
    }
    void turn() {
        if (s.turnKind < 0 || s.turnIn.empty()) return;
        const float t = wide(s.turnIn, 0.0168f), w = t + 0.42f, v = 1.f;
        plate(0.f, v, w, 0.205f, 0.5f);
        const float x = -w / 2 + 0.16f;
        // the arrow: up, and off to the side
        const uint32_t c = faded(s.look == L_PULSE ? 0xFF9A4DFF : k.accent);
        const float thick = 0.014f;
        static constexpr float kTurn[9] = {0.f, 45.f, 90.f, 135.f, 180.f, -45.f, -90.f, -135.f, 0.f};
        if (s.turnKind == 8) {
            symbol("flag", x, v, 0.13f, c);
        } else {
            const float a = kTurn[std::clamp(s.turnKind, 0, 8)] * 0.0174533f, off = s.turnKind == 0 ? 0.f : a > 0.f ? -0.022f : 0.022f;
            const Spot bendAt{x + off, v + (s.turnKind == 0 ? -0.01f : -0.012f)};
            std::vector<Bead> line{{{x + off, v + 0.068f}, thick}};
            Spot way{std::sin(a), -std::cos(a)}, end;
            if (s.turnKind == 4) {
                line.push_back({{x + off, v - 0.028f}, thick}), line.push_back({{x + off + 0.024f, v - 0.056f}, thick}), line.push_back({{x + off + 0.048f, v - 0.028f}, thick});
                way = {0.f, 1.f}, end = {x + off + 0.048f, v + 0.012f};
            } else end = bendAt + way * (s.turnKind == 0 ? 0.030f : 0.046f), line.push_back({bendAt, thick});
            line.push_back({end, thick});
            ribbon(line, 0.f, 16, [&](std::vector<Spot>& p) { put(p, c); });
            const Spot side{-way.y, way.x};
            put({end + way * 0.040f, end + side * 0.036f - way * 0.006f, end - side * 0.036f - way * 0.006f}, c);
        }
        words(s.turnIn.c_str(), 0.12f, v, 0.0168f, k.plateText, 0, 700);
    }
    void line() {
        if (s.street.empty() && s.area.empty()) return;
        const float unitY = s.tall / kTall, top = s.y + s.tall + kLineGap * unitY, most = s.tall * 9.f / 16.f * 1.0f;
        const auto fit = [&](const std::string& t, float size) {
            const float w = vhfont::width(t, size * unitY) * 9.f / 16.f;
            return w > most * 0.94f ? size * most * 0.94f / w : size;
        };
        const float big = fit(s.street, 0.0162f), little = fit(s.area, 0.0118f);
        const bool two = !s.street.empty() && !s.area.empty();
        const float w = std::max(vhfont::width(s.street, big * unitY), vhfont::width(s.area, little * unitY)) * 9.f / 16.f + 0.0170f * unitY, h = (two ? kLineTall : 0.0215f) * unitY;
        const float mid = cx;
        if (k.top & 0xFF) {
            float p[128];
            const int n = shapecore::roundPath(p, mid - w / 2, top, w, h, 0.0085f * unitY, 8);
            if (s.look == L_PULSE) vinco::draw::polygonBlend(p, n, faded(0x2A2444E8), faded(0x100E1CF0), mid, top, mid, top + h);
            else vinco::draw::polygon(p, n, faded(s.look == L_GLASS ? 0x080B1184 : (k.plate & 0xFFFFFF00) | 0xDC));
            ++shapes_;
        }
        const auto put2 = [&](const std::string& t, float y, float size, uint32_t c, int weight) {
            if (t.empty()) return;
            vinco::draw::Look look(size * unitY, inked(c));
            look.around().font(k.font, weight);
            if (!(k.top & 0xFF)) look.rim(inked(k.edge));
            vinco::draw::text(t.c_str(), mid, y, look);
        };
        put2(s.street, top + (two ? 0.0118f : 0.0108f) * unitY, big, k.text, 600);
        put2(s.area, top + (two ? 0.0268f : 0.0108f) * unitY, little, k.soft, 500);
    }
};

// ---- A small piece of town that is nowhere -------------------------------------------------------------------------------------------
// For the arrange screen and for pictures where no game runs: always the same.
struct Sample {
    std::vector<Road> roads;
    std::vector<std::vector<Spot>> water;
    Sample() {
        const auto road = [&](std::vector<Spot> at, uint8_t kind, uint32_t street) {
            Road r;
            r.at = std::move(at), r.kind = kind, r.street = street, r.low = r.high = r.at[0];
            for (const Spot& p : r.at) r.low = {std::min(r.low.x, p.x), std::min(r.low.y, p.y)}, r.high = {std::max(r.high.x, p.x), std::max(r.high.y, p.y)};
            roads.push_back(std::move(r));
        };
        const auto across = [&](float y, float to, uint8_t kind, uint32_t street) { road({{-460.f, y + 23.f}, {to, y - to * 0.05f}}, kind, street); };
        const auto up = [&](float x, float from, float to, uint8_t kind, uint32_t street) { road({{x - from * 0.05f, from}, {x - to * 0.05f, to}}, kind, street); };
        for (int i = -3; i <= 6; ++i) across(static_cast<float>(i) * 76.f + 58.f, i == 2 ? 24.f : 178.f, i == 0 ? MAIN : STREET, i == 0 ? 2 : i == 1 ? 3 : 0);
        up(0.f, -300.f, 640.f, STREET, 1), up(-118.f, -300.f, 640.f, STREET, 4), up(-226.f, -300.f, 640.f, STREET, 0), up(-352.f, -300.f, 640.f, MAIN, 0);
        up(102.f, -300.f, 210.f, STREET, 0), up(108.f, 285.f, 640.f, STREET, 0), up(-58.f, 58.f, 134.f, LANE, 0), up(-172.f, 210.f, 286.f, LANE, 0);
        road({{194.f, -300.f}, {190.f, -160.f}, {182.f, -40.f}, {176.f, 60.f}, {166.f, 160.f}, {160.f, 260.f}, {166.f, 380.f}, {178.f, 520.f}, {186.f, 640.f}}, MAIN, 5);
        for (int i = -3; i < 7; ++i) {
            const float y = static_cast<float>(i) * 100.f, a = 236.f - 22.f * std::sin(static_cast<float>(i) * 0.9f), b = 236.f - 22.f * std::sin(static_cast<float>(i + 1) * 0.9f);
            water.push_back({{a, y}, {900.f, y}, {900.f, y + 100.f}, {b, y + 100.f}});
        }
    }
};
// The scene in it. WIDE is asked for the names, as in labels().
inline void sampleScene(Scene& s, const Sample& town) {
    static const NameOf streetsHere[] = {{1, "Mariposa Ave"}, {2, "5th St"}, {3, "Bowsprit St"}, {4, "Glenwood Ave"}, {5, "Shore Dr"}};
    s.view = View{};
    s.view.up = unit({-0.05f, 1.f}), s.view.metres = 150.f, s.view.tilt = 0.8f, s.view.down = 0.36f;
    s.facing = s.seeing = s.view.up, s.roads = &town.roads, s.water = &town.water;
    s.route = {{0.f, 0.f}, {-2.9f, 58.f}, {-6.7f, 134.f}, {60.f, 131.f}, {168.f, 126.f}, {160.f, 260.f}, {166.f, 380.f}, {178.f, 520.f}};
    s.turn = {{-5.9f, 118.f}, {-6.7f, 134.f}, {19.f, 132.7f}};
    s.turnKind = 2, s.turnIn = "130 m";
    Sign goal, food, friendly;
    goal.what = GOAL, goal.at = {178.f, 520.f}, goal.stays = true, goal.text = "640 m";
    food.what = MARK, food.at = {-104.f, 92.f}, food.colour = 0xE05297FF, food.icon = "cup", food.stays = true;
    friendly.what = FRIEND, friendly.at = {-16.f, -30.f};
    s.signs = {food, friendly, goal};
    s.labels = labels(town.roads, s.view, s.square, {}, 4, 0.10f,
                      [&](uint32_t c) { return c >= 1 && c <= std::size(streetsHere) ? vhfont::width(streetsHere[c - 1].text, Picture::kNameTall) / (kTall / 2.f) : 0.f; }, Picture(s).kept());
    s.names.assign(std::begin(streetsHere), std::end(streetsHere));
}

}  // namespace vhminimap
