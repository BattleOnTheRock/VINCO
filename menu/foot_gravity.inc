// Change gravity for a person on foot (2026-12-22). Included by menu.cpp before tickGravity(); tests/footgravitytest.cpp runs it.
//
// The game's gravity level reaches vehicles and things, but not a person on foot: a fall of 6 m took 1.00 s with and 0.98 s
// without it, and a speed set every frame changed nothing either (test runs of 2026-12-22): the game moves you by the
// animation. What does carry a person along is a force of type 1 every frame (see run.inc). So you are held up by a force that
// is looked for while you fall: as much as it takes to fall no faster than the chosen gravity lets you. It never pushes you
// upwards faster than you already go, and "None" leaves a little, so that you always come down.
#include "foot_fall.h"
// SHARE: how much of normal gravity is wanted. Called every tick while the row is on and you are not in a vehicle.
void tickFootGravity(float share) {
    using Clock = std::chrono::steady_clock;
    static FootFall fall;
    static Entity who;
    static Clock::time_point last{};
    static ULONGLONG nextLine = 0;
    const Ped p = me();
    const bool falls = share < 1.f && p.valid() && !PED::IS_PED_SITTING_IN_ANY_VEHICLE(p) && (ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_FALLING(p)) &&
                       !ENTITY::IS_ENTITY_DEAD(p) && !PED::IS_PED_RAGDOLL(p) && !PED::IS_PED_SWIMMING(p) && !PED::IS_PED_CLIMBING(p) && !PED::IS_PED_VAULTING(p);
    if (!falls) {
        who = {};
        return;
    }
    const Vector3 speed = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, p, FALSE);  // GET_ENTITY_SPEED_VECTOR, axes of the world
    if (!std::isfinite(speed.z)) return;
    const Clock::time_point now = Clock::now();
    const float seconds = std::chrono::duration<float>(now - last).count();
    if (p != who || seconds > 0.25f) {  // a new fall: from here on
        fall = {};
        fall.want = speed.z;
        who = p, last = now;
        return;
    }
    if (!(seconds > 0.f)) return;
    last = now;
    const float force = footFallForce(fall, speed.z, share, seconds);
    if (force > 0.f) ENTITY::APPLY_FORCE_TO_ENTITY(p, 1, vec(0.f, 0.f, force), vec(0.f, 0.f, 0.f), 0, FALSE, TRUE, TRUE, FALSE, TRUE);
    if (GetTickCount64() < nextLine) return;
    nextLine = GetTickCount64() + 1000;
    char b[120];
    snprintf(b, sizeof(b), "VINCO: gravity on foot: speed %.2f m/s, wanted %.2f, force %.2f", speed.z, fall.want, force);
    logLine(b);
}
// tickGravity's part for you while you are in no vehicle. False: you sit in one, and the rest is about that. The game's question "is on foot"
// is not asked: it says no of somebody who only stands, and of one who means to get into a car (both seen 2026-12-22).
bool gravityOnFoot(float share, bool wanted) {
    if (PED::IS_PED_SITTING_IN_ANY_VEHICLE(me())) return false;
    if (wanted) tickFootGravity(share);
    return true;
}
