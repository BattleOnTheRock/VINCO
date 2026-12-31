// Release test, part "prison probe" (2026-12-22): what the tour cannot read, because it stays only seconds at each place.
// Part of the release test, which stays for good (menu/release_test.h). Included by release_test.inc.
//   the police station and a warehouse of Hamlet: can you stand and walk in there?
//   the two prison yards: a whole minute each, does the game itself send the police?
//   guards, prisoners and a dog in the yard: how they look, and do they find their way?
//   night: does a floodlight shine, does a drawn red light show, does a car alarm run?
// Everything it makes is removed by probeEnd(), which finish() calls however the run ends.
constexpr uint64_t kProbeCar = 0x1E4C5B339626C217ull;
struct Walker { const char* what; uint64_t key; Ped ped; Vector3 from, to; };
Walker g_walkers[] = {
    {"guard, man", 0x578E3969C3F1BC3Aull, {}, {}, {}},     // s_m_x_aa_securityguardprison_00
    {"guard, woman", 0x212D3BAB98251FFBull, {}, {}, {}},   // s_f_x_aa_securityguardprison_00
    {"prisoner, man", 0x90FA3D768D81E7A5ull, {}, {}, {}},  // s_m_x_aa_prisoner_00
    {"prisoner, woman", 0x55AE3168ADD0C2F3ull, {}, {}, {}},  // s_f_x_aa_prisoner_00
    {"dog", 0x1CFE14F55D98CE23ull, {}, {}, {}},            // crm_dog_shepherdgerman_m_00
};
Vehicle g_probeCar{};
Object g_probeLight{};
int g_probeHour = -1, g_probeMinute = 0;

bool there(const Entity& e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
void probeClockBack() {
    if (g_probeHour >= 0) CLOCK::SET_CLOCK_TIME(g_probeHour, g_probeMinute, 0, FALSE);
    g_probeHour = -1;
}
void probePoliceBack() {  // the yard minute lets the police see you; here your own switch counts again
    if (!g_home.set) return;
    g_wish.law.noStars = g_home.never;
    dropStars();
    limitStars();
}
// An arrest costs you money and the game saves right after it (2026-12-22: guards took you twice, with no star the first time;
// god mode does not help). So the police ignore you in every step but the yard minutes, and those end before a guard is near.
bool g_yardOpen = false, g_probeShield = false, g_ownIgnore = false, g_probeGone = false;
void shieldOff() {
    if (!g_probeShield) return;
    g_probeShield = g_yardOpen = false;
    g_wish.law.blindPolice = g_ownIgnore;
    if (!g_wish.law.blindPolice) setIgnore(kIgnorePolice, me(), false);
    probePoliceBack();
}
int guardsNear(float metres) {  // officers who fight you, within reach
    const Ped p = me();
    int n = 0;
    for (const Ped& q : peopleNearby(metres, 32, 8)) n += policePed(q) && PED::IS_PED_IN_COMBAT(q, p);
    return n;
}
bool shieldTick(ULONGLONG t) {  // false: a guard is about to take you, the rest of the part is left out
    if (g_probeGone) return false;
    if (!g_probeShield) g_probeShield = true, g_probeGone = false, g_ownIgnore = g_wish.law.blindPolice;
    if (t == 0) g_yardOpen = false;
    if (g_yardOpen) return true;
    if (!g_wish.law.blindPolice || !g_wish.law.noStars) {
        g_wish.law.blindPolice = g_wish.law.noStars = true;
        setIgnore(kIgnorePolice, me(), true);
        dropStars();
        PLAYER::SET_MAX_WANTED_LEVEL(0);
    }
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return true;
    next = now + 500;
    if (g_tp.phase != 0 || !guardsNear(8.f)) return true;
    g_probeGone = true;
    result(SKIP, "Prison probe: the rest", "a guard was about to arrest you: left out, you are taken back");
    beginTeleport(g_home.at, "where you began");
    return false;
}
void probeEnd() {
    shieldOff();
    g_probeGone = false;
    for (Walker& w : g_walkers) clearAway(w.ped);
    clearAway(g_probeCar);
    clearAway(g_probeLight);
    probeClockBack();
}

void addYardMinute(const char* name, float x, float y) {
    const std::string who = name;
    add("on the way: " + who, 16000, [who, x, y](ULONGLONG t) {
        if (t == 0) beginTeleport(vec(x, y, 0.f), who);
        return t > 0 && g_tp.phase == 0;
    });
    add(who + ": one minute, does the game sound an alarm?", 75000, [who](ULONGLONG t) {
        static ULONGLONG next = 0, starsAt = 0;
        static int most = 0, attackers = 0;
        const Ped p = me();
        if (t == 0) {
            next = starsAt = 0, most = attackers = 0;
            g_yardOpen = true;
            g_wish.law.blindPolice = false, setIgnore(kIgnorePolice, p, false);
            WEAPON::SET_CURRENT_PED_WEAPON(p, 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);  // unarmed
            dropStars();
            g_wish.law.noStars = false;
            PLAYER::SET_MAX_WANTED_LEVEL(5);
        }
        if (t >= next) {
            next = t + 5000;
            const auto people = peopleNearby(120.f, 64, 8);
            int cops = 0, fighting = 0;
            std::map<std::string, int> folk;
            for (const Ped& q : people) cops += policePed(q), fighting += PED::IS_PED_IN_COMBAT(q, p) != FALSE, ++folk[personName(q)];
            const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
            if (stars > 0 && !most) starsAt = std::max<ULONGLONG>(t, 1);
            most = std::max(most, stars), attackers = std::max(attackers, fighting);
            line(who + fmt(": %.0f s: wanted level %d, people %d, police %d, fighting you %d: ", static_cast<double>(t) / 1000.0, stars, static_cast<int>(people.size()), cops, fighting) + tally(folk, 8));
        }
        static ULONGLONG look = 0;
        static bool close = false;
        if (t == 0) look = 0, close = false;
        if (t >= look) look = t + 500, close = guardsNear(15.f) > 0;
        if (t < 60000 && !close && !(starsAt && t > starsAt + 5000)) return false;
        result(most || attackers ? LOOK : PASS, who + ": a minute unarmed",
               most ? fmt("the game gave %d star(s) after %.0f s, %d people attacked", most, static_cast<double>(starsAt) / 1000.0, attackers) : fmt("no wanted level, %d people attacked", attackers));
        if (close) line(who + fmt(": ended after %.0f s, a guard came within 15 m", static_cast<double>(t) / 1000.0));
        g_yardOpen = false;  // the shield is up again from the next tick on
        dropStars();
        return true;
    });
}

// A target up to `far_` metres away along the freest of 24 directions, `turn` directions further on for the second try.
Vector3 freeTarget(const Vector3& at, float far_, int turn, float* room) {
    float best = 0.f;
    int pick = 0;
    for (int i = 0; i < 24; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / 24.f;
        const Hit h = ray(vec(at.x, at.y, at.z + 0.6f), vec(at.x + std::cos(a) * 60.f, at.y + std::sin(a) * 60.f, at.z + 0.6f));
        const float d = h.any ? h.dist : 60.f;
        if (d > best) best = d, pick = i;
    }
    const float a = 6.2831853f * static_cast<float>((pick + turn) % 24) / 24.f;
    *room = best;
    const float d = turn ? far_ : std::min(far_, std::max(3.f, best - 2.f));
    Vector3 to = vec(at.x + std::cos(a) * d, at.y + std::sin(a) * d, at.z);
    float z = 0.f;
    if (groundZ(to, &z)) to.z = z;
    return to;
}
void addWalk(const std::string& say, float far_, int turn, ULONGLONG most) {
    add(say, most + 1000, [say, far_, turn, most](ULONGLONG t) {
        if (t == 0) {
            float room = 0.f;
            const Vector3 to = freeTarget(ENTITY::GET_ENTITY_COORDS(me(), FALSE), far_, turn, &room);
            line(say + fmt(": to %.1f %.1f %.1f, longest free way %.0f m", to.x, to.y, to.z, room));
            for (Walker& w : g_walkers) {
                if (!there(w.ped)) continue;
                w.from = ENTITY::GET_ENTITY_COORDS(w.ped, FALSE), w.to = to;
                TASK::CLEAR_PED_TASKS(w.ped, FALSE, FALSE);
                TASK::TASK_GO_TO_COORD_ANY_MEANS(w.ped, to, 1.5f, Entity{}, FALSE, 0, -1.f);
            }
        }
        bool all = true;
        for (const Walker& w : g_walkers)
            if (there(w.ped) && distanceBetween(ENTITY::GET_ENTITY_COORDS(w.ped, FALSE), w.to) > 3.5f) all = false;
        if (!all && t < most) return false;
        for (Walker& w : g_walkers) {
            if (!there(w.ped)) continue;
            const Vector3 now = ENTITY::GET_ENTITY_COORDS(w.ped, FALSE);
            const float went = distanceBetween(now, w.from), left = distanceBetween(now, w.to);
            result(left < 3.5f ? PASS : went > 2.f ? LOOK : FAIL, say + ": " + w.what,
                   fmt("%s after %.0f s: %.1f m from the start, %.1f m still to go", left < 3.5f ? "arrived" : went > 2.f ? "on the way" : "did not walk", static_cast<double>(t) / 1000.0, went, left));
            TASK::CLEAR_PED_TASKS(w.ped, FALSE, FALSE);
        }
        return true;
    });
}
void addProbePeople() {
    add("the yard: guards, prisoners and a dog", 14000, [](ULONGLONG t) {
        static ULONGLONG again = 0;
        const Ped p = me();
        if (t == 0) again = 0;
        bool all = true;
        const float h = std::fmod(ENTITY::GET_ENTITY_HEADING(p) + 3.14159265f, 6.2831853f);  // radians: they look at you
        for (int i = 0; i < static_cast<int>(std::size(g_walkers)); ++i) {
            Walker& w = g_walkers[i];
            if (there(w.ped)) continue;
            all = false;
            if (t < again) continue;
            if (!spawnPed(w.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(static_cast<float>(i - 2) * 1.3f, 4.5f, 0.f)), h, &w.ped) || !w.ped.valid()) { w.ped = Ped{}; continue; }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(w.ped, TRUE, TRUE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(w.ped, TRUE);
        }
        if (t >= again) again = t + 1500;
        if (!all && t < 12000) return false;
        for (const Walker& w : g_walkers)
            result(there(w.ped) ? PASS : FAIL, std::string("The yard: ") + w.what, there(w.ped) ? personName(w.ped) + fmt(", %d looks", vinco::dresser::looks(w.key)) : std::string("the game did not make it"));
        return true;
    });
    wait(2500, "they turn up");
    shot("prison-yard-people");
    addWalk("The yard: 12 m free way", 12.f, 0, 16000);
    shot("prison-yard-after-walk");
    addWalk("The yard: 30 m, a way round things", 30.f, 9, 32000);
    once("the yard: the dog warns", [] { if (there(g_walkers[4].ped)) TASK::TASK_COMBAT_ANIMAL_WARN(g_walkers[4].ped, me(), 0); });
    wait(2500, "the dog warns");
    shot("prison-yard-dog-warns");
    once("the yard: they go", [] { for (Walker& w : g_walkers) clearAway(w.ped); });
}
void addNight() {
    add("night: a floodlight and a car with an alarm", 12000, [](ULONGLONG t) {
        const Ped p = me();
        if (t == 0) {
            g_probeHour = CLOCK::GET_CLOCK_HOURS(), g_probeMinute = CLOCK::GET_CLOCK_MINUTES();
            CLOCK::SET_CLOCK_TIME(1, 0, 0, FALSE);
            uint64_t light = 0;
            for (const auto& r : g_objectRecords) if (r.model_name == "prop_am_floodlight_01a") light = std::strtoull(r.model_hash.c_str(), nullptr, 16);
            if (!light) light = 0x1C387ED778FCD497ull;  // spawn key of prop_am_floodlight_01a
            Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(4.f, 16.f, 0.f));
            float z = 0.f;
            if (groundZ(at, &z)) at.z = z;
            if (!spawnObject(light, at, &g_probeLight) || !g_probeLight.valid()) g_probeLight = Object{};
            else ENTITY::FREEZE_ENTITY_POSITION(g_probeLight, TRUE);
            if (!spawnVehicle(kProbeCar, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(-4.f, 9.f, 0.5f)), 0.f, &g_probeCar) || !g_probeCar.valid()) g_probeCar = Vehicle{};
        }
        return t > 4000;
    });
    once("night: what is there", [] {
        result(there(g_probeLight) ? LOOK : FAIL, "Night: floodlight", there(g_probeLight) ? "the mast stands; the picture prison-night-floodlight says whether it shines" : "the game did not make it");
    });
    shot("prison-night-floodlight");
    add("night: a red light drawn by the menu", 5000, [](ULONGLONG t) {
        const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 2.5f));
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(at, 255, 20, 20, 14.f, 20.f);
        if (t > 700 && !g_phase) {
            g_phase = 1;
            result(LOOK, "Night: red light", "drawn for four seconds; the picture prison-night-red-light says whether it shows");
        }
        return t > 1000;
    });
    // the picture has to be taken while the light is drawn, and a light lasts one frame: draw it from the picture's own step
    shot("prison-night-red-light");
    g_steps.back().run = [take = g_steps.back().run](ULONGLONG t) {
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 2.5f)), 255, 20, 20, 14.f, 20.f);
        return take(t);
    };
    add("night: the car alarm", 9000, [](ULONGLONG t) {
        if (!there(g_probeCar)) return result(SKIP, "Night: car alarm", "the game gave no car"), true;
        if (t == 0) VEHICLE::SET_VEHICLE_ALARM(g_probeCar, TRUE);
        if (t < 1500) return false;
        if (!g_phase) {
            g_phase = VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(g_probeCar) ? 1 : 2;
            if (g_phase == 2) vh::invoke<void>(0x8CE5AE8F25EDCFF7ull, g_probeCar);  // START_VEHICLE_ALARM
            return false;
        }
        if (t < 5000) return false;
        const bool now = VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(g_probeCar) != FALSE;
        result(now || g_phase == 1 ? PASS : FAIL, "Night: car alarm", fmt("%s, after 5 s %s. Only the game's own answer: nobody listened", g_phase == 1 ? "on with SET_VEHICLE_ALARM" : "needed START_VEHICLE_ALARM", now ? "on" : "off"));
        VEHICLE::SET_VEHICLE_ALARM(g_probeCar, FALSE);
        return true;
    });
    once("night: your time again", probeEnd);
}
void addPrisonProbe() {
    const size_t first = g_steps.size();
    addStop({"Hamlet police station", -2645.f, -3518.f, 9.5f, true});
    addStop({"Hamlet warehouse", -2485.f, -3407.f, 9.f, true});
    // The rooms at their own floor: the tour of 2026-12-22 set you down 2 m too high, on or under the roof.
    addStop({"Hamlet police station, room", -2654.6f, -3530.5f, 9.4f, true});
    addStop({"Hamlet corrections, room", -2777.1f, -2923.8f, 11.4f, true});
    addStop({"State Prison, room 1", -4969.5f, 1741.8f, 25.9f, true});  // this one, the one above, room 2 and the tower: reckoned from the map of the game, as in prison_tour.inc
    addStop({"State Prison, room 2", -5022.1f, 1745.7f, 29.1f, true});
    addStop({"State Prison, the menu's goal", -5045.4f, 1822.2f, 29.f, false});  // as the menu goes there: it looks for the ground
    addStop({"State Prison, guard tower", -5039.6f, 1675.5f, 25.5f, true});
    addYardMinute("State Prison yard", -5165.f, 1655.f);
    addYardMinute("Hamlet yard", -2900.f, -2860.f);
    addProbePeople();  // still in the yard of Hamlet
    addNight();
    for (size_t i = first; i < g_steps.size(); ++i)
        g_steps[i].run = [take = g_steps[i].run](ULONGLONG t) { return !shieldTick(t) || take(t); };
    once("prison probe: over", probeEnd);
}
