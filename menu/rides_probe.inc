// Release test, part "rides" (2026-12-22): two cabs of the mod Rides in the game, one that drives you all the way and one whose ride
// is skipped. The mod drives its own free test ride (event "ride_test"); here is only looked at from outside, once a second, what the
// cab does (ride_watch.h): how it comes, where it stops, whether it stood, turned over, left the road or was moved by the mod.
// Every look is in rides.tsv beside the report. Rides is switched on for the test and is as before afterwards.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
struct RidesRun {
    bool on = false, in = false, goalKnown = false, never = false;
    Vehicle car{};
    vhride::Watch coming, riding;
    float gx = 0, gy = 0, stopYou = -1, stopRoad = 0, there = -1;  // there: metres from the goal where it stopped at the end
    ULONGLONG began = 0, next = 0, asked = 0;
    std::string state, table;
} g_ridesRun;
ULONGLONG ridesNow() { return g_luaGame.ticks(); }  // the mods' own clock: it stands while the game does
std::string ridesSay() { return modSays("Rides", "Your cab"); }
void ridesSave() { if (!g_ridesRun.table.empty()) writeFileAtomic(g_folder / L"rides.tsv", g_ridesRun.table); }
void ridesEnd() {
    if (!g_ridesRun.on) return;
    g_lua.event("ride_test_end", "{}");
    ridesSave();
    g_wish.law.noStars = g_ridesRun.never, limitStars();
    g_ridesRun = RidesRun{};
    partsOff();
}
float nearestRoad(Vector3 at) {
    alignas(16) float node[8] = {}, way[8] = {};
    if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(node[0])) return 999.f;
    return std::hypot(at.x - node[0], at.y - node[1]);
}
// One look at the cab. -> the ride goes on.
void ridesLook(int ride, bool riding) {
    RidesRun& r = g_ridesRun;
    if (!r.car.valid() || !ENTITY::DOES_ENTITY_EXIST(r.car)) {
        r.car = Vehicle{};
        const size_t i = modNumber(kLifeFolder);
        if (i != SIZE_MAX) for (const Entity& e : g_lua.mods()[i]->spawned) if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_VEHICLE(e)) r.car = e;  // the newest
        if (!r.car.valid()) return;
    }
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(r.car, FALSE), you = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    vhride::Look l;
    l.t = static_cast<float>(ridesNow() - r.began) / 1000.f, l.x = c.x, l.y = c.y, l.z = c.z;
    l.speed = ENTITY::GET_ENTITY_SPEED(r.car), l.upright = ENTITY::GET_ENTITY_UPRIGHT_VALUE(r.car), l.you = distanceBetween(c, you);
    l.road = nearestRoad(c), l.onRoad = PATHFIND::IS_POINT_ON_ROAD(c, r.car) != FALSE;
    if (riding) r.riding.add(l);
    else if (r.stopYou < 0) r.coming.add(l);  // up to where it stops; that it waits for you then is no fault
    r.table += fmt("%d\t%.1f\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%.0f\t", ride, l.t, r.state.substr(0, r.state.find(':')).c_str(), l.x, l.y, l.z, l.speed, l.you) +
               (r.goalKnown ? fmt("%.0f", std::hypot(c.x - r.gx, c.y - r.gy)) : std::string()) + fmt("\t%.0f\t%d\t%.2f\t%.2f\n", l.road, l.onRoad, l.upright, ENTITY::GET_ENTITY_HEADING(r.car));
}
void addRide(int ride, bool whole) {
    const std::string which = whole ? "a ride all the way" : "a ride that is skipped", name = whole ? "Rides, all the way: " : "Rides, skipped: ";
    const ULONGLONG slow = static_cast<ULONGLONG>(std::max(1, rehearsal()));  // the mods run in real time in the rehearsal as well
    once("rides: " + which, [whole] {
        RidesRun& r = g_ridesRun;
        if (!r.on) return;
        const std::string table = r.table;
        r = RidesRun{};
        r.on = true, r.table = table, r.began = ridesNow();
        g_lua.event("ride_test", whole ? "{\"way\":\"whole\"}" : "{}");
    });
    // The mod gives up by itself: 150 s for the way, once more after it put the cab nearer, two minutes of waiting.
    add("rides: the cab comes and you get in", 440000 * slow, [ride, name, slow](ULONGLONG t) {
        RidesRun& r = g_ridesRun;
        if (!r.on) return true;
        if (t < 1500 * slow || ridesNow() < r.next) return false;
        r.next = ridesNow() + 1000;
        const std::string before = r.state;
        r.state = ridesSay();
        const size_t at = r.state.find("goal (");
        if (at != std::string::npos && sscanf_s(r.state.c_str() + at, "goal (%f, %f)", &r.gx, &r.gy) == 2) r.goalKnown = true;
        const bool none = r.state == "none" || r.state[0] == '(', waits = r.state.rfind("Waiting", 0) == 0, late = t > 435000 * slow;
        r.in = r.state.rfind("Driving", 0) == 0;
        if (!none) ridesLook(ride, false);
        if (waits && before != r.state) line(fmt("rides: the cab waits after %.0f s", static_cast<float>(ridesNow() - r.began) / 1000.f));
        if (waits && r.coming.way().looks) r.stopYou = r.coming.last().you, r.stopRoad = r.coming.last().road;
        if (!r.in && !none && !late) return false;
        const vhride::Way& w = r.coming.way();
        std::string bad = vhride::faults(w, 0);
        if (!r.in && r.stopYou < 0) bad = "it never came" + (bad.empty() ? "" : ", " + bad);
        else if (r.stopYou > 45.f) bad += (bad.empty() ? "" : ", ") + std::string("it stopped far from you");
        result(bad.empty() ? PASS : FAIL, name + "the cab arrives cleanly", (bad.empty() ? std::string() : bad + ": ") + (r.stopYou >= 0 ? fmt("stopped %.0f m from you, %.0f m from the nearest road point; ", r.stopYou, r.stopRoad) : std::string()) + vhride::words(w));
        const Ped wheel = r.car.valid() ? VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.car, -1) : Ped{};
        const bool sit = r.in && myVehicle().valid() && myVehicle() == r.car && wheel.valid() && !(wheel == me());
        result(sit ? PASS : FAIL, name + "you sit in it, somebody else drives", sit ? fmt("after %.0f s", static_cast<float>(ridesNow() - r.began) / 1000.f) : "the mod says: " + r.state + "; its lines \"rides:\" in the log say why");
        ridesSave();
        return true;
    });
    shot(whole ? "rides-in-the-cab" : "rides-in-the-second-cab", [] { return g_ridesRun.on && g_ridesRun.in; });
    add("rides: on the way", 330000 * slow, [ride, whole, name, slow](ULONGLONG t) {
        RidesRun& r = g_ridesRun;
        if (!r.on || !r.in || ridesNow() < r.asked) return !r.on || !r.in;
        r.asked = ridesNow() + 150;  // "You are there" may be short
        r.state = ridesSay();
        const bool rides = r.state.rfind("Driving", 0) == 0, out = r.state.rfind("You are there", 0) == 0;
        if ((rides && ridesNow() >= r.next) || (!rides && r.there < 0)) r.next = ridesNow() + 1000, ridesLook(ride, true);
        if (!rides && r.there < 0 && r.riding.way().looks) r.there = r.goalKnown ? std::hypot(r.riding.last().x - r.gx, r.riding.last().y - r.gy) : 0.f;
        if ((rides || out) && t < 325000 * slow) return false;
        const vhride::Way& w = r.riding.way();
        std::string bad = vhride::faults(w, whole ? 0 : 2);  // a skip moves it to the goal and, once the city there is known, onto the road
        const auto say = [&bad](const char* what) { bad += (bad.empty() ? "" : ", ") + std::string(what); };
        if (r.there < 0) say("it did not get there");
        else if (r.there > 35.f) say("it stopped far from the goal");
        if (!whole && !w.jumps) say("nothing was skipped");
        if (w.metres < (whole ? 120.f : 25.f)) say("it hardly drove");
        result(bad.empty() ? PASS : FAIL, name + (whole ? "it drives you there" : "it drives, the rest is skipped"), (bad.empty() ? std::string() : bad + ": ") + (r.there >= 0 ? fmt("stopped %.0f m from the goal; ", r.there) : std::string()) + vhride::words(w));
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const bool foot = !myVehicle().valid(), air = ENTITY::IS_ENTITY_IN_AIR(me()) != FALSE;
        const float away = r.goalKnown ? std::hypot(at.x - r.gx, at.y - r.gy) : 0.f;
        result(foot && !air && (r.there < 0 || away < 45.f) ? PASS : FAIL, name + "you are out again, on the ground", fmt("on foot %d, falling %d, %.0f m from the goal, height %.1f", foot, air, away, at.z));
        ridesSave();
        return true;
    });
    shot(whole ? "rides-there" : "rides-there-after-the-skip", [] { return g_ridesRun.on && g_ridesRun.in; });
    once("rides: the cab goes", [] { if (g_ridesRun.on) g_lua.event("ride_test_end", "{}"); });
    wait(3000, "rides: the cab goes");
}
void addRides() {
    once("rides: ready", [] {
        g_ridesRun = RidesRun{};
        setMenuOpen(false);
        const std::string why = partsOn({"Rides"});
        g_ridesRun.on = true, g_ridesRun.never = g_wish.law.noStars;
        // On 2026-12-22 a passer-by picked a fight, that gave a star, and the driver left as he should: it said nothing about the drive.
        g_wish.law.noStars = true, PLAYER::SET_MAX_WANTED_LEVEL(0), dropStars();
        if (!why.empty()) { ridesEnd(); return result(SKIP, "Rides", why); }
        g_ridesRun.table = "ride\tsecond\tstate\tx\ty\tz\tspeed m/s\tmetres to you\tmetres to the goal\tmetres to the nearest road point\ton a road\tupright\theading rad\n";
    });
    wait(2500ull * static_cast<ULONGLONG>(std::max(1, rehearsal())), "rides: the part starts");
    addRide(1, true);
    addRide(2, false);
    once("rides: over", ridesEnd);
}
