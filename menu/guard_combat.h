// Combat settings of a bodyguard that stands and fights, for game build 1794606036 (1.0.2.1).
// The ids and the on/off lists are from ACDevkit/Kerosene (MIT, src/builds/b1794606036.h and src/bodyguards.cpp),
// which read them from the game's own BehaviourFlags / CombatFloats tables. The GTA V numbers used here before
// (46 always fight, 17 always flee) mean something else in this game: 17 is "can chase the target on foot".
#pragma once
#include <cstdint>

namespace vhguard {

inline constexpr int kAbilityProfessional = 2, kMovementStationary = 0, kRangeVeryFar = 3, kNeverLoseTarget = 1;

inline constexpr int kFlagsOn[] = {
    7,    // AlwaysFight
    23,   // CanFightArmedPedsWhenNotArmed
    38,   // DisableBulletReactions
    42,   // DisableEntryReactions
    43,   // DisableFleeFromCombat
    48,   // DisablePinnedDown
    50,   // DisableReactToBuddyShot
    54,   // DisableSeekDueToLineOfSight
    61,   // DoDrivebys
    75,   // LeaveVehicles
    113,  // UseSweptSphereFriendlyBlockingDetection: holds fire while a friend is in the way
    115,  // UseVehicle
    127,  // CanShootFromBoat
};
inline constexpr int kFlagsOff[] = {
    8,    // AlwaysFlee
    13,   // CanArrest
    15,   // CanBeOverwhelmed: the security models' "more police arrive, so run"
    16,   // CanCharge
    17,   // CanChaseTargetOnFoot
    19,   // CanCommandeerVehicles
    22,   // CanExecuteTarget
    25,   // CanInvestigate
    64,   // FleeIfVehicleDamaged
    65,   // FleeWhilstInVehicle
    76,   // MaintainMinDistanceToTarget
    78,   // OpenCombatWhenDefensiveAreaIsReached
    80,   // PermitChargeBeyondDefensiveArea
    90,   // QuitWhenTargetFleesInteractionFight
    96,   // SwitchToAdvanceIfCantFindCover
    102,  // UseCover
    122,  // FleeIfAnyPassengerDamagedByTarget
    123,  // WaitToFleeUntilSiege
    124,  // WaitToFleeUntilBreach
    144,  // AllowFleeAsAmbientBoatOwner
    145,  // FleeIfAmbientAndInDifferentInteriorThanTarget
    161,  // IntimidatedWhenDisarmed
};
struct CombatFloat { int id; float value; };
inline constexpr CombatFloat kFloats[] = {
    {7, 0.f},         // BulletReactionChance
    {8, 0.f},         // ChanceOfLastManFleeFromCombat (30 % in the guard profiles)
    {12, 0.f},        // DisarmWhenShotChance
    {30, 100.f},      // MaxShootingDistance
    {44, 0.f},        // MinimumDistanceToTarget
    {48, -1.f},       // PinnedDownHeavilySuppressedAmount
    {50, -1.f},       // PinnedDownModeratelySuppressedAmount
    {55, 250.f},      // StartStandAndFireDistance
    {61, 100000.f},   // TriggerChargeTimeFar
    {62, 100000.f},   // TriggerChargeTimeNear
    {69, 0.f},        // StumbleOnShotAtChance
};

// What an armed person gets per weapon set (Weapons > Weapon set): first the main gun, then the one tried when the
// first did not arrive. WEAPONSPEC_*_DEFAULT keys from menu/weaponlist.h. The LOADOUT_CHEAT_* collections used here
// before are in no file of this game (ViceHook docs/MONEY-LOOKS-MOVEMENT.md), so nobody ever got a gun from them.
struct GuardGun { const char* name; uint32_t key; };
inline constexpr GuardGun kGuardGuns[4][2] = {
    {{"Vom Feuer VF5", 0x9B877501}, {"Klose K17 Pistol", 0x5875B5DC}},                       // Basic
    {{"Duke Mustang .357 Revolver", 0x63900E61}, {"Duke 1922 Pistol", 0x63701876}},          // Gunslinger
    {{"Duke 556 Assault Rifle", 0x298D4E30}, {"Fortune & Son Moreland 850", 0xF238661C}},    // Heavy
    {{"Hawk & Little Mediator", 0xE685E32F}, {"Klose K17 Pistol", 0x5875B5DC}},              // Stealth
};
inline constexpr uint32_t kUnarmedKey = 0x5595784F;  // the item key of bare hands in this build

// Security models Kerosene hires (not police: police models never become bodyguards). Spawn key = MurmurHash3 low64.
struct GuardModel { const char* name; uint64_t key; };
inline constexpr GuardModel kGuardModels[] = {
    {"s_m_x_aa_privatesecurityhighend_00", 0x338C29CB996D7D58ull},
    {"s_m_x_aa_privatesecurityhigh_00", 0x416BE529F9324D33ull},
    {"s_f_x_aa_privatesecurityhighend_00", 0x1DB6838691F188B1ull},
    {"s_m_m_aa_bouncerhigh_00", 0xF63449A8E51DB6A3ull},
};

}  // namespace vhguard
