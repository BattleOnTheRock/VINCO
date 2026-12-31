// People: guns for somebody, up to twenty bodyguards, being ignored by the police or by everyone, throwing people and cars, the
// shockwave, the stomp on landing and the held rating of the two story characters. The rules are in people.rules.h; here is what the
// game is asked and told. Script thread only, for all of it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "people.rules.h"
#include "small.h"  // Answer

namespace vinco::people {

// ---- Fighting (people.cpp) --------------------------------------------------------------------------------------------
// A person that stands and shoots and does not run (kBodyguard). The combat task loads the profile of the model: say it again after every
// one.
void standAndFight(const Ped& ped);
void mayRunAgain(const Ped& ped);  // for somebody who is no bodyguard any more; the rest comes back with the model's profile
void useLongerList(bool on);       // kBodyguardLonger too, from the next standAndFight on. The release test compares a fight with and without
bool longerList();
void fight(const Ped& ped, const Ped& foe);  // the combat task that never thinks of running away
// What the game has made of these settings since, as "43 off" or "number 30"; empty too where they cannot be read.
// The flee setting, the ability and the loss of target are not among them: the game has no function that reads these.
std::vector<std::string> changedSettings(const Ped& ped);
bool isPolice(const Ped& ped);
int passengerSeats(const Vehicle& car);  // the seats are 0 to one less; 8 where the game does not say

// ---- Guns (people.cpp) ------------------------------------------------------------------------------------------------
// Puts the person on the list for a gun of the set; tickArming hands it over. quiet: one of a crowd, only trouble is logged.
void arm(const Ped& ped, int set, bool quiet = false);
void tickArming(uint64_t now);
std::vector<ArmJob>& waiting();

// ---- Being ignored (people.cpp) ---------------------------------------------------------------------------------------
constexpr uint64_t kIgnoreEveryone = 0x76DA47ADCB9CF589ull;  // SET_EVERYONE_IGNORE_PLAYER
constexpr uint64_t kIgnorePolice = 0x3CDC5451252F7504ull;    // SET_POLICE_IGNORE_PLAYER
void ignored(uint64_t native, const Ped& you, bool on);
// Whoever fights you all the same stops. Twice a second while one of the two is on.
void calm(bool policeOnly);

// ---- Bodyguards (people.guards.cpp) -----------------------------------------------------------------------------------
namespace guards {
std::vector<Ped> all();
bool is(const Ped& ped);
Answer hire(const Ped& ped, const Rows& rows);
Answer hireNearest(int count, float radius, const Rows& rows);
void orderNew(int count);  // new security people; tick makes them one by one
int ordered();             // how many of them are still to come
Answer dismissAll();
void dismiss(const Ped& ped);
Answer attack(const Ped& foe);
void applyHealth(const Ped& ped, int row);
void steady(const Ped& ped);  // standAndFight, and never the wish to flee
void tick(const Ped& you, const Rows& rows, uint64_t now);  // each frame
}  // namespace guards

// ---- Throwing (people.throws.cpp) -------------------------------------------------------------------------------------
bool mayBeThrown(const Entity& thing);
// Metres per second. forMod: asked for by a mod (vh.throw); then nobody of the story or of a mission is thrown either, nor a car one of
// them sits in.
bool throwOut(const Entity& thing, Vector3 speed, bool forMod = false);
const char* notThrown(const Entity& thing, bool forMod = false);  // after a no: why, in a word (notThrownWord), or "busy"
void tickThrows(uint64_t now);                      // each frame
Answer shockwave(float radius, float strength);     // amount: how many were thrown
bool tickStomp(bool on, uint64_t now);              // true: you have landed hard, time for a shockwave

// ---- The held rating of the story characters (people.throws.cpp) --------------------------------------------------------
struct StoryPerson {
    const char* name;
    Hash hash = 0;   // 0: not in this save
    int grade = -1;  // 0 to 3, -1 unknown
    int wish = 0;
};
constexpr uint64_t kRatingEvery = 3000;
bool ratingDue(uint64_t now);  // once every three seconds, never while the game loads. A load forgets what was remembered
using ApplyRating = bool (*)(Hash who, int wish);  // of the menu's story page
void holdRating(const StoryPerson (&both)[2], ApplyRating apply, uint64_t now);
void releaseRating();  // the row is off: score and condition as they were before the first change

void startAnew();  // forgets everything, as if the menu had just been loaded. Tests only

}  // namespace vinco::people
