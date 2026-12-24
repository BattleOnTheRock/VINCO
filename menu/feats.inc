// What the first pages do to you: well again, stars, a throw through the air, an explosion, a high jump and shots with a will of their own.
// Script fiber only. Pulled in by menu.cpp and by tests/keptswitchestest.cpp.
//
// The order of this file follows the moment at which something happens, not the pages:
//   1. asked by others   answers and steps that more than one place below needs; none of them is a row
//   2. once              what a button does when it is pressed, and what a switch says when it is turned
//   3. every frame       what a switch that is on does with each frame; it gets you from its caller (kept_switches.inc)

// ---- 1. Asked by others ------------------------------------------------------------------------------------------------
// The highest level the game may give. Never wanted and Allow six stars both have a say in it, in any order. So the limit is worked out from
// what is on now, here and nowhere else: whoever changes one of the two says it again, and neither can undo the other.
int mostStars() {
    const auto& law = g_wish.law;
    return law.noStars ? 0 : law.sixStars ? 6 : law.topBefore > 0 ? law.topBefore : 5;
}
void limitStars() { PLAYER::SET_MAX_WANTED_LEVEL(mostStars()); }

// What a shot of yours goes at in this very frame; none: you do not shoot, or at nothing in particular.
Entity shotAt(const Ped& p) { return PED::IS_PED_SHOOTING(p) ? aimedAt() : Entity{}; }

// Throws a thing: metres a second along its nose, and metres a second straight up on top of that. What it did before is over; who wants to
// keep a speed gives it as `ahead`. It only sets the speed: the game holds a person who stands on their own feet, so whoever throws a person
// sees to it that they are in the air or have lost their footing (the high jump waits for the jump, the shockwave knocks people over first).
void fling(const Entity& thing, float ahead, float up) {
    if (!thing.valid()) return;
    const Vector3 nose = ENTITY::GET_ENTITY_FORWARD_VECTOR(thing);  // one metre long; it points up on a ramp
    ENTITY::SET_ENTITY_VELOCITY(thing, vec(nose.x * ahead, nose.y * ahead, nose.z * ahead + up));
}

// ---- 2. Once -----------------------------------------------------------------------------------------------------------
constexpr float kCatapultUp = 24.f, kVehicleLeapUp = 9.f;  // m/s: about 30 and 4 metres high

// What belongs to being well. Life has natives of its own and counts in whole points. The others are values the game keeps for a body, by
// their number. Of those only the armour is known by what it does; every one of them is best when it is full.
enum class Well { life = -1, valueZero = 0, armour = 1, valueTwo = 2, valueThree = 3, valueFour = 4, valueFive = 5 };
constexpr Well kAllOfWell[] = {Well::life, Well::valueZero, Well::armour, Well::valueTwo, Well::valueThree, Well::valueFour, Well::valueFive};

// Fills one of them up to its limit, and only up: what is full or fuller is not touched. Without a limit that can be one it stays as it is,
// like the armour of somebody without a vest.
void topUp(const Ped& p, Well what) {
    if (what == Well::life) {
        const int full = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
        if (ENTITY::GET_ENTITY_HEALTH(p) < full) ENTITY::SET_ENTITY_HEALTH(p, full, Entity{}, FALSE, FALSE);
        return;
    }
    constexpr float kNoLimit = 100000.f;  // from here on it is no limit: the game's own are some hundred
    const int number = static_cast<int>(what);
    const float full = PED::VI_GET_PED_VITAL_MAX(p, number);
    if (!(full > 0.f && full < kNoLimit)) return;  // so written that a limit which is no number ends here as well
    if (PED::VI_GET_PED_VITAL(p, number) < full) PED::VI_SET_PED_VITAL(p, full, number);
}
void makeWhole() {
    const Ped p = me();
    if (!p.valid()) return;
    for (const Well what : kAllOfWell) topUp(p, what);
}

// Stars. The natives for them want your person, not the number of the player (release test, 2026-12-22).
void dropStars() {
    if (const Ped p = me(); p.valid()) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
}
// Exactly so many. The game's own function only ever raises the level, so the old stars go first. The new ones show a moment later: whoever
// reads the level right after this still sees another one.
void giveStars(int stars) {
    dropStars();
    if (const Ped p = me(); p.valid() && stars > 0) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(p, stars);
}
// The row Allow six stars. The game caps the wanted score as well, below what the sixth star costs.
void sixStarsTurned(bool on) {
    constexpr int kScoreForSix = 20000;
    limitStars();
    if (on) PLAYER::_SET_MAX_WANTED_LEVEL_2(kScoreForSix);
}

// The row Explosion ahead: the same explosion as large as life, a few steps in front of you.
void blastAhead() {
    constexpr float kMetres = 12.f;
    if (const Ped p = me(); p.valid()) FIRE::ADD_EXPLOSION(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0.f, kMetres, 0.f)), 0, 1.f, TRUE, FALSE, 1.f);
}

// ---- 3. Every frame ----------------------------------------------------------------------------------------------------
void deadlyShot(const Ped& p) {
    if (const Entity target = shotAt(p); target.valid() && ENTITY::IS_ENTITY_A_PED(target)) ENTITY::SET_ENTITY_HEALTH(target, 0, p, FALSE, FALSE);
}
void blastShot(const Ped& p) {
    constexpr int kGrenade = 0;                  // 2 would be the Molotov: only fire
    constexpr float kSize = 1.f, kShake = 0.4f;  // a real one shakes the picture with 1
    if (const Entity target = shotAt(p); target.valid()) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(target, FALSE), kGrenade, kSize, TRUE, FALSE, kShake);
}

// Super jump: over a house, not over the town. A jump gets one push; the next one can only begin when you neither jump nor are in the air.
constexpr float kLeapAhead = 7.f, kLeapUp = 15.f;  // m/s
void tickLeap(const Ped& p) {
    static bool pushed = false;
    if (PED::IS_PED_JUMPING(p)) {
        if (!pushed) fling(p, kLeapAhead, kLeapUp);
        pushed = true;
    } else if (!ENTITY::IS_ENTITY_IN_AIR(p)) {
        pushed = false;
    }
}
