// The menu's keys as pure logic: what each key and pad button does, who gets a press first, how often a held direction counts,
// typing into a search field. No game and no window, so tests/menukeytest.cpp tries every step.
#pragma once
#include <windows.h>  // only the numbers of the keys

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "text_core.h"

namespace vhmenukeys {

// ---- What a key does --------------------------------------------------------------------------------------------------
namespace names {  // pulled into the menu as they are
// Files name the actions by their words on the Menu Keys page, never by these numbers, so the order is free.
enum Act {
    actNone,
    actUp, actDown, actLeft, actRight,  // the cursor; left and right also change a value. These four count again while held
    actChoose, actNextPart,             // do what the row says; go on to the next control inside of it
    actPin, actRowKey,                  // the row under the cursor: onto the first page, a key of its own
    actPageBefore, actPageAfter, actGroupBefore, actGroupAfter,
    actSearch, actLauncher,             // the two windows over the menu
    actBack, actMenu,                   // one step out; the whole menu open or closed
    actCount
};
}  // namespace names
using namespace names;

constexpr bool isDirection(Act k) { return k >= actUp && k <= actRight; }

// The keys nobody can take away; the player's own second keys come after them. kMenuKeys (Menu Keys page) names the same ones.
struct BuiltIn { int code; Act does; };
constexpr BuiltIn kBuiltIn[] = {
    {VK_F4, actMenu},
    {VK_NUMPAD8, actUp}, {VK_NUMPAD2, actDown}, {VK_NUMPAD4, actLeft}, {VK_NUMPAD6, actRight},
    {VK_NUMPAD5, actChoose}, {VK_NUMPAD0, actBack}, {VK_ESCAPE, actBack},
    {VK_PRIOR, actGroupBefore}, {VK_NEXT, actGroupAfter},
    {VK_NUMPAD7, actPageBefore}, {VK_NUMPAD9, actPageAfter},
    {VK_DECIMAL, actNextPart},
    {VK_MULTIPLY, actLauncher}, {VK_DIVIDE, actSearch},
    {VK_ADD, actPin}, {VK_SUBTRACT, actRowKey},
};
// The buttons of the game pad while the menu is open. Every other button means nothing.
constexpr BuiltIn kPadButtons[] = {
    {VK_GAMEPAD_DPAD_UP, actUp}, {VK_GAMEPAD_DPAD_DOWN, actDown}, {VK_GAMEPAD_DPAD_LEFT, actLeft}, {VK_GAMEPAD_DPAD_RIGHT, actRight},
    {VK_GAMEPAD_A, actChoose}, {VK_GAMEPAD_B, actBack}, {VK_GAMEPAD_Y, actPin},
    {VK_GAMEPAD_LEFT_SHOULDER, actPageBefore}, {VK_GAMEPAD_RIGHT_SHOULDER, actPageAfter},
};
template <std::size_t N>
constexpr Act lookUp(const BuiltIn (&table)[N], int code) {
    for (const BuiltIn& b : table)
        if (b.code == code) return b.does;
    return actNone;
}
constexpr Act builtIn(int code) { return lookUp(kBuiltIn, code); }

// ---- The game pad -----------------------------------------------------------------------------------------------------
// Right shoulder + D-pad left opens and closes the menu; everything else is the menu's only while it is open. A button that was
// taken gives its key back when it is let go, whatever has happened in between: menu closed, row switched off, shoulder let go first.
// Without that a direction would count as held for ever, and the cursor would run by itself at the next opening.
class Pad {
public:
    // `drives`: the player lets the pad drive the menu. actNone: not ours.
    Act change(int button, bool up, bool menuOpen, bool drives) {
        if (button < VK_GAMEPAD_A || button > VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT) return actNone;
        if (button == VK_GAMEPAD_RIGHT_SHOULDER) shoulder_ = !up;
        Act& given = given_[button - VK_GAMEPAD_A];
        if (up) {
            const Act back = given;
            given = actNone;
            return back;
        }
        if (!drives) return actNone;
        return given = shoulder_ && button == VK_GAMEPAD_DPAD_LEFT ? actMenu : menuOpen ? lookUp(kPadButtons, button) : actNone;
    }

private:
    bool shoulder_ = false;
    Act given_[VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT - VK_GAMEPAD_A + 1] = {};
};

// ---- Who gets a key ---------------------------------------------------------------------------------------------------
struct Press {
    int code = 0;           // as Windows names it
    int ours = 0;           // the same, but the number pad keeps its own names without NumLock
    unsigned char scan = 0;
    bool again = false;     // it was down already
    bool up = false;        // it is let go
    bool menuOpen = false;
    bool opens = false;     // F4 or the second key that opens the menu
};

// `Menu` has one function for each part that can take a key: bool part(const Press&), true = used up, nobody else gets it.
// Faults made this order: a text being typed comes before every shortcut, the open key passes everything that asks while the menu
// is closed, and F4 passes whatever waits for "any key", so that the menu can always be closed.
template <class Menu>
struct Step {
    const char* name;
    enum When : uint8_t { open, closed } when;  // closed: and it is not the key that opens the menu
    bool f4Passes;
    bool (Menu::*takes)(const Press&);
};
template <class Menu>
struct Order {
    using S = Step<Menu>;
    static constexpr S kSteps[] = {
        {"key for a row", S::open, false, &Menu::rowKeyChosen},
        {"key for a mod", S::open, true, &Menu::modKeyChosen},
        {"second key", S::open, true, &Menu::secondKeyChosen},
        {"name in a row", S::open, false, &Menu::typedIntoRow},
        {"pause menu page", S::closed, false, &Menu::pausePage},
        {"panels", S::closed, false, &Menu::panels},
        {"phone", S::closed, false, &Menu::phone},
        {"mods", S::closed, false, &Menu::toldToMods},      // these two only listen
        {"row keys", S::closed, false, &Menu::rowKeys},
        {"trace pattern", S::open, false, &Menu::tracePattern},
        {"name of a model", S::open, false, &Menu::nameDialog},
        {"question", S::open, false, &Menu::question},
        {"mod library", S::open, false, &Menu::modLibrary},
        {"vehicle studio", S::open, false, &Menu::vehicleStudio},
        {"wardrobe", S::open, false, &Menu::wardrobe},
        {"inspector", S::open, false, &Menu::inspector},
        {"search", S::open, true, &Menu::search},
        {"search of a catalogue", S::open, true, &Menu::catalogueSearch},
    };
};

// One change of a key: everybody who listens hears it, the first one who wants a press gets it, the rest goes to the menu's own
// keys. The answer is the name of who took it, null when nobody did. A release only ends what a press began.
template <class Menu>
const char* give(Menu& menu, const Press& p) {
    menu.heldButtons(p);
    if (!p.up)
        for (const auto& step : Order<Menu>::kSteps) {
            if (p.menuOpen != (step.when == Step<Menu>::open) || (!p.menuOpen && p.opens)) continue;
            if (step.f4Passes && p.code == VK_F4) continue;
            if ((menu.*step.takes)(p)) return step.name;
        }
    return menu.menuKeys(p) ? "menu" : nullptr;
}

// ---- A held direction counts again ------------------------------------------------------------------------------------
// A run begins with a press that the menu took and ends with the release. The release is heard when it happens, not at the next
// question: nobody asks while the menu is closed, and a key held for the game would go on with the old run at the next opening.
class Repeat {
public:
    static constexpr uint64_t kFirst = 350, kNext = 70;  // ms
    void change(bool up) {  // the key went down or up, whoever the press belongs to
        down_ = !up;
        runs_ = false;
    }
    void stop() { runs_ = false; }  // still held, but it counts no more
    // pressed: at least once since the last question. Held without a press seen here counts for nothing.
    bool ask(bool pressed, uint64_t now) {
        if (pressed) {
            runs_ = down_;
            next_ = now + kFirst;
            return true;
        }
        if (!runs_ || now < next_) return false;
        next_ = now + kNext;
        return true;
    }

private:
    bool down_ = false, runs_ = false;
    uint64_t next_ = 0;
};
// The four of them.
class Directions {
public:
    void change(Act k, bool up) {
        if (isDirection(k)) of_[k - actUp].change(up);
    }
    void stop() {
        for (Repeat& r : of_) r.stop();
    }
    bool ask(Act k, bool pressed, uint64_t now) { return isDirection(k) ? of_[k - actUp].ask(pressed, now) : pressed; }

private:
    Repeat of_[actRight - actUp + 1];
};

// ---- Typing into a search field ---------------------------------------------------------------------------------------
constexpr std::size_t kMostSearched = 48;
struct Typed {
    bool used = false;     // the key is ours
    bool changed = false;  // the text is another one now
    bool ends = false;     // typing is over
};
// A letter beyond a to z ("ä", "é", "ł"), small, where the player's keyboard types one with this press; else "". typed: what the press types there.
// A French keyboard has é, è, ç and à on its digits, and the digits with shift: there it goes by what the press types.
inline std::string typedLetter(std::string_view typed) {
    if (typed.size() != 2) return {};
    const unsigned first = static_cast<unsigned char>(typed[0]);
    if (first < 0xC3 || first > 0xD4 || typed == "\xC3\x97" || typed == "\xC3\xB7") return {};  // signs such as the degree and the pound stand before them
    return textcore::lowerLetters(typed);
}
// The same for a field that only looks into Latin texts, such as the names of the rows: with a Russian keyboard the keys A to Z go on typing a to z there.
inline std::string_view latin(std::string_view typed) { return typed.empty() || static_cast<unsigned char>(typed[0]) <= 0xC9 ? typed : std::string_view(); }
// Small letters, digits, blank, - and . (feature ids: vehicle.repair). Backspace takes one off, Enter ends, Esc empties and ends.
// Keys that type nothing pass, so that one can move through the results while typing. typed: for typedLetter.
inline Typed searchTyped(std::string& text, int code, std::string_view typed = {}) {
    const bool had = !text.empty();
    if (code == VK_RETURN) return {true, false, true};
    if (code == VK_ESCAPE) return text.clear(), Typed{true, had, true};
    if (code == VK_BACK) {
        textcore::dropLastLetter(text);
        return {true, had, false};
    }
    if (const std::string letter = typedLetter(typed); !letter.empty()) {
        const bool room = text.size() + letter.size() <= kMostSearched;
        if (room) text += letter;
        return {true, room, false};
    }
    char c = 0;
    if (code >= 'A' && code <= 'Z') c = static_cast<char>(code - 'A' + 'a');
    else if (code >= '0' && code <= '9') c = static_cast<char>(code);
    else if (code == VK_SPACE) c = ' ';
    else if (code == VK_OEM_MINUS || code == VK_SUBTRACT) c = '-';
    else if (code == VK_OEM_PERIOD || code == VK_DECIMAL) c = '.';
    if (!c) return {};
    if (text.size() >= kMostSearched) return {true, false, false};
    text += c;
    return {true, true, false};
}

}  // namespace vhmenukeys
