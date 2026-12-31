// What the six later widgets and the hit marker reckon (menu/more_widgets_core.h): craft, tilt, horizon, climb, air under water, seats,
// carried weapons, finds, the place of the day. No game. Argument: the source folder, for the list of models.
#include "../menu/more_widgets_core.h"

#include <fstream>
#include <set>

#include "support/check.h"

using namespace vhmore;
using vtest::check;

namespace {
std::string num(double v) { return std::to_string(v); }
bool about(float a, float b, float by = 0.6f) { return std::fabs(a - b) <= by; }

void craft(const std::string& root) {
    check("a helicopter, a plane and a boat by their class", craftOf(1, "helicopter") == Craft::helicopter && craftOf(1, "plane") == Craft::plane && craftOf(1, "boat") == Craft::boat);
    check("a car, a motorcycle and an unknown vehicle are none", craftOf(1, "sedan") == Craft::none && craftOf(1, "motorcycle") == Craft::none && craftOf(0, "") == Craft::none);
    check("a police helicopter by its model", craftOf(0x58FC7079F9A30ABAull, "emergency") == Craft::helicopter && craftOf(1, "emergency") == Craft::none);
    std::ifstream file(root + "/VINCO_ModelNames.tsv");
    std::set<std::string> seen;
    for (std::string line; std::getline(file, line);)
        for (const ServiceCraft& s : kServiceCraft) {
            char key[24];
            snprintf(key, sizeof key, "%016llX", static_cast<unsigned long long>(s.model));
            std::string upper;
            for (const char c : line) upper += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
            std::string name = s.name;
            if (upper.find(key) != std::string::npos && line.find(name) != std::string::npos) seen.insert(name);
        }
    std::string missing;
    for (const ServiceCraft& s : kServiceCraft)
        if (!seen.count(s.name)) missing += std::string(" ") + s.name;
    check("every craft that goes by its model stands in our list under that key", missing.empty(), missing);
}

void tilts() {
    const auto of = [](float pitch, float roll) {  // the z of the three axes of a craft that lies like this
        const float p = pitch * 0.01745329f, r = roll * 0.01745329f;
        return tiltOf(std::sin(p), -std::cos(p) * std::sin(r), std::cos(p) * std::cos(r));
    };
    check("level", about(of(0, 0).pitch, 0) && about(of(0, 0).roll, 0));
    bool good = true;
    for (const float pitch : {-60.f, -10.f, 5.f, 45.f})
        for (const float roll : {-170.f, -35.f, 0.f, 20.f, 90.f, 179.f}) good = good && about(of(pitch, roll).pitch, pitch) && about(of(pitch, roll).roll, roll);
    check("nose and wings come back out of the three axes, also upside down", good);
    check("straight up there is no roll", tiltOf(1.f, 0.f, 0.f).roll == 0.f && about(tiltOf(1.f, 0.f, 0.f).pitch, 90.f));
    check("numbers that are none give level", tiltOf(NAN, 0, 1).pitch == 0.f && tiltOf(0, INFINITY, 1).roll == 0.f);
    check("the short way round", about(turnBetween(170, -170), 20) && about(turnBetween(-170, 170), -20) && about(turnBetween(10, 40), 30) && about(turnBetween(350, 10), 20));
}

void horizons() {
    float p[2 * (kHorizonSteps + 3)];
    const auto edge = [&](Tilt t, float* left, float* right) {  // the height of the horizon at its two ends
        const int n = horizonOf(t, p);
        *left = *right = 0;
        float lx = 9, rx = -9;
        for (const int i : {0, n - 1}) {
            if (p[i * 2] < lx) lx = p[i * 2], *left = p[i * 2 + 1];
            if (p[i * 2] > rx) rx = p[i * 2], *right = p[i * 2 + 1];
        }
        return n;
    };
    float l, r;
    const int level = edge({0, 0}, &l, &r);
    check("level: the ground is the lower half", level == kHorizonSteps + 1 && about(l, 0, .01f) && about(r, 0, .01f), num(l) + " " + num(r));
    bool below = true;
    for (int i = 0; i <= kHorizonSteps; ++i) below = below && p[i * 2 + 1] > -0.01f;
    check("and all of it lies below the line", below);
    edge({10, 0}, &l, &r);
    check("the nose goes up: the horizon goes down", l > 0.2f && r > 0.2f, num(l) + " " + num(r));
    edge({-10, 0}, &l, &r);
    check("the nose goes down: more ground", l < -0.2f && r < -0.2f, num(l) + " " + num(r));
    edge({0, 20}, &l, &r);
    check("the right side goes down: the horizon rises at the right", r < -0.2f && l > 0.2f, num(l) + " " + num(r));
    bool inside = true, some = true;
    for (int pitch = -90; pitch <= 90; pitch += 5)
        for (int roll = -180; roll <= 180; roll += 15) {
            const int n = horizonOf({static_cast<float>(pitch), static_cast<float>(roll)}, p);
            some = some && n > 2;
            for (int i = 0; i < n; ++i) inside = inside && std::hypot(p[i * 2], p[i * 2 + 1]) < 1.001f;
        }
    check("never outside the circle, and never only sky or only ground", inside && some);
}

void climbs() {
    Climb c;
    uint64_t t = 1000;
    float z = 100.f;
    for (int i = 0; i < 30; ++i) c.feed(t += 200, z += 1.f);
    check("five metres a second", about(c.value(), 5.f, .1f), num(c.value()));
    check("a jump of 400 metres is no climb", c.feed(t += 200, z + 400.f) == 0.f);
    for (int i = 0; i < 20; ++i) c.feed(t += 200, z);
    c = {};
    c.feed(t, z);
    for (int i = 0; i < 40; ++i) c.feed(t += 200, z -= 2.f);
    check("ten downwards", about(c.value(), -10.f, .1f), num(c.value()));
    check("a gap starts again", c.feed(t += 5000, z - 30.f) == 0.f);
    const float was = c.value();
    check("no number, no change", c.feed(t += 200, NAN) == was);
    check("a landing at three metres a second never warns", dangerOf(Craft::plane, 5.f, -3.f) == Danger::none && dangerOf(Craft::helicopter, 60.f, -3.f) == Danger::none);
    check("the ground in five seconds, in two seconds", dangerOf(Craft::plane, 50.f, -10.f) == Danger::sinking && dangerOf(Craft::plane, 40.f, -20.f) == Danger::pullUp);
    check("a boat never, climbing never, on the ground never", dangerOf(Craft::boat, 5.f, -20.f) == Danger::none && dangerOf(Craft::plane, 5.f, 20.f) == Danger::none && dangerOf(Craft::plane, 1.f, -20.f) == Danger::none);
}

void texts() {
    check("heights", heightText(380.4f, false) == "380 m" && heightText(1234.f, false) == "1,230 m" && heightText(30.f, true) == "98 ft" && heightText(380.f, true) == "1,250 ft", heightText(380.f, true));
    check("below the sea and no number", heightText(-12.f, false) == "\xE2\x88\x92" "12 m" && heightText(NAN, false) == "-");
    check("climb", climbText(4.6f, false) == "+4.5 m/s" && climbText(-12.f, false) == "\xE2\x88\x92" "12.0 m/s" && climbText(0.1f, false) == "0 m/s" && climbText(4.5f, true) == "+900 ft/min" && climbText(0.f, true) == "0 ft/min",
          climbText(4.5f, true));
    check("depth", depthText(2.31f, false) == "2.4 m" && depthText(23.6f, false) == "24 m" && depthText(3.f, true) == "10 ft" && depthText(-1.f, false) == "-", depthText(2.31f, false));
    check("the points of the compass", std::string(bearingName(0)) == "N" && std::string(bearingName(359)) == "N" && std::string(bearingName(247)) == "SW" && std::string(bearingName(91)) == "E" && !*bearingName(NAN));
}

void breath() {
    Breath clock;  // no number from the game
    uint64_t t = 1000;
    for (int i = 0; i < 50; ++i) clock.feed(t += 200, true, false, false);
    check("by the clock: ten seconds of thirty", about(clock.left(), 2.f / 3.f, .02f) && about(static_cast<float>(clock.seconds()), 21, 1), num(clock.left()));
    for (int i = 0; i < 20; ++i) clock.feed(t += 200, false, false, false);
    check("four seconds at the surface and it is full", clock.left() == 1.f, num(clock.left()));
    for (int i = 0; i < 125; ++i) clock.feed(t += 200, true, false, i >= 100 && i % 5 == 0);  // it hurts from the 20th second on, every second
    check("measured: it hurts after twenty seconds", clock.measured() && about(clock.limit(), 20.f, .5f) && clock.left() == 0.f, num(clock.limit()));
    Breath shot;
    for (int i = 0; i < 100; ++i) shot.feed(t += 200, true, false, i == 60);
    check("one blow under water is not the end of the air", !shot.measured() && shot.limit() == Breath::kUsual);
    Breath longer;
    for (int i = 0; i < 300; ++i) longer.feed(t += 200, true, false, false);
    check("longer than thirty seconds without harm: learnt for the next time", about(longer.limit(), 60.f, .5f) && !longer.measured(), num(longer.limit()));

    Breath game;  // the game's number falls from 20 to 0 in forty seconds
    float raw = 20.f;
    game.feed(t += 200, false, false, false, raw);
    for (int i = 0; i < 100; ++i) game.feed(t += 200, true, false, false, raw -= 0.1f);
    check("the game's number counts once it moves", game.fromGame() && about(game.left(), .5f, .02f) && about(static_cast<float>(game.seconds()), 20, 1), num(game.left()) + " " + num(game.seconds()));
    Breath still;  // it stands still: a build where it means something else
    for (int i = 0; i < 100; ++i) still.feed(t += 200, true, false, false, 1.f);
    check("a number that stands still does not", !still.fromGame() && about(still.left(), 1.f / 3.f, .02f), num(still.left()));
    Breath most;  // GTA VI: the number is the most seconds you have, and it never falls (measured on 2026-12-25: 62.7 while you swim)
    for (int i = 0; i < 101; ++i) most.feed(t += 200, true, false, false, 62.7f);
    check("the most air there is, with the clock", !most.fromGame() && about(most.left(), 42.7f / 62.7f, .02f) && about(static_cast<float>(most.seconds()), 43, 1), num(most.left()) + " " + num(most.seconds()));
    Breath rubbish;
    for (int i = 0; i < 100; ++i) rubbish.feed(t += 200, true, false, false, i % 2 ? NAN : -1.f);
    check("no number: the clock", !rubbish.fromGame() && about(rubbish.left(), 1.f / 3.f, .02f));
    Breath endless;
    for (int i = 0; i < 400; ++i) endless.feed(t += 200, true, true, false);
    check("endless air", endless.left() == 1.f && endless.seconds() == -1 && endless.endless());
}

void acts() {
    Body b;
    check("nothing", actOf(b) == Act::none);
    b.swimming = true;
    check("swimming", actOf(b) == Act::swim);
    b.under = true;
    check("diving counts before swimming", actOf(b) == Act::dive);
    b.vehicle = true;
    check("in a vehicle none of it", actOf(b) == Act::none);
    Body f;
    f.falling = true, f.height = 2.f;
    check("a jump off a kerb is no fall", actOf(f) == Act::none);
    f.height = 30.f;
    check("from a roof it is", actOf(f) == Act::fall);
    f.freefall = true;
    {
        Body d;
        d.sink = 9.f, d.height = 30.f;
        check("sinking fast is a fall before the game says so", actOf(d) == Act::fall);
        d.sink = 3.f;
        check("walking down a slope is none", actOf(d) == Act::none);
        d.sink = 9.f, d.height = 2.f;
        check("and close to the ground neither", actOf(d) == Act::none);
        d.height = 30.f, d.vehicle = true;
        check("nor in a car", actOf(d) == Act::none);
    }
    check("free fall counts before falling, the parachute before both", actOf(f) == Act::freefall && (f.chute = true) && actOf(f) == Act::chute);

    Acting a;
    uint64_t t = 1000;
    for (int i = 0; i < 4; ++i) a.feed(t += 200, Act::climb);
    a.feed(t += 200, Act::none);
    check("over a wall: nothing is shown", a.shown() == Act::none);
    for (int i = 0; i < 7; ++i) a.feed(t += 200, Act::climb);
    check("a long climb is", a.shown() == Act::climb);
    a.feed(t += 200, Act::none);
    check("and stays a moment", a.shown() == Act::climb);
    for (int i = 0; i < 7; ++i) a.feed(t += 200, Act::none);
    check("then it goes", a.shown() == Act::none);
    a.feed(t += 200, Act::dive);
    check("under water at once", a.shown() == Act::dive);
    a.feed(t += 200, Act::swim), a.feed(t += 200, Act::dive);
    check("a wave does not make it flicker", a.shown() == Act::dive);
}

void seats() {
    bool good = true;
    std::string why;
    for (int n = 1; n <= kMostSeats; ++n)
        for (const bool bike : {false, true}) {
            const std::vector<Seat> plan = seatPlan(n, bike);
            std::set<std::pair<int, int>> places;
            for (size_t i = 0; i < plan.size(); ++i) {
                const Seat& s = plan[i];
                places.insert({static_cast<int>(s.x * 100), static_cast<int>(s.y * 100)});
                if (s.seat != static_cast<int>(i) - 1 || s.x < 0 || s.x > 1 || s.y < 0 || s.y > 1) good = false;
            }
            if (static_cast<int>(plan.size()) != n || static_cast<int>(places.size()) != n) good = false, why += " " + std::to_string(n) + (bike ? "b" : "");
        }
    check("every seat once, each in a place of its own", good, why);
    check("the wheel is at the front left", seatPlan(5, false)[0].x == 0.f && seatPlan(5, false)[0].y == 0.f && seatPlan(2, false)[1].x == 1.f);
    check("five seats: three behind; a motorcycle: one behind the other", seatPlan(5, false)[3].x == 0.5f && seatPlan(2, true)[0].x == 0.5f && seatPlan(2, true)[1].y == 1.f);
    check("a bus and no vehicle have no plan", seatPlan(20, false).empty() && seatPlan(0, false).empty());
}

void weapons() {
    check("kinds by the game's word", armKindOf("thrown_bomb", false) == ArmKind::thrown && armKindOf("melee_bat", false) == ArmKind::hand && armKindOf("pistol_service", true) == ArmKind::gun &&
                                          armKindOf("launched_rocket", false) == ArmKind::gun);
    std::vector<Arm> all = {{5, "Bat", ArmKind::hand, -1, false}, {4, "Grenade", ArmKind::thrown, 3, false}, {3, "Rifle", ArmKind::gun, 90, false}, {2, "Pistol", ArmKind::gun, 17, false}};
    int more = 9;
    std::vector<Arm> rows = armRows(all, 6, &more);
    check("guns first, then what is thrown, then the rest", rows.size() == 4 && more == 0 && rows[0].name == "Pistol" && rows[1].name == "Rifle" && rows[2].name == "Grenade" && rows[3].name == "Bat");
    for (uint32_t i = 10; i < 16; ++i) all.push_back({i, "Rifle " + std::to_string(i), ArmKind::gun, 1, false});
    all[0].held = true;
    rows = armRows(all, 6, &more);
    check("too many: five rows and how many more", rows.size() == 5 && more == 5);
    check("the one in the hand is among them", rows.back().name == "Bat" && rows.back().held, rows.back().name);
    check("nothing at all", armRows({}, 6, &more).empty() && more == 0);
}

void finds() {
    bool other = true;
    std::vector<Change> c = changesOf({{1, 2}, {2, 5}}, {{1, 4}, {3, 1}}, 8, &other);
    check("more, new and gone", !other && c.size() == 3 && c[0].by == 2 && c[1].by == -5 && c[2].by == 1);
    Counts big;
    for (uint32_t i = 0; i < 20; ++i) big[i] = 1;
    check("another bag is no find", changesOf({}, big, 8, &other).empty() && other);
    check("nothing changed", changesOf(big, big, 8, &other).empty() && !other);
    NewsList n;
    n.add(1000, {1, 2}), n.add(2000, {2, 1}), n.add(3000, {1, 1});
    check("the same again is added up and stands first", n.all().size() == 2 && n.all()[0].goods == 1 && n.all()[0].by == 3 && n.all()[0].last == 3000);
    n.add(3500, {1, -3});
    check("taken and put back: nothing", n.all().size() == 1 && n.all()[0].goods == 2);
    n.tick(7999);
    check("stays six seconds", n.all().size() == 1);
    n.tick(8000);
    check("and goes", n.all().empty());
    check("the bag is read every two seconds, a slow one less often", nextLook(0.3) == 2000 && nextLook(5.0) == 5000 && nextLook(900.0) == 15000);
}

void days() {
    check("six in the morning, one o'clock, just before eight", dayPlace(6, 0).day && dayPlace(6, 0).share == 0.f && dayPlace(13, 0).day && about(dayPlace(13, 0).share, .5f, .01f) && dayPlace(19, 59).share > .99f);
    check("the night over midnight", !dayPlace(20, 0).day && dayPlace(20, 0).share == 0.f && about(dayPlace(1, 0).share, .5f, .01f) && dayPlace(5, 59).share > .99f);
    check("hours that are none", dayPlace(99, 99).share <= 1.f && dayPlace(-5, -5).share >= 0.f);
}

void hits() {
    HitWatch w;
    int asked = 0;
    const auto mine = [&] { ++asked; return true; };
    const auto not_mine = [&] { ++asked; return false; };
    check("a new target is no hit", w.feed(7, 200, false, mine) == Hit::none && asked == 0);
    check("health lost by you", w.feed(7, 150, false, mine) == Hit::hit && asked == 1);
    check("nothing more, nothing asked", w.feed(7, 150, false, mine) == Hit::none && asked == 1);
    check("somebody else did it", w.feed(7, 120, false, not_mine) == Hit::none);
    check("they get better", w.feed(7, 180, false, mine) == Hit::none);
    check("down", w.feed(7, 0, true, mine) == Hit::down && w.feed(7, 0, true, mine) == Hit::none);
    check("another one with less health is no hit", w.feed(8, 90, false, mine) == Hit::none && w.feed(0, 0, false, mine) == Hit::none);
    check("back after nobody: seen anew", w.feed(8, 40, false, mine) == Hit::none);
    check("a dead one is no target", w.feed(9, 0, true, mine) == Hit::none);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    craft(argv[1]), tilts(), horizons(), climbs(), texts(), breath(), acts(), seats(), weapons(), finds(), days(), hits();
    return vtest::finish("morewidgetstest");
}
