// Versions of vehicles, the look of a patrol car, the siren, trackers and locks, against a made-up world: cars that are lists of parts,
// presets that replace the whole list, cars that take a while to appear and to go, vanish, or cannot be read.
// Argument: the folder of the source, for the languages.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/features/fleet.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/spoken.h"

namespace fleet = vinco::fleet;
namespace carparts = vinco::carparts;
namespace goods = vinco::goods;
using goods::joaat;
using vinco::carcare::Parts;

namespace {

VincoHook g_table;
constexpr Entity kYou{1, 0x100}, kCar{2, 0x200}, kNobody{};
constexpr uint64_t kBrigade = 0x813B4B530E463889ull, kStanier = 0xBF0A70C52349C98Full, kAmbulance = 0x3B0670BEA7102573ull, kTruck = 0x5555, kPlain = 0x6666, kFireEngine = 0x9F174535F0776A5Bull;

// parts of the made-up world: one of the car's own for each place, police ones, others
enum : uint32_t { kRims = 0x10, kTyres, kDoors, kRoof, kBonnet, kBoot, kFrontBumper, kBody, kPaint, kPoliceBar = 0x30, kPoliceDoors, kPolicePaint, kPoliceRadio, kLawn = 0x40, kMount, kPushBar };
constexpr uint32_t kSound = 0xE98F6CA0, kRadio = 0x4FD248B1, kLight = 0xECEABCD5, kPlate = 0x8B99F1D5, kPlainTracker = 0x8BC8BE8D, kArmyTracker = 0x6CFDDD3E, kNewTracker = 0x99;
constexpr uint32_t kSign = joaat("stanierg2_sign_taxi_cv_02");
constexpr uint32_t kPatrolA = 0xA1, kPatrolB = 0xA2, kBare = 0xA3, kArmy = 0xA4, kShow = 0xA5, kMission = 0xA6, kHospital = 0xA7, kPushed = 0xA8, kNothing = 0xA9;

constexpr float kGround = 29.4f, kStands = 30.f;  // of the road, and of the middle of a car that stands on it

const Parts kWhole{kRims, kTyres, kDoors, kRoof, kBonnet, kBoot, kFrontBumper, kBody, kPaint};

struct Car {
    uint64_t model = kStanier;
    std::set<uint32_t> parts{kWhole.begin(), kWhole.end()};
    Vector3 at{10, 20, kStands};
    float heading = 1.f, speed = 0;
    bool seen = true, solid = true, still = false, awake = false, readable = true, stolen = true, owned = false;
    int unlocks = 0;
    Ped driver{};
};
struct World {
    uint64_t now = 1000;
    std::map<uint64_t, Car> cars;
    std::map<uint32_t, uint32_t> places;
    std::map<uint32_t, uint64_t> tickets;  // -> when it is there
    std::map<uint32_t, uint64_t> asked;    // -> model
    std::map<uint32_t, Vector3> askedAt;
    std::set<uint32_t> refused;            // parts no car takes
    std::set<uint32_t> stuck;              // parts no car gives away
    std::map<uint32_t, uint32_t> alsoWith;  // part -> one that comes along
    std::vector<std::string> said;
    std::string log;
    uint64_t next = 0x900;
    uint32_t nextTicket = 1;
    int made = 0, orders = 0, remembered = 0, registered = 0;
    uint64_t goesAfter = 60;               // a deleted car is there that much longer
    std::map<uint64_t, uint64_t> going;    // car -> when it goes
    bool hangs = false;                    // a car stays in the air also when it is awake
    bool studio = false;                   // the camera of one of our studios films
    bool playing = true, noTickets = false, failing = false, cannotSeat = false, cannotDelete = false, unreadableNew = false;
    std::string partsOff;     // the menu has given the list up, and why
    bool listThere = true;
    std::string last() const { return said.empty() ? std::string() : said.back(); }
} g;
std::set<std::string> g_spoken;  // in the whole run

std::vector<carparts::Preset> g_presets;
std::vector<uint32_t> g_named{0x801};
std::vector<goods::Good> g_goods{{0x801, 0, 0, 0, kShow, goods::Group::none, true}};
unsigned g_version = 0;

std::string modelName(uint64_t model) {
    switch (model) {
    case kBrigade: return "Brigade (brigade)";
    case kStanier: return "Stanier G2 (stanierg2)";
    case kAmbulance: return "Ambulance (ambulance)";
    case kTruck: return "Barracks (barracks)";
    case kPlain: return "'64 Coquette (coquette)";
    default: return "Vehicle 0x1234";
    }
}
uint32_t placeIn(uint32_t part) {
    const auto at = g.places.find(part);
    return at == g.places.end() ? 0 : at->second;
}
void world() {
    g = World();
    g.places = {{kRims, joaat("wheels")}, {kTyres, joaat("tyre_presets")}, {kDoors, joaat("doors")}, {kRoof, joaat("roof")}, {kBonnet, joaat("bonnet")}, {kBoot, joaat("boot")},
                {kFrontBumper, joaat("bumper_f")}, {kBody, 0x63E56DDF}, {kPaint, joaat("paint")}, {kPoliceBar, joaat("sirens_roof")}, {kPoliceDoors, joaat("doors")}, {kPolicePaint, joaat("paint")},
                {kPoliceRadio, joaat("inside")}, {kPushBar, joaat("bullbars")}, {kMount, joaat("mounts")}, {kLawn, joaat("seat")}, {kSound, 0x51}, {kRadio, 0x52}, {kLight, 0x53}, {kPlate, 0x54},
                {kPlainTracker, joaat("tracker")}, {kArmyTracker, joaat("tracker")}, {kNewTracker, joaat("tracker")}, {kSign, 0x55}};
    g.cars[kCar.b].driver = kYou;
    // by model, as the game's list comes
    const std::vector<uint32_t> patrol{kRims, kTyres, kPoliceDoors, kRoof, kBonnet, kBoot, kFrontBumper, kBody, kPolicePaint, kPoliceBar, kPoliceRadio, kSound, kRadio, kLight, kPlate, kPlainTracker};
    std::vector<uint32_t> pushed = patrol;
    pushed.erase(std::remove(pushed.begin(), pushed.end(), static_cast<uint32_t>(kFrontBumper)), pushed.end()), pushed.push_back(kPushBar);
    g_presets = {{kArmy, kTruck, {kRims, kBody, kArmyTracker}},
                 {kShow, kPlain, {kRims, kTyres, kDoors, kRoof, kBonnet, kBoot, kFrontBumper, kBody, 0x71, 0x72, 0x73, 0x74, kLawn}},
                 {kMission, kPlain, {kRims, kBody, kPaint}},
                 {kNothing, kPlain, {}},
                 {kHospital, kAmbulance, {kRims, kSound, kLight}},
                 {kPatrolA, kBrigade, patrol},
                 {kPushed, kBrigade, pushed},
                 {kPatrolB, kStanier, patrol},
                 {kBare, 0x7777, {kPoliceBar, kSound, kRadio, kLight, kPlate, kPoliceRadio, kPolicePaint, kPlainTracker}}};
    ++g_version;
    fleet::startAnew(), vinco::carcare::startAnew();
    vinco::carcare::useKinds([](uint64_t) { return vinco::carcare::Kind::car; });
    fleet::tick(g.now, modelName);
}
void turnOfTheWorld() {
    for (auto it = g.going.begin(); it != g.going.end();) {
        if (g.now < it->second) ++it;
        else g.cars.erase(it->first), it = g.going.erase(it);
    }
    for (auto& entry : g.cars)
        if (Car& car = entry.second; car.awake && car.solid && !car.still && car.at.z > kStands && (!g.hangs || car.at.z < kStands + 0.06f)) car.at.z = kStands;
}
void pass(int ms) {
    for (int left = ms; left > 0; left -= 20) g.now += 20, turnOfTheWorld(), fleet::tick(g.now, modelName), fleet::tickOpen(g.now);
}
Car& yours() { return g.cars[kCar.b]; }
Entity mineNow() {
    for (const auto& [id, car] : g.cars)
        if (car.driver == kYou) return {2, id};
    return kNobody;
}
Car* newest() { return g.cars.rbegin()->first == kCar.b ? nullptr : &g.cars.rbegin()->second; }
bool holds(const Car& car, uint32_t part) { return car.parts.count(part) != 0; }
void add(Car& c, uint32_t part) {
    if (g.refused.count(part)) return;
    for (auto it = c.parts.begin(); it != c.parts.end();) it = placeIn(part) && placeIn(*it) == placeIn(part) ? c.parts.erase(it) : std::next(it);
    c.parts.insert(part);
    if (part == kLight) add(c, kMount);  // the light brings its mount along
    if (const auto more = g.alsoWith.find(part); more != g.alsoWith.end()) add(c, more->second);
}
void give(uint64_t* r, float f) { std::memcpy(r, &f, 4); }
float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    const auto at = g.cars.find(c[1]);
    static Car none;
    Car& it = at == g.cars.end() ? none : at->second;
    switch (id) {
    case 0xD1F0E9882BD42914ull: r[0] = at != g.cars.end() || c[1] == kYou.b; break;
    case 0x6DEF2C9A2589560Cull: r[0] = it.model; break;
    case 0x6C660BB25792A0F9ull: std::memcpy(r, &it.at, 12); break;
    case 0x4F1ED7B7E7660CD7ull: {  // from you: the step itself
        Vector3 v{number(c[2]), number(c[2] >> 32), number(c[3])};
        if (at != g.cars.end()) v.x += it.at.x, v.y += it.at.y, v.z += it.at.z;
        std::memcpy(r, &v, 12);
        break;
    }
    case 0x5F709C16F2C4A451ull: give(r, it.at.z - kGround); break;
    case 0x53E25C7ADC65CCAEull: it.at = {number(c[2]), number(c[2] >> 32), number(c[3])}, it.awake = false; break;
    case 0x09931CBB0403BB8Cull: break;
    case 0x0F1DF8CF8EFCEE52ull: it.awake = true; break;
    case 0x91D0AAF83DCF226Aull: give(r, c[1] == kYou.b ? 0.5f : it.heading); break;
    case 0xBA3B9AE430D463F9ull: it.heading = number(c[2]); break;
    case 0x5ACC207E04945AEFull: give(r, it.speed); break;
    case 0x294E68AB82610485ull: it.still = c[2] != 0; break;
    case 0xF6BAC47309907DF6ull: it.solid = c[2] != 0; break;
    case 0x37B27ED0E86B4B03ull: it.seen = c[2] != 0; break;
    case 0xF7D1A79123E63D77ull: case 0xFE1F80AD8D9CCCDAull: break;
    case 0x8F49AC9944BF22DDull: std::memcpy(r, &it.driver, 16); break;
    case 0x61E3F9C208A4F29Dull:
        if (g.cannotSeat) break;
        for (auto& [other, car] : g.cars) car.driver = other == c[3] ? kYou : Ped{};
        break;
    case 0x6641A3E95C5A9BCFull:
        for (const carparts::Preset& preset : g_presets)
            if (preset.id == c[2] && !g.refused.count(preset.id)) it.parts = {preset.parts.begin(), preset.parts.end()};
        break;
    case 0x42E65B68B32C7387ull: {
        Entity e;
        std::memcpy(&e, reinterpret_cast<void*>(c[0]), 16);
        ++g.orders;
        if (!g.cannotDelete) g.going.emplace(e.b, g.now + g.goesAfter);  // the first order counts
        break;
    }
    case 0x200DA36593CD037Eull: it.stolen = c[2] != 0; break;
    case 0x12C6863A44A5C057ull: it.owned = c[2] != 0; break;
    case 0xF8A2AA2669087595ull: ++it.unlocks; break;
    case 0xE0EF4FFB6A7C23C7ull: case 0xEF7185CF3B34C7C6ull: break;
    case 0xBAF45734DD937C4Eull: if (!g.refused.count(static_cast<uint32_t>(c[2])) && !g.stuck.count(static_cast<uint32_t>(c[2]))) it.parts.erase(static_cast<uint32_t>(c[2])); break;
    case 0xAC7E989CA0303B7Aull: r[0] = c[0]; break;
    default: check("no native is called that the test does not know", false, std::to_string(id)); break;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

// ---- What the menu and the game's lists give ----------------------------------------------------------------------------------------
namespace host {
void notify(const std::string& text) { g.said.push_back(text), g_spoken.insert(text); }
void logLine(const std::string& text) { g.log += text + "\n"; }
Ped me() { return kYou; }
Vehicle myVehicle() { return mineNow(); }
bool flying() { return false; }
bool playing() { return g.playing && !g.studio; }  // no in a studio of ours, away() knows better
Away away() { return g.playing ? Away::no : Away::scene; }
Vector3 vec(float x, float y, float z) { return {x, y, z, 0}; }
void placeAt(Entity thing, Vector3 at) { g.cars[thing.b].at = {at.x, at.y, at.z + 0.6f, 0}, g.cars[thing.b].awake = false; }  // as the game did it
void rememberSpawn(const Entity&, const std::string&, uint64_t) { ++g.remembered; }
void moreRegisterVehicle() { ++g.registered; }
}  // namespace host
namespace vinco::goods {
State state(int*, std::string*) { return State::ready; }
unsigned version() { return 1; }
View<uint32_t> tyres() { return {}; }
View<uint32_t> standouts() { return g_named; }
const Good* find(uint32_t hash) {
    for (const Good& good : g_goods)
        if (good.hash == hash) return &good;
    return nullptr;
}
std::string name(uint32_t) { return "Harbour Queen"; }
std::string sortKey(const std::string& words) { return words; }
const Memory& memory() {
    static const Memory none{};
    return none;
}
}  // namespace vinco::goods
namespace vinco::carparts {
State state(int*, std::string* why) {
    if (why) *why = g.partsOff;
    return !g.partsOff.empty() ? State::off : g.listThere ? State::ready : State::reading;
}
unsigned version() { return g_version; }
const Part* find(uint32_t id) {
    static Part found;
    const auto at = g.places.find(id);
    if (at == g.places.end()) return nullptr;
    found = {id, at->second, 8, Group::more};
    return &found;
}
View<Part> inPlace(uint32_t place) {
    static std::vector<Part> list;
    list.clear();
    for (const auto& [part, at] : g.places)
        if (at == place) list.push_back({part, place, 8, Group::more});
    return list;
}
View<Preset> presets() { return g_presets; }
std::vector<const Preset*> presetsOf(uint64_t) { return {}; }
const Preset* preset(uint32_t id) {
    for (const Preset& p : g_presets)
        if (p.id == id) return &p;
    return nullptr;
}
uint64_t record(uint32_t) { return 0; }
std::vector<uint32_t> fitting(uint32_t) { return {}; }
}  // namespace vinco::carparts
namespace vinco::image {
uint64_t at(uint32_t) { return 0; }
bool copyOut(uint64_t, void*, std::size_t) { return false; }
}  // namespace vinco::image

// ---- The menu's rows, as they stand in menu.cpp -----------------------------------------------------------------------------------------
struct MenuRow { struct { std::vector<std::string> texts; } oneOf; };
constexpr int DRIVING_P = 0;
MenuRow g_rows[2];
MenuRow* pageRow(int, const char* label) { return &g_rows[label[0] == 'S']; }
bool g_allowLibrarySpawn = true;
void notify(const std::string& text) { host::notify(text); }
std::string vehicleModelName(uint64_t model) { return modelName(model); }
#define GetTickCount64() g.now
namespace svc {
#include "../menu/forward/K8.fleet.inc"
}
#undef GetTickCount64

namespace {

const fleet::Version* version(const std::string& name) {
    for (const auto& v : fleet::versions())
        if (v.name == name) return &v;
    return nullptr;
}

void lists() {
    using fleet::Kind;
    world();
    check("groups: a part in the place of the sirens", fleet::kindOf({kPaint, kPoliceBar}, placeIn) == Kind::police);
    check("groups: two of the four parts of a siren, one is not enough", fleet::kindOf({kSound, kPlate}, placeIn) == Kind::police && fleet::kindOf({kSound, kPaint}, placeIn) == Kind::other);
    check("groups: the army's tracker", fleet::kindOf({kArmyTracker, kPaint}, placeIn) == Kind::military && fleet::kindOf({kArmyTracker, kPoliceBar}, placeIn) == Kind::police &&
                                            fleet::kindOf({kArmyTracker, kSound}, placeIn) == Kind::other);
    check("groups: nothing of that", fleet::kindOf({kPaint, kRims}, placeIn) == Kind::other && fleet::kindOf({}, placeIn) == Kind::other);
    check("trackers: by their place, so a new one, too", fleet::isTracker(kNewTracker, placeIn) && fleet::isTracker(kPlainTracker, placeIn) && !fleet::isTracker(kPaint, placeIn));
    check("trackers: the six also where no place is known", fleet::isTracker(0x499DEBEC, [](uint32_t) { return 0u; }));

    std::string names;
    for (const auto& v : fleet::versions()) names += v.name + "|";
    check("lists: police, military, taxi, each by name", names == "Ambulance|Police Brigade|Police Stanier G2|Police Vehicle 0x1234|Military Barracks|Taxi Stanier G2|", names);
    check("lists: two presets of one model are one row", version("Police Brigade") && version("Police Brigade")->choices == std::vector<uint32_t>{kPatrolA, kPushed});
    check("lists: a taxi is a sign, not a preset", version("Taxi Stanier G2") && version("Taxi Stanier G2")->choices == std::vector<uint32_t>{kSign} && version("Taxi Stanier G2")->model == kStanier);
    std::string others;
    for (const auto& s : fleet::standouts()) others += s.name + "|";
    check("lists: standouts of the game first, then the versions without a name", others == "Harbour Queen|'64 Coquette, version 1 (3 parts)|'64 Coquette, version 2 (0 parts)|", others);
    const unsigned before = fleet::changes();
    pass(100);
    check("lists: made once", fleet::changes() == before);
    ++g_version, pass(40);
    check("lists: and anew when the game's have changed", fleet::changes() == before + 1);
}

void body() {
    world();
    const Parts before = kWhole;
    Parts bare{kRims, kPoliceBar, kPolicePaint};
    fleet::BodyCheck b = fleet::bodyCheck(before, bare, placeIn);
    check("body: a preset without one", b.places == 7 && b.lost.size() == 7 && b.places >= fleet::kNoBody, std::to_string(b.places));
    Parts bull{kRims, kTyres, kPoliceDoors, kRoof, kBonnet, kBoot, kPushBar, kBody};
    std::sort(bull.begin(), bull.end());
    b = fleet::bodyCheck(before, bull, placeIn);
    check("body: other doors and a bull bar for the bumper are fine", !b.places && b.lost.empty(), std::to_string(b.places));
}

void spawning() {
    world();
    fleet::spawn(*version("Police Brigade"), g.now);
    check("spawn: 7 m ahead, a quarter turn", std::fabs(g.askedAt[1].y - 7.f) < 0.01f && g.asked[1] == kBrigade);
    fleet::spawn(*version("Police Brigade"), g.now);
    check("spawn: one at a time", g.last() == "Service versions: the last one is still being built" && g.tickets.size() == 1, g.last());
    pass(3000);
    Car* car = newest();
    check("spawn: the police version without a tracker", car && holds(*car, kPoliceBar) && !holds(*car, kPlainTracker) && g.last() == "Police Brigade (1 of 2) is here (no tracker)", g.last());
    check("spawn: yours, not stolen, on the list of the menu", car && car->owned && !car->stolen && g.remembered == 1 && std::fabs(car->heading - 2.0708f) < 0.001f);
    fleet::spawn(*version("Police Brigade"), g.now), pass(3000);
    check("spawn: again, the next preset", newest() && holds(*newest(), kPushBar) && !holds(*newest(), kFrontBumper) && g.last().find("(2 of 2)") != std::string::npos, g.last());

    world();
    g.refused.insert(kPlainTracker);
    fleet::spawn(*version("Police Stanier G2"), g.now), pass(3000);
    check("spawn: a tracker that stays is said", g.last() == "Police Stanier G2 is here, 1 tracker part(s) stayed on (log)", g.last());
    world();
    g.refused.insert(kPatrolB);
    fleet::spawn(*version("Police Stanier G2"), g.now), pass(3000);
    check("spawn: the game left the normal version", g.last() == "Police Stanier G2: the game left the normal version (log)", g.last());
    world();
    fleet::spawn(*version("Police Vehicle 0x1234"), g.now), pass(3000);
    check("spawn: a lost body is put back", newest() && holds(*newest(), kBody) && holds(*newest(), kDoors) && holds(*newest(), kPoliceBar) && g.last().find("is here") != std::string::npos, g.last());
    world();
    for (const uint32_t part : {kTyres, kDoors, kRoof, kBonnet, kBody}) g.refused.insert(part);
    fleet::spawn(*version("Police Vehicle 0x1234"), g.now), pass(3000);
    check("spawn: a version without a body goes again", !newest() && g.last() == "Police Vehicle 0x1234: this version has no body in the game - it was taken away again", g.last());
    world();
    fleet::spawn(*version("Taxi Stanier G2"), g.now), pass(3000);
    check("spawn: a taxi is the normal car with a sign", newest() && holds(*newest(), kSign) && holds(*newest(), kBody) && holds(*newest(), kPaint) && newest()->parts.size() == kWhole.size() + 1, g.last());
    world();
    fleet::spawn(fleet::standouts().front(), g.now), pass(3000);
    check("spawn: a standout", newest() && holds(*newest(), kLawn) && g.last() == "Harbour Queen is here (no tracker)", g.last());
    world(), g.failing = true;
    fleet::spawn(fleet::standouts().front(), g.now), pass(1000);
    check("spawn: the game refuses", g.last() == "Standout: Harbour Queen could not be spawned (log)" && !fleet::busy(), g.last());
    world(), g.noTickets = true;
    fleet::spawn(*version("Police Brigade"), g.now);
    check("spawn: no place for one more", g.last() == "Service versions: Police Brigade (1 of 2) could not be spawned (log)" && !fleet::busy(), g.last());
    world(), g.unreadableNew = true;
    fleet::spawn(*version("Police Brigade"), g.now), pass(5000);
    check("spawn: a car that cannot be read stays as it is", newest() && !fleet::busy() && g.last().find("could not be read") != std::string::npos, g.last());
    world();
    fleet::spawn(*version("Police Brigade"), g.now), pass(700);
    g.cars.erase(g.cars.rbegin()->first), pass(2000);
    check("spawn: a car that goes meanwhile ends it", !fleet::busy() && g.last().find("went away") != std::string::npos, g.last());
}

bool alone() { return g.cars.size() == 1 && !fleet::busy(); }  // no hidden car is left

void look() {
    world();
    const auto kit = yours().parts;
    fleet::policeLook(g.now);
    pass(500);
    Car* copy = newest();
    check("look: a reload would know the copy", fleet::helpers().size() == 1 && g.cars.count(fleet::helpers()[0].b) && fleet::helpers()[0] != kCar);
    check("look: the copy is out of sight", copy && !copy->seen && !copy->solid && copy->still && std::fabs(copy->at.z - 70.f) < 0.01f);
    pass(3000);
    check("look: the parts are on, no tracker, the copy is gone", alone() && holds(yours(), kPoliceBar) && holds(yours(), kPolicePaint) && holds(yours(), kSound) && !holds(yours(), kPlainTracker) &&
                                                                     holds(yours(), kBody) && g.last().find("Police look: 8 of 8 patrol parts on") == 0, g.last());
    check("look: no helper afterwards", fleet::helpers().empty());
    const auto nothingDone = [&](const char* how, const char* words) {
        check(std::string("look: ") + how, alone() && yours().parts == kit && g.last().find(words) != std::string::npos, g.last() + " cars " + std::to_string(g.cars.size()));
    };
    world(), g.failing = true, fleet::policeLook(g.now), pass(3000), nothingDone("no copy", "could not be spawned");
    world(), g.noTickets = true, fleet::policeLook(g.now), pass(100), nothingDone("no ticket", "could not be spawned");
    world(), g.unreadableNew = true, fleet::policeLook(g.now), pass(5000), nothingDone("the copy cannot be read", "could not be read");
    world(), g.refused.insert(kPatrolB), fleet::policeLook(g.now), pass(5000), nothingDone("the copy stays normal", "could not be read");
    world(), fleet::policeLook(g.now), pass(800), g.playing = false, pass(100), nothingDone("a load or a film", "nothing changed");
    world(), fleet::policeLook(g.now), pass(800), g.cars.erase(g.cars.rbegin()->first), pass(100), nothingDone("the copy goes", "nothing changed");
    world(), fleet::policeLook(g.now), pass(800), g.studio = true, pass(3000);
    check("look: the vehicle studio is opened meanwhile: it is finished all the same", alone() && holds(yours(), kPoliceBar) && g.last().find("Police look: 8 of 8 patrol parts on") == 0, g.last());
    world(), fleet::policeLook(g.now), pass(800), g.cars.erase(kCar.b), pass(100);
    check("look: your car goes, the copy too", g.cars.empty() && !fleet::busy());
    world(), fleet::policeLook(g.now), pass(40), g.cars.erase(kCar.b), pass(1000);
    check("look: your car goes while the copy is still being made", g.cars.empty() && !fleet::busy() && g.made == 1);
    world(), yours().model = kPlain, fleet::policeLook(g.now);
    nothingDone("a model without a police version", "no police version");
    world(), yours().driver = {}, fleet::policeLook(g.now), nothingDone("on foot", "get into the car first");

    world(), yours().parts = {g_presets[7].parts.begin(), g_presets[7].parts.end()};
    const auto police = yours().parts;
    fleet::policeLook(g.now), pass(4000);
    check("look: a police car is told what helps, not that it is a normal one", alone() && !g.made && yours().parts == police && g.last() == "Police look: this is a police car already - 'Police car to keep' makes a normal car of it", g.last());
    world(), fleet::policeLook(g.now), pass(4000), fleet::policeLook(g.now), pass(4000);
    check("look: a second time there is nothing to add", alone() && g.last() == "Police look: this car has all patrol parts already - nothing changed", g.last());

    // a police version that is the normal car with a light bar, a siren and its plate
    const auto small = [](std::initializer_list<uint32_t> more) {
        world();
        g_presets[7].parts = {kWhole.begin(), kWhole.end()}, g_presets[7].parts.insert(g_presets[7].parts.end(), more);
        ++g_version, pass(40);
    };
    small({kPoliceBar, kSound, kPlate}), fleet::policeLook(g.now), pass(4000);
    check("look: a police version with three parts of its own", alone() && holds(yours(), kPoliceBar) && holds(yours(), kSound) && holds(yours(), kPlate) && g.last().find("Police look: 3 of 3 patrol parts on") == 0, g.last());
    small({kPoliceBar}), fleet::policeLook(g.now), pass(4000);
    check("look: or with the light bar alone", alone() && holds(yours(), kPoliceBar) && g.last().find("Police look: 1 of 1 patrol parts on") == 0, g.last());
    small({kPoliceBar, kSound, kPlate}), g.refused.insert(kPatrolB), fleet::policeLook(g.now), pass(5000), nothingDone("a small one that does not come", "could not be read");

    // taken away at the second try only
    world(), fleet::policeLook(g.now), pass(40), g.playing = false, pass(40), g.playing = true, g.cannotDelete = true, pass(400);
    check("look: a copy that comes too late and cannot go yet is out of sight", newest() && !newest()->seen && !newest()->solid && !fleet::busy());
    g.cannotDelete = false, pass(400);
    check("look: and goes as soon as it can", alone(), std::to_string(g.cars.size()));
    world(), fleet::policeLook(g.now), pass(800), g.cannotDelete = true, g.playing = false, pass(100), g.playing = true, g.cannotDelete = false, pass(400);
    check("look: a hidden one, too", alone(), std::to_string(g.cars.size()));
    check("look: and nobody waits for it any more", fleet::helpers().empty());
    // the game takes its time: that the copy goes while the parts are put on is no accident
    world(), g.goesAfter = 900, fleet::policeLook(g.now), pass(2000);
    check("look: the copy may still be there when the work is done", g.cars.size() == 2 && !fleet::busy() && holds(yours(), kPoliceBar) && g.last().find("Police look: 8 of 8 patrol parts on") == 0, g.last());
    check("look: a reload would still know it", fleet::helpers().size() == 1);
    pass(1500);
    check("look: then it goes, and nothing more is said", alone() && fleet::helpers().empty() && g.last().find("Police look: 8 of 8 patrol parts on") == 0 && g.log.find("a car that was to go is gone") != std::string::npos, g.last());
    const int orders = g.orders;
    pass(5000);
    check("look: no order for a car that is gone", g.orders == orders && orders >= 2 && orders < 8, std::to_string(orders));
    // the game never takes it: it stays unseen, and the order does not come four times a second for the rest of the session
    world(), g.goesAfter = 60, g.cannotDelete = true, fleet::policeLook(g.now), pass(12000);
    const int first = g.orders;
    pass(60000);
    check("look: a copy the game never takes is asked for more seldom after five seconds", fleet::helpers().size() == 1 && g.orders - first >= 10 && g.orders - first <= 14 && newest() && !newest()->seen && !newest()->solid,
          std::to_string(g.orders - first));
    check("look: and the log says so once", g.log.find("a car that was to go is still there after 5 s") != std::string::npos && g.log.find("still there after 5 s") == g.log.rfind("still there after 5 s"), g.log);
    g.cannotDelete = false, pass(6000);
    check("look: it still goes when the game takes it at last", alone() && fleet::helpers().empty(), std::to_string(g.cars.size()));
    // a load: the copy of before went with its world. Whoever has its number now is not asked to leave
    world(), g.goesAfter = 60, g.cannotDelete = true, fleet::policeLook(g.now), pass(12000);
    const int beforeLoad = g.orders;
    vinco::loadCame();
    pass(60000);
    check("look: after a load nobody is asked to go for the number of an old copy", g.orders == beforeLoad && fleet::helpers().empty() && g.log.find("a load: 1 car(s) that were to go") != std::string::npos,
          std::to_string(g.orders - beforeLoad) + " " + g.log);
}

// The game's list is not there: being read, or given up.
void withoutList() {
    const auto none = [](bool there, const char* off) { world(), fleet::startAnew(), g.listThere = there, g.partsOff = off, pass(100); };
    for (const char* const why : {"This version of the game is not known to the menu", "The game's list could not be read. The next load tries again; the reason is in the log.", ""}) {
        const std::string words = *why ? why : "The game's list of vehicle parts is not read yet: try again in a moment";
        const std::string how = *why ? "given up" : "being read";
        none(false, why), svc::spawnSelected();
        check("no list, " + how + ": the versions", g.last() == words && !g.made, g.last());
        none(false, why), svc::spawnStandout();
        check("no list, " + how + ": the standouts", g.last() == words && !g.made, g.last());
        none(false, why), svc::policeLookOnMyCar();
        check("no list, " + how + ": the police look", g.last() == words && alone(), g.last());
        none(false, why), yours().parts = {g_presets[7].parts.begin(), g_presets[7].parts.end()};
        svc::policeToKeeper(), pass(5000);
        check("no list, " + how + ": the police car to keep does without", g.cars.size() == 1 && newest() && newest()->driver == kYou && holds(*newest(), kPoliceBar) && g.last().find("done (") != std::string::npos, g.last());
    }
}

void keep() {
    const auto police = [] {
        world();
        yours().parts = {g_presets[7].parts.begin(), g_presets[7].parts.end()};
    };
    police(), fleet::policeCarToKeep(g.now), pass(5000);
    Car* car = newest();
    check("keep: you sit in a normal car with the police parts", g.cars.size() == 1 && car && car->driver == kYou && holds(*car, kPoliceBar) && holds(*car, kSound) && !holds(*car, kPlainTracker), g.last());
    check("keep: seen, solid, free, where the police car stood", car && car->seen && car->solid && !car->still && car->at.x == 10.f && car->at.z == kStands && car->heading == 1.f, car ? std::to_string(car->at.z) : "");
    check("keep: its physics are awake", car && car->awake);
    check("keep: the heights are in the log", g.log.find("the police car 0.60 m, the new one 0.60 m when it was placed, 0.60 m now, let down by hand 0 time(s)") != std::string::npos, g.log);
    check("keep: yours and open", car && car->owned && !car->stolen && car->unlocks >= 1 && g.registered == 1 && g.last().find("done (") != std::string::npos && !fleet::busy(), g.last());
    const auto same = [&](const char* how, const char* words) {
        check(std::string("keep: ") + how, alone() && g.cars.count(kCar.b) && yours().driver == kYou && holds(yours(), kPlainTracker) && g.last().find(words) != std::string::npos,
              g.last() + " cars " + std::to_string(g.cars.size()));
    };
    police(), g.failing = true, fleet::policeCarToKeep(g.now), pass(3000), same("no car", "could not be spawned");
    police(), g.unreadableNew = true, fleet::policeCarToKeep(g.now), pass(5000), same("it cannot be read", "could not be read");
    police(), g.cannotSeat = true, fleet::policeCarToKeep(g.now), pass(6000), same("you cannot change over", "could not change over");
    police(), fleet::policeCarToKeep(g.now), pass(800), g.playing = false, pass(100), same("a load or a film", "nothing changed");
    police(), yours().speed = 9, fleet::policeCarToKeep(g.now), pass(30000), same("a car that does not stop", "did not stop");
    police(), yours().speed = 9, fleet::policeCarToKeep(g.now), pass(5000), yours().speed = 0, pass(2000);
    check("keep: it waits until you stand", g.cars.size() == 1 && !g.cars.count(kCar.b));
    police(), fleet::policeCarToKeep(g.now), pass(800), yours().driver = {}, pass(100);
    check("keep: you get out", alone() && g.cars.count(kCar.b) && g.last().find("you left the car") != std::string::npos, g.last());
    police(), fleet::policeCarToKeep(g.now), pass(800), g.cars.erase(kCar.b), pass(100);
    check("keep: the police car goes, the other one too", g.cars.empty() && !fleet::busy());
    const auto changing = [&] {  // until the moment you sit in the new one
        police(), yours().at = {500, 600, 30}, yours().heading = 2.f, fleet::policeCarToKeep(g.now);
        for (int n = 0; n < 600 && !(newest() && newest()->driver == kYou); ++n) pass(20);
    };
    changing(), g.cars.erase(kCar.b), pass(2000);
    car = newest();
    check("keep: the police car goes while you change over, the new one stays in its place", g.cars.size() == 1 && car && car->at.x == 500.f && car->at.y == 600.f && car->at.z == 30.f && car->heading == 2.f && car->seen &&
                                                                                                car->solid && !car->still && g.last().find("done (") != std::string::npos, g.last());
    changing(), g.goesAfter = 700, pass(600);
    check("keep: while the police car is on its way out only the new one is seen, and neither is solid", g.cars.size() == 2 && !yours().seen && !yours().solid && newest()->seen && !newest()->solid && newest()->still && fleet::busy());
    pass(3000), car = newest();
    check("keep: then the new one stands in its place, not beside it", g.cars.size() == 1 && car && car->at.x == 500.f && car->at.z == kStands && car->solid && !car->still && g.log.find("beside it") == std::string::npos, g.log);
    const auto beside = [&](bool hangs) { changing(), g.cannotDelete = true, g.hangs = hangs, pass(1100), car = newest(); };
    beside(false);
    check("keep: a police car that stays is seen again and gets the new one beside it", g.cars.size() == 2 && yours().seen && yours().solid && !yours().still && car->at.x == 504.f && car->seen && car->solid && !car->still, g.last());
    pass(2000);
    check("keep: that one stands on its wheels too", car->at.z == kStands && !fleet::busy() && g.last().find("done (") != std::string::npos && fleet::helpers().empty(), std::to_string(car->at.z));
    beside(true), pass(3000);
    check("keep: one that hangs is let down by hand", car->at.z == kStands && !fleet::busy() && g.log.find("the police car 0.60 m, the new one 1.10 m when it was placed, 0.60 m now, let down by hand 1 time(s)") != std::string::npos, g.log);
    beside(true), car->speed = 9, pass(4000);
    check("keep: but not while you drive it", car->at.z == kStands + 0.5f && !fleet::busy() && g.last().find("done (") != std::string::npos, std::to_string(car->at.z));
    police(), g.cannotSeat = true, fleet::policeCarToKeep(g.now);
    for (int n = 0; n < 600 && !(newest() && newest()->at.z == 30.f); ++n) pass(20);
    g.cars.erase(kCar.b), pass(3000);
    check("keep: it goes and you never got into the new one", g.cars.empty() && !fleet::busy() && g.last().find("could not change over") != std::string::npos, g.last());
    world(), yours().parts.erase(kPlainTracker), fleet::policeCarToKeep(g.now);
    check("keep: not with a normal car", alone() && g.last().find("this is no police car") != std::string::npos, g.last());
    police();
    for (const uint32_t part : yours().parts) g.refused.insert(part);
    fleet::policeCarToKeep(g.now), pass(9000), same("no part goes on", "did not go on");
}

void siren() {
    world();
    const auto before = yours().parts;
    fleet::toggleSiren(g.now), pass(400);
    check("siren: on, its mount came along", holds(yours(), kSound) && holds(yours(), kLight) && holds(yours(), kMount) && g.last() == "Police siren on: press the horn to switch it on and off", g.last());
    fleet::toggleSiren(g.now), pass(400);
    check("siren: off, the car as before", yours().parts == before && g.last() == "Police siren removed", g.last());
    fleet::toggleSiren(g.now), pass(40), fleet::toggleSiren(g.now), pass(400);
    check("siren: on and off at once", yours().parts == before && g.last() == "Police siren removed", g.last());
    g.refused.insert(kPlate);
    fleet::toggleSiren(g.now), pass(400);
    check("siren: says what is", g.last() == "Police siren: 3 of 4 parts are on (log)", g.last());
    // in two presses: the first one brings the mount along, the second one another part
    const auto twice = [&](bool quick) {
        world(), g.refused.insert(kPlate);
        fleet::toggleSiren(g.now), pass(quick ? 40 : 400);
        g.refused.clear(), g.alsoWith[kPlate] = kLawn;
        fleet::toggleSiren(g.now), pass(400);
        check("siren: the rest with the next press", holds(yours(), kPlate) && holds(yours(), kMount) && holds(yours(), kLawn), g.last());
        fleet::toggleSiren(g.now), pass(400);
        check(quick ? "siren: what came along in two quick presses leaves with it" : "siren: what came along in two presses leaves with it", yours().parts == before && g.last() == "Police siren removed", g.last());
    };
    twice(false), twice(true);
    world(), g.refused.insert(kPlate), g.places[kMount] = joaat("roof");  // the mount takes the place of the roof
    fleet::toggleSiren(g.now), pass(400);
    check("siren: the roof made room", !holds(yours(), kRoof) && holds(yours(), kMount));
    g.refused.clear(), fleet::toggleSiren(g.now), pass(400), fleet::toggleSiren(g.now), pass(400);
    check("siren: and comes back after two presses", yours().parts == before, g.last());
    // after a load the number of a car that is gone may name another one: the roof of the old car is not put on that
    world(), g.refused.insert(kPlate), g.places[kMount] = joaat("roof");
    fleet::toggleSiren(g.now), pass(400);
    g.refused.clear(), yours().model = kBrigade, yours().parts = {kRims, kBody, kSound, kRadio, kLight, kPlate};
    const auto stranger = yours().parts;
    fleet::toggleSiren(g.now), pass(400);
    check("siren: another model under the same number: only its siren goes, nothing of the old car comes", !holds(yours(), kRoof) && !holds(yours(), kSound) && holds(yours(), kRims) && holds(yours(), kBody) &&
                                                                                                             yours().parts.size() == 2 && g.log.find("another model than the one remembered") != std::string::npos, g.last());
    // and after a load the same model under the same number is another car as well
    world(), g.refused.insert(kPlate), g.places[kMount] = joaat("roof");
    fleet::toggleSiren(g.now), pass(400);
    g.refused.clear(), vinco::loadCame(), yours().parts = {kRims, kBody, kSound, kRadio, kLight, kPlate};
    fleet::toggleSiren(g.now), pass(400);
    check("siren: after a load only the siren goes, nothing of the car of before comes", !holds(yours(), kRoof) && !holds(yours(), kSound) && holds(yours(), kRims) && holds(yours(), kBody) && yours().parts.size() == 2, g.last());
    world(), g.refused.insert(kPlate);
    fleet::toggleSiren(g.now), pass(400), yours().parts.erase(kMount), g.refused.clear();
    fleet::toggleSiren(g.now), pass(400), yours().parts.insert(kMount), fleet::toggleSiren(g.now), pass(400);
    check("siren: a part taken off meanwhile and fitted by you is yours", holds(yours(), kMount), g.last());
    // a kit that never takes one of the four: the same row takes the others off again
    for (const bool quick : {false, true}) {
        const std::string how = quick ? ", quick" : "";
        world(), g.refused.insert(kPlate);
        for (int round = 0; round < 2; ++round) {
            fleet::toggleSiren(g.now), pass(quick ? 40 : 400);
            if (!quick) check("siren: three of four are on", holds(yours(), kSound) && holds(yours(), kMount) && g.last() == "Police siren: 3 of 4 parts are on (log)", g.last());
            fleet::toggleSiren(g.now), pass(1000);
            check("siren: a second press that adds nothing takes it off" + how, yours().parts == before && g.last() == "Police siren removed", g.last());
        }
    }
    world(), yours().parts.insert(kSound);
    for (const uint32_t part : {kRadio, kLight, kPlate}) g.refused.insert(part);
    fleet::toggleSiren(g.now), pass(1000);
    check("siren: the first press takes nothing off that the car came with", holds(yours(), kSound) && g.last() == "Police siren: 1 of 4 parts are on (log)", g.last());
    world();
    for (const uint32_t part : {kSound, kRadio, kLight, kPlate}) g.refused.insert(part);
    fleet::toggleSiren(g.now), pass(1000), fleet::toggleSiren(g.now), pass(1000);
    check("siren: a kit that takes none of them", yours().parts == before && g.last() == "Police siren: 0 of 4 parts are on (log)", g.last());
    world(), g.refused.insert(kPlate);
    for (int n = 0; n < 2; ++n) fleet::toggleSiren(g.now), pass(1000);
    g.refused.clear(), fleet::toggleSiren(g.now), pass(1000);
    check("siren: on again when the kit takes it after all", holds(yours(), kPlate) && g.last().find("Police siren on") == 0, g.last());
    world();
    for (const uint32_t part : {kSound, kRadio, kLight, kPlate}) yours().parts.insert(part);
    g.stuck = {kSound, kRadio, kLight}, fleet::toggleSiren(g.now), pass(400);
    check("siren: says what stays", g.last() == "Police siren: 3 of 4 parts are still on (log)", g.last());
    world(), yours().driver = {};
    fleet::toggleSiren(g.now);
    check("siren: on foot", g.last() == "Police siren: get in a car or on a motorbike first");
    world(), yours().readable = false;
    fleet::toggleSiren(g.now);
    check("siren: a car that cannot be read", g.last() == "Police siren: the vehicle's parts could not be read");
}

// A vehicle just made: open at once, opened again while the game may still lock it, and then left alone.
void freshOnes() {
    const auto car = [](uint64_t n) { return Entity{2, 0xC10700 + n}; };
    const auto opened = [&](uint64_t n) { return g.cars[car(n).b].unlocks; };
    const auto make = [&](uint64_t n) { g.cars[car(n).b], fleet::keepOpen(car(n), g.now); };

    world();
    make(1);
    check("open: at once", opened(1) == 1);
    pass(1500);
    const int early = opened(1);
    check("open: again within the first seconds", early >= 2);
    make(2), pass(1500);
    check("open: two at a time", opened(1) > early && opened(2) >= 2);
    pass(2500);
    const int first = opened(1), second = opened(2);
    pass(1000);
    check("open: the older one is done, the younger one not yet", opened(1) == first && opened(2) > second);
    pass(20000);
    const int all = opened(2);
    pass(20000);
    check("open: then they are left alone", opened(1) == first && opened(2) == all && all == first);

    world();
    make(3), pass(3000), make(3);
    const int asked = opened(3);
    pass(20000);
    check("open: asked twice, its time begins anew, once for each turn", opened(3) == asked + all - 1);

    world();
    make(4), make(5), pass(800);
    g.cars.erase(car(4).b), pass(20000);
    check("open: one that is gone is forgotten, the other one goes on", !g.cars.count(car(4).b) && opened(5) == all);
    make(4), pass(20000);
    check("open: one of that name later is looked after like any other", opened(4) == all);
    fleet::keepOpen(car(6), g.now), fleet::keepOpen(kNobody, g.now), pass(2000);
    check("open: one that never was, and nobody", !g.cars.count(car(6).b));

    world();
    make(7), g.now += 60000, fleet::tickOpen(g.now);
    check("open: after a long halt once more", opened(7) == 2);
    pass(20000);
    check("open: and that was it", opened(7) == 2);

    // 40 are looked after. For one more the one whose time ends first gives way, wherever it stands.
    constexpr uint64_t kPlaces = 40;
    const auto whoStopped = [&](uint64_t count, const std::vector<int>& before) {  // did not get its whole time from here on
        std::string out;
        for (uint64_t n = 1; n <= count; ++n)
            if (opened(n) - before[n] < all - 1) out += std::to_string(n) + " ";
        return out;
    };
    const auto counts = [&](uint64_t count) {
        std::vector<int> out(count + 1);
        for (uint64_t n = 1; n <= count; ++n) out[n] = g.cars.count(car(n).b) ? opened(n) : 1;
        return out;
    };
    const auto full = [&] {
        world();
        for (uint64_t n = 1; n <= kPlaces; ++n) make(n), g.now += 1;  // no turn of any comes in this time
    };
    full();
    std::vector<int> before = counts(kPlaces);
    pass(20000);
    check("open: 40 of them, each for its whole time", whoStopped(kPlaces, before).empty(), whoStopped(kPlaces, before));
    full(), make(kPlaces + 1), before = counts(kPlaces + 1);
    pass(20000);
    check("open: the 41st takes the place of the first", whoStopped(kPlaces + 1, before) == "1 ", whoStopped(kPlaces + 1, before));
    full(), make(1), make(kPlaces + 1), before = counts(kPlaces + 1);
    pass(20000);
    check("open: or of the second, when the first one was asked for again", whoStopped(kPlaces + 1, before) == "2 ", whoStopped(kPlaces + 1, before));
    full(), make(1), before = counts(kPlaces);
    pass(20000);
    check("open: asked again when all places are taken, it keeps its own and nobody goes", whoStopped(kPlaces, before).empty(), whoStopped(kPlaces, before));
    full(), g.cars.erase(car(20).b), pass(620), make(kPlaces + 1), before = counts(kPlaces + 1), before[20] = -99;
    pass(20000);
    int cut = 0;
    for (uint64_t n = 1; n <= kPlaces + 1; ++n) cut += n != 20 && opened(n) != all;
    check("open: the place of one that is gone is free for the next", !cut, std::to_string(cut));
    full(), g.now += 60000, fleet::tickOpen(g.now);
    for (uint64_t n = 101; n <= 100 + kPlaces; ++n) make(n);
    pass(20000);
    cut = 0;
    for (uint64_t n = 1; n <= kPlaces; ++n) cut += opened(n) != 2 || opened(100 + n) != all;
    check("open: after a long halt all places are free again", !cut, std::to_string(cut));

    world();
    constexpr uint64_t kMany = 500;
    for (uint64_t n = 0; n < kMany; ++n) make(n);
    pass(20000);
    int right = 0;
    for (uint64_t n = 0; n < kMany; ++n) right += opened(n) == (n < kMany - kPlaces ? 1 : all);
    check("open: very many in one moment, each at once, the latest 40 for their whole time", right == static_cast<int>(kMany), std::to_string(right));
}

void locks() {
    world();
    yours().parts.insert(kPlainTracker), yours().parts.insert(kNewTracker);
    check("trackers: counted", fleet::trackers(kCar) == 2 && fleet::trackers(kNobody) == -1);
    fleet::prepareForWorkshop(g.now), pass(400);
    check("workshop: clean, yours, registered", !fleet::trackers(kCar) && yours().owned && !yours().stolen && g.registered == 1 && g.last().find("Workshop: no tracker") == 0, g.last());
    yours().parts.insert(kPlainTracker), g.refused.insert(kPlainTracker);
    fleet::prepareForWorkshop(g.now), pass(400);
    check("workshop: one that stays is said", g.last().find("Workshop: 1 tracker part(s) stayed on") == 0, g.last());

    freshOnes();

    world();
    fleet::taxiSign(kCar, kSign);
    check("taxi: the sign is on", fleet::signOn());
    yours().parts.erase(kSign);
    check("taxi: or not", !fleet::signOn());
}

}  // namespace

int main(int argc, char** argv) {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    g_table.vehicleParts = [](const VincoRef* v, uint32_t* out, int most) {
        const auto at = g.cars.find(v->b);
        if (at == g.cars.end() || !at->second.readable) return -1;
        int n = 0;
        for (const uint32_t part : at->second.parts)
            if (n < most) out[n++] = part;
        return n;
    };
    g_table.addVehiclePart = [](const VincoRef* v, uint32_t part) { return add(g.cars[v->b], part), 1; };
    g_table.dropVehiclePart = [](const VincoRef* v, uint32_t part) { return g.stuck.count(part) ? 0 : g.cars[v->b].parts.erase(part), 1; };
    g_table.startVehicle = [](uint64_t model, const float* at, float) -> uint32_t {
        if (g.noTickets) return 0;
        g.tickets[g.nextTicket] = g.now + 200, g.asked[g.nextTicket] = model, g.askedAt[g.nextTicket] = {at[0], at[1], at[2], 0};
        return g.nextTicket++;
    };
    g_table.taskState = [](uint32_t ticket, VincoRef* out) {
        const auto at = g.tickets.find(ticket);
        if (at == g.tickets.end()) return 3;
        if (g.now < at->second) return 1;
        g.tickets.erase(at);
        if (g.failing) return 3;
        Car car;
        car.model = g.asked[ticket], car.at = g.askedAt[ticket], car.readable = !g.unreadableNew;
        *out = {2, ++g.next}, g.cars[g.next] = car, ++g.made;
        return 2;
    };
    vinco::hook = &g_table;
    lists(), body(), spawning(), look(), withoutList(), keep(), siren(), locks();
    if (argc > 1) vtest::checkSpoken(argv[1], g_spoken);
    else check("the folder of the source is given", false);
    return vtest::finish("fleettest");
}
