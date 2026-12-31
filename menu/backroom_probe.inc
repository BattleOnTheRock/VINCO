// Release test, part "backroom" (2026-12-22): what the black market of Better Life leaves beside a road, once in the game: a parcel
// and a car at the nearest road, how they stand there, and whether the game keeps the words "stolen" and "locked". It buys nothing,
// gives nothing and takes both away again. TEMPORARY, goes before the release with the rest of the release test. Included by
// release_test.inc.
struct BackroomRun {
    bool set = false;
    Vector3 road{};
    float heading = 0.f;  // of the road, in radians
    Vehicle car{};
    Object parcel{};
} g_backroomRun;
void backroomEnd() {
    if (!g_backroomRun.set) return;
    clearAway(g_backroomRun.car);
    clearAway(g_backroomRun.parcel);
    g_backroomRun = BackroomRun{};
}
uint64_t backroomModel(const char* name) {
    luaReadModels();
    const auto it = g_luaModelByName.find(name);
    return it == g_luaModelByName.end() ? 0 : it->second.first;
}
float headingApart(float a, float b) { return std::fabs(std::remainder(a - b, 6.2831853f)); }
void quietPlace();  // release_test.inc
void addBackroom() {
    quietPlace();  // beside a road, wherever the save begins (2026-12-28: after an arrest none was near)
    once("backroom: a parcel and a car beside the road", [] {
        BackroomRun& r = g_backroomRun;
        r = BackroomRun{};
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        alignas(16) float node[8] = {}, heading[8] = {};
        if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(node), reinterpret_cast<Any>(heading), 1, 3.0f, FALSE) || !std::isfinite(node[0]) ||
            distanceBetween(at, vec(node[0], node[1], node[2])) > 90.f)
            return result(SKIP, "Backroom: beside the road", "no road within 90 m: start the test near one");
        r.set = true, r.road = vec(node[0], node[1], node[2]), r.heading = heading[0];  // radians, as every heading of the game
        if (std::fabs(r.heading) > 6.2932f) r.heading *= 0.01745329f;
        const float rx = std::cos(r.heading), ry = std::sin(r.heading);                               // to the right of the lane
        const uint64_t car = backroomModel("sultan"), parcel = backroomModel("prop_am_bag_briefcase_01a");
        if (car && spawnVehicle(car, vec(node[0] + rx * 5.f, node[1] + ry * 5.f, node[2] + 0.5f), r.heading, &r.car) && r.car.valid()) {
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(r.car, TRUE, 0, FALSE);
            VEHICLE::SET_VEHICLE_DOORS_LOCKED(r.car, 1);
            VEHICLE::SET_VEHICLE_IS_STOLEN(r.car, TRUE);
        }
        // behind the car, at the distance of a parcel from the lane
        if (parcel && spawnObject(parcel, vec(node[0] + rx * 6.f + ry * 6.f, node[1] + ry * 6.f - rx * 6.f, node[2] + 0.3f), &r.parcel) && r.parcel.valid())
            ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(r.parcel, TRUE);
        line(fmt("backroom: road at %.1f %.1f %.1f, heading %.2f rad, car %s, parcel %s", node[0], node[1], node[2], r.heading, r.car.valid() ? "made" : car ? "REFUSED" : "no such model",
                 r.parcel.valid() ? "made" : parcel ? "REFUSED" : "no such model"));
    });
    wait(2500, "backroom: they settle");
    once("backroom: how they stand", [] {
        BackroomRun& r = g_backroomRun;
        if (!r.set) return;
        if (r.car.valid() && ENTITY::DOES_ENTITY_EXIST(r.car)) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(r.car, FALSE);
            const float off = headingApart(ENTITY::GET_ENTITY_HEADING(r.car), r.heading);
            result(off < 0.2f && std::fabs(c.z - r.road.z) < 2.5f ? PASS : FAIL, "Backroom: the car stands along the road",
                   fmt("heading %.2f, asked %.2f, %.1f m from the lane, %.1f m above the road's point", ENTITY::GET_ENTITY_HEADING(r.car), r.heading, distanceBetween(c, r.road), c.z - r.road.z));
            const bool stolen = VEHICLE::IS_VEHICLE_STOLEN(r.car) != FALSE;
            const int open = VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(r.car);
            VEHICLE::SET_VEHICLE_DOORS_LOCKED(r.car, 2);
            const int locked = VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(r.car);
            result(stolen && open != locked && locked == 2 ? PASS : FAIL, "Backroom: stolen and locked", fmt("stolen %d, doors %d, after locking %d", stolen, open, locked));
            const float body = VEHICLE::GET_VEHICLE_BODY_HEALTH(r.car), engine = VEHICLE::GET_VEHICLE_ENGINE_HEALTH(r.car);
            result((body > 0.9f && body <= 1.5f) || (body > 900.f && body <= 1000.f) ? PASS : LOOK, "Backroom: a new car is worth the full price", fmt("body %.3f, engine %.3f", body, engine));
        } else result(FAIL, "Backroom: the car stands along the road", "there is no car");
        if (r.parcel.valid() && ENTITY::DOES_ENTITY_EXIST(r.parcel)) {
            const Vector3 p = ENTITY::GET_ENTITY_COORDS(r.parcel, FALSE);
            result(std::fabs(p.z - r.road.z) < 2.5f ? PASS : LOOK, "Backroom: the parcel lies on the ground", fmt("%.1f %.1f %.1f, %.1f m above the road's point", p.x, p.y, p.z, p.z - r.road.z));
        } else result(LOOK, "Backroom: the parcel lies on the ground", "there is no case: the place alone is then enough");
    });
    shot("backroom", [] { return g_backroomRun.set; });
    once("backroom: away", backroomEnd);
}
