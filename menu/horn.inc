// The horn by a press, or for a mod (vh.horn): rules in horn_core.h. Included by extra_rows.inc, inside vhx. In testing: read in the game's
// program, not heard in the game yet. The native tells the horn of that vehicle to sound for so many ms, and the game counts them down by
// itself; it is always given a time. It speaks to the horn alone, never to the key a siren hears.
constexpr uint64_t kHornSound = 0x73018455AC002583ull, kHornStop = 0xF11E7CCD193A47CCull;  // (vehicle, ms), (vehicle)
int g_hornWay = 0;  // the row: vinco::horn::Way
struct HornNow {
    vinco::horn::Horn run;
    Vehicle car;
    bool inside = false;  // you sat in it when it began: getting out ends it
    std::string mod;      // whose it is; "": the row's
} g_horn;
bool hornCar(const Vehicle& v) { return v.valid() && ENTITY::DOES_ENTITY_EXIST(v) && ENTITY::IS_ENTITY_A_VEHICLE(v); }
bool hornStands() {
    if (!hornCar(g_horn.car) || ENTITY::IS_ENTITY_DEAD(g_horn.car) || host::away() == host::Away::loading) return false;
    if (g_horn.inside && myVehicle() != g_horn.car) return false;
    if (g_horn.mod.empty()) return true;
    for (const auto& m : g_lua.mods()) if (m->folder == g_horn.mod) return m->on;
    return false;
}
void hornTick() {
    if (!g_horn.run.on()) return;
    const vinco::horn::Horn::Order o = g_horn.run.step(GetTickCount64(), hornStands());
    if (o.what == vinco::horn::Horn::Do::sound) vh::invoke<void>(kHornSound, g_horn.car, static_cast<int>(o.ms));
    else if (o.what == vinco::horn::Horn::Do::stop && hornCar(g_horn.car)) vh::invoke<void>(kHornStop, g_horn.car);
}
bool horn(const Vehicle& v, int way, const std::string& mod, std::string* why) {
    static const bool can = nativeExists(kHornSound) != FALSE && nativeExists(kHornStop) != FALSE;
    if (!can) return *why = "this version of the game has no function for the horn", false;
    if (!hornCar(v)) return *why = "that is no vehicle", false;
    if (ENTITY::IS_ENTITY_DEAD(v)) return *why = "that vehicle is a wreck", false;
    if (host::away() == host::Away::loading) return *why = "the game is loading", false;
    if (g_horn.run.on() && g_horn.car != v && hornCar(g_horn.car)) vh::invoke<void>(kHornStop, g_horn.car);  // one at a time
    g_horn.car = v, g_horn.inside = myVehicle() == v, g_horn.mod = mod;
    g_horn.run.begin(static_cast<vinco::horn::Way>(std::clamp(way, 0, 2)), GetTickCount64());
    hornTick();
    return *why = "asked", true;
}
void hornRow() {
    Vehicle v = myVehicle();
    if (!v.valid() && me().valid()) {  // our own list: the game's search gives up when one vehicle in reach is half loaded (nearest_vehicle.h)
        constexpr float kReach = 30.f;
        std::vector<Entity> cars;
        vhgs::nearbyCarsShared(kReach, 64, &cars);
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        std::vector<vhnear::Candidate> all(cars.size());
        for (std::size_t i = 0; i < cars.size(); ++i)
            if (hornCar(cars[i]) && !ENTITY::IS_ENTITY_DEAD(cars[i])) all[i].usable = true, all[i].metres = distanceBetween(ENTITY::GET_ENTITY_COORDS(cars[i], FALSE), at);
        if (const std::size_t best = vhnear::nearest(all, kReach); best < cars.size()) v = cars[best];
    }
    if (!v.valid()) return notify("Horn: no vehicle within 30 m");
    std::string why;
    if (!horn(v, g_hornWay, "", &why)) notify("Horn: " + why);
}
const bool g_hornForgets = vinco::forgetAtLoad([] { g_horn = {}; });  // the numbers of before name other things now, and its time runs out in the game
