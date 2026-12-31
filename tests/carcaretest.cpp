// Grip, repair, stance, tyres and fitting by force, against a made-up garage: cars that are lists of parts, a list of parts that ends
// where we say, kits that refuse, a part that throws the wheels off. And the menu's row "Kind of tyre" on top of it.
// Argument: the folder of the source, for the languages.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/features/carcare.h"
#include "../menu/features/part_memory.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/spoken.h"

namespace care = vinco::carcare;
namespace carparts = vinco::carparts;
namespace goods = vinco::goods;
using care::Kind;
using care::Row;
using care::Where;
using goods::joaat;

namespace {

VincoHook g_table;
constexpr Entity kYou{1, 0x100}, kCar{2, 0x200}, kSecond{2, 0x201}, kDriver{1, 0x101};
constexpr uint64_t kSaloon = 0x1111, kBike = 0x2222, kBoat = 0x3333, kFireEngine = 0x9F174535F0776A5Bull;

struct Car {
    uint64_t model = kSaloon;
    std::set<uint32_t> parts;
    float speed = 0, engine = 1, body = 1, tank = 1, upright = 1;
    bool air = false, wet = false, burst = false, readable = true;
    int woken = 0;  // its physics
};
struct World {
    uint64_t now = 1000;
    int clock = 5000;
    Vehicle sits = kCar;
    Ped driver = kYou;
    bool flying = false, listThere = true;
    std::map<uint64_t, Car> cars;
    std::map<uint32_t, uint32_t> places;    // part -> place, the game's list
    std::set<uint32_t> refused, throwsOff;  // no kit has it; it takes the wheels along
    std::set<uint32_t> holdsWheels;         // the wheels go when it is taken off
    std::vector<uint32_t> offers;           // the vehicle's own list of parts
    std::map<uint32_t, std::vector<uint32_t>> standsFor;  // the game takes this one apart and puts these on
    std::string partsOff, goodsOff;         // a list the menu has given up, and why
    std::string said, log;
    std::vector<std::string> notes;  // all that was said
    float pushed = 0;
    int pushes = 0, looks = 0, kindsAsked = 0;
    int partReads = 0;  // how often the list of a vehicle's parts was asked for
    std::map<uint32_t, float> sizes;  // of the parts for the wheel size
    std::vector<carparts::Preset> versions;
    // by force
    bool here = true, crash = false;
    uint32_t goods = 0x4400BEEF;  // what stands at +0x2E0 of the component
    bool component = true, shut = false;  // shut: the component ends before the number
    uint32_t number = 77;  // of the vehicle's entry; 0: it has none
    int modsAsked = 0;
    int forced = 0;
    bool late = false;  // a part that was fitted by force shows in the next picture
    std::vector<uint32_t> coming;
} g;
std::set<std::string> g_spoken;  // in the whole run
std::vector<vinco::Answer> g_forced;

constexpr uint32_t kRims = joaat("wheels"), kFrontTyres = joaat("tyre_presets"), kFront = joaat("suspension_front"), kRear = joaat("suspension_rear");
constexpr uint32_t kWheelPart = 0x501, kTyrePart = 0x502, kDoorPart = 0x503, kBonnetPart = 0x504, kSetPart = 0x601, kSetGood = 0x701;

void know(uint32_t part, uint32_t place) { g.places[part] = place; }
void garage() {
    g = World();
    g.cars[kCar.b].parts = {kWheelPart, kTyrePart, kDoorPart, kBonnetPart};
    g.cars[kSecond.b].parts = g.cars[kCar.b].parts;
    know(kWheelPart, kRims), know(kTyrePart, kFrontTyres), know(kDoorPart, joaat("doors")), know(kBonnetPart, joaat("bonnet")), know(kSetPart, kFrontTyres);
    for (const Row row : {Row::height, Row::camber, Row::wheelWidth, Row::trackWidth, Row::rimSize})
        for (const Where end : {Where::all, Where::front, Where::rear})
            for (const Kind kind : {Kind::car, Kind::motorbike})
                for (int step = -30; step <= 30; ++step)
                    if (const uint32_t part = care::stepPart(row, end, kind, step))
                        know(part, row == Row::height ? (end == Where::front ? kFront : kRear) : row == Row::rimSize ? joaat("wheel_rim_size") : joaat("stance") + static_cast<uint32_t>(row) * 2 + (end == Where::front));
    for (int inch = -9; inch <= 16; ++inch) g.sizes[0x900 + static_cast<uint32_t>(inch + 9)] = static_cast<float>(inch) * 0.0125f;
    g.sizes[0x950] = 3 * 0.0125f, g.sizes[0x951] = 0.4f * 0.0125f, g.sizes[0x952] = std::numeric_limits<float>::quiet_NaN();
    for (const auto& [part, size] : g.sizes) know(part, joaat("wheel_size"));
    care::startAnew();
    care::useKinds([](uint64_t model) { return ++g.kindsAsked, model == kBike ? Kind::motorbike : model == kBoat ? Kind::other : Kind::car; });
}
Car& car() { return g.cars[g.sits.b]; }
uint32_t in(uint32_t place) {
    for (const uint32_t part : car().parts)
        if (g.places[part] == place) return part;
    return 0;
}
void pass(int ms) {
    for (int left = ms; left > 0; left -= 20) g.now += 20, care::tick(g.now);
}
void add(Car& c, uint32_t part) {
    if (g.refused.count(part)) return;
    if (const auto more = g.standsFor.find(part); more != g.standsFor.end()) {
        for (const uint32_t piece : more->second) add(c, piece);
        return;
    }
    for (auto it = c.parts.begin(); it != c.parts.end();) it = g.places[part] && g.places[*it] == g.places[part] ? c.parts.erase(it) : std::next(it);
    c.parts.insert(part);
    if (g.throwsOff.count(part)) c.parts.erase(kWheelPart);
}
int step(Row row, Where where = Where::all, Kind kind = Kind::car) {  // of the part that is on now; 99: none of ours
    const Where end = row == Row::height && where == Where::all ? Where::front : where;
    care::Parts now(car().parts.begin(), car().parts.end());
    const auto* const has = care::onCar(care::stepsOf(row, end, kind), now);
    return has ? has->step : 99;
}

float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}
void give(uint64_t* r, float f) { std::memcpy(r, &f, 4); }

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    const bool there = g.cars.count(c[1]) != 0;
    Car& it = g.cars[c[1]];
    switch (id) {
    case 0xD1F0E9882BD42914ull: r[0] = there; break;
    case 0x6DEF2C9A2589560Cull: r[0] = it.model; break;
    case 0x5ACC207E04945AEFull: give(r, it.speed); break;
    case 0xAE9F3C41A9C67419ull: give(r, it.upright); break;
    case 0xB68DFF497791C813ull: r[0] = it.air; break;
    case 0x53BB98DC221A3EDAull: r[0] = it.wet; break;
    case 0x8F49AC9944BF22DDull: std::memcpy(r, &g.driver, 16); break;
    case 0x582C0998B0981713ull: r[0] = static_cast<uint32_t>(g.clock); break;
    case 0x0522993D57192214ull: r[0] = 0xAB00 | (it.burst && c[2] == 5 ? 1 : 0); break;
    case 0xBC4DDF7E6F240053ull: ++g.looks, give(r, it.engine); break;
    case 0x81CC3E91BDEEC47Aull: give(r, it.body); break;
    case 0x92AF6741E1A564CAull: give(r, it.tank); break;
    case 0xACCB24C8CE258313ull: g.pushed = number(c[4]), ++g.pushes; break;  // vehicle 2 cells, kind, x and y, z
    case 0x09931CBB0403BB8Cull: break;
    case 0x0F1DF8CF8EFCEE52ull: ++it.woken; break;
    case 0xAC7E989CA0303B7Aull: r[0] = c[0]; break;                         // no place: the number itself
    case 0xF8D9720AB9633C40ull: case 0xBAF45734DD937C4Eull: break;
    default: check("no native is called that the test does not know", false, std::to_string(id)); break;
    }
    return VINCO_CALL_DONE;
}

std::vector<uint32_t> g_sets;
std::vector<goods::Good> g_goods;

}  // namespace

// ---- What the menu and the game's lists give ----------------------------------------------------------------------------------------
namespace host {
void notify(const std::string& text) { g.said = text, g.notes.push_back(text), g_spoken.insert(text); }
void logLine(const std::string& text) { g.log += text + "\n"; }
Ped me() { return kYou; }
Vehicle myVehicle() { return g.sits; }
bool flying() { return g.flying; }
}  // namespace host
namespace vinco::goods {
unsigned version() { return 1; }
State state(int*, std::string* why) {
    if (why) *why = g.goodsOff;
    return g.goodsOff.empty() ? State::ready : State::off;
}
View<uint32_t> tyres() { return g_sets; }
const Good* find(uint32_t hash) {
    for (const Good& good : g_goods)
        if (good.hash == hash) return &good;
    return nullptr;
}
std::string name(uint32_t hash) { return hash == kSetGood ? "Harbour Drift tyres" : "Alley tyres"; }
std::string sortKey(const std::string& words) { return words; }
const Memory& memory() {
    static const Memory memory = [] {
        Memory m{};
        m.copy = [](uint64_t address, void* out, std::size_t bytes) {  // a record at part << 20, its block 0x1000 behind it
            const uint32_t part = static_cast<uint32_t>(address >> 20);
            if ((address & 0xFFFFF) == 0x10 && bytes == 8) {
                const uint64_t info = (static_cast<uint64_t>(part) << 20) + 0x1000;
                return std::memcpy(out, &info, 8), true;
            }
            if ((address & 0xFFFFF) != 0x1018 || bytes != 4 || !g.sizes.count(part)) return false;
            return std::memcpy(out, &g.sizes[part], 4), true;
        };
        return m;
    }();
    return memory;
}
}  // namespace vinco::goods
namespace vinco::carparts {
unsigned g_version = 1;
unsigned version() { return g_version; }
std::vector<const Preset*> presetsOf(uint64_t model) {
    std::vector<const Preset*> out;
    for (const Preset& p : g.versions)
        if (p.model == model) out.push_back(&p);
    return out;
}
State state(int*, std::string* why) {
    if (why) *why = g.partsOff;
    return !g.partsOff.empty() ? State::off : g.listThere ? State::ready : State::reading;
}
const Part* find(uint32_t id) {
    static Part found;
    const auto at = g.places.find(id);
    if (!g.listThere || at == g.places.end()) return nullptr;
    found = {id, at->second, 8, Group::stance};
    return &found;
}
View<Part> inPlace(uint32_t place) {
    static std::vector<Part> list;
    list.clear();
    for (const auto& [part, at] : g.places)
        if (at == place) list.push_back({part, place, 8, Group::stance});
    return list;
}
uint64_t record(uint32_t id) { return g.places.count(id) ? static_cast<uint64_t>(id) << 20 : 0; }
std::vector<uint32_t> fitting(uint32_t kitGoods) { return kitGoods == g.goods ? g.offers : std::vector<uint32_t>(); }
}  // namespace vinco::carparts
namespace vinco::image {  // three functions of the "game"
uint64_t g_goodsCell = 0;
uint64_t gameVehicle(const void* id) {
    if (g.crash) *reinterpret_cast<volatile int*>(8) = 1;
    static uint8_t object[0x100];
    std::memcpy(object + 0x9C, &g.number, 4);
    return static_cast<const Entity*>(id)->b == kCar.b ? reinterpret_cast<uint64_t>(object) : 0;
}
uint64_t gameMods(uint32_t number) {  // 0 is a place in the game's table like any other: another vehicle's component stands there
    ++g.modsAsked;
    static uint8_t mods[0x2E8];
    std::memset(mods, 0x77, sizeof mods);
    std::memcpy(mods + 0x2E0, &g.goods, 4);
    g_goodsCell = reinterpret_cast<uint64_t>(mods + 0x2E0);
    return (number == 77 || !number) && g.component ? reinterpret_cast<uint64_t>(mods) : 0;
}
void gameAdd(uint64_t, uint64_t record, uint32_t zero, uint8_t one) {
    if (zero || one != 1) return;
    ++g.forced;
    if (g.late) g.coming.push_back(static_cast<uint32_t>(record >> 20));
    else g.cars[kCar.b].parts.insert(static_cast<uint32_t>(record >> 20));
}
uint64_t at(uint32_t id) {
    if (!g.here) return 0;
    return id == 0x0D35050 ? reinterpret_cast<uint64_t>(&gameVehicle) : id == 0x4E68150 ? reinterpret_cast<uint64_t>(&gameMods) : id == 0x3D1E560 ? reinterpret_cast<uint64_t>(&gameAdd) : 0;
}
bool copyOut(uint64_t address, void* out, std::size_t bytes) {
    if (g.shut && address <= g_goodsCell && address + bytes > g_goodsCell) return false;
    return std::memcpy(out, reinterpret_cast<const void*>(address), bytes), true;
}
}  // namespace vinco::image

// ---- The menu's rows, as they stand in menu.cpp -----------------------------------------------------------------------------------------
Vehicle myVehicle() { return g.sits; }
void notify(const std::string& text) { host::notify(text); }
Kind vehicleKind(uint64_t model) { return model == kBike ? Kind::motorbike : model == kBoat ? Kind::other : Kind::car; }
namespace svc {
template <class List>
std::vector<std::string> namesOf(const List& list) {
    std::vector<std::string> out;
    for (const auto& entry : list) out.push_back(entry.name);
    return out;
}
void refill(const char*, const std::vector<std::string>& options, int& index) { index = std::clamp(index, 0, std::max(0, static_cast<int>(options.size()) - 1)); }
}  // namespace svc
vinco::partmemory::Refused g_memory;
vinco::partmemory::Refused& wsMemory() { return g_memory; }
void wsNoteRefused(uint64_t model, uint32_t part, bool refused) { refused ? g_memory.add(model, part) : g_memory.remove(model, part); }
namespace ENTITY { uint64_t GET_ENTITY_MODEL(const Vehicle& v) { return g.cars[v.b].model; } }
#define GetTickCount64() g.now
namespace rows {
#include "../menu/forward/K8.stance.inc"
}
#undef GetTickCount64

namespace {

bool about(float a, float b) { return std::fabs(a - b) < 0.0005f; }

void grip() {
    check("grip: standing, nothing", care::pressure(5, 0, 20) == 0 && care::pressure(5, 0.9f, 20) == 0);
    check("grip: 10 m/s, a quarter", about(care::pressure(3, 10, 20), 2 * 9.81f * 0.25f * 0.02f));
    check("grip: 20 m/s, all of it", about(care::pressure(3, 20, 20), 2 * 9.81f * 0.02f));
    check("grip: 40 m/s, no more than that", care::pressure(3, 40, 20) == care::pressure(3, 20, 20));
    check("grip: no time, no push; a long pause, none either", care::pressure(3, 20, 0) == 0 && care::pressure(3, 20, 300) == 0 && care::pressure(3, 20, -5) == 0);
    check("grip: 100 ms at most count", about(care::pressure(3, 20, 250), 2 * 9.81f * 0.1f) && about(care::pressure(3, 20, 250), care::pressure(3, 20, 100)));
    check("grip: less than normal takes the same way off the wheels", about(care::pressure(0.7f, 20, 20), -0.3f * 9.81f * 0.02f) && care::pressure(0.7f, 0.9f, 20) == 0);
    check("grip: never less than half of the weight stays", care::pressure(0.4f, 20, 20) == 0 && care::pressure(0, 20, 20) == 0 && care::pressure(-3, 20, 20) == 0);
    check("grip: normal is off, a broken speed too", care::pressure(1, 20, 20) == 0 && care::pressure(3, std::numeric_limits<float>::quiet_NaN(), 20) == 0);

    const auto drive = [](int ticks) {
        g.pushes = 0;
        for (int n = 0; n < ticks; ++n) g.clock += 16, care::pressDown(3);
        return g.pushes;
    };
    garage(), car().speed = 30;
    check("grip: the first tick only takes the time", drive(5) == 4 && about(g.pushed, -2 * 9.81f * 0.016f), std::to_string(g.pushes));
    check("grip: the kind of the car is asked for once", g.kindsAsked == 1);
    car().air = true;
    check("grip: not in the air", drive(3) == 0);
    car().air = false, car().wet = true;
    check("grip: not in water", drive(3) == 0);
    car().wet = false, car().upright = 0.2f;
    check("grip: not on its side", drive(3) == 0);
    car().upright = 1, g.flying = true;
    check("grip: not while flying", drive(3) == 0);
    g.flying = false, g.driver = kDriver;
    check("grip: not as a passenger", drive(3) == 0);
    g.driver = kYou, car().model = kBoat;
    check("grip: not on a boat", drive(3) == 0);
    car().model = kSaloon;
    check("grip: and on again, after one tick", drive(3) == 3 || g.pushes == 2);
}

void repair() {
    const auto due = [](float engine, float body, float tank, float speed, bool burst = false) { return care::worthRepair({engine, body, tank, burst, speed}); };
    check("repair: a whole car, no", !due(1, 1, 1, 0) && !due(1, 1, 1, 30) && !due(1000, 1000, 1000, 30));
    check("repair: a flat tyre, yes", due(1, 1, 1, 0, true));
    check("repair: real damage, yes, also counted to a thousand", due(0.97f, 1, 1, 0) && due(1, 0.5f, 1, 0) && due(1, 1, 970, 0) && due(-3.f, 1, 1, 0));
    check("repair: a scrape waits until you drive on", !due(0.98f, 1, 1, 0.5f) && due(0.98f, 1, 1, 2) && !due(0.9995f, 1, 1, 30));
    check("repair: no value is no damage", !due(std::numeric_limits<float>::quiet_NaN(), 1, 1, 30));

    garage(), car().body = 0.4f;
    check("repair: asked, yes", care::needsRepair(kCar, 1000));
    check("repair: the same car is looked at four times a second", !care::needsRepair(kCar, 1200) && g.looks == 1 && care::needsRepair(kCar, 1250));
    g.cars[kSecond.b].body = 0.4f;
    check("repair: another car has a clock of its own", care::needsRepair(kSecond, 1251));
    car().body = 1, car().burst = true;
    check("repair: any of the tyres", care::needsRepair(kCar, 2000));
}

void numbers() {
    check("numbers: the two of the log", care::stepPart(Row::height, Where::front, Kind::car, 1) == 0x541D7C35 && care::stepPart(Row::height, Where::rear, Kind::car, -30) == 0xDE31DD23);
    check("numbers: camber", care::stepPart(Row::camber, Where::all, Kind::car, -10) == 0x08D6215A && care::stepPart(Row::camber, Where::all, Kind::car, -8) == 0xF6936BBD);
    check("numbers: the game's own spelling of the front width", care::stepPart(Row::wheelWidth, Where::front, Kind::car, 4) == joaat("cmn_statmod_wheel_width_front_increase04") &&
                                                                     care::stepPart(Row::wheelWidth, Where::front, Kind::car, 3) == joaat("cmn_statmod_wheel_width_front_increase_03") &&
                                                                     care::stepPart(Row::wheelWidth, Where::front, Kind::car, -4) == joaat("cmn_statmod_wheel_width_front_decrease_04"));
    check("numbers: a motorbike has six widths of its own", care::stepPart(Row::wheelWidth, Where::front, Kind::motorbike, 6) == joaat("cmn_statmod_mc_wheel_width_front_increase_06") &&
                                                                !care::stepPart(Row::wheelWidth, Where::all, Kind::motorbike, 7));
    check("numbers: no name beyond the ends", !care::stepPart(Row::height, Where::front, Kind::car, 31) && !care::stepPart(Row::height, Where::front, Kind::car, 0) &&
                                                  !care::stepPart(Row::wheelWidth, Where::all, Kind::car, -7) && !care::stepPart(Row::rimSize, Where::front, Kind::car, 1));
}

void stance() {
    const auto press = [](Row row, int way, Where where = Where::all) { care::stance(row, where, way, g.now), pass(120); };
    for (int n = 0; n < care::kRows; ++n) {
        const Row row = static_cast<Row>(n);
        const std::string title = care::titleOf(row);
        garage();
        const auto parts = car().parts;
        press(row, -1);
        check("stance: " + title + ": one down from standard is -1", step(row) == -1 && g.said == care::stepText(row, -1), std::to_string(step(row)) + " " + g.said);
        press(row, 1);
        check("stance: " + title + ": and one up is standard again, nothing in the place", car().parts == parts && g.said == title + ": standard", g.said);
        press(row, 1);
        check("stance: " + title + ": one up from standard is +1", step(row) == 1 && g.said == care::stepText(row, 1), g.said);
        for (int m = 0; m < 40; ++m) press(row, 1);
        const int most[] = {30, 10, 10, 30, 15, 20};
        check("stance: " + title + ": the row ends at the last step", step(row) == most[n] && g.said == title + ": no further step", std::to_string(step(row)) + " " + g.said);
        care::stanceBack(g.now), pass(120);
        check("stance: " + title + ": as before", car().parts == parts && g.said.find("as before") != std::string::npos, g.said);
    }

    garage();
    press(Row::height, -1);
    check("ride height: never the lowest at the first press", in(kFront) == care::stepPart(Row::height, Where::front, Kind::car, -1) && in(kRear) == care::stepPart(Row::height, Where::rear, Kind::car, -1));
    press(Row::height, -1, Where::rear);
    check("ride height: the rear alone", step(Row::height, Where::front) == -1 && step(Row::height, Where::rear) == -2);
    press(Row::height, 1);
    check("ride height: both ends keep their lie", step(Row::height, Where::front) == 0 + 99 && step(Row::height, Where::rear) == -1, std::to_string(step(Row::height, Where::front)));
    check("ride height: the words", care::stepText(Row::height, -3) == "Ride height: 3 lower" && care::stepText(Row::height, 0) == "Ride height: standard");
    press(Row::camber, 1, Where::rear);
    check("stance: only the ride height knows the rear", g.said.find("only the ride height") != std::string::npos, g.said);

    // In the game of 2026-12-24 the body stood at the same height from 10 lower to 10 higher: the parts were on, the car slept.
    garage(), press(Row::height, -1);
    check("ride height: a standing car is woken by a nudge", car().woken == 1 && g.pushes == 1 && about(g.pushed, -0.2f), std::to_string(car().woken));
    press(Row::camber, 1);
    check("ride height: no other row does that", car().woken == 1 && g.pushes == 1);
    care::stanceBack(g.now), pass(120);
    check("ride height: back to standard as well", car().woken == 2 && g.pushes == 2);
    for (const int how : {0, 1, 2}) {
        garage(), car().speed = how ? 0.f : 12.f, car().air = how == 1, car().wet = how == 2, press(Row::height, -1);
        check("ride height: nothing while it drives, flies or swims", step(Row::height) == -1 && !car().woken && !g.pushes, std::to_string(how));
    }

    garage();
    g.places.erase(care::stepPart(Row::camber, Where::all, Kind::car, 4));
    for (int n = 0; n < 9; ++n) press(Row::camber, 1);
    check("stance: a step the game lacks ends the row before it", step(Row::camber) == 3, std::to_string(step(Row::camber)));
    garage();
    care::stance(Row::trackWidth, Where::all, 1, g.now), care::stance(Row::trackWidth, Where::all, 1, g.now + 5), care::stance(Row::trackWidth, Where::all, 1, g.now + 10);
    pass(140);
    check("stance: three quick presses are three steps", step(Row::trackWidth) == 3);
    care::stanceBack(g.now), pass(120);
    check("stance: and one press on as before", step(Row::trackWidth) == 99 && !car().parts.count(care::stepPart(Row::trackWidth, Where::all, Kind::car, 1)));
    care::stanceBack(g.now);
    check("stance: nothing left to put back", g.said == "Stance: nothing changed on this vehicle", g.said);
    // after a load the number of a car that is gone may name another one: what the old one held is not put on that
    garage();
    press(Row::trackWidth, 1), press(Row::trackWidth, 1);
    car().model = kBike;
    const auto strangers = car().parts;
    care::stanceBack(g.now), pass(120);
    check("stance: another model under the same number: nothing of the old car is put on it", car().parts == strangers && g.said == "Stance: nothing changed on this vehicle" &&
                                                                                                  g.log.find("another model than the one remembered") != std::string::npos, g.said);
    car().model = kSaloon;
    // and after a load every number may name another vehicle, also one of the same model: what was kept goes when the loading screen has gone
    garage();
    press(Row::trackWidth, 1), press(Row::trackWidth, 1);
    const auto loaded = car().parts;
    vinco::loadCame();
    care::stanceBack(g.now), pass(120);
    check("stance: after a load nothing of the car of before is put on the one that has its number", car().parts == loaded && g.said == "Stance: nothing changed on this vehicle" &&
                                                                                                         g.log.find("a load - what 1 vehicle(s) held before is forgotten") != std::string::npos, g.said + " " + g.log);
    garage();
    care::stance(Row::trackWidth, Where::all, 1, g.now);
    vinco::loadCame();
    const int readsAfterLoad = g.partReads;
    pass(1000);
    check("stance: a fit that was under way when the load came reads nothing back and says nothing", g.partReads == readsAfterLoad && g.said.empty() && !care::busy(), g.said);

    // a car that comes with a part of its own in the place
    garage();
    constexpr uint32_t kUnknown = 0x777;
    know(kUnknown, kFront), car().parts.insert(kUnknown);
    press(Row::height, -1), press(Row::height, 1);
    check("stance: standard is what the car came with", in(kFront) == kUnknown && in(kRear) == 0);
    garage();
    car().parts.insert(care::stepPart(Row::height, Where::front, Kind::car, 5)), car().parts.insert(care::stepPart(Row::height, Where::rear, Kind::car, 5));
    const auto came = car().parts;
    press(Row::height, 1);
    check("stance: starts from the step the car has", step(Row::height) == 6);
    care::stanceBack(g.now), pass(120);
    check("stance: as before is the car's own step", car().parts == came);

    // refused, and thrown off
    garage();
    const auto whole = car().parts;
    g.refused.insert(care::stepPart(Row::height, Where::rear, Kind::car, 1));
    care::stance(Row::height, Where::all, 1, g.now), pass(600);
    check("stance: it waits before it calls a part refused", g.said.empty(), g.said);
    pass(200);
    check("stance: a kit that refuses one end gets neither", car().parts == whole && g.said == "Ride height: this vehicle's kit has no such part", g.said);
    garage();
    g.refused.insert(care::stepPart(Row::height, Where::rear, Kind::car, 1));
    care::stance(Row::height, Where::all, 1, g.now);
    const int readsBefore = g.partReads;
    pass(680);
    check("stance: while it waits the parts are read ten times a second, not in every picture", g.partReads - readsBefore >= 5 && g.partReads - readsBefore <= 7 && g.said.empty(), std::to_string(g.partReads - readsBefore));
    pass(120);
    check("stance: and the last look still comes in time", g.said == "Ride height: this vehicle's kit has no such part", g.said);
    garage();
    g.throwsOff.insert(care::stepPart(Row::wheelWidth, Where::all, Kind::car, 1));
    care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(1600);
    check("stance: wheels that fall off come back", car().parts == whole && g.said == "Wheel width: does not fit this car", g.said);

    garage(), g.sits = {};
    care::stance(Row::height, Where::all, 1, g.now);
    check("stance: on foot", g.said == "Stance: get into a vehicle first");
    garage(), g.listThere = false;
    care::stance(Row::height, Where::all, 1, g.now), pass(200);
    check("stance: the list is not there yet, nothing is touched", car().parts == whole && g.said.find("not read yet") != std::string::npos);
    garage(), car().readable = false;
    care::stance(Row::height, Where::all, 1, g.now), pass(200);
    check("stance: a car that cannot be read is left alone", car().parts == whole && g.said.find("could not be read") != std::string::npos);
    garage(), car().model = kBike;
    press(Row::wheelWidth, 1);
    check("stance: a motorbike gets its own width", car().parts.count(joaat("cmn_statmod_mc_wheel_width_increase_01")) == 1);
}

// "Stance and tyres: as before", when it goes wrong.
void undo() {
    const std::string failed = "Stance and tyres: some parts did not come back. Repair the car or take another one", nothing = "Stance: nothing changed on this vehicle";
    const auto back = [](int ms) { g.said.clear(), care::stanceBack(g.now), pass(ms); };
    const uint32_t wide = care::stepPart(Row::wheelWidth, Where::all, Kind::car, 1);
    const auto widened = [&] { garage(), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(120), g.holdsWheels.insert(wide); };
    garage();
    const auto whole = car().parts;
    widened(), back(3000);
    check("undo: wheels that fall off come back", car().parts == whole && g.said == "Stance and tyres: 1 slot(s) as before" && !care::busy(), g.said);
    back(100);
    check("undo: and then all is done", g.said == nothing, g.said);

    widened(), g.refused.insert(kWheelPart), back(3000);
    check("undo: wheels that stay off are said", !car().parts.count(kWheelPart) && !car().parts.count(wide) && g.said == failed && !care::busy(), g.said);
    g.refused.clear(), back(3000);
    check("undo: and can be asked for again", car().parts == whole && g.said.find("as before") != std::string::npos, g.said);

    // the part the car came with is what throws them off
    constexpr uint32_t kOwn = 0x777;
    garage(), know(kOwn, kFront), car().parts.insert(kOwn);
    const auto came = car().parts;
    const auto lifted = [&] { garage(), know(kOwn, kFront), car().parts.insert(kOwn), care::stance(Row::height, Where::all, 1, g.now), pass(120); };
    lifted(), g.throwsOff.insert(kOwn), back(3000);
    check("undo: also when a part that is put back throws them off", car().parts == came && g.said.find("as before") != std::string::npos, g.said);

    lifted(), g.refused.insert(kOwn), back(3000);
    check("undo: a part that is refused", !car().parts.count(kOwn) && !in(kRear) && g.said == failed, g.said);
    back(3000);
    check("undo: refused once more", g.said == failed, g.said);
    g.refused.clear(), back(3000);
    check("undo: what did not come back can be asked for again", car().parts == came && g.said == "Stance and tyres: 1 slot(s) as before", g.said);
    back(100);
    check("undo: until it is there", g.said == nothing, g.said);

    lifted(), g.refused.insert(kOwn), back(3000), g.refused.clear();
    care::stance(Row::height, Where::front, -1, g.now), pass(1000), back(3000);
    check("undo: a change in between does not take its place", car().parts == came, g.said);

    // it cannot be read any more, or you are in another car before it was read back
    garage(), care::stance(Row::camber, Where::all, 1, g.now), car().readable = false, pass(1000), car().readable = true, back(3000);
    check("undo: a fit that could not be read back is known", car().parts == whole, g.said);
    garage(), care::stance(Row::camber, Where::all, 1, g.now), g.sits = kSecond, care::stance(Row::camber, Where::all, 1, g.now), pass(120), g.sits = kCar, back(3000);
    check("undo: a fit in the car you left is known", car().parts == whole, g.said);
}

// A step or a set that does not go on, and the kit does not take back what was there before: "as before" still knows it.
void lost() {
    const std::string failed = "Stance and tyres: some parts did not come back. Repair the car or take another one";
    constexpr uint32_t kOwn = 0x777, kNameless = 0x778;
    std::set<uint32_t> came;
    const auto owned = [&] { garage(), know(kOwn, kFront), car().parts.insert(kOwn), g.refused.insert(kOwn), came = car().parts; };
    const auto back = [&](const std::string& what) {  // the kit takes everything again
        g.refused.clear(), g.throwsOff.clear(), g.said.clear(), care::stanceBack(g.now), pass(3000);
        check("lost: " + what, car().parts == came && g.said.find("as before") != std::string::npos && !care::busy(), g.said);
        care::stanceBack(g.now);
        check("lost: " + what + ": then all is done", g.said == "Stance: nothing changed on this vehicle", g.said);
    };
    const uint32_t wide = care::stepPart(Row::wheelWidth, Where::all, Kind::car, 1), secondStep = care::stepPart(Row::height, Where::front, Kind::car, 2);
    const auto refusedRear = [&] { owned(), g.refused.insert(care::stepPart(Row::height, Where::rear, Kind::car, 1)), care::stance(Row::height, Where::all, 1, g.now); };
    const auto thrown = [&] { garage(), came = car().parts, g.throwsOff.insert(wide), g.refused.insert(kWheelPart); };

    refusedRear(), pass(4000);
    check("lost: it is said", !car().parts.count(kOwn) && g.said == failed && std::count(g.notes.begin(), g.notes.end(), "Ride height: this vehicle's kit has no such part") == 1, g.said);
    back("the car's own part, after a step that was refused");
    thrown(), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(4000);
    check("lost: the wheels are said", !car().parts.count(kWheelPart) && g.said == failed, g.said);
    back("the wheels, after a step that threw them off");
    thrown(), care::stance(Row::camber, Where::all, 1, g.now), pass(500), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(4000);
    back("the wheels, with another row changed before");
    thrown(), g.places.erase(kWheelPart), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(4000);
    check("lost: a wheel without a known place is off", !car().parts.count(kWheelPart) && g.said == failed, g.said);
    back("a wheel without a known place");
    garage(), car().parts.insert(kNameless), came = car().parts, g.throwsOff.insert(wide), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(900);
    car().parts.erase(kNameless), g.refused.insert(kNameless), pass(4000);
    back("a part that went while the others came back");
    for (const int wait : {0, 60, 2500}) {
        owned(), g.refused.insert(secondStep);
        care::stance(Row::height, Where::front, 1, g.now), pass(wait), care::stance(Row::height, Where::front, 1, g.now), pass(5000);
        check("lost: the first step is on", step(Row::height, Where::front) == 1, std::to_string(step(Row::height, Where::front)));
        back("two steps, the second refused, " + std::to_string(wait) + " ms apart");
    }
    // something else happens before the old parts are looked at
    refusedRear(), pass(900), care::stance(Row::camber, Where::all, 1, g.now), pass(3000);
    check("lost: the next step goes on", step(Row::camber) == 1 && !car().parts.count(kOwn), g.said);
    back("the next step came in between");
    refusedRear(), pass(900), g.refused.insert(care::stepPart(Row::camber, Where::all, Kind::car, 1)), care::stance(Row::camber, Where::all, 1, g.now), pass(5000);
    back("the next step came in between and was refused as well");
    thrown(), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(900), car().readable = false, pass(1000), car().readable = true;
    back("the car could not be read");
    for (const int wait : {60, 900}) {
        thrown(), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(wait);
        g.sits = kSecond, care::stance(Row::camber, Where::all, 1, g.now), pass(3000), g.sits = kCar;
        back("you were in another car after " + std::to_string(wait) + " ms");
    }
    thrown(), care::stance(Row::wheelWidth, Where::all, 1, g.now), pass(900);
    back("as before while they are being put back");
}

// Two of the game's tyre sets, chosen quickly.
void quickSets() {
    constexpr uint32_t kRearSet = 0x603, kOtherSet = 0x604;
    const care::Tyres front{"Set A", kSetPart}, rear{"Set B", kRearSet}, other{"Set C", kOtherSet};
    const auto two = [&](const care::Tyres& a, const care::Tyres& b, uint32_t refused) {
        garage(), know(kRearSet, joaat("tyre_presets_rear")), know(kOtherSet, kFrontTyres), g.refused.insert(refused);
        care::fitTyres(a, g.now), pass(100), care::fitTyres(b, g.now), pass(5000);
    };
    const auto said = [](const char* words) { return std::count(g.notes.begin(), g.notes.end(), words); };
    two(front, rear, kSetPart);
    check("two sets: the first is refused, the second is for another place", car().parts.count(kRearSet) && in(kFrontTyres) == kTyrePart && !care::busy(), g.said);
    check("two sets: each is said for itself", said("Set A: this vehicle's kit has no such part") == 1 && said("Fitted on this vehicle: Set B") == 1 && g.notes.size() == 2, g.said);
    two(rear, front, kSetPart);
    check("two sets: the second is refused, the first stays", car().parts.count(kRearSet) && in(kFrontTyres) == kTyrePart && g.said == "Set A: this vehicle's kit has no such part", g.said);
    two(front, other, kSetPart);
    check("two sets: for one place only the last one counts", in(kFrontTyres) == kOtherSet && !said("Set A: this vehicle's kit has no such part"), g.said);
}

// Presses faster than the car is read back.
void quick() {
    const auto press = [](Row row, int way, int wait = 60) { care::stance(row, Where::all, way, g.now), pass(wait); };
    const auto refuseThird = [] { garage(), g.refused.insert(care::stepPart(Row::trackWidth, Where::all, Kind::car, 3)); };
    const std::string refused = "Track width: this vehicle's kit has no such part";
    refuseThird();
    const auto whole = car().parts;
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(5000);
    check("quick: it stops at the last step the car takes", step(Row::trackWidth) == 2 && g.said == refused && !care::busy(), std::to_string(step(Row::trackWidth)) + " " + g.said);
    care::stanceBack(g.now), pass(1000);
    check("quick: and as before is still known", car().parts == whole, g.said);
    refuseThird();
    for (int n = 4; n <= 30; ++n) g.refused.insert(care::stepPart(Row::trackWidth, Where::all, Kind::car, n));
    for (int n = 0; n < 20; ++n) press(Row::trackWidth, 1, 0);
    pass(5000);
    check("quick: all in one moment", step(Row::trackWidth) == 2 && !care::busy(), std::to_string(step(Row::trackWidth)));
    refuseThird(), g.throwsOff.insert(care::stepPart(Row::trackWidth, Where::all, Kind::car, 2));
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(5000);
    check("quick: or at the last one that leaves the wheels on", step(Row::trackWidth) == 1 && car().parts.count(kWheelPart), std::to_string(step(Row::trackWidth)) + " " + g.said);
    refuseThird(), press(Row::camber, 1);
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(5000);
    check("quick: another row keeps its step", step(Row::camber) == 1 && step(Row::trackWidth) == 2, std::to_string(step(Row::camber)));
    refuseThird();
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(900), press(Row::camber, 1), press(Row::trackWidth, -1), pass(6000);
    check("quick: what is pressed meanwhile comes after it", step(Row::trackWidth) == 1 && step(Row::camber) == 1, std::to_string(step(Row::trackWidth)) + " " + std::to_string(step(Row::camber)));
    refuseThird();
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(900), care::stanceBack(g.now), pass(3000);
    check("quick: as before ends it", car().parts == whole && !care::busy(), g.said);
    refuseThird(), press(Row::height, 1, 200), care::stanceBack(g.now);
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(6000);
    check("quick: right after as before", step(Row::trackWidth) == 2 && step(Row::height) == 99, std::to_string(step(Row::height)));
    garage(), g.refused.insert(care::stepPart(Row::camber, Where::all, Kind::car, 1));
    for (int n = 0; n < 29; ++n) press(Row::trackWidth, 1, 120);
    press(Row::camber, 1), press(Row::trackWidth, 1), pass(900), g.notes.clear();
    for (int n = 0; n < 5; ++n) press(Row::trackWidth, 1);
    pass(6000);
    check("quick: that a row ends is said once", step(Row::trackWidth) == 30 && !care::busy() && std::count(g.notes.begin(), g.notes.end(), "Track width: no further step") == 1,
          std::to_string(step(Row::trackWidth)) + " " + g.said);
    refuseThird();
    for (int n = 0; n < 3; ++n) press(Row::trackWidth, 1);
    pass(900), g.sits = kSecond, pass(3000);
    check("quick: another car gets none of it", car().parts == whole && !care::busy());
}

// The game's list will not come: the rows say why.
void listOff() {
    const std::string unknown = "This version of the game is not known to the menu", unreadable = "The game's list could not be read. The next load tries again; the reason is in the log.";
    const std::string moment = "The game's list of vehicle parts is not read yet: try again in a moment";
    for (const std::string& why : {unknown, unreadable}) {
        garage(), g.partsOff = why;
        care::stance(Row::height, Where::all, 1, g.now);
        check("list off: a step", g.said == why, g.said);
        g.said.clear(), care::stanceBack(g.now);
        check("list off: as before", g.said == why, g.said);
        rows::g_tyreSets.clear(), g.said.clear(), rows::fitTyres();
        check("list off: the tyre sets", g.said == why, g.said);
        g.partsOff.clear(), g.goodsOff = why, g.said.clear(), rows::fitTyres();
        check("list off: the tyre sets without the goods", g.said == why, g.said);
        g.said.clear(), care::stance(Row::height, Where::all, 1, g.now), pass(120);
        check("list off: a step does not need the goods", step(Row::height) == 1, g.said);
    }
    garage(), g.listThere = false, rows::fitTyres();
    check("list off: not while it is being read", g.said == moment, g.said);
}

// Four times a second: the menu has to ask in each tick, in front of what it does twice a second only.
void repairInTheMenu(const std::string& source) {
    std::ifstream file(source + "/menu/menu.cpp", std::ios::binary);
    const std::string menu((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto body = [&](const char* head) {
        const std::size_t from = menu.find(head), to = menu.find("\n}", from);
        return from == std::string::npos ? std::string() : menu.substr(from, to - from);
    };
    const std::string held = body("void tickHeld() {"), car = body("void heldVehicle() {"), own = body("void tickAutoRepair() {");
    const std::size_t asks = held.find("tickAutoRepair()"), halfSecond = held.find("g_lastSlow < 500");
    check("repair: the menu asks in each tick", asks != std::string::npos && halfSecond != std::string::npos && asks < halfSecond && own.find("vehicleNeedsRepair") != std::string::npos &&
                                                    !car.empty() && car.find("vehicleNeedsRepair") == std::string::npos);
}

void tyres() {
    garage();
    g_sets = {kSetGood, 0x702};
    g_goods = {{kSetGood, 0, 0, 0, kSetPart, goods::Group::none, true}, {0x702, 0, 0, 0, 0x602, goods::Group::none, true}};
    const auto sets = care::tyreSets();
    check("tyres: the game's sets by name", sets.size() == 2 && sets[0].part == 0x602 && sets[1].name == "Harbour Drift tyres");
    care::fitTyres(sets[0], g.now);
    check("tyres: a set without a place is refused", g.said == "Tyres: the game knows no slot for Alley tyres", g.said);
    care::fitTyres(sets[1], g.now), pass(120);
    check("tyres: fitted and read back", in(kFrontTyres) == kSetPart && g.said == "Fitted on this vehicle: Harbour Drift tyres", g.said);
    care::stanceBack(g.now), pass(120);
    check("tyres: as before", in(kFrontTyres) == kTyrePart);
    g.refused.insert(kSetPart);
    care::fitTyres(sets[1], g.now), pass(800);
    check("tyres: refused in words", in(kFrontTyres) == kTyrePart && g.said == "Harbour Drift tyres: this vehicle's kit has no such part", g.said);
    garage(), g.refused.insert(kSetPart), g.offers = {kSetPart, kSetPart + 1};
    care::fitTyres(sets[1], g.now), pass(1500);
    check("tyres: refused although the car's own list has it: the words do not blame the kit", in(kFrontTyres) == kTyrePart && g.said == "Harbour Drift tyres: the game did not put it on this car.", g.said);

    // a set the game takes apart: its own number is never on the car, what it stands for is
    constexpr uint32_t kTread = 0x801, kNewRubber = 0x802, kOldRubber = 0x803;
    garage(), know(kTread, joaat("tyres_tread")), know(kNewRubber, joaat("tyres")), know(kOldRubber, joaat("tyres")), car().parts.insert(kOldRubber), g.standsFor[kSetPart] = {kTread, kNewRubber};
    const auto old = car().parts;
    care::fitTyres(sets[1], g.now), pass(800);
    check("tyres: a set in pieces is fitted, not refused", car().parts.count(kTread) && in(joaat("tyres")) == kNewRubber && g.said == "Fitted on this vehicle: Harbour Drift tyres", g.said);
    care::stanceBack(g.now), pass(1000);
    check("tyres: and as before takes the pieces off", car().parts == old && g.said.find("as before") != std::string::npos, g.said);
    garage();

    const uint32_t all = joaat("cmn_statmod_tyres_all_slick"), front = joaat("cmn_statmod_tyres_front_slick"), rear = joaat("cmn_statmod_tyres_rear_slick");
    check("tyres: the numbers of the table", all == 0x899A9B73 && front == 0x06DCA2DF && joaat("cmn_statmod_tyres_bike_all_sport") == 0xD3312F9D);
    know(all, 0x40665BB5), know(front, 0x41), know(rear, 0x42), know(joaat("cmn_statmod_tyres_all_drift"), 0x40665BB5), know(joaat("cmn_statmod_tyres_bike_all_sport"), 0x40665BB5);
    const auto kinds = care::tyreKinds(Kind::car);
    check("tyres: kinds for a car, those the game has", kinds.size() == 5 && !kinds[0].part && kinds[1].name == "Slick" && kinds[2].name == "Slick, front" && kinds[4].name == "Drift");
    check("tyres: kinds for a motorbike", care::tyreKinds(Kind::motorbike).size() == 2 && care::tyreKinds(Kind::bicycle).size() == 1);
    for (const auto& kind : care::tyreKinds(Kind::car)) check("tyres: short enough for a choice: " + kind.name, kind.name.size() <= 24);
    const auto before = car().parts;
    care::fitKind(kinds[2], g.now), pass(120);
    check("tyres: in front only", in(0x41) == front && !in(0x40665BB5));
    care::fitKind(kinds[4], g.now), pass(120);
    check("tyres: for all wheels, what was in front goes", !in(0x41) && in(0x40665BB5) == kinds[4].part);
    care::fitKind(kinds[0], g.now), pass(120);
    check("tyres: as the game made it", car().parts == before && g.said == "Tyres: as the game made it", g.said);

    // kept in the save with slicks, nothing fitted since
    const auto saved = [&] { care::startAnew(), car().parts = before, car().parts.insert(all), car().parts.insert(front); };
    saved(), care::fitKind(kinds[0], g.now), pass(120);
    check("tyres: as the game made it, also after an earlier session", car().parts == before && g.said == "Tyres: as the game made it", g.said);
    care::stanceBack(g.now), pass(120);
    check("tyres: and as before brings them back", in(0x40665BB5) == all && in(0x41) == front, g.said);
    saved(), care::fitKind(kinds[4], g.now), pass(120), care::fitKind(kinds[0], g.now), pass(120);
    check("tyres: as the game made it, by way of another kind", car().parts == before, g.said);
    saved(), care::fitKind(kinds[4], g.now), pass(120);
    check("tyres: one kind at a time, whoever fitted the others", in(0x40665BB5) == kinds[4].part && !in(0x41));
    care::startAnew(), car().parts = before, care::fitKind(kinds[0], g.now);
    check("tyres: a car with its own ones has nothing to change", car().parts == before && g.said == "Stance: nothing changed on this vehicle", g.said);
    constexpr uint32_t kUnknown = 0x778;
    know(kUnknown, 0x40665BB5), car().parts.insert(kUnknown);
    care::fitKind(kinds[1], g.now), pass(120), care::fitKind(kinds[0], g.now), pass(120);
    check("tyres: a part we have no name for came with the car", in(0x40665BB5) == kUnknown);
    saved(), g.versions = {{1, kSaloon, {kDoorPart, all}}, {2, kBike, {front}}};
    care::fitKind(kinds[4], g.now), pass(120), care::fitKind(kinds[0], g.now), pass(120);
    check("tyres: those of a version of this model are the game's own", in(0x40665BB5) == all && !in(0x41));

    garage(), car().model = kBoat;
    const auto boat = car().parts;
    care::fitTyres(sets[1], g.now), pass(120);
    check("tyres: not on a boat or an aircraft", car().parts == boat && g.said == "Tyres: only for cars, motorbikes and bicycles", g.said);
    care::stance(Row::height, Where::all, 1, g.now), pass(120);
    check("stance: not on a boat or an aircraft", car().parts == boat && g.said == "Stance: only for cars, motorbikes and bicycles", g.said);
}

void tyreRow() {
    garage(), g.now = 1000000;
    const uint32_t slick = joaat("cmn_statmod_tyres_all_slick"), road = joaat("cmn_statmod_tyres_all_road");
    know(slick, 0x40665BB5), know(road, 0x40665BB5), ++carparts::g_version;
    const auto both = [](int ms) {
        for (int left = ms; left > 0; left -= 20) g.now += 20, care::tick(g.now), rows::tickTyreRows();
    };
    const auto shown = [] { return rows::tyreKindNames()[static_cast<std::size_t>(rows::g_tyreKind)]; };
    const auto choose = [](int entry) { rows::g_tyreKind = entry, rows::fitTyreKind(entry); };
    both(600);
    check("row of the tyres: a normal car", rows::tyreKindNames() == std::vector<std::string>{"As the game made it", "Road", "Slick"} && shown() == "As the game made it", shown());
    g.refused.insert(slick), choose(2), both(400);
    check("row of the tyres: what you chose while it is being fitted", shown() == "Slick", shown());
    both(1800);
    check("row of the tyres: refused, so it shows what the car has", g.said == "Slick: this vehicle's kit has no such part" && shown() == "As the game made it", shown());
    g.refused.clear(), rows::stanceBack(), choose(2), both(1000);  // UNDO: what was refused is asked for again
    check("row of the tyres: fitted", car().parts.count(slick) && shown() == "Slick", shown());
    rows::stanceBack(), both(1000);
    check("row of the tyres: after UNDO", !car().parts.count(slick) && shown() == "As the game made it", shown());
    car().parts.insert(road), both(600);
    check("row of the tyres: fitted in a workshop", shown() == "Road", shown());
    choose(0), both(1000);
    check("row of the tyres: the first entry takes them off", !car().parts.count(road) && shown() == "As the game made it", g.said);
    g.cars[kSecond.b].parts.insert(slick), g.sits = kSecond, both(600);
    check("row of the tyres: another car", shown() == "Slick", shown());
    g.sits = {}, both(600);
    check("row of the tyres: on foot it stays", shown() == "Slick", shown());
    // What a model refused is not offered to it again, and to another model it is.
    garage(), g.now = 1100000, g_memory = {}, know(slick, 0x40665BB5), know(road, 0x40665BB5), ++carparts::g_version, both(600);
    g.refused.insert(slick), choose(2), both(3000);
    check("tyres not taken: known for the model, the row keeps it for now", g_memory.holds(car().model, slick) && rows::tyreKindNames().size() == 3);
    g.cars[kSecond.b].model = kBoat, g.sits = kSecond, both(600), g.sits = kCar, both(600);
    check("tyres not taken: the next time in this model they are not in the row", rows::tyreKindNames() == std::vector<std::string>{"As the game made it", "Road"}, shown());
    g_memory.forget(car().model), g.sits = kSecond, both(600), g.sits = kCar, both(600), g.refused.clear(), choose(2), both(3000);
    check("tyres not taken: offered again when you ask for it", car().parts.count(slick) && !g_memory.count(car().model), g.said);
    g_memory = {};
}

// The row under NUM 4 and 6: it steps by one, comes round at its ends, and fits at once.
void tyreSteps() {
    garage(), g.now = 2000000, g.sits = kSecond;
    for (const char* const word : {"extreme_offroad", "offroad", "allterrain", "road", "road_performance", "semislick", "slick"})
        for (const char* const end : {"all_", "front_", "rear_"}) know(joaat((std::string("cmn_statmod_tyres_") + end + word).c_str()), 0x40665BB5);
    know(joaat("cmn_statmod_tyres_all_drift"), 0x40665BB5), ++carparts::g_version;
    const auto both = [](int ms) {
        for (int left = ms; left > 0; left -= 20) g.now += 20, care::tick(g.now), rows::tickTyreRows();
    };
    const auto entries = [] { return static_cast<int>(rows::g_tyreKinds.size()); };
    const auto shown = [] { return rows::tyreKindNames()[static_cast<std::size_t>(rows::g_tyreKind)]; };
    const auto press = [&](int way) { rows::g_tyreKind = (rows::g_tyreKind + way + entries()) % entries(), rows::fitTyreKind(rows::g_tyreKind); };
    const auto refuse = [](std::initializer_list<const char*> words) {
        for (const char* const word : words) g.refused.insert(joaat((std::string("cmn_statmod_tyres_") + word).c_str()));
    };
    const auto walk = [&](int way, int wait) {  // the kinds that were on the car while you went once round and back again
        std::set<std::string> had;
        for (int n = 0; n < 60; ++n) press(way), both(wait), had.insert(shown());
        return had;
    };
    both(600);
    check("steps of the tyres: all kinds", entries() == 23, std::to_string(entries()));
    for (const int way : {1, -1})
        for (const int wait : {3000, 1500, 700}) {
            g.sits = kCar, both(600), g.sits = kSecond, g.refused.clear(), refuse({"all_extreme_offroad", "front_extreme_offroad", "rear_extreme_offroad", "all_drift"}), both(600);
            const auto had = walk(way, wait);
            // pressed faster than the car is read back, a refused kind may still stand in the row for a moment
            const auto real = std::count_if(had.begin(), had.end(), [](const std::string& kind) { return kind != "Drift" && kind.rfind("Extreme", 0) != 0; });
            check("steps of the tyres: refused ones are passed, " + std::to_string(way) + " every " + std::to_string(wait) + " ms", real == 19, std::to_string(real) + " " + g.said);
        }
    g.refused.clear(), rows::stanceBack(), both(1000), press(1), both(3000);
    check("steps of the tyres: UNDO, and each is asked for again", shown() == rows::tyreKindNames()[1], shown());
    rows::stanceBack(), both(1000), refuse({"all_extreme_offroad"}), press(1), both(3000);
    check("steps of the tyres: a refused one is said, and the row shows what is on", g.said.find("kit has no such part") != std::string::npos && !rows::g_tyreKind, g.said);
    press(1), both(3000);
    check("steps of the tyres: the next press takes the next one", rows::g_tyreKind == 2, shown());
    press(-1), both(3000);
    check("steps of the tyres: and back past it", rows::g_tyreKind == 0, shown());
    g.refused.clear(), press(1), both(3000);
    check("steps of the tyres: from the first entry all are tried again", rows::g_tyreKind == 1, shown());
    rows::stanceBack(), both(1000), refuse({"all_extreme_offroad"}), press(1), both(3000), g.sits = kCar, both(600), press(1), both(3000);
    check("steps of the tyres: another car is asked for itself", g.said.rfind("Extreme off-road: ", 0) == 0, g.said);
    for (const auto& kind : rows::g_tyreKinds)
        if (kind.part) g.refused.insert(kind.part);
    for (int n = 0; n < 60; ++n) g.said.clear(), press(1), both(3000);
    check("steps of the tyres: a kit that takes none still answers", g.said.find("kit has no such part") != std::string::npos && !rows::g_tyreKind, g.said);
    // a kind this model comes with: the first entry leaves it on, so the row must get past that one as well
    garage(), g_memory = {}, g.now = 3000000, car().parts.insert(joaat("cmn_statmod_tyres_all_extreme_offroad"));
    for (const char* const word : {"all_extreme_offroad", "all_drift", "all_slick"}) know(joaat((std::string("cmn_statmod_tyres_") + word).c_str()), 0x40665BB5);
    g.versions = {{1, kSaloon, {joaat("cmn_statmod_tyres_all_extreme_offroad")}}}, ++carparts::g_version, both(600);
    check("steps of the tyres: the model's own kind", rows::g_tyreKind == 1 && entries() == 4, shown());
    press(-1), both(3000), press(-1), both(3000);
    check("steps of the tyres: past the first entry when that is the same", shown() == "Drift", shown());
}

void languages(const std::string& source) {
    for (const char* const words : {"Fitted on this vehicle: Alley tyres", "Fitted on this vehicle: Slick, front", "Fitted on this vehicle: Off-road, rear"}) g_spoken.insert(words);
    std::set<std::string> forced;  // as the workshop says it
    for (const vinco::Answer& answer : g_forced)
        for (const bool on : {true, false}) forced.insert("Chrome bumper: " + care::forceText(answer, on));
    g_spoken.insert(forced.begin(), forced.end());
    vtest::checkSpoken(source, g_spoken);
    for (const std::string& words : forced)
        for (const int language : {vhlang::DE, vhlang::ES}) {  // no piece of it is left in English
            const std::string said = vtest::inLanguage(language, words);
            const bool english = said.find("fit") != std::string::npos || said.find("vehicle ") != std::string::npos || said.find("the ") != std::string::npos || said.find("called") != std::string::npos;
            check(std::string("languages: all of it: ") + vhlang::kCode[language] + ": " + words, !english, said);
        }
    const std::string german = vtest::inLanguage(vhlang::DE, "Fitted on this vehicle: Slick, front"), spanish = vtest::inLanguage(vhlang::ES, "Fitted on this vehicle: Slick, front");
    check("languages: the whole sentence", german == "An diesem Fahrzeug angebaut: Slick, vorn" && spanish.find("Montado en este") == 0 && spanish.find("front") == std::string::npos, german + " / " + spanish);
}

void fallen() {
    const auto place = [](uint32_t part) -> uint32_t {
        switch (part) {
        case 1: case 11: return joaat("bumper_f");
        case 2: return joaat("bullbars");
        case 3: case 13: return joaat("doors");
        case 4: return joaat("wheel_size");
        case 5: return joaat("spoiler");
        case 6: return joaat("tyre_presets");
        case 7: return joaat("tyre_presets_rear");
        default: return 0;
        }
    };
    using care::Look;
    check("off: replaced in its own place, fine", care::thrownOff({1, 3}, {11, 13}, place, Look::fit).empty());
    check("off: a bull bar stands in for the bumper", care::thrownOff({1}, {2}, place, Look::fit).empty());
    check("off: doors went", care::thrownOff({1, 3}, {1}, place, Look::fit) == care::Parts{3});
    check("off: a spoiler may go", care::thrownOff({1, 5}, {1}, place, Look::fit).empty());
    check("off: a size counts after a fit, not after a version", care::thrownOff({1, 4}, {1}, place, Look::fit) == care::Parts{4} && care::thrownOff({1, 4}, {1}, place, Look::version).empty());
    check("off: not what was meant", care::thrownOff({1, 4}, {1}, place, Look::fit, {joaat("wheel_size")}).empty());
    check("off: old tyres behind do not stand for those in front", care::thrownOff({6, 7}, {7}, place, Look::fit) == care::Parts{6});
    check("off: a part without a place may be a wheel", care::thrownOff({1, 100}, {1}, place, Look::fit, {}, 0) == care::Parts{100} && care::thrownOff({1, 100}, {1, 101}, place, Look::fit, {}, 0).empty() &&
                                                             care::thrownOff({1, 100}, {1}, place, Look::version).empty());
}

// One part went on: does it fit? "Wheel 38" of the game (0x7AA9E314) took rims, tyres, caps and one more off, came alone, and the car stood on its
// brake discs (2026-12-24: 164 parts became 161). Another rim swaps the same places and stays.
void fits() {
    enum : uint32_t { kDoor = 3, kRim = 20, kRubber, kCap, kInk, kNextRim = 30, kNextRubber, kNextCap, kWheel38 = 40, kWheel39, kTyreSet, kWing = 50, kSpacer };
    const auto place = [](uint32_t part) -> uint32_t {
        switch (part) {
        case kDoor: return joaat("doors");
        case kRim: case kNextRim: return joaat("rims");
        case kRubber: case kNextRubber: return joaat("tyres");
        case kCap: case kNextCap: return 0x07BE9004;
        case kInk: return joaat("tyres_sidewall_sticker");
        case kWheel38: case kWheel39: return joaat("wheels");
        case kTyreSet: return joaat("tyre_presets");
        case kWing: return joaat("spoiler");
        case kSpacer: return joaat("wheel_spacing");
        default: return 0;
        }
    };
    using care::Parts;
    const Parts whole{kDoor, kRim, kRubber, kCap, kInk};
    const auto off = [&](uint32_t part, const Parts& now, bool ofWheels = false) { return care::thrownOffBy(part, whole, now, place, ofWheels); };
    check("fits: Wheel 38 throws the wheels off", off(kWheel38, {kDoor, kWheel38}) == Parts{kRim, kRubber, kCap, kInk});
    check("fits: also when something else came with it", off(kWheel38, {kDoor, kNextCap, kWheel38}) == Parts{kRim, kRubber});
    check("fits: it is no stand-in for the rims, not even with tyres of its own", off(kWheel38, {kDoor, kCap, kInk, kNextRubber, kWheel38}) == Parts{kRim});
    check("fits: a part of that place beside rims that stay", off(kWheel38, {kDoor, kRim, kRubber, kCap, kInk, kWheel38}).empty() && off(kWheel38, {kDoor, kRim, kRubber, kCap, kWheel38}).empty());
    check("fits: one of that place for another", care::thrownOffBy(kWheel39, {kDoor, kCap, kInk, kWheel38}, {kDoor, kWheel39}, place).empty());
    check("fits: another rim with its own tyres and caps", off(kNextRim, {kDoor, kNextRim, kNextRubber, kNextCap}).empty());
    check("fits: another rim alone, the caps go", off(kNextRim, {kDoor, kRubber, kNextRim}).empty());
    check("fits: another rim that throws the tyres off", off(kNextRim, {kDoor, kCap, kNextRim}) == Parts{kRubber});
    check("fits: a rim that takes the old one off and does not stay itself", off(kNextRim, {kDoor, kRubber, kCap, kInk}) == Parts{kRim});
    check("fits: a set of tyres for the tyres", off(kTyreSet, {kDoor, kRim, kCap, kTyreSet}).empty());
    check("fits: a wing may cost trims, not the doors", off(kWing, {kDoor, kRim, kRubber, kWing}).empty() && off(kWing, {kRim, kRubber, kCap, kInk, kWing}) == Parts{kDoor});
    check("fits: two parts without a place may go with a wing, none with a part of the wheels", care::thrownOffBy(kWing, {100, 101}, {kWing}, place).empty() && care::thrownOffBy(kWing, {100, 101, 102}, {kWing}, place).size() == 3 &&
                                                                                                      care::thrownOffBy(kNextRim, {100}, {kNextRim}, place) == Parts{100} && care::thrownOffBy(kSpacer, {100}, {kSpacer}, place).empty() &&
                                                                                                      care::thrownOffBy(kSpacer, {100}, {kSpacer}, place, true) == Parts{100});
}

void force() {
    garage();
    using vinco::Outcome;
    const auto fit = [](const Vehicle& v, uint32_t part) { return g_forced.emplace_back(care::fitByForce(v, part)); };
    check("by force: on the car", fit(kCar, kSetPart).outcome == Outcome::done && g.forced == 1 && car().parts.count(kSetPart));
    check("by force: a part the list lacks is not called", fit(kCar, 0xDEAD).outcome == Outcome::refused && g.forced == 1);
    check("by force: a car the game does not find", fit(kSecond, kSetPart).outcome == Outcome::unreadable && g.forced == 1);
    car().model = kFireEngine, know(0x888, joaat("boost"));
    check("by force: never a boost on a fire engine", fit(kCar, 0x1B6F6504).outcome == Outcome::refused && fit(kCar, 0x888).outcome == Outcome::refused && g.forced == 1);
    car().model = kSaloon, g.here = false;
    check("by force: another version of the game", fit(kCar, kSetPart).outcome == Outcome::notHere && g.forced == 1);
    g.here = true, g.crash = true;
    check("by force: a fault is caught", fit(kCar, kSetPart).outcome == Outcome::fault);
    g.crash = false;
    check("by force: and then it stays off", fit(kCar, kSetPart).outcome == Outcome::fault && g.forced == 1);
}

// The workshop's fit of one part that the kit refuses, the way menu.cpp looks at it: the car shows a change in the next picture.
void forceShowsLater() {
    using Next = care::FitWatch::Next;
    const auto picture = [] { for (const uint32_t part : std::exchange(g.coming, {})) add(car(), part); };
    struct End { std::string says; int looks = 0; bool putBack = false; };
    const auto fit = [&](bool mayForce) {
        garage();
        g.late = true;
        const care::Parts before(car().parts.begin(), car().parts.end());
        care::FitWatch watch;
        End end;
        for (; end.looks < 9;) {
            ++end.looks;
            picture();
            const int on = car().parts.count(kSetPart) ? 1 : 0;
            const care::Parts now(car().parts.begin(), car().parts.end());
            const bool fell = !care::thrownOff(before, now, [](uint32_t part) { return g.places[part]; }, care::Look::fit).empty();
            const Next next = watch.look(on, fell, mayForce, [] { return care::fitByForce(kCar, kSetPart); });
            if (next == Next::again) continue;
            end.putBack = next == Next::putBack, end.says = watch.text(on);
            break;
        }
        return end;
    };
    End end = fit(true);
    check("by force: judged one picture later: it went on", end.says == "force fit: add-part called - now fitted" && !end.putBack && end.looks == 2 && g.forced == 1, end.says);
    end = fit(false);
    check("by force: not without the switch", end.says == "the game did not put it on this vehicle" && end.looks == 1 && !g.forced, end.says);
    garage();
    {   // the wheel that the part throws off is gone in the next picture as well
        g.late = true, g.throwsOff.insert(kSetPart);
        const care::Parts before(car().parts.begin(), car().parts.end());
        care::FitWatch watch;
        const auto look = [&] {
            const care::Parts now(car().parts.begin(), car().parts.end());
            return watch.look(car().parts.count(kSetPart) ? 1 : 0, !care::thrownOff(before, now, [](uint32_t part) { return g.places[part]; }, care::Look::fit).empty(), true, [] { return care::fitByForce(kCar, kSetPart); });
        };
        const bool waits = look() == Next::again;
        picture();
        check("by force: a wheel that fell off with it is noticed", waits && !car().parts.count(kWheelPart) && look() == Next::putBack);
    }
    garage(), g.late = true;
    care::FitWatch never;
    const auto lost = [] { return care::fitByForce(kCar, kSetPart); };
    never.look(0, false, true, lost);
    check("by force: tried once, then it says that the part is not on", never.look(0, false, true, lost) == Next::over && g.forced == 1 && never.text(0) == "force fit: add-part called - still not on the vehicle", never.text(0));
    garage();
    care::FitWatch refused;
    check("by force: a refusal is said at once", refused.look(0, false, true, [] { return care::fitByForce(kCar, 0xDEAD); }) == Next::over && refused.text(0).find("does not have this part - still not") != std::string::npos, refused.text(0));
    care::FitWatch plain;
    check("a fit the game took", plain.look(1, false, true, lost) == Next::over && plain.text(1) == "fitted" && !g.forced);
}

// The number of the vehicle's own list of parts. On 2026-12-23 it came from a native that gives something else: every list was empty.
void ownGoods() {
    garage();
    const auto of = [](const Vehicle& v) { return care::goodsOf(v); };
    check("goods: the number out of the vehicle's component", of(kCar).number == 0x4400BEEF && of(kCar).why.empty(), of(kCar).why);
    check("goods: no vehicle", !of({}).number && of({}).why == "no vehicle" && of(Entity{2, 0x999}).why == "no vehicle");
    check("goods: a vehicle the game does not find", !of(kSecond).number && of(kSecond).why == "the vehicle was not found in the game's memory", of(kSecond).why);
    g.component = false;
    check("goods: no component", !of(kCar).number && of(kCar).why == "the vehicle takes no parts", of(kCar).why);
    g.component = true, g.number = 0, g.modsAsked = 0;
    check("goods: a vehicle that is being removed has no number, and 0 is not looked up", !of(kCar).number && of(kCar).why == "the vehicle takes no parts" && !g.modsAsked, of(kCar).why);
    const vinco::Answer forced = care::fitByForce(kCar, kWheelPart);
    check("by force: nor for this", !forced.ok() && forced.text == "force fit: the vehicle takes no parts" && !g.modsAsked && !g.forced, forced.text);
    g.number = 77, g.goods = 0;
    check("goods: 0 is none, and says so", !of(kCar).number && of(kCar).why == "the vehicle has none (0 in its component)", of(kCar).why);
    g.goods = 5, g.shut = true;
    check("goods: a component that ends too early", !of(kCar).number && of(kCar).why == "the number cannot be read in the component", of(kCar).why);
    g.shut = false, g.here = false;
    check("goods: another version of the game", !of(kCar).number && of(kCar).why == "not in this version of the game", of(kCar).why);
    g.here = true;
    check("goods: nothing of that is a fault", g.log.empty() && of(kCar).number == 5, g.log);
    g.crash = true;
    check("goods: a fault is caught and said", !of(kCar).number && g.log.find("the goods of a vehicle: fault 0xC0000005") != std::string::npos, g.log);
    g.crash = false;
    const std::string once = g.log;
    check("goods: then it stays off", !of(kCar).number && of(kCar).why == "switched off for this session after a fault" && g.log == once);
    garage();
}

}  // namespace

int main(int argc, char** argv) {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    g_table.vehicleParts = [](const VincoRef* v, uint32_t* out, int most) {
        const auto at = g.cars.find(v->b);
        ++g.partReads;
        if (at == g.cars.end() || !at->second.readable) return -1;
        int n = 0;
        for (const uint32_t part : at->second.parts)
            if (n < most) out[n++] = part;
        return n;
    };
    g_table.addVehiclePart = [](const VincoRef* v, uint32_t part) { return add(g.cars[v->b], part), 1; };
    g_table.dropVehiclePart = [](const VincoRef* v, uint32_t part) {
        if (g.cars[v->b].parts.erase(part) && g.holdsWheels.count(part)) g.cars[v->b].parts.erase(kWheelPart);
        return 1;
    };
    vinco::hook = &g_table;
    grip(), repair(), numbers(), stance(), undo(), lost(), quick(), quickSets(), listOff(), tyres(), tyreRow(), tyreSteps(), fallen(), fits(), forceShowsLater(), force(), ownGoods();
    if (argc > 1) languages(argv[1]), repairInTheMenu(argv[1]);
    else check("the folder of the source is given", false);
    return vtest::finish("carcaretest");
}
