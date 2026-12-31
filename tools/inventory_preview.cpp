// Draws the inventory (menu/bag_look.h) without the game: prints what it draws (preview_records.h); tools/launch_preview.py turns that into
// a picture. Usage: inventory_preview <lang 0|1|2> <folder with lang/> [name=value ...]
//   have=normal|full|empty|long, ground=1     mode=0..2 look=0|1 skin=0|1   wide=<width by height> size=0.9..1.3 solid=0..1
//   tab=0..7, on=<place>:<number from 1>, query=<words>, menu=1, split=1, drop=1, pad=1, down=<rows>
//   drag=<place>:<number>   what is at "on" is dragged there; carry=...: the same by key; do=1: and let go; said=<words>
// On standard error: how many texts had to be cut.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/bag_look.h"
#include "../menu/theme.h"
#include "inventory_sample.h"
#include "preview_records.h"

using namespace vhbag;
int main(int argc, char** argv) {
    std::map<std::string, std::string> set;
    for (int i = 3; i < argc; ++i) if (const std::string a = argv[i]; a.find('=') != std::string::npos) set[a.substr(0, a.find('='))] = a.substr(a.find('=') + 1);
    const auto number = [&](const char* name, float def) { return set.count(name) ? static_cast<float>(std::atof(set[name].c_str())) : def; };
    if (argc > 2) vhlang::load(argv[2]);
    vhlang::current() = argc > 1 ? std::atoi(argv[1]) : 0;
    vhtheme::mode() = static_cast<int>(number("mode", 0)), vhtheme::look() = static_cast<int>(number("look", 0)), vhtheme::skin() = static_cast<int>(number("skin", 1));
    const float wide = number("wide", 16.f / 9.f), size = number("size", 1.f), solid = number("solid", 0.3f);
    static int cuts = 0;
    const vhlaunchui::Canvas whole{preview::rect, preview::shape, preview::text, nullptr, false, &cuts, preview::blend};
    {
        const preview::StandIn mark;
        preview::rect(0, 0, 1, 0.6f, 0x8296A4FF), preview::rect(0, 0.6f, 1, 0.4f, 0x66645CFF);
        for (int i = 0; i < 12; ++i) preview::rect(0.04f + 0.08f * static_cast<float>(i), 0.25f + 0.03f * static_cast<float>(i * 7 % 5), 0.05f, 0.35f - 0.03f * static_cast<float>(i * 7 % 5), i % 2 ? 0x5D6F7AFF : 0xB9C4C2FF);
    }
    sample::Mod mod;
    mod.normal(), mod.ground = set.count("ground"), mod.longest = set["have"] == "long";
    mod.today = set.count("today") > 0;
    if (set["have"] == "full") mod.full();
    if (set["have"] == "empty") mod.own.clear();
    if (set.count("bare")) mod.bare = true;
    if (set.count("locked")) mod.locked = "In a mission the game's own wheel applies. Your things stay where they are.";
    Window w;
    w.take(mod.page());
    uint64_t now = 1000;
    const auto tick = [&](const Window::Input& in, float dt = 0.02f) {
        w.input(in, dt, now += 20);
        for (const Did& d : w.took()) { const Answer a = mod.does(d); w.answered(a, d), w.take(mod.page()); }
    };
    const auto press = [&](int vk, const std::string& text = {}) { Window::Input in; in.keys = {{vk, false, false, false, text}}; tick(in); };
    Window::Input last;  // where the mouse stays
    const auto pointer = [&](const Slot& s, bool click, bool down) {
        for (const Spot& p : w.shape().spots) if (p.what == P_SLOT && p.slot == s) {
            Window::Input in;
            in.mx = p.at.x + p.at.w * 0.6f, in.my = p.at.y + p.at.h * 0.6f, in.click = click, in.down = down;
            last = in, last.click = false;
            tick(in);
            return;
        }
    };
    const bool pad = set.count("pad");
    if (pad) press(0xCE), press(0xCD);
    if (set.count("tab")) w.tabTo(std::atoi(set["tab"].c_str()));
    if (set.count("on")) w.look(w.slotNamed(set["on"]));
    if (set.count("query")) w.search(set["query"]);
    const Slot on = w.focus();
    for (int i = 0; i < static_cast<int>(number("down", 0)); ++i) press(pad ? 0xCC : 0x28);
    if (set.count("menu")) press(pad ? 0xC3 : 'M');
    if (set.count("split")) press('T');
    if (set.count("drop")) press(0x2E);
    if (set.count("drag")) {
        pointer(on, true, true), pointer(w.slotNamed(set["drag"]), false, true), pointer(w.slotNamed(set["drag"]), false, true);
        if (set.count("do")) pointer(w.slotNamed(set["drag"]), false, false);
    }
    if (set.count("carry")) { press(pad ? 0xC5 : 0x20), w.look(w.slotNamed(set["carry"])); if (set.count("do")) press(pad ? 0xC5 : 0x20); }
    if (set.count("said")) w.answered({set["said"], false}, {});
    if (!set.count("age")) tick(last, 1.f);
    const vhlaunchui::Fitting fit(whole, bagFit(wide, size));
    paintBag(fit.fitted, w, vhtheme::mode() == vhtheme::DARK, vhtheme::colour, solid, true, [](const std::string&, float, float, float, float) { return false; });
    std::fprintf(stderr, "%d shortened\n", cuts);
    return 0;
}
