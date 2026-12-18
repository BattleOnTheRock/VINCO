// Bodyguards and armed people. Included by menu.cpp after the People helpers.
//
// Rework of 2026-12-16 after two in-game reports (guards ran from the police, guards had no guns). Combat ids, the
// order of the steps and the fight rules follow ACDevkit/Kerosene's bodyguards (MIT): no law role, your side kept as
// the default side too, never-flee combat settings re-applied after each combat task, one combat task per target, no
// clearing of tasks under fire. Arming one person at a time through the game's item give follows Riptide (MIT).

void logGuard(const std::string& text) { logLine(("ViceMenu: guards: " + text).c_str()); }

// ---- arming: a queue, one step per tick, with a read-back in the log
struct ArmJob { Ped ped; int set = 0, gun = 0; bool asked = false, quiet = false; ULONGLONG due = 0; };  // quiet: only failures are logged
std::vector<ArmJob> g_armJobs;
bool giveWeaponSoon(const Ped& p, uint32_t key);  // upstream_features.inc: ViceHook's giveWeaponStart export, does not wait

bool armedWith(const Ped& p, uint32_t key) { return WEAPON::HAS_PED_GOT_WEAPON(p, key, 0, FALSE) != FALSE; }
void queueArm(const Ped& p, int set, bool quiet = false) {
    if (!alivePed(p)) return;
    for (const ArmJob& j : g_armJobs)
        if (j.ped == p) return;
    if (g_armJobs.size() >= 96) return;
    ArmJob job;
    job.ped = p;
    job.set = std::clamp(set, 0, 3);
    job.quiet = quiet;
    if (quiet) g_armJobs.push_back(job);
    else g_armJobs.insert(g_armJobs.begin(), job);  // your bodyguards before a crowd
}
void drawGun(const Ped& p, uint32_t key) {
    WEAPON::SET_CURRENT_PED_WEAPON(p, key, TRUE, 0, FALSE, FALSE, 0);
    WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE);
}
void tickArm(ULONGLONG now) {
    // While one person waits for the read-back the next one is served: a crowd is armed in seconds, not minutes.
    std::size_t at = 0;
    while (at < g_armJobs.size() && now < g_armJobs[at].due) ++at;
    if (at >= g_armJobs.size()) return;
    ArmJob& j = g_armJobs[at];
    const auto finish = [at] { g_armJobs.erase(g_armJobs.begin() + static_cast<std::ptrdiff_t>(at)); };
    if (!alivePed(j.ped)) return finish();
    const vhguard::GuardGun& gun = vhguard::kGuardGuns[j.set][j.gun];
    if (armedWith(j.ped, gun.key)) {
        drawGun(j.ped, gun.key);
        if (!j.quiet) logGuard(personName(j.ped) + " carries " + gun.name + (WEAPON::IS_PED_ARMED(j.ped, 4) ? " (gun in hand)" : " (not drawn yet)"));
        return finish();
    }
    if (!j.asked) {
        j.asked = true;
        j.due = now + 600;  // the give lands a few frames later
        const Ped p = j.ped;
        giveWeaponSoon(p, gun.key);
        return;
    }
    if (j.gun == 0) {
        j.gun = 1, j.asked = false;
        return;
    }
    // Neither arrived. Someone who came with a gun of their own (a guard, a gang member) keeps it.
    const Hash own = WEAPON::GET_BEST_PED_WEAPON(j.ped, FALSE, FALSE);
    const bool hasOwn = WEAPON::IS_PED_ARMED(j.ped, 4) || (own && own != vhguard::kUnarmedKey);
    if (hasOwn && own) drawGun(j.ped, own);
    static int s_quietFailures = 0;
    if (j.quiet && ++s_quietFailures > 10) return finish();
    char b[120];
    snprintf(b, sizeof(b), ": the game gave neither gun of set %s; %s 0x%08X", kLoadoutNames[j.set],
             hasOwn ? "keeps its own" : "unarmed, best weapon", own);
    logGuard(personName(j.ped) + b);
    finish();
}
void peopleGiveWeapons(const Ped& p) { queueArm(p, g_loadout); }

// ---- the guards
constexpr std::size_t kMaxGuards = 20;  // 7 until 2026-12-16
constexpr int kGroupGuards = 7;         // the game's own player group has room for seven; the others follow by task
bool g_guardsStand = true;
int g_guardHealth = 1;  // kGuardHealthNames
const char* kGuardHealthNames[] = {"Normal", "Tough (2x)", "Tank (4x)", "Invincible"};

struct GuardInfo {
    Ped ped, target;
    ULONGLONG taskedAt = 0, turnsSince = 0, fleeLogged = 0;
    bool following = false, regrouping = false, inGroup = false;
    int turns = 0;
};
struct GuardFoe { Ped ped; ULONGLONG seen = 0; bool ordered = false; };
std::vector<GuardInfo> g_guardInfo;
std::vector<GuardFoe> g_guardFoes;
ULONGLONG g_nextGuardUpkeep = 0;
int g_guardsToHire = 0, g_guardModelNext = 0;

GuardInfo& guardInfo(const Ped& p) {
    for (GuardInfo& i : g_guardInfo)
        if (i.ped == p) return i;
    GuardInfo info;
    info.ped = p;
    g_guardInfo.push_back(info);
    return g_guardInfo.back();
}
bool policePed(const Ped& p) {
    static const Hash cop = joaat("COP");
    return PED::GET_PED_RELATIONSHIP_GROUP_HASH(p) == cop || PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p) == cop;
}
// Never flee, never take cover, shoot from where they stand.
void guardCombatStyle(const Ped& g) {
    PED::SET_PED_COMBAT_ABILITY(g, vhguard::kAbilityProfessional);
    PED::SET_PED_COMBAT_MOVEMENT(g, vhguard::kMovementStationary);
    PED::SET_PED_COMBAT_RANGE(g, vhguard::kRangeVeryFar);
    PED::SET_PED_TARGET_LOSS_RESPONSE(g, vhguard::kNeverLoseTarget);
    for (const int f : vhguard::kFlagsOn) PED::SET_PED_COMBAT_ATTRIBUTES(g, f, TRUE);
    for (const int f : vhguard::kFlagsOff) PED::SET_PED_COMBAT_ATTRIBUTES(g, f, FALSE);
    for (const auto& f : vhguard::kFloats) PED::SET_COMBAT_FLOAT(g, f.id, f.value);
}
void guardHoldGround(const Ped& g) {
    if (!alivePed(g)) return;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g, TRUE);
    PED::SET_PED_KEEP_TASK(g, TRUE);
    PED::SET_PED_ACCURACY(g, 100);
    PED::SET_PED_SHOOT_RATE(g, 400);
    PED::SET_RAGDOLL_BLOCKING_FLAGS(g, 1 | 16);  // bullet impacts, bumps
    PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(g, 1);
    if (g_guardsStand) {
        PED::SET_PED_FLEE_ATTRIBUTES(g, 0, FALSE);
        guardCombatStyle(g);
    }
}
// Yours, not the game's: no law role from the model, your side (also as the side the game puts them back to), and
// nobody on your side can hurt them. Game scripts reset people now and then, so this is repeated.
void guardMakeOurs(const Ped& g, Hash side) {
    LAW::_SET_PED_LAW_BEHAVIOUR(g, 0);
    if (!side) return;
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(g, side);
    PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(g, side);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(g, FALSE, side);
}
void guardJoinGroup(const Ped& g, const Ped& self) {
    int members = 0;
    for (const GuardInfo& i : g_guardInfo) members += i.inGroup && !(i.ped == g) ? 1 : 0;
    if (members >= kGroupGuards) return;
    const Entity group = PED::GET_PED_GROUP_INDEX(self);  // the game takes it away during a wanted chase
    if (!group.valid()) return;
    PED::SET_PED_AS_GROUP_MEMBER(g, group);
    PED::SET_PED_CAN_TELEPORT_TO_GROUP_LEADER(g, group, FALSE);  // its own catch-up looks like a respawn
    guardInfo(g).inGroup = true;
}
void guardApplyHealth(const Ped& g) {
    const int health[] = {200, 400, 800, 800};
    const int v = health[std::clamp(g_guardHealth, 0, 3)];
    const bool god = g_guardHealth == 3;
    ENTITY::SET_ENTITY_MAX_HEALTH(g, v);
    ENTITY::SET_ENTITY_HEALTH(g, v, Entity{}, FALSE, FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(g, god ? TRUE : FALSE);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(g, god ? FALSE : TRUE);
}
bool recruitGuard(const Ped& p, bool quiet = false) {
    if (!alivePed(p) || isGuard(p) || PED::IS_PED_A_PLAYER(p)) return false;
    if (policePed(p)) {  // the game never lets a police model fight police, whatever its group or flags
        if (!quiet) notify("Police can't be bodyguards in this game");
        return false;
    }
    if (g_guards.size() >= kMaxGuards) {
        if (!quiet) notify("Bodyguards: " + std::to_string(kMaxGuards) + " is the most");
        return false;
    }
    const Ped self = me();
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    guardMakeOurs(p, PED::GET_PED_RELATIONSHIP_GROUP_HASH(self));
    guardJoinGroup(p, self);
    guardHoldGround(p);
    guardApplyHealth(p);
    // Recruited out of a scare they are already running: drop that task at once, then hand out the gun.
    if (!PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
    g_guards.push_back(p);
    g_guardFoes.erase(std::remove_if(g_guardFoes.begin(), g_guardFoes.end(), [&](const GuardFoe& f) { return f.ped == p; }),
                      g_guardFoes.end());
    const bool grouped = guardInfo(p).inGroup;
    queueArm(p, g_loadout);
    logGuard("recruited " + personName(p) + (grouped ? " (in your group)" : " (no player group, follows by task)"));
    return true;
}
void releaseGuard(const Ped& g) {
    if (!ENTITY::DOES_ENTITY_EXIST(g)) return;
    PED::REMOVE_PED_FROM_GROUP(g);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g, FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(g, FALSE);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(g, TRUE);
    TASK::CLEAR_PED_TASKS(g, FALSE, FALSE);
    TASK::TASK_WANDER_STANDARD(g, 10.f, 10);
    Entity ref = g;
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
}
void dismissGuards() {
    const std::size_t n = g_guards.size();
    for (const Ped& g : g_guards) releaseGuard(g);
    g_guards.clear();
    g_guardInfo.clear();
    g_guardFoes.clear();
    g_guardsToHire = 0;
    notify("Bodyguards dismissed: " + std::to_string(n));
    g_peopleDirty = true;
}
void markFoe(const Ped& p, ULONGLONG now, bool ordered) {
    for (GuardFoe& f : g_guardFoes)
        if (f.ped == p) {
            f.seen = now;
            f.ordered = f.ordered || ordered;
            return;
        }
    if (g_guardFoes.size() < 40) g_guardFoes.push_back({p, now, ordered});
}
void guardsAttack(const Ped& target) {
    if (!alivePed(target) || isGuard(target)) return;
    markFoe(target, GetTickCount64(), true);
    g_nextGuardTick = 0;
}
void guardFight(GuardInfo& i, const Ped& target, ULONGLONG now) {
    i.target = target;
    i.taskedAt = now;
    i.following = i.regrouping = false;
    TASK::TASK_COMBAT_PED(i.ped, target, 0, 0, 0, 0);
    if (g_guardsStand) guardCombatStyle(i.ped);  // the task loads the model's own (fleeing) profile: put ours back
}
Vector3 guardSlot(int slot) {  // x right, y forward of you, metres
    const float at[7][2] = {{-1.4f, -1.2f}, {1.4f, -1.2f}, {-2.4f, -2.6f}, {2.4f, -2.6f}, {0.f, -3.f}, {-3.4f, -0.2f}, {3.4f, -0.2f}};
    if (slot < 7) return vec(at[std::max(slot, 0)][0], at[std::max(slot, 0)][1], 0.f);
    // From the eighth on: rows of five behind the first seven.
    const int row = (slot - 7) / 5, column = (slot - 7) % 5;
    return vec((static_cast<float>(column) - 2.f) * 1.5f, -4.4f - 1.5f * static_cast<float>(row), 0.f);
}
void guardFollow(GuardInfo& i, const Ped& self, int slot, float pace, ULONGLONG now) {
    TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(i.ped, self, guardSlot(slot), pace, -1, 0.75f, TRUE, FALSE, FALSE, FALSE, FALSE);
    i.taskedAt = now;
}

// Who the guards fight: anyone in combat with you or a guard, anyone who hurt a guard, anyone shooting nearby who is
// not on your side, and the person you are shooting at.
void guardsFindFoes(const Ped& self, ULONGLONG now) {
    const Hash side = PED::GET_PED_RELATIONSHIP_GROUP_HASH(self);
    if (g_guardsDefend) {
        if (PED::IS_PED_SHOOTING(self)) {
            Entity target;
            if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) &&
                alivePed(target) && !isGuard(target) && target != otherCharacter())
                markFoe(target, now, false);
        }
        std::vector<Ped> hurt;
        for (const Ped& g : g_guards)
            if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(g)) hurt.push_back(g);
        for (const Ped& p : peopleNearby(70.f, 24)) {
            if (isGuard(p)) continue;
            bool hostile = PED::IS_PED_IN_COMBAT(p, self) != FALSE;
            for (std::size_t i = 0; i < hurt.size() && !hostile; ++i)
                hostile = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(hurt[i], p, TRUE, FALSE) != FALSE;
            if (!hostile && PED::GET_PED_RELATIONSHIP_GROUP_HASH(p) != side) {
                hostile = PED::IS_PED_SHOOTING(p) != FALSE;
                for (std::size_t i = 0; i < g_guards.size() && !hostile; ++i) hostile = PED::IS_PED_IN_COMBAT(p, g_guards[i]) != FALSE;
            }
            if (hostile) markFoe(p, now, false);
        }
        for (const Ped& g : hurt) ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(g);
    }
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    g_guardFoes.erase(std::remove_if(g_guardFoes.begin(), g_guardFoes.end(), [&](const GuardFoe& f) {
        if (!alivePed(f.ped) || isGuard(f.ped)) return true;
        if (f.ordered) return false;
        return now - f.seen > 8000 || distanceBetween(ENTITY::GET_ENTITY_COORDS(f.ped, FALSE), at) > 105.f;
    }), g_guardFoes.end());
}

void tickGuards(const Ped& self, ULONGLONG now) {
    if (g_guardsToHire > 0 && now >= g_nextGuardTick) {  // one per tick: creating a person waits for its model
        --g_guardsToHire;
        const auto& m = vhguard::kGuardModels[static_cast<std::size_t>(g_guardModelNext++) % std::size(vhguard::kGuardModels)];
        const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(self, guardSlot(static_cast<int>(g_guards.size())));
        Ped p{};
        if (g_guards.size() >= kMaxGuards) g_guardsToHire = 0;
        else if (spawnPed(m.key, at, ENTITY::GET_ENTITY_HEADING(self), &p) && p.valid()) {
            ENTITY::SET_ENTITY_VISIBLE(p, TRUE);  // the game creates people hidden
            if (!recruitGuard(p, true)) deletePerson(p);
        } else {
            g_guardsToHire = 0;
            notify(std::string("Bodyguards: the game did not create ") + m.name);
        }
        g_peopleDirty = true;
        return;
    }
    if (g_guards.empty() || now < g_nextGuardTick) return;
    const std::size_t before = g_guards.size();
    g_guards.erase(std::remove_if(g_guards.begin(), g_guards.end(), [](const Ped& g) { return !alivePed(g); }), g_guards.end());
    g_guardInfo.erase(std::remove_if(g_guardInfo.begin(), g_guardInfo.end(), [](const GuardInfo& i) { return !isGuard(i.ped); }),
                      g_guardInfo.end());
    if (g_guards.size() != before) {
        g_peopleDirty = true;
        notify("Bodyguard down, " + std::to_string(g_guards.size()) + " left");
    }
    guardsFindFoes(self, now);
    const bool fighting = !g_guardFoes.empty();
    g_nextGuardTick = now + (fighting ? 500 : 1000);

    const Vehicle car = myVehicle();
    const Vector3 here = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    const bool upkeep = now >= g_nextGuardUpkeep;
    if (upkeep) g_nextGuardUpkeep = now + 2000;
    const Hash side = upkeep ? PED::GET_PED_RELATIONSHIP_GROUP_HASH(self) : 0;

    std::sort(g_guardFoes.begin(), g_guardFoes.end(), [](const GuardFoe& a, const GuardFoe& b) { return a.ordered > b.ordered; });
    std::vector<Ped> taken, leaving;
    int slot = -1;
    const std::vector<Ped> guards = g_guards;
    for (const Ped& g : guards) {
        ++slot;
        GuardInfo& i = guardInfo(g);
        const Vehicle ride = PED::GET_VEHICLE_PED_IS_USING(g, FALSE);
        const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(g, FALSE), here);
        if (upkeep) {
            guardMakeOurs(g, side);
            if (!fighting) guardHoldGround(g);  // resetting the style in a firefight restarts the aiming
            if (fighting)
                for (const GuardFoe& f : g_guardFoes) PED::REGISTER_TARGET(g, f.ped, TRUE);
        }
        // The game turned a guard on you (police nearby, a stray hit): back to your side; the third time in 30 s it goes.
        if (PED::IS_PED_IN_COMBAT(g, self)) {
            if (now - i.turnsSince > 30000) i.turnsSince = now, i.turns = 0;
            if (++i.turns >= 3) {
                logGuard(personName(g) + " kept turning on you: sent away");
                notify("A bodyguard kept turning on you: sent away");
                leaving.push_back(g);
                continue;
            }
            logGuard(personName(g) + " turned on you: put back on your side");
            TASK::CLEAR_PED_TASKS(g, FALSE, FALSE);
            PED::_REMOVE_TARGET(g, self);
            guardMakeOurs(g, PED::GET_PED_RELATIONSHIP_GROUP_HASH(self));
            guardHoldGround(g);
            i.target = Ped{};
            i.following = i.regrouping = false;
            continue;
        }
        if (PED::IS_PED_FLEEING(g) && now - i.fleeLogged > 5000) {
            i.fleeLogged = now;
            logGuard(personName(g) + " was fleeing (" + std::to_string(g_guardFoes.size()) + " foes): order renewed");
            if (!ride.valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(g, FALSE, FALSE);
            guardHoldGround(g);
            i.target = Ped{};
            i.following = false;
        }

        // Riding along. While the car moves they stay in it (a combat task makes them get out); they shoot from it.
        if (g_guardsRide && car.valid() && !ride.valid() && d < 60.f) {
            for (int seat = 0; seat < 8; ++seat)
                if (VEHICLE::IS_VEHICLE_SEAT_FREE(car, seat)) { PED::SET_PED_INTO_VEHICLE(g, car, seat); break; }
            i.following = false;
            continue;
        }
        if (!car.valid() && ride.valid()) {
            TASK::TASK_LEAVE_ANY_VEHICLE(g, 0, 0);
            i.following = false;
            continue;
        }
        if (car.valid() && ride == car && ENTITY::GET_ENTITY_SPEED(car) > 3.f) continue;

        if (fighting) {
            if (i.inGroup) {  // the group's follow task cancels combat
                PED::REMOVE_PED_FROM_GROUP(g);
                i.inGroup = false;
            }
            PED::REMOVE_PED_DEFENSIVE_AREA(g, FALSE);
            // You moved off: run back to you, then fight from there.
            if (!i.regrouping && !ride.valid() && d > 14.f && now - i.taskedAt > 1500) {
                guardFollow(i, self, slot, 3.f, now);
                i.regrouping = true;
                i.target = Ped{};
                continue;
            }
            if (i.regrouping && d > 5.f && now - i.taskedAt < 6000) continue;
            i.regrouping = false;
            // One target each while there are enough; kept until it is down.
            const auto isTaken = [&](const Ped& p) { return std::find(taken.begin(), taken.end(), p) != taken.end(); };
            Ped best;
            for (const GuardFoe& f : g_guardFoes)
                if (f.ped == i.target && (f.ordered || !isTaken(f.ped))) best = f.ped;
            for (const GuardFoe& f : g_guardFoes)
                if (!best.valid() && (f.ordered || !isTaken(f.ped))) best = f.ped;
            if (!best.valid()) best = g_guardFoes[static_cast<std::size_t>(slot) % g_guardFoes.size()].ped;
            taken.push_back(best);
            const bool quiet = now - i.taskedAt >= 6000 && !PED::IS_PED_SHOOTING(g) && !PED::IS_PED_IN_COMBAT(g, best);
            if (i.target != best || quiet) guardFight(i, best, now);
            continue;
        }
        if (i.target.valid()) {  // the fight is over
            i.target = Ped{};
            i.following = i.regrouping = false;
        }
        if (upkeep && !i.inGroup) guardJoinGroup(g, self);
        if (!g_guardsFollow || car.valid()) { i.following = false; continue; }
        if (d > 40.f && !ENTITY::IS_ENTITY_IN_AIR(self)) {
            placeAt(g, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(self, guardSlot(slot)));
            i.following = false;
            continue;
        }
        // One follow task, renewed only when it stalled: a new one every second made them stutter.
        const bool stalled = d > 5.f && ENTITY::GET_ENTITY_SPEED(g) < 0.4f && now - i.taskedAt > 1500;
        if (!i.following || stalled) {
            guardFollow(i, self, slot, 3.f, now);
            i.following = true;
        }
    }
    for (const Ped& g : leaving) {
        releaseGuard(g);
        g_guards.erase(std::remove(g_guards.begin(), g_guards.end(), g), g_guards.end());
        g_peopleDirty = true;
    }
}

int guardCountChoice() {
    const int want[] = {1, 2, 3, 5, 7, 10, 15, 20};
    return want[std::clamp(g_guardCount, 0, 7)];
}
void recruitNearest() {
    int added = 0, police = 0, animals = 0;
    for (const Ped& p : peopleNearby(std::max(30.f, kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)]), 48)) {
        if (added >= guardCountChoice() || g_guards.size() >= kMaxGuards) break;
        if (isGuard(p)) continue;
        if (!PED::IS_PED_HUMAN(p)) { ++animals; continue; }
        if (policePed(p)) { ++police; continue; }
        if (recruitGuard(p, true)) ++added;
    }
    std::string text = "Recruited " + std::to_string(added) + " bodyguard(s)";
    if (g_guards.size() >= kMaxGuards) text += ", " + std::to_string(kMaxGuards) + " is the most";
    else if (!added) text = police ? "Only police nearby (" + std::to_string(police) + "): police can't be bodyguards - use Hire security guards"
                                   : "Nobody nearby to recruit - use Hire security guards";
    notify(text);
    g_peopleDirty = true;
}

// With Police / Everyone ignores you on: whoever is fighting you anyway is told to stop (twice a second).
void calmFighters(bool policeOnly) {
    const Ped self = me();
    if (!self.valid()) return;
    int n = 0;
    for (const Ped& p : peopleNearby(120.f, 32)) {
        if (isGuard(p) || !PED::IS_PED_IN_COMBAT(p, self) || (policeOnly && !policePed(p))) continue;
        PED::_REMOVE_TARGET(p, self);
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        ++n;
    }
    static bool logged = false;
    if (n && !logged) logged = true, logLine("ViceMenu: ignore you: someone fighting you was told to stop (logged once a session)");
}
