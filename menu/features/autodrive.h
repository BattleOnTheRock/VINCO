// Auto-drive: the game's own driving tasks take you to the waypoint or just around. Script thread only.
// The decisions are one pure function, next(): what is seen goes in, what is to be done comes out.
#pragma once
#include <cstdint>
#include <string>
#include "../../sdk/vinco/values.h"
#include "moving.h"
#include "small.h"

namespace vinco::autodrive {

// ---- Deciding ---------------------------------------------------------------------------------------------------------
enum class Way { none, waypoint, cruise };  // the numbers are the menu's
// What a style is made of: the bits of the driving flags, as far as they were tried here.
enum Flag : uint32_t {
    kStopForCars = 1,
    kStopForPeople = 2,
    kSwerveRoundCars = 4,
    kRoundParkedCars = 8,
    kRoundPeople = 16,
    kRoundThings = 32,
    kStopAtLights = 128,
    kAgainstTraffic = 512,        // may use the other side to overtake
    kChangeLanes = 0x80000,       // when something stands in this one
    kAlongTheLine = 0x4000000     // the line the map draws to the waypoint
};
constexpr int kStyles = 4;        // careful, normal, hurried, ignores lights: the numbers are saved
uint32_t flagsOf(int style);      // without kAlongTheLine; a number that is no style is the normal one
const char* styleName(int style); // for the log

// The measures of a drive, each with its reason. In one place so that the test can drive with others.
struct Measures {
    // Coming to a stop
    float braking = 2.5f;     // m/s2: what passengers do not mind. An emergency stop has 7 or more
    float reaction = 1.f;     // s from the wish to slow down to the slowing: a look (0.25), the unsent rest of a pace step (0.8)
    float lastPace = 4.f;     // m/s, a car park's pace: from here it stands within 4 m. It has it a second before it is "there"
    float paceStep = 2.f;     // m/s: a smaller change is not worth a call; about 20 calls from 100 mph down to the last pace
    // Having arrived
    float roadHalf = 10.f;    // m: half of a four-lane street (7) and half a car (2.5), rounded up
    float roll = 0.5f;        // s: two looks of rolling on, so that a faster car is "there" earlier and is not let past the goal ...
    float rollMost = 10.f;    // m: ... but not more than this
    float stopShort = 6.f;    // m, for the game's own task: less than roadHalf, or it would stand just outside of "there"
    // The line and the place
    float block = 75.f;       // m, one side of a block: the line may end anywhere within one of the waypoint
    float nearer = 20.f;      // m that count as "came nearer": more than a change of lanes or a bend gives by chance
    float detour = 600.f;     // m driven without coming nearer: once round a block and the way back into it ...
    float detourShare = 0.5f; // ... or half of what is left, for bridges and motorways: they lead away first ...
    float detourMost = 1500.f;// m: ... but not for ever: that is over a minute at 50 mph
    float roadBeside = 120.f; // m: a road farther from the waypoint may only be the nearest one that is loaded. It counts when the answer stays the same ...
    float roadLoaded = 500.f; // m: ... and the car is this near to it and to the waypoint, or was sent to the waypoint already: then no road goes nearer
    float betterRoad = 10.f;  // m nearer to the waypoint, or a road that is known already stays: no new task for nothing
    float newGoal = 30.f;     // m the waypoint must have moved: less leads to the same street
    float jump = 150.f;       // m between two looks: no driving, you were moved. 100 mph gives 11, or 45 in a second that hung
    int noWaypoint = 3;       // looks in a row without a waypoint, 0.75 s of a world that goes on: the map drops it for a moment while it is changed
    // Being stuck
    float free = 8.f;         // m, two lengths of a car: less is shuffling to and fro, or wheels that turn on the spot
    uint32_t stand = 12000;   // ms: turning round in three moves, or letting people cross, keeps a car on the spot for about 10 s
    uint32_t redLight = 45000;// ms, the first time and only for a style that stops at lights: half of a city's cycle of 60 to 90 s
    int tries = 4;            // tasks given again before it gives up: 60 s in all, 93 s with lights
};
constexpr Measures kMeasures;

// The speed (m/s) at which it still stops comfortably `metres` before the goal, never under lastPace.
float paceAt(float metres, const Measures& m = kMeasures);

enum class Task { around, line, place };                               // without a goal; along the map's line; to one place
enum class End { none, leftWheel, died, noWaypoint, arrived, stuck };
struct Seen {                                                          // one look
    bool alive = true, atWheel = true;
    uint32_t passed = 0;                                               // ms the world went on since the last look: 0 in a pause
    Vector3 car{};
    float speed = 0.f;                                                 // m/s
    moving::Waypoint waypoint = moving::Waypoint::none;
    Vector3 waypointAt{};                                              // when found
    bool road = false;                                                 // a road was asked for and there is one
    Vector3 roadAt{};
};
struct Drive {                                                         // one drive; way, style and chosen are given
    Way way = Way::waypoint;
    int style = 1;
    float chosen = 22.f;                                               // m/s
    // What is to be done now
    Task task = Task::around;
    Vector3 goal{};                                                    // of Task::place, and what `metres` is measured to
    float pace = 0.f;                                                  // m/s
    float metres = 0.f;                                                // to the goal or the waypoint, the nearer one, on the map
    int tries = 0;                                                     // how often the task was given again in vain

    // What it remembers
    bool begun = false, hasRoad = false, hasFar = false;
    Vector3 waypoint{}, last{}, anchor{}, farRoad{};                   // farRoad: the last one that is farther than roadBeside from it
    int gone = 0, rounds = 0;
    float mark = 0.f, least = 0.f, driven = 0.f;
    uint32_t stood = 0;
};
struct Step {
    End end = End::none;                                               // not none: it is over, nothing else counts
    bool give = false;                                                 // the task has to be given, with pace and style
    bool pace = false;                                                 // only the speed has changed
};
Step next(Drive& d, const Seen& s, const Measures& m = kMeasures);
float paceNow(const Drive& d, const Measures& m = kMeasures);          // what it would drive here: after `chosen` has changed

// ---- Driving ----------------------------------------------------------------------------------------------------------
struct Gear {
    int style = 1;     // 0 careful, 1 normal, 2 hurried, 3 ignore lights
    float mph = 50.f;  // 20 to 100
};
Answer start(Way way, const Gear& gear);
void retune(const Gear& gear);  // the rows changed: at once, also under way
Answer stop(const char* why);   // null: without a word
void tick(uint64_t now);        // each tick
Way way();                      // none: off

struct Held {  // a driving task of ours is with you, also when the drive is over and it could not be taken back yet; nobody: none is
    Ped you{};
    Vehicle car{};
};
Held held();                    // calls no natives: for a reload in the middle of it (left_behind.h)
// What the menu before a reload left with you: you get the wheel back as soon as the game goes on and you play. No car: whichever you drive.
void takeOver(const Held& left);

void startAnew();  // for tests

}  // namespace vinco::autodrive
