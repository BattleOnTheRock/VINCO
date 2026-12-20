#pragma once
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Internal services used by bundled plugins (for example ViceMenu.asi).
// These must be exported by ViceHook.dll and imported by plugin targets;
// plain C++ declarations compile but leave unresolved externals at link time.
#if defined(VICEHOOK_BUILDING)
#define VH_CORE_API extern "C" __declspec(dllexport)
#else
#define VH_CORE_API extern "C" __declspec(dllimport)
#endif

VH_CORE_API void vhLog(const char* fmt, ...);

// core.cpp
struct NativeInfo {
    uint64_t id;
    const char* name;
    const char* params;  // one letter per parameter: i int, h hash, f float, b bool, a any, e entity, v vector3
    const char* ret;     // "" none, a parameter letter, or "cN" for N raw cells
    const char* confidence;
};
struct NativeContext {
    uint64_t* args;
    uint64_t* ret;
    int32_t argc;
    int32_t retc;
};
using Handler = void (*)(NativeContext*);
const NativeInfo* nativeInfo(uint64_t id);
const NativeInfo* nativeByName(const std::string& upper);
const NativeInfo* nativeTable(size_t* count);
void* nativeHandler(uint64_t id);  // the bound handler (hooks may sit in front of it), or null
bool nativeHooked(uint64_t id);    // ViceHook's own tick hook is on this native
uint8_t* gameBase();
const std::wstring& vhDir();       // folder of ViceHook.dll
// Log file of this run: <ViceHook.dll folder>\ViceLogs\<base>_<YYYY-MM-DD_HH-MM-SS>.log (the time the DLL was
// loaded). Every game start gets new files; the folder is created on first use.
std::wstring vhLogPath(const wchar_t* base);
void requestReload();              // plugins reload at the end of this tick
// 0.8.2 hook register: every hook ViceHook installs is noted here (name, target, on or off) for the log, the
// menu's diagnostic centre (getHookReport) and a clean removal when ViceHook.dll is unloaded.
void noteHook(const char* name, void* target, bool on);
extern thread_local bool t_ours;   // set while ViceHook or a plugin is the caller: the tracer skips those calls
int cellsOf(const char* type);     // cells a parameter or return type takes

// overlay.cpp
void overlayStart();
void overlayBeginFrame();  // script thread, before scripts run
void overlayToasts();      // script thread: adds the notifications still showing to this frame
void overlayEndFrame();    // script thread, after: publishes the frame's draw list
VH_CORE_API void overlaySetMouseMode(bool enabled); // temporarily show/unclip the cursor while the menu is open
VH_CORE_API bool overlayMousePosition(float* normalizedX, float* normalizedY); // normalized to the game client
VH_CORE_API int overlayTakeMouseWheel(); // accumulated wheel delta, consumed by the script thread

// input.cpp
void inputStart();         // after MH_Initialize
VH_CORE_API bool keyDownRaw(int vk);   // never blocked
bool keyKeptFromGame(int vk);          // blocked at the moment, so a menu is using it
bool cursorPositionRaw(POINT* point); // actual desktop cursor, bypasses game-input suppression
BOOL clipCursorRaw(const RECT* rect); // direct ClipCursor call for overlay lifecycle
int showCursorRaw(BOOL show); // direct ShowCursor call for overlay lifecycle
BOOL setCursorPosRaw(int x, int y); // direct SetCursorPos (not frozen by the input block)
int gameCursorWish(); // last ShowCursor wish of the game: 1 shown, 0 hidden, -1 unknown
WORD padButtonsRaw();      // XINPUT_GAMEPAD_* of every connected pad, never blocked
uint8_t padTriggersRaw();  // bit 0 left, bit 1 right trigger pressed
void inputEndFrame();

// The exception code of the last nativeCall on the script thread, 0 when it returned. Exported so
// plugins (ViceMenu discovery diagnostics) can tell a faulting native from one that returned nothing.
VH_CORE_API int nativeLastFault();
uint64_t* nativeCallUncounted();  // nativeCall for the console: no fault cutoff, its faults don't count

// vehparts.cpp (from ViceHook 0.9.0): what the add-a-part native's code says (addresses in the game; offsets in its
// part component)
struct VehPartsCode {
    uint8_t *lock, *lockFn, *unlockFn;  // the natives' lock and its two functions
    uint8_t* lookup;                    // entity -> object
    uint32_t objId;                     // offset of the object's component id
    uint8_t* comp;                      // component id -> part component
    uint8_t *catalogue, *recordBase;    // globals: the part catalogue, the base its record offsets add to
    uint8_t* apply;                     // puts one catalogue record on
    uint8_t* remove;                    // takes a part off by id (the remove-a-part native's)
    uint32_t count, list, pendingAdd, pendingRemove;
};
bool vehPartsDecode(uint8_t* addPartHandler, uint8_t* removePartHandler, VehPartsCode* out, const char** why);

// console.cpp
void consoleStart();
bool consoleOpen();
void consoleToggle();
void consoleKey(int vk);   // a key went down while the console is open
void consolePrint(const std::string& line);
// Cells as the types say (a parameter letter string, or a return type); raw hex when the cells don't fit.
std::string formatCells(const char* types, const uint64_t* cells, int count);
std::vector<std::string> consoleTokens(const std::string& line);
// Argument cells for a native's parameter letters from args[first..]. Words that need the game
// (me, veh, here, $1, &0) go through lookup, which fills up to two cells or returns false.
bool consoleArgs(const char* params, const std::vector<std::string>& args, size_t first,
                 const std::function<bool(const std::string& word, char type, uint64_t out[2])>& lookup,
                 std::vector<uint64_t>& cells, std::string& error);

// spawn.cpp: the game's TLS slot, found rather than assumed (it differs between VIctory runs and darner)
uint64_t vhScriptProgram();  // the calling script program, or 0
uint8_t* vhGameBlock();      // the game's TLS block for this thread, or null

// trace.cpp: each returns a line for the console
std::string traceNatives(const std::string& pattern);  // a NAME, a NAME_PREFIX*, or 0x<id>
std::string traceCountStart(int seconds);
std::string traceStop();
std::string traceStatus();
void traceTick();          // script thread: ends a count when its time is up
// The same for plugins (ViceMenu's signal recorder). Script thread only; each copies its result
// line into out (size bytes, always terminated).
VH_CORE_API void vhTraceNatives(const char* pattern, char* out, int size);  // NAME, NAME_PREFIX*, 0x<id>
VH_CORE_API void vhTraceCount(int seconds, char* out, int size);            // 1..300 s, every native
VH_CORE_API void vhTraceStop(char* out, int size);
VH_CORE_API void vhTraceStatus(char* out, int size);
VH_CORE_API int vhTraceActive();  // 0 nothing, 1 natives traced, 2 counting
// Any thread: the next line written to ViceTrace.log after line number `after` (0 = from the
// oldest kept); returns its number, or 0 when there is none yet. At most 256 lines are kept.
VH_CORE_API uint64_t vhTraceNext(uint64_t after, char* out, int size);
