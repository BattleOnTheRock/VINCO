// Names of places and streets for the game's map: reads the names packs (mapnames/*.tsv, see docs/map-names.md) and works
// out which names stand where for one view of the map. No Windows, no game, no drawing in here: map_camera.h gives the view,
// map_names.inc draws. Tested by tests/mapnamestest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vhmaplabels {

enum Kind { STATE, COUNTY, REGION, TOWN, AREA, DISTRICT, ISLAND, NATURE, WATER, ROUTE, STREET, KINDS };
inline const char* const kKindNames[KINDS] = {"state", "county", "region", "town", "area", "district", "island", "nature", "water", "route", "street"};
// Size classes 1 to 6: up to how many metres per pixel (of a picture 1080 high) a name is shown, and its height in those pixels.
inline constexpr float kShown[7] = {0, 80.f, 45.f, 26.f, 12.f, 4.5f, 2.2f};
inline constexpr float kHeight[7] = {0, 34.f, 27.f, 23.f, 18.f, 15.f, 13.f};

struct Row {
    Kind kind = TOWN;
    float x = 0, y = 0, angle = 0, room = 0;
    int size = 5;
    uint32_t label = 0;  // the game's own text label of the name, 0 none
    bool off = false;    // "-Name": a later pack takes the name away
    std::string name;
    std::vector<std::pair<std::string, std::string>> other;  // language, text
};

// How a kind is written. The game's map is dark: light ink, dark edge.
struct Look { uint32_t ink; int weight; bool italic, plate; };
inline constexpr uint32_t kEdge = 0x0C0E126B, kPlate = 0x265494FF;
inline Look lookOf(Kind k) {
    switch (k) {
        case WATER: return {0x96CDF0, 600, true, false};
        case NATURE: return {0xAAD7A5, 600, true, false};
        case ISLAND: return {0xE1E4E8, 600, false, false};
        case STREET: return {0xECEEF2, 600, false, false};
        case ROUTE: return {0xFFFFFF, 700, false, true};
        default: return {0xFAFAFC, 700, false, false};
    }
}
inline bool isWide(Kind k) { return k == STATE || k == COUNTY || k == REGION; }

// One character of UTF-8, 0xFFFD for a broken one. Moves AT on by one at least.
inline uint32_t nextChar(const std::string& s, std::size_t& at) {
    const auto c0 = static_cast<unsigned char>(s[at++]);
    if (c0 < 0x80) return c0;
    const int more = c0 >= 0xF0 ? 3 : c0 >= 0xE0 ? 2 : c0 >= 0xC0 ? 1 : 0;
    uint32_t cp = c0 & (0x3Fu >> more);
    for (int i = 0; i < more; ++i) {
        if (at >= s.size() || (static_cast<unsigned char>(s[at]) & 0xC0) != 0x80) return 0xFFFD;
        cp = cp << 6 | (static_cast<unsigned char>(s[at++]) & 0x3Fu);
    }
    return more ? cp : 0xFFFD;
}
// The name as it is drawn: counties and the like in spaced capitals (letters of western Europe, the rest stays as it is).
inline std::string drawnAs(const std::string& name, Kind k) {
    if (!isWide(k)) return name;
    std::string out;
    for (std::size_t at = 0; at < name.size();) {
        const std::size_t from = at;
        const uint32_t cp = nextChar(name, at);
        if (from) out += "\xE2\x80\x89\xE2\x80\x8A";  // a thin and a hair space
        if (cp >= 'a' && cp <= 'z') out += static_cast<char>(cp - 32);
        else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) (out += name[from]) += static_cast<char>(name[from + 1] - 32);
        else out.append(name, from, at - from);
    }
    return out;
}
// The width of a drawn text with a height of 1, from a table of the letters' widths (semi-bold). A few hundredths off is
// enough: it only keeps names apart.
inline float widthOf(const std::string& drawn, Kind k, float (*advance)(uint32_t)) {
    float w = 0;
    for (std::size_t at = 0; at < drawn.size();) {
        const uint32_t cp = nextChar(drawn, at);
        w += cp == 0x2009 ? 0.20f : cp == 0x200A ? 0.10f : advance(cp);
    }
    return lookOf(k).weight >= 700 ? w * 1.04f : w;
}

inline std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> out(1);
    for (const char c : line) {
        if (c == '\t') out.emplace_back();
        else out.back() += c;
    }
    for (std::string& s : out) {
        while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
        while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    }
    return out;
}
inline bool number(const std::string& s, float& out) {
    char* end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (s.empty() || *end || !std::isfinite(v) || std::fabs(v) > 40000.f) return false;
    out = v;
    return true;
}

// One file. A bad line is left out and counted, never an error: a pack comes from other people.
inline std::vector<Row> readPack(const std::string& text, int* bad = nullptr) {
    std::vector<Row> rows;
    std::vector<std::string> head;
    std::size_t at = text.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
    while (at < text.size() && rows.size() < 20000) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.find_first_not_of(" \t\r") == std::string::npos || line[0] == '#') continue;
        const std::vector<std::string> cells = splitTabs(line);
        if (head.empty()) {
            head = cells;
            continue;
        }
        Row r;
        bool x = false, y = false, kind = false, ok = true;
        for (std::size_t i = 0; i < cells.size() && i < head.size(); ++i) {
            const std::string &h = head[i], &c = cells[i];
            float v = 0;
            if (h == "kind") {
                for (int k = 0; k < KINDS; ++k)
                    if (c == kKindNames[k]) r.kind = static_cast<Kind>(k), kind = true;
            } else if (h == "x") x = number(c, r.x);
            else if (h == "y") y = number(c, r.y);
            else if (h == "angle") ok = ok && (c.empty() || number(c, r.angle));
            else if (h == "room") ok = ok && (c.empty() || number(c, r.room));
            else if (h == "size") {
                if (c.empty()) continue;
                ok = ok && number(c, v) && v >= 1 && v <= 6;
                if (ok) r.size = static_cast<int>(v);
            } else if (h == "label") r.label = static_cast<uint32_t>(std::strtoul(c.c_str(), nullptr, 16));
            else if (h == "name") r.name = c;
            else if (h.rfind("name_", 0) == 0 && !c.empty()) r.other.emplace_back(h.substr(5), c);
        }
        if (!r.name.empty() && r.name[0] == '-') r.off = true, r.name.erase(0, 1);
        if (!x || !y || !kind || !ok || r.name.empty() || r.name.size() > 120) {
            if (bad) ++*bad;
            continue;
        }
        rows.push_back(std::move(r));
    }
    return rows;
}

// The files in the order of their names: a later pack replaces all rows of the same kind and name.
inline std::vector<Row> mergePacks(const std::vector<std::vector<Row>>& packs) {
    std::map<std::pair<int, std::string>, std::pair<std::size_t, std::vector<const Row*>>> by;
    for (std::size_t p = 0; p < packs.size(); ++p)
        for (const Row& r : packs[p]) {
            auto& slot = by[{r.kind, r.name}];
            if (slot.first != p + 1) slot = {p + 1, {}};
            slot.second.push_back(&r);
        }
    std::vector<Row> out;
    for (const auto& [key, slot] : by)
        for (const Row* r : slot.second)
            if (!r->off) out.push_back(*r);
    // the order in which they get their place on the map: big ones, then the longest streets; never depends on the view
    std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) {
        const auto rank = [](const Row& r) { return r.kind == ROUTE ? 1 : r.kind == STREET ? 2 : 0; };
        if (a.size != b.size) return a.size < b.size;
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        return a.room > b.room;
    });
    return out;
}

// How the map looks at the ground at one moment.
struct View {
    float c[4][4] = {};  // the matrix, columns first: a place on the ground to pixels of w x h, after the division by the fourth value
    float w = 0, h = 0;  // the size it works in
    float z = 0;         // height of the map's plane

    // The place (x, y) on that plane in pixels of a picture of outW x outH, y down. False, and px and py stay: it is behind the viewer, the
    // view has no size, or there is no such pixel.
    bool project(float x, float y, float outW, float outH, float& px, float& py) const {
        const auto row = [&](int r) { return c[0][r] * x + c[1][r] * y + c[2][r] * z + c[3][r]; };
        const float depth = row(3);
        if (!(depth > 0.0001f) || !(w >= 1.f) || !(h >= 1.f)) return false;
        const float right = row(0) / depth * (outW / w), down = row(1) / depth * (outH / h);
        if (!std::isfinite(right) || !std::isfinite(down)) return false;
        px = right, py = down;
        return true;
    }
};
struct Placed {
    const Row* row = nullptr;
    std::string text;
    float x = 0, y = 0;      // the middle, in pixels of the window
    float height = 0;        // of the text, in pixels
    float degrees = 0;       // clockwise on the screen
    float width = 0;
    float opacity = 1;       // fades in and out over the last part of its zoom range
    float corner[4][2] = {};
};
// A part of the picture, in pixels of the window, where the game's map page has something of its own.
struct Taken { float left = 0, top = 0, right = 0, bottom = 0; };
// What always stands on that page, measured in pictures of 2560 x 1440 (2026-12-24): the bar with the tabs, the list of markers at the left, the
// money and the key prompts at the right. The page grows with the height of the window. The box about a marker comes and goes and is not in here.
inline std::vector<Taken> mapPage(float w, float h) {
    const float u = h / 1440.f;
    return {{0, 0, w, 122 * u}, {0, 140 * u, 185 * u, 832 * u}, {w - 310 * u, 165 * u, w, 272 * u}, {w - 460 * u, 1078 * u, w, 1408 * u}};
}
// The game writes these on its map itself, at every step of the zoom: the counties and the ocean.
inline bool writtenByGame(const Row& r) { return r.kind == COUNTY || (r.kind == WATER && r.name == "Atlantic Ocean"); }
struct Options {
    std::string language = "en";
    uint32_t kinds = 0xFFFFFFFFu;  // one bit for each kind
    float scale = 1.f;             // the user's text size
    std::vector<Taken> taken;      // a name fades out before it touches one of these; it keeps its place, so no other name jumps in
    bool gameWrites = false;       // leave out what the game writes itself
};
// Width of a text of this kind with a height of 1 pixel. The drawing side gives it (and keeps what it measured).
using Measure = std::function<float(const std::string& text, const Row& row)>;

inline bool apart(const float a[4][2], const float b[4][2]) {  // two turned boxes: is there a line between them
    for (int s = 0; s < 2; ++s) {
        const auto* q = s ? b : a;
        for (int i = 0; i < 2; ++i) {
            const float nx = q[i + 1][1] - q[i][1], ny = q[i][0] - q[i + 1][0];
            float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
            for (int k = 0; k < 4; ++k) {
                const float d[2] = {a[k][0] * nx + a[k][1] * ny, b[k][0] * nx + b[k][1] * ny};
                for (int j = 0; j < 2; ++j) lo[j] = std::min(lo[j], d[j]), hi[j] = std::max(hi[j], d[j]);
            }
            if (hi[0] < lo[1] || hi[1] < lo[0]) return true;
        }
    }
    return false;
}

inline std::vector<Placed> layout(const std::vector<Row>& rows, const View& view, float winW, float winH, const Options& opt, const Measure& measure) {
    std::vector<Placed> out;
    const float ui = winH / 1080.f;
    // Names just outside the window keep their place as well: otherwise a name would jump in or out while the map is moved.
    const float margin = 360.f * ui;
    std::unordered_map<long long, std::vector<int>> grid;  // which placed names are near, in cells of 160 pixels
    const float cell = 160.f * ui;
    for (const Row& r : rows) {
        if (!(opt.kinds >> r.kind & 1u) || (opt.gameWrites && writtenByGame(r))) continue;
        float x, y, ex, ey, nx, ny;
        if (!view.project(r.x, r.y, winW, winH, x, y) || x < -margin || y < -margin || x > winW + margin || y > winH + margin) continue;
        constexpr float kStep = 20.f;  // metres: how the ground lies at this spot, also on a turned or tilted map
        if (!view.project(r.x + kStep, r.y, winW, winH, ex, ey) || !view.project(r.x, r.y + kStep, winW, winH, nx, ny)) continue;
        const float area = std::fabs((ex - x) * (ny - y) - (ey - y) * (nx - x)) / (kStep * kStep);  // pixels^2 for a square metre
        if (!(area > 1e-9f)) continue;
        const float metres = ui / std::sqrt(area);  // for a pixel of a picture 1080 high
        const bool wide = isWide(r.kind), follows = r.kind == STREET || (r.kind == WATER && r.angle != 0);  // a bay stays level
        if (metres > kShown[r.size] || (wide && metres < 3.f)) continue;
        Placed p;
        p.row = &r, p.x = x, p.y = y;
        p.opacity = std::clamp((kShown[r.size] - metres) / (kShown[r.size] * 0.12f), 0.f, 1.f);
        if (wide) p.opacity = std::min(p.opacity, std::clamp((metres - 3.f) / 0.4f, 0.f, 1.f));
        p.text = r.name;
        for (const auto& [language, text] : r.other)
            if (language == opt.language) p.text = text;
        p.height = kHeight[r.size] * ui * opt.scale;
        p.width = measure(p.text, r) * p.height;
        if (follows) {
            const float a = r.angle * 3.14159265f / 180.f;
            float ax, ay;
            if (!view.project(r.x + std::cos(a) * kStep, r.y + std::sin(a) * kStep, winW, winH, ax, ay)) continue;
            // the straight piece of the street, in pixels in its own direction
            if (r.room > 0 && p.width > r.room * 1.4f * std::hypot(ax - x, ay - y) / kStep) continue;
            p.degrees = std::atan2(ay - y, ax - x) * 180.f / 3.14159265f;
            if (p.degrees > 90.f) p.degrees -= 180.f;
            if (p.degrees <= -90.f) p.degrees += 180.f;
        }
        const float pad = 6.f * ui, hw = p.width / 2 + pad, hh = p.height * 0.575f + pad / 2;
        const float t = p.degrees * 3.14159265f / 180.f, co = std::cos(t), si = std::sin(t);
        const float at[4][2] = {{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
        float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
        for (int i = 0; i < 4; ++i) {
            p.corner[i][0] = x + at[i][0] * co - at[i][1] * si, p.corner[i][1] = y + at[i][0] * si + at[i][1] * co;
            for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], p.corner[i][k]), hi[k] = std::max(hi[k], p.corner[i][k]);
        }
        const int c0 = static_cast<int>(std::floor(lo[0] / cell)), c1 = static_cast<int>(std::floor(hi[0] / cell));
        const int r0 = static_cast<int>(std::floor(lo[1] / cell)), r1 = static_cast<int>(std::floor(hi[1] / cell));
        bool free = true;
        for (int cy = r0; cy <= r1 && free; ++cy)
            for (int cx = c0; cx <= c1 && free; ++cx) {
                const auto it = grid.find(static_cast<long long>(cy) * 100000 + cx);
                if (it == grid.end()) continue;
                for (const int o : it->second)
                    if (!apart(p.corner, out[static_cast<std::size_t>(o)].corner)) { free = false; break; }
            }
        for (const Placed& o : out)  // the same street or motorway not twice side by side
            if (free && o.row->name == r.name && std::hypot(o.x - x, o.y - y) < 260.f * ui) free = false;
        if (!free) continue;
        for (int cy = r0; cy <= r1; ++cy)
            for (int cx = c0; cx <= c1; ++cx) grid[static_cast<long long>(cy) * 100000 + cx].push_back(static_cast<int>(out.size()));
        for (const Taken& t0 : opt.taken) {
            const float away = std::max({t0.left - hi[0], lo[0] - t0.right, t0.top - hi[1], lo[1] - t0.bottom});
            p.opacity = std::min(p.opacity, std::clamp(away / (24.f * ui), 0.f, 1.f));
        }
        out.push_back(std::move(p));
    }
    if (!opt.taken.empty()) out.erase(std::remove_if(out.begin(), out.end(), [](const Placed& p) { return p.opacity <= 0; }), out.end());
    return out;
}

}  // namespace vhmaplabels
