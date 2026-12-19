// Police, military and service versions of the game's vehicles, and a police look that keeps a car a normal one
// (2026-12-19). Included in menu.cpp's anonymous namespace.
//
// In GTA VI a police Lowline is not a model of its own: it is the plain model on its police mod kit, built from one of
// the model's presets. _APPLY_VEHICLE_PRESET_BY_HASH 0x6641A3E95C5A9BCF (vehicle, preset) turns a plain car into it.
// Method, the preset lists and the "keep the body" fix for the three presets that drop the body: Kerosene 0.13.5
// src/vehpresets.cpp and data/vehicles.txt (MIT, tested in game there). Every spawned version gets its tracker parts
// taken off (the workshop refuses a car with a tracker; every police and military preset fits one).
//
// Police look on your own car: a real police version is a police vehicle to the game (no fuel, no mod shop, and the phone
// often won't deliver it; NotHGM/save-garage's notes, citing Neon Tide's PS5 tests). The patrol car's parts on the
// NORMAL car (normal kit) were delivered, fuelled and modded there. Live here: a hidden copy of your model gets the
// police preset, its parts are read, the copy is deleted, and the parts your car lacks (no trackers) go onto your car
// with ViceHook.dll's part routine (the game's own add, no kit check). Your car keeps its kit, so it stays a normal car.
namespace svc {

struct Version { const char* name; const char* model; uint64_t key; uint32_t presets[6]; };
const Version kVersions[] = {
    {"Police APC", "apc", 0x3E44C05A19E2EBBDull, {0xC1445B20u}},
    {"Police Bison 1800", "bison1800", 0x090032E09079F6FEull, {0x272B583Fu, 0x916E4C03u}},
    {"Police Blast", "blast", 0xFDA9BEA1D416F987ull, {0x825481B7u}},
    {"Police Brigade", "brigade", 0x813B4B530E463889ull, {0x86A3B6EDu}},
    {"Police Buffalo", "buffalo6", 0x006FB8715D528CAEull, {0x845C4327u, 0x84F29776u, 0x6FCFC207u}},
    {"Police Buffalo Classic", "buffalo", 0x4A107770FE63D53Aull, {0x1FD2CC6Cu}},
    {"Police Buzzard", "buzzard", 0x964E35F77D2E6F77ull, {0xFB5578D8u, 0xE1681937u, 0xA9D7B3AFu, 0xEDACB07Bu, 0x5630C72Cu}},
    {"Police Coquette", "coquette4", 0x96F79E5E3405B7E9ull, {0x5E3E0034u}},
    {"Police Gauntlet", "gauntlet4", 0x1E4C5B339626C217ull, {0x087D0BC4u, 0x829DF565u}},
    {"Police Granger", "granger", 0x1226EFAFEE3CCE80ull, {0xF6263CCAu}},
    {"Police Landstalker", "landstalker2", 0x0969E976D376E60Bull, {0x82D4A58Cu}},
    {"Police Lowline", "lowline", 0xE72C86983FEF4C16ull, {0x25A217E7u, 0xFEB8CA15u, 0xF8C7DE61u, 0xA8CE1EF9u, 0x8FAD92A8u, 0xAA183385u}},
    {"Police Lurepredator (boat)", "lurepredator", 0x4788466D317AC90Cull, {0x283E04D0u}},
    {"Police Montagne", "montagne", 0xAB8A9425D879B1C4ull, {0xB6213FB3u}},
    {"Police Riot", "riot", 0x0BB9FDEFC4BDE3DBull, {0x0948AC66u, 0x178648E1u, 0x07EC61DCu}},
    {"Police Stanier", "stanierg2", 0xBF0A70C52349C98Full, {0x8BDE041Cu, 0x2CA274DEu, 0x7F8AE636u, 0xD75192A7u}},
    {"Valiant Tempesta (Police)", "tempesta", 0xC5DFEB180225A12Aull, {0xAA5C6802u}},
    {"Coast Guard Granger 3600LX", "granger3600lx", 0xEAA63C6E490A96D5ull, {0x09BB8533u}},
    {"Military Patriot", "patriot3", 0x4F973E5E23201EB3ull, {0x17F1455Eu, 0x72D8A125u, 0x97AB04DBu, 0x177A4C8Au}},
    {"Taxi Minivan", "minivan", 0xAFB9906D03F76A66ull, {0x1E3584FFu}},
    {"Taxi Stanier", "stanierg2", 0xBF0A70C52349C98Full, {0x56C55834u, 0x9B0D3072u, 0x6A501E37u}},
    {"Ambulance (Version 2)", "ambulance2", 0x4987C27AFC041E6Dull, {0xFA358EC9u}},
    {"Police Garda", "coastguard", 0x12AD0BECCB5DE87Cull, {0xC2198D73u, 0x34F77311u, 0x1F83156Bu, 0x5EE19C45u}},
    {"Police Como", "dinghy", 0xCA0D7CD291657C2Aull, {0x157486C9u}},
    {"Police Rhode", "rhode", 0x9B5FFA9D722EF2D7ull, {0xAD63973Au}},
    {"Lifeguard Verus", "verus", 0x4B82320CC5293143ull, {0xD7248959u}},
    {"Police Verus", "verus", 0x4B82320CC5293143ull, {0xB129588Au}},
    {"Bus (Version 2)", "bus2", 0x684A6B97B6B0AC27ull, {0x36F0ACD4u}},
    {"Packer (Version 2)", "packer", 0xD9DFB2A33DCC6CD0ull, {0xDC734F41u}},
    {"Scorcher (Version 2)", "scorcher", 0xB8A9409BD69C586Cull, {0x07A85E2Cu}},
    {"Rhino Tank (military, no preset)", "rhino", 0x833F7939ECB6A4E3ull, {}},
};
constexpr int kVersionCount = static_cast<int>(sizeof(kVersions) / sizeof(kVersions[0]));

// Presets that leave the car without its body, and the plain-kit parts that bring it back (Kerosene vehpresets.cpp).
struct Keep { uint32_t preset; uint32_t items[11]; };
constexpr Keep kKeep[] = {
    {0x526BC3A0u, {0xD4F4F125u, 0x88201601u, 0xF4E59FE4u, 0x44FD5428u, 0x41158B4Cu, 0x720D918Du, 0xF53E76ADu, 0xBE101AADu,
                   0xE2FFD230u, 0x004DED54u, 0x7633AF9Du}},
    {0x6459677Bu, {0xD4F4F125u, 0x88201601u, 0xF4E59FE4u, 0x44FD5428u, 0x41158B4Cu, 0x720D918Du, 0xF53E76ADu, 0xBE101AADu,
                   0xE2FFD230u, 0x004DED54u, 0x7633AF9Du}},
    {0x691E2C3Bu, {0x5CB36189u, 0xF4594156u}},
};
bool keeps(uint32_t preset, uint32_t item) {
    for (const Keep& k : kKeep)
        if (k.preset == preset)
            for (uint32_t i : k.items) if (i && i == item) return true;
    return false;
}
bool isTracker(uint32_t item) {
    for (Hash t : kTrackerItems) if (t == item) return true;
    return false;
}

int g_index = 0;
int g_turn[kVersionCount] = {};  // each spawn of a row takes its next preset

using GetParts = int (*)(Vehicle, uint32_t*, int);
using PartCall = BOOL (*)(Vehicle, uint32_t);
struct Dll { GetParts get = nullptr; PartCall add = nullptr; };
Dll dll() {
    Dll d;
    if (HMODULE m = GetModuleHandleW(L"ViceHook.dll")) {
        d.get = reinterpret_cast<GetParts>(GetProcAddress(m, "getVehicleParts"));
        d.add = reinterpret_cast<PartCall>(GetProcAddress(m, "addVehiclePart"));
    }
    return d;
}
std::vector<uint32_t> partsOf(const Dll& d, const Vehicle& v) {
    std::vector<uint32_t> ids(4096);
    const int n = d.get && v.valid() && ENTITY::DOES_ENTITY_EXIST(v) ? d.get(v, ids.data(), static_cast<int>(ids.size())) : -1;
    if (n < 0) return {};
    ids.resize(static_cast<size_t>(std::min(n, 4096)));
    return ids;
}
bool has(const std::vector<uint32_t>& l, uint32_t h) { return std::find(l.begin(), l.end(), h) != l.end(); }

void untrack(const Vehicle& v) {
    VEHICLE::SET_VEHICLE_IS_STOLEN(v, FALSE);
    VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(v, TRUE);
    for (Hash item : kTrackerItems) _UNNAMED::_0xBAF45734DD937C4E(v, static_cast<int>(item));
}
void deleteVehicle(Vehicle v) {
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
    Entity copy = v;
    ENTITY::DELETE_ENTITY(static_cast<Any>(reinterpret_cast<uintptr_t>(&copy)));
}

// One job at a time, ticked every frame (the game swaps the parts over the next frames).
struct Job {
    int kind = 0;  // 0 none, 1 a spawned version, 2 the police look on your car, 3 a police car made a keeper
    Vehicle v, mine;
    std::vector<uint32_t> parts;  // kind 3: the police car's parts, read when the row was used
    uint32_t preset = 0;
    std::vector<uint32_t> before;
    ULONGLONG due = 0, until = 0;
    std::string name;
} g_job;

std::vector<std::string> names() {
    std::vector<std::string> n;
    for (const Version& r : kVersions) n.push_back(r.name);
    return n;
}

void spawnSelected() {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    if (g_job.kind) return notify("Service versions: the last one is still being built");
    const int i = std::clamp(g_index, 0, kVersionCount - 1);
    const Version& r = kVersions[i];
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 7.f, 0.f));
    Vehicle v{};
    if (!spawnVehicle(r.key, at, ENTITY::GET_ENTITY_HEADING(me()) + 90.f, &v) || !v.valid())
        return notify(std::string("Service versions: ") + r.name + " could not be spawned (log)");
    rememberSpawn(v, "vehicle", r.key);
    int count = 0;
    while (count < 6 && r.presets[count]) ++count;
    g_job = {};
    g_job.v = v;
    g_job.name = r.name;
    if (count) {
        g_job.preset = r.presets[g_turn[i]++ % count];
        g_job.before = partsOf(dll(), v);
        _UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH(v, static_cast<int>(g_job.preset));
    }
    g_job.kind = 1;
    g_job.due = GetTickCount64() + 1000;
}

// The police preset of your car's model (the first row whose name says Police, Coast Guard, Military or Lifeguard).
const Version* policeRowFor(uint64_t model) {
    for (const Version& r : kVersions)
        if (r.key == model && r.presets[0] && strncmp(r.name, "Taxi", 4) != 0 && strstr(r.name, "Version") == nullptr) return &r;
    return nullptr;
}

void policeLookOnMyCar() {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first (a hidden copy is spawned)");
    if (g_job.kind) return notify("Police look: still busy with the last one");
    const Vehicle mine = myVehicle();
    if (!mine.valid()) return notify("Police look: get into the car first");
    const Dll d = dll();
    if (!d.get || !d.add) return notify("Police look: needs the ViceHook.dll of 2026-12-13 or newer");
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(mine);
    const Version* r = policeRowFor(model);
    if (!r) return notify("Police look: this model has no police version in the game (try a '19 Buffalo, Tempesta, Stanier, Lowline...)");
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 0.f, 40.f));
    Vehicle copy{};
    if (!spawnVehicle(model, at, 0.f, &copy) || !copy.valid()) return notify("Police look: the hidden copy could not be spawned (log)");
    ENTITY::FREEZE_ENTITY_POSITION(copy, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(copy, FALSE);
    ENTITY::SET_ENTITY_COLLISION(copy, FALSE, FALSE, FALSE);
    g_job = {};
    g_job.kind = 2;
    g_job.v = copy;
    g_job.mine = mine;
    g_job.name = r->name;
    g_job.preset = r->presets[0];
    _UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH(copy, static_cast<int>(g_job.preset));
    g_job.due = GetTickCount64() + 1200;
}

// Tracker parts on a vehicle: every police and military car the game made has one (My vehicles uses it for a hint).
int trackerCount(const Vehicle& v) {
    int n = 0;
    for (uint32_t p : partsOf(dll(), v)) n += isTracker(p);
    return n;
}

// A police car to keep (2026-12-19): the game's police build is a police vehicle to it (no fuel, no mod shop, no garage)
// and only a car already in the inventory can be copied into a garage spot. So a normal car of the same model is
// spawned hidden, gets the police car's parts without the six trackers (the police look on the normal car, delivered,
// fuelled and tuned in Neon Tide's and Save Garage's PS5 tests - facts only), takes the police car's place, you sit in
// it, and it is cleaned and registered. The police car is deleted.
void policeToKeeper() {
    if (!g_allowLibrarySpawn) return notify("Police car to keep: enable experimental spawning in Settings first (a normal car is spawned)");
    if (g_job.kind) return notify("Police car to keep: still busy with the last one");
    const Vehicle police = myVehicle();
    if (!police.valid()) return notify("Police car to keep: get into the police car first");
    const Dll d = dll();
    if (!d.get || !d.add) return notify("Police car to keep: needs the ViceHook.dll of 2026-12-13 or newer");
    const std::vector<uint32_t> parts = partsOf(d, police);
    int trackers = 0;
    for (uint32_t p : parts) trackers += isTracker(p);
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(police);
    if (parts.empty()) return notify("Police car to keep: the car's parts could not be read (log)");
    if (!trackers && !policeRowFor(model))
        return notify("Police car to keep: this is no police car - use 'Prepare for the workshop' for a normal car");
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(police, vec(0.f, 0.f, 40.f));
    Vehicle normal{};
    if (!spawnVehicle(model, at, ENTITY::GET_ENTITY_HEADING(police), &normal) || !normal.valid())
        return notify("Police car to keep: the normal car could not be spawned (log)");
    ENTITY::FREEZE_ENTITY_POSITION(normal, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(normal, FALSE);
    ENTITY::SET_ENTITY_COLLISION(normal, FALSE, FALSE, FALSE);
    g_job = {};
    g_job.kind = 3;
    g_job.v = normal;
    g_job.mine = police;
    g_job.parts = parts;
    g_job.name = "police car";
    g_job.due = GetTickCount64() + 1200;  // the game builds the new car's parts over its first frames
    notify("Police car to keep: building a normal car with this car's look...");
}

void finishKeeper(const Dll& d) {
    char b[300];
    const Vehicle normal = g_job.v, police = g_job.mine;
    if (!ENTITY::DOES_ENTITY_EXIST(normal) || !ENTITY::DOES_ENTITY_EXIST(police)) {
        deleteVehicle(normal);
        g_job = {};
        return notify("Police car to keep: a car went away meanwhile - nothing changed");
    }
    const std::vector<uint32_t> had = partsOf(d, normal);
    int asked = 0, taken = 0, trackers = 0;
    for (uint32_t p : g_job.parts) {
        if (isTracker(p)) { ++trackers; continue; }
        if (has(had, p)) continue;
        ++asked;
        if (d.add(normal, p)) ++taken;
    }
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(police, FALSE);
    const float heading = ENTITY::GET_ENTITY_HEADING(police);
    const bool inIt = myVehicle() == police;
    if (inIt) PED::SET_PED_INTO_VEHICLE(me(), normal, -1);  // out of the police car before it goes
    deleteVehicle(police);
    placeAt(normal, pos);
    ENTITY::SET_ENTITY_HEADING(normal, heading);
    ENTITY::SET_ENTITY_COLLISION(normal, TRUE, TRUE, FALSE);
    ENTITY::SET_ENTITY_VISIBLE(normal, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(normal, FALSE);
    untrack(normal);
    noKeyWatch(normal);
    const std::vector<uint32_t> now = partsOf(d, normal);
    int left = 0;
    for (uint32_t p : now) left += isTracker(p);
    snprintf(b, sizeof(b), "ViceMenu: police car to keep: model %016llX, police car %zu parts (%d trackers left out), %d new "
             "for the normal car, %d taken, %zu parts now, tracker parts left %d, you were %s",
             static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(normal)), g_job.parts.size(), trackers, asked, taken,
             now.size(), left, inIt ? "in it" : "outside");
    logLine(b);
    g_job = {};
    if (inIt) moreRegisterVehicle();  // registers the car you sit in (the new one) and adds it to My vehicles
    notify("Police car to keep: done (" + std::to_string(taken) + " police parts on a normal car" +
           (left ? ", " + std::to_string(left) + " tracker part(s) stayed - see the log" : ", no tracker") +
           "). Drive it into a Pay 'n' Spray or mod shop, then into your garage");
}

void prepareForWorkshop() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    untrack(v);
    moreRegisterVehicle();
    const std::vector<uint32_t> now = partsOf(dll(), v);
    int left = 0;
    for (uint32_t p : now) left += isTracker(p);
    char b[220];
    snprintf(b, sizeof(b), "ViceMenu: workshop prep: model %016llX, %zu parts, tracker parts left %d",
             static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(v)), now.size(), left);
    logLine(b);
    notify(left ? "Workshop: " + std::to_string(left) + " tracker part(s) stayed on - the workshop may refuse it (log)"
                : "Workshop: no tracker, not stolen, registered - drive into a Pay 'n' Spray or mod shop now");
}

void tick() {
    if (!g_job.kind || GetTickCount64() < g_job.due) return;
    const Dll d = dll();
    char b[300];
    if (g_job.kind == 1) {
        const Vehicle v = g_job.v;
        int back = 0;
        if (g_job.preset && ENTITY::DOES_ENTITY_EXIST(v)) {
            const std::vector<uint32_t> now = partsOf(d, v);
            for (uint32_t p : g_job.before)
                if (!has(now, p) && keeps(g_job.preset, p) && d.add && d.add(v, p)) ++back;
        }
        if (ENTITY::DOES_ENTITY_EXIST(v)) untrack(v);
        snprintf(b, sizeof(b), "ViceMenu: service version %s: preset 0x%08X, body parts put back %d, trackers off",
                 g_job.name.c_str(), g_job.preset, back);
        logLine(b);
        notify(g_job.name + " is here (no tracker)");
        g_job = {};
        return;
    }
    if (g_job.kind == 3) return finishKeeper(d);
    // kind 2: the copy's parts -> your car
    const std::vector<uint32_t> police = partsOf(d, g_job.v), mine = partsOf(d, g_job.mine);
    deleteVehicle(g_job.v);
    if (police.empty() || !ENTITY::DOES_ENTITY_EXIST(g_job.mine)) {
        g_job = {};
        return notify("Police look: the police parts could not be read (log)");
    }
    int asked = 0, on = 0;
    for (uint32_t p : police) {
        if (isTracker(p) || has(mine, p)) continue;
        ++asked;
        if (d.add(g_job.mine, p)) ++on;
    }
    const std::vector<uint32_t> after = partsOf(d, g_job.mine);
    int fitted = 0;
    for (uint32_t p : police) fitted += !isTracker(p) && !has(mine, p) && has(after, p);
    snprintf(b, sizeof(b), "ViceMenu: police look (%s, preset 0x%08X): %zu police parts, %d new for this car, %d calls "
             "taken, %d on the car now; its kit is unchanged", g_job.name.c_str(), g_job.preset, police.size(), asked, on, fitted);
    logLine(b);
    notify("Police look: " + std::to_string(fitted) + " of " + std::to_string(asked) + " patrol parts on - the car stays a normal "
           "car (kit unchanged): register it, fuel and tune it as usual");
    g_job = {};
}

}  // namespace svc
