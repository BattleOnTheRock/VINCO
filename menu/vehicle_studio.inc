// Vehicle workshop studio: the car keeps the whole stage, everything else sits on a shelf below it (2026-12-22, design C
// "Showroom-Regal"; the first version of 2026-12-21 had three columns). This file is also the shell of the studios: the
// chips VEHICLE / WEAPON / CHARACTER / INSPECT, the hooks into the menu (draw, input, click, tick, Esc).
//
//   stage   the car: its catalogue picture (PICTURES, the default), the 3D model of VincoStudio.dll (3D) or the game's own
//           picture through a hole in the menu (LIVE [Lab]): a script camera around the vehicle you sit in. Nothing is
//           drawn by the menu there, so LIVE costs no menu time; the camera calls are the ones Freecam uses (confirmed in
//           game 2026-12-19).
//   shelf   seven part groups, the group's lists (the places of the car, made for its model in menu.cpp: wsBuildLists), the
//           parts of a list as tiles, one per name. Several parts can have the same name; FIT tries them one after the
//           other, the model's own first (wsPut, the game's own add), and stops at the one that is on the car 0.45 s later.
//   visit   what was fitted here, one entry per slot with the part that was in it before. Undo puts that part back (or
//           takes the new one off when the slot was empty); "As before" does the same for a moment and fits it again.
//
// The shelf design, the camera views, undo and "As before" are of 2026-12-22 and untested in game too.
//
// At a place of the game (2026-12-27): the same screen, opened beside a repair shop's own menu, and the wardrobe beside a clothes shop's
// (studio_place.inc). g_site is the one switch for it: no chips to the other studios, LIVE from the start, and here a bill
// (workshop_bill.inc). While it is NOWHERE nothing of that shows and the studios are what they are from the menu.
//
// No row, page or setting is replaced: the Vehicle Workshop list stays as it is. Untested in game on the day it was
// written; the live view is a Lab switch and falls back to the picture when the camera cannot be made.
namespace vhgs { vinco::ScreenPlace screenPlace(const Vector3& at); }
namespace vhgs { extern int g_moneyWidget, g_compassWidget, g_mirrorWidget, g_designMore[12], g_flightWidget, g_actionWidget, g_cabinWidget, g_carriedWidget, g_clockWidget, g_findsWidget, g_statusStory, g_mirrorLook; extern bool g_talkSheet; }
namespace vhgs { extern int g_minimap; }  // minimap_widget.inc
namespace vhsaves { bool may(const char* what, std::string* why); bool payLater(int64_t amount, bool account, uint32_t ticket, std::string* why); }  // save_pages.inc
namespace vstudio { void studioTabs(int on); std::wstring id3d(const std::string& shown); }  // the strip that leads from one studio to the others
namespace vstudio {
int g_site = onsite::NOWHERE;  // the place of the game a studio stands at
bool atPlace() { return g_site != onsite::NOWHERE; }
// LIVE is a Lab from the menu, where it can be opened anywhere. At a place it needs none: its camera calls are Freecam's and were seen in the
// game (release test 2026-12-24, both studios), you stand or sit still there, and without a camera the pictures come back by themselves.
bool liveMay() { return g_labsEnabled || atPlace(); }
template <class Text> void chipButton(const vhhub::Rect& r, const Text& s, bool on, uint32_t tone, int arg);
}
#include "studio3d.inc"         // the optional 3D preview (VincoStudio.dll)
#include "wardrobe_studio.inc"  // the second studio screen; it shares this file's hooks into the menu
#include "wardrobe_salon.inc"   // its pages "Hair" and "Tattoos", closed until they were seen in the game
#include "wardrobe_street.inc"  // and "Street clothes", closed as well
#include "inspect_studio.inc"   // the third: people, animals and props to look at and name
#include "launch_screen.inc"     // the start menu's measuring screen: runs from tick() below

namespace vstudio {
// ---------------------------------------------------------------------------------------------------- the shell
// Studios: 0 vehicle, 1 wardrobe (lights the CHARACTER chip), 2 inspect, 3 weapon, 4 character. The first three are drawn
// through this file. Weapon and character are screens of their own with their own hooks in menu.cpp; this file compiles
// without them. Set the two pointers after all studio files are included; while one is null its chip is dimmed and says
// "coming". goTo() closes this screen before it calls them.
void (*g_openWeapon)() = nullptr;            // wpstudio::open
void (*g_openCharacter)(int tab) = nullptr;  // cstudio::open, tab 0 = Wardrobe, 1 = Body
// The studio that is a screen of its own and open now (3, 4; 0 none), and closing it: set where the pointers above are.
int (*g_ownScreen)() = [] { return 0; };
void (*g_closeOwnScreens)() = [] {};
bool otherOpen() { return wstudio::g_open || istudio::g_open; }

constexpr int kGroups = vinco::carparts::kTileCount;  // in the order of carparts::Tile
const char* const kGroupName[kGroups] = {"Paint & wraps", "Wheels", "Body", "Lights & glass", "Interior", "Performance", "Extras"};
const char* const kGroupHint[kGroups] = {"Colours, finishes, liveries", "Rims, tyres, sizing", "Bumpers, hoods, exhausts, skirts",
                                         "Headlights, tint, windscreen", "Seats, trim, cages", "Engine, brakes, nitrous",
                                         "Plates, sirens and the rest"};
// The camera's views. yaw as the 3D model counts it (180 = nose towards you, 270 = side with the nose to the right), the
// point looked at in metres from the vehicle's centre (right, forward, up; a normal car, not this model's real size).
enum { V_FRONT, V_SIDE, V_REAR, V_WHEEL, V_INTERIOR, V_FREE, kViews };
struct ViewDef { const char* name; float yaw, pitch, dist, ox, oy, oz, fov; };
constexpr ViewDef kView[kViews] = {{"Front", 205.f, 9.f, 6.2f, 0.f, 0.f, 0.2f, 45.f},
                                   {"Side", 270.f, 4.f, 6.6f, 0.f, 0.f, 0.2f, 45.f},
                                   {"Rear", 335.f, 10.f, 6.2f, 0.f, 0.f, 0.2f, 45.f},
                                   {"Wheel", 255.f, 5.f, 2.3f, 0.9f, 1.35f, -0.25f, 45.f},
                                   {"Interior", 0.f, 16.f, 1.1f, 0.f, 0.75f, 0.3f, 62.f},
                                   {"Free turn", 225.f, 12.f, 6.4f, 0.f, 0.f, 0.2f, 45.f}};
constexpr int kGroupView[kGroups] = {V_SIDE, V_WHEEL, V_FRONT, V_FRONT, V_SIDE, V_FRONT, V_REAR};  // LIVE follows the group until you pick a view
constexpr float kBaseZoom = 1.45f;  // vs3d::Orbit's resting zoom

int g_last = 0;  // the studio used last (numbers above)
bool g_open = false, g_live = false, g_camOn = false, g_3d = false;
vs3d::Orbit g_orbit;             // 3D and LIVE: where you look from, turned with the mouse
int g_view = V_SIDE;
bool g_viewPicked = false;       // you chose a view: the group no longer moves the camera
int g_paint3d = -1;              // vs3d::kPaints; -1: the paint of the car you sit in
unsigned g_ownPaint = 0;         // 0x01RRGGBB, 0: the game names no colour for what is on it
unsigned g_ownRims = 0;          // the rims', the same way
vs3d::Preview g_tryOn;           // 3D: the tile that is shown on the model before it is fitted
int g_group = 0, g_catSel = 0, g_partSel = 0, g_cam = -1;
int g_catFirst = 0, g_partFirst = 0;    // where the two rows of the shelf start
std::vector<int> g_groupOf;             // per category of g_wsCategories
std::vector<int> g_cats;                // the categories of the open group
std::vector<int> g_uniques;             // per category: different names in it
// One tile: a part name of one list. c1, c2: its colour(s) as RRGGBBFF where the data or the name says so, else 0.
struct Name { std::string name; std::vector<uint32_t> items; int cat = -1; uint32_t c1 = 0, c2 = 0; };
std::vector<Name> g_names;              // the open list, or what the search found
int g_builtCat = -1;
std::unordered_set<uint32_t> g_fitted;  // what the vehicle carries now (VINCOHook getVehicleParts), read once a second
bool g_partsReadable = false;
int g_trackers = 0;
bool g_stolen = false;
ULONGLONG g_nextRead = 0;
struct Try { bool active = false; Vehicle v; std::vector<uint32_t> items; size_t i = 0; int slot = 0; uint32_t before = 0; ULONGLONG due = 0; std::string name, key; int back = 0; bool threw = false; } g_try;  // back, threw: a version took wheels or body with it
struct Check { bool active = false; Vehicle v; uint32_t item = 0, before = 0; int slot = 0; ULONGLONG due = 0; std::string name, key; } g_check;  // one version: the Workshop page fits and judges it
const char* const kIdle = "Pick a group, a list and a part. NUM 5 or a click on FIT puts it on the car.";
std::string g_status = kIdle;
int g_tone = 0;  // the status line: 0 plain, 1 working, 2 done, 3 not possible
// "Part name: what happened": the language tables translate both sides of a colon on their own.
void say(std::string s, int tone = 0) { g_status = std::move(s); g_tone = tone; }

// Fitted in this visit: one entry per slot. Some parts change other slots too (a performance build, a body kit): `also`
// holds those, found by comparing the vehicle's part list from before the fit with the one after it.
struct Side { int slot = 0; uint32_t was = 0, now = 0; };
struct Fit { std::string name; uint32_t item = 0; int slot = 0; uint32_t before = 0; bool forced = false; std::vector<Side> also; };
std::vector<Fit> g_visit;
Vehicle g_visitOn;
uint32_t g_hider = 0, g_shower = 0;  // the kind of paint that may hide a new colour, and one this car offers that shows it; 0: none (lookAtColour)
std::unordered_set<std::string> g_refused;  // "list/name" the game did not put on this vehicle
// At a place (workshop_bill.inc).
void siteBegin(int place), siteEnd(), tickBill(bool here), pay(), orderRepair(), leaveOrAsk();
bool undoRuns(), forSaleHere(const WsCategory& c, const WsVehiclePart& p);
void placeTaken(int slot, uint32_t item);
bool g_toggleBefore = false, g_peek = false, g_isBefore = false;  // the switch, NUM 0 held, what the car shows
ULONGLONG g_nextSwitch = 0, g_backCheck = 0;

// Find a part: typed in onKey, read by the script.
std::atomic<bool> g_findActive{false};
std::mutex g_findLock;
std::string g_findText;       // under the lock
std::atomic<int> g_findRev{0};
int g_findBuilt = 0;
std::string g_find;           // what g_names was searched for; empty: the open list
bool g_findCut = false;       // more hits than tiles are made for
constexpr size_t kFindMost = 600;

// The colour of a part, only where it is really known: the data's own swatch, or a colour word in the name of a flame or a
// tint. The data uses one grey for all decals and one for all upholstery; those say nothing and count as unknown.
uint32_t swatchOf(const std::string& s) {
    if (s.size() != 7 || s[0] != '#' || s == "#20202C" || s == "#1E2127") return 0;
    return (static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 16)) << 8) | 0xFF;
}
bool endsWith(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}
uint32_t colourOfName(const std::string& name) {
    static const struct { const char* word; uint32_t c; } kWords[] = {
        {"Yellow", 0xF2D21FFF}, {"White", 0xF1F3F5FF}, {"Violet", 0x7F3FBFFF}, {"Red", 0xC8202BFF}, {"Purple", 0x6A1FA8FF}, {"Pink", 0xF0509CFF},
        {"Lime Green", 0x8FD92BFF}, {"Green", 0x1F8A45FF}, {"Orange", 0xE9701FFF}, {"Blue", 0x1F55C0FF}, {"Black", 0x16171AFF}};
    if (!endsWith(name, " flame") && !endsWith(name, " Tint")) return 0;
    for (const auto& w : kWords) if (name.rfind(w.word, 0) == 0) return w.c;
    return 0;
}
void addPart(std::vector<Name>& to, std::unordered_map<std::string, size_t>& at, const WsVehiclePart& p, int cat) {
    const auto it = at.find(p.name);
    const bool carColour = p.name.rfind("Body Color", 0) == 0 || p.name.rfind("Rim Color", 0) == 0 || p.name == "Painted";  // the car's own colour
    const uint32_t c = carColour ? 0 : swatchOf(p.swatch);
    if (it == at.end()) {
        at.emplace(p.name, to.size());
        Name n;
        n.name = p.name, n.items = {p.item}, n.cat = cat, n.c1 = c ? c : colourOfName(p.name);
        to.push_back(std::move(n));
        return;
    }
    Name& n = to[it->second];
    n.items.push_back(p.item);
    if (c && !n.c1) n.c1 = c;
    else if (c && c != n.c1 && !n.c2) n.c2 = c;
}
int g_listsBuilt = 0, g_listsSeen = 0;  // counted up when the lists were made anew for another model
void buildGroup() {
    if (g_listsSeen != g_listsBuilt) g_listsSeen = g_listsBuilt, g_groupOf.clear();
    if (g_groupOf.size() != g_wsCategories.size()) {
        g_groupOf.clear();
        g_uniques.clear();
        for (const auto& c : g_wsCategories) {
            g_groupOf.push_back(static_cast<int>(vinco::carparts::tileOf(c.place)));
            std::unordered_set<std::string> names;
            for (size_t i = c.first; i < c.first + c.count; ++i) if (forSaleHere(c, g_wsVehicleParts[i])) names.insert(g_wsVehicleParts[i].name);
            g_uniques.push_back(static_cast<int>(names.size()));
        }
    }
    g_cats.clear();
    for (size_t i = 0; i < g_groupOf.size(); ++i) if (g_groupOf[i] == g_group && g_uniques[i]) g_cats.push_back(static_cast<int>(i));
    g_catSel = std::clamp(g_catSel, 0, std::max(0, static_cast<int>(g_cats.size()) - 1));
    g_builtCat = -1;
}
bool isFitted(const Name& n) {
    for (uint32_t item : n.items) if (g_fitted.count(item)) return true;
    return false;
}
int visitIndex(const Name& n) {
    for (size_t i = 0; i < g_visit.size(); ++i) if (std::find(n.items.begin(), n.items.end(), g_visit[i].item) != n.items.end()) return static_cast<int>(i);
    return -1;
}
std::string keyOf(const Name& n) { return std::to_string(n.cat) + "/" + n.name; }
void buildNames() {
    std::string text;
    const int rev = g_findRev.load();
    if (rev != g_findBuilt) {
        g_findBuilt = rev;
        { std::lock_guard<std::mutex> lock(g_findLock); text = lowerCopy(g_findText); }
        if (text != g_find) { g_find = text; g_builtCat = -1; }
    }
    if (!g_find.empty()) {  // every list, once per change of the text
        if (g_builtCat == -2) return;
        g_builtCat = -2;
        g_names.clear();
        g_partSel = g_partFirst = 0;
        g_findCut = false;
        std::vector<std::string> words;
        for (size_t i = 0; i < g_find.size();) {
            const size_t e = std::min(g_find.find(' ', i), g_find.size());
            if (e > i) words.push_back(g_find.substr(i, e - i));
            i = e + 1;
        }
        if (words.empty()) return;
        for (size_t ci = 0; ci < g_wsCategories.size() && !g_findCut; ++ci) {
            const WsCategory& c = g_wsCategories[ci];
            const std::string label = textcore::searchable(c.label) + " ";
            std::unordered_map<std::string, size_t> at;
            for (size_t i = c.first; i < c.first + c.count; ++i) {
                const std::string where = label + textcore::searchable(g_wsVehicleParts[i].name);
                bool all = true;
                for (const auto& w : words) all = all && where.find(w) != std::string::npos;
                if (!all || !forSaleHere(c, g_wsVehicleParts[i])) continue;
                if (g_names.size() >= kFindMost) { g_findCut = true; break; }
                addPart(g_names, at, g_wsVehicleParts[i], static_cast<int>(ci));
            }
        }
        return;
    }
    const int cat = g_cats.empty() ? -1 : g_cats[static_cast<size_t>(g_catSel)];
    if (cat == g_builtCat) return;
    g_builtCat = cat;
    g_names.clear();
    g_partSel = g_partFirst = 0;
    if (cat < 0) return;
    const WsCategory& c = g_wsCategories[static_cast<size_t>(cat)];
    std::unordered_map<std::string, size_t> at;
    for (size_t i = c.first; i < c.first + c.count; ++i) if (forSaleHere(c, g_wsVehicleParts[i])) addPart(g_names, at, g_wsVehicleParts[i], cat);
    for (size_t i = 0; i < g_names.size(); ++i) if (isFitted(g_names[i])) { g_partSel = static_cast<int>(i); break; }  // start at the part on the car
}
void findClear() {
    g_findActive = false;
    { std::lock_guard<std::mutex> lock(g_findLock); g_findText.clear(); }
    ++g_findRev;
}
bool searching() {  // words are in the field, also those that no list was searched for yet
    std::lock_guard<std::mutex> lock(g_findLock);
    return !g_findText.empty();
}
// In onKey (menu.cpp): typing into "Find a part". The numpad and F4 stay menu keys. True when used.
bool searchKey(DWORD vk, BYTE scanCode) {
    if (!g_open || !g_findActive.load()) return false;
    if (vk == VK_RETURN) { g_findActive = false; return true; }
    std::lock_guard<std::mutex> lock(g_findLock);
    if (vk == VK_ESCAPE) { g_findText.clear(); g_findActive = false; ++g_findRev; return true; }
    if (vk == VK_BACK) { popUtf8(g_findText); ++g_findRev; return true; }
    const std::string typed = typedUtf8(vk, scanCode);
    if (typed.empty()) return false;
    if (g_findText.size() + typed.size() <= 32) g_findText += typed, ++g_findRev;
    return true;
}
void setView(int view, bool picked) {
    g_view = view;
    g_viewPicked = g_viewPicked || picked;
    g_orbit.yaw = kView[view].yaw, g_orbit.elevation = kView[view].pitch, g_orbit.zoom = kBaseZoom;
    g_orbit.movedAt = GetTickCount64();
}
void setGroup(int g) {
    if (!g_find.empty() || g_findActive) findClear();
    g_group = (g + kGroups) % kGroups;
    g_catSel = g_catFirst = 0;
    buildGroup();
    if (!g_viewPicked) setView(g_3d && kGroupView[g_group] == V_WHEEL ? V_SIDE : kGroupView[g_group], false);  // the 3D model has no wheel view
}
void setList(int i) {
    if (!g_find.empty() || g_findActive) findClear();
    const int n = static_cast<int>(g_cats.size());
    if (n) g_catSel = ((i % n) + n) % n;
}
// Opens the list of a place on its tile, wherever it stands there; g_names holds its parts at once, not with the next picture. False: there
// is no such list for this vehicle, and nothing changes.
bool openPlace(uint32_t place) {
    const int tile = static_cast<int>(vinco::carparts::tileOf(place));
    if (tile < 0 || std::none_of(g_wsCategories.begin(), g_wsCategories.end(), [&](const WsCategory& c) { return c.place == place; })) return false;
    setGroup(tile);
    for (size_t i = 0; i < g_cats.size(); ++i)
        if (g_wsCategories[static_cast<size_t>(g_cats[i])].place == place) return setList(static_cast<int>(i)), buildNames(), true;
    return false;
}
uint32_t g_openAt = 0;  // the place whose list is to be open as soon as the lists of this vehicle are there (openAt)
void openWanted() {
    if (g_openAt && g_wsListsFor == wsModelId(myVehicle())) openPlace(std::exchange(g_openAt, 0));
}
// The vehicle's part list. False when it cannot be read.
bool partsOn(const Vehicle& v, std::unordered_set<uint32_t>& out) {
    out.clear();
    uint32_t parts[512];
    const int n = getVehicleParts(v, parts, 512);
    if (n < 0) return false;
    out.insert(parts, parts + std::min(n, 512));
    return true;
}
constexpr uint32_t kRimColours = 0xE3BFB1AC;  // the place "Rim colours" of game/carparts.cpp
// The first paint of the car, as the game names its colour: a paint of its own before a ready mix.
void readPaint() {
    g_ownPaint = g_ownRims = 0;
    for (const uint32_t item : g_fitted) if (!g_ownRims && vinco::carcare::placeOf(item) == kRimColours) g_ownRims = wsPaintOf(item);
    for (const uint32_t place : {joaat("paint1_colour"), joaat("paint1_premix")})
        for (const uint32_t item : g_fitted)
            if (!g_ownPaint && vinco::carcare::placeOf(item) == place) g_ownPaint = wsPaintOf(item);
}
unsigned paint3d() { return g_paint3d >= 0 ? vs3d::kPaints[g_paint3d] : g_ownPaint ? g_ownPaint & 0xFFFFFFu : vs3d::kPaints[0]; }
// What the 3D model shows: the car with its parts, and the tile that is meant tried on.
struct OnModel { std::vector<uint32_t> items; unsigned paint = 0, rims = 0; vhlang::Shown say; };
OnModel onModel() {
    OnModel m{{g_fitted.begin(), g_fitted.end()}, paint3d(), g_ownRims, {}};
    std::sort(m.items.begin(), m.items.end());
    m.say = vhlang::shown(!g_partsReadable ? "The model as sold: the parts of your car cannot be read." : g_paint3d < 0 && !g_ownPaint ? "Your car with its parts. The game does not name its colour." : "Your car with the parts it carries.");
    const int tile = g_tryOn.shown(g_partSel, static_cast<uint64_t>(g_builtCat + 2), joaat(wsModelId(myVehicle()).c_str()), m.items);
    if (!g_partsReadable || g_isBefore || g_try.active || g_check.active || tile < 0 || tile >= static_cast<int>(g_names.size()) || isFitted(g_names[static_cast<size_t>(tile)])) return m;
    const Name& n = g_names[static_cast<size_t>(tile)];
    uint32_t item = n.items.front();
    for (const uint32_t i : n.items) if (vinco::studioparts::changesVehicle(i)) { item = i; break; }
    const uint32_t place = vinco::carcare::placeOf(item);
    const bool paint = place == joaat("paint1_colour") || place == joaat("paint1_premix"), rims = place == kRimColours;
    const unsigned colour = paint || rims ? wsPaintOf(item) : 0;
    if (!colour && !vinco::studioparts::changesVehicle(item)) return m.say = vhlang::shown(n.name + ": the model cannot show it. Fit it and look at LIVE."), m;
    if (paint) m.paint = colour & 0xFFFFFFu;
    if (rims) m.rims = colour;
    if (place) m.items.erase(std::remove_if(m.items.begin(), m.items.end(), [place](uint32_t on) { return vinco::carcare::placeOf(on) == place; }), m.items.end());
    m.items.insert(std::lower_bound(m.items.begin(), m.items.end(), item), item);
    m.say = vhlang::shown(n.name + ": tried on, not fitted yet.");
    return m;
}
void lookAtColour(const std::unordered_set<uint32_t>& parts);
void readFitted() {
    g_fitted.clear();
    g_partsReadable = false;
    g_trackers = 0;
    const Vehicle v = myVehicle();
    if (!v.valid()) return void(g_hider = g_shower = 0);
    g_stolen = VEHICLE::IS_VEHICLE_STOLEN(v) != FALSE;
    g_partsReadable = partsOn(v, g_fitted);
    if (!g_isBefore) lookAtColour(g_fitted);
    for (uint32_t item : g_fitted) g_trackers += svc::isTracker(item);
    readPaint();
}
std::unordered_set<uint32_t> g_snap;  // the part list right before the fit under way
bool g_snapped = false;
std::vector<Side> sidesOf(const Vehicle& v, int ownSlot, uint32_t item) {
    std::vector<Side> out;
    std::unordered_set<uint32_t> now;
    if (!g_snapped || !partsOn(v, now)) return out;
    const auto at = [&](int slot) -> Side* {
        if (slot && slot == ownSlot) return nullptr;
        if (slot) for (Side& s : out) if (s.slot == slot) return &s;  // the game names no place: an entry of its own
        out.push_back({slot, 0, 0});
        return &out.back();
    };
    for (uint32_t i : g_snap) if (!now.count(i)) if (Side* s = at(wsSlotOf(i))) s->was = i;
    for (uint32_t i : now) if (!g_snap.count(i) && i != item) if (Side* s = at(wsSlotOf(i))) s->now = i;
    if (out.size() > 40) { logLine("VINCO: workshop studio: this fit changed more than 40 other slots; undo covers its own slot only"); out.clear(); }
    if (out.empty()) return out;
    std::string what;
    for (size_t i = 0; i < out.size() && i < 8; ++i) {
        const Side& s = out[i];
        what += (i ? ", " : ": ") + (s.slot ? vinco::carparts::placeName(static_cast<uint32_t>(s.slot)) : std::string("no place")) + " " + wsVehiclePartName(s.was) + " -> " + wsVehiclePartName(s.now);
    }
    logLine(("VINCO: workshop studio: this fit changed " + std::to_string(out.size()) + " other slots too; undo covers them" + what).c_str());
    return out;
}

// ---------------------------------------------------------------------------------------------------- fitting and undo
void fitItem(const Vehicle& v, uint32_t item) { wsPut(v, item); }
void removeItem(const Vehicle& v, uint32_t item) { wsTake(v, item); }
// The Workshop page's own list ("Remove the parts I fitted") stays in step with this screen.
void remember(const Vehicle& v, uint32_t item) {
    wsKeepBefore(v);
    if (std::find(g_wsFittedVehicle.begin(), g_wsFittedVehicle.end(), item) == g_wsFittedVehicle.end()) g_wsFittedVehicle.push_back(item);
}
void forget(uint32_t item) { g_wsFittedVehicle.erase(std::remove(g_wsFittedVehicle.begin(), g_wsFittedVehicle.end(), item), g_wsFittedVehicle.end()); }
// The slot's part of before this visit back on the car; an empty slot is made empty again. The other way round: refit.
void restore(const Fit& f) {
    if (f.slot && f.before) fitItem(g_visitOn, f.before);
    else removeItem(g_visitOn, f.item);
    for (const Side& s : f.also) s.was ? fitItem(g_visitOn, s.was) : removeItem(g_visitOn, s.now);
}
void refit(const Fit& f) {
    fitItem(g_visitOn, f.item);
    for (const Side& s : f.also) s.now ? fitItem(g_visitOn, s.now) : removeItem(g_visitOn, s.was);
}
bool comparable(const Fit& f) { return f.slot && !f.forced; }  // a forced part would not come back through the normal fit
int comparables() { int n = 0; for (const Fit& f : g_visit) n += comparable(f); return n; }
bool visitCar() { return g_visitOn.valid() && ENTITY::DOES_ENTITY_EXIST(g_visitOn); }
void noteFit(const Vehicle& v, const std::string& name, uint32_t item, int slot, uint32_t before, bool forced) {
    if (g_visitOn != v) return;  // another vehicle by now
    remember(v, item);
    if (atPlace()) placeTaken(slot, item);
    std::vector<Side> also = sidesOf(v, slot, item);
    for (size_t i = 0; i < g_visit.size(); ++i) {
        Fit& f = g_visit[i];
        if (slot ? f.slot != slot : f.item != item) continue;
        if (f.item != item) forget(f.item);
        for (const Side& s : also) {
            if (!s.slot) {  // came with an earlier fit and went with this one: nothing to bring back
                const auto came = std::find_if(f.also.begin(), f.also.end(), [&](const Side& o) { return !o.slot && s.was && o.now == s.was; });
                if (came != f.also.end()) f.also.erase(came);
                else f.also.push_back(s);
                continue;
            }
            // what was there before the visit stays what undo brings back
            const auto known = std::find_if(f.also.begin(), f.also.end(), [&](const Side& o) { return o.slot == s.slot; });
            if (known == f.also.end()) f.also.push_back(s);
            else known->now = s.now;
        }
        f.also.erase(std::remove_if(f.also.begin(), f.also.end(), [](const Side& s) { return s.was == s.now; }), f.also.end());
        if (slot && f.before == item && f.also.empty()) {  // the part of before is back: nothing left to undo
            forget(item);
            g_visit.erase(g_visit.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
        f.name = name, f.item = item, f.forced = f.forced || forced;
        return;
    }
    if (slot && before == item && also.empty()) return forget(item);
    g_visit.push_back({name, item, slot, before, forced, std::move(also)});
}
void undoEntry(int i) {
    if (i < 0 || static_cast<size_t>(i) >= g_visit.size()) return;
    if (g_try.active || g_check.active) return say("One moment: a part is still being fitted.", 1);
    Fit f = g_visit[static_cast<size_t>(i)];
    for (size_t k = static_cast<size_t>(i) + 1; k < g_visit.size(); ++k)  // a later part sits in a slot this one had changed: it stays, and its own undo goes further back
        for (size_t a = 0; a < f.also.size();) {
            if (!f.also[a].slot || f.also[a].slot != g_visit[k].slot) { ++a; continue; }
            g_visit[k].before = f.also[a].was;
            f.also.erase(f.also.begin() + static_cast<std::ptrdiff_t>(a));
        }
    if (!visitCar()) { g_visit.clear(); return say("The vehicle is gone: nothing to undo.", 3); }
    if (!g_isBefore || !comparable(f)) restore(f);
    forget(f.item);
    g_visit.erase(g_visit.begin() + i);
    if (!comparables()) g_toggleBefore = g_peek = g_isBefore = false;
    g_nextRead = GetTickCount64() + 500;
    const std::string was = f.before ? wsVehiclePartName(f.before) : std::string();
    logLine(("VINCO: workshop studio: undo " + f.name + " (" + wsHex(f.item) + "): " + (f.slot && f.before ? "back to " + was + " (" + wsHex(f.before) + ")" : std::string("taken off"))).c_str());
    say(f.name + (f.slot && f.before ? ": undone, the part of before is back." : ": undone, it is off the car."), 2);
}
void undoAll() {
    if (g_try.active || g_check.active) return say("One moment: a part is still being fitted.", 1);
    const size_t n = g_visit.size();
    if (n && visitCar())
        for (size_t i = n; i-- > 0;) {  // the newest first
            const Fit& f = g_visit[i];
            if (!g_isBefore || !comparable(f)) restore(f);
            forget(f.item);
        }
    g_visit.clear();
    g_toggleBefore = g_peek = g_isBefore = false;
    g_nextRead = GetTickCount64() + 500;
    const Vehicle v = myVehicle();
    if (!atPlace() && v.valid() && v == g_wsFittedOn && !g_wsFittedVehicle.empty()) {  // fitted from the Workshop page's list: its own undo
        wsRemoveVehicleParts();
        return say("All parts you fitted on this vehicle are off again.", 2);
    }
    if (!n) return say("Nothing to undo: no part was fitted on this vehicle in this visit.");
    logLine(("VINCO: workshop studio: undo all: " + std::to_string(n) + " parts").c_str());
    say("Undone: " + std::to_string(n) + " parts. The car is as it was.", 2);
}
void applyBefore(bool before) {
    if (visitCar()) {
        if (before) { for (size_t i = g_visit.size(); i-- > 0;) if (comparable(g_visit[i])) restore(g_visit[i]); }  // the newest first
        else for (const Fit& f : g_visit) if (comparable(f)) refit(f);
    }
    g_isBefore = before;
    const ULONGLONG now = GetTickCount64();
    g_nextSwitch = now + 400;
    g_nextRead = now + 450;
    g_backCheck = before ? 0 : now + 900;
}
// "As before" for as long as the switch or NUM 0 says so and this screen is shown; else always the fitted parts.
void tickCompare(bool here) {
    if (!here) g_toggleBefore = g_peek = false;
    const ULONGLONG now = GetTickCount64();
    const bool want = (g_toggleBefore || g_peek) && comparables() > 0;
    if (want != g_isBefore && now >= g_nextSwitch && !g_try.active && !g_check.active) applyBefore(want);
    if (g_backCheck && now >= g_backCheck) {  // did every part come back? One more try for those that did not
        g_backCheck = 0;
        int missing = 0;
        if (visitCar())
            for (const Fit& f : g_visit)
                if (comparable(f) && wsWentOn(g_visitOn, f.item, f.slot, {}) == 0) { refit(f); ++missing; }
        if (missing) {
            logLine(("VINCO: workshop studio: compare: " + std::to_string(missing) + " parts did not come back at once, fitted again").c_str());
            g_nextRead = now + 500;
        }
    }
}
// Another vehicle: its visit starts empty. What "As before" took off the last one goes back on first.
void tickVehicle() {
    const Vehicle v = myVehicle();
    if (!v.valid() || v == g_visitOn) return;
    if (g_isBefore) applyBefore(false);
    g_visit.clear();
    g_refused.clear();
    g_toggleBefore = g_peek = g_isBefore = false;
    g_backCheck = 0;
    g_visitOn = v;
    g_nextRead = 0;
    g_builtCat = -1;
}
// A new colour of this visit that perhaps nobody sees: some kinds of paint hid one at times (paint_kinds.h). Read with the parts of the car.
bool newColour() {
    return std::any_of(g_visit.begin(), g_visit.end(), [](const Fit& f) {
        const auto is = [](int slot) { return static_cast<uint32_t>(slot) == paintkinds::kColourPlace; };
        return is(f.slot) || std::any_of(f.also.begin(), f.also.end(), [&](const Side& s) { return is(s.slot) && s.now; });
    });
}
void lookAtColour(const std::unordered_set<uint32_t>& parts) {
    g_hider = newColour() ? paintkinds::hiderAmong(parts) : 0;
    g_shower = !g_hider ? 0 : paintkinds::toSuggest([](uint32_t kind) {
        return std::any_of(g_wsCategories.begin(), g_wsCategories.end(), [&](const WsCategory& c) {
            const auto from = g_wsVehicleParts.begin() + static_cast<std::ptrdiff_t>(c.first);
            return c.place == paintkinds::kKindPlace && std::any_of(from, from + static_cast<std::ptrdiff_t>(c.count), [&](const WsVehiclePart& p) { return p.item == kind; });
        });
    });
}
void sayOn(const Vehicle& v, const std::string& name, uint32_t fitted) {  // a part is on the car
    std::unordered_set<uint32_t> now;
    const uint32_t before = g_hider;
    if (partsOn(v, now)) lookAtColour(now);
    if (!g_hider && paintkinds::of(fitted) == paintkinds::Colour::falls) return say(name + ": on the car. This kind of paint takes the colour off.", 1);
    if (!g_hider) return say(name + ": on the car.", 2);
    if (g_hider != before) logLine(("VINCO: workshop studio: the kind of paint " + wsHex(g_hider) + " may hide the new colour; suggested: " + (g_shower ? wsHex(g_shower) : std::string("none"))).c_str());
    say(name + ": on the car, but it may not show with this kind of paint. Look at the car in LIVE.", 1);
}
bool boostName(const std::string& n) {
    return n.find("Nitrous") != std::string::npos || n.find("KERS") != std::string::npos || n.find("Boost") != std::string::npos;
}
void fitName(int index) {
    if (index < 0 || static_cast<size_t>(index) >= g_names.size()) return;
    const Name& n = g_names[static_cast<size_t>(index)];
    const Vehicle v = myVehicle();
    if (!v.valid()) { say("Get into a vehicle first: parts go on the one you sit in.", 3); return notify("Workshop studio: get into a vehicle first"); }
    if (g_try.active || g_check.active) return say((g_try.active ? g_try.name : g_check.name) + ": still being fitted ...", 1);
    if (undoRuns()) return say("One moment: the unpaid parts are still coming off.", 1);
    if (g_visitOn != v) tickVehicle();
    if (g_isBefore || g_toggleBefore) {
        g_toggleBefore = g_peek = false;
        return say("Back to your parts. Press FIT again to go on.", 1);
    }
    if (const int at = visitIndex(n); at >= 0) return undoEntry(at);
    if (isFitted(n)) return say(n.name + ": on the car already.", 2);
    if (boostCrashModel(v) && (boostName(n.name) || std::any_of(n.items.begin(), n.items.end(), [](uint32_t i) { return boostItem(i) || wsSlotOf(i) == static_cast<int>(0xCF237743u); })))
        return say("Not on this vehicle: a boost here crashes the game.", 3);
    wsKeepBefore(v);
    g_snapped = partsOn(v, g_snap);
    if (n.items.size() == 1) {  // one version only: the Workshop's own fit with its own check and log line
        g_check = {};
        g_check.v = v, g_check.item = n.items[0], g_check.name = n.name, g_check.key = keyOf(n);
        g_check.slot = wsSlotOf(g_check.item);
        g_check.before = wsItemInSlot(v, g_check.slot);
        g_check.due = GetTickCount64() + 900;
        g_check.active = true;
        wsFitVehiclePart(n.items[0], n.name);
        return say(n.name + ": being fitted ...", 1);
    }
    g_try = {};
    g_try.active = true;
    g_try.v = v;
    g_try.items = n.items;
    if (g_try.items.size() > 60) g_try.items.resize(60);  // at most 60 versions of one name are tried (27 s)
    g_try.name = n.name;
    g_try.key = keyOf(n);
    g_try.due = 0;
    say(n.name + ": looking for the one made for this vehicle ...", 1);
}
void fitShower() {  // only on your click: the kind that shows the new colour, out of its list
    if (!g_shower || !openPlace(paintkinds::kKindPlace)) return say("This car offers no kind of paint that is known to show the colour.", 3);
    for (size_t i = 0; i < g_names.size(); ++i)
        if (std::find(g_names[i].items.begin(), g_names[i].items.end(), g_shower) != g_names[i].items.end()) {
            g_partSel = static_cast<int>(i);
            Name one = g_names[i];
            one.items = {g_shower};  // other kinds may have the same name
            std::swap(g_names[i], one);
            fitName(static_cast<int>(i));
            return std::swap(g_names[i], one);
        }
    say("This car offers no kind of paint that is known to show the colour.", 3);
}
std::vector<uint32_t> snapList() {  // the list from before this fit, sorted; empty when it could not be read
    std::vector<uint32_t> before;
    if (g_snapped) before.assign(g_snap.begin(), g_snap.end()), std::sort(before.begin(), before.end());
    return before;
}
int wentOn(const Vehicle& v, uint32_t item, int slot) { return wsWentOn(v, item, slot, snapList()); }
void tickCheck() {
    if (!g_check.active || GetTickCount64() < g_check.due || !g_wsPending.empty()) return;  // the Workshop page looks, puts back and gives the notice
    const auto refused = [](const char* words) {
        g_check.active = false, g_nextRead = 0;
        forget(g_check.item);
        g_refused.insert(g_check.key);
        say(g_check.name + words, 3);
    };
    if (g_wsThrown == g_check.item) {  // it took wheels or body with it: put back already, never fitted
        g_wsThrown = 0;
        return refused(g_wsThrownWhole ? ": does not fit this car. It is as it was." : ": does not fit, and some parts did not come back. Repair the car.");
    }
    g_check.active = false;
    g_nextRead = 0;
    const int on = wentOn(g_check.v, g_check.item, g_check.slot);
    if (on < 0) {
        noteFit(g_check.v, g_check.name, g_check.item, 0, 0, false);
        return say(g_check.name + ": sent. The game names no slot for it, so look at the car.", 1);
    }
    if (on) {
        noteFit(g_check.v, g_check.name, g_check.item, g_check.slot, g_check.before, g_wsForce && g_labsEnabled);
        return sayOn(g_check.v, g_check.name, g_check.item);
    }
    forget(g_check.item);
    g_refused.insert(g_check.key);
    say(g_check.name + ": the game did not put it on this car.", 3);
}
void tickTry() {
    if (!g_try.active) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_try.due) return;
    if (myVehicle() != g_try.v) { g_try.active = false; return say("Stopped: you left the vehicle.", 3); }
    if (g_try.due) {  // the answer to the version tried last
        const uint32_t item = g_try.items[g_try.i];
        if (g_try.back) {  // it was put back: are the old parts on again?
            if (!wsPutBack(g_try.v, snapList())) {
                g_try.due = now + 500;
                if (g_try.back++ < 4) return;
                logLine(("VINCO: workshop studio: " + g_try.name + ": NOT all of the old parts came back").c_str());
                g_refused.insert(g_try.key);
                g_try.active = false, g_nextRead = 0, ::vhfault::guard(::vhfault::Guard::carParts);
                return say(g_try.name + ": does not fit, and some parts did not come back. Repair the car.", 3);
            }
        } else if (const std::string fell = wsWhatFell(g_try.v, item, snapList()); !fell.empty()) {
            logLine(("VINCO: workshop studio: " + g_try.name + " (" + wsHex(item) + "): does not fit, it threw off " + fell + "; put back").c_str());
            wsPutBack(g_try.v, snapList());
            g_try.back = 1, g_try.threw = true, g_try.due = now + 500;
            return;
        }
        const int on = g_try.back ? 0 : wentOn(g_try.v, item, g_try.slot);
        g_try.back = 0;
        if (!on && g_wsRefused.insert(item).second) g_wsDirtyCars = true;  // the page's row of this version says so, too
        if (on >= 0) wsNoteRefused(ENTITY::GET_ENTITY_MODEL(g_try.v), item, !on);
        const bool taken = on > 0;
        if (on) {
            char b[260];
            snprintf(b, sizeof(b), "VINCO: workshop studio: %s: version %zu of %zu (%s) %s", g_try.name.c_str(), g_try.i + 1,
                     g_try.items.size(), wsHex(item).c_str(), taken ? "fitted" : "sent, its slot is not known: look at the vehicle");
            logLine(b);
            noteFit(g_try.v, g_try.name, item, g_try.slot, g_try.before, false);
            g_try.active = false;
            g_nextRead = 0;
            return taken ? sayOn(g_try.v, g_try.name, item) : say(g_try.name + ": sent. The game names no slot for it, so look at the car.", 1);
        }
        if (++g_try.i >= g_try.items.size()) {
            logLine(("VINCO: workshop studio: " + g_try.name + ": none of " + std::to_string(g_try.items.size()) +
                     " versions went on this vehicle").c_str());
            g_refused.insert(g_try.key);
            g_try.active = false;
            g_nextRead = 0;
            return say(g_try.name + (g_try.threw ? ": does not fit this car. It is as it was." : ": the game did not put it on this car."), 3);
        }
    }
    const uint32_t item = g_try.items[g_try.i];
    g_try.slot = wsSlotOf(item);
    g_try.before = wsItemInSlot(g_try.v, g_try.slot);  // read before the fit: undo needs it
    fitItem(g_try.v, item);
    g_try.due = now + 450;
}

// ---------------------------------------------------------------------------------------------------- live camera
struct Pose { float yaw = 0, pitch = 0, dist = 0, ox = 0, oy = 0, oz = 0, fov = 0; } g_pose;  // where the camera is on its way to the view
float g_fovSet = 0.f;
void camStop() {
    if (!g_camOn) return;
    releaseCam(g_cam);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    g_camOn = false;
    logLine("VINCO: workshop studio: live camera off");
}
Pose wantedPose() {
    const ViewDef& d = kView[g_view];
    // The 3D model turns, the camera walks round the car: the same view is 180 - yaw for it.
    return {180.f - g_orbit.yaw, std::clamp(g_orbit.elevation, -4.f, 60.f), d.dist * kBaseZoom / g_orbit.zoom, d.ox, d.oy, d.oz, d.fov};
}
// The wanted view, but never with something between the camera and the car. Rays ten times a second, the camera glides in between.
Pose clearPose(const Vehicle& v, bool atOnce) {
    static studioclear::View s_view;
    static Pose s_wish;  // what the answer was made for
    static ULONGLONG s_next = 0, s_other = 0;
    Pose w = wantedPose();
    if (g_view == V_INTERIOR) return w;  // it stands in the car
    const bool wish = atOnce || s_wish.dist != w.dist || s_wish.yaw != w.yaw || s_wish.pitch != w.pitch;
    if (const ULONGLONG now = GetTickCount64(); now >= s_next || wish) {
        s_next = now + 200, s_wish = w;
        const Vector3 c = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(w.ox, w.oy, w.oz));
        const auto got = studioclear::clearView(w.pitch, w.dist, g_view != V_FREE, [&](float turn, float pitch) {
            const float yaw = (w.yaw + turn + headingDeg(v)) * 0.0174533f, a = pitch * 0.0174533f, far_ = w.dist + studioclear::kBefore;
            // Three ways, the outer two 0.8 m beside the middle of the car, and glass counts: on 2026-12-28 the side view stood behind the window
            // of the shop next door, between its chairs.
            const float sx = std::cos(yaw), sy = std::sin(yaw);
            float room = far_;
            for (const float aside : {0.f, 0.8f, -0.8f}) {
                const Vector3 from = vec(c.x + sx * aside, c.y + sy * aside, c.z);
                const Vector3 to = vec(c.x - std::sin(yaw) * std::cos(a) * far_ + sx * aside * 0.4f, c.y + std::cos(yaw) * std::cos(a) * far_ + sy * aside * 0.4f, c.z + std::sin(a) * far_);
                const auto hit = vinco::viewing::ray(from, to, v, vinco::viewing::kWorld | vinco::viewing::kVehicles | vinco::viewing::kThings | vinco::viewing::kGlass, 4);  // 4: not past glass and what one sees through
                if (hit.any) room = std::min(room, hit.distance);
            }
            return room;
        });
        // Who only drives past does not send the camera round the car: another place has to stay the better one for a moment.
        const bool same = got.turn == s_view.turn && got.pitch == s_view.pitch;
        if (same || wish) s_other = 0;
        else if (!s_other) s_other = now;
        if (same || wish || now - s_other >= 800) s_view = got, s_other = 0;
    }
    w.yaw += s_view.turn, w.pitch = s_view.pitch, w.dist = s_view.dist;
    return w;
}
bool camStart() {
    if (g_camOn) return true;
    if (g_camMode != CAM_OFF) { say("Live view: switch Freecam off first.", 3); return false; }
    if (!myVehicle().valid()) { say("Live view: get into a vehicle first.", 3); return false; }
    fovRelease();
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) { say("Live view: the game gave no camera. Pictures stay.", 3); return false; }
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    g_pose = clearPose(myVehicle(), true);
    g_fovSet = 0.f;
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camOn = true;
    logLine("VINCO: workshop studio: live camera on");
    return true;
}
void camAim() {
    const Vehicle v = myVehicle();
    if (!v.valid()) { g_live = false; return camStop(); }
    // Glide towards the view, measured from the vehicle: a moving car keeps its place in the picture.
    const Pose w = clearPose(v, false);
    const float k = g_orbit.held ? 0.6f : 0.18f;
    g_pose.yaw += std::remainder(w.yaw - g_pose.yaw, 360.f) * k;
    g_pose.pitch += (w.pitch - g_pose.pitch) * k, g_pose.dist += (w.dist - g_pose.dist) * k, g_pose.fov += (w.fov - g_pose.fov) * k;
    g_pose.ox += (w.ox - g_pose.ox) * k, g_pose.oy += (w.oy - g_pose.oy) * k, g_pose.oz += (w.oz - g_pose.oz) * k;
    const Vector3 c = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(g_pose.ox, g_pose.oy, g_pose.oz));
    const float yaw = (g_pose.yaw + headingDeg(v)) * 0.0174533f, pitch = g_pose.pitch * 0.0174533f, d = g_pose.dist;
    const float hx = -std::sin(yaw), hy = std::cos(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    // The shelf covers the lower part of the screen: aim below the car, so that it stands in the middle of the stage
    // (192 of 1080 lines above the middle of the picture).
    const float drop = d * std::tan(g_pose.fov * 0.5f * 0.0174533f) * 192.f / 540.f;
    if (std::fabs(g_pose.fov - g_fovSet) > 0.05f) CAM::SET_CAM_FOV(g_cam, g_fovSet = g_pose.fov);
    CAM::SET_CAM_COORD(g_cam, vec(c.x + hx * cp * d, c.y + hy * cp * d, c.z + sp * d), FALSE);
    CAM::POINT_CAM_AT_COORD(g_cam, vec(c.x + hx * sp * drop, c.y + hy * sp * drop, c.z - cp * drop));
}
// "'64 Coquette (coquette)" -> "cars/coquette": the model's own name is the 3D index's key.
std::wstring id3d(const std::string& shown) {
    const size_t a = shown.rfind('('), b = shown.rfind(')');
    if (a == std::string::npos || b == std::string::npos || b <= a + 1) return {};
    std::wstring id = L"cars/";
    for (size_t i = a + 1; i < b; ++i) id += static_cast<wchar_t>(std::tolower(static_cast<unsigned char>(shown[i])));
    return id;
}
// A standing car whose wheels are in the air comes down (2026-12-22). In the test run the car hung about a metre over the
// ground for the whole visit and afterwards. The studio never lifts a car: it was made at the height of your middle, and
// nothing had put it down. So the screen looks at it on the way in and out: the game's own call for it, and the height of
// its middle over the ground before and after goes into the log. Not for boats, aircraft or a car that moves.
// Whether it hangs is measured: a car a metre up says that it stands on all its wheels (run of 18:41). Its height is held against
// how far the model reaches down below its middle. When the game's own call leaves it up there it is set down by hand.
struct Ground { bool looked = false, set = false; float before = 0.f, after = 0.f; };
struct { Vehicle v; ULONGLONG at = 0; int left = 0; } g_down;  // looked at again a moment later, three times at most
float reachDown(const Vehicle& v) {  // from the middle of a standing car to the ground, by its model
    alignas(16) float lo[4] = {}, hi[4] = {};
    vh::invoke<void>(0x2FAB58182347222Aull, ENTITY::GET_ENTITY_MODEL(v), lo, hi);  // GET_MODEL_DIMENSIONS, as phone.inc reads it
    return std::isfinite(lo[2]) && lo[2] < -0.1f && lo[2] > -2.5f ? -lo[2] : 0.6f;
}
Ground putDown(const Vehicle& v) {
    Ground g;
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return g;
    g.looked = true;
    g.before = g.after = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
    if (ENTITY::GET_ENTITY_SPEED(v) > 1.f || ENTITY::IS_ENTITY_IN_WATER(v) || !vhx::roadVehicle(ENTITY::GET_ENTITY_MODEL(v)) || !std::isfinite(g.before) || g.before > 8.f) return g;
    const float reach = reachDown(v);
    const bool wheels = VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v) != FALSE;
    const float most = wheels ? 0.5f : 0.3f;  // more leeway when the game says it stands: big wheels and a raised suspension are not hanging
    if (wheels && g.before - reach < most) return g;
    if (!(g_down.v == v) || !g_down.left) g_down.v = v, g_down.left = 3;
    g_down.at = GetTickCount64() + 400;
    g.set = VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE) != FALSE;
    g.after = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
    const bool byHand = std::isfinite(g.after) && g.after - reach >= most;
    if (byHand) {  // five centimetres over the ground, and awake: the wheels do the rest
        Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        at.z -= g.after - reach - 0.05f;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, at, FALSE, FALSE, FALSE, 0.f);
        PHYSICS::ACTIVATE_PHYSICS(v);
        g.set = true, g.after = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
    }
    char b[260];
    snprintf(b, sizeof(b), "VINCO: workshop studio: the car hung over the ground (on all wheels %s, the model reaches %.2f m down): put down (%s), its middle %.2f m over it before, %.2f m after",
             wheels ? "yes" : "no", reach, byHand ? "by hand" : g.set ? "taken" : "refused", g.before, g.after);
    logLine(b);
    return g;
}
void tickDown() {
    if (!g_down.left || GetTickCount64() < g_down.at) return;
    --g_down.left;
    const int left = g_down.left;
    if (!(g_down.v == myVehicle())) return void(g_down.left = 0);
    g_down.at = 0;
    putDown(g_down.v);
    g_down.left = g_down.at ? left : 0;  // it stands: done
}
// Every tick of the menu's loop: the camera lives only while the studio shows the live view.
// A loading screen or your death (studioview::TakenOver): an open studio closes, so its camera is not over the hospital or the next save
// and nothing is tried on with the lists of the save before. Asked by the three screens that hold a studio, in their ticks, while they are
// open. Not seen in the game yet.
bool gameTakesOver() {
    static studioview::TakenOver taken;
    static ULONGLONG at = 0;
    static bool last = false;
    const ULONGLONG now = GetTickCount64();
    if (at && now - at < 100) return last;  // the screens ask one after the other
    at = now;
    const Ped p = me();
    const bool dead = p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && ENTITY::IS_ENTITY_DEAD(p);
    return last = taken.look(DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE, dead, now);
}
void tellTakenOver() {
    static ULONGLONG told = 0;
    const ULONGLONG now = GetTickCount64();
    if (told && now - told < 5000) return;  // one notice, also when two screens close
    told = now;
    logLine("VINCO: studio: closed, the game has taken over (a loading screen or the player's death)");
    notify("The studio was closed: the game has taken over (a load or your death).");
}
void close();
void tick() {
    vhlaunch::tick();
    if (g_open && gameTakesOver()) close(), tellTakenOver();
    wstudio::tick();
    istudio::tick();
    vs3d::tick();
    const bool left = g_open && !::g_open;  // the menu was closed over it
    if (!::g_open) g_open = false;
    if (left) putDown(myVehicle());
    if (atPlace() && !g_open) siteEnd();
    tickDown();
    const bool here = g_open && ::g_open && !otherOpen();
    if (!liveMay()) g_live = false;
    const bool want = here && g_live;
    if (!want) {
        if (g_camOn) camStop();
    } else if (camStart()) camAim();
    else g_live = false;
    if (!here) g_findActive = false;
    if (here) tickVehicle();
    tickCheck();
    tickTry();
    if (here || g_isBefore || g_backCheck) tickCompare(here);
    if (here && GetTickCount64() >= g_nextRead) {
        g_nextRead = GetTickCount64() + 1000;
        readFitted();
    }
    tickBill(here);
}
void open() {
    putDown(myVehicle());
    g_wsWant = true;
    g_wsListsChanged = [] { ++g_listsBuilt, g_partSel = g_partFirst = 0, buildGroup(), openWanted(); };
    g_last = 0;
    g_open = true;
    g_hubOpen = false;
    g_searchActive = false;
    findClear();
    buildGroup();
    g_nextRead = 0;
    g_viewPicked = false;
    setView(kGroupView[g_group], false);
    if (g_visit.empty()) say(kIdle);
    sig(vhsignals::kMenu, "workshop studio");
    // For the page renderer (tests): VINCO_STUDIO_START=wardrobe opens the wardrobe screen at once.
    wchar_t start[16] = {};
    // ... atwardrobe, atworkshop: as at a place of the game.
    if (GetEnvironmentVariableW(L"VINCO_STUDIO_START", start, 16) && !wcsncmp(start, L"at", 2)) return siteBegin(!wcscmp(start, L"atwardrobe") ? onsite::WARDROBE : onsite::WORKSHOP);
    // ... and VINCO_STUDIO_START=status<layout><design> shows the Arrange screen with the status widget that way.
    if (GetEnvironmentVariableW(L"VINCO_STUDIO_START", start, 16) && !wcsncmp(start, L"status", 6)) {
        g_open = false;
        vhgs::g_status = true, vhgs::g_wantedWidget = 1, vhgs::g_weaponWidget = 1;
        vhgs::g_statusLayout = std::clamp(start[6] - L'0', 0, 4);
        const int look = std::clamp(start[7] ? start[7] - L'0' : 0, 0, vhwlook::kLooks - 1);  // 6 is Slate, which seven of them do not have
        for (int i = 0; i < 8; ++i) vhgs::g_design[i] = vhwlook::drawnAs(i, look);
        vhgs::g_moneyWidget = 2, vhgs::g_compassWidget = 1, vhgs::g_mirrorWidget = 1;  // hud_widgets.inc
        g_wish.screen.dial = true, vhgs::g_widget = 1, vhgs::g_navWidget = 1, vhgs::g_meters = 2;
        for (int i = 0; i < 12; ++i) vhgs::g_designMore[i] = vhwlook::drawnAs(8 + i, look);
        vhgs::g_flightWidget = vhgs::g_actionWidget = vhgs::g_cabinWidget = vhgs::g_carriedWidget = vhgs::g_clockWidget = vhgs::g_findsWidget = 1;  // more_widgets.inc
        vhgs::g_minimap = 1;
        if (start[7] && start[8]) {  // status<layout><design><story values><mirror picture>, and t: the talk menu
            vhgs::g_statusStory = std::clamp(start[8] - L'0', 0, 5), vhgs::g_meters = 2;
            if (start[9]) vhgs::g_mirrorLook = std::clamp(start[9] - L'0' + 1, 1, 3);  // the drawn ones: the renderer has no mirror
            vhgs::g_talkSheet = start[9] && start[10] == L't';
        }
        arrangeStart();
        return;
    }
    if (GetEnvironmentVariableW(L"VINCO_STUDIO_START", start, 16) && !wcscmp(start, L"wardrobe")) wstudio::open(), g_last = 1;
    if (!wcsncmp(start, L"inspect", 7)) istudio::open(start[7] ? start[7] - L'0' : 0), g_last = 2;
    if (!wcscmp(start, L"vlive")) g_labsEnabled = g_live = true;  // the live view, with the renderer's stand-in vehicle
}
void close() {
    const bool was = g_open;
    g_open = false, g_openAt = 0;  // tick() puts the fitted parts back on
    if (g_camOn) camStop();  // here, not in the next tick: the next screen may start a camera of its own
    if (was) putDown(myVehicle());
    g_findActive = false;
    wstudio::close();
    istudio::close();
    if (atPlace()) siteEnd(), setMenuOpen(false);  // there is no menu behind it: the game goes on, with its input
}

void toggleLive();
void openAt(uint32_t place) {  // from the row "Stickers": this list, and the car itself when the Labs allow it
    open();
    g_openAt = place;
    openWanted();
    if (g_labsEnabled && !g_live) toggleLive();
}

// ---------------------------------------------------------------------------------------------------- drawing
enum { H_CLOSE = 1, H_LIVE, H_PICTURES, H_UNDO, H_3D, H_BEFORE, H_PREVIEW, H_FIND, H_FIND_CLEAR, H_LIST_PREV, H_LIST_NEXT, H_FIT, H_ENTER, H_PHOTO, H_PAY, H_REPAIR, H_SHOWER,
       H_VIEW = 40, H_TAB = 60, H_GROUP = 100, H_VISIT = 120, H_CAT = 200, H_JUMP = 500, H_PART = 1000 };
constexpr float kBar = 64.f, kShelfX = 16.f, kShelfY = 632.f, kShelfR = 1904.f, kShelfB = 1010.f, kFootY = 1024.f;
constexpr float kRowX = 35.f, kRowR = 1885.f, kTileW = 150.f, kTileSelW = 196.f, kTileGap = 10.f, kTileB = 952.f;
constexpr int kTiles = 11, kJumps = 60, kVisitRows = 7;
const vhhub::Rect kStage{340, 126, 1240, 490};  // free of cards: the mouse turns the car here
const vhhub::Rect kPicture{576, 132, 768, 432};
const char* const kDot = "  \xC2\xB7  ";

template <class Text>
float tw(const Text& s, float px, bool caps = false) { return vhui::textW(s, px, caps); }  // as wide as the shown language needs
void poly(const float* xy, int n, uint32_t c) {  // reference pixels
    if (n < 3 || n > 32) return;
    float p[64];
    for (int i = 0; i < n; ++i) p[i * 2] = vhhub::fx(xy[i * 2]), p[i * 2 + 1] = vhhub::fy(xy[i * 2 + 1]);
    vinco::draw::polygon(p, n, vhtheme::colour(c));
}
void poly(std::initializer_list<float> xy, uint32_t c) { poly(xy.begin(), static_cast<int>(xy.size() / 2), c); }
void oval(float cx, float cy, float rx, float ry, uint32_t c, int n = 28) {
    float p[64];
    for (int i = 0; i < n; ++i) {
        const float a = 6.2831853f * i / n;
        p[i * 2] = cx + std::cos(a) * rx, p[i * 2 + 1] = cy + std::sin(a) * ry;
    }
    poly(p, n, c);
}
void line(float x1, float y1, float x2, float y2, float w, uint32_t c) {
    const float dx = x2 - x1, dy = y2 - y1, l = std::max(0.001f, std::sqrt(dx * dx + dy * dy)), nx = -dy / l * w / 2, ny = dx / l * w / 2;
    poly({x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny}, c);
}
// A car from the side, 888 x 224 at scale 1, standing on y: only a sign for "a vehicle", never a picture of yours.
void carShape(float cx, float y, float s, uint32_t body, uint32_t edge, uint32_t glass, uint32_t under) {
    static const float kBody[] = {-444, -58, -444, -92, -436, -107, -416, -118, -356, -130, -231, -142, -166, -184, -106, -208, -36, -221, 29, -224,
                                  94, -218, 154, -202, 199, -183, 244, -158, 374, -139, 419, -125, 439, -106, 444, -80, 444, -58};
    constexpr int n = static_cast<int>(sizeof(kBody) / sizeof(kBody[0]) / 2);
    float p[2 * n];
    for (int i = 0; i < n; ++i) p[i * 2] = cx + kBody[i * 2] * s, p[i * 2 + 1] = y + kBody[i * 2 + 1] * s;
    poly(p, n, body);
    for (int i = 0; edge && i < n; ++i) {
        const int j = (i + 1) % n;
        line(p[i * 2], p[i * 2 + 1], p[j * 2], p[j * 2 + 1], 1.6f, edge);
    }
    const auto at = [&](std::initializer_list<float> q, uint32_t c) {
        float g[64];
        int k = 0;
        for (float f : q) { g[k] = k % 2 ? y + f * s : cx + f * s; ++k; }
        poly(g, k / 2, c);
    };
    at({-202, -143, -150, -178, -92, -199, -30, -209, -5, -209, -5, -143}, glass);
    at({12, -209, 60, -205, 120, -189, 170, -168, 208, -151, 12, -143}, glass);
    for (float wx : {-263.f, 259.f}) {
        oval(cx + wx * s, y - 58 * s, 66 * s, 66 * s, under);
        oval(cx + wx * s, y - 58 * s, 57 * s, 57 * s, edge ? edge : body);
        oval(cx + wx * s, y - 58 * s, 54 * s, 54 * s, under);
        oval(cx + wx * s, y - 58 * s, 42 * s, 42 * s, edge ? edge : body);
        oval(cx + wx * s, y - 58 * s, 38 * s, 38 * s, under);
        for (int k = 0; k < 5; ++k) {
            const float a = 1.2566371f * k - 1.5707963f;
            line(cx + wx * s, y - 58 * s, cx + wx * s + std::cos(a) * 39 * s, y - 58 * s + std::sin(a) * 39 * s, 5 * s, edge ? edge : body);
        }
    }
}
// The sign of a part group on a tile whose part has no known colour (there are no pictures of single parts).
void glyph(int group, float cx, float cy, float s, uint32_t c, uint32_t back) {
    switch (group) {
        case 0:
            poly({cx, cy - 26 * s, cx + 13 * s, cy - 6 * s, cx + 17 * s, cy + 5 * s, cx + 14 * s, cy + 16 * s, cx + 6 * s, cy + 23 * s, cx - 6 * s, cy + 23 * s,
                  cx - 14 * s, cy + 16 * s, cx - 17 * s, cy + 5 * s, cx - 13 * s, cy - 6 * s}, c);
            line(cx - 9 * s, cy + 6 * s, cx - 4 * s, cy + 14 * s, 3 * s, back);
            break;
        case 1:
            oval(cx, cy, 25 * s, 25 * s, c), oval(cx, cy, 18 * s, 18 * s, back);
            for (int k = 0; k < 5; ++k) line(cx, cy, cx + std::cos(1.2566371f * k - 1.5707963f) * 19 * s, cy + std::sin(1.2566371f * k - 1.5707963f) * 19 * s, 4 * s, c);
            oval(cx, cy, 5 * s, 5 * s, c);
            break;
        case 2: carShape(cx, cy + 16 * s, 0.085f * s, c, 0, back, back); break;
        case 3:
            poly({cx + 2 * s, cy - 20 * s, cx + 14 * s, cy - 15 * s, cx + 20 * s, cy, cx + 14 * s, cy + 15 * s, cx + 2 * s, cy + 20 * s}, c);
            for (int k = -1; k <= 1; ++k) line(cx - 5 * s, cy + k * 13 * s, cx - 25 * s, cy + k * 17 * s, 3.5f * s, c);
            break;
        case 4:
            poly({cx - 16 * s, cy - 14 * s, cx - 5 * s, cy - 16 * s, cx + 3 * s, cy + 10 * s, cx - 9 * s, cy + 12 * s}, c);
            poly({cx - 19 * s, cy - 25 * s, cx - 9 * s, cy - 27 * s, cx - 7 * s, cy - 18 * s, cx - 17 * s, cy - 16 * s}, c);
            poly({cx - 9 * s, cy + 13 * s, cx + 21 * s, cy + 9 * s, cx + 22 * s, cy + 19 * s, cx - 7 * s, cy + 22 * s}, c);
            break;
        case 5:
            oval(cx, cy + 4 * s, 26 * s, 26 * s, c), oval(cx, cy + 4 * s, 20 * s, 20 * s, back);
            vhhub::R(cx - 27 * s, cy + 18 * s, 54 * s, 13 * s, back);
            line(cx, cy + 6 * s, cx + 13 * s, cy - 8 * s, 4 * s, c);
            oval(cx, cy + 6 * s, 4.5f * s, 4.5f * s, c);
            break;
        default:  // a nut: any other part
            oval(cx, cy, 25 * s, 25 * s, c, 6), oval(cx, cy, 11 * s, 11 * s, back);
    }
}
// A known colour as a painted plate: the colour itself, a little lighter on top and darker below; two shades side by side
// where the data has two. Exact colours: past the theme (High contrast would change them).
void swatch(const vhhub::Rect& r, uint32_t c1, uint32_t c2) {
    const auto shade = [](uint32_t c, float t) {  // t -1 black .. 1 white
        uint32_t out = 0xFF;
        for (int sh : {24, 16, 8}) {
            const float v = static_cast<float>((c >> sh) & 0xFF), to = t < 0 ? v * (1.f + t) : v + (255.f - v) * t;
            out |= static_cast<uint32_t>(std::clamp(to, 0.f, 255.f) + 0.5f) << sh;
        }
        return out;
    };
    const auto row = [&](float y, float h, float in, float t) {
        const float w = r.w - 2 * in, first = c2 ? std::floor(w / 2) : w;
        vinco::draw::fill({vhhub::fx(r.x + in), vhhub::fy(r.y + y), vhhub::fx(first), vhhub::fy(h)}, shade(c1, t));
        if (c2) vinco::draw::fill({vhhub::fx(r.x + in + first), vhhub::fy(r.y + y), vhhub::fx(w - first), vhhub::fy(h)}, shade(c2, t));
    };
    constexpr float kIn[4] = {4, 2, 1, 1};
    constexpr int kBands = 14;
    const auto tone = [](int i) { return i < 7 ? 0.126f - i * 0.021f : -(i - 6) * 0.035f; };  // plain colour in the middle
    for (int i = 0; i < 4; ++i) row(static_cast<float>(i), 1, kIn[i], tone(0)), row(r.h - 1 - i, 1, kIn[i], tone(kBands - 1));
    const float band = (r.h - 8) / kBands;
    for (int i = 0; i < kBands; ++i) row(4 + std::floor(i * band), std::floor((i + 1) * band) - std::floor(i * band), 0, tone(i));
}

template <class Text>
void chipButton(const vhhub::Rect& r, const Text& s, bool on, uint32_t tone, int arg) {
    vhhub::softR(r, on ? vhhub::alpha(tone, 0x38) : vhui::kTrack, 14);
    if (on) vhhub::softFrame(r, vhhub::alpha(tone, 0xB0), 14);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, 12.5f, on ? tone : vhui::kSoft, 1);
    hitRect(r, HIT_STUDIO, arg);
}
void dimChip(const vhhub::Rect& r, const std::string& s, int arg) {  // not possible now; a click says why
    vhhub::softFrame(r, vhui::kLine, 14);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, 12.5f, vhui::kDimText, 1);
    hitRect(r, HIT_STUDIO, arg);
}
float g_tabsX = 700.f;  // where the chips below start: a bar's own texts end before it
// The studios, at the same place in each top bar. on: 0 vehicle, 1 wardrobe, 2 inspect, 3 weapon, 4 character.
void studioTabs(int on) {
    static const struct { const char* name; int studio; } kChip[4] = {{"VEHICLE", 0}, {"WEAPON", 3}, {"CHARACTER", 4}, {"INSPECT", 2}};
    float w[4], sum = 24.f;
    std::string label[4];
    for (int i = 0; i < 4; ++i) {
        const int s = kChip[i].studio;
        const bool lit = s == on || (s == 4 && on == 1), there = lit || (s == 3 ? g_openWeapon != nullptr : s == 4 ? g_openCharacter != nullptr : true);
        label[i] = there ? kChip[i].name : std::string(kChip[i].name) + kDot + "coming";
        sum += w[i] = tw(label[i], 12.5f, there) + 26.f;
    }
    float x = g_tabsX = std::round(vhui::kRefW / 2 - sum / 2);
    for (int i = 0; i < 4; ++i) {
        const int s = kChip[i].studio;
        const vhhub::Rect r{x, 16, std::round(w[i]), 32};
        const bool lit = s == on || (s == 4 && on == 1);
        if (lit || label[i] == kChip[i].name) chipButton(r, label[i], lit, vhui::kMint, H_TAB + s);
        else dimChip(r, label[i], H_TAB + s);
        x += r.w + 8.f;
    }
}
// Two or three choices in one frame.
void segment(const vhhub::Rect& r, const std::string& s, bool on, bool can, int arg) {
    if (on) vhhub::softR(r, vhhub::alpha(vhui::kMint, 0x38), 6), vhhub::softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), 6);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, 12.5f, on ? vhui::kMint : can ? vhui::kSoft : vhui::kDimText, 1);
    hitRect(r, HIT_STUDIO, arg);
}
void quiet(const vhhub::Rect& r, const std::string& s, bool can, int arg) {
    vhhub::softR(r, can ? vhui::kTrack : vhui::kCardAlt, 6);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, 12.5f, can ? vhui::kText : vhui::kDimText, 1);
    hitRect(r, HIT_STUDIO, arg);
}
std::string carName(const std::string& model) {  // "'64 Coquette (coquette)" without the file name
    const size_t at = model.rfind(" (");
    return at == std::string::npos || at == 0 ? model : model.substr(0, at);
}
vhlang::Shown stateText() {
    vhlang::Shown s = vhlang::shown(g_stolen ? "stolen" : "not stolen");
    if (g_partsReadable) s.text += kDot + std::string(vhlang::tr(g_trackers ? "tracker" : "no tracker"));
    return s;
}
std::string fittedText(size_t n) { return std::to_string(n) + " FITTED"; }

void drawBackdrop() {
    using namespace vhhub;
    vhui::ground();
    constexpr float kHorizon = 520.f;
    for (int i = 0; i < 5; ++i) R(0, kHorizon - 60.f + i * 12.f, vhui::kRefW, 12, alpha(vhui::kMint, 0x02 + i * 2));
    for (int i = -9; i <= 9; ++i) line(960.f + i * 46.f, kHorizon, 960.f + i * 330.f, kFootY, 1.4f, alpha(vhui::kMint, 0x1C));
    for (float y : {532.f, 548.f, 570.f, 600.f}) R(0, y, vhui::kRefW, 1, alpha(vhui::kMint, 0x1C));
    R(0, kHorizon, vhui::kRefW, 1, alpha(vhui::kMint, 0x60));
}
void drawTop(bool inCar, const std::string& model) {
    using namespace vhhub;
    R(0, 0, vhui::kRefW, kBar, vhui::kTop);
    constexpr float kStep = vhui::kRefW / 48.f;
    if (vhtheme::modern()) vhui::brandStripe(kBar + 2);
    else for (int i = 0; i < 48; ++i) {  // the brand line: pink, violet, blue, mint
        static constexpr float kC[4][3] = {{255, 79, 154}, {124, 92, 246}, {79, 141, 246}, {79, 240, 192}};
        const float t = i / 47.f * 3.f;
        const int a = std::min(2, static_cast<int>(t));
        uint32_t c = 0xFF;
        for (int k = 0; k < 3; ++k) c |= static_cast<uint32_t>(kC[a][k] + (kC[a + 1][k] - kC[a][k]) * (t - a) + 0.5f) << (24 - 8 * k);
        vinco::draw::fill({fx(i * kStep), fy(kBar), fx(kStep + 0.5f), fy(2)}, c);
    }
    softR({18, 14, 36, 36}, vhui::kTrack, 6);
    TC("\xE2\x80\xB9", 36, 14, 34, 20, vhui::kText, 1);
    hitRect({18, 14, 36, 36}, HIT_STUDIO, H_CLOSE);
    if (const int logo = brandLogoTexture(); logo >= 0) vinco::draw::image(logo, {fx(68), fy(16), fx(56), fy(32)});
    else softR({78, 17, 30, 30}, vhui::kMint, 6), TC("V", 93, 17, 30, 20, vhui::kInk, 1);
    R(137, 18, 1, 28, vhui::kLine);
    const char* const title = atPlace() ? "Workshop" : "Vehicle workshop";
    TC(title, 154, 0, kBar, 22, vhui::kText);
    if (atPlace()) g_tabsX = 1200.f;
    else studioTabs(0);
    float x = 154 + tw(title, 22) + 14.f;
    const float end = g_tabsX - 14.f;
    const auto piece = [&](const vhlang::Shown& s, uint32_t c) {
        const float room = end - x;
        const vhlang::Shown shown = vhui::cutTo(s, 13, room);
        if (shown.text != s.text && shown.text.size() < 12) {  // no room for more than a scrap: the card on the left has it in full
            x = end;
            return;
        }
        TC(shown, x, 0, kBar, 13, c);
        x += tw(shown, 13) + 7.f;
    };
    if (inCar) piece(vhlang::shown("Sitting in"), vhui::kMuted), piece(vhlang::shown(carName(model)), vhui::kText), piece(stateText(), vhui::kMuted);
    else piece(vhlang::shown("On foot"), vhui::kMuted);
    // From the right edge to the left.
    x = vhui::kRefW - 20;
    TC("ESC closes", x, 0, kBar, 13, vhui::kMuted, 2);
    x -= tw("ESC closes", 13) + 18.f;
    float w = std::round(tw("UNDO ALL", 12.5f, true) + 26.f);
    x -= w;
    quiet({x, 15, w, 34}, "UNDO ALL", !g_visit.empty(), H_UNDO);
    const bool labs = liveMay();
    const std::string liveOff = std::string("LIVE") + kDot + "LAB";
    const float wp = std::round(tw("PICTURES", 12.5f, true) + 24.f), w3 = 46.f, wl = labs ? 58.f : 96.f;
    x -= 12.f + wp + w3 + wl + 8.f;
    softR({x, 15, wp + w3 + wl + 8, 34}, vhui::kBack, 8);
    softFrame({x, 15, wp + w3 + wl + 8, 34}, vhui::kLine, 8);
    segment({x + 3, 18, wp, 28}, "PICTURES", !g_live && !g_3d, true, H_PICTURES);
    segment({x + 4 + wp, 18, w3, 28}, "3D", g_3d && !g_live, inCar, H_3D);
    const Rect lr{x + 5 + wp + w3, 18, wl, 28};
    if (labs) segment(lr, "LIVE", g_live, inCar, H_LIVE);
    else segment(lr, liveOff, false, false, H_LIVE);
    if (!g_visit.empty()) {
        const std::string n = fittedText(g_visit.size());
        w = tw(n, 12.f, true) + 18.f;
        softR({x - 14 - w, 21, w, 22}, alpha(vhui::kMint, 0x30), 5);
        TC(n, x - 14 - w / 2, 21, 22, 12, vhui::kMint, 1);
    }
}
void card(const vhhub::Rect& r) {  // opaque: the game's picture may be right behind it
    vhhub::softR(r, vhhub::alpha(vhui::kCard, 0xFF), 10);
    vhhub::softFrame(r, vhui::kLine, 10);
}
#include "workshop_bill.inc"
void drawCards(const std::string& model) {
    using namespace vhhub;
    // Left: the car, and what was fitted on it here.
    const Rect a{24, 128, 300, 150};
    card(a);
    vhui::kicker("On the lift", a.x + 17, a.y + 16, vhui::kMuted);
    T(vhui::cutTo(carName(model), 19, a.w - 34), a.x + 17, a.y + 36, 19, vhui::kText);
    T(vhui::cutTo(stateText(), 13, a.w - 34), a.x + 17, a.y + 64, 13, vhui::kMuted);
    T(g_partsReadable ? std::to_string(g_fitted.size()) + " parts on it" : "parts on it: not readable", a.x + 17, a.y + 82, 13, vhui::kMuted);
    const std::string n = fittedText(g_visit.size());
    const float nw = tw(n, 12.f, true) + 18.f, uw = std::min(tw("UNDO ALL", 12.5f, true) + 24.f, a.w - 34 - nw - 10);
    const uint32_t tone = g_visit.empty() ? vhui::kDimText : vhui::kMint;
    softR({a.x + 17, a.y + 111, nw, 22}, alpha(tone, 0x30), 5);
    TC(n, a.x + 17 + nw / 2, a.y + 111, 22, 12, tone, 1);
    quiet({a.x + a.w - 17 - uw, a.y + 108, uw, 28}, "UNDO ALL", !g_visit.empty(), H_UNDO);
    if (!g_visit.empty()) {
        const int rows = std::min(kVisitRows, static_cast<int>(g_visit.size())), more = static_cast<int>(g_visit.size()) - rows;
        const Rect v{24, 288, 300, 40.f + rows * 34.f + (more ? 22.f : 6.f)};
        card(v);
        vhui::kicker("Fitted in this visit", v.x + 17, v.y + 14, vhui::kMuted);
        const float bw = std::max(54.f, tw("UNDO", 12.f, true) + 18.f);
        for (int i = 0; i < rows; ++i) {  // the newest on top
            const int at = static_cast<int>(g_visit.size()) - 1 - i;
            const float y = v.y + 36.f + i * 34.f;
            const Fit& f = g_visit[static_cast<size_t>(at)];
            softR({v.x + 17, y + 13, 6, 6}, f.slot ? vhui::kMint : vhui::kAmber, 3);
            const float pw = atPlace() ? drawPriceOf(f, v.x + v.w - 22 - bw, y, 32) + 8.f : 0.f;
            TC(vhui::cutTo(f.name, 13, v.w - bw - 64 - pw), v.x + 31, y, 32, 13, vhui::kSoft);
            quiet({v.x + v.w - 14 - bw, y + 4, bw, 25}, "UNDO", true, H_VISIT + i);
        }
        if (more) T("and " + std::to_string(more) + " more", v.x + 31, v.y + 38.f + rows * 34.f, 12, vhui::kMuted);
    }
    // Right: before and after.
    const Rect c{1596, 128, 300, 150};
    card(c);
    vhui::kicker("Compare", c.x + 17, c.y + 16, vhui::kMuted);
    const bool can = comparables() > 0;
    const float wb = std::round(tw("AS BEFORE", 12.5f, true) + 22.f), wv = std::round(tw("WITH PREVIEW", 12.5f, true) + 22.f);
    const float total = std::min(c.w - 30, wb + wv + 8);
    softR({c.x + 15, c.y + 42, total, 34}, vhui::kBack, 8);
    softFrame({c.x + 15, c.y + 42, total, 34}, vhui::kLine, 8);
    const float share = (total - 8) * wb / (wb + wv);
    segment({c.x + 18, c.y + 45, share, 28}, "AS BEFORE", can && g_isBefore, can, H_BEFORE);
    segment({c.x + 20 + share, c.y + 45, total - 8 - share, 28}, "WITH PREVIEW", can && !g_isBefore, can, H_PREVIEW);
    const auto lines = wrapTo(can ? "Hold NUM 0 for a quick look at the car as it was." : "Fit a part first: then you can look at the car as it was.", 12.5f, c.w - 34, 3);
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], c.x + 17, c.y + 86 + i * 17.f, 12.5f, vhui::kMuted);
    if (const int stay = static_cast<int>(g_visit.size()) - comparables(); stay && lines.size() < 3)  // no slot known, or fitted by force
        T(std::to_string(stay) + (stay == 1 ? " part stays on: it cannot be compared." : " parts stay on: they cannot be compared."), c.x + 17, c.y + 124, 12.5f, vhui::kAmber);
    if (atPlace()) return drawBill({1596, 288, 300, kBillH});
    if (!vhcarpics::g_want) return;  // the row "Pictures of your cars"
    const Rect p{1596, 326, 300, 78};
    card(p);
    vhui::kicker("Its picture", p.x + 17, p.y + 14, vhui::kMuted);
    quiet({p.x + 15, p.y + 36, p.w - 30, 30}, "TAKE ITS PICTURE", !vhcarpics::studioWorks(), H_PHOTO);
}
// The notes under the cards on the right. At a place the card of the hidden colour stands there instead: then they are left out, below the picture.
float noteY() { return !atPlace() ? 290.f : g_hider ? vhui::kRefH + 40.f : 288.f + kBillH + 10.f; }
void drawHidden() {  // the kind of paint may hide the new colour, and what shows it
    using namespace vhhub;
    if (!g_hider) return;
    const Rect h{1596, atPlace() ? 288.f + kBillH + 8.f : 414.f, 300, 78};
    card(h);
    const auto lines = wrapTo("The new colour may not show with this kind of paint.", 12.5f, h.w - 30, 2);
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], h.x + 15, h.y + 7 + i * 16.f, 12.5f, vhui::kAmber);
    quiet({h.x + 15, h.y + 43, h.w - 30, 28}, "FIT ONE THAT SHOWS IT", g_shower != 0, H_SHOWER);
}
bool viewWorks(int v) { return g_live || (g_3d && (v < V_WHEEL || v == V_FREE)); }
void drawViews() {
    float w[kViews], sum = 8.f * (kViews - 1);
    for (int i = 0; i < kViews; ++i) sum += w[i] = std::round(tw(kView[i].name, 12.5f) + 30.f);
    float x = std::round(vhui::kRefW / 2 - sum / 2);
    for (int i = 0; i < kViews; ++i) {
        const vhhub::Rect r{x, 88, w[i], 30};
        vhhub::softR(r, vhhub::alpha(vhui::kCard, 0xFF), 14);  // opaque: the game's picture may be right behind it
        if (viewWorks(i)) chipButton(r, kView[i].name, g_view == i, vhui::kMint, H_VIEW + i);
        else dimChip(r, kView[i].name, H_VIEW + i);
        x += w[i] + 8.f;
    }
}
void modeTag(const std::string& s, uint32_t dot) {
    const float w = tw(s, 12.f, true) + 42.f;
    vhhub::softR({24, 88, w, 26}, vhhub::alpha(vhui::kCard, 0xFF), 13);
    vhhub::softFrame({24, 88, w, 26}, vhui::kLine, 13);
    vhhub::softR({36, 97, 8, 8}, dot, 4);
    vhhub::TC(s, 52, 88, 26, 12, vhui::kText);
}
void drawStage(bool inCar, bool live, const std::string& model, uint64_t key) {
    using namespace vhhub;
    if (!inCar) {  // nothing to work on yet: an invitation, the shelf below can be looked through already
        T("Nothing on the lift yet", 960, 108, 30, vhui::kText, 1);
        T("Get into a vehicle: the workshop works on the one you sit in", 960, 152, 15, vhui::kMuted, 1);
        const float w = tw("INTO THE NEAREST VEHICLE", 13.f, true) + 40.f;
        const Rect b{960 - w / 2, 188, w, 40};
        vhui::button(b, "INTO THE NEAREST VEHICLE", vhui::kPrimary, 13.f);
        hitRect(b, HIT_STUDIO, H_ENTER);
        oval(960, 556, 420, 15, alpha(vhui::kTop, 0xFF));
        carShape(960, 556, 0.86f, alpha(vhui::kCardAlt, 0xFF), vhui::kDimText, vhui::kTop, vhui::kBack);
        return;
    }
    g_thumbPages.BeginFrame();
    if (live) return modeTag(std::string("LIVE") + kDot + "GAME CAMERA", 0xFF4F9AFF);
    bool unreadable = false;
    if (g_3d) {
        const Rect r{513, 126, 894, 492};
        OnModel on = onModel();
        const auto* const pieces = g_partsReadable ? vs3d::withParts(true, joaat(wsModelId(myVehicle()).c_str()), std::move(on.items), on.rims) : nullptr;
        if (!vs3d::drawFree(id3d(model), g_orbit, on.paint, r, pieces)) {  // no module, no archives, unknown model or too slow: pictures
            g_3d = false;
            logLine(("VINCO: 3D preview: no model of " + model + ": " + vs3d::whyNot(id3d(model))).c_str());
            say(!vs3d::canTurn() ? vs3d::noModule() : vs3d::has(id3d(model)) ? vs3d::kRefused : "No 3D model of this vehicle here (see the log). Pictures stay.", 3);
        } else if (vs3d::state() == -1) {
            unreadable = true;  // 3D stays chosen: the next vehicle may be fine
        } else {
            modeTag(std::string("3D") + kDot + "FROM YOUR GAME FILES", vhui::kBlue);
            if (vs3d::reading()) TC("Reading the model from your game files ...", 960, r.y, r.h, 16, vhui::kMuted, 1);
            if (pieces) {
                T(vhui::cutTo(on.say, 12.5f, 420.f), 1890, noteY(), 12.5f, vhui::kDimText, 2);
                T(std::string("C: ") + (g_paint3d < 0 && g_ownPaint ? "Your paint" : vs3d::kPaintNames[std::max(g_paint3d, 0)]), 1890, noteY() + 18.f, 12.5f, vhui::kDimText, 2);
                return;
            }
            const bool own = g_paint3d < 0 && g_ownPaint;
            T(own ? "The model in the paint of your car, without your parts." : g_paint3d < 0 ? "The game does not name your car's colour: a stock colour." : "The model in a stock colour, not your own car.", 1890, noteY(), 12.5f, vhui::kDimText, 2);
            T(std::string("C: ") + (own ? "Your paint" : vs3d::kPaintNames[std::max(g_paint3d, 0)]), 1890, noteY() + 18.f, 12.5f, vhui::kDimText, 2);
            return;
        }
    }
    char hash[24];
    snprintf(hash, sizeof(hash), "0x%016llX", static_cast<unsigned long long>(key));
    softR({kPicture.x - 8, kPicture.y - 6, kPicture.w + 16, kPicture.h + 12}, alpha(vhui::kCard, 0xFF), 10);
    const bool pic = drawAtlasTile("vehicle", "spawn_key64", hash, kPicture);
    softFrame({kPicture.x - 8, kPicture.y - 6, kPicture.w + 16, kPicture.h + 12}, vhui::kLine, 10);
    modeTag(pic ? "CATALOGUE PICTURE" : "NO PICTURE", vhui::kMuted);
    if (!pic) {
        carShape(960, 452, 0.72f, alpha(vhui::kCardAlt, 0xFF), vhui::kDimText, vhui::kTop, alpha(vhui::kCard, 0xFF));
        TC("No catalogue picture of this model", 960, 476, 30, 15, vhui::kMuted, 1);
    }
    if (unreadable) {
        const float w = tw(vs3d::kUnreadable, 13.f) + 36.f;
        softR({960 - w / 2, 142, w, 30}, alpha(vhui::kCard, 0xFF), 14);
        softFrame({960 - w / 2, 142, w, 30}, vhui::kLine, 14);
        TC(vs3d::kUnreadable, 960, 142, 30, 13, vhui::kAmber, 1);
    }
    const auto note = wrapTo(pic ? "A picture of the model, not of your own car: what you fit shows in LIVE." : "What you fit shows in LIVE.", 12.5f, 294.f, 3);
    for (size_t i = 0; i < note.size(); ++i) T(note[i], 1890, noteY() + i * 17.f, 12.5f, vhui::kDimText, 2);
}
void drawStatus(bool inCar) {
    using namespace vhhub;
    vhlang::Shown s = vhlang::shown(g_isBefore ? std::string("This is the car as it was before this visit.")
                                    : !inCar && !g_try.active && g_status == kIdle ? std::string("Look through the parts already. Fitting needs a vehicle.") : g_status);
    if (g_try.active && !g_isBefore) s.text += "  " + std::to_string(g_try.i + 1) + " / " + std::to_string(g_try.items.size());
    const uint32_t c = g_isBefore || g_tone == 1 ? vhui::kAmber : g_tone == 2 ? vhui::kGreen : g_tone == 3 ? vhui::kRed : vhui::kSoft;
    const vhlang::Shown shown = vhui::cutTo(s, 13.5f, 1500.f - 52.f);
    const float w = vhui::textW(shown, 13.5f) + 52.f;
    softR({960 - w / 2, 588, w, 32}, alpha(vhui::kCard, 0xFF), 15);
    softFrame({960 - w / 2, 588, w, 32}, vhui::kLine, 15);
    softR({960 - w / 2 + 14, 600, 8, 8}, c, 4);
    TC(shown, 960 + 8, 588, 32, 13.5f, g_tone || g_isBefore ? vhui::kText : vhui::kSoft, 1);
}
void drawTile(int i, float x, bool inCar) {
    using namespace vhhub;
    const Name& n = g_names[static_cast<size_t>(i)];
    const bool sel = i == g_partSel, fitted = isFitted(n), mine = visitIndex(n) >= 0;
    const Rect r{x, sel ? 757.f : 786.f, sel ? kTileSelW : kTileW, kTileB - (sel ? 757.f : 786.f)};
    softR(r, sel ? vhui::kSelected : vhui::kCardAlt, 8);
    softFrame(r, sel ? vhui::kMint : alpha(vhui::kLine, 0x60), 8);
    hitRect(r, HIT_STUDIO, H_PART + i);
    const Rect p{r.x + 9, r.y + 9, r.w - 18, sel ? 112.f : 96.f};
    const int group = n.cat >= 0 && static_cast<size_t>(n.cat) < g_groupOf.size() ? g_groupOf[static_cast<size_t>(n.cat)] : g_group;
    if (n.c1) swatch(p, n.c1, n.c2);
    else {
        softR(p, vhui::kTop, 5);
        glyph(group, p.x + p.w / 2, p.y + p.h / 2, sel ? 1.15f : 1.f, vhui::kDimText, vhui::kTop);
    }
    if (fitted || mine) {
        const float w = tw("ON", 12.f, true) + 18.f;
        softR({p.x + p.w - w - 4, p.y + 4, w, 20}, vhui::kMint, 4);
        TC("ON", p.x + p.w - w / 2 - 4, p.y + 4, 20, 12, vhui::kInk, 1);
    }
    const auto lines = wrapTo(n.name, 13.5f, r.w - 18, 2);
    float y = p.y + p.h + 6;
    for (const auto& l : lines) T(l, r.x + 9, y, 13.5f, sel ? vhui::kText : vhui::kSoft), y += 17.f;
    const std::string& list = g_wsCategories[static_cast<size_t>(std::max(0, n.cat))].label;
    const bool refused = g_refused.count(keyOf(n)) != 0;
    const std::string sub = mine ? "fitted just now" : fitted ? "on the car" : refused ? "not for this car" : atPlace() ? onsite::dollars(onsite::partPrice(group)) : !g_find.empty() ? list
                            : n.items.size() > 1 ? std::to_string(n.items.size()) + " versions" : list;
    const bool act = sel && (inCar ? !fitted || mine : true);
    const char* const what = mine ? "UNDO" : "FIT";
    const float button = std::max(52.f, tw(what, 12.5f, true) + 20.f);
    T(vhui::cutTo(sub, 12, r.w - 18 - (act ? button + 6 : 0)), r.x + 9, sel ? r.y + r.h - 25 : y, 12, mine || fitted ? vhui::kMint : refused ? vhui::kAmber : vhui::kMuted);
    if (act) {
        const Rect b{r.x + r.w - 9 - button, r.y + r.h - 35, button, 27};
        if (!inCar) quiet(b, what, false, H_FIT);
        else if (mine) quiet(b, what, true, H_FIT);
        else vhui::button(b, what, vhui::kPrimary, 12.5f), hitRect(b, HIT_STUDIO, H_FIT);
    }
}
void drawShelf(bool inCar) {
    using namespace vhhub;
    const Rect s{kShelfX, kShelfY, kShelfR - kShelfX, kShelfB - kShelfY};
    softR(s, alpha(vhui::kCard, 0xFF), 10);
    // The seven groups.
    constexpr float kTabH = 62.f;
    const float gw = s.w / kGroups;
    for (int g = 0; g < kGroups; ++g) {
        const Rect r{std::round(s.x + g * gw), s.y, std::round(gw), kTabH};
        const bool on = g == g_group && g_find.empty();
        if (on) softR(r, alpha(vhui::kMint, 0x26), 10), R(r.x, r.y + kTabH - 3, r.w, 3, vhui::kMint);
        if (g) R(r.x, r.y + 1, 1, kTabH - 1, vhui::kLine);
        softR({r.x + 18, r.y + 19, 24, 24}, on ? vhui::kMint : vhui::kTrack, 12);
        TC(std::to_string(g + 1), r.x + 30, r.y + 19, 24, 12.5f, on ? vhui::kInk : vhui::kSoft, 1);
        // "Body" is a person's body in the language tables; a car's has a word of its own in German and Spanish.
        T(g == 2 && vhlang::current() != vhlang::EN ? "Car body" : kGroupName[g], r.x + 54, r.y + 12, 15, on ? vhui::kText : vhui::kSoft);
        T(vhui::cutTo(g == 5 && atPlace() ? "Engine, brakes" : kGroupHint[g], 12, r.w - 54 - 8), r.x + 54, r.y + 34, 12, vhui::kMuted);
        hitRect(r, HIT_STUDIO, H_GROUP + g);
    }
    R(s.x, s.y + kTabH, s.w, 1, vhui::kLine);
    softFrame(s, vhui::kLine, 10);
    // The search field, always at the right end.
    std::string typed;
    { std::lock_guard<std::mutex> lock(g_findLock); typed = g_findText; }
    const bool typing = g_findActive.load();
    const Rect f{1675, 706, 210, 36};
    softR(f, typing ? vhui::kSelected : vhui::kTop, 6);
    softFrame(f, typing ? vhui::kMint : vhui::kLine, 6);
    {
        const uint32_t gc = typing ? vhui::kMint : vhui::kMuted;
        oval(f.x + 18, f.y + 16, 6, 6, gc), oval(f.x + 18, f.y + 16, 4.2f, 4.2f, typing ? vhui::kSelected : vhui::kTop), line(f.x + 22, f.y + 20, f.x + 27, f.y + 25, 2.2f, gc);
    }
    const bool caret = typing && GetTickCount64() / 500 % 2 == 0;
    TC(typed.empty() && !typing ? vhlang::shown("Find a part") : vhui::typedText(typed, 13.5f, f.w - 36 - 10, caret), f.x + 36, f.y, f.h, 13.5f, typed.empty() && !typing ? vhui::kMuted : vhui::kText);
    hitRect(f, HIT_STUDIO, H_FIND);
    const float rowY = 709.f, rowH = 30.f;
    if (!g_find.empty()) {  // hits of all lists instead of the group's lists
        std::string t = std::to_string(g_names.size()) + (g_names.size() == 1 ? " part found in all lists" : " parts found in all lists");
        if (g_findCut) t = "the first " + std::to_string(g_names.size()) + " parts found: type more to narrow it down";
        TC(t, kRowX, rowY, rowH, 14, vhui::kText);
        const float w = tw("CLEAR", 12.5f, true) + 26.f;
        chipButton({kRowX + tw(t, 14) + 18, rowY, w, rowH}, "CLEAR", false, vhui::kMint, H_FIND_CLEAR);
        TC("ENTER keep  \xC2\xB7  ESC clear", f.x - 20, rowY, rowH, 12.5f, vhui::kMuted, 2);
    } else {
        // The group's lists as chips; the row slides so that the open list is on it.
        const int cats = static_cast<int>(g_cats.size());
        const float right = 1530.f;
        const auto labelOf = [](int ci) {
            const size_t c = static_cast<size_t>(g_cats[static_cast<size_t>(ci)]);
            return vhlang::Shown{vhlang::tr(g_wsCategories[c].label) + "  " + std::to_string(g_uniques[c])};
        };
        const auto widthOf = [&](int ci) { return std::round(vhui::textW(labelOf(ci), 13.f) + 30.f); };
        g_catFirst = std::clamp(g_catFirst, 0, std::max(0, g_catSel));
        for (; g_catFirst < g_catSel; ++g_catFirst) {
            float x = kRowX + 40;
            for (int i = g_catFirst; i <= std::min(cats - 1, g_catSel + (g_catSel + 1 < cats)); ++i) x += widthOf(i) + 8;
            if (x - 8 <= right) break;
        }
        // Room at the end: slide back so that the row is full.
        while (g_catFirst > 0) {
            float x = kRowX + 40;
            for (int i = g_catFirst - 1; i < cats; ++i) x += widthOf(i) + 8;
            if (x - 8 > right) break;
            --g_catFirst;
        }
        float x = kRowX + 40;
        int last = g_catFirst - 1;
        for (int i = g_catFirst; i < cats; ++i) {
            const float w = widthOf(i);
            if (x + w > right) break;
            chipButton({x, rowY, w, rowH}, labelOf(i), i == g_catSel, vhui::kMint, H_CAT + i);
            x += w + 8;
            last = i;
        }
        const auto arrow = [&](float ax, const char* sign, bool can, int arg) {
            const Rect r{ax, rowY, 32, rowH};
            softFrame(r, vhui::kLine, 14);
            TC(sign, r.x + 16, r.y - 1, r.h, 17, can ? vhui::kText : vhui::kDimText, 1);
            hitRect(r, HIT_STUDIO, arg);
        };
        arrow(kRowX, "\xE2\x80\xB9", g_catFirst > 0, H_LIST_PREV);
        arrow(x, "\xE2\x80\xBA", last + 1 < cats, H_LIST_NEXT);
        if (cats) TC("list " + std::to_string(g_catSel + 1) + " of " + std::to_string(cats), f.x - 20, rowY, rowH, 13, vhui::kMuted, 2);
    }
    // The parts.
    const int names = static_cast<int>(g_names.size());
    if (!names) {
        const bool data = !g_wsCategories.empty();
        if (!data && !g_wsParts.empty()) return TC(g_wsSorted < g_wsParts.size() ? "Sorting the parts of the game: a few seconds, once ..." : "The game did not say where its parts go: see the log.", 960, 830, 40, 17, vhui::kSoft, 1);
        TC(!data ? wsNothingYet() : "No part of that name in any list.", 960, 830, 40, 17, vhui::kSoft, 1);
        TC(!data ? g_wsStatus : std::string("Try a shorter word, or ESC to go back to the lists."), 960, 862, 30, 13, vhui::kMuted, 1);
        return;
    }
    g_partSel = std::clamp(g_partSel, 0, names - 1);
    const int most = std::max(0, names - kTiles);  // one tile of air on both sides of the selected one
    g_partFirst = std::clamp(g_partFirst, std::max(0, g_partSel - kTiles + 2), std::max(0, g_partSel - 1));
    g_partFirst = std::clamp(g_partFirst, 0, most);
    float x = kRowX;
    for (int i = g_partFirst; i < std::min(names, g_partFirst + kTiles); ++i) {
        drawTile(i, x, inCar);
        g_tryOn.tile({x, i == g_partSel ? 757.f : 786.f, i == g_partSel ? kTileSelW : kTileW, kTileB - (i == g_partSel ? 757.f : 786.f)}, i);
        x += (i == g_partSel ? kTileSelW : kTileW) + kTileGap;
    }
    // Where you are in the list; a click on the line jumps there.
    const std::string where = "part " + std::to_string(g_partSel + 1) + " of " + std::to_string(names);
    TC(where, kRowX, 966, 28, 13, vhui::kMuted);
    const std::string how = "NUM 4/6 moves along the shelf";
    TC(how, kRowR, 966, 28, 12.5f, vhui::kDimText, 2);
    const float bx = kRowX + std::max(130.f, tw(where, 13) + 20), bw = kRowR - tw(how, 12.5f) - 20 - bx;
    softR({bx, 978, bw, 4}, vhui::kTrack, 2);
    const float thumb = std::max(24.f, bw / names);
    softR({bx + (names > 1 ? (bw - thumb) * g_partSel / (names - 1) : 0.f), 976, thumb, 8}, vhui::kMint, 4);
    for (int i = 0; i < kJumps; ++i) hitRect({bx + i * bw / kJumps, 968, bw / kJumps, 24}, HIT_STUDIO, H_JUMP + i);
}
void drawFooter(bool inCar, bool live) {
    using namespace vhhub;
    R(0, kFootY, vhui::kRefW, vhui::kRefH - kFootY, vhui::kTop);
    R(0, kFootY, vhui::kRefW, 1, vhui::kLine);
    const float cy = kFootY + (vhui::kRefH - kFootY) / 2;
    float x = 24;
    const auto hint = [&](const std::string& key, const std::string& label, float limit) {
        const float w = vhui::textW(key, 12.5f, true) + 18.f, need = w + 8 + tw(label, 13);
        if (x + need > limit) return;
        softR({x, cy - 13, w, 26}, vhui::kTrack, 5);
        TC(key, x + w / 2, cy - 13, 26, 12.5f, vhui::kText, 1);
        TC(label, x + w + 8, cy - 13, 26, 13, vhui::kMuted);
        x += need + 18;
    };
    const float kLimit = atPlace() ? 1896.f : 1780.f;  // the menu's own key stands behind it, not at a place
    if (g_findActive) {
        hint("A-Z", "Type a part or a list", kLimit), hint("NUM 4/6", "Part", kLimit), hint("NUM 5", "Fit", kLimit), hint("ENTER", "Keep the hits", kLimit), hint("ESC", "Clear", kLimit);
    } else {
        hint("NUM 7/9", "Group", kLimit), hint("NUM 8/2", "List", kLimit), hint("NUM 4/6", "Part", kLimit), hint("NUM 5", inCar ? "Fit / undo" : "Get into the closest vehicle", kLimit);
        if (atPlace() && billSum()) hint("NUM -", "Pay", kLimit);
        if (atPlace() && g_bill.damaged) hint("R", "Repair", kLimit);
        if (comparables()) hint("NUM 0", "Hold: as before", kLimit);
        if (inCar && (live || g_3d || liveMay())) hint("NUM .", live || g_3d ? "Camera" : "LIVE", kLimit);
        if (inCar) hint("NUM +", "Pictures / 3D / LIVE", kLimit);
        hint("NUM /", "Find", kLimit);
        if (inCar && (live || g_3d)) hint("MOUSE  WASD", "Turn", kLimit), hint("WHEEL  Z/X", "Zoom", kLimit);
        hint("ESC", atPlace() ? "Leave" : "Back", kLimit);
    }
    x = 1810;
    if (!atPlace()) hint("F4", "MENU", vhui::kRefW + 40);
}
void draw() {
    using namespace vhhub;
    if (istudio::g_open) return istudio::draw();
    if (wstudio::g_open) return wstudio::draw();
    if (vhcarpics::studioClear() && g_camOn) return;  // the moment of the picture
    buildNames();
    const Vehicle v = myVehicle();
    const bool inCar = v.valid();
    const uint64_t key = inCar ? ENTITY::GET_ENTITY_MODEL(v) : 0;
    const std::string model = inCar ? vehicleModelName(key) : std::string();
    const bool live = g_live && g_camOn && inCar;
    if (live) vinco::draw::fill({0, fy(kBar), 1, fy(kFootY - kBar)}, 0x00000006);  // the game shows; a trace of alpha keeps the mouse on the menu
    else drawBackdrop();
    hitRect({0, 0, vhui::kRefW, vhui::kRefH}, HIT_STUDIO, 0);  // nothing under the studio takes a click
    drawStage(inCar, live, model, key);
    if (inCar) drawCards(model), drawHidden(), drawViews();
    drawStatus(inCar);
    drawShelf(inCar);
    drawTop(inCar, model);
    drawFooter(inCar, live);
}

// ---------------------------------------------------------------------------------------------------- input
int g_characterTab = 1;  // where the CHARACTER chip opens the character editor: Body; openWardrobe() asks for Wardrobe
void goTo(int studio) {
    if (atPlace()) return;  // its place has one studio
    if (studio == 3 && !g_openWeapon) return notify("The weapon studio is coming");
    if (studio == 4 && !g_openCharacter) return notify("The character editor is coming");
    if (const int own = g_ownScreen()) {  // a chip of the weapon workshop or the character editor
        if (own == studio) return;
        g_closeOwnScreens();
        if (studio < 3) open();
    }
    if (studio != 0) g_live = false;
    g_findActive = false;
    if (studio >= 3) {
        close();
        const int tab = g_characterTab;
        g_characterTab = 1;
        g_last = studio;
        return studio == 3 ? g_openWeapon() : g_openCharacter(tab);
    }
    if (studio != 1) wstudio::close();
    if (studio != 2) istudio::close();
    if (studio == 1 && !wstudio::g_open) wstudio::open();
    if (studio == 2 && !istudio::g_open) istudio::open(0);
    g_last = studio;
}
// STUDIO in the header: the one used last in this session, the vehicle's first.
void openLast() {
    const int last = g_last;
    open();  // sets g_last to 0, or to the studio that VINCO_STUDIO_START has opened: that one stays
    goTo(g_last ? g_last : last);
}
// The row "Open the wardrobe studio": the character editor's Wardrobe tab once it is there, until then the wardrobe itself.
void openWardrobe() {
    open();
    if (g_openCharacter) g_characterTab = 0;
    goTo(g_openCharacter ? 4 : 1);
}
void openInspect(int kind) {
    open();
    istudio::open(kind);
    g_last = 2;
}
void set3d() {
    g_live = false;
    g_3d = !g_3d;
    if (g_3d && !vs3d::canTurn()) {
        g_3d = false;
        say(vs3d::noModule(), 3);
    }
    if (g_3d && !viewWorks(g_view)) setView(V_FREE, false);
}
void toggleLive() {
    if (!liveMay()) return say("LIVE is a Lab: switch Labs on in Settings first.", 3);
    g_live = !g_live;
    if (g_live) g_3d = false, say(kIdle);
}
void pickView(int v) {
    if (viewWorks(v)) return setView(v, true);
    say(g_3d ? "The 3D model turns round its middle: only LIVE goes to a wheel or inside." : "A catalogue picture cannot be turned: choose 3D or LIVE.", 3);
}
void enterNearest() {
    enterNearestVehicle();
    g_nextRead = 0;
    say(kIdle);
}
void click(int arg) {
    if (arg >= H_TAB && arg <= H_TAB + 4) return goTo(arg - H_TAB);
    if (arg >= istudio::kBase) {
        if (!istudio::g_open) return;
        if (arg == istudio::kBase + istudio::H_CLOSE) return close();
        return istudio::click(arg - istudio::kBase);
    }
    if (arg >= wstudio::kBase) {
        if (!wstudio::g_open) {  // inside the character editor: its columns only, the host has the bar
            if (wstudio::shown() && arg != wstudio::kBase + wstudio::H_CLOSE && arg != wstudio::kBase + wstudio::H_VEHICLE)
                wstudio::click(arg - wstudio::kBase);
            return;
        }
        if (arg == wstudio::kBase + wstudio::H_CLOSE) return close();
        if (arg == wstudio::kBase + wstudio::H_VEHICLE) { wstudio::g_open = false; return; }
        return wstudio::click(arg - wstudio::kBase);
    }
    if (arg != H_FIND) g_findActive = false;  // a click elsewhere ends the typing, the hits stay
    const int names = static_cast<int>(g_names.size());
    switch (arg) {
        case H_CLOSE: return leaveOrAsk();
        case H_PAY: return pay();
        case H_REPAIR: return orderRepair();
        case H_SHOWER: return fitShower();
        case H_LIVE: return toggleLive();
        case H_PICTURES: g_live = g_3d = false; return;
        case H_3D: return myVehicle().valid() ? set3d() : say("Get into a vehicle first.", 3);
        case H_UNDO: return undoAll();
        case H_BEFORE:
            if (comparables()) g_toggleBefore = true;
            else say("Nothing to compare yet: fit a part first.");
            return;
        case H_PREVIEW: g_toggleBefore = false; return;
        case H_FIND: g_findActive = true; return;
        case H_FIND_CLEAR: return findClear();
        case H_LIST_PREV: return setList(std::max(0, g_catSel - 1));
        case H_LIST_NEXT: return setList(std::min(static_cast<int>(g_cats.size()) - 1, g_catSel + 1));
        case H_FIT: return fitName(g_partSel);
        case H_ENTER: return enterNearest();
        case H_PHOTO: return vhcarpics::studioPress();
        default: break;
    }
    if (arg >= H_PART) {
        const int i = arg - H_PART;
        if (i == g_partSel) fitName(i);  // first click selects, the second fits (as a tile and its button)
        else if (i < names) g_partSel = i;
        return;
    }
    if (arg >= H_JUMP) { if (names) g_partSel = std::clamp((arg - H_JUMP) * names / (kJumps - 1), 0, names - 1); return; }
    if (arg >= H_CAT) return setList(std::clamp(arg - H_CAT, 0, std::max(0, static_cast<int>(g_cats.size()) - 1)));
    if (arg >= H_VISIT) return undoEntry(static_cast<int>(g_visit.size()) - 1 - (arg - H_VISIT));
    if (arg >= H_GROUP && arg < H_GROUP + kGroups) return setGroup(arg - H_GROUP);
    if (arg >= H_VIEW && arg < H_VIEW + kViews) return pickView(arg - H_VIEW);
}
void stepBack() {  // one thing a press: the typing, the hits, the studio
    if (g_findActive) g_findActive = false;
    else if (searching()) findClear();
    else leaveOrAsk();
}
// NUM 0 is Back; held down it shows the car as it was. So it only goes back when it was a short press, and only waits for
// that while there is something to compare. ESC and Backspace stay a plain Back.
bool peekKey() {
    static bool held = false;
    static ULONGLONG since = 0, drain = 0;
    const ULONGLONG now = GetTickCount64();
    const bool down = keyDownRaw(VK_NUMPAD0) || keyDownRaw(VK_INSERT);
    if (!held) {
        if (now < drain) take(actBack);
        if (!down || !comparables()) return false;
        held = true, since = now;
    }
    take(actBack);
    if (down) {
        if (now - since > 220) g_peek = true;
        return true;
    }
    held = false, drain = now + 120;
    const bool tap = !g_peek;
    g_peek = false;
    if (tap) stepBack();
    return tap;
}
void input() {
    if (istudio::g_open) return istudio::input();
    if (wstudio::g_open) return wstudio::input();
    take(actLauncher);
    if (peekKey()) return;
    if ((g_findActive || searching()) && take(actBack)) return stepBack();  // with nothing left of it the menu closes the studio
    if (atPlace()) {
        if (take(actBack)) return stepBack();
        if (take(actRowKey)) pay();
        static bool rWas = false;
        const bool r = !g_findActive && keyDownRaw('R');
        if (r && !rWas) orderRepair();
        rWas = r;
    }
    const int wheel = overlayTakeMouseWheel();
    if (take(actSearch)) g_findActive = true;
    if (take(actPageAfter)) setGroup(g_group + 1);
    if (take(actPageBefore)) setGroup(g_group - 1);
    const int names = static_cast<int>(g_names.size());
    int list = (take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0);
    int move = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0) + (take(actGroupAfter) ? 10 : 0) - (take(actGroupBefore) ? 10 : 0);
    // The mouse: drag on the stage turns the car, the wheel zooms there; over the shelf the wheel moves the lists or the parts.
    const bool turns = myVehicle().valid() && (g_live ? g_camOn : g_3d && vs3d::canTurn());
    float mx = 0.f, my = 0.f;
    const bool mouse = overlayMousePosition(&mx, &my);
    if (turns) {
        const vs3d::Orbit was = g_orbit;
        vs3d::orbitInput(g_orbit, kStage, wheel);
        if (!g_findActive) {  // the letters are free here: the menu keeps the keyboard from the game
            const auto key = [](int vk) { return keyDownRaw(vk) ? 1.f : 0.f; };
            const float yaw = key('D') - key('A'), lift = key('W') - key('S'), zoom = key('Z') - key('X');
            if (yaw || lift || zoom) {
                g_orbit.yaw = std::fmod(g_orbit.yaw + yaw * 3.f + 720.f, 360.f);
                g_orbit.elevation = std::clamp(g_orbit.elevation + lift * 1.5f, -80.f, 80.f);
                g_orbit.zoom = std::clamp(g_orbit.zoom * (1.f + 0.025f * zoom), 0.6f, 3.f);
                g_orbit.movedAt = GetTickCount64();
            }
            static bool cWas = false;
            const bool c = key('C') > 0.f;
            if (c && !cWas && g_3d) g_paint3d = g_paint3d >= 7 ? -1 : g_paint3d + 1;
            cWas = c;
        }
        if (g_live) g_orbit.elevation = std::clamp(g_orbit.elevation, -4.f, 60.f);
        if (was.yaw != g_orbit.yaw || was.elevation != g_orbit.elevation || was.zoom != g_orbit.zoom) {
            g_viewPicked = true;
            if (g_view < V_WHEEL && (was.yaw != g_orbit.yaw || was.elevation != g_orbit.elevation)) g_view = V_FREE;  // round a wheel you stay at the wheel
        }
    }
    if (wheel && mouse && my * vhui::kRefH >= kShelfY) (my * vhui::kRefH < 750.f ? list : move) += wheel > 0 ? -1 : 1;
    if (list && g_find.empty()) setList(g_catSel + list);
    if (move && names) g_partSel = std::clamp(g_partSel + move, 0, names - 1);
    if (take(actChoose)) myVehicle().valid() ? fitName(g_partSel) : enterNearest();
    if (take(actPin) && myVehicle().valid()) {  // pictures, 3D, LIVE, one after the other; what is not there is skipped
        if (g_live) g_live = g_3d = false;
        else if (g_3d) g_3d = false, toggleLive();
        else { set3d(); if (!g_3d) toggleLive(); }
    }
    if (take(actNextPart) && myVehicle().valid()) {
        if (!g_live && !g_3d) toggleLive();
        else for (int i = 1; i <= kViews; ++i) if (const int v = (g_view + i) % kViews; viewWorks(v)) { setView(v, true); break; }
    }
}
}  // namespace vstudio
