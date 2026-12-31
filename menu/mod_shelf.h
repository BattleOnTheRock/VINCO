// MODS > Library as a mod manager: a bar of tabs, on the left what there is, in the middle the mods, on the right the chosen one.
// The player's own picture was the model (2026-12-30). It shows nothing the menu does not know: no popularity, no "online".
// Knows neither the game nor the Lua host: mod_library.inc fills a View and gets back what was clicked, tools/shelf_preview.cpp draws it
// without a game. Places are pixels of a 1920 x 1080 window, as in hub_ui.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "deck_parts.h"
#include "vinco_ui.h"

namespace vhshelf {
using namespace vhdeck;  // colours, panels, signs, the tab bar: one place for the look (deck_parts.h)

// ---------------------------------------------------------------- where things lie
constexpr float kTop = 146.f, kH = 830.f, kBottom = kTop + kH;
constexpr float kLeftX = 40.f, kLeftW = 310.f, kGap = 18.f, kMidW = 946.f;
constexpr float kMidX = kLeftX + kLeftW + kGap, kRightX = kMidX + kMidW + kGap, kRightW = 1880.f - kRightX;
constexpr float kListTop = kTop + 126.f, kListH = kH - 126.f - 62.f;  // between the filters and the line below
constexpr int kRows = 6, kCols = 3, kGridRows = 3;
constexpr float kRowPitch = kListH / kRows, kRowBoxH = kRowPitch - 8.f;
constexpr float kFootY = 996.f;

enum What { W_TAB, W_FILTER, W_CATEGORY, W_SEARCH, W_SEARCH_CLEAR, W_SORT, W_ORIGIN, W_LAYOUT, W_ROW, W_ROW_SWITCH, W_ROW_STAR, W_SINGLE,
            W_HOME_MOD, W_OPEN, W_GUIDE, W_MORE, W_MENU, W_CLOSE, W_RESET, W_LOOK };
using Hit = void (*)(const Rect&, int what, int index);

// ---------------------------------------------------------------- what is shown
struct Tag { std::string text; uint32_t colour = vhui::kMuted; };
struct Mod {
    std::string name, line, version, category;
    std::vector<Tag> tags;
    bool on = false, waits = false, failed = false, favourite = false, ours = false;
    int picture = -1;  // the mod's own preview.png as a texture; -1: the sign of its category
};
struct Category { std::string name; int count = 0; bool active = false; };
struct View {
    std::vector<std::string> tabs;
    int tab = 0;
    int on = 0, off = 0, errors = 0;
    int parts = 0, partsOn = 0;  // of Better Life; 0: it is not there
    std::string home;            // the name of that mod
    std::vector<Category> categories;
    std::vector<int> filters;    // the numbers of the filters below, as they are clicked
    std::vector<std::string> filterNames;
    int filter = 0;
    std::string search, sort, origin;
    bool searchOn = false, caret = false, grid = false, single = false, hasParts = false;
    std::vector<Mod> mods;       // those on the screen
    int first = 0, total = 0, chosen = -1;  // chosen: counted in mods
    std::string empty;           // why there is none
    std::vector<std::pair<std::string, std::string>> hints;
    std::string closeKey = "F4", state;  // state: the line at the bottom left
    uint32_t stateColour = vhui::kGreen;
    float mx = -1, my = -1;      // the mouse, -1: not there
};

// ---------------------------------------------------------------- colours, shapes
inline uint32_t categoryColour(const std::string& category) {
    if (category == "Bundles") return kGlow;
    if (category == "Life") return 0xF07AB8FF;
    if (category == "Driving") return vhui::kBlue;
    if (category == "Jobs") return vhui::kAmber;
    if (category == "World") return vhui::kGreen;
    if (category == "Displays") return 0x48D6F0FF;
    if (category == "Tools") return 0xC69CF5FF;
    return 0x9FB0C4FF;
}
inline int signOf(const std::string& category) {
    if (category == "Bundles") return S_CITY;
    if (category == "Life") return S_HEART;
    if (category == "Driving") return S_WHEEL;
    if (category == "Jobs") return S_CASE;
    if (category == "World") return S_GLOBE;
    if (category == "Displays") return S_SCREEN;
    if (category == "Tools") return S_WRENCH;
    if (category == "From others") return S_BOX;
    return S_MORE;
}
// A mod's picture: its own, or a small evening over the city in the colour of its category, with the category's sign.
inline void picture(const Rect& r, const Mod& m, bool large = false) {
    const uint32_t c = categoryColour(m.category);
    if (m.picture >= 0) {
        vinco::draw::image(m.picture, {vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h)}, m.on || large ? 1.f : 0.55f);
        softFrame(r, alpha(c, 0x90), 4);
        return;
    }
    softR(r, 0x0C1622FF, 4);
    const float x = r.x, y = r.y, R1 = r.x + r.w, b = r.y + r.h, ground = b - r.h * 0.16f;
    blend({x + 1, y + 1, R1 - 1, y + 1, R1 - 1, ground, x + 1, ground}, alpha(c, m.on || large ? 0x26 : 0x12), alpha(c, m.on || large ? 0x9A : 0x40), y, ground);
    static const float kSkyline[] = {0.30f, 0.52f, 0.38f, 0.66f, 0.44f, 0.58f, 0.34f, 0.74f, 0.50f, 0.40f, 0.62f, 0.36f};  // how high the houses are
    const float step = r.w / 12.f;
    for (int i = 0; i < 12; ++i) {
        const float high = r.h * 0.62f * kSkyline[i];
        vhhub::R(x + i * step + 1, ground - high, step - 2, high, 0x0A1420FF);
    }
    vhhub::R(x + 1, ground, r.w - 2, b - ground - 1, 0x0A1420FF);
    vhhub::hairline(x + 1, ground, r.w - 2, 1, alpha(c, 0xB0));
    const float s = std::min(r.w, r.h) * (large ? 0.34f : 0.42f), cy = y + r.h * 0.47f;
    if (!large) {
        softR({x + r.w / 2 - s * 0.82f, cy - s * 0.82f, s * 1.64f, s * 1.64f}, 0x08111AD8, 10);
        sign(signOf(m.category), x + r.w / 2, cy, s, m.on ? c : alpha(c, 0xA0), 2.2f);
    }
    softFrame(r, alpha(c, 0x80), 4);
}
inline void ourMark(float x, float cy) {  // a mod that comes with the menu
    softR({x, cy - 9, 18, 18}, kGlow, 9);
    sign(S_TICK, x + 9, cy, 11, vhui::kInk, 2.2f);
}
// A plate with a word in it, from X; returns where the next one may start.
inline float tag(float x, float y, const Tag& t, float px = 12.f, float h = 24.f) {
    const vhlang::Shown words = vhlang::shown(t.text);
    const float w = vhui::textW(words, px) + 20.f;
    softR({x, y, w, h}, alpha(t.colour, 0x24), 6);
    softFrame({x, y, w, h}, alpha(t.colour, 0x90), 6);
    TC(words, x + w / 2, y, h, px, vhui::kText, 1);
    return x + w + 8;
}
inline float tagWidth(const Tag& t, float px = 12.f) { return vhui::textW(vhlang::shown(t.text), px) + 28.f; }
// The switch with its word: "On" in green, "Off" quiet, "Waits" and "Error" as they are.
inline void stateSwitch(float xr, float cy, const Mod& m) {
    const uint32_t c = m.failed ? vhui::kRed : m.waits ? vhui::kAmber : m.on ? vhui::kGreen : vhui::kMuted;
    const char* const word = m.failed ? "Error" : m.waits ? "Waits" : m.on ? "On" : "Off";
    pill(xr, cy, word, c, m.on || m.waits, m.on || m.failed || m.waits);
}

// ---------------------------------------------------------------- the frame: name, tabs, foot
inline void drawFrame(const View& v, Hit hit) {
    static const int kSigns[] = {S_PUZZLE, S_LAYERS, S_USER, S_BOX, S_CHECK};
    pointer() = {v.mx, v.my};
    ground();
    wordmark(vhui::kBrandName, vhui::upper("Mod manager"), 270);
    slantTabs(v.tabs, kSigns, 5, v.tab, 340, 1290, false, {}, [&](const Rect& r, int i) { hit(r, W_TAB, i); });
    // back to the rest of the menu, and out of it
    const Rect menu{1650, 40, 160, 54};
    plate(menu, over(menu) ? kGlassAlt : kGlass, over(menu) ? kGlow : kEdge, kRadRow);
    closeButton();
    sign(S_GRID, menu.x + 28, menu.y + 27, 16, kGlow);
    TCin("Whole menu", menu.x + 48, menu.y, menu.h, 14, menu.w - 58, vhui::kText, 0);
    hit(menu, W_MENU, 0), hit(kCloseButton, W_CLOSE, 0);
    // the foot
    foot(kFootY);
    const float cy = kFootY + (vhhub::kRefH - kFootY) / 2;
    softR({52, cy - 11, 22, 22}, v.stateColour, 11);
    if (v.stateColour == vhui::kGreen) sign(S_TICK, 63, cy, 13, vhui::kInk, 2.6f);
    else TC("!", 63, cy - 11, 22, 15, vhui::kInk, 1);
    const float says = std::min(520.f, vhui::textW(vhlang::shown(v.state), 14) + 4);
    TCin(v.state, 86, cy - 14, 28, 14, 520, v.stateColour, 0);
    const float left = 86 + says + 40, key = closeKey(v.closeKey, 1880, cy);
    vhui::footerHints(v.hints, {left, key - 16}, cy);
}

// ---------------------------------------------------------------- left: what there is
inline void drawOverview(const View& v, Hit hit) {
    const Rect c{kLeftX, kTop, kLeftW, kH};
    panel(c);
    const float x = c.x + 22, w = c.w - 44;
    T("Overview", x, c.y + 18, 20, vhui::kText);
    vhhub::hairline(x, c.y + 54, w, 1, alpha(kEdge, 0x90));
    struct Number { int n; const char* word; uint32_t colour; int filter; };
    const Number numbers[3] = {{v.on, "switched on", kGlow, 1}, {v.off, "switched off", vhui::kSoft, 2}, {v.errors, v.errors == 1 ? "problem" : "problems", v.errors ? 0xFF8A3CFF : vhui::kSoft, 3}};
    for (int i = 0; i < 3; ++i) {
        const Rect r{x + i * w / 3, c.y + 66, w / 3, 82};
        if (over(r)) softR(r, alpha(kGlow, 0x12), 8);
        TC(std::to_string(numbers[i].n), r.x + r.w / 2, r.y, 48, 34, numbers[i].colour, 1);
        TCin(numbers[i].word, r.x + r.w / 2, r.y + 48, 24, 12.5f, r.w - 6, vhui::kSoft, 1);
        if (i) vhhub::hairline(r.x, r.y + 12, 1, 56, alpha(kEdge, 0x90));
        hit(r, W_FILTER, numbers[i].filter);
    }
    float y = c.y + 164;
    if (v.parts) {
        const Rect r{c.x + 10, y, c.w - 20, 78};
        if (over(r)) softR(r, alpha(kGlow, 0x12), 8);
        vhhub::hairline(x, y - 6, w, 1, alpha(kEdge, 0x90));
        T(vhui::cutTo(v.home, 15, w), x, y + 8, 15, vhui::kText);
        softR({x, y + 36, w, 10}, vhui::kTrack, 5);
        if (v.partsOn) softR({x, y + 36, std::max(10.f, w * v.partsOn / v.parts), 10}, kGlow, 5);
        TC(std::to_string(v.partsOn) + " of " + std::to_string(v.parts) + " parts on", x, y + 50, 22, 12.5f, vhui::kSoft);
        TC(std::to_string(static_cast<int>(std::lround(100.f * v.partsOn / v.parts))) + " %", x + w, y + 50, 22, 12.5f, vhui::kSoft, 2);
        hit(r, W_HOME_MOD, 0);
        y += 90;
    }
    vhhub::hairline(x, y - 4, w, 1, alpha(kEdge, 0x90));
    T("Categories", x, y + 8, 15, vhui::kText);
    y += 38;
    const float foot = v.hasParts ? 116.f : 62.f, room = c.y + c.h - foot - y;
    const float pitch = v.categories.empty() ? 40.f : std::min(44.f, room / v.categories.size());
    for (size_t i = 0; i < v.categories.size(); ++i) {
        const Category& k = v.categories[i];
        const Rect r{c.x + 12, y, c.w - 24, pitch - 4};
        entry(r, k.active, over(r));
        sign(i ? signOf(k.name) : S_PUZZLE, r.x + 26, r.y + r.h / 2, 18, k.active ? kGlow : vhui::kSoft, 1.8f);
        TCin(k.name, r.x + 52, r.y, r.h, 14.5f, r.w - 110, k.active ? vhui::kText : vhui::kSoft, 0);
        TC(std::to_string(k.count), r.x + r.w - 14, r.y, r.h, 14, k.active ? vhui::kText : vhui::kMuted, 2);
        hit(r, W_CATEGORY, static_cast<int>(i));
        y += pitch;
    }
    if (v.hasParts) {  // a bundle as one mod, or each of its parts as a row
        const Rect one{x, c.y + c.h - 104, w / 2, 34}, each{x + w / 2, one.y, w / 2, 34};
        softR({x, one.y, w, 34}, kGlassAlt, 8);
        const Rect on = v.single ? each : one;
        softR(on, alpha(kGlow, 0x30), 8), softFrame(on, kGlow, 8);
        TCin("As one mod", one.x + one.w / 2, one.y, one.h, 12.5f, one.w - 10, v.single ? vhui::kMuted : vhui::kText);
        TCin("Every part", each.x + each.w / 2, each.y, each.h, 12.5f, each.w - 10, v.single ? vhui::kText : vhui::kMuted);
        hit(one, W_SINGLE, 0), hit(each, W_SINGLE, 1);
    }
    const Rect look{x, c.y + c.h - 54, w, 34};
    softFrame(look, over(look) ? kGlow : kEdge, 8);
    TCin("Classic view of this page", look.x + look.w / 2, look.y, look.h, 12.5f, look.w - 16, vhui::kSoft);
    hit(look, W_LOOK, 0);
}

// ---------------------------------------------------------------- middle: search, filters, the mods
inline void drawBar(const View& v, Hit hit) {
    const float y = kTop + 14, x = kMidX + 14, w = kMidW - 28;
    const Rect views{x + w - 100, y, 100, 46}, origin{views.x - 212, y, 200, 46}, sort{origin.x - 232, y, 220, 46}, s{x, y, sort.x - 12 - x, 46};
    softR(s, kGlassAlt, 8);
    softFrame(s, v.searchOn ? kGlow : kEdge, 8);
    sign(S_SEARCH, s.x + 26, s.y + 23, 20, v.searchOn ? kGlow : vhui::kSoft);
    if (v.search.empty() && !v.searchOn) TCin("Search mods  (NUM /)", s.x + 50, s.y, s.h, 14, s.w - 60, vhui::kMuted, 0);
    else TC(vhui::typedText(v.search, 14, s.w - 96, v.searchOn && v.caret), s.x + 50, s.y, s.h, 14, vhui::kText);
    hit(s, W_SEARCH, 0);
    if (!v.search.empty()) {
        const Rect no{s.x + s.w - 40, s.y + 6, 34, 34};
        sign(S_CROSS, no.x + 17, no.y + 17, 14, vhui::kMuted);
        hit(no, W_SEARCH_CLEAR, 0);
    }
    choice(sort, "Order:", v.sort, over(sort)), hit(sort, W_SORT, 0);
    choice(origin, "From:", v.origin, over(origin)), hit(origin, W_ORIGIN, 0);
    for (int i = 0; i < 2; ++i) {
        const Rect r{views.x + i * 52.f, y, 48, 46};
        const bool on = v.grid == (i == 0);
        if (on) softR(r, alpha(kGlow, 0x30), 8);
        softFrame(r, on ? kGlow : kEdge, 8);
        sign(i ? S_LIST : S_GRID, r.x + 24, r.y + 23, 20, on ? kGlow : vhui::kSoft, 2.2f);
        hit(r, W_LAYOUT, i);
    }
    static const int kSigns[] = {S_PUZZLE, S_CHECK, S_POWER, S_ALARM, S_STAR};
    static const uint32_t kColours[] = {kGlow, vhui::kGreen, vhui::kSoft, 0xFF8A3CFF, 0xF2C56BFF};
    float cx = x;
    for (size_t i = 0; i < v.filterNames.size() && i < v.filters.size(); ++i) {
        const vhlang::Shown name = vhlang::shown(v.filterNames[i]);
        const Rect r{cx, y + 58, vhui::textW(name, 13.5f) + 58, 38};
        const bool on = v.filter == v.filters[i];
        const int k = std::clamp(v.filters[i], 0, 4);
        softR(r, on ? alpha(kGlow, 0x2C) : over(r) ? kGlassAlt : kGlass, 8);
        softFrame(r, on ? kGlow : kEdge, 8);
        sign(kSigns[k], r.x + 23, r.y + 19, 17, kColours[k]);
        TC(name, r.x + 42, r.y, r.h, 13.5f, on ? vhui::kText : vhui::kSoft);
        hit(r, W_FILTER, v.filters[i]);
        cx += r.w + 10;
    }
    TC(std::to_string(v.total) + (v.total == 1 ? " mod" : " mods"), x + w, y + 58, 38, 13, vhui::kMuted, 2);
}
inline void starSign(const Rect& r, bool on) { sign(S_STAR, r.x + r.w / 2, r.y + r.h / 2, 20, on ? vhui::kAmber : vhui::kDimText, on ? 2.8f : 1.6f); }
// On whole pixels: a round shape between two of them is drawn with gaps.
inline Rect rowRect(int i) { return {kMidX + 14, std::round(kListTop + i * kRowPitch), kMidW - 28 - 12, std::floor(kRowBoxH / 2) * 2}; }
inline Rect cardRect(int i) {
    const float w = (kMidW - 28 - 12 - 2 * 12) / kCols, h = (kListH - 2 * 12) / kGridRows;
    return {kMidX + 14 + (i % kCols) * (w + 12), kListTop + (i / kCols) * (h + 12), w, h};
}
inline void drawRow(const View&, const Mod& m, const Rect& r, bool chosen, int index, Hit hit) {
    field(r, chosen, over(r));
    const Rect pic{r.x + 12, r.y + 10, (r.h - 20) * 1.6f, r.h - 20};
    picture(pic, m);
    const float x = pic.x + pic.w + 18, xr = r.x + r.w - 14;
    const Rect star{xr - 34, r.y + r.h / 2 - 20, 40, 40};
    starSign(star, m.favourite);
    const float sw = star.x - 10, words = sw - 108 - 16 - x;
    stateSwitch(sw, r.y + r.h / 2, m);
    const float verW = m.version.empty() ? 0.f : vhui::textW(m.version, 13) + 14;
    if (verW > 0) TC("v" + m.version, x + words, r.y + 10, 24, 13, vhui::kMuted, 2);
    const vhlang::Shown name = vhui::cutTo(m.name, 17, words - verW - 40);
    T(name, x, r.y + 10, 17, vhui::kText);
    if (m.ours) ourMark(x + vhui::textW(name, 17) + 10, r.y + 22);
    T(vhui::cutTo(m.line, 13, words), x, r.y + 37, 13, m.failed ? vhui::kRed : vhui::kSoft);
    float tx = x;
    for (const Tag& t : m.tags) {
        if (tx + tagWidth(t) > x + words) break;
        tx = tag(tx, r.y + r.h - 34, t);
    }
    hit(r, W_ROW, index), hit({sw - 112, r.y + 8, 116, r.h - 16}, W_ROW_SWITCH, index), hit(star, W_ROW_STAR, index);
}
inline void drawCard(const View&, const Mod& m, const Rect& r, bool chosen, int index, Hit hit) {
    field(r, chosen, over(r));
    const Rect pic{r.x + 10, r.y + 10, r.w - 20, r.h - 104};
    picture(pic, m);
    const Rect star{pic.x + pic.w - 42, pic.y + 4, 38, 38};
    softR(star, 0x08111AC0, 8);
    starSign(star, m.favourite);
    const float x = r.x + 14, w = r.w - 28;
    const vhlang::Shown name = vhui::cutTo(m.name, 15.5f, w - 30);
    T(name, x, pic.y + pic.h + 8, 15.5f, vhui::kText);
    if (m.ours) ourMark(x + vhui::textW(name, 15.5f) + 8, pic.y + pic.h + 19);
    T(vhui::cutTo(m.line, 12.5f, w), x, pic.y + pic.h + 32, 12.5f, m.failed ? vhui::kRed : vhui::kMuted);
    const float cy = r.y + r.h - 22;
    if (!m.tags.empty() && tagWidth(m.tags[0]) < w - 116) tag(x, cy - 12, m.tags[0]);
    stateSwitch(r.x + r.w - 12, cy, m);
    hit(r, W_ROW, index), hit({r.x + r.w - 124, cy - 18, 118, 36}, W_ROW_SWITCH, index), hit(star, W_ROW_STAR, index);
}
inline void drawMods(const View& v, Hit hit) {
    panel({kMidX, kTop, kMidW, kH});
    drawBar(v, hit);
    const int fits = v.grid ? kCols * kGridRows : kRows;
    for (size_t i = 0; i < v.mods.size() && static_cast<int>(i) < fits; ++i) {
        const int k = static_cast<int>(i);
        if (v.grid) drawCard(v, v.mods[i], cardRect(k), k == v.chosen, v.first + k, hit);
        else drawRow(v, v.mods[i], rowRect(k), k == v.chosen, v.first + k, hit);
    }
    if (v.total > fits) {
        const float cols = v.grid ? static_cast<float>(kCols) : 1.f, all = std::ceil(v.total / cols), shown = fits / cols;
        const float knob = std::max(36.f, kListH * shown / all), at = (kListH - knob) * std::min(1.f, v.first / cols / std::max(1.f, all - shown));
        softR({kMidX + kMidW - 16, kListTop, 5, kListH - 8}, vhui::kTrack, 2);
        softR({kMidX + kMidW - 16, kListTop + at, 5, knob - 8}, kGlow, 2);
    }
    if (v.mods.empty()) {
        sign(S_SEARCH, kMidX + kMidW / 2, kListTop + 130, 60, vhui::kDimText, 4);
        float y = kListTop + 190;
        for (const auto& line : vhhub::wrapTo(v.empty, 15, 620, 4)) TC(line, kMidX + kMidW / 2, y, 26, 15, vhui::kSoft, 1), y += 26;
    }
    const float y = kBottom - 52, x = kMidX + 14;
    vhhub::hairline(x, y - 6, kMidW - 28, 1, alpha(kEdge, 0x90));
    sign(S_LAYERS, x + 14, y + 20, 20, kGlow);
    TCin("Which mod is loaded first: the tab Order of loading. Drag the mods there.", x + 36, y, 40, 13, 560, vhui::kSoft, 0);
    const Rect b{kMidX + kMidW - 14 - 250, y + 1, 250, 38};
    softR(b, over(b) ? kGlassAlt : kGlass, 8), softFrame(b, over(b) ? kGlow : kEdge, 8);
    TCin("Order of loading", b.x + b.w / 2, b.y, b.h, 13, b.w - 20, vhui::kText);
    hit(b, W_TAB, 1);
}

// ---------------------------------------------------------------- right: the chosen mod
struct Fact { int sign; std::string name, value; };
struct Detail {
    Mod mod;
    std::string about;
    std::vector<Fact> facts;
    std::string open = "Open settings";
    bool guide = false, more = false;
};
constexpr Rect kDetailPanel{kRightX, kTop, kRightW, kH};
// Draws the head and the buttons; what lies between them (from the returned y to the returned bottom) is the caller's: what it can do, what it
// needs, its settings.
inline std::pair<float, float> drawDetail(const View&, const Detail& d, Hit hit) {
    const Rect& c = kDetailPanel;
    panel(c);
    const float x = c.x + 22, w = c.w - 44;
    float y = c.y + 20;
    if (!d.more) {
        const Rect pic{x, y, w, 218};
        picture(pic, d.mod, true);
        if (d.mod.picture < 0) {
            const float px = std::min(38.f, 38.f * (w - 40) / std::max(1.f, vhui::textW(vhlang::shown(d.mod.name), 38.f)));
            TC(vhlang::shown(d.mod.name), x + w / 2, y + 22, 60, px, vhui::kText, 1);
            sign(signOf(d.mod.category), x + w / 2, y + 112, 44, categoryColour(d.mod.category), 3);
        }
        y += pic.h + 16;
    }
    const vhlang::Shown name = vhui::cutTo(d.mod.name, 23, w - 40);
    T(name, x, y, 23, vhui::kText);
    if (d.mod.ours) ourMark(x + vhui::textW(name, 23) + 12, y + 17);
    y += 38;
    for (const auto& line : vhhub::wrapTo(d.about, 14, w, d.more ? 2 : 3)) T(line, x, y, 14, vhui::kSoft), y += 22;
    y += 10;
    if (!d.more) {
        vhhub::hairline(x, y, w, 1, alpha(kEdge, 0x90));
        y += 10;
        for (const Fact& f : d.facts) {
            sign(f.sign, x + 14, y + 13, 18, vhui::kSoft, 1.8f);
            TCin(f.name, x + 42, y, 26, 13.5f, 170, vhui::kSoft, 0);
            TCin(f.value, x + 220, y, 26, 13.5f, w - 220, vhui::kText, 0);
            y += 29;
        }
        y += 4;
    }
    vhhub::hairline(x, y, w, 1, alpha(kEdge, 0x90));
    y += 14;
    // the buttons
    const float by = c.y + c.h - 70, side = d.guide ? 124.f : 0.f;
    const Rect open{x, by, w - (side > 0 ? side + 12 : 0), 50}, more{x, by - 38, w, 30};
    action(open, over(open));
    sign(S_GEAR, open.x + open.w / 2 - vhui::textW(vhlang::shown(d.open), 16) / 2 - 20, by + 25, 22, actionInk(), 2.2f);
    TC(vhlang::shown(d.open), open.x + open.w / 2 + 8, by, 50, 16, actionInk(), 1);
    hit(open, W_OPEN, 0);
    if (d.guide) {
        const Rect g{x + w - side, by, side, 50};
        softR(g, over(g) ? kGlassAlt : kGlass, 8), softFrame(g, kEdge, 8);
        sign(S_PLAY, g.x + 24, by + 25, 16, kGlow);
        TCin("Guide", g.x + 42, by, 50, 14, side - 50, vhui::kText, 0);
        hit(g, W_GUIDE, 0);
    }
    TC(vhlang::shown(std::string(d.more ? "Show less" : "Show more")), x, more.y, more.h, 13.5f, kGlow);
    const float mx = x + vhui::textW(vhlang::shown(std::string(d.more ? "Show less" : "Show more")), 13.5f) + 16, my = more.y + 15, up = d.more ? -1.f : 1.f;
    chevron(mx, my, kGlow, up);
    hit(more, W_MORE, 0);
    return {y, more.y - 8};
}
// What it can do, with green ticks, as far as it fits. Returns the next y.
inline float drawAbilities(const std::vector<std::string>& what, float x, float y, float w, float bottom) {
    if (what.empty() || y + 54 > bottom) return y;
    T("What it does", x, y, 16, vhui::kText);
    y += 32;
    for (const std::string& line : what) {
        const auto rows = vhhub::wrapTo(line, 13.5f, w - 34, 2);
        if (y + rows.size() * 20.f > bottom) break;
        sign(S_CHECK, x + 10, y + 10, 18, vhui::kGreen, 1.8f);
        for (const auto& row : rows) T(row, x + 32, y, 13.5f, vhui::kSoft), y += 20;
        y += 8;
    }
    return y;
}
}  // namespace vhshelf
