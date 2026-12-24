// Release test, part "pickup" (2026-12-22): the patrol car of City services fetches somebody who was arrested. The mod does the work (its
// own test person, event "patrol_test"); here is only looked at, from outside: does a police car come, does an officer get out, does the
// person sit on its back seat, does it drive off with them, is it gone afterwards. It costs nothing, nobody is hurt, no stars.
// The part City services is switched on for it and off again. Included by release_test.inc.
struct PickupRun {
    bool on = false, came = false, out = false, cuffed = false, seated = false, taken = false, gone = false;
    float nearest = 1e9f, atSeat = 0.f;
    int seat = -9;
    Vehicle car{};
    std::string last, why;
    ULONGLONG next = 0, start = 0;
} g_pickup;
constexpr uint64_t kPatrolCars[] = {0xBF0A70C52349C98Full, 0x006FB8715D528CAEull};  // Stanier and Buffalo (service_vehicles.inc)
std::string pickupSays() { return modSays("City services", "Patrol car"); }
void pickupLook(ULONGLONG t) {  // twice a second
    PickupRun& r = g_pickup;
    if (t < r.next) return;
    r.next = t + 500;
    const std::string says = pickupSays();
    const std::string kind = says.substr(0, says.find(','));  // "on its way, 120 m": the metres change all the time
    if (kind != r.last) r.last = kind, line(fmt("pickup: after %.0f s: %s", static_cast<double>(clockNow() - r.start) / 1000.0, says.empty() ? "nothing" : says.c_str()));
    if (kind == "the officer gets out" || kind == "takes them along") r.out = true;
    if (kind == "somebody was taken away") r.taken = true;
    if (kind.find("did not come") == 0) r.why = kind;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    if (!r.car.valid()) {
        std::vector<Entity> cars;
        g_luaGame.nearbyVehicles(120.f, 48, &cars);
        for (const Entity& c : cars) {
            const uint64_t m = ENTITY::GET_ENTITY_MODEL(c);
            if (m != kPatrolCars[0] && m != kPatrolCars[1]) continue;
            if (!ENTITY::IS_ENTITY_A_MISSION_ENTITY(c)) continue;  // the mod marks its own; others of that kind drive about
            r.car = c;
            line(fmt("pickup: the patrol car is seen, %.0f m away, %d people beside the driver", distanceBetween(ENTITY::GET_ENTITY_COORDS(c, FALSE), at), VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(c)));
            break;
        }
    }
    if (!r.car.valid()) return;
    if (!ENTITY::DOES_ENTITY_EXIST(r.car)) { r.gone = true; return; }
    r.came = true;
    const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(r.car, FALSE), at);
    if (!r.taken) r.nearest = std::min(r.nearest, d);
    for (int s = 2; s >= 1 && !r.seated; --s) {
        const Ped p = VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.car, s);
        if (!p.valid()) continue;
        r.seated = true, r.seat = s, r.atSeat = static_cast<float>(clockNow() - r.start) / 1000.f, r.cuffed = TASK::IS_PED_CUFFED(p) != 0;
        line(fmt("pickup: somebody sits on seat %d after %.0f s, cuffed %d", s, r.atSeat, r.cuffed ? 1 : 0));
    }
    if (r.taken && d > 150.f) r.gone = true;
}
// A camera of its own: until 2026-12-23 these pictures showed only you.
void topicCam(const Vector3& eye, Vector3 look, float fov);
void topicCamOff();
void pickupPicture(const char* name, bool car) {
    const auto on = [] { return g_pickup.on && g_pickup.car.valid() && ENTITY::DOES_ENTITY_EXIST(g_pickup.car); };
    add("pickup: the camera", 4000, [on, car](ULONGLONG t) {
        if (!on()) return true;
        if (t == 0) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(g_pickup.car, FALSE);
            Vector3 who = c;
            float least = 40.f;
            if (const size_t i = modNumber("better-life"); i != SIZE_MAX && !car)
                for (const Entity& e : g_lua.mods()[i]->spawned) {
                    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_PED(e) || !PED::IS_PED_ON_FOOT(e)) continue;
                    const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
                    if (const float d = distanceBetween(q, ENTITY::GET_ENTITY_COORDS(me(), FALSE)); d < least) least = d, who = q;
                }
            if (least < 40.f) {
                const float d = std::max(0.1f, std::hypot(c.x - who.x, c.y - who.y)), x = (c.x - who.x) / d, y = (c.y - who.y) / d;
                topicCam({who.x + x * 5.5f - y * 2.6f, who.y + y * 5.5f + x * 2.6f, who.z + 0.7f}, {who.x + x * 1.5f, who.y + y * 1.5f, who.z}, 55.f);
            } else topicCam(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_pickup.car, vec(4.2f, -5.f, 1.4f)), c, 55.f);
        }
        return t >= 2000;
    });
    shot(name, on);
    once("pickup: the camera goes", topicCamOff);
}
void pickupEnd() {
    if (!g_pickup.on) return;
    g_lua.event("patrol_test_end", "{}");
    partsOff();
    g_pickup = PickupRun{};
}
void addPickup() {
    if (rehearsal()) { once("pickup", [] { result(SKIP, "Patrol car for the arrested", "only in the game"); }); return; }
    once("pickup: ready", [] {
        g_pickup = PickupRun{};
        if (const std::string why = partsOn({"City services"}); !why.empty()) return partsOff(), result(SKIP, "Patrol car for the arrested", why);
        setMenuOpen(false);
        g_pickup.on = true;
    });
    const auto on = [] { return g_pickup.on; };
    add("pickup: the part starts", 8000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        if (t < 2500) return false;
        if (pickupSays()[0] == '(') {
            if (t < 7500) return false;
            result(SKIP, "Patrol car for the arrested", "City services has no row \"Patrol car\"");
            return pickupEnd(), true;
        }
        r.start = clockNow();
        g_lua.event("patrol_test", "{}");
        return true;
    });
    add("pickup: a patrol car comes", 150000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        pickupLook(t);
        if (t > 6000 && r.last == "not called") {
            result(SKIP, "Patrol car for the arrested", "nobody could be placed: is experimental spawning on (SETTINGS > Labs)?");
            return pickupEnd(), true;
        }
        if (!r.why.empty() && (r.why.find("no road") != std::string::npos || r.why.find("no vehicle") != std::string::npos || r.why.find("switched off") != std::string::npos)) {
            result(SKIP, "Patrol car for the arrested", r.why);
            return pickupEnd(), true;
        }
        return r.out || r.taken || !r.why.empty();
    });
    pickupPicture("pickup-car", true);
    add("pickup: the officer has them", 50000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        if (t == 0) r.next = 0;
        pickupLook(t);
        return r.last == "takes them along" || r.taken || !r.why.empty();
    });
    wait(1500, "pickup: the cuffs");
    pickupPicture("pickup-officer", false);
    add("pickup: into the car", 60000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        if (t == 0) r.next = 0;
        pickupLook(t);
        return r.seated || r.taken || !r.why.empty();
    });
    pickupPicture("pickup-seat", true);
    add("pickup: it drives off", 30000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        if (t == 0) r.next = 0;
        pickupLook(t);
        return r.taken || !r.why.empty();
    });
    wait(2500, "pickup: on its way");
    pickupPicture("pickup-away", true);
    add("pickup: out of sight", 75000, [](ULONGLONG t) {
        PickupRun& r = g_pickup;
        if (!r.on) return true;
        if (t == 0) r.next = 0;
        pickupLook(t);
        if (r.taken && !r.gone && t < 74000) return false;
        const std::string more = r.why.empty() ? "the lines \"city: patrol car\" of the log say why" : r.why;
        result(r.came ? PASS : FAIL, "Patrol car: it came", r.came ? fmt("its nearest was %.0f m from you", r.nearest) : more);
        result(r.out ? PASS : FAIL, "Patrol car: an officer got out and went to them", r.out ? r.last : more);
        result(r.seated ? PASS : FAIL, "Patrol car: they sit on the back seat", r.seated ? fmt("seat %d after %.0f s", r.seat, r.atSeat) : more);
        result(!r.seated ? SKIP : r.cuffed ? PASS : LOOK, "Patrol car: in cuffs", r.cuffed ? "IS_PED_CUFFED says so" : "not seen as cuffed on the seat");
        result(r.taken ? PASS : FAIL, "Patrol car: it drives off with them", r.taken ? r.last : more);
        result(!r.taken ? SKIP : r.gone ? PASS : LOOK, "Patrol car: gone afterwards", r.gone ? "it is gone or more than 150 m away" : "still near after 75 s: is it stuck?");
        return true;
    });
    once("pickup: over", pickupEnd);
}
