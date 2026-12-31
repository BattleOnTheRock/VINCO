// The rows and keys of the shipped mods as the setup reads them (menu/launch_keys.h) against the same mods running in the real host.
//   setuprowstest <source folder>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <set>

#include "support/check.h"
#include "support/fake_game.h"
#include "support/key_example.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vtest::check;

// The setup reads the rows and keys of the mods out of their sources (menu/launch_keys.h) and writes them down by the mod's folder, the heading of
// the page and the label, a key by its id. A row that the running mods call otherwise would have a key that does nothing.
int main(int argc, char** argv) {
    const fs::path source = argc > 1 ? fs::path(argv[1]) : fs::path(__FILE__).parent_path().parent_path();
    const vtest::TempFolder mods("vinco-setuprows");
    const std::wstring builtin = mods.path().wstring() + L"\\builtin";
    std::error_code ec;
    fs::copy(source / "mods-builtin/scripts", builtin, fs::copy_options::recursive, ec);
    vtest::ScriptedGame game;
    game.clock = 5000, game.level = 0x000C00;
    lh::Host host(game);
    host.loadAll(builtin);
    std::map<std::string, bool> on;
    for (auto& m : host.mods()) on[m->folder] = true;
    host.setChoices(on);
    host.loadAll(builtin);
    const vhkeyset::Model model = vtest::exampleKeys(source, vhkeyset::NO_FILE);
    std::set<std::string> parts;
    for (const auto& [mod, all] : model.parts) for (const auto& p : all) parts.insert(p.name);
    for (std::size_t mi = 0; mi < host.mods().size(); ++mi)  // every part of the bundle
        for (std::size_t it = 0; host.mods()[mi]->folder == "better-life" && it < host.mods()[mi]->pages[0].rows.size(); ++it)
            if (lh::Item& i = host.mods()[mi]->pages[0].rows[it]; i.kind == lh::Item::TOGGLE && parts.count(i.label) && !*i.on) *i.on = true, host.select(host.generation(), mi, 0, it);
    for (int i = 0; i < 100; ++i) game.clock += 50, host.frame();
    std::set<std::string> rows, keys, pages, off, single;
    for (const auto& m : host.mods()) {
        if (!m->on) off.insert(m->folder);
        if (m->pages.size() == 1) single.insert(m->folder);
        for (const auto& p : m->pages) {
            pages.insert(m->folder + "/" + p.heading);
            for (const lh::Item& i : p.rows) {
                if (i.kind == lh::Item::KEY) keys.insert(m->folder + "/" + i.id);
                if (i.kind == lh::Item::ACTION || i.kind == lh::Item::TOGGLE || i.kind == lh::Item::CHOICE || i.kind == lh::Item::SLIDER) rows.insert(m->folder + "/" + p.heading + "/" + i.label), rows.insert(m->folder + "//" + i.label);
            }
        }
    }
    int found = 0, later = 0;
    std::string noPage, noKey, notNow;
    for (const vhkeyset::Func& f : model.all) {
        if (f.mod.empty()) continue;
        if (f.from == vhkeyset::MOD && !f.locked && !keys.count(f.mod + "/" + f.id)) noKey += f.mod + "/" + f.id + ", ";
        if (f.from != vhkeyset::ROW) continue;
        if (f.section.empty() ? !single.count(f.mod) : !pages.count(f.mod + "/" + f.section)) noPage += f.mod + "/" + f.section + "/" + f.name + ", ";
        else if (rows.count(f.mod + "/" + f.section + "/" + f.name)) ++found;
        else ++later, notNow += f.mod + "/" + f.section + "/" + f.name + ", ";
    }
    std::printf("rows of the setup: %d there under their names, %d not right now: %s\n", found, later, notNow.c_str());
    check("setup: all mods run", !ec && host.mods().size() > 20 && off.empty());
    check("setup: every page it names is one of the running mods", noPage.empty(), noPage);
    check("setup: every key row has the id of the running mods", noKey.empty(), noKey);
    check("setup: the rows are there under the name of the mod, the page and the label", found > 1000, std::to_string(found));
    return vtest::finish("setuprowstest");
}
