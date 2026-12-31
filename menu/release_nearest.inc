// Release test, part "nearest" (2026-12-26): the row "Get into the closest vehicle". Two cars of the test: a person sits at the wheel of the
// near one, the far one is empty. The row has to take the far one's wheel, not a seat beside the person, and not to say that nothing is there.
// Then the far one goes: now a seat in the near one, or the wheel of a car of the street. What stood around, how far and with which seat free
// is read by the test itself before each press, so cars of the street do not spoil the answer. The riot's car asks the same list of the game.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct Nearest {
    bool on = false;
    Vehicle cars[2];
    Ped driver;
    struct Seen { Entity e; float metres; bool wheel; };
    std::vector<Seen> seen;  // before the press
    int good = 0, asked = 0;
} g_nearest;
const char* const kNearestRow = "Go to" VH_IN "Get into the closest vehicle";
void nearestEnd() {  // finish() calls it, too
    Nearest& n = g_nearest;
    if (!n.on) return;
    n.on = false;
    if (me().valid() && myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
    if (thereIs(n.driver) > 0.5) deletePerson(n.driver);
    n.driver = Ped{};
    for (Vehicle& v : n.cars) clearAway(v);
}
void nearestPress(const char* what, bool wantWheel) {
    const std::string name = std::string("Get into the closest vehicle: ") + what;
    add(std::string("nearest: ") + what, 9000, [name, wantWheel](ULONGLONG t) {
        Nearest& n = g_nearest;
        if (thereIs(n.driver) < 0.5) return true;
        if (t == 0) {
            n.seen.clear(), ++n.asked;
            std::vector<Entity> raw;
            nearbyListOf(me(), raw, false);
            for (const Entity& e : raw)
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && !ENTITY::IS_ENTITY_DEAD(e) && metresTo(e) <= 50.0)
                    n.seen.push_back({e, static_cast<float>(metresTo(e)), !VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1).valid()});
            for (const Nearest::Seen& s : n.seen) line(fmt("nearest: %.1f m away%s, at the wheel %s", s.metres, s.e == n.cars[0] ? " (the test's near one)" : s.e == n.cars[1] ? " (the test's far one)" : "", s.wheel ? "nobody" : "somebody"));
            if (!press(kNearestRow)) return result(FAIL, name, "the row is not there"), true;
            return false;
        }
        const Vehicle in = myVehicle();
        if (!in.valid() && t < 6000) return false;
        if (!in.valid()) return result(FAIL, name, fmt("you sit nowhere after 6 s; %zu vehicles within 50 m", n.seen.size())), true;
        if (t < 1500) return false;
        const bool wheel = VEHICLE::GET_PED_IN_VEHICLE_SEAT(in, -1) == me();
        float mine = -1.f, least = -1.f;
        for (const Nearest::Seen& s : n.seen) {
            if (s.e == in) mine = s.metres;
            if (s.wheel && (least < 0.f || s.metres < least)) least = s.metres;
        }
        // Half a metre: cars of the street go on between the look and the press. One the test did not see came from the lists of the people near you.
        const bool nearestOne = !wheel || mine < 0.f || least < 0.f || mine < least + 0.5f;
        const bool good = nearestOne && (wantWheel ? wheel : wheel || in == n.cars[0]);
        n.good += good;
        result(good ? PASS : FAIL, name, fmt("%s, %.1f m away (closest free wheel %.1f m; -1: none seen), %s", in == n.cars[0] ? "the test's near one" : in == n.cars[1] ? "the test's far one" : "a car of the street", mine, least, wheel ? "at the wheel" : "on another seat"));
        return true;
    });
    shot(std::string("nearest-") + (wantWheel ? "wheel" : "seat"), [] { return myVehicle().valid(); });
    add("nearest: out again", 5000, [](ULONGLONG t) {
        return outOfTheCar(t) && t > 900;
    });
}
void addNearest() {
    add("nearest: two cars and somebody at the wheel", 20000, [](ULONGLONG t) {
        Nearest& n = g_nearest;
        if (t == 0) {
            n = Nearest{}, n.on = true;
            for (int i = 0; i < 2; ++i) {
                float turn = ENTITY::GET_ENTITY_HEADING(me());
                Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 7.f, 0.5f));
                groundForCar(&at, &turn);
                if (i) at.x -= std::sin(turn) * 7.f, at.y += std::cos(turn) * 7.f;  // behind the near one, with a gap
                if (!spawnVehicle(0x1E4C5B339626C217ull, at, turn, &n.cars[i]) || !n.cars[i].valid()) return result(SKIP, "Get into the closest vehicle", "the game gave no test car"), nearestEnd(), true;
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(n.cars[i], TRUE, TRUE);
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(n.cars[i], TRUE, 0, FALSE);
            }
            const Vector3 beside = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(-1.f, 2.5f, 0.f));
            for (const auto& u : vinco::dresser::uniforms())
                if (spawnPed(u.key, beside, ENTITY::GET_ENTITY_HEADING(me()), &n.driver) && n.driver.valid()) break;
            if (!n.driver.valid()) return result(SKIP, "Get into the closest vehicle", "the game gave no test person"), nearestEnd(), true;
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(n.driver, TRUE);
            return false;
        }
        if (thereIs(n.driver) < 0.5) return true;
        if (t < 1000) return false;
        if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(n.cars[0], -1) == n.driver) return t > 2500;
        if (t > 15000) return result(SKIP, "Get into the closest vehicle", "the test person does not take the wheel"), nearestEnd(), true;
        if (!g_phase || t > 6000) g_phase = 1, PED::SET_PED_INTO_VEHICLE(n.driver, n.cars[0], -1);
        return false;
    });
    nearestPress("the near one is driven, the far one is empty", true);
    once("nearest: the far one goes", [] { clearAway(g_nearest.cars[1]); });
    wait(1200);
    nearestPress("only the driven one is left", false);
    once("nearest: end", [] {
        const Nearest& n = g_nearest;
        line(fmt("measure: M%d %s the row took the right seat %d of %d times", g_round.now ? g_round.now : 411, !n.asked ? "open" : n.good == n.asked ? "yes" : "no", n.good, n.asked));
        nearestEnd();
    });
}
}  // namespace vhrt
#undef VH_IN
