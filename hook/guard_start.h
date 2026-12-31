// VINCO: never two hooks and never two menus in one game. What lies in the folder of the hook, what is in memory already, and what the player
// is told about it. Old names on purpose: the files of our versions before 1.0 are recognised here.
#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace vinco {

// ---- the names in a DLL file, read without loading it ---------------------------------------------------------------------
struct DllNames {
    struct Import {
        std::string dll, name;  // empty name: the DLL is there, but nothing is taken from it by name
    };
    bool readable = false;  // false: no DLL for this system, cut off, damaged or too big for us. Then nothing else is known
    std::vector<std::string> exports;
    std::vector<Import> imports;

    bool gives(const char* name) const;
    bool takesFrom(const char* dll, const char* name = nullptr) const;  // null: anything
};
DllNames namesIn(const uint8_t* file, size_t size);  // the bytes of the file as it lies on the disk. Never throws, never faults
DllNames namesOf(const std::wstring& path);

// ---- first look: our own old files beside the hook -------------------------------------------------------------------------
// They are renamed to <name>.disabled, never over another file, and nothing else is touched. The answer is a line for the log for each one, and
// the plugins that lose their hook by it. Needs nothing of the hook, not even the log.
std::vector<std::string> switchOffOldFiles(const std::wstring& folder);
bool hasOldFiles(const std::wstring& folder);  // one of ours, also when it is switched off already

// ---- second look: hooks in memory, once the layer has loaded everything -----------------------------------------------------
enum class OtherHook { kNone, kOldOurs, kForeign };
OtherHook otherHook(std::wstring* path = nullptr);
// In the player's language. stillThere: our old version could not be switched off, so another start alone would not help.
const char* otherHookText(OtherHook which, bool stillThere = false);
void tellOtherHook(OtherHook which, const std::wstring& path);  // log, and a window of its own thread; not during an automatic test. Looks whether the
                                                                // file is still at `path`
// Our tick hangs on one function of the game. Another program has it already, so we stay off: the same kind of window says so, and names the
// layer's own switch for it when the layer is known to have one. `layer` and `frees` may be empty.
std::string tickTakenText(const std::string& layer, const std::string& frees);
void tellTickTaken(const std::string& layer, const std::string& frees);
bool startScreenWished();  // show=2 in VINCO_Launch.ini: the player wants our start screen on every layer
void lookForLateHook();                                          // first tick: ours runs already, so only a line and a notice

// ---- the player's language ----------------------------------------------------------------------------------------------------
// What the hook itself says to the player has to be right without the menu and its language files. The language is the one chosen in the menu, else
// that of Windows. Read anew each time: such texts are rare, and the player may have changed it.
enum class Language { kEnglish, kGerman, kSpanish };
Language playersLanguage();
const char* inLanguage(const char* english, const char* german, const char* spanish);  // one of the three

}  // namespace vinco
