// What all pages of the menu are drawn with: units, rounded boxes, texts that fit their box, switches, key caps, moving in a grid,
// the groups of pages, and the dialog "Identify model". The look of the pages is in vinco_ui.h.
// Knows neither the game nor the pages: it draws through theme.h and reports what can be clicked, so tests can draw without the game
// (navtest, uitest). Places are pixels of a 1920 x 1080 window and become shares of the real one.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../sdk/vinco/calls.h"
#include "font_widths.h"
#include "theme.h"
#include "lang.h"
#include "text_core.h"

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
constexpr uint32_t kTopBar = 0x080D16FF;    // opaque bars: no translucent edge over the game image
constexpr uint32_t kMint = 0x4FF0C0FF, kText = 0xF2F5F8FF, kMuted = 0x8C97A8FF, kDimText = 0x5A6577FF;
constexpr uint32_t kGreen = 0x57E2A5FF, kAmber = 0xF2C56BFF, kRed = 0xFF5D6CFF, kBlue = 0x6FA8FFFF;
inline uint32_t alpha(uint32_t c, uint32_t a) { return (c & 0xFFFFFF00u) | (a & 0xFF); }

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

// Greedy word wrap by an estimated number of characters, for descriptions with air at the right. What has to stay in its box, or must not
// lose a word that has room, goes through wrapTo() below: that one measures.
// An English text is put into the chosen language first (lang.h): the wrapped lines are what is drawn (2026-12-21).
// When not everything has room in maxLines, the last line ends with "...".
// How long a text is for that guess: its bytes, but a letter of Greek or Cyrillic is one and not two.
inline size_t guessed(const std::string& s) {
    size_t n = s.size();
    for (const char c : s) n -= static_cast<unsigned char>(c) >= 0xC4 && static_cast<unsigned char>(c) <= 0xDF;
    return n;
}
inline std::vector<vhlang::Shown> wrapText(const vhlang::Shown& shown, size_t maxChars, size_t maxLines) {
    const std::string& text = shown.text;
    std::vector<vhlang::Shown> lines;
    std::string line;
    size_t i = 0;
    while (i < text.size() && lines.size() < maxLines) {
        size_t end = text.find(' ', i);
        if (end == std::string::npos) end = text.size();
        std::string word = text.substr(i, end - i);
        while (guessed(word) > maxChars && lines.size() <= maxLines) {  // hard-split very long words (hex keys, paths), between two letters
            if (!line.empty()) { lines.push_back({line}); line.clear(); }
            const size_t whole = textcore::cutLetters(word, maxChars).size();
            const size_t part = std::min(word.size(), whole ? whole : textcore::letterSize(word[0]));  // at least one letter
            lines.push_back({word.substr(0, part)});
            word.erase(0, part);
        }
        if (!line.empty() && guessed(line) + 1 + guessed(word) > maxChars) {
            lines.push_back({line});
            line.clear();
        }
        if (!word.empty()) line += (line.empty() ? "" : " ") + word;
        i = end + 1;
    }
    if (!line.empty()) lines.push_back({line});
    const bool more = lines.size() > maxLines || text.find_first_not_of(' ', i) != std::string::npos;
    if (lines.size() > maxLines) lines.resize(maxLines);
    if (more && !lines.empty()) lines.back().text += "...";
    return lines;
}
inline std::vector<vhlang::Shown> wrapText(const std::string& english, size_t maxChars, size_t maxLines) { return wrapText(vhlang::shown(english), maxChars, maxLines); }

// ---------------------------------------------------------------- drawing
using HitFn = void (*)(float x, float y, float w, float h, int kind, int arg);  // window fractions

inline void R(float x, float y, float w, float h, uint32_t c) { vhtheme::rect(fx(x), fy(y), fx(w), fy(h), c); }
// How many reference px one pixel of the window is, at least 1. In a window under 1920 x 1080 a line of 1 px would now and then lie between
// two pixels and be gone; menu.cpp sets it before it draws a page.
struct Pixel { float x = 1.f, y = 1.f; };
inline Pixel& pixel() {
    static Pixel p;
    return p;
}
inline void hairline(float x, float y, float w, float h, uint32_t c) {
    if (vhtheme::pagesDrawn() == 0) return R(x, y, w, h, c);  // the displays over the game stay as they are
    R(x, y, std::max(w, pixel().x), std::max(h, pixel().y), c);
}
inline void R(const Rect& r, uint32_t c) { R(r.x, r.y, r.w, r.h, c); }
template <class Text>
inline void drawLine(const Text& s, float x, float y, float px, uint32_t c, int align) {
    // Studio look: nothing under 12 px (10.5 and 11 px were unreadable on a TV); the line keeps its middle.
    if (vhtheme::studio() && px < 12.f) { y -= (12.f - px) * 0.66f; px = 12.f; }
    vhtheme::text(s, fx(x), fy(y), fy(px), c, align);
}
// T and TC draw a text in the chosen language: an English one is looked up by the overlay's filter on its way, a vhlang::Shown (what the
// cuts and line breaks below give back, what the player typed) stays as it is.
inline void T(const std::string& s, float x, float y, float px, uint32_t c, int align = 0) { drawLine(s.c_str(), x, y, px, c, align); }
inline void T(const vhlang::Shown& s, float x, float y, float px, uint32_t c, int align = 0) { drawLine(s, x, y, px, c, align); }
// Text vertically centred in [y, y + h] (Segoe UI line height ~1.33 em).
inline void TC(const std::string& s, float x, float y, float h, float px, uint32_t c, int align = 0) {
    T(s, x, y + (h - px * 1.33f) * 0.5f, px, c, align);
}
inline void TC(const vhlang::Shown& s, float x, float y, float h, float px, uint32_t c, int align = 0) {
    T(s, x, y + (h - px * 1.33f) * 0.5f, px, c, align);
}
// How wide T() draws this text, in reference px: in the chosen language and in the overlay's font (font_widths.h).
// CAPS: it is measured in capitals, for the callers that put it into capitals themselves.
inline float textWidth(const vhlang::Shown& shown, float px, bool caps = false) {
    if (vhtheme::studio()) px = std::max(px, 12.f);
    return vhfont::width(caps ? vhlang::detail::capitalsHere(shown.text) : shown.text, px);
}
inline float textWidth(const std::string& english, float px, bool caps = false) { return textWidth(vhlang::shown(english), px, caps); }
// The text in the chosen language, cut with "..." when it is wider than MOST. CAPS as above: it is measured in capitals.
inline vhlang::Shown cutTo(const vhlang::Shown& shown, float px, float most, bool caps = false) {
    if (vhtheme::studio()) px = std::max(px, 12.f);
    if (!caps) return {vhfont::cut(shown.text, px, most)};
    const std::string large = vhlang::detail::capitalsHere(shown.text), held = vhfont::cut(large, px, most);  // a capital is one letter, too
    return held == large ? shown : vhlang::Shown{vhletters::first(shown.text, vhletters::count(held) - 1) + vhfit::kMore};
}
inline vhlang::Shown cutTo(const std::string& english, float px, float most, bool caps = false) { return cutTo(vhlang::shown(english), px, most, caps); }
// The text in the chosen language in lines of at most MOST px. A word that is wider goes on in the next line; when not everything has
// room in MAXLINES (0: no limit), the last one ends with " ...".
inline std::vector<vhlang::Shown> wrapTo(const vhlang::Shown& shown, float px, float most, size_t maxLines) {
    if (vhtheme::studio()) px = std::max(px, 12.f);
    std::vector<vhlang::Shown> out;
    for (std::string& line : vhfit::wrapBox(shown.text, most, [px](const std::string& s) { return vhfont::width(s, px); }, maxLines)) out.push_back({std::move(line)});
    return out;
}
inline std::vector<vhlang::Shown> wrapTo(const std::string& english, float px, float most, size_t maxLines) { return wrapTo(vhlang::shown(english), px, most, maxLines); }
// TC for a text in a box that cannot grow (a button): a text that is too wide is drawn a little smaller first (never
// under 80 %), then cut. So a longer language never sticks out of its button.
inline void TCin(const vhlang::Shown& shown, float x, float y, float h, float px, float most, uint32_t c, int align = 1) {
    const float base = vhtheme::studio() ? std::max(px, 12.f) : px, w = vhfont::width(shown.text, base);
    const float size = w <= most ? base : std::max(base * 0.8f, base * most / w);
    vhtheme::text(vhlang::Shown{vhfont::cut(shown.text, size, most + 0.5f)}, fx(x), fy(y + (h - size * 1.33f) * 0.5f), fy(size), c, align);
}
inline void TCin(const std::string& english, float x, float y, float h, float px, float most, uint32_t c, int align = 1) {
    TCin(vhlang::shown(english), x, y, h, px, most, c, align);
}
inline void frame(const Rect& r, uint32_t c, float t = 1.f) {
    hairline(r.x, r.y, r.w, t, c);
    hairline(r.x, r.y + r.h - t, r.w, t, c);
    hairline(r.x, r.y + t, t, r.h - 2 * t, c);
    hairline(r.x + r.w - t, r.y + t, t, r.h - 2 * t, c);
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
    hairline(r.x + top, r.y, r.w - 2 * top, 1, c);
    hairline(r.x + top, r.y + r.h - 1, r.w - 2 * top, 1, c);
    for (int i = 1; i <= k; ++i) {
        const int now = i < k ? in[i] : 0, before = in[i - 1];
        float x = static_cast<float>(now), len = static_cast<float>(std::max(1, before - now));
        if (i == k) { x += 1; len = static_cast<float>(before - now - 1); }  // row k: the side line has its pixel
        if (len <= 0) continue;
        hairline(r.x + x, r.y + i, len, 1, c);
        hairline(r.x + r.w - x - len, r.y + i, len, 1, c);
        hairline(r.x + x, r.y + r.h - 1 - i, len, 1, c);
        hairline(r.x + r.w - x - len, r.y + r.h - 1 - i, len, 1, c);
    }
    hairline(r.x, r.y + k, 1, r.h - 2.f * k, c);
    hairline(r.x + r.w - 1, r.y + k, 1, r.h - 2.f * k, c);
}
// Two-pixel rounded focus ring 2..3 px outside r (pixel r.x - 2 is on the ring, as the flat ring had it).
inline void softRing(const Rect& r, uint32_t c, float radius = 6.f) {
    softFrame({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, c, radius + 3);
    softFrame({r.x - 2, r.y - 2, r.w + 4, r.h + 4}, c, radius + 2);
}
inline void hit(HitFn fn, const Rect& r, int kind, int arg) {
    if (fn) fn(fx(r.x), fy(r.y), fx(r.w), fy(r.h), kind, arg);
}
// The switch of the mod manager: a light knob in every colour mode, and a track that is off stays apart from it.
inline uint32_t knobColour() { return vhtheme::mode() == vhtheme::LIGHT ? 0x06090CFFu : 0xF7FAFCFFu; }
inline uint32_t trackOff() { return vhtheme::mode() == vhtheme::HIGH_CONTRAST ? 0x293646FFu : 0x46566AFFu; }
// Toggle switch: track + knob; right-aligned at xr, centred on cy.
inline void switchGraphic(float xr, float cy, bool on, bool enabled = true) {
    if (vhtheme::modern()) {  // the switch of the mod manager without its word
        softR({xr - 40, cy - 11, 40, 22}, on && enabled ? kGreen : trackOff(), 11);
        return softR({on ? xr - 21 : xr - 38, cy - 9, 18, 18}, enabled ? knobColour() : kMuted, 9);
    }
    const float w = vhtheme::studio() ? 44.f : 52.f, h = vhtheme::studio() ? 22.f : 24.f, x = xr - w, y = cy - h / 2;
    softR({x, y, w, h}, !enabled ? 0x2A2F38FF : on ? kMint : vhtheme::studio() ? 0x3A4055FF : 0x2A3443FF, vhtheme::studio() ? 11.f : 9.f);
    if (vhtheme::studio()) softR({on ? x + w - 19 : x + 3, y + 3, 16, 16}, !enabled ? 0x454B55FF : on ? 0x06231CFF : 0x9AA2B5FF, 8);
    else softR({on ? x + w - 23 : x + 3, y + 3, 20, 18}, !enabled ? 0x454B55FF : on ? 0x0A2A23FF : kMuted, 7);
}
// The width keycap() takes for this pair, without the air after it.
inline float keycapWidth(const char* key, const char* label) {
    return std::max(34.f, 18.f + textWidth(key, 12.5f)) + 8 + textWidth(label, 13);
}
inline float keycap(float x, float cy, const char* key, uint32_t keyColour, const char* label) {
    const float w = std::max(34.f, 18.f + textWidth(key, 12.5f));
    softR({x, cy - 13, w, 26}, 0x222B38FF, 5);
    TC(key, x + w / 2, cy - 13, 26, 12.5f, keyColour, 1);
    T(label, x + w + 8, cy - 9, 13, kMuted);
    return x + w + 8 + textWidth(label, 13) + 24;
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
    const bool modern = vhtheme::modern();
    const auto fill = [modern](const Rect& r, uint32_t c, float radius = 8.f) { modern ? softR(r, c, radius) : R(r, c); };  // Modern: round corners
    const auto around = [modern](const Rect& r) { modern ? softRing(r, kMint, 8.f) : focusFrame(r); };
    fill(card, 0x141C29FA, 14);
    if (modern) softFrame(card, 0x2A3948FF, 14);
    else R(card.x, card.y, card.w, 3, kMint);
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
    fill(nameBox, v.field == 0 ? 0x1E2A3AFF : 0x182230FF);
    if (v.field == 0) around(nameBox);
    if (v.text.empty() && v.field != 0)
        TC("e.g. Coupe white, rear spoiler", nameBox.x + 18, nameBox.y, nameBox.h, 17, kDimText);
    else
        TC(vhlang::Shown{v.text + (v.field == 0 && v.caret ? "|" : "")}, nameBox.x + 18, nameBox.y, nameBox.h, 18, kText);
    T(std::to_string(v.text.size()) + " / " + std::to_string(v.maxBytes), nameBox.x + nameBox.w, nameBox.y + nameBox.h + 6,
      11.5f, kDimText, 2);
    hit(onHit, nameBox, hitKind, 0);

    T("CLASS", card.x + 32, card.y + 262, 12, kDimText);
    const Rect classBox = nameDialogClassBox();
    fill(classBox, v.field == 1 ? 0x1E2A3AFF : 0x182230FF);
    if (v.field == 1) around(classBox);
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
        fill(b, fills[i]);
        if (v.field == 2 + i) around(b);
        TC(labels[i], b.x + b.w / 2, b.y, b.h, 14, inks[i], 1);
        hit(onHit, b, hitKind, 2 + i);
    }
    T("Keyboard: type the name  \xC2\xB7  Enter save  \xC2\xB7  Esc cancel  \xC2\xB7  Backspace delete", card.x + 32,
      card.y + 460, 13, kMuted);
    T("Mouse: click a field, a class arrow or a button  \xC2\xB7  Numpad: 8/2 field, 4/6 class, 5 press, 0 close",
      card.x + 32, card.y + 484, 13, kMuted);
}

}  // namespace vhhub
