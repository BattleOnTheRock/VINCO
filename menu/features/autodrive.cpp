#include "autodrive.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <utility>
#include <vector>
#include "../../sdk/vinco/invoke.h"
#include "../host.h"
#include "viewing.h"

namespace vinco::autodrive {

// ---- The styles -------------------------------------------------------------------------------------------------------
namespace {

// Everybody: stops for whoever stands in the way, steers round what stands beside it, and changes lanes round what blocks this one;
// without the last a parked lorry would end every drive.
constexpr uint32_t kDecent = kStopForCars | kStopForPeople | kRoundParkedCars | kRoundPeople | kRoundThings | kChangeLanes;
// Left out on purpose: 1024 is driving in reverse, not only out of a corner as far as is known; 256, 2097152 and 4194304 leave the road,
// into water as well; 262144 takes back lanes no style asks for; 64 is about a player on foot; 0x20000000 would fight the map's line.
constexpr struct { const char* name; uint32_t flags; } kStyle[kStyles] = {
    {"careful", kDecent | kStopAtLights},                          // waits behind a slow car, too
    {"normal", kDecent | kStopAtLights | kSwerveRoundCars},        // goes round slow cars on its own side
    {"hurried", kDecent | kSwerveRoundCars | kAgainstTraffic},     // overtakes on the other side as well, no waiting at lights
    {"ignores lights", kDecent | kSwerveRoundCars},                // normal but for the lights: stays on its own side
};
int styleOf(int style) { return style >= 0 && style < kStyles ? style : 1; }

float between(const Vector3& a, const Vector3& b) { return onTheMap(a.x - b.x, a.y - b.y); }
constexpr float kPi = 3.14159265f;
// For the few metres round an empty car, watched in every look: the straight line instead of the roads (the probe of the mods drives with it).
// Not stopping for cars, because it is just that which keeps the game's driver there; for people it stops.
constexpr uint32_t kStraight = 0x1000000, kRoundFlags = kStopForPeople | kStraight;
bool usable(const Vector3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

}  // namespace

uint32_t flagsOf(int style) { return kStyle[styleOf(style)].flags; }
const char* styleName(int style) { return kStyle[styleOf(style)].name; }

// ---- Deciding ---------------------------------------------------------------------------------------------------------
float paceAt(float metres, const Measures& m) {
    // The way to a stop at speed v is v * reaction + (v * v - lastPace * lastPace) / (2 * braking); solved for v.
    const float way = std::max(0.f, metres - m.roadHalf - m.lastPace * (m.roll + 1.f)), lag = m.braking * m.reaction;
    return std::max(m.lastPace, std::sqrt(lag * lag + m.lastPace * m.lastPace + 2.f * m.braking * way) - lag);
}
float paceNow(const Drive& d, const Measures& m) { return d.way == Way::waypoint ? std::min(d.chosen, paceAt(d.metres, m)) : d.chosen; }

float inLane(const Vector3& car, float heading, const Vector3& other) {
    const float x = other.x - car.x, y = other.y - car.y, s = std::sin(heading), c = std::cos(heading), ahead = -s * x + c * y;
    return ahead > 1.f && ahead <= kAheadFar && std::fabs(c * x + s * y) <= kAheadBeside && std::fabs(other.z - car.z) <= kAheadHigh ? ahead : -1.f;
}
Place placeOf(const Vector3& car, float heading, const Vector3& other) {
    const float x = other.x - car.x, y = other.y - car.y, s = std::sin(heading), c = std::cos(heading);
    return {-s * x + c * y, c * x + s * y};
}
float inTheWay(const Vector3& car, float heading, const Body& mine, const Vector3& other, float itsHeading, const Body& its) {
    const Place p = placeOf(car, heading, other);
    if (!(p.ahead > 1.f && p.ahead <= kAheadFar) || std::fabs(other.z - car.z) > kAheadHigh) return -1.f;
    const float turned = itsHeading - heading, across = std::fabs(std::cos(turned)) * its.wide + std::fabs(std::sin(turned)) * its.along;
    return std::fabs(p.right) <= mine.wide + across + kBesideSpare ? p.ahead : -1.f;
}
Backing back(float metres, uint32_t ms, bool free, float far_) {
    const auto most = static_cast<uint32_t>(static_cast<float>(kBackMost) * std::max(1.f, far_ / kBackFar));
    return !free || metres >= far_ || ms >= most || (ms >= kBackNoMove && metres < 0.3f) ? Backing::done : Backing::goesOn;
}
Body turnedBody(const Body& b, float turned) {
    const float c = std::fabs(std::cos(turned)), s = std::fabs(std::sin(turned));
    return {c * b.wide + s * b.along, s * b.wide + c * b.along};
}
Round roundIt(const Place& p, const Body& mine, const Body& its, bool left, float wider) {
    Round r;
    const float away = its.wide + mine.wide + kRoundSpare;
    r.least = left ? std::min(0.f, p.right - away) : std::max(0.f, p.right + away);
    r.right = r.least + (left ? -wider : wider);
    r.first = p.ahead - its.along - mine.along - 0.5f, r.last = p.ahead + its.along + mine.along + kRoundOut;
    r.can = r.first >= curveFor(r.right);
    return r;
}
float curveFor(float aside) {
    const float left = std::max(0.f, kRoundCurve - std::fabs(aside) / 2.f);  // beyond twice the curve it goes straight across: no more way on
    return std::max(1.f, 2.f * std::sqrt(kRoundCurve * kRoundCurve - left * left));
}
float backFor(const Round& r) { return r.can ? 0.f : curveFor(r.right) - r.first + 0.3f; }
Going goRound(Rounding& r, const Place& now, uint32_t ms, bool free) {
    r.went += ms;
    if (now.ahead > r.farthest + 0.3f) r.farthest = now.ahead, r.stood = 0;
    else r.stood += ms;
    if (now.ahead >= r.way.last - 1.f) return Going::done;
    if (!free || r.went >= kRoundMost || r.stood >= kRoundNoMove) return Going::gaveUp;
    if (now.ahead < r.way.first - 0.7f) return Going::goesOn;
    if ((r.left ? now.right - r.way.least : r.way.least - now.right) > kRoundOff) return Going::gaveUp;
    return r.second ? Going::goesOn : (r.second = true, Going::second);
}
std::string wordsOf(const Ahead& a) {
    char text[120];
    if (a.what == Block::none) snprintf(text, sizeof text, "nothing within %.0f m in this lane", kAheadNear);
    else if (a.what == Block::thing) snprintf(text, sizeof text, "something that is no car %.1f m before the bumper", a.metres);
    else snprintf(text, sizeof text, "a car %s %.1f m ahead, %d in the row", a.what == Block::waits ? "with a driver" : "with nobody at the wheel", a.metres, a.row);
    return std::string(text) + (a.light ? ", at a light" : ", at no light the game tells of");
}

OnLine onLine(const std::vector<Vector3>& line, const Vector3& car) {
    OnLine o;
    float all = 0.f;
    for (std::size_t i = 1; i < line.size(); ++i) {
        const Vector3 &a = line[i - 1], &b = line[i];
        const float x = b.x - a.x, y = b.y - a.y, length = std::hypot(x, y);
        const float t = length > 0.01f ? std::clamp(((car.x - a.x) * x + (car.y - a.y) * y) / (length * length), 0.f, 1.f) : 0.f;
        const float off = std::hypot(a.x + x * t - car.x, a.y + y * t - car.y);
        if (!o.any || off < o.off) o.any = true, o.off = off, o.along = all + length * t, o.points = static_cast<int>(line.size() - i);
        all += length;
    }
    o.left = all - o.along;
    return o;
}
Vector3 pointOf(const std::vector<Vector3>& line, float along) {
    for (std::size_t i = 1; i < line.size(); ++i) {
        const Vector3 &a = line[i - 1], &b = line[i];
        const float length = std::hypot(b.x - a.x, b.y - a.y);
        if (along <= length && length > 0.01f) {
            const float t = std::max(0.f, along) / length;
            return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 0.f};
        }
        along -= length;
    }
    return line.empty() ? Vector3{} : line.back();
}

namespace {
// The next try is another one than those before: past it on the other side, or the game's own way to the goal in place of the map's line.
// Nobody at the wheel: past it first. Somebody waits there: another way first, for it may be a queue.
// LINE: there is one to follow. POINTS: there was one, its points are known.
void otherWay(Drive& d, const Seen& s, const Measures& m, bool line, bool points, Step& out) {
    const bool empty = s.ahead.what == Block::empty || s.ahead.what == Block::thing;
    d.passing = d.tries % 2 == (empty ? 1 : 0), d.passFrom = s.car;
    if (d.backed && empty && d.tries == 3) d.passing = false;  // what the second try would have been
    // The first other task did not help. Bumper to bumper none does, so now it goes back and then past it. Not from behind somebody who waits.
    if (!d.backed && d.tries >= 2 && s.behindFree && s.ahead.what != Block::waits && !s.ahead.light) d.backed = d.passing = out.back = true;
    if (d.way != Way::waypoint) return;
    const bool byGoal = empty ? d.tries == 2 || d.tries == 3 : d.tries <= 2;
    if (points && d.on.left <= 2.f * m.block && (byGoal || !line)) d.task = Task::points;  // so near, the place itself did not work
    else if (byGoal || (d.metres <= m.block && !line)) d.task = Task::place;
    else d.task = Task::line, d.least = d.metres;
    d.mark = d.metres, d.driven = 0.f;
}
}  // namespace

Step next(Drive& d, const Seen& s, const Measures& m) {
    Step out;
    const auto over = [&](End end) { return out = Step{}, out.end = end, out; };
    if (!s.alive) return over(End::died);
    if (!s.atWheel) return over(End::leftWheel);

    const bool waypoint = d.way == Way::waypoint;
    const float moved = d.begun ? between(s.car, d.last) : 0.f;
    bool anew = !d.begun || moved > m.jump;
    bool otherRoad = false;
    d.last = s.car;

    if (waypoint) {
        if (s.waypoint == moving::Waypoint::found) {
            d.gone = 0;
            if (!d.begun || between(s.waypointAt, d.waypoint) > m.newGoal) d.waypoint = d.goal = s.waypointAt, d.hasRoad = d.hasFar = false, d.line.clear(), anew = true;
        } else if (s.waypoint == moving::Waypoint::none && s.passed) {
            ++d.gone;  // unreadable says nothing: the last place still counts. Nor does a world that stands: its map is open, and the next one is being set
        }
        if (s.road) {
            const float beside = between(s.roadAt, d.waypoint), toRoad = between(s.car, s.roadAt);
            bool its = beside <= m.roadBeside;
            if (!its) {  // the waypoint is in a field or on the water
                its = d.hasFar && between(d.farRoad, s.roadAt) <= m.betterRoad && toRoad <= m.roadLoaded && (d.task == Task::place || between(s.car, d.waypoint) <= m.roadLoaded);
                d.hasFar = true, d.farRoad = s.roadAt;
            }
            if (its && (!d.hasRoad || beside < between(d.goal, d.waypoint) - m.betterRoad)) d.goal = s.roadAt, d.hasRoad = otherRoad = true;
        }
        d.metres = std::min(between(s.car, d.goal), between(s.car, d.waypoint));
        if (d.metres <= m.roadHalf + std::min(std::max(s.speed, 0.f) * m.roll, m.rollMost)) return over(End::arrived);
        // In the last block it goes on to the goal it knows, for the game itself may take the waypoint away when you come to it.
        if (d.gone >= m.noWaypoint && !(d.begun && d.task != Task::around && d.metres <= m.block)) return over(End::noWaypoint);
    }

    // The line: the game may work it out anew, so one that is gone for a moment is still there.
    if (s.line.size() >= 2) d.line = s.line, d.lineGone = 0;
    else if (d.lineGone < m.noWaypoint) ++d.lineGone;
    d.on = onLine(d.line, s.car), d.lineThere = d.on.any && d.lineGone < m.noWaypoint;
    const bool onIt = waypoint && d.on.any && d.on.off <= m.lineBeside;
    const bool points = onIt && d.on.left > m.lineLast, line = points && d.lineThere, atItsEnd = onIt && !points;
    const auto toPlace = [&] {  // its end is the road by the waypoint, when no other is known
        d.task = Task::place;
        if (atItsEnd && !d.hasRoad) d.goal = d.line.back(), d.hasRoad = true;
    };

    if (anew) {
        d.begun = out.give = true;
        d.task = !waypoint ? Task::around : d.metres <= m.block && !line ? Task::place : Task::line;
        d.anchor = s.car, d.stood = d.atLight = 0, d.tries = d.rounds = 0, d.passing = d.backed = false;
        d.mark = d.least = d.metres, d.driven = 0.f;
    } else {
        // Does it get away from here? Standing and shuffling to and fro are the same.
        if (between(s.car, d.anchor) >= m.free) {
            d.anchor = s.car, d.stood = d.atLight = 0, d.tries = 0, d.backed = false;
        } else if (s.ahead.light && d.atLight < m.lightMost) {
            d.atLight += s.passed, d.stood = 0;  // it waits its turn. Green: from there on it has its time to get going
        } else {
            d.stood += s.passed;
            // A light the game does not tell of is still possible, but nobody waits there with an empty car.
            const bool light = d.tries == 0 && (flagsOf(d.style) & kStopAtLights) != 0 && s.ahead.what != Block::empty;
            const bool offTheLine = d.task == Task::place && points && s.ahead.what == Block::none;
            if (d.stood >= (offTheLine ? m.standPlace : light ? m.redLight : m.stand)) {
                if (d.tries >= m.tries) return over(End::stuck);
                ++d.tries, d.stood = 0, out.give = true;
                if (offTheLine) d.task = line ? Task::line : Task::points, d.passing = false, d.mark = d.least = d.metres, d.driven = 0.f;
                else otherWay(d, s, m, line, points, out);
            }
        }
        if (d.passing && between(s.car, d.passFrom) >= m.passed) d.passing = false, out.style = true;
        if (waypoint) {
            // Does it come nearer? Counted in metres driven, so standing at a light costs nothing.
            d.driven += moved;
            d.least = std::min(d.least, d.metres);
            if (d.metres <= d.mark - m.nearer) d.mark = d.metres, d.driven = 0.f, d.rounds = 0;
            const bool astray = d.driven >= std::clamp(d.mark * m.detourShare, m.detour, m.detourMost);
            const bool past = d.least < 3.f * m.block && d.metres > d.least + m.block;  // it was close by and leads away again
            if (d.task == Task::line) {
                if (astray || atItsEnd || (!line && (past || d.metres <= m.block))) {
                    if (points && !astray) d.task = Task::points;
                    else toPlace();
                    out.give = true;
                    d.mark = d.metres, d.driven = 0.f, d.stood = 0;
                }
            } else if (d.task == Task::points && atItsEnd) {
                toPlace(), out.give = true;
            } else if (astray) {  // round and round a goal that cannot be reached
                if (++d.rounds > m.tries) return over(End::stuck);
                d.mark = d.metres, d.driven = 0.f, out.give = true;
            } else if (d.task == Task::points ? between(s.car, d.point) <= m.pointNear : otherRoad) {
                out.give = true;
            }
        }
    }

    if (out.give && d.task == Task::points) d.point = pointOf(d.line, d.on.along + m.pointOn);
    const float pace = paceNow(d, m);
    if (out.give) d.pace = pace;
    else if (std::fabs(pace - d.pace) >= m.paceStep) d.pace = pace, out.pace = true;
    return out;
}

// ---- Indicators -------------------------------------------------------------------------------------------------------
float turnRate(float now, float before, float seconds) {
    if (!std::isfinite(now) || !std::isfinite(before) || !(seconds > 0.f)) return 0.f;
    return std::remainder(now - before, 2.f * kPi) / seconds;
}
Turn turning(float now, float before, float speed, float seconds) {
    if (!(speed >= kTurnSlow && speed <= kTurnFast)) return Turn::none;
    const float rate = turnRate(now, before, seconds);
    return rate > kTurnRate ? Turn::left : rate < -kTurnRate ? Turn::right : Turn::none;
}
Turn blink(Blinking& b, float now, float before, float speed, uint32_t ms) {
    if (!ms) return b.on;  // the world stood
    const float seconds = static_cast<float>(ms) / 1000.f;
    if (const Turn t = turning(now, before, speed, seconds); t != Turn::none) return b.calm = 0, b.on = t;
    b.calm = std::fabs(turnRate(now, before, seconds)) < kCalmRate ? b.calm + ms : 0;
    if (b.calm >= kCalm) b = Blinking{};
    return b.on;
}

// ---- Parking at the goal ----------------------------------------------------------------------------------------------
namespace {
// Metres along the road and to its right side, from a point of it: heading 0 looks along y, and it grows to the left.
struct Beside { float ahead, right; };
Beside besideOf(const RoadPoint& road, float along, const Vector3& p) {
    const float x = p.x - road.at.x, y = p.y - road.at.y, s = std::sin(along), c = std::cos(along);
    return {-s * x + c * y, c * x + s * y};
}
constexpr float kParkStraight = 0.94f;  // cosine of 20 degrees
}  // namespace
bool roadAlong(const RoadPoint& road, const Vector3& car, float carHeading, float* along) {
    if (!usable(road.at) || !usable(car) || !std::isfinite(road.heading) || !std::isfinite(carHeading)) return false;
    const float same = std::cos(road.heading - carHeading);
    if (std::fabs(same) < kParkStraight) return false;
    *along = same > 0.f ? road.heading : road.heading + kPi;  // the road is told one way, you may drive the other
    return std::fabs(besideOf(road, *along, car).right) <= kMeasures.roadHalf;
}
Vector3 parkPlace(const RoadPoint& road, float along, const Vector3& car, int nth) {
    const float ahead = besideOf(road, along, car).ahead + kParkAhead * static_cast<float>(nth + 1), s = std::sin(along), c = std::cos(along);
    return {road.at.x - s * ahead + c * kParkBeside, road.at.y + c * ahead + s * kParkBeside, road.at.z, 0.f};
}
bool sameRoad(const RoadPoint& there, float along, const Vector3& place) {
    if (!usable(there.at) || !std::isfinite(there.heading) || std::fabs(std::cos(there.heading - along)) < kParkStraight) return false;
    return std::fabs(besideOf(there, along, place).right - kParkBeside) <= 2.f;
}
Parked park(Parking& p, const Vector3& car, float speed, uint32_t ms) {
    p.went += ms;
    if (speed <= 0.3f && between(car, p.place) <= 3.5f) return Parked::stands;
    return p.went >= kParkMost ? Parked::gaveUp : Parked::goesOn;
}

// ---- The game's functions used here, each once ------------------------------------------------------------------------
namespace {

constexpr float kMph = 0.44704f;               // in m/s
constexpr float kSlowest = 20.f, kFastest = 100.f;
constexpr uint64_t kLook = 250;                // ms; at 100 mph 11 m, at the last pace 1.3 m
constexpr uint64_t kAskRoad = 2000;            // ms; the last block is reached with 15 m/s or less: asked twice before it is crossed
constexpr uint64_t kHandsAfter = 600;          // ms on the wall's clock, after the start and after a pause; a key is down for 0.1 to 0.2 s, a slow finger half a second
constexpr uint32_t kLongestLook = 1000;        // ms that may count between two looks: more was a load or a hitch, nobody stood that long
constexpr int kGettingOut = 16;                // looks (4 s) a getting out may take; after them you still sit there, whatever the game says

bool called() { return lastCall == VINCO_CALL_DONE; }
bool exists(Entity e) { return e.valid() && vh::invoke<bool>(0xD1F0E9882BD42914ull, e); }     // DOES_ENTITY_EXIST
bool atLight(Vehicle v) {                                                                      // IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS
    return host::nativeExists(0xA6F8F9EADD35F464ull) && vh::invoke<bool>(0xA6F8F9EADD35F464ull, v) && called();
}
bool dead(Entity e) { return vh::invoke<bool>(0x18AFB44582A4E077ull, e); }                    // IS_ENTITY_DEAD
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }   // GET_ENTITY_COORDS
float speedOf(Entity e) { return vh::invoke<float>(0x5ACC207E04945AEFull, e); }               // GET_ENTITY_SPEED
float headingOf(Entity e) { return vh::invoke<float>(0x91D0AAF83DCF226Aull, e); }             // GET_ENTITY_HEADING, radians
// IS_POSITION_OCCUPIED, asked as the mods ask it: vehicles and people, a metre above the ground. No answer counts as taken.
bool taken(const Vector3& p, Entity but) {
    if (!host::nativeExists(0xBC7CEFEA7DA35C12ull)) return true;
    const bool is = vh::invoke<bool>(0xBC7CEFEA7DA35C12ull, Vector3{p.x, p.y, p.z + 1.f, 0.f}, 2.f, FALSE, TRUE, TRUE, FALSE, FALSE, but, FALSE);
    return !called() || is;
}
Ped driverOf(Vehicle car) { return vh::invoke<Ped>(0x8F49AC9944BF22DDull, car, -1); }         // GET_PED_IN_VEHICLE_SEAT
bool gettingOut(Ped p, Vehicle car) {                                                         // IS_PED_EXITING_TRANSPORT
    return host::nativeExists(0x9FEA8FB799F9C643ull) && vh::invoke<bool>(0x9FEA8FB799F9C643ull, p, car);
}
constexpr float kStandsStill = 0.5f;           // m/s
void clearTasks(Ped p) { vh::invoke<void>(0xE9500D321E10C3EDull, p, FALSE, FALSE); }          // CLEAR_PED_TASKS
void setStyle(Ped p, uint32_t flags) { vh::invoke<void>(0x827750982531E41Cull, p, flags); }   // SET_DRIVE_TASK_DRIVING_STYLE
uint64_t modelOf(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }         // GET_ENTITY_MODEL
Vector3 onCar(Vehicle v, float right, float ahead, float up) {                                // GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
    return vh::invoke<Vector3>(0x4F1ED7B7E7660CD7ull, v, Vector3{right, ahead, up, 0.f});
}
void push(Vehicle v, float speed) { vh::invoke<void>(0x60ED09180606D50Bull, v, speed, FALSE); }  // SET_VEHICLE_FORWARD_SPEED, below 0: back
struct Frame { Vector3 lo{-1.f, -2.4f, -0.5f, 0.f}, hi{1.f, 2.4f, 1.f, 0.f}; };                // a usual car, where the game does not tell
Frame frameOf(Entity e) {
    Frame f;
    const uint64_t model = modelOf(e);
    if (!called() || !model) return f;
    alignas(16) float lo[4] = {}, hi[4] = {};
    vh::invoke<void>(0x2FAB58182347222Aull, model, lo, hi);                                   // GET_MODEL_DIMENSIONS
    const Vector3 a{lo[0], lo[1], lo[2], 0.f}, b{hi[0], hi[1], hi[2], 0.f};
    if (called() && usable(a) && usable(b) && b.x - a.x > 0.3f && b.x - a.x < 8.f && b.y - a.y > 0.8f && b.y - a.y < 40.f) f.lo = a, f.hi = b;
    return f;
}
Body bodyOf(const Frame& f) { return {(f.hi.x - f.lo.x) / 2.f, (f.hi.y - f.lo.y) / 2.f}; }
void bringToHalt(Vehicle v, float metres, int seconds) { vh::invoke<void>(0x61CD95DFD9F4170Full, v, metres, seconds, FALSE, FALSE); }  // BRING_VEHICLE_TO_HALT, holds it so long
void letItRoll(Vehicle v) { vh::invoke<void>(0x0225E7D183F9CCF4ull, v); }                     // STOP_BRINGING_VEHICLE_TO_HALT
void setPace(Ped p, float pace) { vh::invoke<void>(0x82CE26F7A3647B42ull, p, pace); }         // SET_DRIVE_TASK_CRUISE_SPEED
void driveAround(Ped p, Vehicle car, float pace, uint32_t flags, bool line) {                 // TASK_VEHICLE_DRIVE_WANDER
    vh::invoke<void>(0x62CC82FFB7FEBD6Aull, p, car, pace, flags, line ? TRUE : FALSE);
}
void driveTo(Ped p, Vehicle car, Vector3 goal, float pace, uint32_t flags, float stopAt) {    // TASK_VEHICLE_DRIVE_TO_COORD
    vh::invoke<void>(0x9A6288581D5D55D0ull, p, car, goal, pace, 0, 0u, flags, stopAt, 0.f);
}

// The road nearest to a place. The height that is asked at counts, and a waypoint has none: asked with its own, the car's and the
// ground's there, and of the answers the nearest one on the map is taken.
bool roadAt(const Vector3& place, float carHeight, Vector3* out, float* along = nullptr) {
    if (!host::nativeExists(0x34DBCCABDC3002B3ull)) return false;
    float ground = 0.f, best = 0.f;
    const bool hasGround = host::groundZ(place, &ground);
    const float heights[] = {place.z, carHeight, hasGround ? ground : place.z};
    bool found = false;
    for (std::size_t i = 0; i < std::size(heights); ++i) {
        if (!std::isfinite(heights[i]) || std::find(heights, heights + i, heights[i]) != heights + i) continue;
        Out<Vector3> node;
        Out<float> heading;
        const bool is = vh::invoke<bool>(0x34DBCCABDC3002B3ull, Vector3{place.x, place.y, heights[i], 0.f}, node.cell(), heading.cell(), 1, 3.f, FALSE);  // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
        const Vector3 at = node.value();
        if (!called() || !is || !usable(at) || (at.x == 0.f && at.y == 0.f)) continue;
        const float away = between(at, place);
        if (!found || away < best) {
            found = true, best = away, *out = {at.x, at.y, at.z, 0.f};
            if (along) *along = heading.value();
        }
    }
    return found;
}

// ---- The drive under way ----------------------------------------------------------------------------------------------
struct Under {
    bool on = false;
    Drive d;
    Ped you{};
    Vehicle car{};
    int leaving = 0;      // looks at which you were getting out
    bool given = false;   // a driving task of ours is with you
    bool late = false;    // begun in the game's pause: the first task waits for its end
    bool resend = false;  // the gear changed while it could not be told
    uint64_t handsFrom = 0, nextLook = 0, nextRoad = 0, lastLook = 0;  // by the clock on the wall
    bool hasTimer = false;
    uint32_t timer = 0;  // the game's clock at the last look
    Vector3 askedFor{};  // the waypoint the road was asked for
    bool indicators = false, park = false;  // the rows
    bool hasHeading = false;
    float heading = 0.f;  // at the last look
    Blinking blinking;
    Parking parking;
    bool halt = false;                       // there, and it brakes to a stand: no task of ours any more
    uint32_t haltMs = 0, haltAsked = 0;
    bool back = false;                       // it goes back a little, and the task waits
    Vector3 backFrom{};
    uint32_t backMs = 0;
    float backWish = kBackFar, backAll = 0.f;  // m: this time, and in this place before it
    uint64_t nextPush = 0;
    bool behindFree = false;
    Ahead ahead;                             // while it stands
    Entity before{};                         // the car that `ahead` tells of
    bool round = false;                      // it goes round that car by itself
    Rounding rounding;
    Vector3 roundFrom{};
    float roundHeading = 0.f;
    Entity rounded{};                        // tried once: not again for the same car
    bool stands = false;
    uint64_t nextAhead = 0, stoodFrom = 0, saidAt = 0;
    std::string said;
} g;
struct Flash {  // parked: the hazard lights for a moment
    Vehicle car{};
    uint64_t until = 0;
} g_flash;
struct Owed {  // the driving task is still to be taken from you
    bool is = false;
    Ped you{};
    Vehicle car{};
    int looks = 0;
    uint64_t nextLook = 0;
    bool say = false;  // from the menu before a reload: nobody has said yet that the drive is over
} g_owed;

// The world is there and it is yours to judge: also while the idle or the cinema camera films the drive. The idle camera comes by itself
// after some 50 s without a key, and whoever is driven touches none, or while one of our studios does: the car goes on. Not in a load, a
// change of characters or a scene.
bool present() { return host::away() == host::Away::no || host::onlyFilmed(); }
// Nor in the game's pause: a waypoint that is being moved on its map is gone for a while, and tasks are given to a world that goes on.
bool underWay() { return !host::worldStands() && present(); }
bool atWheel(Ped you, Vehicle car) { return you.valid() && host::me() == you && exists(car) && driverOf(car) == you; }

// Only from somebody who still sits there: another body, another car or a loaded save has nothing of ours. In a scene the game itself
// leads you, and whoever gets out would sit down again: then a little later.
void takeBack() {
    if (!g_owed.is || !underWay()) return;
    const Vehicle car = g_owed.car.valid() ? g_owed.car : host::myVehicle();
    if (atWheel(g_owed.you, car) && !dead(g_owed.you)) {
        if (gettingOut(g_owed.you, car) && ++g_owed.looks < kGettingOut) return;
        clearTasks(g_owed.you);
        if (g_owed.say) host::logLine("VINCO: auto-drive: the menu before the reload was driving: you have the wheel again"), host::notify("Auto-drive: stopped");
    }
    g_owed = Owed{};
}
void off(bool back) {
    g_owed = Owed{};
    if (g.halt && exists(g.car) && speedOf(g.car) >= kStandsStill) letItRoll(g.car);  // you want to drive on, or left it: nothing holds it
    if (back && g.given) g_owed.is = true, g_owed.you = g.you, g_owed.car = g.car;
    g = Under{};
    host::logLine("VINCO: auto-drive: off");
    takeBack();
}
std::string g_ended;
void sayOff(const char* why, bool back) {
    off(back);
    g_ended = why;
    host::notify(std::string("Auto-drive: ") + why);
}

const char* wordsFor(End end) {
    switch (end) {
    case End::leftWheel: return "stopped, you left the wheel";
    case End::noWaypoint: return "ended, no waypoint is set any more";
    case End::arrived: return "you have arrived";
    case End::stuck: return "stopped, the car is stuck - drive it free, then switch it on again";
    case End::died: case End::none: break;
    }
    return "";
}

// The game said no to the task itself: no car is stuck then, and driving it free would change nothing.
constexpr char kNotTaken[] = "the game did not take the driving task (see the VINCOHook log)";

uint32_t flagsNow() { return g.round ? kRoundFlags : flagsOf(g.d.style) | (g.d.passing ? kAgainstTraffic | kSwerveRoundCars : 0u) | (g.d.task == Task::line ? kAlongTheLine : 0u); }
void sendGear() { setStyle(g.you, flagsNow()), setPace(g.you, g.d.pace); }

bool giveTask() {
    const Drive& d = g.d;
    const bool line = d.task == Task::line;
    g.given = true;  // also when the game says no: what it did with it is not known
    if (d.task == Task::points) driveTo(g.you, g.car, d.point, d.pace, flagsNow(), kMeasures.stopShort);
    else if (d.task == Task::place) driveTo(g.you, g.car, d.goal, d.pace, flagsNow(), kMeasures.stopShort);
    else driveAround(g.you, g.car, d.pace, flagsNow(), line);
    const bool given = called();
    sendGear();  // once more, so that a task of the same kind which still runs has them, too
    const char* const way = line ? "along the line on the map" : d.task == Task::points ? "to the next point of the line" : d.task == Task::around ? "around" : d.hasRoad ? "to the road by the waypoint" : "to the waypoint itself";
    char left[32] = "no goal", text[200];
    if (d.way == Way::waypoint) snprintf(left, sizeof left, "%.0f m left", d.metres);
    snprintf(text, sizeof text, "VINCO: auto-drive: %s, %s, %.0f mph, %s%s, try %d%s", way, left, d.pace / kMph, styleName(d.style), d.passing ? ", past what stands there" : "", d.tries + d.rounds + 1, given ? "" : ": the game did not take it");
    host::logLine(text);
    return given;
}

uint32_t passedSince(uint64_t now) {  // ms the world went on
    const uint64_t wall = g.lastLook && now > g.lastLook ? now - g.lastLook : 0;
    g.lastLook = now;
    if (host::nativeExists(0x582C0998B0981713ull)) {
        const uint32_t timer = static_cast<uint32_t>(vh::invoke<int>(0x582C0998B0981713ull));  // GET_GAME_TIMER
        if (called()) {
            const uint32_t went = g.hasTimer ? timer - g.timer : 0;
            g.hasTimer = true, g.timer = timer;
            return std::min(went, kLongestLook);
        }
    }
    g.hasTimer = false;
    return static_cast<uint32_t>(std::min<uint64_t>(wall, kLongestLook));
}

// What is at the bumper, by three rays as wide as the car. The game's list of cars holds about 16, and a wall is in none.
struct Touch { bool any = false; float metres = 0.f; Entity thing{}; };
Touch touch(const Frame& f, bool behind, float far_) {
    Touch t;
    const float from = behind ? f.lo.y + 0.2f : f.hi.y - 0.2f, to = behind ? f.lo.y - far_ : f.hi.y + far_, half = (f.hi.x - f.lo.x) / 2.f - 0.1f;
    for (const float right : {0.f, half, -half}) {
        const Vector3 a = onCar(g.car, right, from, f.lo.z + 0.6f), b = onCar(g.car, right, to, f.lo.z + 0.6f);
        if (!called()) continue;
        const viewing::Hit h = viewing::ray(a, b, g.car, viewing::kWorld | viewing::kVehicles | viewing::kThings);
        const float metres = std::max(0.f, h.distance - 0.2f);
        if (h.any && (!t.any || metres < t.metres)) t = {true, metres, h.thing};
    }
    return t;
}
constexpr float kTouchFar = 3.f;  // m before the bumper
// Neither a car nor a person nor a wall where it would go back to, so many metres. Whatever cannot be read counts as taken.
bool freeBehind(float far_ = kBackFar) {
    if (!host::nativeExists(0x5CE1AA79C886F927ull) || !host::nativeExists(0x60ED09180606D50Bull)) return false;
    const Frame f = frameOf(g.car);
    if (touch(f, true, far_ + kBackSpare).any) return false;
    for (float metres = 1.5f;; metres = std::min(far_, metres + 2.5f)) {
        const Vector3 p = onCar(g.car, 0.f, f.lo.y - metres, 0.f);
        if (!called() || !usable(p) || taken(p, g.car)) return false;
        if (metres >= far_) return true;
    }
}
std::string hex(uint64_t v) {
    char text[24];
    snprintf(text, sizeof text, "0x%llX", static_cast<unsigned long long>(v));
    return text;
}

// While it stands, once a second: what is before it, and into the log after three seconds, when it changes, and every ten.
void lookAhead(uint64_t now, const Seen& s) {
    constexpr float kStands = 0.5f;  // m/s
    if (s.speed >= kStands) return void((g.stands = g.behindFree = false, g.ahead = Ahead{}, g.nextAhead = 0, g.said.clear()));
    if (!g.stands) g.stands = true, g.stoodFrom = now;
    if (now < g.nextAhead) return;
    g.nextAhead = now + 1000;
    const float heading = headingOf(g.car);
    if (!called() || !std::isfinite(heading)) return;
    Ahead a;
    Entity before{};
    a.light = atLight(g.car);
    std::vector<Entity> cars;
    host::nearbyListOf(g.you, cars, false);
    float nearest = kAheadNear;
    const Frame mine = frameOf(g.car);
    const auto kindOf = [](Entity v) {
        const Ped driver = driverOf(v);
        return driver.valid() && !dead(driver) ? Block::waits : Block::empty;
    };
    int listed = 0;
    float closest = kAheadFar;
    std::string closestSaid = "none of them before it";
    for (const Entity& v : cars) {
        if (v == g.car || !exists(v)) continue;
        ++listed;
        const Vector3 at = coordsOf(v);
        const Place p = placeOf(s.car, heading, at);
        if (!called() || p.ahead <= 0.f || p.ahead > kAheadFar) continue;
        if (inLane(s.car, heading, at) >= 0.f) {  // the row and the light: those behind each other in the lane
            const bool stands = speedOf(v) < kStands;
            a.row += stands;
            if (stands && !a.light) a.light = atLight(v);
            a.queue |= stands && kindOf(v) == Block::waits;
        }
        const float away = onTheMap(p.ahead, p.right);
        if (away > closest && p.ahead > nearest) continue;
        const Body its = bodyOf(frameOf(v));
        if (away <= closest) {
            char text[160];
            snprintf(text, sizeof text, "the nearest is model %s, %.1f m ahead and %.1f m to the %s, %.1f m wide", hex(modelOf(v)).c_str(), p.ahead, std::fabs(p.right), p.right < 0.f ? "left" : "right", 2.f * its.wide);
            closest = away, closestSaid = text;
        }
        float turned = headingOf(v);
        if (!called() || !std::isfinite(turned)) turned = heading;
        const float metres = inTheWay(s.car, heading, bodyOf(mine), at, turned, its);
        if (metres >= 0.f && metres <= nearest) nearest = a.metres = metres, a.what = kindOf(v), before = v;
    }
    std::string bumper = "nothing at the bumper";
    if (const Touch t = touch(mine, false, kTouchFar); t.any) {
        const bool car = t.thing.valid() && exists(t.thing) && vh::invoke<bool>(0xA03313B33C26950Bull, t.thing) && called();  // IS_ENTITY_A_VEHICLE
        char text[100];
        snprintf(text, sizeof text, "%.1f m before the bumper: %s %s", t.metres, car ? "a car, model" : t.thing.valid() ? "a thing, model" : "a wall or the ground", t.thing.valid() ? hex(modelOf(t.thing)).c_str() : "");
        bumper = text;
        if (a.what == Block::none) {
            a.what = car ? kindOf(t.thing) : Block::thing, a.metres = t.metres;
            if (car) {
                before = t.thing;
                a.metres = placeOf(s.car, heading, coordsOf(t.thing)).ahead, a.row = std::max(a.row, 1);
                if (!a.light) a.light = atLight(t.thing);
            }
        }
    }
    g.behindFree = g.d.tries > 0 && !g.d.backed && freeBehind();
    g.ahead = a, g.before = before;
    // Metres and the row differ by a little all the time: what counts as new is who stands there, and the light.
    const std::string kind = std::to_string(static_cast<int>(a.what)) + (a.light ? "L" : "");
    if (now - g.stoodFrom < 3000 || (kind == g.said && now - g.saidAt < 10000)) return;
    g.said = kind, g.saidAt = now;
    host::logLine("VINCO: auto-drive: stands for " + std::to_string((now - g.stoodFrom) / 1000) + " s: " + wordsOf(a) + "; " + std::to_string(listed) + " other cars in the game's list, " + closestSaid + "; " + bumper);
}

// False: something could not be read, so nothing is decided by this look.
bool look(uint64_t now, Seen* out) {
    Seen s;
    const Ped you = host::me();
    s.atWheel = you.valid() && you == g.you;
    if (s.atWheel) {
        s.alive = !dead(you);
        if (!called()) return false;
        s.atWheel = exists(g.car);
        if (!called()) return false;
    }
    if (s.atWheel) {
        s.atWheel = driverOf(g.car) == you;
        if (!called()) return false;
    }
    if (s.atWheel && s.alive) {
        s.car = coordsOf(g.car);
        if (!called() || !usable(s.car)) return false;
        s.speed = speedOf(g.car);
        if (!called() || !std::isfinite(s.speed)) s.speed = 0.f;
        s.passed = passedSince(now);
        if (!g.parking.on && !g.halt && !g.back && !g.round) lookAhead(now, s), s.ahead = g.ahead, s.behindFree = g.behindFree;
        if (g.d.way == Way::waypoint) {
            s.waypoint = moving::waypointPlace(&s.waypointAt);
            const bool found = s.waypoint == moving::Waypoint::found;
            if (!g.d.begun && !found) return *out = s, true;
            const Vector3 place = found ? s.waypointAt : g.d.waypoint;
            if (!host::mapLine(place, &s.line)) s.line.clear();
            if (now >= g.nextRoad || between(place, g.askedFor) > kMeasures.newGoal) {
                g.nextRoad = now + kAskRoad, g.askedFor = place;
                s.road = roadAt(place, s.car.z, &s.roadAt);
            }
        }
    }
    *out = s;
    return true;
}

void beginBack(const Seen& s) {
    g.back = true, g.backFrom = s.car, g.backMs = 0, g.nextPush = 0, g.backWish = kBackFar, g.backAll = 0.f;
    clearTasks(g.you);  // or the task drives against it
    host::logLine("VINCO: auto-drive: goes back a little first");
}
// True: it still goes back.
bool goOnBack(const Seen& s) {
    g.backMs += s.passed;
    const float metres = between(s.car, g.backFrom);
    if (back(metres, g.backMs, freeBehind(std::max(0.3f, g.backWish - metres)), g.backWish) == Backing::goesOn) return true;
    g.back = false, g.backAll += metres;
    push(g.car, 0.f);
    char text[100];
    snprintf(text, sizeof text, "VINCO: auto-drive: went back %.1f m in %.1f s", metres, static_cast<float>(g.backMs) / 1000.f);
    host::logLine(text);
    return false;
}

// Is there room for the car along this way? Seen from it: three rays to the first place and three on to the second one, as wide as the car, and
// the ground under both sides. LATER: as it will be when the car has gone back so far. Empty: yes. Else why not.
std::string noRoom(const Frame& f, const Round& r, float later) {
    const float half = (f.hi.x - f.lo.x) / 2.f + kRoundSpare / 2.f, nose = f.hi.y, up = f.lo.z + 0.6f;
    char text[100];
    for (const float side : {0.f, half, -half}) {
        const Vector3 a = onCar(g.car, std::clamp(side, -half + 0.3f, half - 0.3f), nose - 0.2f - later, up), b = onCar(g.car, r.right + side, r.first + nose - later, up), c = onCar(g.car, r.right + side, r.last + nose - later, up);
        if (!called() || !usable(a) || !usable(b) || !usable(c)) return "it cannot be measured";
        float far_ = 0.f;
        for (const auto& leg : {std::pair{a, b}, std::pair{b, c}}) {
            const viewing::Hit h = viewing::ray(leg.first, leg.second, g.car, viewing::kWorld | viewing::kVehicles | viewing::kThings);
            if (h.any) return snprintf(text, sizeof text, "something stands there, %.1f m on", far_ + h.distance), text;
            far_ += between(leg.first, leg.second);
        }
    }
    for (const float side : {half, -half}) {
        float last = 0.f;  // how far the ground lies from where the wheels would be on a plane
        for (float ahead = nose; ahead <= r.last + nose; ahead += 1.5f) {
            const float aside = r.right * std::min(1.f, ahead / (r.first + nose));
            const Vector3 p = onCar(g.car, aside + side, ahead - later, f.lo.z);
            float z = 0.f;
            if (!called() || !usable(p) || !host::groundZ(Vector3{p.x, p.y, p.z + 1.5f, 0.f}, &z)) return "the ground there is not known";
            const float off = z - p.z;
            if (std::fabs(off) > 1.f || std::fabs(off - last) > 0.4f) return snprintf(text, sizeof text, "the ground goes up or down by %.1f m, %.1f m on", off, ahead), text;
            last = off;
        }
    }
    return "";
}
// Metres that are free beside it, seen from your car; as far as kBesideFar is looked. At its middle and near both its ends, the least counts.
constexpr float kBesideFar = 8.f;
float besideIt(const Entity& it, const Frame& f, const Place& p, const Body& its, bool left) {
    float least = kBesideFar;
    const float way = left ? -1.f : 1.f;
    for (const float along : {0.f, 0.9f * its.along, -0.9f * its.along}) {
        const Vector3 a = onCar(g.car, p.right + way * its.wide, p.ahead + along, f.lo.z + 0.6f), b = onCar(g.car, p.right + way * (its.wide + kBesideFar), p.ahead + along, f.lo.z + 0.6f);
        if (!called() || !usable(a) || !usable(b)) continue;
        if (const viewing::Hit h = viewing::ray(a, b, it, viewing::kWorld | viewing::kVehicles | viewing::kThings); h.any) least = std::min(least, h.distance);
    }
    return least;
}
Vector3 roundPlace(bool second) {
    const Round& r = g.rounding.way;
    const float ahead = second ? r.last : r.first, s = std::sin(g.roundHeading), c = std::cos(g.roundHeading);
    Vector3 p{g.roundFrom.x - s * ahead + c * r.right, g.roundFrom.y + c * ahead + s * r.right, g.roundFrom.z, 0.f};
    if (float z = 0.f; host::groundZ(Vector3{p.x, p.y, p.z + 1.5f, 0.f}, &z)) p.z = z;
    return p;
}
bool driveRound(bool second) {
    g.given = true, g.d.pace = kRoundPace;
    driveTo(g.you, g.car, roundPlace(second), kRoundPace, kRoundFlags, 0.5f);
    const bool given = called();
    sendGear();
    return given;
}
// It has gone back and an empty car stands there: round it by itself, once for each car. Never at a light nor in a queue. False: the game's
// driver tries on, as before.
bool beginRound(const Seen& s) {
    const Entity it = g.before;
    if (g.ahead.what != Block::empty || g.ahead.light || g.ahead.queue || !it.valid() || it == g.rounded || !exists(it)) return false;
    g.rounded = it;  // unless it only has to go back some more first, see below
    if (!host::nativeExists(0x5CE1AA79C886F927ull)) return false;  // no ray, no measuring
    const Ped driver = driverOf(it);
    if ((driver.valid() && !dead(driver)) || speedOf(it) > 0.5f) return false;
    const float heading = headingOf(g.car);
    float its = headingOf(it);
    const Vector3 at = coordsOf(it);
    if (!called() || !usable(at) || !std::isfinite(heading)) return false;
    if (!std::isfinite(its)) its = heading;
    const Frame mine = frameOf(g.car);
    const Place p = placeOf(s.car, heading, at);
    const Body body = turnedBody(bodyOf(frameOf(it)), its - heading);
    Round way[2];
    std::string why[2];
    float more[2] = {};  // m it would have to go back first; the way is then measured as it will be from there
    float beside[2] = {}, upTo[2] = {};
    const float needs = 2.f * bodyOf(mine).wide + 2.f * kRoundSpare;
    for (const int side : {0, 1}) {
        beside[side] = besideIt(it, mine, p, body, side == 0);
        // The least way aside first. When something stands on it (2026-12-28: two trolleys behind the van), further aside, as far as it is free there.
        for (float wider = 0.f; wider == 0.f || wider <= beside[side] - needs; wider += kRoundStep) {
            const Round r = roundIt(p, bodyOf(mine), body, side == 0, wider);
            const float back = backFor(r);
            const std::string no = noRoom(mine, back > 0.f ? roundIt({p.ahead + back, p.right}, bodyOf(mine), body, side == 0, wider) : r, back);
            upTo[side] = std::fabs(r.right);
            if (wider == 0.f || no.empty()) way[side] = r, more[side] = back, why[side] = no;  // for the log the least one counts, unless one is free
            if (no.empty()) break;
        }
    }
    const auto later = [&](int side) { return why[side].empty() && more[side] > 0.f && g.backAll + more[side] <= kBackAll && freeBehind(more[side]); };
    const bool afterwards[2] = {later(0), later(1)};
    for (const int side : {0, 1})
        if (why[side].empty() && more[side] > 0.f) why[side] = "too near for the curve";
    const bool free[2] = {why[0].empty(), why[1].empty()};
    char text[200];
    if (!free[0] && !free[1] && (afterwards[0] || afterwards[1])) {
        const int side = !afterwards[1] || (afterwards[0] && more[0] <= more[1]) ? 0 : 1;
        g.rounded = Entity{}, g.back = true, g.backFrom = s.car, g.backMs = 0, g.nextPush = 0, g.backWish = more[side];
        snprintf(text, sizeof text, "VINCO: auto-drive: goes back %.1f m more for the curve to the %s: %.1f m aside need %.1f m, there are %.1f m; the least is %.1f m aside", more[side], side == 0 ? "left" : "right", std::fabs(way[side].right), curveFor(way[side].right), way[side].first, std::fabs(way[side].least));
        host::logLine(text);
        return true;
    }
    if (!free[0] && !free[1]) {
        std::string said = "VINCO: auto-drive: no way round it: ";
        for (const int side : {0, 1}) {
            snprintf(text, sizeof text, " (%.1f m aside need %.1f m, there are %.1f m; %.1f m free beside it, it needs %.1f m; looked at up to %.1f m aside); ", std::fabs(way[side].right), curveFor(way[side].right), way[side].first,
                     beside[side], needs, upTo[side]);
            said += (side == 0 ? "to the left: " : "to the right: ") + why[side] + text;
        }
        const Touch t = touch(mine, true, kBackAll + kBackSpare);
        snprintf(text, sizeof text, "behind the car %.1f m are free, it went back %.1f m of %.0f m", t.any ? t.metres : kBackAll + kBackSpare, g.backAll, kBackAll);
        return host::logLine(said + text), false;
    }
    const int side = !free[1] || (free[0] && std::fabs(way[0].right) <= std::fabs(way[1].right)) ? 0 : 1;
    g.round = true, g.stands = false, g.rounding = Rounding{}, g.rounding.way = way[side], g.rounding.left = side == 0, g.roundFrom = s.car, g.roundHeading = heading;
    snprintf(text, sizeof text, "VINCO: auto-drive: goes round it by itself, to the %s: %.1f m aside, %.1f m on, then %.1f m on; the least is %.1f m aside", side == 0 ? "left" : "right", std::fabs(way[side].right), way[side].first, way[side].last, std::fabs(way[side].least));
    host::logLine(text);
    if (driveRound(false)) return true;
    g.round = false;
    return false;
}
// True: it is still on its way round.
bool goOnRound(const Seen& s) {
    const Touch t = touch(frameOf(g.car), false, kRoundTouch);
    const Place now = placeOf(g.roundFrom, g.roundHeading, s.car);
    const Going is = goRound(g.rounding, now, s.passed, !t.any);
    if (is == Going::goesOn) {
        if (std::exchange(g.resend, false)) g.d.pace = kRoundPace, sendGear();
        return true;
    }
    if (is == Going::second && driveRound(true)) return true;
    g.round = false;
    char text[180];
    snprintf(text, sizeof text, "VINCO: auto-drive: %s: %.1f m on and %.1f m to the %s after %.1f s%s", is == Going::done ? "is round it" : "did not get round it", now.ahead, std::fabs(now.right), now.right < 0.f ? "left" : "right",
             static_cast<float>(g.rounding.went) / 1000.f, t.any ? ", something is at the bumper" : "");
    host::logLine(text);
    if (is != Going::done) clearTasks(g.you);  // the straight way must not go on
    g.d.pace = paceNow(g.d);
    return false;
}

bool hands() {  // on the wheel: keyDown and keyHeld say no while another window is in front
    if (host::menuOpen()) return false;
    return host::keyDown('W') || host::keyDown('S') || host::keyHeld(VK_GAMEPAD_RIGHT_TRIGGER) || host::keyHeld(VK_GAMEPAD_LEFT_TRIGGER);
}

void takeGear(Drive& d, const Gear& gear) {
    g.indicators = gear.indicators, g.park = gear.park;
    if (!g.indicators) g.blinking = Blinking{}, g.hasHeading = false;
    d.style = styleOf(gear.style);
    d.chosen = kMph * (std::isfinite(gear.mph) ? std::clamp(gear.mph, kSlowest, kFastest) : Gear{}.mph);
}

void lookAtTurn(const Seen& s) {
    if (!g.indicators) return;
    const float heading = headingOf(g.car);
    if (!called() || !std::isfinite(heading)) return void(g.hasHeading = false);
    // The first look, a hitch and a jump say nothing about a turn.
    if (g.hasHeading && s.passed < kLongestLook) blink(g.blinking, heading, g.heading, s.speed, s.passed);
    g.hasHeading = true, g.heading = heading;
}

// At the goal: a free place on the right side of the road, a little ahead. False: there is none, or the road cannot be told; then it ends here.
bool beginParking(const Seen& s) {
    const float heading = headingOf(g.car);
    if (!called()) return false;
    RoadPoint road;
    float along = 0.f;
    if (!roadAt(s.car, s.car.z, &road.at, &road.heading) || !roadAlong(road, s.car, heading, &along)) return host::logLine("VINCO: auto-drive: no parking: no straight road here"), false;
    for (int i = 0; i < kParkPlaces; ++i) {
        Vector3 place = parkPlace(road, along, s.car, i);
        RoadPoint there;
        if (!roadAt(place, s.car.z, &there.at, &there.heading) || !sameRoad(there, along, place)) continue;
        place.z = there.at.z;
        if (taken(place, g.car)) continue;
        g.parking = Parking{true, place, 0};
        g.d.pace = kParkPace, g.d.task = Task::place, g.d.passing = false;
        g.given = true;
        driveTo(g.you, g.car, place, kParkPace, flagsNow(), 1.f);
        if (!called()) return g.parking = Parking{}, false;
        sendGear();
        char text[120];
        snprintf(text, sizeof text, "VINCO: auto-drive: parking %.0f m ahead, place %d", between(s.car, place), i + 1);
        return host::logLine(text), true;
    }
    return host::logLine("VINCO: auto-drive: no parking: no free place"), false;
}
// There, and no place to park: only let go of, the car would roll on with nobody at the pedals (2026-12-28, question 714: 4 m/s). False: it
// stands already, or it cannot be asked for; then it ends here.
void brake(float speed) { bringToHalt(g.car, std::clamp(speed * speed / (2.f * kMeasures.braking), 2.f, 12.f), 1); }
bool beginHalt(const Seen& s) {
    if (s.speed < kStandsStill || !s.atWheel || !s.alive || !host::nativeExists(0x61CD95DFD9F4170Full) || !host::nativeExists(0x0225E7D183F9CCF4ull)) return false;
    clearTasks(g.you);  // or the task drives against it
    g.given = false, g.parking = Parking{}, g.blinking = Blinking{};
    brake(s.speed);
    if (!called()) return false;
    g.halt = true, g.haltMs = g.haltAsked = 0;
    char text[80];
    snprintf(text, sizeof text, "VINCO: auto-drive: there, it brakes to a stand from %.1f m/s", s.speed);
    return host::logLine(text), true;
}
void goOnHalt(const Seen& s) {
    constexpr uint32_t kAgain = 2000, kMost = 8000;  // ms
    if (!s.atWheel) return sayOff(wordsFor(End::leftWheel), false);
    if (!s.alive) return host::logLine("VINCO: auto-drive: you died"), off(false);
    g.haltMs += s.passed;
    if (s.speed >= kStandsStill && g.haltMs < kMost) {
        if (g.haltMs - g.haltAsked >= kAgain) g.haltAsked = g.haltMs, brake(s.speed);
        return;
    }
    host::logLine(s.speed < kStandsStill ? "VINCO: auto-drive: the car stands" : "VINCO: auto-drive: the car does not come to a stand");
    sayOff(wordsFor(End::arrived), true);
}
void goOnParking(const Seen& s, uint64_t now) {
    if (!s.atWheel) return sayOff(wordsFor(End::leftWheel), false);
    if (!s.alive) return host::logLine("VINCO: auto-drive: you died"), off(false);
    g.d.metres = between(s.car, g.parking.place);
    const Parked p = park(g.parking, s.car, s.speed, s.passed);
    if (p == Parked::goesOn) {
        if (std::exchange(g.resend, false)) sendGear();
        return;
    }
    if (p == Parked::stands) g_flash = {g.car, now + kParkFlash};
    host::logLine(p == Parked::stands ? "VINCO: auto-drive: parked" : "VINCO: auto-drive: parking took too long");
    if (p != Parked::stands && beginHalt(s)) return;
    sayOff(wordsFor(End::arrived), true);
}

}  // namespace

// ---- Driving ----------------------------------------------------------------------------------------------------------
Way way() { return g.on ? g.d.way : Way::none; }

Answer start(Way way, const Gear& gear) {
    const auto no = [](Outcome outcome, const char* why) { return Answer{outcome, 0, std::string("Auto-drive: ") + why}; };
    if (way != Way::waypoint && way != Way::cruise) return stop(nullptr);
    const Ped you = host::me();
    const Vehicle car = host::myVehicle();
    if (!present()) return no(Outcome::busy, "not while the game loads or shows a scene");
    if (!you.valid() || !exists(car) || dead(you)) return no(Outcome::refused, "sit in a vehicle first");
    if (driverOf(car) != you) return no(Outcome::refused, "sit in the driver's seat");

    const Under before = g;  // a refusal leaves a drive that is under way as it is
    const uint64_t now = GetTickCount64();
    g = Under{};
    g.handsFrom = now + kHandsAfter, g.nextLook = now + kLook;
    g.you = you, g.car = car, g.d.way = way;
    takeGear(g.d, gear);
    Seen s;
    const bool read = look(now, &s);
    if (!read || !s.atWheel || !s.alive || (way == Way::waypoint && s.waypoint != moving::Waypoint::found)) {
        g = before;
        if (read && s.atWheel && s.alive) return no(s.waypoint == moving::Waypoint::none ? Outcome::refused : Outcome::unreadable, "set a waypoint on the map first");
        return no(Outcome::unreadable, "sit in a vehicle first");
    }
    const Step step = next(g.d, s);
    if (step.end != End::none) {  // you stand there already
        if (before.on) g = before, off(true);
        g = Under{};
        return no(Outcome::nothing, wordsFor(step.end));
    }
    g.given = before.given || g_owed.is;  // the one before is still with you, until this one takes its place
    g_owed = Owed{}, g_flash = Flash{};
    g.on = true, g_ended.clear();
    g.late = !underWay();  // the row was chosen over the game's map or its pause menu
    if (!g.late && !giveTask()) return off(true), no(Outcome::failed, kNotTaken);
    return {Outcome::done, 0, way == Way::waypoint ? "Auto-drive: on the way to your waypoint (W or S takes over)" : "Auto-drive: cruising (W or S takes over)"};
}

void retune(const Gear& gear) {
    if (!g.on) return;
    takeGear(g.d, gear);
    if (g.halt) return;
    g.d.pace = g.parking.on ? kParkPace : g.round ? kRoundPace : paceNow(g.d);
    g.resend = !underWay() || !atWheel(g.you, g.car);  // then the next look does it, or finds that it is over
    if (!g.resend) sendGear();
}

Answer stop(const char* why) {
    if (!g.on) return {Outcome::nothing, 0, why ? "Auto-drive: it is off" : ""};
    off(true);
    return {Outcome::done, 0, why ? std::string("Auto-drive: ") + why : std::string()};
}

void tick(uint64_t now) {
    if (g_flash.until && now >= g_flash.until) g_flash = Flash{};
    if (!g.on) {
        if (g_owed.is && now >= g_owed.nextLook) g_owed.nextLook = now + kLook, takeBack();
        return;
    }
    // The keys in every tick: a short tap on the brake must not fall between two looks. Also in a film. In the game's pause they move and
    // zoom its map, where a new waypoint is set, and the car stands: a key that is still down a moment after it counts again.
    if (host::worldStands()) g.handsFrom = now + kHandsAfter;
    else if (now >= g.handsFrom && hands()) return sayOff("you took the wheel", true);
    if (g.back && now >= g.nextPush && underWay() && atWheel(g.you, g.car)) g.nextPush = now + 50, push(g.car, -kBackPace);
    if (now < g.nextLook) return;
    g.nextLook = now + kLook;
    if (!underWay()) {  // a load, a scene, a change of characters, a pause: nothing here is yours to judge
        g.lastLook = 0, g.hasTimer = false, g.hasHeading = false;
        return;
    }
    // Whoever is getting out is given nothing, it would sit him down again. Is he out, the next look finds that he left the wheel.
    if (g.leaving < kGettingOut && host::me() == g.you && exists(g.car) && gettingOut(g.you, g.car)) return void(++g.leaving);
    if (g.leaving < kGettingOut) g.leaving = 0;
    Seen s;
    if (!look(now, &s)) return;
    if (g.halt) return goOnHalt(s);
    if (g.parking.on) return goOnParking(s, now);
    bool wentBack = false;
    if (g.back && s.atWheel && s.alive) {
        if (goOnBack(s)) return;
        wentBack = true;
        if (beginRound(s)) return;
    }
    if (g.round && s.atWheel && s.alive) {
        if (goOnRound(s)) return;
        wentBack = true;  // the task for the way on is given anew
    }
    g.back = g.round = false;
    const Task before = g.d.task;
    const Step step = next(g.d, s);
    if (step.end == End::none && g.d.task != before) {  // why now
        char text[200];
        if (g.d.on.any) snprintf(text, sizeof text, "VINCO: auto-drive: another task: %.0f m as the crow flies, the line %s, %.0f m and %d points of it left, %.0f m beside it, try %d", g.d.metres, g.d.lineThere ? "is there" : "is gone", g.d.on.left, g.d.on.points, g.d.on.off, g.d.tries + 1);
        else snprintf(text, sizeof text, "VINCO: auto-drive: another task: %.0f m as the crow flies, the line could never be read, try %d", g.d.metres, g.d.tries + 1);
        host::logLine(text);
    }
    if (step.end == End::none) lookAtTurn(s);
    if (step.end == End::arrived && g.park && !g.late && beginParking(s)) return;
    if (step.end == End::arrived && !g.late && beginHalt(s)) return;
    if (step.end == End::died) {
        host::logLine("VINCO: auto-drive: you died");
        return off(false);
    }
    if (step.end != End::none) return sayOff(wordsFor(step.end), step.end != End::leftWheel);
    if (step.back) return beginBack(s);
    if (wentBack && !step.give) {
        if (!giveTask()) return sayOff(kNotTaken, true);
    } else if (g.late) {
        g.late = false;
        if (!giveTask()) return sayOff(kNotTaken, true);
    } else if (step.give) giveTask();
    else if (g.resend || step.style) sendGear();
    else if (step.pace) setPace(g.you, g.d.pace);
    g.resend = false;
}

Shown shown() {
    if (!g.on) return {};
    return {g.d.way, g.d.way == Way::waypoint && g.d.begun ? g.d.metres : -1.f, g.d.pace / kMph, g.d.tries, g.stands, g.ahead, g.back, g.round};
}
const std::string& lastEnd() { return g_ended; }

Lamps lamps() {
    if (g.on && g.indicators) return {g.car, g.parking.on ? Turn::right : g.blinking.on, false};  // it pulls over to the right
    if (!g.on && g_flash.until) return {g_flash.car, Turn::none, true};
    return {};
}

Held held() { return g.on && g.given ? Held{g.you, g.car} : g_owed.is ? Held{g_owed.you, g_owed.car} : Held{}; }
void takeOver(const Held& left) {
    if (g.on || !left.you.valid()) return;  // a drive of this menu has taken its place
    g_owed = Owed{};
    g_owed.is = true, g_owed.you = left.you, g_owed.car = left.car, g_owed.say = left.car.valid();
}

void startAnew() { g = Under{}, g_owed = Owed{}, g_flash = Flash{}, g_ended.clear(); }

}  // namespace vinco::autodrive
