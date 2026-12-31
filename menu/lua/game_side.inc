// The game as the Lua mods get it: natives, models, spawning, parts of a car, the clock and the markers on the map. VincoLuaGame in
// platform_pages.inc hands on to these functions what the host asks for (struct Game in luahost.h). The host has checked its numbers.
// Pulled in by forward/L-F.inc, inside the menu's unnamed namespace; tests/luagametest.cpp puts a small stand-in for the menu around it.
// Script thread only.

bool luaMarkerTo(int id, Vector3 at) { return nativeExists(kSetBlipCoords) && vh::invoke<bool>(kSetBlipCoords, id, at); }
bool luaEntityAt(const Entity& who, Vector3* out) {  // false: nobody, or gone
    if (!who.valid() || !ENTITY::DOES_ENTITY_EXIST(who)) return false;
    *out = ENTITY::GET_ENTITY_COORDS(who, FALSE);
    return true;
}

vinco::leftbehind::Tally g_modsHeld;  // what the mods hold still, hide, protect or slow down; the next menu gives it back after a reload

namespace vhlua {

// ---- natives, models, spawning ----------------------------------------------------------------------------------------------------

using lh::NativeEnd;
static_assert(int(NativeEnd::done) == VINCO_CALL_DONE && int(NativeEnd::wrongPlace) == VINCO_CALL_NOT_HERE && int(NativeEnd::missing) == VINCO_CALL_UNKNOWN &&
              int(NativeEnd::cutOff) == VINCO_CALL_CUT_OFF && int(NativeEnd::faulted) == VINCO_CALL_FAULT && int(NativeEnd::tooMany) == VINCO_CALL_BAD_COUNT);

lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) {
    lh::NativeAnswer answer;
    if (!nativeExists(id)) return answer.end = NativeEnd::missing, answer;  // it changes nothing, so nobody below hears of it
    if (!vhsaves::nativeMay(id, cells, count)) return answer.end = NativeEnd::kept, answer;
    vhpeds::otherTask(id, cells, count);
    vhpeds::fleeFromCells(id, cells, count);
    vhpeds::boardsFromCells(id, cells, count);
    if (vhpeds::handsFromCells(id, cells, count)) return answer;  // raised by ped_tasks.inc, which knows how they stay up
    uint64_t result[16] = {};
    answer.end = static_cast<NativeEnd>(vinco::hook->callNative(id, cells, count, result, &answer.fault));
    if (answer.end == NativeEnd::done) std::copy_n(result, std::size(answer.cell), answer.cell);
    if (answer.end == NativeEnd::done && count >= 1 && id == vinco::leftbehind::Tally::kPace) {
        float scale = 1.f;
        std::memcpy(&scale, &cells[0], sizeof scale);
        g_modsHeld.paced(scale);
    }
    if (answer.end == NativeEnd::done && count >= 3 && vinco::leftbehind::Tally::concerns(id))
        g_modsHeld.told(Entity{cells[0], cells[1]}, id, (cells[2] & 0xFFFFFFFFu) != 0,
                        [](const Entity& e) { return e.valid() && (ENTITY::IS_ENTITY_A_PED(e) || ENTITY::IS_ENTITY_A_VEHICLE(e)); },
                        [](const Entity& e) { return ENTITY::DOES_ENTITY_EXIST(e) != FALSE; });
    return answer;
}

lh::Model modelOf(uint64_t key) {
    luaReadModels();
    const auto it = g_luaModelByKey.find(key);
    return it == g_luaModelByKey.end() ? lh::Model{} : lh::Model{key, it->second.first, it->second.second};
}
lh::Model modelNamed(const std::string& name) {  // the whole name, capitals count
    luaReadModels();
    const auto it = g_luaModelByName.find(name);
    return it == g_luaModelByName.end() ? lh::Model{} : lh::Model{it->second.first, name, it->second.second};
}

void madeByMod(const Entity& made) {  // right behind rememberSpawn
    if (!g_spawnChecks.empty() && g_spawnChecks.back().e.a == made.a && g_spawnChecks.back().e.b == made.b) g_spawnChecks.back().byMod = true;
}
// Waits until the thing stands there, up to 300 ticks. What was made stands in the menu's list of spawned things: the player can remove it.
Entity create(uint64_t model, lh::ModelKind kind, Vector3 at, float heading) {
    if (!g_allowLibrarySpawn) return notify("Lua mod spawn refused: SETTINGS > Labs > experimental spawning is OFF"), Entity{};
    Entity made{};
    const auto ask = [&] {
        const BOOL done = kind == lh::VEHICLE ? spawnVehicle(model, at, heading, &made) : kind == lh::PED ? spawnPed(model, at, heading, &made) : spawnObject(model, at, &made);
        return done && made.valid();
    };
    // Now and then the game says "done" and gives nobody (five times in an evening of tests, 2026-12-25), and the next time it does. So it is
    // asked once more, but only after a quick no: what is late may still come, and then two would stand there.
    const ULONGLONG since = GetTickCount64();
    // A model the game does not have takes the whole wait, and the menu stands still that long. Asked for again within half a minute the answer
    // is no at once: a mod that wanted a thousand of them held everything up for minutes (2026-12-26).
    static std::map<uint64_t, ULONGLONG> never;
    if (const auto it = never.find(model); it != never.end()) {
        if (since - it->second < 30000) return {};
        never.erase(it);
    }
    if (!ask()) {
        const ULONGLONG took = GetTickCount64() - since;
        if (took > 10000) never[model] = since + took, logLine(("VINCO: lua: the game did not bring model " + std::to_string(model) + ": not asked for again for half a minute").c_str());
        if (took > 1500) return {};
        made = {};
        if (!ask()) return {};
    }
    rememberSpawn(made, kind == lh::VEHICLE ? "vehicle" : kind == lh::PED ? "ped" : "object", model);
    madeByMod(made);
    return made;
}

// A thing without waiting (vh.ask_object): the menu goes on, and the hook answers when the model is there. VINCOHook gives up by itself.
struct AskedThing { uint32_t ticket; uint64_t model; bool forgotten; };
std::vector<AskedThing> g_askedThings;
uint32_t askObject(uint64_t model, Vector3 at, std::string* why) {
    if (!g_allowLibrarySpawn) return *why = "off", 0u;
    const uint32_t ticket = spawnObjectStart(model, at);
    if (!ticket) return *why = "no", 0u;
    g_askedThings.push_back({ticket, model, false});
    return ticket;
}
int askedObject(uint32_t ticket, Entity* out) {  // 1 under way, 2 there, 3 no
    const auto it = std::find_if(g_askedThings.begin(), g_askedThings.end(), [ticket](const AskedThing& a) { return a.ticket == ticket; });
    if (it == g_askedThings.end()) return 3;
    const int state = asyncState(ticket, out);
    if (state == 1) return 1;
    const uint64_t model = it->model;
    g_askedThings.erase(it);
    if (state != 2 || !out->valid()) return 3;
    rememberSpawn(*out, "object", model);
    return madeByMod(*out), 2;
}
void forgetObject(uint32_t ticket) {
    for (AskedThing& a : g_askedThings) if (a.ticket == ticket) a.forgotten = true;
}
void tickAskedThings() {  // what a mod asked for and did not wait for: it goes as soon as it comes
    for (size_t i = g_askedThings.size(); i-- > 0;) {
        if (!g_askedThings[i].forgotten) continue;
        Entity late{};
        const int state = asyncState(g_askedThings[i].ticket, &late);
        if (state == 1) continue;
        if (state == 2 && late.valid()) removeEntity(late);
        g_askedThings.erase(g_askedThings.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

// ---- parts of a car ---------------------------------------------------------------------------------------------------------------

constexpr size_t kPartsMost = 4096;
lh::FittedParts partsOn(const Entity& car) {
    lh::FittedParts parts;
    if (!car.valid() || !vinco::has(&VincoHook::vehicleParts)) return parts;
    parts.ids.resize(kPartsMost);
    const int count = getVehicleParts(car, parts.ids.data(), static_cast<int>(kPartsMost));
    parts.complete = count >= 0;
    parts.ids.resize(std::min(static_cast<size_t>(std::max(count, 0)), kPartsMost));
    return parts;
}

constexpr uint64_t kPutPartOn = 0xF8D9720AB9633C40ull;  // (vehicle, id); it tells nothing
bool setPart(const Entity& car, uint32_t id, bool on) {
    if (!car.valid()) return false;
    if (!on) return vinco::has(&VincoHook::dropVehiclePart) && removeVehiclePart(car, id);
    if (boostItem(id) && boostCrashModel(car)) return false;  // the game crashes when such a car uses it
    if (vinco::has(&VincoHook::addVehiclePart) && addVehiclePart(car, id)) return true;
    // The hook said no: it can read the list, so this car does not take the part. It cannot: then the game itself is asked.
    uint32_t any = 0;
    if (vinco::has(&VincoHook::vehicleParts) && getVehicleParts(car, &any, 1) >= 0) return false;
    if (!nativeExists(kPutPartOn) || !ENTITY::IS_ENTITY_A_VEHICLE(car)) return false;
    vh::invoke<void>(kPutPartOn, car, id);
    return vinco::lastCall == VINCO_CALL_DONE;
}

// ---- the run and the clock --------------------------------------------------------------------------------------------------------

uint64_t runNumber() {  // the same until the game ends, whatever is loaded again
    FILETIME made{}, ended{}, kernel{}, user{};
    const uint64_t number = GetCurrentProcessId();
    if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return number;
    return (static_cast<uint64_t>(made.dwHighDateTime) << 32 | made.dwLowDateTime) ^ number;
}
uint64_t ticks() { return (g_luaStillAt ? g_luaStillAt : GetTickCount64()) - g_luaStillMs; }  // while it stands: the moment it stopped

// ---- markers on the map (g_luaMarkers) --------------------------------------------------------------------------------------------
// All of them say false for a number that is not in the list, and when the game has no such native.

constexpr uint32_t kWaypointStyle = 0x85C4987Bu;  // blip_style_waypoint
constexpr uint64_t kBlipIcon = 0xF812ADA38B08B2CDull, kBlipSize = 0x84D05DA82C78BBE9ull, kBlipColourOn = 0x40E921D099D2C9B5ull,
                   kBlipColourOff = 0xC2873E904FA62842ull;

LuaMarker* markerOf(int id) {
    const auto it = std::find_if(g_luaMarkers.begin(), g_luaMarkers.end(), [id](const LuaMarker& m) { return m.id == id; });
    return it == g_luaMarkers.end() ? nullptr : &*it;
}
template <class... Cells> bool blipSays(uint64_t native, Cells... cells) { return nativeExists(native) && vh::invoke<bool>(native, cells...); }
template <class... Cells> bool blipTold(uint64_t native, Cells... cells) {  // for those that answer nothing
    if (!nativeExists(native)) return false;
    vh::invoke<void>(native, cells...);
    return vinco::lastCall == VINCO_CALL_DONE;
}

int markerMake(Vector3 at, uint32_t style, const Entity& follow) {
    if (follow.valid() && !luaEntityAt(follow, &at)) return 0;
    if (!style) style = kWaypointStyle;
    const bool own = style == lh::kOwnMarker;
    if (own) style = 0x1857A152u;  // blip_style_objective
    const int id = markerCallAdd(style, at);
    if (!id) {
        static std::set<uint32_t> told;
        if (told.size() < 32 && told.insert(style).second) {
            char b[80];
            snprintf(b, sizeof(b), "VINCO: lua: the game made no marker of the style %08X", style);
            logLine(b);
        }
        return 0;
    }
    if (LuaMarker* const old = markerOf(id)) *old = {id, follow, 0, at, 0, own};  // the game took that one away and gives its number again
    else g_luaMarkers.push_back({id, follow, 0, at, 0, own});
    return id;
}
bool markerTo(int id, Vector3 at) {
    LuaMarker* const marker = markerOf(id);
    if (!marker) return false;
    marker->on = {}, marker->at = at;  // from now on it stands
    return luaMarkerTo(id, at);
}
bool markerGone(int id) {
    LuaMarker* const marker = markerOf(id);
    if (!marker) return false;
    g_luaMarkers.erase(g_luaMarkers.begin() + (marker - g_luaMarkers.data()));
    return markerCallRemove(id);
}
bool markerLook(int id, lh::Game::Look what, uint32_t hash) {
    LuaMarker* const marker = markerOf(id);
    if (!marker) return false;
    switch (what) {
        case lh::Game::Look::label: return hash && blipTold(kBlipLabel, id, hash);
        case lh::Game::Look::icon: return hash && blipTold(kBlipIcon, id, hash, 1) && (marker->icon = hash) != 0;
        case lh::Game::Look::colour: break;
    }
    if (!nativeExists(kBlipColourOn) || !nativeExists(kBlipColourOff)) return false;
    if (marker->modifier) vh::invoke<bool>(kBlipColourOff, id, std::exchange(marker->modifier, 0u));  // else both would stay on it
    if (!hash) return true;
    if (!vh::invoke<bool>(kBlipColourOn, id, hash)) return false;
    marker->modifier = hash;
    return true;
}
bool markerSize(int id, float size) { return markerOf(id) && size > 0.f && size <= 10.f && blipSays(kBlipSize, id, size); }

// ---- guides -----------------------------------------------------------------------------------------------------------------------

// vh.guide: the steps as the menu's own GUIDE button plays them, with the keys of the mod in FOLDER.
bool guide(const std::string& folder, const std::string& title, std::vector<std::string> steps) {
    if (steps.empty()) return false;
    for (std::string& step : steps) step = vhmodlib::pathNow(std::move(step));
    vhguide::play(title, steps, folder);
    return true;
}

// ---- VINCO_LuaMods.ini ------------------------------------------------------------------------------------------------------------

// Lines "folder=on" and "folder=off". A folder's name may hold blanks and "=": the last one counts, and only the end of a line is trimmed.
std::map<std::string, bool> modChoices(const std::string& text) {
    std::map<std::string, bool> choices;
    for (std::string line : vhmods::lines(text)) {
        line.erase(line.find_last_not_of(" \t\r") + 1);
        const size_t equals = line.rfind('=');
        if (line.empty() || line[0] == '#' || !equals || equals == std::string::npos) continue;
        choices[line.substr(0, equals)] = line.compare(equals + 1, std::string::npos, "on") == 0;
    }
    return choices;
}

}  // namespace vhlua
