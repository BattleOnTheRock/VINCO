// VINCO "Control Centre" UI (redesign 2026-12): header with launcher + global search, left group
// sidebar with a Labs block, page title + sub-page tabs, a function list with controls on the right,
// a control inspector, the dashboard, the workspace launcher, catalog workspaces and a confirm dialog.
//
// Native-free like hub_ui.h: it only draws through vinco::draw and registers hit regions
// through a callback while drawing (no second copy of the geometry for clicks). uitest checks the
// layout offline. Designed in 1920x1080 reference pixels, converted to the overlay's 0..1 fractions.
#pragma once

#include "deck_parts.h"
#include "foot_line.h"
#include "hub_ui.h"
#include "lang.h"
#include "shown_text.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vhui {

using vhhub::alpha;
using vhhub::frame;
using vhhub::hairline;
using vhhub::hit;
using vhhub::HitFn;
using vhhub::R;
using vhhub::softFrame;
using vhhub::softR;
using vhhub::softRing;
using vhhub::Rect;
using vhhub::T;
using vhhub::TC;
using vhhub::wrapText;
using vhhub::kRefH;
using vhhub::kRefW;

// ---------------------------------------------------------------- tokens (redesign)
// The backdrop stays fully opaque (hub flicker fix: no game image through the overlay).
constexpr uint32_t kBack = 0x05080CFF;
constexpr uint32_t kTop = 0x080D16FF, kSidebar = 0x0B111BFF;
constexpr uint32_t kCard = 0x121B27F2, kCardAlt = 0x172231F2, kSelected = 0x1B2B38F5;
constexpr uint32_t kLine = 0x2A3948FF, kTrack = 0x293646FF;
constexpr uint32_t kMint = 0x4FF0C0FF, kInk = 0x06231CFF;  // ink = dark text on mint
constexpr uint32_t kText = 0xF2F6FAFF, kSoft = 0xC4D0DCFF, kMuted = 0x8795A7FF, kDimText = 0x596879FF;
constexpr uint32_t kGreen = 0x57E2A5FF, kAmber = 0xF2C56BFF, kRed = 0xFF6574FF, kBlue = 0x6FA8FFFF;

// ---------------------------------------------------------------- brand
constexpr const char* kBrandName = "VINC\xC3\x98";  // VINCØ (UTF-8)
constexpr const char* kBrandTagline = "mod menu and mod loader";
inline Rect brandLogoRect() { return {16, 7, 68, 39}; }  // logo PNG is 512 x 290 (aspect 1.77)

// ---------------------------------------------------------------- layout (reference px)
constexpr float kHeaderH = 76.f;
constexpr float kSidebarW = 244.f;
constexpr float kContentX = 276.f, kContentR = 1888.f, kContentW = kContentR - kContentX;
constexpr float kTitleY = 94.f, kSubtitleY = 136.f, kTabsY = 166.f, kTabsH = 32.f;
constexpr float kPanelY = 216.f, kPanelBottom = 1018.f, kPanelH = kPanelBottom - kPanelY;
constexpr float kFooterY = 1034.f;
constexpr float kListW = 1000.f;
constexpr float kInspectorX = kContentX + kListW + 20.f, kInspectorW = kContentR - kInspectorX;
constexpr float kRowsTop = kPanelY + 44.f, kRowH = 56.f, kRowPitch = 64.f;  // round 21: 8 px air between rows
constexpr int kRowsVisible = 11;
constexpr float kGroupY = 122.f, kGroupPitch = 60.f, kGroupH = 48.f;

inline Rect listPanel() { return {kContentX, kPanelY, kListW, kPanelH}; }
inline Rect inspectorPanel() { return {kInspectorX, kPanelY, kInspectorW, kPanelH}; }
inline Rect contentPanel() { return {kContentX, kPanelY, kContentW, kPanelH}; }
inline Rect rowRect(int slot) { return {kContentX + 16, kRowsTop + slot * kRowPitch, kListW - 32 - 10, kRowH}; }
inline Rect groupRect(int i) { return {12, kGroupY + i * kGroupPitch, kSidebarW - 24, kGroupH}; }
inline Rect labsBlock() { return {12, 900, kSidebarW - 24, 112}; }
inline Rect launcherButton() { return {264, 16, 44, 44}; }
inline Rect searchField() { return {324, 16, 760, 44}; }
inline Rect loggerChip() { return {1436, 22, 196, 32}; }
inline Rect studioButton() { return {1148, 22, 128, 32}; }   // the studio screens (2026-12-21)
inline Rect miniBarButton() { return {1292, 22, 128, 32}; }  // switches to the mini bar at once (2026-12-16)

// Text width as it is drawn: in the chosen language, with the font's own numbers (font_widths.h). Until 2026-12-22 this
// was a guess from the number of letters of the English text, and longer languages stuck out of their boxes.
inline float textW(const std::string& s, float px, bool caps = false) { return vhhub::textWidth(s, px, caps); }
inline float textW(const vhlang::Shown& s, float px, bool caps = false) { return vhhub::textWidth(s, px, caps); }
using vhhub::TCin;
using vhhub::cutTo;
using vhhub::wrapTo;
inline std::string upper(const std::string& s) { return vhlang::detail::capitals(s); }
// 27114 -> "27,114", in every language but English "27.114".
inline std::string grouped(uint64_t n) { return vhshown::grouped(n, vhlang::current() == vhlang::EN ? ',' : '.'); }
// What was typed into a field, letter for letter and never translated, in MOST px; the caret has its room there whether it shows or not.
inline vhlang::Shown typedText(const std::string& typed, float px, float most, bool caret) {
    vhlang::Shown shown = cutTo(vhlang::Shown{typed}, px, most - textW("|", px));
    if (caret) shown.text += '|';
    return shown;
}
// The label of a row. One that takes a typed name just now reads "Name: ..._": our word in the chosen language, then what was typed as it is.
// PATH: where the row stands, in front of it (search results).
inline vhlang::Shown rowLabel(const std::string& label, bool typing, const std::string& path = {}) {
    const std::string arrow = path.empty() ? "" : "  \xE2\x80\xBA  ";
    const size_t at = typing ? label.find(": ") : std::string::npos;
    if (at == std::string::npos || label.back() != '_') return vhlang::shown(path + arrow + label);
    vhlang::Shown shown = vhlang::shown(label.substr(0, at + 2) + "1_");  // the line "Name: {}_" of the table, with a 1 for the name
    if (const size_t one = shown.text.rfind('1'); one != std::string::npos) shown.text.replace(one, 1, label, at + 2, label.size() - at - 3);
    if (!path.empty()) shown.text = vhlang::tr(path) + arrow + shown.text;
    return shown;
}
// Rows keep their "  [Lab]" label suffix (logs, search, tests); the screen shows a LAB badge instead.
inline std::string stripLab(const std::string& label) {
    const std::string tag = "  [Lab]";
    if (label.size() >= tag.size() && label.compare(label.size() - tag.size(), tag.size(), tag) == 0)
        return label.substr(0, label.size() - tag.size());
    return label;
}
// The same as a look into the label, for comparing: no copy. The tabs look every row up by its label, several times a frame.
inline std::string_view stripLabView(std::string_view label) {
    constexpr std::string_view tag = "  [Lab]";
    if (label.size() >= tag.size() && label.compare(label.size() - tag.size(), tag.size(), tag) == 0) label.remove_suffix(tag.size());
    return label;
}

// Corner radii (round 21, soft corners): small = chips and badges, control = buttons/fields/rows, card = tiles
// and panels, window = workspace windows and dialogs.
constexpr float kRadSmall = 4.f, kRadControl = 6.f, kRadCard = 8.f, kRadWindow = 10.f;

// ---------------------------------------------------------------- the grounds of the looks
// A column or a box of a page. Modern: the glass panel of the mod manager.
inline void panelBox(const Rect& r) { vhtheme::modern() ? vhdeck::panel(r) : softR(r, kCard, kRadCard); }
// A small card in it: a tile, a row, an entry.
inline void cardBox(const Rect& r, bool chosen, bool hot = false) {
    if (vhtheme::modern()) return vhdeck::field(r, chosen, hot || vhdeck::over(r), kRadCard);
    softR(r, chosen ? kSelected : hot ? kCardAlt : kCard, kRadCard);
}
// The whole window under a page that hides the game (the studios). Modern lets it shine through, as the mod manager does.
inline void ground() { vhtheme::modern() ? vhdeck::ground() : R(0, 0, kRefW, kRefH, kBack); }
// The line under the bar at the top, its lower edge on Y: Studio's stripe from pink to orange in 48 steps, Modern's light.
inline void brandStripe(float y) {
    if (vhtheme::modern()) return R(0, y - 2, kRefW, 2, alpha(vhdeck::kGlow, 0x90));
    const float step = kRefW / 48.f;
    for (int i = 0; i < 48; ++i) {
        const float t = i / 47.f;
        const uint32_t g = static_cast<uint32_t>(0x4F + (0x9A - 0x4F) * t), b = static_cast<uint32_t>(0x9A + (0x4C - 0x9A) * t);
        vinco::draw::fill({vhhub::fx(i * step), vhhub::fy(y - 2), vhhub::fx(step + 0.5f), vhhub::fy(2)}, 0xFF0000FFu | (g << 16) | (b << 8));
    }
}

// ---------------------------------------------------------------- small widgets
inline void kicker(const std::string& s, float x, float y, uint32_t c = kDimText) { T(upper(s), x, y, 11.f, c); }
template <class Text>
inline void chipAt(float x, float y, float h, uint32_t c, const Text& s, float px = 11.f) {
    const float w = textW(s, px, true) + 22.f;
    if (vhtheme::modern()) {  // the plate of the mod manager: the colour around it, the word itself easy to read
        softR({x, y, w, h}, alpha(c, 0x24), kRadControl);
        softFrame({x, y, w, h}, alpha(c, 0x90), kRadControl);
        TC(s, x + w / 2, y, h, px, kText, 1);
        return;
    }
    softR({x, y, w, h}, alpha(c, 0x2E), kRadControl);
    TC(s, x + w / 2, y, h, px, c, 1);
}
enum ButtonStyle { kPrimary = 0, kOutline = 1, kLocked = 2, kDanger = 3, kQuiet = 4 };
inline void button(const Rect& r, const vhlang::Shown& label, int style, float px = 13.f) {
    const auto TC = [&](const vhlang::Shown& s, float x, float y, float h, float size, uint32_t c, int align) {
        TCin(s, x, y, h, size, r.w - 10.f, c, align);  // the label never leaves the button
    };
    if (vhtheme::modern()) {
        const bool hot = vhdeck::over(r);
        uint32_t ink = kText;
        switch (style) {
            case kPrimary: vhdeck::action(r, hot), ink = vhdeck::actionInk(); break;
            case kLocked: softR(r, alpha(kAmber, 0x1C), kRadControl), softFrame(r, alpha(kAmber, 0x70), kRadControl), ink = kAmber; break;
            case kDanger: softR(r, alpha(kRed, hot ? 0x48 : 0x2C), kRadControl), softFrame(r, alpha(kRed, 0xC0), kRadControl); break;
            case kOutline: vhdeck::plate(r, vhdeck::kGlassAlt, hot ? vhdeck::kGlow : vhdeck::kEdge, kRadControl); break;
            default: vhdeck::plate(r, vhdeck::kGlassAlt, alpha(vhdeck::kEdge, hot ? 0xFF : 0x90), kRadControl), ink = kSoft; break;
        }
        return TC(label, r.x + r.w / 2, r.y, r.h, px, ink, 1);
    }
    switch (style) {
        case kPrimary: softR(r, kMint, kRadControl); TC(label, r.x + r.w / 2, r.y, r.h, px, kInk, 1); break;
        case kOutline:
            if (vhtheme::studio()) {  // one quiet button shape; mint is kept for the selected row's main action
                softR(r, kTrack, kRadControl);
                TC(label, r.x + r.w / 2, r.y, r.h, px, kText, 1);
                break;
            }
            softR(r, alpha(kMint, 0x14), kRadControl);
            softFrame(r, alpha(kMint, 0xB0), kRadControl);
            TC(label, r.x + r.w / 2, r.y, r.h, px, kMint, 1);
            break;
        case kLocked: softR(r, alpha(kAmber, 0x22), kRadControl); TC(label, r.x + r.w / 2, r.y, r.h, px, kAmber, 1); break;
        case kDanger: softR(r, kRed, kRadControl); TC(label, r.x + r.w / 2, r.y, r.h, px, 0x2A0A0EFF, 1); break;
        default: softR(r, kTrack, kRadControl); TC(label, r.x + r.w / 2, r.y, r.h, px, kSoft, 1); break;
    }
}
inline void button(const Rect& r, const std::string& label, int style, float px = 13.f) { button(r, vhlang::shown(label), style, px); }
inline void closeBox(const Rect& r) {  // closes what it stands in
    if (!vhtheme::modern()) return button(r, "X", kQuiet, 15);
    vhdeck::box(r, vhdeck::over(r));
    vhdeck::sign(vhdeck::S_CROSS, r.x + r.w / 2, r.y + r.h / 2, 18, kText, 2.2f);
}
// Four small squares: the workspace launcher icon.
inline void launcherIcon(float x, float y, float s, uint32_t c) {
    if (vhtheme::modern()) return vhdeck::sign(vhdeck::S_GRID, x + s / 2, y + s / 2, s, c);
    const float g = s * 0.16f, q = (s - g) / 2;
    R(x, y, q, q, c);
    R(x + q + g, y, q, q, c);
    R(x, y + q + g, q, q, c);
    R(x + q + g, y + q + g, q, q, c);
}

// ---------------------------------------------------------------- frame: backdrop, header, sidebar, footer
struct HitKinds {
    int group = 0, pageTab = 0, logger = 0, launcher = 0, search = 0, labs = 0, mini = 0, studio = 0;
    int close = 0;  // closes the menu; Modern has a cross for it
};

// The hints of a foot line (key, what it does), their middle on CY. Which ones have room in the chosen language, and where, is
// decided in foot_line.h; nothing runs under what stands at the right end.
inline void footerHints(const std::vector<std::pair<std::string, std::string>>& pairs, vhfoot::Stretch room, float cy) {
    std::vector<vhfoot::KeyHint> hints;
    std::vector<float> widths;
    for (const auto& [key, label] : pairs) {
        hints.push_back({key, label});
        widths.push_back(vhhub::keycapWidth(key.c_str(), label.c_str()));
    }
    for (const vhfoot::Spot& s : vhfoot::placed(hints, widths, room)) vhhub::keycap(s.x, cy, hints[s.hint].key.c_str(), kSoft, hints[s.hint].label.c_str());
}

struct FrameView {
    const std::vector<std::string>* groups = nullptr;
    int activeGroup = 0;
    int loggerState = 0;  // 0 unavailable, 1 off, 2 on
    std::string build;
    bool logo = false;  // the brand logo image is drawn by the menu over the header (VINCO_Logo.png loaded)
    std::string searchText;
    bool searchActive = false, caret = false;
    bool labsOn = false;
    int labsActive = 0, labRows = 0;
    std::vector<std::pair<std::string, std::string>> hints;  // footer: key, label
    std::string openKey = "F4";  // the first key that opens and closes the menu
    const char* const* captions = nullptr;  // menu redesign (2026-12-19): caption above a group ("Play", ...), may be ""
    float pulse = 1.f;                      // logger dot brightness while the logger runs (0.35 .. 1)
    std::vector<int> signs;                 // Modern: the sign of each group (vhdeck::Sign)
    int active = 0, pinned = 0;             // Modern, the overview: switches on beyond the defaults, rows pinned to Home
};
// Sidebar group button i with the captions above it (they push the groups below them down).
inline Rect groupRectWith(const FrameView& v, int i) {
    Rect r = groupRect(i);
    if (!v.captions) return r;
    r.y -= 4.f * static_cast<float>(i);  // 56 px pitch with captions: ten groups and three captions fit above Labs
    for (int k = 1; k <= i; ++k)
        if (v.captions[k] && *v.captions[k]) r.y += 26.f;
    return r;
}

// ---------------------------------------------------------------- the look Modern: the frame of the mod manager around every page
// The groups are the slanted tabs, the pages of the open one stand in the column on the left, under the overview; what used to be buttons
// in the header (quick switch, studio, mini bar, logger) stands below them. The column in the middle and the one on the right keep their
// places, so every page fits both frames.
namespace deck {
constexpr Rect kColumn{24.f, kPanelY, kSidebarW - 16.f, kPanelH};
constexpr float kTabsX = 330.f, kTabsRoom = 1478.f, kPagesTop = kPanelY + 128.f, kPagePitch = 42.f;
inline Rect search() { return {1188, 122, 700, 46}; }
inline Rect number(int i) { return {kColumn.x + 10 + i * (kColumn.w - 20) / 2, kColumn.y + 42, (kColumn.w - 20) / 2, 58}; }
inline Rect labs() { return {kColumn.x + 10, kColumn.y + kColumn.h - 96, kColumn.w - 20, 86}; }
constexpr int kTools = 4;  // quick switch, studio, mini bar, logger
inline Rect tool(int i) { return {kColumn.x + 10, labs().y - 14 - (kTools - i) * 38.f, kColumn.w - 20, 35}; }
inline Rect page(int i, int count) {  // the pages end above the heading of the tools
    const float room = tool(0).y - 36 - (kPagesTop + 26), pitch = std::min(kPagePitch, room / std::max(1, count));
    return {kColumn.x + 10, kPagesTop + 26 + i * pitch, kColumn.w - 20, pitch - 4};
}
inline void rule(float y) { hairline(kColumn.x + 16, y, kColumn.w - 32, 1, alpha(vhdeck::kEdge, 0x90)); }
inline void entryRow(const Rect& r, int sign, const std::string& name, const std::string& right, bool on, uint32_t rightColour) {
    vhdeck::entry(r, on, vhdeck::over(r));
    vhdeck::sign(sign, r.x + 20, r.y + r.h / 2, 17, on ? vhdeck::kGlow : kSoft, 1.8f);
    const float end = r.x + r.w - 12 - (right.empty() ? 0.f : textW(right, 13) + 8);
    TCin(name, r.x + 40, r.y, r.h, 14, end - r.x - 40, on ? kText : kSoft, 0);
    if (!right.empty()) TC(right, r.x + r.w - 12, r.y, r.h, 13, rightColour, 2);
}
inline void drawFrame(const FrameView& v, const HitKinds& k, HitFn onHit) {
    using namespace vhdeck;
    vhdeck::ground();
    wordmark(kBrandName, upper(kBrandTagline), kTabsX - 54 - 14);
    if (v.groups && !v.signs.empty())
        slantTabs(*v.groups, v.signs.data(), static_cast<int>(v.signs.size()), v.activeGroup, kTabsX, kTabsRoom, true, {15.f, 21.f, 28.f, 46.f, 14.f},
                  [&](const Rect& r, int i) { hit(onHit, r, k.group, i); });
    if (k.close) {
        closeButton();
        hit(onHit, kCloseButton, k.close, 0);
    }
    // the search over everything
    const Rect sf = search();
    const std::string kKeep = "ENTER keep  \xC2\xB7  ESC clear";
    plate(sf, kGlassAlt, v.searchActive || over(sf) ? kGlow : kEdge, kRadField);
    sign(S_SEARCH, sf.x + 26, sf.y + sf.h / 2, 20, v.searchActive ? kGlow : kSoft);
    if (v.searchText.empty() && !v.searchActive) TCin(std::string("Search in ") + kBrandName + "...   (click or NUM /)", sf.x + 50, sf.y, sf.h, 15, sf.w - 64, kMuted, 0);
    else TC(typedText(v.searchText, 15, sf.w - 64 - (v.searchActive ? textW(kKeep, 12) + 16 : 0), v.searchActive && v.caret), sf.x + 50, sf.y, sf.h, 15, kText);
    if (v.searchActive) TC(kKeep, sf.x + sf.w - 14, sf.y, sf.h, 12, kMuted, 2);
    hit(onHit, sf, k.search, 0);
    TC(v.build, kContentR, 176, 24, 12.5f, kDimText, 2);
    // the column: overview, then the pages (drawPageHeader), the tools, Labs
    panel(kColumn);
    T("Overview", kColumn.x + 16, kColumn.y + 12, 17, kText);
    const int numbers[2] = {v.active, v.pinned};
    static const char* const kWords[2] = {"switched on", "pinned"};
    for (int i = 0; i < 2; ++i) {
        const Rect r = number(i);
        if (over(r)) softR(r, alpha(kGlow, 0x12), kRadField);
        TC(std::to_string(numbers[i]), r.x + r.w / 2, r.y, 36, 26, numbers[i] ? kGlow : kSoft, 1);
        TCin(kWords[i], r.x + r.w / 2, r.y + 34, 20, 12.5f, r.w - 6, kSoft, 1);
        if (i) hairline(r.x, r.y + 8, 1, 42, alpha(kEdge, 0x90));
        hit(onHit, r, k.group, 0);  // both stand on Home
    }
    rule(kColumn.y + 112);
    rule(tool(0).y - 34);
    T("Tools", kColumn.x + 16, tool(0).y - 26, 14, kText);
    entryRow(tool(0), S_GRID, "Quick switch", "", false, kMuted), hit(onHit, tool(0), k.launcher, 0);
    if (k.studio) entryRow(tool(1), S_WRENCH, "Studio", "", false, kMuted), hit(onHit, tool(1), k.studio, 0);
    if (k.mini) entryRow(tool(2), S_LIST, "Mini bar", "", false, kMuted), hit(onHit, tool(2), k.mini, 0);
    const uint32_t lamp = v.loggerState == 0 ? kAmber : v.loggerState == 2 ? kGreen : kMuted;
    const Rect lg = tool(3);
    entryRow(lg, S_SCREEN, "Logger", v.loggerState == 0 ? "N/A" : v.loggerState == 2 ? "ON" : "OFF", false, lamp);
    hit(onHit, lg, k.logger, 0);
    const Rect lb = labs();
    softR(lb, alpha(kAmber, v.labsOn ? 0x1C : 0x0A), kRadField);
    softFrame(lb, v.labsOn || over(lb) ? alpha(kAmber, 0x90) : alpha(kEdge, 0xC0), kRadField);
    sign(S_FLASK, lb.x + 20, lb.y + 21, 17, v.labsOn ? kAmber : kSoft, 1.8f);
    TC("Labs", lb.x + 40, lb.y + 8, 26, 14, kText);
    const std::string state = v.labsOn ? "ON" : "OFF";
    TC(state, lb.x + lb.w - 12, lb.y + 8, 26, 13, v.labsOn ? kAmber : kMuted, 2);
    TCin(!v.labsOn ? "ALL SAFE" : v.labsActive > 0 ? std::to_string(v.labsActive) + " ACTIVE" : "UNLOCKED", lb.x + 12, lb.y + 36, 22, 14, lb.w - 24, v.labsOn ? kAmber : kGreen, 0);
    TCin(std::to_string(v.labRows) + (v.labsOn ? " lab rows unlocked" : " lab rows locked"), lb.x + 12, lb.y + 58, 20, 12, lb.w - 24, kMuted, 0);
    hit(onHit, lb, k.labs, 0);
    // the foot
    foot(kFooterY);
    const float cy = kFooterY + (kRefH - kFooterY) / 2;
    const float words = textW("CLOSE MENU", 12.5f, true), keyW = std::max(34.f, textW(v.openKey, 12.5f, true) + 18);
    footerHints(v.hints, {kColumn.x + 10, kContentR - words - 10 - keyW - 16}, cy);
    closeKey(v.openKey, kContentR, cy);
}
}  // namespace deck

inline void drawFrame(const FrameView& v, const HitKinds& k, HitFn onHit) {
    if (vhtheme::modern()) return deck::drawFrame(v, k, onHit);
    R(0, 0, kRefW, kRefH, kBack);
    // Header.
    R(0, 0, kRefW, kHeaderH, kTop);
    hairline(0, kHeaderH - 1, kRefW, 1, kLine);
    if (vhtheme::studio()) brandStripe(kHeaderH);  // sunset pink to orange
    // Brand (2026-12-11): VINCØ, mod menu and mod loader. With the logo image the menu draws it into
    // brandLogoRect(); without it (file missing, tests) the mint chip stands in.
    if (!v.logo) {
        softR({20, 10, 30, 30}, kMint, kRadControl);
        TC("V", 35, 10, 30, 20, kInk, 1);
    }
    TC(kBrandName, v.logo ? 92.f : 60.f, 4, 44, 22, kText);
    TCin(kBrandTagline, 20, 50, 16, 10.5f, kSidebarW - 32, kMuted, 0);
    hairline(kSidebarW, 0, 1, kHeaderH, kLine);
    const Rect lb = launcherButton();
    softR(lb, kCardAlt, kRadControl);
    launcherIcon(lb.x + 12, lb.y + 12, 20, kMint);
    hit(onHit, lb, k.launcher, 0);
    const Rect sf = searchField();
    const std::string kKeep = "ENTER keep  \xC2\xB7  ESC clear";
    softR(sf, v.searchActive ? kSelected : kCard, kRadControl);
    softFrame(sf, v.searchActive ? kMint : kLine, kRadControl);
    R(sf.x + 16, sf.y + 13, 14, 14, kTrack);  // search glyph: ring
    R(sf.x + 19, sf.y + 16, 8, 8, v.searchActive ? kSelected : kCard);
    R(sf.x + 29, sf.y + 27, 6, 3, kTrack);
    if (v.searchText.empty() && !v.searchActive)
        TCin(std::string("Search in ") + kBrandName + "...   (click or NUM /)", sf.x + 46, sf.y, sf.h, 15, sf.w - 60, kDimText, 0);
    else
        TC(typedText(v.searchText, 15, sf.w - 60 - (v.searchActive ? textW(kKeep, 11.5f) + 16 : 0), v.searchActive && v.caret), sf.x + 46, sf.y, sf.h, 15, kText);
    if (v.searchActive) TC(kKeep, sf.x + sf.w - 14, sf.y, sf.h, 11.5f, kMuted, 2);
    hit(onHit, sf, k.search, 0);
    const Rect lc = loggerChip();
    const uint32_t lcol = v.loggerState == 0 ? kAmber : v.loggerState == 2 ? kGreen : kMuted;
    softR(lc, kCard, kRadControl);
    softR({lc.x + 14, lc.y + 12, 8, 8}, v.loggerState == 2 ? alpha(lcol, static_cast<uint8_t>(255 * v.pulse)) : lcol, 4);  // status dot
    TCin(v.loggerState == 0 ? "LOGGER: N/A" : v.loggerState == 2 ? "LOGGER: ON" : "LOGGER: OFF", lc.x + 32, lc.y, lc.h, 12.5f,
         lc.w - 40, lcol, 0);
    hit(onHit, lc, k.logger, 0);
    if (k.mini) {
        button(miniBarButton(), "MINI BAR", kOutline, 11.5f);
        hit(onHit, miniBarButton(), k.mini, 0);
    }
    if (k.studio) {
        const Rect st = studioButton();
        softR(st, alpha(kMint, 0x38), kRadControl);
        softFrame(st, kMint, kRadControl);
        TCin("STUDIO  \xE2\x80\xBA", st.x + st.w / 2, st.y, st.h, 12.5f, st.w - 10, kMint);
        hit(onHit, st, k.studio, 0);
    }
    hairline(1652, 18, 1, 40, kLine);
    TCin(v.build, kRefW - 24, 0, kHeaderH, 12.5f, kRefW - 24 - 1664, kMuted, 2);

    // Sidebar.
    R(0, kHeaderH, kSidebarW, kRefH - kHeaderH, kSidebar);
    hairline(kSidebarW - 1, kHeaderH, 1, kRefH - kHeaderH, kLine);
    kicker(v.captions && v.captions[0] ? v.captions[0] : "Main navigation", 24, 96);
    if (v.groups) {
        for (size_t i = 0; i < v.groups->size(); ++i) {
            const Rect r = groupRectWith(v, static_cast<int>(i));
            if (v.captions && i > 0 && v.captions[i] && *v.captions[i]) kicker(v.captions[i], 24, r.y - 22);
            const bool on = static_cast<int>(i) == v.activeGroup;
            if (vhtheme::studio()) {  // selected: a raised surface with a mint bar, not a mint slab
                if (on) {
                    softR(r, kSelected, kRadControl);
                    softR({r.x, r.y + 10, 3, r.h - 20}, kMint, 2);
                }
                softR({r.x + 16, r.y + 18, 12, 12}, on ? kMint : kTrack, 4);
                TCin((*v.groups)[i], r.x + 44, r.y, r.h, 15, r.w - 52, on ? kText : kSoft, 0);
                hit(onHit, r, k.group, static_cast<int>(i));
                continue;
            }
            if (on) softR(r, kMint, kRadControl);
            softR({r.x + 16, r.y + 18, 12, 12}, on ? kInk : kTrack, 4);  // group marker
            TCin((*v.groups)[i], r.x + 44, r.y, r.h, 15, r.w - 52, on ? kInk : kSoft, 0);
            hit(onHit, r, k.group, static_cast<int>(i));
        }
    }
    const Rect lbk = labsBlock();
    softR(lbk, v.labsOn ? alpha(kAmber, 0x1C) : kCard, kRadCard);
    softFrame(lbk, v.labsOn ? alpha(kAmber, 0x90) : kLine, kRadCard);
    kicker("Labs", lbk.x + 16, lbk.y + 14, v.labsOn ? kAmber : kDimText);
    chipAt(lbk.x + lbk.w - 16 - textW(v.labsOn ? "ON" : "OFF", 11, true) - 22, lbk.y + 10, 22, v.labsOn ? kAmber : kMuted,
           v.labsOn ? "ON" : "OFF");
    T(!v.labsOn ? "ALL SAFE" : v.labsActive > 0 ? std::to_string(v.labsActive) + " ACTIVE" : "UNLOCKED", lbk.x + 16,
      lbk.y + 42, 20, v.labsOn ? kAmber : kGreen);
    TCin(std::to_string(v.labRows) + (v.labsOn ? " lab rows unlocked" : " lab rows locked"), lbk.x + 16, lbk.y + 76, 16, 12,
         lbk.w - 28, kMuted, 0);
    hit(onHit, lbk, k.labs, 0);

    // Footer: key hints left, F4 right.
    R(kSidebarW, kFooterY, kRefW - kSidebarW, kRefH - kFooterY, kTop);
    hairline(kSidebarW, kFooterY, kRefW - kSidebarW, 1, kLine);
    const float cy = kFooterY + (kRefH - kFooterY) / 2;
    const float f4 = kRefW - 24 - textW("CLOSE MENU", 12.5f, true);
    const float keyW = std::max(34.f, textW(v.openKey.c_str(), 12.5f, true) + 18);
    footerHints(v.hints, {kContentX, f4 - 10 - keyW - 16}, cy);
    softR({f4 - 10 - keyW, cy - 13, keyW, 26}, 0x222B38FF, 5);
    TC(v.openKey.c_str(), f4 - 10 - keyW / 2, cy - 13, 26, 12.5f, kMint, 1);
    TC("CLOSE MENU", f4, cy - 13, 26, 12.5f, kText);
}

// Page title, subtitle and the sub-page tabs of the active group.
struct PageHeader {
    std::string title, subtitle;
    std::vector<std::string> tabs;
    std::vector<int> tabArgs;
    int activeTab = -1;
    std::string group;                // Modern: the heading above the pages of the group,
    std::vector<int> signs, counts;   // their signs, and how many functions each has (-1: not told)
};
inline Rect tabRect(const std::vector<std::string>& tabs, int index) {
    const float px = vhtheme::studio() ? 12.5f : 11.5f;  // as large as drawPageHeader writes them
    float x = kContentX;
    for (int i = 0; i < index; ++i) x += textW(upper(tabs[static_cast<size_t>(i)]), px, true) + 30.f + 8.f;
    return {x, kTabsY, textW(upper(tabs[static_cast<size_t>(index)]), px, true) + 30.f, kTabsH};
}
inline void drawPageHeader(const PageHeader& h, HitFn onHit, int tabKind) {
    if (vhtheme::modern()) {  // the title over the columns, the pages of the group in the one on the left
        T(cutTo(h.title, 28, deck::search().x - 60), 28, 120, 28, kText);
        TCin(h.subtitle, 28, 174, 24, 14, 1480, kSoft, 0);
        TCin(h.group, deck::kColumn.x + 16, deck::kPagesTop - 2, 22, 14, deck::kColumn.w - 32, kText, 0);
        const int count = static_cast<int>(h.tabs.size());
        for (int i = 0; i < count; ++i) {
            const size_t at = static_cast<size_t>(i);
            const Rect r = deck::page(i, count);
            deck::entryRow(r, at < h.signs.size() ? h.signs[at] : vhdeck::S_LIST, h.tabs[at], at < h.counts.size() && h.counts[at] >= 0 ? std::to_string(h.counts[at]) : "",
                           i == h.activeTab, i == h.activeTab ? kText : kMuted);
            if (at < h.tabArgs.size()) hit(onHit, r, tabKind, h.tabArgs[at]);
        }
        return;
    }
    T(h.title, kContentX, kTitleY, 30, kText);
    T(h.subtitle, kContentX, kSubtitleY, 14, kMuted);
    if (vhtheme::studio() && !h.tabs.empty()) hairline(kContentX, kTabsY + kTabsH + 3, kContentW, 1, kLine);  // the tab strip's line
    for (size_t i = 0; i < h.tabs.size(); ++i) {
        const Rect r = tabRect(h.tabs, static_cast<int>(i));
        const bool on = static_cast<int>(i) == h.activeTab;
        if (vhtheme::studio()) {  // an underlined strip instead of pills
            TC(upper(h.tabs[i]), r.x + r.w / 2, r.y, r.h, 12.5f, on ? kText : kMuted, 1);
            if (on) R(r.x + 4, kTabsY + kTabsH + 1, r.w - 8, 3, kMint);
            if (i < h.tabArgs.size()) hit(onHit, r, tabKind, h.tabArgs[i]);
            continue;
        }
        softR(r, on ? kMint : kCardAlt, kRadControl);
        if (!on) softFrame(r, kLine, kRadControl);
        TC(upper(h.tabs[i]), r.x + r.w / 2, r.y, r.h, 11.5f, on ? kInk : kSoft, 1);
        if (i < h.tabArgs.size()) hit(onHit, r, tabKind, h.tabArgs[i]);
    }
}

// ---------------------------------------------------------------- function list rows
// Right-side kinds (same numbers as menu.cpp itemRightKind): 0 none/info, 1 toggle, 2 choice,
// 3 action, 4 link, 5 locked.
struct RowView {
    std::string label, value, sub, path;  // path: "Page" prefix in global search results
    int kind = 0;
    bool on = false, selected = false, disabled = false, lab = false, confirm = false, destructive = false;
    bool info = false;
    bool typing = false;  // a name is being typed into it: rowLabel()
    bool risk = false;  // may change the rest of the game: the sub line is drawn in red
    bool header = false;  // section heading: caption and rule, no card, no control
};
// Width of the clickable control, measured from the row's right edge inset.
inline float listRowControlWidth(int kind) {
    switch (kind) {
        case 1: return 132.f;
        case 2: return 236.f;
        case 3: return 132.f;
        default: return 0.f;
    }
}
inline Rect rowControlRect(const Rect& row, int kind, bool info = false) {
    float w = listRowControlWidth(kind);
    if (kind == 4 || kind == 5 || (kind == 0 && info)) w = 132.f;
    const float h = std::min(34.f, row.h - 4.f);  // compact rows (Logger, Signal Recorder) are ~30 px
    return {row.x + row.w - 14 - w, row.y + (row.h - h) / 2, w, h};
}
inline void drawRow(const Rect& r, const RowView& v) {
    if (v.header) {  // section heading (round 20): caption in the accent colour on a hairline
        T(upper(v.label), r.x + 4, r.y + r.h - 24, 12.f, kMint);
        hairline(r.x + 4 + textW(upper(v.label), 12.f, true) + 14, r.y + r.h - 17, r.w - textW(upper(v.label), 12.f, true) - 22, 1, kLine);
        return;
    }
    if (vhtheme::modern()) vhdeck::field(r, v.selected, vhdeck::over(r), kRadCard);
    else softR(r, v.selected ? kSelected : kCardAlt, kRadControl);
    if (v.selected && !vhtheme::modern()) {  // active row: soft mint outline and a rounded accent bar on the left
        softFrame(r, alpha(kMint, 0x50), kRadControl);
        softR({r.x, r.y + 10, 4, r.h - 20}, kMint, 2);
    }
    const uint32_t ink = v.disabled ? kDimText : v.selected ? kText : kSoft;
    const Rect c = rowControlRect(r, v.kind, v.info);
    const float labelX = r.x + 20;
    const vhlang::Shown label = cutTo(rowLabel(v.label, v.typing, v.path), 15, c.x - labelX - 70);  // 70: room for the LAB badge
    if (!v.sub.empty()) {
        T(label, labelX, r.y + 8, 15, ink);
        T(cutTo(v.sub, 11.5f, c.x - labelX - 12), labelX, r.y + 32, 11.5f,
          v.risk ? kRed : v.lab ? alpha(kAmber, 0xB0) : kDimText);
    } else {
        TC(label, labelX, r.y, r.h, 15, ink);
    }
    if (v.lab) {
        const float bx = std::min(labelX + textW(label, 15) + 12, c.x - 52);
        const float by = v.sub.empty() ? r.y + (r.h - 18) / 2 : r.y + 10;
        softR({bx, by, 36, 18}, alpha(kAmber, 0x30), kRadSmall);
        TC("LAB", bx + 18, by, 18, 10, kAmber, 1);
    }
    const float cy = c.y + c.h / 2;
    switch (v.kind) {
        case 1:
            if (vhtheme::modern()) {
                vhdeck::pill(c.x + c.w, cy, v.on ? "On" : "Off", v.on ? kGreen : kMuted, v.on, v.on, v.disabled);
                break;
            }
            TC(v.on ? "ON" : "OFF", c.x + 4, c.y, c.h, 12, v.on ? kMint : kMuted);
            vhhub::switchGraphic(c.x + c.w, cy, v.on, !v.disabled);
            break;
        case 2:
            softR(c, kCard, kRadControl);
            softFrame(c, v.selected ? alpha(kMint, 0x90) : kLine, kRadControl);
            TC("\xE2\x80\xB9", c.x + 14, c.y, c.h, 20, v.selected ? kMint : kMuted);
            TC(cutTo(v.value, 13.5f, c.w - 52), c.x + c.w / 2, c.y, c.h, 13.5f, kText, 1);  // between the arrows
            TC("\xE2\x80\xBA", c.x + c.w - 14, c.y, c.h, 20, v.selected ? kMint : kMuted, 2);
            break;
        case 3:
            button(c, v.confirm ? "RUN \xE2\x80\xA6" : "RUN  \xE2\x80\xBA", v.destructive ? kDanger : kPrimary, 12.5f);
            break;
        case 4: button(c, "OPEN  \xE2\x80\xBA", kOutline, 12.5f); break;
        case 5: button(c, v.lab ? "LAB LOCKED" : "LOCKED", kLocked, 11.5f); break;
        default:
            if (v.info) button(c, "DETAILS  \xE2\x80\xBA", kQuiet, 11.5f);
            break;
    }
}
// Scroll bar at the right edge of the list panel. The track is drawn 6 px wide; the clickable area is
// wider (between the rows' right edge and the panel edge) so it is easy to grab with the mouse.
inline Rect scrollTrack(int shown) { return {kContentX + kListW - 19, kRowsTop, 6, shown * kRowPitch - (kRowPitch - kRowH)}; }
inline Rect scrollHitArea(int shown) {
    const Rect t = scrollTrack(shown);
    return {kContentX + kListW - 25, t.y, 23, t.h};
}
inline float scrollThumbH(int shown, int count) {
    const float h = scrollTrack(shown).h;
    return std::max(28.f, h * shown / std::max(1, count));
}
// First visible row for a pointer at reference y: the thumb's centre follows the pointer (click jumps, drag follows).
inline int scrollFirstAt(float yRef, int shown, int count) {
    if (count <= shown || shown <= 0) return 0;
    const Rect t = scrollTrack(shown);
    const float thumb = scrollThumbH(shown, count);
    const float range = std::max(1.f, t.h - thumb);
    float f = (yRef - t.y - thumb / 2) / range;
    f = f < 0.f ? 0.f : f > 1.f ? 1.f : f;
    return static_cast<int>(f * static_cast<float>(count - shown) + 0.5f);
}
// The lists keep the cursor in the middle (first = cursor - shown / 2): the cursor that shows `first` at the top.
inline int cursorForFirst(int first, int shown, int count) {
    if (count <= 0) return 0;
    const int cur = first + shown / 2;
    return cur < 0 ? 0 : cur > count - 1 ? count - 1 : cur;
}
// Mouse wheel on a list: every notch scrolls the view by one row (the highlight stays in the middle, as the list
// draws it). At either end of the list, or when it all fits, the notches move the highlight instead, so the first and
// last rows stay reachable. steps > 0 = down.
inline int wheelCursor(int cur, int steps, int shown, int count) {
    if (count <= 0) return 0;
    const auto clampRow = [count](int v) { return v < 0 ? 0 : v > count - 1 ? count - 1 : v; };
    if (count <= shown || shown <= 0) return clampRow(cur + steps);
    const int maxFirst = count - shown;
    int first = cur - shown / 2;
    first = first < 0 ? 0 : first > maxFirst ? maxFirst : first;
    int next = first + steps;
    next = next < 0 ? 0 : next > maxFirst ? maxFirst : next;
    if (next == first) return clampRow(cur + steps);
    const int moved = cursorForFirst(next, shown, count);
    // Reaching an end: keep the highlight's direction (never jump back towards the middle).
    return steps > 0 ? (moved > cur ? moved : clampRow(cur + steps)) : (moved < cur ? moved : clampRow(cur + steps));
}
inline void drawScrollBar(int first, int shown, int count, HitFn onHit = nullptr, int kind = 0, int arg = 0) {
    if (count <= shown || shown <= 0) return;
    const Rect t = scrollTrack(shown);
    softR(t, kTrack, 3);
    const float thumb = scrollThumbH(shown, count);
    softR({t.x, t.y + (t.h - thumb) * first / std::max(1, count - shown), t.w, thumb}, kMuted, 3);
    hit(onHit, scrollHitArea(shown), kind, arg);
}
inline void drawListPanel(const std::string& kick, const std::string& footer) {
    const Rect p = listPanel();
    panelBox(p);
    kicker(kick, p.x + 18, p.y + 16, kMint);
    T(footer, p.x + 18, p.y + p.h - 32, 11.5f, kDimText);
}

// ---------------------------------------------------------------- control inspector
struct InspectorView {
    std::string kicker = "Control inspector";
    std::string title, state, value, description;
    uint32_t stateColour = kMuted;
    bool lab = false, labsOn = false, confirm = false, destructive = false;
    bool typing = false;  // a name is being typed into the row: rowLabel()
    std::string risk;  // non-empty: red box "can change the rest of the game" with this text
    std::vector<std::string> interaction;
    std::string footer;
};
// Status chips in one row (round 21): state, LAB, RISKY and the confirm step, wrapped to a second row if needed.
// Returns the y below the chips.
inline float inspectorChips(const Rect& r, float y, const InspectorView& v) {
    std::vector<std::pair<std::string, uint32_t>> chips;
    if (!v.state.empty()) chips.push_back({v.state, v.stateColour});
    if (v.lab && v.state.find("LOCKED") == std::string::npos) chips.push_back({"LAB", kAmber});
    if (!v.risk.empty()) chips.push_back({"RISKY", kRed});
    if (v.confirm) chips.push_back({v.destructive ? "CONFIRM \xC2\xB7 CANNOT UNDO" : "ASKS TO CONFIRM", v.destructive ? kRed : kAmber});
    if (chips.empty()) return y;
    const float x0 = r.x + 24, xr = r.x + r.w - 24;
    float x = x0;
    for (const auto& c : chips) {
        const float w = textW(c.first, 11.5f, true) + 22.f;
        if (x > x0 && x + w > xr) { x = x0; y += 34; }
        chipAt(x, y, 26, c.second, c.first, 11.5f);
        x += w + 8;
    }
    return y + 26;
}
inline void drawInspector(const Rect& r, const InspectorView& v) {
    panelBox(r);
    if (!vhtheme::modern()) R(r.x + kRadCard, r.y, r.w - 2 * kRadCard, 3, kMint);  // accent line, clear of the round corners
    const float x = r.x + 24;
    const size_t chars22 = static_cast<size_t>((r.w - 48) / (22 * 0.52f));
    const size_t chars14 = static_cast<size_t>((r.w - 48) / (14 * 0.50f));
    // Header: kicker, title, status chips, then a hairline.
    kicker(v.kicker, x, r.y + 22, kMint);
    float y = r.y + 46;
    for (const auto& line : wrapText(rowLabel(v.title, v.typing), chars22, 2)) {
        T(line, x, y, 22, kText);
        y += 30;
    }
    y = inspectorChips(r, y + 6, v) + 18;
    hairline(x, y, r.w - 48, 1, kLine);
    y += 18;
    if (!v.value.empty()) {
        kicker("Current value", x, y);
        T(cutTo(v.value, 16, r.w - 48), x, y + 20, 16, kText);
        y += 56;
    }
    kicker("Description", x, y);
    y += 22;
    for (const auto& line : wrapText(v.description, chars14, 10)) {
        T(line, x, y, 14, kSoft);
        y += 22;
    }
    y += 12;
    if (!v.risk.empty()) {
        const auto lines = wrapText(v.risk, static_cast<size_t>((r.w - 76) / (13 * 0.50f)), 3);
        const Rect box{x, y, r.w - 48, 40.f + 20.f * static_cast<float>(lines.size())};
        softR(box, alpha(kRed, 0x18), kRadControl);
        softR({box.x, box.y + 8, 3, box.h - 16}, kRed, 1);  // left accent bar instead of a full frame
        kicker("Warning: can change the rest of the game", box.x + 16, box.y + 12, kRed);
        float ly = box.y + 32;
        for (const auto& line : lines) {
            T(line, box.x + 16, ly, 13, kRed);
            ly += 20;
        }
        y += box.h + 12;
    }
    if (v.lab) {
        const Rect box{x, y, r.w - 48, 54};
        softR(box, alpha(kAmber, 0x14), kRadControl);
        softR({box.x, box.y + 8, 3, box.h - 16}, kAmber, 1);
        T(v.labsOn ? "Labs is ON: experimental, not verified in game." : "Locked: turn on SETTINGS > Labs > Experimental features.",
          box.x + 16, box.y + 9, 13, kAmber);
        T("Turning Labs OFF puts every Lab setting back.", box.x + 16, box.y + 30, 12, kMuted);
        y += box.h + 12;
    }
    kicker("Interaction", x, y);
    y += 22;
    for (const auto& line : v.interaction) {
        T(line, x, y, 12.5f, kMuted);
        y += 20;
    }
    if (!v.footer.empty()) {
        const bool modern = vhtheme::modern();  // there the line is above the button of the search as well
        hairline(x, r.y + r.h - (modern ? 78 : 48), r.w - 48, 1, kLine);
        T(v.footer, x, r.y + r.h - (modern ? 52 : 34), 11.5f, kDimText);
    }
}

// ---------------------------------------------------------------- dashboard
constexpr int kMetricCount = 6, kToggleCount = 5, kQuickCols = 4, kQuickRows = 3;
constexpr int kQuickCount = kQuickCols * kQuickRows;
constexpr int kHomeCount = kMetricCount + kToggleCount + kQuickCount;
inline Rect metricRect(int i) {
    const float w = (kContentW - 5 * 14.f) / 6.f;
    return {kContentX + i * (w + 14.f), 176, w, 100};
}
inline Rect toggleTileRect(int i) {
    const float w = (kContentW - 4 * 14.f) / 5.f;
    return {kContentX + i * (w + 14.f), 316, w, 64};
}
inline Rect quickTileRect(int i) {
    const float w = (kContentW - 3 * 14.f) / 4.f;
    return {kContentX + (i % kQuickCols) * (w + 14.f), 420 + (i / kQuickCols) * 96.f, w, 84};
}
inline Rect activityRect() { return {kContentX, 716, kContentW, kPanelBottom - 716}; }
inline Rect homeRect(int index) {
    if (index < kMetricCount) return metricRect(index);
    if (index < kMetricCount + kToggleCount) return toggleTileRect(index - kMetricCount);
    return quickTileRect(index - kMetricCount - kToggleCount);
}
// Keyboard focus over the dashboard rows (6 metrics, 5 toggles, 3 rows of 4 shortcuts). Up/down keep the
// horizontal position as well as the row lengths allow.
inline int homeMove(int focus, int dx, int dy) {
    const int starts[] = {0, kMetricCount, kMetricCount + kToggleCount, kMetricCount + kToggleCount + 4,
                          kMetricCount + kToggleCount + 8, kHomeCount};
    focus = std::clamp(focus, 0, kHomeCount - 1);
    int row = 0;
    while (focus >= starts[row + 1]) ++row;
    int len = starts[row + 1] - starts[row];
    int col = focus - starts[row];
    if (dx) col = vhhub::wrap(col + dx, len);
    if (dy) {
        const float rel = (static_cast<float>(col) + 0.5f) / static_cast<float>(len);
        row = std::clamp(row + dy, 0, 4);
        len = starts[row + 1] - starts[row];
        col = std::clamp(static_cast<int>(rel * static_cast<float>(len)), 0, len - 1);
    }
    return starts[row] + col;
}

struct Metric {
    std::string label, value, sub;
    uint32_t accent = kMint;
};
inline void focusRing(const Rect& r, float radius = kRadCard) { softRing(r, kMint, radius); }
inline void drawMetric(const Rect& r, const Metric& m, bool focused) {
    panelBox(r);
    softR({r.x, r.y + 14, 4, r.h - 28}, m.accent, 2);
    kicker(m.label, r.x + 18, r.y + 14, kDimText);
    T(cutTo(m.value, 22, r.w - 36), r.x + 18, r.y + 36, 22, kText);
    T(cutTo(m.sub, 12, r.w - 36), r.x + 18, r.y + 72, 12, m.accent);
    if (focused) focusRing(r);
}
inline void drawToggleTile(const Rect& r, const std::string& title, const std::string& sub, bool on, bool focused) {
    softR(r, on ? alpha(kMint, 0x16) : kCard, kRadCard);
    T(title, r.x + 18, r.y + 12, 15, kText);
    T(sub, r.x + 18, r.y + 36, 12, kMuted);
    TC(on ? "ON" : "OFF", r.x + r.w - 84, r.y, r.h, 12, on ? kMint : kMuted, 2);
    vhhub::switchGraphic(r.x + r.w - 18, r.y + r.h / 2, on);
    if (focused) focusRing(r);
}
inline void drawQuickTile(const Rect& r, const std::string& badge, const std::string& title, const std::string& sub,
                          bool focused) {
    panelBox(r);
    const Rect b{r.x + 16, r.y + (r.h - 48) / 2, 48, 48};
    softR(b, alpha(kMint, 0x1E), kRadCard);
    TC(badge, b.x + b.w / 2, b.y, b.h, badge.size() > 2 ? 13.f : 17.f, kMint, 1);
    T(title, r.x + 80, r.y + 20, 16, kText);
    T(upper(sub) + "  \xC2\xB7  OPEN \xE2\x80\xBA", r.x + 80, r.y + 46, 11, kDimText);
    if (focused) focusRing(r);
}
struct ActivityLine {
    std::string stamp, text;
};
inline void drawActivity(const Rect& r, const std::vector<ActivityLine>& lines) {
    panelBox(r);
    kicker("Recent activity", r.x + 18, r.y + 16, kMint);
    if (lines.empty()) {
        T("No actions yet in this session. Results of actions and toggles appear here.", r.x + 18, r.y + 46, 13, kMuted);
        return;
    }
    float y = r.y + 44;
    for (const auto& l : lines) {
        if (y > r.y + r.h - 24) break;
        T(l.stamp, r.x + 18, y, 12, kDimText);
        T(cutTo(l.text, 13, r.w - 118), r.x + 100, y, 13, kSoft);
        y += 22;
    }
}

// ---------------------------------------------------------------- workspace preview (control center)
inline Rect previewOpenButton() { return {kContentX + 48, kPanelY + 300, 300, 50}; }
inline void drawWorkspacePreview(const std::string& title, const std::string& desc, const std::vector<std::string>& facts,
                                 HitFn onHit, int openKind, int openArg) {
    const Rect p = contentPanel();
    panelBox(p);
    kicker("Workspace", p.x + 48, p.y + 48, kMint);
    T(title, p.x + 48, p.y + 74, 28, kText);
    float y = p.y + 124;
    for (const auto& line : wrapText(desc, 70, 4)) {
        T(line, p.x + 48, y, 15, kSoft);
        y += 24;
    }
    const Rect b = previewOpenButton();
    button(b, "OPEN WORKSPACE  \xE2\x80\xBA", kPrimary, 15);
    hit(onHit, b, openKind, openArg);
    T("ENTER / NUM 5 opens it  \xC2\xB7  NUM * opens all workspaces", b.x, b.y + b.h + 16, 12, kDimText);
    // Right half: what the workspace shows.
    const Rect side{p.x + p.w * 0.52f, p.y + 48, p.w * 0.48f - 48, p.h - 96};
    if (vhtheme::modern()) vhdeck::field(side, false, false);
    else softR(side, kCardAlt, kRadCard);
    kicker("Workspace preview", side.x + 20, side.y + 18, kDimText);
    float fy = side.y + 50;
    for (const auto& f : facts) {
        softR({side.x + 20, fy + 5, 8, 8}, kMint, 4);
        T(f, side.x + 38, fy, 14, kSoft);
        fy += 30;
    }
}

// ---------------------------------------------------------------- workspace launcher
struct HubTile {
    std::string badge, title, desc, stat;
    uint32_t accent = kMint;
};
constexpr Rect kHubWindow{164, 104, 1592, 872};
// Quick switch (NUM *): the five catalogues and three research tools, 4 x 2.
inline Rect hubTileRect(int i) {
    return {kHubWindow.x + 46 + (i % 4) * (352 + 22.f), kHubWindow.y + 128 + (i / 4) * (250 + 26.f), 352, 250};
}
inline Rect hubCloseButton() { return {kHubWindow.x + kHubWindow.w - 64, kHubWindow.y + 18, 44, 44}; }
inline void drawWorkspaceHub(const std::vector<HubTile>& tiles, int focus, HitFn onHit, int tileKind, int closeKind,
                             int backdropKind) {
    hit(onHit, {0, 0, kRefW, kRefH}, backdropKind, -1);
    R(0, 0, kRefW, kRefH, 0x030509C8);
    const Rect w = kHubWindow;
    softR(w, 0x0E1520FF, vhtheme::modern() ? vhdeck::kRadPanel : kRadWindow);
    softFrame(w, kLine, vhtheme::modern() ? vhdeck::kRadPanel : kRadWindow);
    if (!vhtheme::modern()) R(w.x + kRadWindow, w.y + 1, w.w - 2 * kRadWindow, 2, kMint);  // accent line, kept clear of the corners
    launcherIcon(w.x + 36, w.y + 30, 24, kMint);
    T("Quick switch", w.x + 76, w.y + 24, 26, kText);
    T("The five catalogues and the research tools. They open in the content area, the menu stays around them.",
      w.x + 76, w.y + 64, 13.5f, kMuted);
    const Rect cb = hubCloseButton();
    closeBox(cb);
    hit(onHit, cb, closeKind, 0);
    for (size_t i = 0; i < tiles.size(); ++i) {
        const Rect r = hubTileRect(static_cast<int>(i));
        const HubTile& t = tiles[i];
        const bool on = static_cast<int>(i) == focus;
        cardBox(r, on);
        if (!vhtheme::modern()) R(r.x + kRadCard, r.y, r.w - 2 * kRadCard, 3, t.accent);
        const Rect b{r.x + 22, r.y + 26, 56, 56};
        softR(b, alpha(t.accent, 0x22), kRadCard);
        TC(t.badge, b.x + b.w / 2, b.y, b.h, 17, t.accent, 1);
        T(t.title, r.x + 96, r.y + 30, 20, kText);
        T(t.stat, r.x + 96, r.y + 60, 12.5f, t.accent);
        float y = r.y + 104;
        for (const auto& line : wrapText(t.desc, 44, 4)) {
            T(line, r.x + 22, y, 13, kSoft);
            y += 21;
        }
        T("OPEN  \xE2\x80\xBA", r.x + r.w - 22, r.y + r.h - 36, 12.5f, on ? kMint : kMuted, 2);
        if (on && !vhtheme::modern()) focusRing(r);
        hit(onHit, r, tileKind, static_cast<int>(i));
    }
    T("CLICK a tile  \xC2\xB7  NUM 4/6/8/2 move  \xC2\xB7  NUM 5 open  \xC2\xB7  ESC / NUM * close", w.x + 46,
      w.y + w.h - 46, 12.5f, kDimText);
}

// ---------------------------------------------------------------- workspace (catalogues and tools)
// Menu redesign (2026-12-19): a workspace lives in the content area under the page title and tabs (sidebar, header
// and footer stay); its tool bar holds the back button, the search field and the close button, the footer its keys.
constexpr Rect kWorkspace{kContentX, kPanelY - 8.f, kContentW, kPanelBottom - kPanelY + 8.f};
constexpr float kWsTitleH = 60.f, kWsFooterH = 0.f;
inline Rect workspaceBody() {
    return {kWorkspace.x, kWorkspace.y + kWsTitleH, kWorkspace.w, kWorkspace.h - kWsTitleH - kWsFooterH};
}
inline float workspaceTop() { return kWorkspace.y + (vhtheme::modern() ? 12.f : 8.f); }  // Modern: the panel starts as high as the column beside it
inline Rect workspaceSearch() { return {kWorkspace.x + kWorkspace.w - 576, workspaceTop(), 500, 44}; }
inline Rect workspaceClose() { return {kWorkspace.x + kWorkspace.w - 56, workspaceTop(), 44, 44}; }
inline Rect workspaceBack() { return {kWorkspace.x + 64, workspaceTop(), 44, 44}; }
inline Rect workspaceLauncher() { return {kWorkspace.x + 12, workspaceTop(), 44, 44}; }
struct WorkspaceKinds {
    int close = 0, search = 0, launcher = 0, backdrop = 0;
};
struct WorkspaceView {
    std::string title, subtitle;
    bool search = false, searchActive = false, caret = false;
    std::string searchText, searchHint;
    std::vector<std::pair<std::string, std::string>> hints;
};
inline void drawWorkspaceFrame(const WorkspaceView& v, const WorkspaceKinds& k, HitFn onHit) {
    const Rect w = kWorkspace;
    hit(onHit, w, k.backdrop, -1);  // clicks inside the workspace never reach the page under it
    if (vhtheme::modern()) vhdeck::panel({w.x, kPanelY, w.w, kPanelBottom - kPanelY});
    else {
        softR(w, kTop, kRadWindow);
        R(w.x, w.y + kWsTitleH, w.w, w.h - kWsTitleH, 0x0E1520FF);
        softFrame(w, kLine, kRadWindow);
    }
    hairline(w.x + 1, w.y + kWsTitleH - 1, w.w - 2, 1, kLine);
    const Rect lb = workspaceLauncher();
    if (vhtheme::modern()) vhdeck::box(lb, vhdeck::over(lb));
    else softR(lb, kCardAlt, kRadControl);
    launcherIcon(lb.x + 12, lb.y + 12, 20, kMint);
    hit(onHit, lb, k.launcher, 0);
    const Rect bb = workspaceBack();
    button(bb, "\xE2\x80\xB9", kQuiet, 22);
    hit(onHit, bb, k.close, 0);
    TC(upper(v.title), w.x + 124, workspaceTop(), 22, 15, kText);
    TC(cutTo(v.subtitle, 12, (v.search ? workspaceSearch() : workspaceClose()).x - w.x - 124 - 14), w.x + 124, workspaceTop() + 22, 22, 12, kMuted);
    if (v.search) {
        const Rect s = workspaceSearch();
        if (vhtheme::modern()) vhdeck::plate(s, vhdeck::kGlassAlt, v.searchActive || vhdeck::over(s) ? vhdeck::kGlow : vhdeck::kEdge, vhdeck::kRadField);
        else {
            softR(s, v.searchActive ? kSelected : kCard, kRadControl);
            softFrame(s, v.searchActive ? kMint : kLine, kRadControl);
        }
        if (v.searchText.empty() && !v.searchActive)
            TCin(v.searchHint, s.x + 18, s.y, s.h, 14, s.w - 28, kDimText, 0);
        else
            TC(typedText(v.searchText, 14, s.w - 32, v.searchActive && v.caret), s.x + 18, s.y, s.h, 14, kText);
        hit(onHit, s, k.search, 0);
    }
    const Rect cb = workspaceClose();
    closeBox(cb);
    hit(onHit, cb, k.close, 0);
}

// Category column of a catalog workspace: section headers (kind 0) and selectable entries, each with
// its own hit kind (model type, name filter, weapon category).
struct Category {
    std::string label, count;
    int kind = 0, arg = 0;  // kind 0: section header
    bool active = false;
};
constexpr float kCategoryW = 236.f, kCatalogInspectorW = 356.f;  // the detail panel = the context panel of a tab
inline Rect categoryColumn() {
    const Rect b = workspaceBody();
    return {b.x, b.y, kCategoryW, b.h};
}
inline void drawCategories(const std::vector<Category>& cats, HitFn onHit) {
    const Rect c = categoryColumn();
    if (!vhtheme::modern()) R(c, kSidebar);
    hairline(c.x + c.w - 1, c.y, 1, c.h, kLine);
    // Long lists (Clothing Library, 30+ categories) shrink the rows so every entry fits; short lists keep 46 px.
    int headers = 0, entries = 0;
    for (const auto& cat : cats) (cat.kind == 0 ? headers : entries)++;
    const float pitch = entries ? std::min(46.f, (c.h - 84.f - headers * 34.f) / entries) : 46.f;  // 58 px: refresh button
    const float rowH = pitch - 6.f, font = pitch < 30.f ? 10.5f : 12.5f;
    float y = c.y + 18;
    for (const auto& cat : cats) {
        if (cat.kind == 0) {
            kicker(cat.label, c.x + 22, y + 8);
            y += 34;
            continue;
        }
        const Rect r{c.x + 10, y, c.w - 20, rowH};
        const uint32_t lit = vhtheme::modern() ? kText : kInk;
        if (vhtheme::modern()) vhdeck::entry(r, cat.active, vhdeck::over(r));
        else if (cat.active) softR(r, kMint, kRadControl);
        const float end = r.x + r.w - (cat.count.empty() ? 10.f : 14.f + textW(cat.count, font - 0.5f) + 8.f);  // the row, or its number
        TCin(upper(cat.label), r.x + 18, r.y, r.h, font, end - r.x - 18, cat.active ? lit : kSoft, 0);
        if (!cat.count.empty()) TC(cat.count, r.x + r.w - 14, r.y, r.h, font - 0.5f, cat.active ? lit : kDimText, 2);
        hit(onHit, r, cat.kind, cat.arg);
        y += pitch;
    }
}
// Strip above the cards: class chips on the left, sort and count on the right.
constexpr float kCardStripH = 50.f;
inline Rect cardStrip() {
    const Rect b = workspaceBody();
    return {b.x + kCategoryW, b.y, b.w - kCategoryW - kCatalogInspectorW, kCardStripH};
}
inline Rect cardGrid() {
    const Rect b = workspaceBody();
    return {b.x + kCategoryW, b.y + kCardStripH, b.w - kCategoryW - kCatalogInspectorW, b.h - kCardStripH};
}
constexpr int kCardCols = 4, kCardRows = 4, kCardSlots = kCardCols * kCardRows;  // menu redesign: 16 cards, not 9
inline Rect cardRect(int slot) {
    const Rect g = cardGrid();
    const float gap = 12.f, w = (g.w - 2 * 16.f - (kCardCols - 1) * gap) / kCardCols,
                h = (g.h - 2 * 6.f - (kCardRows - 1) * gap) / kCardRows;
    return {g.x + 16 + (slot % kCardCols) * (w + gap), g.y + 6 + (slot / kCardCols) * (h + gap), w, h};
}
// 16:9 image slot at the top of a card (the menu draws the thumbnail into it).
inline Rect cardImageRect(const Rect& card) {
    const float h = std::min(150.f, card.h - 64.f), w = std::min(card.w - 16.f, h * 16.f / 9.f);
    return {card.x + (card.w - w) / 2, card.y + 8, w, h};
}
struct CardView {
    std::string badge, title, sub;
    uint32_t badgeColour = kMint;
    bool selected = false;
};
// Card background and text; the menu then draws the image into cardImageRect and the badge on top.
inline void drawCard(const Rect& r, const CardView& v) {
    cardBox(r, v.selected);
    if (v.selected && !vhtheme::modern()) {
        softFrame(r, kMint, kRadCard);
        softFrame({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, kMint, kRadCard - 1);
    }
    const Rect img = cardImageRect(r);
    T(cutTo(v.title, 15, r.w - 28), r.x + 14, img.y + img.h + 10, 15, v.selected ? kText : kSoft);
    T(cutTo(v.sub, 11.5f, r.w - 28), r.x + 14, img.y + img.h + 36, 11.5f, kMuted);
}
inline void drawCardBadge(const Rect& r, const CardView& v) {
    if (v.badge.empty()) return;
    const Rect img = cardImageRect(r);
    const float w = std::min(textW(v.badge, 10.5f, true) + 16, r.x + r.w - 8 - (img.x + 6));  // wider than the picture, but never than the card
    softR({img.x + 6, img.y + 6, w, 20}, v.badgeColour, kRadSmall);
    TCin(v.badge, img.x + 6 + w / 2, img.y + 6, 20, 10.5f, w - 16, kInk);
}
inline void drawEmptyCard(const Rect& r) { softR(r, 0x0E1723D8, kRadCard); }
// Image stand-in for entries without art (weapons): a large tag on a tinted field.
inline void drawImageStub(const Rect& r, const std::string& tag, uint32_t accent) {
    R(r, alpha(accent, 0x14));
    TC(tag, r.x + r.w / 2, r.y, r.h, 26, alpha(accent, 0xC0), 1);
}
// Image stand-in in the item's own colour (Clothing Library swatch, 0xRRGGBB), with a dark band for the tag.
inline void drawSwatchStub(const Rect& r, const std::string& tag, uint32_t rgb) {
    R(r, (rgb << 8) | 0xFFu);
    R(r.x, r.y + r.h - 30, r.w, 30, 0x000000A0);
    TC(tag, r.x + r.w / 2, r.y + r.h - 30, 30, 12, kText, 1);
}
inline Rect catalogInspector() {
    const Rect b = workspaceBody();
    return {b.x + b.w - kCatalogInspectorW, b.y, kCatalogInspectorW, b.h};
}
inline Rect catalogImageRect() {
    const Rect c = catalogInspector();
    return {c.x + 16, c.y + 16, c.w - 32, (c.w - 32) * 9.f / 16.f};
}
struct CatalogButton {
    std::string label;
    int style = kPrimary;
    int kind = 0, arg = 0;
    bool clickable = true;
};
struct CatalogInspectorView {
    std::string title, sub, note, description;
    uint32_t noteColour = kAmber;
    std::vector<std::pair<std::string, std::string>> facts;
    std::vector<std::pair<std::string, int>> bars;  // 0..100
    std::vector<CatalogButton> buttons;
};
inline Rect catalogButtonRect(int i) {
    const Rect c = catalogInspector();
    return {c.x + 16, c.y + c.h - 16 - (3 - i) * 54.f, c.w - 32, 46};
}
inline void drawCatalogInspector(const CatalogInspectorView& v, HitFn onHit) {
    const Rect c = catalogInspector();
    if (!vhtheme::modern()) R(c, kSidebar);
    hairline(c.x, c.y, 1, c.h, kLine);
    const Rect img = catalogImageRect();
    float y = img.y + img.h + 16;
    const size_t chars = static_cast<size_t>((c.w - 32) / (21 * 0.52f));
    for (const auto& line : wrapText(v.title, chars, 2)) {
        T(line, c.x + 16, y, 21, kText);
        y += 28;
    }
    T(v.sub, c.x + 16, y, 13, kMuted);
    y += 28;
    for (const auto& f : v.facts) {
        T(upper(f.first), c.x + 16, y, 11, kDimText);
        T(cutTo(f.second, 13, c.w - 130 - 16), c.x + 130, y - 1, 13, kSoft);
        y += 22;
    }
    for (const auto& b : v.bars) {
        T(b.first, c.x + 16, y, 13, kSoft);
        const float bx = c.x + 150, bw = c.w - 150 - 60;
        softR({bx, y + 6, bw, 6}, kTrack, 3);
        softR({bx, y + 6, bw * std::clamp(b.second, 0, 100) / 100.f, 6}, kMint, 3);
        T(std::to_string(b.second), c.x + c.w - 16, y, 13, kText, 2);
        y += 24;
    }
    if (!v.description.empty()) {
        y += 6;
        for (const auto& line : wrapText(v.description, 52, 4)) {
            T(line, c.x + 16, y, 12, kMuted);
            y += 18;
        }
    }
    const int n = static_cast<int>(std::min<size_t>(v.buttons.size(), 3));
    const float noteY = catalogButtonRect(3 - n).y - 46;
    if (!v.note.empty()) {
        float ny = std::max(y, noteY);
        for (const auto& line : wrapText(v.note, 54, 2)) {
            T(line, c.x + 16, ny, 12, v.noteColour);
            ny += 18;
        }
    }
    for (int i = 0; i < n; ++i) {
        const CatalogButton& b = v.buttons[static_cast<size_t>(i)];
        const Rect r = catalogButtonRect(3 - n + i);
        button(r, b.label, b.style, 14);
        if (b.clickable) hit(onHit, r, b.kind, b.arg);
    }
}

// ---------------------------------------------------------------- confirm dialog
constexpr Rect kConfirmCard{560, 370, 800, 320};
inline Rect confirmButton(int i, int count = 2) {  // 0 cancel, 1 confirm, 2 yes for the whole session (only with three)
    return {kConfirmCard.x + kConfirmCard.w - 32 - (count - i) * 196.f + 16, kConfirmCard.y + kConfirmCard.h - 32 - 50, 180, 50};
}
struct ConfirmView {
    std::string title, question, detail;
    std::string risk;  // non-empty: red warning lines between question and detail
    bool destructive = false;
    int focus = 0;  // 0 cancel, 1 confirm, 2 confirm for this session
    std::string stays;  // non-empty: what stays in the save; then there are three buttons
};
inline void drawConfirm(const ConfirmView& v, HitFn onHit, int kind) {
    hit(onHit, {0, 0, kRefW, kRefH}, kind, -1);
    R(0, 0, kRefW, kRefH, 0x030509C8);
    const Rect c = kConfirmCard;
    const uint32_t accent = v.destructive ? kRed : kAmber;
    softR(c, 0x111A26FF, vhtheme::modern() ? vhdeck::kRadPanel : kRadWindow);
    softFrame(c, alpha(accent, 0xA0), vhtheme::modern() ? vhdeck::kRadPanel : kRadWindow);
    if (!vhtheme::modern()) R(c.x + kRadWindow, c.y + 1, c.w - 2 * kRadWindow, 2, accent);
    kicker(!v.stays.empty()  ? "Save protection - this stays in your save"
           : !v.risk.empty()    ? "Warning - can change the rest of the game"
           : v.destructive ? "Confirm - changes cannot be undone from the menu"
                           : "Confirm action",
           c.x + 32, c.y + 26, accent);
    T(cutTo(v.title, 24, c.w - 64), c.x + 32, c.y + 50, 24, kText);
    float y = c.y + 96;
    // The card holds about 134 px of text above the buttons: with a risk text the question gets 2 lines,
    // the risk 2 and the detail 1.
    const bool risky = !v.risk.empty(), three = !v.stays.empty();
    if (three) {
        T(cutTo(v.stays, 14.5f, c.w - 64), c.x + 32, y, 14.5f, kText);
        y += 25;
    }
    for (const auto& line : wrapText(v.question, 86, risky || three ? 2 : 3)) {
        T(line, c.x + 32, y, 14.5f, kSoft);
        y += 23;
    }
    for (const auto& line : wrapText(v.risk, 92, three ? 1 : 2)) {
        T(line, c.x + 32, y + 4, 12.5f, kRed);
        y += 20;
    }
    for (const auto& line : wrapText(v.detail, 92, risky ? 1 : 2)) {
        T(line, c.x + 32, y + 4, 12.5f, kMuted);
        y += 20;
    }
    const char* labels[] = {"CANCEL", three ? "YES" : "CONFIRM", "YES, THIS SESSION"};
    const int count = three ? 3 : 2;
    for (int i = 0; i < count; ++i) {
        const Rect b = confirmButton(i, count);
        button(b, labels[i], i == 0 ? kQuiet : v.destructive ? kDanger : kPrimary, 14);
        if (v.focus == i) focusRing(b, kRadControl);
        hit(onHit, b, kind, i);
    }
    if (!three) TC("NUM 4/6 choose  \xC2\xB7  NUM 5 press  \xC2\xB7  ESC cancel", c.x + 32, confirmButton(0).y, 50, 12, kDimText);
}

}  // namespace vhui
