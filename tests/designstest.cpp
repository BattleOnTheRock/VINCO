// One design for everything and the single looks beside it (menu/designs.h): read from the menu's files, written by the setup assistant, taken
// over once; and the table of the designs (menu/widget_looks.h) against what the drawing uses. No game, no drawing.
#include "../menu/theme.h"
#include "../menu/designs.h"

#include "support/check.h"

using vtest::check;

namespace {
textcore::Lines lines(const char* text) { return textcore::Lines::of(text); }
bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }
}  // namespace

int main(int argc, char** argv) {
    using namespace vhdesigns;
    // ---- the table
    {
        bool whole = true, apart = true;
        for (int i = 0; i < vhwlook::kLooks; ++i) {
            const vhwlook::Look& l = vhwlook::kAll[i];
            whole = whole && *l.key && *l.name && *l.text && l.menu >= -1 && l.menu <= 1 && (l.chip & 0xFF) == 0xFF && ((l.card & 0xFF) || l.edge);
            whole = whole && vhwlook::lookNamed(l.key) == i && std::string(l.key).find_first_not_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos;
            for (int k = 0; k < i; ++k) apart = apart && std::string(l.name) != vhwlook::kAll[k].name;
        }
        check("table: every design has a key, a name, a text and its colours", whole && apart && vhwlook::lookNamed("") == -1 && static_cast<int>(vhwlook::lookNames().size()) == vhwlook::kLooks);
        vhtheme::mode() = vhtheme::DARK;
        const vhwlook::Look& is = vhwlook::kAll[vhwlook::kSlate];
        const vhwlook::Slate s = vhwlook::slateOf(true, [](uint32_t c) { return c; });
        const auto alike = [](uint32_t a, uint32_t b) {
            for (int by = 8; by < 32; by += 8)
                if (std::abs(static_cast<int>((a >> by) & 0xFF) - static_cast<int>((b >> by) & 0xFF)) > 2) return false;
            return true;
        };
        uint32_t text = 0, mint = 0;
        check("table: Slate has the colours it is drawn with", alike(is.card, vhwlook::groundOf(s, 0.5f)) && vhwlook::named(s, 0xF2F5F8, &text) && alike(text, is.text1) && vhwlook::named(s, 0x7CF0B4, &mint) && alike(mint, is.mark));
    }
    // ---- as it is now
    {
        const Now none = read(lines(""), lines(""), lines(""));
        check("now: without files everything is as it comes", none.looks == Now{}.looks && none.one == Ones{0, 0, 1, 0, 0} && allNow(none) == vhplaces::kStart && vhplaces::kStart == vhwlook::kModern);
        const Now n = read(lines("choice\tDisplay\tSpeedometer look\t1\nchoice\tDisplay\tNavigation look\t2\nchoice\tDisplay\tCrosshair look\t9\nchoice\tSettings\tMenu skin\t0\n"),
                           lines("[places]\nmoney_design=5\nstatus_design=6\n"), lines("theme=0\nskin=1\n"));
        check("now: the rows and the looks of the displays, a number that is none is passed over", n.one == Ones{1, 2, 1, 0, 0} && n.looks[8] == 5 && allNow(n) == -1);
        check("now: a display that keeps its look has no Slate", n.looks[5] == 0);
        check("now: the skin of the menu from its own file", read(lines(""), lines(""), lines("skin=1\n")).one[SKIN] == 1);
    }
    // ---- a choice
    {
        const Now n = read(lines("choice\tDisplay\tNavigation look\t2\n"), lines("status_design=3\n"), lines(""));
        Pick p;
        check("choice: nothing chosen, nothing written", same(n, p) && written(n, p, 4).empty());
        p.all = vhwlook::kSlate;
        check("choice: Slate for all: the menu goes with it, those that keep their look keep it", lookOf(n, p, 8) == vhwlook::kSlate && lookOf(n, p, 5) == 3 && valueOf(n, p, SKIN) == 1 && valueOf(n, p, NAVI) == 2);
        p.one[SKIN] = 0;
        check("choice: a single one counts more", valueOf(n, p, SKIN) == 0);
        const vhiface::Ini out = written(n, p, 4);
        check("file: key, single ones and a count that goes up", out.at("design") == "slate" && out.at("design_one") == "skin:0" && out.at("design_apply") == "5");
        const Now then = after(n, p);
        check("choice: saved, it is how it is now", same(then, Pick{}) && same(then, p));
        Pick again;
        again.all = vhplaces::kStart;
        const Now fresh;
        check("choice: the design there is already is no change", same(fresh, again) && written(fresh, again, 0).empty());
    }
    // ---- taken over once
    {
        Pick p;
        int apply = 0;
        check("take over: a file without it says nothing", !pending({{"lang", "de"}}, p, apply));
        check("take over: once", pending({{"design", "pulse"}, {"design_one", "navigation:1 talk:1"}, {"design_apply", "2"}, {"design_applied", "1"}}, p, apply) && apply == 2 && p.all == 5 && p.one == Ones{-1, 1, -1, 1, -1} &&
                                       !pending({{"design", "pulse"}, {"design_apply", "2"}, {"design_applied", "2"}}, p, apply));
        check("take over: names and numbers of another version are left out", pending({{"design", "velvet"}, {"design_one", "navigation:7 crosshair:12 skin: unknown:1 speedometer:1"}, {"design_apply", "1"}}, p, apply) && p.all == -1 &&
                                                                                 p.one == Ones{1, -1, -1, -1, -1});
    }
    // ---- the rows of the menu: the same names, the same values
    if (argc > 1) {
        const std::filesystem::path root = argv[1];
        std::string menu, hud;
        const bool there = filecore::readWhole(root / "menu" / "menu.cpp", menu) == filecore::Read::done && filecore::readWhole(root / "menu" / "hud_widgets.inc", hud) == filecore::Read::done;
        std::string wrong;
        for (const Kind& k : kKinds) {
            std::string values;
            for (int i = 0; i < k.count; ++i) values += std::string(i ? ", \"" : "\"") + k.choices[static_cast<size_t>(i)] + "\"";
            const std::string& in = has(menu, std::string("oneOf(\"") + k.row + "\"") ? menu : hud;
            const size_t at = in.find(std::string("oneOf(\"") + k.row + "\"");
            if (at == std::string::npos || in.compare(in.find('{', at) + 1, values.size() + 1, values + "}") != 0) wrong += std::string(" ") + k.row;
        }
        check("rows: every single kind is a row of the menu with these values", there && wrong.empty(), wrong);
    }
    return vtest::finish("designstest");
}
