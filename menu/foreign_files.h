// Whose is it? For each file in the folders where people put mods: what it is, for which loader it was made, and what we can do with it.
// Files are read only, never loaded. Everything has a limit: how deep, how many, how much of one file. Knows neither the game nor the menu.
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vhforeign {

enum class Maker {
    vinco,        // a plugin or a mod of ours, in a place where we do not start it
    vicehook,     // a native plugin that imports ViceHook.dll
    vise,         // a native plugin with vise_plugin_init
    scripthook,   // a native plugin with shvi_plugin_load
    addon,        // an addon of another menu: it needs that menu
    viseScript,   // a script in Luau or Lua for VISE
    luaScript,    // a single Lua file, for whom is not clear
    gameFiles,    // files that replace parts of the game
    gta5,         // for GTA V, or for its script hooks
    otherLoader,  // a loader, hook or menu itself
    otherSystem,  // 32 bit, .NET, another processor
    packed,       // an archive that nobody has unpacked
    broken,       // no program file at all, or damaged
    unknown
};

struct Found {
    std::wstring file;               // the whole path; of game files the folder they lie in
    std::string id;                  // the path below the mods folder in small letters, with /: "plugins/speed.asi"
    std::string name;                // for the player
    Maker maker = Maker::unknown;
    bool offByName = false;          // somebody has written .off or .disabled behind it
    bool canUnload = false;          // of a plugin: nothing in its imports says that its code may still be needed after its end
    std::vector<std::string> missing;  // functions it needs and we do not have; "OTHER.dll" when it needs a whole DLL
    std::string note;                // what makes it what it is, for the log: "imports ScriptHookV.dll"
    int files = 1;                   // of game files: how many
    uint64_t size = 0;
    bool native() const { return maker == Maker::vicehook || maker == Maker::vise || maker == Maker::scripthook; }
};

struct Limits {
    int entries = 6000;                          // looked at in all folders together
    int rows = 300;                              // found
    uint64_t largestProgram = 512ull << 20;
    size_t script = 1u << 20;                    // read of a script
};

// What one program file is, from its bytes. `name` is its file name.
Found lookAtProgram(const uint8_t* bytes, size_t size, const std::string& name);
Found lookAtScript(const std::string& text, const std::string& name);
Found lookAtFile(const std::wstring& path, const std::string& name, const Limits& limits = {});

struct Survey {
    std::vector<Found> found;   // in the order of their ids
    int looked = 0;
    bool cutOff = false;        // there was more than the limits allow
};
Survey lookThrough(const std::wstring& modsFolder, const Limits& limits = {});

// SHA-256 of a file as 64 letters; "" when it cannot be read. With a handle that keeps others from writing to it (keep), the file is the same
// one until the handle is closed.
std::string sumOfFile(const std::wstring& path, void** keep = nullptr);

const char* wordFor(Maker maker);       // "Plugin for ViceHook", in English: the key of its translation

}  // namespace vhforeign
