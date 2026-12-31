// What the files of VINCOHook.dll offer each other. One block for each part, named after its file; the functions for the plugins' table
// have exactly the signature of their field in sdk/vinco/hook.h, whose comments say what they do.
//
// - What only the start (entry) or a test needs stands in the header of the part itself.
// - A test links the parts it tests and defines the few functions they need from others by itself; detours() may give a pretended one.
// - No global object of the hook may use another one's data while the DLL loads: the order of the files is not fixed.
// - "Tick thread": the thread of the game that carries the running tick. It may be another one at the next tick.
#pragma once
#include <atomic>
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

#include "../sdk/vinco/hook.h"

namespace vinco {

struct GameClip;  // pointer.h

// ---- log --------------------------------------------------------------------------------------------------------------
void say(_Printf_format_string_ const char* format, ...);  // one line of UTF-8, any thread, also while crashing; as printf, never cut
void sayText(const char* utf8);                            // field log: no format; line breaks make several lines
std::wstring runFile(const char* baseName);  // full path of a file of this run; its folder exists. Empty: no usable name. Takes memory,
                                             // so the crash report asks for its path while it is armed
uint32_t logPath(const char* baseName, char* out, uint32_t size);

// The way hookList, logPath and lastCrash answer: the bytes the text needs with its closing 0; written only when there is room for all.
inline uint32_t giveText(std::string_view text, char* out, uint32_t size) {
    const uint32_t need = static_cast<uint32_t>(text.size()) + 1;
    if (out && size >= need) {
        std::memcpy(out, text.data(), text.size());
        out[text.size()] = 0;
    }
    return need;
}

// ---- entry ------------------------------------------------------------------------------------------------------------
const std::wstring& homeFolder();  // <hook>\VINCO: the menu, data, relative picture paths, switch files. No backslash at the end
const std::wstring& logFolder();   // <hook>\VINCO\logs. Both are set before anything else runs and never change

// ---- image: the game in memory ------------------------------------------------------------------------------------------
uint8_t* gameBase();  // null until it was found
uint64_t gameSize();
uint32_t gameBuild();  // the time stamp in its PE header
bool knownBuild();     // the one all fixed addresses were read from
// Copies when all of it can be read, else false and nothing is written. Causes no fault: the layer would see and report it first.
// It asks Windows each time, so not in long loops.
bool readMemory(const void* from, void* to, size_t bytes);

// ---- natives ------------------------------------------------------------------------------------------------------------
struct NativeLine {  // a row of hook/native_table.inc
    uint64_t id;
    const char* name;    // upper case, or _0x and the id
    const char* takes;   // a letter for each parameter: i h f b a one cell, e v two
    const char* gives;   // the same, or c and a number of raw cells; empty: nothing
    const char* trust;   // how sure the name is
};
struct NativeCall {  // what the game gives a handler
    uint64_t* cells;
    uint64_t* results;
    int32_t count;        // negative: "tell me your id", never from us
    int32_t resultCount;  // 4 is what we pass
};
static_assert(offsetof(NativeCall, results) == 8 && offsetof(NativeCall, count) == 0x10 && offsetof(NativeCall, resultCount) == 0x14);
using NativeHandler = void (*)(NativeCall*);

// Read-only after the start, so any thread may ask.
const NativeLine* nativeLine(uint64_t id);              // null: not in the list
const NativeLine* nativeNamed(const char* upperCase);   // null: not in the list
const NativeLine* nativeLines(int* count);
NativeHandler handlerOf(uint64_t id);                   // the place in the game as it was bound, a detour may sit in front; null: none
bool ownDetourOn(uint64_t id);                          // a detour of the hook itself: the watcher leaves it out
int cellsOf(const char* letter);                        // of the first letter, with the number behind a c; 0 for an empty text
void bindOriginal(uint64_t id, NativeHandler original); // start only: our calls of this native go to the original, never into our detour
int callNative(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault);
int hasNative(uint64_t id);
uint64_t runningNative();                               // for the crash report: the one a script is in, 0: none

// The game's lock that a caught fault leaves taken (native_guard.h). Around everything that runs game code under a guard of its own.
// Any thread that carries the game's scripts, several at once; the first question of a thread takes the lock for a moment.
uint32_t lockDepth();                                   // how deep this thread holds it; 0 also when the guard is off
void giveLockBack(uint32_t before, const char* what);   // down to that depth again; one log line when there was something to give

// ---- detour -------------------------------------------------------------------------------------------------------------
struct Place {
    const char* name;                    // for the log and the list; stays in memory
    void* target;
    void* replacement;
    void** original;                     // set by prepare, before anything is switched
    const uint8_t* expected = nullptr;   // the first bytes the target must have, null: any
    int expectedCount = 0;
    bool listed = true;                  // false: not in list(), for the thousands of the watcher
};
class Detours {  // any thread; everything placed stays in memory for good, because a thread may still be inside
public:
    virtual bool prepare(const Place& place) = 0;     // changes nothing at the target. False: refused, one log line says why (also when
                                                      // the target has a place already); what else is needed goes on
    virtual void wish(void* target, bool on) = 0;     // noted until the next commit
    virtual int commit() = 0;                         // all wishes with one stop of the other threads; how many failed: those are off
    virtual void forget(void* target) = 0;            // its module is gone or was loaded anew: prepare may take the place again. Between
                                                      // two commits, with no wish open for it
    virtual bool isOn(void* target) = 0;              // as the last commit left it; asked for thousands in a row
    virtual std::string list() = 0;                   // a line for each: name, tab, on or off, tab, place, line feed
protected:
    ~Detours() = default;
};
Detours& detours();

// ---- crash --------------------------------------------------------------------------------------------------------------
void keepCrashFilter();            // tick thread, at the first tick and every 5 s: the layer puts its own in the place of ours
void setDoing(const char* utf8);   // null or empty clears it
const char* doing();               // never null; plain bytes, may be read at any moment
uint32_t lastCrash(char* out, uint32_t size);
void noteStep(const char* word, const char* shown);  // the last 30 stand in the report
void noteState(const char* words);                   // how things stand, one line
uint32_t stepList(char* out, uint32_t size);         // "  12.345 s  menu-open" and so on, as in the report

// ---- ticks, scripts, keys, clock ------------------------------------------------------------------------------------------
inline thread_local bool ours = false;  // this thread runs our tick now: the watcher leaves its native calls out
DWORD tickThread();                     // the thread of the running tick, 0: none runs
bool inScript();                        // the caller runs in the fiber of a script: the only place for natives
int addScript(VincoScriptFn main);
void wait(uint32_t ms);
void endScriptsOf(HMODULE plugin);      // tick thread, no script running, or the start thread before the first tick: takes them and their fibers away
int padStick(int right, float* x, float* y);  // as pollKeys() saw it in this tick
void addKeys(VincoKeyFn handler);
void dropKeys(VincoKeyFn handler);
void dropKeysOf(HMODULE plugin);        // every handler whose code lies in it
namespace clock {
int freeze(int on);
bool possible();  // what freeze() would answer; changes nothing
void resetAfterPlugin();
}

// ---- table, plugins -------------------------------------------------------------------------------------------------------
const VincoHook* hookTable();  // complete before the first plugin starts, valid for ever
uint32_t hookList(char* out, uint32_t size);
void askReload();              // any thread; done by the tick when no script runs
// Tick thread, in every tick: stops all plugins, takes back what they left behind, starts them again. Also starts those that had to wait for a slow one,
// without waiting for them. patience: ms that the game stands still at a reload for the plugins beside the menu, all together; those that need longer
// come in later ticks.
bool reloadIfAsked(uint32_t patience = 100);
int startPlugins();            // from homeFolder(): how many run. Start thread; at a reload the tick thread
int stopPlugins();             // tick thread: how many were stopped; every resetAfterPlugin() is called in here
bool mayRun(const void* code); // tick thread: false while the vincoStart of this code's plugin has not come back, and when the plugin was stopped
                               // but a thread of it still holds the copy. Its scripts and key handlers have no turn then

// Each resetAfterPlugin(): the part is again as it was before the first plugin started. Tick thread, when all of them have ended. All but the one of
// the overlay also when a plugin fails at the start of the game or at a reload, but never once a script has had its turn; then maybe on the start thread.

// ---- tasks: people, vehicles, things, weapons ------------------------------------------------------------------------------
namespace tasks {
uint32_t startPed(uint64_t model, const float* at, float heading);
uint32_t startVehicle(uint64_t model, const float* at, float heading);
uint32_t startObject(uint64_t model, const float* at);
uint32_t startGive(const VincoRef* ped, uint32_t weapon);
int state(uint32_t ticket, VincoRef* out);
void tick();              // once per tick, right before the scripts, so that they see at once what is done: looks at everything under way
void resetAfterPlugin();  // what is under way is still looked after, its results are dropped
}

// ---- parts of a vehicle ----------------------------------------------------------------------------------------------------
namespace parts {
void decide();            // first tick, before anything can be watched: finds the addresses, or switches the three off for this run
int list(const VincoRef* vehicle, uint32_t* out, int most);
int add(const VincoRef* vehicle, uint32_t part);
int drop(const VincoRef* vehicle, uint32_t part);
}

// ---- phases of the picture, mirror -------------------------------------------------------------------------------------------
namespace phases {
constexpr int kPhases = 64;  // 0 to 63
int hide(int phase, int on);
bool possible();             // whether a phase can be hidden in this game; changes nothing, any thread
void show(int phase, int on, const uint8_t* onlyWhile);
void resetAfterPlugin();
}
namespace mirror {
int glass(const VincoRef* glass, const float* corners, uint32_t* counts);
int view(const VincoRef* on, const float* view, uint32_t* count);
int hold(const VincoRef* glass, const VincoRef* car, const VincoMirrorHold* how, VincoMirrorHeld* out);  // the field mirrorHold
void off();
void resetAfterPlugin();
}

// ---- watch: the native calls of the game's own scripts -----------------------------------------------------------------------
void watchNames(const char* pattern, char* out, uint32_t size);
void watchCount(int seconds, char* out, uint32_t size);
void watchStop(char* out, uint32_t size);
int watchText(char* out, uint32_t size);  // field watchState
uint64_t watchNext(uint64_t after, char* out, uint32_t size);
int answerNative(uint64_t id, VincoAnswerFn answer, void* with);
void watchTick();                         // once per tick, after the scripts and a reload: ends a count whose time is over
std::string valuesText(std::string_view letters, const uint64_t* cells, int count);  // arguments or results as text
namespace watch {
// While a count runs: told, on any script thread of the game, that this frame had a call that can draw what is held. Null otherwise.
inline std::atomic<void (*)()> wayCame{nullptr};
void resetAfterPlugin();
}

// ---- pictures and lights the game draws in every frame (held.h) ----------------------------------------------------------------
namespace onhold {
int hold(const VincoHeld* pictures, int count, int ms, VincoHeldCount* out);
int light(const VincoLight* lights, int count, int ms, VincoHeldCount* out);
int limitShots(const VincoRef* ped, int most, int finish, int ms, VincoShots* out);  // rules in shots.h
}

// ---- an area with points of ours, drawn by the game: a test (own_pixels.h) -----------------------------------------------------
namespace ownpixels {
int hold(const VincoOwnPixels* how, int ms, VincoOwnPixelsCount* out);
}

// ---- the light bar and the triggers of a DualSense (pad_feel.h) ------------------------------------------------------------------
namespace feel {
int set(const VincoPadFeel* want, int ms, VincoPadState* out);  // field padFeel; ends by itself, also when the plugin goes
// The game ends, or has crashed: the pad gets everything back, waited for at most so many ms. Null as long as nobody has used padFeel.
inline std::atomic<void (*)(uint32_t)> letGo{nullptr};
}

// ---- overlay ------------------------------------------------------------------------------------------------------------------
namespace overlay {
void start();             // once; returns at once
void beginTick();         // tick thread: first thing in a tick
void drawNotices();       // after the scripts
void endTick();           // last: hands the list over. Also after a fault in the tick
void keepPicture();       // in a tick: its list is left out, the one before stays
void waitUntilItPaints(DWORD atMost);  // ms. Before a plugin is loaded: until all is loaded that a picture needs, which a plugin that hangs could keep away
bool gameInFront();       // a window of this process has the focus
bool underWine();
DWORD threadId();         // of the overlay's thread, 0: none
void resetAfterPlugin();

// drawing.h puts these two and image() into a list.
void fill(const VincoArea* area, uint32_t rgba);
void text(const char* utf8, float x, float y, const VincoTextLook* look);
void polygon(const float* xy, int count, uint32_t rgba);
void polygonBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1);
int textureFile(const char* utf8Path);
int textureBitmap();
int textureUpdate(int texture, const uint32_t* bgra, int width, int height);
void textureFree(int texture);
void image(int texture, const VincoArea* area, const VincoPixels* part, float opacity);
void directBegin();
void directEnd();
void directStays();                      // the field of that name
void textFilter(VincoTextFn filter);
void sharp(int on);
void notify(const char* utf8);
void notifyPlace(int place);
void mouseMode(int on);
int mousePosition(float* x, float* y);  // any thread, this one and the next: the menu's launch screen and pause page ask from threads
int mouseWheel();                        // of their own, before and between the ticks
}

// ---- input --------------------------------------------------------------------------------------------------------------------
namespace input {
struct Pads {              // all pads together
    uint16_t buttons = 0;  // the bits of XINPUT_GAMEPAD
    bool leftTrigger = false, rightTrigger = false;
    int16_t leftX = 0, leftY = 0, rightX = 0, rightY = 0;  // the sticks as XInput gives them: up is positive
};
void start();               // prepares its detours; the core switches them on with its own
void endTick();             // the blocks asked for in this tick begin. Also after a fault in the tick
int keyDown(int vk);        // the real state, for the player's logical mouse buttons
Pads pads();                // tick thread, once per tick
int padButtons(uint32_t* buttons);  // the field of that name: any thread
int keySide(int vk);        // the last press came from: 1 the arrow block, 0 the numpad, -1 not known (yet)
bool numLockOn();           // the real state
bool keptFromGame(int vk);  // a plugin keeps this key from the game now
void blockInput(uint32_t what);
void blockInputFor(uint32_t what, uint32_t ms);
void blockKey(int vk);
int pointerWish();          // what the game asked for last: 1 a pointer, 0 none, -1 it never said
GameClip clipWish();        // what it did with ClipCursor, also while the mouse was kept from it
void resetAfterPlugin();
bool triggerHeld();         // any thread: the left mouse button or a pad's right trigger, by the player or by us
bool canHoldTrigger();      // any thread: the one that was held last is a pad's, and the game is in front
void holdTrigger(bool on);  // any thread: goes on holding it, 1.5 s at most
namespace real {            // the functions of Windows behind our detours
BOOL pointerAt(POINT* out);
BOOL clip(const RECT* area);
int show(BOOL on);
BOOL moveTo(int x, int y);
}
}

}  // namespace vinco
