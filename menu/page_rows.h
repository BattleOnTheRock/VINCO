// The pages of the menu and what they are made of. A page is a heading with rows. A row is made by one of the makers below and may be
// several things at once: a switch that asks first, a button that is locked. Drawing, keys and settings only read rows. Nothing in here
// knows the game (tests/pagerowstest.cpp). All of it belongs to the script and the key handler.
#pragma once
#include <cstddef>
#include <cstdio>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Menu redesign (2026-12-19): one control of a merged row: 0 button, 1 value, 2 switch, 3 opens a page.
struct RdPart {
    int kind = 0;
    int page = -1;          // storage page of the row it runs (3: the page it opens)
    std::string label;      // that row's label (without "  [Lab]")
    std::string text;       // button text, switch caption or value caption
    mutable int cache = -1; // index of that row on its page, checked against the label before use
};

struct MenuRow {
    std::string caption;   // the player's settings, pins and keys are kept under it: a new one needs its pair in row_names.h
    std::string help;      // the text beside the list
    std::string formerly;  // where the row stood before the redesign
    bool testing = false;  // in testing. Said by the maker where the help is in the player's language already; else the menu finds the words in it

    struct {  // a switch
        bool* at = nullptr;
        std::function<void(bool)> then;  // after it changed, with the new state
    } onOff;
    struct {  // a choice
        int* at = nullptr;  // number of the chosen text
        std::vector<std::string> texts;
        std::function<void(int)> then;  // after it changed, with the new number
    } oneOf;
    struct {  // a button
        std::function<void()> run;
        std::string word;  // on the button; none: RUN
    } button;
    int opens = -1;  // a way to the page with this number

    struct {  // only to be read
        bool heading = false;               // over other rows: never chosen, never saved
        bool lines = false;                 // a note over several lines
        bool details = false;               // an entry of a catalogue: it opens what is known about it
        std::shared_ptr<std::string> live;  // a read-out at the right that goes on changing
        bool asItIs = false;                // ... with names of others in it, in the player's language already: not looked up
    } read;
    struct {  // what stands before it runs
        bool locked = false;   // to be seen, not to be used
        bool lab = false;      // experimental: locked while the Labs are off
        bool red = false;      // the question is drawn in red and CANCEL has the focus
        std::string question;  // asked first
        std::function<std::string()> askAnew;  // makes that question when the row is pressed: it names what other rows are set to just then
        std::string reach;     // what it may change in the rest of the game
    } held;
    struct {  // a row of a shown page that stands for one of a storage page
        int page = -1;
        std::string caption;       // of that row
        mutable int index = -1;    // where it was last; its caption is compared before use
        std::vector<RdPart> parts; // or several of them in one row, each with a control of its own
    } stands;

    // onOff("Panel sounds", &g_sounds).explain("A click for every row.")
    MenuRow explain(std::string text) && {
        help = std::move(text);
        return std::move(*this);
    }
};

struct MenuSheet {
    std::string heading;
    std::vector<MenuRow> rows;
};
struct MenuBook {
    std::vector<MenuSheet> sheets;  // by page number
    std::vector<int> way{0};        // from the first page to the one that is shown, which is the last
    std::vector<int> chosen;        // the chosen row of each page
};

// ---- Makers of rows ----------------------------------------------------------------------------------------------------
inline MenuRow captioned(std::string caption) {
    MenuRow row;
    row.caption = std::move(caption);
    return row;
}
inline MenuRow onOff(std::string caption, bool* at, std::function<void(bool)> then = {}) {
    MenuRow row = captioned(std::move(caption));
    row.onOff.at = at, row.onOff.then = std::move(then);
    return row;
}
inline MenuRow oneOf(std::string caption, int* at, std::vector<std::string> texts, std::function<void(int)> then = {}) {
    MenuRow row = captioned(std::move(caption));
    row.oneOf.at = at, row.oneOf.texts = std::move(texts), row.oneOf.then = std::move(then);
    return row;
}
inline MenuRow buttonFor(std::string caption, std::function<void()> run) {
    MenuRow row = captioned(std::move(caption));
    row.button.run = std::move(run);
    return row;
}
inline MenuRow opensPage(std::string caption, int page) {
    MenuRow row = captioned(std::move(caption));
    row.opens = page;
    return row;
}
inline MenuRow headline(std::string caption) {
    MenuRow row = captioned(std::move(caption));
    row.read.heading = true;
    return row;
}
inline MenuRow outOfReach(std::string caption) {  // the game cannot do it; the help text says why
    MenuRow row = captioned(std::move(caption));
    row.held.locked = true;
    return row;
}

// A row that asks first, with a question that depends on what other rows are set to: askNow() makes it when the row is pressed.
inline MenuRow asks(MenuRow row, std::function<std::string()> question) {
    row.held.question = question();
    row.held.askAnew = std::move(question);
    return row;
}
inline void askNow(MenuRow& row) {
    if (!row.held.askAnew) return;
    if (std::string now = row.held.askAnew(); !now.empty()) row.held.question = std::move(now);  // without words it still asks, as before
}

// ---- Texts of a choice -------------------------------------------------------------------------------------------------
template <class List>
std::vector<std::string> textsOf(const List& list) {
    return std::vector<std::string>(std::begin(list), std::end(list));
}
// Numbers as texts, numbersAs("x%.2f", kRates). No room for more than 15 characters.
template <class List>
std::vector<std::string> numbersAs(const char* form, const List& numbers) {
    std::vector<std::string> texts;
    for (const float number : numbers) {
        char text[16];
        snprintf(text, sizeof text, form, static_cast<double>(number));
        texts.emplace_back(text);
    }
    return texts;
}
