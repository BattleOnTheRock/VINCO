// The Lua mods, seen from the menu (SPEC 5.9, 5.10). Each folder below mods\scripts that holds a main.lua is one; docs/lua-api.md
// is written for its author. How the host works inside is in menu/lua/inside.h and does not concern the menu.
//
// Everything here belongs to the script thread, and nothing here knows the game: what a mod wants of it goes through Game,
// which the menu implements and the tests replace.
#pragma once
#include "../sdk/vinco/values.h"  // Entity, Vector3
#include "phone_core.h"
#include "notes_core.h"
#include "doors_core.h"

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

struct lua_State;

namespace lh {

// ---- values that go to and fro ----------------------------------------------------------------------------------------

enum ModelKind { VEHICLE, PED, OBJECT };  // in Lua: "vehicle", "ped", "object"
struct Model {
    uint64_t key = 0;  // 0: there is no such model
    std::string name;
    ModelKind kind = VEHICLE;
};
struct FittedParts {
    std::vector<uint32_t> ids;
    bool complete = false;  // read from the game; false: only those that were set through the menu
};

// How a native came back; the numbers are the hook's (specs/hook-core 2.2).
enum class NativeEnd { done, wrongPlace, missing, cutOff, faulted, tooMany };
struct NativeAnswer {
    NativeEnd end = NativeEnd::done;
    uint32_t fault = 0;    // the exception, when it faulted
    uint64_t cell[4] = {};  // zeros unless it is done
};

// A point of the player's GPS route ahead (vh.gps_route): on the ground; the road's heading there in degrees as the game counts
// them (0 north, growing to the left); metres along the route; the turn symbol there, -1 none.
struct RoutePoint { float x = 0, y = 0, z = 0, heading = 0, dist = 0; int turn = -1; };
// vh.draw_arrow3d. Degrees as above; size 1 is about 3 m long; style 0 chevron, 1 arrow; color 0 mint, 1 blue, 2 amber, 3 pink,
// 4 white; lead: frames the camera is run ahead against the delay of the overlay, 0 to 2.
struct Arrow3d {
    float x = 0, y = 0, z = 0, heading = 0, pitch = 0, size = 1, opacity = 1, height = 1;
    bool turn = false, hover = false, light = false;
    int style = 0, lead = 0, color = 0;
};

// ---- the game, as the mods need it ------------------------------------------------------------------------------------
// The functions without a body have to be there. The others say "not available" by themselves, so that a stand-in only writes
// what its test is about. Colours are 0xRRGGBBAA, places on the screen 0 to 1 from the top left, sizes in screen heights.
struct Game {
    virtual ~Game() = default;

    // time and versions
    virtual uint64_t ticks() = 0;         // milliseconds of the mods' clock: it stands while the world stands
    virtual bool paused() { return false; }
    virtual uint64_t runNumber() = 0;     // the same from the start of the game to its end, whatever is reloaded
    virtual uint32_t apiLevel() = 0;      // of the functions of vh, 0x000C00 (SPEC 6.2)
    virtual uint32_t vincoVersion() = 0;  // 0x010000 for 1.0.0

    // words
    virtual void log(const std::string& line) = 0;
    virtual void notify(const std::string& words) = 0;

    // natives, models, spawning
    virtual NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) = 0;
    virtual Entity create(uint64_t model, ModelKind kind, Vector3 at, float heading) = 0;  // empty: refused or not made
    virtual Model modelOf(uint64_t key) = 0;
    virtual Model modelNamed(const std::string& name) = 0;
    virtual FittedParts partsOn(Entity vehicle) = 0;
    virtual bool setPart(Entity vehicle, uint32_t id, bool on) = 0;
    virtual bool arm(Entity /*who*/, uint32_t /*weapon*/) { return false; }
    virtual bool release(Entity) { return false; }                    // not needed any more: goes once nobody sees it
    virtual bool throwEntity(Entity, Vector3 /*metres a second*/) { return false; }

    // what is there
    virtual bool storyPerson(Entity) { return false; }
    virtual int mission() { return -1; }                              // 1 in one, 0 in none, -1 unknown
    struct Outfit { int pieces = 0, known = 0; float warm = 0.f; bool jacket = false, mask = false; std::string uniform; };
    virtual bool outfit(Entity, Outfit*) { return false; }
    virtual bool wears(Entity, std::vector<uint32_t>*) { return false; }
    virtual bool aimTarget(uint32_t /*within ms*/, Entity*) { return false; }
    virtual bool nearbyPeople(float /*radius*/, int /*max*/, std::vector<Entity>*) { return false; }
    virtual bool nearbyVehicles(float /*radius*/, int /*max*/, std::vector<Entity>*) { return false; }
    virtual bool gpsRoute(float /*ahead*/, float /*step*/, std::vector<RoutePoint>*) { return false; }
    virtual bool doorsNear(Vector3, float /*radius*/, std::vector<vhdoors::Door>*) { return false; }
    virtual bool doorLock(uint64_t /*id*/, bool /*locked*/, std::string* why) { return no(why); }

    // money and things; amounts and counts below 0 take away
    virtual int64_t cash() { return -1; }                             // -1: not known now
    virtual int64_t bank() { return -1; }
    virtual bool cashAdd(int64_t, std::string* why) { return no(why); }
    virtual bool cashTake(int64_t, std::string* why) { return no(why); }
    virtual bool bankMove(int64_t, std::string* why) { return no(why); }
    virtual bool itemMove(uint32_t /*item*/, int /*count*/, std::string* why) { return no(why); }

    // what there is: one group of the game's goods (its key in menu/game/goods_groups.h) in our order, and our words for a kind of weather
    struct Good { uint32_t hash = 0; std::string name, kind; };       // kind: the heading it stands under in its group, often none
    virtual bool goods(const std::string& /*group*/, std::vector<Good>*, std::string* why) { return no(why); }  // why "reading": not yet
    virtual std::string weatherName(uint32_t) { return {}; }          // "": a kind we do not know

    // markers on the map: the game's number of one, 0 for none
    enum class Look { label, icon, colour };                          // each a hash; colour 0: as its style has it
    virtual int markerMake(Vector3, uint32_t /*style*/, Entity /*follow, or empty*/) { return 0; }
    virtual bool markerTo(int, Vector3) { return false; }             // one that followed somebody stands from now on
    virtual bool markerGone(int) { return false; }
    virtual bool markerLook(int, Look, uint32_t) { return false; }
    virtual bool markerSize(int, float) { return false; }

    // what is shown when (hud_scene.h). scene: one word, and in WAY how you move; null: a mod wants to hear of changes from now on.
    // drawer: PART (a mod's folder, or a part of a bundle) draws next; AS: its drawings are of this kind until the frame is over, false: no such word
    virtual std::string scene(std::string* /*way*/) { return {}; }
    virtual bool drawer(const char* /*part*/, const char* /*as, or null*/) { return true; }

    // shapes for this frame; the menu clears them before each round of frame functions. Angles: degrees clockwise from up
    virtual bool worldToScreen(Vector3, float* /*x*/, float* /*y*/) { return false; }
    virtual void drawArrow(float /*x*/, float /*y*/, float /*size*/, float /*angle*/, float /*opacity*/) {}
    virtual void drawMark(float /*x*/, float /*y*/, float /*size*/, float /*angle*/, uint32_t /*rgba*/) {}
    virtual void drawArrow3d(const Arrow3d&) {}
    virtual bool drawIcon(const std::string& /*name*/, float /*x*/, float /*y*/, float /*size*/, uint32_t /*rgba*/, uint32_t /*plate*/) { return false; }
    virtual void drawRect(float /*x*/, float /*y*/, float /*w*/, float /*h*/, uint32_t /*rgba*/) {}
    virtual void drawText(const std::string&, float /*x*/, float /*y*/, float /*size*/, uint32_t /*rgba*/, int /*align*/) {}
    virtual void dim(float /*alpha*/, uint32_t /*ms*/, const std::string& /*caption*/) {}

    // the game's own hint box: a number, 0 when a notification was shown instead
    virtual int hudHint(const std::string& /*title*/, const std::string& /*body*/, float /*seconds*/) { return 0; }
    virtual int hudNotice(int /*kind: 4 tip, 11 toast*/, const std::string&, float /*seconds*/) { return 0; }
    virtual void hudClear(int) {}
    virtual bool guide(const std::string& /*folder of the mod: its keys*/, const std::string& /*title*/, const std::vector<std::string>& /*steps*/) { return false; }

    // panels (notes_core.h) and the phone (phone_core.h). Their functions are called from the menu's tick, never while Lua runs
    virtual bool note(const vhnote::Note&) { return false; }
    virtual void taskLine(const vhnote::TaskLine&) {}
    virtual void taskEnd(const std::string& /*key*/) {}
    virtual int ask(vhnote::Ask, Entity /*who asks, or empty*/) { return 0; }                                  // 0: not now
    virtual int prompt(vhnote::Prompt, const Vector3* /*at, or null*/, Entity /*on*/, float /*radius*/) { return 0; }
    virtual void panelClose(int) {}
    virtual std::string panelKey(int /*0 yes, 1 no, 2 use*/) { return {}; }
    virtual void playerActs(bool /*begin*/) {}                        // what a mod says until the end answers the player
    virtual bool phoneApp(vhphone::App) { return false; }             // false: the phone has no room
    virtual void phoneRemove(const std::string& /*key*/) {}
    virtual void phoneBadge(const std::string& /*key*/, int) {}
    virtual bool phoneOpen(const std::string& /*key*/, const std::string& /*path*/) { return false; }

    // the menu and the player's settings
    virtual bool openPage(const std::string& /*folder*/, size_t /*page*/) { return false; }
    virtual bool runRow(const std::string& /*tab*/, const std::string& /*row*/, int /*0 use, 1 set, 2 read*/, int /*value*/, int* /*state*/, std::string* why) { return no(why); }
    virtual bool widgetLook(const std::string&, int* /*size*/, int* /*opacity*/, int* /*design*/) { return false; }  // below 0: only read
    // is there a display of the menu for this value ("speed_limit")? 1 there is, and where; 0 there is none; -1 no such value.
    // tell: what the mod itself says about it, 1 or 0 (its belt is open), -1 nothing
    struct Place { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };
    virtual int shown(const std::string& /*value*/, int /*tell*/, Place*) { return -1; }
    virtual bool keyHeld(int /*code*/) { return false; }
    virtual bool imperialUnits() { return false; }
    virtual bool speedometerCruise() { return false; }

protected:
    static bool no(std::string* why) {
        if (why) *why = "not available";
        return false;
    }
};

// One look around, shared by everybody who asks: 250 ms old at most, as wide as the widest radius of the last 3 s, nearest first.
struct SharedScan {
    std::vector<std::pair<float, Entity>> list;
    uint64_t at = 0, wideAt = 0;
    float reach = 0.f, wide = 0.f;
    bool due(uint64_t now, float radius) {
        if (radius >= wide || now >= wideAt + 3000) wide = radius, wideAt = now;
        return !at || now >= at + 250 || radius > reach;
    }
    float start(uint64_t now, float radius) {
        list.clear();
        at = now;
        return reach = std::max(radius, wide);
    }
    void cut(float radius, int max, std::vector<Entity>* out) const {
        out->clear();
        for (const auto& f : list) {
            if (f.first > radius || out->size() >= static_cast<size_t>(std::max(0, max))) break;
            out->push_back(f.second);
        }
    }
};

// ---- a mod, as the menu shows it ----------------------------------------------------------------------------------------

// A Lua value the host keeps: a function, a page of the phone, the table of the store. Copies share it; the last one gives it back,
// also when the mod is closed already.
class Kept {
public:
    Kept() = default;
    static Kept take(lua_State* L);        // the value on top of the stack, taken off it; nil gives an empty one
    void push(lua_State* L) const;         // an empty one gives nil
    explicit operator bool() const { return slot_ != nullptr; }
    bool operator==(const Kept& o) const { return slot_ == o.slot_; }

private:
    struct Slot;
    std::shared_ptr<const Slot> slot_;
};

struct Item {
    enum Kind { ACTION, TOGGLE, CHOICE, LINK, INFO, SECTION, SLIDER, STATUS, KEY };  // menu/mod_index.h counts in this order
    Kind kind = INFO;
    std::string label, help;             // help: the text beside the row
    std::shared_ptr<bool> on;            // TOGGLE
    std::vector<std::string> options;    // CHOICE and SLIDER: the texts of the positions
    std::shared_ptr<int> value;          // CHOICE and SLIDER: the position, from 0
    double low = 0, step = 1;            // SLIDER: position 0, and from one to the next
    std::shared_ptr<std::string> text;   // STATUS: what it said last
    int page = -1;                       // LINK: the page of the same mod
    std::string id;                      // KEY: its name in the store and in guide.txt
    int vk = 0;                          // KEY: the key it has now, 0 none
    Kept fn, press;                      // what a use calls; KEY: fn hears of a new key, press is the key's function
    double number() const;               // SLIDER: the number of its position
};

struct ModPage {  // one that a mod has made. Its number in Mod::pages is its link: the menu remembers by it which one is on the screen
    std::string heading;
    std::vector<Item> rows;
};

struct Hotkey {
    int first = 0;  // the key's code; the field has this name because our tests and the menu read pairs
    Kept run;
};

struct ModState;  // menu/lua/inside.h

struct Mod {
    std::string name, folder, author, version, minVersion;  // minVersion: what min_vinco or min_vicehook asks for, with its name (old names on purpose)
    std::wstring dir;
    bool on = false;
    std::string error;                                 // what went wrong; empty when the player wants it off
    bool switchedOff = false, offByDefault = false;    // the player's choice or the manifest's; the manifest says "default = off"
    bool toldRuns = false;                             // it waited so long for a file that the host told the player, also that it runs now
    bool permsDeclared = false;                        // the manifest has a permissions line
    std::vector<std::string> perms;
    std::vector<ModPage> pages;
    std::vector<Hotkey> keys;
    std::vector<Entity> spawned;                       // the last 256 things it made
    std::vector<std::string> logTail;                  // its last 20 lines
    std::vector<uint64_t> faulted;                     // natives that faulted under it, each once
    size_t mem = 0;                                    // bytes it holds: its Lua state, the rows and titles of its pages
    uint64_t stamp = 0;                                // of its files when it was loaded
    std::unique_ptr<ModState> state;                   // null while it is off
    Mod();
    ~Mod();
};

// The groups a manifest can ask for, and the functions behind each (null at the end of a list).
struct Permission { const char* name; const char* what; std::vector<const char*> functions; };
const std::vector<Permission>& permissions();
uint64_t fileStamp(const std::wstring& dir);           // changes when a .lua file or manifest.ini of the mod does; 0: nothing there

// ---- the automatic tests of the mods ------------------------------------------------------------------------------------
// What the mod under test does, and a purse in place of the player's money and bag (menu/lua/testing.cpp, menu/release_mods.inc,
// docs/mod-tests.md). For every other mod it costs one comparison a call.
struct Tap {
    struct Call { int n = 0; std::string args; std::vector<double> nums; };
    struct Say { int verdict; std::string name, detail; };
    struct Line { uint64_t at; std::string kind, text; };
    bool on = false, busy = false, rehearsal = false;
    std::string folder, error, shot;                        // the mod; why the test broke off; the picture it waits for
    std::map<std::string, Call> calls, last;                // natives that change something: since the mark, and ever
    std::vector<std::pair<std::string, std::string>> sent;  // events since the mark
    std::vector<std::string> told;                          // notices since the mark
    std::vector<Say> said;                                  // verdicts, taken by the runner
    std::vector<Line> log;                                  // the value log, taken by the runner
    int64_t wallet = 0, bank = 0;
    std::map<uint32_t, int> bag;
    struct Panel { std::string kind, name, text; std::vector<vhnote::Option> options; uint32_t token; int id; };
    std::vector<Panel> panels;
    struct Task { std::string left, mid, right; float progress; bool warn; uint64_t at; };
    std::map<std::string, Task> tasks;                      // the lines at the top, by the name the mod gave them
    std::map<std::string, Kept> fakes;                      // native -> what the test answers in the game's place
    int lines = 0;                                          // since the mark, so that a mod cannot flood the log
    Entity click{};                                         // T.talk: the right click on somebody. clicked: 2 waits for the next
    int clicked = 0;                                        // frame, then 1 a mod took them or 0 nobody did
    uint64_t now = 0, frames = 0, costNs = 0, costNatives = 0, costFrames = 0;
    void begin(const std::string& mod);
    void line(const std::string& kind, const std::string& text) { if (lines++ < 400) log.push_back({now, kind, text}); }
    bool of(const Mod& m) const { return on && m.folder == folder; }
    bool move(int64_t& from, int64_t by, const char* what, std::string* why);
};

// ---- the host -----------------------------------------------------------------------------------------------------------

class Host {
public:
    Host& operator=(const Host&) = delete;
    Host(const Host&) = delete;
    explicit Host(Game& game);  // game must live longer
    ~Host();                    // says goodbye to every mod (SPEC 2.7)

    // the mods
    int loadAll(const std::wstring& dir);                              // closes all, then starts every scripts\<mod>; how many run
    void setChoices(std::map<std::string, bool> onByFolder);           // the player's switches; used when mods are loaded
    const std::map<std::string, bool>& choices() const;
    bool setOn(size_t mod, bool on);                                   // at once; while Lua runs, when this tick is over
    bool switchWaits(size_t mod) const;                                // nobody knows yet whether it will run: setOn while Lua ran, or
                                                                       // another program holds a file of it and frame() tries again
    std::vector<size_t> changed();                                     // running mods whose files are new; ask once a second at most
    std::vector<std::unique_ptr<Mod>>& mods();
    uint32_t generation() const;                                       // grows with every load: rows of an older one do nothing

    // one tick
    void event(const std::string& what, const std::string& valueJson); // told at the next frame()
    void frame(bool eventsOnly = false);                               // eventsOnly: the clock stands
    void flushStores(bool all);
    std::string costs();                                               // the dearest eight since the last call, "" for none
    struct Wishes {                                                    // what the mods want of the menu; asked once a tick
        bool rebuild = false, back = false;
        int openMod = -1, openPage = -1;                               // -1: no page
        bool ask = false;                                              // vh.ask_text
        std::string askTitle, askStart;
    };
    Wishes takeWishes();

    // the player did something
    bool hotkey(int vk);                                               // false: no running mod has it
    bool bound(int vk) const;
    void select(uint32_t gen, size_t mod, size_t page, size_t row);    // the row shows its new value already
    void refresh(uint32_t gen, size_t mod, size_t page);               // asks the status rows of a page that is on the screen
    std::string bindKey(uint32_t gen, size_t mod, size_t page, size_t row, int vk);  // "" or why not
    void answer(const std::string& typed);                             // for vh.ask_text
    void cancelAsk();
    bool talkTo(Entity who);                                           // true: a mod speaks with them
    uint32_t panelToken();                                             // a number for a question that is about to be shown
    void panelDone(uint32_t token, const std::string& option, const std::string& why);  // heard at the next frame()
    bool phoneFill(const std::string& key, const std::string& path, vhphone::Page& out);
    void phonePress(const std::string& key, int act, int dir);
    void watch(const std::string& event);                              // a guide waits for it
    bool watchHit() const;

    // the tests
    Tap tap;
    bool testStart(size_t mod, const std::string& source, const std::string& label, const std::string& test, const std::string& part, std::string* why);

    struct Inside;                                                     // menu/lua/inside.h
    Inside& inside() { return *in_; }

private:
    std::unique_ptr<Inside> in_;
};

}  // namespace lh
