// The page over the game's pause menu (2026-12-22): Continue, Map, Settings, Save, Load, Progress, Help, the VINCO menu,
// the mod library. Pictures and steps only, like launch_ui.h, whose parts and colours it is built from: no game, no
// Windows, no file. tools/launch_preview.cpp renders every state of it, tests/escmenutest.cpp walks through it.
// menu/esc_menu.inc runs it and does what comes back. When it shows at all is decided in esc_logic.h.
//
// It holds no setting of its own: the rows are a copy of what the game (menu/game_bridge.h) and our own rows say right now,
// and a change goes back to them. What cannot be set from here is shown with its value and leads to the game's own page.
// Keys: up and down move, left and right change a value, Enter runs, Tab changes the side, Esc goes back or continues.
//
// Two looks, State::look: the open one of 2026-12-26 with the game behind it (esc_look.h), and the one before it, below. What the
// keys and the pointer do is the same in both: the steps stand here once.
#pragma once
#include "launch_ui.h"
#include "panel_skin.h"

#include <cstdint>
#include <string>
#include <vector>

namespace vhescui {
namespace ui = vhlaunchui;

enum Page { P_HOME, P_SETTINGS };
enum Entry { E_CONTINUE, E_MAP, E_SETTINGS, E_SAVE, E_LOAD, E_PROGRESS, E_HELP, E_MENU, E_LIBRARY, E_GAME, ENTRIES };
enum Area { GAME, OURS };
enum RowKind { R_TOGGLE, R_CHOICE, R_SLIDER, R_ACTION };
struct Row {
    uint64_t id = 0;                   // which one it is, whatever its place in the list
    int area = OURS, group = 0, kind = R_TOGGLE;
    std::string name, help, value;     // value: what an action row shows, or a value that has no list
    std::vector<std::string> choices;
    double now = 0, lo = 0, hi = 1, step = 1;
    bool live = true;                  // false: only the game's own page can change it
    std::string verb;                  // the button of an action row
};
struct Save {
    std::string name, when;
    bool automatic = false;
    int64_t age = -1;                  // minutes since then, -1 not known
};
enum Look { OPEN_LOOK, BEFORE };       // the row "Look of the pause page"
struct State {
    ui::State base;                    // language and its table, version, calm start screen
    int page = P_HOME, sel = E_CONTINUE;
    int area = GAME;
    uint64_t pick[2] = {0, 0};         // the row the focus is on, for each side
    bool picked[2] = {false, false};
    std::vector<Row> rows;
    std::vector<Save> saves;
    bool progress = false, help = false;  // the game has these pages and lets us open them
    uint32_t opens = 0;                   // one bit an entry: the game's page that can be opened from here; else its own menu shows
    bool asleep = false;                  // the script does not answer
    bool gameRows = false;                // the game's settings can be read
    std::string trouble, done;            // why the last change was not taken; what an action row has done
    std::string clock, menuKeys;          // the time in the game, the keys of our menu
    int modsOn = -1;
    // for the open look only
    int look = OPEN_LOOK;
    vhpanel::Skin skin = vhpanel::panelSkin(true, [](uint32_t c) { return c; });
    float solid = 0.7f, size = 1.f;       // how much of the game the ground covers, 0 to 1; the player's text size of the panels
    std::string cash, account;            // as they are written, empty when the game does not say
    int day = -1;                         // of the week in the game, 0 is Sunday
    int64_t played = -1;                  // minutes, as the menu counts them
};
// CONTINUE back into the game. OPEN one of the game's pages (arg: an Entry). GAME_MENU leave the player in the game's own
// menu. MENU, LIBRARY ours. SET a row to VALUE (arg: index in rows). RUN an action row.
enum Do { NOTHING, CONTINUE, OPEN, GAME_MENU, MENU, LIBRARY, SET, RUN };
struct Action {
    int what = NOTHING, arg = 0;
    double value = 0;
};

inline const char* T(const State& s, const char* english) { return ui::T(s.base, english); }
inline std::string text(const State& s, const std::string& english) { return ui::T(s.base, english.c_str()); }

// ---- what the entries say --------------------------------------------------------------------------------------
struct EntryText {
    const char* name;
    const char* what;
    bool games;  // leads to a page of the game
};
inline const EntryText kEntry[ENTRIES] = {
    {"Continue", "Back into the game. Esc does the same.", false},
    {"Map", "The game's own map, with places, missions and your marker.", true},
    {"Settings", "The settings of the game and those of VINC\xC3\x98, side by side.", false},
    {"Save", "Saving happens on the game's own page. VINC\xC3\x98 never saves by itself.", true},
    {"Load", "You choose the saved game on the game's own page. VINC\xC3\x98 never loads by itself.", true},
    {"Progress", "How far you are, as the game counts it.", true},
    {"Help", "The game's own pages on how to play.", true},
    {"VINC\xC3\x98 menu", "Ends the pause and opens the menu with its cheats, tools and widgets.", false},
    {"Mod library", "Ends the pause and shows every mod in one list: switch it on, open it, set it up.", false},
    {"The game's menu", "Everything else is in the game's own pause menu, also leaving the game.", true},
};
inline std::vector<int> entries(const State& s) {
    std::vector<int> out;
    for (int i = 0; i < ENTRIES; ++i)
        if ((i != E_PROGRESS || s.progress) && (i != E_HELP || s.help)) out.push_back(i);
    return out;
}
inline bool direct(const State& s, int entry) { return (s.opens >> entry & 1u) != 0; }
inline Action chosen(const State& s, int entry) {
    switch (entry) {
        case E_CONTINUE: return {CONTINUE};
        case E_GAME: return {GAME_MENU};
        case E_MENU: return {MENU};
        case E_LIBRARY: return {LIBRARY};
        case E_SETTINGS: return {};  // a page of ours
        default: return {direct(s, entry) ? OPEN : GAME_MENU, entry};
    }
}

// The steps of the first page: the arrows, and what is done when the entry with the focus is chosen.
inline int entryAt(const State& s, const std::vector<int>& list, const ui::Input& in) {
    const int n = static_cast<int>(list.size());
    int at = static_cast<int>(std::find(list.begin(), list.end(), s.sel) - list.begin());
    if (at >= n) at = 0;
    if (in.down) at = (at + 1) % n;
    if (in.up) at = (at + n - 1) % n;
    return at;
}
inline Action entryChosen(State& s, bool fire, bool esc) {
    if (esc) return {CONTINUE};
    if (!fire) return {};
    if (s.sel == E_SETTINGS) {
        s.page = P_SETTINGS;
        if (!s.gameRows) s.area = OURS;  // where there is something to do
        return {};
    }
    return chosen(s, s.sel);
}

// ---- the rows --------------------------------------------------------------------------------------------------
inline const char* groupName(int area, int group) {
    static const char* const games[] = {"General", "Display", "HUD", "Navigation", "Subtitles", "Audio", "Camera", "Controls"};  // vhgame::Group
    static const char* const ours[] = {"General", "Look", "On the screen", "Start and updates", "Help and log"};
    if (area == GAME) return group >= 0 && group < 8 ? games[group] : games[0];
    return group >= 0 && group < 5 ? ours[group] : ours[0];
}
inline std::vector<int> groupsOf(const State& s, int area) {  // those that have rows, in their order
    std::vector<int> out;
    for (int g = 0; g < 8; ++g)
        for (const Row& r : s.rows)
            if (r.area == area && r.group == g) {
                out.push_back(g);
                break;
            }
    return out;
}
inline std::vector<int> rowsOf(const State& s, int area, int group) {  // indexes; group -1: all, group by group
    std::vector<int> out;
    for (const int g : groupsOf(s, area))
        for (int i = 0; i < static_cast<int>(s.rows.size()); ++i)
            if (s.rows[i].area == area && s.rows[i].group == g && (group < 0 || group == g)) out.push_back(i);
    return out;
}
inline int pickedRow(const State& s, int area) {  // the row with the focus; the first one if the old one has gone; -1: no rows
    const auto all = rowsOf(s, area, -1);
    if (s.picked[area])
        for (const int i : all)
            if (s.rows[i].id == s.pick[area]) return i;
    return all.empty() ? -1 : all.front();
}
inline void pickRow(State& s, int area, int index) {
    if (index < 0 || index >= static_cast<int>(s.rows.size())) return;
    s.pick[area] = s.rows[index].id, s.picked[area] = true;
}
inline std::string number(double v, double step) {
    char b[32];
    std::snprintf(b, sizeof(b), step >= 1 || v == std::floor(v) ? "%.0f" : step >= 0.1 ? "%.1f" : "%.2f", v);
    return b;
}
inline std::string valueText(const State& s, const Row& r) {
    switch (r.kind) {
        case R_TOGGLE: return T(s, r.now != 0 ? "On" : "Off");
        case R_CHOICE: {
            const int i = static_cast<int>(r.now + 0.5);
            return i >= 0 && i < static_cast<int>(r.choices.size()) ? text(s, r.choices[static_cast<size_t>(i)]) : number(r.now, 1);
        }
        case R_SLIDER: return number(r.now, r.step);
        default: return text(s, r.value);
    }
}
// A step of the value, left (-1) or right (1). A choice goes round, a slider stops at its ends.
inline double stepped(const Row& r, int dir) {
    if (r.kind == R_TOGGLE) return r.now != 0 ? 0 : 1;
    if (r.kind == R_CHOICE) {
        const int n = static_cast<int>(r.choices.size());
        return n ? (static_cast<int>(r.now + 0.5) + dir + n) % n : r.now;
    }
    return std::clamp(r.now + dir * (r.step > 0 ? r.step : 1), r.lo, r.hi);
}
// A fresh copy of the rows: what the player has just changed and the script has not answered yet stays as it is on the page.
struct Pending {
    uint64_t id = 0;
    double value = 0;
};
inline void takeRows(State& s, std::vector<Row> fresh, const std::vector<Pending>& waiting) {
    for (Row& r : fresh)
        for (const Pending& p : waiting)
            if (p.id == r.id) r.now = p.value;
    s.rows = std::move(fresh);
}

// ---- our rows --------------------------------------------------------------------------------------------------
// The most used rows of the menu, by page and label; esc_menu.inc looks them up there, and their value stays where it is.
enum From { F_NONE, F_SETTINGS, F_MISC, F_WEATHER, F_ABOUT };  // the menu's page
enum Special { S_KEY = 1, S_IDLE = 2 };
struct Pick {
    int group;  // General, Look, On the screen, Start and updates, Help and log
    int from;
    const char* row;   // its label in the menu
    const char* name;  // on our page, null: the same
    const char* help;
    const char* verb = nullptr;  // an action row: its button
    const char* done = nullptr;  // and what it says afterwards
    int special = 0;
    const char* shown() const { return name ? name : row; }
};
inline const Pick kPicks[] = {
    {0, F_SETTINGS, "Language", nullptr, "Texts without a translation yet stay English."},
    {0, F_NONE, "", "Key for the menu", "F4 always opens the VINC\xC3\x98 menu. A second key of your own is chosen in the menu.", "Change", nullptr, S_KEY},
    {0, F_WEATHER, "Widget units", "Units", "Temperature, speed and distance: as the game has them, or one of the two."},
    {0, F_NONE, "", "The game's idle camera", "On: after a while without a key the game films you from outside. Off: the view stays with you.", nullptr, nullptr, S_IDLE},
    {1, F_SETTINGS, "VINC\xC3\x98 pause menu", nullptr, "This page. With the game's own you find the way back here in the menu: F4 > SETTINGS > Menu."},
    {1, F_SETTINGS, "Menu look", nullptr, "Modern looks like the mod manager. Studio is calmer, Classic is the first look."},
    {1, F_SETTINGS, "Menu skin", nullptr, "The colours on top of the look. Slate is the calm one with a little mint."},
    {1, F_SETTINGS, "Panel colours", nullptr, "Dark fits most scenes. High contrast is easier to read."},
    {1, F_SETTINGS, "Panel style", "Menu size", "Full screen shows everything. The mini bar sits at the edge while you play."},
    {2, F_MISC, "Hide all widgets", nullptr, "Takes every display of VINC\xC3\x98 off the screen without changing what is chosen."},
    {2, F_WEATHER, "Weather widget", nullptr, "Weather, temperature, time and wind on a small card."},
    {2, F_MISC, "Speedometer", nullptr, "A round gauge while you drive."},
    {2, F_MISC, "Navigation widget", nullptr, "The next turn and the way that is left, while a waypoint is set."},
    {2, F_MISC, "Status widget", nullptr, "Health, armour and what your mods keep count of."},
    {2, F_MISC, "Notification place", nullptr, "Where news appears, so that it covers no widget of yours."},
    {2, F_MISC, "Notification style", nullptr, "Panels: each in its own place. Cards: everything in one corner."},
    {2, F_MISC, "Amount of messages", nullptr, "How much the mods tell you on the screen. The rest is in Past notes on the phone."},
    {3, F_SETTINGS, "Launch screen at start", nullptr, "The page with Start, the language and the setup. It shows from the next start on."},
    {3, F_SETTINGS, "Loading page until you play", nullptr, "The loading page stays until you stand in the game, also when you load a saved game."},
    {3, F_SETTINGS, "Silent while loading", nullptr, "The game makes no sound until you play. What you muted yourself stays muted."},
    {3, F_SETTINGS, "Check for updates at start", nullptr, "Asks the public release list once after the start. Nothing about you is sent, nothing is installed."},
    {3, F_SETTINGS, "Beta channel (pre-releases)", nullptr, "The update check also tells you about versions for testers."},
    {3, F_SETTINGS, "Sharp drawing on scaled displays", nullptr, "For screens with a Windows scale: real pixels instead of a stretched picture."},
    {4, F_SETTINGS, "Warn when the game saves with mods on", nullptr, "A short notice when the game saves while mods are on."},
    {4, F_ABOUT, "Copy for bug report", nullptr, "Puts version, build and log path on the clipboard, for a report on GitHub.", "Copy", "Copied. Paste it into your report."},
    {4, F_ABOUT, "Show the last crash report", "The last crash report", "If the game crashed in an earlier run, this puts what is known about it on the clipboard.", "Copy", "If there was one, it is on the clipboard now."},
};

// ---- pictures the launch screen has no use for -----------------------------------------------------------------
inline void glyph(const ui::Canvas& c, int entry, float cx, float cy, float size, uint32_t rgba, float thick) {
    const float h = size / 2;
    const auto P = [&](std::initializer_list<float> uv, bool closed) {
        const float* p = uv.begin();
        const int n = static_cast<int>(uv.size() / 2);
        const auto L = [&](int a, int b) {
            ui::line(c, cx + p[2 * a] * h * ui::kAspect, cy + p[2 * a + 1] * h, cx + p[2 * b] * h * ui::kAspect, cy + p[2 * b + 1] * h, thick, rgba);
        };
        for (int i = 0; i + 1 < n; ++i) L(i, i + 1);
        if (closed) L(n - 1, 0);
    };
    switch (entry) {
        case E_CONTINUE: P({-0.46f, -0.74f, 0.74f, 0.f, -0.46f, 0.74f}, true); break;
        case E_MAP:
            P({-0.84f, -0.54f, -0.28f, -0.78f, 0.28f, -0.54f, 0.84f, -0.78f, 0.84f, 0.54f, 0.28f, 0.78f, -0.28f, 0.54f, -0.84f, 0.78f}, true);
            P({-0.28f, -0.78f, -0.28f, 0.54f}, false), P({0.28f, -0.54f, 0.28f, 0.78f}, false);
            break;
        case E_SETTINGS: ui::icon(c, ui::I_SLIDERS, cx, cy, size, rgba, thick); break;
        case E_SAVE: ui::icon(c, ui::I_DISK, cx, cy, size, rgba, thick); break;
        case E_LOAD: P({-0.84f, -0.60f, -0.24f, -0.60f, 0.f, -0.34f, 0.84f, -0.34f, 0.84f, 0.66f, -0.84f, 0.66f}, true); break;
        case E_PROGRESS:
            P({-0.80f, 0.76f, 0.80f, 0.76f}, false), P({-0.50f, 0.42f, -0.50f, 0.f}, false), P({0.f, 0.42f, 0.f, -0.40f}, false),
                P({0.50f, 0.42f, 0.50f, -0.80f}, false);
            break;
        case E_HELP: ui::icon(c, ui::I_INFO, cx, cy, size, rgba, thick); break;
        case E_GAME:
            P({0.10f, -0.80f, -0.74f, -0.80f, -0.74f, 0.80f, 0.10f, 0.80f}, false);
            P({-0.24f, 0.f, 0.80f, 0.f}, false), P({0.48f, -0.32f, 0.80f, 0.f, 0.48f, 0.32f}, false);
            break;
        case E_MENU: ui::icon(c, ui::I_LIST, cx, cy, size, rgba, thick); break;
        default: ui::icon(c, ui::I_CUBE, cx, cy, size, rgba, thick); break;
    }
}
inline void arrow(const ui::Canvas& c, float cx, float cy, int dir, uint32_t rgba) {  // < or >
    const float w = 0.0052f * ui::kAspect, h = 0.0085f;
    ui::line(c, cx - dir * w * 0.5f, cy - h, cx + dir * w * 0.5f, cy, 0.0024f, rgba);
    ui::line(c, cx + dir * w * 0.5f, cy, cx - dir * w * 0.5f, cy + h, 0.0024f, rgba);
}

// ---- the page: measures ----------------------------------------------------------------------------------------
constexpr float kPanelY = 0.244f, kListW = 0.262f, kEntryH = 0.054f, kEntryGap = 0.013f, kPad = 0.007f;
constexpr float kSideX = ui::kL + kListW + 0.018f, kSideW = ui::kR - kSideX;
constexpr float kGroupW = 0.170f, kRowsX = ui::kL + kGroupW + 0.016f, kRowsW = ui::kR - kRowsX, kRowH = 0.060f;
constexpr int kRowsShown = 8;
constexpr float kRowsH = kRowsShown * kRowH + 2 * kPad;
inline bool gapBefore(int entry) { return entry == E_MENU || entry == E_GAME; }

inline void title(const ui::Canvas& c, const State& s, const char* name, const char* sub) {
    ui::label(c, name, ui::kL, 0.140f, 0.042f, ui::kText, 0, 0.40f);
    if (sub && *sub) ui::label(c, sub, ui::kL, 0.196f, 0.0190f, ui::kText2, 0, 0.46f);
    (void)s;
}

inline Action pageHome(const ui::Canvas& c, State& s, const ui::Input& in) {
    title(c, s, T(s, "Paused"), T(s, "The game stands still until you continue."));
    if (!s.clock.empty()) {
        ui::label(c, s.clock.c_str(), ui::kR, 0.140f, 0.036f, ui::kText, 2);
        ui::label(c, T(s, "Time in the game"), ui::kR, 0.196f, 0.0165f, ui::kText3, 2, 0.24f);
    }
    const auto list = entries(s);
    const int n = static_cast<int>(list.size());
    int at = entryAt(s, list, in), gaps = 0;
    for (const int e : list) gaps += gapBefore(e);
    const float h = n * kEntryH + gaps * kEntryGap + 2 * kPad;
    ui::panel(c, ui::kL, kPanelY, kListW, h);
    int fire = in.enter ? at : -1;
    float y = kPanelY + kPad;
    std::vector<float> ys;
    for (int i = 0; i < n; ++i) {
        if (gapBefore(list[i])) {
            c.rect(ui::kL + 0.014f, y + kEntryGap / 2, kListW - 0.028f, vhslate::kHair, ui::col(vhslate::kLine, 0xA0));
            y += kEntryGap;
        }
        ys.push_back(y);
        if (ui::inside(in, ui::kL, y, kListW, kEntryH) && in.click) at = i, fire = i;
        y += kEntryH;
    }
    s.sel = list[static_cast<size_t>(at)];
    for (int i = 0; i < n; ++i) {
        const bool hot = ui::inside(in, ui::kL, ys[i], kListW, kEntryH), focus = i == at;
        const float ix = ui::kL + 0.0045f, iw = kListW - 0.009f, iy = ys[i] + 0.002f, ih = kEntryH - 0.004f;
        if (focus) ui::edged(c, ix, iy, iw, ih, vhslate::kRadiusButton, ui::kMint, ui::kTint, 0.0022f);
        else if (hot) ui::box(c, ix, iy, iw, ih, vhslate::kRadiusButton, ui::kRaised);
        const float mid = ys[i] + kEntryH / 2;
        glyph(c, list[i], ix + 0.022f, mid, 0.022f, focus ? ui::kMint : hot ? ui::kText : ui::kText2, 0.0021f);
        ui::label(c, T(s, kEntry[list[i]].name), ix + 0.044f, mid, 0.0205f, ui::kText, 0, iw - 0.056f);
    }
    // the right side: what the entry does, and what there is to know before
    const EntryText& e = kEntry[s.sel];
    const float x = kSideX, tx = x + 0.026f, wide = kSideW - 0.052f, side = std::max(h, 0.460f);
    ui::panel(c, x, kPanelY, kSideW, side);
    glyph(c, s.sel, tx + 0.020f * ui::kAspect, kPanelY + 0.056f, 0.038f, ui::kMint, 0.0026f);
    ui::label(c, T(s, e.name), tx + 0.036f, kPanelY + 0.056f, 0.030f, ui::kText, 0, wide - 0.036f);
    float ty = ui::para(c, T(s, e.what), tx, kPanelY + 0.104f, wide, 0.0195f, ui::kText2, 0, 4) + 0.018f;
    const auto line = [&](const char* name, const std::string& value, uint32_t colour) {
        c.rect(tx, ty, wide, vhslate::kHair, ui::col(vhslate::kLine, 0xA0));
        ui::label(c, name, tx, ty + 0.025f, 0.0175f, ui::kText2, 0, wide * 0.52f);
        ui::label(c, value.c_str(), tx + wide, ty + 0.025f, 0.0190f, colour, 2, wide * 0.44f);
        ty += 0.050f;
    };
    if (s.sel == E_CONTINUE) {
        if (!s.menuKeys.empty()) line(T(s, "VINC\xC3\x98 menu"), s.menuKeys, ui::kText);
        if (s.modsOn >= 0) line(T(s, "Mods on"), std::to_string(s.modsOn), ui::kText);
    } else if (s.sel == E_SETTINGS) {
        const auto count = [&](int area) { return std::to_string(rowsOf(s, area, -1).size()); };
        line(T(s, "Game"), s.gameRows ? count(GAME) : T(s, "in the game's own menu"), s.gameRows ? ui::kText : ui::kText2);
        line("VINC\xC3\x98", count(OURS), ui::kText);
    } else if (s.sel == E_MENU && !s.menuKeys.empty()) {
        line(T(s, "Key while you play"), s.menuKeys, ui::kText);
    } else if (s.sel == E_LIBRARY && s.modsOn >= 0) {
        line(T(s, "Mods on"), std::to_string(s.modsOn), ui::kText);
    } else if ((s.sel == E_SAVE || s.sel == E_LOAD) && !s.saves.empty()) {
        ui::label(c, T(s, "Your saved games"), tx, ty + 0.012f, 0.0165f, ui::kText3, 0, wide);
        ty += 0.032f;
        int shown = 0;
        for (const Save& v : s.saves) {
            if (shown++ == 4) break;
            line(ui::shortened(v.automatic ? text(s, "Autosave") : v.name, wide * 0.52f, 0.0175f).c_str(), v.when, ui::kText);
        }
    }
    if (e.games && s.sel != E_GAME) {
        const bool opens = direct(s, s.sel);
        const float ny = kPanelY + side - (opens ? 0.044f : 0.074f);
        ui::icon(c, ui::I_INFO, tx + 0.010f * ui::kAspect, ny + 0.012f, 0.019f, opens ? ui::kText3 : ui::kAmber, 0.0018f);
        ui::para(c, opens ? T(s, "Opens the game's own page.") : T(s, "It cannot be opened directly yet: choose it in the game's own pause menu."),
                 tx + 0.022f, ny, wide - 0.022f, 0.0170f, ui::kText2, 0, 2);
    }
    ui::footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Continue")}});
    return entryChosen(s, fire >= 0, in.esc);
}

// ---- the settings ----------------------------------------------------------------------------------------------
// One control at the right end of a row. Changes R and says so; OPENS: the button that leads to the game's own page.
struct Touched {
    bool changed = false, run = false, opens = false;
    explicit operator bool() const { return changed || run || opens; }
};
inline Action gamesSettings(const State& s) { return {direct(s, E_SETTINGS) ? OPEN : GAME_MENU, E_SETTINGS}; }
// What the keys do to the row with the focus.
inline Touched rowKeys(Row& r, const ui::Input& in) {
    Touched t;
    const int dir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
    if (!r.live) t.opens = in.enter;
    else if (r.kind == R_ACTION) t.run = in.enter || in.space;
    else if (dir) {
        const double to = r.kind == R_TOGGLE ? (dir > 0 ? 1.0 : 0.0) : stepped(r, dir);
        t.changed = to != r.now, r.now = to;
    } else if (r.kind != R_SLIDER && (in.enter || in.space)) r.now = stepped(r, 1), t.changed = true;
    return t;
}
inline void rowAction(const State& s, const Touched& t, int row, Action& act) {
    if (t.changed) act = {SET, row, s.rows[static_cast<size_t>(row)].now};
    else if (t.run) act = {RUN, row};
    else if (t.opens) act = gamesSettings(s);
}
inline void sliderTo(Row& r, float part) {  // PART of the way from its low end, on a whole step
    const double step = r.step > 0 ? r.step : 1, to = r.lo + std::clamp(part, 0.f, 1.f) * (r.hi - r.lo);
    r.now = std::clamp(r.lo + std::floor((to - r.lo) / step + 0.5) * step, r.lo, r.hi);
}
// The row the arrows and the wheel lead to, from group to group through the whole side.
inline int rowAt(const State& s, const std::vector<int>& all, const ui::Input& in, int wheel) {
    const int n = static_cast<int>(all.size()), move = (in.down ? 1 : 0) - (in.up ? 1 : 0) - wheel;
    const int place = static_cast<int>(std::find(all.begin(), all.end(), pickedRow(s, s.area)) - all.begin());
    return all[static_cast<size_t>(std::clamp(place + move, 0, n - 1))];
}
enum Tone { QUIET, GOOD, WARN, BAD };
struct Said {  // the words under the rows: what the row is about, or what went wrong
    std::string text;
    int tone = QUIET;
};
inline Said saidOf(const State& s, int row) {
    if (!s.trouble.empty()) return {text(s, s.trouble), BAD};
    if (!s.done.empty()) return {text(s, s.done), GOOD};
    if (s.asleep) return {T(s, "The game's scripts stand still right now. What you change is set as soon as they go on."), WARN};
    return {text(s, s.rows[static_cast<size_t>(row)].help), QUIET};
}
// A button in a row, RIGHT its right end: as high as a choice, its words as large as the row's other values. Gives its width.
inline float rowButton(const ui::Canvas& c, const ui::Input& in, float right, float mid, const char* verb, bool focus, bool& pressed) {
    const float h = 0.040f, w = std::clamp(ui::textWidth(verb, 0.0175f) + 0.034f, 0.096f, 0.200f), x = right - w, y = mid - h / 2;
    const bool hot = ui::inside(in, x, y, w, h);
    ui::edged(c, x, y, w, h, vhslate::kRadiusButton, hot || focus ? ui::kLineHot : ui::kLine, hot ? ui::kRaised : ui::kBg);
    ui::label(c, verb, x + w / 2, mid, 0.0175f, hot || focus ? ui::kText : ui::kText2, 1, w - 0.016f);
    pressed = hot && in.click;
    return w;
}
inline Touched control(const ui::Canvas& c, const State& s, const ui::Input& in, Row& r, float x, float mid, float w, bool focus, bool hotRow) {
    Touched t;
    const float right = x + w - 0.016f;
    if (!r.live) {
        const char* verb = T(s, "In the game's menu");
        const float bw = rowButton(c, in, right, mid, verb, focus, t.opens);
        ui::label(c, valueText(s, r).c_str(), right - bw - 0.012f, mid, 0.0175f, ui::kText2, 2, 0.120f);
        return t;
    }
    const uint32_t ink = focus || hotRow ? ui::kText : ui::kText2;
    if (r.kind == R_TOGGLE) {
        ui::checkbox(c, right - 0.028f * ui::kAspect, mid, 0.028f, r.now != 0, hotRow, false, ui::kSurface);
        ui::label(c, valueText(s, r).c_str(), right - 0.028f * ui::kAspect - 0.010f, mid, 0.0175f, r.now != 0 ? ink : ui::kText3, 2, 0.060f);
        if (hotRow && in.click) r.now = stepped(r, 1), t.changed = true;
    } else if (r.kind == R_CHOICE) {
        const float cw = 0.200f, ch = 0.040f, cx = right - cw;
        ui::edged(c, cx, mid - ch / 2, cw, ch, vhslate::kRadiusButton, focus ? ui::kLineHot : ui::kLine, ui::kBg);
        for (const int dir : {-1, 1}) {
            const float ax = dir < 0 ? cx : cx + cw - 0.026f;
            const bool hot = ui::inside(in, ax, mid - ch / 2, 0.026f, ch);
            if (hot) ui::box(c, ax + 0.002f, mid - ch / 2 + 0.004f, 0.022f, ch - 0.008f, 0.005f, ui::kRaised);
            arrow(c, ax + 0.013f, mid, dir, hot ? ui::kMint : focus ? ui::kText : ui::kText3);
        }
        ui::label(c, valueText(s, r).c_str(), cx + cw / 2, mid, 0.0175f, ink, 1, cw - 0.060f);
        if (in.click && ui::inside(in, cx, mid - ch / 2, cw, ch)) r.now = stepped(r, in.mx < cx + cw / 2 ? -1 : 1), t.changed = true;
    } else if (r.kind == R_SLIDER) {
        const float vw = 0.044f, sw = 0.146f, sx = right - vw - sw, part = r.hi > r.lo ? static_cast<float>((r.now - r.lo) / (r.hi - r.lo)) : 0.f;
        ui::box(c, sx, mid - 0.003f, sw, 0.006f, 0.003f, ui::kLine);
        if (part > 0.02f) ui::box(c, sx, mid - 0.003f, sw * std::min(1.f, part), 0.006f, 0.003f, ui::kMint);
        ui::disc(c, sx + sw * std::clamp(part, 0.f, 1.f), mid, 0.0095f, focus || hotRow ? ui::kText : ui::kText2);
        ui::label(c, valueText(s, r).c_str(), right, mid, 0.0175f, ink, 2, vw - 0.006f);
        if (in.click && ui::inside(in, sx - 0.008f, mid - 0.020f, sw + 0.016f, 0.040f)) {
            sliderTo(r, (in.mx - sx) / sw), t.changed = true;
        }
    } else {
        const char* verb = T(s, r.verb.empty() ? "Select" : r.verb.c_str());
        const float bw = rowButton(c, in, right, mid, verb, focus, t.run);
        if (!r.value.empty()) ui::label(c, valueText(s, r).c_str(), right - bw - 0.012f, mid, 0.0175f, ink, 2, 0.140f);
    }
    return t;
}
// Under the groups, on both sides: every setting of the game, on its own pages. Ours has only those whose meaning is known.
inline bool allOfTheGame(const ui::Canvas& c, State& s, const ui::Input& in) {
    return ui::button(c, in, ui::kL + 0.0045f, kPanelY + kRowsH - 0.058f, kGroupW - 0.009f, 0.052f, T(s, "All of the game's settings"), ui::SECONDARY);
}
inline Action pageSettings(const ui::Canvas& c, State& s, const ui::Input& in, int wheel, bool tab) {
    title(c, s, T(s, "Settings"), s.area == GAME ? T(s, "What you change here is changed in the game's own menu too.") : T(s, "The settings you need most. All of them: F4 > SETTINGS."));
    // the two sides
    const float tw = 0.126f, th = 0.046f, ty = 0.142f;
    const char* const sides[2] = {T(s, "Game"), "VINC\xC3\x98"};
    if (tab) s.area = 1 - s.area;
    for (int i = 0; i < 2; ++i) {
        const float x = ui::kR - (2 - i) * tw - (1 - i) * 0.006f;
        const bool hot = ui::inside(in, x, ty, tw, th);
        if (hot && in.click) s.area = i;
        if (i == s.area) ui::box(c, x, ty, tw, th, vhslate::kRadiusButton, ui::kMint);
        else ui::edged(c, x, ty, tw, th, vhslate::kRadiusButton, hot ? ui::kLineHot : ui::kLine, hot ? ui::kRaised : ui::kSurface);
        ui::label(c, sides[i], x + tw / 2, ty + th / 2, 0.0190f, i == s.area ? ui::kInk : hot ? ui::kText : ui::kText2, 1, tw - 0.012f);
    }
    Action act;
    const auto back = [&] {
        const char* word = T(s, "Back");
        return ui::button(c, in, ui::kL, ui::kActY, kGroupW, vhslate::kButton, word, ui::SECONDARY) || in.esc;
    };
    const auto all = rowsOf(s, s.area, -1);
    if (all.empty()) {  // the game's side, and nothing of it can be read
        ui::panel(c, ui::kL, kPanelY, ui::kR - ui::kL, kRowsH);
        ui::icon(c, ui::I_SLIDERS, 0.5f, kPanelY + 0.120f, 0.060f, ui::kMint, 0.0026f);
        ui::label(c, s.area == GAME ? T(s, "The game's settings cannot be read here yet") : T(s, "Nothing to show yet"), 0.5f, kPanelY + 0.206f, 0.026f, ui::kText, 1, 0.62f);
        if (s.area == GAME) {
            ui::para(c, T(s, "They are all in the game's own menu. It opens with the button, and the game's Esc brings you back into the game."), 0.28f, kPanelY + 0.240f, 0.44f, 0.0190f, ui::kText2, 1, 3);
            const char* open = T(s, "Open the game's menu");
            const float w = ui::buttonWidth(open, vhslate::kButton, 0.22f);
            if (ui::button(c, in, 0.5f - w / 2, kPanelY + 0.356f, w, vhslate::kButton, open, ui::PRIMARY, true) || in.enter) act = gamesSettings(s);
        }
        ui::footer(c, {{"Tab", s.area == GAME ? "VINC\xC3\x98" : T(s, "Game")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Back")}});
        if (back()) s.page = P_HOME;
        return act;
    }
    // the focus moves through the whole side, from group to group
    const int before = pickedRow(s, s.area);
    int index = rowAt(s, all, in, wheel);
    // the groups at the left
    const auto groups = groupsOf(s, s.area);
    ui::panel(c, ui::kL, kPanelY, kGroupW, kRowsH);
    for (size_t g = 0; g < groups.size(); ++g) {
        const float y = kPanelY + kPad + g * 0.052f;
        const bool hot = ui::inside(in, ui::kL, y, kGroupW, 0.052f);
        if (hot && in.click) index = rowsOf(s, s.area, groups[g]).front();
        const bool on = s.rows[static_cast<size_t>(index)].group == groups[g];
        if (on) ui::box(c, ui::kL + 0.0045f, y + 0.002f, kGroupW - 0.009f, 0.048f, vhslate::kRadiusButton, ui::kTint);
        else if (hot) ui::box(c, ui::kL + 0.0045f, y + 0.002f, kGroupW - 0.009f, 0.048f, vhslate::kRadiusButton, ui::kRaised);
        if (on) c.rect(ui::kL + 0.0045f, y + 0.014f, 0.0030f * ui::kAspect, 0.024f, ui::kMint);
        ui::label(c, T(s, groupName(s.area, groups[g])), ui::kL + 0.020f, y + 0.026f, 0.0185f, on ? ui::kText : hot ? ui::kText : ui::kText2, 0, kGroupW - 0.032f);
    }
    // its rows; more than fit are scrolled so that the focus stays in sight
    const auto rows = rowsOf(s, s.area, s.rows[static_cast<size_t>(index)].group);
    const int count = static_cast<int>(rows.size());
    int focus = static_cast<int>(std::find(rows.begin(), rows.end(), index) - rows.begin());
    const int first = std::clamp(focus - kRowsShown + 2, 0, std::max(0, count - kRowsShown));
    ui::panel(c, kRowsX, kPanelY, kRowsW, kRowsH);
    const bool bar = count > kRowsShown;
    const float w = kRowsW - (bar ? 0.012f : 0.f);
    for (int k = 0; k < std::min(kRowsShown, count - first); ++k) {
        const int i = rows[static_cast<size_t>(first + k)];
        Row& r = s.rows[static_cast<size_t>(i)];
        const float y = kPanelY + kPad + k * kRowH, mid = y + kRowH / 2;
        const bool hot = ui::inside(in, kRowsX, y, w, kRowH), on = i == index;
        if (k) c.rect(kRowsX + 0.016f, y, w - 0.032f, vhslate::kHair, ui::col(vhslate::kLine, 0x80));
        if (on) ui::edged(c, kRowsX + 0.0045f, y + 0.003f, w - 0.009f, kRowH - 0.006f, vhslate::kRadiusButton, ui::kMint, hot ? ui::kRaised : ui::kSurface, 0.0022f);
        else if (hot) ui::box(c, kRowsX + 0.0045f, y + 0.003f, w - 0.009f, kRowH - 0.006f, vhslate::kRadiusButton, ui::kRaised);
        ui::label(c, T(s, r.name.c_str()), kRowsX + 0.020f, mid, 0.0190f, ui::kText, 0, w - 0.020f - (r.live && r.kind != R_ACTION ? 0.234f : 0.300f));
        Touched t = control(c, s, in, r, kRowsX, mid, w, on, hot);
        if (hot && in.click) index = i;
        if (on && !t) t = rowKeys(r, in);
        rowAction(s, t, i, act);
    }
    if (act.what != NOTHING || index != before) s.trouble.clear(), s.done.clear();
    if (bar) {
        const float full = kRowsH - 0.028f, part = full * kRowsShown / count, sx = kRowsX + kRowsW - 0.0095f;
        ui::box(c, sx, kPanelY + 0.014f, 0.0030f, full, 0.002f, ui::kBar);
        ui::box(c, sx, kPanelY + 0.014f + (full - part) * first / (count - kRowsShown), 0.0030f, part, 0.002f, ui::kLineHot);
    }
    pickRow(s, s.area, index);
    // what the row is about, or what went wrong
    const Said said = saidOf(s, index);
    const std::string& help = said.text;
    const uint32_t colour = said.tone == BAD ? ui::kRed : said.tone == GOOD ? ui::kMint : said.tone == WARN ? ui::kAmber : ui::kText2;
    if (!help.empty()) {
        ui::icon(c, ui::I_INFO, kRowsX + 0.012f, ui::kActY + 0.013f, 0.019f, colour, 0.0018f);
        ui::para(c, help, kRowsX + 0.026f, ui::kActY, kRowsW - 0.032f, 0.0175f, colour, 0, 3);
    }
    ui::footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"\xE2\x86\x90 \xE2\x86\x92", T(s, "Change")}, {"Tab", s.area == GAME ? "VINC\xC3\x98" : T(s, "Game")}, {"Esc", T(s, "Back")}});
    if (allOfTheGame(c, s, in)) act = gamesSettings(s);
    if (back()) s.page = P_HOME;
    return act;
}

}  // namespace vhescui
#include "esc_look.h"  // the open look
namespace vhescui {

// One frame: draws the page, changes the state, and says what is to be done. WHEEL: notches, up is positive. LEAVING: only
// the picture, while the pause ends.
// CANVAS is the real one. The page is laid out for 16:9: on a window of that shape it is drawn on as it is, on any other one
// (State::base.wide) through the fit of the launch screen (launch_look.h), which keeps the layout's proportions and puts the
// pointer where it is in the layout.
inline Action frame(const ui::Canvas& canvas, State& s, const ui::Input& given, int wheel = 0, bool tab = false, bool leaving = false) {
    if (s.look == OPEN_LOOK) return openFrame(canvas, s, given, wheel, tab, leaving);
    s.base.page = ui::COVER;  // the ground with the quiet coast on the first page, plain on the other
    const bool calm = s.base.calm;
    s.base.calm = calm || s.page != P_HOME;
    ui::background(canvas, s.base);
    s.base.calm = calm, s.base.page = ui::LANG;  // the bar with the name and the version, without its languages
    const auto on = [&](const ui::Canvas& c, const ui::Input& mine) {
        ui::topBar(c, s.base, ui::Input{});
        const ui::Input in = leaving ? ui::Input{} : mine;
        const Action act = s.page == P_SETTINGS ? pageSettings(c, s, in, wheel, tab) : pageHome(c, s, in);
        if (!leaving) ui::pointer(c, mine);
        return act;
    };
    if (ui::fitsAsIs(s.base.wide)) return on(canvas, given);
    const ui::Fitting fitting(canvas, ui::fitFor(s.base.wide));
    return on(fitting.fitted, ui::fitInput(given, ui::g_fit));
}
}  // namespace vhescui
