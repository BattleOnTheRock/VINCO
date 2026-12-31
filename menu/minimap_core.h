// The menu's own minimap (2026-12-24), the part that thinks: which spots of the world to ask for a road, how many questions a tick may
// cost, how single points become roads, and how the ground lies on the map. No game, no drawing: tests/minimaptest.cpp runs it on a made-up
// town. menu/minimap_draw.h draws what comes out, menu/minimap_widget.inc asks the game.
//
// The ground is drawn by us. The game's own map is a picture of the game's, so it is neither read nor copied. What the game answers at run
// time is one question: "where is the nearest point of a road, and which way does the road go there". From some hundred such points around you
// the roads are put together again, kept while you are near, and thrown away behind you. Nothing of it is written to the disk.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace vhminimap {

struct Spot { float x = 0.f, y = 0.f; };
inline Spot operator+(Spot a, Spot b) { return {a.x + b.x, a.y + b.y}; }
inline Spot operator-(Spot a, Spot b) { return {a.x - b.x, a.y - b.y}; }
inline Spot operator*(Spot a, float k) { return {a.x * k, a.y * k}; }
inline float dot(Spot a, Spot b) { return a.x * b.x + a.y * b.y; }
inline float cross(Spot a, Spot b) { return a.x * b.y - a.y * b.x; }
inline float length(Spot a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline float apart(Spot a, Spot b) { return length(a - b); }
// Only the bearing of A, as a step of length one. Next to nothing has no bearing: that is north.
inline Spot unit(Spot a) {
    const bool points = std::max(std::fabs(a.x), std::fabs(a.y)) > 1e-4f;
    const float bearing = points ? std::atan2(a.x, a.y) : 0.f;
    return {std::sin(bearing), std::cos(bearing)};
}

// ---- What a tick may cost ------------------------------------------------------------------------------------------------
// Time is put aside every tick and spent on questions. How long one takes is measured while they are asked, so a game that answers slowly
// is asked less often, and never more than `kMost` times in one tick.
class Budget {
public:
    static constexpr int kMost = 24;
    void tick(float microseconds) { purse_ = std::min(purse_ + microseconds, microseconds * 3.f); }
    int may() const { return std::clamp(static_cast<int>(purse_ / std::max(each_, 0.5f)), 0, kMost); }
    void told(int asked, float microseconds) {
        if (asked <= 0) return;
        purse_ -= microseconds;
        // One long tick (another program had the processor) must not count for ever, a run of them must.
        const float one = std::min(microseconds / static_cast<float>(asked), each_ * 4.f + 5.f);
        each_ += (one - each_) * 0.12f;
        ++ticks_, all_ += static_cast<uint64_t>(asked), time_ += microseconds, worst_ = std::max(worst_, microseconds);
    }
    float each() const { return each_; }      // microseconds for one question, as it is now
    uint64_t asked() const { return all_; }
    double time() const { return time_; }     // microseconds, all together
    float worst() const { return worst_; }    // of one tick
    uint64_t ticks() const { return ticks_; }  // in which something was asked
    void forgetNumbers() { all_ = ticks_ = 0, time_ = 0, worst_ = 0; }

private:
    float purse_ = 0.f, each_ = 12.f, worst_ = 0.f;
    uint64_t all_ = 0, ticks_ = 0;
    double time_ = 0.0;
};

// ---- Points of roads and the roads made of them -----------------------------------------------------------------------------
enum Class : uint8_t { LANE, STREET, MAIN, MOTORWAY, kClasses };
constexpr float kWide[kClasses] = {5.f, 9.f, 12.f, 15.f};  // metres, as drawn

struct Node {
    Spot at, way;                    // way: along the road, length 1; which of the two directions says nothing
    float z = 0.f;
    uint32_t street = 0;             // the game's code of the street, 0: it has no name or was not asked yet
    uint8_t kind = STREET;
    bool used = false, named = false;  // named: the game was asked
    int next[2] = {-1, -1};          // the neighbour along way and against it, as this one sees it
    bool fresh = false;              // its neighbours have to be looked for again
    uint8_t tries[2] = {0, 0};       // how often somebody looked for the missing neighbour out there
};
struct Road {
    std::vector<Spot> at;
    float z = 0.f;
    uint32_t street = 0;
    uint8_t kind = STREET;
    Spot low, high;  // the box around it
};

// One question for the game, and what its answer is for.
struct Question {
    enum What : uint8_t { NOTHING, ROAD, NAME } what = NOTHING;
    Spot at;
    float z = 0.f;
    int tile = -1, node = -1;  // who asked
    uint8_t side = 0;
};

class Roads {
public:
    static constexpr float kTile = 200.f;     // metres: the world lies in squares of that size
    static constexpr int kAsks = 1 + 4 + 16;  // of one square: its middle, then finer, to 50 m
    static constexpr int kFine = 64;          // then to 25 m, when nothing else is to be done
    static constexpr float kReach = 140.f;    // no two neighbours lie farther apart
    static constexpr size_t kMostNodes = 3000;

    void clear() {
        nodes_.clear(), free_.clear(), grid_.clear(), tiles_.clear(), roads_.clear(), names_.clear(), ends_.clear();
        live_ = 0, changed_ = false, freshAt_ = 0, ++version_;
    }

    // The next question, the most useful one first: near before far, a road that ends in nothing before an empty square. NOTHING: all is known.
    // FOCUS: where the picture is needed most (a little ahead of you), REACH: how far.
    Question next(Spot focus, float z, float reach) {
        keepTiles(focus, reach);
        Question q;
        float best = 1e9f;
        // a name for what was found
        for (size_t i = 0; i < names_.size(); ++i) {
            const Node& n = nodes_[static_cast<size_t>(names_[i])];
            const float s = apart(n.at, focus) - 30.f;
            if (!n.used || n.named || s >= best) continue;
            best = s, q = {Question::NAME, n.at, n.z, -1, names_[i], 0};
        }
        for (size_t t = 0; t < tiles_.size(); ++t) {
            Tile& tile = tiles_[t];
            const float away = std::max(0.f, apart(middle(tile), focus) - kTile * 0.5f);
            if (away > reach) continue;
            while (tile.step < kAsks + kFine && proven(tile, tile.step)) ++tile.step;
            if (tile.step >= kAsks + kFine) continue;
            const float s = away + (tile.step == 0 ? 0.f : tile.step < 5 ? 25.f : tile.step < kAsks ? 60.f : 100000.f);
            if (s >= best) continue;
            float half;
            best = s, q = {Question::ROAD, cell(tile, tile.step, half), z, static_cast<int>(t), -1, 0};
        }
        // a road that ends here: is there more of it out there
        for (const int i : ends_) {
            const Node& n = nodes_[static_cast<size_t>(i)];
            if (!n.used || n.fresh) continue;
            const float s = apart(n.at, focus) + 10.f;
            if (s >= best || s > reach) continue;
            for (int side = 0; side < 2; ++side) {
                static constexpr float kOut[4] = {24.f, 48.f, 80.f, 115.f};
                if (n.next[side] >= 0 || n.tries[side] >= 4) continue;
                best = s, q = {Question::ROAD, n.at + n.way * (side ? -kOut[n.tries[side]] : kOut[n.tries[side]]), n.z, -1, i, static_cast<uint8_t>(side)};
                break;
            }
        }
        if (q.what == Question::ROAD && q.tile >= 0) q.z = heightNear(q.at, z);
        return q;
    }
    // The answer to a ROAD question. FOUND false: the game knows no road there at all.
    void road(const Question& q, bool found, Spot at, float z, Spot way) {
        if (q.tile >= 0 && q.tile < static_cast<int>(tiles_.size())) {
            Tile& tile = tiles_[static_cast<size_t>(q.tile)];
            tile.empty.push_back({q.at, found ? apart(q.at, at) : 1e6f});
            ++tile.step;
        }
        if (q.node >= 0 && q.node < static_cast<int>(nodes_.size())) ++nodes_[static_cast<size_t>(q.node)].tries[q.side & 1];
        if (found) add(at, z, way);
    }
    void name(const Question& q, uint32_t street, uint8_t kind) {
        names_.erase(std::remove(names_.begin(), names_.end(), q.node), names_.end());
        if (q.node < 0 || q.node >= static_cast<int>(nodes_.size())) return;
        Node& n = nodes_[static_cast<size_t>(q.node)];
        if (!n.used) return;
        n.named = true, n.street = street, n.kind = kind;
        changed_ = true;
    }
    int add(Spot at, float z, Spot way) {
        for (const int i : around(at, 6.f)) {
            const Node& n = nodes_[static_cast<size_t>(i)];
            if (apart(n.at, at) < 3.f && std::fabs(n.z - z) < 5.f) return i;
        }
        if (live_ >= kMostNodes) return -1;
        int i;
        if (free_.empty()) i = static_cast<int>(nodes_.size()), nodes_.emplace_back();
        else i = free_.back(), free_.pop_back(), nodes_[static_cast<size_t>(i)] = Node{};
        Node& n = nodes_[static_cast<size_t>(i)];
        n.at = at, n.z = z, n.way = unit(way), n.used = n.fresh = true;
        grid_[key(at)].push_back(i);
        ++live_, names_.push_back(i);
        for (const int k : around(at, kReach)) nodes_[static_cast<size_t>(k)].fresh = true;
        changed_ = true;
        return i;
    }

    // Looks for neighbours, at most MOST points in one go. Then, when nothing is left to be looked for, the roads are made anew.
    // True: roads() is new.
    bool work(int most) {
        size_t looked = 0;
        for (; looked < nodes_.size() && most > 0; ++looked, freshAt_ = (freshAt_ + 1) % std::max<size_t>(nodes_.size(), 1)) {
            Node& n = nodes_[freshAt_ % nodes_.size()];
            if (!n.used || !n.fresh) continue;
            n.fresh = false, --most;
            for (int side = 0; side < 2; ++side) {
                const int was = n.next[side];
                n.next[side] = neighbour(static_cast<int>(freshAt_ % nodes_.size()), side);
                changed_ = changed_ || was != n.next[side];
            }
        }
        if (!changed_ || looked < nodes_.size()) return false;
        changed_ = false;
        build();
        return true;
    }
    const std::vector<Road>& roads() const { return roads_; }
    const std::vector<Node>& nodes() const { return nodes_; }
    size_t live() const { return live_; }
    size_t squares() const { return tiles_.size(); }
    uint32_t version() const { return version_; }  // another number: roads() is another
    // How much of the ground within REACH has been asked for, 0 to 1 (without the finest step).
    float known(Spot focus, float reach) const {
        int all = 0, done = 0;
        for (const Tile& t : tiles_)
            if (apart(middle(t), focus) - kTile * 0.5f <= reach) all += kAsks, done += std::min(t.step, kAsks);
        return all ? static_cast<float>(done) / static_cast<float>(all) : 0.f;
    }

private:
    struct Empty { Spot at; float away; };  // no road nearer than that
    struct Tile {
        int cx = 0, cy = 0, step = 0;
        std::vector<Empty> empty;
    };
    static Spot middle(const Tile& t) { return {(static_cast<float>(t.cx) + 0.5f) * kTile, (static_cast<float>(t.cy) + 0.5f) * kTile}; }
    // The square that question number STEP asks for: 1 of 200 m, 4 of 100, 16 of 50, 64 of 25.
    static Spot cell(const Tile& t, int step, float& half) {
        int side = 1, from = 0;
        while (step >= from + side * side) from += side * side, side *= 2;
        const float size = kTile / static_cast<float>(side);
        const int k = step - from;
        half = size * 0.70711f;
        return {static_cast<float>(t.cx) * kTile + (static_cast<float>(k % side) + 0.5f) * size, static_cast<float>(t.cy) * kTile + (static_cast<float>(k / side) + 0.5f) * size};
    }
    static bool proven(const Tile& t, int step) {  // an earlier answer has shown that there is no road in that square
        float half;
        const Spot c = cell(t, step, half);
        for (const Empty& e : t.empty)
            if (apart(c, e.at) + half <= e.away) return true;
        return false;
    }
    void keepTiles(Spot focus, float reach) {
        const int x0 = floorOf(focus.x - reach), x1 = floorOf(focus.x + reach), y0 = floorOf(focus.y - reach), y1 = floorOf(focus.y + reach);
        const float gone = reach * 1.5f + kTile * 1.5f;
        if (!tiles_.empty() && std::none_of(tiles_.begin(), tiles_.end(), [&](const Tile& t) { return apart(middle(t), focus) <= gone; })) clear();  // somewhere else altogether
        bool dropped = false;
        for (size_t i = 0; i < tiles_.size();) {
            if (apart(middle(tiles_[i]), focus) <= gone) { ++i; continue; }
            tiles_[i] = std::move(tiles_.back()), tiles_.pop_back(), dropped = true;
        }
        if (dropped)
            for (size_t i = 0; i < nodes_.size(); ++i)
                if (nodes_[i].used && !tileOf(floorOf(nodes_[i].at.x), floorOf(nodes_[i].at.y)) && apart(nodes_[i].at, focus) > gone) drop(static_cast<int>(i));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                Tile t;
                t.cx = x, t.cy = y;
                if (apart(middle(t), focus) - kTile * 0.71f <= reach && !tileOf(x, y)) tiles_.push_back(std::move(t));
            }
    }
    const Tile* tileOf(int x, int y) const {
        for (const Tile& t : tiles_)
            if (t.cx == x && t.cy == y) return &t;
        return nullptr;
    }
    static int floorOf(float v) { return static_cast<int>(std::floor(v / kTile)); }

    static constexpr float kCell = 50.f;
    static uint64_t key(Spot p, int dx = 0, int dy = 0) {
        const auto x = static_cast<uint32_t>(static_cast<int>(std::floor(p.x / kCell)) + dx), y = static_cast<uint32_t>(static_cast<int>(std::floor(p.y / kCell)) + dy);
        return static_cast<uint64_t>(x) << 32 | y;
    }
    const std::vector<int>& around(Spot p, float reach) const {
        static thread_local std::vector<int> out;
        out.clear();
        const int r = static_cast<int>(std::ceil(reach / kCell));
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                const auto it = grid_.find(key(p, dx, dy));
                if (it == grid_.end()) continue;
                for (const int i : it->second)
                    if (apart(nodes_[static_cast<size_t>(i)].at, p) <= reach) out.push_back(i);
            }
        return out;
    }
    float heightNear(Spot p, float otherwise) const {  // the nearest point we know, so that a bridge is asked for at its own height
        float best = 1e9f, z = otherwise;
        for (const int i : around(p, 90.f))
            if (const float d = apart(nodes_[static_cast<size_t>(i)].at, p); d < best) best = d, z = nodes_[static_cast<size_t>(i)].z;
        return z;
    }
    void drop(int i) {
        Node& n = nodes_[static_cast<size_t>(i)];
        for (const int o : around(n.at, kReach))  // only those that near can have it as their neighbour
            for (int& k : nodes_[static_cast<size_t>(o)].next) if (k == i) k = -1, nodes_[static_cast<size_t>(o)].fresh = true;
        auto& at = grid_[key(n.at)];
        at.erase(std::remove(at.begin(), at.end(), i), at.end());
        if (at.empty()) grid_.erase(key(n.at));
        names_.erase(std::remove(names_.begin(), names_.end(), i), names_.end());
        n = Node{};
        free_.push_back(i), --live_, changed_ = true;
    }

    // The point the road goes on to from point I on that side, -1 none. How well another one fits: its distance, made longer by how far it lies
    // off the line of either road. So the next point of the same lane wins over one of the lane beside it that is nearer.
    static float fit(const Node& a, int side, const Node& b) {
        const Spot v = b.at - a.at;
        const float d = length(v);
        if (d < 1.f || d > kReach || std::fabs(a.z - b.z) > 3.f + d * 0.35f) return 1e9f;
        const float along = dot(v, a.way) / d * (side ? -1.f : 1.f), there = std::fabs(dot(v, b.way)) / d;
        // A bend turns both by about the same; near ones may lie at a wider angle, since the points stand closer in a bend.
        const float least = d < 28.f ? 0.62f : d < 60.f ? 0.80f : 0.93f;
        if (along < least || there < least) return 1e9f;
        float s = d * (1.f + 7.f * (1.f - along) + 7.f * (1.f - there));
        if (a.street && b.street && a.street != b.street) s = s * 1.35f + 6.f;
        if (a.named && b.named && (a.street != 0) != (b.street != 0)) s = s * 1.25f + 4.f;  // a yard beside a street
        return s;
    }
    int neighbour(int i, int side) const {
        const Node& a = nodes_[static_cast<size_t>(i)];
        float best = 1e8f;
        int found = -1;
        for (const int k : around(a.at, kReach)) {
            if (k == i) continue;
            if (const float s = fit(a, side, nodes_[static_cast<size_t>(k)]); s < best) best = s, found = k;
        }
        return found;
    }
    // The side of B that points to A.
    static int sideTo(const Node& b, const Node& a) { return dot(a.at - b.at, b.way) >= 0.f ? 0 : 1; }
    bool both(int i, int side) const {  // they see each other
        const int k = nodes_[static_cast<size_t>(i)].next[side];
        if (k < 0) return false;
        const Node &a = nodes_[static_cast<size_t>(i)], &b = nodes_[static_cast<size_t>(k)];
        return b.used && b.next[sideTo(b, a)] == i;
    }

    // Where a road that has no neighbour on that side ends: at another road that crosses its way, or a little farther.
    bool ending(int i, int side, Spot& out) const {
        const Node& a = nodes_[static_cast<size_t>(i)];
        const Spot way = side ? a.way * -1.f : a.way;
        constexpr float kMost = 75.f;
        float best = kMost;
        bool hit = false;
        for (const int k : around(a.at, kMost + 70.f)) {
            if (k == i) continue;
            const Node& c = nodes_[static_cast<size_t>(k)];
            for (int s = 0; s < 2; ++s) {
                if (!both(k, s) || c.next[s] == i) continue;
                const Node& d = nodes_[static_cast<size_t>(c.next[s])];
                const Spot u = d.at - c.at;
                const float w = cross(way, u);
                if (std::fabs(w) < 0.25f * length(u)) continue;  // it runs beside us
                const float t = cross(c.at - a.at, u) / w, v = cross(c.at - a.at, way) / w;
                if (t > 0.5f && t < best && v >= -0.02f && v <= 1.02f && std::fabs(c.z - a.z) < 6.f) best = t, hit = true;
            }
        }
        if (!hit) {  // one that sees us, though we see another: it joins from the side
            const int k = a.next[side];
            if (k >= 0 && nodes_[static_cast<size_t>(k)].used && apart(a.at, nodes_[static_cast<size_t>(k)].at) < 70.f) return out = nodes_[static_cast<size_t>(k)].at, true;
            best = 7.f;
        }
        out = a.at + way * best;
        return hit;
    }
    // A bend between two points, by the direction the road has at each.
    static void bend(std::vector<Spot>& to, const Node& a, int sideOut, const Node& b, int sideIn) {
        const Spot v = b.at - a.at;
        const float d = length(v);
        const Spot from = sideOut ? a.way * -1.f : a.way, into = sideIn ? b.way : b.way * -1.f, line = v * (1.f / std::max(d, 0.01f));
        const float turned = std::max(std::acos(std::clamp(dot(from, line), -1.f, 1.f)), std::acos(std::clamp(dot(into, line), -1.f, 1.f)));
        const int parts = turned < 0.10f || d < 8.f ? 1 : turned < 0.28f ? 2 : 4;
        for (int i = 1; i < parts; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(parts), t2 = t * t, t3 = t2 * t;
            to.push_back(a.at * (2 * t3 - 3 * t2 + 1) + from * (d * (t3 - 2 * t2 + t)) + b.at * (-2 * t3 + 3 * t2) + into * (d * (t3 - t2)));
        }
        to.push_back(b.at);
    }
    void build() {
        roads_.clear(), ends_.clear();
        for (size_t i = 0; i < nodes_.size(); ++i)
            if (const Node& n = nodes_[i]; n.used && ((n.next[0] < 0 && n.tries[0] < 4) || (n.next[1] < 0 && n.tries[1] < 4))) ends_.push_back(static_cast<int>(i));
        static thread_local std::vector<uint8_t> done;
        done.assign(nodes_.size(), 0);
        for (int loops = 0; loops < 2; ++loops)  // first those that begin somewhere, then the rings
            for (size_t i = 0; i < nodes_.size(); ++i) {
                if (!nodes_[i].used || done[i]) continue;
                const bool open0 = !both(static_cast<int>(i), 0), open1 = !both(static_cast<int>(i), 1);
                if (!loops && !open0 && !open1) continue;
                walk(static_cast<int>(i), open0 ? 1 : 0, !loops, done);
            }
        ++version_;
    }
    void walk(int from, int side, bool begins, std::vector<uint8_t>& done) {
        Road r;
        int i = from, count = 0;
        float z = 0.f;
        static thread_local std::vector<std::pair<uint32_t, int>> streets;
        int kinds[kClasses] = {};
        streets.clear();
        if (begins) {
            Spot e;
            ending(i, 1 - side, e);
            r.at.push_back(e);
        }
        r.at.push_back(nodes_[static_cast<size_t>(i)].at);
        for (;;) {
            const Node& n = nodes_[static_cast<size_t>(i)];
            done[static_cast<size_t>(i)] = 1, z += n.z, ++count;
            if (n.named) {
                ++kinds[std::min<int>(n.kind, kClasses - 1)];
                const auto it = std::find_if(streets.begin(), streets.end(), [&](const auto& s) { return s.first == n.street; });
                if (it == streets.end()) streets.push_back({n.street, 1});
                else ++it->second;
            }
            if (!both(i, side)) {
                Spot e;
                ending(i, side, e);
                r.at.push_back(e);
                break;
            }
            const int k = n.next[side];
            const Node& b = nodes_[static_cast<size_t>(k)];
            const int in = sideTo(b, n);
            bend(r.at, n, side, b, in);
            if (done[static_cast<size_t>(k)]) break;  // a ring is closed
            i = k, side = 1 - in;
        }
        int most = 0;
        for (const auto& [street, n] : streets)
            if (street && n > most) most = n, r.street = street;
        int best = -1;
        for (int k = 0; k < kClasses; ++k)
            if (kinds[k] && (best < 0 || kinds[k] >= kinds[best])) best = k;
        r.kind = static_cast<uint8_t>(best < 0 ? STREET : best), r.z = z / static_cast<float>(count);
        r.low = r.high = r.at[0];
        for (const Spot& p : r.at) r.low = {std::min(r.low.x, p.x), std::min(r.low.y, p.y)}, r.high = {std::max(r.high.x, p.x), std::max(r.high.y, p.y)};
        roads_.push_back(std::move(r));
    }

    std::vector<Node> nodes_;
    std::vector<int> free_, names_, ends_;  // ends_: roads that end in nothing, and nobody has looked out there often enough
    std::unordered_map<uint64_t, std::vector<int>> grid_;
    std::vector<Tile> tiles_;
    std::vector<Road> roads_;
    size_t live_ = 0, freshAt_ = 0;
    uint32_t version_ = 0;
    bool changed_ = false;
};

// How important a street is, by its name. The game gives no width that is known, so the word has to do: a numbered route or an expressway is
// a motorway, a boulevard or parkway a main road. Null: a road without a name, a yard or a track.
inline uint8_t classOf(const char* name) {
    if (!name || !*name) return LANE;
    const auto has = [name](const char* word) {
        for (const char* p = name; *p; ++p) {
            const char *a = p, *b = word;
            while (*b && *a == *b) ++a, ++b;
            if (!*b) return true;
        }
        return false;
    };
    const auto begins = [name](const char* word) {
        const char* a = name;
        while (*word && *a == *word) ++a, ++word;
        return !*word;
    };
    if (begins("US-") || begins("I-") || begins("SR-") || begins("SR ") || has("Expy") || has("Expressway") || has("Causeway") || has("Cswy") || has("Tpke") || has("Turnpike") || has("Hwy") ||
        has("Highway") || has("Fwy") || has("Freeway") || has("Interstate"))
        return MOTORWAY;
    return has("Blvd") || has("Boulevard") || has("Pkwy") || has("Parkway") || has("Bridge") || has("Brg") ? MAIN : STREET;
}

// ---- Water ------------------------------------------------------------------------------------------------------------------
// The game answers how high the ground is, for any spot of the map, from a rough table. Whether that table tells sea from land nobody has
// checked, so it is checked while you play: some waters and some streets whose places we know are asked first, and only when the two kinds
// give clearly different heights is water drawn at all.
class WaterRule {
public:
    static constexpr int kLeast = 16;  // answers of each kind
    void told(bool water, float height) {
        if (std::isfinite(height)) (water ? wet_ : dry_).push_back(height);
    }
    // 1: there is a height that parts them, 0: not enough answers yet, -1: there is none, and no water is drawn.
    int judge() {
        if (static_cast<int>(wet_.size()) < kLeast || static_cast<int>(dry_.size()) < kLeast) return 0;
        std::sort(wet_.begin(), wet_.end()), std::sort(dry_.begin(), dry_.end());
        const float high = wet_[wet_.size() * 9 / 10], low = dry_[dry_.size() / 20];  // nine of ten waters below, nineteen of twenty streets above
        if (!(low - high > 0.35f)) return -1;
        level_ = high + (low - high) * 0.4f;
        return 1;
    }
    bool wet(float height) const { return std::isfinite(height) && height <= level_; }
    float level() const { return level_; }
    size_t answers() const { return wet_.size() + dry_.size(); }

private:
    std::vector<float> wet_, dry_;
    float level_ = 0.f;
};

// The heights around you, one every 50 m, and the water between them as filled shapes.
class Water {
public:
    static constexpr float kStep = 50.f;
    void clear() { heights_.clear(), shapes_.clear(), changed_ = false, bx_ = 1 << 30; }
    // The next spot to ask, the nearest first. False: all of them are known.
    bool next(Spot focus, float reach, Spot& at) {
        const int cx = static_cast<int>(std::lround(focus.x / kStep)), cy = static_cast<int>(std::lround(focus.y / kStep)), most = static_cast<int>(reach / kStep) + 1;
        if (cx != cx_ || cy != cy_) cx_ = cx, cy_ = cy, ring_ = 0;
        for (; ring_ <= most; ++ring_)
            for (int k = 0; k < std::max(1, ring_ * 8); ++k) {
                const int side = ring_ ? k / (ring_ * 2) : 0, along = ring_ ? k % (ring_ * 2) - ring_ : 0;
                const int x = cx + (side == 0 ? along : side == 1 ? ring_ : side == 2 ? -along : -ring_), y = cy + (side == 0 ? -ring_ : side == 1 ? along : side == 2 ? ring_ : -along);
                if (heights_.count(key(x, y))) continue;
                return at = {static_cast<float>(x) * kStep, static_cast<float>(y) * kStep}, true;
            }
        return false;
    }
    void told(Spot at, float height) {
        heights_[key(static_cast<int>(std::lround(at.x / kStep)), static_cast<int>(std::lround(at.y / kStep)))] = height, changed_ = true;
    }
    // The shapes anew when something was told, or when you are somewhere else (they reach only as far as the map around the last place,
    // and on the way back every height may still be known): convex, in the world. Squares full of water side by side are one shape.
    // True: they are new.
    bool build(Spot focus, float reach, float level) {
        const int cx = static_cast<int>(std::lround(focus.x / kStep)), cy = static_cast<int>(std::lround(focus.y / kStep)), most = static_cast<int>(reach / kStep) + 1;
        if (!changed_ && cx == bx_ && cy == by_ && most == bmost_) return false;
        changed_ = false, shapes_.clear(), bx_ = cx, by_ = cy, bmost_ = most;
        const float gone = reach * 1.6f + 200.f;
        for (auto it = heights_.begin(); it != heights_.end();) {
            const Spot p{static_cast<float>(static_cast<int32_t>(it->first >> 32)) * kStep, static_cast<float>(static_cast<int32_t>(it->first)) * kStep};
            if (apart(p, focus) > gone) it = heights_.erase(it);
            else ++it;
        }
        for (int y = cy - most; y < cy + most; ++y) {
            int from = 0, many = 0;
            const auto flush = [&] {
                if (many) shapes_.push_back({at(from, y), at(from + many, y), at(from + many, y + 1), at(from, y + 1)});
                many = 0;
            };
            for (int x = cx - most; x < cx + most; ++x) {
                float h[4];
                const bool all = height(x, y, h[0]) && height(x + 1, y, h[1]) && height(x + 1, y + 1, h[2]) && height(x, y + 1, h[3]);
                int wet = 0;
                for (int i = 0; i < 4 && all; ++i) wet += h[i] <= level;
                if (wet == 4) {
                    if (!many++) from = x;
                    continue;
                }
                flush();
                if (!wet) continue;
                // the shore runs through this square: between two corners where the height would be the level
                const Spot c[4] = {at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1)};
                std::vector<Spot> s;
                for (int i = 0; i < 4; ++i) {
                    const int k = (i + 1) % 4;
                    if (h[i] <= level) s.push_back(c[i]);
                    if ((h[i] <= level) != (h[k] <= level)) s.push_back(c[i] + (c[k] - c[i]) * std::clamp((level - h[i]) / (h[k] - h[i]), 0.12f, 0.88f));
                }
                shapes_.push_back(std::move(s));
            }
            flush();
        }
        return true;
    }
    const std::vector<std::vector<Spot>>& shapes() const { return shapes_; }
    size_t known() const { return heights_.size(); }

private:
    static uint64_t key(int x, int y) { return static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32 | static_cast<uint32_t>(y); }
    static Spot at(int x, int y) { return {static_cast<float>(x) * kStep, static_cast<float>(y) * kStep}; }
    bool height(int x, int y, float& h) const {
        const auto it = heights_.find(key(x, y));
        return it != heights_.end() && (h = it->second, true);
    }
    std::unordered_map<uint64_t, float> heights_;
    std::vector<std::vector<Spot>> shapes_;
    int cx_ = 1 << 30, cy_ = 0, ring_ = 0;
    int bx_ = 1 << 30, by_ = 0, bmost_ = 0;  // where and how far the shapes were made last
    bool changed_ = false;
};

// ---- How the ground lies on the map -------------------------------------------------------------------------------------------
// Places on the map: the middle is 0, 0, the edge 1, u to the right and v down. `up` is the direction of the world that points up.
struct View {
    Spot me, up{0.f, 1.f};
    float metres = 150.f;  // from the middle to the edge
    float tilt = 0.f;      // 0 seen from above .. 1 laid back
    float down = 0.f;      // how far below the middle you stand
    static constexpr float kFar = 3.f;  // how far off the eye is, in half maps

    float lean() const { return tilt * 0.70f; }  // radians
    // False: so far behind you that it has no place. SIZE: how much larger or smaller things look there.
    bool place(Spot world, float& u, float& v, float& size) const {
        const Spot d = (world - me) * (1.f / metres);
        const float ahead = dot(d, up), right = d.x * up.y - d.y * up.x;
        const float k = 1.f + ahead * std::sin(lean()) / kFar;
        if (k < 0.18f) return false;
        size = 1.f / k, u = right / k, v = down - ahead * std::cos(lean()) / k;
        return true;
    }
    // The other way: which spot of the world lies there.
    Spot world(float u, float v) const {
        const float s = std::sin(lean()) / kFar, y = down - v, ahead = y / std::max(0.05f, std::cos(lean()) - y * s), right = u * (1.f + ahead * s);
        return me + (up * ahead + Spot{up.y, -up.x} * right) * metres;
    }
    // How far the farthest corner of the map lies from you, in metres.
    float reach() const { return std::max(apart(me, world(-0.75f, -1.f)), std::max(apart(me, world(0.75f, -1.f)), apart(me, world(1.f, 1.f)))); }
};

// Metres from the middle to the edge, by what you do. CHOICE 0 very close .. 4 very far.
inline float metresFor(float kph, bool inVehicle, bool flying, float height, int choice, bool bySpeed) {
    static constexpr float kStep[5] = {0.60f, 0.78f, 1.f, 1.35f, 1.80f};
    const float k = kStep[std::clamp(choice, 0, 4)];
    float m = inVehicle ? 135.f : 85.f;
    if (bySpeed) {
        const float v = std::max(0.f, kph);
        if (flying) m = 230.f + std::min(std::max(0.f, height), 400.f) * 0.55f + v * 0.35f;
        else if (inVehicle) m = 105.f + std::min(v, 260.f) * 1.05f;
        else m = 78.f + std::min(v, 30.f) * 0.9f;
    } else if (flying) m = 320.f;
    return std::clamp(m * k, 45.f, 620.f);
}

// A value on its way to another: RATE of the way in a second. The clock counts, not the pictures.
inline float toward(float now, float to, float rate, float seconds) { return now + (to - now) * (1.f - std::exp(-rate * std::max(0.f, seconds))); }

// What only trembles does not move the map: a new value counts when it is LEAST away from the one that is shown.
struct Calm {
    float shown = 0.f;
    bool any = false;
    float of(float v, float least) {
        if (!any || std::fabs(v - shown) >= least) shown = v, any = true;
        return shown;
    }
};
struct CalmSpot {
    Spot shown;
    bool any = false;
    Spot of(Spot v, float least) {
        if (!any || apart(v, shown) >= least) shown = v, any = true;
        return shown;
    }
};

// Somebody on the map: read a few times a second, shown in every picture. Between two readings they go on as they went.
struct Mover {
    Spot shown, read, speed;
    uint64_t at = 0;  // milliseconds, of the last reading
    void told(Spot now, uint64_t ms) {
        const float seconds = static_cast<float>(ms - at) / 1000.f;
        if (!at || seconds > 1.5f || apart(now, read) > 40.f + 90.f * seconds) shown = now, speed = {};  // new, or set down somewhere else
        else if (seconds > 0.01f) speed = speed * 0.35f + (now - read) * (0.65f / seconds);
        if (length(speed) < 0.25f) speed = {};
        read = now, at = ms;
    }
    // SECONDS since the last picture. What is shown goes at the same speed, so it does not trail behind; only the rest is caught up with.
    Spot now(uint64_t ms, float seconds) {
        const float since = static_cast<float>(ms - at) / 1000.f;
        const Spot to = read + speed * std::min(since, 0.6f);
        if (since < 0.6f) shown = shown + speed * std::max(0.f, seconds);
        shown = apart(shown, to) < 0.05f ? to : shown + (to - shown) * (1.f - std::exp(-9.f * std::max(0.f, seconds)));
        return shown;
    }
};

// ---- The edge ------------------------------------------------------------------------------------------------------------------
// The outline of the map, as a convex polygon of points round 0, 0: a circle, or a square with round corners.
inline std::vector<Spot> outline(bool square, float inset = 0.f) {
    std::vector<Spot> p;
    const float r = 1.f - inset;
    if (!square) {
        for (int i = 0; i < 64; ++i) p.push_back({r * std::cos(6.2831853f * static_cast<float>(i) / 64.f), r * std::sin(6.2831853f * static_cast<float>(i) / 64.f)});
        return p;
    }
    const float round = std::max(0.02f, 0.24f - inset);
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < 10; ++i) {
            const float a = 1.5707963f * (static_cast<float>(k) + static_cast<float>(i) / 9.f);
            const Spot m{(k == 0 || k == 3 ? 1.f : -1.f) * (r - round), (k < 2 ? 1.f : -1.f) * (r - round)};
            p.push_back({m.x + round * std::cos(a), m.y + round * std::sin(a)});
        }
    return p;
}
// How far out a place is: below 1 inside, 1 on the edge.
inline float outness(bool square, float u, float v) {
    if (!square) return std::sqrt(u * u + v * v);
    constexpr float kRound = 0.24f;
    const float x = std::fabs(u) - (1.f - kRound), y = std::fabs(v) - (1.f - kRound);
    if (x <= 0.f || y <= 0.f) return std::max(std::fabs(u), std::fabs(v));
    return 1.f - kRound + std::sqrt(x * x + y * y);
}
// A place outside is put on the edge, in the direction it lies in. True: it was outside.
inline bool toEdge(bool square, float& u, float& v, float inset) {
    const float most = 1.f - inset;
    if (outness(square, u, v) <= most) return false;
    float low = 0.f, high = 1.f;
    for (int i = 0; i < 18; ++i) {
        const float k = (low + high) * 0.5f;
        (outness(square, u * k, v * k) <= most ? low : high) = k;
    }
    u *= low, v *= low;
    return true;
}
// Cuts a filled shape at a convex outline (both x, y pairs as Spots, the outline turning to the right on the screen). Sutherland and Hodgman.
inline void crop(std::vector<Spot>& shape, const std::vector<Spot>& edge) {
    static thread_local std::vector<Spot> out;
    for (size_t i = 0; i < edge.size() && !shape.empty(); ++i) {
        const Spot a = edge[i], b = edge[(i + 1) % edge.size()], u = b - a;
        const auto in = [&](Spot p) { return cross(u, p - a); };
        bool all = true;
        for (const Spot& p : shape) all = all && in(p) >= -1e-6f;
        if (all) continue;
        out.clear();
        for (size_t k = 0; k < shape.size(); ++k) {
            const Spot p = shape[k], q = shape[(k + 1) % shape.size()];
            const float dp = in(p), dq = in(q);
            if (dp >= 0.f) out.push_back(p);
            if ((dp >= 0.f) != (dq >= 0.f)) out.push_back(p + (q - p) * (dp / (dp - dq)));
        }
        shape.swap(out);
    }
}

// ---- Lines of a width ------------------------------------------------------------------------------------------------------------
struct Bead { Spot at; float half = 0.f; };  // a point of the line on the map and half its width there
// A line as filled shapes of at most MOST points each, one behind the other. They overlap by a hair (LAP of the place), so that no gap shows
// between them.
template <class Lap, class Emit>
void ribbon(const std::vector<Bead>& line, Lap lap, size_t most, Emit emit) {
    const auto hair = [&](Spot at) {
        if constexpr (std::is_arithmetic_v<Lap>) return static_cast<float>(lap);
        else return lap(at);
    };
    if (line.size() < 2) return;
    static thread_local std::vector<Spot> left, right, shape;
    const size_t step = std::max<size_t>(most / 2 - 1, 1);
    for (size_t from = 0; from + 1 < line.size(); from += step) {
        const size_t to = std::min(from + step, line.size() - 1);
        left.clear(), right.clear();
        for (size_t i = from; i <= to; ++i) {
            const Spot before = i ? unit(line[i].at - line[i - 1].at) : unit(line[1].at - line[0].at);
            const Spot behind = i + 1 < line.size() ? unit(line[i + 1].at - line[i].at) : before;
            Spot middle = unit(before + behind);
            if (length(before + behind) < 0.05f) middle = before;
            const Spot side{-middle.y, middle.x};
            const float wide = line[i].half / std::max(0.55f, std::fabs(dot(side, Spot{-behind.y, behind.x})));
            Spot at = line[i].at;
            if (i == from && from) at = at - behind * hair(at);
            if (i == to && to + 1 < line.size()) at = at + before * hair(at);
            left.push_back(at + side * wide), right.push_back(at - side * wide);
        }
        shape.assign(left.begin(), left.end());
        shape.insert(shape.end(), right.rbegin(), right.rend());
        emit(shape);
    }
}

// ---- Names on the roads -------------------------------------------------------------------------------------------------------------
// A name keeps its spot in the world while it can, so it moves with the ground and does not jump from house to house.
struct Label {
    uint32_t street = 0;
    Spot at, way;       // in the world
    float z = 0.f;
    uint8_t kind = STREET;
    bool turned = false;  // written from its end to its beginning, so that it can be read
    float wide = 0.f;     // on the map
};
// Where the names stand now. WIDE(street): how long a name is on the map (0: it has none), TALL: how high the letters are, both in half maps.
// OLD are those of the last time. TAKEN: places nothing may cover, as x, y, half width, half height.
struct Taken { float u, v, w, h; };
template <class Wide>
std::vector<Label> labels(const std::vector<Road>& roads, const View& view, bool square, const std::vector<Label>& old, size_t most, float tall, Wide wide, std::vector<Taken> taken) {
    std::vector<Label> out;
    const auto fits = [&](const Label& l, Taken& box) {
        float u, v, s, u2, v2, s2;
        if (!view.place(l.at, u, v, s) || !view.place(l.at + l.way * 4.f, u2, v2, s2)) return false;
        const Spot d = unit({u2 - u, v2 - v});
        const float half = l.wide * 0.5f + 0.03f, h = tall * 0.6f;
        for (const float e : {-half, half})
            for (const float f : {-h, h})
                if (outness(square, u + d.x * e - d.y * f, v + d.y * e + d.x * f) > 0.93f) return false;
        box = {u, v, std::fabs(d.x) * half + std::fabs(d.y) * h, std::fabs(d.y) * half + std::fabs(d.x) * h};
        return std::none_of(taken.begin(), taken.end(), [&](const Taken& t) { return std::fabs(t.u - box.u) < t.w + box.w && std::fabs(t.v - box.v) < t.h + box.h; });
    };
    const auto have = [&](uint32_t street) { return std::any_of(out.begin(), out.end(), [&](const Label& l) { return l.street == street; }); };
    for (const Label& l : old) {  // those that can stay
        if (out.size() >= most || have(l.street)) continue;
        // its road must still be there
        bool there = false;
        for (const Road& r : roads) {
            if (r.street != l.street || l.at.x < r.low.x - 20.f || l.at.x > r.high.x + 20.f || l.at.y < r.low.y - 20.f || l.at.y > r.high.y + 20.f) continue;
            for (size_t i = 0; i + 1 < r.at.size() && !there; ++i) {
                const Spot u = r.at[i + 1] - r.at[i];
                const float t = std::clamp(dot(l.at - r.at[i], u) / std::max(dot(u, u), 0.01f), 0.f, 1.f);
                there = apart(l.at, r.at[i] + u * t) < 5.f;
            }
        }
        Label k = l;
        k.wide = wide(l.street);
        if (Taken box; there && k.wide > 0.f && fits(k, box)) out.push_back(k), taken.push_back(box);
    }
    struct Way { const Road* road; float order; };
    static thread_local std::vector<Way> ways;
    ways.clear();
    for (const Road& r : roads)
        if (r.street) ways.push_back({&r, apart(view.me, Spot{std::clamp(view.me.x, r.low.x, r.high.x), std::clamp(view.me.y, r.low.y, r.high.y)}) / view.metres - 0.35f * static_cast<float>(r.kind)});
    std::sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.order < b.order; });
    for (const Way& w : ways) {
        if (out.size() >= most) break;
        const Road& r = *w.road;
        if (w.order > 1.6f || have(r.street)) continue;
        const float need = wide(r.street);
        if (need <= 0.f || need > 1.35f) continue;
        // the straight pieces of the road that are long enough, the one nearest to the middle of the map
        Label best;
        float score = 1e9f;
        Taken box{}, bestBox{};
        for (size_t i = 0; i + 1 < r.at.size(); ++i) {
            const Spot way = unit(r.at[i + 1] - r.at[i]);
            size_t k = i + 1;
            while (k + 1 < r.at.size() && dot(unit(r.at[k + 1] - r.at[k]), way) > 0.985f) ++k;
            float u0, v0, s0, u1, v1, s1;
            const float away = apart(r.at[i], r.at[k]);
            const int tries = std::clamp(static_cast<int>(away / (view.metres * 0.22f)), 1, 9);
            for (int t = 0; t < tries; ++t) {
                Label l;
                l.street = r.street, l.kind = r.kind, l.z = r.z, l.wide = need, l.way = away > 1.f ? unit(r.at[k] - r.at[i]) : way;
                l.at = r.at[i] + (r.at[k] - r.at[i]) * ((static_cast<float>(t) + 0.5f) / static_cast<float>(tries));
                Spot on = l.at;  // the piece bends a little: onto the road itself
                float off = 1e9f;
                for (size_t j = i; j < k; ++j) {
                    const Spot d = r.at[j + 1] - r.at[j], q = r.at[j] + d * std::clamp(dot(l.at - r.at[j], d) / std::max(dot(d, d), 0.01f), 0.f, 1.f);
                    if (apart(l.at, q) < off) off = apart(l.at, q), on = q;
                }
                l.at = on;
                const float part = need * 0.5f * view.metres;
                if (part * 2.f > away * 1.05f) continue;
                if (!view.place(l.at - l.way * part, u0, v0, s0) || !view.place(l.at + l.way * part, u1, v1, s1)) continue;
                const float middle = std::hypot((u0 + u1) * 0.5f, (v0 + v1) * 0.5f);
                if (middle < score && fits(l, box)) score = middle, best = l, bestBox = box;
            }
            i = k - 1;
        }
        if (score < 1e8f) out.push_back(best), taken.push_back(bestBox);
    }
    return out;
}
// The angle a name is written at, degrees clockwise. It is turned over only when it stands well beyond upright, so it does not flip to and fro.
inline float labelAngle(Label& l, const View& view) {
    float u, v, s, u2, v2, s2;
    if (!view.place(l.at, u, v, s) || !view.place(l.at + l.way * 4.f, u2, v2, s2)) return 0.f;
    float a = std::atan2(v2 - v, u2 - u) * 57.29578f;  // -180 .. 180
    if (l.turned) a += a > 0.f ? -180.f : 180.f;
    if (std::fabs(a) > 98.f) l.turned = !l.turned, a += a > 0.f ? -180.f : 180.f;
    return a;
}

// ---- Hiding the game's own map ---------------------------------------------------------------------------------------------------------
// The game keeps the switch of its small map in its settings, and saves them. So whoever switches it off has to write down first what it was,
// and gives it back when it is no longer wanted, when the menu goes, and at the next start when the game had crashed in between.
// The caller does the work and says what came of it; tests/minimaptest.cpp plays all of it through.
class Lent {
public:
    enum Do { NOTHING, NOTE, HIDE, GIVE_BACK, FORGET };
    static constexpr int kOff = 2;  // On, Minimal, Off
    int before = -1;                // what the note says: 0 or 1; -1: nothing is lent

    void found(int note) { before = note == 0 || note == 1 ? note : -1; }  // at the start
    // WANT: both rows are on. NOW: what the game's setting is, -1 not readable. Answers one step; the next call comes after it was done.
    Do step(bool want, int now) {
        if (!want) let_ = false;
        if (now < 0) return NOTHING;
        if (want && !let_) {
            if (before < 0) return now == kOff ? NOTHING : NOTE;       // off already by your own choice: nothing is ours to give back
            if (now == kOff) return hidden_ = true, NOTHING;
            if (hidden_) return hidden_ = false, let_ = true, FORGET;  // you switched it on again in the game's own menu: that counts, until the row is used again
            return HIDE;
        }
        if (before < 0) return NOTHING;
        if (now != kOff) return hidden_ = false, FORGET;  // it is there, however that came
        return hidden_ = false, GIVE_BACK;  // from here on it is there because of us, not because you switched it on
    }
    bool lent() const { return before >= 0; }

private:
    bool hidden_ = false, let_ = false;
};

}  // namespace vhminimap
