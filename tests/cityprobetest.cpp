// The measuring of the release test without the game (menu/map_check.h, map_fake.h, ride_watch.h): it finds the markers of a
// pretended map, tells an icon's own offset from names that are really off, and judges a cab's way.
#include <cstdio>

#include "../menu/map_fake.h"
#include "../menu/ride_watch.h"

using namespace vhmapcheck;
static int g_bad = 0, g_all = 0;
static void check(bool ok, const char* what) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL: %s\n", what);
}
static bool near(float a, float b, float off) { return std::fabs(a - b) <= off; }

static std::vector<Level> measure(vhmapfake::Map m, bool twoPictures, std::vector<int> wheels, float scale = 1.f) {
    std::vector<Level> out;
    for (const int w : wheels) {
        m.wheel(w);
        vhmapfake::Map shown = m;
        shown.metres *= scale;  // the picture is zoomed otherwise than the view says
        const auto v = m.view();
        std::vector<Spot> all, spots;
        for (const auto& [x, y] : m.markers) {
            Spot s;
            v.project(x, y, vhmapfake::Map::W, vhmapfake::Map::H, s.x, s.y);
            all.push_back(s);
        }
        for (const int i : usable(all, vhmapfake::Map::W, vhmapfake::Map::H, 44)) spots.push_back(all[static_cast<std::size_t>(i)]);
        const Image a = shown.picture(true, 1), b = shown.picture(false, 99);
        std::vector<Found> found;
        if (twoPictures) for (const Spot& s : spots) found.push_back(byDifference(a, b, s, 44));
        else found = byLikeness(a, spots, 44);
        out.push_back(levelOf(m.metres, spots, found, vhmapfake::Map::W / 2.f, vhmapfake::Map::H / 2.f));
    }
    return out;
}
static vhmapfake::Map map() {
    vhmapfake::Map m;
    m.x = 1000, m.y = -500;
    for (const float ring : {260.f, 700.f, 2300.f})
        for (int i = 0; i < 6; ++i) m.markers.push_back({m.x + std::cos(static_cast<float>(i) + ring) * ring, m.y + std::sin(static_cast<float>(i) + ring) * ring * 0.8f});
    return m;
}

int main() {
    for (const bool two : {true, false}) {
        const char* const way = two ? "two pictures" : "one picture";
        std::printf("-- %s\n", way);
        auto m = map();
        const std::vector<int> wheels = {0, -9, 14};
        auto levels = measure(m, two, wheels);
        for (const Level& l : levels) std::printf("%.2f m/px: %d markers, %.1f %.1f px, worst %.1f, grows %.4f\n", l.metres, l.spots, l.dx, l.dy, l.worst, l.grows);
        for (const Level& l : levels) check(l.spots >= 4, "enough markers on every level");
        Answer a = answerOf(levels, 1080);
        check(a.apart && a.good && near(a.iconX, 0, 1.f) && near(a.iconY, -9, 1.f) && a.offPixels < 2.f, "the names are right, the icon stands on its tip");
        m.east = 14.f, m.south = -6.f;
        a = answerOf(measure(m, two, wheels), 1080);
        std::printf("shifted: %.1f m east, %.1f m south, %.1f px\n", a.east, a.south, a.offPixels);
        check(!a.good && near(a.east, -14, 2.f) && near(a.south, 6, 2.f), "a shift of the ground is found and measured");
        m.east = m.south = 0;
        levels = measure(m, two, wheels, 1.03f);
        a = answerOf(levels, 1080);
        std::printf("zoom 3 %% wrong: worst %.1f px, grows %.3f\n", a.worst, levels[0].grows);
        if (two) check(!a.good && near(levels[0].grows, -0.029f, 0.01f), "a wrong zoom is found and measured");
        else check(!a.good, "a wrong zoom is found");
        m.markers.clear();
        a = answerOf(measure(m, two, wheels), 1080);
        check(a.levels == 0 && !a.good, "no markers: no answer");
    }
    {   // nothing there although it is looked for: no marker is made up
        auto m = map();
        const Image a = m.picture(false, 1), b = m.picture(false, 7);
        check(!byDifference(a, b, {600, 400}, 44).ok, "no marker in two equal pictures");
        std::vector<Spot> spots = {{300, 300}, {700, 220}, {1200, 800}, {1500, 400}, {420, 850}};
        int made = 0;
        for (const Found& f : byLikeness(a, spots, 44)) made += f.ok;
        check(made == 0, "no marker in a picture without one");
        check(!byDifference(a, b, {5, 5}, 44).ok, "a spot at the edge is left out");
    }
    using namespace vhride;
    {
        Watch w;
        for (int t = 0; t < 60; ++t) w.add({static_cast<float>(t), t * 12.f, 0, 5, 12, 1, 700.f - static_cast<float>(t) * 12.f, 2, true});
        check(faults(w.way(), 0).empty() && near(w.way().metres, 708, 1) && w.way().jumps == 0, "a clean way");
        w.add({60, 1400, 0, 5, 12, 1, 10, 2, true});
        check(w.way().jumps == 1 && near(w.way().jumped, 692, 1), "a jump is seen");
        check(!faults(w.way(), 0).empty() && faults(w.way(), 1).empty(), "a jump that belongs to it");
    }
    {
        Watch w;
        for (int t = 0; t < 100; ++t) w.add({static_cast<float>(t), 0, 0, 5, 0, t > 20 && t < 30 ? 0.1f : 1.f, 50, 2, true});
        const std::string s = faults(w.way(), 0);
        check(s.find("stood") != std::string::npos && s.find("turned over") != std::string::npos, "stood and turned over");
    }
    {
        Watch w;
        for (int t = 0; t < 20; ++t) w.add({static_cast<float>(t), t * 10.f, 0, t < 15 ? 5.f : 5.f - static_cast<float>(t - 14) * 20.f, 10, 1, 50, 30, false});
        const std::string s = faults(w.way(), 0);
        check(s.find("beside the road") != std::string::npos && s.find("fell") != std::string::npos, "beside the road, and falling");
        check(faults(Way{}, 0) == "nothing was seen of it", "nothing seen is no success");
    }
    std::printf("cityprobetest: %s, %d checks, %d bad\n", g_bad ? "FAIL" : "PASS", g_all, g_bad);
    return g_bad ? 1 : 0;
}
