// Release test, part "rescue" (2026-12-22): the real ambulance and the fire engine of City services once in the game. The mod does the
// work; here is only looked at, from outside: did a vehicle come, does it stand near you, do people get out, does its siren run, are you
// better, is the fire out, is everything gone afterwards. It costs $220 (or a bill): off at first.
// God mode and what else keeps you well (zero damage, proofs, fast regeneration) is off only from the moment your health is lowered until
// the paramedics are done, and comes back in every way out. Did the health not drop, the ambulance is not called: SKIP, no verdict.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
struct RescueRun {
    bool on = false, came = false, real = false, lit = false;
    bool parts = false;                                 // Better Life runs with a copy of your settings (partsOn)
    bool sick = false, soft = false;                    // the ambulance is being tried; god mode is off for it
    bool regen = false;
    int health = 0, most = 0, low = 0, met = -1, helped = -1;        // before, the most there is, lowered to, when they began with you
    Vehicle car{};
    float nearest = 1e9f;
    std::string last;
    ULONGLONG next = 0;
} g_rescue;
constexpr uint64_t kAmbulances[] = {0x3B0670BEA7102573ull, 0x4987C27AFC041E6Dull}, kEngine = 0x9F174535F0776A5Bull;  // the menu's vehicle list
std::string rescueSays(const char* text) {  // what stands at the right of that row on the emergency page
    vhphone::Page p;
    if (phonePage(kCityApp, "emergency", &p)) for (const auto& i : p.items) if (i.text == text && !i.right.empty()) return i.right;
    return {};
}
Vehicle rescueCar(bool engine) {  // the nearest one of that kind within 120 m that is not yours
    std::vector<Entity> cars;
    g_luaGame.nearbyVehicles(120.f, 48, &cars);
    for (const Entity& c : cars) {
        const uint64_t m = ENTITY::GET_ENTITY_MODEL(c);
        if (engine ? m == kEngine || vehicleModelName(m).find("iretruk") != std::string::npos : m == kAmbulances[0] || m == kAmbulances[1]) return c;
    }
    return {};
}
void rescueLook(bool engine, const char* row, ULONGLONG t) {  // once a second
    RescueRun& r = g_rescue;
    if (t < r.next) return;
    r.next = t + 1000;
    const std::string says = rescueSays(row);
    if (says != r.last) r.last = says, line(fmt("rescue: %s after %.0f s: %s", row, static_cast<double>(t) / 1000.0, says.empty() ? "nothing" : says.c_str()));
    if (says == "The paramedics come to you" || says == "looks after you" || says == "The crew gets out" || says == "Putting the fire out") r.real = true;
    const Vehicle c = rescueCar(engine);
    if (!c.valid()) return;
    if (!r.came) line(fmt("rescue: %s: siren %d, its sound %d, %d people in it", row, VEHICLE::IS_VEHICLE_SIREN_ON(c) ? 1 : 0, VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(c) ? 1 : 0, VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(c)));
    r.came = true, r.car = c;
    r.nearest = std::min(r.nearest, distanceBetween(ENTITY::GET_ENTITY_COORDS(c, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)));
}
LentGuard g_rescueGuard;
void rescueSoft(bool on) {
    RescueRun& r = g_rescue;
    if (on == r.soft) return;
    r.soft = on;
    if (on) r.regen = std::exchange(g_fastRegen, false), g_rescueGuard.expose();
    else g_fastRegen = r.regen, g_rescueGuard.giveBack();
}
void rescueWell() {  // the ambulance's part is over, whatever came of it
    if (const Ped p = me(); p.valid() && !ENTITY::IS_ENTITY_DEAD(p) && ENTITY::GET_ENTITY_HEALTH(p) < g_rescue.health) ENTITY::SET_ENTITY_HEALTH(p, g_rescue.health, Entity{}, FALSE, FALSE);
    rescueSoft(false);
    g_rescue.sick = false;
}
bool rescueDanger() {  // hurt by something else while god mode is off: help at once, the part ends without a verdict
    RescueRun& r = g_rescue;
    const int now = ENTITY::GET_ENTITY_HEALTH(me());
    if (now * 100 >= r.most * 20) return false;
    result(SKIP, "Ambulance", fmt("something else hurt you, health %d of %d: god mode is on again, no verdict", now, r.most));
    rescueWell();
    return true;
}
void rescueEnd() {
    if (!g_rescue.on) {
        if (g_rescue.parts) g_rescue.parts = false, partsOff();
        return;
    }
    rescueSoft(false);
    if (const Ped p = me(); p.valid() && !ENTITY::IS_ENTITY_DEAD(p) && ENTITY::GET_ENTITY_HEALTH(p) < g_rescue.health) ENTITY::SET_ENTITY_HEALTH(p, g_rescue.health, Entity{}, FALSE, FALSE);
    g_lua.event("rescue_test_end", "{}");
    const bool parts = g_rescue.parts;
    g_rescue = RescueRun{};
    if (parts) partsOff();
}
void addRescue() {
    if (rehearsal()) { once("rescue", [] { result(SKIP, "Ambulance and fire engine", "only in the game"); }); return; }
    once("rescue: the parts", [] {  // 2026-12-24: with your own settings the part was off and nothing of this was tried
        g_rescue = RescueRun{}, g_rescue.parts = true;
        if (const std::string why = partsOn({"Phone apps", "Injuries", "City services"}); !why.empty()) line("rescue: " + why);
        modToggle("Better Life", "Needs", false);  // thirst takes 1 % every 4 s: on 2026-12-28 it took 14 of the 120 before the test looked
    });
    wait(3000, "rescue: the parts start");
    once("rescue: ready", [] {
        vhphone::Page p;
        if (!phonePage(kCityApp, "emergency", &p)) return result(SKIP, "Ambulance and fire engine", "City services does not answer"), rescueEnd();
        setMenuOpen(false);
        g_rescue.on = true, g_rescue.health = ENTITY::GET_ENTITY_HEALTH(me()), g_rescue.most = std::max(1, ENTITY::GET_ENTITY_MAX_HEALTH(me(), FALSE));
    });
    add("rescue: you are hurt", 6000, [](ULONGLONG t) {
        RescueRun& r = g_rescue;
        if (!r.on) return true;
        const Ped p = me();
        if (t == 0) {
            rescueSoft(true), r.sick = true;
            ENTITY::SET_ENTITY_HEALTH(p, static_cast<int>(static_cast<float>(r.most) * 0.4f), Entity{}, FALSE, FALSE);
            return false;
        }
        if (t < 1500) return false;
        r.low = ENTITY::GET_ENTITY_HEALTH(p);
        line(fmt("rescue: health %d before, %d after it was lowered, of %d", r.health, r.low, r.most));
        if (r.low * 100 > r.most * 48) {
            result(SKIP, "Ambulance", fmt("the health could not be lowered (%d of %d), so nothing could be healed: no verdict", r.low, r.most));
            return rescueWell(), true;
        }
        if (const std::string why = phoneUse(kCityApp, "emergency", "Call an ambulance"); !why.empty()) result(SKIP, "Ambulance", why), rescueWell();
        return true;
    });
    const auto on = [] { return g_rescue.on; };
    const auto came = [] { return g_rescue.on && g_rescue.came; };
    add("rescue: the ambulance drives to you", 200000, [](ULONGLONG t) {  // the mod gives up by itself before that
        RescueRun& r = g_rescue;
        if (!r.on || !r.sick || rescueDanger()) return true;
        rescueLook(false, "Ambulance", t);
        if (r.met < 0) r.met = r.low;
        const int now = ENTITY::GET_ENTITY_HEALTH(me());
        if (r.last != "looks after you" && now - r.met <= r.most / 20) r.met = now;  // the game's own slow healing; a jump is somebody's help
        return t > 5000 && (r.last == "looks after you" || r.last.empty() || t > 198000);
    });
    shot("rescue-paramedics", came);
    add("rescue: they look after you", 60000, [](ULONGLONG t) {
        RescueRun& r = g_rescue;
        if (!r.on || !r.sick || rescueDanger()) return true;
        rescueLook(false, "Ambulance", t);
        const int now = ENTITY::GET_ENTITY_HEALTH(me());
        if (r.helped < 0 && now * 100 >= r.most * 55 && now > r.met + r.most / 20) r.helped = now;  // looked at when it happens, not when they have left
        const bool better = r.helped >= 0, busy = r.last == "looks after you";
        if (t < 58000 && (busy || (!better && !r.last.empty()))) return false;
        result(r.real ? PASS : FAIL, "Ambulance: a real one came", r.came ? fmt("its nearest was %.0f m from you", r.nearest) : std::string("none was seen; the lines \"city: ambulance:\" of the log say why"));
        // well again before they were there: that was the game's own healing, not theirs
        const bool alone = r.met * 100 >= r.most * 90;
        result(alone ? LOOK : better ? PASS : FAIL, "Ambulance: you are better", fmt("health lowered to %d, %d when they began, %d by their help, %d now, of %d", r.low, r.met, r.helped, now, r.most));
        return rescueWell(), true;
    });
    wait(9000, "rescue: they get back in");
    shot("rescue-leaving", came);
    // ---- the fire: the mod's own test lights a small one in front of you
    once("rescue: a small fire", [] {
        if (!g_rescue.on) return;
        g_rescue.came = g_rescue.real = false, g_rescue.nearest = 1e9f, g_rescue.last.clear(), g_rescue.next = 0;
        g_lua.event("rescue_test", "{}");
    });
    add("rescue: the fire engine drives to it", 200000, [](ULONGLONG t) {
        RescueRun& r = g_rescue;
        if (!r.on) return true;
        rescueLook(true, "Fire engine", t);
        if (t > 3000 && !r.lit) {
            const int fires = FIRE::GET_NUMBER_OF_FIRES_IN_RANGE(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 30.f);
            r.lit = fires > 0;
            if (r.lit) line(fmt("rescue: %d fires within 30 m after %.0f s", fires, static_cast<double>(t) / 1000.0));
        }
        return t > 6000 && (r.last == "Putting the fire out" || r.last.empty() || t > 198000);
    });
    shot("rescue-fire-crew", came);
    add("rescue: they put it out", 70000, [](ULONGLONG t) {
        RescueRun& r = g_rescue;
        if (!r.on) return true;
        rescueLook(true, "Fire engine", t);
        const int fires = FIRE::GET_NUMBER_OF_FIRES_IN_RANGE(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 30.f);
        if (!r.last.empty() && t < 68000) return false;
        result(r.lit ? PASS : FAIL, "Fire: it burns and is counted", r.lit ? "GET_NUMBER_OF_FIRES_IN_RANGE sees it" : "no fire was counted");
        result(r.real ? PASS : FAIL, "Fire: an engine and its crew came", r.came ? fmt("its nearest was %.0f m from you", r.nearest) : std::string("none was seen; the lines \"city: fire:\" of the log say why"));
        result(!r.lit ? SKIP : fires == 0 ? PASS : FAIL, "Fire: it is out", (r.lit ? "" : std::string("it never burned; ")) + fmt("%d fires left within 30 m", fires));
        return true;
    });
    shot("rescue-fire-out", on);
    once("rescue: over", rescueEnd);
}
