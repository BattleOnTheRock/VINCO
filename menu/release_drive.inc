// Release test, part "drive" (2026-12-26): "Each model drives its own way" on a quiet road. The same slide (12 m/s ahead, 9 sideways: how far the
// car goes sideways in 0.6 s) and the same start (2.5 s of W from standing: how fast it is then) with the car as it is, with each ready set, with
// what is kept after you got out and in again, and at the end with the row off, which has to be as at the beginning. What was kept for the test's
// model before the run is there again afterwards. Included by release_test.inc after release_head.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kDriveOn = "Handling" VH_IN "Each model drives its own way";
const char* const kDriveSet = "Handling" VH_IN "Ready set" VH_IN "Ready set";
const char* const kDriveUse = "Handling" VH_IN "Ready set" VH_IN "APPLY";
const char* const kDriveKeep = "Handling" VH_IN "Keep for this model";
const char* const kDriveKept = "Handling" VH_IN "Kept models" VH_IN "Kept models";
const char* const kDriveOff = "Handling" VH_IN "Kept models" VH_IN "REMOVE";
struct DriveTest {
    bool on = false, had = false, touched = false;
    uint64_t model = 0;
    vinco::modeldrive::Kept was;      // what the player had kept for the test's model
    Vector3 at{};                     // the start, and which way
    float turn = 0.f;
    double side[7] = {}, fast[7] = {};  // as it is, the four sets, kept and back in, off
    int good = 0, bad = 0;
} g_driveTest;
void driveEnd() {  // however the run ends
    if (!g_driveTest.on) return;
    g_driveTest.on = false;
    freeKey('W');
    for (const char* const key : {kDriveOn, kDriveSet, kDriveKept}) putBack(key);
    if (g_driveTest.touched) {
        vhx::g_drives.models.forget(g_driveTest.model);
        if (g_driveTest.had) vhx::g_drives.models.keep(g_driveTest.was);
        vhx::driveWrite(), vhx::driveList();
    }
    vhx::g_seat.leave();
    putBack("Labs" VH_IN "Experimental features");
}
void driveFindRoad(const char* who) {  // the start: on the lane of the nearest road, along it; without one the car stays where it stands
    if (!g_car.valid()) return;
    DriveTest& d = g_driveTest;
    const Vector3 here = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
    alignas(16) float node[8] = {}, way[8] = {};
    d.at = here, d.turn = ENTITY::GET_ENTITY_HEADING(g_car);
    if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(here, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) && std::isfinite(node[0]) && std::isfinite(way[0]) &&
        distanceBetween(vec(node[0], node[1], node[2]), here) < 60.f)
        d.at = vec(node[0], node[1], node[2] + 1.f), d.turn = way[0];
    line(fmt("%s: the start is %.0f m from where the car was, heading %.2f", who, distanceBetween(d.at, here), d.turn));
}
void driveToStart() {  // the car back on the road, standing
    if (!g_car.valid()) return;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_car, g_driveTest.at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(g_car, g_driveTest.turn);
    ENTITY::SET_ENTITY_VELOCITY(g_car, vec(0.f, 0.f, 0.f));
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
}
void addDriveRun(int n, const char* what) {
    add(std::string("drive: ") + what, 12000, [n, what](ULONGLONG t) {
        static Vector3 from{}, right{};
        static ULONGLONG since = 0;
        if (!g_car.valid() || myVehicle() != g_car) return g_driveTest.side[n] = g_driveTest.fast[n] = NAN, result(SKIP, std::string("Driving: ") + what, "not in the test's car"), true;
        if (t == 0) g_phase = 0, driveToStart();
        if (!g_phase && t < 1200) return false;
        if (!g_phase) {
            const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(g_car);
            from = ENTITY::GET_ENTITY_COORDS(g_car, FALSE), right = vec(f.y, -f.x, 0.f);
            ENTITY::SET_ENTITY_VELOCITY(g_car, vec(f.x * 12.f + f.y * 9.f, f.y * 12.f - f.x * 9.f, 0.f));
            return g_phase = 1, since = t, false;
        }
        if (g_phase == 1) {
            if (t - since < 600) return false;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
            g_driveTest.side[n] = std::fabs(static_cast<double>((at.x - from.x) * right.x + (at.y - from.y) * right.y));
            driveToStart();
            return g_phase = 2, since = t, false;
        }
        if (g_phase == 2) {
            if (t - since < 1200) return false;
            tapKey('W');
            return g_phase = 3, since = t, false;
        }
        if (t - since < 2500) return false;
        g_driveTest.fast[n] = static_cast<double>(ENTITY::GET_ENTITY_SPEED(g_car));
        freeKey('W');
        const float* const m = vhgs::weightUsable() ? vhgs::massOfGuarded(&g_car) : nullptr;
        const std::string own = vinco::modeldrive::shown(vinco::modeldrive::g_now.values);
        line(fmt("drive: %s: %.2f m sideways 0.6 s after the slide, %.1f m/s after 2.5 s of W, %.0f kg; the car's own values: %s", what, g_driveTest.side[n], g_driveTest.fast[n], m ? static_cast<double>(*m) : 0.0,
                 !vinco::modeldrive::g_now.on ? "none" : own.empty() ? "as the maker built it" : own.c_str()));
        driveToStart();
        return true;
    });
}
void driveSays(const char* what, bool good, const std::string& detail) { ++(good ? g_driveTest.good : g_driveTest.bad), result(good ? PASS : FAIL, std::string("Driving: ") + what, detail); }
void addDrive() {
    if (rehearsal()) return once("drive", [] { result(SKIP, "Driving by model", "only in the game"); });
    quietPlace();
    takeCar("drive: into a car", true);
    wait(1500);
    once("drive: begin", [] {
        DriveTest& d = g_driveTest;
        d = {}, d.on = true, setMenuOpen(false);
        press("Labs" VH_IN "Experimental features", 1);
        if (!g_car.valid()) return;
        d.model = ENTITY::GET_ENTITY_MODEL(g_car);
        if (vhx::driveRead())
            if (const auto* const k = vhx::g_drives.models.find(d.model)) d.had = true, d.was = *k;
        press(kDriveOn, 0);
        driveFindRoad("drive");
    });
    addDriveRun(0, "once to warm up");  // the first start after getting in is slow: 12.9 m/s against 21.3 for the same car (416, 2026-12-27)
    addDriveRun(0, "as it is");
    for (int set = 0; set < vinco::modeldrive::kSets; ++set) {
        once(std::string("drive: the set ") + vinco::modeldrive::kSetName[set], [set] {
            const bool pressed = myVehicle().valid() && press(kDriveSet, set) && press(kDriveUse);
            driveSays(vinco::modeldrive::kSetName[set], pressed && vinco::modeldrive::g_now.on && vinco::modeldrive::g_now.values == vinco::modeldrive::readySet(set), "the row puts the set on the car you drive");
        });
        addDriveRun(1 + set, vinco::modeldrive::kSetName[set]);
        if (set < 3) shot(std::string("drive-") + vinco::modeldrive::kSetName[set]);
    }
    once("drive: Drift, kept", [] {
        g_driveTest.touched = g_driveTest.model != 0 && vhx::g_drives.file.known();
        const bool pressed = g_driveTest.touched && myVehicle().valid() && press(kDriveSet, 1) && press(kDriveUse) && press(kDriveKeep);
        const auto* const k = vhx::g_drives.models.find(g_driveTest.model);
        driveSays("kept for the model", pressed && k && k->values == vinco::modeldrive::readySet(1), k ? "the list says: " + optionOf(kDriveKept, valueOf(kDriveKept)) : std::string("it is not on the list"));
    });
    leaveCar(false);
    wait(800);
    once("drive: out of it", [] { driveSays("nothing counts on foot", !vinco::modeldrive::g_now.on, "after getting out"); });
    takeCar("drive: back in", true);
    wait(800);
    once("drive: it is there again", [] { driveSays("back when you get in", vinco::modeldrive::g_now.on && vinco::modeldrive::g_now.values == vinco::modeldrive::readySet(1), "kept as Drift"); });
    addDriveRun(5, "once to warm up");
    addDriveRun(5, "kept as Drift, back in");
    once("drive: taken off the list", [] {
        const auto& all = vhx::g_drives.models.all();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].model == g_driveTest.model) press(kDriveKept, static_cast<int>(i));
        const bool pressed = g_driveTest.touched && press(kDriveOff);
        driveSays("taken off the list", pressed && !vhx::g_drives.models.find(g_driveTest.model), "the model is on it no more");
        press(kDriveOn, 0);
    });
    wait(700);
    addDriveRun(6, "switched off");
    leaveCar(true);
    once("drive: end", [] {
        const DriveTest d = g_driveTest;
        driveEnd();
        const bool known = std::isfinite(d.side[0]) && std::isfinite(d.side[6]) && d.side[0] > 0.3 && d.fast[0] > 1.0;
        const bool back = known && std::fabs(d.side[6] - d.side[0]) < 0.35 * d.side[0] + 0.3 && std::fabs(d.fast[6] - d.fast[0]) < 0.25 * d.fast[0] + 1.0;
        const bool felt = known && d.side[1] < d.side[0] - 0.3 && d.side[2] > d.side[0] + 0.2 && d.fast[1] > d.fast[0] + 0.5;
        const char* const answer = d.bad || (known && !back) ? "no" : felt && back ? "yes" : "open";
        line(fmt("measure: M%d %s sideways m / speed m/s: as it is %.2f / %.1f, Grip %.2f / %.1f, Drift %.2f / %.1f, Heavy %.2f / %.1f, As built %.2f / %.1f, kept %.2f / %.1f, off %.2f / %.1f; %d steps right, %d not",
                 g_round.now ? g_round.now : 416, answer, d.side[0], d.fast[0], d.side[1], d.fast[1], d.side[2], d.fast[2], d.side[3], d.fast[3], d.side[4], d.fast[4], d.side[5], d.fast[5], d.side[6], d.fast[6], d.good, d.bad));
        g_menuHow = answer[0] == 'o' ? known ? "unclear" : "skipped" : "answered";
    });
}
}  // namespace vhrt
#undef VH_IN
