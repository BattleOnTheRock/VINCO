// VINCO_Widgets.ini: where the widgets stand on the screen, how large they are and how they look, and the last criminal value of Jason and
// Lucia. Only the text: game_state.inc reads and writes the file. No game: tests/widgetfiletest.cpp includes this file alone.
#pragma once
#include <cstdio>
#include <iterator>
#include <string>

#include "text_core.h"

namespace vhplaces {

constexpr const char* kKeys[] = {"weather", "speedometer", "navigation", "meters", "modmeters", "status", "wanted", "weapon", "money", "compass", "mirror",
                                     "flight", "action", "cabin", "carried", "clock", "finds", "minimap", "radio", "trip"};
constexpr int kKept = static_cast<int>(std::size(kKeys));
// The look of who never chose one: Modern (widget_looks.h). VINCO, number 0, was it until 1.1; every file from then has its number for all of them.
constexpr int kStart = 7;
struct Widget {
    float x = -1.f, y = -1.f;  // its top left as a share of the screen; -1: where it stands by itself
    int size = 100;            // percent, 60 to 160
    int design = kStart;
    int opacity = 100;  // percent, 20 to 100
    int when = 0;  // 0 by the situation, 1 when needed, 2 always (vhscene::When)
    bool mid = false;  // it is centred, whatever its width: "mid" stands in the place of x, which an older menu takes for no place at all
    bool earlier = false;  // weather, speedometer, navigation, story meters: the look they had before they got that of the others (since 1.1)
};
struct Criminal {
    bool known = false;
    float value = 0.f;
};
struct File {
    Widget widget[kKept];
    Criminal who[2];  // Jason, Lucia
    bool centred = false;  // this file knows "mid" already: nothing in it is to be moved to the middle any more
    bool looks = false;    // this file was written since Modern is the first look: a 0 in it is the player's own VINCO
    bool homes = false;    // the status was switched on for the values of the mods once; from then on that is the player's
};
constexpr const char* kWho[2] = {"jason", "lucia"};

inline std::string fileText(const File& f) {
    std::string text = "; VINCO widget places (screen fractions, top left; -1 = the default place). Keep it when you update.\n[places]\n";
    char b[96];
    const auto put = [&](const char* format, auto... values) { snprintf(b, sizeof b, format, values...), text += b; };
    for (int i = 0; i < kKept; ++i)
        if (f.widget[i].mid) put("%s=mid,%.4f\n", kKeys[i], f.widget[i].y);
        else put("%s=%.4f,%.4f\n", kKeys[i], f.widget[i].x, f.widget[i].y);
    text += "[sizes]\n";
    for (int i = 0; i < kKept; ++i) put("%s_size=%d\n", kKeys[i], f.widget[i].size);
    text += "[looks]\n";
    for (int i = 0; i < kKept; ++i) put("%s_design=%d\n%s_opacity=%d\n", kKeys[i], f.widget[i].design, kKeys[i], f.widget[i].opacity);
    for (int i = 0; i < kKept; ++i)
        if (f.widget[i].when) put("%s_when=%d\n", kKeys[i], f.widget[i].when);
    for (int i = 0; i < kKept; ++i)
        if (f.widget[i].earlier) put("%s_earlier=1\n", kKeys[i]);
    if (f.centred || f.homes || f.looks) text += "[known]\n";
    if (f.centred) text += "centred=1\n";
    if (f.homes) text += "homes=1\n";
    if (f.looks) text += "looks=1\n";
    text += "[story meters]\n";
    for (int i = 0; i < 2; ++i)
        if (f.who[i].known) put("%s_criminal=%g\n", kWho[i], f.who[i].value);
    return text;
}
// What a file from before Modern means. Its looks are a choice when one of them is not VINCO or one stands as it looked before; then all stay as they
// are, the 0 too. Else nobody ever chose: Modern. A display such a file does not know yet gets the look all the others have, else the first one.
// READ: whose look stood in the file.
inline void settleLooks(File& f, const bool (&read)[kKept]) {
    bool any = false, chosen = f.looks;
    int all = -1;  // -2: they differ
    for (int i = 0; i < kKept; ++i) {
        chosen = chosen || f.widget[i].earlier;
        if (!read[i]) continue;
        any = true, chosen = chosen || f.widget[i].design != 0, all = all == -1 || all == f.widget[i].design ? f.widget[i].design : -2;
    }
    if (!any) return;
    for (int i = 0; i < kKept; ++i)
        if (!chosen) f.widget[i].design = kStart;
        else if (!read[i]) f.widget[i].design = all >= 0 ? all : f.looks ? kStart : 0;
}
// Takes over what the lines say. What is missing, is no number or lies outside its range stays as it is in F. DESIGNS: how many there are.
inline void readFile(textcore::Lines& lines, File& f, int designs) {
    bool looks[kKept] = {};
    for (std::string_view line; lines.next(line);) {
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string key(line.substr(0, eq)), value(line.substr(eq + 1));
        int n = 0;
        float x = 0.f, y = 0.f;
        const bool whole = sscanf_s(value.c_str(), "%d", &n) == 1;
        const bool mid = value.rfind("mid,", 0) == 0;
        const int parts = mid ? 1 + sscanf_s(value.c_str() + 4, "%f", &y) : sscanf_s(value.c_str(), "%f,%f", &x, &y);
        if (key == "centred" && whole) f.centred = n == 1;
        if (key == "homes" && whole) f.homes = n == 1;
        if (key == "looks" && whole) f.looks = n == 1;
        for (int i = 0; i < 2; ++i)
            if (key == std::string(kWho[i]) + "_criminal" && !mid && parts >= 1 && x >= -100.5f && x <= 10.5f) f.who[i] = {true, x};
        for (int i = 0; i < kKept; ++i) {
            if (key.rfind(kKeys[i], 0) != 0) continue;
            Widget& w = f.widget[i];
            const std::string what = key.substr(std::string(kKeys[i]).size());
            if (what.empty() && parts == 2 && x >= 0.f && x <= 1.f && y >= 0.f && y <= 1.f) w.x = mid ? 0.5f : x, w.y = y, w.mid = mid;
            else if (what == "_size" && whole && n >= 60 && n <= 160) w.size = n;
            else if (what == "_design" && whole && n >= 0 && n < designs) w.design = n, looks[i] = true;
            else if (what == "_opacity" && whole && n >= 20 && n <= 100) w.opacity = n;
            else if (what == "_earlier" && whole && (n == 0 || n == 1)) w.earlier = n == 1;
            else if (what == "_when" && whole && n >= 0 && n <= 2) w.when = n;
        }
    }
    settleLooks(f, looks);
}

}  // namespace vhplaces
