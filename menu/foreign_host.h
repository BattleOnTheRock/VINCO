// The menu's side of mods made for other loaders: looks through the folders once at the start (and when the player asks), on a thread of its own,
// keeps what the player said, and starts the engine (hook/foreign/) with the plugins that are on. Everything else is for the menu's script.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "../hook/foreign/engine.h"

namespace vhforeign {

struct Around {  // what the menu gives
    const VincoHook* hook = nullptr;
    std::wstring mods, data;                 // the folder of the mods; mods\VINCO
    bool safe = false;                       // a safe start: nothing starts by itself
    std::function<void(const std::string&)> notify, log;
    std::function<void(const std::string& name, const std::string& json)> event;  // for the Lua mods
    std::function<std::vector<std::string>()> luaMods;                            // folders of the mods the Lua host has
};

void begin(Around around);      // once, when the Lua mods are loaded and the order of loading is known
void tick();
void end();                     // the menu goes; the plugins stay
bool begun();
bool partMissing();             // the engine for plugins (VINCO\foreign), a download of its own since 1.1, is not there
void lookAgain();
bool looking();
bool switchOn(const std::string& id);   // after the warning: the player's yes for the file as it is now
bool switchOff(const std::string& id);
void endSafe();
void tell(const std::string& name, const std::string& json);  // an event of the game
std::vector<VincoForeignRow> rowsOf(const std::string& id);   // pages and rows it has made
void useRow(int page, int item, int value);
std::string takeOpen();         // the id of a plugin that wants its page to be shown, once

}  // namespace vhforeign
