#include "autodrive.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include "../../sdk/vinco/invoke.h"
#include "../host.h"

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
            if (!d.begun || between(s.waypointAt, d.waypoint) > m.newGoal) d.waypoint = d.goal = s.waypointAt, d.hasRoad = d.hasFar = false, anew = true;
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
        if (d.gone >= m.noWaypoint && !(d.task == Task::place && d.metres <= m.block)) return over(End::noWaypoint);
    }

    if (anew) {
        d.begun = out.give = true;
        d.task = !waypoint ? Task::around : d.metres <= m.block ? Task::place : Task::line;
        d.anchor = s.car, d.stood = 0, d.tries = d.rounds = 0;
        d.mark = d.least = d.metres, d.driven = 0.f;
    } else {
        // Does it get away from here? Standing and shuffling to and fro are the same.
        if (between(s.car, d.anchor) >= m.free) {
            d.anchor = s.car, d.stood = 0, d.tries = 0;
        } else {
            d.stood += s.passed;
            const bool light = d.tries == 0 && (flagsOf(d.style) & kStopAtLights) != 0;
            if (d.stood >= (light ? m.redLight : m.stand)) {
                if (d.tries >= m.tries) return over(End::stuck);
                ++d.tries, d.stood = 0, out.give = true;
            }
        }
        if (waypoint) {
            // Does it come nearer? Counted in metres driven, so standing at a light costs nothing.
            d.driven += moved;
            d.least = std::min(d.least, d.metres);
            if (d.metres <= d.mark - m.nearer) d.mark = d.metres, d.driven = 0.f, d.rounds = 0;
            const bool astray = d.driven >= std::clamp(d.mark * m.detourShare, m.detour, m.detourMost);
            const bool past = d.least < 3.f * m.block && d.metres > d.least + m.block;  // it was close by and leads away again
            if (d.task == Task::line) {
                if (astray || past || d.metres <= m.block) {
                    d.task = Task::place, out.give = true;
                    d.mark = d.metres, d.driven = 0.f, d.stood = 0;
                }
            } else if (astray) {  // round and round a goal that cannot be reached
                if (++d.rounds > m.tries) return over(End::stuck);
                d.mark = d.metres, d.driven = 0.f, out.give = true;
            } else if (otherRoad) {
                out.give = true;
            }
        }
    }

    const float pace = paceNow(d, m);
    if (out.give) d.pace = pace;
    else if (std::fabs(pace - d.pace) >= m.paceStep) d.pace = pace, out.pace = true;
    return out;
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
bool dead(Entity e) { return vh::invoke<bool>(0x18AFB44582A4E077ull, e); }                    // IS_ENTITY_DEAD
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }   // GET_ENTITY_COORDS
float speedOf(Entity e) { return vh::invoke<float>(0x5ACC207E04945AEFull, e); }               // GET_ENTITY_SPEED
Ped driverOf(Vehicle car) { return vh::invoke<Ped>(0x8F49AC9944BF22DDull, car, -1); }         // GET_PED_IN_VEHICLE_SEAT
bool gettingOut(Ped p, Vehicle car) {                                                         // IS_PED_EXITING_TRANSPORT
    return host::nativeExists(0x9FEA8FB799F9C643ull) && vh::invoke<bool>(0x9FEA8FB799F9C643ull, p, car);
}
void clearTasks(Ped p) { vh::invoke<void>(0xE9500D321E10C3EDull, p, FALSE, FALSE); }          // CLEAR_PED_TASKS
void setStyle(Ped p, uint32_t flags) { vh::invoke<void>(0x827750982531E41Cull, p, flags); }   // SET_DRIVE_TASK_DRIVING_STYLE
void setPace(Ped p, float pace) { vh::invoke<void>(0x82CE26F7A3647B42ull, p, pace); }         // SET_DRIVE_TASK_CRUISE_SPEED
void driveAround(Ped p, Vehicle car, float pace, uint32_t flags, bool line) {                 // TASK_VEHICLE_DRIVE_WANDER
    vh::invoke<void>(0x62CC82FFB7FEBD6Aull, p, car, pace, flags, line ? TRUE : FALSE);
}
void driveTo(Ped p, Vehicle car, Vector3 goal, float pace, uint32_t flags, float stopAt) {    // TASK_VEHICLE_DRIVE_TO_COORD
    vh::invoke<void>(0x9A6288581D5D55D0ull, p, car, goal, pace, 0, 0u, flags, stopAt, 0.f);
}

// The road nearest to a place. The height that is asked at counts, and a waypoint has none: asked with its own, the car's and the
// ground's there, and of the answers the nearest one on the map is taken.
bool roadAt(const Vector3& place, float carHeight, Vector3* out) {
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
        if (!found || away < best) found = true, best = away, *out = {at.x, at.y, at.z, 0.f};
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
} g;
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
    if (back && g.given) g_owed.is = true, g_owed.you = g.you, g_owed.car = g.car;
    g = Under{};
    host::logLine("VINCO: auto-drive: off");
    takeBack();
}
void sayOff(const char* why, bool back) {
    off(back);
    host::notify(std::string("Auto-drive: ") + why);
}

const char* wordsFor(End end) {
    switch (end) {
    case End::leftWheel: return "stopped, you left the wheel";
    case End::noWaypoint: return "ended, no waypoint is set any more";
    case End::arrived: return "you have arrived";
    case End::stuck: return "stopped, the car is stuck";
    case End::died: case End::none: break;
    }
    return "";
}

uint32_t flagsNow() { return flagsOf(g.d.style) | (g.d.task == Task::line ? kAlongTheLine : 0u); }
void sendGear() { setStyle(g.you, flagsNow()), setPace(g.you, g.d.pace); }

bool giveTask() {
    const Drive& d = g.d;
    const bool line = d.task == Task::line;
    g.given = true;  // also when the game says no: what it did with it is not known
    if (d.task == Task::place) driveTo(g.you, g.car, d.goal, d.pace, flagsNow(), kMeasures.stopShort);
    else driveAround(g.you, g.car, d.pace, flagsNow(), line);
    const bool given = called();
    sendGear();  // once more, so that a task of the same kind which still runs has them, too
    const char* const way = line ? "along the line on the map" : d.task == Task::around ? "around" : d.hasRoad ? "to the road by the waypoint" : "to the waypoint itself";
    char left[32] = "no goal", text[200];
    if (d.way == Way::waypoint) snprintf(left, sizeof left, "%.0f m left", d.metres);
    snprintf(text, sizeof text, "VINCO: auto-drive: %s, %s, %.0f mph, %s, try %d%s", way, left, d.pace / kMph, styleName(d.style), d.tries + d.rounds + 1, given ? "" : ": the game did not take it");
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
        if (g.d.way == Way::waypoint) {
            s.waypoint = moving::waypointPlace(&s.waypointAt);
            const bool found = s.waypoint == moving::Waypoint::found;
            if (!g.d.begun && !found) return *out = s, true;
            const Vector3 place = found ? s.waypointAt : g.d.waypoint;
            if (now >= g.nextRoad || between(place, g.askedFor) > kMeasures.newGoal) {
                g.nextRoad = now + kAskRoad, g.askedFor = place;
                s.road = roadAt(place, s.car.z, &s.roadAt);
            }
        }
    }
    *out = s;
    return true;
}

bool hands() {  // on the wheel: keyDown and keyHeld say no while another window is in front
    if (host::menuOpen()) return false;
    return host::keyDown('W') || host::keyDown('S') || host::keyHeld(VK_GAMEPAD_RIGHT_TRIGGER) || host::keyHeld(VK_GAMEPAD_LEFT_TRIGGER);
}

void takeGear(Drive& d, const Gear& gear) {
    d.style = styleOf(gear.style);
    d.chosen = kMph * (std::isfinite(gear.mph) ? std::clamp(gear.mph, kSlowest, kFastest) : Gear{}.mph);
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
    g_owed = Owed{};
    g.on = true;
    g.late = !underWay();  // the row was chosen over the game's map or its pause menu
    if (!g.late && !giveTask()) return off(true), no(Outcome::failed, wordsFor(End::stuck));
    return {Outcome::done, 0, way == Way::waypoint ? "Auto-drive: on the way to your waypoint (W or S takes over)" : "Auto-drive: cruising (W or S takes over)"};
}

void retune(const Gear& gear) {
    if (!g.on) return;
    takeGear(g.d, gear);
    g.d.pace = paceNow(g.d);
    g.resend = !underWay() || !atWheel(g.you, g.car);  // then the next look does it, or finds that it is over
    if (!g.resend) sendGear();
}

Answer stop(const char* why) {
    if (!g.on) return {Outcome::nothing, 0, why ? "Auto-drive: it is off" : ""};
    off(true);
    return {Outcome::done, 0, why ? std::string("Auto-drive: ") + why : std::string()};
}

void tick(uint64_t now) {
    if (!g.on) {
        if (g_owed.is && now >= g_owed.nextLook) g_owed.nextLook = now + kLook, takeBack();
        return;
    }
    // The keys in every tick: a short tap on the brake must not fall between two looks. Also in a film. In the game's pause they move and
    // zoom its map, where a new waypoint is set, and the car stands: a key that is still down a moment after it counts again.
    if (host::worldStands()) g.handsFrom = now + kHandsAfter;
    else if (now >= g.handsFrom && hands()) return sayOff("you took the wheel", true);
    if (now < g.nextLook) return;
    g.nextLook = now + kLook;
    if (!underWay()) {  // a load, a scene, a change of characters, a pause: nothing here is yours to judge
        g.lastLook = 0, g.hasTimer = false;
        return;
    }
    // Whoever is getting out is given nothing, it would sit him down again. Is he out, the next look finds that he left the wheel.
    if (g.leaving < kGettingOut && host::me() == g.you && exists(g.car) && gettingOut(g.you, g.car)) return void(++g.leaving);
    if (g.leaving < kGettingOut) g.leaving = 0;
    Seen s;
    if (!look(now, &s)) return;
    const Step step = next(g.d, s);
    if (step.end == End::died) {
        host::logLine("VINCO: auto-drive: you died");
        return off(false);
    }
    if (step.end != End::none) return sayOff(wordsFor(step.end), step.end != End::leftWheel);
    if (g.late) {
        g.late = false;
        if (!giveTask()) return sayOff(wordsFor(End::stuck), true);
    } else if (step.give) giveTask();
    else if (g.resend) sendGear();
    else if (step.pace) setPace(g.you, g.d.pace);
    g.resend = false;
}

Held held() { return g.on && g.given ? Held{g.you, g.car} : g_owed.is ? Held{g_owed.you, g_owed.car} : Held{}; }
void takeOver(const Held& left) {
    if (g.on || !left.you.valid()) return;  // a drive of this menu has taken its place
    g_owed = Owed{};
    g_owed.is = true, g_owed.you = left.you, g_owed.car = left.car, g_owed.say = left.car.valid();
}

void startAnew() { g = Under{}, g_owed = Owed{}; }

}  // namespace vinco::autodrive
