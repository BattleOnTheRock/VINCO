// The border between VINCOHook.dll and its plugins, without a hook and without the game: the layout of the table, today's short names over
// it, vh::invoke, the calls that wait, the stand-in table of the tests, and that the hook's inner functions fit their fields.
//   bordertest <sdk/vinco/hook.h>     the program starts itself again for what a stand-in table leaves behind
// This file is compiled twice (tests/cmake/H0.cmake): as C++, and its first part once more as C.
#include "vinco/hook.h"

// Every field in its order: the facts, then the functions.
#define FACTS(X) X(size) X(version) X(oldest) X(hookVersion) X(gameBuild) X(facts) X(gameBase) X(gameSize) X(folder) X(logFolder)
#define FUNCTIONS(X) \
    X(addScript) X(wait) X(callNative) X(hasNative) X(addKeys) X(dropKeys) X(keyDown) X(blockInput) X(blockInputFor) X(blockKey) \
    X(mouseMode) X(mousePosition) X(mouseWheel) X(fill) X(text) X(polygon) X(polygonBlend) X(textureFile) \
    X(textureBitmap) X(textureUpdate) X(textureFree) X(image) X(directBegin) X(directEnd) X(textFilter) X(sharp) X(notify) \
    X(notifyPlace) X(freezeClock) X(hidePhase) X(showPhase) X(mirrorGlass) X(mirrorView) X(mirrorOff) X(startPed) X(startVehicle) \
    X(startObject) X(startGive) X(taskState) X(vehicleParts) X(addVehiclePart) X(dropVehiclePart) X(log) X(logPath) X(hookList) \
    X(lastCrash) X(setDoing) X(watchNames) X(watchCount) X(watchStop) X(watchState) X(watchNext) X(padStick) \
    X(keepPicture) X(holdPictures) X(holdLights) X(answerNative) X(limitShots) X(ownPixels) X(padFeel) \
    X(noteStep) X(noteState) X(steps) X(padButtons) X(directStays) X(mirrorHold)
#define LAYOUT(f) {#f, (unsigned)offsetof(VincoHook, f), (unsigned)sizeof(((VincoHook*)0)->f)},
typedef struct Field { const char* name; unsigned at, bytes; } Field;

#ifndef __cplusplus

const Field borderInC[] = {FACTS(LAYOUT) FUNCTIONS(LAYOUT)};
const unsigned borderInCFields = sizeof borderInC / sizeof *borderInC;
const unsigned borderInCSize = sizeof(VincoHook);
const unsigned borderInCLook[] = {sizeof(VincoTextLook), offsetof(VincoTextLook, height), offsetof(VincoTextLook, side), offsetof(VincoTextLook, degrees),
                                  offsetof(VincoTextLook, flags), sizeof(VincoArea), sizeof(VincoPixels)};
void borderInCDraws(const VincoHook* hook) {  // as a plugin in C writes it
    const VincoArea area = {0.1f, 0.2f, 0.3f, 0.4f};
    const VincoPixels part = {5, 6, 7, 8};
    VincoTextLook look = VINCO_TEXT_LOOK(0.03f, 0xFFFFFFFFu);
    hook->fill(&area, 0x101820E6u);
    hook->text("plain", 0.1f, 0.2f, &look);
    look.side = VINCO_TEXT_AROUND, look.degrees = 30.0f, look.edge = 0x000000C0u, look.flags = VINCO_TEXT_ITALIC | VINCO_TEXT_PLATE;
    hook->text("turned", 0.5f, 0.6f, &look);
    hook->image(3, &area, &part, 0.5f);
}
int borderInCHas(const VincoHook* hook) { return VINCO_HAS(hook, polygon); }

#else

#include "vinco/natives.h"

#include "../hook/inner.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/temp_folder.h"

#include <algorithm>
#include <climits>
#include <limits>
#include <set>
#include <vector>

using vtest::check;

extern "C" {
extern const Field borderInC[];
extern const unsigned borderInCFields, borderInCSize, borderInCLook[7];
void borderInCDraws(const VincoHook* hook);
int borderInCHas(const VincoHook* hook);
}

static constexpr Field kFields[] = {FACTS(LAYOUT) FUNCTIONS(LAYOUT)};
static constexpr unsigned kFieldCount = sizeof kFields / sizeof *kFields;

// ---- the hook's own functions have the signature of their field: each field has a part that fills it --------------------------------
#define FITS(field, function) static_assert(std::is_same_v<decltype(VincoHook::field), decltype(&vinco::function)>, #field)
FITS(addScript, addScript); FITS(wait, wait); FITS(callNative, callNative); FITS(hasNative, hasNative);
FITS(addKeys, addKeys); FITS(dropKeys, dropKeys); FITS(keyDown, input::keyDown); FITS(blockInput, input::blockInput);
FITS(blockInputFor, input::blockInputFor); FITS(blockKey, input::blockKey); FITS(mouseMode, overlay::mouseMode);
FITS(mousePosition, overlay::mousePosition); FITS(mouseWheel, overlay::mouseWheel);
FITS(fill, overlay::fill); FITS(text, overlay::text);
FITS(polygon, overlay::polygon); FITS(polygonBlend, overlay::polygonBlend); FITS(textureFile, overlay::textureFile);
FITS(textureBitmap, overlay::textureBitmap); FITS(textureUpdate, overlay::textureUpdate); FITS(textureFree, overlay::textureFree);
FITS(image, overlay::image); FITS(directBegin, overlay::directBegin);
FITS(directEnd, overlay::directEnd); FITS(textFilter, overlay::textFilter); FITS(sharp, overlay::sharp); FITS(notify, overlay::notify);
FITS(notifyPlace, overlay::notifyPlace); FITS(freezeClock, clock::freeze); FITS(hidePhase, phases::hide); FITS(showPhase, phases::show);
FITS(mirrorGlass, mirror::glass); FITS(mirrorView, mirror::view); FITS(mirrorOff, mirror::off); FITS(startPed, tasks::startPed);
FITS(startVehicle, tasks::startVehicle); FITS(startObject, tasks::startObject); FITS(startGive, tasks::startGive);
FITS(taskState, tasks::state); FITS(vehicleParts, parts::list); FITS(addVehiclePart, parts::add); FITS(dropVehiclePart, parts::drop);
FITS(log, sayText); FITS(logPath, logPath); FITS(hookList, hookList); FITS(lastCrash, lastCrash); FITS(setDoing, setDoing);
FITS(watchNames, watchNames); FITS(watchCount, watchCount); FITS(watchStop, watchStop); FITS(watchState, watchText); FITS(watchNext, watchNext);
FITS(padStick, padStick); FITS(keepPicture, overlay::keepPicture); FITS(holdPictures, onhold::hold);
FITS(holdLights, onhold::light); FITS(answerNative, answerNative); FITS(limitShots, onhold::limitShots);
FITS(ownPixels, ownpixels::hold); FITS(padFeel, feel::set);
FITS(noteStep, noteStep); FITS(noteState, noteState); FITS(steps, stepList); FITS(padButtons, input::padButtons); FITS(directStays, overlay::directStays);
FITS(mirrorHold, mirror::hold);

// ---- a table that writes down who was called with what ------------------------------------------------------------------------------
static std::string g_seen, g_all;  // the last call, and all of them
static char g_text[8];
static float g_xy[4] = {1.5f, 2.f, 3.f, 4.f};
static uint32_t g_numbers[4];
static uint8_t g_flag;
static int g_answer = 7;

static std::string show(const char* v) { return !v ? "null" : v == g_text ? "text" : "'" + std::string(v) + "'"; }
static std::string show(const float* v) {
    if (!v) return "null";
    char s[64];
    std::snprintf(s, sizeof s, "(%g %g %g)", v[0], v[1], v[2]);
    return s;
}
static std::string show(const VincoRef* v) { return v ? "<" + std::to_string(v->a) + " " + std::to_string(v->b) + ">" : "null"; }
static std::string show(const VincoArea* v);
static std::string show(const VincoPixels* v);
static std::string show(const VincoTextLook* v);
static std::string show(char* v) { return show(static_cast<const char*>(v)); }
static std::string show(float* v) { return show(static_cast<const float*>(v)); }
static std::string show(VincoRef* v) { return show(static_cast<const VincoRef*>(v)); }
template <class T>
static std::string show(T v) {
    if constexpr (std::is_floating_point_v<T>) {
        char s[32];
        std::snprintf(s, sizeof s, "%g", v);
        return s;
    } else if constexpr (std::is_arithmetic_v<T>) {
        return std::to_string(v);
    } else {  // where it leads is compared, not what lies there
        const void* p = reinterpret_cast<const void*>(v);
        return !p ? "null" : p == g_numbers ? "numbers" : p == &g_flag ? "flag" : "address";
    }
}
template <class... T>
static std::string row(T... values) {  // [a b c]
    std::string out;
    ((out += (out.empty() ? "[" : " ") + show(values)), ...);
    return out + "]";
}
static std::string show(const VincoArea* v) { return v ? row(v->x, v->y, v->w, v->h) : "null"; }
static std::string show(const VincoPixels* v) { return v ? row(v->x, v->y, v->w, v->h) : "null"; }
static std::string show(const VincoTextLook* v) {
    return !v ? "null" : v->size != sizeof *v ? "WRONG SIZE" : row(v->height, v->rgba, v->side, v->family, v->weight, v->degrees, v->edge, v->flags);
}
template <class F, int N> struct Writer;
template <class R, class... A, int N>
struct Writer<R (*)(A...), N> {
    static R answer(A... args) {
        g_seen = kFields[N].name;
        ((g_seen += " " + show(args)), ...);
        g_all += g_seen + "; ";
        if constexpr (!std::is_void_v<R>) return static_cast<R>(g_answer);
    }
};
enum Number {
#define NUMBER(f) f##_,
    FACTS(NUMBER) FUNCTIONS(NUMBER)
};
static VincoHook writingTable() {
    VincoHook h = {};
    h.size = sizeof h;
#define WRITES(f) h.f = Writer<decltype(h.f), f##_>::answer;
    FUNCTIONS(WRITES)
    return h;
}

template <class F>
static std::string answerOf(F f) {
    if constexpr (std::is_void_v<decltype(f())>) return f(), std::string("nothing");
    else return show(f());
}
static std::set<std::string> g_names;
// The name is there with exactly this signature, and a call reaches this field with these arguments and brings back this answer.
#define NAME(name, signature, call, expected, answer) \
    static_assert(std::is_same_v<decltype(::name), signature>, #name); \
    g_names.insert(#name), g_seen.clear(); \
    { \
        const std::string got = answerOf([&] { return ::name call; }); \
        check(#name " reaches its field", g_seen == expected && got == answer, g_seen + " -> " + got); \
    }

static void someScript() {}
static void someHandler(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL) {}
static const char* someFilter(const char* t) { return t; }

static void names() {
    const VincoHook h = writingTable();
    vinco::hook = &h;
    const Entity e{11, 12};
    const Vector3 at{1.5f, 2.f, 3.f};
    uint8_t game = 0;

    NAME(scriptRegister, void(HMODULE, void (*)()), (nullptr, someScript), "addScript address", "nothing");
    NAME(scriptWait, void(DWORD), (50), "wait 50", "nothing");
    g_seen.clear();
    WAIT(20);
    check("WAIT is scriptWait", g_seen == "wait 20", g_seen);
    NAME(nativeExists, BOOL(uint64_t), (5), "hasNative 5", "7");
    static_assert(std::is_same_v<decltype(::nativeInit), void(uint64_t)> && std::is_same_v<decltype(::nativePush64), void(uint64_t)> &&
                  std::is_same_v<decltype(::nativeCall), uint64_t*()> && std::is_same_v<decltype(::nativeLastFault), int()>);
    static_assert(std::is_same_v<KeyboardHandler, void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL)>);
    NAME(keyboardHandlerRegister, void(KeyboardHandler), (someHandler), "addKeys address", "nothing");
    NAME(keyboardHandlerUnregister, void(KeyboardHandler), (someHandler), "dropKeys address", "nothing");
    NAME(keyDownRaw, bool(int), (0x41), "keyDown 65", "1");
    g_answer = 0;
    NAME(nativeExists, BOOL(uint64_t), (6), "hasNative 6", "0");
    NAME(keyDownRaw, bool(int), (0x42), "keyDown 66", "0");
    NAME(overlayMousePosition, bool(float*, float*), (nullptr, g_xy), "mousePosition null (1.5 2 3)", "0");
    g_answer = 7;
    NAME(blockGameInput, void(uint32_t), (VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE), "blockInput 5", "nothing");
    NAME(blockGameInputFor, void(uint32_t, uint32_t), (1, 400), "blockInputFor 1 400", "nothing");
    NAME(blockGameKey, void(int), (27), "blockKey 27", "nothing");
    check("the block flags have their old values",
          VH_BLOCK_KEYBOARD == 1 && VH_BLOCK_PAD_NAV == 2 && VH_BLOCK_MOUSE == 4 && VH_BLOCK_LEFT_CLICK == 8 && VH_BLOCK_PAD_DPAD_UP == 16);
    NAME(overlaySetMouseMode, void(bool), (true), "mouseMode 1", "nothing");
    NAME(overlaySetMouseMode, void(bool), (false), "mouseMode 0", "nothing");
    NAME(overlayMousePosition, bool(float*, float*), (g_xy, nullptr), "mousePosition (1.5 2 3) null", "1");
    NAME(overlayTakeMouseWheel, int(), (), "mouseWheel", "7");

    NAME(createTexture, int(const char*), ("p.png"), "textureFile 'p.png'", "7");
    NAME(createBitmapTexture, int(), (), "textureBitmap", "7");
    NAME(updateBitmapTexture, BOOL(int, const uint32_t*, int, int), (3, g_numbers, 64, 32), "textureUpdate 3 numbers 64 32", "7");
    NAME(unloadTexture, void(int), (3), "textureFree 3", "nothing");
    NAME(overlayDirectBegin, void(), (), "directBegin", "nothing");
    NAME(overlayDirectEnd, void(), (), "directEnd", "nothing");
    NAME(overlaySetTextFilter, void(const char* (*)(const char*)), (someFilter), "textFilter address", "nothing");
    NAME(overlaySetTextFilter, void(const char* (*)(const char*)), (nullptr), "textFilter null", "nothing");
    NAME(overlaySetSharp, void(BOOL), (TRUE), "sharp 1", "nothing");
    NAME(overlaySetSharp, void(BOOL), (FALSE), "sharp 0", "nothing");
    NAME(showNotification, void(const char*), ("hello"), "notify 'hello'", "nothing");
    NAME(overlaySetToastPlace, void(int), (4), "notifyPlace 4", "nothing");

    NAME(setScriptClockFrozen, BOOL(BOOL), (TRUE), "freezeClock 1", "7");
    NAME(setScriptClockFrozen, BOOL(BOOL), (FALSE), "freezeClock 0", "7");
    NAME(setRenderPhaseHidden, BOOL(int, BOOL), (30, TRUE), "hidePhase 30 1", "7");
    NAME(setRenderPhaseHidden, BOOL(int, BOOL), (31, FALSE), "hidePhase 31 0", "7");
    NAME(setRenderPhaseShown, void(int, BOOL, const uint8_t*), (30, TRUE, &g_flag), "showPhase 30 1 flag", "nothing");
    NAME(setRenderPhaseShown, void(int, BOOL, const uint8_t*), (31, FALSE, nullptr), "showPhase 31 0 null", "nothing");
    g_answer = 0;  // "not possible" comes back as it is
    NAME(setScriptClockFrozen, BOOL(BOOL), (TRUE), "freezeClock 1", "0");
    NAME(setRenderPhaseHidden, BOOL(int, BOOL), (30, TRUE), "hidePhase 30 1", "0");
    g_answer = 7;
    NAME(mirrorGlass, int(Entity, const float*, uint32_t*), (e, g_xy, g_numbers), "mirrorGlass <11 12> (1.5 2 3) numbers", "7");
    NAME(mirrorView, int(Entity, const float*, uint32_t*), (e, g_xy, nullptr), "mirrorView <11 12> (1.5 2 3) null", "7");
    NAME(mirrorOff, void(), (), "mirrorOff", "nothing");
    NAME(spawnPedStart, uint32_t(uint64_t, Vector3, float), (~0ull, at, .5f), "startPed 18446744073709551615 (1.5 2 3) 0.5", "7");
    NAME(spawnVehicleStart, uint32_t(uint64_t, Vector3, float), (8, at, .5f), "startVehicle 8 (1.5 2 3) 0.5", "7");
    NAME(spawnObjectStart, uint32_t(uint64_t, Vector3), (8, at), "startObject 8 (1.5 2 3)", "7");
    NAME(giveWeaponStart, uint32_t(Ped, uint32_t), (e, 77), "startGive <11 12> 77", "7");
    NAME(asyncState, int(uint32_t, Entity*), (9, nullptr), "taskState 9 <0 0>", "7");
    NAME(getVehicleParts, int(Vehicle, uint32_t*, int), (e, g_numbers, 4), "vehicleParts <11 12> numbers 4", "7");
    NAME(addVehiclePart, BOOL(Vehicle, uint32_t), (e, 5), "addVehiclePart <11 12> 5", "7");
    NAME(removeVehiclePart, BOOL(Vehicle, uint32_t), (e, 5), "dropVehiclePart <11 12> 5", "7");

    NAME(logLine, void(const char*), ("line"), "log 'line'", "nothing");
    NAME(getRunLogPath, uint32_t(const char*, char*, uint32_t), ("VINCO_Console", g_text, 8), "logPath 'VINCO_Console' text 8", "7");
    NAME(getHookReport, uint32_t(char*, uint32_t), (nullptr, 0), "hookList null 0", "7");
    NAME(getLastCrashReport, uint32_t(char*, uint32_t), (g_text, 8), "lastCrash text 8", "7");
    NAME(setBreadcrumb, void(const char*), ("page"), "setDoing 'page'", "nothing");
    NAME(noteStep, void(const char*, const char*), ("pause", nullptr), "noteStep 'pause' null", "nothing");
    NAME(noteState, void(const char*), ("on=car"), "noteState 'on=car'", "nothing");
    NAME(getSteps, uint32_t(char*, uint32_t), (g_text, 8), "steps text 8", "7");
    NAME(vhTraceNatives, void(const char*, char*, int), ("GET_*", g_text, 8), "watchNames 'GET_*' text 8", "nothing");
    NAME(vhTraceCount, void(int, char*, int), (10, g_text, 8), "watchCount 10 text 8", "nothing");
    NAME(vhTraceStop, void(char*, int), (g_text, -1), "watchStop text 0", "nothing");
    NAME(vhTraceStatus, void(char*, int), (g_text, 8), "watchState text 8", "nothing");
    NAME(vhTraceActive, int(), (), "watchState null 0", "7");
    NAME(vhTraceNext, uint64_t(uint64_t, char*, int), (41, g_text, INT_MIN), "watchNext 41 text 0", "7");

    VincoHook facts = writingTable();
    facts.gameBase = &game, facts.gameBuild = 1794606036u, facts.hookVersion = 0x010203;
    vinco::hook = &facts;
    static_assert(std::is_same_v<decltype(::getGameBase), void*()> && std::is_same_v<decltype(::getGameVersion), uint32_t()> &&
                  std::is_same_v<decltype(::getHookVersion), uint32_t()>);
    check("getGameBase, getGameVersion, getHookVersion read the facts",
          getGameBase() == &game && getGameVersion() == 1794606036u && getHookVersion() == 0x010203u);
    // 68 names of today; two of them went with the old way to load a plugin: scriptUnregister and scriptSetUnloadCallback.
    // Eight for drawing are in vinco::draw now (drawing()). Not in this list of calls: the 4 of a raw call (rawCalls), the 4 that wait
    // (waitingCalls), the 3 facts.
    check("61 names are there", g_names.size() + 4 + 4 + 3 == 61, std::to_string(g_names.size()));
}

// ---- vinco::draw --------------------------------------------------------------------------------------------------------------------------
static void drawing() {
    namespace draw = vinco::draw;
    const VincoHook h = writingTable();
    vinco::hook = &h;
    const auto reaches = [](const char* what, const char* expected) {
        check(what, g_seen == expected, g_seen);
        g_seen.clear();
    };
    draw::fill({.1f, .2f, .3f, .4f}, 5), reaches("draw::fill", "fill [0.1 0.2 0.3 0.4] 5");
    draw::text("a", .1f, .2f, .3f, 4), reaches("draw::text: a plain line starts at its place", "text 'a' 0.1 0.2 [0.3 4 0 0 0 0 0 0]");
    draw::text("a", .1f, .2f, .3f, 4, VINCO_TEXT_ENDS), reaches("draw::text: with a side", "text 'a' 0.1 0.2 [0.3 4 2 0 0 0 0 0]");
    draw::text("a", .1f, .2f, {.3f, 4}), reaches("draw::text: a look of two numbers is the plain line", "text 'a' 0.1 0.2 [0.3 4 0 0 0 0 0 0]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).centred().font(VINCO_FONT_NARROWER, 700));
    reaches("draw::Look: centred, font and weight", "text 'a' 0.1 0.2 [0.3 4 1 2 700 0 0 0]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).ends().bold(300)), reaches("draw::Look: ends, weight alone", "text 'a' 0.1 0.2 [0.3 4 2 0 300 0 0 0]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).around(90.f).plate(5).italic().bold(700));
    reaches("draw::Look: turned, on a plate, italic", "text 'a' 0.1 0.2 [0.3 4 3 0 700 90 5 3]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).plate(5).italic().rim(6).around());
    reaches("draw::Look: a rim takes the plate's place, in any order", "text 'a' 0.1 0.2 [0.3 4 3 0 0 0 6 1]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).bold(700).font(VINCO_FONT_NARROW)), reaches("draw::Look: a font keeps the weight set before it", "text 'a' 0.1 0.2 [0.3 4 0 1 700 0 0 0]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).font(VINCO_FONT_NARROW).bold(700)), reaches("draw::Look: and the other way round", "text 'a' 0.1 0.2 [0.3 4 0 1 700 0 0 0]");
    draw::text("a", .1f, .2f, draw::Look(.3f, 4).bold(700).font(VINCO_FONT_NARROW, 0)), reaches("draw::Look: a font with a weight sets both", "text 'a' 0.1 0.2 [0.3 4 0 1 0 0 0 0]");
    draw::Look kept(.3f, 4);
    kept.centred();
    for (int i = 0; i < 2; ++i) draw::text("a", .1f, .2f, kept), reaches("draw::Look: good for many lines", "text 'a' 0.1 0.2 [0.3 4 1 0 0 0 0 0]");
    draw::polygon(g_xy, 3, 9), reaches("draw::polygon", "polygon (1.5 2 3) 3 9");
    draw::polygonBlend(g_xy, 3, 1, 2, .1f, .2f, .3f, .4f), reaches("draw::polygonBlend", "polygonBlend (1.5 2 3) 3 1 2 0.1 0.2 0.3 0.4");
    draw::image(3, {.1f, .2f, .3f, .4f}), reaches("draw::image: all of it", "image 3 [0.1 0.2 0.3 0.4] null 1");
    draw::image(3, {.1f, .2f, .3f, .4f}, .5f), reaches("draw::image: with an opacity", "image 3 [0.1 0.2 0.3 0.4] null 0.5");
    draw::image(3, {.1f, .2f, .3f, .4f}, {5, 6, 7, 8}), reaches("draw::image: a part", "image 3 [0.1 0.2 0.3 0.4] [5 6 7 8] 1");
    draw::image(3, {.1f, .2f, .3f, .4f}, {5, 6, 7, 8}, .9f), reaches("draw::image: a part with an opacity", "image 3 [0.1 0.2 0.3 0.4] [5 6 7 8] 0.9");
    g_all.clear();
    borderInCDraws(&h);
    check("the same calls from C", g_all == "fill [0.1 0.2 0.3 0.4] 270016742; text 'plain' 0.1 0.2 [0.03 4294967295 0 0 0 0 0 0]; "
                                             "text 'turned' 0.5 0.6 [0.03 4294967295 3 0 0 30 192 3]; image 3 [0.1 0.2 0.3 0.4] [5 6 7 8] 0.5; ", g_all);
}

// ---- layout ---------------------------------------------------------------------------------------------------------------------------
static void layout() {
    check("the whole table", sizeof(VincoHook) == 584 && borderInCSize == 584);
    check("the first function", offsetof(VincoHook, addScript) == 56);
    check("callNative, fill, freezeClock, log, watchNext, padStick, keepPicture, holdPictures, holdLights",
          offsetof(VincoHook, callNative) == 72 && offsetof(VincoHook, fill) == 160 && offsetof(VincoHook, freezeClock) == 280 &&
              offsetof(VincoHook, log) == 392 && offsetof(VincoHook, watchNext) == 464 && offsetof(VincoHook, padStick) == 472 &&
              offsetof(VincoHook, keepPicture) == 480 && offsetof(VincoHook, holdPictures) == 488 && offsetof(VincoHook, holdLights) == 496 &&
              offsetof(VincoHook, answerNative) == 504 && offsetof(VincoHook, limitShots) == 512 && offsetof(VincoHook, ownPixels) == 520 &&
              offsetof(VincoHook, padFeel) == 528 && offsetof(VincoHook, noteStep) == 536 && offsetof(VincoHook, padButtons) == 560 && offsetof(VincoHook, directStays) == 568 &&
              offsetof(VincoHook, mirrorHold) == 576 && sizeof(VincoMirrorHold) == 84 && sizeof(VincoMirrorHeld) == 68);
    const unsigned look[] = {sizeof(VincoTextLook), offsetof(VincoTextLook, height), offsetof(VincoTextLook, side), offsetof(VincoTextLook, degrees),
                             offsetof(VincoTextLook, flags), sizeof(VincoArea), sizeof(VincoPixels)}, wanted[] = {36, 4, 12, 24, 32, 16, 16};
    check("the records for drawing, in C++ and in C", std::equal(look, look + 7, wanted) && std::equal(look, look + 7, borderInCLook) &&
                                                               sizeof(vinco::draw::Look) == sizeof(VincoTextLook));
    unsigned end = 0;
    std::string hole;
    for (const Field& f : kFields) {
        const unsigned at = (end + f.bytes - 1) / f.bytes * f.bytes;
        if (hole.empty() && f.at != at) hole = f.name;
        end = f.at + f.bytes;
    }
    check("no field without a line in this test, and none out of order", hole.empty() && end == sizeof(VincoHook), hole);
    std::string differs;
    if (borderInCFields != kFieldCount) differs = "their number";
    for (unsigned i = 0; differs.empty() && i < kFieldCount; ++i)
        if (kFields[i].at != borderInC[i].at || kFields[i].bytes != borderInC[i].bytes) differs = kFields[i].name;
    check("a plugin in C sees every field at the same place", differs.empty(), differs);
    check("the numbers of the answers and flags",
          VINCO_VERSION == 1 && VINCO_KNOWN_BUILD == 1 && VINCO_ON_WINE == 2 && VINCO_CALL_DONE == 0 && VINCO_CALL_NOT_HERE == 1 &&
              VINCO_CALL_UNKNOWN == 2 && VINCO_CALL_CUT_OFF == 3 && VINCO_CALL_FAULT == 4 && VINCO_CALL_BAD_COUNT == 5);
    check("the numbers for texts", VINCO_TEXT_STARTS == 0 && VINCO_TEXT_CENTRED == 1 && VINCO_TEXT_ENDS == 2 && VINCO_TEXT_AROUND == 3 && VINCO_FONT_USUAL == 0 &&
                                       VINCO_FONT_NARROW == 1 && VINCO_FONT_NARROWER == 2 && VINCO_TEXT_ITALIC == 1 && VINCO_TEXT_PLATE == 2);
    check("the limits for drawing", VINCO_FEWEST_CORNERS == 3 && VINCO_MOST_CORNERS == 32 && VINCO_MOST_BLEND_CORNERS == 64 && VINCO_LEAST_PLACE == -4 &&
                                        VINCO_LARGEST_PLACE == 5 && VINCO_MOST_AROUND_BYTES == 400);
}

static void has() {
    vinco::hook = nullptr;
    check("has: no table yet", !vinco::has(&VincoHook::polygon));
    VincoHook h = writingTable();
    vinco::hook = &h;
    check("has: there", vinco::has(&VincoHook::polygon) && vinco::has(&VincoHook::watchNext) && VINCO_HAS(&h, polygon) && borderInCHas(&h));
    h.size = offsetof(VincoHook, polygon) + sizeof(h.polygon) - 1;
    check("has: an older hook ends inside of it", !vinco::has(&VincoHook::polygon) && !VINCO_HAS(&h, polygon) && !borderInCHas(&h));
    check("has: what lies before is still there", vinco::has(&VincoHook::text));
    h.size = offsetof(VincoHook, polygon) + sizeof(h.polygon);
    check("has: the last field of an older hook", vinco::has(&VincoHook::polygon) && !vinco::has(&VincoHook::polygonBlend) && borderInCHas(&h));
    h.size = sizeof h, h.polygon = nullptr;
    check("has: an empty field", !vinco::has(&VincoHook::polygon) && !VINCO_HAS(&h, polygon) && !borderInCHas(&h));
}

// ---- values -----------------------------------------------------------------------------------------------------------------------------
static void values() {
    Entity none;
    check("an entity starts as none", !none.valid() && none == Entity{} && none.a == 0 && none.b == 0);
    check("one number is enough to be one", Entity{0, 1}.valid() && Entity{1, 0}.valid() && Entity{1, 2} != Entity{1, 3} && Entity{1, 2} == Entity{1, 2});
    const Vector3 v{1, 2, 3};
    check("a vector starts at 0 and may be written with three numbers", v.x == 1 && v.y == 2 && v.z == 3 && v._w == 0 && Vector3{}.x == 0);
    struct Behind { char c; Entity e; Vector3 v; };
    check("a structure keeps its size", sizeof(Behind) == 33);

    struct Long { uint64_t cells[3]; };
    struct { char aside; Out<int> number; char between; Out<Vector3> at; Out<bool> yes; } o;
    check("targets lie on 16 and have 16 bytes at least",
          o.number.cell() % 16 == 0 && o.at.cell() % 16 == 0 && o.yes.cell() % 16 == 0 && sizeof(Out<bool>) == 16 && sizeof(Out<Vector3>) == 16 &&
              sizeof(Out<Long>) == 32);
    check("targets start at 0", o.number.value() == 0 && o.at.value().z == 0 && !o.yes.value());
    const float written[4] = {4, 5, 6, 7};
    std::memcpy(reinterpret_cast<void*>(o.at.cell()), written, 16);
    std::memcpy(reinterpret_cast<void*>(o.number.cell()), written, 16);  // the game writes 16 bytes for a number as well
    check("what the game wrote", o.at.value().x == 4 && o.at.value().z == 6 && o.number.value() == 0x40800000);
    reinterpret_cast<uint32_t*>(o.yes.cell())[0] = 0xFFFFFF00u;
    check("a bool: only its lowest byte", !o.yes.value());
    *reinterpret_cast<unsigned char*>(o.yes.cell()) = 2;
    check("a bool that is not 0 or 1", o.yes.value());
    Out<Entity> ref(Entity{8, 9});
    check("a target with a first value", ref.value() == Entity{8, 9} && reinterpret_cast<const uint64_t*>(ref.cell())[1] == 9);
}

// ---- calls of natives ---------------------------------------------------------------------------------------------------------------------
static struct Told {
    uint64_t id = 0, cells[40] = {};
    int count = -1, calls = 0;
} g_told;
static uint64_t g_result[16];
static int g_code = 0;
static uint32_t g_fault = 0;

static int tellingCall(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault) {
    const int calls = g_told.calls;
    g_told = {}, g_told.id = id, g_told.count = count, g_told.calls = calls + 1;
    for (int i = 0; i < 16; ++i) result[i] = 0;
    if (count < 0 || count > 32) return VINCO_CALL_BAD_COUNT;
    for (int i = 0; i < count; ++i) g_told.cells[i] = cells[i];
    if (fault) *fault = g_code == VINCO_CALL_FAULT ? g_fault : 0;
    if (g_code) return g_code;
    for (int i = 0; i < 16; ++i) result[i] = g_result[i];
    return VINCO_CALL_DONE;
}
static bool told(std::initializer_list<uint64_t> cells) {
    if (g_told.count != static_cast<int>(cells.size())) return false;
    int i = 0;
    for (const uint64_t c : cells)
        if (g_told.cells[i++] != c) return false;
    return true;
}
template <class T>
static uint64_t bits(T v) {
    uint64_t c = 0;
    std::memcpy(&c, &v, sizeof v);
    return c;
}

static void invoking() {
    VincoHook h = vtest::makeHook();
    h.callNative = tellingCall;
    vinco::hook = &h;
    g_code = 0;
    std::memset(g_result, 0, sizeof g_result);

    vh::invoke<void>(0x1122334455667788ull);
    check("invoke: the id and no cell", g_told.id == 0x1122334455667788ull && told({}));
    vh::invoke<void>(1, -1, 1.5f, true, false, BOOL(1), Hash(0xFFFFFFFFu), int64_t(-1), uint8_t(200), Any(5), 2.5, nullptr);
    check("invoke: one cell each, the rest of it zero",
          told({0xFFFFFFFFull, bits(1.5f), 1, 0, 1, 0xFFFFFFFFull, ~0ull, 200, 5, bits(2.5), 0}));
    const char* text = "word";
    enum class Kind : int { A, B };
    vh::invoke<void>(1, text, Kind::B, "literal", g_xy);
    check("invoke: texts, addresses, enums", g_told.count == 4 && g_told.cells[0] == bits(text) && g_told.cells[1] == 1 && g_told.cells[2] != 0 &&
                                                 !std::strcmp(reinterpret_cast<const char*>(g_told.cells[2]), "literal") && g_told.cells[3] == bits(&g_xy[0]));
    const Vector3 at{1, 2, 3};
    vh::invoke<void>(1, Entity{21, 22}, 5, at, 6.f);
    check("invoke: an entity and a vector take two cells", told({21, 22, 5, bits(1.f) | bits(2.f) << 32, bits(3.f), bits(6.f)}));
    struct Three { float a, b, c; };
    vh::invoke<void>(1, Three{1, 2, 3}, 9);
    check("invoke: 12 bytes take two cells", told({bits(1.f) | bits(2.f) << 32, bits(3.f), 9}));

    g_result[0] = 0xFFFFFFFFFFFFFFFEull;
    check("invoke: an int comes back sign-extended", vh::invoke<int>(1) == -2);
    check("invoke: 64 bits stay whole", vh::invoke<uint64_t>(1) == 0xFFFFFFFFFFFFFFFEull && vh::invoke<Hash>(1) == 0xFFFFFFFEu);
    g_result[0] = 0x12345600ull;
    check("invoke: a bool is only its lowest byte", !vh::invoke<bool>(1));
    g_result[0] = 0xAAAAAA02ull;
    check("invoke: a bool that is 2", vh::invoke<bool>(1));
    static_assert(std::is_same_v<decltype(ENTITY::DOES_ENTITY_EXIST(Entity{})), BOOL>);
    check("natives.h: TRUE for a yes that is 2", ENTITY::DOES_ENTITY_EXIST(Entity{3, 4}) == TRUE && told({3, 4}));
    g_result[0] = 0xAAAAAA00ull;
    check("natives.h: FALSE for a no with something else behind its byte", ENTITY::DOES_ENTITY_EXIST(Entity{3, 4}) == FALSE);
    g_result[0] = bits(-7.25f);
    check("invoke: a float", vh::invoke<float>(1) == -7.25f);
    g_result[0] = bits(text);
    check("invoke: a text", vh::invoke<const char*>(1) == text);
    g_result[0] = 31, g_result[1] = 32;
    check("invoke: an entity", vh::invoke<Entity>(1) == Entity{31, 32});
    g_result[0] = bits(1.f) | bits(2.f) << 32, g_result[1] = bits(3.f);
    const Vector3 back = vh::invoke<Vector3>(1, Entity{1, 2}, FALSE);
    check("invoke: a vector", back.x == 1 && back.y == 2 && back.z == 3 && told({1, 2, 0}));
    check("invoke: done", vinco::lastCall == VINCO_CALL_DONE && vinco::lastFault == 0 && nativeLastFault() == 0);

    const Entity e{1, 2};
    vh::invoke<void>(1, e, e, e, e, e, e, e, e, e, e, e, e, e, e, e, e);
    check("invoke: 32 cells go through", g_told.count == 32 && vinco::lastCall == VINCO_CALL_DONE);
    g_result[0] = 7;
    const int refused = vh::invoke<int>(1, e, e, e, e, e, e, e, e, e, e, e, e, e, e, e, e, 1);
    check("invoke: 33 are refused, not cut", refused == 0 && g_told.count == 33 && vinco::lastCall == VINCO_CALL_BAD_COUNT && nativeLastFault() == 5);

    std::string wrong;
    for (const int code : {1, 2, 3, 4}) {
        g_code = code, g_fault = 0xC0000005u;
        const Entity nothing = vh::invoke<Entity>(1);
        if (nothing.valid() || vinco::lastCall != code || nativeLastFault() != (code == 4 ? static_cast<int>(0xC0000005u) : code)) wrong += std::to_string(code);
    }
    check("invoke: every way to fail gives zero and says which", wrong.empty(), wrong);
    g_fault = 0;
    vh::invoke<void>(1);
    check("a fault without a code still counts as one", nativeLastFault() == VINCO_CALL_FAULT);
    g_code = 0;
    vh::invoke<void>(1);
    check("a good call clears it", nativeLastFault() == 0 && vinco::lastFault == 0);
}

static void rawCalls() {
    VincoHook h = vtest::makeHook();
    h.callNative = tellingCall;
    vinco::hook = &h;
    g_code = 0;
    for (int i = 0; i < 16; ++i) g_result[i] = 100u + i;
    nativeInit(77);
    nativePush64(1), nativePush64(~0ull);
    vh::push(Entity{3, 4}), vh::push(-1), vh::push(true), vh::push(2.f), vh::push(Any(9)), vh::push(Vector3{1, 2, 3});
    const uint64_t* r = nativeCall();
    check("raw: the cells in their order", g_told.id == 77 && told({1, ~0ull, 3, 4, 0xFFFFFFFFull, 1, bits(2.f), 9, bits(1.f) | bits(2.f) << 32, bits(3.f)}));
    check("raw: all 16 cells of the result", r && r[0] == 100 && r[15] == 115 && nativeLastFault() == 0);
    nativeInit(78);
    r = nativeCall();
    check("raw: the next call starts empty", g_told.id == 78 && told({}));
    nativeInit(79);
    for (int i = 0; i < 32; ++i) nativePush64(i);
    nativeCall();
    check("raw: 32 cells", g_told.count == 32 && g_told.cells[31] == 31 && nativeLastFault() == 0);
    nativeInit(80);
    for (int i = 0; i < 200; ++i) nativePush64(i);
    r = nativeCall();
    check("raw: more are refused, and nothing is written behind the block", g_told.count > 32 && nativeLastFault() == VINCO_CALL_BAD_COUNT && r[0] == 0 && r[15] == 0);
    g_code = VINCO_CALL_CUT_OFF;
    nativeInit(81);
    r = nativeCall();
    check("raw: a native that is cut off says so", r && r[0] == 0 && nativeLastFault() == VINCO_CALL_CUT_OFF);
    g_code = 0;
}

// ---- the calls that wait ---------------------------------------------------------------------------------------------------------------------
static struct Tasks {
    uint32_t ticket = 5;
    int readyAfter = 0, end = 2;      // so many ticks under way, then this state
    int ticks = 0, asked = 0, early = 0;
    std::vector<int> kept;            // in which ticks the picture was asked to stay
    VincoRef made = {51, 52};
} g_tasks;
template <class... A>
static uint32_t started(const char* field, A... args) {  // writes down what was asked for; more than one start shows as well
    g_seen += field;
    ((g_seen += " " + show(args)), ...);
    return g_tasks.ticket;
}

static VincoHook taskTable() {
    VincoHook h = vtest::makeHook();
    h.callNative = tellingCall;
    h.wait = [](uint32_t ms) {
        ++g_tasks.ticks;
        if (ms) g_tasks.early += 1000;
    };
    h.startPed = [](uint64_t model, const float* at, float heading) { return started("startPed", model, at, heading); };
    h.startVehicle = [](uint64_t model, const float* at, float heading) { return started("startVehicle", model, at, heading); };
    h.startObject = [](uint64_t model, const float* at) { return started("startObject", model, at); };
    h.startGive = [](const VincoRef* ped, uint32_t weapon) { return started("startGive", ped, weapon); };
    h.keepPicture = [] { if (g_tasks.kept.empty() || g_tasks.kept.back() != g_tasks.ticks) g_tasks.kept.push_back(g_tasks.ticks); };
    h.taskState = [](uint32_t ticket, VincoRef* out) {
        if (++g_tasks.asked > g_tasks.ticks) ++g_tasks.early;  // asked before the game had a tick for it
        if (ticket != g_tasks.ticket) return 3;
        if (g_tasks.ticks <= g_tasks.readyAfter) return 1;
        if (g_tasks.end == 2 && out) *out = g_tasks.made;
        return g_tasks.end;
    };
    return h;
}

static void waitingCalls() {
    static_assert(std::is_same_v<decltype(::spawnPed), BOOL(uint64_t, Vector3, float, Ped*)> &&
                  std::is_same_v<decltype(::spawnVehicle), BOOL(uint64_t, Vector3, float, Vehicle*)> &&
                  std::is_same_v<decltype(::spawnObject), BOOL(uint64_t, Vector3, Object*)> && std::is_same_v<decltype(::giveWeapon), BOOL(Ped, uint32_t)>);
    const VincoHook h = taskTable();
    vinco::hook = &h;
    const Vector3 at{1, 2, 3};
    const Entity before{1, 1}, owner{10, 11};
    std::memset(g_result, 0, sizeof g_result);
    struct Row { const char* what; int kind; const char* asks; };
    for (const Row row : {Row{"spawnPed", 0, "startPed 18446744073709551615 (1 2 3) 0.5"}, Row{"spawnVehicle", 1, "startVehicle 8 (1 2 3) 0.25"},
                          Row{"spawnObject", 2, "startObject 9 (1 2 3)"}, Row{"giveWeapon", 3, "startGive <10 11> 4294967295"}}) {
        const auto run = [&](Entity* out) {
            return row.kind == 0 ? spawnPed(~0ull, at, .5f, out) : row.kind == 1 ? spawnVehicle(8, at, .25f, out)
                 : row.kind == 2 ? spawnObject(9, at, out) : giveWeapon(owner, ~0u);
        };
        const std::string name = std::string(row.what) + ": ";
        const bool thing = row.kind != 3;
        Entity out = before;

        g_tasks = {}, g_tasks.readyAfter = 12, g_told = {};
        vinco::lastCall = VINCO_CALL_CUT_OFF, g_seen.clear();
        check(name + "done after some ticks", run(&out) == TRUE && g_tasks.ticks == 13 && !g_tasks.early && (!thing || out == Entity{51, 52}), std::to_string(g_tasks.ticks));
        check(name + "one start, of its own kind and with what it was given", g_seen == row.asks, g_seen);
        check(name + "the picture stays in the tick of the asking, in each one it waits in and in the last", g_tasks.kept.size() == 14 && g_tasks.kept.back() == 13, std::to_string(g_tasks.kept.size()));
        if (row.kind == 0) check(name + "a new person is made visible", g_told.calls == 1 && g_told.id == 0x37B27ED0E86B4B03ull && told({51, 52, 1}));
        else check(name + "calls no native", g_told.calls == 0);
        check(name + "leaves the answer of the last native alone", vinco::lastCall == VINCO_CALL_CUT_OFF);
        g_tasks = {};
        if (thing) check(name + "the thing is not asked for", run(nullptr) == TRUE);

        out = before, g_tasks = {}, g_tasks.ticket = 0, g_told = {};
        check(name + "refused: at once, nothing written", run(&out) == FALSE && g_tasks.ticks == 0 && g_tasks.kept.empty() && g_tasks.asked == 0 && out == before && !g_told.calls);
        g_tasks = {}, g_tasks.readyAfter = 3, g_tasks.end = 3;
        check(name + "failed: nothing written", run(&out) == FALSE && g_tasks.ticks == 4 && out == before && !g_told.calls);
        g_tasks = {}, g_tasks.readyAfter = 299;
        check(name + "the 300th tick is in time", run(&out) == TRUE && g_tasks.ticks == 300);
        out = before, g_told = {}, g_tasks = {}, g_tasks.readyAfter = 300;
        check(name + "given up after 300 ticks", run(&out) == FALSE && g_tasks.ticks == 300 && out == before && !g_told.calls, std::to_string(g_tasks.ticks));
    }

    Entity out = before;
    g_tasks = {}, g_tasks.readyAfter = 1;
    check("asyncState: under way, no thing yet", asyncState(5, &out) == 1 && out == Entity{});
    g_tasks.ticks = 2;
    check("asyncState: done", asyncState(5, &out) == 2 && out == Entity{51, 52});
    check("asyncState: unknown", asyncState(6, &out) == 3 && out == Entity{});
    check("asyncState: only the state", asyncState(5, nullptr) == 2);
}

// ---- the stand-in table, and the little of the hook that is written in inner.h -----------------------------------------------------------------
static void standIn() {
    const VincoHook h = vtest::makeHook();
    check("no function of the stand-in is missing", vtest::missingFunction(h) == 0, std::to_string(vtest::missingFunction(h)));
    VincoHook less = h;
    less.notify = nullptr;
    check("a missing one is found", vtest::missingFunction(less) == offsetof(VincoHook, notify));
    check("its facts", h.size == sizeof(VincoHook) && h.version == VINCO_VERSION && h.oldest <= h.version && h.oldest >= 1 && h.gameBuild == 1794606036u &&
                           !h.gameBase && !h.gameSize && h.hookVersion >= 0x010000);
    const std::filesystem::path home = h.folder, logs = h.logFolder;
    std::error_code e;
    check("its folders are there, as the real ones lie", std::filesystem::is_directory(home, e) && std::filesystem::is_directory(logs, e) && logs.parent_path() == home &&
                                                             home.filename() == L"VINCO");
    check("a second one has the same", std::wstring(vtest::makeHook().folder) == h.folder);

    vinco::hook = &h;
    float x = -9, y = -9;
    POINT p;
    if (GetCursorPos(&p)) check("the pointer is where Windows says", overlayMousePosition(&x, &y) && x > -9 && y > -9);
    check("natives answer zero, tasks are refused", vh::invoke<int>(1, 2) == 0 && vinco::lastCall == VINCO_CALL_DONE && !spawnVehicleStart(1, {}, 0) &&
                                                        !spawnPed(1, {}, 0, nullptr) && !giveWeapon({}, 1) && asyncState(1, nullptr) == 3);
    char path[600] = "x";
    const uint32_t need = getRunLogPath("VINCO_Console", path, 0);
    check("a path that does not fit: only its length", need > 20 && path[0] == 'x');
    check("the path of a log", getRunLogPath("VINCO_Console", path, sizeof path) == need && std::strlen(path) + 1 == need &&
                                   std::filesystem::u8path(path).parent_path() == logs);
    check("no path for an unusable name", !getRunLogPath("", path, sizeof path) && !getRunLogPath(nullptr, path, 9) && !getRunLogPath("..\\a", path, sizeof path) &&
                                              !getRunLogPath(std::string(128, 'a').c_str(), path, sizeof path));
    std::memset(path, 'x', sizeof path);
    vhTraceNatives("*", path, sizeof path);
    check("texts are closed", path[0] == 0 && getHookReport(path, 1) == 1 && getLastCrashReport(path, 1) == 0 && vhTraceNext(0, path, 1) == 0 && !vhTraceActive());
    check("pictures have numbers of their own", createTexture("a.png") != createTexture("a.png") && createTexture("") == -1 && createBitmapTexture() > 0);
}

// A test that crashes or is stopped cannot clear up: the next program does. Tried in a %TEMP% of its own, so that nobody else sweeps there.
static HANDLE again(const wchar_t* word, DWORD* code) {  // this program once more; the process it was, over but still held
    wchar_t self[1024] = L"";
    GetModuleFileNameW(nullptr, self, 1024);
    std::wstring line = L"\"" + std::wstring(self) + L"\" " + word;
    STARTUPINFOW start = {sizeof start};
    PROCESS_INFORMATION made = {};
    *code = ~0u;
    if (!CreateProcessW(self, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &start, &made)) return nullptr;
    CloseHandle(made.hThread);
    if (WaitForSingleObject(made.hProcess, 60000) == WAIT_OBJECT_0) GetExitCodeProcess(made.hProcess, code);
    else TerminateProcess(made.hProcess, 99);
    return made.hProcess;
}
static int child(const std::string& word) {
    const std::filesystem::path logs = vtest::makeHook().logFolder;
    if (FILE* f = _wfopen((logs / L"a.log").c_str(), L"w")) std::fputs("a line", f), std::fclose(f);
    if (word == "stops") ExitProcess(3);  // no destructor runs
    return 0;
}
static void leftovers() {
    const vtest::TempFolder temp("vinco-border");
    std::wstring were[2];
    const wchar_t* const names[2] = {L"TMP", L"TEMP"};
    for (int i = 0; i < 2; ++i) {
        were[i].resize(32768);
        were[i].resize(GetEnvironmentVariableW(names[i], were[i].data(), 32768));
        SetEnvironmentVariableW(names[i], temp.path().c_str());
    }
    const auto here = [&](const std::string& name) { std::error_code e; return std::filesystem::exists(temp.path() / name, e); };
    const auto make = [&](const std::string& name) { std::filesystem::create_directories(temp.path() / name / "VINCO" / "logs"); };
    DWORD code = 0;
    const HANDLE stopped = again(L"stops", &code);
    const std::string left = "vinco-hook-" + std::to_string(stopped ? GetProcessId(stopped) : 0) + "-0";
    check("a program that is stopped leaves its folder", code == 3 && here(left + "/VINCO/logs/a.log"), left + ", code " + std::to_string(code));

    const std::string never = "vinco-hook-4294967292-12", mine = "vinco-hook-" + std::to_string(GetCurrentProcessId()) + "-0";
    const std::string others[] = {mine, "vinco-hook-4-0" /* Windows itself */, "vinco-hook-notes", "vinco-hook-4294967292", "vinco-hook-4294967292-",
                                  "vinco-hook-4294967292-0b", "vinco-hook-4294967292x0", "vinco-hook--0", "vinco-hook-4294967296-0", "vinco-hook- 4294967292-0", "other-4294967292-0"};
    make(never);
    for (const std::string& o : others) make(o);
    temp.put("vinco-hook-4294967292-1", "a file");
    const HANDLE next = again(L"ends", &code);
    const std::string its = "vinco-hook-" + std::to_string(next ? GetProcessId(next) : 0) + "-0";
    check("the next program takes it away, and its own", code == 0 && !here(left) && !here(its), "code " + std::to_string(code));
    check("also when nobody knows the process any more", !here(never));
    std::string gone;
    for (const std::string& o : others)
        if (!here(o + "/VINCO/logs")) gone += " " + o;
    check("a running program keeps its folder, and other names stay", gone.empty() && temp.read("vinco-hook-4294967292-1") == "a file", gone);
    for (const HANDLE h : {stopped, next})
        if (h) CloseHandle(h);
    for (int i = 0; i < 2; ++i) SetEnvironmentVariableW(names[i], were[i].empty() ? nullptr : were[i].c_str());
}

// ---- hook.h says from which thread a function may be called: what the menu calls from threads of its own has to say "any thread" --------------
static void threadsInHeader(const char* path) {
    std::ifstream in(path, std::ios::binary);
    const std::string text(std::istreambuf_iterator<char>(in), {});
    std::set<std::string> any;
    std::string missing;
    for (const Field& f : kFields) {
        const size_t at = text.find("(*" + std::string(f.name) + ")(");
        if (f.at < offsetof(VincoHook, addScript)) continue;
        if (at == std::string::npos) missing += std::string(" ") + f.name;
        else if (const size_t say = text.find("any thread", at); say < text.find('\n', at)) any.insert(f.name);
    }
    check("hook.h has a line for each function", missing.empty(), missing);
    const std::set<std::string> expected = {"addScript", "hasNative", "addKeys", "dropKeys", "keyDown", "blockInputFor", "mouseMode", "mousePosition", "mouseWheel",
                                            "textureFile", "textureBitmap", "textureUpdate", "textureFree", "sharp", "notify", "notifyPlace", "log", "logPath",
                                            "setDoing", "watchNext"};
    std::string differs;
    for (const Field& f : kFields)
        if (any.count(f.name) != expected.count(f.name)) differs += std::string(" ") + f.name;
    check("these may be called from any thread, the others from a script only", differs.empty(), differs);
}

static void innerParts() {
    char out[6] = "?????";
    check("giveText: no room, only the need", vinco::giveText("12345", out, 5) == 6 && out[0] == '?' && vinco::giveText("12345", nullptr, 100) == 6);
    check("giveText: room to the byte", vinco::giveText("12345", out, 6) == 6 && !std::strcmp(out, "12345"));
    check("giveText: an empty text", vinco::giveText("", out, 1) == 1 && out[0] == 0);
    check("the block a handler gets", sizeof(vinco::NativeCall) == 24 && offsetof(vinco::NativeCall, cells) == 0);
    check("a thread is not ours until a tick says so", !vinco::ours);
}

int main(int count, char** args) {
    if (count != 2) return std::puts("bordertest <sdk/vinco/hook.h>"), 2;
    if (const std::string word = args[1]; word == "stops" || word == "ends") return child(word);
    layout();
    has();
    values();
    names();
    drawing();
    invoking();
    rawCalls();
    waitingCalls();
    standIn();
    leftovers();
    threadsInHeader(args[1]);
    innerParts();
    vinco::hook = nullptr;
    return vtest::finish("bordertest");
}
#endif
