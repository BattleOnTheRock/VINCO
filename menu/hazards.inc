// Hazard lights, for the row and for mods (vh.hazard_lights): rules in hazards_core.h. Included by extra_rows.inc, inside vhx, before
// blinkers(). In testing: read in the game's program (build 1.0.2.1), not seen in the game yet.
//   0x88638E3B8C6873BA (vehicle, on)     one state that lights both indicators together: its mask holds theirs
//   0x72108D977846C5D0 (vehicle, left?)  whether that indicator is on
//   VINCO_SET_LEFT_THEN_RIGHT_INDICATOR  not used: it lights left, then right, and the second puts the first out again
struct HazardCar {
    Vehicle car;
    vinco::hazards::Hazards run;
    std::string mod;  // who asked; "": the row
    int wanted = 0;   // the indicators when they are off again: 1 left, 2 right
};
std::vector<HazardCar> g_hazards;
constexpr std::size_t kHazardCars = 8;
void indicator(const Vehicle& v, bool left, bool on) { VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, left ? TRUE : FALSE, on ? TRUE : FALSE); }
bool indicatorOn(const Vehicle& v, bool left) { return vh::invoke<bool>(0x72108D977846C5D0ull, v, left ? TRUE : FALSE); }
void hazardLight(const Vehicle& v, bool on) { vh::invoke<void>(0x88638E3B8C6873BAull, v, on ? TRUE : FALSE); }
bool hazardNatives() {
    static const bool can = nativeExists(0x88638E3B8C6873BAull) != FALSE && nativeExists(0x72108D977846C5D0ull) != FALSE;
    return can;
}
HazardCar* hazardsOf(const Vehicle& v) {
    for (HazardCar& h : g_hazards) if (h.car == v) return &h;
    return nullptr;
}
bool hazardsOn(const Vehicle& v) {
    const HazardCar* const h = hazardsOf(v);
    return h && h->run.isOn();
}
void hazardsOff(HazardCar& h, int wanted) {
    if (h.run.way() == vinco::hazards::Way::light) hazardLight(h.car, false);
    for (const bool left : {true, false}) if (wanted != (left ? 1 : 2)) indicator(h.car, left, false);
    h.wanted = wanted, h.run.off(GetTickCount64());
}
bool hazards(const Vehicle& v, bool on, const std::string& mod, std::string* why) {
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v) || !ENTITY::IS_ENTITY_A_VEHICLE(v)) return *why = "that is no vehicle", false;
    HazardCar* h = hazardsOf(v);
    if (!on) {
        if (h && h->run.isOn()) hazardsOff(*h, 0);
        return *why = "off", true;
    }
    if (h && h->run.isOn()) return h->mod = mod, *why = h->run.way() == vinco::hazards::Way::light ? "light" : "turns", true;
    if (!h) {
        if (g_hazards.size() >= kHazardCars) return *why = "eight vehicles have them on already", false;
        g_hazards.emplace_back(), h = &g_hazards.back(), h->car = v;
    }
    h->mod = mod;
    vinco::hazards::Way way = vinco::hazards::Way::turns;
    if (hazardNatives()) {
        hazardLight(v, true);
        const bool left = indicatorOn(v, true), right = indicatorOn(v, false);
        way = vinco::hazards::wayOf(left, right);
        if (way == vinco::hazards::Way::turns) hazardLight(v, false);
        static int said = 0;  // once for each of the two ways
        if (const int bit = way == vinco::hazards::Way::light ? 1 : 2; !(said & bit))
            said |= bit, logLine((way == vinco::hazards::Way::light ? std::string("VINCO: hazard lights: the car's own light, 0x88638E3B8C6873BA (both indicators are on)")
                                 : "VINCO: hazard lights: this car has no light of its own for them (left " + std::to_string(left) + ", right " + std::to_string(right) + "), left and right take turns").c_str());
    }
    h->run.on(way, GetTickCount64());
    return *why = way == vinco::hazards::Way::light ? "light" : "turns", true;
}
void hazardsTick() {
    if (g_hazards.empty()) return;
    const uint64_t now = GetTickCount64();
    for (HazardCar& h : g_hazards) {
        if (!ENTITY::DOES_ENTITY_EXIST(h.car)) { h.car = Vehicle{}; continue; }
        if (h.run.isOn() && !h.mod.empty()) {
            bool runs = false;
            for (const auto& m : g_lua.mods()) runs |= m->folder == h.mod && m->on;
            if (!runs) hazardsOff(h, 0);
        }
        using Do = vinco::hazards::Hazards::Do;
        const Do what = h.run.step(now);
        if (what == Do::left || what == Do::right) indicator(h.car, what != Do::left, false), indicator(h.car, what == Do::left, true);
        else if (what == Do::settle && hazardNatives())
            for (const bool left : {true, false})
                if (const bool want = h.wanted == (left ? 1 : 2); indicatorOn(h.car, left) != want) indicator(h.car, left, want);
    }
    g_hazards.erase(std::remove_if(g_hazards.begin(), g_hazards.end(), [](const HazardCar& h) { return !h.car.valid() || h.run.done(); }), g_hazards.end());
}
const bool g_hazardsForget = vinco::forgetAtLoad([] { g_hazards.clear(); });
