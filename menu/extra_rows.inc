// Rows from the comparison with other menus (2026-12-21): teleport to where you look, blinkers, grip, water and wet
// roads, tyre sets and stance, clothes and weapons as sets, a vehicle by its name or key. Included by menu.cpp after the
// uniforms and ports. Each works at once and is undone by its own row.
namespace vhx {
#include "wheel_steps.inc"

// ---- Teleport to where you look: the ray of the impact effects (aimHit), a step back from walls, onto the ground.
void teleportLook() {
    const Entity e = mover();
    if (!e.valid()) return;
    learnRotationUnits();
    Vector3 at{};
    Entity hit;
    if (!aimHit(&at, &hit)) return notify("Teleport: nothing solid where you look (up to 1,000 m)");
    const Vector3 cam = CAM::GET_GAMEPLAY_CAM_COORD(), mine = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    const float dx = at.x - cam.x, dy = at.y - cam.y, l = std::sqrt(dx * dx + dy * dy);
    const float away = distanceBetween(mine, at);
    if (away < 2.f) return notify("Teleport: look further away");
    const float back = std::min(l, myVehicle().valid() ? 2.5f : 0.8f);
    if (l > 0.1f) at.x -= dx / l * back, at.y -= dy / l * back;
    at.z += 1.0f;
    float z = 0.f;
    if (groundZ(at, &z) && std::fabs(z - at.z) < 4.f) at.z = z + 1.0f;  // a wall or a roof: the height you looked at
    teleport(e, at);
    char b[80];
    snprintf(b, sizeof(b), "Teleport: %.0f m, to where you looked", away);
    notify(b);
}

#include "hazards.inc"
// ---- Blinkers: 1 left, 2 right, 3 hazard lights. SET_VEHICLE_INDICATOR_LIGHTS(vehicle, left?, on) lights one side at a time. Held on the
// car they were set on; getting out keeps hazards on, as in a real car.
int g_blink = 0;
Vehicle g_blinkCar{};
void blinkers(int which) {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Blinkers: get into a vehicle first");
    const bool same = v == g_blinkCar && (which == 3 || g_blink == which);
    g_blink = (which == 3 ? hazardsOn(v) : same) ? 0 : which;
    g_blinkCar = v;
    if (std::string why; which == 3) {
        if (!hazards(v, g_blink == 3, "", &why)) return g_blink = 0, notify("Blinkers: " + why);
    } else {
        if (HazardCar* const h = hazardsOf(v)) hazardsOff(*h, g_blink);
        indicator(v, true, g_blink == 1), indicator(v, false, g_blink == 2);
    }
    static const char* const kSaid[] = {"off", "left", "right", "hazard lights"};
    notify(std::string("Blinkers: ") + kSaid[g_blink]);
}

// What auto-drive wants lit (vinco::autodrive::lamps): left or right while it turns, and the hazard lights for a moment when it has parked.
// What you have lit yourself on that car stays, and nothing is said, for nobody pressed a row.
vinco::autodrive::Lamps g_driveLit;
void driveLamps(bool out = false) {
    const vinco::autodrive::Lamps want = out ? vinco::autodrive::Lamps{} : vinco::autodrive::lamps();
    vinco::autodrive::Lamps& lit = g_driveLit;
    if (want.car == lit.car && want.turn == lit.turn && want.hazards == lit.hazards) return;
    const auto yours = [](const Vehicle& v) { return g_blink != 0 && g_blinkCar == v; };
    const auto there = [](const Vehicle& v) { return v.valid() && ENTITY::DOES_ENTITY_EXIST(v); };
    using vinco::autodrive::Turn;
    if (there(lit.car) && !yours(lit.car)) {
        if (HazardCar* const h = hazardsOf(lit.car); lit.hazards && h && h->run.isOn() && h->mod.empty()) hazardsOff(*h, 0);
        else if (lit.turn != Turn::none && !hazardsOn(lit.car)) indicator(lit.car, true, false), indicator(lit.car, false, false);
    }
    lit = {};
    if (!there(want.car)) return;
    lit = want;
    if (yours(want.car) || hazardsOn(want.car)) {
        lit.hazards = false;
        return;
    }
    if (std::string why; want.hazards) lit.hazards = hazards(want.car, true, "", &why);
    else if (want.turn != Turn::none) indicator(want.car, true, want.turn == Turn::left), indicator(want.car, false, want.turn == Turn::right);
}
const bool g_driveLitForget = vinco::forgetAtLoad([] { g_driveLit = {}; });

#include "sunset.inc"
#include "snow.inc"
#include "fire_modes.inc"
#include "pad_feel.inc"
#include "horn.inc"
#include "forward/K8.grip.inc"
#include "soft_drive.inc"
#include "model_drive.inc"

// ---- Water and roads. The three natives have no name in the native list.
int g_waves = 0, g_waterLevel = 0, g_wetRoads = 0;
const int kWaves[] = {-1, 0, 2, 4, 6, 8, 10, 12};
const float kWater[] = {0.f, -5.f, -2.f, 1.f, 2.f, 3.f, 5.f, 10.f, 20.f};
const float kWet[] = {-1.f, 0.f, 0.35f, 0.7f, 1.f};
void waves(int i) {
    const int level = kWaves[std::clamp(i, 0, 7)];
    vh::invoke<void>(0x077EC09603F21411ull, std::max(level, 0), level >= 0 ? TRUE : FALSE);  // OVERRIDE_OCEAN_BEAUFORT_SCALE
    logLine(("VINCO: ocean waves: " + (level < 0 ? std::string("the game's own") : "Beaufort " + std::to_string(level))).c_str());
}
void waterLevel(int i) {
    vh::invoke<void>(0x0E6AB09603F21411ull, kWater[std::clamp(i, 0, 8)]);  // SET_GLOBAL_WATER_HEIGHT_OFFSET
    char b[80];
    snprintf(b, sizeof(b), "VINCO: water level %+.0f m", kWater[std::clamp(i, 0, 8)]);
    logLine(b);
}
void wetRoads(int i) {
    if (i <= 0) vh::invoke<void>(0xA117AF47CF2C2E11ull);  // the weather decides again
    else vh::invoke<void>(0xA0A82DD5D52BBF6Eull, kWet[std::clamp(i, 0, 4)]);  // VINCO_SET_GROUND_WETNESS
    char b[80];
    snprintf(b, sizeof(b), "VINCO: wet roads: %.2f (-1 = the weather's own)", kWet[std::clamp(i, 0, 4)]);
    logLine(b);
}
void waterBack() {
    g_waves = g_waterLevel = g_wetRoads = 0;
    waves(0), waterLevel(0), wetRoads(0);
}

#include "forward/K8.stance.inc"
#include "stickers.inc"

// ---- Sets: what you wear and the weapons you own, five places, kept in VINCO_Sets.ini. Clothes go back on the way
// "Back to your own look" does it, weapons you do not own any more are given the game's way.
constexpr int kSets = 5;
using GearSet = vhgear::SavedSet;
vhgear::SavedSets g_sets(kSets);  // saved_sets.h: how they are read and written
int g_setPick = 0;
int g_setGoesOn = -1;  // that one is being put on
std::vector<uint32_t> g_setGive;
ULONGLONG g_setGiveAt = 0;
bool setsKeep() { return g_sets.write(menuFile(L"VINCO_Sets.ini")); }
bool setsWrite() {  // false: the player was told that it did not work
    if (setsKeep()) return true;
    notify("Sets: VINCO_Sets.ini could not be written");
    return false;
}
void setsRead() { g_sets.read(menuFile(L"VINCO_Sets.ini")); }
std::string setText(int i) {
    const GearSet& s = g_sets[i];
    if (!s.model) return "Set " + std::to_string(i + 1) + ": empty";
    return "Set " + std::to_string(i + 1) + ": " + std::to_string(s.clothes.size()) + " clothes, " + std::to_string(s.weapons.size()) + " weapons";
}
void setShow(int i) { setsRead(); notify(setText(std::clamp(i, 0, kSets - 1))); }
void setSave() {
    setsRead();
    const Ped p = me();
    if (!p.valid() || ENTITY::IS_ENTITY_DEAD(p)) return notify("Sets: no player character right now");
    GearSet s;
    s.model = ENTITY::GET_ENTITY_MODEL(p);
    if (const auto now = vinco::dresser::worn(p)) s.clothes = vinco::dresser::clothesOf(*now);
    if (vinco::salon::allowed())  // hair and tattoos: only while those pages of the wardrobe are open
        if (const auto hair = vinco::salon::now()) s.looks = *hair;
    for (const auto& w : vinco::arms::kWeapons)
        if (playerHasWeapon(p, w.item)) s.weapons.push_back(w.item);
    if (!g_sets.known()) return notify("Sets: VINCO_Sets.ini could not be written");  // the other sets in it are not known yet
    if (s.clothes.empty() && s.weapons.empty()) return notify("Sets: neither clothes nor weapons could be read");
    const int i = std::clamp(g_setPick, 0, kSets - 1);
    g_sets[i] = std::move(s);
    if (!setsWrite()) return;  // said already; the set can be worn until the game ends
    notify("Saved - " + setText(i) + (g_sets[i].clothes.empty() ? " (the clothes could not be read)" : ""));
}
void setWear() {
    setsRead();
    const int i = std::clamp(g_setPick, 0, kSets - 1);
    const GearSet& s = g_sets[i];
    if (!s.model) return notify(setText(i) + " - save one first");
    const bool same = s.model == static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(me()));
    g_setGive.clear();
    for (uint32_t w : s.weapons) if (!playerHasWeapon(me(), w)) g_setGive.push_back(w);
    // Hair and tattoos of the set are asked for first and wait by themselves until the clothes are on.
    if (same && !s.looks.empty() && vinco::salon::allowed()) tellAnswer(vinco::salon::wearAll(s.looks, "set " + std::to_string(i + 1), true));
    const bool clothes = same && !s.clothes.empty() && vhuni::wearSet(s.clothes, "set " + std::to_string(i + 1));
    if (clothes) g_setGoesOn = i;
    char b[160];
    snprintf(b, sizeof(b), "VINCO: set %d on: clothes %s, %zu of %zu weapons to give", i + 1, clothes ? "started" : same ? "not started" : "of the other character",
             g_setGive.size(), s.weapons.size());
    logLine(b);
    notify("Set " + std::to_string(i + 1) + (same ? "" : ": the clothes belong to the other character, only the weapons") +
           (g_setGive.empty() ? ": all its weapons are yours" : ": " + std::to_string(g_setGive.size()) + " weapon(s) coming"));
}

// ---- Food and drinks: six everyday items topped up to five each, through the item list's own give.
void topUpFood() {
    static const uint32_t kFood[] = {0xB34B51F9u, 0x9ACF60DCu, 0xF7680B7Au, 0x69BC5388u, 0x08C43C79u, 0x559C7B9Fu};
    std::vector<vinco::ledger::Wish> list;
    int unread = 0;
    for (uint32_t item : kFood) {
        const int have = vinco::ledger::count(item);  // -1: it cannot be read now. That is not "none"
        const auto* c = vhports::findItem(item);
        unread += have < 0;
        if (const int more = vhwallet::missingUpTo(have, 5); c && more > 0) list.push_back({item, more, c->name});
    }
    if (list.empty()) return notify(unread ? "Food and drinks: your inventory cannot be read right now" : "Food and drinks: you have at least five of each");
    tellAnswer(vinco::ledger::giveSoon(list, "Food and drinks"));  // one booking for all
}

// ---- A vehicle by its model name ("banshee") or its 64-bit key (0x...), for models the lists do not show.
void spawnTyped() {
    startTextEdit(DRIVING_P, "Spawn by name or key", [](std::string text) {
        while (!text.empty() && text.back() == ' ') text.pop_back();
        while (!text.empty() && text.front() == ' ') text.erase(text.begin());
        if (text.empty()) return;
        if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF: SETTINGS > Labs");
        uint64_t key = 0;
        if (text.size() == 18 && (text.rfind("0x", 0) == 0 || text.rfind("0X", 0) == 0)) {
            key = std::strtoull(text.c_str() + 2, nullptr, 16);
        } else {
            luaReadModels();
            const std::string want = lowerCopy(text);
            for (const auto& [name, model] : g_luaModelByName)
                if (model.second == lh::VEHICLE && lowerCopy(name) == want) { key = model.first; break; }
        }
        if (!key) return notify("Spawn: no vehicle called " + text + " (a key has 16 digits after 0x)");
        const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 5.f, 0.f));
        Vehicle v{};
        if (!spawnVehicle(key, at, ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid())
            return notify("Spawn: the game refused " + text + " (the log says why)");
        rememberSpawn(v, "vehicle", key);
        vhdown::setDown(v, "vehicle", key, ENTITY::GET_ENTITY_COORDS(me(), FALSE));
        notify("Spawned " + text);
    }, nullptr);
}

// The game's crime record of your character. The native has no name in the native list; it is taken
// to clear that record. What its yes/no means is not known, so both rows stay Lab.
void clearRecord() {
    vh::invoke<void>(0xDE5E897C76041647ull, me(), TRUE);
    logLine("VINCO: crime record: 0xDE5E897C76041647(player, TRUE) called");
    notify("Crime record: the game was asked to clear it");
}

void tick() {
    driveTick();
    stickersTick();
    tickGrip();
    hornTick();
    driveLamps();
    hazardsTick();
    sunsetTick();
    snowTick();
    fireTick();
    padTick();
    softTick();
    if (g_setGoesOn >= 0 && !vinco::dresser::busy()) {  // whose pieces they are was found out, or that the file names a wrong one: the next time it is quick
        if (g_sets.learned(std::exchange(g_setGoesOn, -1)) && !setsKeep()) logLine("VINCO: sets: VINCO_Sets.ini could not be written, whose pieces they are is kept until the game ends");
    }
    if (g_setGive.empty() || GetTickCount64() < g_setGiveAt) return;
    g_setGiveAt = GetTickCount64() + 250;
    giveWeaponSoon(me(), g_setGive.back());
    g_setGive.pop_back();
}
}  // namespace vhx
