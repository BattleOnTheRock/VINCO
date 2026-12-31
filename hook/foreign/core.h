// The inside of the engine: plugins, their scripts and callbacks, and what the functions for them share. See engine.h.
#pragma once
#include <windows.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine.h"
#include "layouts.h"

namespace vinco::foreign {

struct Plugin {
    std::string id, sum, shown;       // shown: its file name
    std::wstring file;
    int maker = 0;
    bool canUnload = false;
    std::atomic<HMODULE> module{nullptr};
    std::atomic<int> state{VINCO_FOREIGN_NONE};
    std::atomic<bool> mute{true};     // nothing of it is called, and nothing it calls does anything
    std::string why;                  // under the lock
    int faults = 0, lines = 0, refused = 0;
    bool stop = false, failed = false, saidBye = false;  // the way to its end, for the dispatcher
    uint64_t since = 0, ending = 0;   // ms
    bool proven = false;              // it ran long enough: the mark is gone
    vise::Host vise{};
    vise::EndFn viseEnd = nullptr;
    shvi::UnloadFn shviEnd = nullptr;
    std::vector<void (*)()> goodbyes;
    std::vector<int> pictures;
    std::vector<uint64_t> cells;      // of the native it is about to call
    uint64_t nativeId = 0;
    uint64_t results[8][16] = {};     // the last eight, so that a pointer to one stays good for a while
    unsigned result = 0;
};

enum class Kind { script, key, event, viseTick, viseEvent, viseHud, viseKey, shviTick, shviKey };
struct Entry {  // something of a plugin that is called again and again
    int id = 0;
    Plugin* plugin = nullptr;
    Kind kind{};
    void* fn = nullptr;
    void* user = nullptr;
    std::string name;                 // of an event
    std::atomic<bool> gone{false};
};

extern const VincoHook* g_hook;

struct Lock { Lock(); ~Lock(); Lock(const Lock&) = delete; Lock& operator=(const Lock&) = delete; };  // short, never around a call to Windows' loader or a plugin

// ---- who calls -----------------------------------------------------------------------------------------------------------------
bool here();                          // on the engine's turn in the game's tick: natives work
bool inScript();                      // ... and in a script of a plugin, which may wait
Plugin* who(const void* returnTo);    // the plugin whose code calls; null: nobody we started, or one that sleeps
Plugin* ownerOf(const void* inModule);  // of a module, or of any address in it

void say(Plugin* plugin, const char* format, ...);
void once(Plugin& plugin, const char* text);  // a line about a call that was refused; the first twenty of each plugin

// ---- what they register ----------------------------------------------------------------------------------------------------------
bool addScript(Plugin& plugin, void* fn, void* user, bool withUser, int* id = nullptr);
bool endScript(Plugin& plugin, int id);  // 0: all of them
int addEntry(Plugin& plugin, Kind kind, void* fn, void* user, const std::string& name = {});
bool dropEntry(Plugin* plugin, int id);
void dropEntries(Plugin& plugin, Kind kind, const void* fn);
void waitHere(uint32_t ms);

// ---- what they use --------------------------------------------------------------------------------------------------------------
uint64_t nativeNamed(const std::string& name);  // 0: there is none
uint64_t nativeOfHash(uint64_t id);             // ScriptHook VI's own ids for names; any other id comes back as it is
bool nativeServed(uint64_t id);
int callNative(Plugin& plugin, uint64_t id, const uint64_t* cells, int count, uint64_t out[16]);  // VINCO_CALL_..., -1: refused
void draw(Plugin& plugin, std::function<void()> what);  // at once, or in the next tick when another thread asks
void windowSize(float& w, float& h);
HWND gameWindow();
int picture(Plugin& plugin, const char* utf8Path);
bool spawned(uint32_t ticket, Ref* out);        // waits for it
bool emit(Plugin& plugin, const std::string& name, const std::string& json);
std::string buildName();
std::wstring wide(const std::string& utf8);

// ---- rows (rows.cpp) -------------------------------------------------------------------------------------------------------------
int addPage(Plugin& plugin, const char* title);
int addRow(Plugin& plugin, int page, const RowMade* row);
bool setRow(Plugin& plugin, int page, int item, int value);
bool openPage(Plugin& plugin, int page);
uint32_t rowsVersion();
void dropPages(Plugin& plugin);
int rowsOf(const char* id, int from, VincoForeignRow* out, int most);
int useRow(int page, int item, int value);
int takeOpen();
void runUsedRows();

bool callPlugin(Plugin& plugin, const char* what, const std::function<void()>& call);  // guarded; false: it faulted

vise::Host viseHost(Plugin& plugin);  // hosts.cpp
const shvi::Host& shviHost();

}  // namespace vinco::foreign
