// The Lua mods, seen from the menu (SPEC 5.9, 5.10). Each folder below mods\scripts that holds a main.lua is one; docs/lua-api.md
// is written for its author. How the host works inside is in menu/lua/inside.h and does not concern the menu.
//
// Everything here belongs to the script thread, and nothing here knows the game: what a mod wants of it goes through Game,
// which the menu implements and the tests replace.
#pragma once
#include "../sdk/vinco/values.h"  // Entity, Vector3
#include "film_core.h"
#include "phone_core.h"
#include "screens_core.h"
#include "notes_core.h"
#include "doors_core.h"
#include "places_core.h"
#include "mod_grants.h"
#include "mod_order.h"
#include "account_book.h"

#include <memory>
#include <set>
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
enum class NativeEnd { done, wrongPlace, missing, cutOff, faulted, tooMany, kept };  // kept: the player's save protection says no
struct NativeAnswer {
    NativeEnd end = NativeEnd::done;
    uint32_t fault = 0;    // the exception, when it faulted
    uint64_t cell[4] = {};  // zeros unless it is done
};

// A point of the player's GPS route ahead (vh.gps_route): on the ground; the road's heading there in degrees as the game counts
// them (0 north, growing to the left); metres along the route; the turn symbol there, -1 none.
// For arrows on the road (route_path.h): the same place on your side of the road, how steep it is there, metres to the next turn after it
// (-1 none), a number that stays with this point while the route ends where it ends, and whether that end is here.
struct RoutePoint {
    float x = 0, y = 0, z = 0, heading = 0, dist = 0;
    int turn = -1;
    float laneX = 0, laneY = 0, pitch = 0, toTurn = -1;
    int id = 0;
    bool goal = false;
};
// vh.draw_arrow3d. Degrees as above; size 1 is about 3 m long; style 0 chevron, 1 arrow, 2 the mark at the goal; color 0 mint, 1 blue, 2 amber, 3 pink,
// 4 white; lead: frames the camera is run ahead against the delay of the overlay, 0 to 2.
struct Arrow3d {
    float x = 0, y = 0, z = 0, heading = 0, pitch = 0, size = 1, opacity = 1, height = 1;
    bool turn = false, hover = false, light = false;
    int style = 0, lead = 0, color = 0;
    float glow = 1;  // with turn: how much of it, 0 to 1
};

// ---- the game, as the mods need it ------------------------------------------------------------------------------------
constexpr uint32_t kOwnMarker = 0xFFFFFFF1u;  // no style of the game's: "own", a place the player marked
// The functions without a body have to be there. The others say "not available" by themselves, so that a stand-in only writes
// what its test is about. Colours are 0xRRGGBBAA, places on the screen 0 to 1 from the top left, sizes in screen heights.
struct Game {
    virtual ~Game() = default;

    // time and versions
    virtual uint64_t ticks() = 0;         // milliseconds of the mods' clock: it stands while the world stands
    virtual bool paused() { return false; }
    virtual uint64_t waitedNs() { return 0; }  // nanoseconds the script has waited for the game inside of calls so far (create): not a mod's work
    virtual uint64_t runNumber() = 0;     // the same from the start of the game to its end, whatever is reloaded
    virtual uint32_t apiLevel() = 0;      // of the functions of vh, 0x000C00 (SPEC 6.2)
    virtual uint32_t vincoVersion() = 0;  // 0x010000 for 1.0.0

    // which save the mods' stores belong to now, as JSON (save_states.h); "": it is not clear yet
    virtual std::string saveState() { return R"({"matched":false,"older":false,"asked":false,"day":0,"from":"unknown","on":false})"; }

    // words
    virtual void log(const std::string& line) = 0;
    virtual void modFailed(const std::string& /*folder*/, const std::string& /*why*/) {}  // it ended with an error; why: Lua's words and the way of the calls
    virtual void enters(const std::string& /*folder*/) {}  // code of this mod runs from now on; only told while Host::holdBack holds somebody
    virtual void notify(const std::string& words) = 0;
    virtual void notifyFrom(const std::string& /*folder of the mod*/, const std::string& words) { notify(words); }  // vh.notify: the menu knows who says it

    // natives, models, spawning
    virtual NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) = 0;
    virtual Entity create(uint64_t model, ModelKind kind, Vector3 at, float heading) = 0;  // empty: refused or not made
    // A thing without waiting. askObject: a ticket, 0 when refused. askedObject: 1 under way, 2 there (*out), 3 no; a 2 or 3 is told once.
    virtual uint32_t askObject(uint64_t /*model*/, Vector3 /*at*/, std::string* why) { return *why = "off", 0; }
    virtual int askedObject(uint32_t /*ticket*/, Entity*) { return 3; }
    virtual void forgetObject(uint32_t /*ticket*/) {}  // nobody wants it any more: should it still come, it goes again
    virtual Model modelOf(uint64_t key) = 0;
    virtual Model modelNamed(const std::string& name) = 0;
    virtual FittedParts partsOn(Entity vehicle) = 0;
    virtual bool setPart(Entity vehicle, uint32_t id, bool on) = 0;
    virtual bool arm(Entity /*who*/, uint32_t /*weapon*/) { return false; }
    virtual bool release(Entity) { return false; }                    // not needed any more: goes once nobody sees it
    virtual void tidy() {}                                            // after a case of a test: what was released goes at once, seen or not
    virtual bool takeBack(Entity) { return false; }                   // released and still waiting: it stays after all
    // Somebody or something of the street that no mod made. adopt: the game does not tidy it away any more; "": done, else why not in a
    // word (gone, you, story, mission). giveBack: the game's own again as it was, and never removed by us; false: it is gone.
    // forgotten: its mod ended without letting it go, so the game's side also takes off what holds somebody in place.
    virtual std::string adopt(Entity) { return "gone"; }
    virtual bool giveBack(Entity, bool /*forgotten*/) { return false; }
    virtual bool throwEntity(Entity, Vector3 /*metres a second*/) { return false; }
    virtual std::string notThrown(Entity) { return ""; }              // after a no: why, in a word (people.rules.h); "": nothing known

    // what is there
    virtual bool storyPerson(Entity) { return false; }
    virtual bool gameWants(Entity) { return false; }  // the game wants something of them just now, or its script holds them
    virtual bool byMod(Entity) { return false; }  // a mod or the menu brought them or took them over
    virtual int mission() { return -1; }                              // 1 in one, 0 in none, -1 unknown
    struct Outfit { int pieces = 0, known = 0; float warm = 0.f; bool jacket = false, mask = false; std::string uniform; };
    virtual bool outfit(Entity, Outfit*) { return false; }
    virtual bool wears(Entity, std::vector<uint32_t>*) { return false; }
    virtual bool wearUniform(const std::string& /*job, as Outfit::uniform names it*/, std::string* why) { return no(why); }
    virtual void uniformFor(const std::string& /*mod*/) {}            // after its yes: who asked, so that it comes off when that mod is off
    virtual bool wearOwn(std::string* why) { return no(why); }        // only what wearUniform has put on goes
    virtual bool aimTarget(uint32_t /*within ms*/, Entity*) { return false; }
    virtual bool nearbyPeople(float /*radius*/, int /*max*/, std::vector<Entity>*) { return false; }
    virtual bool nearbyVehicles(float /*radius*/, int /*max*/, std::vector<Entity>*) { return false; }
    virtual bool gpsRoute(float /*ahead*/, float /*step*/, std::vector<RoutePoint>*) { return false; }
    virtual bool doorsNear(Vector3, float /*radius*/, std::vector<vhdoors::Door>*) { return false; }
    virtual bool doorLock(uint64_t /*id*/, bool /*locked*/, bool /*any: also one without a lock of its own*/, std::string* why) { return no(why); }
    virtual bool placesNear(Vector3, float /*radius*/, std::vector<vhplaces::Place>*) { return false; }
    virtual bool placeOpen(uint32_t /*id*/, bool /*open*/, std::string* why) { return no(why); }
    virtual bool hazards(Entity /*car*/, bool /*on*/, const std::string& /*the mod's folder*/, std::string* /*"light", "turns" or why not*/ why) { return no(why); }
    virtual bool horn(Entity /*car*/, int /*0 short, 1 twice, 2 long*/, const std::string& /*the mod's folder: it ends with the mod*/, std::string* why) { return no(why); }
    virtual bool carMine(Entity /*car*/, const std::string& /*the mod's folder*/, const std::string& /*its own word for the car*/, std::string* why) { return no(why); }
    enum class FaceDo { look, take, remove };
    // vh.face_picture, for WHO "lucia" or "jason": "there", "none" or "busy"; WHY: why the last try gave none
    virtual std::string facePicture(const std::string& /*who*/, FaceDo, std::string* /*why*/) { return "none"; }
    virtual std::string carPicture(const std::string& /*the mod's folder*/, const std::string& /*its own word for the car*/) { return {}; }  // for `picture` on a page; "": none

    // money and things; amounts and counts below 0 take away
    virtual int64_t cash() { return -1; }                             // -1: not known now
    virtual int64_t bank() { return -1; }
    virtual bool cashAdd(int64_t, std::string* why) { return no(why); }
    virtual bool cashTake(int64_t, std::string* why) { return no(why); }
    virtual bool bankMove(int64_t, std::string* why) { return no(why); }
    // Before each of these three: the next booking is called TICKET. True: Host::booked is told what came through of it, during the call or
    // later. False: all of it, when the answer is yes.
    virtual bool ticket(uint32_t) { return false; }
    virtual int who() { return -1; }              // whose money it is: 0 Jason, 1 Lucia, -1 not known now
    virtual int64_t minute() { return -1; }       // of the game's own clock, days * 1440 as stage.lua counts them; -1: not known now
    virtual bool itemMove(uint32_t /*item*/, int /*count*/, std::string* why) { return no(why); }

    // what there is: one group of the game's goods (its key in menu/game/goods_groups.h) in our order, and our words for a kind of weather
    struct Good { uint32_t hash = 0; std::string name, kind; };       // kind: the heading it stands under in its group, often none
    virtual bool goods(const std::string& /*group*/, std::vector<Good>*, std::string* why) { return no(why); }  // why "reading": not yet
    // what the player has on them, by the game's own count: the things of the page "Give items" and the weapons. No money, clothes or parts
    struct Carried {
        uint32_t hash = 0;
        std::string name, group, kind, about;                         // group: a key of goods_groups.h, "": none
        int n = 0, size = 0, rounds = -1, clip = -1;                  // of a gun: its magazine, all its rounds, those in the magazine (only of the one in your hand)
        bool weapon = false, hand = false;
        std::string cls, calibre, mode, word;                         // in the player's language; word: the game's own for it, "pistol_service"
    };
    virtual bool carried(std::vector<Carried>*, std::string* why) { return no(why); }  // why "reading": not yet
    virtual std::string weatherName(uint32_t) { return {}; }          // "": a kind we do not know
    struct Weather { uint32_t now = 0, coming = 0; float part = 0.f; };  // now: the one that is seen; coming 0: none, else part is how far it is, 0..0.5
    virtual bool weather(Weather*) { return false; }                  // false: not to be read just now

    // markers on the map: the game's number of one, 0 for none
    enum class Look { label, icon, colour };                          // each a hash; colour 0: as its style has it
    virtual int markerMake(Vector3, uint32_t /*style, or kOwnMarker*/, Entity /*follow, or empty*/) { return 0; }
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
    virtual bool drawOver(const Vector3* /*null: no more*/) { return false; }  // what follows hangs over this place
    virtual void drawArrow(float /*x*/, float /*y*/, float /*size*/, float /*angle*/, float /*opacity*/) {}
    virtual void drawMark(float /*x*/, float /*y*/, float /*size*/, float /*angle*/, uint32_t /*rgba*/) {}
    virtual void drawArrow3d(const Arrow3d&) {}
    virtual bool drawIcon(const std::string& /*name*/, float /*x*/, float /*y*/, float /*size*/, uint32_t /*rgba*/, uint32_t /*plate*/) { return false; }
    virtual void drawRect(float /*x*/, float /*y*/, float /*w*/, float /*h*/, uint32_t /*rgba*/) {}
    virtual void drawText(const std::string&, float /*x*/, float /*y*/, float /*size*/, uint32_t /*rgba*/, int /*align*/) {}
    virtual void drawPoly(const float* /*xy, x and y of each corner*/, int /*3 to 32*/, uint32_t /*rgba*/) {}
    virtual bool windowSize(float* /*w*/, float* /*h: pixels*/) { return false; }
    virtual void dim(float /*alpha*/, uint32_t /*ms*/, const std::string& /*caption*/) {}

    // the game's own hint box: a number, 0 when a notification was shown instead
    virtual int hudHint(const std::string& /*title*/, const std::string& /*body*/, float /*seconds*/) { return 0; }
    virtual int hudNotice(int /*kind: 4 tip, 11 toast*/, const std::string&, float /*seconds*/) { return 0; }
    virtual void hudClear(int) {}
    // tests only (T.hold): pictures of the game that the hook draws in every frame, whether a script has its turn or not
    struct HeldPicture { uint64_t store = 0; uint32_t picture = 0; float x = 0, y = 0, width = 0, height = 0; uint32_t rgba = 0; int order = 4; };
    struct OfferedAction { uint32_t kind; std::string text; bool able; };
    virtual void offeredActions(std::vector<OfferedAction>&) {}  // the player's own actions whose hint stands there; a hint that is not among them comes from a script
    virtual std::string pickupWhose() { return "off"; }  // View > Pickup hint in our look: off, ours (drawn, the game's hidden), game (its own stands or none), left (given back to it for good)
    virtual bool gameHints(std::vector<std::string>&, std::vector<std::string>&) { return false; }  // the words of the hints with a key that the game itself shows just now, and of those with a grey key; false: not readable
    virtual bool holdPictures(const std::vector<HeldPicture>&, int /*ms*/, uint32_t* /*frames*/, uint32_t* /*missed*/) { return false; }
    // vh.hold_lights: the lights of all mods together, at most kLightsMost, drawn by the hook in every frame. The new list takes the place of the last one
    static constexpr size_t kLightsMost = 16;
    struct HeldLight { float x = 0, y = 0, z = 0; int r = 255, g = 255, b = 255; float range = 7.f, intensity = 3.f; };
    virtual bool holdLights(const std::vector<HeldLight>&, int /*ms*/, uint32_t* /*frames*/, uint32_t* /*missed*/) { return false; }
    // vh.hold_camera (2026-12-27): a camera of the mod's own that the player steers; it goes back by itself `ms` after the last call.
    // Angles in radians, as the game counts them: north is 0, and a turn to the left grows.
    struct CameraWish {
        std::string whose;                                            // the mod, or the part of a bundle
        Vector3 at{};                                                 // these five count only when it starts
        float pitch = 0.f, yaw = 0.f, lens = 50.f;
        Vector3 middle{};
        float reach = 30.f, speed = 3.f;
        bool move = true, turn = true;
        bool jump = false;                                            // the five count now as well
    };
    struct CameraNow { Vector3 at{}; float pitch = 0.f, yaw = 0.f, lens = 50.f, turnedPitch = 0.f, turnedYaw = 0.f; bool shown = false; };
    virtual bool holdCamera(const CameraWish&, int /*ms*/, CameraNow*, std::string* why) { return no(why); }
    virtual void cameraBack(const std::string& /*whose*/) {}
    // vh.play_camera (2026-12-27): the same camera along a ride; cameraBack ends it, too. Without a wish: the one that runs goes on
    static constexpr float kRideReach = 200.f;                        // metres from the player
    struct RideWish { vinco::film::Ride ride; int from = 0, wait = 0; float bars = 0.f; vinco::film::Shows shows = vinco::film::Shows::asItIs; };  // from: a point, counted from 0
    struct RideNow { Vector3 at{}; float pitch = 0.f, yaw = 0.f, lens = 50.f; int ms = 0, total = 0; bool shown = false, done = false; };
    virtual bool playCamera(const std::string& /*whose*/, const RideWish*, int /*ms*/, RideNow*, std::string* why) { return no(why); }
    // vh.ray, vh.model_size. what: 1 the world, 2 vehicles, 16 things, added up; -1 everything
    struct RayHit { Vector3 at{}, normal{}; Entity thing{}; float distance = 0.f; };
    virtual bool ray(Vector3 /*from*/, Vector3 /*to*/, Entity /*ignore*/, int /*what*/, RayHit*) { return false; }
    virtual bool modelSize(uint64_t /*key*/, Vector3* /*low*/, Vector3* /*high*/) { return false; }  // two corners, from the thing's own middle
    virtual bool waterAt(Vector3 /*about there*/, float* /*height*/) { return false; }  // vh.water_at: the surface, when the ground there lies under water
    // vh.map_places: places for the map of the pause menu, a list for each key of a mod; an empty one takes it away. False: too many, or the map cannot be drawn on
    static constexpr size_t kPlacesMost = 12000;
    struct MapPlace { std::string name, group, note; float x = 0, y = 0; int icon = 0, colour = 0; bool inside = false; };  // numbers in vhplace::kIcons and vhmarker::kColours
    virtual bool mapPlaces(const std::string& /*key, with the mod's folder*/, const std::vector<MapPlace>&) { return false; }
    virtual bool guide(const std::string& /*folder of the mod: its keys*/, const std::string& /*title*/, const std::vector<std::string>& /*steps*/) { return false; }

    // panels (notes_core.h) and the phone (phone_core.h). Their functions are called from the menu's tick, never while Lua runs
    virtual bool note(const vhnote::Note&) { return false; }
    virtual void taskLine(const vhnote::TaskLine&) {}
    virtual void taskEnd(const std::string& /*key*/) {}
    virtual int ask(vhnote::Ask, Entity /*who asks, or empty*/) { return 0; }                                  // 0: not now
    virtual int prompt(vhnote::Prompt, const Vector3* /*at, or null*/, Entity /*on*/, float /*radius*/) { return 0; }
    virtual int askNow(vhnote::Ask a, Entity ped) { return ask(std::move(a), ped); }                       // urgent: it does not wait for the phone
    virtual void panelClose(int) {}
    virtual std::string panelKey(int /*0 yes, 1 no, 2 use*/) { return {}; }
    virtual void playerActs(bool /*begin*/) {}                        // what a mod says until the end answers the player
    virtual bool phoneApp(vhphone::App) { return false; }             // false: the phone has no room
    virtual void phoneRemove(const std::string& /*key*/) {}
    virtual void phoneBadge(const std::string& /*key*/, int) {}
    virtual bool phoneOpen(const std::string& /*key*/, const std::string& /*path*/) { return false; }
    virtual int phoneCall(vhnote::Ask, int /*icon*/) { return 0; }    // a call on the glass; 0: the apps are not open
    virtual bool phoneTold(const std::string& /*folder*/, const vhnote::Note&) { return false; }  // true: an app of that mod is open and shows it

    // the game's full-screen parts that are open, by name (game_parts.h), and full screens of the mods (screens_core.h)
    virtual bool gameScreens(std::vector<std::string>*) { return false; }  // false: cannot tell
    virtual bool screenAdd(vhscreen::Def) { return false; }                // false: no room
    virtual void screenRemove(const std::string& /*key*/) {}
    virtual bool screenOpen(const std::string& /*key*/, const std::string& /*path*/, bool /*alone: a test shows it*/, std::string* why) { return no(why); }
    virtual void screenClose(const std::string& /*key*/) {}
    virtual void screenEnd(const std::string& /*key*/) {}                  // away at once, and nobody is told: for a test
    virtual void screenRefresh(const std::string& /*key*/) {}

    // the menu and the player's settings
    virtual bool openPage(const std::string& /*folder*/, size_t /*page*/) { return false; }
    virtual bool openWardrobe() { return false; }                          // the wardrobe studio of the menu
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
    std::string part;                    // TOGGLE: the switch of this part of a bundle (vh.bundle)
    bool noProfile = false;              // page:no_profile: a profile leaves it alone
    bool apart = false;                  // of vh.settings: a profile keeps it by its id and not by its label
    std::string says;                    // ACTION: what stands on its button in place of the usual word, a typed text for example
    std::vector<uint32_t> colours;       // CHOICE: 0xRRGGBBAA beside each option, or none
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
    vhmods::Links links;                               // what it wants of other mods (mod_order.h)
    enum Waits { FOR_NOTHING, FOR_MOD, FOR_ANSWER, FOR_SAFETY, FOR_SEARCH };
    Waits waits = FOR_NOTHING;                         // it is off, wanted, and starts by itself once this is over; error says it in words
    bool outside = false;                              // not one of VINCO's own, and the player is asked about it (mod_grants.h)
    bool fresh = false;                                // something about what it may do that the player has not seen
    vhmods::Groups wants, open;                        // the groups of an outside mod, and those of them nobody has answered for
    std::map<std::string, std::string> reasons;        // group -> why, from permission_reasons
    uint64_t content = 0;                              // the sum of its files
    uint32_t allowed = ~0u, used = 0;                  // groups by their place in permissions(): it may; it did, in this session
    std::set<std::string> usedNatives;                 // of an outside mod: the functions of the game it called
    std::vector<ModPage> pages;
    std::vector<Hotkey> keys;
    std::vector<Entity> spawned;                       // the last 256 things it made
    std::vector<Entity> adopted;                       // of the street, taken over by vh.adopt: given back when it ends, whatever way
    std::vector<Entity> released;                      // the last 256 it released: vh.take_back takes only these
    std::vector<std::string> logTail;                  // its last 20 lines
    std::vector<uint64_t> faulted;                     // natives that faulted under it, each once
    size_t mem = 0;                                    // bytes it holds: its Lua state, the rows and titles of its pages
    uint64_t stamp = 0;                                // of its files when it was loaded
    std::unique_ptr<ModState> state;                   // null while it is off
    Mod();
    ~Mod();
};

// The groups a manifest can ask for, and the functions behind each (null at the end of a list).
struct Permission { const char* name; const char* what; std::vector<const char*> functions; const char* within; };  // within: the larger group that holds this one, or null
const std::vector<Permission>& permissions();
uint32_t permissionBit(const char* name);              // its place in the list as a bit, 0: no such group
uint32_t permissionBits(const vhmods::Groups& groups); // all of them, with what lies within each
uint64_t fileStamp(const std::wstring& dir);           // changes when a .lua or .luau file or manifest.ini of the mod does, or scripts\lib when the mod calls require; 0: nothing there

struct RowValue { std::string page, label, value; };   // of a row that keeps a value: "on" or "off", the text of an option, a number

// ---- the automatic tests of the mods ------------------------------------------------------------------------------------
// What the mod under test does, and a purse in place of the player's money and bag (menu/lua/testing.cpp, menu/release_mods.inc,
// docs/mod-tests.md). For every other mod it costs one comparison a call.
struct Tap {
    struct Call { int n = 0; std::string args; std::vector<double> nums; };
    struct Say { int verdict; std::string name, detail; };
    struct Line { uint64_t at; std::string kind, text; };
    bool on = false, busy = false, rehearsal = false;
    // Set before testStart, for the tests of what is bought and kept (better-life/keep.lua): money, the bag and the account book are the game's own,
    // also while a mod is under test. Its panels, notices and events are still the test's.
    bool gameMoney = false;
    std::string folder, error, shot;                        // the mod; why the test broke off; the picture it waits for
    std::map<std::string, Call> calls, last;                // natives that change something: since the mark, and ever
    std::vector<std::pair<std::string, std::string>> sent;  // events since the mark
    std::vector<std::string> told;                          // notices since the mark
    std::vector<Say> said;                                  // verdicts, taken by the runner
    std::vector<Line> log;                                  // the value log, taken by the runner
    // A key of the keyboard the test wants pressed (T.tap): only the runner of the test version can, and only while the game is in front.
    struct { int key = 0, ms = 0; bool pressed = false; } tap;
    int64_t wallet = 0, bank = 0;
    vhbook::Book book;                                      // of the test: nothing of it reaches the player's
    std::map<uint32_t, int> bag;
    struct Place { Vector3 at{}; bool fixed = false; Entity on{}; float radius = 2.5f; };
    struct Panel { std::string kind, name, text; std::vector<vhnote::Option> options; uint32_t token; int id; vhnote::Ask ask; vhnote::Prompt prompt; Place place; };
    std::vector<Panel> panels;                              // written down, not shown: the test answers
    int shown = 0;                                          // one of them, in the menu's own panels for the time of a picture
    struct Task { std::string left, mid, right; float progress; bool warn; uint64_t at; };
    std::map<std::string, Task> tasks;                      // the lines at the top, by the name the mod gave them
    struct { std::string key, path, looked; bool real = false, fresh = false; } screen;  // the one the mod opened; real: the menu shows it. fresh: opened, its page is not asked for yet. looked: the page the test asked for last
    std::map<std::string, Kept> fakes;                      // native -> what the test answers in the game's place
    int lines = 0;                                          // since the mark, so that a mod cannot flood the log
    Entity click{};                                         // T.talk: the right click on somebody. clicked: 2 waits for the next
    int clicked = 0;                                        // frame, then 1 a mod took them or 0 nobody did
    bool inPhone = false;                                  // T.in_phone: vh.phone_call finds the apps open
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
    int loadAll(const std::wstring& dir);                              // closes all, then starts every scripts\<mod>; how many run. Their order in mods() is the order of everything from then on
    // What mods from outside may do. Without this call every mod may do what its manifest says (the tests); with it the player is asked.
    void askForOutside(vhmods::SaidByFolder said);                     // before the first loading; what the player said in earlier sessions
    const vhmods::SaidByFolder& said() const;
    bool takeSaidNews();                                               // true once after a change: the menu writes its file
    void decide(size_t mod, const vhmods::Groups& denied);             // the answer for all groups the mod wants: at once, without a reload
    void safeStart(bool on, bool all = false);                         // mods from outside stay off, with ALL ours too; used when mods are loaded
    bool safe() const;
    // The search for the mod that makes the game crash (crash_search.h): these stay off, whatever the player's switches say. A folder: the mod, from
    // the next loading on. "folder/part": the part of a bundle, which reads its own switch ("on.part" in its store) as off. Neither the
    // choices nor a store is changed by it: with an empty set all is as the player has it.
    void holdBack(std::set<std::string> keys);
    const std::set<std::string>& heldBack() const;
    // Of every mod, on or off, by its folder: the text of its store as it is now, "" for none. One that cannot be read is left out.
    std::map<std::string, std::string> stores(const std::wstring& dir);
    // These mods end without writing their store, get the text, and start again if they ran. False: Lua runs right now.
    bool putStores(const std::wstring& dir, const std::map<std::string, std::string>& texts, const char* why = "load");  // why: what vh.on_stop of these mods is told ("load", "undo", "fresh")
    // The account book of all mods. The menu keeps its file; read() of it takes the place of all of it.
    vhbook::Book& book();
    void booked(uint32_t ticket, int64_t came);                        // see Game::ticket
    void setChoices(std::map<std::string, bool> onByFolder);           // the player's switches; used when mods are loaded
    const std::map<std::string, bool>& choices() const;
    void setOrder(vhmods::Order order);                                // the player's order (mod_order.h); used when mods are loaded
    const vhmods::Order& order() const;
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
    // a profile (profile_rows.cpp): the settings of a mod as its settings.json has them, also of one that is off; the rows of one that runs
    std::string settings(size_t mod);
    bool setSettings(size_t mod, const std::string& json);
    std::vector<RowValue> rowValues(size_t mod);
    int setRows(size_t mod, const std::vector<RowValue>& values);      // how many of them the mod does not have
    uint32_t panelToken();                                             // a number for a question that is about to be shown
    void panelDone(uint32_t token, const std::string& option, const std::string& why);  // heard at the next frame()
    bool phoneFill(const std::string& key, const std::string& path, vhphone::Page& out);
    void phonePress(const std::string& key, int act, int dir);
    void phoneType(const std::string& key, int act, const std::string& text);
    bool screenFill(const std::string& key, const std::string& path, vhscreen::Page& out);
    std::string screenPress(const std::string& key, int did, int index, int value);  // what the player is told, often nothing
    vhbag::Answer screenAct(const std::string& key, const vhbag::Did& did);  // of an inventory: what the player wants done
    void screenClosed(const std::string& key, int why);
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
