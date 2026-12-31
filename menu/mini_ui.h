// Mini bar (Settings > Panel style): a small panel at the left edge with the most used functions, as an alternative
// to the full-screen Control Center in vinco_ui.h (which stays the default). Layout and drawing only, native-free like
// vinco_ui.h: uitest checks it offline. The rows and their actions are in mini_bar.inc.
#pragma once

#include "vinco_ui.h"

#include <algorithm>
#include <string>
#include <vector>

namespace vhmini {

using vhhub::Rect;

constexpr int kTabs = 7, kRows = 10;  // kRows: the rows on screen; a tab may hold more and scrolls (2026-12-21)
constexpr float kX = 24.f, kW = 348.f, kPad = 12.f;
constexpr float kHeadH = 42.f, kTabH = 28.f, kRowH = 34.f, kRowPitch = 37.f, kFootH = 64.f;
constexpr float kH = kHeadH + kTabH + 10.f + kRows * kRowPitch + kFootH;
constexpr float kY = (vhhub::kRefH - kH) / 2.f - 40.f;  // above the minimap corner

inline Rect panel() { return {kX, kY, kW, kH}; }
inline Rect closeButton() { return {kX + kW - 38, kY + 8, 26, 26}; }
inline Rect fullButton() { return {kX + kW - 38 - 100, kY + 8, 92, 26}; }
inline Rect tabRect(int i) {
    const float w = (kW - 2 * kPad) / kTabs;
    return {kX + kPad + i * w, kY + kHeadH, w, kTabH};
}
inline Rect rowRect(int i) { return {kX + kPad, kY + kHeadH + kTabH + 10 + i * kRowPitch, kW - 2 * kPad, kRowH}; }
// The right part of a value row: left half steps back, right half forward.
inline Rect valueRect(const Rect& row) { return {row.x + row.w - 148, row.y, 148, row.h}; }

struct Row {
    std::string label, value;
    int kind = 0;  // RowView kinds of vinco_ui.h: 1 switch, 2 value, 3 action, 5 locked
    bool on = false;
};
struct View {
    std::vector<std::string> tabs;
    int tab = 0, row = 0;       // row: the marked one among the rows on screen, -1 none
    int first = 0, total = 0;   // the list behind them: index of the first row on screen, and how many there are
    std::vector<Row> rows;
    std::string hint;  // what the marked row does (two short lines)
    bool mouse = true;
};
struct Kinds { int tab = 0, row = 0, full = 0, close = 0, backdrop = 0; };

inline void draw(const View& v, const Kinds& k, vhhub::HitFn onHit) {
    using namespace vhui;
    const std::string kArrow = "\xE2\x80\xBA";
    const Rect p = panel();
    const bool modern = vhtheme::modern();
    if (modern) vhdeck::panel(p);
    else {
        softR(p, 0x0B111BFF, kRadWindow);  // opaque: the layered overlay must not shimmer over the game
        softFrame(p, kLine, kRadWindow);
    }
    hit(onHit, p, k.backdrop, -1);  // a click beside a row does nothing
    T(kBrandName, p.x + kPad + 2, p.y + 9, 18, kMint);
    button(fullButton(), "FULL SCREEN", kOutline, 10.5f);
    hit(onHit, fullButton(), k.full, 0);
    button(closeButton(), "\xC3\x97", kQuiet, 15);
    hit(onHit, closeButton(), k.close, 0);
    for (int i = 0; i < static_cast<int>(v.tabs.size()) && i < kTabs; ++i) {
        const Rect r = tabRect(i);
        const bool active = i == v.tab;
        if (active && modern) {
            vhdeck::blend({r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h}, alpha(vhdeck::kGlow, 0x10), alpha(vhdeck::kGlow, 0x58), r.y, r.y + r.h);
            R(r.x, r.y + r.h - 2, r.w, 2, vhdeck::kGlow);
        } else if (active) softR(r, kSelected, kRadSmall);
        TC(v.tabs[static_cast<size_t>(i)], r.x + r.w / 2, r.y, r.h, 11.5f, active ? kMint : kMuted, 1);
        hit(onHit, r, k.tab, i);
    }
    vhhub::hairline(p.x + kPad, p.y + kHeadH + kTabH + 4, kW - 2 * kPad, 1, kLine);
    for (int i = 0; i < static_cast<int>(v.rows.size()) && i < kRows; ++i) {
        const Row& row = v.rows[static_cast<size_t>(i)];
        const Rect r = rowRect(i);
        const bool active = i == v.row, locked = row.kind == 5;
        if (modern) vhdeck::field(r, active, vhdeck::over(r), kRadControl);
        else softR(r, active ? kSelected : 0x121B27FF, kRadControl);
        if (active && !modern) softR({r.x, r.y + 7, 3, r.h - 14}, kMint, 2);
        const float right = r.x + r.w - 10;
        const float control = row.kind == 1 ? right - 34 : row.kind == 2 ? valueRect(r).x + 5 : right - (locked ? textW("LOCKED", 10.5f) : textW(kArrow, 17));
        TC(cutTo(row.label, 13.5f, control - 8 - (r.x + 12)), r.x + 12, r.y, r.h, 13.5f, locked ? kDimText : kText);
        if (row.kind == 1) {
            softR({right - 34, r.y + 9, 34, 16}, row.on ? (modern ? kGreen : kMint) : modern ? vhhub::trackOff() : kTrack, 7);
            softR({row.on ? right - 14 : right - 32, r.y + 11, 12, 12}, modern ? vhhub::knobColour() : row.on ? kInk : kMuted, 5);
        } else if (row.kind == 2) {
            const Rect b = valueRect(r);
            TC("\xE2\x80\xB9", b.x + 8, b.y, b.h, 17, active ? kMint : kMuted, 1);
            TC(cutTo(row.value, 12.5f, b.w - 36), b.x + b.w / 2, b.y, b.h, 12.5f, kSoft, 1);  // between the arrows
            TC("\xE2\x80\xBA", right, b.y, b.h, 17, active ? kMint : kMuted, 1);
        } else if (locked) {
            TC("LOCKED", right, r.y, r.h, 10.5f, kAmber, 2);
        } else {
            TC(kArrow, right, r.y, r.h, 17, active ? kMint : kDimText, 2);
        }
        hit(onHit, r, k.row, i);
    }
    if (v.total > kRows) {  // more rows than fit: a thin bar on the right shows where you are
        const Rect a = rowRect(0), b = rowRect(kRows - 1);
        const float trackH = b.y + b.h - a.y, thumbH = std::max(24.f, trackH * kRows / static_cast<float>(v.total));
        softR({p.x + kW - 8, a.y, 3, trackH}, kTrack, 1.5f);
        softR({p.x + kW - 8, a.y + (trackH - thumbH) * v.first / static_cast<float>(v.total - kRows), 3, thumbH}, kMint, 1.5f);
    }
    float y = p.y + kH - kFootH + 4;
    for (const auto& line : wrapText(v.hint, 56, 2)) {
        T(line, p.x + kPad + 2, y, 11.5f, kMuted);
        y += 16;
    }
    T(v.mouse ? "8/2 row  4/6 value  5 run  7/9 tab  * full screen  0 close" : "Game keeps running   8/2  4/6  5  7/9  * full  0 close",
      p.x + kPad + 2, p.y + kH - 22, 11, kDimText);
}

}  // namespace vhmini
