// The menu's keys (menu/keys_core.h): what each key does, the pad, the order in which the parts are asked, held directions, typing
// into a search field.
#include <initializer_list>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/input_layers.h"
#include "../menu/keys_core.h"
#include "support/check.h"

using namespace vhmenukeys;

namespace {

// Stands for the menu: a part takes the press when its name is in `takes`; everybody who was asked is noted.
struct Fake {
    std::set<std::string> takes;
    std::vector<std::string> asked;
    Pad pad;
    bool padDrives = false;
    std::map<int, int> pressed;  // Act -> presses
    std::map<int, bool> held;

    bool part(const char* name) {
        asked.push_back(name);
        return takes.count(name) != 0;
    }
    void heldButtons(const Press&) { asked.push_back("held buttons"); }
    bool keysOnPicture(const Press&) { return part("keys on a picture"); }
    bool rowKeyChosen(const Press&) { return part("key for a row"); }
    bool modKeyChosen(const Press&) { return part("key for a mod"); }
    bool secondKeyChosen(const Press&) { return part("second key"); }
    bool typedIntoRow(const Press&) { return part("name in a row"); }
    bool pausePage(const Press&) { return part("pause menu page"); }
    bool panels(const Press&) { return part("panels"); }
    bool screens(const Press&) { return part("screens"); }
    bool phone(const Press&) { return part("phone"); }
    bool toldToMods(const Press&) { return part("mods"); }
    bool rowKeys(const Press&) { return part("row keys"); }
    bool tracePattern(const Press&) { return part("trace pattern"); }
    bool nameDialog(const Press&) { return part("name of a model"); }
    bool question(const Press&) { return part("question"); }
    bool modLibrary(const Press&) { return part("mod library"); }
    bool vehicleStudio(const Press&) { return part("vehicle studio"); }
    bool wardrobe(const Press&) { return part("wardrobe"); }
    bool inspector(const Press&) { return part("inspector"); }
    bool search(const Press&) { return part("search"); }
    bool catalogueSearch(const Press&) { return part("search of a catalogue"); }
    bool menuKeys(const Press& p) {
        Act k = builtIn(p.code);
        if (k == actNone) k = pad.change(p.code, p.up, p.menuOpen, padDrives);
        if (k == actNone) return false;
        held[k] = !p.up;
        if (!p.up) ++pressed[k];
        return true;
    }
    std::string give(int code, bool open, bool up = false, bool opens = false) {
        Press p;
        p.code = p.ours = code, p.up = up, p.menuOpen = open, p.opens = opens || code == VK_F4;
        asked.clear();
        const char* who = vhmenukeys::give(*this, p);
        return who ? who : "";
    }
};

const std::vector<std::string> kOpen = {"keys on a picture", "key for a row", "key for a mod", "second key", "name in a row", "trace pattern", "name of a model", "question",
                                        "mod library", "vehicle studio", "wardrobe", "inspector", "search", "search of a catalogue"};
const std::vector<std::string> kClosed = {"pause menu page", "panels", "screens", "phone", "mods", "row keys"};

std::vector<std::string> with(const char* first, std::vector<std::string> rest) {
    rest.insert(rest.begin(), first);
    return rest;
}

// The menu's own keys with the real input step (input_layers.h), put together as menu.cpp does it: menuKeys, take, setMenuOpen.
// `rows` counts how often the page moved.
struct Moving final : vinco::layers::Hands {
    long pressed[actCount] = {};
    Directions directions;
    vinco::layers::InputStep step;
    uint64_t clock = 1000;
    bool open = false;
    int rows = 0;

    void key(Act k, bool down) {
        directions.change(k, !down);
        if (down) ++pressed[k];
    }
    void pass(int ms) {
        for (int t = 0; t < ms; t += 16) clock += 16, step.run(*this);
    }
    void tap(Act k) { key(k, true), pass(48), key(k, false), pass(48); }
    int moved(int ms) {
        const int before = rows;
        pass(ms);
        return rows - before;
    }
    bool take(Act k) {
        const bool was = pressed[k] > 0;
        pressed[k] = 0;
        return directions.ask(k, was, clock);
    }

    std::size_t keys() const override { return actCount; }
    int page() const override { return 0; }
    unsigned begun() const override { return 0; }
    long waiting(std::size_t k) const override { return k == actMenu ? 0 : pressed[k]; }
    void drop(std::size_t k, long n) override { pressed[k] -= n; }
    bool openPressed() override { return take(actMenu); }
    bool launcherPressed() override { return false; }
    bool searchPressed() override { return false; }
    bool backPressed() override { return take(actBack); }
    bool shown() const override { return open; }
    void show(bool on) override { open = on, directions.stop(); }
    void dropWheel() override {}
    bool inFront() const override { return true; }
    unsigned long long now() const override { return clock; }
    vinco::layers::Fields fields() const override { return 0; }
    void endTyping(vinco::layers::Fields) override {}
    bool arranging() const override { return false; }
    void arrange() override {}
    void keepPlaces() override {}
    vinco::layers::Open look() const override { return {}; }
    vinco::layers::Mouse mouse() override { return {}; }
    void click(float, float) override {}
    void drag(float) override {}
    void letGo() override {}
    void rightButton(bool) override {}
    void input(vinco::layers::Layer) override {
        for (Act k : {actUp, actDown, actLeft, actRight}) rows += take(k);
    }
    void launcher() override {}
    void search(vinco::layers::Search) override {}
    bool undo(vinco::layers::Back) override { return show(false), true; }
};

}  // namespace

int main() {
    // What each key does (menu specification 9.2).
    const std::map<int, Act> keys = {{VK_F4, actMenu}, {VK_NUMPAD8, actUp}, {VK_NUMPAD2, actDown}, {VK_NUMPAD4, actLeft}, {VK_NUMPAD6, actRight},
                                     {VK_NUMPAD5, actChoose}, {VK_NUMPAD0, actBack}, {VK_ESCAPE, actBack}, {VK_PRIOR, actGroupBefore}, {VK_NEXT, actGroupAfter},
                                     {VK_NUMPAD7, actPageBefore}, {VK_NUMPAD9, actPageAfter}, {VK_DECIMAL, actNextPart}, {VK_MULTIPLY, actLauncher},
                                     {VK_DIVIDE, actSearch}, {VK_ADD, actPin}, {VK_SUBTRACT, actRowKey}};
    bool same = true;
    std::set<int> used;
    for (int code = 0; code < 256; ++code) {
        const auto it = keys.find(code);
        same = same && builtIn(code) == (it == keys.end() ? actNone : it->second);
        used.insert(builtIn(code));
    }
    check("the built-in keys, and no others", same && std::size(kBuiltIn) == keys.size());
    check("every action has a key, and F4 stands for both that open the menu", used.size() == static_cast<size_t>(actCount) - 1);
    int first = 0;
    keepOneOpen(first, 'B');
    check("the first key may go while there is a second", first == 0);
    keepOneOpen(first, 0);
    check("nobody is locked out", first == VK_F4);

    // The order. Nobody takes: everybody is asked once, in this order, then the menu's own keys.
    Fake f;
    check("menu open, a letter: asked in order", f.give('X', true).empty() && f.asked == with("held buttons", kOpen));
    check("menu closed, a letter: asked in order", f.give('X', false).empty() && f.asked == with("held buttons", kClosed));
    check("menu open: an own key at last", f.give(VK_NUMPAD8, true) == "menu" && f.asked == with("held buttons", kOpen) && f.pressed[actUp] == 1 && f.held[actUp]);
    check("a release asks nobody", f.give(VK_NUMPAD8, true, true) == "menu" && f.asked == std::vector<std::string>{"held buttons"} && !f.held[actUp] &&
                                       f.pressed[actUp] == 1);
    check("the open key passes the closed menu", f.give(VK_F4, false) == "menu" && f.asked == std::vector<std::string>{"held buttons"} && f.pressed[actMenu] == 1);
    check("so does the second open key", f.give('B', false, false, true).empty() && f.asked == std::vector<std::string>{"held buttons"});
    check("but not the open one: a B can be typed", (f.takes = {"name in a row"}, f.give('B', true, false, true)) == "name in a row");
    for (const auto* order : {&kOpen, &kClosed}) {
        const bool open = order == &kOpen;
        for (size_t i = 0; i < order->size(); ++i) {
            f.takes = {(*order)[i]};
            std::vector<std::string> until = with("held buttons", {order->begin(), order->begin() + static_cast<std::ptrdiff_t>(i) + 1});
            const int before = f.pressed[actLeft];
            check("taken by: " + (*order)[i], f.give(VK_NUMPAD4, open) == (*order)[i] && f.asked == until && f.pressed[actLeft] == before);
        }
        for (size_t i = 0; i + 1 < order->size(); ++i) {
            f.takes = {(*order)[i], (*order)[i + 1]};
            check((*order)[i] + " before " + (*order)[i + 1], f.give('Q', open) == (*order)[i]);
        }
    }
    f.takes = {"key for a mod", "second key", "search", "search of a catalogue"};
    check("F4 closes the menu while something waits for a key", f.give(VK_F4, true) == "menu");
    f.takes = {"name in a row"};
    check("but a name being typed keeps it", f.give(VK_F4, true) == "name in a row");

    // The pad.
    Fake p;
    check("the pad is off at the start", p.give(VK_GAMEPAD_DPAD_UP, true).empty() && p.pressed.empty());
    p.padDrives = true;
    const std::map<int, Act> pad = {{VK_GAMEPAD_DPAD_UP, actUp}, {VK_GAMEPAD_DPAD_DOWN, actDown}, {VK_GAMEPAD_DPAD_LEFT, actLeft}, {VK_GAMEPAD_DPAD_RIGHT, actRight},
                                    {VK_GAMEPAD_A, actChoose}, {VK_GAMEPAD_B, actBack}, {VK_GAMEPAD_LEFT_SHOULDER, actPageBefore},
                                    {VK_GAMEPAD_RIGHT_SHOULDER, actPageAfter}, {VK_GAMEPAD_Y, actPin}};
    same = true;
    for (int code = VK_GAMEPAD_A; code <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; ++code) {
        const auto it = pad.find(code);
        const Act want = it == pad.end() ? actNone : it->second;
        Pad one;
        same = same && one.change(code, false, true, true) == want && one.change(code, true, true, true) == want;
        same = same && one.change(code, false, false, true) == actNone && one.change(code, true, false, true) == actNone;
    }
    check("the pad's buttons, only while the menu is open", same);
    p.give(VK_GAMEPAD_RIGHT_SHOULDER, false);
    check("right shoulder + left opens", p.give(VK_GAMEPAD_DPAD_LEFT, false) == "menu" && p.pressed[actMenu] == 1);
    p.give(VK_GAMEPAD_RIGHT_SHOULDER, true, true);  // the shoulder goes first
    check("the shoulder first: the open key is let go", p.give(VK_GAMEPAD_DPAD_LEFT, true, true) == "menu" && !p.held[actMenu] && !p.held[actLeft]);
    p.give(VK_GAMEPAD_RIGHT_SHOULDER, true);
    check("the same closes", p.give(VK_GAMEPAD_DPAD_LEFT, true) == "menu" && p.pressed[actMenu] == 2 && p.pressed[actLeft] == 0);
    p.give(VK_GAMEPAD_DPAD_LEFT, false, true), p.give(VK_GAMEPAD_RIGHT_SHOULDER, false, true);
    check("without the shoulder left is left", p.give(VK_GAMEPAD_DPAD_LEFT, true) == "menu" && p.pressed[actLeft] == 1 && p.held[actLeft]);
    p.give(VK_GAMEPAD_DPAD_LEFT, true, true);
    p.give(VK_GAMEPAD_DPAD_DOWN, true);
    check("held on the pad", p.held[actDown]);
    p.give(VK_GAMEPAD_DPAD_DOWN, false, true);
    check("let go after the menu has closed: nothing is held", !p.held[actDown]);
    p.give(VK_GAMEPAD_DPAD_RIGHT, true);
    p.padDrives = false;  // that press has switched the row off
    p.give(VK_GAMEPAD_DPAD_RIGHT, true, true);
    check("let go after the pad was switched off: nothing is held", !p.held[actRight] && p.give(VK_GAMEPAD_DPAD_RIGHT, true).empty());
    check("other keys are no buttons", Pad().change('A', false, true, true) == actNone && Pad().change(0, false, true, true) == actNone &&
                                           Pad().change(255, false, true, true) == actNone);

    // The pad in a question and in the phone, which keep its buttons from the game.
    same = true;
    for (int code = 1; code < 256; ++code) {
        const bool button = code >= VK_GAMEPAD_A && code <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT;
        const int want = code == VK_GAMEPAD_DPAD_UP ? VK_UP : code == VK_GAMEPAD_DPAD_DOWN ? VK_DOWN : code == VK_GAMEPAD_DPAD_LEFT ? VK_LEFT : code == VK_GAMEPAD_DPAD_RIGHT ? VK_RIGHT :
                         code == VK_GAMEPAD_A ? VK_RETURN : code == VK_GAMEPAD_B ? VK_ESCAPE : button ? 0 : code;
        same = same && padAsKey(code) == want && padAsKey(code, VK_BACK) == (code == VK_GAMEPAD_B ? VK_BACK : want);
    }
    check("D-pad, A and B are arrows, Enter and the key that goes back; a key stays a key", same);

    // The key that opened a window of a mod.
    OpeningKey o;
    using O = OpeningKey;
    o.opened('I');
    check("held down since it opened: nothing", o.press('I', true, true, false, false) == O::NOTHING);
    check("another key", o.press('K', false, true, false, false) == O::NOTHING);
    check("a text is typed: it is a letter", o.press('I', false, true, true, false) == O::NOTHING);
    check("it closes the window", o.press('I', false, true, false, false) == O::CLOSES);
    check("still held: the mod does not hear it, or the window opened anew", o.press('I', true, false, false, false) == O::HELD);
    check("pressed again with the window shut: the mod's", o.press('I', false, false, false, false) == O::NOTHING && o.press('I', true, false, false, false) == O::NOTHING);
    o.opened('E');
    check("a key that means something in the window keeps its meaning", o.press('E', false, true, false, true) == O::NOTHING);
    o.opened(VK_TAB);
    check("Tab closes all the same", o.press(VK_TAB, false, true, false, true) == O::CLOSES);
    o.opened(0);
    check("opened by no key: none closes it", o.press('I', false, true, false, false) == O::NOTHING && o.press(0, false, true, false, false) == O::NOTHING);

    // A held direction.
    Repeat r;
    const auto down = [&r] { r.change(false); };
    const auto up = [&r] { r.change(true); };
    down();
    check("a press counts at once", r.ask(true, 1000));
    check("then not for 350 ms", !r.ask(false, 1016) && !r.ask(false, 1349));
    check("then every 70 ms", r.ask(false, 1350) && !r.ask(false, 1419) && r.ask(false, 1420));
    up();
    check("until it is let go", !r.ask(false, 1490) && !r.ask(false, 5000));
    down(), up();
    check("a short press counts once", r.ask(true, 6000) && !r.ask(false, 6016) && !r.ask(false, 9000));
    down(), up(), down();
    check("two presses between two questions count once", r.ask(true, 10000) && !r.ask(false, 10001));
    up(), down();
    check("a new press starts the time anew", r.ask(true, 10300) && !r.ask(false, 10400) && r.ask(false, 10650));
    r.stop();
    check("stopped while it is held: nothing until the next press", !r.ask(false, 20000) && !r.ask(false, 30000) && (up(), down(), r.ask(true, 30001)));
    up(), down();  // nobody asked in between: the menu was closed
    check("let go and held again without a question: the old run is over", !r.ask(false, 40000) && !r.ask(false, 41000));
    Repeat before;
    before.change(false);
    check("held since before the menu opened: nothing", !before.ask(false, 100000));
    Directions four;
    four.change(actUp, false), four.change(actRight, false), four.change(actChoose, false);
    check("each direction runs for itself, other keys not at all",
          four.ask(actUp, true, 0) && four.ask(actChoose, true, 0) && four.ask(actUp, false, 350) && !four.ask(actRight, false, 350) && !four.ask(actChoose, false, 350));

    // The same in the menu, through the real input step.
    {
        Moving m;
        m.key(actDown, true);
        m.pass(200), m.tap(actMenu);
        check("held since before the first opening: the page stands still", m.open && m.moved(1000) == 0, std::to_string(m.rows));
        m.key(actDown, false), m.key(actDown, true);
        const int run = m.moved(1000);
        check("pressed in the menu: it runs", run >= 9 && run <= 11, std::to_string(run));
        m.tap(actMenu), m.key(actDown, false), m.pass(5000);  // let go in the game
        m.key(actDown, true), m.pass(2000), m.tap(actMenu);
        const int later = m.moved(1000);
        check("used in the menu, let go outside, held for the game: the page stands still", m.open && later == 0, std::to_string(later));
        m.key(actDown, false), m.key(actDown, true), m.pass(100);
        m.tap(actMenu), m.pass(2000), m.tap(actMenu);  // never let go
        const int through = m.moved(1000);
        check("held through closing and opening: the page stands still", m.open && through == 0, std::to_string(through));
        m.key(actDown, false), m.key(actDown, true);
        check("the next press works as always", m.moved(1000) == run);
    }

    // Typing into a search.
    std::string text;
    const auto type = [&](int code) { return searchTyped(text, code); };
    for (const int code : std::initializer_list<int>{'V', 'E', 'H', VK_OEM_PERIOD, 'R', '2', VK_SPACE, VK_SUBTRACT, VK_DECIMAL, VK_OEM_MINUS}) {
        const Typed t = type(code);
        if (!t.used || !t.changed || t.ends) check("typed", false, std::to_string(code));
    }
    check("letters, digits, blank, minus and point", text == "veh.r2 -.-", text);
    check("backspace", type(VK_BACK).changed && text == "veh.r2 -.");
    for (const int code : std::initializer_list<int>{VK_UP, VK_DOWN, VK_NUMPAD8, VK_NUMPAD5, VK_TAB, VK_SHIFT, VK_OEM_2, VK_F4})
        if (type(code).used) check("passes", false, std::to_string(code));
    check("other keys pass", text == "veh.r2 -.");
    Typed t = type(VK_RETURN);
    check("enter ends", t.used && t.ends && !t.changed && text == "veh.r2 -.");
    t = type(VK_ESCAPE);
    check("escape empties and ends", t.used && t.ends && t.changed && text.empty());
    t = type(VK_BACK);
    check("nothing to take off", t.used && !t.changed && !t.ends);
    check("escape on an empty text", !type(VK_ESCAPE).changed);
    // Letters beyond a to z, as the player's keyboard types them.
    const auto typeAs = [&](int code, const char* typed) { return searchTyped(text, code, typed); };
    check("a letter with dots, large and small", typeAs(VK_OEM_7, "\xC3\x84").changed && typeAs('R', "R").changed && typeAs(VK_OEM_7, "\xC3\xA4").changed && text == "\xC3\xA4r\xC3\xA4", text);
    check("backspace takes the whole letter", type(VK_BACK).changed && text == "\xC3\xA4r" && type(VK_BACK).changed && type(VK_BACK).changed && text.empty(), text);
    check("a letter of the third row of a key", typeAs('L', "\xC5\x82").changed && text == "\xC5\x82" && type(VK_ESCAPE).changed, text);
    check("a French keyboard: a letter on a digit, the digit with shift", typeAs('2', "\xC3\xA9").changed && typeAs('2', "2").changed && typeAs('6', "-").changed && text == "\xC3\xA9" "26" && type(VK_ESCAPE).changed, text);
    check("a Russian one: its letters where they are of use, else a to z",
          typeAs('F', "\xD0\x90").changed && searchTyped(text, 'F', latin("\xD0\x90")).changed && text == "\xD0\xB0" "f" && latin("\xC3\xA4") == "\xC3\xA4" && latin("a") == "a" && type(VK_ESCAPE).changed, text);
    check("signs are no letters", !typeAs(VK_OEM_5, "\xC2\xB0").used && !typeAs(VK_OEM_PLUS, "+").used && !typeAs(VK_OEM_6, "\xC3\x97").used && typeAs('E', "\xE2\x82\xAC").changed && text == "e", text);
    text.assign(kMostSearched - 1, 'a');
    t = typeAs(VK_OEM_7, "\xC3\xA4");
    check("no half letter at the end", t.used && !t.changed && text.size() == kMostSearched - 1);
    text.assign(kMostSearched, 'a');
    t = type('B');
    check("full: a letter is swallowed", t.used && !t.changed && text.size() == kMostSearched);
    check("full: the moving keys still pass", !type(VK_DOWN).used && !type(VK_NUMPAD2).used && !type(VK_RIGHT).used);
    check("full: backspace works", type(VK_BACK).changed && type('B').changed && text.back() == 'b');
    return vtest::finish("menukeytest");
}
