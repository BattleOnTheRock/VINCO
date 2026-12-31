// Release test, words "snowrain", "snowroof", "snowunder", "snowwhitecar", "snowcarword" and "snowmirror" (questions 620 to 625): snow lies under roofs, cars have
// none, and the mirror shows a green world. What the program itself says about the three is in the notes on snow; these ask the running game. Each compares pictures
// of one camera with something of known size in them, and each value is in the log. "snowrain", "snowroof", "snowwhitecar" and "snowmirror" change nothing but rows
// and natives; "snowunder" makes a picture of ours, "snowcarword" changes a byte of the game's code: these two could end the game.
// Only when asked for by name. Included after snow_rows_probe.inc.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
struct SnowThings {
    bool on = false, sat = false, phase = false;
    Vehicle first{}, second{};
    Vector3 at{};
    float way = 0.f;
} g_snowThings;
const char* const kSnowMirrorRows[] = {"View" VH_IN "Rear-view widget", "View" VH_IN "Rear-view picture", "View" VH_IN "Real mirror: model"};
void snowThingsEnd() {  // however the run ends
    SnowThings& s = g_snowThings;
    if (std::exchange(s.phase, false)) vhgs::g_rmPhase = 0;
    if (std::exchange(s.sat, false)) {
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        for (const char* row : kSnowMirrorRows) putBack(row);
    }
    for (Vehicle* v : {&s.first, &s.second})
        if (there(*v)) removeEntity(*v);
    s = {};
}
bool snowThingsReady(const char* title, int hour) {
    setMenuOpen(false);
    snowThingsEnd();
    const std::string why = vinco::snow::whyNot();
    line(std::string(title) + ": " + (why.empty() ? vinco::snow::status() : why));
    if (!why.empty()) return result(SKIP, title, why), false;
    snowShield();
    g_snowThings.on = g_snowTest.on = true, g_snowThings.at = g_snowTest.from = snowHere(), g_snowThings.way = g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
    skyKeep(), CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
    return true;
}
void snowThingsDone(const char* title) {
    once(std::string(title) + ": end", [title] {
        const bool looked = g_snowThings.on;
        snowThingsEnd(), snowEnd();
        line(fmt("measure: M%d %s: %s", g_round.now, title, looked ? "shown and taken back; the pictures say what is seen" : "not touched"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
void snowToTheWalk() {
    once("snow: the covered walk downtown", [] { beginTeleport(vec(-822.4f, 67.2f, 2.0f), "downtown"); });
    wait(16000, "snow: the covered walk downtown");
}

// 620. The game makes a picture from above of what keeps the rain off, but only while something falls. With it there: does the cover leave out the covered walk by
// itself, or with one of its five switches? (Question 505 tried them without anything falling.) The log says "rain picture on" or "off" for each.
void addSnowRain() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowToTheWalk();
    using namespace vinco::snow;
    const auto turned = [](int bits) { Look l = rowsLook(); l.turned = static_cast<uint8_t>(bits); return l; };
    addSnowLookRow(620, "with the rain picture", {{"rain-dry", 2, 0, 0, turned(0)},
                                                  {"rain-falls", 2, 2, 0, turned(0), 9},
                                                  {"rain-falls-a", 2, 2, 0, turned(kTurnA)},
                                                  {"rain-falls-b", 2, 2, 0, turned(kTurnB)},
                                                  {"rain-falls-c", 2, 2, 0, turned(kTurnC)},
                                                  {"rain-falls-d", 2, 2, 0, turned(kTurnD)},
                                                  {"rain-falls-e", 2, 2, 0, turned(kTurnE)},
                                                  {"rain-falls-abce", 2, 2, 0, turned(kTurnA | kTurnB | kTurnC | kTurnE)}}, 12);
}

// 621. Where are the low roofs? The same search the snow would use (vhx::snowAirOver), 24 m round you, as a map of letters in the log. Natives only.
void addSnowRoof() {
    if (rehearsal()) return once("snow roofs", [] { result(SKIP, "Snow roofs", "only in the game"); });
    snowToTheWalk();
    add("snow roofs: a look at every metre", 60000, [](ULONGLONG t) {
        constexpr int kWay = 24, kWide = 2 * kWay + 1, kATick = 20;
        static std::vector<float> air;
        static Vector3 c{};
        static double ms = 0.0;
        static int covered = 0;
        static float lowest = 0.f, highest = 0.f;
        if (t == 0) setMenuOpen(false), air.clear(), c = here(), ms = 0.0, covered = 0, lowest = 99.f, highest = 0.f;
        LARGE_INTEGER a, b, f;
        QueryPerformanceFrequency(&f), QueryPerformanceCounter(&a);
        for (int i = 0; i < kATick && air.size() < static_cast<std::size_t>(kWide) * kWide; ++i) {
            const int n = static_cast<int>(air.size()), x = n % kWide - kWay, y = kWay - n / kWide;  // north first
            const float is = vhx::snowAirOver({std::floor(c.x) + static_cast<float>(x) + 0.5f, std::floor(c.y) + static_cast<float>(y) + 0.5f}, c.z - 1.f);
            if (is >= 0.f) ++covered, lowest = std::min(lowest, is), highest = std::max(highest, is);
            air.push_back(is);
        }
        QueryPerformanceCounter(&b), ms += 1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(f.QuadPart);
        if (air.size() < static_cast<std::size_t>(kWide) * kWide) return t > 55000 ? (result(SKIP, "Snow roofs", "it took too long"), true) : false;
        line(fmt("snow roofs: round %.1f %.1f %.1f, north is up, one letter a metre: . open, a digit is the metres of air under a roof, @ you", c.x, c.y, c.z));
        for (int y = 0; y < kWide; ++y) {
            std::string row;
            for (int x = 0; x < kWide; ++x) {
                const float is = air[static_cast<std::size_t>(y) * kWide + x];
                row += x == kWay && y == kWay ? '@' : is < 0.f ? '.' : static_cast<char>('0' + std::min(static_cast<int>(is), 9));
            }
            line("snow roofs: " + row);
        }
        result(covered ? LOOK : SKIP, "Snow roofs: under a roof", fmt("%d of %d squares, %.1f to %.1f m of air; %.4f ms for each square", covered, kWide * kWide, covered ? lowest : 0.f, highest, ms / static_cast<double>(air.size())));
        g_snowTest.on = covered > 0, g_snowTest.from = c, g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
        skyKeep(), CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE);
        return true;
    });
    const auto on = [] { return g_snowTest.on; };
    once("snow roofs: from above", [] { if (g_snowTest.on) snowFromAbove(45.f); });
    shot("snowroof-above", on);
    for (const auto& [name, turn] : {std::pair{"snowroof-along", 2.6f}, std::pair{"snowroof-other-way", -0.6f}}) {
        once("snow roofs: beneath", [turn = turn] { if (g_snowTest.on) lookFrom(g_snowTest.from, g_snowTest.way + turn, 6.f, 1.6f, 0.8f, 65.f); });
        shot(name, on);
    }
    once("snow roofs: end", [] {
        const bool looked = g_snowTest.on;
        snowEnd();
        line(fmt("measure: M%d snow roofs: %s", g_round.now, looked ? "found, the map is in the log" : "no roof found here"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
// 625, only after "snowmap" and "snowmapsmall" (kMeasured). The map of ours with and without the ground under those roofs.
void addSnowUnder() {
    if (rehearsal()) return once("snow roofs", [] { result(SKIP, "Snow under roofs", "only in the game"); });
    snowToTheWalk();
    once("snow under roofs: ready", [] {
        std::string why = vinco::ownpicture::whyNot();
        if (why.empty() && !vhx::g_snowCourse.open()) why = "nothing is measured yet: snowmap and snowmapsmall come first";
        if (!why.empty()) return result(SKIP, "Snow under roofs", why);
        if (!snowThingsReady("Snow under roofs", 12)) return;
        vhx::g_snowPatches = true, vhx::g_snowSpeed = 40.f;
        press(kSnowGround, 2);
    });
    const auto on = [] { return g_snowThings.on; };
    for (const bool roofs : {false, true}) {
        once("snow under roofs", [roofs] { if (g_snowThings.on) vhx::g_snowRoofsToo = roofs; });
        wait(roofs ? 32000 : 15000, "snow under roofs: the picture is painted");
        once("snow under roofs: said", [roofs] {
            if (!g_snowThings.on) return;
            result(vinco::snow::mapLies() ? LOOK : FAIL, std::string("Snow under roofs: ") + (roofs ? "left out" : "as before"), fmt("%u squares looked at, %u under a roof; ", vhx::g_snowRoofs.looked(), vhx::g_snowRoofs.count()) + vinco::snow::status());
            lookFrom(g_snowTest.from, g_snowTest.way + 2.6f, 9.f, 2.6f, 0.5f, 60.f);
        });
        shot(roofs ? "snowunder-bare" : "snowunder-before", on);
        once("snow under roofs: from above", [] { if (g_snowThings.on) snowFromAbove(45.f); });
        wait(20000, "snow under roofs: the map is painted anew for the look from above");  // 073 of 2026-12-27 was taken in the middle of it
        shot(roofs ? "snowunder-bare-above" : "snowunder-before-above", on);
    }
    snowThingsDone("snow under roofs");
}

// ---- cars
Vehicle snowTestCar(float right) {
    const Vehicle v = snowDarkCar(kProbeCar, along(g_snowThings.at, g_snowThings.way, 8.f, right), g_snowThings.way + 1.5707963f);
    if (there(v)) ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
    return v;
}
void snowCarView() {  // both places in the picture, always the same
    const SnowThings& s = g_snowThings;
    topicCam(along(s.at, s.way, 0.5f, 0.f, 2.2f), along(s.at, s.way, 8.f, 0.f, 0.3f), 62.f);
}
// 622. White dirt: the game's own dirt with another colour, on a car of the test. The second car beside it stays as it is. Natives only; the colour cannot be asked
// for, so it cannot be given back: both cars go at the end.
void addSnowWhiteCar() {
    if (rehearsal()) return once("snow on cars", [] { result(SKIP, "White cars", "only in the game"); });
    add("white cars: ready", 9000, [](ULONGLONG t) {
        if (t == 0 && !snowThingsReady("White cars", 12)) return true;
        if (t == 0) press(kSnowGround, 2), g_snowThings.first = snowTestCar(-3.2f), g_snowThings.second = snowTestCar(3.2f);
        if (t < 6000) return false;
        if (!there(g_snowThings.first) || !there(g_snowThings.second)) result(SKIP, "White cars", "the game gave no two cars"), snowThingsEnd(), snowEnd();
        return true;
    });
    struct Step { const char* name; float dirt; bool white; float mud, unnamed; };
    static constexpr Step kSteps[] = {{"before", 0.f, false, 0.f, 0.f}, {"dirt", 1.f, false, 0.f, 0.f}, {"dirt-white", 1.f, true, 0.f, 0.f}, {"mud-white", 0.f, true, 1.f, 0.f},
                                      {"unnamed-white", 0.f, true, 0.f, 1.f}, {"all-white", 1.f, true, 1.f, 1.f}, {"clean-again", 0.f, true, 0.f, 0.f}};
    for (const Step& step : kSteps) {
        once(std::string("white cars: ") + step.name, [&step] {
            const Vehicle v = g_snowThings.first;
            if (!g_snowThings.on || !there(v)) return;
            line(fmt("white cars: %s now, the car on the left: dirt %.1f, mud %.1f, 0x5575CDEB38C8B5A0 %.1f, colour %s", step.name, step.dirt, step.mud, step.unnamed, step.white ? "white" : "its own"));
            if (step.white) vh::invoke<void>(0xF572D40E6E37C972ull, v, 255, 255, 255);
            VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, step.dirt);
            vh::invoke<void>(0x9B34CD75B2EA1B68ull, v, step.mud);      // _SET_VEHICLE_MUD_LEVEL
            vh::invoke<void>(0x5575CDEB38C8B5A0ull, v, step.unnamed);  // no name is known
            snowCarView();
        });
        wait(2500);
        shot(std::string("snowwhitecar-") + step.name, [] { return g_snowThings.on; });
    }
    once("white cars: said", [] { if (g_snowThings.on) result(LOOK, "White cars", "seven pictures: the car on the left changes, the one on the right does not"); });
    snowThingsDone("white cars");
}
// 623. The byte that makes a car count as any other thing (features/snow.cpp, Look::cars). The left car is there before, the right one comes after it: only that one
// should have snow. Taken back, a third state: does the right one lose it, or only cars that come later?
void addSnowCarWord() {
    if (rehearsal()) return once("snow on cars", [] { result(SKIP, "Snow on new cars", "only in the game"); });
    add("snow on new cars: ready", 9000, [](ULONGLONG t) {
        if (t == 0 && !snowThingsReady("Snow on new cars", 12)) return true;
        if (t == 0) press(kSnowGround, 2), g_snowThings.first = snowTestCar(-3.2f), snowCarView();
        if (t < 6000) return false;
        if (!there(g_snowThings.first)) result(SKIP, "Snow on new cars", "the game gave no car"), snowThingsEnd(), snowEnd();
        return true;
    });
    const auto on = [] { return g_snowThings.on; };
    shot("snowcarword-before", on);
    add("snow on new cars: the byte", 12000, [](ULONGLONG t) {
        static bool came = false;
        if (!g_snowThings.on) return true;
        if (t == 0) {
            came = false;
            line("snow on new cars: a byte of the game's code changes now");  // in the log before it happens
            vinco::snow::Look l = vinco::snow::rowsLook();
            l.cars = true, vinco::snow::look(l);
        }
        if (!came && vinco::snow::carsCount() && t > 1000) came = true, g_snowThings.second = snowTestCar(3.2f);
        if (t < 8000) return false;
        result(vinco::snow::carsCount() && there(g_snowThings.second) ? LOOK : FAIL, "Snow on new cars: the byte is changed", vinco::snow::status());
        snowCarView();
        return true;
    });
    shot("snowcarword-changed", on);
    once("snow on new cars: from the side", [] { if (g_snowThings.on && there(g_snowThings.second)) lookFrom(whereIs(g_snowThings.second), g_snowThings.way + 2.4f, 4.5f, 2.2f, 0.4f, 50.f); });
    shot("snowcarword-new-car", on);
    once("snow on new cars: back", [] { if (g_snowThings.on) vinco::snow::look(vinco::snow::rowsLook()), snowCarView(); });
    wait(4000);
    once("snow on new cars: is it back", [] { if (g_snowThings.on) result(vinco::snow::carsCount() ? FAIL : PASS, "Snow on new cars: the byte is back", vinco::snow::status()); });
    shot("snowcarword-back", on);
    snowThingsDone("snow on new cars");
}

// 624. The mirror while snow lies: the reflection everybody has, then the game's own mirror picture (the row for testers). From your seat behind the car's camera.
void addSnowMirror() {
    if (rehearsal()) return once("snow in the mirror", [] { result(SKIP, "Snow in the mirror", "only in the game"); });
    add("snow in the mirror: ready", 14000, [](ULONGLONG t) {
        if (t == 0 && !snowThingsReady("Snow in the mirror", 12)) return true;
        if (!g_snowThings.on) return true;
        if (t == 0) {
            press(kSnowGround, 2), g_snowThings.first = snowTestCar(0.f), g_snowThings.sat = true;
            press(kSnowMirrorRows[0], 1), press(kSnowMirrorRows[1], 0), press(kSnowMirrorRows[2], 0);
        }
        if (t > 1500 && !myVehicle().valid() && there(g_snowThings.first)) PED::SET_PED_INTO_VEHICLE(me(), g_snowThings.first, -1);
        if (t < 9000) return false;
        if (!myVehicle().valid()) result(SKIP, "Snow in the mirror", "you do not sit in the car"), snowThingsEnd(), snowEnd();
        else cameraBehind();
        return true;
    });
    for (const bool phase : {false, true}) {
        add(phase ? "snow in the mirror: the game's own picture" : "snow in the mirror: the reflection", 9000, [phase](ULONGLONG t) {
            if (!g_snowThings.on) return true;
            if (t == 0 && phase && !::g_labsEnabled) line("snow in the mirror: the rows for testers are off, so there is only the reflection");
            if (t == 0 && phase && ::g_labsEnabled) line("snow in the mirror: the game's own mirror picture now"), g_snowThings.phase = true, vhgs::g_rmPhase = 1;
            if (t < 6000) return false;
            const auto& m = vhgs::g_rm;
            result(m.shown ? LOOK : SKIP, phase ? "Snow in the mirror: the game's own picture" : "Snow in the mirror: the reflection", fmt("shown %d, passing %d, picture row %d, %s%s; ", m.shown, m.passing, vhgs::g_rmPhase, m.why, m.back && *m.back ? (std::string(", went back: ") + m.back).c_str() : "") + vinco::snow::status());
            return true;
        });
        shot(phase ? "snowmirror-phase" : "snowmirror-reflection", [] { return g_snowThings.on; });
    }
    snowThingsDone("snow in the mirror");
}
#undef VH_IN
}  // namespace vhrt
