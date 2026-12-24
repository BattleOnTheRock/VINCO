// A made-up town for the tests and the pictures of the minimap: streets in a grid that is not quite straight, a boulevard across it, a
// motorway with two carriageways, a shore road that follows the sea, yards without a name, and open country in the west with a lake.
// It answers what the game answers: the nearest point of a road with its direction, the street of a spot, the height of the ground.
// Nothing in here is a place of the game; only the names of the streets are taken from the list the menu has (menu/street_data.h).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

#include "../menu/minimap_core.h"
#include "../menu/street_data.h"

namespace town {
using vhminimap::Spot;
using vhminimap::apart;
using vhminimap::unit;

struct Way {
    std::vector<Spot> at;  // close together
    uint32_t street = 0;
    uint8_t kind = 0;
    bool oneWay = false;
};
struct Point { Spot at, way; uint32_t street; };

inline uint32_t codeOf(const char* name) {
    for (const vhstreet::Road& r : vhstreet::kRoads)
        if (!std::strcmp(r.name, name)) return r.code;
    return 0;
}

class Town {
public:
    std::vector<Way> ways;
    std::vector<Point> points;

    explicit Town(unsigned seed = 7) : dice_(seed) {
        // Avenues go north, streets east; the whole grid stands 5 degrees off.
        static const char* const kAves[] = {"NE 2nd Ave", "NE 6th Ave", "Glenwood Ave", "Mariposa Ave", "Shorefront Ave", "Jasmina Blvd", "SW 13th Ave", "NW 13th Ave"};
        static const char* const kStreets[] = {"NE 1st St", "NE 2nd St", "NE 16th St", "NE 20th St", "Bowsprit St", "Fortuna St", "Escalera St", "SW 10th St", "NW 13th St",
                                               "Prairie Ct", "Paradiso Cir", "Mamey Cir", "Egret Ln", "Aurora Ln", "Bullshark Ln"};
        std::vector<float> xs, ys;
        for (float x = -640.f; x < 700.f; x += between(92.f, 150.f)) xs.push_back(x);
        for (float y = -900.f; y < 900.f; y += between(68.f, 96.f)) ys.push_back(y);
        size_t boulevard = xs.size() / 2;
        for (size_t i = 0; i < xs.size(); ++i) {
            const uint32_t code = i == boulevard ? codeOf("Seaview Blvd") : codeOf(kAves[i % std::size(kAves)]);
            line(turned({xs[i], -930.f}), turned({xs[i], 930.f}), code, i == boulevard ? vhminimap::MAIN : vhminimap::STREET, i % 3 == 1 ? 0.12f : 0.f);
        }
        for (size_t i = 0; i < ys.size(); ++i) line(turned({-640.f, ys[i]}), turned({720.f, ys[i]}), codeOf(kStreets[i % std::size(kStreets)]), vhminimap::STREET, i % 4 == 2 ? 0.2f : 0.f);
        // yards and lanes between the streets
        for (int i = 0; i < 26; ++i) {
            const size_t a = static_cast<size_t>(between(0.f, static_cast<float>(xs.size()) - 1.01f)), b = static_cast<size_t>(between(0.f, static_cast<float>(ys.size()) - 1.01f));
            const float x = xs[a] + (xs[a + 1] - xs[a]) * 0.5f;
            line(turned({x, ys[b]}), turned({x, ys[b + 1]}), 0, vhminimap::LANE, 0.f);
        }
        curve({turned({-640.f, 420.f}), turned({-300.f, 250.f}), turned({60.f, 60.f}), turned({420.f, -160.f}), turned({720.f, -330.f})}, codeOf("Koko Blvd"), vhminimap::MAIN, false, 0.f);
        // the shore, the road along it, and a causeway over the water
        std::vector<Spot> shore;
        for (float y = -1200.f; y <= 1200.f; y += 60.f) shore.push_back({shoreAt(y) - 46.f, y});
        curve(shore, codeOf("Shore Dr"), vhminimap::STREET, false, 0.f);
        curve({{640.f, 232.f}, {900.f, 262.f}, {1300.f, 330.f}, {1900.f, 420.f}}, codeOf("Rialto Cswy"), vhminimap::MOTORWAY, true, 8.f);
        // the motorway, two carriageways
        const std::vector<Spot> motorway = {{-2600.f, -760.f}, {-1900.f, -640.f}, {-1300.f, -420.f}, {-900.f, -60.f}, {-760.f, 420.f}, {-820.f, 1000.f}, {-700.f, 1700.f}};
        curve(motorway, codeOf("I-97"), vhminimap::MOTORWAY, true, 9.f);
        curve({{-900.f, -100.f}, {-820.f, -40.f}, {-740.f, 0.f}, {-640.f, 12.f}}, 0, vhminimap::LANE, false, 0.f);
        // the country
        curve({{-660.f, 330.f}, {-1000.f, 420.f}, {-1350.f, 350.f}, {-1700.f, 520.f}, {-2100.f, 700.f}, {-2600.f, 640.f}}, codeOf("SR-27"), vhminimap::MOTORWAY, false, 0.f);
        curve({{-1350.f, 350.f}, {-1380.f, 80.f}, {-1500.f, -180.f}, {-1440.f, -470.f}, {-1560.f, -900.f}}, codeOf("Old Slipway Rd"), vhminimap::STREET, false, 0.f);
        curve({{-1500.f, -180.f}, {-1700.f, -120.f}, {-1880.f, -190.f}, {-2050.f, -90.f}}, 0, vhminimap::LANE, false, 0.f);
        curve({{-1700.f, 520.f}, {-1640.f, 760.f}, {-1760.f, 980.f}}, 0, vhminimap::LANE, false, 0.f);
        curve({{-1380.f, 80.f}, {-1200.f, 120.f}, {-1080.f, 60.f}}, codeOf("Egret Ln"), vhminimap::STREET, false, 0.f);
        cutAtTheSea();
        makePoints();
    }

    // What the game's question gives: the nearest point of a road. Its direction may be either of the two.
    bool nearest(Spot at, Point& out) const {
        float best = 1e12f;
        for (const Point& p : points) {
            const float dx = p.at.x - at.x, dy = p.at.y - at.y, d = dx * dx + dy * dy;
            if (d < best) best = d, out = p;
        }
        return best < 1e11f;
    }
    static float shoreAt(float y) { return 850.f + 60.f * std::sin(y / 330.f) + 34.f * std::sin(y / 118.f + 1.f); }
    static bool water(Spot p) {
        if (p.x > shoreAt(p.y)) return true;  // the sea, with an island in it
        const float lake = std::hypot((p.x + 1950.f) / 1.5f, p.y - 260.f) + 22.f * std::sin(std::atan2(p.y - 260.f, p.x + 1950.f) * 5.f);
        const float canal = std::fabs(p.x + 700.f - 26.f * std::sin(p.y / 160.f));
        return lake < 150.f || (canal < 24.f && p.y < 1200.f && p.y > -1200.f && p.x < -600.f);
    }
    static float height(Spot p) { return water(p) ? 0.f : 1.6f + 1.1f * std::sin(p.x / 170.f) * std::cos(p.y / 210.f); }

    float between(float a, float b) { return a + (b - a) * static_cast<float>(dice_() & 0xFFFFFF) / 16777215.f; }

private:
    static Spot turned(Spot p) {
        constexpr float a = 0.0873f;
        return {p.x * std::cos(a) - p.y * std::sin(a), p.x * std::sin(a) + p.y * std::cos(a)};
    }
    // Every 4 m a point. GAP: that share of it is missing, a park or a building over the street.
    void line(Spot a, Spot b, uint32_t street, uint8_t kind, float gap) {
        const float d = apart(a, b);
        const float from = gap > 0.f ? d * between(0.15f, 0.8f - gap) : d * 2.f, to = from + d * gap;
        Way w;
        w.street = street, w.kind = kind;
        for (float t = 0.f; t <= d; t += 4.f) {
            if (t > from && t < to) {
                if (w.at.size() > 6) ways.push_back(w);
                w.at.clear();
                continue;
            }
            w.at.push_back(a + (b - a) * (t / d));
        }
        if (w.at.size() > 6) ways.push_back(w);
    }
    void curve(const std::vector<Spot>& p, uint32_t street, uint8_t kind, bool two, float half) {
        std::vector<Spot> fine;
        for (size_t i = 0; i + 1 < p.size(); ++i) {
            const Spot a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[std::min(i + 2, p.size() - 1)];
            const int n = std::max(2, static_cast<int>(apart(b, c) / 4.f));
            for (int k = 0; k < n; ++k) {
                const float t = static_cast<float>(k) / static_cast<float>(n), t2 = t * t, t3 = t2 * t;
                fine.push_back((b * 2.f + (c - a) * t + (a * 2.f - b * 5.f + c * 4.f - d) * t2 + (b * 3.f - a - c * 3.f + d) * t3) * 0.5f);
            }
        }
        fine.push_back(p.back());
        for (int side = two ? -1 : 0; side <= (two ? 1 : 0); side += 2) {
            Way w;
            w.street = street, w.kind = kind, w.oneWay = two;
            for (size_t i = 0; i < fine.size(); ++i) {
                const Spot v = unit(fine[std::min(i + 1, fine.size() - 1)] - fine[i ? i - 1 : 0]);
                w.at.push_back(fine[i] + Spot{-v.y, v.x} * (half * static_cast<float>(side)));
            }
            if (side > 0) w.at = std::vector<Spot>(w.at.rbegin(), w.at.rend());
            ways.push_back(std::move(w));
        }
    }
    void cutAtTheSea() {
        const uint32_t over = codeOf("Rialto Cswy");
        std::vector<Way> kept;
        for (const Way& w : ways) {
            if (w.street == over || w.street == codeOf("I-97") || w.street == codeOf("SR-27")) { kept.push_back(w); continue; }
            Way part = w;
            part.at.clear();
            for (const Spot& p : w.at) {
                const bool canal = water(p) && p.x < 0.f && p.x > -800.f;  // bridges
                if (p.x < shoreAt(p.y) - 44.f && (!water(p) || canal)) { part.at.push_back(p); continue; }
                if (part.at.size() > 6) kept.push_back(part);
                part.at.clear();
            }
            if (part.at.size() > 6) kept.push_back(part);
        }
        ways = std::move(kept);
    }
    void makePoints() {
        // One point where two roads cross, with the direction of the more important one, and between them one every 28 to 55 m, closer in bends.
        struct Crossing { Spot at; };
        std::vector<Crossing> crossings;
        for (size_t a = 0; a < ways.size(); ++a)
            for (size_t b = a + 1; b < ways.size(); ++b) {
                if (ways[a].oneWay || ways[b].oneWay) continue;
                for (size_t i = 0; i + 1 < ways[a].at.size(); ++i) {
                    if (apart(ways[a].at[i], ways[b].at[0]) > 4.1f * static_cast<float>(ways[b].at.size())) continue;
                    for (size_t k = 0; k + 1 < ways[b].at.size(); ++k) {
                        const Spot p = ways[a].at[i], u = ways[a].at[i + 1] - p, q = ways[b].at[k], v = ways[b].at[k + 1] - q;
                        if (apart(p, q) > 8.f) continue;
                        const float w = vhminimap::cross(u, v);
                        if (std::fabs(w) < 1e-3f) continue;
                        const float s = vhminimap::cross(q - p, v) / w, t = vhminimap::cross(q - p, u) / w;
                        if (s < 0.f || s > 1.f || t < 0.f || t > 1.f) continue;
                        const Way& main = ways[a].kind >= ways[b].kind ? ways[a] : ways[b];
                        const Spot at = p + u * s;
                        crossings.push_back({at});
                        points.push_back({at, unit(&main == &ways[a] ? u : v) * (dice_() & 1 ? 1.f : -1.f), main.street});
                    }
                }
            }
        for (const Way& w : ways) {
            float left = between(6.f, 20.f);
            for (size_t i = 1; i < w.at.size(); ++i) {
                left -= apart(w.at[i], w.at[i - 1]);
                const Spot way = unit(w.at[i] - w.at[i - 1]);
                const Spot before = unit(w.at[i] - w.at[i > 6 ? i - 6 : 0]);
                const bool bent = std::fabs(vhminimap::cross(way, before)) > 0.12f;
                if (left > 0.f && !(bent && left < 20.f)) continue;
                left = between(28.f, 55.f);
                bool beside = false;
                for (const Crossing& c : crossings) beside = beside || apart(c.at, w.at[i]) < 12.f;
                if (beside) { left = 13.f; continue; }
                const Spot shaken = w.at[i] + Spot{between(-0.6f, 0.6f), between(-0.6f, 0.6f)};
                points.push_back({shaken, way * (w.oneWay || dice_() & 1 ? 1.f : -1.f), w.street});
            }
        }
    }
    std::mt19937 dice_;
};

}  // namespace town
