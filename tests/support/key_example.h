// The keys as a player has them, for the pages that show them: the menu's, the first file VODKA makes (rebuilt from the table), those of the shipped
// mods. For tests and pictures only.
#pragma once
#include "../../menu/launch_key_files.h"

namespace vtest {
// SOURCE: the project's folder; empty: without mods.
inline vhkeyset::Model exampleKeys(const std::filesystem::path& source, int layer = vhkeyset::VODKA) {
    using namespace vhkeyset;
    vhkeyfiles::Places at;
    at.data = "no-such-folder";  // no files of a player: the menu's own keys
    std::vector<std::string> mods;
    std::error_code e;
    if (!source.empty()) {
        at.scripts = source / "mods-builtin" / "scripts";
        for (const auto& d : std::filesystem::directory_iterator(at.scripts, e))
            if (std::filesystem::exists(d.path() / "main.lua", e)) mods.push_back(vhkeyfiles::utf8(d.path().filename()));
        std::sort(mods.begin(), mods.end());
    }
    Model m = vhkeyfiles::read(at, mods, true);
    if (layer == NO_FILE) return m;
    std::string text = "# keys\n";
    for (const Action& a : gameActions)
        if (*a.vodka) text += std::string(a.word) + " = " + a.vodka + "\n";
    addGame(m, text, layer, layer == VODKA ? "VODKA" : layer == LARP ? "Larp (CNF, LarpCity or a fork)" : "DarlingLucia");
    return m;
}
inline int keyFunc(const vhkeyset::Model& m, int from, const std::string& name, const std::string& mod = {}) {
    for (int i = 0; i < static_cast<int>(m.all.size()); ++i)
        if (m.all[static_cast<size_t>(i)].from == from && m.all[static_cast<size_t>(i)].name == name && (mod.empty() ? from != vhkeyset::ROW || m.all[static_cast<size_t>(i)].mod.empty() : true) && (mod.empty() || m.all[static_cast<size_t>(i)].mod == mod)) return i;
    return -1;
}
}  // namespace vtest
