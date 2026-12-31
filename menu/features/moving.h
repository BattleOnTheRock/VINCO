// Getting about: fast run, running inside buildings, the teleport that waits for the ground, health that comes back by itself.
// Script thread only. Pusher, Healer and the estimate of the ground are pure; the rest calls the game.
#pragma once
#include <cstdint>
#include <string>
#include "../../sdk/vinco/values.h"
#include "small.h"

namespace vinco::moving {

// ---- Pushing somebody who runs ----------------------------------------------------------------------------------------
// On foot the animation moves you: a speed that is set is gone one picture later, and the game's own move rate ends at 1.15. What
// carries is a force in every picture, about 0.8 m/s for each unit.
constexpr float kWalk = 1.6f, kRun = 4.5f, kSprint = 7.f;  // the game's own paces, m/s
constexpr float kMoveRateMost = 1.15f, kPerUnit = 0.8f, kMostForce = 70.f;

struct Runner {              // one look at whoever runs
    float own = 0.f;         // the pace of the animation, m/s; 0: neither walks nor runs
    float wanted = 0.f;      // the speed it is to be
    Vector3 velocity{};      // in the directions of the world, m/s
    Vector3 front{};         // which way the body looks
    bool air = false;
    bool free = true;        // false: ragdoll, swimming, climbing, flying mode ... no business of ours
};
struct Shove {
    float right = 0.f, ahead = 0.f;  // the force in the runner's own directions
    bool slower = false;             // in the air and faster than on the ground: `velocity` is to be set
    Vector3 velocity{};
    bool any() const { return right != 0.f || ahead != 0.f; }
};
class Pusher {
public:
    Shove tick(const Runner& r, uint64_t now, float seconds);
    void forget() { *this = Pusher{}; }  // somebody else runs
private:
    void anew() { running_ = false, base_ = from_ = to_ = fix_ = age_ = 0.f; }
    bool running_ = false, pushed_ = false;
    float base_ = 0.f, from_ = 0.f, to_ = 0.f, age_ = 0.f;  // the first guess and how far it is faded in
    float fix_ = 0.f;                                       // what the measured speed adds to it
    uint64_t lastPush_ = 0;
    float onGround_ = 0.f;  // the speed at the last push
};

struct FootRows {  // what the rows "Fast run", "Run speed" and "Run indoors" say
    bool fast = false;
    float rate = 1.f;
    bool indoors = false;
};
void tickOnFoot(const Ped& you, const FootRows& rows, uint64_t now);  // each tick, also with both rows off
void leaveIndoors();  // gives back what "Run indoors" changed

// ---- Health -----------------------------------------------------------------------------------------------------------
struct Healer {  // twice a second 1/25 of the maximum, from 1.5 s after the last hit on
    // What the health is to be set to, 0: leave it. Tell it what the game made of it with took().
    int tick(const Ped& who, int health, int most, bool dead, uint64_t now);
    void took(int health) { last = health; }
    Ped who{};
    int last = 0;
    uint64_t seen = 0, waitUntil = 0;
};
void regenerate(uint64_t now);  // each tick while its row is on

// ---- Teleport ---------------------------------------------------------------------------------------------------------
// The world loads round you, so you are held above the goal until there is ground, then you are stood on it: on the nearest dry
// ground when the goal lies under water and you did not come afloat. Afterwards you are watched for a moment, in case you fall through.
// STREET: the height of `place` is that of the ground there, and you are to stand on it. The ground the game names is the topmost, so a goal
// within a building ended on its roof (2026-12-28: 16 of 35). Then, or in shallow water, it is the next street, 150 m away at most;
// off a roof without such a street, open ground at the height of the goal.
Answer teleportTo(Vector3 place, const std::string& name, bool tell = true, bool street = false);  // you or your vehicle. waiting: under way
struct Landing { bool street = false, roof = false; };  // of the last one with STREET: taken to a street; on a roof all the same
Landing lastLanding();
Answer teleportToWaypoint();
void tickTeleport(uint64_t now);  // each tick
bool teleportRunning();           // also while you are watched afterwards
void stopTeleport();              // without a word; you are let go where you are
struct Held {
    Entity thing;         // held in place by a teleport; none: nobody is
    bool onward = false;  // high above `goal`, until there is ground
    Vector3 goal;         // height 0: whatever ground there is
};
Held held();  // calls no natives: for a reload in the middle of it (left_behind.h)

enum class Waypoint { none, unreadable, found };
Waypoint waypointPlace(Vector3* out);
bool waterAbove(float x, float y, float ground, float* height);  // the surface, when the ground there lies under water

// Where to hold you, from the heights of the places we know. Pure.
struct GroundGuess {
    float height = 0.f;      // the ground is about here
    float unsure = 1000.f;   // and in 19 of 20 cases no further off than this
    float nearest = 1000.f;  // metres to the nearest known place
    float highest = 0.f;     // the highest of the places round it
};
GroundGuess guessGround(float x, float y, float without = 0.f);  // `without`: leaves out what is known nearer than this, to try the estimate
// Where to try next: heights 0, 1, 2 ... `known`: the goal has a height of its own.
float holdHeight(int number, bool known, float goal, const GroundGuess& guess);

void startAnew();  // for tests

}  // namespace vinco::moving
