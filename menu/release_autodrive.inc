// Release test, part "autodrive" (2026-12-27): auto-drive to a destination of the test's own, with the indicators and the parking. Every
// second the speed, the indicators as the game tells them, and what is left go into the log; pictures are taken in a turn, where it waits
// and when it is parked. At the end: how far the car stands from the middle of the road. The game has no word for the kerb, so that
// distance is for the picture. Asked by the word "autodrive" in the rounds. Included by release_test.inc after release_drive.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kAutoBlink = "Go to" VH_IN "Auto-drive: indicators";
const char* const kAutoPark = "Go to" VH_IN "Auto-drive: park at the goal";
struct AutoDriveTest {
    bool on = false, began = false, parking = false, flashed = false, onRoad = false, leftAhead = false;
    int left = 0, right = 0, wrong = 0, stands = 0, longest = 0;  // looks with that one lit; with both lit on the way; seconds in a row it stood
    double fastest = 0.0, seconds = 0.0;
    ULONGLONG nextLook = 0, shotFrom = 0;
    int shotStep = 0;
    std::string shotName;
    bool turned = false, waited = false;  // their pictures are taken
    int looked = 0;                       // looks at which it stood, and of them:
    int light = 0, waits = 0, empty = 0, things = 0;  // at a light, behind a car with a driver, behind one without, before something else
    int backs = 0;                        // times it went back a little
    bool back = false;
    int rounds = 0;                       // times it went round an empty car by itself
    bool round = false;
} g_autoTest;
void autodriveEnd() {  // however the run ends
    if (!g_autoTest.on) return;
    g_autoTest.on = false;
    vinco::autodrive::stop(nullptr);
    vhx::driveLamps(true);
    for (const char* const key : {kAutoBlink, kAutoPark}) putBack(key);
    mapGoalAway();
}
void addAutoDrive() {
    if (rehearsal()) return once("autodrive", [] { result(SKIP, "Auto-drive: indicators and parking", "only in the game"), g_menuHow = "skipped"; });
    once("autodrive: begin", [] { g_autoTest = {}, g_autoTest.on = true, setMenuOpen(false); });
    mapGoal("autodrive: a destination on the game's map");
    wait(1500, "autodrive: the map is gone");
    takeCar("autodrive: into a car", true);
    wait(1200);
    // On 2026-12-27 the one try found no road, the car lay on its side against a pillar and stood for 93 s: ask again, look how it stands, and say so.
    add("autodrive: onto the road", 25000, [](ULONGLONG t) {
        static ULONGLONG asked = 0, put = 0;
        if (!g_car.valid()) return true;
        if (t == 0) asked = put = 0, g_autoTest.onRoad = false;
        const auto stands = [] { return VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(g_car) && ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_car) > 0.9f && ENTITY::GET_ENTITY_SPEED(g_car) < 0.5f; };
        if (put && t - put >= 1500 && stands()) return g_autoTest.onRoad = true;
        if (t > 22000) return line(put ? "autodrive: the car does not stand on its wheels on the road" : "autodrive: no road for cars within 80 m"), true;
        if ((put && t - put < 5000) || (asked && t - asked < 1000)) return false;
        asked = t + 1;
        const Vector3 here = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
        for (const float up : {0.f, 6.f, -6.f}) {
            alignas(16) float node[8] = {}, way[8] = {};
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(vec(here.x, here.y, here.z + up), reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(node[0]) || !std::isfinite(way[0]) ||
                distanceBetween(vec(node[0], node[1], node[2]), here) > 80.f) continue;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_car, vec(node[0], node[1], node[2] + 1.f), FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(g_car, way[0]);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            put = t + 1;
            line(fmt("autodrive: the car goes onto the road, %.0f m away", distanceBetween(vec(node[0], node[1], node[2]), here)));
            break;
        }
        return false;
    });
    wait(1500);
    // On 2026-12-27, 21:57, the way led through the town's traffic and to the right only: 82 s behind other cars, no bend to the left, no parking.
    // So the start is chosen by the way: the game's own route to the destination must be short and have a bend to the left. The streets are
    // calm (rounds.txt), the lights stay.
    add("autodrive: a way with a bend to the left", 110000, [](ULONGLONG t) {
        static ULONGLONG put = 0;
        static int at = 0;
        static Vector3 first;
        static float firstTurn = 0.f;
        if (!g_autoTest.onRoad || !g_car.valid()) return true;
        const auto& g_nav = vhgs::g_nav;
        const Vector3 here = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
        if (t == 0) put = 0, at = 0, first = here, firstTurn = ENTITY::GET_ENTITY_HEADING(g_car);
        vhgs::g_routeWantedAt = GetTickCount64();  // read it, also without the navigation widget
        const auto stand = [&](const Vector3& to, float turn) {
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_car, vec(to.x, to.y, to.z + 1.f), FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(g_car, turn);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
        };
        if (at > 40 || t > 100000) {
            if (put) stand(first, firstTurn);
            return line("autodrive: no start with a bend to the left was found, it begins where it was"), true;
        }
        if (t - put < 2500) return false;
        const bool ours = g_nav.haveRoute && !g_nav.offRoute && g_nav.n > 1;  // the route is worked out anew after you were moved
        if (!ours && t - put < 9000) return false;
        if (ours) {
            bool left = false;
            for (int i = 0; i < g_nav.turnCount; ++i) left = left || g_nav.turns[i].kind == vhgs::T_LEFT || g_nav.turns[i].kind == vhgs::T_SLIGHT_LEFT || g_nav.turns[i].kind == vhgs::T_SHARP_LEFT;
            const bool stands = VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(g_car) && ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_car) > 0.9f;
            line(fmt("autodrive: start %d: %.0f m by road, %d turns, to the left %s, on its wheels %s", at, g_nav.remaining, g_nav.turnCount, left ? "yes" : "no", stands ? "yes" : "no"));
            if (left && stands && g_nav.remaining >= 200.f && g_nav.remaining <= 900.f) return g_autoTest.leftAhead = true;
        }
        const Vector3 goal = g_nav.dest;
        if (!g_nav.on && !ours) return line("autodrive: the route cannot be read, it begins where it was"), true;
        for (; at <= 40;) {  // round the destination, in two rings, each time a third of the circle on
            const int i = at++;
            const float a = 2.4f * static_cast<float>(i), far_ = i % 2 ? 380.f : 260.f;
            alignas(16) float node[8] = {}, way[8] = {};
            const Vector3 ask = vec(goal.x + std::cos(a) * far_, goal.y + std::sin(a) * far_, here.z);
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(ask, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(node[0]) || !std::isfinite(way[0])) continue;
            const Vector3 to = vec(node[0], node[1], node[2]);
            if (vinco::mapDistance(to, ask) > 60.f) continue;
            stand(to, way[0]);
            put = t;
            return false;
        }
        return false;
    });
    wait(1500);
    once("autodrive: off it goes", [] {
        if (!g_autoTest.onRoad) return result(SKIP, "Auto-drive: begins", "the car of the test does not stand on a road");
        press(kAutoBlink, 1), press(kAutoPark, 1);
        const vinco::Answer a = vinco::autodrive::start(vinco::autodrive::Way::waypoint, {1, 35.f, true, true});
        g_autoTest.began = a.ok();
        result(a.ok() ? PASS : SKIP, "Auto-drive: begins", a.text);
    });
    add("autodrive: on the way", 320000, [](ULONGLONG t) {
        AutoDriveTest& d = g_autoTest;
        if (!d.began || !g_car.valid()) return true;
        const bool drives = vinco::autodrive::way() != vinco::autodrive::Way::none;
        if (!d.shotName.empty() && snap(d.shotName, t - d.shotFrom, d.shotStep)) d.shotName.clear();
        const auto picture = [&](const char* name) { d.shotName = name, d.shotFrom = t, d.shotStep = 1; };
        const bool back = vinco::autodrive::shown().back;
        d.backs += back && !d.back, d.back = back;
        const bool round = vinco::autodrive::shown().round;
        d.rounds += round && !d.round, d.round = round;
        if (t >= d.nextLook) {
            d.nextLook = t + 1000, d.seconds = static_cast<double>(t) / 1000.0;
            const double speed = static_cast<double>(ENTITY::GET_ENTITY_SPEED(g_car));
            const int lit = sidesLit();
            const auto now = vinco::autodrive::shown();
            d.fastest = std::max(d.fastest, speed);
            d.left += lit == 1, d.right += lit == 2, d.wrong += drives && lit == 3;
            d.stands = speed < 0.3 ? d.stands + 1 : 0, d.longest = std::max(d.longest, drives ? d.stands : 0);
            if (drives && now.stands) ++d.looked, d.light += now.ahead.light, d.waits += now.ahead.what == vinco::autodrive::Block::waits, d.empty += now.ahead.what == vinco::autodrive::Block::empty, d.things += now.ahead.what == vinco::autodrive::Block::thing;
            line(fmt("autodrive: %.0f s: %.1f m/s, left %d, right %d, %.0f m left", d.seconds, speed, lit & 1, lit >> 1, static_cast<double>(now.metres)) + (now.stands ? "; stands, " + vinco::autodrive::wordsOf(now.ahead) : ""));
            if (d.shotName.empty() && !d.turned && (lit == 1 || lit == 2) && speed > 2.0) d.turned = true, picture("autodrive-turns");
            else if (d.shotName.empty() && !d.waited && d.stands >= 2 && drives) d.waited = true, picture("autodrive-waits");
        }
        if (drives) return false;
        d.flashed = d.flashed || vinco::autodrive::lamps().hazards;  // it says so in the very moment in which it is parked
        return d.shotName.empty();
    });
    shot("autodrive-parked");
    once("autodrive: end", [] {
        const AutoDriveTest d = g_autoTest;
        double beside = NAN, speed = NAN;
        if (g_car.valid()) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
            speed = static_cast<double>(ENTITY::GET_ENTITY_SPEED(g_car));
            alignas(16) float node[8] = {}, way[8] = {};
            if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) && std::isfinite(node[0]) && std::isfinite(way[0])) {
                beside = static_cast<double>((at.x - node[0]) * std::cos(way[0]) + (at.y - node[1]) * std::sin(way[0]));
                if (std::cos(way[0] - ENTITY::GET_ENTITY_HEADING(g_car)) < 0.f) beside = -beside;  // to the right of the way it stands
            }
        }
        const bool over = vinco::autodrive::way() == vinco::autodrive::Way::none;
        autodriveEnd();
        const std::string where = std::isfinite(beside) ? fmt("%.1f m right of the middle of the road", beside) : std::string("no road for cars is found there");
        const std::string& said = vinco::autodrive::lastEnd();
        const std::string ended = !over ? "it was still on its way when the time was up" : said.empty() ? "it ended without a word" : "it ended with: " + said;
        // Beside no road (a yard, a garage's way in) nothing blinks: there it is enough that it says so and stands (2026-12-28, 0.0 m/s).
        const bool parked = d.began && over && (d.flashed || (!std::isfinite(beside) && speed < 0.5 && said == "you have arrived")), blinked = d.left > 0;  // the right one was seen on 2026-12-27
        result(!d.began ? SKIP : parked ? PASS : LOOK, "Auto-drive: parks at the goal", where + fmt(", %.1f m/s, after %.0f s; ", speed, d.seconds) + ended);
        result(!d.began ? SKIP : d.wrong ? FAIL : blinked ? PASS : LOOK, "Auto-drive: indicators", fmt("left in %d looks, right in %d, both on the way in %d; a bend to the left on the way: %s", d.left, d.right, d.wrong, d.leftAhead ? "yes" : "no"));
        line(fmt("autodrive: stood in %d looks: %d at a light, %d behind a car with a driver, %d behind one without, %d before something else; went back a little %d times, round an empty car by itself %d times", d.looked, d.light, d.waits, d.empty, d.things, d.backs, d.rounds));
        line(fmt("measure: M%d %s ", g_round.now, !d.began ? "open" : parked && blinked && !d.wrong ? "yes" : "open") +
             fmt("%.0f s, at most %.1f m/s, stood %d s in a row; left %d looks, right %d, both %d; hazard lights %d; ", d.seconds, d.fastest, d.longest, d.left, d.right, d.wrong, d.flashed) + where + "; " + ended);
        g_menuHow = !d.began ? "skipped" : parked && blinked ? "answered" : "unclear";
    });
    leaveCar(true);
}
}  // namespace vhrt
#undef VH_IN
