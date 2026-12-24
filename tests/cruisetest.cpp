// The arithmetic of the speedometer's cruise control (menu/cruise_core.h): the table and the crash rule it shares with the Lua mod,
// whole drives at 30, 60 and 144 pictures a second, and what ends it.
#include "../menu/cruise_core.h"
#include "../menu/lang.h"

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "support/check.h"

using namespace vhcruise;
static bool about(float a, float b, float off = 0.0005f) { return std::fabs(a - b) <= off; }
static std::string num(float v) { return std::to_string(v); }
constexpr float kNone = std::numeric_limits<float>::quiet_NaN(), kEndless = std::numeric_limits<float>::infinity();

static void table() {
    struct Row { float now, set, top, seconds, want; };
    for (const Row& r : {Row{10, 20, 60, 0.1f, 10.5f}, Row{10, 20, 24, 0.1f, 10.25f}, Row{10, 20, 90, 0.1f, 10.6f}, Row{10, 20, kNone, 0.1f, 10.4167f}, Row{10, 20, 0, 0.1f, 10.4167f},
                         Row{10, 20, kEndless, 0.1f, 10.4167f}, Row{28, 40, 30, 0.1f, 28.25f}, Row{29.5f, 40, 30, 0.1f, 30}, Row{25, 20, 60, 0.1f, 24.7f}, Row{20.6f, 20, 60, 0.016f, 20},
                         Row{10, 20, 60, 5.f, 10.5f}, Row{10, 20, 60, 0.f, 10.f}, Row{10, 20, 60, -1.f, 10.f}, Row{19.2f, 20, 60, 0.f, 20.f}, Row{21.05f, 20, 60, 0.1f, 20.75f}}) {
        const float got = nextSpeed(r.now, r.set, r.top, r.seconds);
        check("next speed: " + num(r.now) + " to " + num(r.set) + ", top " + num(r.top) + ", " + num(r.seconds) + " s", about(got, r.want), num(got) + ", wanted " + num(r.want));
    }
    check("next speed: never past the goal", nextSpeed(18.9f, 20, 72, 0.1f) <= 20.f && nextSpeed(21.1f, 20, 72, 0.1f) >= 20.f);
}
static void numbers() {
    check("numbers: 80 kph and 50 mph", shown(80 / 3.6f, false) == 80 && shown(speedOf(50, true), true) == 50 && shown(kNone, false) == 0);
    bool same = true;
    for (int n = 0; n <= 300; ++n) same = same && shown(speedOf(n, false), false) == n && shown(speedOf(n, true), true) == n;
    check("numbers: every whole number comes back", same);
    check("limits: 20 to 290 kph, 15 to 180 mph", limited(5, false, kNone) == 20 && limited(500, false, kNone) == 290 && limited(5, true, 0) == 15 && limited(500, true, 0) == 180);
    check("limits: not above what the car can do, in whole numbers", limited(200, false, 45.f) == 162 && limited(200, true, 45.f) == 100);
    check("limits: a car slower than the lowest number does not count", limited(20, false, 5.5f) == 20 && limited(60, false, 5.5f) == 60);
}

// A car that does what it is asked, driven for some seconds. What the driver does and what happens to the car: `world`.
struct Car { float speed, top; };
template <class World>
static End drive(Holder& hold, Car& car, float fps, float seconds, World world) {
    for (float t = 0; t < seconds; t += 1.f / fps) {
        Moment m;
        m.seconds = t > 0 ? 1.f / fps : 0.f;
        world(t, m, car);
        m.speed = car.speed;
        if (m.forward == 0.f) m.forward = car.speed;
        if (const End e = hold.look(m); e != End::none) return e;
        if (const auto want = hold.wish(m)) car.speed = *want;
    }
    return End::none;
}
static void crash() {
    for (const float fps : {30.f, 60.f, 144.f}) {
        const std::string at = num(fps).substr(0, 3) + " pictures a second";
        Holder h;
        Car car{80 / 3.6f, 60};
        h.start(car.speed, car.speed, false, car.top);
        check("crash: 80 to 40 kph within 0.1 s, " + at, drive(h, car, fps, 2.f, [&](float t, Moment&, Car& c) {
            if (t > 1.f) c.speed = std::max(40 / 3.6f, 80 / 3.6f - (t - 1.f) * (40 / 3.6f) / 0.1f);
        }) == End::crash);
        check("crash: it is off then", !h.on());
        // the hardest brake there is, without the brake key: a hill, water, another car that pushes
        CrashWatch w;
        w.start(40);
        bool hit = false;
        for (float v = 40; v > 0; v -= 12.f / fps) hit = hit || w.hit(v, 1.f / fps);
        check("crash: 12 m/s lost each second is none, " + at, !hit);
        bool jump = false;
        w.start(10);
        for (float v = 10; v < 60; v += 20.f / fps) jump = jump || w.hit(v, 1.f / fps);
        check("crash: getting faster is none, " + at, !jump);
    }
    CrashWatch w;
    w.start(20);
    check("crash: 7 m/s at once is the border", !w.hit(13.1f, 0) && w.hit(12.9f, 0));
}
static void switchingOn() {
    Holder h;
    const auto starts = [&](int number, bool mph) { return h.start(speedOf(number, mph), speedOf(number, mph), mph, 60); };
    check("on: not at 19 kph, 14 mph", !starts(19, false) && !starts(14, true) && !h.on());
    check("on: from 20 kph, 15 mph", starts(20, false) && h.number(false) == 20 && starts(15, true) && h.number(true) == 15);
    check("on: the speed as a whole number", h.start(22.4f, 22.4f, false, 60) && h.number(false) == 81 && about(h.set(), 81 / 3.6f));
    check("on: not backwards", !h.start(10, -10, false, 60));
    check("on: not with a speed that is no number", !h.start(kNone, 0, false, 60));
    check("on: faster than the car's own top, downhill", h.start(60, 60, false, 45.f) && h.number(false) == 162);
    check("on: a speed nobody has set before", h.start(120, 120, false, kNone) && h.number(false) == 290);
    h.stop();
    check("off: nothing is asked any more", !h.on() && !h.wish({}) && h.look({}) == End::none);
    h.change(10, false);
    check("off: + and - do nothing", h.number(false) == 290);
}
static void holding() {
    Holder h;
    Car car{80 / 3.6f, 60};
    h.start(car.speed, car.speed, false, car.top);
    End e = drive(h, car, 60, 3, [](float, Moment&, Car& c) { c.speed -= 0.05f; });  // uphill
    check("holding: 80 kph uphill", e == End::none && about(car.speed, 80 / 3.6f), num(car.speed * 3.6f));
    const float before = h.set();
    check("unit: the number changes, the speed stays", h.number(true) == 50 && h.set() == before);
    e = drive(h, car, 60, 3, [](float, Moment&, Car&) {});
    check("unit: the car does not get faster", e == End::none && about(car.speed, 80 / 3.6f));
    h.change(10, true);
    check("+ in the other unit: from 50 to 60 mph", h.number(true) == 60);
    h.change(-10, true), h.change(-10, true);
    check("- twice: 40 mph", h.number(true) == 40);
    for (int i = 0; i < 50; ++i) h.change(-10, true);
    check("-: not under the lowest", h.number(true) == 15);
    for (int i = 0; i < 50; ++i) h.change(10, true);
    check("+: not above the car's own top", h.number(true) == 134);  // 60 m/s

    h.start(20, 20, false, 60);
    car = {20, 60};
    e = drive(h, car, 60, 3, [](float t, Moment& m, Car& c) { if (t < 2) m.gas = true, c.speed = std::min(35.f, c.speed + 0.2f); });
    check("gas: you go faster, and it is no crash when you let go", e == End::none && car.speed < 35.f && car.speed > 30.f, num(car.speed));
    e = drive(h, car, 60, 10, [](float, Moment&, Car&) {});
    check("gas: back to the set speed", e == End::none && about(car.speed, 20));
    Moment m;
    m.speed = 15, m.forward = 15, m.gas = true, m.seconds = 0.1f;
    check("gas: slower than set it still pulls", h.wish(m) && *h.wish(m) > 15);
    car = {20, 60};
    float slowest = 99;
    e = drive(h, car, 60, 4, [&](float t, Moment&, Car& c) { if (t > 1 && t < 1.1f) c.speed = 14; slowest = std::min(slowest, c.speed); });
    check("a bump of 6 m/s: it goes on", e == End::none && about(car.speed, 20) && about(slowest, 14));
}
static void ending() {
    const auto fresh = [] { Holder h; h.start(20, 20, false, 60); return h; };
    const auto ends = [&](Moment m) { Holder h = fresh(); m.speed = m.speed == 0 ? 20 : m.speed; m.forward = m.forward == 0 ? 20 : m.forward; const End e = h.look(m); return h.on() == (e == End::none) ? e : End::none; };
    Moment m;
    check("ends: left the car", (m = {}, m.atWheel = false, ends(m)) == End::left);
    check("ends: the brake", (m = {}, m.brake = true, ends(m)) == End::brake);
    check("ends: the brake also with the gas pressed", (m = {}, m.brake = m.gas = true, ends(m)) == End::brake);
    check("ends: rolling backwards, from 1 m/s on", (m = {}, m.forward = -1.1f, ends(m)) == End::backwards && (m.forward = -0.9f, ends(m)) == End::none);
    check("ends: not for a speed that is no number", (m = {}, m.speed = kNone, ends(m)) == End::none && !fresh().wish(m));

    Holder h = fresh();
    bool on = true;
    for (int i = 0; i < 20; ++i) on = on && h.lookUnder(false, 0, 0, 60) == End::none;
    check("engine: a game that always says no does not end it", on && h.on());
    check("engine: yes, then no", h.lookUnder(true, 0, 0, 60) == End::none && h.lookUnder(false, 0, 0, 60) == End::engine && !h.on());
    h = fresh();
    check("engine: the yes of the last drive does not count", h.lookUnder(false, 0, 0, 60) == End::none);
    check("tank: something in it", h.lookUnder(true, 60, 0.1f, 60) == End::none && h.lookUnder(true, 60, kNone, 60) == End::none);
    check("tank: a car without one", h.lookUnder(true, 0, 0, 60) == End::none && h.lookUnder(true, kNone, 0, 60) == End::none);
    check("tank: empty", h.lookUnder(true, 60, 0, 60) == End::tank && !h.on());
    h = fresh();
    h.lookUnder(true, 0, 0, 12.f);  // the car lost its top speed
    m = {}, m.speed = m.forward = 11.5f;
    check("top speed: asked again while it holds", h.wish(m) && about(*h.wish(m), 12.f));

    std::string all;
    for (const End e : {End::left, End::brake, End::crash, End::engine, End::tank}) all += std::string(reasonOf(e)) + ";";
    check("reasons: the words in the pill", all == "LEFT THE CAR;BRAKE;CRASH;ENGINE STOPPED;TANK EMPTY;" && !reasonOf(End::backwards) && !reasonOf(End::none), all);
}

// What it says: how long, from when on, and where. Every answer and every reason has to be on the screen.
static void saying() {
    Notice n;
    check("says: nothing at first", !n.says(0) && !n.says(100000));
    n.tell("A", true, 1000, false);
    n.tick(1000, false);
    check("says: 2.5 s", n.say == "A" && n.sayOff && n.says(1000) && n.says(3499) && !n.says(3500));
    n.tick(2000, false), n.tick(3400, true);
    check("says: the menu that opens over it does not make it longer", !n.says(3500));
    n.tell("B", false, 10000, true);  // the row, in the open menu
    bool waits = true;
    for (std::uint64_t t = 10000; t < 70000; t += 16) n.tick(t, true), waits = waits && n.says(t);
    n.tick(70000, false);
    check("says: from the row on, its time begins when the menu closes", waits && n.says(70000) && n.says(72499) && !n.says(72500));
    n.tick(72000, false), n.tick(72100, true), n.tick(90000, false);
    check("says: only once", !n.says(72500) && !n.says(90000));
    n.tell("C", true, 80000, true), n.tell("D", true, 80010, false), n.tick(80020, false);
    check("says: a newer one from the key does not wait", n.say == "D" && !n.says(82510));

    int unseen = 0, setUnseen = 0, faults = 0;
    for (int i = 0; i < 16; ++i) {
        const Look l{(i & 1) != 0, (i & 2) != 0, (i & 4) != 0, (i & 8) != 0};
        if (l.rides && l.drives) continue;
        const Pill says = pillPlace(l, false, true), holds = pillPlace(l, true, false), idle = pillPlace(l, false, false);
        unseen += says == Pill::none, setUnseen += l.drives && holds == Pill::none;
        const bool dial = l.shown && !l.simple && l.drives, line = l.shown && l.simple && !l.rides;  // what is drawn at all
        for (const Pill p : {says, holds, idle}) faults += (p == Pill::dial && !dial) || (p == Pill::line && !line) || (p == Pill::alone && (dial || line));
        faults += idle == Pill::alone || (!l.drives && holds == Pill::alone);
    }
    check("pill: a message is seen in every look, at the wheel, on foot and beside somebody who drives", unseen == 0, std::to_string(unseen));
    check("pill: the set speed is seen in every look at the wheel", setUnseen == 0, std::to_string(setUnseen));
    check("pill: only on what is drawn, and alone only with something to say", faults == 0, std::to_string(faults));
    check("pill: in the dial while you drive", pillPlace({true, false, false, true}, true, true) == Pill::dial);
    check("pill: on foot with the dial's look it stands alone", pillPlace({true, false, false, false}, false, true) == Pill::alone);
    check("pill: the simple line carries it, on foot as well", pillPlace({true, true, false, false}, false, true) == Pill::line && pillPlace({true, true, false, true}, true, false) == Pill::line);
}

// Whatever can stand in the pill has words in both languages. SOURCE: the folder with lang/.
static void languages(const char* source) {
    check("set speed: with its unit", holdsText(80, false) == "CRUISE  80 kph" && holdsText(50, true) == "CRUISE  50 mph");
    vhlang::load(source);
    std::vector<std::string> all = {holdsText(80, false), holdsText(50, true), "CRUISE OFF", "CRUISE  \xC2\xB7  GET IN A VEHICLE", "CRUISE  \xC2\xB7  FROM 20 KPH ON", "CRUISE  \xC2\xB7  FROM 15 MPH ON"};
    for (const End e : {End::left, End::brake, End::crash, End::engine, End::tank}) all.push_back(std::string("CRUISE OFF  \xC2\xB7  ") + reasonOf(e));
    for (const int language : {1, 2}) {
        vhlang::current() = language;
        for (const std::string& s : all) {
            const std::string t = vhlang::tr(s);
            check((language == 1 ? "German: " : "Spanish: ") + s, t != s && t.find("CRUISE") == std::string::npos && (s.find("80") == std::string::npos || t.find("80") != std::string::npos), t);
        }
    }
    vhlang::current() = 0;
}

int main(int count, char** args) {
    if (count > 1) languages(args[1]);
    else check("languages: the folder of the source is given", false);
    saying();
    table();
    numbers();
    crash();
    switchingOn();
    holding();
    ending();
    return vtest::finish("cruisetest");
}
