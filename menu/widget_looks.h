// Which looks a display can have, and the colours of the newest one, "Slate" (2026-12-26, the user's choice: an additional look, none goes).
// Slate is the look of the shop windows, the conversations and the pause page, for the displays: their colours (panel_skin.h: Slate itself
// while the menu's colours are Dark, the menu's own in Light and High contrast), a thin ground that lets the game through and a fine line.
//
// Seven displays keep the look they have, whatever "Skin for all widgets" says: weather, speedometer, status, wanted level, weapon, compass and
// minimap ("they should not really be adapted"). Slate is not offered for them, so their drawing never sees it.
// Modern (2026-12-31, number 7) is for all of them, and the look of new players and of whoever never chose one (widget_file.h).
// No game, no drawing: tests/widgetlooktest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "panel_skin.h"

namespace vhwlook {
// Every design there is, in one table: the row "Skin for all widgets", the screen "Arrange widgets", SETTINGS > Designs, the page of the setup
// assistant and its samples all read it. One more design is one more line here, its number in the list of game_state.inc, and its drawing there.
// Only what can be chosen stands here. A line may be added at the end only: the files keep the number.
struct Look {
    const char *key, *name, *text;  // KEY: in VINCO_Launch.ini
    int menu;                       // "One design for everything": the Menu skin that goes with it (0 Standard, 1 Slate), -1: the menu keeps its own
    uint32_t card, low;             // the ground at its top and at its foot, 0: none
    uint32_t rim, text1, text2;     // the line round it (0: none), the words and the quiet words
    uint32_t mark, mark2;           // bars, from here to there
    uint32_t chip;                  // the ground as a small mark, solid
    bool edge;                      // the words carry a dark edge: nothing lies behind them
};
inline constexpr Look kAll[] = {
    {"vinco", "VINC\xC3\x98", "Thin dark glass with a little mint. Until Modern came all displays started like this.", 0,
     0x080B1188, 0x080B1188, 0, 0xF2F5F8FF, 0xAEB6C2FF, 0x7CF0B4FF, 0x7CF0B4FF, 0x0E1118FF, false},
    {"gamedark", "Game dark", "Dark cards with cyan, like the game's own banner for the next turn.", -1,
     0x2B2838E0, 0x2B2838E0, 0, 0xF2F5F8FF, 0xAEB6C2FF, 0x35C4E8FF, 0x35C4E8FF, 0x2B2838FF, false},
    {"gamelight", "Game light", "Light cards with dark words, like the game's minimap and messages.", -1,
     0xEEEEF3B8, 0xEEEEF3B8, 0, 0x181B1EFF, 0x48505CFF, 0x0E7FA3FF, 0x0E7FA3FF, 0xEEEEF3FF, false},
    {"clear", "No background", "Only words and lines, with a dark edge. It hides the least of the game.", -1,
     0, 0, 0, 0xF2F5F8FF, 0xE8ECF1FF, 0x35C4E8FF, 0x35C4E8FF, 0x5F6B7AFF, true},
    {"glass", "Glass", "The same thin, see-through card behind every display.", -1,
     0x080B1188, 0x080B1188, 0, 0xF2F5F8FF, 0xAEB6C2FF, 0x7CF0B4FF, 0x7CF0B4FF, 0x3A444FFF, false},
    {"pulse", "Pulse", "Deep glass with a fine rim, pink to orange, and large narrow figures.", -1,
     0x221D3AC8, 0x090C16DC, 0xFFFFFF38, 0xF2F5F8FF, 0xAEB6C2FF, 0xFF3E9AFF, 0xFF9A4DFF, 0x241E3EFF, false},
    {"slate", "Slate", "The calm grey-green of the shop windows. Seven displays, among them the speedometer and the status, keep the look they have.", 1,
     0x1C22269E, 0x1C22269E, 0x768083A0, 0xE9EFEDFF, 0xC6CFCCFF, 0xA0D9CEFF, 0xA0D9CEFF, 0x2B3439FF, false},
    {"modern", "Modern", "Night blue with cyan, a fine rim, larger numbers and signs for the values. All displays start like this.", 0,
     0x0A131CA0, 0x0A131CA0, 0x2EE6DC8C, 0xF2F6FAFF, 0xC4D0DCFF, 0x2EE6DCFF, 0x2EE6DCFF, 0x0A131CFF, true},
};
constexpr int kSlate = 6, kModern = 7, kLooks = static_cast<int>(std::size(kAll));  // as the list of designs in game_state.inc
inline int lookNamed(const std::string& key) {  // -1: this version has none of that name
    for (int i = 0; i < kLooks; ++i)
        if (key == kAll[i].key) return i;
    return -1;
}
inline std::vector<std::string> lookNames() {
    std::vector<std::string> out;
    for (const Look& l : kAll) out.push_back(l.name);
    return out;
}
constexpr bool keepsItsLook(int widget) {  // numbers as in game_state.inc, kWidgetNames
    return widget == 0 || widget == 1 || widget == 5 || widget == 6 || widget == 7 || widget == 9 || widget == 17;
}
constexpr bool offered(int widget, int look) { return look >= 0 && look < kLooks && !(look == kSlate && keepsItsLook(widget)); }
constexpr int looksOf(int widget) {  // behind the last one of the list that can be chosen
    int n = kLooks;
    while (n > 0 && !offered(widget, n - 1)) --n;
    return n;
}
// Its place among those offered for this display, from 0: "Arrange widgets" shows them without a gap.
constexpr int slotOf(int widget, int look) {
    int slot = 0;
    for (int i = 0; i < look; ++i) slot += offered(widget, i);
    return slot;
}
// What a display has after "Skin for all widgets" gave ALL to everybody; HAD: before that.
constexpr int afterAll(int widget, int all, int had) { return offered(widget, all) ? all : had; }
constexpr int drawnAs(int widget, int look) { return offered(widget, look) ? look : 0; }   // whatever a file or a mod says

// The look all of them have, as the row "Skin for all widgets" says it; -1: they differ. Those that keep theirs do not count against Slate.
template <class Of> int lookOfAll(int widgets, Of&& of) {
    int all = -1;
    bool slate = true;
    for (int i = 0; i < widgets; ++i) slate = slate && (keepsItsLook(i) || of(i) == kSlate);
    if (slate) return kSlate;
    for (int i = 0; i < widgets; ++i) {
        if (all >= 0 && of(i) != all) return -1;
        all = of(i);
    }
    return all;
}

// ---- Slate ------------------------------------------------------------------------------------------------------------------------
struct Slate {
    vhpanel::Skin k;           // for a ground that lets the game through
    bool strong = false;       // High contrast
    uint32_t shadow = 0;       // round the words
};
template <class Colour> Slate slateOf(bool dark, Colour&& colour) {
    Slate s;
    const vhpanel::Skin full = vhpanel::panelSkin(dark, colour);
    s.strong = vhpanel::strong(full);
    s.k = vhpanel::seeThrough(full, s.strong ? 1.f : 0.25f);
    s.shadow = s.k.light ? 0xFFFFFF90u : 0x00000088u;
    return s;
}
// The ground: thin at night, denser by day (DAY 0 to 1), as Glass has it. Dark words need more of it at night, not less.
inline uint32_t groundOf(const Slate& s, float day) {
    const float is = s.strong ? vhpanel::kStrong : s.k.light ? 0.80f : 0.48f + 0.28f * std::clamp(day, 0.f, 1.f);
    return (s.k.ground & 0xFFFFFF00u) | static_cast<uint32_t>(std::lround(is * 255.f));
}
// The displays name their colours as the VINCO look has them. FALSE: a colour this look has no other for.
inline bool named(const Slate& s, uint32_t rgb, uint32_t* out) {
    switch (rgb) {
        case 0xF2F5F8: case 0xF4F7FA: case 0xE6EBF1: case 0xDDE4EC: return *out = s.k.text, true;
        case 0xC9D1DB: case 0xAEB6C2: case 0x8C95A3: return *out = s.k.text2, true;
        case 0x7CF0B4: return *out = s.k.accent, true;
        case 0xFFC45A: return *out = s.k.warn, true;
        case 0xFF6B6B: case 0xFF7A7A: case 0xFF5A5A: return *out = s.k.bad, true;
        case 0xFF8A4D: return *out = vhpanel::mixed(s.k.warn, s.k.bad, 0.5f), true;  // between the two
        case 0x6FB7FF: case 0x6FD8F0: return *out = s.k.light ? 0x1F5F94FFu : s.strong ? 0x7FC4FFFFu : 0xA5C8E4FFu, true;   // water, stamina, the others in the car
        case 0xB8BEE8: return *out = s.k.light ? 0x4A5296FFu : 0xC6CBEAFFu, true;    // the moon
        default: return false;
    }
}
// Lines and the empty part of a bar.
inline uint32_t trackOf(const Slate& s) { return (s.k.text & 0xFFFFFF00u) | (s.strong ? 0x70u : 0x38u); }

// ---- Modern -----------------------------------------------------------------------------------------------------------------------
// The same colours whatever the menu's are: its cards are night blue, by day and with a light menu too. High contrast has a dense ground.
namespace modern {
constexpr uint32_t kText = 0xF2F6FAFF, kQuiet = 0xC4D0DCFF, kAccent = 0x2EE6DCFF, kGood = 0x57E2A5FF, kWarn = 0xF2C56BFF, kBad = 0xFF7F8AFF, kInfo = 0x7FC4FFFF, kLine = 0x2B6A75FF,
                   kMoon = 0xB8C2F0FF, kTrack = 0xF2F6FA2E, kPlate = 0x0F3B44FF, kNight = 0x0A131CFF, kChase = 0xFF6F7BFF, kFood = 0xF0B06AFF;
inline uint32_t ground(float day, bool strong) { return (kNight & 0xFFFFFF00u) | (strong ? 0xF2u : 0x8Cu + static_cast<uint32_t>(std::lround(0x2C * std::clamp(day, 0.f, 1.f)))); }
// The displays name their colours as the VINCO look has them. What is not named here stays.
constexpr uint32_t named(uint32_t c) {
    uint32_t is = c;
    switch (c >> 8) {
        case 0xF2F5F8: case 0xF4F7FA: case 0xE6EBF1: case 0xDDE4EC: case 0xE8EDF3: is = kText; break;
        case 0xC9D1DB: case 0xAEB6C2: case 0x8C95A3: case 0x8E97A6: is = kQuiet; break;
        case 0x7CF0B4: is = kAccent; break;
        case 0xFFC45A: case 0xFFB347: case 0xF2C4A0: case 0xFF8A4D: is = kWarn; break;
        case 0xFF6B6B: case 0xFF7A7A: case 0xFF5A5A: is = kBad; break;
        case 0x6FB7FF: is = kInfo; break;
        case 0xC9A0FF: is = 0xB6A0FFFFu; break;
        case 0xB8BEE8: is = kMoon; break;
        default: break;
    }
    return (is & 0xFFFFFF00u) | (c & 0xFFu);
}
// A value's bar: its own colour, and what is low or very low in the colours of a warning.
constexpr uint32_t valueTone(float value, uint32_t usual) { return value < 0.10f ? kBad : value < 0.25f ? kWarn : usual >> 8 == 0xFFC45A ? kFood : named(usual); }
}  // namespace modern
}  // namespace vhwlook
