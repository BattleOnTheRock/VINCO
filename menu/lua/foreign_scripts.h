// Lua mods made for other loaders (docs/COMPATIBILITY.md). Two kinds run in the host like every mod from outside, with the same sandbox and the
// same question to the player:
//   a folder with a main.lua made for ViceHook: its functions we do not have are added to vh, as far as a layer over ours can give them;
//   a single file right in mods\scripts (.luau, or .lua that uses vise or vh). Its id is its file name, and what it keeps lies in
//   scripts\.foreign\<file name>\, so that nothing of ours lies among the files of the player.
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <string>
#include <vector>

#include "inside.h"

namespace lh::foreign {

std::vector<std::wstring> singleFiles(const std::wstring& scripts);  // their folders, scripts\.foreign\<file name>, sorted
bool single(const std::wstring& dir);                                // the folder of such a file
std::wstring mainFile(const std::wstring& dir);                      // the code a mod starts with: main.lua, or the single file itself
uint64_t stampOf(const std::wstring& dir);                           // as fileStamp, with the single file

// The code as our Lua takes it. False: it is not started, and why says so.
bool ready(const Mod& mod, std::string* code, std::string* why);
// For the question what it may do: names of ours behind the names it uses.
std::string wantsInOurWords(const std::string& code);

// It asks for a newer ViceHook than the one whose functions we have, and that one is known: the names it uses decide, not the number.
bool byItsNames(const Mod& mod, uint32_t version);

// Under a gate, once vh is there: the layer, if the mod needs one. Raises an error that names what is missing.
void bindLayer(lua_State* L, ModState& m, const std::string& code);

}  // namespace lh::foreign
