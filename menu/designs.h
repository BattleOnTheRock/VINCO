// "One design for everything", and what has a look of its own beside it: the setup assistant's page "How should it look?" (launch_designs.h) and
// SETTINGS > Designs (designs_page.inc) read the same two tables, this one and vhwlook::kAll, where the designs themselves stand.
// Pure logic: tests/designstest.cpp. In VINCO_Launch.ini:
//   design=slate                      the design for everything (vhwlook::Look::key); empty: the displays keep what they have
//   design_one=navigation:2 skin:1    what was chosen one by one, by its number; what is not named is left alone
//   design_apply=2                    counts up each time the assistant saves a choice; design_applied is the menu's: taken over once
#pragma once
#include <algorithm>
#include <array>
#include <string>

#include "interface_file.h"
#include "settings_file.h"
#include "widget_file.h"
#include "widget_looks.h"

namespace vhdesigns {
enum One { SPEEDO, NAVI, CROSS, TALK, SKIN, kOnes };
struct Kind {
    const char *key, *page, *row;           // KEY: in VINCO_Launch.ini. PAGE, ROW: the row of the menu, as VINCO_Settings.ini names it
    std::array<const char*, 4> choices;     // its values, by the row's own words
    int count, from;                        // FROM: how the row stands in a menu nobody has touched
};
inline constexpr Kind kKinds[kOnes] = {
    {"speedometer", "Display", "Speedometer look", {"Gauge (in a vehicle)", "Simple line (always)"}, 2, 0},
    {"navigation", "Display", "Navigation look", {"Banner", "Bar", "Card"}, 3, 0},
    {"crosshair", "Display", "Crosshair look", {"Dot", "Cross", "Cross and dot", "Circle and dot"}, 4, 1},
    {"talk", "Display", "Talk and message windows", {"Small and see-through", "As before"}, 2, 0},
    {"skin", "Settings", "Menu skin", {"Standard", "Slate"}, 2, 0},
};
using Ones = std::array<int, kOnes>;
constexpr std::array<int, vhplaces::kKept> startLooks() {  // of whoever never chose one
    std::array<int, vhplaces::kKept> all{};
    for (int& look : all) look = vhplaces::kStart;
    return all;
}
struct Now {  // as the menu has it
    std::array<int, vhplaces::kKept> looks = startLooks();
    Ones one{0, 0, 1, 0, 0};
};
struct Pick {  // what was chosen; -1: left as it is
    int all = -1;
    Ones one{-1, -1, -1, -1, -1};
};

inline int lookOf(const Now& n, const Pick& p, int widget) {  // of one display, after the choice
    const int had = vhwlook::drawnAs(widget, n.looks[static_cast<size_t>(widget)]);
    return p.all < 0 ? had : vhwlook::afterAll(widget, p.all, had);
}
inline int valueOf(const Now& n, const Pick& p, int k) {  // a single choice counts more than what goes with the design
    if (p.one[static_cast<size_t>(k)] >= 0) return p.one[static_cast<size_t>(k)];
    if (k == SKIN && p.all >= 0 && vhwlook::kAll[p.all].menu >= 0) return vhwlook::kAll[p.all].menu;
    return n.one[static_cast<size_t>(k)];
}
inline int allNow(const Now& n) { return vhwlook::lookOfAll(vhplaces::kKept, [&](int i) { return vhwlook::drawnAs(i, n.looks[static_cast<size_t>(i)]); }); }  // -1: they differ
inline int allShown(const Now& n, const Pick& p) { return p.all >= 0 ? p.all : allNow(n); }
inline bool same(const Now& n, const Pick& p) {  // nothing would be changed by it
    for (int i = 0; i < vhplaces::kKept; ++i)
        if (lookOf(n, p, i) != lookOf(n, Pick{}, i)) return false;
    for (int k = 0; k < kOnes; ++k)
        if (valueOf(n, p, k) != n.one[static_cast<size_t>(k)]) return false;
    return true;
}
inline Now after(const Now& n, const Pick& p) {
    Now out;
    for (int i = 0; i < vhplaces::kKept; ++i) out.looks[static_cast<size_t>(i)] = lookOf(n, p, i);
    for (int k = 0; k < kOnes; ++k) out.one[static_cast<size_t>(k)] = valueOf(n, p, k);
    return out;
}

// From the menu's own files. THEME: VINCO_Theme.ini; the settings are put back after it, so their row counts more.
inline Now read(textcore::Lines settings, textcore::Lines widgets, textcore::Lines theme) {
    Now out;
    for (std::string_view line; theme.next(line);)
        if (line.rfind("skin=", 0) == 0) out.one[SKIN] = line == "skin=1" ? 1 : 0;
    const vhsettings::Values rows = vhsettings::valuesIn(settings);
    for (int k = 0; k < kOnes; ++k) {
        const auto it = rows.find(std::string(kKinds[k].page) + '\x1f' + kKinds[k].row);
        if (it != rows.end() && it->second.value >= 0 && it->second.value < kKinds[k].count) out.one[static_cast<size_t>(k)] = it->second.value;
    }
    vhplaces::File file;
    vhplaces::readFile(widgets, file, vhwlook::kLooks);
    for (int i = 0; i < vhplaces::kKept; ++i) out.looks[static_cast<size_t>(i)] = vhwlook::drawnAs(i, file.widget[i].design);
    return out;
}

// The lines for VINCO_Launch.ini; none when nothing is changed by the choice. BEFORE: design_apply as it is there.
inline vhiface::Ini written(const Now& n, const Pick& p, int before) {
    if (same(n, p)) return {};
    vhiface::Ini out{{"design", p.all < 0 ? "" : vhwlook::kAll[p.all].key}, {"design_apply", std::to_string(before + 1)}};
    std::string& ones = out["design_one"];
    for (int k = 0; k < kOnes; ++k)
        if (p.one[static_cast<size_t>(k)] >= 0) ones += (ones.empty() ? "" : " ") + std::string(kKinds[k].key) + ":" + std::to_string(p.one[static_cast<size_t>(k)]);
    return out;
}
// What the menu has still to take over. FALSE: nothing. A name or number this version does not know is passed over.
inline bool pending(const vhiface::Ini& ini, Pick& out, int& apply) {
    apply = vhiface::count(ini, "design_apply");
    if (!apply || apply == vhiface::count(ini, "design_applied")) return false;
    const auto of = [&ini](const char* key) { const auto it = ini.find(key); return it == ini.end() ? std::string() : it->second; };
    out = Pick{}, out.all = vhwlook::lookNamed(of("design"));
    const std::string ones = " " + of("design_one") + " ";
    for (int k = 0; k < kOnes; ++k) {
        const std::string name = std::string(" ") + kKinds[k].key + ":";
        const size_t at = ones.find(name);
        if (at == std::string::npos) continue;
        const size_t digit = at + name.size();
        if (ones[digit] < '0' || ones[digit] >= '0' + kKinds[k].count || ones[digit + 1] != ' ') continue;
        out.one[static_cast<size_t>(k)] = ones[digit] - '0';
    }
    return true;
}
}  // namespace vhdesigns
