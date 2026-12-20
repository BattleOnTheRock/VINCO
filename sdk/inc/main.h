// ViceHook SDK: the functions ViceHook.dll exports to plugins (.asi).
//
// The shape follows Script Hook V's SDK on purpose: register a script, loop
// with WAIT, call natives by their 64-bit id. Link against ViceHook.lib.
#pragma once
#include <windows.h>
#include <cstdint>
#include "types.h"

#ifdef VICEHOOK_BUILDING
#define VH_API extern "C" __declspec(dllexport)
#else
#define VH_API extern "C" __declspec(dllimport)
#endif

// ---- Scripts --------------------------------------------------------------
// A script's main function runs as a fiber on the game's script update
// thread. It must loop forever and call scriptWait() every iteration.
VH_API void scriptRegister(HMODULE module, void (*main)());
VH_API void scriptUnregister(HMODULE module);
// Called by the loader on its tick/reload thread after plugin fibers have stopped
// and before FreeLibrary, outside DllMain. Use it to stop and join plugin workers.
VH_API void scriptSetUnloadCallback(HMODULE module, void (*callback)());
// Gives the frame back to the game; resumes after at least `ms` milliseconds
// (0 = next frame). Only valid inside a script's main fiber.
VH_API void scriptWait(DWORD ms);
#define WAIT(ms) scriptWait(ms)

// ---- Natives --------------------------------------------------------------
// Natives are called by their 64-bit id (see natives.h). Only from a script
// fiber. nativeCall returns the result cells (up to 16).
VH_API void nativeInit(uint64_t id);
VH_API void nativePush64(uint64_t cell);
VH_API uint64_t* nativeCall();
// TRUE when the id was found in the running game.
VH_API BOOL nativeExists(uint64_t id);

// ---- Keyboard and pad -----------------------------------------------------
// Called on the script thread for each key transition while the game window
// has focus. Same signature as Script Hook V's KeyboardHandler. Xbox pad
// buttons (XInput, any slot) arrive here too, as VK_GAMEPAD_A ... VK_GAMEPAD_VIEW
// (winuser.h): A B X Y, the shoulders, the triggers, the d-pad, Menu and View.
// No keys reach plugins while ViceHook's console is open.
typedef void (*KeyboardHandler)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended,
                                BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);
VH_API void keyboardHandlerRegister(KeyboardHandler handler);
VH_API void keyboardHandlerUnregister(KeyboardHandler handler);
// Keeps input from the game for this frame: call it every frame you need it
// (it lapses on its own). The game reads the keyboard through VIctory, which
// is blocked for every key; for pads the d-pad, A, B, X, Y and the shoulders are blocked (X, Y and the
// shoulders since VINCO 0.8.3), for Xbox pads read through XInput and pads the layer reads through SDL 3.
#define VH_BLOCK_KEYBOARD 1
#define VH_BLOCK_PAD_NAV 2
#define VH_BLOCK_MOUSE 4
// Only the left mouse button's press (GetAsyncKeyState(VK_LBUTTON) and raw-input LEFT_BUTTON_DOWN); releases,
// motion and the other buttons pass. Used to keep a left click from reaching the game (e.g. as the accelerator).
#define VH_BLOCK_LEFT_CLICK 8
// Only the pad's d-pad up (XInput), e.g. to keep the phone closed.
#define VH_BLOCK_PAD_DPAD_UP 16
VH_API void blockGameInput(uint32_t what);
// Keeps one virtual key (1..255) from the game for this frame; call it every frame you need it (it lapses like
// blockGameInput). The other keys pass.
VH_API void blockGameKey(int vk);
// Freeze mission timers: the game scripts' GET_GAME_TIMER stops (plugins keep the real clock); on release it goes
// on from the frozen value. FALSE when the clock could not be hooked.
VH_API BOOL setScriptClockFrozen(BOOL frozen);

// ---- Overlay drawing ------------------------------------------------------
// GTA VI has no script drawing natives, so ViceHook draws a 2D overlay on top
// of the game window. Coordinates are 0..1 of the window, origin top left.
// Draw every frame you want it shown; the list is cleared each frame.
// rgba = 0xRRGGBBAA (alpha 0 = skip, anything else is drawn).
VH_API void drawRect(float x, float y, float w, float h, uint32_t rgba);
// size: text height as a fraction of window height. align: 0 left, 1 centre, 2 right.
VH_API void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align);
// A filled, anti-aliased polygon of COUNT points (3..32): xy = x0, y0, x1, y1, ... in 0..1 of the window.
// Since VINCO 2026-12-20 (older ViceHook.dll builds lack it: look it up with GetProcAddress).
VH_API void drawPolygon(const float* xy, int count, uint32_t rgba);
// A PNG, JPEG, BMP, GIF or TIFF file; a relative path is relative to ViceHook's
// folder. Returns a texture id for drawImage, or -1 when the file isn't there.
// Load once, draw every frame.
VH_API int createTexture(const char* utf8Path);
// h <= 0 keeps the image's aspect ratio. opacity 0..1.
VH_API void drawImage(int texture, float x, float y, float w, float h, float opacity);
// Draws part of a texture (an atlas tile): srcX/srcY/srcW/srcH in texture
// pixels. h <= 0 keeps the tile's aspect ratio. Use one atlas PNG per page
// instead of one texture per thumbnail.
VH_API void drawImageRegion(int texture, float x, float y, float w, float h, int srcX, int srcY, int srcW, int srcH,
                            float opacity);
// Frees the decoded copy of a texture once it is no longer drawn (e.g. an atlas
// page that scrolled out of view). The id stays valid; drawing it again reloads it.
VH_API void unloadTexture(int texture);
// A message in the corner of the screen for a few seconds; up to five stack.
// Any thread.
VH_API void showNotification(const char* utf8);

// ---- Spawning -------------------------------------------------------------
// Creates an object, vehicle or ped and waits for it (a few frames): only from a script fiber, as it calls
// scriptWait. Model keys are the game's 64-bit keys (GET_ENTITY_MODEL in the console shows one), not 32-bit
// hashes. FALSE when the game refused it or this game build is unknown; ViceHook.log says why.
VH_API BOOL spawnObject(uint64_t modelKey, Vector3 pos, Object* out);
VH_API BOOL spawnVehicle(uint64_t modelKey, Vector3 pos, float heading, Vehicle* out);
VH_API BOOL spawnPed(uint64_t modelKey, Vector3 pos, float heading, Ped* out);
// Gives a ped one weapon, as the game's own weapon cheats do, and waits for it (a few frames): only from a script
// fiber. weaponKey is the 32-bit joaat of the uppercase WEAPONSPEC_* name (WEAPONSPEC_PISTOL_SERVICE_DEFAULT,
// 0x63701876, is the Duke 1922), the key HAS_PED_GOT_WEAPON and SET_CURRENT_PED_WEAPON take too. FALSE when the
// game refused it or this build is unknown; ViceHook.log says why. Ported from ViceHook 0.6.0.
VH_API BOOL giveWeapon(Ped ped, uint32_t weaponKey);
// The same two requests without waiting: they return a ticket at once (0: refused, or 96 are under way). asyncState tells
// how far it is: 1 running, 2 done (OUT has the new ped, which is hidden until SET_ENTITY_VISIBLE), 3 refused or unknown.
// Ask for a spawn ticket until it is 2 or 3, and use or delete the ped; a weapon ticket may be forgotten.
VH_API uint32_t giveWeaponStart(Ped ped, uint32_t weaponKey);
VH_API uint32_t spawnPedStart(uint64_t modelKey, Vector3 pos, float heading);
VH_API int asyncState(uint32_t ticket, Entity* out);

// ---- Vehicle parts --------------------------------------------------------
// Every look in this game is a part (paint, rims, tints, neon, liveries, body parts, performance parts), each a
// 32-bit id of the game's part catalogue. getVehicleParts writes the parts VEHICLE has now into OUT (at most CAP;
// the parts it came with, the ones from the game's shops, and the ones added since) and returns how many it has,
// or -1 when it can't tell (not a vehicle, unknown game build: ViceHook.log says why). addVehiclePart puts a part
// on as the add-a-part native (_0xF8D9720AB9633C40) does, replacing the part in its slot, and also takes the parts
// that native refuses (the ones a preset such as a paint, a neon kit or a trim stands for, which getVehicleParts
// lists). removeVehiclePart takes a part off, those too (the remove native _0xBAF45734DD937C4E refuses them). Both are
// FALSE when the id is not a part. A change shows a frame later. Script thread only. Ported from ViceHook 0.9.0: look them
// up with GetProcAddress to also run under older builds.
VH_API int getVehicleParts(Vehicle vehicle, uint32_t* out, int cap);
VH_API BOOL addVehiclePart(Vehicle vehicle, uint32_t part);
VH_API BOOL removeVehiclePart(Vehicle vehicle, uint32_t part);


// ---- Misc -----------------------------------------------------------------
// The game executable's PE timestamp (1794606036 = Xbox Series 1.0.2.1).
VH_API uint32_t getGameVersion();
// ViceHook's own version, 0xMMmmpp.
VH_API uint32_t getHookVersion();
// Writes a line to ViceHook.log.
VH_API void logLine(const char* utf8);
// Path (UTF-8) of this run's log file `baseName`: <ViceHook.dll folder>\ViceLogs\<baseName>_<date>_<time>.log,
// the same stamp as ViceHook's own log; the folder exists afterwards. Returns the bytes needed including the
// terminating zero (0 on error); `out` is filled only when `size` is large enough.
VH_API uint32_t getRunLogPath(const char* baseName, char* out, uint32_t size);
// Address of the mapped game image (for advanced plugins).
VH_API void* getGameBase();

// Since VINCO 0.8.2 (look them up with GetProcAddress: older ViceHook.dll files lack them).
// getHookReport: one line per hook ViceHook installed ("name<TAB>on|off<TAB>where"), UTF-8; returns the bytes
// needed including the 0, copies only when SIZE is enough. setBreadcrumb: what the plugin is doing now (a menu
// row, a Lua mod), written into a crash report if the game crashes. getCrashReportPath: the last crash report of
// an earlier run beside the logs (empty when there is none).
VH_API uint32_t getHookReport(char* out, uint32_t size);
VH_API void setBreadcrumb(const char* utf8);
VH_API uint32_t getLastCrashReport(char* out, uint32_t size);
