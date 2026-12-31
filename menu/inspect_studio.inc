// Model inspector (2026-12-21, rebuilt 2026-12-22): every library of the menu on one screen, with ONE panel that says
// what is known about a model. Included by vehicle_studio.inc (it shares the menu's studio hooks).
//
//   WALL    the main view: kinds and filters on the left, the library as a wall of pictures in the middle, the
//           Inspect panel on the right. Models without a picture get a drawn sign of their kind.
//   LIST    the same library as a list, the chosen model large in the middle, the same Inspect panel on the right.
//   LIVE    [Lab] people, animals and props: the model is put into the world six metres in front of you, frozen, and
//           a script camera circles it (mouse or arrow keys turn and lift, wheel or Z / X distance). One model at a
//           time; it is removed when you pick another one, leave the screen or close the menu. LIVE needs Labs and
//           the spawning switch of Settings, because it uses the libraries' spawn path. It opens over the wall in the
//           list's arrangement (the middle stays open for the game) and leads back to where you came from.
//   3D      vehicles and weapons: the model of VincoStudio.dll where its index has one. Hold the left mouse button on
//           it and drag, the wheel zooms. Without the module the catalogue picture stays, and the panel says so.
//
// Actions: NAME IT (the libraries' name dialog), SPAWN (the libraries' spawn, the model stays in the world), SHOW THE
// KEY, weapons GIVE IT TO ME, vehicles TAKE IT TO THE VEHICLE WORKSHOP (spawn and get in, then the workshop studio),
// people BECOME THIS PERSON (the body change of Labs, asked twice). The player's own models stay locked.
//
// Cost: titles, pictures and the search text of a kind are read once when the kind is opened (readKind), never per
// frame. The wall asks for at most two new atlas pages a frame and only once a page of the wall has rested, so
// turning pages quickly decodes nothing.
// Untested in game on the day it was written.
}  // namespace
#include "shape_core.h"
namespace {
namespace vstudio { void goTo(int studio); }  // vehicle_studio.inc: 0 is the vehicle workshop
namespace istudio {
using vhhub::Rect;
constexpr int kKinds = 5;
enum { PEOPLE, ANIMALS, PROPS, VEHICLES, WEAPONS };
constexpr const char* kKindName[kKinds] = {"People", "Animals", "Props", "Vehicles", "Weapons"};
constexpr const char* kAtlasType[kKinds] = {"ped", "animal", "object", "vehicle", "weapon"};
constexpr float kKindDist[kKinds] = {3.9f, 4.5f, 6.f, 6.f, 6.f};

using WRow = LibraryWeapon;  // the weapons of the library, with the type their pictures and models go by
const std::vector<WRow>& weaponRows() { return libraryWeapons(); }

// ---------------------------------------------------------------------------------------------------- state
enum { V_WALL, V_LIST };
enum { F_ALL, F_NONAME, F_MINE, F_PICTURE, F_TODAY, kShows };
constexpr const char* kShowName[kShows] = {"All", "No name yet", "Named by me", "With picture", "Seen today"};
enum { S_PICTURES, S_NAME, S_SEEN, kSorts };  // S_SEEN: most seen first; weapons: the order of the give list (by group)
enum { N_DICT, N_MINE, N_NONE };              // where the shown name comes from

bool g_open = false, g_live = false, g_camOn = false;
bool g_3d = true;              // Vehicles and Weapons: the 3D model instead of the picture
int g_view = V_WALL, g_kind = PEOPLE, g_show = F_ALL, g_sort = S_PICTURES, g_size = 1;
int g_sel = 0, g_scroll = 0;   // the chosen model in g_items; the first row of the list view
int g_paint = 0;               // vs3d::kPaints
vs3d::Orbit g_orbit;
Rect g_r3{};                   // where the 3D picture was drawn last
std::string g_status;

// One model of the open kind, ready to be drawn.
struct Cell {
    int rec = 0;               // index into the kind's records, for weapons into weaponRows()
    uint64_t key = 0;
    std::string title, sub, find;
    int page = -1, tile = -1;  // its picture in the atlas
    int icon = 0;
    uint8_t name = N_DICT;
    bool today = false, you = false;
    uint64_t seen = 0;
};
std::vector<Cell> g_cells;     // the whole kind
std::vector<int> g_items;      // what is shown: indices into g_cells, in order
int g_count[kKinds] = {};      // models per kind
int g_showCount[kShows] = {};  // models of the open kind per filter
int g_builtKind = -1;
size_t g_builtCount = 0;
uint64_t g_built = 0;          // counts every rebuild: what was read from the cells is stale after one
bool g_dialogWas = false;
ULONGLONG g_selSince = 0, g_restSince = 0;

bool weapons() { return g_kind == WEAPONS; }
bool flat() { return g_kind >= VEHICLES; }  // no LIVE: picture or 3D
int pageOf(int kind) { return kind == PEOPLE ? NPC_LIBRARY_P : kind == ANIMALS ? ANIMAL_LIBRARY_P : kind == VEHICLES ? VEHICLE_HANGAR_P : PROP_LIBRARY_P; }
std::vector<vhcatalog::ModelRecord>& records() { return libraryRecords(pageOf(g_kind)); }
bool isOpen() { return g_open; }

// The search field: typed in onKey (searchKey), read here.
std::atomic<bool> g_searchOn{false};
std::atomic<uint32_t> g_searchStamp{0};
std::mutex g_searchLock;
std::string g_searchText;
uint32_t g_searchDone = 0;
std::string searchText() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    return g_searchText;
}
void searchClear() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    if (!g_searchText.empty()) g_searchText.clear(), ++g_searchStamp;
}
bool searchKey(DWORD vk, BYTE scanCode) {
    if (!g_searchOn.load() || vk == VK_F4) return false;
    std::lock_guard<std::mutex> lock(g_searchLock);
    std::string& text = g_searchText;
    if (vk == VK_RETURN) { g_searchOn = false; return true; }
    if (vk == VK_ESCAPE) { text.clear(); g_searchOn = false; ++g_searchStamp; return true; }
    if (vk == VK_BACK) { if (!text.empty()) popUtf8(text), ++g_searchStamp; return true; }
    const std::string typed = typedUtf8(vk, scanCode);
    if (const std::string marked = vhmenukeys::typedLetter(weapons() ? std::string_view(typed) : vhmenukeys::latin(typed)); !marked.empty()) {  // weapons have the game's words
        if (text.size() + marked.size() <= 40) text += marked, ++g_searchStamp;
        return true;
    }
    char c = 0;
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) c = static_cast<char>(std::tolower(static_cast<int>(vk)));
    else if (vk == VK_SPACE || vk == VK_OEM_MINUS) c = ' ';  // names are searched word by word, "_" and "-" count as spaces
    if (!c) return false;
    if (text.size() < 40) text.push_back(c), ++g_searchStamp;
    return true;
}

// ---------------------------------------------------------------------------------------------------- the library, read once
enum { I_PERSON, I_PAW, I_CUBE, I_CRATE, I_CHAIR, I_LAMP, I_SIGN, I_CONE, I_PLANT, I_DOOR, I_SCREEN, I_TOOL, I_BALL,
       I_CAR, I_BIKE, I_BOAT, I_PLANE, I_PISTOL, I_RIFLE, I_KNIFE, I_GRENADE };
int iconOf(const vhcatalog::ModelRecord& r) {
    if (g_kind == PEOPLE) return I_PERSON;
    if (g_kind == ANIMALS) return I_PAW;
    if (g_kind == VEHICLES) {
        const std::string family = catFamilyLabel(0, catFamilyOf(VEHICLE_HANGAR_P, r));
        return family == "Bikes" ? I_BIKE : family == "Air" ? I_PLANE : family == "Water" ? I_BOAT : I_CAR;
    }
    if (r.model_name.rfind("veg_", 0) == 0) return I_PLANT;
    static const std::pair<const char*, int> kBy[] = {
        {"furniture", I_CHAIR}, {"lighting", I_LAMP}, {"signs", I_SIGN}, {"storage", I_CRATE}, {"roadside", I_CONE}, {"garden", I_PLANT},
        {"doors", I_DOOR}, {"electronics", I_SCREEN}, {"tools", I_TOOL}, {"recreational", I_BALL}, {"vehiclesstatic", I_CAR}};
    const std::string top = r.model_class.substr(0, r.model_class.find('-'));
    for (const auto& [token, icon] : kBy)
        if (top == token) return icon;
    return I_CUBE;
}
int iconOfWeapon(uint32_t item) {
    const vinco::arms::Weapon* const w = vinco::arms::find(item);
    if (!w) return I_RIFLE;  // of a newer version of the game
    using vinco::arms::Shelf;
    switch (w->shelf) {
    case Shelf::pistols: case Shelf::revolvers: return I_PISTOL;
    case Shelf::melee: return I_KNIFE;
    case Shelf::explosives: return I_GRENADE;
    case Shelf::sports: return I_BALL;
    case Shelf::tools: case Shelf::signals: return I_TOOL;
    default: return I_RIFLE;
    }
}
std::string shortKey(const std::string& key) {  // 0x30C3E1D2A4B57391 -> 0x30C3...7391
    return key.size() < 14 ? key : key.substr(0, 6) + "\xE2\x80\xA6" + key.substr(key.size() - 4);
}
// "prop_am_barrier_hut_02a" -> "Barrier hut 02a": the game's name in words (the panel shows it as it is).
using vhshown::propTitle;
std::string subOf(int page, const vhcatalog::ModelRecord& r) {
    std::string s = catSubline(page, r);
    static const std::string kOne = " 1 seats";  // the catalogue counts them all the same way
    if (s.size() > kOne.size() && s.compare(s.size() - kOne.size(), kOne.size(), kOne) == 0) s.pop_back();
    return s;
}
std::string classOf(int page, const vhcatalog::ModelRecord& r) {  // without what the traits say already
    return page == VEHICLE_HANGAR_P ? catChipLabel(page, catChipKey(page, r)) : page == PROP_LIBRARY_P ? catSubline(page, r) : catFamilyLabel(catSlot(page), catFamilyOf(page, r));
}
std::string words(std::string s) {  // for the search: lower case, "_" and "-" as spaces
    std::replace_if(s.begin(), s.end(), [](char c) { return c == '_' || c == '-'; }, ' ');
    return textcore::lowerLetters(s);
}
// The local midnight as the catalogue writes times (UTC), so that a day is the player's day.
std::string midnightUtc() {
    SYSTEMTIME local{}, utc{};
    GetLocalTime(&local);
    local.wHour = local.wMinute = local.wSecond = local.wMilliseconds = 0;
    if (!TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc)) return "9";
    char b[32];
    snprintf(b, sizeof(b), "%04u-%02u-%02uT%02u:%02u:%02u.000Z", utc.wYear, utc.wMonth, utc.wDay, utc.wHour, utc.wMinute, utc.wSecond);
    return b;
}
// The dictionary's props are entered without a sighting (once, first = last seen): that is no "seen today".
bool onlyEntered(const vhcatalog::ModelRecord& r) {
    return r.entity_type == "object" && r.observations == 1 && r.first_seen_utc == r.last_seen_utc;
}
void countKinds() {
    for (int k = 0; k < WEAPONS; ++k) {
        g_count[k] = 0;
        for (const auto& r : libraryRecords(pageOf(k))) g_count[k] += r.model_id_kind == "spawn_key64" ? 1 : 0;
    }
    g_count[WEAPONS] = static_cast<int>(weaponRows().size());
}
void readKind() {
    g_cells.clear();
    std::fill(std::begin(g_showCount), std::end(g_showCount), 0);
    char hex[24];
    if (weapons()) {
        const auto& rows = weaponRows();
        g_cells.resize(rows.size());
        for (size_t i = 0; i < rows.size(); ++i) {
            Cell& c = g_cells[i];
            c.rec = static_cast<int>(i), c.key = rows[i].item, c.title = rows[i].name, c.sub = rows[i].group;
            c.icon = iconOfWeapon(rows[i].item);
            snprintf(hex, sizeof(hex), "0x%08X", rows[i].item);
            c.find = textcore::searchable(words(c.title + " " + c.sub + " " + hex));
            if (rows[i].type) {
                c.find += " " + words(std::string("weapon_") + vhweapons::typeWords(rows[i].item));
                snprintf(hex, sizeof(hex), "0x%08X", rows[i].type);
                vhthumbs::TileRef ref;
                if (g_thumbIndex.Find("weapon", "native_hash32", hex, ref)) c.page = ref.page, c.tile = ref.tile;
            }
        }
        g_builtCount = rows.size();
    } else {
        const int page = pageOf(g_kind);
        const auto& rec = records();
        const std::string midnight = midnightUtc();
        g_cells.reserve(rec.size());
        for (size_t i = 0; i < rec.size(); ++i) {
            const auto& r = rec[i];
            if (r.model_id_kind != "spawn_key64") continue;
            Cell c;
            c.rec = static_cast<int>(i);
            c.key = parseModelKey(r.model_hash);
            c.name = static_cast<uint8_t>(!r.user_name.empty() ? N_MINE : catUnresolved(r) ? N_NONE : N_DICT);
            c.title = c.name == N_NONE ? shortKey(r.model_hash) : c.name == N_DICT && g_kind == PROPS ? propTitle(r.model_name) : catTitle(page, r);
            c.sub = c.name == N_NONE ? "No name yet" : subOf(page, r);
            // also by its class and by the facts a scan read, as the library pages search and as the panel shows them
            c.find = textcore::searchable(words(c.title + " " + r.model_name + " " + r.user_name + " " + r.model_hash + " " + c.sub + " " + r.model_class + " " + r.traits));
            c.icon = iconOf(r);
            c.you = isPlayerModel(page, r);
            c.seen = static_cast<uint64_t>(r.observations);
            c.today = r.last_seen_utc >= midnight && !onlyEntered(r);
            vhthumbs::TileRef ref;
            if (g_thumbIndex.Find(r.entity_type, r.model_id_kind, r.model_hash, ref)) c.page = ref.page, c.tile = ref.tile;
            g_cells.push_back(std::move(c));
        }
        g_builtCount = rec.size();
    }
    for (const Cell& c : g_cells) {
        ++g_showCount[F_ALL];
        g_showCount[F_NONAME] += c.name == N_NONE, g_showCount[F_MINE] += c.name == N_MINE;
        g_showCount[F_PICTURE] += c.page >= 0, g_showCount[F_TODAY] += c.today;
    }
    g_count[g_kind] = g_showCount[F_ALL];
    g_builtKind = g_kind;
    ++g_built;
}
bool shows(const Cell& c) {
    return g_show == F_NONAME ? c.name == N_NONE : g_show == F_MINE ? c.name == N_MINE : g_show == F_PICTURE ? c.page >= 0 : g_show == F_TODAY ? c.today : true;
}
const Cell* selected() {
    if (g_items.empty()) return nullptr;
    return &g_cells[static_cast<size_t>(g_items[static_cast<size_t>(std::clamp(g_sel, 0, static_cast<int>(g_items.size()) - 1))])];
}
// Where the model of a cell stands in the library's list as it is now. The list is read anew when a library opens and after a name was
// given, and the wall follows at its next draw: until then a kept place may hold another model (gridpick::placeNow). -1: it is gone.
int recOf(const Cell& c) {
    const auto& rec = records();
    return gridpick::placeNow(rec.size(), c.rec, [&](size_t i) { return rec[i].model_id_kind == "spawn_key64" && parseModelKey(rec[i].model_hash) == c.key; });
}
// The catalogue record of the chosen model; null for weapons and while a new snapshot is not read yet.
const vhcatalog::ModelRecord* record() {
    const Cell* c = weapons() ? nullptr : selected();
    const int at = c ? recOf(*c) : -1;
    return at >= 0 ? &records()[static_cast<size_t>(at)] : nullptr;
}
const WRow* selWeapon() {
    const Cell* c = weapons() ? selected() : nullptr;
    if (!c) return nullptr;
    const auto& rows = weaponRows();  // it may be a newer list than the wall's: by the key
    const auto at = std::find_if(rows.begin(), rows.end(), [c](const WRow& w) { return w.item == c->key; });
    return at == rows.end() ? nullptr : &*at;
}
// What is shown and in which order. The chosen model stays chosen where it is still listed.
void arrange(uint64_t keep) {
    std::vector<std::string> need;
    std::string w;
    for (const char c : words(searchText()) + " ") {
        if (c != ' ') { w += c; continue; }
        if (!w.empty()) need.push_back(w);
        w.clear();
    }
    g_items.clear();
    for (size_t i = 0; i < g_cells.size(); ++i) {
        const Cell& c = g_cells[i];
        if (shows(c) && std::all_of(need.begin(), need.end(), [&](const std::string& n) { return c.find.find(n) != std::string::npos; }))
            g_items.push_back(static_cast<int>(i));
    }
    // Pictures first keeps the order of the atlas, which goes by the game's names: similar models stand together, and a
    // page of the wall needs two or three atlas pages instead of twenty.
    const auto before = [](const Cell& a, const Cell& b) {
        if (g_sort == S_SEEN) return !weapons() && a.seen != b.seen ? a.seen > b.seen : a.rec < b.rec;
        if (g_sort == S_PICTURES) {
            if ((a.page >= 0) != (b.page >= 0)) return a.page >= 0;
            if (a.page >= 0) return a.page != b.page ? a.page < b.page : a.tile < b.tile;
        }
        if ((a.name == N_NONE) != (b.name == N_NONE)) return a.name != N_NONE;
        const int order = _stricmp(a.title.c_str(), b.title.c_str());
        return order ? order < 0 : a.rec < b.rec;
    };
    std::stable_sort(g_items.begin(), g_items.end(), [&](int a, int b) { return before(g_cells[static_cast<size_t>(a)], g_cells[static_cast<size_t>(b)]); });
    g_sel = g_scroll = 0;
    if (keep)
        for (size_t i = 0; i < g_items.size(); ++i)
            if (g_cells[static_cast<size_t>(g_items[i])].key == keep) { g_sel = static_cast<int>(i); break; }
    g_selSince = g_restSince = GetTickCount64();
    ++g_built;
}
uint64_t selKey() { const Cell* c = selected(); return c ? c->key : 0; }
void ensureBuilt() {
    const bool closed = g_dialogWas && !g_nameDialog.open;  // a name was given or taken: titles and counts change
    g_dialogWas = g_nameDialog.open;
    const uint32_t typed = g_searchStamp.load();
    if (g_builtKind != g_kind || closed || g_builtCount != (weapons() ? weaponRows().size() : records().size())) {
        const uint64_t keep = g_builtKind == g_kind ? selKey() : 0;
        readKind();
        g_searchDone = typed;
        arrange(keep);
    } else if (typed != g_searchDone) {
        g_searchDone = typed;
        arrange(selKey());
    }
}
struct Grid { int cols, rows; };
Grid grid() { return g_size == 0 ? Grid{8, 7} : g_size == 2 ? Grid{4, 4} : Grid{6, 5}; }
int perPage() { return grid().cols * grid().rows; }
void select(int i) {
    const int n = static_cast<int>(g_items.size());
    if (!n) return;
    i = std::clamp(i, 0, n - 1);
    if (i == g_sel) return;
    const ULONGLONG now = GetTickCount64();
    if (i / perPage() != g_sel / perPage()) g_restSince = now;
    g_selSince = now;
    g_sel = i;
}
void showOnly(int filter) {
    if (weapons() && filter != F_PICTURE) filter = F_ALL;  // every weapon has a name, and nobody logs weapons
    if (filter == g_show) return;
    const uint64_t keep = selKey();
    g_show = filter;
    arrange(keep);
}

// ---------------------------------------------------------------------------------------------------- the model on show
int g_cam = -1;
float g_turn = 0.f, g_dist = 3.4f, g_height = 0.5f, g_lift = 0.f;  // g_lift: the point looked at, above the model's middle
bool g_head = false;
Vector3 g_spot{};              // where the shown model stands
float g_spotHeading = 0.f;     // radians, as the game gives and takes headings; g_turn is degrees
Entity g_ent{};                // the model on show
uint64_t g_entKey = 0, g_failedKey = 0;
struct Pending { uint32_t ticket = 0; uint64_t key = 0; ULONGLONG since = 0; } g_pending;
constexpr const char* kOnShow = "On show. Drag or arrow keys turn and lift, wheel or Z / X distance.";

// Nothing is on show afterwards, also when it had gone by itself.
void removeShown() {
    removeEntity(g_ent);
    g_ent = {}, g_entKey = 0;
}
// Where it stands (2026-12-22: people, dogs and tables hung a metre over the ground, because they were made at the height of
// your middle, which lifts a person by another metre, and were held there at once). A person or animal is let down and held
// when it stands; a thing is set down by the size of its model.
float g_floor = NAN;           // the ground at g_spot
ULONGLONG g_fallSince = 0;     // a person or animal is on its way down
float g_middle = 0.f;          // the middle of a thing over its own origin
void frameWhole(bool head);
void setDown(const Entity& e, uint64_t key, bool ped) {
    g_fallSince = 0, g_middle = 0.f;
    if (ped && std::isfinite(g_floor)) {
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, vec(g_spot.x, g_spot.y, g_floor + 1.05f), FALSE, FALSE, FALSE, 0.f);
        ENTITY::SET_ENTITY_HEADING(e, g_spotHeading);
        g_fallSince = GetTickCount64();
        return;
    }
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    if (ped) return;
    alignas(16) float lo[4] = {}, hi[4] = {};
    vh::invoke<void>(0x2FAB58182347222Aull, key, lo, hi);  // GET_MODEL_DIMENSIONS, as phone.inc reads it
    float reach = 0.f;
    for (int k = 0; k < 3; ++k) {
        const float size = hi[k] - lo[k];
        if (!std::isfinite(size) || size <= 0.f || size > 40.f) return;
        reach = std::max(reach, size);
    }
    g_middle = (lo[2] + hi[2]) / 2.f;
    if (std::isfinite(g_floor)) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, vec(g_spot.x, g_spot.y, g_floor - lo[2] + 0.01f), FALSE, FALSE, FALSE, 0.f);
    if (g_dist == kKindDist[PROPS]) g_dist = std::clamp(reach * 2.4f, 1.1f, 30.f);  // the whole of it, unless you chose a distance
}
void tickDown() {
    if (!g_fallSince) return;
    if (!g_ent.valid() || !ENTITY::DOES_ENTITY_EXIST(g_ent)) { g_fallSince = 0; return; }
    const ULONGLONG t = GetTickCount64() - g_fallSince;
    if (t < 350 || (t < 2000 && ENTITY::IS_ENTITY_IN_AIR(g_ent))) return;
    g_fallSince = 0;
    ENTITY::FREEZE_ENTITY_POSITION(g_ent, TRUE);
}
void stage(const Entity& e, uint64_t key, bool ped) {
    g_ent = e;
    g_entKey = key;
    g_fallSince = 0;
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    if (!ENTITY::IS_ENTITY_VISIBLE(e)) ENTITY::SET_ENTITY_VISIBLE(e, TRUE);
    ENTITY::SET_ENTITY_INVINCIBLE(e, TRUE);
    if (ped) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, TRUE);  // it stands still and does not flee or fight
    setDown(e, key, ped);
}
// A person or animal asked for earlier arrives, fails or never loads. Runs also after the screen was left, so that
// a late arrival is still removed.
// VINCOHook ends each of its tickets by itself after 20 s (hook/tasks.h, kGiveUpAfter) and says "failed" from then on. A ticket that is let
// go here while the hook still says "under way" may be answered one tick later with somebody nobody takes away again: so the answer of the
// hook is waited for, and the limit here is longer than the hook's. It only ends the wait for a hook that does not answer at all.
constexpr ULONGLONG kTicketWaits = 30000;  // ms
constexpr ULONGLONG kNeverLoaded = 19500;  // ms; a "failed" after so long is the hook's own limit: the model never loaded
void tickPending() {
    if (!g_pending.ticket) return;
    Ped made{};
    const int state = spawnPersonState(g_pending.ticket, &made);
    const ULONGLONG waited = GetTickCount64() - g_pending.since;
    if (state == 1 && waited <= kTicketWaits) return;
    const bool late = waited >= kNeverLoaded;
    const uint64_t key = g_pending.key;
    g_pending = {};
    const bool ok = state == 2 && made.valid();
    const bool wanted = g_open && g_live && g_camOn && !flat() && selKey() == key;
    if (ok && wanted) { removeShown(); stage(made, key, true); g_status = kOnShow; return; }
    if (ok) { Entity old = g_ent; uint64_t oldKey = g_entKey; g_ent = made; removeShown(); g_ent = old; g_entKey = oldKey; return; }
    g_failedKey = key;
    if (wanted) g_status = late ? "The game did not load this model within 20 s." : "The game refused this model (see the VINCOHook log).";
}
// Puts the chosen model on show once the choice has rested for 0.4 s (no spawn for every row scrolled past).
void tickShow() {
    if (g_builtKind != g_kind) return;  // the list is still the one of the kind before: an animal asked for as a prop crashed the game
    const Cell* c = selected();
    if (!c || g_pending.ticket) return;
    const uint64_t key = c->key;
    if (!key || key == g_entKey || key == g_failedKey || GetTickCount64() - g_selSince < 400) return;
    removeShown();
    {
        char b[96];
        snprintf(b, sizeof(b), "VINCO: model inspector: asks for kind %d model %016llX", g_kind, static_cast<unsigned long long>(key));
        logLine(b);  // before the game gets it: a crash names the model
    }
    if (c->you) { g_failedKey = key; g_status = "This is your own character's model: it is not put into the world."; return; }
    if (g_kind == PROPS) {
        Object made{};
        if (spawnObject(key, g_spot, &made) && made.valid()) { stage(made, key, false); g_status = kOnShow; }
        else { g_failedKey = key; g_status = "The game did not load this model as a prop (fixed map and building parts cannot be shown)."; }
        return;
    }
    if (const uint32_t ticket = spawnPersonSoon(key, g_spot, g_spotHeading)) {
        g_pending = {ticket, key, GetTickCount64()};
        g_status = "Asked the game for the model ...";
        return;
    }
    Ped made{};  // no ticket: the waiting call
    if (spawnPed(key, g_spot, g_spotHeading, &made) && made.valid()) { stage(made, key, true); g_status = kOnShow; }
    else { g_failedKey = key; g_status = "The game refused this model (see the VINCOHook log)."; }
}

// ---------------------------------------------------------------------------------------------------- live camera
void frameWhole(bool head) {  // the two views of LIVE; Head is for people only
    g_head = head && g_kind == PEOPLE;
    g_dist = g_head ? 1.15f : kKindDist[g_kind];
    g_height = g_head ? 0.68f : 0.5f;
    g_lift = g_head ? 0.62f : 0.f;
}
void camStop() {
    if (!g_camOn) return;
    releaseCam(g_cam);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    g_camOn = false;
    removeShown();
    logLine("VINCO: model inspector: live view off");
}
bool camStart() {
    if (g_camOn) return true;
    const Ped p = me();
    if (!g_labsEnabled) { g_status = "Live view is a Lab: switch Labs on in Settings."; return false; }
    if (!g_allowLibrarySpawn) { g_status = "Live view puts the model into the world: switch spawning on in Settings first."; return false; }
    if (g_camMode != CAM_OFF) { g_status = "Live view: switch Freecam off first."; return false; }
    if (!p.valid() || myVehicle().valid()) { g_status = "Live view: get out of the vehicle first."; return false; }
    fovRelease();
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) { g_status = "Live view: the game gave no camera. Pictures stay."; return false; }
    g_spot = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0.f, 6.f, 0.f));
    g_spotHeading = std::fmod(ENTITY::GET_ENTITY_HEADING(p) + 3.14159265f, 6.2831853f);  // it looks back at you
    g_floor = NAN;
    if (float z = 0.f; groundUnder(vec(g_spot.x, g_spot.y, g_spot.z + 0.4f), &z) && g_spot.z - z < 4.f) g_floor = z;
    g_turn = 0.f;
    frameWhole(false);
    g_failedKey = 0;
    g_selSince = 0;
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camOn = true;
    logLine("VINCO: model inspector: live view on");
    return true;
}
void camAim() {
    Vector3 c = g_spot;
    if (g_ent.valid() && ENTITY::DOES_ENTITY_EXIST(g_ent)) c = ENTITY::GET_ENTITY_COORDS(g_ent, FALSE), c.z += g_middle;
    const float yaw = g_spotHeading + g_turn * 0.0174533f;
    CAM::SET_CAM_COORD(g_cam, vec(c.x - std::sin(yaw) * g_dist, c.y + std::cos(yaw) * g_dist, c.z + g_height), FALSE);
    CAM::POINT_CAM_AT_COORD(g_cam, vec(c.x, c.y, c.z + g_lift));
    CAM::SET_CAM_FOV(g_cam, 36.f);
}

// ---------------------------------------------------------------------------------------------------- become, workshop
// BECOME THIS PERSON uses the body change of Labs (becomeModel). Its own spawn waits for the game, up to 15 s for a
// model that never loads; so the model is asked for without waiting first, and the change runs once it is there.
struct Become { uint64_t key = 0; uint32_t ticket = 0; ULONGLONG since = 0; } g_become;
uint64_t g_armedKey = 0;       // BECOME was pressed once for this model ...
ULONGLONG g_armedUntil = 0;    // ... and asks for the second press until then
ULONGLONG g_clearUntil = 0;    // the same for CLEAR SPAWNS
struct Take { uint64_t key = 0; ULONGLONG until = 0; } g_takeCar;  // a vehicle on its way to the workshop

void tickBecome() {
    if (!g_become.key || g_camOn) return;  // the live view is given back first
    const uint64_t key = g_become.key;
    const ULONGLONG now = GetTickCount64();
    if (!g_become.ticket) {
        const Ped p = me();
        if (!p.valid()) { g_become = {}; return; }
        g_become.ticket = spawnPersonSoon(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0.f, -4.f, 0.f)), ENTITY::GET_ENTITY_HEADING(p));
        g_become.since = now;
        if (!g_become.ticket) { g_become = {}; becomeModel(key, "inspector"); }  // no ticket: the waiting way
        return;
    }
    Ped made{};
    const int state = spawnPersonState(g_become.ticket, &made);
    if (state == 1 && now - g_become.since <= kTicketWaits) return;  // the hook's answer, see tickPending
    g_become = {};
    if (state != 2 || !made.valid()) { g_status = "The game did not load this person: nothing was changed."; return; }
    becomeModel(key, "inspector");
    deletePed(made);  // it only brought the model
    g_status = "Asked for the change. BACK TO MY CHARACTER undoes it.";
}
void tickTakeCar() {
    if (!g_takeCar.key) return;
    const Vehicle v = myVehicle();
    if (v.valid() && ENTITY::GET_ENTITY_MODEL(v) == g_takeCar.key) {
        g_takeCar = {};
        if (g_open) vstudio::goTo(0);
        return;
    }
    if (GetTickCount64() > g_takeCar.until) {
        g_takeCar = {};
        g_status = "The vehicle did not come, or you did not get in: the workshop stays closed.";
    }
}
void tick() {
    tickPending();
    tickDown();
    tickBecome();
    tickTakeCar();
    if (!g_open || !::g_open) g_searchOn = false;
    const bool want = g_open && g_live && !flat() && ::g_open;
    if (!want) {
        if (g_camOn) camStop();
        if (!::g_open) g_open = false;
        return;
    }
    if (!camStart()) { g_live = false; return; }
    tickShow();
    camAim();
}

// ---------------------------------------------------------------------------------------------------- drawing bits
enum { H_CLOSE = 1, H_LIVE, H_PICTURES, H_3D, H_NAME, H_SPAWN, H_KEY, H_WALL, H_LIST, H_FIND, H_FINDCLEAR, H_PREV, H_NEXT, H_CLEAR, H_BECOME,
       H_BODYBACK, H_WORKSHOP, H_WHOLE, H_HEAD, H_SHOWALL = 70, H_KIND = 20, H_SHOW = 30, H_SORT = 40, H_SIZE = 50, H_PAINT = 60, H_ROW = 1000 };
constexpr int kBase = 200000;  // this screen's share of HIT_STUDIO (vehicle_studio.inc passes them on)
constexpr float kBar = 64.f, kBottomY = 1012.f, kTopY = 80.f, kEndY = 996.f;
constexpr float kLeftW = 508.f, kRightX = 1428.f;  // LIVE: the middle between them stays open
constexpr uint32_t kPicture = 0x172231FF;          // the background of the atlas pictures, in every theme

void hitI(const Rect& r, int arg) { hitRect(r, HIT_STUDIO, kBase + arg); }
std::string say(const std::string& english) { return vhlang::tr(english); }
std::string num(uint64_t n) { return vhui::grouped(n); }  // 27114 -> "27,114"
// The width of a text as it is shown (font_widths.h; the Studio look writes nothing under 12 px).
float shownPx(float px) { return vhtheme::studio() ? std::max(px, 12.f) : px; }
float rawWidth(const std::string& s, float px) { return vhfont::width(s, shownPx(px)); }
float width(const std::string& english, float px) { return rawWidth(vhlang::tr(english), px); }
vhlang::Shown fit(const vhlang::Shown& shown, float w, float px) { return vhui::cutTo(shown, px, w); }
vhlang::Shown fit(const std::string& english, float w, float px) { return vhui::cutTo(english, px, w); }
void panel(const Rect& r) {
    vhhub::softR(r, vhui::kCard | 0xFF, vhui::kRadWindow);
    vhhub::softFrame(r, vhui::kLine, vhui::kRadWindow);
}
void chosen(const Rect& r, float radius) {  // the one chosen thing in a row of them
    vhhub::softR(r, vhui::kSelected | 0xFF, radius);
    vhhub::softR(r, vhhub::alpha(vhui::kMint, 0x1E), radius);
    vhhub::softFrame(r, vhui::kMint, radius);
}
float labChip(float x, float y, float h, bool onMint = false) {
    const float w = width("LAB", 11) + 14.f;
    vhhub::softR({x, y, w, h}, onMint ? vhui::kInk : vhhub::alpha(vhui::kAmber, 0x34), vhui::kRadSmall);
    vhhub::TC("LAB", x + w / 2, y, h, 11, vhui::kAmber, 1);
    return w;
}
enum { B_MAIN, B_QUIET, B_LINE, B_WARN };
void button(const Rect& r, const std::string& label, int style, int arg, bool lab = false, float px = 13.5f) {
    using namespace vhhub;
    if (style == B_MAIN) softR(r, vhui::kMint, vhui::kRadControl);
    else if (style == B_QUIET) softR(r, vhui::kTrack, vhui::kRadControl);
    else softR(r, style == B_WARN ? alpha(vhui::kAmber, 0x26) : vhui::kCardAlt, vhui::kRadControl), softFrame(r, style == B_WARN ? vhui::kAmber : vhui::kLine, vhui::kRadControl);
    const uint32_t c = style == B_MAIN ? vhui::kInk : style == B_WARN ? vhui::kAmber : vhui::kText;
    const float chip = lab ? width("LAB", 11) + 14.f + 10.f : 0.f;
    const vhlang::Shown shown = fit(label, r.w - 20 - chip, px);
    const float w = vhui::textW(shown, px), x = r.x + (r.w - w - chip) / 2;
    TC(shown, x, r.y, r.h, px, c);
    if (lab) labChip(x + w + 10, r.y + (r.h - 20) / 2, 20, style == B_MAIN);
    hitI(r, arg);
}
// A row of choices of which one is on. Returns its width; dead choices are dimmed, a click on them says why.
struct Choice { const char* label; int arg; bool on, dead; bool lab = false; };
float choiceW(const Choice& c, float px) { return width(c.label, px) + 24.f + (c.lab ? 34.f : 0.f); }
float choices(float x, float y, float h, const std::vector<Choice>& all, float px = 12.f, float full = 0.f) {
    using namespace vhhub;
    float total = 6.f;
    for (const Choice& c : all) total += choiceW(c, px);
    const float extra = full > total ? (full - total) / static_cast<float>(all.size()) : 0.f;
    softR({x, y, std::max(full, total), h}, vhui::kCardAlt | 0xFF, vhui::kRadControl);
    softFrame({x, y, std::max(full, total), h}, vhui::kLine, vhui::kRadControl);
    float at = x + 3;
    for (const Choice& c : all) {
        const Rect r{at, y + 3, choiceW(c, px) + extra, h - 6};
        if (c.on) softR(r, alpha(vhui::kMint, 0x3C), vhui::kRadSmall);
        const float tw = width(c.label, px), tx = r.x + (r.w - tw - (c.lab ? 34.f : 0.f)) / 2;
        TC(c.label, tx, r.y, r.h, px, c.on ? vhui::kMint : c.dead ? vhui::kDimText : vhui::kSoft);
        if (c.lab) labChip(tx + tw + 6, r.y + (r.h - 18) / 2, 18);
        hitI(r, c.arg);
        at += r.w;
    }
    return std::max(full, total);
}
void meter(float x, float y, float w, int part, int all) {
    vhhub::softR({x, y, w, 5}, vhui::kTrack, 2);
    if (all > 0 && part > 0) vhhub::softR({x, y, std::max(4.f, w * static_cast<float>(part) / static_cast<float>(all)), 5}, vhui::kMint, 2);
}
float cap(float x, const char* key, const char* label) {  // a key and what it does, at the bottom
    const float cy = kBottomY + (vhui::kRefH - kBottomY) / 2, kw = width(key, 12.5f) + 18.f;
    vhhub::softR({x, cy - 13, kw, 26}, 0x222B38FF, 5);
    vhhub::TC(key, x + kw / 2, cy - 13, 26, 12.5f, vhui::kText, 1);
    vhhub::TC(label, x + kw + 8, cy - 13, 26, 13, vhui::kMuted);
    return x + kw + 8 + width(label, 13) + 22.f;
}
void pill(float x, float y, const std::string& text, uint32_t dot) {  // what the picture is, over the picture
    const float w = width(text, 12) + 36.f;
    vhhub::softR({x, y, w, 26}, 0x0D0F16E6, 13);
    vhhub::softR({x + 11, y + 9, 8, 8}, dot, 4);
    vhhub::TC(text, x + 25, y, 26, 12, 0xF4F5F8FF);
}

// ---- signs for models without a picture: drawn, one per kind (props by class, weapons by group)
using PolyFn = void (*)(const float*, int, uint32_t);
PolyFn polyFn() { return &vinco::draw::polygon; }
struct Pen {  // a square of 100 x 100 units inside a rectangle of the screen
    float x, y, k, t;  // corner and scale in reference pixels, line width in units
    uint32_t line, fill;
    void poly(const std::vector<float>& p, uint32_t c) const {
        float out[64];
        const size_t n = std::min<size_t>(p.size() / 2, 32);
        for (size_t i = 0; i < n; ++i) out[i * 2] = vhhub::fx(x + p[i * 2] * k), out[i * 2 + 1] = vhhub::fy(y + p[i * 2 + 1] * k);
        if (n >= 3) vinco::draw::polygon(out, static_cast<int>(n), c);
    }
    void seg(float x1, float y1, float x2, float y2, float wide = 1.f) const {
        const float dx = x2 - x1, dy = y2 - y1, len = std::max(0.01f, std::sqrt(dx * dx + dy * dy)), h = t * wide / 2;
        const float ex = dx / len * h, ey = dy / len * h;
        poly({x1 - ex - ey, y1 - ey + ex, x2 + ex - ey, y2 + ey + ex, x2 + ex + ey, y2 + ey - ex, x1 - ex + ey, y1 - ey - ex}, line);
    }
    void oval(float cx, float cy, float rx, float ry, uint32_t c) const {
        std::vector<float> p;
        for (int i = 0; i < 24; ++i) p.push_back(cx + std::cos(i * 0.261799f) * rx), p.push_back(cy + std::sin(i * 0.261799f) * ry);
        poly(p, c);
    }
    void ring(float cx, float cy, float rx, float ry) const { oval(cx, cy, rx + t / 2, ry + t / 2, line), oval(cx, cy, rx - t / 2, ry - t / 2, fill); }
    void shape(const std::vector<float>& p) const {  // filled, with its outline
        poly(p, fill);
        for (size_t i = 0, n = p.size() / 2; i < n; ++i) seg(p[i * 2], p[i * 2 + 1], p[(i + 1) % n * 2], p[(i + 1) % n * 2 + 1]);
    }
    void box(float bx, float by, float w, float h) const { shape({bx, by, bx + w, by, bx + w, by + h, bx, by + h}); }
};
void sign(int icon, const Rect& area) {
    const float s = std::min(area.w, area.h) * 0.74f;
    const Pen p{area.x + (area.w - s) / 2, area.y + (area.h - s) / 2, s / 100.f, std::max(2.6f, 170.f / s), 0x8795A7FF, 0x24303FFF};
    switch (icon) {
        case I_PERSON: {
            p.ring(50, 30, 17, 17);
            std::vector<float> body;
            for (int i = 0; i <= 12; ++i) body.push_back(50 - std::cos(i * 0.261799f) * 35), body.push_back(94 - std::sin(i * 0.261799f) * 40);
            p.shape(body);
            break;
        }
        case I_PAW:
            p.oval(50, 68, 21, 17, p.line);
            p.oval(20, 46, 8.5f, 12, p.line), p.oval(39, 27, 8.5f, 13, p.line), p.oval(61, 27, 8.5f, 13, p.line), p.oval(80, 46, 8.5f, 12, p.line);
            break;
        case I_CRATE: p.box(18, 18, 64, 64), p.seg(18, 18, 82, 82), p.seg(82, 18, 18, 82); break;
        case I_CHAIR: p.seg(32, 10, 32, 90), p.box(32, 50, 40, 12), p.seg(72, 62, 72, 90); break;
        case I_LAMP: p.seg(38, 92, 38, 20), p.seg(38, 20, 62, 15), p.ring(72, 18, 12, 6), p.seg(24, 92, 52, 92); break;
        case I_SIGN: p.seg(50, 52, 50, 94), p.shape({50, 6, 76, 30, 50, 54, 24, 30}); break;
        case I_CONE: p.shape({50, 8, 74, 82, 26, 82}), p.seg(40, 40, 60, 40), p.seg(33, 60, 67, 60), p.seg(12, 86, 88, 86, 1.4f); break;
        case I_PLANT: p.seg(50, 62, 50, 18), p.seg(48, 60, 26, 20), p.seg(52, 60, 74, 20), p.shape({32, 62, 68, 62, 60, 92, 40, 92}); break;
        case I_DOOR: p.box(28, 8, 44, 84), p.oval(63, 52, 3.5f, 3.5f, p.line); break;
        case I_SCREEN: p.box(12, 18, 76, 50), p.seg(50, 68, 50, 86), p.seg(32, 88, 68, 88); break;
        case I_TOOL: p.seg(24, 88, 62, 40, 3.2f), p.ring(70, 28, 16, 16), p.seg(70, 28, 90, 8, 2.6f); break;
        case I_BALL: p.ring(50, 50, 36, 36), p.seg(14, 50, 86, 50), p.seg(50, 14, 50, 86); break;
        case I_CAR:
            p.shape({4, 66, 8, 48, 26, 43, 37, 26, 66, 26, 78, 43, 94, 49, 96, 66}), p.seg(28, 43, 78, 43);
            p.ring(26, 68, 10, 10), p.ring(74, 68, 10, 10);
            break;
        case I_BIKE:
            p.ring(20, 66, 16, 16), p.ring(80, 66, 16, 16);
            p.seg(20, 66, 38, 40), p.seg(38, 40, 68, 40), p.seg(68, 40, 80, 66), p.seg(38, 40, 50, 66), p.seg(50, 66, 68, 40), p.seg(68, 40, 62, 24), p.seg(62, 24, 74, 22);
            break;
        case I_BOAT: p.shape({34, 56, 42, 32, 62, 32, 72, 56}), p.shape({4, 56, 96, 56, 80, 82, 20, 82}); break;
        case I_PLANE: p.shape({46, 6, 54, 6, 57, 36, 95, 60, 95, 68, 57, 56, 55, 78, 68, 88, 68, 94, 32, 94, 32, 88, 45, 78, 43, 56, 5, 68, 5, 60, 43, 36}); break;
        case I_PISTOL: p.shape({8, 26, 92, 26, 92, 44, 54, 44, 50, 56, 36, 56, 30, 86, 10, 86, 18, 44, 8, 44}); break;
        case I_RIFLE: p.shape({2, 44, 20, 38, 58, 38, 58, 34, 98, 34, 98, 41, 74, 41, 74, 49, 58, 49, 62, 70, 50, 70, 45, 49, 36, 49, 31, 63, 21, 63, 24, 50, 2, 60}); break;
        case I_KNIFE: p.shape({46, 4, 60, 20, 60, 58, 42, 58}), p.seg(30, 62, 70, 62, 1.6f), p.box(45, 64, 12, 30); break;
        case I_GRENADE: p.box(41, 16, 18, 14), p.ring(50, 60, 24, 28), p.seg(58, 18, 78, 42); break;
        default:
            p.poly({50, 10, 88, 30, 88, 70, 50, 90, 12, 70, 12, 30}, p.fill);
            p.seg(50, 10, 88, 30), p.seg(88, 30, 88, 70), p.seg(88, 70, 50, 90), p.seg(50, 90, 12, 70), p.seg(12, 70, 12, 30), p.seg(12, 30, 50, 10);
            p.seg(12, 30, 50, 50), p.seg(50, 50, 88, 30), p.seg(50, 50, 50, 90);
            break;
    }
}

// ---- pictures: atlas pages of the open kind, asked for a few at a time
struct Page { std::string file; uint64_t frame = 0, evictions = 0; };
std::unordered_map<int, Page> g_pages;
int g_pagesKind = -1;
uint64_t g_frame = 0;
int g_newPages = 0;
constexpr int kNewPages = 2;           // atlas pages a frame may start to decode (1024 x 1024 each)
constexpr ULONGLONG kRest = 120;       // ... once a page of the wall has rested this long
int atlasTexture(int page) {
    Page& p = g_pages[page];
    if (p.file.empty()) p.file = thumbPageFile(kAtlasType[g_kind], page);
    const bool there = p.frame && (p.frame + 1 >= g_frame || p.evictions == g_thumbPages.Evictions());
    if (!there) {
        if (g_newPages >= kNewPages || GetTickCount64() - g_restSince < kRest) return -1;
        ++g_newPages;
    }
    const int texture = g_thumbPages.Acquire(p.file);
    if (texture >= 0) p.frame = g_frame, p.evictions = g_thumbPages.Evictions();
    return texture;
}
void rawRound(const Rect& r, uint32_t c, float radius) {
    if (!(r.w > 0.f) || !(r.h > 0.f)) return;
    const float x = vhhub::fx(r.x), y = vhhub::fy(r.y), w = vhhub::fx(r.w), h = vhhub::fy(r.h);
    if (!vinco::has(&VincoHook::polygon)) return vinco::draw::fill({x, y, w, h}, c);
    float p[shapecore::kMostCornerFloats];
    vinco::draw::polygon(p, shapecore::roundPath(p, x, y, w, h, vhhub::fy(radius), 6), c);
}
// The model's picture in R, or the sign of its kind. People stand upright in a wide picture: its empty sides are cut.
bool picture(const Cell& c, const Rect& r, float radius = 6.f) {
    rawRound(r, kPicture, radius);
    const int texture = c.page >= 0 ? atlasTexture(c.page) : -1;
    if (texture < 0) {
        if (c.page < 0) sign(c.icon, r);  // one that has a picture stays empty for the moment until it is there
        return false;
    }
    const vhthumbs::SourceRect src = vhthumbs::tileRect(c.tile);
    float sw = static_cast<float>(src.w), w = r.w, h = r.w * src.h / src.w;
    if (g_kind == PEOPLE && r.w / r.h < 16.f / 9.f) h = r.h, sw = std::floor(src.h * r.w / r.h);
    else if (h > r.h) h = r.h, w = r.h * src.w / src.h;
    vinco::draw::image(texture, {vhhub::fx(r.x + (r.w - w) / 2), vhhub::fy(r.y + (r.h - h) / 2), vhhub::fx(w), vhhub::fy(h)},
                       {src.x + static_cast<int>((src.w - sw) / 2), src.y, static_cast<int>(sw), src.h});
    return true;
}

// ---------------------------------------------------------------------------------------------------- what is known
struct Fact { const char* label; vhlang::Shown value; uint32_t colour; };
struct About {
    uint64_t built = 0;
    int sel = -1, lang = -1;
    ULONGLONG next = 0;
    std::string name, own;  // own: as you typed it
    vhlang::Shown line;
    std::vector<Fact> facts;
} g_about;
std::string when(const std::string& utc) {  // 2026-12-21T05:05:11.120Z -> 21 Dec 2026, 06:05 (local time)
    static const char* const kMonth[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (sscanf_s(utc.c_str(), "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) != 5 || mo < 1 || mo > 12) return {};
    SYSTEMTIME u{}, l{};
    u.wYear = static_cast<WORD>(y), u.wMonth = static_cast<WORD>(mo), u.wDay = static_cast<WORD>(d), u.wHour = static_cast<WORD>(h), u.wMinute = static_cast<WORD>(mi);
    if (!SystemTimeToTzSpecificLocalTime(nullptr, &u, &l) || l.wMonth < 1 || l.wMonth > 12) return {};
    char b[48];
    snprintf(b, sizeof(b), "%u %s %u, %02u:%02u", l.wDay, say(kMonth[l.wMonth - 1]).c_str(), l.wYear, l.wHour, l.wMinute);
    return b;
}
std::wstring id3d() {  // the chosen model's name in the 3D index of VincoStudio.dll
    if (const WRow* w = selWeapon()) {
        wchar_t hex[24];
        swprintf(hex, 24, L"items/%08X", w->item);
        return hex;
    }
    const auto* r = g_kind == VEHICLES ? record() : nullptr;
    if (!r || catUnresolved(*r)) return {};
    const std::string inner = catInnerName(r->model_name);  // "Allander (allander)": the game's name is in the brackets
    std::wstring id = L"cars/";
    for (const char c : inner.empty() ? r->model_name : inner) id += static_cast<wchar_t>(std::tolower(static_cast<unsigned char>(c)));
    return id;
}
// The weapon as it is sold, out of the game's tables of parts; null for everything else.
const std::vector<VsPiece>* soldParts() {
    const WRow* const w = selWeapon();
    return w ? vs3d::withParts(false, w->item, vinco::studioparts::soldWith(w->item)) : nullptr;
}
// Asks the 3D module only while 3D is chosen.
int state3d() {  // 0 not asked, 1 no module, 2 not in its index, 3 there
    if (!flat() || !g_3d) return 0;
    if (!vs3d::canTurn()) return 1;
    const std::wstring id = id3d();
    return !id.empty() && (vs3d::has(id) || soldParts()) ? 3 : 2;
}
const char* text3d(int state) {
    return state == 0 ? "3D is switched off" : state == 1 ? (vs3d::tooSlow() ? "off: too slow on this PC" : "module not loaded (VincoStudio.dll)") : state == 2 ? "not in the 3D index" : "in your game files";
}
void readAbout() {
    const Cell* c = selected();
    const int lang = vhlang::current().load();
    const ULONGLONG now = GetTickCount64();
    if (g_about.built == g_built && g_about.sel == g_sel && g_about.lang == lang && now < g_about.next) return;
    g_about = About{};
    g_about.built = g_built, g_about.sel = g_sel, g_about.lang = lang, g_about.next = now + 1000;
    if (!c) return;
    const std::string place = num(static_cast<uint64_t>(g_sel) + 1) + " of " + num(g_items.size());
    auto add = [](const char* label, const std::string& value /* as it is shown */, uint32_t colour = vhui::kText) {
        g_about.facts.push_back({label, {value.empty() ? say("not recorded") : value}, value.empty() ? vhui::kMuted : colour});
    };
    char hex[24];
    if (const WRow* w = selWeapon()) {
        g_about.name = w->name;
        g_about.line = {say(place) + " \xC2\xB7 " + say("from the game's own list of weapons")};
        snprintf(hex, sizeof(hex), "0x%08X", w->item);
        add("Group", say(w->group));
        add("Weapon key", hex);
        add("Game name", w->type ? std::string("weapon_") + vhweapons::typeWords(w->item) : "");
        add("3D model", say(text3d(state3d())), state3d() == 3 ? vhui::kText : vhui::kMuted);
        const bool mine = playerHasWeapon(me(), w->item);
        add("In your inventory", say(mine ? "yes" : "no"), mine ? vhui::kGreen : vhui::kText);
        return;
    }
    const auto* r = record();
    if (!r) return;
    g_about.name = c->title;
    g_about.own = r->user_name;
    g_about.line = {say(place) + " \xC2\xB7 " + (c->name == N_MINE ? say("the name is yours") : c->name == N_NONE ? say("no name yet") :
                   r->name_source == "dictionary" ? say("name from the dictionary") : say("name from") + " " + r->name_source)};
    add("Model key", r->model_hash);
    add("Game name", c->name == N_NONE || r->model_name.rfind("Unresolved model ", 0) == 0 ? "" : catInnerName(r->model_name).empty() ? r->model_name : catInnerName(r->model_name));
    add("Class", r->model_class.empty() ? "" : say(classOf(pageOf(g_kind), *r)));
    add("Traits", say(r->traits));
    if (g_kind == VEHICLES) add("3D model", say(text3d(state3d())), state3d() == 3 ? vhui::kText : vhui::kMuted);
    if (r->observations == 0) add("Seen", say("by VINCO's own scans, not by you yet"), vhui::kSoft);
    else if (onlyEntered(*r)) add("Seen", say("once, or only entered from the dictionary"), vhui::kSoft);
    else add("Seen", num(c->seen) + " " + say("times"));
    add("First seen", when(r->first_seen_utc));
    add("Last seen", when(r->last_seen_utc));
}

// The picture or the 3D model of the chosen one in R, with a word on what it is. True: the 3D model is shown.
bool drawModel(const Rect& r) {
    using namespace vhhub;
    const Cell* c = selected();
    g_r3 = {};
    if (!c) {
        rawRound(r, kPicture, 8);
        TC("Nothing chosen", r.x + r.w / 2, r.y, r.h, 14, 0x8795A7FF, 1);
        return false;
    }
    const char* no = nullptr;  // why the picture stands here although the module knows the model
    if (state3d() == 3 && GetTickCount64() - g_selSince >= 250) {  // not for every tile passed on the way
        rawRound(r, 0x0C141FFF, 8);
        Rect m{r.x, r.y, r.w, r.w * vs3d::kH / vs3d::kW};
        if (m.h > r.h) m.h = r.h, m.w = r.h * vs3d::kW / vs3d::kH;
        m.x = r.x + (r.w - m.w) / 2, m.y = r.y + (r.h - m.h) / 2;
        const bool there = vs3d::drawFree(id3d(), g_orbit, weapons() ? 0u : vs3d::kPaints[g_paint], m, soldParts());
        no = !there ? vs3d::kRefused : vs3d::state() == -1 ? vs3d::kUnreadable : nullptr;
        if (!no) {
            g_r3 = m;
            if (vs3d::reading()) TC("Reading the model from your game files ...", r.x + r.w / 2, r.y, r.h, 13, 0x8795A7FF, 1);
            pill(r.x + 10, r.y + 10, "3D  \xC2\xB7  DRAG TO TURN", vhui::kMint);
            return true;
        }
    }
    picture(*c, r, 8);
    pill(r.x + 10, r.y + 10, c->page >= 0 ? "PICTURE" : "NO PICTURE YET", c->page >= 0 ? vhui::kMint : vhui::kMuted);
    if (no) {  // 3D stays chosen: the next model may be fine. In the wall view the sentence needs two lines in German and Spanish
        const auto lines = vhlaunchui::wrapWords(say(no), r.w - 44, [](const std::string& s) { return rawWidth(s, 12.5f); }, 2);
        const float h = 10.f + 18.f * static_cast<float>(lines.size());
        softR({r.x + 10, r.y + r.h - 10 - h, r.w - 20, h}, 0x0D0F16E6, 13);
        for (size_t i = 0; i < lines.size(); ++i) TC(vhlang::Shown{lines[i]}, r.x + r.w / 2, r.y + r.h - 5 - h + 18.f * static_cast<float>(i), 18, 12.5f, 0xF4F5F8FF, 1);
    }
    return false;
}
void drawPaints(float x, float y) {  // a stock colour to look at: the 3D model carries no paint of its own
    for (int i = 0; i < 8; ++i) {
        const Rect d{x + i * 34.f, y, 24, 24};
        rawRound(d, (vs3d::kPaints[i] << 8) | 0xFF, 12);
        if (i == g_paint) vhhub::softFrame({d.x - 3, d.y - 3, 30, 30}, vhui::kMint, 15);
        hitI({d.x - 4, d.y - 4, 32, 32}, H_PAINT + i);
    }
}

// ---------------------------------------------------------------------------------------------------- the Inspect panel
// One panel for every kind and both views: PICTURE puts the model's picture on top (the list shows it in the middle).
void drawInspect(const Rect& p, bool withPicture) {
    using namespace vhhub;
    readAbout();
    panel(p);
    const Cell* c = selected();
    const float x = p.x + 16, w = p.w - 32, end = p.y + p.h;
    float y = p.y + 14;
    if (withPicture) {
        vhui::kicker("Inspect", x, y + 2, vhui::kMuted);
        T("the same panel in every library", x + w, y + 2, 12, vhui::kDimText, 2);
        y += 26;
        const bool turned = drawModel({x, y, w, 236});
        if (turned && !weapons()) drawPaints(x + 12, y + 202);
        y += 248;
    }
    if (!c) {
        if (!withPicture) T("Nothing chosen", x, y + 6, 14, vhui::kMuted);
        return;
    }
    T(fit(g_about.name, w, 22), x, y, 22, vhui::kText);
    T(fit(g_about.line, w, 13), x, y + 31, 13, vhui::kMuted);
    y += 56;
    const float step = withPicture ? 28.f : 32.f;
    for (const Fact& f : g_about.facts) {
        TC(fit(f.label, 122, 13), x, y, step, 13, vhui::kMuted);
        TC(fit(f.value, w - 128, 13.5f), x + 128, y, step, 13.5f, f.colour);
        R(x, y + step - 1, w, 1, vhui::kLine);
        y += step;
    }
    y += 12;
    if (weapons()) {
        button({x, y, w, 46}, "GIVE IT TO ME", B_MAIN, H_SPAWN, true);
        button({x, y + 54, w, 40}, "TAKE IT TO THE WEAPON WORKSHOP", B_LINE, H_WORKSHOP);
        button({x, y + 102, w, 40}, "SHOW THE KEY", B_QUIET, H_KEY);
        y += 156;
    } else {
        // Your own name, and the dialog that gives one.
        vhui::kicker("Your name for it", x, y, vhui::kMuted);
        const Rect field{x, y + 19, w, 36};
        softR(field, vhui::kBack, vhui::kRadControl);
        softFrame(field, vhui::kLine, vhui::kRadControl);
        const float key = width("NUM 5", 12) + 16.f;
        softR({field.x + field.w - key - 6, field.y + 6, key, 24}, 0x222B38FF, 5);
        TC("NUM 5", field.x + field.w - 6 - key / 2, field.y + 6, 24, 12, vhui::kSoft, 1);
        TC(fit(g_about.own.empty() ? vhlang::shown("none yet") : vhlang::Shown{g_about.own}, w - key - 32, 14), field.x + 12, field.y, field.h, 14, g_about.own.empty() ? vhui::kDimText : vhui::kText);
        hitI(field, H_NAME);
        y += 65;
        button({x, y, w, 46}, "NAME IT", B_MAIN, H_NAME);
        button({x, y + 54, w / 2 - 4, 40}, "SPAWN", B_QUIET, H_SPAWN);
        button({x + w / 2 + 4, y + 54, w / 2 - 4, 40}, "SHOW THE KEY", B_QUIET, H_KEY);
        y += 102;
        if (g_kind == VEHICLES) button({x, y, w, 40}, "TAKE IT TO THE VEHICLE WORKSHOP", B_LINE, H_WORKSHOP);
        else if (g_live) button({x, y, w, 40}, g_view == V_WALL ? "BACK TO THE WALL" : "BACK TO THE PICTURES", B_LINE, H_LIVE);
        else button({x, y, w, 40}, "LOOK AT IT LIVE", B_LINE, H_LIVE, true);
        y += 48;
        if (g_kind == PEOPLE) {
            const ULONGLONG now = GetTickCount64();
            if (g_bodyOriginal.valid()) button({x, y, w, 40}, "BACK TO MY CHARACTER", B_WARN, H_BODYBACK);
            else if (g_become.key) button({x, y, w, 40}, "WAITING FOR THE GAME ...", B_LINE, H_BECOME);
            else if (g_armedKey == c->key && now < g_armedUntil) button({x, y, w, 40}, "PRESS AGAIN TO BECOME THIS PERSON", B_WARN, H_BECOME);
            else button({x, y, w, 40}, "BECOME THIS PERSON", B_LINE, H_BECOME, true);
            y += 48;
        }
    }
    const char* note = c->you ? "This is your own character's model: spawning it and becoming it are locked."
                       : weapons() ? "The same give as on the Weapons page: it needs Labs on."
                       : g_kind == VEHICLES ? "SPAWN puts it in front of you and it stays. The workshop puts you at its wheel and opens there."
                       : g_kind == PEOPLE && g_armedKey == c->key && GetTickCount64() < g_armedUntil
                           ? "Missions, the save and the phone expect Jason or Lucia: never open the phone, and go back before you save or start a mission."
                       : g_kind == PEOPLE ? "SPAWN puts the person in front of you, to stay. BECOME changes your own body until you go back."
                                          : "SPAWN uses the library's own spawn; the model stays in the world.";
    const bool warn = g_kind == PEOPLE && g_armedKey == c->key && GetTickCount64() < g_armedUntil;
    y += 2;
    for (const auto& line : wrapTo(note, 12, w, 3)) {
        if (y + 17 > end - 8) break;
        T(line, x, y, 12, warn ? vhui::kAmber : vhui::kMuted);
        y += 17;
    }
}

// ---------------------------------------------------------------------------------------------------- the two views
void drawSearch(const Rect& r) {
    using namespace vhhub;
    const bool on = g_searchOn.load();
    const std::string text = searchText();
    softR(r, vhui::kBack, vhui::kRadControl);
    softFrame(r, on ? vhui::kMint : vhui::kLine, vhui::kRadControl);
    const Pen glass{r.x + 12, r.y + r.h / 2 - 8, 0.16f, 14.f, vhtheme::colour(on ? vhui::kMint : vhui::kMuted), vhtheme::colour(vhui::kBack)};
    glass.ring(40, 40, 32, 32), glass.seg(64, 64, 94, 94);
    hitI(r, H_FIND);
    const float right = on || !text.empty() ? (on ? width("ENTER keeps, ESC clears", 12) + 16.f : 40.f) : 0.f;
    if (text.empty() && !on) TC(fit("Find a name or a key  (NUM /)", r.w - 52, 13.5f), r.x + 38, r.y, r.h, 13.5f, vhui::kDimText);
    else TC(vhui::typedText(text, 14, r.w - 52 - right, on && GetTickCount64() / 500 % 2), r.x + 38, r.y, r.h, 14, vhui::kText);
    if (on) TC("ENTER keeps, ESC clears", r.x + r.w - 12, r.y, r.h, 12, vhui::kMuted, 2);
    else if (!text.empty()) {
        const Rect x{r.x + r.w - 34, r.y + (r.h - 26) / 2, 26, 26};
        softR(x, vhui::kTrack, 5);
        TC("\xC3\x97", x.x + 13, x.y, x.h, 15, vhui::kText, 1);
        hitI(x, H_FINDCLEAR);
    }
}
// Why nothing is shown.
std::string emptyText() {
    if (!searchText().empty()) return "No name and no key of this kind fits your search.";
    if (g_show == F_NONAME) return "Every model of this kind has a name.";
    if (g_show == F_MINE) return "You have not named a model of this kind yet. NAME IT gives one a name of yours.";
    if (g_show == F_TODAY) return g_loggerToggle ? "The Discovery Logger has noted nothing of this kind today."
                                                 : "Nothing of this kind was noted today: the Discovery Logger is off.";
    if (g_show == F_PICTURE) return "There are no pictures of this kind beside the menu.";
    if (g_kind == PROPS) return "No props yet. Add the ones the dictionary knows under RESEARCH, or aim at props with the Discovery Logger on.";
    return "No models yet: the Discovery Logger fills this library while you play.";
}
void drawEmpty(const Rect& r) {
    float y = r.y + r.h / 2 - 60;
    sign(g_kind == PEOPLE ? I_PERSON : g_kind == ANIMALS ? I_PAW : g_kind == VEHICLES ? I_CAR : g_kind == WEAPONS ? I_PISTOL : I_CUBE, {r.x + r.w / 2 - 50, y - 60, 100, 100});
    y += 60;
    for (const auto& line : vhhub::wrapTo(emptyText(), 14.5f, r.w - 40, 3)) {
        vhhub::T(line, r.x + r.w / 2, y, 14.5f, vhui::kSoft, 1);
        y += 22;
    }
    if (g_show != F_ALL || !searchText().empty()) button({r.x + r.w / 2 - 90, y + 14, 180, 38}, "SHOW ALL", B_QUIET, H_SHOWALL);
}
void orderRow(float x, float y, float w) {
    choices(x, y, 34, {{"Pictures", H_SORT + S_PICTURES, g_sort == S_PICTURES, false}, {"A-Z", H_SORT + S_NAME, g_sort == S_NAME, false},
                       {weapons() ? "Group" : "Seen", H_SORT + S_SEEN, g_sort == S_SEEN, false}}, 12.5f, w);
}
void drawRail(const Rect& p) {
    using namespace vhhub;
    panel(p);
    const float x = p.x + 16, w = p.w - 32;
    vhui::kicker("Library", x, p.y + 16, vhui::kMuted);
    float y = p.y + 38;
    for (int k = 0; k < kKinds; ++k, y += 46) {
        const Rect r{x, y, w, 40};
        if (k == g_kind) chosen(r, vhui::kRadControl);
        else softR(r, vhui::kCardAlt | 0xFF, vhui::kRadControl);
        TC(kKindName[k], r.x + 12, r.y, r.h, 14.5f, vhui::kText);
        TC(num(static_cast<uint64_t>(g_count[k])), r.x + r.w - 12, r.y, r.h, 13, k == g_kind ? vhui::kText : vhui::kMuted, 2);
        hitI(r, H_KIND + k);
    }
    y += 12;
    vhui::kicker("Show", x, y, vhui::kMuted);
    y += 21;
    for (int f = 0; f < kShows; ++f) {
        if (weapons() && f != F_ALL && f != F_PICTURE) continue;  // the others do not exist for weapons
        const Rect r{x, y, w, 32};
        if (f == g_show) chosen(r, vhui::kRadControl);
        else softR(r, vhui::kCardAlt | 0xFF, vhui::kRadControl);
        TC(fit(kShowName[f], w - 74, 13.5f), r.x + 12, r.y, r.h, 13.5f, f == g_show ? vhui::kText : vhui::kSoft);
        TC(num(static_cast<uint64_t>(g_showCount[f])), r.x + r.w - 12, r.y, r.h, 13, f == g_show ? vhui::kText : vhui::kMuted, 2);
        hitI(r, H_SHOW + f);
        y += 36;
    }
    y += 12;
    vhui::kicker("Order", x, y, vhui::kMuted);
    orderRow(x, y + 20, w);
    y += 70;
    vhui::kicker("Tile size", x, y, vhui::kMuted);
    choices(x, y + 20, 34, {{"S", H_SIZE, g_size == 0, false}, {"M", H_SIZE + 1, g_size == 1, false}, {"L", H_SIZE + 2, g_size == 2, false}}, 12.5f, w);
    y += 74;
    const int all = g_showCount[F_ALL];
    auto share = [&](const char* label, int part) {
        vhui::kicker(label, x, y, vhui::kMuted);
        const std::string big = num(static_cast<uint64_t>(part));
        T(big, x, y + 17, 22, vhui::kText);
        T("of " + num(static_cast<uint64_t>(all)), x + rawWidth(big, 22) + 8, y + 27, 13, vhui::kMuted);
        meter(x, y + 53, w, part, all);
        y += 76;
    };
    if (!weapons()) share("Named", all - g_showCount[F_NONAME]);
    share("With picture", g_showCount[F_PICTURE]);
    // New models come from the logger, so its state belongs here.
    if (!weapons() && y + 40 < p.y + p.h) {
        const float ly = p.y + p.h - 44;
        R(x, ly - 8, w, 1, vhui::kLine);
        softR({x, ly + 10, 8, 8}, g_loggerToggle ? vhui::kGreen : vhui::kMuted, 4);
        TC(fit(g_loggerToggle ? "Discovery Logger on" : "Discovery Logger off", w - 18, 12.5f), x + 16, ly, 28, 12.5f, vhui::kMuted);
    }
}
void drawWall(const Rect& p) {
    using namespace vhhub;
    panel(p);
    const float x = p.x + 16, w = p.w - 32;
    const int n = static_cast<int>(g_items.size()), page = g_sel / perPage(), pages = std::max(1, (n + perPage() - 1) / perPage());
    drawSearch({x, p.y + 15, w - 262, 36});
    const float bx = x + w - 246;
    for (int side = 0; side < 2; ++side) {
        const Rect b{side ? x + w - 36 : bx, p.y + 15, 36, 36};
        const bool can = side ? page + 1 < pages : page > 0;
        softR(b, vhui::kTrack, vhui::kRadControl);
        TC(side ? "\xE2\x80\xBA" : "\xE2\x80\xB9", b.x + 18, b.y - 2, b.h, 20, can ? vhui::kText : vhui::kDimText, 1);
        hitI(b, side ? H_NEXT : H_PREV);
    }
    TC("page " + num(static_cast<uint64_t>(page) + 1) + " of " + num(static_cast<uint64_t>(pages)), bx + 123, p.y + 15, 36, 13, vhui::kSoft, 1);
    const Rect area{x, p.y + 64, w, p.h - 76};
    if (!n) return drawEmpty(area);
    const Grid g = grid();
    const float gap = g_size == 0 ? 8.f : 10.f, tw = (area.w - gap * (g.cols - 1)) / g.cols, th = (area.h - gap * (g.rows - 1)) / g.rows;
    const float text = g_size == 0 ? 25.f : 46.f, pad = g_size == 0 ? 5.f : 8.f;
    for (int i = 0; i < perPage() && page * perPage() + i < n; ++i) {
        const int at = page * perPage() + i;
        const Cell& c = g_cells[static_cast<size_t>(g_items[static_cast<size_t>(at)])];
        const Rect t{area.x + (i % g.cols) * (tw + gap), area.y + (i / g.cols) * (th + gap), tw, th};
        if (at == g_sel) chosen(t, vhui::kRadCard);
        else softR(t, vhui::kCardAlt | 0xFF, vhui::kRadCard);
        const Rect pic{t.x + pad, t.y + pad, t.w - 2 * pad, t.h - pad - text};
        picture(c, pic);
        const float ty = pic.y + pic.h + (g_size == 0 ? 3.f : 5.f), px = g_size == 0 ? 12.f : 13.5f;
        T(fit(c.title, pic.w, px), pic.x + 1, ty, px, c.name == N_NONE ? vhui::kSoft : vhui::kText);
        if (g_size) T(fit(c.sub, pic.w, 12), pic.x + 1, ty + 19, 12, c.name == N_NONE ? vhui::kAmber : vhui::kMuted);
        if (c.name == N_MINE || c.you) {
            const char* tag = c.you ? "YOU" : "MINE";
            const float cw = width(tag, 11) + 14;
            softR({pic.x + 5, pic.y + 5, cw, 20}, c.you ? vhui::kAmber : vhui::kMint, vhui::kRadSmall);
            TC(tag, pic.x + 5 + cw / 2, pic.y + 5, 20, 11, vhui::kInk, 1);
        }
        hitI(t, H_ROW + at);
    }
}
int g_rows = 16;  // rows of the list view as drawn last (its filter chips can take one line or two)
void drawList(const Rect& p) {
    using namespace vhhub;
    panel(p);
    const float x = p.x + 16, w = p.w - 32;
    float y = p.y + 16;
    const float kw = (w - 4 * 6) / kKinds;
    for (int k = 0; k < kKinds; ++k) {
        const Rect r{x + k * (kw + 6), y, kw, 50};
        if (k == g_kind) chosen(r, vhui::kRadControl);
        else softR(r, vhui::kCardAlt | 0xFF, vhui::kRadControl);
        TC(fit(kKindName[k], kw - 8, 13), r.x + kw / 2, r.y + 5, 22, 13, k == g_kind ? vhui::kMint : vhui::kText, 1);
        TC(num(static_cast<uint64_t>(g_count[k])), r.x + kw / 2, r.y + 25, 18, 12, vhui::kMuted, 1);
        hitI(r, H_KIND + k);
    }
    y += 62;
    drawSearch({x, y, w, 36});
    y += 46;
    float cx = x;
    for (int f = 0; f < kShows; ++f) {
        if (weapons() && f != F_ALL && f != F_PICTURE) continue;
        std::string label = say(kShowName[f]);
        if (f == F_NONAME || f == F_MINE) label += " \xC2\xB7 " + num(static_cast<uint64_t>(g_showCount[f]));
        const float cw = rawWidth(label, 12) + 20;
        if (cx > x && cx + cw > x + w) cx = x, y += 34;
        const Rect r{cx, y, cw, 28};
        softR(r, f == g_show ? alpha(vhui::kMint, 0x38) : vhui::kTrack, 14);
        TC(vhlang::Shown{label}, r.x + cw / 2, r.y, r.h, 12, f == g_show ? vhui::kMint : vhui::kSoft, 1);
        hitI(r, H_SHOW + f);
        cx += cw + 5;
    }
    y += 40;
    const int n = static_cast<int>(g_items.size()), all = g_showCount[F_ALL], named = all - g_showCount[F_NONAME];
    TC(vhlang::Shown{vhui::upper(say(kKindName[g_kind])) + "  \xC2\xB7  " + num(static_cast<uint64_t>(n))}, x, y, 18, 12, vhui::kMuted);
    if (!weapons()) TC(vhlang::Shown{num(static_cast<uint64_t>(named)) + " " + say("named")}, x + w, y, 18, 12, vhui::kMuted, 2);
    y += 22;
    if (!weapons()) meter(x, y, w, named, all);
    y += 14;
    g_rows = std::max(1, static_cast<int>((p.y + p.h - 10 - y) / 42.f));
    const float pitch = std::floor((p.y + p.h - 10 - y) / g_rows), row = pitch - 4;
    if (!n) return drawEmpty({x, y, w, p.y + p.h - y});
    g_scroll = std::clamp(g_scroll, 0, std::max(0, n - g_rows));
    if (g_sel < g_scroll) g_scroll = g_sel;
    if (g_sel >= g_scroll + g_rows) g_scroll = g_sel - g_rows + 1;
    const bool bar = n > g_rows;
    const float rw = w - (bar ? 12.f : 0.f);
    for (int i = 0; i < g_rows && g_scroll + i < n; ++i) {
        const int at = g_scroll + i;
        const Cell& c = g_cells[static_cast<size_t>(g_items[static_cast<size_t>(at)])];
        const Rect r{x, y + i * pitch, rw, row};
        if (at == g_sel) chosen(r, vhui::kRadControl);
        else softR(r, vhui::kCardAlt | 0xFF, vhui::kRadControl);
        picture(c, {r.x + 5, r.y + 4, 53, row - 8}, 4);
        float right = r.x + r.w - 10;
        if (weapons()) {
            TC(c.sub, right, r.y, r.h, 12, vhui::kMuted, 2);
            right -= width(c.sub, 12) + 10;
        } else {
            const char* badge = c.you ? "YOU" : c.name == N_MINE ? "MINE" : c.name == N_NONE ? "AUTO" : "DICT";
            const uint32_t tone = c.you ? vhui::kAmber : c.name == N_MINE ? vhui::kBlue : c.name == N_NONE ? vhui::kAmber : vhui::kMint;
            const float cw = width(badge, 11) + 14;
            softR({right - cw, r.y + (row - 20) / 2, cw, 20}, alpha(tone, 0x30), vhui::kRadSmall);
            TC(badge, right - cw / 2, r.y + (row - 20) / 2, 20, 11, tone, 1);
            right -= cw + 10;
        }
        TC(fit(c.title, right - r.x - 70, 13.5f), r.x + 70, r.y, r.h, 13.5f, at == g_sel ? vhui::kText : vhui::kSoft);
        hitI(r, H_ROW + at);
    }
    if (bar) {
        const float track = g_rows * pitch - 4, knob = std::max(28.f, track * static_cast<float>(g_rows) / static_cast<float>(n));
        softR({x + w - 5, y, 4, track}, vhui::kTrack, 2);
        softR({x + w - 5, y + (track - knob) * static_cast<float>(g_scroll) / static_cast<float>(std::max(1, n - g_rows)), 4, knob}, vhui::kMint, 2);
    }
}
// The list's middle: the chosen model large, and its neighbours in the list.
void drawStage(const Rect& p) {
    using namespace vhhub;
    panel(p);
    const float x = p.x + 16, w = p.w - 32;
    const Rect big{x, p.y + 16, w, w * 9.f / 16.f};
    const bool turned = drawModel(big);
    float y = big.y + big.h + 14;
    const Cell* c = selected();
    if (!c) return;
    const int s3 = state3d();
    std::string hint = turned ? "Hold the left mouse button on the model and drag: turn and lift. Mouse wheel: zoom."
                       : !flat() ? (g_labsEnabled ? "LIVE puts the model into the world in front of you and lets you look around it."
                                                  : "With Labs on, LIVE puts the model into the world in front of you and lets you look around it.")
                       : s3 == 0 ? "Pictures. 3D shows the model from your own game files and lets you turn it with the mouse."
                       : s3 == 1 ? vs3d::noModule()
                       : s3 == 2 ? "This model is not in the 3D index: its picture is shown." : "";
    TC(fit(hint, turned && !weapons() ? w - 300 : w, 13), x, y, 26, 13, vhui::kMuted);
    if (turned && !weapons()) drawPaints(x + w - 270, y + 1);
    y += 46;
    vhui::kicker("Around it in the list", x, y, vhui::kMuted);
    y += 24;
    const int n = static_cast<int>(g_items.size()), show = std::min(n, 10), first = std::clamp(g_sel - 4, 0, std::max(0, n - show));
    const float gap = 12, tw = (w - 4 * gap) / 5, th = (p.y + p.h - 14 - y - 10) / 2;
    for (int i = 0; i < show && first + i < n; ++i) {
        const Cell& o = g_cells[static_cast<size_t>(g_items[static_cast<size_t>(first + i)])];
        const Rect t{x + (i % 5) * (tw + gap), y + (i / 5) * (th + 10), tw, th};
        if (first + i == g_sel) chosen(t, vhui::kRadCard);
        else softR(t, vhui::kCardAlt | 0xFF, vhui::kRadCard);
        const Rect pic{t.x + 7, t.y + 7, t.w - 14, t.h - 51};
        picture(o, pic);
        T(fit(o.title, pic.w, 13), pic.x + 1, pic.y + pic.h + 4, 13, vhui::kText);
        T(fit(o.sub, pic.w, 12), pic.x + 1, pic.y + pic.h + 22, 12, o.name == N_NONE ? vhui::kAmber : vhui::kMuted);
        hitI(t, H_ROW + first + i);
    }
}
// The list has no rail: what the rail says about the library stands under the Inspect panel.
void drawLibraryCard(const Rect& p) {
    using namespace vhhub;
    panel(p);
    const float x = p.x + 16, w = p.w - 32;
    vhui::kicker("Order", x, p.y + 14, vhui::kMuted);
    orderRow(x, p.y + 34, w);
    const float half = w / 2 - 12;
    int col = 0;
    auto share = [&](const char* label, int part) {
        const float sx = x + (half + 24) * static_cast<float>(col++), y = p.y + 88;
        vhui::kicker(label, sx, y, vhui::kMuted);
        const std::string big = num(static_cast<uint64_t>(part));
        T(big, sx, y + 17, 22, vhui::kText);
        T("of " + num(static_cast<uint64_t>(g_showCount[F_ALL])), sx + rawWidth(big, 22) + 8, y + 27, 13, vhui::kMuted);
        meter(sx, y + 53, half, part, g_showCount[F_ALL]);
    };
    if (!weapons()) share("Named", g_showCount[F_ALL] - g_showCount[F_NONAME]);
    share("With picture", g_showCount[F_PICTURE]);
    if (weapons()) return;
    R(x, p.y + p.h - 52, w, 1, vhui::kLine);
    softR({x, p.y + p.h - 32, 8, 8}, g_loggerToggle ? vhui::kGreen : vhui::kMuted, 4);
    TC(fit(g_loggerToggle ? "Discovery Logger on: new models come in while you play" : "Discovery Logger off: no new models come in", w - 18, 12.5f), x + 16, p.y + p.h - 42, 28, 12.5f, vhui::kMuted);
}
// LIVE: the game shows in the middle. What it is, the two views, and the picture in a card of its own.
void drawLive() {
    using namespace vhhub;
    const float x = kLeftW + 14;
    pill(x, kTopY + 10, "LIVE  \xC2\xB7  THE MODEL, IN FRONT OF YOU", 0xFF4F9AFF);
    const Rect lab{x + width("LIVE  \xC2\xB7  THE MODEL, IN FRONT OF YOU", 12) + 42, kTopY + 10, width("LAB", 11) + 26, 26};
    softR(lab, 0x0D0F16E6, 13);
    TC("LAB", lab.x + lab.w / 2, lab.y, lab.h, 11, vhui::kAmber, 1);
    float cx = (kLeftW + kRightX) / 2;
    const float w1 = width("Whole", 13) + 32, w2 = g_kind == PEOPLE ? width("Head", 13) + 32 : 0.f;
    cx -= (w1 + w2 + 8) / 2;
    for (int i = 0; i < (w2 > 0 ? 2 : 1); ++i) {
        const Rect r{cx, kEndY - 40, i ? w2 : w1, 32};
        const bool on = i == (g_head ? 1 : 0);
        softR(r, 0x0D0F16E6, 16);
        if (on) softFrame(r, vhui::kMint, 16);
        TC(i ? "Head" : "Whole", r.x + r.w / 2, r.y, r.h, 13, on ? vhui::kMint : 0xF4F5F8FF, 1);
        hitI(r, i ? H_HEAD : H_WHOLE);
        cx += r.w + 8;
    }
    const Rect p{kRightX + 8, 772, 468, kEndY - 772};
    panel(p);
    vhui::kicker("Picture", p.x + 16, p.y + 14, vhui::kMuted);
    const Cell* c = selected();
    const Rect pic{p.x + 16, p.y + 36, 220, p.h - 52};
    if (c) picture(*c, pic);
    const float tx = pic.x + pic.w + 14, tw = p.x + p.w - 14 - tx;
    float y = pic.y + 2;
    T(fit(!c ? "" : c->page >= 0 ? "From the picture atlas" : "No picture yet", tw, 13.5f), tx, y, 13.5f, vhui::kText);
    y += 24;
    for (const auto& line : wrapTo(num(static_cast<uint64_t>(g_showCount[F_PICTURE])) + " of " + num(static_cast<uint64_t>(g_showCount[F_ALL])) + " have one", 12.5f, tw, 2)) T(line, tx, y, 12.5f, vhui::kMuted), y += 18;
    y += 8;
    for (const auto& line : wrapTo("LIVE shows the model itself, as the game draws it.", 12.5f, tw, 4)) T(line, tx, y, 12.5f, vhui::kSoft), y += 18;
}

// ---------------------------------------------------------------------------------------------------- the screen
void draw() {
    using namespace vhhub;
    ensureBuilt();
    ++g_frame;
    g_newPages = 0;
    if (g_pagesKind != g_kind) g_pages.clear(), g_pagesKind = g_kind;
    g_thumbPages.BeginFrame();
    const bool live = g_live && g_camOn && !flat(), wall = g_view == V_WALL && !g_live;
    const Rect view{kLeftW, kBar, kRightX - kLeftW, kBottomY - kBar};
    if (live) {  // the middle stays open: four opaque bands that overlap by a pixel, and a trace of alpha for the mouse
        R(0, 0, vhui::kRefW, kBar + 1, vhui::kBack);
        R(0, kBottomY - 1, vhui::kRefW, vhui::kRefH - kBottomY + 1, vhui::kBack);
        R(0, kBar, kLeftW + 1, kBottomY - kBar, vhui::kBack);
        R(kRightX - 1, kBar, vhui::kRefW - kRightX + 1, kBottomY - kBar, vhui::kBack);
        vinco::draw::fill({fx(view.x), fy(view.y), fx(view.w), fy(view.h)}, 0x00000006);
    } else vhui::ground();
    hitRect({0, 0, vhui::kRefW, vhui::kRefH}, HIT_STUDIO, kBase);

    // Top bar.
    R(0, 0, vhui::kRefW, kBar, vhui::kTop);
    R(0, kBar - 1, vhui::kRefW, 1, vhui::kLine);
    if (vhtheme::studio()) vhui::brandStripe(kBar);  // as under the menu's own header
    softR({20, 14, 36, 36}, vhui::kTrack, 6);
    TC("\xE2\x80\xB9", 38, 14, 36, 20, vhui::kText, 1);
    hitI({20, 14, 36, 36}, H_CLOSE);
    TC("Inspector", 72, 0, kBar, 22, vhui::kText);
    const float sx = 72 + width("Inspector", 22) + 16;
    TC(fit("Every model the game has shown you", 830 - sx, 13), sx, 2, kBar, 13, vhui::kMuted);
    vstudio::studioTabs(2);
    // From the right: what closes the screen, the spawns, what is shown, how it is shown.
    float x = vhui::kRefW - 24;
    TC("ESC closes", x, 0, kBar, 13, vhui::kMuted, 2);
    x -= width("ESC closes", 13) + 14;
    const bool sure = GetTickCount64() < g_clearUntil && !g_spawned.empty();
    const std::string clear = sure ? say("SURE?") : say("CLEAR SPAWNS") + (g_spawned.empty() ? "" : " \xC2\xB7 " + std::to_string(g_spawned.size()));
    const float cw = rawWidth(clear, 12) + 24;
    x -= cw;
    softR({x, 17, cw, 30}, sure ? alpha(vhui::kAmber, 0x34) : vhui::kTrack, vhui::kRadControl);
    TC(clear, x + cw / 2, 17, 30, 12, sure ? vhui::kAmber : g_spawned.empty() ? vhui::kDimText : vhui::kText, 1);
    hitI({x, 17, cw, 30}, H_CLEAR);
    const std::vector<Choice> what{{"PICTURES", H_PICTURES, flat() ? !g_3d : !g_live, false}, {"3D", H_3D, flat() && g_3d, !flat()}, {"LIVE", H_LIVE, g_live, flat()}};
    const std::vector<Choice> how{{"WALL", H_WALL, g_view == V_WALL, false}, {"LIST", H_LIST, g_view == V_LIST, false}};
    float ww = 6, hw = 6;
    for (const Choice& c : what) ww += choiceW(c, 12);
    for (const Choice& c : how) hw += choiceW(c, 12);
    x -= ww + 10;
    choices(x, 16, 32, what);
    x -= hw + 10;
    choices(x, 16, 32, how);

    if (wall) {
        drawRail({16, kTopY, 250, kEndY - kTopY});
        drawWall({282, kTopY, 1130, kEndY - kTopY});
        drawInspect({1428, kTopY, 476, kEndY - kTopY}, true);
    } else {
        drawList({16, kTopY, 484, kEndY - kTopY});
        if (live) drawLive();
        else drawStage({516, kTopY, 896, kEndY - kTopY}), drawLibraryCard({1436, 772, 468, kEndY - 772});
        drawInspect({1436, kTopY, 468, 756.f - kTopY}, false);
    }

    // Bottom bar.
    R(0, kBottomY, vhui::kRefW, vhui::kRefH - kBottomY, vhui::kTop);
    R(0, kBottomY, vhui::kRefW, 1, vhui::kLine);
    x = 24;
    x = cap(x, "NUM 7/9", "Kind");
    if (wall) x = cap(x, "NUM 4/6/8/2", "Tile"), x = cap(x, "NUM +/-", "Page");
    else x = cap(x, "NUM 8/2", "Model"), x = cap(x, "NUM 4/6", "Page");
    x = cap(x, "NUM 5", weapons() ? "Give it" : "Name it");
    if (!weapons()) x = cap(x, "NUM .", "No name only");
    x = cap(x, "NUM /", "Find");
    if (live) x = cap(x, "ARROWS  Z / X", "Turn / distance");
    else x = cap(x, "NUM *", wall ? "List" : "Wall");
    x = cap(x, "ESC", "Back");
    const float right = vhui::kRefW - 24;
    if (right - x > 120) TC(fit(g_status, right - x, 13), right, kBottomY, vhui::kRefH - kBottomY, 13, vhui::kSoft, 2);
}

// ---------------------------------------------------------------------------------------------------- input
void welcome() {  // what the open kind offers, until something happens
    g_status = weapons() ? "Pick a weapon. GIVE IT TO ME puts it into your inventory." : g_kind == VEHICLES ? "Pick a vehicle. The workshop takes it over from here."
                         : "Pick a model. LIVE shows it in the world in front of you.";
}
// Where a model is seen from first: a vehicle from the front, a weapon from its right side.
void firstLook() { g_orbit = weapons() ? vs3d::Orbit{20.f, 10.f} : vs3d::Orbit{145.f, 12.f}; }
void setKind(int k) {
    k = (k + kKinds) % kKinds;
    if (k == g_kind) return;
    g_kind = k;
    if (flat()) g_live = false;
    if (weapons() && g_show != F_PICTURE) g_show = F_ALL;
    g_turn = 0.f;
    firstLook();
    frameWhole(false);
    g_armedUntil = 0;
    g_selSince = GetTickCount64();
    welcome();
    ensureBuilt();
}
void open(int kind) {
    g_open = true;
    g_hubOpen = false;
    g_searchActive = false;
    g_searchOn = false;
    g_kind = std::clamp(kind, 0, kKinds - 1);
    firstLook();
    g_builtKind = -1;
    g_pages.clear();  // the pictures were given back when the menu or the studio was closed
    g_armedUntil = g_clearUntil = 0;
    if (weapons() && g_show != F_PICTURE) g_show = F_ALL;
    refreshCatalogPages();  // once: what the logger has seen since
    countKinds();
    g_selSince = GetTickCount64();
    welcome();
    sig(vhsignals::kMenu, "model inspector");
}
void close() { g_open = false; g_searchOn = false; }  // tick() gives the camera back and removes the model on show
void nameIt() {
    const Cell* c = weapons() ? nullptr : selected();
    if (c) openNameDialog(pageOf(g_kind), recOf(*c));  // -1: the dialog does not open
}
// The weapon workshop follows the weapon in your hands: an owned one is drawn first, one you do not own stays here.
void toWeaponWorkshop() {
    const WRow* w = selWeapon();
    if (!w) return;
    if (playerHasWeapon(me(), w->item)) {
        equipWeaponIfOwned(static_cast<int>(w - weaponRows().data()));
        return vstudio::goTo(3);
    }
    g_status = "The weapon workshop needs a weapon you own: GIVE IT TO ME first.";
}
void giveIt() {
    if (const WRow* w = selWeapon()) giveLibraryWeapon(static_cast<int>(w - weaponRows().data()));
}
void toggleLive() {
    if (flat()) { g_status = "LIVE shows people, animals and props. Vehicles and weapons have 3D."; return; }
    g_live = !g_live;
    if (g_live) g_status = "Live view ...";
    else welcome();
}
void becomeIt() {
    const Cell* c = g_kind == PEOPLE ? selected() : nullptr;
    if (!c || g_become.key) return;
    if (c->you) { g_status = "This is your own character."; return; }
    if (!g_labsEnabled) { g_status = "Becoming someone is a Lab: switch Labs on in Settings."; return; }
    if (myVehicle().valid()) { g_status = "Get out of the vehicle first."; return; }
    const ULONGLONG now = GetTickCount64();
    if (g_armedKey != c->key || now >= g_armedUntil) {
        g_armedKey = c->key, g_armedUntil = now + 6000;
        g_status = "Read the note, then press it again within 6 s.";
        return;
    }
    g_armedUntil = 0;
    g_live = false;
    g_become = {c->key, 0, now};
    g_status = "Asked the game for the person ...";
}
void toWorkshop() {
    const Cell* c = g_kind == VEHICLES ? selected() : nullptr;
    if (!c || g_takeCar.key) return;
    if (!g_allowLibrarySpawn) { g_status = "The workshop needs the vehicle in the world: switch spawning on in Settings first."; return; }
    g_takeCar = {c->key, GetTickCount64() + 4000};
    g_status = "Bringing the vehicle ...";
    spawnAndGetIn([&] { spawnLibraryRecord(VEHICLE_HANGAR_P, recOf(*c)); });
}
void showKey() {
    char hex[24];
    std::string text;
    if (const WRow* w = selWeapon()) {
        snprintf(hex, sizeof(hex), "0x%08X", w->item);
        text = std::string("Weapon key: ") + hex;
    } else if (const auto* r = record()) text = "Model key: " + r->model_hash;
    if (text.empty()) return;
    g_status = text;
    notify(text);
}
void clearSpawns() {
    if (g_spawned.empty()) { g_status = "Nothing was spawned in this session."; return; }
    if (!g_labsEnabled) { g_status = "Clearing the spawns is a Lab: switch Labs on in Settings."; return; }
    const ULONGLONG now = GetTickCount64();
    if (now >= g_clearUntil) { g_clearUntil = now + 5000; g_status = "Press it again: everything you spawned in this session goes."; return; }
    g_clearUntil = 0;
    deleteMySpawns();
    g_status = "Your spawns were cleared.";
}
void setView(int view) {
    g_view = view;
    if (g_live) welcome();
    g_live = false;
    g_restSince = GetTickCount64();
}
void turnPage(int by) {
    const int step = g_view == V_WALL && !g_live ? perPage() : g_rows, n = static_cast<int>(g_items.size());
    const int to = g_sel + by * step;
    if (to >= 0 && to < n) return select(to);
    if (by > 0 && g_sel / step < (n - 1) / step) return select(n - 1);  // a short last page
    if (by < 0 && g_sel / step > 0) return select(0);
}
void click(int arg) {
    if (arg != H_FIND) g_searchOn = false;
    switch (arg) {
        case H_LIVE: return toggleLive();
        case H_PICTURES:
            if (g_live) welcome();
            g_live = false;
            if (flat()) g_3d = false, g_about.next = 0;
            return;
        case H_3D:
            if (!flat()) { g_status = "3D has vehicles and weapons. People, animals and props have LIVE."; return; }
            g_3d = true;
            if (!vs3d::canTurn()) g_status = vs3d::noModule();
            g_about.next = 0;
            return;
        case H_NAME: return nameIt();
        case H_SPAWN: {
            const Cell* c = selected();
            if (!c) return;
            if (weapons()) return giveIt();
            if (c->you) { g_status = "This is your own character's model: spawning it is locked."; return; }
            return spawnLibraryRecord(pageOf(g_kind), recOf(*c));
        }
        case H_KEY: return showKey();
        case H_WALL: return setView(V_WALL);
        case H_LIST: return setView(V_LIST);
        case H_FIND: g_searchOn = true; return;
        case H_FINDCLEAR: return searchClear();
        case H_PREV: return turnPage(-1);
        case H_NEXT: return turnPage(1);
        case H_CLEAR: return clearSpawns();
        case H_BECOME: return becomeIt();
        case H_BODYBACK: g_live = false; return backToStoryCharacter(false);
        case H_WORKSHOP: return weapons() ? toWeaponWorkshop() : toWorkshop();
        case H_SHOWALL: searchClear(); return showOnly(F_ALL);
        case H_WHOLE: return frameWhole(false);
        case H_HEAD: return frameWhole(true);
        default: break;
    }
    if (arg >= H_ROW) return select(arg - H_ROW);
    if (arg >= H_PAINT && arg < H_PAINT + 8) { g_paint = arg - H_PAINT; return; }
    if (arg >= H_SIZE && arg < H_SIZE + 3) { g_size = arg - H_SIZE; g_restSince = GetTickCount64(); return; }
    if (arg >= H_SORT && arg < H_SORT + kSorts) { g_sort = arg - H_SORT; return arrange(selKey()); }
    if (arg >= H_SHOW && arg < H_SHOW + kShows) return showOnly(arg - H_SHOW);
    if (arg >= H_KIND && arg < H_KIND + kKinds) setKind(arg - H_KIND);
}
// LIVE: the mouse on the open middle. Drag turns and lifts, the wheel changes the distance.
bool liveMouse(int wheel) {
    static bool held = false, wasDown = false;
    static float lastX = 0.f, lastY = 0.f;
    float mx = 0.f, my = 0.f;
    const bool down = keyDownRaw(VK_LBUTTON);
    if (!overlayMousePosition(&mx, &my)) { held = false, wasDown = down; return false; }
    mx *= vhui::kRefW, my *= vhui::kRefH;
    const bool inside = mx > kLeftW && mx < kRightX && my > kBar && my < kEndY - 46;
    if (down && !wasDown && inside) held = true, lastX = mx, lastY = my;
    if (!down) held = false;
    wasDown = down;
    if (held) {
        g_turn = std::fmod(g_turn - (mx - lastX) * 0.35f, 360.f);
        g_height = std::clamp(g_height + (my - lastY) * 0.006f, -2.f, 12.f);
        lastX = mx, lastY = my;
    }
    if (!wheel || !inside) return false;
    g_dist = std::clamp(g_dist * (wheel > 0 ? 0.88f : 1.f / 0.88f), 0.6f, 60.f);
    return true;
}
void input() {
    const int wheel = overlayTakeMouseWheel();
    const bool wall = g_view == V_WALL && !g_live;
    if (take(actSearch)) g_searchOn = !g_searchOn.load();
    if (take(actPageAfter)) setKind(g_kind + 1);
    if (take(actPageBefore)) setKind(g_kind - 1);
    if (take(actLauncher)) setView(g_view == V_WALL ? V_LIST : V_WALL);
    if (take(actNextPart) && !weapons()) showOnly(g_show == F_NONAME ? F_ALL : F_NONAME);
    const int across = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0), down = (take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0);
    int pages = (take(actGroupAfter) ? 1 : 0) - (take(actGroupBefore) ? 1 : 0) + (take(actPin) ? 1 : 0) - (take(actRowKey) ? 1 : 0);
    int move = down * (wall ? grid().cols : 1);
    if (wall) move += across;
    else pages += across;
    bool used = false;
    if (flat() && g_3d && g_r3.w > 0) {  // the 3D model: the mouse turns it, the wheel over it zooms
        used = vs3d::orbitInput(g_orbit, g_r3, wheel);
        if (!g_searchOn) vs3d::orbitKeys(g_orbit, keyOf(VK_LEFT) == actNone && keyOf(VK_RIGHT) == actNone);  // as second keys of the menu the arrows choose
    }
    if (g_live && g_camOn) used = liveMouse(wheel) || used;
    if (wheel && !used) (wall ? pages : move) += (wheel > 0 ? -1 : 1) * (wall ? 1 : 3);
    if (pages) turnPage(pages > 0 ? 1 : -1);
    if (move) {
        const int to = g_sel + move, n = static_cast<int>(g_items.size());
        if (!wall || (to >= 0 && to < n)) select(to);
        else if (to >= n && g_sel / grid().cols < (n - 1) / grid().cols) select(n - 1);  // a short last row
    }
    if (take(actChoose)) weapons() ? giveIt() : nameIt();
    if (g_live && g_camOn) {
        if (keyDownRaw(VK_LEFT)) g_turn -= 5.f;
        if (keyDownRaw(VK_RIGHT)) g_turn += 5.f;
        if (keyDownRaw(VK_UP)) g_height = std::min(g_height + 0.1f, 12.f);
        if (keyDownRaw(VK_DOWN)) g_height = std::max(g_height - 0.1f, -2.f);
        if (keyDownRaw('Z') && !g_searchOn) g_dist = std::max(g_dist * 0.94f, 0.6f);
        if (keyDownRaw('X') && !g_searchOn) g_dist = std::min(g_dist * 1.06f, 60.f);
    }
    // Back, one step at a time; with nothing left to step back from the menu closes the studio.
    const bool steps = g_searchOn.load() || !searchText().empty() || g_live;
    if (steps && take(actBack)) {
        if (g_searchOn.load()) g_searchOn = false;  // the words stay
        else if (!searchText().empty()) searchClear();
        else g_live = false, welcome();
    }
}
}  // namespace istudio
