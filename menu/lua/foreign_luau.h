// Scripts in Luau, the kin of Lua that some loaders use, become scripts for our Lua: types go, and what only Luau writes is written as Lua
// writes it (docs/COMPATIBILITY.md). Line for line, so that an error names the right one. Pure text work, no Lua state.
#pragma once
#include <string>
#include <vector>

namespace lh::foreign {

// False: this cannot be read as Luau, and why says so with the line. A Lua 5.4 text goes through as well, unless it uses what Luau lacks.
bool luauToLua(const std::string& source, std::string* out, std::string* why);

// The functions below `root` ("vise") a script calls straight away: "vise.ui.button". A name that it also mentions without calling it
// ("if vise.ui then", pcall(vise.ui.button)) is left out: the script looks first whether it is there. Each once, in the order of the text.
std::vector<std::string> callsOf(const std::string& source, const std::string& root);
bool callsWord(const std::string& source, const std::string& name);  // the script calls the plain function of this name: require("x")

}  // namespace lh::foreign
