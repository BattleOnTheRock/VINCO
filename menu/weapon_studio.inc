// Weapon workshop studio (2026-12-22): the weapon in your hands on a stage, its slots as the tabs of a shelf.
//
//   stage   LIVE: the middle of the menu stays open and the game shows through. With Labs on a script camera
//           looks at the weapon object in your hands (left, right, muzzle, sights, free turn); without Labs the game's own
//           camera stays and the weapon is seen in your hands. PICTURES: the catalogue picture of this kind of weapon.
//           3D (where VincoStudio.dll runs, it opens with this): the model with the parts the gun carries (menu/studio3d.inc),
//           and the tile under the mouse or the chosen one tried on.
//   left    the weapon, the way parts are fitted, three saved builds for this weapon (VINCO_WeaponBuilds.ini).
//   right   what was changed here, each with its undo; the sum of what the fitted parts change by the game's catalogue.
//   shelf   one tab per slot group, one chip per slot where a tab holds several, the parts as tiles.
//
// Two ways, both existing code that is only called from here:
//   the game's way   INVENTORY > Workshop > "Parts, finishes, camos" (menu/features/gunsmith.h). The
//                    part is booked into the gun's slot and fitted by the game; it is read back from the inventory after
//                    every step, so ON, the changes and the builds are what the game says, not what was asked for.
//   any weapon [Lab] "Weapon workshop (parts from any weapon)" (menu.cpp: wsFitWeaponPart, wsRemoveWeaponPart, wsPartOn).
//
// The gun's inventory is read when the weapon changes and after each fitting, never every frame. No row, page or saved
// setting is replaced. Untested in game on the day it was written.
// Included by menu.cpp after game_state.inc (kGunInfo, widgetPoly); weaponTitle is declared further up.
namespace wpstudio {
// The other studios in the top bar. The shell connects them; a chip without a target is drawn dim and does nothing.

extern const int kBase = 300000;  // this screen's share of HIT_STUDIO
constexpr uint32_t kUnarmed = 0x5595784Fu;
enum Way { GAME, ANY };
enum View { PICTURES, MODEL, LIVE };
#include "forward/K4.tabs.inc"

// The words of a gun that mean something else in the rest of the menu ("Grip", "Stock", "Handling") have lines of their own
// in lang/: "gun: Grip => ...". Only these words are looked up that way; a number behind one stays.
vhlang::Shown gunWord(const std::string& english) {
    if (vhlang::current().load(std::memory_order_relaxed) == vhlang::EN) return {english};
    static const std::unordered_set<std::string> known = [] {
        std::unordered_set<std::string> all{"Handling", "Accuracy", "Range", "Version", "TAKE OFF"};
        for (const Kind& k : kKind) all.insert(k.name);
        for (const char* t : kTabName) all.insert(t);
        return all;
    }();
    std::string word = english, number;
    if (const size_t at = english.find_last_not_of("0123456789"); at != std::string::npos && at + 1 < english.size() && english[at] == ' ')
        word = english.substr(0, at), number = english.substr(at);
    if (!known.count(word)) return vhlang::shown(english);
    const std::string asked = "gun: " + word, got = vhlang::tr(asked);
    return got.rfind("gun: ", 0) == 0 ? vhlang::shown(english) : vhlang::Shown{got + number};
}

struct Entry {
    uint32_t item = 0;
    std::string name, from;             // from: "No. 12" of a palette, or the weapon a part is listed for (any weapon)
    int handling = 0, accuracy = 0, range = 0;
    uint16_t needs = 0, gives = 0;      // bits of kWmNeeds: what the part wants another part to carry, what it carries itself
    bool standard = false, on = false;  // on: only kept for "any weapon" (read from the weapon object)
};
struct Group {                          // one slot of the gun (the game's way) or one list (any weapon)
    uint32_t slot = 0, on = 0;          // on: the item the game says is fitted in it, 0 = nothing or not read
    std::string name;
    bool standard = false, version = false;
    std::vector<Entry> entries;
};
struct Shelf { int tab = 0; std::vector<Group> groups; };
struct Change {                         // one slot (the game's way) or one part (any weapon) that is not as it was
    uint32_t weapon = 0, slot = 0, before = 0, after = 0;
    int way = GAME;
    std::string kind, beforeName, afterName;
};
using Build = wpbuilds::Build;  // menu/weapon_builds.h: the line of the file
struct Job { uint32_t slot = 0, item = 0; std::string kind, name; bool off = false; };

bool g_open = false;
int g_way = GAME, g_view = LIVE;
uint32_t g_weapon = 0, g_seen = 0;      // the weapon on the stage; a new one counts once it was held for a moment
ULONGLONG g_seenAt = 0, g_nextLook = 0, g_nextMarks = 0;
std::string g_name, g_info;
const vhgs::GunInfo* g_gunInfo = nullptr;
std::vector<Shelf> g_game, g_any;
bool g_everyWeapon = false, g_anyBuilt = false;  // any weapon: only this kind's own list, or all of them
int g_tab = 0, g_group = 0, g_sel = 0;  // indices into the shelf, its groups and its tiles (with the "nothing" tile)
vhports::Gun g_gun;
bool g_gunOk = false;
std::string g_gunWhy;
uint32_t g_shelfBase = 0;               // the base part the shelf was made for: a named version may have other places
std::vector<uint32_t> g_lateNames;      // places whose name was still being looked up then
int g_sum[2][3] = {};                   // handling, accuracy, range of the fitted parts by the catalogue: now, before the changes
uint16_t g_given = 0;                   // what the fitted parts carry
std::vector<Change> g_changes;
std::vector<Build> g_builds;
KeptFile g_buildsFile;
keptlines::Refused g_buildsRefused;  // lines of the file that are no build: they stay in it (menu/kept_lines.h)
int g_dropAsk = -1;                     // the build whose x was clicked once
ULONGLONG g_dropAskAt = 0;
std::deque<Job> g_jobs;
struct Running { bool on = false; Job job; uint32_t weapon = 0, before = 0; std::string beforeName; } g_run;
ULONGLONG g_nextJob = 0, g_waitSince = 0;
bool g_riskKnown = false;               // the warning about the save was read once in this session
std::vector<Job> g_ask;                 // what waits for that answer
struct Place { uint32_t weapon = 0; int tab = 0, group = 0, sel = 0; } g_place;  // where the shelf stood for the last weapon
unsigned g_listed = 0;                  // goods::version() the shelf was made from
unsigned g_anyListed = 0;               // g_wsWeaponsMade the parts of any weapon were made from
ULONGLONG g_doneAt = 0;                 // the last part was finished: the gun may be out of sight for a moment
bool g_num0 = false, g_asBefore = false, g_numWas[3] = {};
ULONGLONG g_num0At = 0;
const char* const kHint = "Slots are the tabs of the shelf; each tab shows what is fitted.";
std::string g_status = kHint;
vs3d::Orbit g_orbit3d{20.f, 10.f};       // 3D: from its right side, the muzzle to the right
vs3d::Preview g_tryOn;                   // 3D: the tile that is shown on the model before it is fitted
bool g_viewPicked = false;               // you chose a view: it stays

bool isOpen() { return g_open; }
std::vector<Shelf>& shelf() { return g_way == ANY ? g_any : g_game; }
Group* group() {
    auto& s = shelf();
    if (s.empty()) return nullptr;
    auto& gs = s[static_cast<size_t>(std::clamp(g_tab, 0, static_cast<int>(s.size()) - 1))].groups;
    return gs.empty() ? nullptr : &gs[static_cast<size_t>(std::clamp(g_group, 0, static_cast<int>(gs.size()) - 1))];
}
// A slot without a standard part can be empty: its first tile is "nothing".
bool hasNone(const Group& g) { return g_way == GAME && !g.standard && !g.version; }
int tiles(const Group& g) { return static_cast<int>(g.entries.size()) + (hasNone(g) ? 1 : 0); }
const Entry* entryAt(const Group& g, int tile) {
    const int i = tile - (hasNone(g) ? 1 : 0);
    return i < 0 || i >= static_cast<int>(g.entries.size()) ? nullptr : &g.entries[static_cast<size_t>(i)];
}
std::string nameIn(const Group& g, uint32_t item) {
    if (!item) return g.standard || g.version ? "as sold" : "nothing";
    for (const Entry& e : g.entries) if (e.item == item) return e.name;
    return wsHex(item);
}
const Change* changeOf(const Group& g) {
    for (const Change& c : g_changes) if (c.weapon == g_weapon && c.way == GAME && c.slot == g.slot) return &c;
    return nullptr;
}
uint32_t shownOn(const Group& g) {  // NUM 0 held: what the slot held before the first change
    if (g_asBefore) if (const Change* c = changeOf(g)) return c->before;
    return g.on;
}
int changeCount() {
    return static_cast<int>(std::count_if(g_changes.begin(), g_changes.end(), [](const Change& c) { return c.weapon == g_weapon; }));
}
bool busy() { return g_run.on || !g_jobs.empty(); }

// ---------------------------------------------------------------------------------------------------- the shelf's content
bool ownList() { return !g_game.empty(); }  // the game names parts for the weapon in hand
void sortIn(std::vector<Shelf>& out, std::vector<Group> (&byTab)[kTabs]) {
    out.clear();
    for (int t = 0; t < kTabs; ++t) {
        if (byTab[t].empty()) continue;
        out.push_back({t, std::move(byTab[t])});
    }
}
// The tab of a place by the game's own word for it, else by the words in its name (slot_tabs.h); its tabs have the names of the shelf's.
int tabOfRaw(uint32_t slot, const std::string& name) {
    const char* const wanted = vhslots::kTabNames[vhslots::tabOfPlace(vinco::goods::placeWords(slot), textcore::lower(name))];
    for (int t = 0; t < kTabs; ++t) if (std::strcmp(kTabName[t], wanted) == 0) return t;
    return T_MORE;
}
uint32_t baseNow() {
    const vhports::Part* const base = g_gunOk ? vhports::basePart(g_gun) : nullptr;
    return base ? base->item : 0;
}
void buildGame() {
    using namespace vhports;
    std::vector<Group> byTab[kTabs];
    g_lateNames.clear();
    const WmWeapon* w = g_weapon ? catalogWeapon(g_weapon, g_shelfBase = baseNow()) : nullptr;
    for (int i = 0; w && i < w->count; ++i) {
        const WmSlot& s = kWmSlots[w->first + i];
        const Kind& k = kKind[std::min<size_t>(s.kind, std::size(kKind) - 1)];
        // A place of no known kind (slide, magwell, handguard ...) stands under the name the game has for it, else under its tab's.
        const std::string own = k.tab == T_MORE ? vinco::goods::placeName(s.slot) : std::string();
        if (k.tab == T_MORE && vinco::goods::memory().waiting(s.slot)) g_lateNames.push_back(s.slot);
        const int tab = s.kind == static_cast<uint8_t>(vinco::goods::Kind::more) ? tabOfRaw(s.slot, own) : k.tab;
        const std::string name = !own.empty() ? own : tab == k.tab ? k.name : kTabName[tab];
        Group g;
        g.slot = s.slot;
        g.name = name;
        int same = 0;
        for (const Group& o : byTab[tab]) same += o.name.rfind(name, 0) == 0 && o.name.size() <= name.size() + 2;
        if (same) g.name += " " + std::to_string(same + 1);
        if (s.palette >= 0 && static_cast<size_t>(s.palette) < std::size(kWmPalettes)) {
            const WmPalette& pl = kWmPalettes[s.palette];
            for (uint16_t n = 0; n < pl.count; ++n) {
                Entry e;
                e.item = kWmFinishes[pl.first + n].hash;
                e.name = kWmFinishes[pl.first + n].name;
                e.from = "No. " + std::to_string(n + 1);
                if (e.name.empty()) e.name = g.name + " " + std::to_string(n + 1), e.from = "unnamed in the game";
                g.entries.push_back(std::move(e));
            }
        } else {
            for (uint16_t n = 0; n < s.count; ++n) {
                const WmPart& p = kWmParts[s.first + n];
                Entry e;
                e.item = p.hash;
                e.name = p.name;
                if (e.name.empty()) e.name = g.name + " " + std::to_string(n + 1), e.from = "unnamed in the game";
                e.handling = p.handling, e.accuracy = p.accuracy, e.range = p.range;
                e.needs = p.needs, e.gives = p.gives;
                e.standard = (p.flags & 1) != 0;
                g.standard = g.standard || e.standard;
                g.entries.push_back(std::move(e));
            }
        }
        if (!g.entries.empty()) byTab[tab].push_back(std::move(g));
    }
    if (const uint32_t at = g_weapon ? uniqueSlot(g_weapon) : 0) {  // the game's one-of-a-kind versions, in the gun's own slot
        Group g;
        g.slot = at;
        g.name = "Version";
        g.version = true;
        const uint32_t normal = g_gunOk ? vinco::gunsmith::normalPart(g_gun.is) : w ? w->basePart : 0;
        const bool isUnique = std::any_of(std::begin(kUniqueWeapons), std::end(kUniqueWeapons), [&](const UniqueWeapon& u) { return u.part == normal; });
        if (normal && !isUnique) {
            Entry e;
            e.item = normal, e.name = "Normal version", e.from = "as sold everywhere", e.standard = true;
            g.entries.push_back(std::move(e));
        }
        for (const UniqueWeapon& u : kUniqueWeapons) {
            if (u.weapon != g_weapon) continue;
            Entry e;
            e.item = u.part, e.name = u.name;
            e.from = u.kind == 0 ? std::string(u.shop) : u.kind == 1 ? std::string("a story character's own") : std::string("named for its carrier");
            g.entries.push_back(std::move(e));
        }
        byTab[T_VERSION].push_back(std::move(g));
    }
    sortIn(g_game, byTab);
}
void buildAny() {
    std::vector<Group> byTab[kTabs];
    std::unordered_set<uint32_t> seen;
    auto add = [&](int tab, uint32_t item, const std::string& name, std::string from) {
        if (!seen.insert(item).second) return;
        if (byTab[tab].empty()) byTab[tab].emplace_back(), byTab[tab].back().name = kTabName[tab];
        Entry e;
        e.item = item, e.name = name, e.from = std::move(from);
        byTab[tab].back().entries.push_back(std::move(e));
    };
    for (const auto& p : g_wsWeaponParts) {
        if (!g_everyWeapon && p.weapon != g_weapon) continue;
        const int tab = p.kind == vinco::goods::Kind::more ? tabOfRaw(p.place, p.slot) : kKind[static_cast<size_t>(p.kind)].tab;
        add(tab, p.item, p.name.empty() ? wsHex(p.item) : p.name, g_everyWeapon ? wsWeaponName(p.weapon) : p.slot);
    }
    for (const auto& d : g_wsDecorations) add(T_FINISH, d.item, d.name.empty() ? wsHex(d.item) : d.name, d.slot);
    sortIn(g_any, byTab);
    g_anyBuilt = true, g_anyListed = g_wsWeaponsMade;
}
uint32_t inHand() {
    const uint32_t w = me().valid() ? wsReadWeaponInHand() : 0;
    return w == kUnarmed ? 0 : w;
}
// The gun as the game's inventory has it. Walks the character's items: only on a new weapon and after a fitting.
void walkGun() {
    using namespace vhports;
    g_gunWhy.clear();
    g_gunOk = g_weapon && (catalogWeapon(g_weapon) || uniqueSlot(g_weapon)) && readGun(g_weapon, &g_gun, &g_gunWhy);
}
void markFitted() {
    using namespace vhports;
    g_given = 0;
    for (Shelf& s : g_game)
        for (Group& g : s.groups) {
            const Part* p = g_gunOk ? partIn(g_gun, g.slot) : nullptr;
            g.on = p && p->fitted ? p->item : 0;
            for (const Entry& e : g.entries) if (g.on && e.item == g.on) g_given |= e.gives;
        }
}
void sumUp() {  // after markFitted and after the list of changes moved
    for (auto& row : g_sum) row[0] = row[1] = row[2] = 0;
    for (const Shelf& s : g_game)
        for (const Group& g : s.groups) {
            const Change* c = changeOf(g);
            for (const Entry& e : g.entries)
                for (int before = 0; before < 2; ++before)
                    if (const uint32_t on = before && c ? c->before : g.on; on && e.item == on)
                        g_sum[before][0] += e.handling, g_sum[before][1] += e.accuracy, g_sum[before][2] += e.range;
        }
}
// The gun may have changed elsewhere (a workshop page, a shop, another save): the list follows what is fitted now.
void followGun() {
    if (!g_gunOk) return;
    for (const Shelf& s : g_game)
        for (const Group& g : s.groups)
            for (size_t i = 0; i < g_changes.size(); ++i) {
                Change& c = g_changes[i];
                if (c.weapon != g_weapon || c.way != GAME || c.slot != g.slot || c.after == g.on) continue;
                if (c.before == g.on) { g_changes.erase(g_changes.begin() + static_cast<std::ptrdiff_t>(i)); break; }
                c.after = g.on, c.afterName = nameIn(g, g.on);
            }
}
void toFitted() {  // the tile that is on, so a tab opens where the gun stands
    g_sel = 0;
    const Group* g = group();
    if (!g) return;
    for (int i = 0; i < tiles(*g); ++i) {
        const Entry* e = entryAt(*g, i);
        if (e && (g_way == GAME ? e->item == g->on : e->on)) { g_sel = i; return; }
    }
}
void setTab(int t) {
    const int n = static_cast<int>(shelf().size());
    g_tab = n ? (t % n + n) % n : 0;
    g_group = 0;
    toFitted();
    g_nextMarks = 0;
}
void setGroup(int i) {
    auto& s = shelf();
    if (s.empty()) return;
    const int n = static_cast<int>(s[static_cast<size_t>(g_tab)].groups.size());
    if (n) g_group = (i % n + n) % n;
    toFitted();
    g_nextMarks = 0;
}
void newShelf() {  // another version is on, or names have come: made anew, with the same place chosen
    const Group* const was = group();
    const uint32_t slot = was ? was->slot : 0;
    const int sel = g_sel;
    buildGame();
    markFitted();
    if (g_way != GAME) return;
    setTab(0);
    for (size_t t = 0; t < g_game.size(); ++t)
        for (size_t n = 0; n < g_game[t].groups.size(); ++n)
            if (g_game[t].groups[n].slot == slot) {
                g_tab = static_cast<int>(t), g_group = static_cast<int>(n);
                g_sel = std::clamp(sel, 0, std::max(0, tiles(g_game[t].groups[n]) - 1));
                return;
            }
}
void setWeapon(uint32_t w) {
    if (!g_jobs.empty()) g_status = "Stopped: another weapon is in your hands.";
    g_jobs.clear();
    g_ask.clear();
    if (g_weapon && g_way == GAME && !g_game.empty()) g_place = {g_weapon, g_tab, g_group, g_sel};
    g_listed = vinco::goods::version();
    g_weapon = w;
    g_game.clear();
    g_any.clear();
    g_anyBuilt = false;
    g_gunOk = false;
    g_gunInfo = nullptr;
    g_name.clear();
    g_info.clear();
    if (w) {
        g_name = vhgs::weaponTitle(w);
        if (g_name == "Weapon") g_name = "Unknown weapon", g_info = wsHex(w);
        for (const vhgs::GunInfo& i : vhgs::kGunInfo) if (i.key == w) g_gunInfo = &i;
        walkGun();  // before the shelf: a blade's normal version is read from the gun
        buildGame();
        markFitted();
        followGun();
        sumUp();
        if (g_gunInfo) {
            std::string facts;
            const auto add = [&facts](const std::string& fact) { facts += fact.empty() ? "" : (facts.empty() ? "" : "  \xC2\xB7  ") + fact; };
            add(g_gunInfo->cls), add(g_gunInfo->calibre);  // "" while the game has not loaded the word
            if (const int rounds = vhgs::magazineSize(me(), w)) add(std::to_string(rounds) + " rounds");
            if (!facts.empty()) g_info = facts;
        }
        if (g_way == ANY) buildAny();
        size_t slots = 0;
        for (const Shelf& s : g_game) slots += s.groups.size();
        char b[260];
        snprintf(b, sizeof(b), "VINCO: weapon studio: %s (0x%08X), %zu slots in %zu tabs, type %s, inventory %s", g_name.c_str(), w, slots,
                 g_game.size(), vhweapons::typeWords(w), g_gunOk ? "read" : g_gunWhy.empty() ? "not asked" : g_gunWhy.c_str());
        logLine(b);
    }
    setTab(0);
    for (size_t i = 0; i < shelf().size(); ++i) if (shelf()[i].tab == T_OPTIC) setTab(static_cast<int>(i));  // the slot most people come for
    if (w && w == g_place.weapon && g_way == GAME && g_place.tab < static_cast<int>(g_game.size())) {  // drawn again: where it was
        setTab(g_place.tab);
        setGroup(g_place.group);
        if (const Group* g = group()) g_sel = std::clamp(g_place.sel, 0, std::max(0, tiles(*g) - 1));
    }
}
void setWay(int way) {
    if (way == ANY && !g_labsEnabled) { g_status = "Parts from any weapon are a Lab: switch Labs on in SETTINGS > Labs."; return; }
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    if (way == g_way) return;
    g_way = way;
    if (g_way == ANY) {
        if (!ownList()) g_everyWeapon = true;
        if (!g_anyBuilt) buildAny();
        g_status = "Lab: parts from any weapon.";
    } else g_status = "The game's way: the part goes into the gun's own slot.";
    setTab(0);
}

// ---------------------------------------------------------------------------------------------------- saved builds
// VINCO_WeaponBuilds.ini, one line a build: weapon key|place 1-3|name|slot:part,slot:part (part 0: nothing fitted).
bool loadBuilds() {  // false: another program holds the file, so nobody knows the builds in it
    return g_buildsFile.read(menuFile(L"VINCO_WeaponBuilds.ini"), [](std::string_view kept) {
        Build x;
        if (wpbuilds::readBuild(kept, x) && g_builds.size() < 600) g_builds.push_back(std::move(x));
        else g_buildsRefused.note(kept);
    });
}
bool mayChangeBuilds() {  // a change while the file is held would take away the builds in it
    if (loadBuilds()) return true;
    g_status = "VINCO_WeaponBuilds.ini is in use by another program, so nothing is changed.";
    return false;
}
void saveBuilds() {
    std::string text = "# VINCO weapon workshop: saved builds, one a line: weapon key|place 1-3|name|slot:part,... (part 0: nothing fitted).\n"
                       "# The names may be edited here while the game is closed.\n";
    for (const Build& b : g_builds) text += wpbuilds::writeBuild(b) + "\n";
    g_buildsRefused.addTo(text, [](std::string_view line) {  // a build saved at its place stands there now
        uint32_t weapon = 0;
        int place = 0;
        return wpbuilds::readPlace(line, weapon, place) && std::any_of(g_builds.begin(), g_builds.end(), [&](const Build& b) { return b.weapon == weapon && b.place == place; });
    });
    if (!g_buildsFile.write(menuFile(L"VINCO_WeaponBuilds.ini"), text)) g_status = "VINCO_WeaponBuilds.ini could not be written.";
}
Build* buildAt(int place) {
    for (Build& b : g_builds) if (b.weapon == g_weapon && b.place == place) return &b;
    return nullptr;
}
bool buildOn(const Build& b) {  // every slot of the build is as saved
    if (!g_gunOk) return false;
    for (const auto& p : b.parts)
        for (const Shelf& s : g_game) for (const Group& g : s.groups) if (g.slot == p.first && g.on != p.second) return false;
    return true;
}
constexpr const char* kBuildNames[] = {"Quiet", "Long range", "Close quarters", "All-round", "Show piece"};
std::string buildName(int place) {  // from what is fitted; a click on the name takes the next one
    bool quiet = false, far_ = false;
    for (const Shelf& s : g_game)
        for (const Group& g : s.groups) {
            const std::string n = g.on ? nameIn(g, g.on) : std::string();
            quiet = quiet || (s.tab == T_MUZZLE && n.find("Suppressor") != std::string::npos);
            far_ = far_ || (s.tab == T_OPTIC && (n.find("Zoom") != std::string::npos || n.find("Scope") != std::string::npos));
        }
    return far_ ? kBuildNames[1] : quiet ? kBuildNames[0] : "Build " + std::to_string(place);
}
void saveBuild(int place) {
    if (!g_weapon) { g_status = "No weapon in your hands."; return; }
    if (!g_gunOk) { g_status = "Nothing saved: the fitted parts cannot be read right now."; return; }
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    if (!mayChangeBuilds() || buildAt(place)) return;  // the place was free as long as the file could not be read
    Build b;
    b.weapon = g_weapon, b.place = place, b.name = buildName(place);
    for (const Shelf& s : g_game) for (const Group& g : s.groups) b.parts.push_back({g.slot, g.on});
    if (b.parts.empty()) { g_status = "This weapon has no slots to save."; return; }
    g_builds.push_back(std::move(b));
    g_status = "Build saved: every slot as it is now.";
    saveBuilds();
}
void renameBuild(int place) {
    if (!mayChangeBuilds()) return;
    Build* b = buildAt(place);
    if (!b) return;
    size_t next = 0;
    for (size_t i = 0; i < std::size(kBuildNames); ++i) if (b->name == kBuildNames[i]) next = i + 1;
    b->name = next < std::size(kBuildNames) ? kBuildNames[next] : "Build " + std::to_string(place);
    saveBuilds();
}
void dropBuild(int place) {
    if (g_dropAsk != place || GetTickCount64() - g_dropAskAt > 4000) {
        g_dropAsk = place;
        g_dropAskAt = GetTickCount64();
        g_status = "Click again to remove this build. The weapon stays as it is.";
        return;
    }
    g_dropAsk = -1;
    if (!mayChangeBuilds()) return;
    g_builds.erase(std::remove_if(g_builds.begin(), g_builds.end(), [&](const Build& b) { return b.weapon == g_weapon && b.place == place; }), g_builds.end());
    g_status = "Build removed.";
    saveBuilds();
}

// ---------------------------------------------------------------------------------------------------- fitting
void noteChangeOf(uint32_t weapon, int way, uint32_t slot, const std::string& kind, uint32_t before, const std::string& beforeName, uint32_t after, const std::string& afterName) {
    for (size_t i = 0; i < g_changes.size(); ++i) {
        Change& c = g_changes[i];
        if (c.weapon != weapon || c.way != way || c.slot != slot) continue;
        c.after = after, c.afterName = afterName;
        if (c.after == c.before) g_changes.erase(g_changes.begin() + static_cast<std::ptrdiff_t>(i));  // as it was again
        return;
    }
    if (before != after) g_changes.push_back({weapon, slot, before, after, way, kind, beforeName, afterName});
}
void noteChange(int way, uint32_t slot, const std::string& kind, uint32_t before, const std::string& beforeName, uint32_t after, const std::string& afterName) {
    noteChangeOf(g_weapon, way, slot, kind, before, beforeName, after, afterName);
}
// A part was fitted to a weapon that is no longer the one in your hands: the shelf is another gun's by now, so that gun itself is read.
// Without this the change was in nobody's list, and UNDO did not know of it when the weapon came back.
void noteLeftGun() {
    const Job& j = g_run.job;
    vhports::Gun gun;
    std::string why;
    if (!vhports::readGun(g_run.weapon, &gun, &why)) {
        logLine(("VINCO: weapon studio: " + j.kind + ": " + j.name + " went to a weapon that is put away and cannot be read now (" + why + ")").c_str());
        return;
    }
    const vhports::Part* const p = vhports::partIn(gun, j.slot);
    const uint32_t is = p && p->fitted ? p->item : 0;
    if (is != g_run.before) noteChangeOf(g_run.weapon, GAME, j.slot, j.kind, g_run.before, g_run.beforeName, is, is ? vinco::goods::name(is) : std::string("nothing"));
    logLine(("VINCO: weapon studio: " + j.kind + ": " + j.name + " on a weapon that is put away, slot " + wsHex(j.slot) + " " + wsHex(g_run.before) + " -> " + wsHex(is)).c_str());
}
std::string notRead() { return std::string(vhlang::tr("Not fitted")) + ": " + vhlang::tr(g_gunWhy.empty() ? "unknown reason" : g_gunWhy.c_str()); }
void ask(std::vector<Job> jobs) {  // the game's way writes into the save: said once a session, before the first part
    if (jobs.empty()) return;
    if (!g_riskKnown) { g_ask = std::move(jobs); g_status = "Parts change the gun in your save. Go on?"; return; }
    for (Job& j : jobs) g_jobs.push_back(std::move(j));
}
void askYes() {
    g_riskKnown = true;
    std::vector<Job> jobs = std::move(g_ask);
    g_ask.clear();
    ask(std::move(jobs));
}
Job jobFor(const Group& g, uint32_t item) {  // item 0: whatever is fitted comes off
    Job j;
    j.slot = g.slot;
    j.kind = g.name;
    j.off = item == 0;
    j.item = item ? item : g.on;
    j.name = nameIn(g, j.item);
    return j;
}
void fitAny(const Entry& e, const std::string& kind, bool off) {
    if (!g_labsEnabled) { g_status = "Parts from any weapon are a Lab: switch Labs on in SETTINGS > Labs."; return; }
    const Object before = wsWeaponObject();
    if (!before.valid()) { g_status = "The weapon object in your hands was not found."; return; }
    if (off) wsRemoveWeaponPart(e.item, e.name);
    else wsFitWeaponPart(e.item, e.name);
    const bool on = wsPartOn(wsWeaponObject(), e.item);
    if (on != off) noteChange(ANY, e.item, kind, off ? e.item : 0, off ? e.name : "nothing", on ? e.item : 0, on ? e.name : "nothing");
    g_status = e.name + (off ? (on ? ": the game kept it on." : ": taken off.") : on ? ": fitted." : ": the game did not take it.");
    g_nextMarks = 0;
}
void fitTile(int tile) {
    Group* g = group();
    if (!g || tile < 0 || tile >= tiles(*g)) return;
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    const Entry* e = entryAt(*g, tile);
    if (g_way == ANY) {
        if (e) fitAny(*e, g->name, false);
        return;
    }
    if (!g_gunOk) { g_status = notRead(); return; }
    if (!e) {
        if (!g->on) { g_status = "Nothing is fitted in this slot."; return; }
        return ask({jobFor(*g, 0)});
    }
    if (e->item == g->on) { g_status = e->name + ": already fitted."; return; }
    ask({jobFor(*g, e->item)});
}
void takeOff() {  // NUM -: the slot empty; a slot with a standard part gets that one back
    Group* g = group();
    if (!g) return;
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    if (g_way == ANY) {
        const Entry* e = entryAt(*g, g_sel);
        if (e && e->on) fitAny(*e, g->name, true);
        else g_status = "This part is not on the weapon.";
        return;
    }
    if (!g->on) { g_status = "Nothing is fitted in this slot."; return; }
    if (g->standard || g->version) {
        for (const Entry& e : g->entries)
            if (e.standard) {
                if (e.item == g->on) { g_status = "This is the standard part: pick another one instead."; return; }
                return ask({jobFor(*g, e.item)});
            }
    }
    ask({jobFor(*g, 0)});
}
void undo(const Change& c) {
    if (c.way == ANY) {
        Entry e;
        e.item = c.slot;
        e.name = c.before ? c.beforeName : c.afterName;
        return fitAny(Entry(e), c.kind, c.before == 0);
    }
    Job j;
    j.slot = c.slot, j.kind = c.kind, j.off = c.before == 0;
    j.item = c.before ? c.before : c.after;
    j.name = c.before ? c.beforeName : c.afterName;
    g_jobs.push_back(std::move(j));  // no question: undoing is always free
}
void undoOne(int index) {
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    int n = 0;
    for (const Change& c : g_changes)
        if (c.weapon == g_weapon && n++ == index) return undo(Change(c));
}
void undoAll() {
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    std::vector<Change> mine;
    for (const Change& c : g_changes) if (c.weapon == g_weapon) mine.push_back(c);
    if (mine.empty()) { g_status = "Nothing to undo on this weapon."; return; }
    g_status = "Back as it was: undoing every change on this weapon ...";
    for (auto it = mine.rbegin(); it != mine.rend(); ++it) undo(*it);
}
void useBuild(int place) {
    const Build* b = buildAt(place);
    if (!b) return saveBuild(place);
    if (busy()) { g_status = "A moment: the last part is still being fitted."; return; }
    if (!g_gunOk) { g_status = notRead(); return; }
    struct Step { int rank; Job job; };
    std::vector<Step> steps;  // the version first, then parts that carry others, the rest, and what comes off last
    bool other = false;       // the build is for another version: that one has parts of its own, and maybe places the shelf does not show now
    for (const auto& p : b->parts)
        for (const Shelf& s : g_game) for (const Group& g : s.groups) other = other || (g.version && g.slot == p.first && p.second && p.second != g.on);
    for (const auto& p : b->parts) {
        bool shown = false;
        for (const Shelf& s : g_game)
            for (const Group& g : s.groups) {
                if (g.slot != p.first) continue;
                shown = true;
                if (g.on == p.second && !(other && p.second && !g.version)) continue;
                int rank = p.second ? 2 : 3;
                if (g.version) rank = 0;
                for (const Entry& e : g.entries) if (e.item == p.second && e.gives && !g.version) rank = 1;
                steps.push_back({rank, jobFor(g, p.second)});
            }
        if (!shown && other && p.second) steps.push_back({2, {p.first, p.second, "Part", vinco::goods::name(p.second), false}});
    }
    if (steps.empty()) { g_status = "This build is already on the gun."; return; }
    std::stable_sort(steps.begin(), steps.end(), [](const Step& x, const Step& y) { return x.rank < y.rank; });
    std::vector<Job> jobs;
    for (Step& s : steps) jobs.push_back(std::move(s.job));
    g_status = "Putting the build on ...";
    ask(std::move(jobs));
}
// One part after the other: startFit books and fits over some frames (menu/features/gunsmith.h); when it is idle again
// the gun is read and the answer decides what the studio says and keeps. What did not even begin is told with its own reason.
void tickJobs() {
    const ULONGLONG now = GetTickCount64();
    if (g_run.on) {
        if (vhports::g_fit.stage) return;
        g_run.on = false;
        g_doneAt = now;
        g_nextJob = now + 250;
        if (g_run.weapon != g_weapon) return noteLeftGun();
        walkGun();
        if (g_gunOk && baseNow() != g_shelfBase) newShelf();
        markFitted();
        const Job& j = g_run.job;
        uint32_t is = 0;
        std::string isName = "nothing";
        for (const Shelf& s : g_game) for (const Group& g : s.groups) if (g.slot == j.slot) is = g.on, isName = nameIn(g, g.on);
        const bool ok = j.off ? is != j.item : is == j.item;
        if (is != g_run.before) noteChange(GAME, j.slot, j.kind, g_run.before, g_run.beforeName, is, isName);
        sumUp();
        g_status = j.name + (ok ? (j.off ? ": taken off." : ": fitted.") : j.off ? ": still on." : ": the game did not take it.");
        logLine(("VINCO: weapon studio: " + j.kind + ": " + g_status + " slot " + wsHex(j.slot) + " " + wsHex(g_run.before) + " -> " + wsHex(is)).c_str());
        return;
    }
    if (g_jobs.empty()) { g_waitSince = 0; return; }
    if (now < g_nextJob || vhports::g_fit.stage) return;
    if (inHand() != g_weapon) {  // the gun is put away and drawn again after each part
        if (!g_waitSince) g_waitSince = now;
        else if (now - g_waitSince > 4000) {
            g_jobs.clear();
            g_waitSince = 0;
            g_status = "Stopped: the weapon is no longer in your hands.";
        }
        return;
    }
    g_waitSince = 0;
    g_run.job = std::move(g_jobs.front());
    g_jobs.pop_front();
    g_run.weapon = g_weapon;
    g_run.before = 0;
    g_run.beforeName = "nothing";
    for (const Shelf& s : g_game)
        for (const Group& g : s.groups) if (g.slot == g_run.job.slot) g_run.before = g.on, g_run.beforeName = nameIn(g, g.on), g_run.job.kind = g.name;
    if (g_gunOk && (g_run.job.off ? !g_run.before : g_run.before == g_run.job.item)) {  // the version fitted before it brought that along
        g_status = g_run.job.off ? std::string("Nothing is fitted in this slot.") : g_run.job.name + ": already fitted.";
        return;
    }
    g_run.on = true;
    g_status = g_run.job.name + (g_run.job.off ? ": taking it off ..." : ": fitting ...");
    if (!g_jobs.empty()) g_status += "  \xC2\xB7  " + std::to_string(g_jobs.size()) + " to go";
    vhports::startFit(g_run.job.item, g_run.job.slot, g_run.job.name, g_run.job.off);
    if (const std::string& reason = vinco::gunsmith::refusal(); !reason.empty()) {
        g_run.on = false, g_nextJob = now + 250, g_status = reason;
        logLine(("VINCO: weapon studio: " + g_run.job.kind + ": " + g_run.job.name + " did not begin: " + reason).c_str());
    }
}

// ---------------------------------------------------------------------------------------------------- the weapon camera [Lab]
// Looks at the weapon object in your hands. Its own x axis is the barrel. Angles: 0 in front of the muzzle, 90 the weapon's left side. How far off
// and beside what the camera stands comes from the size of the weapon and the free part of the screen, the way round your body from gun_view.h.
enum { V_LEFT, V_RIGHT, V_MUZZLE, V_SIGHTS, V_FREE, kViews };
const char* const kViewName[kViews] = {"Left side", "Right side", "Muzzle", "Sights", "Free turn"};
struct Pose { float yaw, pitch; };
int g_camView = V_LEFT, g_cam = -1;
bool g_camOn = false;
Pose g_is{90.f, 4.f};
vs3d::Orbit g_turn;                    // free turn: the mouse and the arrow keys
gunview::Box g_box;                    // the weapon as last seen, with its size
Vector3 g_fwd{};                       // its barrel's direction
uint64_t g_boxModel = 0;
bool g_boxRead = false;                // the size is the game's, else a guess by the kind of weapon
std::vector<gunview::Limb> g_body;     // you, as something that stands in the way
gunview::Aside g_aside;                // the way round it now
gunview::Eye g_eye;
int g_asideView = -1;
ULONGLONG g_asideNext = 0, g_atSeen = 0;
bool g_camLogged = false;
constexpr float kLens = 40.f;
constexpr gunview::Room kFreeStage{372.f / 1920.f, 86.f / 1080.f, 1548.f / 1920.f, 570.f / 1080.f};  // between the two cards, under the bar, over the names of the views
float gunLength() {
    const std::string gun = vinco::goods::gunWords(g_weapon);  // the class is in the player's language, this word is not
    auto is = [&](const char* kind) { return gun.rfind(kind, 0) == 0; };
    if (is("smg_") || is("launched_compactgl") || (is("shotgun_") && gun.find("_short") != std::string::npos)) return 0.5f;
    return is("pistol_") || is("revolver_") ? 0.24f : 0.9f;
}
Pose poseOf(int v) {
    switch (v) {
        case V_RIGHT: return {-90.f, 4.f};
        case V_MUZZLE: return {32.f, 8.f};
        case V_SIGHTS: return {160.f, 26.f};
        case V_FREE: return {g_turn.yaw, g_turn.elevation};
        default: return {90.f, 4.f};
    }
}
Pose poseNow() {  // as it is really shown: past your body
    const Pose p = poseOf(g_camView);
    return g_camView == V_FREE || g_asideView != g_camView ? p : Pose{p.yaw + g_aside.turn, p.pitch + g_aside.rise};
}
gunview::Lens lensNow() {
    RECT r{};
    const HWND w = GetForegroundWindow();
    const bool ok = w && gameInFront() && GetClientRect(w, &r) && r.right >= 320 && r.bottom >= 200;
    return {kLens, ok ? static_cast<float>(r.right) / static_cast<float>(r.bottom) : 16.f / 9.f};
}
bool camAllowed() { return g_labsEnabled && g_camMode == CAM_OFF; }
void camStop() {
    if (!g_camOn) return;
    releaseCam(g_cam);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    g_camOn = false;
    logLine("VINCO: weapon studio: weapon camera off");
}
gunview::P point(const Vector3& v) { return {v.x, v.y, v.z}; }
// Its size: the game's two corners of the model, a little wider, and longer where a muzzle device is on that the bare model does not have.
void sizeOf(const Object& o) {
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(o);
    if (model != g_boxModel || !g_boxRead) {
        const vhphoneui::Size3 s = vhphoneui::sizeOf(model);  // the game's two corners, zero without a model
        const gunview::P a{s.lo[0], s.lo[1], s.lo[2]}, b{s.hi[0], s.hi[1], s.hi[2]};
        const bool fits = gunview::sane(a, b);
        if (model != g_boxModel || fits != g_boxRead) {
            char t[200];
            snprintf(t, sizeof(t), "VINCO: weapon studio: size of the model %.3f %.3f %.3f to %.3f %.3f %.3f, %s", a.x, a.y, a.z, b.x, b.y, b.z, fits ? "taken" : "no size of a gun: guessed");
            logLine(t);
        }
        g_boxModel = model, g_boxRead = fits;
        if (fits) g_box.lo = a, g_box.hi = b;
    }
    if (!g_boxRead) {
        const float len = gunLength();
        g_box.lo = {-0.28f * len, -0.03f, -0.15f}, g_box.hi = {0.72f * len, 0.03f, 0.08f};
    }
}
gunview::Box gunBox() {
    gunview::Box b = g_box;
    constexpr float kEdge = 0.02f, kDevice = 0.16f;  // metres
    b.lo = b.lo - gunview::P{kEdge, kEdge, kEdge}, b.hi = b.hi + gunview::P{kEdge, kEdge, kEdge};
    for (const Shelf& s : g_game)
        if (s.tab == T_MUZZLE)
            for (const Group& g : s.groups)
                if (g.on && std::any_of(g.entries.begin(), g.entries.end(), [&](const Entry& e) { return e.item == g.on && !e.standard; })) return b.hi.x += kDevice, b;
    return b;
}
void seeBody() {  // from the bones, or, where the game does not name them, somebody who stands upright
    const Ped p = me();
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const auto bone = [&](const char* name, gunview::P* to) {
        const Vector3 v = PED::GET_PED_BONE_COORDS(p, static_cast<int>(joaat(name)), vec(0.f, 0.f, 0.f));
        *to = point(v);
        const float d = gunview::length(point(v) - point(at));
        return std::isfinite(d) && d > 0.02f && d < 1.6f;
    };
    static const struct { const char *from, *to; float thick; } kLimbs[] = {
        {"skel_pelvis", "skel_neck_1", 0.18f}, {"skel_neck_1", "skel_head", 0.12f}, {"skel_l_thigh", "skel_l_calf", 0.10f}, {"skel_r_thigh", "skel_r_calf", 0.10f}, {"skel_l_calf", "skel_l_foot", 0.08f},
        {"skel_r_calf", "skel_r_foot", 0.08f}, {"skel_l_upperarm", "skel_l_forearm", 0.06f}, {"skel_r_upperarm", "skel_r_forearm", 0.06f}, {"skel_l_forearm", "skel_l_hand", 0.045f}, {"skel_r_forearm", "skel_r_hand", 0.045f}};
    g_body.clear();
    std::string without;
    bool trunk = false;
    for (const auto& l : kLimbs) {
        gunview::Limb limb;
        limb.thick = l.thick;
        const bool from = bone(l.from, &limb.from), to = bone(l.to, &limb.to);
        if (from && to && gunview::length(limb.to - limb.from) > 0.02f) g_body.push_back(limb), trunk |= &l == kLimbs;
        else without += std::string(without.empty() ? "" : ", ") + l.from;
    }
    if (!trunk) {
        const gunview::P c = point(at);
        g_body.push_back({c, c + gunview::P{0.f, 0.f, 0.5f}, 0.2f}), g_body.push_back({c + gunview::P{0.f, 0.f, 0.6f}, c + gunview::P{0.f, 0.f, 0.72f}, 0.13f});
        g_body.push_back({c, c + gunview::P{0.f, 0.f, -0.9f}, 0.16f});
    }
    static bool told = false;
    if (!std::exchange(told, true)) logLine(("VINCO: weapon studio: your body by " + std::to_string(g_body.size()) + " parts" + (without.empty() ? std::string() : ", not named by the game: " + without)).c_str());
}
bool seeWeapon() {
    const Object o = wsWeaponObject();
    if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o)) return false;
    const auto at = [&](float x, float y, float z) { return point(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(o, vec(x, y, z))); };
    const gunview::P c = at(0.f, 0.f, 0.f);
    gunview::P axis[3] = {at(1.f, 0.f, 0.f) - c, at(0.f, 1.f, 0.f) - c, at(0.f, 0.f, 1.f) - c};
    for (gunview::P& a : axis) {
        const float n = gunview::length(a);
        if (!(n > 0.5f && n < 2.f)) return false;
        a = a * (1.f / n);
    }
    g_box.at = c, g_box.x = axis[0], g_box.y = axis[1], g_box.z = axis[2];
    sizeOf(o);
    g_fwd = vec(axis[0].x, axis[0].y, axis[0].z);
    if (std::hypot(g_fwd.x, g_fwd.y) < 0.25f) {  // pointing straight down or up: turn round it by where you look
        const float h = ENTITY::GET_ENTITY_HEADING(me());
        g_fwd = vec(-std::sin(h), std::cos(h), g_fwd.z);
    }
    g_atSeen = GetTickCount64();
    return true;
}
float barrelYaw() { return std::atan2(-g_fwd.x, g_fwd.y) / gunview::kDegree; }
void lookRound(bool atOnce) {  // five times a second, and at once for another view: which way past your body and what stands about
    const ULONGLONG now = GetTickCount64();
    if (g_camView == V_FREE) return void(g_asideView = V_FREE);
    const bool other = g_asideView != g_camView;
    if (!other && !atOnce && now < g_asideNext) return;
    g_asideNext = now + 200;
    seeBody();
    const Pose p = poseOf(g_camView);
    const gunview::Box box = gunBox();
    const Object o = wsWeaponObject();
    const gunview::P m = box.point(0.5f, 0.5f, 0.5f);
    const auto open = [&](const gunview::Eye& e) {
        using namespace vinco::viewing;
        const gunview::P behind = e.at - e.ahead * 0.1f;
        return !ray(vec(m.x, m.y, m.z), vec(behind.x, behind.y, behind.z), o, kWorld | kVehicles | kThings | kGlass, 4).any;
    };
    g_aside = gunview::wayRound(box, barrelYaw() + p.yaw, p.pitch, lensNow(), kFreeStage, g_body, other ? nullptr : &g_aside, open);
    g_asideView = g_camView;
}
bool camStart() {
    if (g_camOn) return true;
    if (!me().valid() || !seeWeapon()) return false;
    fovRelease();
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) return false;
    lookRound(true);
    g_is = poseNow();
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camOn = true;
    if (!g_camLogged) {
        g_camLogged = true;
        char b[240];
        snprintf(b, sizeof(b), "VINCO: weapon studio: weapon camera on, weapon at %.2f %.2f %.2f, x axis %.2f %.2f %.2f, you face %.0f", g_box.at.x, g_box.at.y, g_box.at.z,
                 g_fwd.x, g_fwd.y, g_fwd.z, headingDeg(me()));
        logLine(b);
    } else logLine("VINCO: weapon studio: weapon camera on");
    return true;
}
void camAim() {
    seeWeapon();  // not there for a moment (the gun is drawn again after a part): the last place stays
    if (GetTickCount64() - g_atSeen > 2500) return camStop();
    lookRound(false);
    const Pose to = poseNow();
    float turn = std::fmod(to.yaw - g_is.yaw, 360.f);
    if (turn > 180.f) turn -= 360.f;
    if (turn < -180.f) turn += 360.f;
    g_is.yaw += turn * 0.3f;
    g_is.pitch += (to.pitch - g_is.pitch) * 0.3f;
    const gunview::Eye& e = g_eye = gunview::place(gunBox(), barrelYaw() + g_is.yaw, g_is.pitch, lensNow(), kFreeStage, g_camView == V_FREE ? std::max(g_turn.zoom, 0.1f) : 1.f);
    CAM::SET_CAM_COORD(g_cam, vec(e.at.x, e.at.y, e.at.z), FALSE);
    CAM::POINT_CAM_AT_COORD(g_cam, vec(e.at.x + e.ahead.x, e.at.y + e.ahead.y, e.at.z + e.ahead.z));
    CAM::SET_CAM_FOV(g_cam, kLens);
}
void setCamView(int v) {
    if (v == V_FREE && g_camView != V_FREE) {  // go on from where the camera is
        const Pose p = poseNow();
        g_turn.yaw = p.yaw, g_turn.elevation = p.pitch, g_turn.zoom = 1.f;
    }
    g_camView = v;
}

// ---------------------------------------------------------------------------------------------------- every tick
void marksAny();  // drawing part: the ON marks of the tiles on screen
uint32_t entryOn() {  // the part of the chosen tile
    const Group* g = group();
    const Entry* e = g ? entryAt(*g, g_sel) : nullptr;
    return e ? e->item : 0;
}
void tick() {
    const ULONGLONG now = GetTickCount64();
    if (!::g_open) g_open = false;
    if (g_open && vstudio::gameTakesOver()) close(), vstudio::tellTakenOver();
    if (g_run.on || !g_jobs.empty()) tickJobs();  // a part already asked for is finished, also after the studio was left
    if (!g_open) {
        g_jobs.clear();
        camStop();
        return;
    }
    if (now >= g_nextLook) {
        g_nextLook = now + 200;
        const uint32_t w = inHand();
        if (w != g_seen) g_seen = w, g_seenAt = now;
        else if (w != g_weapon && now - g_seenAt >= (busy() || now - g_doneAt < 3000 ? 4500u : 400u)) setWeapon(w);
    }
    // The game's list has come, or its names in another language: the same gun with a new shelf. Not under a part or a question.
    if (g_listed != vinco::goods::version() && g_weapon && g_way == GAME && !busy() && g_ask.empty()) setWeapon(g_weapon);
    if (!g_lateNames.empty() && !busy() && g_ask.empty() && std::none_of(g_lateNames.begin(), g_lateNames.end(), [](uint32_t slot) { return vinco::goods::memory().waiting(slot); })) newShelf();
    if (g_way == ANY && g_anyListed != g_wsWeaponsMade && !busy() && g_ask.empty()) {  // the list of all weapons has come: the same tile stays chosen
        const uint32_t on = entryOn();
        const int tab = shelf().empty() ? -1 : shelf()[static_cast<size_t>(std::clamp(g_tab, 0, static_cast<int>(shelf().size()) - 1))].tab;
        if (!ownList()) g_everyWeapon = true;
        buildAny();
        setTab(0);
        for (size_t i = 0; i < shelf().size(); ++i) if (shelf()[i].tab == tab) setTab(static_cast<int>(i));
        if (const Group* g = group()) for (int i = 0; on && i < tiles(*g); ++i) if (const Entry* e = entryAt(*g, i); e && e->item == on) g_sel = i;
    }
    if (g_dropAsk > 0 && now - g_dropAskAt > 4000) g_dropAsk = -1;
    static ULONGLONG buildsAgain = 0;  // they come back by themselves
    if (g_buildsFile.unread() && now >= buildsAgain) buildsAgain = now + 1000, loadBuilds();
    if (g_way == ANY && now >= g_nextMarks) {
        g_nextMarks = now + 500;
        marksAny();
    }
    if (g_view == LIVE && g_weapon && camAllowed()) {
        if (camStart()) camAim();
    } else camStop();
}
void open() {
    g_wsWantWeapons = true;
    loadBuilds();
    g_open = true;
    g_hubOpen = false;
    g_searchActive = g_globalSearchActive = false;
    if (vstudio::g_open) vstudio::close();  // from its WEAPON chip
    for (bool& b : g_numWas) b = true;
    if (g_way == ANY && !g_labsEnabled) g_way = GAME;
    const uint32_t w = inHand();
    g_seen = w, g_seenAt = GetTickCount64();
    g_status = kHint;
    if (!g_viewPicked) g_view = vs3d::canTurn() ? MODEL : LIVE;  // the model answers at once and the mouse turns it
    setWeapon(w);
    sig(vhsignals::kMenu, "weapon studio");
}
void close() {  // tick() gives the camera back
    g_open = false;
    g_ask.clear();
    g_num0 = g_asBefore = false;
}

// ---------------------------------------------------------------------------------------------------- drawing
enum { H_CLOSE = 1, H_PICTURES, H_3D, H_LIVE, H_UNDO, H_GAME, H_ANY, H_FIT, H_OFF, H_YES, H_NO, H_WEAPONS,
       H_CAM = 20, H_BUILD = 30, H_NAME = 40, H_DROP = 50, H_UNDO1 = 60, H_GROUP = 100, H_TAB = 200, H_TILE = 1000 };
constexpr float kBar = 66.f, kShelfY = 632.f, kShelfB = 1010.f, kBottomY = 1024.f, kTilesB = 964.f;
constexpr int kVisible = 10;
constexpr float kTileW = 170.f, kTileH = 186.f, kBigW = 216.f, kBigH = 224.f, kTileGap = 10.f, kPad = 34.f;
constexpr uint32_t kPhoto = 0x172231FF;  // the ground of the weapon pictures: the stage continues it
const vhhub::Rect kLeft{24, 128, 330, 344};
const vhhub::Rect kRight{1566, 128, 330, 0};
uint32_t solid(uint32_t c) { return c | 0xFF; }  // cards over the game's picture are opaque: no flickering edges
void hitP(const vhhub::Rect& r, int arg) { hitRect(r, HIT_STUDIO, kBase + arg); }
template <class Text>
float tw(const Text& s, float px, bool caps = false) { return vhui::textW(s, px, caps); }  // as wide as the shown language needs
int firstTile(int n) { return std::clamp(g_sel - 4, 0, std::max(0, n - kVisible)); }
void marksAny() {
    Group* g = group();
    const Object o = g_weapon ? wsWeaponObject() : Object{};
    if (!g) return;
    const int first = firstTile(tiles(*g));
    for (int i = 0; i < static_cast<int>(g->entries.size()); ++i) {  // what is on screen, and what was on when last seen
        Entry& e = g->entries[static_cast<size_t>(i)];
        if (e.on || (i >= first && i < first + kVisible)) e.on = wsPartOn(o, e.item);
    }
    if (!o.valid()) return;
    for (size_t i = g_changes.size(); i-- > 0;) {  // the gun was drawn again: the game built it from its own parts
        const Change& c = g_changes[i];
        if (c.weapon == g_weapon && c.way == ANY && wsPartOn(o, c.slot) != (c.after != 0)) g_changes.erase(g_changes.begin() + static_cast<std::ptrdiff_t>(i));
    }
}
float key(float x, float cy, const char* cap, const char* label) {
    const float w = 18.f + tw(cap, 12.5f, true);
    vhhub::softR({x, cy - 14, w, 28}, 0x222B38FF, 5);
    vhhub::TC(cap, x + w / 2, cy - 14, 28, 12.5f, vhui::kText, 1);
    vhhub::TC(label, x + w + 8, cy - 14, 28, 13, vhui::kSoft);
    return x + w + 8 + tw(label, 13.f) + 20.f;
}
void poly(const vhhub::Rect& r, std::initializer_list<float> p, uint32_t c) {  // fractions of r
    const auto fn = vhgs::widgetPoly();
    if (!fn) return;
    float pts[24];
    int n = 0;
    for (float v : p) {
        if (n >= 24) break;
        pts[n] = n % 2 ? vhhub::fy(r.y + r.h * v) : vhhub::fx(r.x + r.w * v);
        ++n;
    }
    fn(pts, n / 2, vhtheme::colour(c));
}
void block(const vhhub::Rect& r, float x0, float y0, float x1, float y1, uint32_t c, float radius = 4.f) {
    vhhub::softR({r.x + r.w * x0, r.y + r.h * y0, r.w * (x1 - x0), r.h * (y1 - y0)}, c, radius);
}
// A rifle's outline from plain shapes: the empty stage, and weapons without a picture.
void drawShape(const vhhub::Rect& r, uint32_t body, uint32_t dark) {
    poly(r, {0.f, .30f, .19f, .25f, .19f, .50f, .12f, .50f, .035f, .62f, 0.f, .62f}, body);
    poly(r, {.232f, .50f, .290f, .50f, .268f, .875f, .216f, .875f}, body);
    poly(r, {.338f, .50f, .402f, .50f, .426f, .965f, .362f, 1.f}, body);
    block(r, .178f, .215f, .462f, .515f, body, 6);
    block(r, .466f, .25f, .730f, .465f, body, 6);
    for (int i = 0; i < 7; ++i) block(r, .486f + i * .033f, .29f, .490f + i * .033f, .425f, dark, 0);
    block(r, .734f, .325f, .930f, .390f, body, 0);
    block(r, .932f, .29f, 1.f, .415f, body, 4);
    block(r, .257f, 0.f, .415f, .175f, body, 8);
    block(r, .280f, .175f, .315f, .215f, body, 0);
    block(r, .358f, .175f, .393f, .215f, body, 0);
    poly(r, {.700f, .25f, .710f, .12f, .722f, .12f, .732f, .25f}, body);
}
// Finishes whose name is a material or a plain colour get a swatch of it (0 = no such name). Not read from the game: said
// under the tiles.
uint32_t swatchOf(const std::string& name) {
    struct S { const char* key; uint32_t c; };
    static const S kSwatch[] = {
        {"Aluminum", 0xB9BEC4FF}, {"Brick", 0x8F3B2CFF}, {"Cobalt", 0x1F4E9EFF}, {"Coyote", 0x9A7B50FF}, {"Dark Bronze", 0x5C4630FF}, {"Light Bronze", 0xA98658FF},
        {"Iron", 0x5A5F66FF}, {"Plum", 0x5E2A54FF}, {"Raspberry", 0xA81E4BFF}, {"Sapphire", 0x1B3C8CFF}, {"Teal", 0x137C7CFF}, {"Titanium", 0x8A8C8FFF},
        {"Tungsten", 0x6E7075FF}, {"Wasabi", 0x8DA94AFF}, {"Black Oxide", 0x1E2024FF}, {"Brass", 0xB8963EFF}, {"Bronze", 0x8C6239FF}, {"Chrome", 0xD3D8DEFF},
        {"Copper", 0xB5653AFF}, {"Gold Plating", 0xD9AE3CFF}, {"Stainless Steel", 0xA6ABB1FF}, {"Extra Dark (", 0x2B1A12FF}, {"Dark (", 0x4A2C1AFF},
        {"Light (", 0xC29A66FF}, {"Natural (", 0x9C6B3CFF}, {"Red (", 0x7A2E1CFF}};
    for (const S& s : kSwatch) if (name.rfind(s.key, 0) == 0) return s.c;
    return 0;
}
// The finish's own colours out of the game's tables, up to four; empty: the game has only a picture for it.
const std::vector<uint32_t>& finishColours(uint32_t item) {
    static std::unordered_map<uint32_t, std::vector<uint32_t>> known;
    const auto [at, isNew] = known.try_emplace(item);
    if (isNew) {
        at->second = vinco::studioparts::coloursOf(item);
        if (at->second.size() > 4) at->second.resize(4);
    }
    return at->second;
}
// A symbol of what a slot takes, for the tiles: the game gives no pictures of parts. A long name part (zoom, 30 rounds) makes it longer.
void drawSymbol(int tab, const Entry* e, const vhhub::Rect& area, uint32_t c) {
    const float s = std::min(area.w, area.h * 1.45f) * 0.62f;
    const vhhub::Rect r{area.x + (area.w - s) / 2, area.y + (area.h - s * 0.62f) / 2, s, s * 0.62f};
    const uint32_t dim = vhhub::alpha(c, 0x90);
    const std::string n = e ? e->name : std::string();
    auto is = [&](const char* k) { return n.find(k) != std::string::npos; };
    switch (tab) {
        case T_MUZZLE:
            if (is("Suppressor")) { block(r, .04f, .32f, .96f, .68f, c, 6); block(r, .0f, .42f, .04f, .58f, dim, 0); break; }
            block(r, .12f, .42f, .34f, .58f, dim, 0);
            block(r, .32f, .30f, .88f, .70f, c, 5);
            for (int i = 0; i < 3; ++i) block(r, .44f + i * .13f, .38f, .49f + i * .13f, .62f, vhui::kCard | 0xFF, 0);
            break;
        case T_BARREL: {
            const float x1 = is("Short") || is("Pistol") || is("Compact") ? .62f : is("Carbine") ? .80f : 1.f;
            block(r, .0f, .36f, .20f, .64f, c, 4);
            block(r, .20f, .43f, x1, .57f, c, 0);
            block(r, x1 - .10f, .39f, x1 - .04f, .61f, dim, 0);
            break;
        }
        case T_SIGHTS:
            block(r, .10f, .72f, .90f, .82f, dim, 2);
            block(r, .18f, .34f, .26f, .72f, c, 2);
            block(r, .74f, .34f, .82f, .72f, c, 2);
            block(r, .47f, .22f, .53f, .72f, c, 2);
            break;
        case T_OPTIC:
            if (is("Zoom") || is("Scope")) {
                block(r, .10f, .34f, .90f, .58f, c, 5);
                block(r, .0f, .26f, .20f, .66f, c, 8);
                block(r, .80f, .26f, 1.f, .66f, c, 8);
                block(r, .44f, .16f, .56f, .34f, c, 3);
            } else if (is("Holo")) {
                block(r, .14f, .12f, .86f, .66f, c, 5);
                block(r, .24f, .22f, .76f, .52f, vhui::kCard | 0xFF, 3);
            } else {
                block(r, .26f, .20f, .74f, .66f, c, 10);
                block(r, .44f, .08f, .56f, .20f, c, 3);
            }
            block(r, .30f, .66f, .42f, .80f, dim, 0);
            block(r, .58f, .66f, .70f, .80f, dim, 0);
            block(r, .18f, .80f, .82f, .88f, dim, 2);
            break;
        case T_LIGHT:
            block(r, .10f, .34f, .56f, .66f, c, 5);
            block(r, .56f, .28f, .66f, .72f, c, 3);
            for (int i = 0; i < 3; ++i) block(r, .72f, .33f + i * .16f, .96f, .37f + i * .16f, dim, 0);
            break;
        case T_RAIL:
            block(r, .0f, .52f, 1.f, .66f, c, 2);
            for (int i = 0; i < 8; ++i) block(r, .03f + i * .125f, .40f, .09f + i * .125f, .52f, c, 0);
            break;
        case T_HANDGUARD:
            block(r, .04f, .28f, .96f, .72f, c, 6);
            for (int i = 0; i < 5; ++i) block(r, .16f + i * .155f, .40f, .22f + i * .155f, .60f, vhui::kCard | 0xFF, 2);
            break;
        case T_UNDER:
            block(r, .16f, .14f, .84f, .28f, dim, 3);
            poly(r, {.40f, .28f, .60f, .28f, .57f, .92f, .43f, .92f}, c);
            break;
        case T_MAG: {
            const int rounds = std::atoi(n.c_str());
            const float y1 = rounds > 0 ? std::clamp(.46f + rounds * .014f, .52f, 1.f) : .92f;
            if (is("Drum")) { block(r, .22f, .20f, .78f, .96f, c, 14); break; }
            poly(r, {.34f, .04f, .60f, .04f, .60f + (y1 - .04f) * .10f, y1 - .05f, .34f + (y1 - .04f) * .10f, y1}, c);
            for (int i = 0; i < 3; ++i) block(r, .41f + i * .015f, .20f + i * .15f, .56f + i * .015f, .22f + i * .15f, dim, 0);
            break;
        }
        case T_GRIP: poly(r, {.36f, .04f, .66f, .04f, .56f, .96f, .24f, .96f}, c); break;
        case T_STOCK:
            if (is("Light") || is("Fold") || is("Skeleton")) {
                block(r, .20f, .26f, 1.f, .36f, c, 3);
                block(r, .0f, .22f, .12f, .86f, c, 4);
                poly(r, {.10f, .74f, .56f, .36f, .66f, .36f, .12f, .84f}, c);
            } else poly(r, {.0f, .22f, 1.f, .22f, 1.f, .50f, .62f, .50f, .10f, .86f, .0f, .86f}, c);
            break;
        case T_FINISH:
            if (const auto& own = finishColours(e ? e->item : 0); !own.empty() || swatchOf(n)) {
                const uint32_t paint = own.empty() ? swatchOf(n) : own[0] << 8 | 0xFF;
                vhhub::softR({r.x + r.w * .14f - 1, r.y + r.h * .06f - 1, r.w * .72f + 2, r.h * .88f + 2}, vhui::kMuted, 9);
                const vhhub::Rect q{r.x + r.w * .14f, r.y + r.h * .06f, r.w * .72f, r.h * .88f};  // drawn raw: it keeps its colour in every look
                int in[16];
                const int k = vhhub::cornerInsets(q, 8, in);
                for (int i = 0; i < k; ++i)
                    for (const float ry : {q.y + i, q.y + q.h - 1 - i})
                        vinco::draw::fill({vhhub::fx(q.x + in[i]), vhhub::fy(ry), vhhub::fx(q.w - 2 * in[i]), vhhub::fy(1.5f)}, paint);
                vinco::draw::fill({vhhub::fx(q.x), vhhub::fy(q.y + k), vhhub::fx(q.w), vhhub::fy(q.h - 2 * k)}, paint);
                for (size_t i = 1; i < own.size(); ++i)  // the other zones as bands on the right half
                    vinco::draw::fill({vhhub::fx(q.x + q.w * (.40f + .16f * static_cast<float>(i))), vhhub::fy(q.y + k), vhhub::fx(q.w * .10f), vhhub::fy(q.h - 2 * k)}, own[i] << 8 | 0xFF);
                break;
            }
            block(r, .10f, .10f, .50f, .72f, dim, 6);
            block(r, .30f, .18f, .70f, .80f, vhhub::alpha(c, 0xC0), 6);
            block(r, .50f, .26f, .90f, .88f, c, 6);
            break;
        case T_VERSION:
            poly(r, {.50f, .04f, .60f, .38f, .82f, .38f, .64f, .58f, .72f, .94f, .50f, .72f}, c);
            poly(r, {.50f, .04f, .40f, .38f, .18f, .38f, .36f, .58f, .28f, .94f, .50f, .72f}, c);
            break;
        default:
            for (int i = 0; i < 6; ++i) block(r, .16f + (i % 3) * .24f, .20f + (i / 3) * .36f, .34f + (i % 3) * .24f, .48f + (i / 3) * .36f, i % 2 ? dim : c, 4);
    }
}
std::string signedNo(int v) { return (v > 0 ? "+" : "") + std::to_string(v); }
std::string shortStats(const Entry& e) {
    std::string s;
    const std::pair<const char*, int> all[3] = {{"Handling", e.handling}, {"Accuracy", e.accuracy}, {"Range", e.range}};
    for (const auto& [name, v] : all)
        if (v) s += (s.empty() ? "" : "   ") + gunWord(name).text.substr(0, 1) + " " + signedNo(v);  // the first letter, in every language
    return s;
}
std::string missing(const Entry& e) {  // what the catalogue says the part sits on and the gun does not have now
    if (!g_gunOk) return {};
    const uint16_t need = static_cast<uint16_t>(e.needs & ~g_given);
    for (size_t b = 0; b < std::size(kWmNeeds); ++b) if (need & (1u << b)) return kWmNeeds[b];
    return {};
}
bool tileOn(const Group& g, const Entry* e) {
    if (g_way == ANY) return e && e->on;
    if (!g_gunOk) return false;
    const uint32_t on = shownOn(g);
    return e ? e->item == on : on == 0;
}
void drawTile(const vhhub::Rect& r, int tab, const Group& g, int index, bool sel) {
    using namespace vhhub;
    const Entry* e = entryAt(g, index);
    const bool on = tileOn(g, e);
    softR(r, sel ? vhui::kSelected : vhui::kCardAlt, 8);
    if (sel) softFrame(r, vhui::kMint, 8);
    const Rect img{r.x + 8, r.y + 8, r.w - 16, sel ? 104.f : 88.f};
    softR(img, 0x0E1723FF, 6);
    if (e) drawSymbol(tab, e, img, on ? vhui::kMint : sel ? 0x9FB4C4FF : 0x6C8090FF);
    else TC("\xC3\x98", img.x + img.w / 2, img.y, img.h, 24, vhui::kMuted, 1);
    if (on) {
        const Rect b{img.x + img.w - 44, img.y + 6, 38, 20};
        softR(b, vhui::kMint, 4);
        TC("ON", b.x + 19, b.y, b.h, 12, vhui::kInk, 1);
    }
    const float px = sel ? 14.f : 13.f;
    const auto lines = wrapTo(e ? gunWord(e->name) : vhlang::shown("Nothing"), px, r.w - 20, 2);
    const float ty = img.y + img.h + 8;
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], r.x + 10, ty + i * (px + 4), px, sel || on ? vhui::kText : vhui::kSoft);
    vhlang::Shown sub = !e ? vhlang::shown("an empty slot") : g_way == ANY ? vhlang::shown(e->from) : vhlang::Shown{shortStats(*e)};
    uint32_t tone = vhui::kMuted;
    if (e && g_way == GAME) {
        if (sub.text.empty()) sub = vhlang::shown(e->standard && !g.version ? std::string("the standard part") : e->from);
        if (const std::string need = missing(*e); !need.empty() && !on) sub = {std::string(vhlang::tr("needs")) + ": " + vhlang::tr(need)}, tone = vhui::kAmber;
    }
    if (!sub.text.empty()) TC(vhui::cutTo(sub, 12, r.w - 20), r.x + 10, ty + 2 * (px + 4) + 1, 17, 12, tone);
    if (!sel) return;
    const Rect b{r.x + r.w - 104, r.y + r.h - 38, 94, 28};
    const bool working = busy();
    if (on) {
        const bool off = g_way == ANY || (e && !g.standard && !g.version);
        if (off) { vhui::button(b, gunWord("TAKE OFF"), vhui::kQuiet, 12); hitP(b, H_OFF); }
    } else {
        vhui::button(b, working ? "..." : "FIT", working || (g_way == GAME && !g_gunOk) ? vhui::kQuiet : vhui::kPrimary, 13);
        hitP(b, H_FIT);
    }
}
void seg(float& x, float y, float h, const std::string& s, bool on, uint32_t tone, int arg, float px = 12.5f) {
    using namespace vhhub;
    const float w = tw(s, px, true) + 24.f;
    if (on) softR({x, y, w, h}, vhtheme::mode() == vhtheme::DARK ? alpha(tone, 0x48) : alpha(tone, 0x60), 5);
    TC(s, x + w / 2, y, h, px, on ? tone : vhui::kSoft, 1);
    hitP({x, y, w, h}, arg);
    x += w;
}
void drawTop() {
    using namespace vhhub;
    R(0, 0, vhui::kRefW, kBar, solid(vhui::kTop));
    vhui::brandStripe(kBar);  // under every studio's bar, in every look
    softR({18, 14, 36, 36}, vhui::kTrack, 6);
    TC("\xE2\x80\xB9", 36, 14, 34, 20, vhui::kText, 1);
    hitP({18, 14, 36, 36}, H_CLOSE);
    if (const int logo = brandLogoTexture(); logo >= 0) vinco::draw::image(logo, {fx(68), fy(17), fx(53), fy(30)});
    R(136, 18, 1, 28, vhui::kLine);
    TC("Weapon workshop", 152, 0, kBar - 2, 22, vhui::kText);
    const float sx = 152 + tw("Weapon workshop", 22) + 34;
    size_t slots = 0;
    for (const Shelf& s : g_game) slots += s.groups.size();
    vstudio::studioTabs(3);  // menu.cpp gives their clicks to vstudio::click
    const float cx = vstudio::g_tabsX;
    const std::string held = g_weapon ? g_name : std::string("nothing");
    const float room = cx - 24.f - sx;
    const std::string in = vhlang::tr("In your hands");
    const std::string tail = g_weapon && slots ? "  \xC2\xB7  " + std::to_string(slots) + " " + vhlang::tr(slots == 1 ? "slot" : "slots") : std::string();
    const float inW = tw(vhlang::Shown{in + ": "}, 13);
    if (room > inW + 60) {
        TC(vhlang::Shown{in + ":"}, sx, 0, kBar - 2, 13, vhui::kMuted);
        const bool both = vhui::textW(held, 13) + vhui::textW(tail, 13) <= room - inW;  // the number of slots only beside the whole name
        TC(vhlang::Shown{vhui::cutTo(held, 13, room - inW).text + (both ? tail : "")}, sx + inW, 0, kBar - 2, 13, vhui::kSoft);
    }
    // Right to left: ESC closes, UNDO ALL, the view, the counter.
    const std::string closes = "closes";
    float x = vhui::kRefW - 24 - tw(closes, 13);
    TC(closes, x, 0, kBar - 2, 13, vhui::kMuted);
    x -= 48;
    softR({x, 18, 40, 28}, 0x222B38FF, 5);
    TC("ESC", x + 20, 18, 28, 12.5f, vhui::kText, 1);
    hitP({x, 18, vhui::kRefW - 24 - x, 28}, H_CLOSE);
    const int changed = changeCount();
    const float uw = tw("UNDO ALL", 12.5f, true) + 26;
    x -= uw + 14;
    softR({x, 17, uw, 30}, vhui::kTrack, 6);
    TC("UNDO ALL", x + uw / 2, 17, 30, 12.5f, changed ? vhui::kText : vhui::kDimText, 1);
    hitP({x, 17, uw, 30}, H_UNDO);
    const float vw = tw("PICTURES", 12.5f, true) + tw("3D", 12.5f, true) + tw("LIVE", 12.5f, true) + 72.f;
    x -= vw + 18;
    softR({x - 3, 15, vw + 6, 34}, vhui::kLine, 7);
    softR({x - 2, 16, vw + 4, 32}, solid(vhui::kTop), 6);
    float vx = x;
    seg(vx, 18, 28, "PICTURES", g_view == PICTURES, vhui::kMint, H_PICTURES);
    seg(vx, 18, 28, "3D", g_view == MODEL, vhui::kMint, H_3D);
    seg(vx, 18, 28, "LIVE", g_view == LIVE, vhui::kMint, H_LIVE);
    if (changed) {
        const std::string s = std::to_string(changed) + " CHANGED";
        const float w = tw(s, 12, true) + 18;
        softR({x - 16 - w, 21, w, 22}, alpha(vhui::kMint, 0x40), 5);
        TC(s, x - 16 - w / 2, 21, 22, 12, vhui::kMint, 1);
    }
}
void drawLeft() {
    using namespace vhhub;
    const Rect& c = kLeft;
    softR(c, solid(vhui::kCard), 10);
    softFrame(c, vhui::kLine, 10);
    vhui::kicker("In your hands", c.x + 17, c.y + 16, vhui::kMuted);
    T(vhui::cutTo(g_name, 20, c.w - 34), c.x + 17, c.y + 36, 20, vhui::kText);
    TC(vhui::cutTo(!g_info.empty() ? g_info : std::string("no calibre on file"), 12.5f, c.w - 34), c.x + 17, c.y + 64, 18, 12.5f, vhui::kMuted);
    // The way: the game's own, or parts of any weapon.
    const float y = c.y + 94;
    softR({c.x + 16, y, c.w - 32, 34}, vhui::kTrack, 7);
    softR({c.x + 17, y + 1, c.w - 34, 32}, solid(vhui::kTop), 6);
    float x = c.x + 19;
    seg(x, y + 3, 28, "GAME'S WAY", g_way == GAME, vhui::kMint, H_GAME);
    seg(x, y + 3, 28, "ANY WEAPON", g_way == ANY, g_labsEnabled ? vhui::kAmber : vhui::kDimText, H_ANY);
    const Rect tag{c.x + c.w - 60, y + 7, 38, 20};
    softR(tag, alpha(vhui::kAmber, 0x40), 4);
    TC("LAB", tag.x + 19, tag.y, 20, 12, vhui::kAmber, 1);
    hitP(tag, H_ANY);
    const std::string about = g_way == ANY ? "Lab: not seen working in the game yet. The game decides whether it takes a part."
                              : g_gunOk    ? "Goes into your save. Parts stay with the gun, also when you take them off."
                              : g_game.empty() ? std::string("No slots: the game's catalogue has none for this weapon.")
                                           : std::string(vhlang::tr("Not read")) + ": " + vhlang::tr(g_gunWhy.empty() ? "unknown reason" : g_gunWhy.c_str());
    const auto lines = wrapTo(about, 12.5f, c.w - 34, 2);
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], c.x + 17, y + 42 + i * 17.f, 12.5f, g_way == ANY || !g_gunOk ? vhui::kAmber : vhui::kRed);  // red: the menu's mark for what goes into the save
    // Saved builds.
    const float by = c.y + 186;
    vhui::kicker("Saved builds", c.x + 17, by, vhui::kMuted);
    T("1 - 3", c.x + c.w - 17, by, 12, vhui::kDimText, 2);
    for (int p = 1; p <= 3; ++p) {
        const Rect r{c.x + 16, by + 20.f + (p - 1) * 38.f, c.w - 32, 34};
        const Build* b = buildAt(p);
        softR(r, solid(vhui::kCardAlt), 6);
        softR({r.x + 10, r.y + 6, 22, 22}, vhui::kTrack, 11);
        TC(std::to_string(p), r.x + 21, r.y + 6, 22, 12, vhui::kSoft, 1);
        if (!b) {
            TC("empty", r.x + 44, r.y, r.h, 14, vhui::kDimText);
            const Rect s{r.x + r.w - 100, r.y + 4, 94, 26};
            vhui::button(s, "SAVE THIS", g_gunOk && !g_game.empty() ? vhui::kOutline : vhui::kQuiet, 12);
            hitP(s, H_BUILD + p);
            continue;
        }
        TC(vhui::cutTo(b->name, 14.5f, r.w - 100 - 44 - 8), r.x + 44, r.y, r.h, 14.5f, vhui::kText);
        hitP({r.x + 40, r.y, r.w - 160, r.h}, H_NAME + p);
        const Rect d{r.x + r.w - 32, r.y + 4, 26, 26};
        const bool sure = g_dropAsk == p;
        if (sure) {
            const Rect s{r.x + r.w - 100, r.y + 4, 94, 26};
            vhui::button(s, "REMOVE?", vhui::kDanger, 12);
            hitP(s, H_DROP + p);
            continue;
        }
        softR(d, vhui::kTrack, 5);
        TC("x", d.x + 13, d.y - 1, 26, 13, vhui::kMuted, 1);
        hitP(d, H_DROP + p);
        const Rect f{r.x + r.w - 100, r.y + 4, 62, 26};
        if (buildOn(*b)) {
            softR(f, alpha(vhui::kMint, 0x38), 5);
            TC("ON", f.x + 31, f.y, f.h, 12.5f, vhui::kMint, 1);
        } else {
            vhui::button(f, "FIT", vhui::kOutline, 12.5f);
            hitP(f, H_BUILD + p);
        }
    }
    TC(g_buildsFile.unread() ? "Another program holds your builds." : buildAt(1) || buildAt(2) || buildAt(3) ? "Click a name to change it." : "A build keeps every slot of this weapon.", c.x + 17, c.y + c.h - 26, 18, 12, vhui::kDimText);
}
void drawRight() {
    using namespace vhhub;
    std::vector<const Change*> mine;
    size_t others = 0;
    for (const Change& c : g_changes) {
        if (c.weapon == g_weapon) mine.push_back(&c);
        else ++others;
    }
    constexpr size_t kRows = 5;
    const size_t rows = std::min(mine.size(), kRows);
    const bool more = mine.size() > kRows || others;
    const float listH = std::max(1.f, static_cast<float>(rows)) * 38.f + (more ? 20.f : 0.f);
    Rect c = kRight;
    c.h = 54 + listH + 148;
    softR(c, solid(vhui::kCard), 10);
    softFrame(c, vhui::kLine, 10);
    vhui::kicker(mine.empty() ? std::string("This visit") : std::string(vhlang::tr("This visit")) + "  \xC2\xB7  " + std::to_string(mine.size()), c.x + 17, c.y + 20, vhui::kMuted);
    const float uw = tw("UNDO ALL", 12, true) + 22;
    const Rect u{c.x + c.w - 16 - uw, c.y + 12, uw, 28};
    if (mine.empty()) { softR(u, vhui::kTrack, 6); TC("UNDO ALL", u.x + uw / 2, u.y, u.h, 12, vhui::kDimText, 1); }
    else vhui::button(u, "UNDO ALL", vhui::kOutline, 12);
    hitP(u, H_UNDO);
    float y = c.y + 52;
    if (mine.empty()) TC("Nothing changed here yet.", c.x + 17, y, 34, 13.5f, vhui::kSoft);
    for (size_t i = 0; i < rows; ++i) {
        const Change& h = *mine[i];
        const Rect r{c.x + 16, y + i * 38.f, c.w - 32, 34};
        softR(r, solid(vhui::kCardAlt), 6);
        const vhlang::Shown kind = vhui::cutTo(gunWord(h.kind), 13.5f, (r.w - 66) / 2);  // the part's name has the other half at least
        TC(kind, r.x + 12, r.y, r.h, 13.5f, g_asBefore ? vhui::kMuted : vhui::kText);
        const float left = r.w - 12 - tw(kind, 13.5f) - 14 - 40;
        TC(vhui::cutTo(gunWord(g_asBefore ? h.beforeName : h.afterName), 13, left), r.x + r.w - 40, r.y, r.h, 13,
           g_asBefore ? vhui::kAmber : h.way == ANY ? vhui::kAmber : vhui::kSoft, 2);
        const Rect b{r.x + r.w - 32, r.y + 4, 26, 26};
        softR(b, vhui::kTrack, 5);
        TC("\xE2\x86\xB6", b.x + 13, b.y - 1, 26, 14, vhui::kText, 1);
        hitP(b, H_UNDO1 + static_cast<int>(i));
    }
    y += std::max<size_t>(1, rows) * 38.f;
    if (more) {
        std::string s;
        if (mine.size() > kRows) s = "+" + std::to_string(mine.size() - kRows) + " more";
        if (others) s += (s.empty() ? "" : "  \xC2\xB7  ") + std::to_string(others) + " on other weapons";
        TC(s, c.x + 17, y - 2, 18, 12, vhui::kMuted);
        y += 20;
    }
    // What the fitted parts change, by the game's catalogue. The gun's own figures are not readable: said, not guessed.
    y += 8;
    vhui::kicker("Fitted parts, by the catalogue", c.x + 17, y, vhui::kMuted);
    const char* const label[3] = {"Handling", "Accuracy", "Range"};
    const int* const sum = g_sum[g_asBefore ? 1 : 0];
    for (int i = 0; i < 3; ++i) {
        const Rect r{c.x + 16 + i * 100.f, y + 20, 98, 40};
        softR(r, solid(vhui::kCardAlt), 6);
        TC(gunWord(label[i]), r.x + 10, r.y + 3, 16, 12, vhui::kMuted);
        TC(g_gunOk && g_way == GAME ? signedNo(sum[i]) : std::string("-"), r.x + 10, r.y + 18, 20, 14, !g_gunOk || g_way == ANY || !sum[i] ? vhui::kSoft : sum[i] > 0 ? vhui::kGreen : vhui::kAmber);
    }
    y += 68;
    const auto note = wrapTo("The weapon's own handling figures cannot be read on this game build.", 12, c.w - 34, 2);
    for (size_t i = 0; i < note.size(); ++i) T(note[i], c.x + 17, y + i * 16.f, 12, vhui::kAmber);
    TC(g_asBefore ? "This is what was fitted before." : "Hold NUM 0 to see what was fitted before.", c.x + 17, y + 36, 18, 12, g_asBefore ? vhui::kAmber : vhui::kMuted);
}
template <class Text>
void caption(const vhhub::Rect& table, const Text& say) {
    const float w = tw(say, 12.5f) + 30.f, x = table.x + table.w / 2 - w / 2, y = table.y + table.h - 40;
    vhhub::softR({x, y, w, 28}, solid(vhui::kTop), 14);
    vhhub::TC(say, table.x + table.w / 2, y, 28, 12.5f, vhui::kSoft, 1);
}
// The part items the gun carries, with NUM 0 held those from before.
std::vector<uint32_t> itemsOn() {
    std::vector<uint32_t> on;
    if (g_gunOk) {
        for (const vhports::Part& p : g_gun.parts) {
            if (!p.fitted) continue;
            const auto c = std::find_if(g_changes.begin(), g_changes.end(), [&](const Change& x) { return x.weapon == g_weapon && x.way == GAME && x.slot == p.slot; });
            if (!g_asBefore || c == g_changes.end()) on.push_back(p.item);
        }
        for (const Change& c : g_changes) if (g_asBefore && c.weapon == g_weapon && c.way == GAME && c.before) on.push_back(c.before);
    } else on = vinco::studioparts::soldWith(g_weapon);
    if (!g_asBefore) for (const Change& c : g_changes) if (c.weapon == g_weapon && c.way == ANY && c.after) on.push_back(c.after);
    return on;
}
// What the 3D model shows, and the words under it.
struct OnModel { std::vector<uint32_t> items; vhlang::Shown say; std::string tried; };
OnModel onModel() {
    OnModel m{itemsOn(), vhlang::shown(g_gunOk ? "Your weapon with the parts it carries. Hold the left mouse button and drag to turn it, wheel to zoom."
                                              : "The model as sold: your own parts cannot be read. Hold the left mouse button and drag to turn it, wheel to zoom.")};
    const Group* const g = group();
    const uint64_t list = static_cast<uint64_t>(g_way) << 40 | static_cast<uint64_t>(g_tab) << 20 | static_cast<uint64_t>(g_group) << 8 | (g_everyWeapon ? 1 : 0);
    const int tile = g_tryOn.shown(g_sel, list, g_weapon, m.items);
    if (!g || g_asBefore || busy() || tile < 0 || tile >= tiles(*g)) return m;
    const Entry* const e = entryAt(*g, tile);
    const uint32_t item = e ? e->item : 0;
    if (std::find(m.items.begin(), m.items.end(), item) != m.items.end()) return m;
    if (item && !vinco::studioparts::changesWeapon(g_weapon, item)) {
        m.say = vhlang::shown(e->name + ": the model cannot show it. Fit it and look at LIVE.");
        return m;
    }
    uint32_t place = g_way == GAME ? g->slot : 0;
    if (!place) for (const auto& p : g_wsWeaponParts) if (p.item == item) { place = p.place; break; }
    bool out = false;
    const auto inPlace = [&](uint32_t on) {
        if (g_way == GAME && on == g->on) return true;
        for (const vhports::Part& p : g_gun.parts) if (g_gunOk && p.fitted && p.item == on) return p.slot == place;
        for (const auto& p : g_wsWeaponParts) if (p.item == on) return p.place == place;
        return !g_gunOk && std::any_of(g->entries.begin(), g->entries.end(), [&](const Entry& x) { return x.item == on; });
    };
    m.items.erase(std::remove_if(m.items.begin(), m.items.end(), [&](uint32_t on) { const bool goes = place && inPlace(on); return out |= goes, goes; }), m.items.end());
    const std::vector<uint32_t> bare = m.items;
    if (item) m.items.push_back(item);
    static struct { uint32_t weapon = 0; std::vector<uint32_t> items; bool nothing = false; } seen;  // does it sit on something the gun has now? Asked once for each set
    if (seen.weapon != g_weapon || seen.items != m.items) {
        const auto with = vinco::studioparts::weapon(g_weapon, m.items).pieces, without = vinco::studioparts::weapon(g_weapon, bare).pieces;
        seen = {g_weapon, m.items, with.size() == without.size() && std::memcmp(with.data(), without.data(), with.size() * sizeof(VsPiece)) == 0};
    }
    if (item && (seen.nothing || !missing(*e).empty())) return m.say = vhlang::shown(e->name + ": it sits on a part the gun does not have now."), m;
    if (item) m.say = vhlang::shown(e->name + ": tried on, not fitted yet. NUM 5 or FIT puts it on."), m.tried = e->name;
    else if (out) m.say = vhlang::shown("Tried without this part. NUM 5 or FIT takes it off.");
    return m;
}
// PICTURES and 3D have a ground of their own; LIVE leaves the stage open.
void drawStage(bool live) {
    using namespace vhhub;
    const Rect stage{0, kBar, vhui::kRefW, kShelfY - kBar};
    if (!live) {
        const Rect table{370, 84, 1180, 532};
        const uint32_t ground = kPhoto;
        int in[16];
        const int k = cornerInsets(table, 12, in);
        for (int i = 0; i < k; ++i)
            for (const float ry : {table.y + i, table.y + table.h - 1 - i}) vinco::draw::fill({fx(table.x + in[i]), fy(ry), fx(table.w - 2 * in[i]), fy(1)}, ground);
        vinco::draw::fill({fx(table.x), fy(table.y + k), fx(table.w), fy(table.h - 2 * k)}, ground);
        softFrame(table, vhui::kLine, 12);
        bool shown = false;
        std::string no;  // why there is no model of it
        const Rect box{table.x + 118, table.y + 2, 944, 519};
        if (g_view == MODEL && g_weapon) {
            wchar_t id[24];
            swprintf(id, 24, L"items/%08X", g_weapon);
            OnModel on = onModel();
            shown = vs3d::drawFree(id, g_orbit3d, 0, box, vs3d::withParts(false, g_weapon, std::move(on.items)));
            if (!shown) no = !vs3d::canTurn() ? vs3d::noModule() : vs3d::has(id) || vinco::studioparts::hasWeapon(g_weapon) ? vs3d::kRefused : "This weapon is not in the 3D index: its picture is shown.";
            else if (vs3d::state() == -1) shown = false, no = vs3d::kUnreadable;  // nothing came: the picture instead of an empty table
            if (shown && vs3d::reading()) TC("Reading the model from your game files ...", box.x + box.w / 2, box.y, box.h, 16, vhui::kMuted, 1);
            static uint32_t looseAnyway = 0;  // a weapon with a part inside that has no socket before anything is tried on
            if (shown && on.tried.empty() && vs3d::state() == 2) looseAnyway = vs3d::partLeftOut() ? g_weapon : 0;
            if (shown && !on.tried.empty() && looseAnyway != g_weapon && vs3d::partLeftOut()) on.say = vhlang::shown(on.tried + ": it sits on a part the gun does not have now.");
            if (shown) caption(table, on.say);
        }
        if (!shown) {
            g_thumbPages.BeginFrame();
            const uint32_t type = vhweapons::typeOf(g_weapon);
            const Rect pic{table.x + (table.w - 768) / 2, table.y + 34, 768, 432};
            const bool has = type && drawAtlasTile("weapon", "native_hash32", wsHex(type), pic);
            if (!has && !g_gunInfo) TC(vhui::cutTo(g_name, 34, table.w - 80), table.x + table.w / 2, table.y + 220, 60, 34, 0x9FB4C4FF, 1);
            else if (!has) drawShape({table.x + 230, table.y + 120, 720, 200}, vhui::kTrack | 0xFF, vhui::kCard | 0xFF);
            const std::string say = !no.empty() ? no
                                    : has           ? "Catalogue picture of this kind of weapon, not your own gun."
                                                    : "There is no picture of this weapon.";
            caption(table, say);
        }
        return;
    }
    vinco::draw::fill({fx(stage.x), fy(stage.y), fx(stage.w), fy(stage.h)}, 0x00000006);  // a trace of alpha keeps the mouse on the menu
    const std::string s = g_camOn ? std::string("LIVE  \xC2\xB7  WEAPON CAMERA") : std::string("LIVE  \xC2\xB7  IN YOUR HANDS");
    const float w = tw(s, 12.5f) + 48;
    softR({24, 88, w, 26}, solid(vhui::kTop), 13);
    softFrame({24, 88, w, 26}, vhui::kLine, 13);
    softR({36, 97, 8, 8}, 0xFF4F9AFF, 4);
    TC(s, 52, 88, 26, 12.5f, vhui::kText);
    if (g_camOn) {
        const Rect tag{24 + w + 8, 91, 38, 20};
        softR(tag, solid(vhui::kTop), 4);
        softR(tag, alpha(vhui::kAmber, 0x40), 4);
        TC("LAB", tag.x + 19, tag.y, 20, 12, vhui::kAmber, 1);
        float total = -8.f;
        for (const char* n : kViewName) total += tw(gunWord(n), 13.f) + 34.f;
        float x = vhui::kRefW / 2 - total / 2;
        for (int i = 0; i < kViews; ++i) {
            const float pw = tw(gunWord(kViewName[i]), 13.f) + 26.f;
            const Rect r{x, 580, pw, 30};
            const bool on = i == g_camView;
            softR(r, solid(vhui::kTop), 15);
            if (on) softR(r, alpha(vhui::kMint, 0x48), 15);
            softFrame(r, on ? alpha(vhui::kMint, 0xC0) : vhui::kLine, 15);
            TC(gunWord(kViewName[i]), r.x + pw / 2, r.y, r.h, 13, on ? vhui::kMint : vhui::kSoft, 1);
            hitP(r, H_CAM + i);
            x += pw + 8;
        }
    } else {
        const std::string t = !g_labsEnabled ? "The game's own camera. With Labs on, a weapon camera shows it close up."
                              : g_camMode != CAM_OFF ? "The game's own camera: switch Freecam off for the weapon camera."
                                                     : "The game's own camera: the weapon object was not found.";
        const float pw = tw(t, 13) + 32;
        softR({vhui::kRefW / 2 - pw / 2, 580, pw, 30}, solid(vhui::kTop), 15);
        softFrame({vhui::kRefW / 2 - pw / 2, 580, pw, 30}, vhui::kLine, 15);
        TC(t, vhui::kRefW / 2, 580, 30, 13, vhui::kSoft, 1);
    }
}
void drawChosen(const vhhub::Rect& d, int tab, const Group& g) {
    using namespace vhhub;
    const Entry* e = entryAt(g, g_sel);
    softFrame(d, vhui::kLine, 10);
    vhui::kicker("Chosen part", d.x + 20, d.y + 18, vhui::kMuted);
    T(vhui::cutTo(e ? gunWord(e->name) : vhlang::shown("Nothing"), 20, d.w - 40), d.x + 20, d.y + 38, 20, vhui::kText);
    const std::string need = e && g_way == GAME ? missing(*e) : std::string();
    std::string line = !e ? std::string("The slot stays empty.") : tileOn(g, e) ? std::string("This part is on the weapon now.") : !need.empty() ? std::string(vhlang::tr("needs")) + ": " + vhlang::tr(need) : e->from;
    if (line.empty()) line = e->standard ? "the standard part" : "Not on the weapon now.";
    T(vhui::cutTo(line, 13, d.w - 40), d.x + 20, d.y + 68, 13, !need.empty() && !tileOn(g, e) ? vhui::kAmber : vhui::kSoft);
    if (g_way == ANY || tab == T_FINISH || tab == T_VERSION) {
        const auto lines = wrapTo(g_way == ANY ? "It goes onto the weapon in your hands only: drawn again, the weapon has its own parts. How it changes the figures is not known."
                                  : tab == T_FINISH ? "A finish changes the looks only. The catalogue lists no figures for it."
                                                    : "The game's one-of-a-kind versions of this weapon. They sit in the weapon's own slot; pick the normal version to go back.",
                                  13, d.w - 40, 4);
        for (size_t i = 0; i < lines.size(); ++i) T(lines[i], d.x + 20, d.y + 104 + i * 21.f, 13, vhui::kMuted);
        return;
    }
    // Bars from the middle: the catalogue's figures run from -10 to +10.
    const Entry* on = nullptr;
    for (const Entry& o : g.entries) if (g.on && o.item == g.on) on = &o;
    const char* const label[3] = {"Handling", "Accuracy", "Range"};
    const int value[3] = {e ? e->handling : 0, e ? e->accuracy : 0, e ? e->range : 0}, now[3] = {on ? on->handling : 0, on ? on->accuracy : 0, on ? on->range : 0};
    const float bx = d.x + 130, bw = d.w - 130 - 200;
    T("fitted now", d.x + d.w - 20, d.y + 84, 12, vhui::kDimText, 2);
    for (int i = 0; i < 3; ++i) {
        const float y = d.y + 104 + i * 34.f;
        TC(gunWord(label[i]), d.x + 20, y, 26, 13.5f, vhui::kSoft);
        softR({bx, y + 9, bw, 8}, vhui::kTrack, 4);
        const float part = std::clamp(value[i] / 10.f, -1.f, 1.f) * bw / 2;
        if (value[i]) R(bx + bw / 2 + std::min(0.f, part), y + 9, std::abs(part), 8, value[i] > 0 ? vhui::kGreen : vhui::kAmber);
        R(bx + bw / 2 - 1, y + 5, 2, 16, vhui::kMuted);
        TC(signedNo(value[i]), bx + bw + 60, y, 26, 14.5f, !value[i] ? vhui::kSoft : value[i] > 0 ? vhui::kGreen : vhui::kAmber, 2);
        TC(g_gunOk ? signedNo(now[i]) : std::string("-"), d.x + d.w - 20, y, 26, 13, vhui::kMuted, 2);
    }
}
void drawShelf() {
    using namespace vhhub;
    const Rect p{16, kShelfY, vhui::kRefW - 32, kShelfB - kShelfY};
    softR(p, solid(vhui::kCard), 10);
    softFrame(p, vhui::kLine, 10);
    auto& s = shelf();
    g_tab = std::clamp(g_tab, 0, std::max(0, static_cast<int>(s.size()) - 1));
    if (s.empty()) {
        const float cx = p.x + p.w / 2;
        drawShape({cx - 210, p.y + 40, 420, 118}, vhui::kTrack | 0xFF, vhui::kCard | 0xFF);
        TC(g_way == ANY ? "The lists have no part for this weapon." : "This weapon has no part or finish slots in the game's catalogue.", cx, p.y + 184, 30, 19, vhui::kText, 1);
        TC("85 weapons of the catalogue have slots: rifles, pistols, shotguns, SMGs and some blades.", cx, p.y + 220, 24, 14, vhui::kMuted, 1);
        const std::string take = "TAKE ANOTHER WEAPON", other = "TRY PARTS OF OTHER WEAPONS";
        const float w = tw(take, 13, true) + 44, ow = tw(other, 13, true) + 44, all = w + (g_way == GAME ? ow + 12 : 0);
        vhui::button({cx - all / 2, p.y + 268, w, 40}, take, vhui::kPrimary, 13);
        hitP({cx - all / 2, p.y + 268, w, 40}, H_WEAPONS);
        if (g_way == GAME) {
            vhui::button({cx - all / 2 + w + 12, p.y + 268, ow, 40}, other, g_labsEnabled ? vhui::kOutline : vhui::kQuiet, 13);
            hitP({cx - all / 2 + w + 12, p.y + 268, ow, 40}, H_ANY);
            TC(g_labsEnabled ? "The second one is a Lab." : "The second one is a Lab: switch Labs on in SETTINGS > Labs first.", cx, p.y + 318, 20, 12.5f, vhui::kAmber, 1);
        }
        return;
    }
    // Tabs: the slot groups, each with what is fitted.
    const float tabW = std::min((p.w - 2) / static_cast<float>(s.size()), 236.f);
    R(p.x + 1, p.y + 64, p.w - 2, 1, vhui::kLine);
    for (size_t i = 0; i < s.size(); ++i) {
        const Shelf& t = s[i];
        const Rect r{p.x + 1 + i * tabW, p.y + 1, tabW, 63};
        const bool on = static_cast<int>(i) == g_tab;
        if (on) {
            if (i == 0) softR({r.x, r.y, r.w, r.h}, vhui::kSelected, 9), R(r.x, r.y + 12, r.w, r.h - 12, vhui::kSelected);
            else R(r, vhui::kSelected);
            R(r.x, r.y + 60, r.w, 3, vhui::kMint);
        }
        if (i + 1 < s.size()) R(r.x + r.w, r.y + (on ? 0 : 10), 1, on ? 63.f : 43.f, vhui::kLine);
        const vhlang::Shown title = gunWord(t.groups.size() == 1 && t.tab == T_MORE && g_way == GAME ? t.groups[0].name : std::string(kTabName[t.tab]));
        T(vhui::cutTo(title, 15, r.w - 24), r.x + 14, r.y + 11, 15, on ? vhui::kText : vhui::kSoft);
        std::string sub;
        bool word = false;  // it is a word of the gun
        uint32_t tone = vhui::kMuted;
        int changed = 0;
        for (const Group& g : t.groups) changed += g_way == GAME && changeOf(g) != nullptr;
        if (g_way == ANY) {
            size_t n = 0, onIt = 0;
            for (const Group& g : t.groups) for (const Entry& e : g.entries) ++n, onIt += e.on;
            sub = onIt ? std::to_string(onIt) + " on" : std::to_string(n) + " parts";
            if (onIt) tone = vhui::kAmber;
        } else if (!g_gunOk) sub = "not read";
        else if (t.groups.size() == 1) sub = nameIn(t.groups[0], shownOn(t.groups[0])), word = true;
        else sub = changed ? std::to_string(changed) + " changed" : std::to_string(t.groups.size()) + " slots";
        if (changed) tone = g_asBefore ? vhui::kAmber : vhui::kMint;
        T(vhui::cutTo(word ? gunWord(sub) : vhlang::shown(sub), 12, r.w - 22), r.x + 14, r.y + 34, 12, tone);
        hitP(r, H_TAB + static_cast<int>(i));
    }
    // The slots inside the tab as chips (finishes, more), or where the parts come from (any weapon).
    const Shelf& t = s[static_cast<size_t>(g_tab)];
    g_group = std::clamp(g_group, 0, std::max(0, static_cast<int>(t.groups.size()) - 1));
    const Group& g = t.groups[static_cast<size_t>(g_group)];
    const int n = tiles(g);
    g_sel = std::clamp(g_sel, 0, std::max(0, n - 1));
    const float cy = p.y + 74;
    auto chip = [&](float x, const vhlang::Shown& name, bool on, bool mark, int arg) {
        const float w = tw(name, 12.5f) + 24;
        softR({x, cy, w, 26}, on ? alpha(vhui::kMint, 0x40) : vhui::kTrack, 13);
        TC(name, x + w / 2, cy, 26, 12.5f, on ? vhui::kMint : mark ? vhui::kGreen : vhui::kSoft, 1);
        hitP({x, cy, w, 26}, arg);
        return w;
    };
    if (g_way == ANY) {
        float x = kPad;
        if (ownList()) x += chip(x, {std::string(vhlang::tr("Listed for")) + ": " + g_name}, !g_everyWeapon, false, H_GROUP) + 6;
        x += chip(x, vhlang::shown("Parts of every weapon"), g_everyWeapon, false, H_GROUP + 1) + 14;
        TC(vhui::cutTo("An incompatible part may sit wrong or not show at all. Put the weapon away and draw it again to see its own parts.", 12.5f, p.x + p.w - 18 - x), x, cy, 26, 12.5f, vhui::kAmber);
    } else if (t.groups.size() > 1) {
        std::vector<float> w;
        for (const Group& o : t.groups) w.push_back(tw(gunWord(o.name), 12.5f) + 24 + 6);
        size_t from = 0;  // as many chips as fit; the open one stays in view
        auto span = [&](size_t a, size_t b) { float sum = 0; for (size_t i = a; i <= b; ++i) sum += w[i]; return sum; };
        while (from < static_cast<size_t>(g_group) && span(from, std::min(static_cast<size_t>(g_group) + 1, w.size() - 1)) > p.w - 2 * (kPad - p.x)) ++from;
        float x = kPad;
        for (size_t i = from; i < t.groups.size() && x + w[i] - 6 <= p.x + p.w - 14; ++i) x += chip(x, gunWord(t.groups[i].name), static_cast<int>(i) == g_group, changeOf(t.groups[i]) != nullptr, H_GROUP + static_cast<int>(i)) + 6;
    } else {
        TC(gunWord(g.name), kPad, cy, 26, 14, vhui::kText);
        const float x = kPad + tw(gunWord(g.name), 14) + 22;
        const uint32_t on = shownOn(g);
        TC(g_gunOk && on ? vhlang::Shown{std::string(vhlang::tr(g_asBefore ? "fitted before" : "fitted")) + ": " + gunWord(nameIn(g, on)).text}
                         : vhlang::shown(!g_gunOk ? "the fitted part cannot be read" : g.standard || g.version ? "as sold" : "nothing fitted"), x, cy, 26, 13,
           g_asBefore ? vhui::kAmber : vhui::kMuted);
    }
    // Tiles.
    const int first = firstTile(n);
    float x = kPad;
    for (int i = first; i < n && i < first + kVisible; ++i) {
        const bool sel = i == g_sel;
        const Rect r{x, kTilesB - (sel ? kBigH : kTileH), sel ? kBigW : kTileW, sel ? kBigH : kTileH};
        hitP(r, H_TILE + i);  // before its button: the button lies on top
        drawTile(r, t.tab, g, i, sel);
        g_tryOn.tile(r, i);
        x += r.w + kTileGap;
    }
    // Few parts: the chosen one in full on the free side of the shelf.
    const Rect d{x + 24, kTilesB - kBigH, p.x + p.w - 18 - x - 24, kBigH};
    const bool inFull = d.w >= 520.f;
    if (inFull) drawChosen({d.x + d.w - std::min(d.w, 760.f), d.y, std::min(d.w, 760.f), d.h}, t.tab, g);
    // Where you are in the list, and the chosen part in words.
    const float by = kTilesB + 10;
    const std::string where = "Part " + std::to_string(g_sel + 1) + " of " + std::to_string(n);
    TC(where, kPad, by, 24, 12.5f, vhui::kMuted);
    const float tx = kPad + 124, trackW = n > kVisible ? 380.f : -24.f;
    if (n > kVisible) {
        softR({tx, by + 10, trackW, 4}, vhui::kTrack, 2);
        const float thumb = std::max(24.f, trackW * static_cast<float>(kVisible) / n);
        softR({tx + (trackW - thumb) * static_cast<float>(g_sel) / (n - 1), by + 10, thumb, 4}, vhui::kMint, 2);
    }
    vhlang::Shown words = vhlang::shown("Drawn symbols: the game gives no pictures of its parts.");
    if (const Entry* own = entryAt(g, g_sel); t.tab == T_FINISH && own && !finishColours(own->item).empty()) words = vhlang::shown("The colours are the game's own for this finish.");
    else if (const Entry* e = entryAt(g, g_sel); t.tab == T_FINISH && e && swatchOf(e->name)) words = vhlang::shown("The swatch is drawn from the finish's name; its real colour is not readable.");
    uint32_t tone = vhui::kDimText;
    if (const Entry* e = entryAt(g, g_sel); e && g_way == GAME) {
        if (const std::string need = missing(*e); !need.empty() && e->item != g.on)
            words = {std::string(vhlang::tr("By the catalogue it sits on a part the gun does not have now")) + ": " + vhlang::tr(need)}, tone = vhui::kAmber;
        else if (!inFull && (e->handling || e->accuracy || e->range)) {
            words = {std::string(vhlang::tr("Changes by the game's catalogue")) + ": " + gunWord("Handling").text + " " + signedNo(e->handling) + ",  " + gunWord("Accuracy").text +
                     " " + signedNo(e->accuracy) + ",  " + gunWord("Range").text + " " + signedNo(e->range)};
            tone = vhui::kSoft;
        }
    }
    TC(words, tx + trackW + 24, by, 24, 12.5f, tone);
    if (n > kVisible) TC("PGUP / PGDN: ten on", p.x + p.w - 18, by, 24, 12.5f, vhui::kDimText, 2);
}
void drawEmpty(bool live) {
    using namespace vhhub;
    const Rect c{560, 116, 800, 440};
    softR(c, solid(vhui::kCard), 12);
    softFrame(c, vhui::kLine, 12);
    drawShape({c.x + 150, c.y + 54, 500, 140}, vhui::kTrack | 0xFF, vhui::kCard | 0xFF);
    TC("No weapon in your hands", c.x + c.w / 2, c.y + 232, 34, 26, vhui::kText, 1);
    TC("Draw a weapon with the game's weapon wheel. The workshop follows within a second.", c.x + c.w / 2, c.y + 276, 24, 14.5f, vhui::kSoft, 1);
    TC("Nothing in your inventory is touched until you fit a part.", c.x + c.w / 2, c.y + 302, 22, 13, vhui::kMuted, 1);
    const std::string s = "GIVE ME A WEAPON";
    const float w = tw(s, 13, true) + 48;
    const Rect b{c.x + c.w / 2 - w / 2, c.y + 352, w, 44};
    vhui::button(b, s, vhui::kPrimary, 13.5f);
    hitP(b, H_WEAPONS);
    (void)live;
    // The shelf: what comes next, and the builds that wait.
    const Rect p{16, kShelfY, vhui::kRefW - 32, kShelfB - kShelfY};
    softR(p, solid(vhui::kCard), 10);
    softFrame(p, vhui::kLine, 10);
    const char* const head[3] = {"Take a weapon", "Pick a slot", "Fit a part"};
    const char* const text[3] = {"The one in your hands is the one on the bench. Rifles, pistols, shotguns, SMGs and some blades have slots.",
                                 "Muzzle, barrel, sights, optic, magazine, grip, stock and up to 15 finish slots are the tabs of this shelf.",
                                 "NUM 5 or a click fits it. Every change is listed with its undo, and three builds a weapon can be saved."};
    const int symbol[3] = {T_BARREL, T_OPTIC, T_MAG};
    const float cw = (p.w - 5 * 18) / 4;
    for (int i = 0; i < 3; ++i) {
        const Rect r{p.x + 18 + i * (cw + 18), p.y + 24, cw, p.h - 48};
        softR(r, solid(vhui::kCardAlt), 10);
        const Rect img{r.x + 12, r.y + 12, r.w - 24, 156};
        softR(img, 0x0E1723FF, 8);
        drawSymbol(symbol[i], nullptr, {img.x + img.w / 2 - 110, img.y, 220, img.h}, 0x6C8090FF);
        softR({r.x + 20, r.y + 186, 32, 32}, alpha(vhui::kMint, 0x38), 16);
        TC(std::to_string(i + 1), r.x + 36, r.y + 186, 32, 15, vhui::kMint, 1);
        TC(head[i], r.x + 64, r.y + 186, 32, 19, vhui::kText);
        const auto lines = wrapTo(text[i], 13.5f, cw - 40, 4);
        for (size_t l = 0; l < lines.size(); ++l) T(lines[l], r.x + 20, r.y + 232 + l * 22.f, 13.5f, vhui::kSoft);
    }
    const Rect r{p.x + 18 + 3 * (cw + 18), p.y + 24, cw, p.h - 48};
    softFrame(r, vhui::kLine, 10);
    vhui::kicker("Your saved builds", r.x + 20, r.y + 22, vhui::kMuted);
    std::vector<std::pair<uint32_t, std::string>> list;
    for (const Build& x : g_builds) {
        const auto it = std::find_if(list.begin(), list.end(), [&](const auto& e) { return e.first == x.weapon; });
        if (it == list.end()) list.push_back({x.weapon, vhlang::tr(x.name)});
        else it->second += ", " + vhlang::tr(x.name);
    }
    if (list.empty()) {
        const char* const why = g_buildsFile.unread() ? "Not to be read just now: another program holds VINCO_WeaponBuilds.ini." : "None yet. They are kept per weapon in VINCO_WeaponBuilds.ini beside the menu.";
        const auto lines = wrapTo(why, 13.5f, cw - 40, 4);
        for (size_t l = 0; l < lines.size(); ++l) T(lines[l], r.x + 20, r.y + 50 + l * 21.f, 13.5f, vhui::kSoft);
    }
    for (size_t i = 0; i < list.size() && i < 5; ++i) {
        T(vhui::cutTo(vhgs::weaponTitle(list[i].first), 14.5f, cw - 40), r.x + 20, r.y + 50 + i * 48.f, 14.5f, vhui::kText);
        T(vhui::cutTo(list[i].second, 12.5f, cw - 40), r.x + 20, r.y + 70 + i * 48.f, 12.5f, vhui::kMuted);
    }
    if (list.size() > 5) T("+" + std::to_string(list.size() - 5) + " more weapons", r.x + 20, r.y + 50 + 5 * 48.f, 12.5f, vhui::kMuted);
}
void drawAsk() {
    using namespace vhhub;
    const Rect c{590, 414, 740, 148};
    softR(c, solid(vhui::kCard), 10);
    softFrame(c, vhui::kAmber, 10);
    softR({c.x + 14, c.y + 16, 4, c.h - 32}, vhui::kAmber, 2);
    T("Parts change the gun in your save", c.x + 32, c.y + 18, 18, vhui::kText);
    const auto lines = wrapTo("They stay with the gun and can be undone here at any time. Back up the save first. This is asked once per session.", 13, c.w - 64, 2);
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], c.x + 32, c.y + 46 + i * 18.f, 13, vhui::kSoft);
    const Rect a{c.x + 32, c.y + 96, 190, 36}, b{c.x + 232, c.y + 96, 150, 36};
    vhui::button(a, "GO ON  (NUM 5)", vhui::kPrimary, 13);
    vhui::button(b, "NOT NOW", vhui::kQuiet, 13);
    hitP(c, 0);
    hitP(a, H_YES);
    hitP(b, H_NO);
}
void draw() {
    using namespace vhhub;
    const bool live = g_view == LIVE;
    if (live && g_thumbPages.Resident()) g_thumbPages.ReleaseAll();  // no picture on the stage
    if (!live) vhui::ground();
    else {  // the stage stays open: bands above, below and beside the shelf are opaque
        R(0, kShelfY - 12, vhui::kRefW, vhui::kRefH - kShelfY + 12, vhui::kBack);
        R(0, 0, vhui::kRefW, kBar, vhui::kBack);
    }
    hitP({0, 0, vhui::kRefW, vhui::kRefH}, 0);  // nothing under the studio takes a click
    if (g_weapon) {
        drawStage(live);
        drawLeft();
        drawRight();
        drawShelf();
        if (!g_ask.empty()) drawAsk();
    } else {
        if (live) vinco::draw::fill({0.f, fy(kBar), 1.f, fy(kShelfY - 12 - kBar)}, 0x00000006);
        drawEmpty(live);
    }
    drawTop();
    // Keys.
    R(0, kBottomY, vhui::kRefW, vhui::kRefH - kBottomY, solid(vhui::kTop));
    R(0, kBottomY, vhui::kRefW, 1, vhui::kLine);
    const float cy = kBottomY + (vhui::kRefH - kBottomY) / 2;
    float x = 24;
    if (g_weapon && shelf().empty()) {
        x = key(x, cy, "NUM 5", "Take another weapon");
        if (g_labsEnabled) x = key(x, cy, "NUM *", "Way");
    } else if (g_weapon) {
        const auto& s = shelf();
        const bool several = g_way == ANY || (!s.empty() && s[static_cast<size_t>(std::clamp(g_tab, 0, static_cast<int>(s.size()) - 1))].groups.size() > 1);
        x = key(x, cy, "NUM 7/9", "Slot");
        if (several) x = key(x, cy, "NUM 8/2", g_way == ANY ? "Source" : "List");
        x = key(x, cy, "NUM 4/6", "Part");
        x = key(x, cy, "NUM 5", "Fit");
        x = key(x, cy, "NUM -", "Take off");
        x = key(x, cy, "NUM 0", "Hold: as before");
        x = key(x, cy, "1 - 3", "Saved build");
        if (g_camOn) x = key(x, cy, "NUM .", "Camera");
        if (g_camOn || (g_view == MODEL && vs3d::canTurn())) x = key(x, cy, "ARROWS  Z / X", "Turn");
        if (g_labsEnabled) x = key(x, cy, "NUM *", "Way");
    }
    else x = key(x, cy, "NUM 5", "Give me a weapon");
    x = key(x, cy, "ESC", "Back");
    const float fw = 34 + 8 + tw("Menu", 13);
    key(vhui::kRefW - 24 - fw, cy, "F4", "Menu");
    const float room = vhui::kRefW - 24 - fw - 24 - x;
    const bool hint = g_status == kHint;  // the opening hint only where it fits whole
    if (room > 120 && g_weapon && (!hint || tw(kHint, 13) <= room)) TC(vhui::cutTo(g_status, 13, room), vhui::kRefW - 24 - fw - 20, cy - 14, 28, 13, busy() ? vhui::kAmber : vhui::kMuted, 2);
}

// ---------------------------------------------------------------------------------------------------- input
void setView(int v) {
    g_viewPicked = true;
    // The weapon camera takes over from where the model was looked at, and the model from the camera: 3D counts from the right side, the camera from the muzzle.
    if (v == LIVE && g_view == MODEL && g_orbit3d.movedAt)
        g_camView = V_FREE, g_turn.yaw = g_orbit3d.yaw - 90.f, g_turn.elevation = std::clamp(g_orbit3d.elevation, -60.f, 80.f), g_turn.zoom = g_orbit3d.zoom / 1.45f;
    if (v == MODEL && g_view == LIVE && g_camOn)
        g_orbit3d.yaw = poseNow().yaw + 90.f, g_orbit3d.elevation = poseNow().pitch, g_orbit3d.zoom = g_camView == V_FREE ? g_turn.zoom * 1.45f : 1.45f;
    g_view = v;
    if (!busy()) g_status = kHint;
    if (v == MODEL && !vs3d::canTurn()) g_status = vs3d::noModule();
}
void clickBuild(int place) {
    if (g_way == ANY) setWay(GAME);
    if (g_way == GAME) useBuild(place);
}
void click(int arg) {
    if (!g_open) return;
    arg -= kBase;
    if (arg == H_YES) return askYes();
    if (arg == H_NO) { g_ask.clear(); g_status = "Nothing was changed."; return; }
    if (arg <= 0) return;
    if (arg != H_CLOSE && !g_ask.empty()) return;  // the question first
    if (arg == H_CLOSE) return close();
    if (arg == H_PICTURES) return setView(PICTURES);
    if (arg == H_3D) return setView(MODEL);
    if (arg == H_LIVE) return setView(LIVE);
    if (arg == H_UNDO) return undoAll();
    if (arg == H_GAME) return setWay(GAME);
    if (arg == H_ANY) return setWay(ANY);
    if (arg == H_FIT) return fitTile(g_sel);
    if (arg == H_OFF) return takeOff();
    if (arg == H_WEAPONS) { close(); return selectMenuPage(INV_WEAPONS_P); }
    if (arg >= H_TILE) {
        if (arg - H_TILE == g_sel) return fitTile(g_sel);  // the first click picks, the second fits
        g_sel = arg - H_TILE;
        g_nextMarks = 0;
        return;
    }
    if (arg >= H_TAB) return setTab(arg - H_TAB);
    if (arg >= H_GROUP) {
        if (g_way == GAME) return setGroup(arg - H_GROUP);
        const bool every = arg - H_GROUP == 1;
        if (every != g_everyWeapon) g_everyWeapon = every, buildAny(), setTab(g_tab);
        return;
    }
    if (arg >= H_UNDO1) return undoOne(arg - H_UNDO1);
    if (arg >= H_DROP) return dropBuild(arg - H_DROP);
    if (arg >= H_NAME) return renameBuild(arg - H_NAME);
    if (arg >= H_BUILD) return clickBuild(arg - H_BUILD);
    if (arg >= H_CAM && arg < H_CAM + kViews) setCamView(arg - H_CAM);
}
void input() {
    const ULONGLONG now = GetTickCount64();
    const int wheel = overlayTakeMouseWheel();
    for (Act k : {actSearch, actPin}) take(k);
    // NUM 0: a short press goes back, held it shows what was fitted before. ESC always goes back.
    const bool num0 = keyDownRaw(VK_NUMPAD0) || keyDownRaw(VK_INSERT);
    if (num0 && !g_num0 && take(actBack)) g_num0 = true, g_num0At = now;
    if (g_num0) {
        take(actBack);
        if (num0) g_asBefore = now - g_num0At >= 250;
        else {
            const bool held = g_asBefore;
            g_num0 = g_asBefore = false;
            if (!held) {
                if (!g_ask.empty()) return click(kBase + H_NO);
                return close();
            }
        }
    }
    if (!g_ask.empty()) {  // the one question about the save
        for (Act k : {actGroupBefore, actGroupAfter, actLauncher, actNextPart, actRowKey, actPageAfter, actPageBefore, actLeft, actRight, actUp, actDown}) take(k);
        if (take(actChoose)) askYes();
        else if (take(actBack)) click(kBase + H_NO);
        return;
    }
    for (int i = 0; i < 3; ++i) {  // 1 - 3 above the letters: the builds (read raw; NUM 2 is the menu's "down")
        const bool down = keyDownRaw('1' + i);
        if (down && !g_numWas[i] && g_weapon) clickBuild(i + 1);
        g_numWas[i] = down;
    }
    if (!g_weapon) {
        for (Act k : {actGroupBefore, actGroupAfter, actLauncher, actNextPart, actRowKey, actPageAfter, actPageBefore, actLeft, actRight, actUp, actDown}) take(k);
        if (take(actChoose)) click(kBase + H_WEAPONS);
        return;
    }
    if (take(actPageAfter)) setTab(g_tab + 1);
    if (take(actPageBefore)) setTab(g_tab - 1);
    if (take(actLauncher)) setWay(g_way == GAME ? ANY : GAME);
    if (take(actRowKey)) takeOff();
    if (take(actNextPart)) {
        if (g_view != LIVE) setView(LIVE);
        else if (g_camOn) setCamView((g_camView + 1) % kViews);
    }
    // The arrow keys turn the weapon camera or the 3D model; they are the list's second keys only without them.
    const bool model = g_view == MODEL && vs3d::canTurn();
    const bool turning = g_camOn || model;
    const bool arrows = turning && (keyDownRaw(VK_LEFT) || keyDownRaw(VK_RIGHT) || keyDownRaw(VK_UP) || keyDownRaw(VK_DOWN));
    int group_ = (take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0), move = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0);
    if (arrows) group_ = move = 0;
    move += ((take(actGroupAfter) ? 1 : 0) - (take(actGroupBefore) ? 1 : 0)) * kVisible;
    if (group_ && g_way == GAME) setGroup(g_group + group_);
    if (group_ && g_way == ANY && ownList()) click(kBase + H_GROUP + (g_everyWeapon ? 0 : 1));
    bool zoomed = false;
    const vhhub::Rect stage{370, 84, 1180, 480};
    if (model) {
        zoomed = vs3d::orbitInput(g_orbit3d, stage, wheel);
        vs3d::orbitKeys(g_orbit3d);
    } else if (g_camOn) {
        vs3d::Orbit was = g_turn;
        if (g_camView != V_FREE) {
            const Pose p = poseNow();
            was.yaw = g_turn.yaw = p.yaw, was.elevation = g_turn.elevation = p.pitch, was.zoom = g_turn.zoom = 1.f;
        }
        zoomed = vs3d::orbitInput(g_turn, stage, wheel);
        vs3d::orbitKeys(g_turn);
        if (keyDownRaw(VK_UP)) g_turn.elevation = std::min(g_turn.elevation + 3.f, 80.f);
        if (keyDownRaw(VK_DOWN)) g_turn.elevation = std::max(g_turn.elevation - 3.f, -60.f);
        if (g_turn.yaw != was.yaw || g_turn.elevation != was.elevation || g_turn.zoom != was.zoom) g_camView = V_FREE;
    }
    if (wheel && !zoomed) move += wheel > 0 ? -1 : 1;
    if (const Group* g = group(); g && move) {
        const int to = std::clamp(g_sel + move, 0, std::max(0, tiles(*g) - 1));
        if (to != g_sel) g_sel = to, g_nextMarks = 0;
    }
    if (take(actChoose)) shelf().empty() ? click(kBase + H_WEAPONS) : fitTile(g_sel);
}
}  // namespace wpstudio
