// The rules of the release test that need no game: the picture of two people, a car in a mirror that never rests, a star to measure with,
// and the words of VINCO_ReleaseTest.txt.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "../menu/release_rules.h"
#include "support/check.h"

using namespace vhrules;

namespace {
void people() {
    for (int turn = 0; turn < 16; ++turn) {
        const float h = 0.3926991f * static_cast<float>(turn);
        const Point you = {100.f, -50.f, 12.f};
        for (const int side : {1, -1}) {
            const Pair p = sideBySide(you, h, side);
            const std::string name = " (" + std::to_string(turn) + ", " + std::to_string(side) + ")";
            check("both side by side, whole" + name, pictureFault(p.view, you, p.other).empty(), pictureFault(p.view, you, p.other));
            const Box b = boxOf(p.view, p.other);
            check("large enough to be measured by eye" + name, b.y1 - b.y0 > 0.5f, std::to_string(b.y1 - b.y0));
            check("above the dark strip" + name, b.y1 < 0.857f, std::to_string(b.y1));
            const float ex = p.view.eye.x - p.other.x, ey = p.view.eye.y - p.other.y;
            check("from the front" + name, (ex * -std::sin(p.heading) + ey * std::cos(p.heading)) / std::hypot(ex, ey) > 0.9f);
        }
        // how it was: the camera behind your back, the other one 3.2 m ahead of you
        const View behind = {stepFrom(you, h, -3.f, 0.f, 0.6f), stepFrom(you, h, 1.f, 0.f, 0.4f), 45.f};
        check("behind your back is found out", pictureFault(behind, you, stepFrom(you, h, 3.2f, 0.f)) == "you stand in front of the other person", pictureFault(behind, you, stepFrom(you, h, 3.2f, 0.f)));
    }
    const Pair p = sideBySide({}, 0.f, 1);
    check("a step to the side stays in the picture", pictureFault(p.view, {-0.15f, 0.1f, 0.f}, {p.other.x + 0.15f, p.other.y, 0.05f}).empty());
    check("one who walked away does not", pictureFault(p.view, {}, {p.other.x + 6.f, p.other.y, 0.f}) == "the other person is not whole in the picture");
    check("nor you", pictureFault(p.view, {-6.f, 0.f, 0.f}, p.other) == "you are not whole in the picture");
    check("one behind the camera", !boxOf(p.view, {0.f, 30.f, 0.f}).whole);
}

constexpr int kWide = 80, kHigh = 80;
using Picture = std::vector<uint8_t>;
struct Scene {
    std::array<Picture, kLooks> looks;
    unsigned seed = 7;
    unsigned next() { return seed = seed * 1103515245u + 12345u, seed >> 16 & 0x7FFF; }
    Scene() { for (Picture& p : looks) p.assign(static_cast<std::size_t>(kWide * kHigh * 3), 90); }
    void paint(int look, int x, int y, int w, int h, uint8_t shade) {
        for (int j = std::max(0, y); j < std::min(kHigh, y + h); ++j)
            for (int i = std::max(0, x); i < std::min(kWide, x + w); ++i)
                for (int k = 0; k < 3; ++k) looks[static_cast<std::size_t>(look)][static_cast<std::size_t>((j * kWide + i) * 3 + k)] = shade;
    }
    void car() { for (const int look : {1, 3, 5}) paint(look, 36, 40, 10, 6, 200); }      // about one percent of the glass
    void traffic() {                                                                  // each time somewhere else, and more of it than the car
        for (int look = 0; look < static_cast<int>(kLooks); ++look)
            for (int n = 0; n < 5; ++n) paint(look, static_cast<int>(next() % 70), 48 + static_cast<int>(next() % 24), 12, 7, static_cast<uint8_t>(130 + next() % 110));
    }
    Reflection result() const {
        std::array<Glass, kLooks> g;
        for (std::size_t i = 0; i < kLooks; ++i) g[i] = {looks[i].data(), looks[i].size(), kWide};
        return reflected(g);
    }
};
std::string text(const Reflection& r) { return std::to_string(r.follows) + " follow, " + std::to_string(r.chance) + " by chance, " + std::to_string(r.moved) + " moved"; }
void mirror() {
    {
        Scene s;
        s.car();
        check("a quiet road and the car", s.result().seen == Seen::yes, text(s.result()));
    }
    int right = 0, wrong = 0;
    for (unsigned seed = 1; seed <= 200; ++seed) {
        Scene s;
        s.seed = seed;
        s.traffic(), s.car();
        right += s.result().seen == Seen::yes;
        check("traffic never makes a car that shows a fault", s.result().seen != Seen::no, text(s.result()));
        Scene none;
        none.seed = seed;
        none.traffic();
        wrong += none.result().seen == Seen::yes;
        check("no car in heavy traffic is not decided against it", none.result().seen != Seen::no, text(none.result()));
    }
    check("the car shows in spite of the traffic", right >= 160, std::to_string(right) + " of 200");
    check("traffic is hardly ever taken for the car", wrong <= 2, std::to_string(wrong) + " of 200");
    check("a glass at rest that shows no car", Scene().result().seen == Seen::no);
    Scene darker;  // the light goes in the middle of it
    for (int look = 3; look < static_cast<int>(kLooks); ++look) darker.paint(look, 0, 0, kWide, kHigh, 40);
    check("another light is no car, and no verdict against one", darker.result().seen == Seen::unknown, text(darker.result()));
    Scene once;
    once.paint(1, 36, 40, 10, 6, 200);
    check("something that is there only the first time is no car", once.result().seen != Seen::yes, text(once.result()));
    std::array<Glass, kLooks> none{};
    check("no pictures, no verdict", reflected(none).seen == Seen::unknown);
    Scene s;
    s.looks[3].resize(600);
    check("a picture of another size, no verdict", s.result().seen == Seen::unknown);
}

struct Run { Star end = Star::wait; int asked = 0, reads = 0; uint64_t ms = 0, firstRead = 0; };
template <class Stars>
Run star(Stars stars) {  // stars(ms, asked, ms of the last time one was asked for)
    StarWatch w;
    Run r;
    uint64_t at = 0;
    for (; r.ms < 120000; r.ms += 20) {
        const Star s = w.tick(r.ms, stars(r.ms, r.asked, at));
        if (s == Star::ask) ++r.asked, at = r.ms;
        if (s == Star::read && !r.reads++) r.firstRead = r.ms;
        if (s == Star::done || s == Star::none) return r.end = s, r;
    }
    return r;
}
void stars() {
    Run r = star([](uint64_t ms, int asked, uint64_t at) { return asked && ms > at + 300 ? 1 : 0; });
    check("one is asked for after a quiet moment, and it is measured", r.end == Star::done && r.asked == 1 && r.reads == 8 && r.firstRead >= 2500 + 300 + 4000, std::to_string(r.reads) + " reads, first " + std::to_string(r.firstRead));
    r = star([](uint64_t ms, int asked, uint64_t at) { return ms < 1000 ? 2 : asked && ms > at + 100 ? 1 : 0; });
    check("stars from before go first", r.end == Star::done && r.firstRead >= 1000 + 2500 + 4000);
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked >= 2 && ms > at + 100 ? 1 : 0; });
    check("the first one was lost: asked again", r.end == Star::done && r.asked == 2);
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked == 1 ? (ms > at + 100 && ms < at + 5000 ? 1 : 0) : asked == 2 && ms > at + 100; });
    check("it went while it was measured: from the beginning", r.end == Star::done && r.asked == 2 && r.ms > 13000);
    r = star([](uint64_t, int, uint64_t) { return 0; });
    check("none ever comes: three times, then it is said", r.end == Star::none && r.asked == 3 && !r.reads && r.ms < StarWatch::kMost);
    r = star([](uint64_t, int, uint64_t) { return 1; });
    check("one that cannot be taken away is measured too", r.end == Star::done && r.ms < StarWatch::kMost, std::to_string(r.ms));
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked && ms > at + 2400 && ms < at + 10300 ? 1 : 0; });
    check("the longest way ends in time", r.end == Star::none && r.asked == 3 && r.ms <= StarWatch::kMost, std::to_string(r.ms));
}

void words() {
    const auto is = [](const Newest& n, bool all, bool clothes, bool cars, bool mirror, bool wide) { return n.all == all && n.clothes == clothes && n.cars == cars && n.mirror == mirror && n.wideOnly == wide; };
    check("newest is all of it", is(newestOf({"newest"}), true, false, false, false, false) && is(newestOf({"newest", "clothes", "cars", "mirror"}), true, false, false, false, false));
    check("clothes alone", is(newestOf({"clothes"}), false, true, false, false, false));
    check("cars alone", is(newestOf({"cars"}), false, false, true, false, false));
    check("both, with something else", is(newestOf({"cars", "clothes", "rows"}), false, true, true, false, false));
    check("the mirrors as before", is(newestOf({"mirror"}), false, false, false, true, false) && is(newestOf({"mirrorwide"}), false, false, false, true, true) && is(newestOf({"mirror", "mirrorwide"}), false, false, false, true, false));
    check("none of them", is(newestOf({"rows", "studios"}), false, false, false, false, false));
}
void card() {
    check("the card says what it has just read", cardSays(100000, 99500, 2) == "says 2 see you" && cardSays(100000, 98000, 0) == "says 0 see you");
    check("a card that never looked says no number", cardSays(100000, 0, 0).find("does not look") == 0 && cardSays(500, 0, 0).find("does not look") == 0);
    check("an old number is none either", cardSays(100000, 97999, 3).find("does not look") == 0 && cardSays(100000, 97999, 3).find('3') == std::string::npos);
}
}  // namespace

int main() {
    people(), mirror(), stars(), words(), card();
    return vtest::finish("releaserulestest");
}
