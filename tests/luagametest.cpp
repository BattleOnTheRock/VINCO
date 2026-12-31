// The game side of the Lua mods (menu/lua/game_side.inc and the menu/forward/L-F.*.inc around it; SPEC lua-host 5.11, 5.12) in a small
// stand-in for the menu: which cells reach the game, what the mods get back, which files are read, and what stands on the guide card
// (menu/guide_card.inc). What the mods want of the menu at the end of a tick: tests/luamodpagetest.cpp. vh.row: tests/luarowstest.cpp.
#include <windows.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../menu/events_core.h"
#include "../menu/file_core.h"
#include "../menu/hud_scene.h"
#include "../menu/key_names.h"
#include "../menu/left_behind.h"
#include "../menu/luahost.h"
#include "../menu/mod_text.h"
#include "../menu/page_rows.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/temp_folder.h"
#include "vinco/natives.h"

namespace lh {  // nothing of the host itself is needed: a mod here has no Lua
struct ModState {};
Mod::Mod() = default;
Mod::~Mod() = default;
}  // namespace lh

namespace {

// ---- the hook: keeps what it was asked ------------------------------------------------------------------------------------------------
using Cells = std::vector<uint64_t>;
struct Asked { uint64_t id; Cells cells; };
std::vector<Asked> g_asked;
std::map<uint64_t, std::function<void(const uint64_t*, uint64_t*)>> g_answers;  // a native that is not in here gives zeros
std::set<uint64_t> g_unknown;                                                   // the game does not have these
int g_end = VINCO_CALL_DONE;
uint32_t g_fault = 0;
int callNative(uint64_t id, const uint64_t* cells, int count, uint64_t* result, uint32_t* fault) {
    g_asked.push_back({id, Cells(cells, cells + count)});
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = g_end == VINCO_CALL_FAULT ? g_fault : 0;
    if (const auto it = g_answers.find(id); it != g_answers.end()) it->second(cells, result);
    return g_end;
}
int hasNative(uint64_t id) { return !g_unknown.count(id); }
void says(uint64_t id, uint64_t cell) { g_answers[id] = [cell](const uint64_t*, uint64_t* result) { result[0] = cell; }; }
int timesAsked(uint64_t id) { return static_cast<int>(std::count_if(g_asked.begin(), g_asked.end(), [id](const Asked& a) { return a.id == id; })); }
Cells lastOf(uint64_t id) {
    for (auto it = g_asked.rbegin(); it != g_asked.rend(); ++it) if (it->id == id) return it->cells;
    return {};
}
uint64_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
uint64_t pair(float x, float y) { return bits(y) << 32 | bits(x); }

// ---- the menu, as far as the game side reaches into it --------------------------------------------------------------------------------
vtest::TempFolder g_folder("vinco-luagame");
std::vector<std::string> g_said, g_logged, g_done;
void notify(const std::string& text) { g_said.push_back(text); }
std::filesystem::path menuFile(const wchar_t* name) { return g_folder.path() / name; }
std::string vkName(int vk) { return "key " + std::to_string(vk); }

bool g_allowLibrarySpawn = false;
std::vector<uint64_t> g_removed;
bool removeEntity(const Entity& e) { return g_removed.push_back(e.a), true; }
struct SpawnCheck { Entity e; std::string what; uint64_t key = 0; int at = 0; bool byMod = false; };
std::vector<SpawnCheck> g_spawnChecks;
void rememberSpawn(const Entity& e, std::string what, uint64_t key) { g_spawnChecks.push_back({e, what, key}), g_done.push_back(what + " " + std::to_string(e.a) + " " + std::to_string(key)); }
std::map<uint64_t, std::pair<std::string, lh::ModelKind>> g_luaModelByKey;
std::map<std::string, std::pair<uint64_t, lh::ModelKind>> g_luaModelByName;
void luaReadModels() {
    g_luaModelByKey = {{7, {"zebra", lh::PED}}, {8, {"crate", lh::OBJECT}}};
    g_luaModelByName = {{"zebra", {7, lh::PED}}, {"crate", {8, lh::OBJECT}}};
}
bool boostItem(uint32_t item) { return item == 99; }
bool boostCrashModel(const Vehicle& v) { return v.a == 13; }
namespace vhpeds {
bool g_hands = false;
void otherTask(uint64_t, const uint64_t*, int) { g_done.push_back("other"); }
void fleeFromCells(uint64_t, const uint64_t*, int) { g_done.push_back("flee"); }
void boardsFromCells(uint64_t, const uint64_t*, int) { g_done.push_back("boards"); }
bool handsFromCells(uint64_t, const uint64_t*, int) { return g_done.push_back("hands"), g_hands; }
}  // namespace vhpeds
bool g_mayNative = true;
namespace vhsaves { bool nativeMay(uint64_t, const uint64_t*, int) { return g_mayNative; } }  // save_pages.inc
ULONGLONG g_luaStillAt = 0, g_luaStillMs = 0;
struct LuaMarker { int id; Entity on; uint32_t modifier = 0; Vector3 at{}; uint32_t icon = 0; bool own = false; };
std::vector<LuaMarker> g_luaMarkers;
constexpr uint64_t kSetBlipCoords = 0x1DC2B631B0098B0Aull, kBlipLabel = 0xDDBB343E2839E45Eull;
namespace vhmodlib {
std::string pathNow(std::string text) {
    if (const size_t at = text.find("OLD"); at != std::string::npos) text.replace(at, 3, "NEW");
    return text;
}
}  // namespace vhmodlib
namespace vhguide { void play(const std::string& title, const std::vector<std::string>& lines, const std::string& folder = {}); }
#include "../menu/marker_calls.inc"
#include "../menu/lua/game_side.inc"

bool g_luaChoicesUnread = false;
#include "../menu/forward/L-F.choices.inc"
#include "../menu/forward/L-F.keys.inc"

// ---- the guide card: what it draws, as text --------------------------------------------------------------------------------------------
struct {
    std::vector<std::unique_ptr<lh::Mod>> list;
    std::vector<std::unique_ptr<lh::Mod>>& mods() { return list; }
    void watch(const std::string&) {}
    bool watchHit() { return false; }
} g_lua;
#include "support/guide_card.h"

// ---- helpers --------------------------------------------------------------------------------------------------------------------------
void fresh() {
    g_asked.clear(), g_answers.clear(), g_unknown.clear(), g_said.clear(), g_logged.clear(), g_done.clear(), g_luaMarkers.clear();
    g_end = VINCO_CALL_DONE, g_fault = 0;
}
std::string joined(const std::vector<std::string>& list) {
    std::string all;
    for (const std::string& s : list) all += (all.empty() ? "" : ", ") + s;
    return all;
}
bool did(const char* what, const std::string& wanted) {
    const std::string got = joined(g_done);
    g_done.clear();
    return check(what, got == wanted, got);
}
constexpr uint64_t kThere = 0xD1F0E9882BD42914ull, kPlaceOf = 0x6C660BB25792A0F9ull, kIsVehicle = 0xA03313B33C26950Bull;
void standsAt(float x, float y, float z) {  // somebody is there
    says(kThere, 1);
    g_answers[kPlaceOf] = [=](const uint64_t*, uint64_t* result) { result[0] = pair(x, y), result[1] = bits(z); };
}

// ---- the cases ------------------------------------------------------------------------------------------------------------------------
void natives() {
    const uint64_t cells[3] = {11, 12, 13};
    fresh();
    g_unknown = {5};
    lh::NativeAnswer a = vhlua::callNative(5, cells, 3);
    check("native: unknown to the game", a.end == lh::NativeEnd::missing && g_asked.empty());
    did("native: an unknown one tells nobody", "");
    g_mayNative = false, g_answers[7] = [](const uint64_t*, uint64_t*) {};
    a = vhlua::callNative(7, cells, 3);
    g_mayNative = true;
    check("native: the save protection says no: not called", a.end == lh::NativeEnd::kept && g_asked.empty());
    did("native: and nobody hears of it", "");

    g_answers[6] = [](const uint64_t*, uint64_t* result) { for (uint64_t i = 0; i < 16; ++i) result[i] = 100 + i; };
    a = vhlua::callNative(6, cells, 3);
    check("native: the cells go as they are, four come back", a.end == lh::NativeEnd::done && a.cell[0] == 100 && a.cell[3] == 103 && !a.fault && g_asked.size() == 1 && g_asked[0].cells == Cells{11, 12, 13});
    did("native: first the tasks of people", "other, flee, boards, hands");

    vhpeds::g_hands = true;
    a = vhlua::callNative(6, cells, 3);
    vhpeds::g_hands = false;
    check("native: raised hands are not called again", a.end == lh::NativeEnd::done && !a.cell[0] && g_asked.size() == 1);

    const lh::NativeEnd ends[] = {lh::NativeEnd::done, lh::NativeEnd::wrongPlace, lh::NativeEnd::missing, lh::NativeEnd::cutOff, lh::NativeEnd::faulted, lh::NativeEnd::tooMany};
    g_fault = 0xC0000005u;
    for (int code = 1; code <= 5; ++code) {
        g_end = code;
        a = vhlua::callNative(6, cells, 3);
        check("native: how it ended, code " + std::to_string(code), a.end == ends[code] && !a.cell[0] && a.fault == (code == 4 ? 0xC0000005u : 0u));
    }
}

// What a mod holds is known, so that a reload can give it back.
void modsHold() {
    constexpr uint64_t kFreeze = 0x294E68AB82610485ull;
    fresh();
    says(kIsVehicle, 1);
    const Entity car{21, 22};
    const uint64_t on[3] = {car.a, car.b, 1}, off[3] = {car.a, car.b, 0};
    g_end = VINCO_CALL_FAULT;
    vhlua::callNative(kFreeze, on, 3);
    check("mods: a call that failed holds nobody", g_modsHeld.all().empty());
    g_end = VINCO_CALL_DONE;
    vhlua::callNative(kFreeze, on, 2);
    check("mods: a call without its switch neither", g_modsHeld.all().empty());
    vhlua::callNative(kFreeze, on, 3);
    check("mods: a frozen vehicle is remembered", g_modsHeld.of(car).still);
    vhlua::callNative(kFreeze, off, 3);
    check("mods: until it is free", g_modsHeld.all().empty());
    says(kIsVehicle, 0);
    vhlua::callNative(kFreeze, on, 3);
    check("mods: a thing is not", g_modsHeld.all().empty());
    constexpr uint64_t kScale = 0xAF7AB7A9697D509Full;
    const uint64_t stands[1] = {bits(0.f)}, runs[1] = {bits(1.f)};
    g_end = VINCO_CALL_FAULT, vhlua::callNative(kScale, stands, 1);
    check("mods: a call that failed stops nothing", !g_modsHeld.otherPace());
    g_end = VINCO_CALL_DONE, vhlua::callNative(kScale, stands, 1);
    check("mods: one that stops the world is remembered", g_modsHeld.otherPace());
    vhlua::callNative(kScale, runs, 1);
    check("mods: until it goes on", !g_modsHeld.otherPace());
    g_done.clear();
}

void spawning() {
    fresh();
    static int step = 0;
    static uint64_t from = 0;
    static float turned = 0;
    VincoHook& table = const_cast<VincoHook&>(*vinco::hook);
    table.startVehicle = table.startPed = [](uint64_t model, const float*, float heading) -> uint32_t { return from = model, turned = heading, step = 0, model ? 1u : 0u; };
    table.startObject = [](uint64_t model, const float*) -> uint32_t { return from = model, turned = -1.f, step = 0, 1; };
    table.taskState = [](uint32_t, VincoRef* made) { return ++step < 3 ? 1 : (*made = {900 + from, 1}, 2); };

    g_allowLibrarySpawn = false;
    check("spawn: switched off, nothing is made", !vhlua::create(7, lh::PED, {}, 0.f).valid() && !step);
    check("spawn: and the player hears why", joined(g_said) == "Lua mod spawn refused: SETTINGS > Labs > experimental spawning is OFF", joined(g_said));
    did("spawn: nothing remembered", "");
    g_allowLibrarySpawn = true;
    const Entity car = vhlua::create(7, lh::VEHICLE, {}, 1.5f);
    check("spawn: a car, its heading as it is", car.a == 907 && turned == 1.5f);
    check("spawn: a person", vhlua::create(8, lh::PED, {}, 0.5f).a == 908);
    check("spawn: a thing takes no heading", vhlua::create(9, lh::OBJECT, {}, 2.f).a == 909 && turned == -1.f);
    did("spawn: all of them are in the menu's list", "vehicle 907 7, ped 908 8, object 909 9");
    std::string why;
    Entity thing;
    from = 0;
    const uint32_t ticket = vhlua::askObject(9, {}, &why);
    check("ask: a ticket, and nobody waited", ticket == 1 && from == 9 && step == 0);
    check("ask: under way, then there, told once", vhlua::askedObject(1, &thing) == 1 && vhlua::askedObject(1, &thing) == 1 && vhlua::askedObject(1, &thing) == 2 && thing.a == 909 && vhlua::askedObject(1, &thing) == 3);
    did("ask: it is in the menu's list, too", "object 909 9");
    vhlua::askObject(9, {}, &why), vhlua::forgetObject(1);
    for (int i = 0; i < 4; ++i) vhlua::tickAskedThings();
    check("ask: nobody wants it any more: it goes when it comes", vhlua::g_askedThings.empty() && step == 3 && g_removed == std::vector<uint64_t>{909}, std::to_string(step));
    did("ask: and it is in no list", "");
    g_allowLibrarySpawn = false;
    check("ask: switched off", !vhlua::askObject(9, {}, &why) && why == "off", why);
    g_allowLibrarySpawn = true;
    check("spawn: refused by the game", !vhlua::create(0, lh::VEHICLE, {}, 0.f).valid());
    did("spawn: a refused one is not in the list", "");

    check("models: by key", vhlua::modelOf(7).name == "zebra" && vhlua::modelOf(7).kind == lh::PED && !vhlua::modelOf(70).key);
    check("models: by name, capitals count", vhlua::modelNamed("crate").key == 8 && vhlua::modelNamed("crate").kind == lh::OBJECT && !vhlua::modelNamed("Crate").key);
}

int g_hookHas = 3;
void parts() {
    fresh();
    VincoHook& table = const_cast<VincoHook&>(*vinco::hook);
    table.vehicleParts = [](const VincoRef*, uint32_t* out, int most) {
        for (int i = 0; i < std::min(g_hookHas, most); ++i) out[i] = static_cast<uint32_t>(i + 1);
        return g_hookHas;
    };
    const Entity car{5, 1};
    lh::FittedParts p = vhlua::partsOn(car);
    check("parts: the hook's list", p.complete && p.ids == std::vector<uint32_t>{1, 2, 3});
    g_hookHas = 5000;
    p = vhlua::partsOn(car);
    check("parts: 4,096 at most", p.complete && p.ids.size() == 4096);
    g_hookHas = 0;
    p = vhlua::partsOn(car);
    check("parts: a car without any", p.complete && p.ids.empty());
    g_hookHas = -1;
    p = vhlua::partsOn(car);
    check("parts: the hook cannot tell", !p.complete && p.ids.empty());
    g_hookHas = 3;
    check("parts: nobody", !vhlua::partsOn({}).complete && !vhlua::setPart({}, 4, true));

    static uint32_t on = 0, off = 0;
    table.addVehiclePart = [](const VincoRef*, uint32_t id) { return on = id, 1; };
    table.dropVehiclePart = [](const VincoRef*, uint32_t id) { return off = id, 1; };
    check("parts: on and off are the hook's work", vhlua::setPart(car, 4, true) && on == 4 && vhlua::setPart(car, 6, false) && off == 6 && !timesAsked(vhlua::kPutPartOn));
    check("parts: a boost for a car that crashes with it", !vhlua::setPart({13, 1}, 99, true) && on == 4 && vhlua::setPart({13, 1}, 98, true) && vhlua::setPart(car, 99, true));
    table.addVehiclePart = [](const VincoRef*, uint32_t) { return 0; };
    check("parts: this car does not take it", !vhlua::setPart(car, 4, true) && !timesAsked(vhlua::kPutPartOn));
    g_hookHas = -1;
    says(kIsVehicle, 1);
    check("parts: the hook cannot do it, the game is asked", vhlua::setPart(car, 0x80000004u, true) && lastOf(vhlua::kPutPartOn) == Cells{5, 1, 0x80000004u});
    says(kIsVehicle, 0);
    check("parts: but only for vehicles", !vhlua::setPart(car, 4, true) && timesAsked(vhlua::kPutPartOn) == 1);
    says(kIsVehicle, 1), g_unknown = {vhlua::kPutPartOn};
    check("parts: nobody can", !vhlua::setPart(car, 4, true));
    table.dropVehiclePart = nullptr;
    check("parts: taking off only through the hook", !vhlua::setPart(car, 6, false));
}

void clocks() {
    const uint64_t number = vhlua::runNumber();
    check("run number: the same twice, not only the process number", number == vhlua::runNumber() && number > 0xFFFFFFFFull);
    g_luaStillMs = 5000, g_luaStillAt = 0;
    const uint64_t before = GetTickCount64(), now = vhlua::ticks();
    check("clock: without the time it stood", now >= before - 5000 && now <= GetTickCount64() - 5000);
    g_luaStillAt = before - 300;
    check("clock: stands at the moment it stopped", vhlua::ticks() == before - 5300);
    g_luaStillAt = g_luaStillMs = 0;
}

void markers() {
    fresh();
    const Entity friendly{21, 22};
    says(kBlipAddForCoords, 0xFFFFFFFF00000031ull);  // only the low half counts
    const int id = vhlua::markerMake({1, 2, 3}, 0, {});
    check("marker: made as a waypoint", id == 0x31 && lastOf(kBlipAddForCoords) == Cells{0x85C4987Bu, pair(1, 2), bits(3)});
    check("marker: kept with nobody to follow", g_luaMarkers.size() == 1 && !g_luaMarkers[0].on.valid());

    check("marker: nobody there to follow", !vhlua::markerMake({}, 5, friendly) && timesAsked(kBlipAddForCoords) == 1);
    standsAt(7, 8, 9);
    says(kBlipAddForCoords, 0x32);
    const int follows = vhlua::markerMake({}, 5, friendly);
    check("marker: at the place of the one it follows", follows == 0x32 && lastOf(kBlipAddForCoords) == Cells{5, pair(7, 8), bits(9)} && g_luaMarkers[1].on == friendly);
    check("marker: a number the game gives again replaces the old one", vhlua::markerMake({}, 5, {}) == 0x32 && g_luaMarkers.size() == 2 && !g_luaMarkers[1].on.valid());
    g_luaMarkers[1].on = friendly;

    says(kSetBlipCoords, 1);
    check("marker: moved, and it stands from then on", vhlua::markerTo(follows, {4, 5, 6}) && lastOf(kSetBlipCoords) == Cells{0x32, pair(4, 5), bits(6)} && !g_luaMarkers[1].on.valid());
    says(kSetBlipCoords, 0xFFFFFF00u);
    check("marker: only the lowest byte is the answer", !vhlua::markerTo(follows, {4, 5, 6}));

    using Look = lh::Game::Look;
    check("marker: label", vhlua::markerLook(id, Look::label, 77) && lastOf(kBlipLabel) == Cells{0x31, 77} && !vhlua::markerLook(id, Look::label, 0));
    check("marker: icon", vhlua::markerLook(id, Look::icon, 78) && lastOf(vhlua::kBlipIcon) == Cells{0x31, 78, 1} && !vhlua::markerLook(id, Look::icon, 0));
    says(vhlua::kBlipColourOn, 1), says(vhlua::kBlipColourOff, 1);
    check("marker: a colour", vhlua::markerLook(id, Look::colour, 80) && !timesAsked(vhlua::kBlipColourOff) && lastOf(vhlua::kBlipColourOn) == Cells{0x31, 80});
    check("marker: the next one takes the old one off", vhlua::markerLook(id, Look::colour, 81) && lastOf(vhlua::kBlipColourOff) == Cells{0x31, 80} && g_luaMarkers[0].modifier == 81);
    check("marker: 0 only takes it off", vhlua::markerLook(id, Look::colour, 0) && lastOf(vhlua::kBlipColourOff) == Cells{0x31, 81} && timesAsked(vhlua::kBlipColourOn) == 2 && !g_luaMarkers[0].modifier);
    check("marker: and once more nothing", vhlua::markerLook(id, Look::colour, 0) && timesAsked(vhlua::kBlipColourOff) == 2);
    says(vhlua::kBlipColourOn, 0);
    check("marker: a colour the game does not take is not on it", !vhlua::markerLook(id, Look::colour, 82) && !g_luaMarkers[0].modifier);
    says(vhlua::kBlipSize, 1);
    check("marker: size", vhlua::markerSize(id, 10.f) && lastOf(vhlua::kBlipSize) == Cells{0x31, bits(10.f)} && !vhlua::markerSize(id, 10.5f) && !vhlua::markerSize(id, 0.f) && !vhlua::markerSize(id, NAN) && timesAsked(vhlua::kBlipSize) == 1);

    static uint64_t inside = 0;
    g_answers[kRemoveBlip] = [](const uint64_t* cells, uint64_t*) { std::memcpy(&inside, reinterpret_cast<void*>(cells[0]), 8), std::memset(reinterpret_cast<void*>(cells[0]), 0, 16); };
    const uint64_t before = static_cast<uint64_t>(timesAsked(kRemoveBlip));
    check("marker: gone", vhlua::markerGone(id) && inside == 0x31 && lastOf(kRemoveBlip).size() == 1 && lastOf(kRemoveBlip)[0] % 16 == 0 && g_luaMarkers.size() == 1 && !before);
    g_answers.erase(kRemoveBlip);
    check("marker: the game keeps it: false, but we forget it", !vhlua::markerGone(follows) && g_luaMarkers.empty());

    g_asked.clear();
    const bool any = vhlua::markerTo(id, {}) || vhlua::markerGone(id) || vhlua::markerSize(id, 1) || vhlua::markerLook(id, Look::label, 1) || vhlua::markerLook(id, Look::icon, 1) || vhlua::markerLook(id, Look::colour, 1);
    check("marker: a number that is not ours reaches no native", !any && g_asked.empty());

    // The same two calls serve the menu's own markers (menu.cpp, "Map blips").
    says(kBlipAddForCoords, 0x33);
    g_answers[kRemoveBlip] = [](const uint64_t* cells, uint64_t*) { std::memset(reinterpret_cast<void*>(cells[0]), 0, 8); };
    check("marker calls: made and taken away, the mods' list does not hear of it", markerCallAdd(9, {1, 2, 3}) == 0x33 && lastOf(kBlipAddForCoords) == Cells{9, pair(1, 2), bits(3)} && markerCallRemove(0x33) && g_luaMarkers.empty());
    g_answers.erase(kRemoveBlip);
    check("marker calls: the game keeps it", !markerCallRemove(0x33));

    says(kBlipAddForCoords, 0);
    g_logged.clear();
    for (uint32_t style = 1; style <= 40; ++style) vhlua::markerMake({}, style, {}), vhlua::markerMake({}, style, {});
    check("marker: none made: one line a style, 32 at most", g_logged.size() == 32 && g_logged[0] == "VINCO: lua: the game made no marker of the style 00000001", std::to_string(g_logged.size()));

    says(kBlipAddForCoords, 0x40);
    const int last = vhlua::markerMake({}, 1, {});
    g_unknown = {kSetBlipCoords, kBlipLabel, vhlua::kBlipIcon, vhlua::kBlipColourOn, vhlua::kBlipSize, kRemoveBlip};
    g_asked.clear();
    const bool some = vhlua::markerTo(last, {}) || vhlua::markerSize(last, 1) || vhlua::markerLook(last, Look::label, 1) || vhlua::markerLook(last, Look::icon, 1) || vhlua::markerLook(last, Look::colour, 1) || vhlua::markerGone(last);
    check("marker: a game without these natives", last && !some && g_asked.empty());
    g_unknown = {kBlipAddForCoords};
    check("marker: a game that makes none", !vhlua::markerMake({}, 1, {}) && g_asked.empty());
}

struct Holder {  // another program that lets nobody read
    HANDLE h;
    explicit Holder(const std::filesystem::path& p) : h(CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~Holder() { CloseHandle(h); }
};

void choices() {
    fresh();
    const auto c = vhlua::modChoices("\xEF\xBB\xBF# folder=on\r\npet=on\r\nmy car = red=off \t\r\nodd=yes\n\nnothing\n=on\npet=off\ncrew=on");
    check("choices: the last = counts, blanks inside a name stay", c == std::map<std::string, bool>{{"pet", false}, {"my car = red", false}, {"odd", false}, {"crew", true}}, std::to_string(c.size()));

    check("choices: no file, no choices", readLuaChoices().empty() && !g_luaChoicesUnread && g_logged.empty());
    g_folder.put("VINCO_LuaMods.ini", "# note\npet=on\ntaxi=off\n");
    check("choices: read", readLuaChoices() == std::map<std::string, bool>{{"pet", true}, {"taxi", false}} && !g_luaChoicesUnread);
    {
        const Holder other(menuFile(L"VINCO_LuaMods.ini"));
        const ULONGLONG from = GetTickCount64();
        check("choices: held: nothing, and it is not written over", readLuaChoices().empty() && g_luaChoicesUnread && g_logged.size() == 1);
        const ULONGLONG took = GetTickCount64() - from;
        check("choices: five tries, 20 ms apart", took >= 60 && took < 1500, std::to_string(took));
    }
    check("keys: the cap, else the name Windows has", keyLabel(0x65) == "Num 5" && keyLabel(0x70) == "key 112");
}

void guides() {
    using namespace vhguide;
    g_folder.put("pet/guide.txt", "\xEF\xBB\xBF# note\r\ntitle: Your dog\r\nGo to OLD.\r\n\r\ndo key call: Press {call}\r\n");
    std::string title = "x";
    std::vector<std::string> steps{"rest"};
    check("guide: title and steps", readFile((g_folder.path() / "pet").wstring(), "Pet", &title, &steps) && title == "Your dog" && steps == std::vector<std::string>{"Go to NEW.", "do key call: Press {call}"}, joined(steps));
    g_folder.put("bare/guide.txt", "One step\n");
    check("guide: without a title the mod's name", readFile((g_folder.path() / "bare").wstring(), "Bare", &title, &steps) && title == "Bare" && steps.size() == 1);
    g_folder.put("none/guide.txt", "# only a note\n");
    check("guide: no step, no guide", !readFile((g_folder.path() / "none").wstring(), "None", &title, &steps) && steps.empty());
    check("guide: no file", !readFile((g_folder.path() / "nowhere").wstring(), "Gone", &title, &steps) && steps.empty() && title == "Gone");
}

// A mod with the keys of cruise control, and what stands on the card for the step it is at.
lh::Mod& cruiseMod() {
    g_lua.list.push_back(std::make_unique<lh::Mod>());
    lh::Mod& mod = *g_lua.list.back();
    mod.name = "Cruise control", mod.folder = "cruise", mod.dir = (g_folder.path() / "cruise").wstring(), mod.on = true;
    lh::ModPage& page = mod.pages.emplace_back();
    const std::pair<const char*, int> keys[] = {{"on", 0x69}, {"faster", 0x6B}, {"free", 0}};
    for (const auto& [id, vk] : keys) {
        lh::Item row;
        row.kind = lh::Item::KEY, row.id = id, row.vk = vk;
        page.rows.push_back(row);
    }
    return mod;
}
std::string wholeGuide() {  // every step, and whether it waits for you
    std::string all;
    for (; vhguide::cardOn(); vhguide::cardStep(vhguide::g_card.at + 1)) {
        vhguide::g_card.shownAt -= 1000, vhguide::cardTick();
        all += onCard() + (vhguide::g_card.doneAt ? "(done)\n" : "\n");
    }
    return all;
}
void guideCard(int look) {
    using namespace vhguide;
    fresh();
    vhpanels::g_look = look, g_lua.list.clear();
    const auto check = [&](const std::string& what, bool ok, const std::string& detail = {}) { return vtest::check((look ? "look before, " : "small look, ") + what, ok, detail); };
    g_seenRead = true;
    lh::Mod& mod = cruiseMod();
    g_folder.put("cruise/guide.txt", "Look at OLD.\ndo key on: Press {on}: it holds.\n{faster} changes it, {free} and {other} not.\ndo key free: Press {free}\n");
    check("card: GUIDE of a mod", playMod(mod) && g_card.steps.size() == 4 && g_card.folder == "cruise");
    const std::string button = wholeGuide();
    check("card: the keys the player has for the mod's rows", button.find("Look|at|NEW.|") != std::string::npos && button.find("Press|Num 9|:|it|holds.|") != std::string::npos &&
                                                                  button.find("Num +|changes|it,|no key|and|its key|not.|") != std::string::npos, button);
    std::string title = mod.name;
    std::vector<std::string> steps;
    vhmods::guideSteps(g_folder.read("cruise/guide.txt"), &title, &steps);
    check("card: vh.guide of the same mod reads the same, and waits for the same key", vhlua::guide("cruise", title, steps) && wholeGuide() == button);
    vhlua::guide("cruise", title, {"do key on: Press {on}"});
    g_card.shownAt -= 1000, cardTick();
    const bool waits = !g_card.doneAt && onCard().find("Try it now") != std::string::npos;
    g_keyDown = 0x69, cardTick(), g_keyDown = 0;
    check("card: a step to try is done with its key, not before", waits && g_card.doneAt && onCard().find("Done|") != std::string::npos);
    check("card: no step, no guide: what is on it stays", !vhlua::guide("cruise", "x", {}) && g_card.title == title);
    play("Training", {"Press {on}"});
    check("card: a guide of the menu itself has no keys of a mod", wholeGuide().find("Press|its key|") != std::string::npos);
    g_style = 1;
    vhlua::guide("cruise", "Two", {"One", "OLD two"});
    check("hint box: the steps wait in line", !cardOn() && g_queue.size() == 2 && g_queue[1].body == "NEW two" && g_queue[1].title == "Two (2/2)  -  NUM . next");
    stop();
    check("hint box: stopped", g_queue.empty());
    g_style = 0, g_seenRead = false;
}

void guideFile() {
    using namespace vhguide;
    const auto asAtTheStart = [] {
        g_auto = true, g_cardAuto = false, g_cardSide = 0, g_cardText = 1, g_style = 0;
        g_seen.clear(), g_beforeFile.clear(), g_logged.clear(), g_seenRead = false;
    };
    const auto file = [] { return g_folder.read("VINCO_Guides.ini"); };
    const char* const kIni = "VINCO_Guides.ini";
    asAtTheStart();
    g_folder.put(kIni, "# VINCO: guides already shown (folder=seen); auto=off shows none by itself\nauto=off\nside=7\ntext=-2\nstyle=1\nadvance=on\npet=seen\nside=seen\nmy mod=seen\n");
    readSeen();
    check("guides: the settings", g_seenRead && !g_auto && g_cardAuto && g_style == 1 && g_logged.empty());
    check("guides: numbers outside go to the nearest end", g_cardSide == 2 && g_cardText == 0);
    check("guides: the ones already shown", g_seen == std::set<std::string>{"pet", "my mod", "side"}, std::to_string(g_seen.size()));
    writeSeen();
    const std::string head = "# VINCO: guides already shown (folder=seen); auto=off shows none by itself\n";
    check("guides: written with the same words", file() == head + "auto=off\nside=2\ntext=0\nstyle=1\nadvance=on\nmy mod=seen\npet=seen\nside=seen\n", file());
    g_folder.put(kIni, "side=1\n");
    readSeen();
    check("guides: read once", g_cardSide == 2);

    // Another program holds the file at the first look, and the player changes something meanwhile.
    asAtTheStart();
    g_folder.put(kIni, "auto=off\nside=0\ntext=0\nstyle=0\nadvance=off\npet=seen\n");
    const std::string before = file();
    lh::Mod& mod = *g_lua.list.at(0);
    {
        const Holder other(menuFile(L"VINCO_Guides.ini"));
        const ULONGLONG from = GetTickCount64();
        readSeen();
        const ULONGLONG first = GetTickCount64() - from;
        check("guides: held: looked for a moment, and the log says so", !g_seenRead && first >= 60 && first < 1500 && g_logged.size() == 1, std::to_string(first));
        firstTime(mod);
        check("guides: held: none plays by itself, it may be switched off", !cardOn() && g_seen.empty());
        g_cardSide = 2, writeSeen();
        check("guides: held: the choice counts, one line in the log is enough", g_cardSide == 2 && !g_seenRead && g_logged.size() == 1);
    }
    check("guides: held: the file is as it was", file() == before);
    readSeen();
    check("guides: free again: the player's choice stays, the rest comes from the file", g_seenRead && g_cardSide == 2 && !g_auto && !g_cardText && g_seen.count("pet"));
    check("guides: and the choice is in the file", file() == head + "auto=off\nside=2\ntext=0\nstyle=0\nadvance=off\npet=seen\n", file());

    asAtTheStart();
    g_folder.put(kIni, before);
    { const Holder other(menuFile(L"VINCO_Guides.ini")); readSeen(); }
    g_auto = false, g_cardText = 2, writeSeen();
    check("guides: free at the moment of the choice: written at once", file().find("auto=off\nside=0\ntext=2\n") != std::string::npos && file().find("pet=seen") != std::string::npos, file());

    asAtTheStart();
    g_folder.put(kIni, "pet=seen\n");
    firstTime(mod);
    const bool played = cardOn() && g_card.title == "Cruise control";
    cardClose(), firstTime(mod);
    check("guides: the first time only", played && !cardOn() && file().find("cruise=seen\npet=seen\n") != std::string::npos, file());
    g_seen.clear(), g_auto = false, firstTime(mod);
    check("guides: none by itself when that is off", !cardOn());
}

}  // namespace

int main() {
    VincoHook table = vtest::makeHook();
    table.callNative = callNative, table.hasNative = hasNative;
    table.log = [](const char* text) { g_logged.push_back(text); };
    vinco::hook = &table;
    natives();
    modsHold();
    spawning();
    parts();
    clocks();
    markers();
    choices();
    guides();
    guideCard(0), guideCard(1);
    guideFile();
    return vtest::finish("luagametest");
}
