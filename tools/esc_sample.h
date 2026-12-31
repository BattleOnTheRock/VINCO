// What the page over the pause menu shows outside the game, for tools/launch_preview.cpp and tests/escmenutest.cpp: our own
// rows are the real table (menu/esc_menu.h), with the choices of the menu; the game's rows are made up, one of every kind.
#pragma once
#include "../menu/esc_menu.h"

#include <map>

namespace escsample {
using namespace vhescui;
inline std::vector<Row> ourRows() {
    const std::map<std::string, std::vector<std::string>> choices = {
        {"Language", {"English", "Deutsch", "Espa\xC3\xB1ol"}},
        {"Widget units", {"Like the game", "\xC2\xB0" "C, kph, km", "\xC2\xB0" "F, mph, miles"}},
        {"VINC\xC3\x98 pause menu", {"The game's own", "New"}},
        {"Menu look", {"Classic", "Studio"}},
        {"Menu skin", {"Standard", "Slate"}},
        {"Panel colours", {"Dark", "Light", "High contrast"}},
        {"Panel style", {"Full screen", "Mini bar (left)"}},
        {"Weather widget", {"Off", "In game", "In the menu", "Both"}},
        {"Navigation widget", {"Off", "On"}},
        {"Notification place", {"Bottom left", "Top left", "Top centre", "Top right", "Bottom right"}},
        {"Notification style", {"Panels", "Cards as before"}},
        {"Amount of messages", {"Everything", "Normal", "Little"}},
        {"Sharp drawing on scaled displays", {"Off", "On", "Only the widgets"}},
    };
    std::vector<Row> out;
    for (size_t i = 0; i < std::size(kPicks); ++i) {
        const Pick& p = kPicks[i];
        Row r;
        r.id = (1ull << 40) + i, r.area = OURS, r.group = p.group, r.name = p.shown(), r.help = p.help;
        r.now = static_cast<double>(i % 2);
        if (p.verb) r.kind = R_ACTION, r.verb = p.verb;
        if (p.special == S_KEY) r.value = "F4 / B";
        const auto it = choices.find(p.row);
        if (it != choices.end()) r.kind = R_CHOICE, r.choices = it->second, r.now = static_cast<double>(it->second.size() - 1);
        out.push_back(r);
    }
    return out;
}
inline std::vector<Row> gameRows() {
    std::vector<Row> out;
    const auto add = [&](int group, int kind, const char* name, const char* help, double now, std::vector<std::string> choices = {}, bool live = true) {
        Row r;
        r.id = 1000 + out.size(), r.area = GAME, r.group = group, r.kind = kind, r.name = name, r.help = help, r.now = now, r.choices = std::move(choices), r.live = live;
        if (kind == R_SLIDER) r.hi = 10;
        out.push_back(r);
    };
    add(1, R_SLIDER, "Brightness", "How bright the picture is.", 6);
    add(1, R_CHOICE, "Screen area", "How far the display keeps away from the edges.", 1, {"Small", "Medium", "Large"}, false);
    add(2, R_TOGGLE, "Minimap", "The small map while you play.", 1);
    add(2, R_CHOICE, "Reticle", "What the aiming point looks like.", 0, {"Simple", "Complex"});
    add(4, R_TOGGLE, "Subtitles", "What people say, as text.", 1);
    add(4, R_CHOICE, "Subtitle size", "How large the text is.", 1, {"Small", "Medium", "Large"});
    add(5, R_SLIDER, "Music volume", "Music while you play. The radio has its own.", 3);
    add(5, R_SLIDER, "Dialogue volume", "Voices in scenes and in the street.", 10);
    add(6, R_SLIDER, "Camera speed", "How fast the view turns with the mouse.", 5);
    add(7, R_TOGGLE, "Invert the view", "Up becomes down.", 0, {}, false);
    return out;
}
// GAMES: the game's settings and pages can be reached, all of them; else as with an unknown build of the game. The map alone
// (MAPONLY) is what the bridge of 2026-12-22 can open.
inline State state(bool games, bool mapOnly = false) {
    State s;
    s.base.version = "1.0", s.base.t = 0.7f;
    s.rows = ourRows();
    s.clock = "14:35", s.menuKeys = "F4 / B", s.modsOn = 7;
    if (games) {
        for (Row& r : gameRows()) s.rows.push_back(r);
        s.gameRows = true, s.progress = s.help = !mapOnly;
        s.opens = mapOnly ? 1u << E_MAP : 1u << E_MAP | 1u << E_SETTINGS | 1u << E_SAVE | 1u << E_LOAD | 1u << E_PROGRESS | 1u << E_HELP;
        s.saves = {{"", "2026-12-22 14:20", true, 12}, {"The long way to the lighthouse", "2026-12-22 13:05", false, 87}, {"Garage", "2026-12-21 23:41", false, 891}};
        s.cash = "$4,350", s.account = "$128,400", s.day = 2, s.played = 63 * 60;
    }
    return s;
}
}  // namespace escsample
