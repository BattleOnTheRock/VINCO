// How a person is made to stand and fight, how it gets its gun, and who leaves you alone. The rules: people.rules.h.
#include "people.h"
#include <cstdio>
#include "../../sdk/vinco/calls.h"
#include "../../sdk/vinco/natives.h"
#include "../host.h"

namespace vinco::people {
namespace {

constexpr uint32_t kCop = nameHash("COP");
constexpr uint64_t kLookAgain = 600;     // after a gun was asked for
constexpr uint64_t kGiveTakes = 2000;    // no longer than this, whatever the hook says
constexpr uint64_t kDrawTakes = 400;
constexpr int kMostRefusals = 3;
constexpr int kCrowdLines = 10;
constexpr uint64_t kCrowdOver = 15000;   // nobody of a crowd waited for a gun this long: who comes now is another crowd

struct State {
    std::vector<ArmJob> guns;
    int crowdLines = 0;
    uint64_t crowdAt = 0;  // when somebody of a crowd waited last
    int readable = 0;  // the combat settings: 0 not tried, 1 yes, -1 no
    bool longer = false;  // kBodyguardLonger as well
};
State& state() {
    static State s;
    return s;
}

bool inVehicle(const Ped& p) { return PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE; }
bool has(const Ped& p, uint32_t gun) { return WEAPON::HAS_PED_GOT_WEAPON(p, gun, 0, FALSE) != FALSE; }
uint32_t inHand(const Ped& p) {
    Out<Hash> gun;
    WEAPON::GET_CURRENT_PED_WEAPON(p, gun.cell(), 0, FALSE);
    return gun.value();
}
void draw(const Ped& p, uint32_t gun) {
    WEAPON::SET_CURRENT_PED_WEAPON(p, gun, TRUE, 0, FALSE, FALSE, 0);
    WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE);
}
std::string gunName(uint32_t key) {
    for (const auto& set : kGuns)
        for (const Gun& g : set)
            if (g.key == key) return g.name;
    char hex[16];
    snprintf(hex, sizeof hex, "0x%08X", key);
    return hex;
}
void told(const ArmJob& j, const std::string& what) {
    if (j.quiet && ++state().crowdLines > kCrowdLines) return;
    host::logLine("VINCO: guns: " + host::personName(j.ped) + ": " + what);
}

// One step of one person. True: it is served, one way or the other.
bool step(ArmJob& j, uint64_t now) {
    if (!host::alivePed(j.ped)) return true;
    if (j.drawn) {
        const bool held = inHand(j.ped) == j.drawn;
        if (!held && !j.again) {  // the hand was not free
            j.again = true, j.dueAt = now + kDrawTakes;
            draw(j.ped, j.drawn);
            return false;
        }
        if (!j.quiet) told(j, gunName(j.drawn) + (held ? " (gun in hand)" : " (not drawn yet)"));
        return true;
    }
    if (j.gun < 2) {
        const Gun& gun = kGuns[std::clamp(j.set, 0, kSets - 1)][j.gun];
        if (has(j.ped, gun.key)) {
            draw(j.ped, j.drawn = gun.key);
            j.dueAt = now + kDrawTakes;
            return false;
        }
        if (!j.asked) {  // handed over to the game, which takes some pictures for it
            j.ticket = giveWeaponStart(j.ped, gun.key);
            j.asked = j.ticket || ++j.refused >= kMostRefusals;  // refused: it has too much to do, or there is no such thing
            j.askedAt = now, j.dueAt = now + kLookAgain;
            return false;
        }
        if (j.ticket) {
            if (asyncState(j.ticket, nullptr) == 1 && now - j.askedAt < kGiveTakes) return j.dueAt = now + 200, false;
            j.ticket = 0;
            if (has(j.ped, gun.key)) return j.dueAt = now, false;  // it came this moment
        }
        ++j.gun, j.asked = false, j.refused = 0, j.dueAt = now;
        return false;
    }
    // Neither came. What it has of its own is better than fists.
    const uint32_t own = WEAPON::GET_BEST_PED_WEAPON(j.ped, FALSE, FALSE);
    if (own && own != kUnarmed && WEAPON::IS_WEAPON_A_GUN(own)) {
        draw(j.ped, own);
        told(j, "the game ignored the set, keeps its own " + gunName(own));
    } else {
        char best[16];
        snprintf(best, sizeof best, "0x%08X", own);
        told(j, std::string("the game ignored the set; unarmed, best weapon ") + best);
    }
    return true;
}

bool flagReads(const Ped& p, int id) { return PED::_GET_PED_COMBAT_ATTRIBUTE(p, id) != FALSE; }
bool stands(const Ped& p, const Setting& s) {  // what the game has now is what was said
    switch (s.what) {
    case Set::flag: return flagReads(p, s.id) == (s.value != 0.f);
    case Set::number: return std::fabs(PED::GET_COMBAT_FLOAT(p, s.id) - s.value) < 0.01f;
    case Set::movement: return PED::GET_PED_COMBAT_MOVEMENT(p) == static_cast<int>(s.value);
    case Set::range: return PED::GET_PED_COMBAT_RANGE(p) == static_cast<int>(s.value);
    case Set::skill: case Set::lostTarget: break;  // the game has no way to ask
    }
    return true;
}
void say(const Ped& p, const Setting& s) {
    const int whole = static_cast<int>(s.value);
    switch (s.what) {
    case Set::skill: PED::SET_PED_COMBAT_ABILITY(p, whole); break;
    case Set::movement: PED::SET_PED_COMBAT_MOVEMENT(p, whole); break;
    case Set::range: PED::SET_PED_COMBAT_RANGE(p, whole); break;
    case Set::lostTarget: PED::SET_PED_TARGET_LOSS_RESPONSE(p, whole); break;
    case Set::flag: PED::SET_PED_COMBAT_ATTRIBUTES(p, s.id, whole ? TRUE : FALSE); break;
    case Set::number: PED::SET_COMBAT_FLOAT(p, s.id, s.value); break;
    }
}
template <class Each>
void everySetting(Each each) {
    for (const Setting& s : kBodyguard) each(s);
    if (state().longer)
        for (const Setting& s : kBodyguardLonger) each(s);
}
// Whether reading works at all: right after they were set, the values have to be there. A switch that is on and a number that is not 0,
// because "off" and 0 are also what a call answers that does nothing; and a switch that is off, against one that always says yes.
constexpr Setting kProofs[] = {turnOn(43), turnOff(8), setTo(30, kRifleReach)};
static_assert(listed(kProofs[0]) && listed(kProofs[1]) && listed(kProofs[2]));
bool readable(const Ped& justSet) {
    int& r = state().readable;
    if (r) return r > 0;
    const bool ok = std::all_of(std::begin(kProofs), std::end(kProofs), [&](const Setting& s) { return stands(justSet, s) && vinco::lastCall == VINCO_CALL_DONE; });
    r = ok ? 1 : -1;
    host::logLine(ok ? "VINCO: combat settings: what was set can be read back" : "VINCO: combat settings: cannot be read back in this game, they are only set");
    if (ok) host::logLine("VINCO: combat settings: flee setting, ability and loss of target are only set: the game has no function that reads them");
    return ok;
}

}  // namespace

// ---- Fighting ---------------------------------------------------------------------------------------------------------
void standAndFight(const Ped& ped) {
    if (!ped.valid()) return;
    everySetting([&](const Setting& s) { say(ped, s); });
    readable(ped);
}
void mayRunAgain(const Ped& ped) {
    if (!ped.valid()) return;
    const auto off = [&](const Setting& s) { if (s.what == Set::flag && s.value != 0.f) say(ped, turnOff(s.id)); };
    for (const Setting& s : kBodyguard) off(s);
    for (const Setting& s : kBodyguardLonger) off(s);  // it may have been on when they were hired
}
void useLongerList(bool on) { state().longer = on; }
bool longerList() { return state().longer; }
void fight(const Ped& ped, const Ped& foe) {
    // The fourth value: 2 is "fight, whatever they carry". With 0 the task first weighs fighting against running, and guards ran.
    TASK::TASK_COMBAT_PED(ped, foe, 0, 2, 0, 0);
}
std::vector<std::string> changedSettings(const Ped& ped) {
    std::vector<std::string> out;
    if (!ped.valid() || state().readable <= 0) return out;
    everySetting([&](const Setting& s) {
        if (stands(ped, s)) return;
        if (s.what == Set::movement) out.push_back("movement");
        else if (s.what == Set::range) out.push_back("range");
        else if (s.what == Set::number) out.push_back("number " + std::to_string(s.id));
        else out.push_back(std::to_string(s.id) + (s.value != 0.f ? " off" : " on"));
    });
    return out;
}
int passengerSeats(const Vehicle& car) {
    const int n = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
    return n > 0 && n <= 32 ? n : 8;
}
bool isPolice(const Ped& ped) { return ped.valid() && PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped) == kCop; }

// ---- Guns -------------------------------------------------------------------------------------------------------------
std::vector<ArmJob>& waiting() { return state().guns; }
void arm(const Ped& ped, int set, bool quiet) { queueForGun(state().guns, ped, set, quiet); }
void tickArming(uint64_t now) {
    State& s = state();
    std::vector<ArmJob>& list = s.guns;
    if (!list.empty() && list.back().quiet) {  // the crowd stands behind the others
        if (now - s.crowdAt > kCrowdOver) s.crowdLines = 0;
        s.crowdAt = now;
    }
    const std::size_t i = nextForGun(list, now);
    if (i >= list.size()) return;
    ArmJob job = list[i];
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
    if (step(job, now)) return;
    // Back into the list behind those of its kind, so that one person does not keep the others waiting.
    auto at = list.end();
    if (!job.quiet) at = std::find_if(list.begin(), list.end(), [](const ArmJob& j) { return j.quiet; });
    list.insert(at, job);
}

// ---- Being ignored ----------------------------------------------------------------------------------------------------
// The lists of the game's natives name an entity for both, but the native they belong to only works with the player's number: both.
void ignored(uint64_t native, const Ped& you, bool on) {
    if (!host::nativeExists(native)) return;
    if (you.valid()) vh::invoke<void>(native, you, on ? TRUE : FALSE);
    vh::invoke<void>(native, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
}
void calm(bool policeOnly) {
    const Ped you = host::me();
    if (!you.valid()) return;
    for (const Ped& p : host::peopleNearby(120.f, 32)) {
        if (guards::is(p) || !PED::IS_PED_IN_COMBAT(p, you)) continue;
        if (policeOnly && !isPolice(p)) continue;
        PED::_CLEAR_PED_COMBAT_TARGETS(p);
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    }
}

namespace guards {
void applyHealth(const Ped& ped, int row) {
    if (!host::alivePed(ped)) return;
    const Health& h = kHealth[std::clamp(row, 0, static_cast<int>(std::size(kHealth)) - 1)];
    ENTITY::SET_ENTITY_MAX_HEALTH(ped, h.points);
    ENTITY::SET_ENTITY_HEALTH(ped, h.points, Entity{}, FALSE, FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(ped, h.invincible ? TRUE : FALSE);
}
void steady(const Ped& ped) {
    if (!ped.valid()) return;
    PED::SET_PED_FLEE_ATTRIBUTES(ped, 0, FALSE);
    standAndFight(ped);
}
}  // namespace guards

void startAnewFighting() { state() = State{}; }

}  // namespace vinco::people
