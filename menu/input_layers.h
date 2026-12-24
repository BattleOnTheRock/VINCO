// Who gets a press, a click, and what "back" takes away: the input step of the menu as layers. Only the order and the decisions are
// here: no game, no Windows, no drawing. menu.cpp does what is decided (struct MenuInput above handleInput), and
// tests/inputlayerstest.cpp plays every combination through it.
//
// One step a tick, on the script's thread:
//   1. the open key; a closed menu throws every press away, and nothing else happens
//   2. another window in front, still there half a second later: the menu closes
//   3. widgets being arranged: only the arranging gets input
//   4. the mouse. It goes before the keys: a click answers to the picture that was drawn last, a key may change it
//   5. launcher and search, where the menu's frame is on screen
//   6. the keys, to the one layer on top
//   7. "back", if that layer has left the press: one thing a press
// The layer changes in the middle of a step: the rest of the step is left out, and what was pressed or turned for the old layer never
// reaches the new one.
// Letters go past all this, from the keyboard into a field. There is one field at a time, the one begun last, and only as long as the
// layer is on top and the page is there on which it was begun: a field that nobody sees would take the letters, Esc and "back" unnoticed.
// When the menu closes, all of them end. One that a mod begins while the menu is closed waits for it to open.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

namespace vinco::layers {

// What is open now. Asked again after everything that may have changed it.
struct Open {
    bool nameDialog = false, confirm = false, miniBar = false, character = false, weapon = false, vehicle = false, launcher = false, workspace = false;
    bool miniPlays = false;        // the mini bar leaves the mouse to the game
    bool workspaceSearch = false;  // the open workspace has a search field of its own
    bool typing = false;           // a field takes the letters
    bool results = false;          // the header's search is on screen
    bool modLibrary = false;       // the page is the mod library
    bool deeper = false;           // the page is not the main page
};

// ---- Who has the keys -------------------------------------------------------------------------------------------------
enum class Layer { NameDialog, Confirm, MiniBar, Character, Weapon, Vehicle, Launcher, Workspace, Page };

struct LayerRule {
    Layer layer;
    bool Open::*open;  // null: always there
    bool ownBack;      // takes every "back" itself
    bool frame;        // the menu's frame is on screen with it: launcher, search and the right click work
};
// The topmost first, and in the order of the enum.
inline constexpr LayerRule kLayers[] = {
    {Layer::NameDialog, &Open::nameDialog, true, false},
    {Layer::Confirm, &Open::confirm, true, false},
    {Layer::MiniBar, &Open::miniBar, true, false},
    {Layer::Character, &Open::character, false, false},
    {Layer::Weapon, &Open::weapon, false, false},
    {Layer::Vehicle, &Open::vehicle, false, false},
    {Layer::Launcher, &Open::launcher, false, true},
    {Layer::Workspace, &Open::workspace, false, true},
    {Layer::Page, nullptr, false, true},
};
constexpr const LayerRule& topLayer(const Open& open) {
    for (const LayerRule& rule : kLayers)
        if (!rule.open || open.*rule.open) return rule;
    return kLayers[std::size(kLayers) - 1];
}

// ---- What "back" takes away -------------------------------------------------------------------------------------------
enum class Back { Typing, Character, Weapon, Vehicle, Launcher, Workspace, Results, ModLibrary, Page, Menu };

struct BackRule {
    Back step;
    bool Open::*open;  // null: always there
};
inline constexpr BackRule kBackSteps[] = {
    {Back::Typing, &Open::typing},         {Back::Character, &Open::character}, {Back::Weapon, &Open::weapon},
    {Back::Vehicle, &Open::vehicle},       {Back::Launcher, &Open::launcher},   {Back::Workspace, &Open::workspace},
    {Back::Results, &Open::results},       {Back::ModLibrary, &Open::modLibrary},
    {Back::Page, &Open::deeper},  // a sub-page to its tab, a tab to the main page
    {Back::Menu, nullptr},
};

// ---- Where the search command leads -----------------------------------------------------------------------------------
enum class Search { Nowhere, Workspace, ModLibrary, Header };

constexpr Search searchFor(const Open& open) {
    if (open.launcher || !topLayer(open).frame) return Search::Nowhere;
    if (open.workspace && open.workspaceSearch) return Search::Workspace;
    return open.modLibrary && !open.workspace && !open.results ? Search::ModLibrary : Search::Header;
}

// ---- Who takes the letters --------------------------------------------------------------------------------------------
using Fields = unsigned;  // a bit for each field of the menu; which is which only the menu knows

// Which of them have to end: `before` took the letters at the last look, `now` do. covered: another layer or another page is there since then.
constexpr Fields leftBehind(Fields before, Fields now, bool covered) {
    return (now & ~before) || covered ? now & before : 0;
}

// ---- What the step needs of the menu ----------------------------------------------------------------------------------
struct Mouse {
    bool down = false;   // the left button, also when it is kept from the game
    bool there = false;  // the pointer is over the menu
    float x = 0.f, y = 0.f;
};

class Hands {
public:
    // Presses, by number. The open key is not among them: it works everywhere, and no layer can use it up.
    static constexpr std::size_t kMost = 32;
    virtual std::size_t keys() const = 0;                 // at most kMost
    virtual long waiting(std::size_t key) const = 0;      // noted and not taken yet
    virtual void drop(std::size_t key, long presses) = 0;  // that many of them never were
    virtual void dropWheel() = 0;                         // what the wheel was turned and nobody has asked for
    // Pressed since the last question.
    virtual bool openPressed() = 0;
    virtual bool launcherPressed() = 0;
    virtual bool searchPressed() = 0;
    virtual bool backPressed() = 0;

    virtual bool shown() const = 0;  // the menu is open
    virtual void show(bool on) = 0;
    virtual bool inFront() const = 0;            // the game's window has the keyboard
    virtual unsigned long long now() const = 0;  // milliseconds of a clock that never goes back
    virtual bool arranging() const = 0;
    virtual void arrange() = 0;       // one step of it
    virtual void keepPlaces() = 0;    // arranging ends, the widgets stay where they are now
    virtual Open look() const = 0;
    virtual Fields fields() const = 0;            // those that take the letters now
    virtual void endTyping(Fields which) = 0;
    virtual int page() const = 0;          // the one on screen
    virtual unsigned begun() const = 0;    // counts the names begun: another one may stand in the same field, on another page

    virtual Mouse mouse() = 0;
    virtual void click(float x, float y) = 0;
    virtual void drag(float y) = 0;         // the button is still down: the scroll bar in hand follows
    virtual void letGo() = 0;               // no scroll bar is in hand any more
    virtual void rightButton(bool acts) = 0;  // every step, so that a button held since before is no new press

    virtual void input(Layer layer) = 0;  // the layer's own keys
    virtual void launcher() = 0;          // opens or closes it
    virtual void search(Search where) = 0;
    virtual bool undo(Back step) = 0;  // false: there was nothing to take away, the next step gets the press

protected:
    ~Hands() = default;
};

// ---- The step ---------------------------------------------------------------------------------------------------------
class InputStep {
public:
    static constexpr unsigned long long kAway = 500;  // ms

    void run(Hands& menu) {
        if (menu.openPressed()) {
            if (menu.shown()) close(menu);
            else menu.show(true);
        }
        if (!menu.shown()) return rest(menu);
        const bool first = !shown_;  // whoever opened it
        shown_ = true;
        if (first) forget(menu), menu.dropWheel();
        if (away(menu)) {
            close(menu);
            return rest(menu);
        }
        oneField(menu);  // a mod may have opened a field or a window since the last step
        if (menu.arranging()) {
            button_ = menu.mouse().down;
            menu.rightButton(false);
            menu.arrange();
            menu.dropWheel();
            return forget(menu);  // the Enter that ended it would start it again
        }
        const LayerRule& turn = topLayer(menu.look());
        if (turn.layer != had_) forgetLeft(menu), menu.dropWheel();  // the layer closed or a new one came up since the last step
        had_ = turn.layer;
        play(menu, turn, first);
        if (!menu.shown()) return rest(menu);
        oneField(menu);
        if (menu.arranging()) return forget(menu);
        for (std::size_t key = 0; key < menu.keys(); ++key) left_[key] = menu.waiting(key);
    }

private:
    static bool still(const Hands& menu, const LayerRule& turn) {
        return menu.shown() && !menu.arranging() && topLayer(menu.look()).layer == turn.layer;
    }
    void play(Hands& menu, const LayerRule& turn, bool first) {
        const Mouse mouse = menu.mouse();
        const bool pressed = mouse.down && !button_ && !first;  // held since before the menu opened: no click
        button_ = mouse.down;
        const bool free = !menu.look().miniPlays, clicks = pressed && free && mouse.there;
        if (!mouse.down || !free) menu.letGo();
        else if (clicks) menu.click(mouse.x, mouse.y);
        else if (mouse.there) menu.drag(mouse.y);
        menu.rightButton(turn.frame && !clicks && !first);  // not with a click: the page may be another one than the picture shows
        if (!still(menu, turn)) return;
        if (turn.frame) {
            if (menu.launcherPressed()) menu.launcher();
            if (menu.searchPressed())
                if (const Search where = searchFor(menu.look()); where != Search::Nowhere) menu.search(where);
            if (!still(menu, turn)) return;
        }
        menu.input(turn.layer);
        // Only now: a layer may use the key itself, and one that waits how long it is held gives the press back.
        if (turn.ownBack || !still(menu, turn) || !menu.backPressed()) return;
        const Open open = menu.look();
        for (const BackRule& rule : kBackSteps)
            if ((!rule.open || open.*rule.open) && menu.undo(rule.step)) return;
    }
    // Another window is in front, and was half a second ago: a compositor that takes the focus for a moment while the pointer changes
    // hands does not close the menu (issue #5). Two looks are enough, however far they are apart.
    bool away(Hands& menu) {
        if (menu.inFront()) return away_ = false;
        const unsigned long long now = menu.now();
        if (!away_) away_ = true, awaySince_ = now;
        return now - awaySince_ >= kAway;
    }
    void oneField(Hands& menu) {
        const Layer top = topLayer(menu.look()).layer;
        const Fields now = menu.fields();
        const bool covered = top != fieldsOn_ || (menu.page() != page_ && menu.begun() == begun_);
        if (const Fields out = menu.arranging() ? now : leftBehind(fields_, now, covered)) menu.endTyping(out);
        fields_ = menu.fields(), fieldsOn_ = top, page_ = menu.page(), begun_ = menu.begun();
    }
    static void close(Hands& menu) {
        if (menu.arranging()) menu.keepPlaces();
        menu.endTyping(menu.fields());
        menu.show(false);
    }
    // The menu is closed: keys used in the game do nothing later. The wheel is left alone, the pause page and the phone may have it now.
    void rest(Hands& menu) {
        forget(menu);
        shown_ = away_ = false;
        fields_ = 0;
    }
    void forget(Hands& menu) {
        for (std::size_t key = 0; key < menu.keys(); ++key)
            if (const long n = menu.waiting(key)) menu.drop(key, n);
        left_ = {};
    }
    // Only the presses that had their turn: what came since then is for the layer that is on top now.
    void forgetLeft(Hands& menu) {
        for (std::size_t key = 0; key < menu.keys(); ++key) {
            const long old = std::min(left_[key], menu.waiting(key));  // somebody may have thrown them away in between
            if (old > 0) menu.drop(key, old);
        }
        left_ = {};
    }

    bool shown_ = false, button_ = false;
    bool away_ = false;  // another window was in front at the last look, since:
    unsigned long long awaySince_ = 0;
    Fields fields_ = 0;  // those that took letters at the last look, and what was on top then
    Layer fieldsOn_ = Layer::Page;
    int page_ = -1;
    unsigned begun_ = 0;
    Layer had_ = Layer::Page;
    std::array<long, Hands::kMost> left_{};  // presses the last layer did not take
};

}  // namespace vinco::layers
