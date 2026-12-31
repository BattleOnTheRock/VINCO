// The ray, the camera's direction, the free camera, the ghost, the wide view and the lens patch, against a made-up game: natives that
// keep a small world, and a page of code in place of the game's.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/features/viewing.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"
#include "support/name_hash.h"

namespace view = vinco::viewing;
using vinco::kDegree;
using vinco::Outcome;

namespace {

VincoHook g_table;
constexpr Entity kYou{1, 0x100}, kCar{2, 0x200}, kOther{3, 0x300}, kOthersCar{4, 0x400}, kStranger{5, 0x500}, kPlayer{6, 0x600};
constexpr uint64_t kNoShots = 0xF863094301664992ull;

struct Camera {
    uint32_t type = 0;
    bool active = false;
    Vector3 at, turn;
    float lens = 0;
};
struct Met {  // what a made-up ray meets
    bool any = false;
    Vector3 at, normal;
    Entity thing;
    int answer = 2;
};
struct World {
    // the menu's side
    Ped you = kYou;
    Vehicle car{};
    host::OwnRows rows;
    int rowsSet = 0;
    bool menu = false, taken = false, playing = true, flying = false;
    std::map<int, bool> keys;
    std::string notes, log;
    Entity teleported{};
    // the game's side
    Vector3 eye{0, -4, 1}, turn{};
    float lens = 50;
    bool dead = false, shooting = false;
    std::map<uint64_t, Vector3> places{{kYou.b, {0, 0, 1}}, {kCar.b, {0, 0, 1}}};
    std::map<uint64_t, bool> still, unseen, soft;
    std::map<int, Camera> cameras;
    std::map<uint32_t, bool> made, shown;  // by type: does the game make it, does it show it
    int nextCamera = 0, created = 0;
    bool script = false;  // script cameras are shown
    int forcedOut = 0;    // the game takes the picture back for so many looks
    bool focused = false;
    Vector3 focus;
    std::vector<Met> meets;
    Vector3 from, to;
    Entity ignored{};
    int rays = 0, what = 0, options = 0;
    bool crooked = false;  // a cell of the ray's answer did not lie at a multiple of 16
    int explosions = 0, fires = 0, noShots = 0, bolts = 0;
    Vector3 effect, force;
    Entity deleted{}, pushed{};
    std::vector<uint64_t> order, askedPlayer;
    std::map<uint64_t, bool> missing, faulty;
    uint32_t blocked = 0;
    float pace = 1.f;  // of the world
    int paces = 0;     // how often it was set
    int travels = 0, travelMs = 0, puts = 0;  // SET_CAM_PARAMS, how long, and how often a camera was put somewhere
    bool travelArgs = true;
    host::Away away = host::Away::no;
    int mission = 0;
} g;

// What the menu checks at its start (menu/used_natives.inc): everything that is called has to be in it.
struct Listed {
    uint64_t id;
    const char* name;
};
constexpr Listed kListed[] = {
#include "../menu/used_natives.inc"
};
std::set<uint64_t> g_unlisted;

float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}
Vector3 vector(const uint64_t* c) {
    Vector3 v;
    std::memcpy(&v, c, 12);
    return v;
}
// The game writes only the lowest byte of a yes or no; the rest is whatever was there.
void answer(uint64_t* result, bool yes) { result[0] = 0xAAAAAA00u | static_cast<unsigned>(yes); }
void give(uint64_t* result, float v) { std::memcpy(result, &v, 4); }
void give(uint64_t* result, const Vector3& v) { std::memcpy(result, &v, 12); }
void write(uint64_t cell, const void* bytes, std::size_t count) {
    g.crooked = g.crooked || cell % 16 != 0;
    std::memset(reinterpret_cast<void*>(cell), 0, 16);
    std::memcpy(reinterpret_cast<void*>(cell), bytes, count);
}
const Camera* shownCamera() {
    if (!g.script || g.forcedOut > 0) return nullptr;
    for (const auto& [handle, c] : g.cameras)
        if (c.active && (!g.shown.count(c.type) || g.shown[c.type])) return &c;
    return nullptr;
}

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t* fault) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (std::none_of(std::begin(kListed), std::end(kListed), [&](const Listed& l) { return l.id == id; })) g_unlisted.insert(id);
    if (g.missing.count(id)) return VINCO_CALL_UNKNOWN;
    if (g.faulty.count(id)) return *fault = 0xC0000005, VINCO_CALL_FAULT;
    const auto camera = [&]() -> Camera* {
        const auto it = g.cameras.find(static_cast<int>(c[0]));
        return it == g.cameras.end() ? nullptr : &it->second;
    };
    switch (id) {
    case 0x15B993B9A8320786ull: {  // CREATE_CAMERA
        const uint32_t type = static_cast<uint32_t>(c[0]);
        ++g.created;
        if (g.made.count(type) && !g.made[type]) return r[0] = static_cast<uint32_t>(-1), VINCO_CALL_DONE;
        g.cameras[g.nextCamera] = Camera{type, false, {}, {}, 0};
        r[0] = static_cast<uint64_t>(g.nextCamera++);
        break;
    }
    case 0x9EC7FF3778D6A435ull: if (Camera* k = camera()) k->active = c[1] != 0; break;
    case 0x1B6BD1B0CCD7EE98ull: g.script = c[0] != 0; break;
    case 0x2802AEBAB1981F49ull: g.cameras.erase(static_cast<int>(c[0])); break;
    case 0x89B028FBEAC52BA8ull: answer(r, camera() != nullptr); break;
    case 0x3AC92C60BBEA0759ull: answer(r, camera() && camera() == shownCamera()); break;
    case 0x611B6219061182BEull: if (Camera* k = camera()) k->at = vector(c + 1), ++g.puts; break;
    case 0x47C2B2F55B844000ull:  // there at once: the way is the game's
        if (Camera* k = camera()) k->at = vector(c + 1), k->turn = vector(c + 3), k->lens = number(c[5]), g.travelMs = static_cast<int>(c[6]), ++g.travels;
        break;
    case 0xF52878E69C20597Eull: if (Camera* k = camera()) k->turn = vector(c + 1); break;
    case 0x77262BD6D89991A6ull: if (Camera* k = camera()) k->lens = number(c[1]); break;
    case 0xF467A691A6ACDFDFull: give(r, g.eye); break;
    case 0xA7D6A859FDAD2D4Aull: give(r, g.turn); break;
    case 0x311391AF095691A5ull: give(r, g.lens); break;
    case 0x13D4BE90ACAD1FDAull: give(r, shownCamera() ? shownCamera()->at : g.eye); break;
    case 0xE1AF7095FB508868ull: give(r, shownCamera() ? shownCamera()->lens : g.lens); break;
    case 0x99BABF1DDA091077ull: g.focused = true, g.focus = vector(c); break;
    case 0x1B6C104179335083ull: g.focused = false; break;
    case 0x6C660BB25792A0F9ull: give(r, g.places[c[1]]); break;
    case 0xD1F0E9882BD42914ull: answer(r, c[1] != 0 && g.deleted.b != c[1]); break;
    case 0x18AFB44582A4E077ull: answer(r, g.dead && c[1] == kYou.b); break;
    case 0xD225B15A307E896Eull: answer(r, c[1] == kStranger.b || c[1] == kPlayer.b || c[1] == kOther.b || c[1] == kYou.b); break;
    case 0x73934974EDACB3CBull: g.askedPlayer.push_back(c[1]), answer(r, c[1] == kPlayer.b || c[1] == kYou.b); break;
    case 0xE5D157829F6B52FEull:
        if (c[1] == kOther.b) r[0] = kOthersCar.a, r[1] = kOthersCar.b;
        break;
    case 0x294E68AB82610485ull: g.still[c[1]] = c[2] != 0; break;
    case 0x37B27ED0E86B4B03ull: g.unseen[c[1]] = c[2] == 0; break;
    case 0xF6BAC47309907DF6ull: g.soft[c[1]] = c[2] == 0; break;
    case 0x5CE1AA79C886F927ull:
        g.from = vector(c), g.to = vector(c + 2), g.what = static_cast<int>(c[4]), g.ignored = {c[5], c[6]}, g.options = static_cast<int>(c[7]);
        r[0] = 77;
        break;
    case 0xAEF704E212175383ull: {
        const Met m = g.rays < static_cast<int>(g.meets.size()) ? g.meets[static_cast<std::size_t>(g.rays)] : Met{};
        ++g.rays;
        const uint32_t hit = m.any ? 0xABCDEF01u : 0xABCDEF00u;  // only the lowest byte says it
        write(c[1], &hit, 4), write(c[2], &m.at, 12), write(c[3], &m.normal, 12), write(c[4], &m.thing, 16);
        r[0] = c[0] == 77 ? static_cast<uint64_t>(m.answer) : 0;
        break;
    }
    case 0x32F80E5ECB9E97D7ull: answer(r, g.shooting); break;
    case 0x6256DACF8290A709ull: ++g.explosions, g.effect = vector(c); break;
    case 0xFBAFC777947C9E81ull: ++g.fires, g.effect = vector(c); break;
    case 0xF7D1A79123E63D77ull: g.order.push_back(c[1]); break;
    case 0x42E65B68B32C7387ull:
        g.crooked = g.crooked || c[0] % 16 != 0;
        std::memcpy(&g.deleted, reinterpret_cast<const void*>(c[0]), 16);
        g.order.push_back(g.deleted.b + 1);
        break;
    case 0xCCC0F63B0EA170A2ull: g.pushed = {c[0], c[1]}, g.force = vector(c + 3); break;
    case 0xAF7AB7A9697D509Full: g.pace = number(c[0]), ++g.paces; break;
    case 0x2E86A683986BCAC8ull: ++g.bolts, g.effect = vector(c); break;
    case 0x26A8372BB81C7A4Full: r[0] = 0; break;
    case kNoShots: g.noShots += static_cast<uint32_t>(c[1]) == 0x07CE1E61u && c[2] == 1; break;
    default: printf("a native the test does not know: 0x%016llX\n", static_cast<unsigned long long>(id)); return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

namespace host {
void notify(const std::string& text) { g.notes += text + "\n"; }
void logLine(const std::string& text) { g.log += text + "\n"; }
Ped me() { return g.you; }
Vehicle myVehicle() { return g.car; }
Entity mover() { return g.car.valid() ? g.car : g.you; }
Ped otherCharacter() { return kOther; }
void placeAt(Entity thing, Vector3 at) { g.places[thing.b] = at; }
void teleport(Entity thing, Vector3 at) { g.teleported = thing, g.places[thing.b] = at; }
OwnRows ownRows() { return g.rows; }
void setOwnRows(const OwnRows& rows) {
    g.rows = rows, ++g.rowsSet;
    g.still[g.you.b] = rows.still, g.unseen[g.you.b] = rows.unseen;
}
void stopFlying() { g.flying = false; }
bool playing() { return g.playing; }
bool menuOpen() { return g.menu; }
bool gameIsSaving() { return false; }
Away away() { return g.away; }
int mission() { return g.mission; }
bool cameraTaken() { return g.taken; }
bool keyHeld(int vk) { return g.keys[vk]; }
bool nativeExists(uint64_t id) { return !g.missing.count(id); }
}  // namespace host

namespace {

uint64_t g_now = 100000;
bool near2(float a, float b, float by = 0.001f) { return std::fabs(a - b) <= by; }
bool near3(const Vector3& a, const Vector3& b, float by = 0.01f) { return near2(a.x, b.x, by) && near2(a.y, b.y, by) && near2(a.z, b.z, by); }
std::string say(const Vector3& v) { return std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.z); }
bool said(const char* text) { return g.notes.find(text) != std::string::npos; }
bool logged(const char* text) { return g.log.find(text) != std::string::npos; }
int lines(const std::string& text) { return static_cast<int>(std::count(text.begin(), text.end(), '\n')); }
void fresh() {
    g = World{};
    view::startAnew();
    g_now += 100000;
}
view::CameraRows tick(view::CameraRows rows = {}, uint64_t ms = 10) {
    g_now += ms;
    g.blocked = 0;
    return view::tickCameras(rows, g_now, static_cast<float>(ms) / 1000.f);
}
view::CameraRows ticks(int count, view::CameraRows rows = {}, uint64_t ms = 10) {
    for (int i = 0; i < count; ++i) rows = tick(rows, ms);
    return rows;
}
uint32_t type(int which) { return vtest::nameHash(which ? "default_scripted_fly_camera" : "default_scripted_camera"); }

// ---- The ray ----------------------------------------------------------------------------------------------------------
void rays() {
    fresh();
    g.meets = {{true, {0, 10, 0}, {0, -1, 0}, kStranger}};
    const view::Hit h = view::ray({0, 0, 0}, {0, 100, 0}, kYou);
    check("ray: what it meets", h.any && h.thing == kStranger && near3(h.at, {0, 10, 0}) && near3(h.normal, {0, -1, 0}) && near2(h.distance, 10));
    check("ray: asked as told", near3(g.to, {0, 100, 0}) && g.ignored == kYou && g.what == -1 && g.options == 7);
    check("ray: every cell at a multiple of 16", !g.crooked);
    fresh();
    g.meets = {{false, {0, 10, 0}, {}, kStranger}};
    check("ray: only the lowest byte says that it met something", !view::ray({0, 0, 0}, {0, 100, 0}, kYou).any);
    fresh();
    g.meets = {{true, {0, 10, 0}, {}, kStranger, 1}};
    const view::Hit late = view::ray({0, 0, 0}, {0, 100, 0}, kYou);
    check("ray: an answer that is not ready is none", !late.any && !late.thing.valid());
    fresh();
    check("ray: not from nowhere", !view::ray({std::nanf(""), 0, 0}, {0, 100, 0}, kYou).any && g.rays == 0);
    g.missing[0x5CE1AA79C886F927ull] = true;
    check("ray: a build without it", !view::ray({0, 0, 0}, {0, 100, 0}, kYou).any && g.rays == 0);

    fresh();
    g.car = kCar;
    g.turn = {0, 0, 90 * kDegree};
    g.meets = {{true, {-2, -4, 1}, {}, kYou}, {true, {-20, -4, 1}, {}, Entity{}}};
    const view::Hit a = view::ahead();
    check("ahead: past you in your car", a.any && !a.thing.valid() && near2(a.distance, 20) && g.rays == 2, std::to_string(a.distance));
    check("ahead: a thousand metres to the west", near3(g.to, {-1000, -4, 1}, 0.1f), say(g.to));
    check("ahead: your car is left out", g.ignored == kCar);
}

// ---- The camera's direction -------------------------------------------------------------------------------------------
void turning() {
    const Vector3 you{0, 0, 0};
    view::TurnCheck radians;
    for (int i = 0; i < 4; ++i) radians.look({0, -4, 1}, {-0.24f, 0, 0}, you);
    check("direction: four looks are not enough", radians.state() == view::Turn::unknown);
    radians.look({4, 0, 1}, {-0.24f, 0, 90 * kDegree}, you);
    check("direction: radians after five that fit", radians.state() == view::Turn::radians);
    view::TurnCheck degrees;  // the same game in degrees: 45, 135 and so on read as radians point anywhere
    for (int i = 0; i < 200; ++i) {
        const float yaw = static_cast<float>(i * 7 % 360);
        degrees.look({4 * std::sin(yaw * kDegree), -4 * std::cos(yaw * kDegree), 1}, {-14, 0, yaw}, you);
    }
    check("direction: degrees fit neither way", degrees.state() == view::Turn::neither);
    view::TurnCheck wrong;  // a verdict that does not hold: the camera beside you looks past you for minutes, on foot
    for (int i = 0; i < 5000; ++i) wrong.look({4, 0, 1}, {0, 0, 0}, you);
    check("direction: on foot a camera that looks past you is a misfit", wrong.state() == view::Turn::neither);
    int needed = 0;
    while (wrong.state() != view::Turn::radians && needed < 1000) wrong.look({0, -4, 1}, {-0.24f, 0, 0}, you), ++needed;
    check("direction: but the one behind you puts it right within half a minute", needed < 300, std::to_string(needed));
    view::TurnCheck bonnet;  // you look round over the bonnet for minutes
    bool judged = false;
    for (int i = 0; i < 5000; ++i) bonnet.look({0, 1.5f, 0.5f}, {0, 0, static_cast<float>(i % 140 - 70) * kDegree}, you, true), judged = judged || bonnet.state() != view::Turn::unknown;
    check("direction: a camera on the bonnet proves nothing", !judged);
    view::TurnCheck back;
    for (int i = 0; i < 5000; ++i) back.look({0, 1.5f, 0.5f}, {0, 0, 0}, you), judged = judged || back.state() != view::Turn::unknown;
    check("direction: nor does one that has you at its back", !judged);
    view::TurnCheck first;
    for (int i = 0; i < 1000; ++i) first.look({0, 0.1f, 0.6f}, {0, 0, 0}, you), first.look({0, -40, 1}, {0, 0, 3}, you), first.look({std::nanf(""), 0, 0}, {0, 0, 0}, you);
    check("direction: too near, too far and nonsense say nothing", first.state() == view::Turn::unknown);

    fresh();
    for (int i = 0; i < 60; ++i) view::checkCameraTurn(g_now += 10);
    check("direction: found out while you play", view::cameraTurn() == view::Turn::radians && logged("are radians"));
    fresh();
    g.car = kCar, g.eye = {0.4f, 1.6f, 1.2f}, g.turn = {0, 0, 60 * kDegree};  // the session starts at the wheel, with the camera on the bonnet
    for (int i = 0; i < 600; ++i) view::checkCameraTurn(g_now += 100);
    check("direction: after a minute with the camera on the bonnet the free camera starts", view::cameraTurn() != view::Turn::neither && view::freeCameraOn(g_now).ok() && g.notes.empty(), g.notes);
}
void makeNeither() {  // the game's camera looks past you for a while
    g.turn = {0, 0, 90 * kDegree};
    for (int i = 0; i < 70; ++i) view::checkCameraTurn(g_now += 100);
}

// ---- What a shot does -------------------------------------------------------------------------------------------------
void impacts() {
    const auto shoot = [](view::Impact what, Met met) {
        g.meets = {met}, g.rays = 0, g.shooting = true;
        view::tickImpact(what, g_now += 100);
    };
    fresh();
    shoot(view::Impact::explosion, {true, {0, 20, 1}, {}, {}});
    check("impact: explosion where it lands", g.explosions == 1 && near3(g.effect, {0, 20, 1}));
    g.rays = 0;
    view::tickImpact(view::Impact::explosion, g_now += 79);
    check("impact: at most every 80 ms", g.explosions == 1);
    g.rays = 0;
    view::tickImpact(view::Impact::explosion, g_now += 1);
    check("impact: then again", g.explosions == 2);
    shoot(view::Impact::explosion, {true, {0, 2.9f, 1}, {}, {}});
    check("impact: no explosion nearer than 3 m", g.explosions == 2);
    shoot(view::Impact::fire, {true, {0, 2.9f, 1}, {}, {}});
    check("impact: no fire nearer than 3 m", g.fires == 0);
    shoot(view::Impact::fire, {true, {0, 9, 1}, {}, {}});
    check("impact: fire", g.fires == 1);
    g.car = kCar;
    shoot(view::Impact::goThere, {true, {5, 9, 3}, {}, {}});
    check("impact: you go there with your car, one metre above", g.teleported == kCar && near3(g.places[kCar.b], {5, 9, 4}));
    for (const Entity& never : {kOther, kOthersCar, kPlayer}) shoot(view::Impact::remove, {true, {0, 9, 1}, {}, never});
    check("impact: the other story person, their car and players stay", !g.deleted.valid() && g.order.empty());
    shoot(view::Impact::remove, {true, {0, 9, 1}, {}, kStranger});
    check("impact: a stranger goes, taken over first", g.deleted == kStranger && g.order == std::vector<uint64_t>({kStranger.b, kStranger.b + 1}) && !g.crooked);
    shoot(view::Impact::push, {true, {0, 9, 1}, {}, kStranger});
    check("impact: what is gone is not pushed", !g.pushed.valid());
    constexpr Entity kBox{9, 0x900};
    g.deleted = {}, g.askedPlayer.clear();
    shoot(view::Impact::remove, {true, {0, 9, 1}, {}, kBox});
    check("impact: a thing goes, and nobody asks whether it is a player", g.deleted == kBox && g.askedPlayer.empty());
    g.deleted = {}, g.turn = {0, 0, -90 * kDegree};
    shoot(view::Impact::push, {true, {9, -4, 1}, {}, kStranger});
    check("impact: pushed along the ray and up", g.pushed == kStranger && near3(g.force, {60, 0, 10}), say(g.force));
    g.shooting = false, g.rays = 0;
    view::tickImpact(view::Impact::explosion, g_now += 100);
    view::tickImpact(view::Impact::off, g_now += 100);
    check("impact: only when you shoot", g.rays == 0 && g.explosions == 2);

    fresh();
    makeNeither();
    shoot(view::Impact::explosion, {true, {0, 20, 1}, {}, {}}), shoot(view::Impact::explosion, {true, {0, 20, 1}, {}, {}});
    check("impact: says once that this version cannot", g.explosions == 0 && g.notes == "Impact effect: not on this version of the game\n", g.notes);

    fresh();
    g.faulty[0x6256DACF8290A709ull] = true;
    shoot(view::Impact::explosion, {true, {0, 20, 1}, {}, {}}), shoot(view::Impact::fire, {true, {0, 20, 1}, {}, {}});
    check("impact: a fault ends it for the session and is said once", g.fires == 0 && lines(g.notes) == 1 && said("switched off for this session") && lines(g.log) == 1 && logged("fault 0xC0000005"), g.notes + g.log);
    fresh();
    for (const uint64_t silent : {0xD225B15A307E896Eull, 0x73934974EDACB3CBull, 0xE5D157829F6B52FEull}) {
        g.missing.clear(), g.missing[silent] = true;
        shoot(view::Impact::remove, {true, {0, 9, 1}, {}, kPlayer}), shoot(view::Impact::remove, {true, {0, 9, 1}, {}, kOthersCar});
    }
    check("impact: nothing is deleted while the game does not say what it is", g.order.empty());

    fresh();
    g.meets = {{true, {0, 50, 0}, {}, {}}};
    const vinco::Answer struck = view::lightning();
    check("lightning: where you look", struck.outcome == Outcome::done && near3(g.effect, {0, 50, 0}) && g.bolts == 1);
    check("lightning: says how far", struck.text == "Lightning strike 50 m away" && struck.amount == 50, struck.text);
    check("lightning: one line with place, distance and answer", lines(g.log) == 1 && logged("lightning: asked for 0.0 50.0 0.0, 50.0 m from you") && logged("answer 0"), g.log);
    g.rays = 0, g.meets = {{true, {0, 14, 1}, {}, {}}}, g.effect = {};
    const vinco::Answer close = view::lightning();
    check("lightning: not nearer than 15 m", close.outcome == Outcome::refused && !close.text.empty() && near3(g.effect, {}));
    g.rays = 0, g.meets = {}, g.turn = {80 * kDegree, 0, 90 * kDegree};
    check("lightning: into the sky means 30 m in front of you", view::lightning().ok() && near3(g.effect, {-30, 0, 1}), say(g.effect));
    g.missing[0x2E86A683986BCAC8ull] = true;
    check("lightning: a build without it", view::lightning().outcome == Outcome::notHere);
    fresh();
    g.faulty[0x2E86A683986BCAC8ull] = true, g.meets = {{true, {0, 50, 0}, {}, {}}, {true, {0, 50, 0}, {}, {}}};
    const vinco::Answer fault = view::lightning();
    check("lightning: a fault is told as one", fault.outcome == Outcome::fault && fault.text.find("switched off for this session") != std::string::npos && logged("fault 0xC0000005"), fault.text + g.log);
    g.faulty.clear(), g.rays = 0;
    check("lightning: and nothing is asked again in this session", view::lightning().outcome == Outcome::fault && g.bolts == 0);
}

// ---- Free camera ------------------------------------------------------------------------------------------------------
void arithmetic() {
    check("lens: 60 degrees at 140 % are 77.9", near2(view::widerLens(60, 1.4f), 77.9f, 0.05f), std::to_string(view::widerLens(60, 1.4f)));
    check("lens: at 100 % the same", near2(view::widerLens(50, 1), 50));
    check("lens: never wider than 130", view::widerLens(120, 1.6f) == 130.f);
    check("lens: nonsense stays", view::widerLens(0, 1.6f) == 0.f && view::widerLens(50, 0) == 50.f);
    const view::Eye start{{0, 0, 10}, 0, 0, 50};
    const auto go = [&](view::Steer s, float seconds = 0.1f) { return view::steered(start, s, seconds); };
    view::Steer s;
    s.ahead = 1;
    check("fly: 10 m a second ahead", near3(go(s).at, {0, 1, 10}));
    s.right = 1;
    check("fly: two directions are not faster", near3(go(s).at, {0.7071f, 0.7071f, 10}));
    s = {};
    s.ahead = 1, s.fast = true;
    check("fly: Shift four times", near3(go(s).at, {0, 4, 10}));
    s.fast = false, s.slow = true;
    check("fly: Alt a quarter", near3(go(s).at, {0, 0.25f, 10}));
    s = {};
    s.up = 1;
    check("fly: up", near3(go(s).at, {0, 0, 11}));
    check("fly: a stutter of two seconds is no leap", near3(go(s, 2).at, {0, 0, 11}) && near3(go(s, -1).at, {0, 0, 10}) && near3(go(s, std::nanf("")).at, {0, 0, 10}));
    s = {};
    s.pitch = 3;
    check("fly: not over the top", near2(go(s).pitch, 89 * kDegree));
    s.pitch = 0, s.yaw = 200 * kDegree;
    check("fly: round and round", near2(go(s).yaw, -160 * kDegree));
    s = {};
    s.lens = 1;
    check("fly: 40 degrees of lens a second", near2(go(s).lens, 54));
    view::Eye wide = start;
    for (int i = 0; i < 100; ++i) wide = view::steered(wide, s, 0.1f);
    s.lens = -1;
    view::Eye close = start;
    for (int i = 0; i < 100; ++i) close = view::steered(close, s, 0.1f);
    check("fly: the lens from 10 to 120", wide.lens == 120.f && close.lens == 10.f);
}

void freeCamera() {
    fresh();
    g.flying = true, g.lens = 110, g.turn = {0, 0, 90 * kDegree};
    check("freecam: on", view::freeCameraOn(g_now).outcome == Outcome::waiting && view::freeCameraRuns() && view::freeCameraHandle() == 0);
    check("freecam: flying is off, you stand still", !g.flying && g.still[kYou.b]);
    const Camera& c = g.cameras[0];
    check("freecam: starts where the game looks from", c.type == type(0) && c.active && g.script && near3(c.at, g.eye) && near2(c.turn.z, 90 * kDegree) && c.lens == 100.f);
    check("freecam: twice is once", view::freeCameraOn(g_now).outcome == Outcome::nothing && g.cameras.size() == 1);
    ticks(30);
    check("freecam: nothing said before it is seen", g.notes.empty());
    ticks(20);
    check("freecam: seen after 0.4 s", said("Freecam on: W/A/S/D") && logged("camera renders"), g.notes + g.log);
    g.keys['W'] = true;
    ticks(100);
    check("freecam: W flies along the view, 10 m in a second", near3(c.at, {-10, -4, 1}, 0.05f), say(c.at));
    check("freecam: the world loads there", g.focused && near3(g.focus, c.at));
    check("freecam: the keys do not reach the game", (g.blocked & (VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_LEFT_CLICK | VINCO_BLOCK_PAD_NAV)) == (VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_LEFT_CLICK | VINCO_BLOCK_PAD_NAV) && g.noShots == 0);
    g.menu = true;
    const Vector3 before = c.at;
    tick();
    check("freecam: with the menu open it stays, and blocks nothing", near3(c.at, before) && g.blocked == 0);
    g.menu = false, g.keys.clear();
    g.turn = {0.2f, 0, 100 * kDegree};
    tick();
    check("freecam: looks where the mouse turns the game's camera", near2(c.turn.z, 100 * kDegree) && near2(c.turn.x, 0.2f));
    g.turn = {0.2f, 0, 179 * kDegree}, tick(), g.turn = {0.2f, 0, -179 * kDegree}, tick();
    check("freecam: over the half turn without a spin", near2(c.turn.z, -179 * kDegree), std::to_string(c.turn.z / kDegree));
    g.keys[VK_GAMEPAD_RIGHT_TRIGGER] = true;
    const float height = c.at.z;
    ticks(10);
    check("freecam: the pad's trigger lifts it, and nobody shoots", near2(c.at.z, height + 1, 0.02f) && g.noShots == 10);
    g.missing[kNoShots] = true;
    ticks(10);
    g.missing.clear();
    ticks(10);
    check("freecam: a build without that is not asked again", g.noShots == 10);
    g.keys.clear();
    for (const auto& [up, right] : {std::pair{VK_GAMEPAD_LEFT_THUMBSTICK_UP, VK_GAMEPAD_LEFT_THUMBSTICK_RIGHT}, {VK_GAMEPAD_DPAD_UP, VK_GAMEPAD_DPAD_RIGHT}}) {
        g.turn = {0, 0, 0}, tick();
        const Vector3 from = c.at;
        const Vector3 looked = c.turn;
        g.keys[up] = true, ticks(10), g.keys.clear();
        const Vector3 front = vinco::forwardOf(looked);
        const bool ahead = near3(c.at, {from.x + front.x, from.y + front.y, from.z + front.z}, 0.02f);
        g.keys[right] = true, ticks(10), g.keys.clear();
        check(up == VK_GAMEPAD_DPAD_UP ? "freecam: the pad's cross moves it" : "freecam: the pad's stick moves it",
              ahead && near3(c.at, {from.x + front.x + std::cos(looked.z), from.y + front.y + std::sin(looked.z), from.z + front.z}, 0.03f), say(c.at));
    }
    g.keys['X'] = true;
    ticks(10);
    check("freecam: X makes it wider", near2(c.lens, 104, 0.1f), std::to_string(c.lens));
    g.keys.clear();
    g.still[kYou.b] = false;
    ticks(25);
    check("freecam: you are held again when a script frees you", g.still[kYou.b]);
    g.script = false;
    ticks(25);
    check("freecam: another camera of ours that ended does not end it", g.script);
    view::freeCameraOff("off");
    check("freecam: off gives all back", !view::freeCameraRuns() && g.cameras.empty() && !g.script && !g.focused && !g.still[kYou.b] && !g.unseen[kYou.b] && said("Freecam: off"));
    const std::string notes = g.notes;
    view::freeCameraOff("off");
    check("freecam: off twice says nothing", g.notes == notes);
    check("freecam: its row follows", !tick({true, false, 0}).freeCamera);

    fresh();
    g.rows.still = g.rows.unseen = true;
    view::freeCameraOn(g_now), g.unseen[kYou.b] = true;
    ticks(50), view::freeCameraOff(nullptr);
    check("freecam: frozen and unseen by their own rows you stay so", g.still[kYou.b] && g.unseen[kYou.b] && !said("Freecam: "));

    fresh();
    g.shown[type(0)] = false;
    g.lens = 100, view::freeCameraOn(g_now), g.lens = 50;  // the made-up game changes its lens, so the picture can be told apart
    ticks(50);
    check("freecam: the first type is not shown, the second is taken", g.cameras.size() == 1 && g.cameras.begin()->second.type == type(1) && g.notes.empty());
    ticks(50);
    check("freecam: that one is seen", said("Freecam on") && !view::freeCameraByYou());
    view::freeCameraOff("off");
    view::freeCameraOn(g_now);
    check("freecam: the next time the good type comes first", g.cameras.size() == 1 && g.cameras.begin()->second.type == type(1));
    view::freeCameraOff("off");

    fresh();
    g.made[type(0)] = false, g.shown[type(1)] = false;
    g.lens = 100, view::freeCameraOn(g_now), g.lens = 50;
    ticks(50);
    check("freecam: no camera at all, you fly yourself", view::freeCameraByYou() && view::freeCameraRuns() && said("the script camera did not render") && !g.script && g.cameras.empty() && g.soft[kYou.b] && g.still[kYou.b]);
    g.keys['W'] = true;
    ticks(100);
    check("freecam: then it is you who moves", near3(g.places[kYou.b], {0, 10, 1}, 0.2f), say(g.places[kYou.b]));
    view::freeCameraOff("off");
    check("freecam: and goes home at the end", near3(g.places[kYou.b], {0, 0, 1}) && !g.soft[kYou.b] && !g.still[kYou.b]);

    fresh();
    g.car = kCar;
    view::freeCameraOn(g_now);
    ticks(50);
    check("freecam: in a car the car is held", g.still[kCar.b] && !g.still[kYou.b]);
    g.dead = true;
    const view::CameraRows dead = tick({true, false, 0});
    check("freecam: ends when you die", !dead.freeCamera && !g.still[kCar.b] && g.cameras.empty() && said("Freecam: ended"));
    check("freecam: and does not start then", !view::freeCameraOn(g_now).ok() && !view::freeCameraRuns());

    fresh();
    view::freeCameraOn(g_now), ticks(50);
    g.you = kStranger;
    tick();
    check("freecam: ends with another body, the old one is free again", !view::freeCameraRuns() && !g.still[kYou.b]);
    fresh();
    g.rows.still = g.rows.unseen = true;
    view::freeCameraOn(g_now), ticks(50);
    g.unseen[kYou.b] = true, g.you = kStranger;
    tick();
    check("freecam: a body you left is free and seen, whatever your rows say", !g.still[kYou.b] && !g.unseen[kYou.b]);
    fresh();
    view::freeCameraOn(g_now), ticks(50);
    g.cameras.clear();
    tick();
    check("freecam: ends when the game takes the camera", !view::freeCameraRuns() && !g.still[kYou.b] && !g.script);

    fresh();
    makeNeither();
    const vinco::Answer a = view::freeCameraOn(g_now);
    check("freecam: not where rotations are something else", a.outcome == Outcome::notHere && a.text == "Freecam: not on this version of the game" && g.cameras.empty() && !g.still[kYou.b]);
    check("ghost: not there either, no row is touched", view::ghostOn(g_now).outcome == Outcome::notHere && g.rowsSet == 0 && !view::ghostRuns());
}

// ---- The camera of a mod ----------------------------------------------------------------------------------------------
void lentCamera() {
    fresh();
    g.flying = true;
    view::Lend lend;
    lend.whose = "home", lend.from = {{0, 0, 2}, 0.f, 0.f, 60.f}, lend.middle = {0, 0, 2}, lend.reach = 5, lend.speed = 2;
    view::Lent now;
    const auto ask = [&](int count, uint64_t ms = 100) {  // the mod asks in each tick
        for (int i = 0; i < count; ++i) view::lendCamera(lend, g_now, static_cast<uint32_t>(ms), &now), tick();
    };
    check("lent: on, and you stand still", view::lendCamera(lend, g_now, 100, &now).ok() && view::cameraLent() && view::freeCameraRuns() && !g.flying && g.still[kYou.b]);
    const Camera& c = g.cameras.begin()->second;
    check("lent: starts where the mod says", g.script && near3(c.at, {0, 0, 2}) && c.lens == 60.f && !now.shown);
    ask(50);
    check("lent: it is told that the camera is seen, and the player nothing", now.shown && g.notes.empty(), g.notes);
    g.keys['W'] = true, ask(100);
    check("lent: as fast as the mod wants", near3(now.eye.at, {0, 2, 2}, 0.05f), say(now.eye.at));
    ask(1000);
    check("lent: and not further than it wants", near3(now.eye.at, {0, 5, 2}, 0.03f), say(now.eye.at));
    check("lent: the keys do not reach the game", (g.blocked & VINCO_BLOCK_KEYBOARD) != 0);
    g.keys.clear();
    for (const int vk : {static_cast<int>(VK_CONTROL), static_cast<int>('X'), static_cast<int>('Z'), static_cast<int>('E'), VK_GAMEPAD_DPAD_UP, VK_GAMEPAD_DPAD_LEFT}) g.keys[vk] = true;
    const view::Eye before = now.eye;
    ask(50);
    check("lent: these keys are the mod's", near3(now.eye.at, before.at) && now.eye.lens == before.lens, say(now.eye.at));
    g.keys.clear(), g.keys['S'] = true, lend.move = false, ask(50);
    check("lent: it can be told to stay", near3(now.eye.at, before.at));
    g.keys.clear(), lend.move = true, lend.turn = false;
    ask(2), g.turn = {0.1f, 0, 0.3f}, ask(1), view::lendCamera(lend, g_now, 100, &now);
    check("lent: what the mouse turned goes to the mod instead", near2(now.turnedYaw, 0.3f) && near2(now.turnedPitch, 0.1f) && near2(now.eye.yaw, 0.f), std::to_string(now.turnedYaw));
    view::lendCamera(lend, g_now, 100, &now);
    check("lent: once", now.turnedYaw == 0.f);
    lend.turn = true, g.turn = {0.1f, 0, 0.5f}, ask(2);
    check("lent: else it turns the camera", near2(now.eye.yaw, 0.2f) || near2(view::held().thing.valid() ? c.turn.z : 9.f, 0.2f), std::to_string(c.turn.z));
    view::Lend other = lend;
    other.whose = "somebody";
    check("lent: to one at a time", !view::lendCamera(other, g_now, 100, &now).ok());
    view::lentCameraBack("somebody");
    check("lent: only who has it gives it back", view::cameraLent());
    ticks(11);
    check("lent: it ends when nobody asks any more", !view::freeCameraRuns() && g.cameras.empty() && !g.script && !g.focused && !g.still[kYou.b] && g.notes.empty(), g.notes);
    view::lendCamera(lend, g_now, 1000, &now), view::lentCameraBack("home");
    check("lent: or at once", !view::freeCameraRuns() && !g.still[kYou.b] && g.cameras.empty());

    fresh();
    view::freeCameraOn(g_now);
    check("lent: not while Freecam is on", !view::lendCamera(lend, g_now, 100, &now).ok() && !view::cameraLent() && view::freeCameraRuns());
    view::freeCameraOff("off");
    g.taken = true;
    check("lent: nor another camera of ours", !view::lendCamera(lend, g_now, 100, &now).ok() && g.cameras.empty() && !g.still[kYou.b]);
    g.taken = false;
    view::lendCamera(lend, g_now, 100, &now);
    check("lent: the player's own row goes first", view::freeCameraOn(g_now).ok() && !view::cameraLent() && view::freeCameraRuns() && g.cameras.size() == 1);

    fresh();
    g.shown[type(0)] = g.shown[type(1)] = false, g.lens = 100, lend.from.lens = 60;
    view::lendCamera(lend, g_now, 100, &now), g.lens = 50;
    for (int i = 0; i < 120 && view::cameraLent(); ++i) view::lendCamera(lend, g_now, 100, &now), tick();
    check("lent: no camera is shown: it ends, and nobody flies themselves", !view::freeCameraRuns() && g.cameras.empty() && !g.soft[kYou.b] && !g.still[kYou.b] && !g.script);

    fresh();
    lend.move = lend.turn = true;
    view::lendCamera(lend, g_now, 100, &now), g.dead = true, tick();
    check("lent: ends when you die, and does not start then", !view::freeCameraRuns() && !g.still[kYou.b] && !view::lendCamera(lend, g_now, 100, &now).ok());
    const view::Eye cut = view::keptNear({{30, 40, 0}, 0, 0, 50}, {0, 0, 0}, 5);
    check("lent: cut to the edge, inside untouched", near3(cut.at, {3, 4, 0}) && near3(view::keptNear({{1, 1, 1}, 0, 0, 50}, {0, 0, 0}, 5).at, {1, 1, 1}));
}

// ---- The camera of a mod along a ride (the way itself: filmtest) ---------------------------------------------------------
void ridingCamera() {
    namespace film = vinco::film;
    const auto at = [](float x, float y, int ms, float lens = 50.f, float world = 1.f) {
        film::Point p;
        p.at = {x, y, 2}, p.ms = ms, p.lens = lens, p.world = world;
        return p;
    };
    view::Play play;
    play.whose = "film", play.ride.soft = false, play.ride.points = {at(0, 0, 1000, 60), at(0, 10, 1000, 60, 0.5f), at(0, 20, 1000, 40)};
    view::Playing now;
    const auto ask = [&](int count) {
        for (int i = 0; i < count; ++i) view::playOn("film", g_now, 100, &now), tick();
    };
    fresh();
    check("ride: starts at its first point", view::playCamera(play, g_now, 100, &now).ok() && view::cameraLent() && near3(now.eye.at, {0, 0, 2}) && now.total == 2000 && !now.shown && !now.done);
    check("ride: neither quiet nor barred unless asked for", !view::quietRide() && view::rideShows() == vinco::film::Shows::asItIs && view::rideBars() == 0.f);
    const auto cam = [] { return g.cameras.empty() ? Camera{} : g.cameras.begin()->second; };
    ask(5);
    check("ride: its time stands until the camera is seen", now.at == 0 && !now.shown && near3(cam().at, {0, 0, 2}));
    ask(400);
    check("ride: it goes to the last point and stands there", now.shown && now.done && now.at == 2000 && near3(cam().at, {0, 20, 2}, 0.01f) && near2(cam().lens, 40.f), say(cam().at));
    check("ride: the pace of the world went along", g.paces > 50 && view::worldPaced() && near2(g.pace, 1.f), std::to_string(g.pace));
    check("ride: the player stands still, the keys do not reach the game, no word", g.still[kYou.b] && (g.blocked & VINCO_BLOCK_KEYBOARD) && g.notes.empty(), g.notes);
    view::lentCameraBack("film");
    check("ride: all back", !view::freeCameraRuns() && g.cameras.empty() && !g.script && !g.still[kYou.b] && g.pace == 1.f && !view::worldPaced());

    // from a point, after a wait, quiet; a hitch is no leap; keys do not steer it
    fresh();
    play.from = 1, play.wait = 200, play.shows = vinco::film::Shows::nothing, play.bars = 2.39f;
    view::playCamera(play, g_now, 100, &now), ask(1);
    check("ride: from the second point, quiet and barred", now.at == 1000 && view::quietRide() && view::rideBars() == 2.39f && near2(g.pace, 0.5f));
    for (int i = 0; i < 100 && !now.shown; ++i) ask(1);
    ask(10);
    check("ride: it waits at its start", now.shown && now.at == 1000);
    ask(30);
    const int before = now.at;
    view::playOn("film", g_now, 1000, &now), tick({}, 800), view::playOn("film", g_now, 100, &now);
    check("ride: a hitch of the game is no leap", now.at > before && now.at <= before + 120, std::to_string(now.at - before));
    g.keys['W'] = true, ask(200);
    check("ride: no key steers it", now.done && near3(cam().at, {0, 20, 2}, 0.01f), say(cam().at));
    // steered again by the same mod: from where it is, without a cut
    view::Lend lend;
    lend.whose = "film", lend.middle = {0, 0, 2}, lend.reach = 50, lend.from = {{0, 3, 2}, 0.f, 0.f, 70.f}, lend.move = false;
    g.keys.clear();
    view::Lent held;
    check("ride: the mod steers again, from there", view::lendCamera(lend, g_now, 100, &held).ok() && near3(held.eye.at, {0, 20, 2}, 0.01f) && held.shown && !view::quietRide() && view::rideBars() == 0.f && g.pace == 1.f && g.cameras.size() == 1);
    lend.jump = true, view::lendCamera(lend, g_now, 100, &held), tick();
    check("lent: a jump, and the lens goes along", near3(held.eye.at, {0, 3, 2}) && near3(g.cameras.begin()->second.at, {0, 3, 2}, 0.01f) && near2(g.cameras.begin()->second.lens, 70.f));
    for (const auto shows : {vinco::film::Shows::displays, vinco::film::Shows::all}) {
        play.shows = shows;
        view::playCamera(play, g_now, 100, &now);
        check("ride: one that keeps displays is not a quiet one", view::rideShows() == shows && !view::quietRide());
    }
    view::lendCamera(lend, g_now, 100, &held);
    check("ride: nothing of it is left when the mod steers", view::rideShows() == vinco::film::Shows::asItIs);
    check("ride: over the camera it holds, seen at once", view::playCamera(play, g_now, 100, &now).ok() && now.shown && g.cameras.size() == 1);
    view::lentCameraBack({});

    // what ends it
    const auto ends = [&](const char* name, const char* why, auto disturb) {
        fresh();
        play.wait = play.from = 0;
        view::playCamera(play, g_now, 1000, &now), tick();
        disturb();
        for (int i = 0; i < 12 && view::freeCameraRuns(); ++i) tick();
        view::Playing none;
        const vinco::Answer a = view::playOn("film", g_now, 100, &none);
        check(std::string("ride: ends with ") + name, !view::freeCameraRuns() && !view::quietRide() && !view::worldPaced() && view::rideBars() == 0.f && g.pace == 1.f && !g.still[kYou.b] && !a.ok() && (!*why || a.text == why), a.text);
    };
    ends("a mission", "a mission", [] { g.mission = 1; });
    ends("a game that does not say", "a mission", [] { g.mission = -1; });
    ends("a load", "a load", [] { g.away = host::Away::loading; });
    ends("your death", "", [] { g.dead = true; });
    ends("the row Freecam", "", [] { view::freeCameraOn(g_now), view::freeCameraOff("off"); });

    // refusals
    fresh();
    g.mission = 1;
    check("ride: not in a mission", !view::playCamera(play, g_now, 100, &now).ok() && g.cameras.empty() && !g.still[kYou.b]);
    g.mission = 0;
    view::Play bad = play;
    bad.ride.points[2].at.x = 5000;
    check("ride: nothing far away", view::playCamera(bad, g_now, 100, &now).text == "too far away" && g.cameras.empty());
    check("ride: none runs", !view::playOn("film", g_now, 100, &now).ok());
    lend.whose = "somebody", view::lendCamera(lend, g_now, 100, &held);
    check("ride: not over the camera of another mod", !view::playCamera(play, g_now, 100, &now).ok() && view::cameraLent());
    view::lentCameraBack({});
    for (auto& p : play.ride.points) p.world = 1.f;
    g.paces = 0, view::playCamera(play, g_now, 100, &now), ask(60), view::lentCameraBack("film");
    check("ride: hardly begun, and in pieces already", g.travels > 0);

    // A curve and a gentle start: the game goes along in short lines
    for (const bool soft : {false, true}) {
        const std::string name = soft ? "ride, gentle: " : "ride, three points: ";
        fresh();
        play.wait = play.from = 0, play.ride.soft = soft;
        view::playCamera(play, g_now, 100, &now);
        for (int i = 0; i < 100 && !g.travels; ++i) ask(1);
        const int first = g.puts;
        bool brief = true, forward = true;
        float y = 0.f;
        for (int i = 0; i < 400 && !now.done; ++i) ask(1), brief = brief && g.travelMs >= 1 && g.travelMs <= 320, forward = forward && cam().at.y >= y - 0.001f, y = cam().at.y;
        check(name + "the game has it, a quarter of a second at a time", now.done && g.travels >= 6 && g.travels <= 9 && brief, std::to_string(g.travels));
        check(name + "always forward, to the last point, and the menu puts it nowhere", forward && g.puts == first && near3(cam().at, {0, 20, 2}, 0.01f) && near2(cam().lens, 40.f), say(cam().at));
        view::lentCameraBack("film");
    }
    play.ride.soft = false;
    fresh();
    play.ride.points[0].yaw = 2.8f, play.ride.points[1].yaw = 3.4f, play.ride.points[2].yaw = 4.0f;
    view::playCamera(play, g_now, 100, &now), ask(20);
    const int beforeSouth = g.puts;
    bool small = true;
    for (int i = 0; i < 400 && !now.done; ++i) ask(1), small = small && std::fabs(cam().turn.z) < 4.1f;
    check("ride: over the south the menu puts it, then the game has it again", now.done && g.puts > beforeSouth && g.puts < beforeSouth + 60 && g.travels > 4 && small && near2(cam().turn.z, 4.0f - 6.2831853f),
          std::to_string(g.puts - beforeSouth) + ", " + std::to_string(g.travels) + ", " + std::to_string(cam().turn.z));
    view::lentCameraBack("film");
    fresh();
    for (auto& p : play.ride.points) p.yaw = 0.f;
    play.ride.points[1].world = 0.5f, view::playCamera(play, g_now, 100, &now), ask(400);
    check("ride: a slow world stays with the menu", now.done && g.travels == 0);
    view::lentCameraBack("film");
    fresh();
    play.ride.points[1].world = 1.f, play.ride.hand = 0.5f, view::playCamera(play, g_now, 100, &now), ask(400);
    check("ride: so does a camera held by hand", now.done && g.travels == 0);
    view::lentCameraBack("film"), play.ride.hand = 0.f;

    // Two points at one speed: the game goes along by itself
    fresh();
    play.wait = play.from = 0, play.ride.points = {at(0, 0, 2000, 60), at(0, 10, 1000, 40)};
    view::playCamera(play, g_now, 100, &now);
    for (int i = 0; i < 100 && !g.travels; ++i) ask(1);
    const int puts = g.puts;
    check("ride: the game takes it to the last point, in the time that is left", g.travels == 1 && near3(cam().at, {0, 10, 2}) && near2(cam().lens, 40.f) && g.travelMs > 1900 && g.travelMs <= 2000, std::to_string(g.travelMs));
    ask(20);
    check("ride: and the mod hears where it is", now.at > 0 && !now.done && now.eye.at.y > 0.f && now.eye.at.y < 10.f, say(now.eye.at));
    ask(300);
    check("ride: nobody puts it anywhere meanwhile or afterwards", now.done && g.travels == 1 && g.puts == puts);
    lend.whose = "film", lend.jump = false;
    check("ride: steered again from there, with a camera of its own", view::lendCamera(lend, g_now, 100, &held).ok() && near3(held.eye.at, {0, 10, 2}, 0.01f) && g.cameras.size() == 1);
    view::lentCameraBack({});
    fresh();
    g.missing[0x47C2B2F55B844000ull] = true;
    view::playCamera(play, g_now, 100, &now), ask(400);
    check("ride: a game without it: the menu puts the camera", now.done && g.travels == 0 && near3(cam().at, {0, 10, 2}, 0.01f), say(cam().at));
    view::lentCameraBack({});
    fresh();
    for (auto& p : play.ride.points) p.world = 1.f;
    g.paces = 0, view::playCamera(play, g_now, 100, &now), ask(60), view::lentCameraBack("film");
    check("ride: the pace is not touched when no point asks for it", g.paces == 0);
}

// ---- Ghost ------------------------------------------------------------------------------------------------------------
void ghost() {
    const auto all = [](const host::OwnRows& r) { return r.still && r.unseen && r.police && r.everyone; };
    const auto mix = [](int i) { return host::OwnRows{(i & 1) != 0, (i & 2) != 0, (i & 4) != 0, (i & 8) != 0}; };
    const auto same = [](const host::OwnRows& a, const host::OwnRows& b) { return a.still == b.still && a.unseen == b.unseen && a.police == b.police && a.everyone == b.everyone; };
    bool on = true, back = true, body = true, died = true;
    for (int i = 0; i < 16; ++i) {
        fresh();
        host::setOwnRows(mix(i));
        on = on && view::ghostOn(g_now).ok() && all(g.rows) && view::freeCameraRuns();
        ticks(50);
        view::ghostOff();
        back = back && same(g.rows, mix(i)) && !view::freeCameraRuns() && !view::ghostRuns();
        body = body && g.still[kYou.b] == mix(i).still && g.unseen[kYou.b] == mix(i).unseen;
        fresh();
        host::setOwnRows(mix(i));
        view::ghostOn(g_now), ticks(50);
        g.dead = true;
        const view::CameraRows r = tick({true, true, 0});
        died = died && !r.ghost && !r.freeCamera && same(g.rows, mix(i)) && !view::ghostRuns();
    }
    check("ghost: on sets all four, whatever they were", on);
    check("ghost: off gives back each of the 16 mixtures", back);
    check("ghost: and you are held and unseen as those say", body);
    check("ghost: the same when the camera ends by itself", died);
    fresh();
    host::setOwnRows(mix(5));
    check("ghost: nothing held at first", !view::held().thing.valid() && same(view::rowsWithoutGhost(), mix(5)));
    view::ghostOn(g_now), ticks(50);
    check("ghost: the rows as you set them, for the settings and a reload", all(g.rows) && same(view::rowsWithoutGhost(), mix(5)));
    check("ghost: and who is held", view::held().thing == kYou && !view::held().flown);
    view::ghostOff();
    check("ghost: nobody afterwards", !view::held().thing.valid());
    fresh();
    view::ghostOn(g_now), ticks(50);
    g.you = kStranger;
    const view::CameraRows left = tick({true, true, 0});
    check("ghost: ends with another body, the old one is free and seen", !left.ghost && !left.freeCamera && same(g.rows, mix(0)) && !g.still[kYou.b] && !g.unseen[kYou.b]);
    fresh();
    view::freeCameraOn(g_now), ticks(50);
    view::ghostOn(g_now);
    check("ghost: over a camera that was on", all(g.rows) && g.cameras.size() == 1);
    view::ghostOff();
    ticks(1);
    check("ghost: that camera stays, and you stay held", view::freeCameraRuns() && !view::ghostRuns() && g.still[kYou.b] && !g.unseen[kYou.b]);
    view::freeCameraOff("off");
    check("ghost: then the camera ends as usual", !g.still[kYou.b] && g.cameras.empty());
}

// ---- Wide view --------------------------------------------------------------------------------------------------------
void wideView() {
    fresh();
    g.lens = 60, g.turn = {-0.1f, 0.05f, 1};
    view::CameraRows r = ticks(1, {false, false, 3});
    check("wide: a camera at the game's place with a wider lens", r.wide == 3 && g.cameras.size() == 1 && g.script && near3(g.cameras[0].at, g.eye) && near2(g.cameras[0].lens, 77.9f, 0.05f));
    g.eye = {5, 6, 7}, g.turn.z = 2;
    ticks(100, r);
    check("wide: goes with it", near3(g.cameras[0].at, {5, 6, 7}) && near3(g.cameras[0].turn, {-0.1f, 0.05f, 2}) && g.created == 1 && g.notes.empty());
    check("wide: the log knows that it went on and is seen, and the lens", lines(g.log) == 2 && logged("140 % asked for, 100 % before") && logged("is seen, lens 77.9 instead of 60.0"), g.log);
    ticks(1000, r);
    check("wide: no line per tick", lines(g.log) == 2, g.log);
    g.cameras.clear();
    r = ticks(150, r);
    check("wide: made again when the game takes it away", r.wide == 3 && g.cameras.size() == 1 && g.script && logged("made again"));
    g.taken = true;
    ticks(5, r);
    check("wide: a studio opens without a camera of its own: the game's camera is back", g.cameras.empty() && !g.script);
    g.taken = false;
    ticks(5, r);
    check("wide: and comes back after it", g.cameras.size() == 1 && g.script);
    view::wideViewOff(), g.taken = g.script = true;  // so does a studio that has one: ours off, its own on
    ticks(5, r);
    check("wide: leaves the picture to a studio's camera", g.cameras.empty() && g.script && view::wideViewHandle() == -1);
    g.taken = false;
    ticks(5, r);
    check("wide: and comes back", g.cameras.size() == 1);
    view::freeCameraOn(g_now);
    r = ticks(5, {true, false, 3});
    check("wide: not beside the free camera", g.cameras.size() == 1 && view::wideViewHandle() == -1 && r.wide == 3 && r.freeCamera);
    view::freeCameraOff("off");
    ticks(5, r);
    check("wide: again after it", view::wideViewHandle() >= 0);
    g.playing = false;
    ticks(5, {false, false, 3});
    check("wide: not in a film or a load", view::wideViewHandle() == -1 && !g.script);
    g.playing = true;
    ticks(5, {false, false, 3});
    g.log.clear();
    ticks(100, {false, false, 0});
    check("wide: row off, game's camera", view::wideViewHandle() == -1 && !g.script && g.cameras.empty());
    check("wide: the log knows that it went off", lines(g.log) == 2 && logged("100 % asked for, 140 % before") && logged("given back - its row is off"), g.log);
    ticks(5, {false, false, 2}), view::wideViewOff();
    check("wide: off at once for others", g.cameras.empty() && !g.script);

    fresh();
    g.made[type(0)] = g.made[type(1)] = false;
    r = ticks(300, {false, false, 2});
    check("wide: no camera to be had, the row goes off and says so", r.wide == 0 && g.notes == "Wide field of view: the game gave no camera - switched off\n" && g.created == 6, std::to_string(g.created) + g.notes);
    fresh();
    g.shown[type(0)] = g.shown[type(1)] = false;
    r = ticks(1000, {false, false, 2});
    check("wide: cameras that are never shown end it as well", r.wide == 0 && said("switched off") && g.cameras.empty() && !g.script);
    fresh();
    g.shown[type(0)] = false;
    r = ticks(1000, {false, false, 2});
    check("wide: the second type when the first is not shown", r.wide == 2 && g.cameras.size() == 1 && g.cameras.begin()->second.type == type(1));
    check("wide: a row that does not exist", tick({false, false, 99}).wide == 4 && tick({false, false, -1}).wide == 0);
}

// ---- The lens of the game's own camera --------------------------------------------------------------------------------
}  // namespace
extern "C" void vhFovStub();  // menu/fov_stub.asm
extern "C" uint64_t vhFovReturn;
namespace {
std::atomic<float> g_share{1.f};
uintptr_t g_record = 0;
int g_filtered = 0;
uint8_t* g_store = nullptr;
void (*g_enter)(void* record, float lens, const void* to) = nullptr;
}  // namespace
extern "C" float vhFovFilter(float lens, void* record) {
    ++g_filtered;
    return reinterpret_cast<uintptr_t>(record) == g_record ? view::widerLens(lens, g_share.load(std::memory_order_relaxed)) : lens;
}
namespace {
void store(void* record, float lens) {
    if (*g_store != 0xE9) return void(std::memcpy(static_cast<uint8_t*>(record) + 0x50, &lens, sizeof lens));
    int32_t way = 0;
    std::memcpy(&way, g_store + 1, sizeof way);
    g_enter(record, lens, g_store + 5 + way);
}
void lens() {
    fresh();
    constexpr uint32_t kSize = 0xB06D000, kStore = 0x53AFAC5, kGetter = 0x53D3CD0, kRecord = 0xA02CF40, kPage = 0x100000, kEnter = 0x102000;
    uint8_t* const game = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_NOACCESS));
    const auto page = [&](uint32_t rva, DWORD access) { return static_cast<uint8_t*>(VirtualAlloc(game + rva, 256, MEM_COMMIT, access)); };
    if (!check("lens: room for a made-up game", game && page(kEnter, PAGE_EXECUTE_READWRITE) && page(kRecord, PAGE_READWRITE) && page(kPage, PAGE_EXECUTE_READWRITE))) return;
    const auto normal = [&] {
        vtest::putFirstBytes(game, kStore), vtest::putFirstBytes(game, kGetter);
        vinco::image::startAnew();
    };
    normal();
    // The camera's code comes to the store: record in rcx, lens in xmm0. As long as the game's own bytes lie there the lens lands in the record.
    // A jump in their place is followed for real, and behind the store the camera's code goes on: here that is its end.
    g_store = game + kStore;
    vtest::standAt(game + kStore + 5, +[] {});
    std::memcpy(game + kEnter, "\x0F\x28\xC1\x41\xFF\xE0", 6);  // movaps xmm0, xmm1; jmp r8
    g_enter = reinterpret_cast<decltype(g_enter)>(game + kEnter);
    FlushInstructionCache(GetCurrentProcess(), g_enter, 6);
    float record[32] = {}, *const final = reinterpret_cast<float*>(game + kRecord);
    const view::LensGear gear{&vhFovStub, &vhFovReturn, game + kPage, &g_share, &g_record};
    const auto refused = [&](const char* what, const view::LensGear& with, const std::string& text) {
        const vinco::Answer a = view::lensChoose(2, with);
        check(what, !a.ok() && a.text == "Field of view: " + text && game[kStore] != 0xE9, a.text);
        vinco::image::startAnew();
    };

    refused("lens: no game", gear, "only for game build 1.0.2.1");
    g_table.gameBase = game, g_table.gameSize = kSize;
    g_table.gameBuild = 1;
    refused("lens: another build", gear, "only for game build 1.0.2.1");
    g_table.gameBuild = 1794606036u;
    game[kStore] = 0xC4;
    refused("lens: other camera code", gear, "the camera code differs (another mod or layer changed it)");
    normal(), game[kStore + 15] ^= 1;
    refused("lens: other code behind the store", gear, "the camera code differs (another mod or layer changed it)");
    normal(), game[kGetter + 8] = 0xCC;
    refused("lens: another way to the final record", gear, "the final-view getter differs");
    normal();
    view::LensGear none = gear;
    none.page = nullptr;
    refused("lens: no memory near the game", none, "no memory near the game image");
    none.page = game + 0x200000;  // reserved only: writing there faults
    refused("lens: memory that is not usable", none, "no memory near the game image");
    none.page = game + 0x100000000ull;
    refused("lens: memory too far away", none, "the stub is too far from the game code");

    store(record, 50.f);
    check("lens: the made-up camera stores", record[20] == 50.f);
    check("lens: chosen", view::lensChoose(5, gear).ok() && game[kStore] == 0xE9);
    check("lens: the final record is the one the getter reads", g_record == reinterpret_cast<uintptr_t>(game + kRecord));
    store(record, 50.f);
    check("lens: other cameras pass unchanged", record[20] == 50.f && g_filtered == 1);
    store(final, 50.f);
    check("lens: the share begins at 1", near2(final[20], 50.f, 0.01f));
    view::lensTick(5, gear);
    check("lens: and follows by 0.02 a tick", near2(g_share, 1.02f, 0.0001f));
    for (int i = 0; i < 40; ++i) view::lensTick(5, gear);
    store(final, 50.f);
    check("lens: up to 160 %", g_share == 1.6f && near2(final[20], view::widerLens(50, 1.6f), 0.01f));
    check("lens: a second choice changes nothing in the game", view::lensChoose(3, gear).ok());
    for (int i = 0; i < 40; ++i) view::lensTick(0, gear);
    store(final, 50.f);
    check("lens: back to normal the jump stays and changes nothing", g_share == 1.f && final[20] == 50.f && game[kStore] == 0xE9);
    view::lensStop();
    g_filtered = 0;
    store(final, 60.f);
    check("lens: stopped, the game's own code is back", std::memcmp(game + kStore, "\xC5\xFA\x11\x41\x50", 5) == 0 && final[20] == 60.f && g_filtered == 0);
    view::lensStop();
    check("lens: and can be chosen again", view::lensChoose(1, gear).ok() && game[kStore] == 0xE9);
    g.log.clear();
    for (int i = 0; i < 40; ++i) view::lensTick(1, gear);
    for (int i = 0; i < 40; ++i) view::lensTick(4, gear);
    check("lens: the log knows each choice, not each step", lines(g.log) == 2 && logged("110 % asked for, 100 % before") && logged("140 % asked for, 110 % before"), g.log);
    // A stop that cannot get the jump out: here the build is not known any more. The page then does the game's own store.
    g_table.gameBuild = 1;
    view::lensStop();
    g_filtered = 0, final[20] = 0;
    store(final, 70.f), store(record, 71.f);
    check("lens: a jump that stays leads past our code", game[kStore] == 0xE9 && final[20] == 70.f && record[20] == 71.f && g_filtered == 0, std::to_string(final[20]) + ", " + std::to_string(g_filtered));
    g_table.gameBuild = 1794606036u;
    view::lensStop();
    check("lens: the next stop gets it out", std::memcmp(game + kStore, "\xC5\xFA\x11\x41\x50", 5) == 0);
    check("lens: chosen once more", view::lensChoose(1, gear).ok());
    g_table.gameBuild = 1, view::lensStop(), g_table.gameBuild = 1794606036u;
    check("lens: and after a stop like that", view::lensChoose(2, gear).ok() && game[kStore] == 0xE9);
    store(record, 72.f);
    check("lens: it goes through our code again", g_filtered == 1 && record[20] == 72.f, std::to_string(g_filtered));
    game[kStore + 1] ^= 1;  // somebody writes over our jump
    const uint8_t theirs = game[kStore + 1];
    view::lensStop();
    check("lens: bytes that are no longer ours stay", game[kStore] == 0xE9 && game[kStore + 1] == theirs);
    check("lens: who still calls our page gets the game's own store", std::memcmp(game + kPage, "\xC5\xFA\x11\x41\x50\xE9", 6) == 0);
    view::startAnew();
    g_table.gameBase = nullptr, g_table.gameSize = 0;
    vinco::image::startAnew();
    vtest::nobodyIn(game, kSize), VirtualFree(game, 0, MEM_RELEASE);
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    g_table.blockInput = [](uint32_t what) { g.blocked |= what; };
    vinco::hook = &g_table;
    rays();
    turning();
    impacts();
    arithmetic();
    freeCamera();
    lentCamera();
    ridingCamera();
    ghost();
    wideView();
    lens();
    std::string unlisted;
    for (const uint64_t id : g_unlisted) {
        char one[24];
        snprintf(one, sizeof one, "0x%016llX ", static_cast<unsigned long long>(id));
        unlisted += one;
    }
    check("natives: every one that is called stands in the menu's list", g_unlisted.empty(), unlisted);
    return vtest::finish("viewingtest");
}
