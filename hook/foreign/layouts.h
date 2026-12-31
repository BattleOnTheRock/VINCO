// What plugins for VISE and ScriptHook VI expect of their host: the order, the size and the meaning of the fields, as their public headers give
// them (docs/COMPATIBILITY.md names the releases). Only facts of the binary interface are the same; names and words are ours.
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace vinco::foreign {

struct Ref { uint64_t a = 0, b = 0; };                // a ped, vehicle or object
struct Place { float x = 0, y = 0, z = 0, w = 0; };

// ---- ViceHook ------------------------------------------------------------------------------------------------------------------
using MainFn = void (*)();
using KeyFn = void (*)(DWORD key, WORD repeats, BYTE scan, BOOL extended, BOOL alt, BOOL wasDown, BOOL isUp);
using EventFn = void (*)(const char* name, const char* json, void* user);
using RowFn = void (*)(int page, int item, int value, void* user);
struct MouseState { uint32_t size; float x, y; BOOL inside; uint32_t buttons; int32_t wheel; };
static_assert(sizeof(MouseState) == 24);
struct RowMade { uint32_t size; int kind; const char *label, *options; int value, min, max, step, link; RowFn used; void* user; };
static_assert(sizeof(RowMade) == 64);

// ---- VISE, table 1.8 -----------------------------------------------------------------------------------------------------------
namespace vise {
enum Answer : int { kOk, kBadArgument, kOtherVersion, kNotSupported, kAlready, kNoMemory, kNotFound, kUnavailable, kInternal };
struct Text { const char* data; size_t size; };
struct Handle { uint32_t id, generation; };
using TickFn = void (*)(void* user, double seconds);
using PageFn = void (*)(void* user);
using HeardFn = void (*)(void* user, Text name, Text json);
using ScriptFn = void (*)(void* user);
using PressFn = void (*)(void* user, uint32_t key, int32_t down, uint32_t with);
struct Pen {
    uint32_t size; void* ctx; float width, height;
    void (*rect)(void*, float x, float y, float w, float h, float r, float g, float b, float a, float round);
    void (*frame)(void*, float x, float y, float w, float h, float r, float g, float b, float a, float round, float thick);
    void (*line)(void*, float x1, float y1, float x2, float y2, float r, float g, float b, float a, float thick);
    void (*text)(void*, float x, float y, Text text, float scale, float r, float g, float b, float a, int32_t side);
    void (*measure)(void*, Text text, float scale, float* w, float* h);
    void (*textPx)(void*, float x, float y, Text text, float px, int32_t weight, float r, float g, float b, float a, int32_t side);
    void (*measurePx)(void*, Text text, float px, int32_t weight, float* w, float* h);
};
using HudFn = void (*)(void* user, const Pen* pen);
struct Call { uint32_t size, count, returned, flags; uint64_t cell[32], result[4]; };
static_assert(sizeof(Call) == 304);
struct Image { uint32_t size, stamp; uint64_t base, bytes; Text build; };
struct Host {
    uint32_t size; uint16_t major, minor; void* ctx;
    void (*log)(void*, int level, Text);
    Answer (*addTick)(void*, TickFn, void* user, Handle*);
    Answer (*dropTick)(void*, Handle);
    Answer (*can)(void*, Text name, int32_t* yes);
    Answer (*addPage)(void*, Text tab, PageFn, void* user, Handle*);
    Answer (*dropPage)(void*, Handle);
    Answer (*callNative)(void*, uint64_t id, Call*);
    Answer (*callInterface)(void*, uint32_t type, uint32_t slot, Call*);
    Answer (*nativeId)(void*, Text name, uint64_t* id);
    Answer (*menuOpen)(void*, int32_t* open);
    Answer (*image)(void*, Image*);
    Answer (*listen)(void*, Text name, HeardFn, void* user, Handle*);
    Answer (*unlisten)(void*, Handle);
    Answer (*emit)(void*, Text name, Text json, uint32_t flags);
    Answer (*addScript)(void*, ScriptFn, void* user, Handle*);
    Answer (*dropScript)(void*, Handle);
    Answer (*wait)(void*, double ms);
    Answer (*addHud)(void*, HudFn, void* user, Handle*);
    Answer (*dropHud)(void*, Handle);
    Answer (*addKey)(void*, PressFn, void* user, Handle*);
    Answer (*dropKey)(void*, Handle);
    Answer (*addPause)(void*, const void*, Handle*);
    Answer (*dropPause)(void*, Handle);
    Answer (*pausePage)(void*, Handle, int32_t);
    Answer (*pauseBack)(void*, Handle);
    Answer (*addHook)(void*, const void*, Handle*);
    Answer (*dropHook)(void*, Handle);
    Answer (*readLog)(void*, uint64_t after, void (*line)(void*, uint64_t, int, Text), void* user, uint64_t* last);
};
static_assert(sizeof(Host) == 16 + 28 * 8);
struct Info { uint32_t size; uint16_t major, minor; Text name, version, author; };
using InitFn = Answer (*)(const Host*, Info*);
using EndFn = void (*)(const Host*);
}  // namespace vise

// ---- ScriptHook VI, table 1.14 -------------------------------------------------------------------------------------------------
namespace shvi {
enum Answer : int { kOk = 0, kBadArgument = -1, kNotReady = -2, kBlocked = -3, kUnsupported = -4, kOtherVersion = -5, kFailed = -6 };
using Fn = void (*)(void* user);
using PressFn = void (*)(uint32_t key, int down, void* user);
struct Host {
    uint32_t size; uint16_t major, minor;
    void (*log)(const char*);
    const char* (*gameName)();
    uint32_t (*gameBuild)();
    int (*isBlocked)();
    int (*addScript)(void* module, Fn, void* user);
    void (*dropModule)(void* module);
    void (*wait)(uint32_t ms);
    void (*nativeInit)(uint64_t);
    void (*nativePush)(uint64_t);
    uint64_t* (*nativeCall)();
    uint64_t* (*globalPtr)(int32_t);
    int (*addKey)(PressFn, void* user);
    int (*addTick)(void* module, Fn, void* user);
    int (*worldGetAll)(uint32_t kind, Ref*, int most);
    void* (*entityPtr)(const Ref*);
    void* (*staticPtr)(uint32_t, uint32_t, uint32_t);
    int (*addPresent)(void*, void* user);
    int (*dropPresent)(void*, void* user);
    int (*nativeExists)(uint64_t);
    int (*callProgram)(uint32_t, uint32_t, const uint64_t*, uint32_t, uint64_t*, uint32_t);
    int (*pin)(uint64_t, uint64_t*);
    int (*unpin)(uint64_t);
    int (*subtitle)(const char*, int32_t ms);
    int (*subtitleEnd)();
    int (*help)(const char*, int32_t ms, uint64_t* id);
    int (*helpEnd)(uint64_t id);
    int (*contextEnter)(uint32_t);
    int (*contextLeave)();
    int (*nativeTask)(uint64_t, uint64_t, const uint64_t*, uint32_t, uint64_t*);
    int (*taskDone)(uint64_t, int32_t*);
    int (*ownerTick)();
    int (*blockInput)(uint32_t what);
    int (*notify)(const char*, int32_t ms);
    int (*loadPicture)(void* module, const char* path, uint32_t* id);
    int (*drawPicture)(uint32_t id, float x, float y, float w, float h, uint32_t rgba);
    int (*createPed)(uint64_t model, float x, float y, float z, float heading, uint32_t ms, Ref*);
    void* (*gameImage)(size_t* size);
    void* (*gameFind)(const char*, uint32_t*);
    int (*gameCall)(void*, uint32_t, const uint64_t*, uint32_t, uint64_t*);
    int (*gameHook)(void*, void*, void*, void**);
    int (*gameUnhook)(void*);
};
static_assert(sizeof(Host) == 8 + 41 * 8);
using LoadFn = int (*)(const Host*);
using UnloadFn = void (*)();
}  // namespace shvi

}  // namespace vinco::foreign
