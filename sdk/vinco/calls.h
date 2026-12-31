// VINCO: the functions of the hook under short names, one line each over the table a plugin gets (hook.h says what they do, from which
// thread they may be called and what they answer). Your vincoStart sets vinco::hook first of all; before that nothing here may be called.
// Colours are 0xRRGGBBAA, places 0..1 of the window from the top left, headings of natives and spawned things radians.
#pragma once
#include <windows.h>

#include <cassert>
#include <cstdint>
#include <cstring>

#include "hook.h"
#include "values.h"

namespace vinco {

inline const VincoHook* hook = nullptr;  // one for each plugin

// Does the running hook offer this function?   if (vinco::has(&VincoHook::polygonBlend)) ...
// False while there is no table, when an older hook ends before the field, and when the field is empty.
template <class F>
inline bool has(F VincoHook::*field) {
    const VincoHook* const h = hook;
    if (!h) return false;
    const size_t end = static_cast<size_t>(reinterpret_cast<const char*>(&(h->*field)) - reinterpret_cast<const char*>(h)) + sizeof(F);
    return h->size >= end && h->*field != F{};
}

// How the plugin's last native call ended (VINCO_CALL_DONE ...) and the exception when it faulted. Script thread only.
inline int lastCall = VINCO_CALL_DONE;
inline uint32_t lastFault = 0;

namespace detail {  // what the functions below are made of

inline const VincoHook& table() {
    assert(hook && "vincoStart has not set vinco::hook yet");
    return *hook;
}

inline int call(uint64_t id, const uint64_t* cells, int count, uint64_t (&result)[16]) {
    lastFault = 0;
    return lastCall = table().callNative(id, cells, count, result, &lastFault);
}

inline VincoRef ref(const Entity& e) { return {e.a, e.b}; }

// The cells between nativeInit and nativeCall. One more than a native can take, so that a call with too many is refused and not cut.
struct RawCall {
    static constexpr int kRoom = 33;
    uint64_t id = 0, cells[kRoom] = {}, result[16] = {};
    int count = 0;
};
inline RawCall rawCall;

inline uint32_t room(int size) { return size > 0 ? static_cast<uint32_t>(size) : 0u; }

// The time this plugin's script has spent waiting for the game so far, in the counts of QueryPerformanceCounter: scriptWait and the calls
// that wait for something (spawnVehicle and the like). The game runs meanwhile, so a plugin that times its own work takes this off.
inline uint64_t waited = 0;
inline void waitFor(DWORD ms) {
    LARGE_INTEGER from, to;
    QueryPerformanceCounter(&from);
    table().wait(ms);
    QueryPerformanceCounter(&to);
    waited += static_cast<uint64_t>(to.QuadPart - from.QuadPart);
}

// Waits for a thing that was asked for: at most 300 ticks. False: the game refused it or takes too long.
inline bool finish(uint32_t ticket, Entity* out) {
    if (!ticket) return false;
    // The ticks it waits in, and the first and the last one, hold only a part of what the plugin draws: the displays stay as they were.
    const auto keep = [] { if (has(&VincoHook::keepPicture)) table().keepPicture(); };
    keep();
    for (int tick = 0; tick < 300; ++tick) {
        waitFor(0);
        keep();
        VincoRef made = {};
        const int state = table().taskState(ticket, &made);
        if (state == 1) continue;
        if (state == 2 && out) *out = Entity{made.a, made.b};
        return state == 2;
    }
    return false;
}

}  // namespace detail
}  // namespace vinco

// ---- scripts ----------------------------------------------------------------------------------------------------------
inline void scriptRegister(HMODULE, void (*main)()) { vinco::detail::table().addScript(main); }  // the hook finds the module by itself
inline void scriptWait(DWORD ms) { vinco::detail::waitFor(ms); }
#define WAIT(ms) scriptWait(ms)

// ---- natives, cell by cell (vh::invoke in invoke.h does it in one line) -------------------------------------------------
inline void nativeInit(uint64_t id) { vinco::detail::rawCall = {}, vinco::detail::rawCall.id = id; }
inline void nativePush64(uint64_t cell) {
    auto& c = vinco::detail::rawCall;
    if (c.count < c.kRoom) c.cells[c.count++] = cell;
}
// The 16 cells of the result, good until the next nativeInit. Never null; zeros unless the call is done.
inline uint64_t* nativeCall() {
    auto& c = vinco::detail::rawCall;
    std::memset(c.result, 0, sizeof(c.result));
    vinco::detail::call(c.id, c.cells, c.count, c.result);
    return c.result;
}
// 0: the last call is done. Else the exception it ended with, or a small number, VINCO_CALL_..., when the game was not asked at all.
inline int nativeLastFault() {
    return vinco::lastCall == VINCO_CALL_FAULT && vinco::lastFault ? static_cast<int>(vinco::lastFault) : vinco::lastCall;
}
inline BOOL nativeExists(uint64_t id) { return vinco::detail::table().hasNative(id); }

// ---- keys, pad, mouse -------------------------------------------------------------------------------------------------
using KeyboardHandler = VincoKeyFn;  // (DWORD key, WORD repeats, BYTE scan, BOOL arrowBlock, BOOL alt, BOOL wasDown, BOOL isUp)
constexpr uint32_t VH_BLOCK_KEYBOARD = VINCO_BLOCK_KEYBOARD, VH_BLOCK_PAD_NAV = VINCO_BLOCK_PAD_NAV, VH_BLOCK_MOUSE = VINCO_BLOCK_MOUSE,
                   VH_BLOCK_LEFT_CLICK = VINCO_BLOCK_LEFT_CLICK, VH_BLOCK_PAD_DPAD_UP = VINCO_BLOCK_PAD_DPAD_UP;
inline void keyboardHandlerRegister(KeyboardHandler handler) { vinco::detail::table().addKeys(handler); }
inline void keyboardHandlerUnregister(KeyboardHandler handler) { vinco::detail::table().dropKeys(handler); }
inline bool keyDownRaw(int vk) { return vinco::detail::table().keyDown(vk) != 0; }
inline void blockGameInput(uint32_t what) { vinco::detail::table().blockInput(what); }
inline void blockGameInputFor(uint32_t what, uint32_t milliseconds) { vinco::detail::table().blockInputFor(what, milliseconds); }
inline void blockGameKey(int vk) { vinco::detail::table().blockKey(vk); }
inline void overlaySetMouseMode(bool enabled) { vinco::detail::table().mouseMode(enabled ? 1 : 0); }
inline bool overlayMousePosition(float* x, float* y) { return vinco::detail::table().mousePosition(x, y) != 0; }
inline int overlayTakeMouseWheel() { return vinco::detail::table().mouseWheel(); }

// ---- drawing ----------------------------------------------------------------------------------------------------------
//   namespace draw = vinco::draw;
//   draw::fill({0.1f, 0.1f, 0.3f, 0.2f}, 0x101820E6);
//   draw::text("Fuel", 0.12f, 0.12f, 0.03f, 0xFFFFFFFF);
//   draw::text("42", 0.38f, 0.12f, draw::Look(0.05f, 0xFFFFFFFF).ends().font(VINCO_FONT_NARROW, 700));
//   draw::text("Ocean Drive", x, y, draw::Look(0.02f, 0xFFFFFFFF).around(35.f).rim(0x000000C0).italic());
//   draw::image(texture, {0.1f, 0.4f, 0.2f, 0.f});                      // as high as its proportions ask for
//   draw::image(texture, {0.1f, 0.4f, 0.05f, 0.f}, {0, 0, 64, 64}, 0.5f);  // a part of it, half see-through
namespace vinco::draw {

using Area = VincoArea;      // {x, y, width, height}, parts of the window
using Pixels = VincoPixels;  // {x, y, width, height}, pixels of a picture

// How a line of text looks: height and colour, then by name whatever is not usual (hook.h, VincoTextLook), in any order. Good for many lines.
struct Look : VincoTextLook {
    Look(float lineHeight, uint32_t colour) : VincoTextLook VINCO_TEXT_LOOK(lineHeight, colour) {}
    Look& at(int whichSide) { return side = whichSide, *this; }                // VINCO_TEXT_STARTS ..., where the choice is a number
    Look& centred() { return at(VINCO_TEXT_CENTRED); }
    Look& ends() { return at(VINCO_TEXT_ENDS); }
    Look& font(int whichFamily) { return family = whichFamily, *this; }        // VINCO_FONT_USUAL ...; the weight stays as it is
    Look& font(int whichFamily, int howHeavy) { return font(whichFamily).bold(howHeavy); }
    Look& bold(int howHeavy) { return weight = howHeavy, *this; }              // 100..900
    // Its place is the middle of the text; only with this the three below are seen.
    Look& around(float clockwise = 0.f) { return degrees = clockwise, at(VINCO_TEXT_AROUND); }
    Look& rim(uint32_t colour) { return edge = colour, flags &= ~static_cast<uint32_t>(VINCO_TEXT_PLATE), *this; }
    Look& plate(uint32_t colour) { return edge = colour, flags |= VINCO_TEXT_PLATE, *this; }
    Look& italic() { return flags |= VINCO_TEXT_ITALIC, *this; }
};

inline void fill(const Area& area, uint32_t rgba) { detail::table().fill(&area, rgba); }
inline void text(const char* utf8, float x, float y, const Look& look) { detail::table().text(utf8, x, y, &look); }
inline void text(const char* utf8, float x, float y, float height, uint32_t rgba, int side = VINCO_TEXT_STARTS) {
    text(utf8, x, y, Look(height, rgba).at(side));
}
inline void polygon(const float* xy, int count, uint32_t rgba) { detail::table().polygon(xy, count, rgba); }
inline void polygonBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    detail::table().polygonBlend(xy, count, from, to, x0, y0, x1, y1);
}
inline void image(int texture, const Area& area, float opacity = 1.f) { detail::table().image(texture, &area, nullptr, opacity); }
inline void image(int texture, const Area& area, const Pixels& part, float opacity = 1.f) { detail::table().image(texture, &area, &part, opacity); }

}  // namespace vinco::draw

// ---- pictures (vinco::draw::image shows them), frames of a thread of your own, notices ---------------------------------
inline int createTexture(const char* utf8Path) { return vinco::detail::table().textureFile(utf8Path); }
inline int createBitmapTexture() { return vinco::detail::table().textureBitmap(); }
inline BOOL updateBitmapTexture(int texture, const uint32_t* bgraPremultiplied, int width, int height) {
    return vinco::detail::table().textureUpdate(texture, bgraPremultiplied, width, height);
}
inline void unloadTexture(int texture) { vinco::detail::table().textureFree(texture); }
inline void overlayDirectBegin() { vinco::detail::table().directBegin(); }
inline void overlayDirectEnd() { vinco::detail::table().directEnd(); }
inline void overlaySetTextFilter(const char* (*filter)(const char*)) { vinco::detail::table().textFilter(filter); }
inline void overlaySetSharp(BOOL on) { vinco::detail::table().sharp(on); }
inline void showNotification(const char* utf8) { vinco::detail::table().notify(utf8); }
inline void overlaySetToastPlace(int place) { vinco::detail::table().notifyPlace(place); }

// ---- things in the game -----------------------------------------------------------------------------------------------
inline BOOL setScriptClockFrozen(BOOL frozen) { return vinco::detail::table().freezeClock(frozen); }
inline BOOL setRenderPhaseHidden(int phase, BOOL hidden) { return vinco::detail::table().hidePhase(phase, hidden); }
inline void setRenderPhaseShown(int phase, BOOL shown, const uint8_t* onlyWhile) { vinco::detail::table().showPhase(phase, shown, onlyWhile); }
inline int mirrorGlass(Entity glass, const float* corners, uint32_t* counts) {
    const VincoRef r = vinco::detail::ref(glass);
    return vinco::detail::table().mirrorGlass(&r, corners, counts);
}
inline int mirrorView(Entity on, const float* view, uint32_t* count) {
    const VincoRef r = vinco::detail::ref(on);
    return vinco::detail::table().mirrorView(&r, view, count);
}
inline void mirrorOff() { vinco::detail::table().mirrorOff(); }

// Asked for without waiting: a ticket, 0 when it was refused. asyncState: 1 under way, 2 done, 3 failed; a 2 or 3 is told once.
inline uint32_t spawnPedStart(uint64_t modelKey, Vector3 pos, float heading) { return vinco::detail::table().startPed(modelKey, &pos.x, heading); }
inline uint32_t spawnVehicleStart(uint64_t modelKey, Vector3 pos, float heading) { return vinco::detail::table().startVehicle(modelKey, &pos.x, heading); }
inline uint32_t spawnObjectStart(uint64_t modelKey, Vector3 pos) { return vinco::detail::table().startObject(modelKey, &pos.x); }
inline uint32_t giveWeaponStart(Ped ped, uint32_t weaponKey) {
    const VincoRef r = vinco::detail::ref(ped);
    return vinco::detail::table().startGive(&r, weaponKey);
}
inline int asyncState(uint32_t ticket, Entity* out) {  // *out is none unless it is done
    VincoRef made = {};
    const int state = vinco::detail::table().taskState(ticket, &made);
    if (out) *out = state == 2 ? Entity{made.a, made.b} : Entity{};
    return state;
}

// The same, and wait for it: script only, up to 300 ticks. FALSE: refused or too late, and *out stays as it was.
inline BOOL spawnVehicle(uint64_t modelKey, Vector3 pos, float heading, Vehicle* out) {
    return vinco::detail::finish(spawnVehicleStart(modelKey, pos, heading), out);
}
inline BOOL spawnObject(uint64_t modelKey, Vector3 pos, Object* out) { return vinco::detail::finish(spawnObjectStart(modelKey, pos), out); }
inline BOOL giveWeapon(Ped ped, uint32_t weaponKey) { return vinco::detail::finish(giveWeaponStart(ped, weaponKey), nullptr); }
inline BOOL spawnPed(uint64_t modelKey, Vector3 pos, float heading, Ped* out) {
    Ped made;
    if (!vinco::detail::finish(spawnPedStart(modelKey, pos, heading), &made)) return FALSE;
    if (made.valid()) {  // a new person can come out hidden: SET_ENTITY_VISIBLE(person, TRUE)
        const uint64_t cells[3] = {made.a, made.b, 1};
        uint64_t nothing[16] = {};
        vinco::detail::table().callNative(0x37B27ED0E86B4B03ull, cells, 3, nothing, nullptr);
    }
    if (out) *out = made;
    return TRUE;
}

inline int getVehicleParts(Vehicle vehicle, uint32_t* out, int most) {
    const VincoRef r = vinco::detail::ref(vehicle);
    return vinco::detail::table().vehicleParts(&r, out, most);
}
inline BOOL addVehiclePart(Vehicle vehicle, uint32_t part) {
    const VincoRef r = vinco::detail::ref(vehicle);
    return vinco::detail::table().addVehiclePart(&r, part);
}
inline BOOL removeVehiclePart(Vehicle vehicle, uint32_t part) {
    const VincoRef r = vinco::detail::ref(vehicle);
    return vinco::detail::table().dropVehiclePart(&r, part);
}

// ---- the run: game, log, reports, watching the game's own native calls --------------------------------------------------
inline void* getGameBase() { return vinco::detail::table().gameBase; }
inline uint32_t getGameVersion() { return vinco::detail::table().gameBuild; }
inline uint32_t getHookVersion() { return vinco::detail::table().hookVersion; }
inline void logLine(const char* utf8) { vinco::detail::table().log(utf8); }
inline uint32_t getRunLogPath(const char* baseName, char* out, uint32_t size) { return vinco::detail::table().logPath(baseName, out, size); }
inline uint32_t getHookReport(char* out, uint32_t size) { return vinco::detail::table().hookList(out, size); }
inline uint32_t getLastCrashReport(char* out, uint32_t size) { return vinco::detail::table().lastCrash(out, size); }
inline void setBreadcrumb(const char* utf8) { vinco::detail::table().setDoing(utf8); }
// These three do nothing with a hook that is older than they are.
inline void noteStep(const char* word, const char* shown = nullptr) {
    if (vinco::has(&VincoHook::noteStep)) vinco::hook->noteStep(word, shown);
}
inline void noteState(const char* words) {
    if (vinco::has(&VincoHook::noteState)) vinco::hook->noteState(words);
}
inline uint32_t getSteps(char* out, uint32_t size) { return vinco::has(&VincoHook::steps) ? vinco::hook->steps(out, size) : 0; }
inline void vhTraceNatives(const char* pattern, char* out, int size) { vinco::detail::table().watchNames(pattern, out, vinco::detail::room(size)); }
inline void vhTraceCount(int seconds, char* out, int size) { vinco::detail::table().watchCount(seconds, out, vinco::detail::room(size)); }
inline void vhTraceStop(char* out, int size) { vinco::detail::table().watchStop(out, vinco::detail::room(size)); }
inline void vhTraceStatus(char* out, int size) { vinco::detail::table().watchState(out, vinco::detail::room(size)); }
inline int vhTraceActive() { return vinco::detail::table().watchState(nullptr, 0); }
inline uint64_t vhTraceNext(uint64_t after, char* out, int size) { return vinco::detail::table().watchNext(after, out, vinco::detail::room(size)); }
