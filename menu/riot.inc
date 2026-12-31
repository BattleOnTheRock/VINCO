// Riot and Civil war (People Nearby). Included by menu.cpp after guards.inc.
//
// Riot: people near you take up arms and fight each other.
// Civil war: two sides. The state (police and the tactical units this menu creates) against armed rebels (part of the
// people around you, plus more this menu creates). Never you, the other story character, players or your bodyguards;
// whether you are a target is the row "Fighters may attack me".
//
// Reworked 2026-12-17 ("works, but does not feel right"): before, everybody got a new random opponent every one or two
// seconds, up to 120 m away, so nobody ever finished a fight. Now everybody keeps an opponent who is close until that one
// is down or cannot be reached, joins one after the other from you outwards, waits for the gun before attacking, and is
// looked after one at a time, a few per frame. Who does not join runs away as the game has it.
struct RiotLevel {
    const char* name;
    float radius;   // who can take part
    int people;     // at most
    int share;      // how many of 100 join; the rest runs
    int spread;     // ms between two people joining
    int set;        // weapon set (vinco::people::kGuns), 3 = mixed, -1 = fists
    int accuracy, shootRate;
    float reach;    // how far they go for an opponent
};
const RiotLevel kRiotLevels[] = {
    {"Brawl (fists)", 40.f, 24, 60, 350, -1, 0, 0, 25.f},
    {"Armed (normal)", 60.f, 32, 70, 250, 3, 30, 100, 40.f},
    {"Heavy weapons", 90.f, 44, 85, 150, 2, 45, 200, 55.f},
    {"Total chaos", 120.f, 90, 100, 60, 2, 70, 400, 70.f},  // 2026-12-19: 90 people (was 60), "more chaos"
};
const char* kRiotLevelNames[] = {"Brawl (fists)", "Armed (normal)", "Heavy weapons", "Total chaos"};
const int kWarSizes[] = {10, 20, 32, 48, 60};  // 60: Apocalypse (2026-12-19; 72 crashed the game, see below)
// 2026-12-19 22:37: with 72 troops and about 60 more people fighting, three of the game's worker threads crashed at
// once at 0x05203AAD (an allocation that came back empty, written at +0x97). The war at 48 troops and about 55 people
// ran for minutes. So at most 100 people take part in a war, the menu's troops included.
constexpr std::size_t kWarMostFighters = 100;
std::vector<Ped> g_troopsLeaving;  // the troops of an ended war go a few per frame, not all in one
constexpr float kWarRadius = 110.f, kWarReach = 100.f;
// Shelling (reworked 2026-12-19: the log of a war showed not one impact noticed). A salvo of several impacts a few
// metres apart, a quarter to half a second after each other; mostly where the fighting is, sometimes a car there.
struct WarShells { int from, to, salvoMin, salvoMax; };  // ms between two salvos, impacts per salvo
const WarShells kWarShells[] = {{0, 0, 0, 0}, {10000, 18000, 1, 2}, {4000, 8000, 2, 3}, {1500, 3500, 3, 5}, {700, 1600, 4, 6}};
// Explosion tags of build 1.0.2.1 (eExplosionTag; other numbers than in GTA V): 0 grenade,
// 2 Molotov (only fire: what the shelling used before), 26 dynamite stack, 38 rocket, 40 tank shell.
constexpr int kExpGrenade = 0, kExpDynamiteStack = 26, kExpRocket = 38, kExpTankShell = 40;
int shellTag() {
    const int r = rand() % 100;
    return r < 60 ? kExpTankShell : r < 85 ? kExpRocket : r < 95 ? kExpDynamiteStack : kExpGrenade;
}
struct ShellSalvo { Vector3 at{}; int left = 0; ULONGLONG next = 0; bool car = false; } g_salvo;
struct ShellStats { int salvos = 0, impacts = 0, cars = 0, noSpot = 0, spared = 0; } g_shellStats;
Vehicle g_warLastCar{};  // the car you sat in last: never a target
struct WarModel { uint64_t key; int set; };  // spawn key and weapon set (vinco::people::kGuns)
const WarModel kWarTroops[] = {
    {0xE30935864A8FDB5Aull, 2},  // s_m_x_aa_armoredswat_00
    {0xBAD2D44A1C5B52FBull, 2},  // s_m_x_vd_tacticalheavy_00
    {0x292CE54B9C729BE0ull, 0},  // s_m_x_vd_tacticallight_00
    {0x9840711075AE2DD8ull, 2},  // s_m_x_aa_elitecoastguardheavy_00
    {0x201899B2A249F0FCull, 0},  // s_m_x_vd_policedispatch_00
    {0x905A787467808668ull, 0},  // s_m_x_vc_policedispatch_00
};
enum { SIDE_NONE, SIDE_STATE, SIDE_REBELS };
struct Fighter {
    Ped ped, target, avoid;  // avoid: the opponent who could not be reached
    Vector3 at{};            // of the last scan (1 s)
    int roll = 0, level = -1, side = SIDE_NONE, set = 3, hunters = 0;
    bool police = false, troop = false, blocked = false;
    ULONGLONG joinAt = 0, think = 0, equippedAt = 0, taskedAt = 0, busyAt = 0;
};
struct Troop { Ped ped; int side = SIDE_STATE; ULONGLONG deadSince = 0; };
struct WarSquad { Vector3 at{}; int side = SIDE_STATE, left = 0, made = 0; };
struct PendingTroop { uint32_t ticket = 0; int side = SIDE_STATE, set = 0; };
std::vector<Fighter> g_fighters;
std::vector<Troop> g_troops;
WarSquad g_squad;
PendingTroop g_pendingTroop;
ULONGLONG g_nextTroop = 0, g_nextShell = 0, g_nextTroopCheck = 0;
int g_troopFails = 0, g_troopsMade = 0;
std::size_t g_fighterTurn = 0;
float g_warFrame = 0.016f;
bool giveWeaponSoon(const Ped& p, uint32_t key);  // platform_pages.inc
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float heading);
int spawnPersonState(uint32_t ticket, Ped* out);
struct FightStats { int ticks = 0, orders = 0, unreachable = 0; double sum = 0, worst = 0; ULONGLONG next = 0; bool war = false; } g_fightStats;

int fightLevel() {  // a war needs guns: fists count as the next level
    const int level = std::clamp(g_riotLevel, 0, 3);
    return g_war ? std::max(1, level) : level;
}
bool joins(const Fighter& f) {
    if (f.troop) return true;
    if (f.police) return fightLevel() > 0;
    return f.roll < kRiotLevels[fightLevel()].share;
}
// Combat settings (ids as for the bodyguards, features/people.rules.h). Fighters move, use cover and run after somebody.
void fighterStyle(const Ped& p, const RiotLevel& l, bool troop) {
    PED::SET_PED_FLEE_ATTRIBUTES(p, 0, FALSE);
    for (const int f : {7, 17, 23, 43, 75}) PED::SET_PED_COMBAT_ATTRIBUTES(p, f, TRUE);  // always fight, chase, armed foes too, no fleeing, leave cars
    for (const int f : {8, 13, 15, 64, 65}) PED::SET_PED_COMBAT_ATTRIBUTES(p, f, FALSE);  // flee, arrest, be overwhelmed, flee by car
    PED::SET_PED_COMBAT_ATTRIBUTES(p, 102, l.set >= 0 ? TRUE : FALSE);  // use cover
    PED::SET_PED_COMBAT_MOVEMENT(p, 2);  // will advance
    PED::SET_PED_COMBAT_ABILITY(p, troop ? 2 : 1);
    if (l.set < 0) return;
    PED::SET_PED_COMBAT_RANGE(p, 1);  // medium
    PED::SET_PED_ACCURACY(p, std::min(90, l.accuracy + (troop ? 15 : 0)));
    PED::SET_PED_SHOOT_RATE(p, l.shootRate + (troop ? 100 : 0));
}
// Out of the fight: the gun goes away and they walk on.
void fighterRelease(const Fighter& f) {
    if (!f.blocked || !alivePed(f.ped)) return;
    for (const int k : {7, 23, 43}) PED::SET_PED_COMBAT_ATTRIBUTES(f.ped, k, FALSE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(f.ped, FALSE);
    PED::SET_PED_KEEP_TASK(f.ped, FALSE);
    TASK::CLEAR_PED_TASKS(f.ped, FALSE, FALSE);
    if (f.police) return;
    WEAPON::SET_CURRENT_PED_WEAPON(f.ped, vhguard::kUnarmedKey, TRUE, 0, FALSE, FALSE, 0);
    if (!PED::IS_PED_IN_ANY_VEHICLE(f.ped, FALSE, FALSE, FALSE)) TASK::TASK_WANDER_STANDARD(f.ped, 10.f, 10);
}
void logFight(bool last) {
    FightStats& s = g_fightStats;
    if (!s.ticks) return;
    int joined = 0, busy = 0, waiting = 0;
    const ULONGLONG now = GetTickCount64();
    for (const Fighter& f : g_fighters) {
        if (f.level < 0) continue;
        ++joined;
        if (f.target.valid() && now - f.busyAt < 2500) ++busy;
    }
    for (const ArmJob& j : g_armJobs) waiting += j.quiet ? 1 : 0;
    char b[360];
    snprintf(b, sizeof(b),
             "VINCO: %s, %s%s: %zu people, %d joined, %d in a fight, %d waiting for a gun, %zu own troops; %d orders, "
             "%d out of reach; %.2f ms a tick (worst %.1f); shelling: %d salvos, %d impacts, %d cars, %d without a spot, %d spared",
             s.war ? "civil war" : "riot", kRiotLevels[fightLevel()].name, last ? ", end" : "", g_fighters.size(), joined, busy,
             waiting, g_troops.size(), s.orders, s.unreachable, s.sum / s.ticks, s.worst, g_shellStats.salvos,
             g_shellStats.impacts, g_shellStats.cars, g_shellStats.noSpot, g_shellStats.spared);
    logLine(b);
    g_shellStats = ShellStats{};
    s = FightStats{};
    s.next = now + 20000;
    s.war = g_war;
}
// Riot OFF, Civil war OFF, Labs OFF: everyone calms down, the menu's own troops go.
void stopFighting() {
    for (const Troop& t : g_troops)  // 2026-12-19 22:31: 69 deleted in one frame, a game error followed; now 6 a frame
        if (ENTITY::DOES_ENTITY_EXIST(t.ped)) g_troopsLeaving.push_back(t.ped);
    for (const Fighter& f : g_fighters)
        if (!f.troop) fighterRelease(f);
    g_armJobs.erase(std::remove_if(g_armJobs.begin(), g_armJobs.end(), [](const ArmJob& j) { return j.quiet; }), g_armJobs.end());
    g_troops.clear();
    g_fighters.clear();
    g_squad = WarSquad{};
    g_fightStats = FightStats{};
    g_nextRiot = g_nextTroop = g_nextShell = 0;
    g_salvo = ShellSalvo{};
    g_shellStats = ShellStats{};
}

// ---- who is here: once a second
void scanFighters(const Vector3& at, ULONGLONG now) {
    const RiotLevel& l = kRiotLevels[fightLevel()];
    const float radius = g_war ? kWarRadius : l.radius;
    const int most = g_war ? std::max(20, static_cast<int>(kWarMostFighters) - static_cast<int>(g_troops.size())) : l.people;
    int fresh = 0;
    for (const Ped& p : peopleNearby(radius, static_cast<std::size_t>(most), radius > 70.f ? 8 : 5)) {  // nearest first
        bool known = false;
        for (const Fighter& f : g_fighters) known = known || f.ped == p;
        if (known || isGuard(p) || !PED::IS_PED_HUMAN(p)) continue;
        Fighter f;
        f.ped = p;
        f.roll = rand() % 100;
        f.police = policePed(p);
        f.side = f.police ? SIDE_STATE : SIDE_REBELS;
        f.joinAt = now + static_cast<ULONGLONG>(l.spread * ++fresh);
        g_fighters.push_back(f);
    }
    g_fighters.erase(std::remove_if(g_fighters.begin(), g_fighters.end(), [&](Fighter& f) {
        if (!alivePed(f.ped) || isGuard(f.ped)) return true;
        f.at = ENTITY::GET_ENTITY_COORDS(f.ped, FALSE);
        if (f.troop || distanceBetween(f.at, at) < radius * 1.3f + 15.f) return false;
        fighterRelease(f);  // left behind
        return true;
    }), g_fighters.end());
    for (Fighter& f : g_fighters) f.hunters = 0;
    for (const Fighter& f : g_fighters)
        for (Fighter& t : g_fighters)
            if (t.ped == f.target) ++t.hunters;
}

// ---- one person
bool waitsForGun(const Ped& p) {
    for (const ArmJob& j : g_armJobs)
        if (j.ped == p) return true;
    return false;
}
void equipFighter(Fighter& f, int level, ULONGLONG now) {
    const RiotLevel& l = kRiotLevels[level];
    f.level = level;
    f.equippedAt = now;
    f.target = f.avoid = Ped{};
    f.blocked = true;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(f.ped, TRUE);
    PED::SET_PED_KEEP_TASK(f.ped, TRUE);
    fighterStyle(f.ped, l, f.troop);
    if (f.police) return;  // has a gun of their own
    if (f.troop) return queueArm(f.ped, f.set, true);
    if (l.set >= 0) return queueArm(f.ped, l.set > 2 ? rand() % 3 : l.set, true);
    WEAPON::SET_CURRENT_PED_WEAPON(f.ped, vhguard::kUnarmedKey, TRUE, 0, FALSE, FALSE, 0);
}
// Close, not hunted by others already, and whoever hunts you comes first: fights stay together.
Fighter* findOpponent(const Fighter& f, float reach) {
    Fighter* best = nullptr;
    float lowest = 1e9f;
    for (Fighter& t : g_fighters) {
        if (t.ped == f.ped || (g_war ? t.side == f.side || !joins(t) : f.police && t.police)) continue;
        const float d = distanceBetween(t.at, f.at);
        if (d > reach) continue;
        float score = d + 14.f * static_cast<float>(std::min(t.hunters, 4)) + static_cast<float>(rand() % 8);
        if (t.target == f.ped) score -= 20.f;
        if (t.ped == f.avoid) score += 60.f;
        if (!joins(t)) score += 20.f;
        if (!g_war && t.police) score += 15.f;
        if (score < lowest) { lowest = score; best = &t; }
    }
    return best;
}
void attack(Fighter& f, const Ped& target, ULONGLONG now) {
    const RiotLevel& l = kRiotLevels[f.level];
    f.target = target;
    f.taskedAt = f.busyAt = now;
    if (l.set < 0) WEAPON::SET_CURRENT_PED_WEAPON(f.ped, vhguard::kUnarmedKey, TRUE, 0, FALSE, FALSE, 0);
    TASK::TASK_COMBAT_PED(f.ped, target, 0, 0, 0, 0);
    fighterStyle(f.ped, l, f.troop);  // the task loads the model's own settings
    ++g_fightStats.orders;
}
void thinkFighter(Fighter& f, const Ped& self, const Vector3& selfAt, ULONGLONG now) {
    const int level = fightLevel();
    const RiotLevel& l = kRiotLevels[level];
    if (!alivePed(f.ped)) { f.think = now + 2000; return; }  // the next scan drops them
    if (!joins(f)) {
        if (f.level >= 0) {  // a lower level: this one gives up
            fighterRelease(f);
            f.level = -1;
            f.blocked = false;
            f.target = Ped{};
        }
        f.think = now + 2000;
        return;
    }
    if (f.level < 0 && now < f.joinAt) { f.think = f.joinAt; return; }
    const Vehicle car = PED::GET_VEHICLE_PED_IS_USING(f.ped, FALSE);
    if (car.valid()) {  // drivers stay out of it at the lower levels; else they stop and get out
        const bool out = g_war || level >= 2;
        if (out && ENTITY::GET_ENTITY_SPEED(car) < 6.f) TASK::TASK_LEAVE_ANY_VEHICLE(f.ped, 0, 0);
        f.think = now + (out ? 1800 : 3000);
        return;
    }
    if (f.level != level) {
        equipFighter(f, level, now);
        f.think = now + (f.police || l.set < 0 ? 100 : 700);
        return;
    }
    if (f.equippedAt && waitsForGun(f.ped) && now - f.equippedAt < 4000) { f.think = now + 250; return; }
    f.equippedAt = 0;
    f.think = now + 800 + static_cast<ULONGLONG>(rand() % 500);

    const float reach = g_war ? kWarReach : l.reach;
    if (f.target.valid() && alivePed(f.target)) {
        if (PED::IS_PED_SHOOTING(f.ped) || PED::IS_PED_IN_COMBAT(f.ped, f.target)) f.busyAt = now;
        const bool tooFar = distanceBetween(ENTITY::GET_ENTITY_COORDS(f.target, FALSE), f.at) > reach * 1.4f;
        const bool idle = now - f.busyAt > 3500;
        const bool longFight = now - f.taskedAt > 16000 + static_cast<ULONGLONG>(f.roll) * 80;  // nobody wins: somebody else
        if (!tooFar && !idle && !longFight) return;
        if (idle) ++g_fightStats.unreachable;
        f.avoid = f.target;
    }
    f.target = Ped{};
    if (g_riotMe && rand() % 6 == 0 && distanceBetween(selfAt, f.at) < reach) return attack(f, self, now);
    for (int tries = 0; tries < 3; ++tries) {
        Fighter* t = findOpponent(f, reach);
        if (!t) break;
        if (!alivePed(t->ped)) { t->hunters += 10; continue; }
        ++t->hunters;
        return attack(f, t->ped, now);
    }
    f.think = now + 1500;  // nobody near: look again
}

// ---- Civil war
// A road, or a place somebody stands on already, so the height is right without a ground probe. Not in front of you.
bool warSpot(const Ped& self, const Vector3& at, float nearest, float farthest, bool hidden, Vector3* out) {
    const Vector3 ahead = ENTITY::GET_ENTITY_FORWARD_VECTOR(self);
    const auto seen = [&](const Vector3& q, float d) {
        return hidden && d < 60.f && ((q.x - at.x) * ahead.x + (q.y - at.y) * ahead.y) / std::max(d, 1.f) > 0.5f;
    };
    static const bool hasNode = nativeExists(0x34DBCCABDC3002B3ull) != FALSE;
    for (int tries = 0; hasNode && tries < 4; ++tries) {
        const float turn = static_cast<float>(rand() % 628) / 100.f;
        const float away = nearest + static_cast<float>(rand() % 100) / 100.f * (farthest - nearest);
        alignas(16) float node[8] = {}, heading[8] = {};
        const Vector3 probe = vec(at.x + std::cos(turn) * away, at.y + std::sin(turn) * away, at.z);
        if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(probe, reinterpret_cast<Any>(node), reinterpret_cast<Any>(heading), 1, 3.0f, FALSE))
            continue;
        const Vector3 n = vec(node[0], node[1], node[2]);
        const float d = distanceBetween(n, at);
        if (!std::isfinite(d) || d < nearest || d > farthest * 1.6f || std::fabs(n.z - at.z) > 20.f || seen(n, d)) continue;
        *out = vec(n.x, n.y, n.z + 0.5f);
        return true;
    }
    for (int tries = 0; tries < 8 && !g_fighters.empty(); ++tries) {
        const Vector3 q = g_fighters[static_cast<std::size_t>(rand()) % g_fighters.size()].at;
        const float d = distanceBetween(q, at);
        if (d < nearest || d > farthest * 1.6f || (tries < 5 && seen(q, d))) continue;
        *out = vec(q.x + 1.5f, q.y, q.z + 0.3f);
        return true;
    }
    return false;
}
void troopArrived(const Ped& p, int side, int set) {
    ENTITY::SET_ENTITY_VISIBLE(p, TRUE);  // the game creates people hidden
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    g_troops.push_back({p, side, 0});
    ++g_troopsMade;
    g_troopFails = 0;
    Fighter f;
    f.ped = p;
    f.at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    f.side = side;
    f.set = set;
    f.troop = true;
    g_fighters.push_back(f);
}
void troopRefused() {
    if (++g_troopFails < 4) return;
    g_troopFails = 0;
    g_squad.left = 0;
    g_nextTroop = GetTickCount64() + 20000;
    logLine("VINCO: civil war: the game creates no more people right now, next try in 20 s");
}
// A person asked for earlier is there: into the war, or away again when it ended meanwhile.
void tickLeavingTroops() {
    for (int n = 0; n < 6 && !g_troopsLeaving.empty(); ++n) {
        const Ped p = g_troopsLeaving.back();
        g_troopsLeaving.pop_back();
        if (ENTITY::DOES_ENTITY_EXIST(p)) deletePerson(p);
    }
}
void tickPendingTroop() {
    tickLeavingTroops();
    if (!g_pendingTroop.ticket) return;
    Ped p{};
    const int state = spawnPersonState(g_pendingTroop.ticket, &p);
    if (state == 1) return;
    const PendingTroop t = g_pendingTroop;
    g_pendingTroop = PendingTroop{};
    if (state != 2 || !p.valid()) return g_war ? troopRefused() : void();
    if (g_war && g_labsEnabled) troopArrived(p, t.side, t.set);
    else deletePerson(p);
}
// Squads of three to five arrive together at one place, for the side that has fewer people.
void warReinforce(const Ped& self, const Vector3& at, ULONGLONG now) {
    if (g_pendingTroop.ticket || now < g_nextTroop || g_warFrame > 0.055f) return;  // below about 18 fps nobody new
    const int size = std::clamp(g_warSize, 0, 4);
    if (g_fighters.size() >= kWarMostFighters) return;  // the game's limit (see kWarMostFighters)
    if (static_cast<int>(g_troops.size()) >= kWarSizes[size]) { g_squad.left = 0; return; }
    if (g_squad.left <= 0) {
        int state = 0, rebels = 0;
        for (const Fighter& f : g_fighters)
            if (joins(f)) (f.side == SIDE_STATE ? state : rebels) += 1;
        Vector3 spot{};
        g_nextTroop = now + 1500;
        if (!warSpot(self, at, 35.f, 70.f, true, &spot)) return;
        g_squad = {spot, state <= rebels ? SIDE_STATE : SIDE_REBELS, size >= 3 ? 4 + rand() % 4 : 3 + rand() % 3, 0};
    }
    uint64_t key = 0;
    int set = fightLevel() >= 2 ? 2 : rand() % 3;
    if (g_squad.side == SIDE_STATE) {
        const WarModel& m = kWarTroops[static_cast<std::size_t>(rand()) % std::size(kWarTroops)];
        key = m.key;
        set = m.set;
    } else {  // rebels look like the people who are here already (their models are loaded)
        for (int tries = 0; tries < 8 && !key && !g_fighters.empty(); ++tries) {
            const Fighter& like = g_fighters[static_cast<std::size_t>(rand()) % g_fighters.size()];
            if (!like.police && like.side == SIDE_REBELS && ENTITY::DOES_ENTITY_EXIST(like.ped)) key = ENTITY::GET_ENTITY_MODEL(like.ped);
        }
        if (!key) key = vhguard::kGuardModels[static_cast<std::size_t>(rand()) % std::size(vhguard::kGuardModels)].key;
    }
    const float turn = static_cast<float>(g_squad.made) * 1.3f, out = g_squad.made ? 1.6f : 0.f;
    const Vector3 spot = vec(g_squad.at.x + std::cos(turn) * out, g_squad.at.y + std::sin(turn) * out, g_squad.at.z);
    const float heading = std::atan2(-(at.x - spot.x), at.y - spot.y) * 57.29578f;  // towards you
    ++g_squad.made;
    --g_squad.left;
    g_nextTroop = now + (g_squad.left > 0 ? 200 : size >= 3 ? 1500 : 2500);
    g_pendingTroop = {spawnPersonSoon(key, spot, heading), g_squad.side, set};
    if (g_pendingTroop.ticket) return;
    Ped p{};  // an older VINCOHook.dll: the waiting call
    if (spawnPed(key, spot, heading, &p) && p.valid()) troopArrived(p, g_squad.side, set);
    else troopRefused();
}
void tickTroops(const Vector3& at, ULONGLONG now) {
    for (std::size_t i = 0; i < g_troops.size();) {
        Troop& t = g_troops[i];
        bool gone = !ENTITY::DOES_ENTITY_EXIST(t.ped);
        if (!gone && !alivePed(t.ped)) {
            if (!t.deadSince) t.deadSince = now;
            if (now - t.deadSince > 15000) {  // the game clears the body away like any other
                Entity ref = t.ped;
                ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
                gone = true;
            }
        } else if (!gone && distanceBetween(ENTITY::GET_ENTITY_COORDS(t.ped, FALSE), at) > 130.f) {
            gone = deletePerson(t.ped) || !ENTITY::DOES_ENTITY_EXIST(t.ped);
        }
        if (gone) g_troops.erase(g_troops.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    }
}
// Never near you, the other story character, your bodyguards or the car you came in.
bool shellSpared(const Vector3& spot, const Vector3& at) {
    if (distanceBetween(spot, at) < 20.f) return true;
    const Ped other = otherCharacter();
    if (other.valid() && ENTITY::DOES_ENTITY_EXIST(other) && distanceBetween(ENTITY::GET_ENTITY_COORDS(other, FALSE), spot) < 20.f) return true;
    for (const Ped& g : g_guards)
        if (ENTITY::DOES_ENTITY_EXIST(g) && distanceBetween(ENTITY::GET_ENTITY_COORDS(g, FALSE), spot) < 12.f) return true;
    return g_warLastCar.valid() && ENTITY::DOES_ENTITY_EXIST(g_warLastCar) &&
           distanceBetween(ENTITY::GET_ENTITY_COORDS(g_warLastCar, FALSE), spot) < 10.f;
}
// The car that stands where the first impact goes, for as long as it can still go up: asked of the fighter closest to that place, whose list
// of the vehicles around reaches there, and of you. Your own car and the last one you had are left out, and so is what stands near you.
Vehicle carUnderFire(const Ped& self, const Vector3& at, const Vector3& hit) {
    constexpr float kReach = 12.f;
    std::vector<Entity> cars;
    const Fighter* close = nullptr;
    for (const Fighter& f : g_fighters)
        if (!close || distanceBetween(f.at, hit) < distanceBetween(close->at, hit)) close = &f;
    if (close && ENTITY::DOES_ENTITY_EXIST(close->ped)) nearbyListOf(close->ped, cars, false);
    nearbyListOf(self, cars, false);
    const Vehicle mine = myVehicle();
    std::vector<vhnear::Candidate> all(cars.size());
    for (std::size_t i = 0; i < cars.size(); ++i) {
        const Entity& e = cars[i];
        if (!e.valid() || e == mine || e == g_warLastCar || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e) || ENTITY::IS_ENTITY_DEAD(e)) continue;
        const Vector3 there = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        all[i].metres = distanceBetween(there, hit);
        all[i].usable = distanceBetween(there, at) > 20.f;
    }
    const std::size_t best = vhnear::nearest(all, kReach);
    return best < cars.size() ? cars[best] : Vehicle{};
}
void warShell(const Ped& self, const Vector3& at, ULONGLONG now) {
    const WarShells& s = kWarShells[std::clamp(g_warShells, 0, 4)];
    if (const Vehicle mine = myVehicle(); mine.valid()) g_warLastCar = mine;
    if (!s.to) { g_nextShell = 0; g_salvo.left = 0; return; }
    if (g_salvo.left > 0) {  // the next impact of this salvo
        if (now < g_salvo.next) return;
        --g_salvo.left;
        g_salvo.next = now + 250 + static_cast<ULONGLONG>(rand() % 300);
        Vector3 hit = g_salvo.at;
        if (g_salvo.car) {  // the first impact of some salvos: a car standing there goes up
            g_salvo.car = false;
            if (const Vehicle v = carUnderFire(self, at, hit); v.valid()) {
                VEHICLE::EXPLODE_VEHICLE(v, TRUE, FALSE, Entity{});
                ++g_shellStats.cars;
                ++g_shellStats.impacts;
                return;
            }
        }
        const float turn = static_cast<float>(rand() % 628) / 100.f, out = 3.f + static_cast<float>(rand() % 60) / 10.f;
        hit = vec(hit.x + std::cos(turn) * out, hit.y + std::sin(turn) * out, hit.z);
        if (shellSpared(hit, at)) { ++g_shellStats.spared; return; }
        FIRE::ADD_EXPLOSION(hit, shellTag(), 1.0f, TRUE, FALSE, 0.8f);
        ++g_shellStats.impacts;
        return;
    }
    if (!g_nextShell) { g_nextShell = now + 1500; return; }  // the first salvo soon after the war starts
    if (now < g_nextShell) return;
    g_nextShell = now + static_cast<ULONGLONG>(s.from + rand() % (s.to - s.from));
    Vector3 spot{};
    bool found = false;
    for (int tries = 0; tries < 6 && !found && !g_fighters.empty(); ++tries) {  // where the fighting is
        const Fighter& f = g_fighters[static_cast<std::size_t>(rand()) % g_fighters.size()];
        const float d = distanceBetween(f.at, at);
        if (f.level < 0 || d < 25.f || d > 90.f) continue;
        spot = f.at;
        found = true;
    }
    if (!found) found = warSpot(self, at, 25.f, 80.f, false, &spot);
    if (!found) { ++g_shellStats.noSpot; return; }
    if (shellSpared(spot, at)) { ++g_shellStats.spared; return; }
    g_salvo = {spot, s.salvoMin + rand() % (s.salvoMax - s.salvoMin + 1), now, rand() % 100 < 35};
    if (!g_shellStats.salvos++ ) {
        char b[120];
        snprintf(b, sizeof(b), "VINCO: civil war: a salvo of %d comes down %.0f m away", g_salvo.left, distanceBetween(spot, at));
        logLine(b);
    }
}

// ---- every frame: one scan a second, up to four people
void fightPass(const Ped& self, ULONGLONG now) {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    if (now >= g_nextRiot) {
        g_nextRiot = now + 1000;
        scanFighters(at, now);
        if (g_war) tickTroops(at, now);
        return;  // the scan is enough work for one frame
    }
    int done = 0;
    for (std::size_t n = 0; n < g_fighters.size() && done < 4; ++n) {
        if (g_fighterTurn >= g_fighters.size()) g_fighterTurn = 0;
        Fighter& f = g_fighters[g_fighterTurn++];
        if (now < f.think) continue;
        thinkFighter(f, self, at, now);
        ++done;
    }
    if (!g_war) return;
    g_warFrame += (std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.2f) - g_warFrame) * 0.02f;
    if (INTERIOR::GET_INTERIOR_FROM_ENTITY(self)) return;  // nobody is created into your room
    warShell(self, at, now);
    warReinforce(self, at, now);
}
void tickFighting(const Ped& self, ULONGLONG now) {
    tickPendingTroop();
    if (!(g_war && g_labsEnabled) && !g_riot) return;
    static int s_frame = 0;  // the game stands still (pause menu): so does the fight
    const int frame = MISC::GET_FRAME_COUNT();
    if (frame == s_frame) return;
    s_frame = frame;
    static ULONGLONG s_last = 0;
    if (now - s_last > 1500)  // after a pause nobody counts as idle
        for (Fighter& f : g_fighters) f.busyAt = f.taskedAt = now;
    s_last = now;
    LARGE_INTEGER hz{}, from{}, to{};
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&from);
    fightPass(self, now);
    QueryPerformanceCounter(&to);
    const double ms = 1000.0 * static_cast<double>(to.QuadPart - from.QuadPart) / static_cast<double>(hz.QuadPart);
    FightStats& s = g_fightStats;
    if (!s.next) s.next = now + 20000;
    s.war = g_war;
    ++s.ticks;
    s.sum += ms;
    s.worst = std::max(s.worst, ms);
    if (now >= s.next) logFight(false);
}
void setRiot(bool on) {
    const bool war = g_war;
    if (war || !on) logFight(true);
    stopFighting();
    if (on) g_war = false;
    g_peopleDirty = true;
    notify(!on ? "Riot: over" : std::string("Riot: ") + kRiotLevelNames[std::clamp(g_riotLevel, 0, 3)] + (war ? " (the civil war ended)" : ""));
}
void setWar(bool on) {
    const bool riot = g_riot;
    logFight(true);
    stopFighting();
    g_peopleDirty = true;
    if (on) {
        g_riot = false;
        g_troopsMade = 0;
        g_warFrame = 0.016f;
        notify(std::string("Civil war: troops arrive over the next seconds") + (riot ? " (the riot ended)" : ""));
    } else {
        notify("Civil war: over, " + std::to_string(g_troopsMade) + " troops were created");
    }
}
void riotLevelPicked(int level) {
    g_nextRiot = 0;
    for (Fighter& f : g_fighters) f.think = 0;
    const char* name = kRiotLevelNames[std::clamp(level, 0, 3)];
    if (!g_riot && !g_war) notify(std::string("Intensity: ") + name + " - switch on Riot or Civil war");
    else notify(std::string(g_war ? "Civil war: " : "Riot: ") + (g_war && level == 0 ? "fists count as Armed here" : name));
}
std::string fightState() {
    if (!g_war && !g_riot) return "Nobody is fighting (Riot and Civil war are off)";
    int state = 0, rebels = 0;
    for (const Fighter& f : g_fighters)
        if (f.level >= 0) (f.side == SIDE_STATE ? state : rebels) += 1;
    if (g_riot) return "Riot: " + std::to_string(state + rebels) + " of " + std::to_string(g_fighters.size()) + " people fight";
    return "Civil war: " + std::to_string(state) + " state, " + std::to_string(rebels) + " rebels (" +
           std::to_string(g_troops.size()) + " own troops)";
}
