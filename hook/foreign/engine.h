// VINCO: the engine for native plugins made for other loaders. A DLL of its own, VINCO\foreign\ViceHook.dll: Windows looks for the functions a
// plugin imports in a DLL of that name. It uses the hook only through its public table (sdk/vinco/hook.h) and is loaded by the menu
// (menu/foreign_host.cpp) when the player has switched a plugin on, never before. It stays until the game ends, also over a reload of the menu.
//
// This table is the border between menu and engine. Every call is for the menu's script, texts are UTF-8 and copied.
// old names on purpose, whole file: it names the loaders those mods were made for
#ifndef VINCO_FOREIGN_ENGINE_H
#define VINCO_FOREIGN_ENGINE_H
#include <stddef.h>
#include <stdint.h>

#include "../../sdk/vinco/hook.h"

#define VINCO_FOREIGN_VERSION 1u

enum {  // VincoForeignPlugin.maker
    VINCO_FOR_VICEHOOK = 1,
    VINCO_FOR_VISE = 2,
    VINCO_FOR_SCRIPTHOOK = 3
};
enum {  // state()
    VINCO_FOREIGN_NONE = 0,      // never asked for, or unloaded
    VINCO_FOREIGN_STARTING = 1,
    VINCO_FOREIGN_RUNS = 2,
    VINCO_FOREIGN_ENDING = 3,
    VINCO_FOREIGN_ASLEEP = 4,    // still in memory, but nothing of it is called
    VINCO_FOREIGN_FAILED = 5     // `why` says it; in memory or not
};
enum { VINCO_ROW_ACTION, VINCO_ROW_SWITCH, VINCO_ROW_CHOICE, VINCO_ROW_SLIDER, VINCO_ROW_LINK, VINCO_ROW_INFO };

typedef struct VincoForeignPlugin {
    uint32_t size;
    const wchar_t* file;
    const char* id;        // "plugins/speed.asi"
    const char* sum;       // SHA-256 the player said yes to: another file is not loaded
    int maker;
    int canUnload;         // nothing in its imports speaks against taking it out of memory
} VincoForeignPlugin;

typedef struct VincoForeignRow {  // a row of a page a plugin has made
    uint32_t size;
    int page, item, kind;         // VINCO_ROW_...; item -1: the page's title
    int value, min, max, step, link;
    char label[256];
    char options[2048];           // of a choice, '\n' between them
} VincoForeignRow;

typedef struct VincoForeign {
    uint32_t size, version;
    int (*start)(const VincoForeignPlugin* plugin);  // in the order of the calls, one after the other, on a thread of the engine; 1: it is in the row
    int (*stop)(const char* id);                      // takes it out of memory, or puts it to sleep
    int (*state)(const char* id, char* why, uint32_t size);
    int (*rows)(const char* id, int from, VincoForeignRow* out, int most);  // how many it wrote
    uint32_t (*rowsVersion)(void);                    // changes with any row
    int (*useRow)(int page, int item, int value);     // the player used it; its callback runs in the next tick
    int (*takeOpen)(void);                            // the page a plugin wants to be shown, once; 0: none
    void (*tell)(const char* name, const char* json); // an event of the menu or a Lua mod, for the plugins
    int (*nextEvent)(char* name, uint32_t nameSize, char* json, uint32_t jsonSize);  // one a plugin has sent, for the Lua mods; 0: no more
} VincoForeign;

// "vincoForeign". `mods`: the folder of the mods, where the plugins' relative paths begin. `mark`: a file that names the plugins that have just
// been started; when it is there at the next start, the game ended with them. Each menu that starts asks anew.
typedef const VincoForeign* (*VincoForeignFn)(const VincoHook* hook, const wchar_t* mods, const wchar_t* mark);

#endif
