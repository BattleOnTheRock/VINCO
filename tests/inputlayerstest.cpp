// Plays the input step of the menu (menu/input_layers.h) with a made-up menu: every layer alone, every combination of them, "back"
// from each depth, presses while the menu is closed, loss of the focus, arranging, the mouse, the wheel, which field takes the letters,
// presses that nobody takes.
// What it cannot see: what the real layers do with a key. That is the page renderer's part, and the game's.
#include "../menu/input_layers.h"
#include "support/check.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using namespace vinco::layers;

namespace {

enum Act { actNone, actMenu, actDown, actChoose, actBack, actLauncher, actSearch, actPin, actCount };
const char* const kKeyNames[] = {"none", "open", "down", "select", "back", "launcher", "search", "pin"};
// Written down once more, from the specification and not from the table under test.
const char* const kLayerNames[] = {"name", "confirm", "mini", "character", "weapon", "vehicle", "launcher", "workspace", "page"};
const char* const kBackNames[] = {"typing", "character", "weapon", "vehicle", "launcher", "workspace", "results", "library", "page", "menu"};

// The made-up menu. Every call that changes something leaves a word in `said`.
struct Made final : Hands {
    Open open;
    bool isShown = true, front = true, widgets = false;
    unsigned long long clock = 0;
    int wheel = 0;       // turned and not asked for yet
    Fields letters = 0;  // the fields that take them now
    int depth = 1;       // pages on the way back: 1 the main page, 2 a tab, 3 a sub-page
    int librarySteps = 0;  // what the mod library can still take back
    long pressed[actCount] = {};
    Mouse pointer;
    std::vector<std::string> said;
    std::function<void(Layer)> onInput;             // what the layer does with its turn
    std::function<void()> onClick, onArrange;
    std::function<void(Search)> onSearch;
    mutable int frontAsked = 0;
    int rightActs = 0, rightOnly = 0;

    std::size_t keys() const override { return actCount; }
    long waiting(std::size_t key) const override { return key == actMenu ? 0 : pressed[key]; }
    void drop(std::size_t key, long presses) override {
        pressed[key] -= presses;
        if (pressed[key] < 0) say("below nought");
    }
    void dropWheel() override { wheel = 0; }
    bool take(Act key) {
        const bool was = pressed[key] != 0;
        pressed[key] = 0;
        return was;
    }
    bool openPressed() override { return take(actMenu); }
    bool launcherPressed() override { return take(actLauncher); }
    bool searchPressed() override { return take(actSearch); }
    bool backPressed() override { return take(actBack); }
    bool shown() const override { return isShown; }
    void show(bool on) override {
        say(on ? "open" : "close");
        isShown = on;
        if (!on) open.nameDialog = open.confirm = open.launcher = false;
    }
    bool inFront() const override { return ++frontAsked, front; }
    unsigned long long now() const override { return clock; }
    bool arranging() const override { return widgets; }
    void arrange() override {
        say("arrange");
        if (onArrange) onArrange();
    }
    void keepPlaces() override { say("places kept"), widgets = false; }
    Open look() const override {
        Open now = open;
        now.deeper = depth > 1;
        now.typing = letters != 0;
        return now;
    }
    Fields fields() const override { return letters; }
    void endTyping(Fields which) override { letters &= ~which; }
    int page() const override { return depth; }
    unsigned names = 0;  // begun
    unsigned begun() const override { return names; }
    Mouse mouse() override { return pointer; }
    void click(float x, float y) override {
        say("click " + std::to_string(static_cast<int>(x)) + "," + std::to_string(static_cast<int>(y)));
        if (onClick) onClick();
    }
    void drag(float y) override { say("drag " + std::to_string(static_cast<int>(y))); }
    void letGo() override { ++gone; }
    void rightButton(bool acts) override { ++(acts ? rightActs : rightOnly); }
    void input(Layer layer) override {
        say(std::string("keys to ") + kLayerNames[static_cast<int>(layer)]);
        if (onInput) onInput(layer);
    }
    void launcher() override { say("launcher"), open.launcher = !open.launcher; }
    void search(Search where) override {
        say(where == Search::Workspace ? "search in the workspace" : where == Search::ModLibrary ? "search in the library" : where == Search::Header ? "search in the header" : "search nowhere");
        if (onSearch) onSearch(where);
    }
    bool undo(Back step) override {
        const int i = static_cast<int>(step);
        if (step == Back::ModLibrary && librarySteps == 0) return false;
        say(std::string("back: ") + kBackNames[i]);
        switch (step) {
            case Back::Typing: letters = 0; break;
            case Back::Character: open.character = false; break;
            case Back::Weapon: open.weapon = false; break;
            case Back::Vehicle: open.vehicle = false; break;
            case Back::Launcher: open.launcher = false; break;
            case Back::Workspace: open.workspace = false; break;
            case Back::Results: open.results = false; break;
            case Back::ModLibrary: --librarySteps; break;
            case Back::Page: --depth, open.modLibrary = false; break;
            case Back::Menu: show(false); break;
        }
        return true;
    }

    int gone = 0;
    void say(const std::string& word) { said.push_back(word); }
    bool saidIt(const std::string& word) const { return std::find(said.begin(), said.end(), word) != said.end(); }
    std::string all() const {
        std::string text;
        for (const std::string& word : said) text += (text.empty() ? "" : "; ") + word;
        return text;
    }
};

// One menu that is open and has had its first turn, so that the next one is an ordinary one.
struct Play {
    Made menu;
    InputStep step;
    explicit Play(const Open& open = {}, int depth = 1) {
        menu.open = open, menu.depth = depth;
        turn();
    }
    std::string turn() {
        menu.said.clear();
        step.run(menu);
        return menu.all();
    }
    std::string press(Act key) {
        ++menu.pressed[key];
        return turn();
    }
};

bool Open::*const kParts[] = {&Open::nameDialog, &Open::confirm, &Open::miniBar, &Open::character, &Open::weapon, &Open::vehicle, &Open::launcher, &Open::workspace};
constexpr int kPartCount = 8, kPage = 8;
Open with(unsigned parts) {
    Open open;
    for (int i = 0; i < kPartCount; ++i) open.*kParts[i] = (parts >> i & 1) != 0;
    return open;
}
int lowest(unsigned parts) {  // the topmost part: the parts are numbered from the top
    for (int i = 0; i < kPartCount; ++i) if (parts >> i & 1) return i;
    return kPage;
}
std::string keysTo(int layer) { return std::string("keys to ") + kLayerNames[layer]; }

void tables() {
    bool order = std::size(kLayers) == std::size(kLayerNames), steps = std::size(kBackSteps) == std::size(kBackNames);
    for (std::size_t i = 0; order && i < std::size(kLayers); ++i) order = static_cast<std::size_t>(kLayers[i].layer) == i;
    for (std::size_t i = 0; steps && i < std::size(kBackSteps); ++i) steps = static_cast<std::size_t>(kBackSteps[i].step) == i;
    check("every layer stands once in the table, in the order of the enum", order);
    check("every back step stands once in the table, in the order of the enum", steps);
    check("the page is always there, and so is the last back step", !kLayers[kPage].open && !kBackSteps[std::size(kBackSteps) - 1].open);
}

void layers() {
    {
        Play page;
        check("nothing open: the page has the keys", page.turn() == "keys to page", page.menu.all());
    }
    for (int i = 0; i < kPartCount; ++i) {
        Play play(with(1u << i));
        check(std::string("alone: ") + kLayerNames[i], play.turn() == keysTo(i), play.menu.all());
    }
    for (int a = 0; a < kPartCount; ++a)
        for (int b = a + 1; b < kPartCount; ++b) {
            Play play(with(1u << a | 1u << b));
            check(std::string("over each other: ") + kLayerNames[a] + ", " + kLayerNames[b], play.turn() == keysTo(a), play.menu.all());
        }
    std::string wrong;
    for (unsigned parts = 0; parts < 1u << kPartCount; ++parts) {
        Play play(with(parts));
        if (play.turn() != keysTo(lowest(parts))) wrong += std::to_string(parts) + " ";
    }
    check("all 256 combinations: exactly the topmost has them", wrong.empty(), wrong);
}

void commands() {
    std::string launcherWrong, searchWrong;
    for (unsigned parts = 0; parts < 1u << kPartCount; ++parts) {
        const int top = lowest(parts);
        Play a(with(parts));
        if (a.press(actLauncher) != (top >= 6 ? "launcher" : keysTo(top))) launcherWrong += std::to_string(parts) + " ";
        Play b(with(parts));
        const bool searches = b.press(actSearch).find("search in") == 0;
        if (searches != (top > 6)) searchWrong += std::to_string(parts) + " ";
    }
    check("the launcher command works in launcher, workspace and page, and nowhere else; the turn ends with it", launcherWrong.empty(), launcherWrong);
    check("the search command works in workspace and page, and nowhere else", searchWrong.empty(), searchWrong);
    {
        Play play;
        play.menu.letters = 1;
        play.turn();
        play.press(actLauncher);
        check("the launcher opens, ends the typing, and has the keys in the next turn", play.menu.open.launcher && !play.menu.letters && play.turn() == keysTo(6), play.menu.all());
        play.press(actLauncher);
        check("the same key closes it", !play.menu.open.launcher && play.turn() == keysTo(kPage), play.menu.all());
    }
    {
        Open open;
        open.workspace = open.workspaceSearch = true;
        check("search: an open workspace with a field of its own", searchFor(open) == Search::Workspace);
        open.modLibrary = open.results = true;
        check("... whatever lies under it", searchFor(open) == Search::Workspace);
        open.workspaceSearch = false;
        check("search: a workspace without one leads to the header", searchFor(open) == Search::Header);
        open.results = false;
        check("... also with the library under it", searchFor(open) == Search::Header);
        open = {}, open.modLibrary = true;
        check("search: the mod library's own", searchFor(open) == Search::ModLibrary);
        open.results = true;
        check("search: the header's results lie over the library", searchFor(open) == Search::Header);
        open = {}, open.workspaceSearch = true;
        check("search: a workspace that is not open does not count", searchFor(open) == Search::Header);
        open.launcher = true;
        check("search: nowhere while the launcher is open", searchFor(open) == Search::Nowhere);
        open = {}, open.confirm = true;
        check("search: nowhere behind a question", searchFor(open) == Search::Nowhere);
    }
    {
        Play play;
        check("a press counts once", play.press(actSearch) == "search in the header; keys to page" && play.turn() == "keys to page", play.menu.all());
        play.menu.pressed[actSearch] = 5;
        check("five in one tick are one, too", play.turn() == "search in the header; keys to page" && play.turn() == "keys to page", play.menu.all());
    }
}

// Every part alone and every mixture of what "back" can take away, against an order written down here.
void back() {
    struct Part { const char* name; std::function<void(Made&)> put; };
    const std::vector<Part> parts = {
        {"typing", [](Made& m) { m.letters = 1; }},       {"character", [](Made& m) { m.open.character = true; }},
        {"weapon", [](Made& m) { m.open.weapon = true; }},       {"vehicle", [](Made& m) { m.open.vehicle = true; }},
        {"launcher", [](Made& m) { m.open.launcher = true; }},   {"workspace", [](Made& m) { m.open.workspace = true; }},
        {"results", [](Made& m) { m.open.results = true; }},     {"library", [](Made& m) { m.open.modLibrary = true, m.librarySteps = 1; }},
        {"page", [](Made& m) { m.depth = 2; }},
    };
    std::string wrong;
    int runs = 0;
    for (unsigned set = 0; set < 1u << parts.size(); ++set) {
        Play play;
        std::vector<std::string> expected;
        for (std::size_t i = 0; i < parts.size(); ++i)
            if (set >> i & 1) parts[i].put(play.menu), expected.push_back(std::string("back: ") + parts[i].name);
        expected.push_back("back: menu; close");
        for (const std::string& word : expected) {
            const std::string got = play.press(actBack);
            ++runs;
            const std::size_t at = got.find("back: ");
            if (at == std::string::npos || got.substr(at) != word) { wrong += std::to_string(set) + ": " + got + " instead of " + word + "\n"; break; }
        }
        if (play.menu.isShown) wrong += std::to_string(set) + " is still open\n";
    }
    check("back: one thing a press, in the right order, from all 512 mixtures down to the closed menu", wrong.empty() && runs > 512, wrong.substr(0, 400));
    for (int depth = 1; depth <= 5; ++depth) {
        Play play({}, depth);
        int presses = 0;
        while (play.menu.isShown && presses < 20) play.press(actBack), ++presses;
        check("back from depth " + std::to_string(depth) + " closes the menu with the press after the main page", presses == depth);
    }
    {
        Play play;
        play.menu.open.modLibrary = true, play.menu.depth = 2, play.menu.librarySteps = 3;
        std::string words;
        for (int i = 0; i < 5; ++i) words += play.press(actBack).substr(std::string("keys to page; ").size()) + "|";
        check("back: the mod library goes back step by step, then its page, then the menu", words == "back: library|back: library|back: library|back: page|back: menu; close|", words);
    }
    {
        Play play({}, 3);
        play.menu.pressed[actBack] = 4;
        play.turn();
        const bool one = play.menu.depth == 2;
        play.turn();
        check("back: four presses in one tick are one", one && play.menu.depth == 2);
    }
    for (int i = 0; i < 3; ++i) {  // name dialog, question, mini bar take it themselves
        Play play(with(1u << i), 3);
        play.press(actBack);
        const bool quiet = !play.menu.saidIt("back: page") && play.menu.depth == 3 && play.menu.pressed[actBack] == 1;
        check(std::string("back is left to the ") + kLayerNames[i], quiet, play.menu.all());
    }
    {
        Play play(with(1u << 3), 2);  // the character editor waits how long the key is held, then gives the press back
        play.menu.onInput = [&](Layer) { if (play.menu.pressed[actBack]) play.menu.pressed[actBack] = 0; };
        play.press(actBack);
        const bool held = play.menu.open.character;
        play.menu.onInput = [&](Layer) { play.menu.pressed[actBack] = 1; };
        play.turn();
        play.menu.onInput = nullptr;
        check("a layer can keep the press and give it back: then it leaves, once", held && !play.menu.open.character && play.menu.depth == 2, play.menu.all());
        play.turn();
        check("... and the page under it stays", play.menu.depth == 2 && play.menu.isShown, play.menu.all());
    }
    {
        Play play({}, 2);
        play.menu.onInput = [&](Layer layer) { if (layer == Layer::Page && play.menu.take(actChoose)) play.menu.open.confirm = true; };
        ++play.menu.pressed[actChoose];
        play.press(actBack);
        check("a row that asks: a back of the same tick does not leave the page under the question", play.menu.open.confirm && play.menu.depth == 2, play.menu.all());
        play.turn();
        check("... nor does it answer the question", play.menu.pressed[actBack] == 0 && play.menu.open.confirm, play.menu.all());
    }
}

void closed() {
    Play play;
    play.menu.isShown = false;
    play.turn();
    play.menu.frontAsked = 0, play.menu.rightActs = play.menu.rightOnly = play.menu.gone = 0;
    bool quiet = true, empty = true;
    play.menu.pointer = {true, true, 3.f, 4.f};
    for (int key = actDown; key < actCount; ++key) {
        play.menu.pressed[key] = key;
        quiet = play.turn().empty() && quiet;
        empty = play.menu.pressed[key] == 0 && empty;
    }
    check("closed: every press is thrown away", empty);
    check("closed: and nothing else happens", quiet && !play.menu.frontAsked && !play.menu.rightActs && !play.menu.rightOnly && !play.menu.gone && !play.menu.isShown);
    play.menu.pointer = {};
    play.menu.pressed[actChoose] = play.menu.pressed[actBack] = play.menu.pressed[actLauncher] = 1;
    check("opening: what was pressed in the same tick was for the game", play.press(actMenu) == "open; keys to page" && play.menu.isShown && !play.menu.pressed[actChoose] && !play.menu.pressed[actBack], play.menu.all());
    play.menu.pressed[actMenu] = 2;
    check("the open key closes it, two presses in one tick are one", play.turn() == "close" && !play.menu.isShown, play.menu.all());
    check("... and it stays closed", play.turn().empty() && !play.menu.isShown);
    std::string wrong;
    for (unsigned parts = 0; parts < 1u << kPartCount; ++parts) {
        Play any(with(parts));
        if (any.press(actMenu) != "close" || any.menu.isShown) wrong += std::to_string(parts) + " ";
    }
    check("the open key closes from every layer", wrong.empty(), wrong);
    {
        Play other;  // somebody else opens it: a mod, the page over the pause menu
        other.menu.isShown = false;
        other.turn();
        other.menu.isShown = true;
        other.menu.pressed[actChoose] = 1;
        other.turn();
        check("opened by somebody else: presses from before are thrown away as well", other.menu.pressed[actChoose] == 0, other.menu.all());
    }
    {
        Play open;
        open.menu.onInput = [&](Layer) { open.menu.isShown = false; };
        open.menu.pressed[actBack] = open.menu.pressed[actPin] = 1;
        open.turn();
        check("a layer that closes the menu: the rest of the tick is left out, no press stays", open.menu.all() == "keys to page" && !open.menu.pressed[actBack] && !open.menu.pressed[actPin], open.menu.all());
    }
}

void focus() {
    // Another window is in front and the menu is asked again after `later` ms.
    const auto away = [](Play& play, unsigned long long later) { return play.menu.front = false, play.turn(), play.menu.clock += later, play.turn(); };
    {
        Play play;
        play.menu.clock = 1000;
        const bool open = away(play, 499) == "keys to page" && play.menu.isShown;
        play.menu.clock += 1;
        check("another window in front for less than half a second closes nothing, half a second does", open && play.turn() == "close" && !play.menu.isShown, play.menu.all());
        check("a script that gets a turn once in five seconds: closed at the second look", [&] { Play slow; return away(slow, 5000) == "close"; }());
        check("... once in 520 ms, too", [&] { Play slow; return away(slow, 520) == "close"; }());
    }
    {
        Play play;
        bool open = true;
        for (int i = 0; i < 20; ++i) {  // a compositor that takes the focus for a moment again and again
            open = away(play, 300) == "keys to page" && open;
            play.menu.front = true, play.menu.clock += 100;
            open = play.turn() == "keys to page" && open;
        }
        check("the time counts anew after each return", open);
    }
    {
        Play play;
        away(play, 100);  // away, and the open key closes the menu before the half second is over
        play.press(actMenu);
        play.menu.clock += 60000;
        const bool opens = play.press(actMenu) == "open; keys to page";
        play.menu.clock += 400;
        check("what was lost before the menu closed says nothing about the next time", opens && play.turn() == "keys to page", play.menu.all());
    }
    {
        Play play(with(1u << 7));
        away(play, 400);
        play.menu.clock += 100;
        play.menu.pressed[actChoose] = play.menu.pressed[actBack] = 1;
        play.menu.pointer = {true, true, 1.f, 1.f};
        check("another window in front: the menu closes and nothing gets the keys or the click", play.turn() == "close" && !play.menu.isShown, play.menu.all());
        check("... the presses are gone", !play.menu.pressed[actChoose] && !play.menu.pressed[actBack]);
        play.menu.front = true;
        check("... it does not come back by itself", play.turn().empty() && !play.menu.isShown);
    }
    {
        Play play;
        play.menu.widgets = true;
        check("another window in front while arranging: the places are kept, then it closes", away(play, 500) == "places kept; close" && !play.menu.widgets && !play.menu.isShown, play.menu.all());
    }
    {
        Play play;
        play.menu.widgets = true;
        check("the open key while arranging: the places are kept, then it closes", play.press(actMenu) == "places kept; close" && !play.menu.widgets && !play.menu.isShown, play.menu.all());
    }
}

void arranging() {
    std::string wrong;
    for (unsigned parts = 0; parts < 1u << kPartCount; ++parts) {
        Play play(with(parts));
        play.menu.widgets = true;
        play.menu.rightActs = 0;
        play.menu.pointer = {true, true, 1.f, 1.f};
        play.menu.pressed[actLauncher] = play.menu.pressed[actSearch] = play.menu.pressed[actChoose] = 1;
        if (play.turn() != "arrange" || play.menu.rightActs) wrong += std::to_string(parts) + " ";
    }
    check("arranging: only the arranging gets input, whatever is open under it", wrong.empty(), wrong);
    {
        Play play;
        play.menu.widgets = true;
        play.menu.onArrange = [&] { play.menu.widgets = false; };  // Enter ends it, and Enter is also the second key of "select"
        play.press(actChoose);
        play.turn();
        check("the key that ended the arranging does not press the row under it again", play.menu.all() == "keys to page" && !play.menu.pressed[actChoose], play.menu.all());
    }
    {
        Play play;
        play.menu.onInput = [&](Layer) { if (play.menu.take(actChoose)) play.menu.widgets = true; };
        play.menu.pressed[actBack] = 1;
        play.press(actChoose);
        check("a row that starts the arranging: a back of the same tick does not end it", play.menu.widgets && !play.menu.pressed[actBack] && play.turn() == "arrange", play.menu.all());
    }
    {
        Play play;
        play.menu.widgets = true;
        play.menu.wheel = -600;
        play.turn();
        const bool gone = play.menu.wheel == 0;
        play.menu.wheel = -120;
        play.menu.onArrange = [&] { play.menu.widgets = false; };
        play.turn();
        check("the wheel turned while arranging moves nothing afterwards", gone && play.menu.wheel == 0);
        play.menu.wheel = -120;
        play.turn();
        check("... turned after it, it is the page's", play.menu.wheel == -120);
    }
    {
        Play play;
        play.menu.letters = 1;
        play.turn();
        play.menu.onInput = [&](Layer) { if (play.menu.take(actChoose)) play.menu.widgets = true; };
        play.press(actChoose);
        const bool row = play.menu.widgets && !play.menu.letters;
        play.menu.letters = 2;
        play.turn();
        check("no field takes letters, or Esc, while widgets are arranged", row && !play.menu.letters);
    }
    {
        Play play;
        play.menu.widgets = true;
        play.menu.pointer = {true, true, 5.f, 6.f};
        play.turn();
        play.menu.widgets = false;
        play.menu.rightActs = play.menu.rightOnly = 0;
        play.menu.widgets = true;
        play.turn();
        play.turn();
        check("the right button is followed in every step while widgets are arranged, and does nothing", play.menu.rightOnly == 2 && !play.menu.rightActs);
        play.menu.widgets = false;
        check("a button still held after the arranging is no click", play.turn().find("click") == std::string::npos, play.menu.all());
    }
}

void mouse() {
    {
        Play play;
        play.menu.pointer = {true, true, 7.f, 9.f};
        check("a new press is one click, before the keys", play.turn() == "click 7,9; keys to page", play.menu.all());
        play.menu.pointer.y = 12.f;
        check("held: the scroll bar in hand follows", play.turn() == "drag 12; keys to page", play.menu.all());
        const int before = play.menu.gone;
        play.menu.pointer.down = false;
        check("letting go ends it", play.turn() == "keys to page" && play.menu.gone == before + 1, play.menu.all());
        play.menu.pointer.down = true;
        check("the next press is a click again", play.turn() == "click 7,12; keys to page", play.menu.all());
    }
    {
        Play play;
        play.menu.pointer = {true, false, 7.f, 9.f};
        const bool none = play.turn() == "keys to page";
        play.menu.pointer.there = true;
        check("pressed beside the menu: no click, and none when the pointer comes in with the button held", none && play.turn() == "drag 9; keys to page", play.menu.all());
    }
    for (int i = 0; i < kPartCount; ++i) {
        Play play(with(1u << i));
        play.menu.pointer = {true, true, 1.f, 2.f};
        check(std::string("clicks reach the ") + kLayerNames[i], play.turn() == "click 1,2; " + keysTo(i), play.menu.all());
    }
    {
        Play play(with(1u << 2));
        play.menu.open.miniPlays = true;
        play.menu.pointer = {true, true, 1.f, 2.f};
        const bool none = play.turn() == keysTo(2) && play.turn() == keysTo(2);
        play.menu.open.confirm = true;
        play.menu.pointer.down = false;
        play.turn();
        play.menu.pointer.down = true;
        const bool noneAsking = play.turn() == keysTo(1);
        play.menu.open.confirm = play.menu.open.miniPlays = play.menu.open.miniBar = false;
        check("the mini bar leaves the mouse to the game: no clicks, with a question over it neither", none && noneAsking, play.menu.all());
        check("... and the button that was held through the switch is no click", play.turn().find("click") == std::string::npos, play.menu.all());
    }
    {
        Play play;
        play.menu.isShown = false;
        play.turn();
        play.menu.pointer = {true, true, 1.f, 2.f};
        play.menu.rightActs = 0;
        const bool none = play.press(actMenu).find("click") == std::string::npos && play.menu.rightActs == 0;
        const bool still = play.turn().find("click") == std::string::npos;
        play.menu.pointer.down = false;
        play.turn();
        play.menu.pointer.down = true;
        check("a button held while the menu opens (you were shooting) is no click, the next press is one", none && still && play.turn().find("click 1,2") == 0, play.menu.all());
    }
    {
        Play play;
        play.menu.onClick = [&] { play.menu.open.launcher = true; };
        play.menu.pointer = {true, true, 1.f, 2.f};
        play.menu.pressed[actChoose] = play.menu.pressed[actLauncher] = 1;
        const bool only = play.turn() == "click 1,2";
        play.menu.onInput = [&](Layer) { if (play.menu.take(actChoose)) play.menu.say("selected"); };
        play.turn();
        check("a click that brings another layer up: the keys of that tick do not act in it", only && !play.menu.saidIt("selected") && play.menu.open.launcher, play.menu.all());
    }
    {
        Play play;
        play.menu.pointer = {true, true, 1.f, 2.f};
        play.menu.rightActs = play.menu.rightOnly = 0;
        play.turn();
        const bool only = play.menu.rightActs == 0 && play.menu.rightOnly == 1;
        play.turn();
        check("both buttons in one tick: only the left one acts, the page may be another one after the click", only && play.menu.rightActs == 1);
    }
    {
        Play play;
        play.menu.onClick = [&] { play.menu.show(false); };
        play.menu.pointer = {true, true, 1.f, 2.f};
        play.menu.pressed[actBack] = 1;
        check("a click that closes the menu ends the turn", play.turn() == "click 1,2; close" && !play.menu.pressed[actBack], play.menu.all());
    }
    std::string wrong;
    for (unsigned parts = 0; parts < 1u << kPartCount; ++parts) {
        Play play(with(parts));
        play.menu.rightActs = play.menu.rightOnly = 0;
        play.turn();
        if (play.menu.rightActs != (lowest(parts) >= 6 ? 1 : 0) || play.menu.rightActs + play.menu.rightOnly != 1) wrong += std::to_string(parts) + " ";
    }
    check("the right button acts only with the menu's frame on screen, and is looked at in every turn", wrong.empty(), wrong);
}

void wheel() {
    Play play;
    play.menu.wheel = 120;
    play.turn();
    check("the wheel is left to the layer on top", play.menu.wheel == 120);
    play.menu.onInput = [&](Layer) { play.menu.open.confirm = true; };
    play.turn();
    play.menu.onInput = nullptr;
    play.turn();
    check("turned for the layer before, it does not reach the next one", play.menu.open.confirm && play.menu.wheel == 0);
    Play shut;
    shut.turn();
    shut.press(actMenu);
    shut.menu.wheel = 240;
    shut.turn();
    check("closed: the wheel is not touched, the pause page and the phone ask for it", !shut.menu.isShown && shut.menu.wheel == 240);
    shut.press(actMenu);
    check("opening: what was turned before was for them", shut.menu.isShown && shut.menu.wheel == 0);
}

// Fields are bits. The menu here has four: 1 a name in a row, 2 the header's, 4 a catalogue's, 8 a studio's.
void letters() {
    std::string wrong;
    for (Fields before = 0; before < 16; ++before)
        for (Fields now = 0; now < 16; ++now)
            for (const bool covered : {false, true}) {
                Fields want = 0;
                bool begun = false;
                for (Fields bit = 1; bit < 16; bit <<= 1) begun = begun || ((now & bit) && !(before & bit));
                for (Fields bit = 1; bit < 16; bit <<= 1)
                    if ((now & bit) && (before & bit) && (begun || covered)) want |= bit;
                if (leftBehind(before, now, covered) != want) wrong += std::to_string(before) + ">" + std::to_string(now) + (covered ? "c " : " ");
            }
    check("a field ends when another one begins or another layer comes up, whatever was on", wrong.empty(), wrong);

    const auto typingIn = [](Play& play, Fields field) { play.menu.letters = field, play.turn(); };
    const auto clicking = [](Play& play, std::function<void()> what) {
        play.menu.onClick = std::move(what);
        play.menu.pointer = {true, true, 1.f, 2.f};
        play.turn();
        play.menu.pointer = {};
    };
    for (const Fields from : {1u, 2u, 4u, 8u})
        for (const Fields to : {1u, 2u, 4u, 8u}) {
            if (from == to) continue;
            Play play;
            typingIn(play, from);
            clicking(play, [&] { play.menu.letters |= to; });
            check("a click from field " + std::to_string(from) + " into field " + std::to_string(to) + ": only the new one takes letters", play.menu.letters == to);
        }
    {
        Play play;
        typingIn(play, 4);
        clicking(play, [] {});
        const bool stays = play.menu.letters == 4;
        play.press(actDown);
        check("a click on a row or a key ends no typing", stays && play.menu.letters == 4 && play.turn() == "keys to page");
        clicking(play, [&] { play.menu.depth = 2; });
        check("a click that leads to another page does", play.menu.letters == 0);
        typingIn(play, 1);
        play.menu.depth = 3;
        play.turn();
        check("the same when a mod has changed the page between two steps", play.menu.letters == 0);
        typingIn(play, 1);
        clicking(play, [&] { play.menu.depth = 2, play.menu.letters = 1, ++play.menu.names; });
        play.turn();
        check("a row that begins a name and shows its own page for it: the name stays", play.menu.letters == 1);
        play.menu.depth = 1, ++play.menu.names;
        play.turn();
        check("a mod that asks for a name in place of another one: the new one stays", play.menu.letters == 1);
    }
    for (const bool focus : {false, true}) {  // a name, or the wait for a key, and the menu closes
        Play play;
        typingIn(play, 15);
        if (focus) {
            play.menu.front = false;
            play.turn();
            play.menu.clock += InputStep::kAway;
            play.turn();
        } else {
            play.press(actMenu);
        }
        const bool closed = !play.menu.isShown && !play.menu.letters;
        play.menu.front = true;
        play.press(actMenu);
        check(focus ? "another window closes the menu: nothing waits for a key any more, nor when it opens again"
                    : "the open key closes the menu: nothing waits for a key any more, nor when it opens again", closed && play.menu.isShown && !play.menu.letters);
    }
    for (int layer = 0; layer < kPartCount; ++layer) {
        Play play;
        typingIn(play, 2);
        clicking(play, [&] { play.menu.open.*kParts[layer] = true; });
        check(std::string("a click that opens the ") + kLayerNames[layer] + " ends the typing under it", play.menu.letters == 0);
        Play begins;
        typingIn(begins, 2);
        clicking(begins, [&] { begins.menu.open.*kParts[layer] = true, begins.menu.letters |= 8; });
        check("... but not that of a field it begins there", begins.menu.letters == 8);
        begins.turn();
        begins.turn();
        check("... which stays", begins.menu.letters == 8);
        begins.menu.open.*kParts[layer] = false;
        begins.turn();
        check("... until that is gone again", begins.menu.letters == 0);
    }
    {
        Play play;
        typingIn(play, 4);
        play.menu.onSearch = [&](Search) { play.menu.letters |= 2; };
        play.press(actSearch);
        check("the search key: the header's field takes the letters, the one before no longer", play.menu.letters == 2);
    }
    {
        Play play;
        typingIn(play, 2);
        play.menu.letters |= 1;  // between two steps: a mod asks for a name
        play.turn();
        const bool asks = play.menu.letters == 1;
        typingIn(play, 2);
        play.menu.open.vehicle = true;
        play.turn();
        check("the same when it happens outside of a step", asks && play.menu.letters == 0);
    }
    {
        Play play(with(1u << 3));
        typingIn(play, 1);
        play.press(actMenu);
        play.menu.open.character = false, play.menu.letters = 1;  // a mod asks for a name while the menu is closed
        play.turn();
        play.press(actMenu);
        play.turn();
        check("a field begun while the menu was closed is there when it opens", play.menu.isShown && play.menu.letters == 1);
    }
    {
        Play play(with(1u << 5));
        typingIn(play, 8);
        const bool typing = play.press(actBack) == "keys to vehicle; back: typing" && play.menu.open.vehicle;
        check("back in a studio's field: the typing first, then the studio", typing && play.press(actBack) == "keys to vehicle; back: vehicle", play.menu.all());
    }
}

void leftovers() {
    {
        Play play(with(1u << 1));
        play.press(actPin);
        const bool stays = play.menu.pressed[actPin] == 1;
        play.menu.open.confirm = false;  // the drawing closed it, outside of a turn
        play.menu.onInput = [&](Layer) { if (play.menu.take(actPin)) play.menu.say("pinned"); };
        play.turn();
        check("a press the question does not know never reaches the page under it", stays && !play.menu.saidIt("pinned"), play.menu.all());
        play.press(actPin);
        check("... the next one does", play.menu.saidIt("pinned"), play.menu.all());
    }
    {
        Play play(with(1u << 1));
        play.press(actPin);
        play.menu.open.confirm = false;
        play.menu.onInput = [&](Layer) { if (play.menu.take(actPin)) play.menu.say("pinned"); };
        play.press(actPin);  // pressed again after the question went
        check("a press made after the change counts", play.menu.saidIt("pinned"), play.menu.all());
    }
    {
        Play play;
        bool busy = true;
        play.menu.onInput = [&](Layer) {
            if (busy) { busy = false; return; }  // one thing a turn: the rest waits
            if (play.menu.take(actDown)) play.menu.say("moved");
        };
        play.press(actDown);
        play.turn();
        check("the same layer may leave a press for its next turn", play.menu.saidIt("moved"), play.menu.all());
    }
    {
        Play play(with(1u << 1));
        play.press(actPin);
        play.menu.pressed[actPin] = 0;  // a long action has thrown all presses away in between
        play.menu.open.confirm = false;
        play.turn();
        const bool none = play.menu.pressed[actPin] == 0 && !play.menu.saidIt("below nought");
        play.menu.open.confirm = true;
        play.turn();
        play.menu.pressed[actPin] = 3;
        play.turn();
        play.menu.pressed[actPin] = 1;  // ... and one came after that
        play.menu.open.confirm = false;
        play.turn();
        check("nothing is counted below nought", none && play.menu.pressed[actPin] == 0 && !play.menu.saidIt("below nought"), play.menu.all());
    }
    {
        Play play;  // the page opens the character editor and select was pressed twice within the turn
        play.menu.onInput = [&](Layer layer) {
            if (layer == Layer::Page && play.menu.take(actDown)) play.menu.open.character = true;
            else if (layer == Layer::Character && play.menu.take(actChoose)) play.menu.say("changed the body");
        };
        play.menu.pressed[actChoose] = 1;
        play.press(actDown);
        play.turn();
        check("a press for the page does not act in the studio it opened", play.menu.open.character && !play.menu.saidIt("changed the body"), play.menu.all());
    }
}

}  // namespace

int main() {
    static_assert(std::size(kKeyNames) == actCount);
    tables();
    layers();
    commands();
    back();
    closed();
    focus();
    arranging();
    mouse();
    wheel();
    letters();
    leftovers();
    return vtest::finish("inputlayerstest");
}
