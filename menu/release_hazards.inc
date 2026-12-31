// Release test, part "hazards" (2026-12-26): the blinkers of the menu at dusk on a quiet road. After every press the game is asked which
// indicators are on; with the hazard lights on it should be both at once, and six pictures of the front show what is lit. Then out of the car, back in, off, and whether anything stays lit. Included by release_test.inc after release_horn.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct HazardTest { bool on = false; int good = 0, bad = 0, way = -1; } g_hazardTest;
void hazardsEnd() {  // however the run ends
    if (!g_hazardTest.on) return;
    g_hazardTest.on = false;
    std::string why;
    if (g_car.valid()) vhx::hazards(g_car, false, "", &why);
    topicCamOff();
    skyBack();
}
int sidesLit() { return (vhx::indicatorOn(g_car, true) ? 1 : 0) | (vhx::indicatorOn(g_car, false) ? 2 : 0); }
// Presses a part of the row and looks a second later: 0 none, 1 left, 2 right.
void addBlinkerPress(const char* part, const char* say, int wanted) {
    const std::string key = std::string("This vehicle" VH_IN "Blinkers" VH_IN) + part, name = std::string("Blinkers: ") + say;
    add(name, 4000, [key, name, wanted](ULONGLONG t) {
        if (!g_car.valid() || !vhx::hazardNatives()) return result(SKIP, name, "no car, or the indicators cannot be read"), true;
        if (t == 0 && !press(key)) return ++g_hazardTest.bad, result(FAIL, name, "the row was not found"), true;
        if (t < 1000) return false;
        const int lit = sidesLit(), wants = wanted < 0 ? 3 : wanted;  // the hazard lights are both
        if (wanted < 0 && g_hazardTest.way != 0) return result(LOOK, name, fmt("left %d, right %d: they take turns", lit & 1, lit >> 1)), true;
        ++(lit == wants ? g_hazardTest.good : g_hazardTest.bad);
        result(lit == wants ? PASS : FAIL, name, fmt("the game says left %d, right %d; expected left %d, right %d", lit & 1, lit >> 1, wants & 1, wants >> 1));
        return true;
    });
}
void addHazards() {
    if (rehearsal()) return once("hazards", [] { result(SKIP, "Hazard lights", "only in the game"); });
    quietPlace();
    once("hazards: at dusk", [] { g_hazardTest = {}, g_hazardTest.on = true, setMenuOpen(false), skyKeep(), CLOCK::SET_CLOCK_TIME(20, 30, 0, FALSE); });
    takeCar("hazards: into a car", true);
    wait(1500);
    addBlinkerPress("LEFT", "left", 1);
    addBlinkerPress("RIGHT", "right", 2);
    once("hazards: on", [] {
        const bool pressed = g_car.valid() && press("This vehicle" VH_IN "Blinkers" VH_IN "HAZARDS");
        const vhx::HazardCar* const h = vhx::hazardsOf(g_car);
        g_hazardTest.way = !pressed || !h ? -1 : h->run.way() == vinco::hazards::Way::light ? 0 : 1;
        result(g_hazardTest.way == 0 ? PASS : g_hazardTest.way == 1 ? LOOK : FAIL, "Hazard lights: the way this car has",
               g_hazardTest.way == 0 ? "its own light: left and right are on together" : g_hazardTest.way == 1 ? "left and right take turns" : "the row did nothing");
        if (g_car.valid()) lookFrom(whereIs(g_car), ENTITY::GET_ENTITY_HEADING(g_car), 5.5f, 1.1f, 0.2f, 45.f, 2.6f);
    });
    wait(700, "hazards: the camera");
    for (int i = 1; i <= 6; ++i) shot("hazards-" + std::to_string(i)), wait(130);  // six moments of a light that flashes
    add("hazards: out of the car", 5000, [](ULONGLONG t) {
        if (t == 0) topicCamOff();
        if (t == 0 && myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        if (t < 2000) return false;
        const bool still = vhx::hazardsOn(g_car);
        const int lit = g_car.valid() ? sidesLit() : 0;
        const bool good = still && (g_hazardTest.way != 0 || lit == 3);
        ++(good ? g_hazardTest.good : g_hazardTest.bad);
        result(good ? PASS : FAIL, "Hazard lights: they stay on when you get out", fmt("the menu keeps them on: %d; the game says left %d, right %d", still, lit & 1, lit >> 1));
        if (g_car.valid()) lookFrom(whereIs(g_car), ENTITY::GET_ENTITY_HEADING(g_car), 5.5f, 1.1f, 0.2f, 45.f, 2.6f);
        return true;
    });
    for (int i = 1; i <= 3; ++i) shot("hazards-empty-" + std::to_string(i)), wait(130);
    once("hazards: the camera goes", topicCamOff);
    takeCar("hazards: back in", true);
    wait(800);
    addBlinkerPress("HAZARDS", "hazard lights off, nothing stays lit", 0);
    addBlinkerPress("HAZARDS", "hazard lights once more", -1);
    addBlinkerPress("RIGHT", "the right one ends them", 2);
    addBlinkerPress("RIGHT", "off again", 0);
    // The function that was described as the hazard lights: by the program it lights the left one, then the right one, and that puts the left out.
    once("hazards: the other function", [] {
        if (!g_car.valid() || !nativeExists(0x330984446DA4D737ull)) return;
        VEHICLE::VINCO_SET_LEFT_THEN_RIGHT_INDICATOR(g_car, TRUE);
        const int lit = sidesLit();
        VEHICLE::VINCO_SET_LEFT_THEN_RIGHT_INDICATOR(g_car, FALSE);
        line(fmt("hazards: VINCO_SET_LEFT_THEN_RIGHT_INDICATOR on: left %d, right %d; off: %d", lit & 1, lit >> 1, sidesLit()));
    });
    once("hazards: end", [] {
        const HazardTest h = g_hazardTest;
        hazardsEnd();
        const char* const answer = h.bad ? "no" : h.way == 0 && h.good >= 6 ? "yes" : "open";
        line(fmt("measure: M%d %s %d looks as expected, %d not; way %s; the pictures hazards-1 to 6 show whether both sides are lit", g_round.now ? g_round.now : 396, answer, h.good, h.bad,
                 h.way == 0 ? "its own light" : h.way == 1 ? "turns" : "unknown"));
        g_menuHow = h.bad || h.way == 0 ? "answered" : h.way == 1 ? "unclear" : "skipped";
    });
    leaveCar(true);
}
}  // namespace vhrt
#undef VH_IN
