// Lua mods for ViceMenu (docs/lua-api.md): each scripts\<mod>\main.lua beside ViceMenu.asi runs in its own Lua 5.4
// state with a sandbox (no os.execute, io, package, debug; files only in the mod's own folder). A mod that fails is
// turned off alone, with its file and line in ViceHook.log.
//
// The host knows nothing of the game: the game side (ViceMenu, or the stand-in in tests/luatest.cpp) is a Game.
// Script thread only.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../sdk/inc/types.h"

struct lua_State;

namespace lh {

enum ModelKind { VEHICLE, PED, OBJECT };

// VINCO 2026-12-20: a point of the player's GPS route ahead (vh.gps_route): x, y, z on the ground, the road's heading
// there (degrees as the game counts them: 0 north, growing to the left), metres from the player along the route, and
// whether the route turns there (KIND as the navigation widget's turn symbols, -1 none).
struct RoutePoint { float x = 0, y = 0, z = 0, heading = 0, dist = 0; int turn = -1; };
// VINCO 2026-12-20: a 3D arrow lying on the road (vh.draw_arrow3d), drawn by the menu as a solid body in perspective.
// heading/pitch in degrees as the game counts them; size 1 = about 3 m long; style 0 chevron, 1 arrow; hover: raised
// and tilted towards the camera; light: the game's own light on the road under it.
// height: the body's thickness (1 = the standard); lead: frames the camera is run ahead against overlay latency (0-2)
struct Arrow3d { float x = 0, y = 0, z = 0, heading = 0, pitch = 0, size = 1, opacity = 1, height = 1; bool turn = false, hover = false, light = false; int style = 0, lead = 0, color = 0; };  // color: 0 mint, 1 blue, 2 amber, 3 pink, 4 white (0.8.4)

struct Game {
    virtual ~Game() = default;
    // Calls native ID with CELLS; the first 4 result cells go to RET. False, with WHY, when the game hasn't it.
    virtual bool native(uint64_t id, const uint64_t* cells, int n, uint64_t* ret, std::string* why) = 0;
    virtual void notify(const std::string& text) = 0;
    virtual void log(const std::string& text) = 0;
    virtual bool spawn(ModelKind kind, uint64_t model, Vector3 at, float heading, Entity* out) = 0;
    virtual bool modelInfo(uint64_t key, std::string* name, ModelKind* kind) = 0;
    virtual bool findModel(const std::string& name, uint64_t* key, ModelKind* kind) = 0;
    // The vehicle's part ids. FULL: every part it has, read from the game; else only those set through ViceMenu.
    virtual std::vector<uint32_t> parts(Entity vehicle, bool* full) = 0;
    virtual bool addPart(Entity vehicle, uint32_t id) = 0;
    virtual bool removePart(Entity vehicle, uint32_t id) = 0;
    virtual uint64_t session() = 0;  // the same for one run of the game, across mod reloads
    virtual uint64_t ticks() = 0;    // milliseconds
    virtual uint32_t version() = 0;  // ViceHook's, 0xMMmmpp
    // VINCO (ViceHook 0.12-0.16's Lua API, MIT): map markers and weapons. A stand-in game may leave them out.
    // markerAdd: the game's marker id, 0 when it made none; FOLLOW valid: the marker follows that entity.
    virtual int markerAdd(Vector3 /*pos*/, uint32_t /*style*/, Entity /*follow*/) { return 0; }
    virtual bool markerMove(int /*id*/, Vector3 /*pos*/) { return false; }
    virtual bool markerRemove(int /*id*/) { return false; }
    virtual bool markerName(int /*id*/, uint32_t /*label*/) { return false; }
    // Since 2026-12-19, as ViceHook 0.18.0's: a marker's icon (sprite hash), colour (blip modifier, 0 = the style's own)
    // and size (above 0, up to 10).
    virtual bool markerSprite(int /*id*/, uint32_t /*sprite*/) { return false; }
    // Since 2026-12-19: the game's hint box (title, body), a tip (kind 4) or a toast (kind 11), as ViceHook 0.14+'s
    // vh.hud; and a guide played step by step in the hint box. 0 / false: shown as a notification instead, or not at all.
    virtual int hudHint(const std::string& /*title*/, const std::string& /*body*/, float /*seconds*/) { return 0; }
    virtual int hudNotice(int /*kind*/, const std::string& /*text*/, float /*seconds*/) { return 0; }
    virtual void hudClear(int /*id*/) {}
    virtual bool guide(const std::string& /*title*/, const std::vector<std::string>& /*steps*/) { return false; }
    virtual bool markerColour(int /*id*/, uint32_t /*modifier*/) { return false; }
    virtual bool markerScale(int /*id*/, float /*scale*/) { return false; }
    virtual bool giveWeapon(Entity /*ped*/, uint32_t /*weapon*/) { return false; }
    // VINCO 0.4.2: the wallet (the game's own inventory pay-in, capped at its $20,000 wallet; -1 / false when not
    // possible, *why says why) and a darkened screen drawn by the menu (alpha 0..1, faded over ms, optional caption).
    virtual int64_t cash() { return -1; }
    virtual bool cashAdd(int64_t /*amount*/, std::string* why) { if (why) *why = "not available"; return false; }
    virtual bool cashTake(int64_t /*amount*/, std::string* why) { if (why) *why = "not available"; return false; }
    virtual void dim(float /*alpha*/, uint32_t /*ms*/, const std::string& /*caption*/) {}
    virtual bool keyDown(int /*vk*/) { return false; }  // vh.key_down (ViceHook 0.12): the key is held now
    virtual bool imperialUnits() { return false; }     // vh.units(): "imperial" when the menu shows mph and miles
    virtual bool speedometerCruise() { return false; }  // vh.speedometer_cruise(): the menu's speedometer has cruise keys on
    // VINCO 2026-12-20 (route arrows): the GPS route ahead, every STEP metres up to AHEAD; false without a route.
    virtual bool gpsRoute(float /*ahead*/, float /*step*/, std::vector<RoutePoint>* /*out*/) { return false; }
    // A world point on the screen (0..1 from the top left); false behind the camera or off the screen.
    virtual bool worldToScreen(Vector3 /*p*/, float* /*sx*/, float* /*sy*/) { return false; }
    // Shapes drawn by the menu for this frame (the list starts empty before every vh.on_frame round). ANGLE: degrees
    // clockwise from straight up on the screen; RGBA 0xRRGGBBAA.
    virtual void drawArrow(float /*x*/, float /*y*/, float /*size*/, float /*angle*/, float /*opacity*/) {}
    virtual void drawArrow3d(const Arrow3d& /*a*/) {}
    virtual void drawRect(float /*x*/, float /*y*/, float /*w*/, float /*h*/, uint32_t /*rgba*/) {}
    virtual void drawText(const std::string& /*text*/, float /*x*/, float /*y*/, float /*size*/, uint32_t /*rgba*/, int /*align*/) {}
    // VINCO 2026-12-20 (sandbox guns, threat arrows): what the player aims at now, or aimed at within WITHIN ms (a
    // person, vehicle or object; never the player); the living people around the player, nearest first (never the
    // player, the other story character or a player ped); a throw at VELOCITY (m/s) the way Shockwave does it (false
    // for the player, their car, the other character, bodyguards and people in vehicles).
    virtual bool aimedEntity(uint32_t /*within*/, Entity* /*out*/) { return false; }
    virtual bool nearbyPeople(float /*radius*/, int /*max*/, std::vector<Entity>* /*out*/) { return false; }
    virtual bool throwEntity(Entity /*e*/, Vector3 /*velocity*/) { return false; }
    virtual bool nearbyVehicles(float /*radius*/, int /*max*/, std::vector<Entity>* /*out*/) { return false; }
    // vh.row (2026-12-20): runs a row of a menu tab. mode 0 = toggle / run / next option, 1 = set to value (switch:
    // 0/1, choice: index from 0), 2 = only read. state: the switch (0/1) or the choice index after it; -1 for a button.
    virtual bool runRow(const std::string& /*tab*/, const std::string& /*row*/, int /*mode*/, int /*value*/, int* /*state*/,
                        std::string* why) { if (why) *why = "not available"; return false; }
};

struct Item {
    enum Kind { ACTION, TOGGLE, CHOICE, LINK, INFO, SECTION, SLIDER } kind = INFO;
    std::string label;
    int fn = -2;                  // a Lua function in the registry (LUA_NOREF: none)
    std::shared_ptr<bool> on;     // TOGGLE
    std::shared_ptr<int> value;   // CHOICE: 0-based here, 1-based in Lua
    std::vector<std::string> options;
    int page = -1;                // LINK: index into the mod's pages
    double low = 0, step = 1;     // SLIDER: value = low + *value * step; options hold the shown texts
    double number() const { return low + (value ? *value : 0) * step; }
};

struct Page {
    std::string title;
    std::vector<Item> items;
    int menu = -1;  // the menu's index for it: the menu keeps this
};

struct Mod {
    std::string folder, name, version, author, minVersion;
    std::wstring dir;
    lua_State* L = nullptr;
    bool on = false;
    std::string error;  // why it is off
    std::vector<Page> pages;
    std::vector<int> frameFns;
    std::vector<std::pair<int, int>> keys;  // virtual-key code, function
    size_t mem = 0;
    int64_t budget = 0;
    class Host* host = nullptr;
    // VINCO: timers, events, storage and markers of ViceHook 0.12-0.16's Lua API (MIT).
    struct Timer { int id; uint64_t due, every; int fn; };  // vh.after (every 0), vh.every
    std::vector<Timer> timers;
    int nextTimer = 1;
    struct Wait { lua_State* co; int ref; uint64_t due; };   // a coroutine of the host in vh.wait
    std::vector<Wait> waits;
    std::vector<lua_State*> threads;  // the host's coroutines, running or waiting: vh.wait works in them
    struct EventSub { int id; std::string name; int fn; };  // vh.on ("*": every event)
    std::vector<EventSub> eventSubs;
    int store = -2;            // vh.store: its table in the registry, read from store.json on first use
    std::vector<int> markers;  // the game's ids of this mod's map markers
    // VINCO: switched off on the Lua mods page, or a built-in mod (manifest "default = off") not switched on yet.
    bool switchedOff = false, offByDefault = false;
    // VINCO 0.8.5 (ROADMAP.md P1 Lua): the manifest's "permissions = natives, spawn, cash, files". Without the line a
    // mod may use everything, as before (logged once); with it, only what it lists - other calls fail with a clear error.
    bool permsDeclared = false;
    std::vector<std::string> perms;
    uint64_t stamp = 0;               // main.lua and manifest.ini, last written: live reload
    std::vector<std::string> logTail; // its last vh.log lines and errors, for the script manager (20 at most)
    void note(const std::string& line) {
        logTail.push_back(line);
        if (logTail.size() > 20) logTail.erase(logTail.begin());
    }
    bool may(const std::string& perm) const {
        return !permsDeclared || std::find(perms.begin(), perms.end(), perm) != perms.end();
    }
};
// The permissions a manifest can ask for, and the vh functions each one opens (docs/lua-api.md, "Permissions").
struct Permission { const char* name; const char* what; const char* const* functions; };
const std::vector<Permission>& permissions();
// main.lua and manifest.ini of a mod folder, last written (0: not there). No memory scans: two file attribute reads.
uint64_t fileStamp(const std::wstring& dir);

class Host {
public:
    explicit Host(Game& game) : game_(game) {}
    ~Host();
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    // Loads every scripts\<mod>\main.lua under DIR, after closing the mods loaded before. Returns how many run.
    int loadAll(const std::wstring& dir);
    // VINCO: the player's choice per mod folder (true on, false off). A mod without one runs unless its manifest says
    // "default = off". Takes effect at the next loadAll.
    void setChoices(std::map<std::string, bool> choices) { choices_ = std::move(choices); }
    const std::map<std::string, bool>& choices() const { return choices_; }
    // VINCO: switches one mod on (loads it fresh) or off (closes it, its markers go) at once, and keeps the choice.
    // Not from inside a Lua callback. Returns whether it runs now.
    bool setOn(size_t index, bool on);
    // VINCO 0.8.5: the mods whose main.lua or manifest.ini changed since they were loaded (live reload). Switched-off
    // mods are skipped. Call about once a second at most.
    std::vector<size_t> changed();
    // VINCO: an event for the mods' vh.on (JSON value), handed out at the next frame().
    void event(const std::string& name, const std::string& json);
    bool wantsEvent(const std::string& name) const;
    void frame();                         // every vh.on_frame function
    bool bound(int vk) const;             // a mod has a hotkey on VK
    bool hotkey(int vk);                  // runs them; false when none
    // A menu item was used: ACTION ran, TOGGLE flipped, CHOICE moved. GEN is generation() when the menu was built.
    void select(uint32_t gen, size_t mod, size_t page, size_t item);
    void answer(const std::string& text); // the reply to vh.ask_text
    void cancelAsk();

    std::vector<std::unique_ptr<Mod>>& mods() { return mods_; }
    Game& game() { return game_; }
    uint32_t generation() const { return gen_; }
    bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }
    // page:open() and vh.back(): taken once by the menu. Open: mod and page index, -1 none.
    bool takeOpen(size_t* mod, size_t* page);
    bool takeBack() { bool b = back_; back_ = false; return b; }
    // vh.ask_text: the menu shows its name page when this is set.
    bool takeAsk(std::string* title, std::string* start);

    // For the Lua functions (luahost.cpp).
    bool run(Mod& m, int nargs);  // calls the function under its NARGS arguments; turns the mod off when it fails
    void markDirty() { dirty_ = true; }
    void requestOpen(Mod& m, size_t page);
    void requestBack() { back_ = true; }
    void requestAsk(Mod& m, const std::string& title, const std::string& start, int fn);

private:
    void close(bool live = true);  // LIVE: on the script thread, so the game's markers can be removed
    void dropMarkers(Mod& m);
    void start(Mod& m, int fn);                     // runs a timer's function as a coroutine (vh.wait)
    void resume(Mod& m, lua_State* co, int ref);
    void fail(Mod& m, const std::string& why);
    bool load(Mod& m);

    Game& game_;
    std::vector<std::unique_ptr<Mod>> mods_;
    uint32_t gen_ = 0;
    bool dirty_ = false, back_ = false;
    long openMod_ = -1, openPage_ = -1;
    long askMod_ = -1;
    int askFn_ = -2;
    bool askNew_ = false;
    std::string askTitle_, askStart_;
    std::map<std::string, bool> choices_;
    std::vector<std::pair<std::string, std::string>> eventQueue_;
};

// "0.9.0" -> 0x000900; 0 when it isn't a version.
uint32_t parseVersion(const std::string& s);

}  // namespace lh
