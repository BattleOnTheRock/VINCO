// Auto-drive: the game's own driving tasks take you to the waypoint or just around. Script thread only.
// The decisions are one pure function, next(): what is seen goes in, what is to be done comes out.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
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
                              // ... but only as long as the line cannot be read. Else it is followed to its end (2026-12-28, question 714: 74 m before the
                              // waypoint, with 100 m of the line to go, the game's way to the waypoint itself stood on a crossing for 90 s)
    float lineLast = 20.f;    // m of the line that are left: from here to the place itself
    float lineBeside = 30.f;  // m from the line: a wide street. More: you are not on it
    float pointOn = 30.f;     // m on along the line to the next point, when it is driven point by point ...
    float pointNear = 14.f;   // m: ... and so near to that one the next is given, before it slows down for it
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
    uint32_t standPlace = 8000;  // ms: sent to the place itself, nothing before it, no light, and there is a line: back to that
    uint32_t redLight = 45000;// ms, the first time and only for a style that stops at lights: half of a city's cycle of 60 to 90 s
    uint32_t lightMost = 90000;  // ms at a light the game tells of, a city's whole cycle: they do not count as being stuck. After them it does
    float passed = 40.f;      // m from where it went round something: then it keeps to its own side again
    int tries = 4;            // tasks given again before it gives up: 60 s in all, 93 s with lights
};
constexpr Measures kMeasures;

// The speed (m/s) at which it still stops comfortably `metres` before the goal, never under lastPace.
float paceAt(float metres, const Measures& m = kMeasures);

enum class Task { around, line, place, points };                       // without a goal; along the map's line; to one place; from point to point of that line
// Where you are on the line: metres beside it and to its end, and the points still ahead.
struct OnLine { bool any = false; float off = 0.f, along = 0.f, left = 0.f; int points = 0; };
OnLine onLine(const std::vector<Vector3>& line, const Vector3& car);
Vector3 pointOf(const std::vector<Vector3>& line, float along);        // so many metres from its beginning; beyond its end: the end
enum class End { none, leftWheel, died, noWaypoint, arrived, stuck };
// What stands before a car that stands. Only looked at then.
// nothing within kAheadNear; a car with somebody at the wheel; one with nobody; something at the bumper that is no car
enum class Block { none, waits, empty, thing };
struct Ahead {
    Block what = Block::none;
    float metres = 0.f;                                                // from middle to middle
    int row = 0;                                                       // cars before you in this lane that stand, up to kAheadFar
    bool light = false;                                                // the game says so of your car or of one of the row
    bool queue = false;                                                // somebody sits at the wheel of one that stands in this lane
};
constexpr float kAheadNear = 14.f, kAheadFar = 45.f, kAheadBeside = 2.f, kAheadHigh = 3.f;  // m; two cars bumper to bumper are 5 apart, behind a lorry 9
// Is `other` in your lane before you? Metres from middle to middle; below 0: no.
float inLane(const Vector3& car, float heading, const Vector3& other);
// Half of a car's width and length. The usual ones where the game does not tell: two of them are in each other's way up to 2.2 m beside.
struct Body { float wide = 1.f, along = 2.4f; };
constexpr float kBesideSpare = 0.2f;                                   // m between two cars that pass each other
struct Place { float ahead = 0.f, right = 0.f; };                      // seen from your car, from middle to middle; below 0: behind you, to the left
Place placeOf(const Vector3& car, float heading, const Vector3& other);
// Would you hit it going straight on? By the real widths: on 2026-12-28 the car stood 90 s before a parked van. Metres as above; below 0: no.
float inTheWay(const Vector3& car, float heading, const Body& mine, const Vector3& other, float itsHeading, const Body& its);
// Going back a little, once in a place, when it stands too near to get round what is before it.
constexpr float kBackPace = 1.6f, kBackFar = 4.f, kBackSpare = 1.5f;   // m/s; m; m that must be free behind those
constexpr uint32_t kBackMost = 5000, kBackNoMove = 1500;               // ms; ms without having moved: something holds it
enum class Backing { goesOn, done };
constexpr float kBackAll = 12.f;                                       // m, all in one place: a second time when the curve round it needs more
Backing back(float metres, uint32_t ms, bool free, float far_ = kBackFar);  // metres it has gone back in so many ms, of so many; free: nothing behind it
// Round an empty car by itself (2026-12-28, question 714): the game's driver stood 90 s behind a parked van with a car's width free beside it, 11 m
// away as well as 6.8. So the room beside it is measured, and two places are driven to in a straight line: next to its rear, and behind it.
constexpr float kRoundPace = 3.f, kRoundSpare = 0.4f, kRoundOut = 2.f;  // m/s; m between the two cars; m past it at the second place
constexpr float kRoundCurve = 5.5f;                                    // m, the tightest curve of an ordinary car
constexpr float kRoundTouch = 0.6f, kRoundOff = 0.35f;                 // m before the bumper, and m nearer to it than meant: then it stops
constexpr uint32_t kRoundMost = 20000, kRoundNoMove = 4000;            // ms
// m from where your car stands now: aside, and ahead at both places. least: aside as well, but no more than the car itself asks for.
struct Round { bool can = false; float right = 0.f, first = 0.f, last = 0.f, least = 0.f; };
// P: where it stands, seen from you. ITS: how far it reaches to the sides and ahead as it is turned. can: the curve is no tighter than a car's.
// WIDER: m further aside than it asks for, for something that stands behind it.
constexpr float kRoundStep = 0.5f;
Round roundIt(const Place& p, const Body& mine, const Body& its, bool left, float wider = 0.f);
float curveFor(float aside);                                            // m on in which it comes so far aside, in two curves, one each way
float backFor(const Round& r);                                         // m it must first go back for that; 0: none
Body turnedBody(const Body& b, float turned);                          // how far it reaches when it stands turned by so much
struct Rounding { Round way{}; bool left = true, second = false; uint32_t went = 0, stood = 0; float farthest = 0.f; };
enum class Going { goesOn, second, done, gaveUp };
Going goRound(Rounding& r, const Place& now, uint32_t ms, bool free);  // one look. NOW: from where it began; free: nothing at the bumper
std::string wordsOf(const Ahead& a);                                   // for the log
struct Seen {                                                          // one look
    bool alive = true, atWheel = true;
    uint32_t passed = 0;                                               // ms the world went on since the last look: 0 in a pause
    Vector3 car{};
    float speed = 0.f;                                                 // m/s
    moving::Waypoint waypoint = moving::Waypoint::none;
    Vector3 waypointAt{};                                              // when found
    std::vector<Vector3> line;                                         // the map's line to the waypoint, from about where you are; empty: not readable
    bool road = false;                                                 // a road was asked for and there is one
    Vector3 roadAt{};
    Ahead ahead{};
    bool behindFree = false;                                           // looked at and nothing is there; only asked while it is stuck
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
    int tries = 0;                                                     // how often the task was given again in vain, each time another way
    bool passing = false;                                              // it may take the other side to get round what stands there
    bool backed = false;                                               // it has gone back in this place already

    OnLine on{};                                                       // on the last line that could be read ...
    bool lineThere = false;                                            // ... and it still can be
    Vector3 point{};                                                   // of Task::points

    // What it remembers
    std::vector<Vector3> line;
    int lineGone = 0;
    bool begun = false, hasRoad = false, hasFar = false;
    Vector3 waypoint{}, last{}, anchor{}, farRoad{};                   // farRoad: the last one that is farther than roadBeside from it
    int gone = 0, rounds = 0;
    float mark = 0.f, least = 0.f, driven = 0.f;
    uint32_t stood = 0, atLight = 0;
    Vector3 passFrom{};
};
struct Step {
    End end = End::none;                                               // not none: it is over, nothing else counts
    bool give = false;                                                 // the task has to be given, with pace and style
    bool pace = false;                                                 // only the speed has changed
    bool style = false;                                                // only the flags have changed: past it
    bool back = false;                                                 // go back a little first, then give the task
};
Step next(Drive& d, const Seen& s, const Measures& m = kMeasures);
float paceNow(const Drive& d, const Measures& m = kMeasures);          // what it would drive here: after `chosen` has changed

// ---- Indicators -------------------------------------------------------------------------------------------------------
// Read off the car itself: the driving task does not tell where it will turn. So they come on when the turn begins, not before it.
enum class Turn : uint8_t { none, left, right };
constexpr float kTurnRate = 0.18f, kTurnSlow = 2.f, kTurnFast = 14.f;  // rad/s; m/s: slower is shuffling, faster is a bend of the road
constexpr float kCalmRate = 0.06f;                                    // rad/s: under it the car goes straight on ...
constexpr uint32_t kCalm = 800;                                       // ms: ... and after so long the indicator goes out
float turnRate(float headingNow, float headingBefore, float seconds); // rad/s, over the shorter side; to the left is above 0. 0 when it cannot be said
Turn turning(float headingNow, float headingBefore, float speed, float seconds);
struct Blinking {
    Turn on = Turn::none;
    uint32_t calm = 0;  // ms it has gone straight on
};
Turn blink(Blinking& b, float headingNow, float headingBefore, float speed, uint32_t ms);  // one look; what is lit after it

// ---- Parking at the goal ----------------------------------------------------------------------------------------------
struct RoadPoint {       // a point of the game's roads: the middle, and which way the road leads there
    Vector3 at{};
    float heading = 0.f; // radians
};
constexpr float kParkPace = 3.f, kParkAhead = 12.f, kParkBeside = 2.8f;  // m/s; m ahead of the car; m right of the middle of the road
constexpr int kParkPlaces = 4;             // the first one, and three more when something stands there, each kParkAhead farther on
constexpr uint32_t kParkMost = 15000;      // ms: then it ends where it is, as without parking
constexpr uint32_t kParkFlash = 3000;      // ms of hazard lights when it stands
// Which way the road leads for a car that looks this way; false: the car stands across it (a bend, a crossing) or too far beside it.
bool roadAlong(const RoadPoint& road, const Vector3& car, float carHeading, float* along);
Vector3 parkPlace(const RoadPoint& road, float along, const Vector3& car, int nth);  // nth from 0
bool sameRoad(const RoadPoint& there, float along, const Vector3& place);  // the road at the place still leads that way and has it on its right side
struct Parking {
    bool on = false;
    Vector3 place{};
    uint32_t went = 0;  // ms
};
enum class Parked { goesOn, stands, gaveUp };
Parked park(Parking& p, const Vector3& car, float speed, uint32_t ms);

// ---- Driving ----------------------------------------------------------------------------------------------------------
struct Gear {
    int style = 1;            // 0 careful, 1 normal, 2 hurried, 3 ignore lights
    float mph = 50.f;         // 20 to 100
    bool indicators = false;  // lamps() tells when it turns
    bool park = false;        // at the waypoint it pulls over to the right side of the road
};
Answer start(Way way, const Gear& gear);
void retune(const Gear& gear);  // the rows changed: at once, also under way
Answer stop(const char* why);   // null: without a word
void tick(uint64_t now);        // each tick
Way way();                      // none: off
struct Shown {                  // what a drive knows at its last look, for a row or a display. Calls no natives
    Way way = Way::none;
    float metres = -1.f;        // left to the waypoint or the road by it, on the map; -1: no goal, or not looked yet
    float mph = 0.f;            // what it drives now: less than chosen before the goal
    int tries = 0;              // tasks given again in vain since it last got on: above 0 it is looking for a way round
    bool stands = false;        // then `ahead` counts
    Ahead ahead{};
    bool back = false;          // it is going back a little
    bool round = false;         // it goes round an empty car by itself
};
Shown shown();
const std::string& lastEnd();   // how the last drive ended, in words; "": none has, or it was ended without a word

struct Lamps {                  // what should be lit on the car now. The menu lights it (vhx::driveLamps), unless you have lit something yourself
    Vehicle car{};
    Turn turn = Turn::none;
    bool hazards = false;       // for a moment when it is parked, also when the drive is over
};
Lamps lamps();                  // calls no natives

struct Held {  // a driving task of ours is with you, also when the drive is over and it could not be taken back yet; nobody: none is
    Ped you{};
    Vehicle car{};
};
Held held();                    // calls no natives: for a reload in the middle of it (left_behind.h)
// What the menu before a reload left with you: you get the wheel back as soon as the game goes on and you play. No car: whichever you drive.
void takeOver(const Held& left);

void startAnew();  // for tests

}  // namespace vinco::autodrive
