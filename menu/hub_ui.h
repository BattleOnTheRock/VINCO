// "Hub" menu chrome: group tabs (PgUp/PgDn), page tabs (NUM 7/9), a focusable home
// grid, hub-style list rows and a details card. Native-free: it only uses the
// overlay primitives (drawRect / drawText), so hubtest can check the layout and
// render it offline. Coordinates are designed in 1920x1080 reference pixels and
// converted to the overlay's 0..1 window fractions.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../sdk/inc/main.h"
#include "theme.h"

namespace vhhub {

// ---------------------------------------------------------------- units
constexpr float kRefW = 1920.f, kRefH = 1080.f;
inline float fx(float px) { return px / kRefW; }
inline float fy(float px) { return px / kRefH; }

struct Rect {
    float x, y, w, h;  // reference pixels
    bool contains(float px, float py) const { return px >= x && py >= y && px <= x + w && py <= y + h; }
    bool overlaps(const Rect& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};

// ---------------------------------------------------------------- palette
// Full-screen backdrop: fully opaque. A translucent backdrop lets the game image show through
// the layered overlay, and its edge rows (between content and footer) flicker; see the 0.3.4
// fix "pixel-snapped edges + opaque panel background". Cards on top may stay translucent.
constexpr uint32_t kDim = 0x06080EFF;
static_assert((kDim & 0xFF) == 0xFF, "the hub backdrop must be opaque (no game image through the overlay)");
constexpr uint32_t kTopBar = 0x080D16FF;    // opaque bars: no translucent edge over the game image
constexpr uint32_t kCard = 0x121823F0, kCard2 = 0x18202DF2, kFocusBg = 0x1A2533F4;
constexpr uint32_t kLineC = 0x232C3AFF;
constexpr uint32_t kMint = 0x4FF0C0FF, kText = 0xF2F5F8FF, kMuted = 0x8C97A8FF, kDimText = 0x5A6577FF;
constexpr uint32_t kGreen = 0x57E2A5FF, kAmber = 0xF2C56BFF, kRed = 0xFF5D6CFF, kBlue = 0x6FA8FFFF;
inline uint32_t alpha(uint32_t c, uint32_t a) { return (c & 0xFFFFFF00u) | (a & 0xFF); }

// ---------------------------------------------------------------- layout
constexpr float kMargin = 64.f;
constexpr float kContentW = kRefW - 2 * kMargin;
constexpr float kContentTop = 176.f, kContentBottom = 1000.f;
constexpr float kRailW = 380.f, kGap = 16.f;
constexpr float kGroupTabW = 150.f, kGroupTabY = 32.f, kGroupTabH = 38.f;
constexpr float kPageTabY = 102.f, kPageTabH = 40.f;
constexpr float kFooterY = 1016.f;

inline Rect contentFull() { return {kMargin, kContentTop, kContentW, kContentBottom - kContentTop}; }
inline Rect contentWithRail() { return {kMargin, kContentTop, kContentW - kRailW - kGap, kContentBottom - kContentTop}; }
inline Rect rail() { return {kMargin + kContentW - kRailW, kContentTop, kRailW, kContentBottom - kContentTop}; }

inline Rect groupTabRect(int index, int count) {
    const float x0 = kRefW / 2 - count * kGroupTabW / 2;
    return {x0 + index * kGroupTabW, kGroupTabY, kGroupTabW, kGroupTabH};
}
inline float pageTabWidth(const std::string& label) { return 34.f + static_cast<float>(label.size()) * 9.2f; }
inline Rect pageTabRect(const std::vector<std::string>& labels, int index) {
    float x = kMargin;
    for (int i = 0; i < index; ++i) x += pageTabWidth(labels[static_cast<size_t>(i)]) + 8.f;
    return {x, kPageTabY, pageTabWidth(labels[static_cast<size_t>(index)]), kPageTabH};
}

// Home grid: a status strip on top, then cols x rows equal tiles.
constexpr int kHomeCols = 5, kHomeRows = 3;
constexpr float kStripH = 104.f;
inline Rect homeStripRect() { return {kMargin, kContentTop, kContentW, kStripH}; }
inline Rect homeTileRect(int index) {
    const float top = kContentTop + kStripH + 20.f;
    const float w = (kContentW - (kHomeCols - 1) * kGap) / kHomeCols;
    const float h = (kContentBottom - top - (kHomeRows - 1) * kGap) / kHomeRows;
    const int col = index % kHomeCols, row = index / kHomeCols;
    return {kMargin + col * (w + kGap), top + row * (h + kGap), w, h};
}

// ---------------------------------------------------------------- navigation
// 2D move inside a grid of `count` cells laid out row-major with `cols` columns.
// Horizontal moves wrap inside the row, vertical moves stop at the edges.
inline int gridMove(int cursor, int count, int cols, int dx, int dy) {
    if (count <= 0 || cols <= 0) return 0;
    cursor = std::clamp(cursor, 0, count - 1);
    if (dx) {
        const int rowStart = cursor / cols * cols;
        const int rowLen = std::min(cols, count - rowStart);
        cursor = rowStart + ((cursor - rowStart + dx) % rowLen + rowLen) % rowLen;
    }
    if (dy) {
        const int next = cursor + dy * cols;
        if (next >= 0 && next < count) cursor = next;
        else if (dy > 0 && cursor / cols < (count - 1) / cols) cursor = count - 1;  // short last row
    }
    return cursor;
}
inline int wrap(int value, int count) { return count <= 0 ? 0 : ((value % count) + count) % count; }

// Groups own their pages; the menu remembers the last page used in each group.
struct Groups {
    std::vector<std::string> names;
    std::vector<std::vector<int>> pages;
    std::vector<int> lastPage;  // index into pages[g]
    int groupOf(int page) const {
        for (size_t g = 0; g < pages.size(); ++g)
            for (int p : pages[g])
                if (p == page) return static_cast<int>(g);
        return 0;
    }
    int indexInGroup(int group, int page) const {
        const auto& list = pages[static_cast<size_t>(group)];
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i] == page) return static_cast<int>(i);
        return 0;
    }
    // Page a group opens on: the one last used in it.
    int pageOfGroup(int group) const {
        const int g = wrap(group, static_cast<int>(pages.size()));
        const auto& list = pages[static_cast<size_t>(g)];
        return list[static_cast<size_t>(std::clamp(lastPage[static_cast<size_t>(g)], 0, static_cast<int>(list.size()) - 1))];
    }
    // Page to open when switching `direction` groups away from `page`.
    int stepGroup(int page, int direction) const { return pageOfGroup(groupOf(page) + direction); }
    int stepPage(int page, int direction) const {
        const int g = groupOf(page);
        const auto& list = pages[static_cast<size_t>(g)];
        return list[static_cast<size_t>(wrap(indexInGroup(g, page) + direction, static_cast<int>(list.size())))];
    }
    void remember(int page) {
        const int g = groupOf(page);
        lastPage[static_cast<size_t>(g)] = indexInGroup(g, page);
    }
};

// Greedy word wrap by an estimated character budget (no text measuring in the overlay).
inline std::vector<std::string> wrapText(const std::string& text, size_t maxChars, size_t maxLines) {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i < text.size() && lines.size() < maxLines) {
        size_t end = text.find(' ', i);
        if (end == std::string::npos) end = text.size();
        std::string word = text.substr(i, end - i);
        while (word.size() > maxChars) {  // hard-split very long words (hex keys, paths)
            if (!line.empty()) { lines.push_back(line); line.clear(); }
            lines.push_back(word.substr(0, maxChars));
            word.erase(0, maxChars);
        }
        if (!line.empty() && line.size() + 1 + word.size() > maxChars) {
            lines.push_back(line);
            line.clear();
        }
        if (!word.empty()) line += (line.empty() ? "" : " ") + word;
        i = end + 1;
    }
    if (!line.empty() && lines.size() < maxLines) lines.push_back(line);
    if (lines.size() > maxLines) lines.resize(maxLines);
    if (i < text.size() && !lines.empty()) lines.back() += "...";
    return lines;
}

// ---------------------------------------------------------------- drawing
using HitFn = void (*)(float x, float y, float w, float h, int kind, int arg);  // window fractions

inline void R(float x, float y, float w, float h, uint32_t c) { vhtheme::rect(fx(x), fy(y), fx(w), fy(h), c); }
inline void R(const Rect& r, uint32_t c) { R(r.x, r.y, r.w, r.h, c); }
inline void T(const std::string& s, float x, float y, float px, uint32_t c, int align = 0) {
    vhtheme::text(s.c_str(), fx(x), fy(y), fy(px), c, align);
}
// Text vertically centred in [y, y + h] (Segoe UI line height ~1.33 em).
inline void TC(const std::string& s, float x, float y, float h, float px, uint32_t c, int align = 0) {
    T(s, x, y + (h - px * 1.33f) * 0.5f, px, c, align);
}
inline void frame(const Rect& r, uint32_t c, float t = 1.f) {
    R(r.x, r.y, r.w, t, c);
    R(r.x, r.y + r.h - t, r.w, t, c);
    R(r.x, r.y + t, t, r.h - 2 * t, c);
    R(r.x + r.w - t, r.y + t, t, r.h - 2 * t, c);
}
inline void focusFrame(const Rect& r) { frame({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, kMint, 3.f); }

// Rounded corners for the rect-only overlay (round 21). The overlay snaps every fill to the pixel grid, so a
// corner is cut as a small staircase: one inset per row of a quarter circle, rows with the same inset merged
// into one strip. Radius 4 = 5 rects, 6 = 7, 8 = 9. Strips never overlap, so translucent colours stay even.
// Returns the number of corner rows (the first row whose inset is 0) and fills `inset`.
inline int cornerInsets(const Rect& r, float radius, int (&inset)[16]) {
    int rr = static_cast<int>(radius);
    rr = std::min({rr, 15, static_cast<int>(r.w / 2), static_cast<int>(r.h / 2)});
    if (rr < 2) return 0;
    int k = 0;
    for (int i = 0; i < rr; ++i) {
        const float d = static_cast<float>(rr) - static_cast<float>(i) - 0.5f;
        inset[i] = static_cast<int>(std::lround(rr - std::sqrt(static_cast<float>(rr * rr) - d * d)));
        if (inset[i] > 0) k = i + 1;
    }
    return k;
}
inline void softR(const Rect& r, uint32_t c, float radius = 4.f) {
    int in[16];
    const int k = cornerInsets(r, radius, in);
    int i = 0;
    while (i < k) {
        int j = i;
        while (j + 1 < k && in[j + 1] == in[i]) ++j;
        const float x = static_cast<float>(in[i]), n = static_cast<float>(j - i + 1);
        R(r.x + x, r.y + i, r.w - 2 * x, n, c);
        R(r.x + x, r.y + r.h - 1 - j, r.w - 2 * x, n, c);
        i = j + 1;
    }
    R(r.x, r.y + k, r.w, r.h - 2.f * k, c);
}
// 1 px outline of softR's shape (same staircase), drawn without overlapping pixels.
inline void softFrame(const Rect& r, uint32_t c, float radius = 4.f) {
    int in[16];
    const int k = cornerInsets(r, radius, in);
    if (k == 0) return frame(r, c);
    const float top = static_cast<float>(in[0]);
    R(r.x + top, r.y, r.w - 2 * top, 1, c);
    R(r.x + top, r.y + r.h - 1, r.w - 2 * top, 1, c);
    for (int i = 1; i <= k; ++i) {
        const int now = i < k ? in[i] : 0, before = in[i - 1];
        float x = static_cast<float>(now), len = static_cast<float>(std::max(1, before - now));
        if (i == k) { x += 1; len = static_cast<float>(before - now - 1); }  // row k: the side line has its pixel
        if (len <= 0) continue;
        R(r.x + x, r.y + i, len, 1, c);
        R(r.x + r.w - x - len, r.y + i, len, 1, c);
        R(r.x + x, r.y + r.h - 1 - i, len, 1, c);
        R(r.x + r.w - x - len, r.y + r.h - 1 - i, len, 1, c);
    }
    R(r.x, r.y + k, 1, r.h - 2.f * k, c);
    R(r.x + r.w - 1, r.y + k, 1, r.h - 2.f * k, c);
}
// Two-pixel rounded focus ring 2..3 px outside r (pixel r.x - 2 is on the ring, as the flat ring had it).
inline void softRing(const Rect& r, uint32_t c, float radius = 6.f) {
    softFrame({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, c, radius + 3);
    softFrame({r.x - 2, r.y - 2, r.w + 4, r.h + 4}, c, radius + 2);
}
inline void hit(HitFn fn, const Rect& r, int kind, int arg) {
    if (fn) fn(fx(r.x), fy(r.y), fx(r.w), fy(r.h), kind, arg);
}
inline void chip(const Rect& r, uint32_t c, const std::string& s, float px = 11.5f) {
    R(r, alpha(c, 0x30));
    TC(s, r.x + r.w / 2, r.y, r.h, px, c, 1);
}
// Toggle switch: track + knob; right-aligned at xr, centred on cy.
inline void switchGraphic(float xr, float cy, bool on, bool enabled = true) {
    const float w = 52, h = 24, x = xr - w, y = cy - h / 2;
    softR({x, y, w, h}, !enabled ? 0x2A2F38FF : on ? kMint : 0x2A3443FF, 9);  // pill track, round knob
    softR({on ? x + w - 23 : x + 3, y + 3, 20, 18}, !enabled ? 0x454B55FF : on ? 0x0A2A23FF : kMuted, 7);
}
inline float keycap(float x, float cy, const char* key, uint32_t keyColour, const char* label) {
    const float w = 16.f + static_cast<float>(std::strlen(key)) * 8.f;
    softR({x, cy - 13, w, 26}, 0x222B38FF, 5);
    TC(key, x + w / 2, cy - 13, 26, 12.5f, keyColour, 1);
    T(label, x + w + 8, cy - 9, 13, kMuted);
    return x + w + 8 + static_cast<float>(std::strlen(label)) * 7.2f + 24;
}

struct HitKinds {
    int group = 0, page = 0, logger = 0;
};
struct ChromeState {
    const Groups* groups = nullptr;
    int activePage = 0;
    std::vector<std::string> pageLabels;  // labels of the active group's pages
    int loggerState = 0;                   // 0 unavailable, 1 off, 2 on
    std::string version;
};

inline void drawChrome(const ChromeState& s, const HitKinds& kinds, HitFn onHit) {
    R(0, 0, kRefW, kRefH, kDim);
    R(0, 0, kRefW, 92, kTopBar);
    R(0, 91, kRefW, 1, kLineC);
    T("VICEHOOK", kMargin, 30, 28, kText);
    R(kMargin, 76, 40, 3, kMint);
    const int count = static_cast<int>(s.groups->names.size());
    const int activeGroup = s.groups->groupOf(s.activePage);
    const Rect first = groupTabRect(0, count), last = groupTabRect(count - 1, count);
    R(first.x - 56, kGroupTabY + 4, 44, 30, 0x222B38FF);
    TC("PGUP", first.x - 34, kGroupTabY + 4, 30, 10.5f, kText, 1);
    R(last.x + last.w + 12, kGroupTabY + 4, 44, 30, 0x222B38FF);
    TC("PGDN", last.x + last.w + 34, kGroupTabY + 4, 30, 10.5f, kText, 1);
    for (int g = 0; g < count; ++g) {
        const Rect r = groupTabRect(g, count);
        const bool active = g == activeGroup;
        if (active) R(r.x + 8, r.y, r.w - 16, r.h, kText);
        TC(s.groups->names[static_cast<size_t>(g)], r.x + r.w / 2, r.y, r.h, 14, active ? 0x0A0D12FF : kMuted, 1);
        hit(onHit, r, kinds.group, g);
    }
    // Logger state chip (click toggles the Discovery Logger).
    const Rect logger{kRefW - kMargin - 150, 36, 150, 30};
    const uint32_t lc = s.loggerState == 2 ? kGreen : s.loggerState == 1 ? kMuted : kAmber;
    chip(logger, lc, s.loggerState == 2 ? "\xE2\x97\x8F  LOGGER ON" : s.loggerState == 1 ? "LOGGER OFF" : "LOGGER N/A", 11.5f);
    hit(onHit, logger, kinds.logger, 0);
    // Page tabs of the active group.
    for (size_t i = 0; i < s.pageLabels.size(); ++i) {
        const Rect r = pageTabRect(s.pageLabels, static_cast<int>(i));
        const int page = s.groups->pages[static_cast<size_t>(activeGroup)][i];
        const bool active = page == s.activePage;
        TC(s.pageLabels[i], r.x + r.w / 2, r.y, r.h, 16, active ? kText : kMuted, 1);
        if (active) R(r.x + 10, r.y + r.h, r.w - 20, 3, kMint);
        hit(onHit, r, kinds.page, page);
    }
    if (s.pageLabels.size() > 1) T("Click  \xC2\xB7  NUM 7 / 9   page", kRefW - kMargin, 114, 12.5f, kDimText, 2);
    R(kMargin, 150, kContentW, 1, kLineC);
    // Footer.
    R(0, kFooterY - 8, kRefW, kRefH - kFooterY + 8, kTopBar);
    float x = kMargin;
    const float cy = kFooterY + 28;
    x = keycap(x, cy, "CLICK", 0x6BD96BFF, "Select");
    x = keycap(x, cy, "WHEEL", kText, "Scroll");
    R(x - 10, cy - 12, 1, 24, kLineC);
    x += 14;
    x = keycap(x, cy, "NUM 8/2/4/6", kText, "Move");
    x = keycap(x, cy, "NUM 5", kText, "Select");
    x = keycap(x, cy, "ESC / NUM 0", kText, "Back");
    x = keycap(x, cy, "PGUP/PGDN", kText, "Group");
    x = keycap(x, cy, "NUM 7/9", kText, "Page");
    keycap(x, cy, "F4", kMint, "Close");
    T(s.version, kRefW - kMargin, cy - 9, 12, kDimText, 2);
}

enum class TileKind { Link, Toggle, Logger };
struct HomeTile {
    TileKind kind = TileKind::Link;
    std::string title, value, sub;
    uint32_t accent = kMint, subColour = kMuted;
    bool on = false, enabled = true;
};
inline void drawHomeTile(const Rect& r, const HomeTile& t, bool focused) {
    const bool active = (t.kind != TileKind::Link) && t.on;
    R(r, focused ? kFocusBg : active ? 0x15302BF0 : kCard);
    R(r.x, r.y, r.w, 3, t.kind == TileKind::Link ? t.accent : active ? kMint : kLineC);
    if (t.kind == TileKind::Link) {
        T(t.title, r.x + 22, r.y + 20, 13, kMuted);
        T(t.value, r.x + 22, r.y + 42, 44, kText);
        T(t.sub, r.x + 22, r.y + r.h - 40, 12.5f, t.subColour);
        T("\xE2\x80\xBA", r.x + r.w - 20, r.y + 50, 30, kDimText, 2);
    } else {
        T(t.title, r.x + 22, r.y + 20, 17, t.enabled ? kText : kMuted);
        T(t.sub, r.x + 22, r.y + 50, 12.5f, t.kind == TileKind::Logger && !t.enabled ? kAmber : kMuted);
        T(!t.enabled ? "N/A" : t.on ? "ON" : "OFF", r.x + 22, r.y + r.h - 56, 24,
          !t.enabled ? kAmber : t.on ? kMint : kDimText);
        switchGraphic(r.x + r.w - 22, r.y + r.h - 38, t.on, t.enabled);
    }
    if (focused) focusFrame(r);
}

struct Stat {
    std::string label, value;
    uint32_t colour = kText;
};
inline void drawStatStrip(const Rect& r, const std::string& title, const std::vector<Stat>& stats, const std::string& line,
                          uint32_t lineColour) {
    R(r, kCard);
    R(r.x, r.y, 4, r.h, lineColour);
    T(title, r.x + 24, r.y + 14, 12, kDimText);
    T(line, r.x + r.w - 24, r.y + 14, 12.5f, lineColour, 2);
    float x = r.x + 24;
    for (size_t i = 0; i < stats.size(); ++i) {
        T(stats[i].value, x, r.y + 34, 34, stats[i].colour);
        T(stats[i].label, x, r.y + 78, 12, kMuted);
        x += 190;
        if (i + 1 < stats.size()) T("\xE2\x86\x92", x - 44, r.y + 42, 20, kDimText);
    }
}

// Hub-style list row: label left, control right. rightKind: 0 none, 1 toggle,
// 2 choice "< value >", 3 action, 4 link, 5 locked.
// Width (reference px, from the row's right edge) of the clickable control drawListRow draws for a
// right-side kind: 1 switch, 2 value arrows, 3 RUN button; 0 = none (4 link and 5 locked act per row).
inline float listRowControlWidth(int rightKind) {
    switch (rightKind) {
        case 1: return 96.f;
        case 2: return 230.f;
        case 3: return 116.f;
        default: return 0.f;
    }
}

inline void drawListRow(const Rect& r, const std::string& label, int rightKind, const std::string& value, bool on,
                        bool selected, bool disabled) {
    R(r, selected ? kFocusBg : kCard);
    if (selected) R(r.x, r.y, 4, r.h, kMint);
    TC(label, r.x + 22, r.y, r.h, 15.5f, disabled ? kDimText : selected ? kText : 0xC9D2DEFF);
    const float xr = r.x + r.w - 18, cy = r.y + r.h / 2;
    switch (rightKind) {
        case 1: switchGraphic(xr, cy, on, !disabled); break;
        case 2:
            TC("\xE2\x80\xB9", xr - 200, r.y, r.h, 20, selected ? kMint : kDimText);
            TC(value, xr - 100, r.y, r.h, 14, kText, 1);
            TC("\xE2\x80\xBA", xr, r.y, r.h, 20, selected ? kMint : kDimText, 2);
            break;
        case 3: {
            const Rect b{xr - 84, cy - 13, 84, 26};
            frame(b, alpha(kMint, selected ? 0xC0 : 0x60));
            TC("RUN  \xE2\x80\xBA", b.x + b.w / 2, b.y, b.h, 11.5f, selected ? kMint : kMuted, 1);
            break;
        }
        case 4: TC("\xE2\x80\xBA", xr, r.y, r.h, 24, kMuted, 2); break;
        case 5: chip({xr - 76, cy - 11, 76, 22}, kAmber, "LOCKED", 10.5f); break;
        default: break;
    }
}

inline void drawDetailsCard(const Rect& r, const std::string& kicker, const std::string& title, const std::string& state,
                            uint32_t stateColour, const std::string& description, const std::vector<std::string>& footer) {
    R(r, 0x141C29F4);
    R(r.x, r.y, r.w, 3, kMint);
    T(kicker, r.x + 24, r.y + 22, 12, kDimText);
    T(title, r.x + 24, r.y + 44, 24, kText);
    if (!state.empty()) chip({r.x + 24, r.y + 90, 96, 26}, stateColour, state, 11.5f);
    const size_t maxChars = static_cast<size_t>((r.w - 48) / 6.9f);  // ~6.6 px per char at 14 px
    float y = r.y + 136;
    for (const auto& line : wrapText(description, maxChars, 9)) {
        T(line, r.x + 24, y, 14, 0xC5D0DCFF);
        y += 24;
    }
    float fyPos = r.y + r.h - 24 - static_cast<float>(footer.size()) * 22;
    for (const auto& line : footer) {
        T(line, r.x + 24, fyPos, 12.5f, kDimText);
        fyPos += 22;
    }
}

// "Identify model" dialog: user name + class for one model. Hit args: -1 backdrop, 0 name field,
// 10/11 previous/next class, 2 save, 3 clear, 4 cancel.
struct NameDialogView {
    std::string entityType, keyText, idKind, dictionaryName, traits, text, modelClass;
    int field = 0;  // 0 name, 1 class, 2 save, 3 clear, 4 cancel
    size_t maxBytes = 64;
    bool caret = true;
};
constexpr Rect kNameDialogCard{560, 210, 800, 600};
inline Rect nameDialogNameBox() { return {kNameDialogCard.x + 32, kNameDialogCard.y + 178, kNameDialogCard.w - 64, 52}; }
inline Rect nameDialogClassBox() { return {kNameDialogCard.x + 32, kNameDialogCard.y + 282, 360, 48}; }
inline Rect nameDialogButton(int i) { return {kNameDialogCard.x + 32 + i * 180.f, kNameDialogCard.y + 372, 164, 46}; }

inline void drawNameDialog(const NameDialogView& v, HitFn onHit, int hitKind) {
    hit(onHit, {0, 0, kRefW, kRefH}, hitKind, -1);
    R(0, 0, kRefW, kRefH, 0x05070CB0);
    const Rect card = kNameDialogCard;
    R(card, 0x141C29FA);
    R(card.x, card.y, card.w, 3, kMint);
    std::string type = v.entityType;
    for (char& ch : type) ch = (ch >= 'a' && ch <= 'z') ? static_cast<char>(ch - 32) : ch;
    T("IDENTIFY MODEL  \xC2\xB7  " + type, card.x + 32, card.y + 26, 12.5f, kDimText);
    T(v.keyText + "   " + v.idKind, card.x + 32, card.y + 50, 20, kText);
    T("Dictionary: " + (v.dictionaryName.empty() ? std::string("no entry") : v.dictionaryName), card.x + 32, card.y + 86,
      13.5f, kMuted);
    T(v.traits.empty() ? std::string("Traits: none yet") : "Traits (auto): " + v.traits, card.x + 32, card.y + 110, 13.5f,
      v.traits.empty() ? kDimText : kMuted);

    T("NAME", card.x + 32, card.y + 158, 12, kDimText);
    const Rect nameBox = nameDialogNameBox();
    R(nameBox, v.field == 0 ? 0x1E2A3AFF : 0x182230FF);
    if (v.field == 0) focusFrame(nameBox);
    if (v.text.empty() && v.field != 0)
        TC("e.g. Coupe white, rear spoiler", nameBox.x + 18, nameBox.y, nameBox.h, 17, kDimText);
    else
        TC(v.text + (v.field == 0 && v.caret ? "|" : ""), nameBox.x + 18, nameBox.y, nameBox.h, 18, kText);
    T(std::to_string(v.text.size()) + " / " + std::to_string(v.maxBytes), nameBox.x + nameBox.w, nameBox.y + nameBox.h + 6,
      11.5f, kDimText, 2);
    hit(onHit, nameBox, hitKind, 0);

    T("CLASS", card.x + 32, card.y + 262, 12, kDimText);
    const Rect classBox = nameDialogClassBox();
    R(classBox, v.field == 1 ? 0x1E2A3AFF : 0x182230FF);
    if (v.field == 1) focusFrame(classBox);
    TC("\xE2\x80\xB9", classBox.x + 18, classBox.y, classBox.h, 22, v.field == 1 ? kMint : kDimText);
    TC(v.modelClass.empty() ? std::string("no class") : v.modelClass, classBox.x + classBox.w / 2, classBox.y, classBox.h,
       16, v.modelClass.empty() ? kMuted : kText, 1);
    TC("\xE2\x80\xBA", classBox.x + classBox.w - 18, classBox.y, classBox.h, 22, v.field == 1 ? kMint : kDimText, 2);
    hit(onHit, {classBox.x, classBox.y, classBox.w / 2, classBox.h}, hitKind, 10);
    hit(onHit, {classBox.x + classBox.w / 2, classBox.y, classBox.w / 2, classBox.h}, hitKind, 11);
    T("Shown as USER in the library.", card.x + 420, card.y + 284, 12.5f, kMuted);
    T("The dictionary file is never changed.", card.x + 420, card.y + 306, 12.5f, kMuted);

    const char* labels[] = {"SAVE", "CLEAR NAME", "CANCEL"};
    const uint32_t fills[] = {0x145D53FF, 0x3A2A2EFF, 0x2A3443FF};
    const uint32_t inks[] = {kGreen, kAmber, kText};
    for (int i = 0; i < 3; ++i) {
        const Rect b = nameDialogButton(i);
        R(b, fills[i]);
        if (v.field == 2 + i) focusFrame(b);
        TC(labels[i], b.x + b.w / 2, b.y, b.h, 14, inks[i], 1);
        hit(onHit, b, hitKind, 2 + i);
    }
    T("Keyboard: type the name  \xC2\xB7  Enter save  \xC2\xB7  Esc cancel  \xC2\xB7  Backspace delete", card.x + 32,
      card.y + 460, 13, kMuted);
    T("Mouse: click a field, a class arrow or a button  \xC2\xB7  Numpad: 8/2 field, 4/6 class, 5 press, 0 close",
      card.x + 32, card.y + 484, 13, kMuted);
}

}  // namespace vhhub
