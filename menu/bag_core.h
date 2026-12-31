// The inventory's window (2026-12-27): your pockets, your backpack, the quick places, and what else you own within reach, as places you can
// drag things between. The seventh look of a screen (screens_core.h): a mod says what there is and hears what the player did.
//
// In here is everything that can be decided without the game: where each thing stands, what fits where, the mouse with dragging, the keys,
// the pad, the search, the menu of a thing, splitting and dropping. menu/bag_look.h draws it. No Windows and no natives:
// tests/inventorytest.cpp runs all of it and tools/inventory_preview.cpp makes its pictures.
//
// Rules:
//   - this window never books anything. It asks its mod ("move", "main", "drop" ...) and shows what the mod says is there afterwards,
//   - a thing that is being dragged stays where it is until the mouse lets go over a place that takes it. When the window goes, the game
//     loses the picture or the thing itself goes, nothing has happened,
//   - what cannot be undone asks first, and starts on Cancel; Esc and B close one layer at a time,
//   - colour is never the only sign: what fits has a full edge and a plus, what does not a broken edge, stripes and a cross.
// Places are pixels of a layout of 1920 x 1080, as in screens_plan.h; bagFit() puts that into the window.
#pragma once
#include "phone_core.h"
#include "text_core.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace vhbag {
using vhnote::Box;
using vhnote::kH;
using vhnote::kW;
using vhnote::say;

// ---- what a mod gives ----------------------------------------------------------------------------------------------------------------
enum Size { SMALL, MEDIUM, LONG };
struct Fact { std::string name, value; int tone = 0; };                        // tone: vhnote::Tone
struct Stat { std::string name, unit; float value = 0.f, most = 1.f; };        // a bar, held against the same one of another thing
struct Act { std::string id, text, why; bool danger = false; };               // one more line in the menu of a thing; why: it cannot be done
struct Thing {
    std::string id;                  // the mod's own word for it
    std::string join;                // things with the same word lie on one pile
    std::string name, type, about, note;  // note: one line of warning or of worth under it
    std::string tab, icon, picture;  // tab: the section that shows it
    std::string group;               // the heading it stands under in its section; empty: its type
    int rank = 0;                    // headings with a lower one come first
    std::string fits;                // what a quick place asks for: "side", "long", "melee"; empty: anything small
    std::string amount;              // at a quick place, in place of the number: the rounds in the magazine
    std::string main, mainWhy;       // the large button; mainWhy: why not now
    std::vector<Fact> facts;
    std::vector<Stat> stats;
    std::vector<Act> acts;
    int place = -1, index = 0;       // where it lies
    int n = 1, stack = 1, size = SMALL, room = 1;  // room: how many places it takes, side by side
    int cond = -1;                   // 0 to 100, -1: it has none
    std::string keep;                // why it cannot be dropped
    bool hot = false, story = false, hand = false, busy = false;  // stolen; of a story or a job; in your hand; a booking is under way
    int noteTone = 0;
};
struct Place {
    std::string id, name;
    int slots = 12, largest = LONG;
    bool other = false, quick = false;    // other: at the right, not on you
    std::vector<std::string> wants, names;  // of a quick place: what goes there, and the word in the empty one
};
struct Row {                         // a key, a paper: only seen, never moved
    std::string id, tab, name, sub, right, about, icon, picture;
    int tone = 0;
    std::vector<Fact> facts;
    std::vector<Act> acts;           // the first one is the large button
};
struct Tab {
    std::string id, text, icon, empty, emptySub;
    bool rows = false;               // a list in place of the places
    bool wide = false;               // larger cards, two in a row: guns with their rounds
};
struct Page {
    std::string title, sub, cash;
    std::vector<Tab> tabs;
    std::vector<Place> places;
    std::vector<Thing> things;
    std::vector<Row> rows;
    std::string note;                // a line under the details
    std::string locked;              // only to be looked at, and why
    std::string drop, dropSub;       // the question before something is dropped: "Drop {n}?" and what becomes of it. Empty: nothing can be
    std::string sort;                // not empty: there is nothing to sort, and why
};

// ---- what the player did -------------------------------------------------------------------------------------------------------------
struct Did {
    std::string verb;                // "move", "main", "act", "drop", "sort", "row"
    std::string id, act;             // act: which line of its menu
    std::string to;                  // "pockets:3", counted from 1
    int n = 0;
};
struct Answer { std::string words; bool good = true; };

enum Key {
    B_NONE, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_ENTER, B_MOVE, B_BACK, B_OTHER, B_MENU, B_SPLIT, B_DROP, B_SORT, B_SEARCH, B_BEFORE, B_AFTER, B_PAGE_UP, B_PAGE_DOWN, B_FIRST, B_LAST, B_A, B_1 = 40
};
struct Press {
    int vk = 0;
    bool again = false, shift = false, ctrl = false;
    std::string text;                // what the key writes
    bool pad() const { return vk >= 0xC3 && vk <= 0xDA; }
};
inline int keyOf(const Press& p, bool* held) {  // the numbers are Windows' own (winuser.h)
    const auto again = [held](int k) { return *held = true, k; };
    if (p.text == "/" || (p.vk == 'F' && p.ctrl)) return B_SEARCH;
    if (p.vk >= '1' && p.vk <= '6') return B_1 + p.vk - '1';
    if (p.vk >= 0x61 && p.vk <= 0x66) return B_1 + p.vk - 0x61;  // the numpad
    switch (p.vk) {
        case 0x26: case 'W': case 0xCB: return again(B_UP);
        case 0x28: case 'S': case 0xCC: return again(B_DOWN);
        case 0x25: case 'A': case 0xCD: return again(B_LEFT);
        case 0x27: case 'D': case 0xCE: return again(B_RIGHT);
        case 0x0D: return B_ENTER;
        case 0xC3: return B_A;                       // A of the pad opens the menu of a thing
        case 0x20: case 0xC5: return B_MOVE;         // Space, X
        case 0x1B: case 0x08: case 0xC4: return B_BACK;
        case 'Y': case 0xC6: return B_OTHER;
        case 'M': case 0x5D: case 0xCF: return B_MENU;
        case 'T': return B_SPLIT;
        case 0x2E: return B_DROP;
        case 'R': case 0xD2: return B_SORT;          // R, the right stick pressed
        case 'Q': case 0xC8: return B_BEFORE;
        case 'E': case 0x09: case 0xC7: return B_AFTER;
        case 0x21: return again(B_PAGE_UP);
        case 0x22: return again(B_PAGE_DOWN);
        case 0x24: return B_FIRST;
        case 0x23: return B_LAST;
        default: return B_NONE;
    }
}

// ---- where things stand ---------------------------------------------------------------------------------------------------------------
constexpr float kCardW = 1400.f, kCardH = 824.f, kCardX = kW - 96.f - kCardW, kCardY = (kH - kCardH) / 2, kPad = 28.f;
constexpr float kSlotW = 126.f, kSlotH = 88.f, kStepY = 98.f, kLeast = 20.f;
constexpr float kFieldH = 506.f;   // of the goods and of what is said about one
constexpr int kRows = -2;          // the "place" of a row in a list
constexpr float kDragFrom = 6.f;   // px before a press becomes a drag
constexpr uint64_t kTwice = 350;   // ms between the two presses of a double click
constexpr float kSaidFor = 4.f, kComes = 0.22f, kLands = 0.14f;

struct Slot {
    int place = -1, index = 0;
    bool there() const { return place != -1; }
    friend bool operator==(const Slot& a, const Slot& b) { return a.place == b.place && a.index == b.index; }
    friend bool operator!=(const Slot& a, const Slot& b) { return !(a == b); }
};
enum Order { O_KIND, O_NAME, O_COUNT, kOrders };  // of the cards in a section
inline const char* orderWord(int o) { return o == O_NAME ? "Name" : o == O_COUNT ? "Quantity" : "Kind"; }
enum SpotKind { P_SLOT, P_TAB, P_SEARCH, P_MAIN, P_MORE, P_DROP, P_ORDER, P_TILES, P_LIST, P_CLOSE, P_LINE, P_LESS, P_PLUS, P_ONE, P_HALF, P_NO, P_YES };
struct Spot { int what = P_SLOT; Slot slot; Box at; };  // of the others slot.index is the number
struct Head { int place = 0; Box at; std::string words; int count = 0; };  // words: of a section, in place of the place's name
constexpr const char* kEverything = "every";  // the section with all things as cards; "all" is the one with the places
struct Field {                     // places in rows, whole rows only
    Box at;
    std::vector<std::vector<Slot>> rows;
    int first = 0, seen = 4, columns = 6;
    bool cards = false;              // a section: cards with names under headings; else the places themselves
    bool tiles = false, headed = true;  // cards with the picture above the name; a heading over each kind
    float w = kSlotW, h = kSlotH;    // of one
    std::vector<int> under;          // of each row: the number of its heading
    std::vector<std::pair<std::string, int>> titles;  // the headings, and how many things stand under each
    int furthest() const { return std::max(0, static_cast<int>(rows.size()) - seen); }
};
struct MenuLine { std::string id, text, key, why; bool danger = false; };
struct Shape {
    bool list = false, second = false, bare = false;  // a list; something else within reach; nothing on you at all
    Field own, other;
    Box details, brief, menu, ask;
    float tabPad = 14.f, tabPx = 21.f;
    bool tabSigns = true;                             // a sign before the word of a section
    std::vector<Head> heads;
    std::vector<Spot> spots;                          // the last one that holds a point is the one on top
    std::vector<int> rows;                            // of the page's, those of this section that match the search
};
inline bool in(const Box& b, float x, float y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

inline const char* sizeWord(int size) { return size == SMALL ? "small" : size == MEDIUM ? "medium" : "long"; }

class Window {
public:
    enum Asks { NOTHING, SPLIT, DROP };
    enum Tone { GOOD, WARN, BAD };

    // ---- the life of it
    void begin() { const int o = order_; const bool l = asList_; *this = Window(); order_ = o, asList_ = l; }  // how the cards lie stays
    int order() const { return order_; }
    bool asList() const { return asList_; }
    void showAs(bool list, int order) { asList_ = list, order_ = std::clamp(order, 0, kOrders - 1), arrange(); }
    bool wantsOut() const { return out_; }
    std::vector<Did> took() { return std::exchange(did_, {}); }
    void take(Page p) {  // what there is now. Nothing the player holds is lost: a thing that is gone lets go of the pointer
        const std::string on = idAt(focus_), dragged = idAt(drag_.from), carried = idAt(carry_), menu = idAt(menu_.of), asked = idAt(askOf_), tab = tabId();
        page_ = std::move(p);
        if (page_.tabs.empty()) page_.tabs.push_back({"all", "All", "", "", "", false});
        tab_ = 0;
        for (size_t i = 0; i < page_.tabs.size(); ++i) if (page_.tabs[i].id == tab) tab_ = static_cast<int>(i);
        const auto again = [&](Slot& s, const std::string& id, bool stays) {  // it is followed to where it lies now
            if (!s.there()) return true;
            if (id.empty()) return stays;
            if (idAt(s) == id) return true;
            s = slotOf(id);
            return s.there();
        };
        if (!again(focus_, on, true)) focus_ = {};
        if (!again(drag_.from, dragged, false)) drag_ = {};
        if (!again(carry_, carried, false)) carry_ = {};
        if (!again(menu_.of, menu, false)) menu_ = {};
        if (!again(askOf_, asked, false)) ask_ = NOTHING, askOf_ = {};
        if (const Thing* const t = ask_ == SPLIT ? thing(askOf_) : nullptr) {
            if (t->n < 2) ask_ = NOTHING, askOf_ = {};
            else amount_ = std::clamp(amount_, 1, t->n);
        }
        arrange();
        if (!valid(focus_)) focus_ = firstOne(), arrange();
        if (menu_.of.there()) openMenu(menu_.of, menu_.x, menu_.y, menu_.at);
    }
    void answered(const Answer& a, const Did& d) {
        if (!a.words.empty()) tell(a.words, a.good ? GOOD : BAD);
        else if (a.good) saidFor_ = 0.f;
        if (a.good && d.verb == "move") if (const Slot s = slotNamed(d.to); s.there()) lands_ = focus_ = s, landed_ = 0.f;
    }
    void letGo() { drag_ = {}; }  // the game is not in front any more

    // ---- one frame. FRONT: the game is the window in front
    struct Input {
        std::vector<Press> keys;
        float mx = -1.f, my = -1.f;
        bool click = false, right = false, down = false;  // the left and the right button went down; the left one is down
        bool shift = false, ctrl = false, front = true;
        int wheel = 0;
    };
    void pass(float dt) { age_ += dt, landed_ += dt, saidFor_ = std::max(0.f, saidFor_ - dt); }
    void input(const Input& in, float dt, uint64_t now) {
        now_ = now, pass(dt);
        if (!in.front) return letGo();
        for (const Press& p : in.keys) {
            key(p);
            if (out_ || !did_.empty()) return;  // the rest was meant for a page as it was before
        }
        mouse(in);
        arrange();
    }

    // ---- for the drawing and the tests
    const Page& page() const { return page_; }
    const Shape& shape() const { return shape_; }
    Slot focus() const { return focus_; }
    Slot held() const { return drag_.on ? drag_.from : carry_; }    // what is on its way
    Slot over() const { return drag_.on ? drag_.over : carry_.there() ? focus_ : Slot{}; }
    bool dragging() const { return drag_.on; }
    float ghostX() const { return drag_.on ? drag_.x : 0.f; }
    float ghostY() const { return drag_.on ? drag_.y : 0.f; }
    bool byPad() const { return pad_; }
    float mouseX() const { return pad_ ? -1.f : lastX_; }
    float mouseY() const { return lastY_; }
    int tab() const { return tab_; }
    const std::string& query() const { return query_; }
    bool typing() const { return typing_; }
    int asks() const { return ask_; }
    Slot askedOf() const { return askOf_; }
    int amount() const { return amount_; }
    bool yes() const { return yes_; }
    bool menuOpen() const { return menu_.of.there(); }
    Slot menuOf() const { return menu_.of; }
    int menuAt() const { return menu_.at; }
    const std::vector<MenuLine>& menuLines() const { return menu_.lines; }
    std::string said() const { return saidFor_ > 0.f ? said_ : std::string(); }
    int saidTone() const { return saidTone_; }
    float age() const { return age_; }
    float landing(const Slot& s) const { return s == lands_ && landed_ < kLands ? landed_ / kLands : 1.f; }
    const Thing* thing(const Slot& s) const {
        if (s.place < 0) return nullptr;
        for (const Thing& t : page_.things) if (t.place == s.place && s.index >= t.index && s.index < t.index + std::max(1, t.room)) return &t;
        return nullptr;
    }
    const Row* row(const Slot& s) const { return s.place == kRows && s.index >= 0 && s.index < static_cast<int>(page_.rows.size()) ? &page_.rows[static_cast<size_t>(s.index)] : nullptr; }
    const Place* place(int n) const { return n >= 0 && n < static_cast<int>(page_.places.size()) ? &page_.places[static_cast<size_t>(n)] : nullptr; }
    int quickPlace() const { for (size_t i = 0; i < page_.places.size(); ++i) if (page_.places[i].quick) return static_cast<int>(i); return -1; }
    int otherPlace() const { for (size_t i = 0; i < page_.places.size(); ++i) if (page_.places[i].other) return static_cast<int>(i); return -1; }
    int used(int which) const {  // places taken, those over the limit too
        int n = 0;
        for (const Thing& t : page_.things) if (t.place == which) n += std::max(1, t.room);
        return n;
    }
    int usedOnYou() const { int n = 0; for (size_t i = 0; i < page_.places.size(); ++i) if (onYou(page_.places[i])) n += used(static_cast<int>(i)); return n; }
    int slotsOnYou() const { int n = 0; for (const Place& p : page_.places) if (onYou(p)) n += p.slots; return n; }
    bool shows(const Thing& t) const {  // does this section and the search want it?
        const Tab& here = page_.tabs[static_cast<size_t>(tab_)];
        if (here.id != "all" && here.id != kEverything && t.tab != here.id) return false;
        return matches(t.name) || matches(t.type);
    }
    bool tooMuch(const Slot& s) const { const Place* const p = place(s.place); return p && !p->quick && s.index >= p->slots; }
    int countOf(int n) const {  // of a list
        int k = 0;
        for (const Row& r : page_.rows) k += r.tab == page_.tabs[static_cast<size_t>(n)].id;
        return k;
    }
    // What a thing is held against: the first other one at a quick place that is of its kind and has numbers.
    const Thing* against(const Thing& t) const {
        const int q = quickPlace();
        const Thing* best = nullptr;
        for (const Thing& o : page_.things) if (o.place == q && &o != &t && o.fits == t.fits && !o.stats.empty() && (!best || o.index < best->index)) best = &o;
        return best;
    }
    // Null: it goes there. Else why not, in a sentence that also says where it does go.
    const char* refuse(const Thing& t, const Slot& to, int n) const {
        const Place* const p = place(to.place);
        if (!p) return "It cannot go there";
        if (t.busy) return "Wait a moment, it is still on its way";
        if (const char* const no = tooLarge(t, *p, to.index)) return no;
        for (int i = 0; i < std::max(1, t.room); ++i) {
            const Thing* const o = thing({to.place, to.index + i});
            if (!o || o->id == t.id) continue;
            if (o->busy) return "Wait a moment, it is still on its way";
            if (o->join == t.join && !t.join.empty() && t.stack > 1) { if (o->n >= t.stack) return "There is no free place left"; continue; }
            if (n < t.n || t.room > 1 || o->room > 1) return "There is no free place left";
            const Place* const back = place(t.place);
            if (!back || tooLarge(*o, *back, t.index)) return "What lies there does not fit where this one is";
        }
        if (!p->quick && to.index + std::max(1, t.room) > p->slots) return "There is no free place left";  // nobody puts more on top of too much
        return nullptr;
    }
    // Where one press sends it: onto a pile of the same, else to the first free place.
    Slot placeFor(const Thing& t, const std::vector<int>& places) const {
        for (const bool pile : {true, false})
            for (const int p : places) {
                const Place* const at = place(p);
                for (int i = 0; at && i < at->slots; ++i) {
                    const Thing* const o = thing({p, i});
                    if ((o && o->id == t.id) || (o != nullptr) != pile) continue;
                    if (pile && (o->join != t.join || t.join.empty())) continue;
                    if (!refuse(t, {p, i}, t.n)) return {p, i};
                }
            }
        return {};
    }
    std::string nameOf(const Slot& s) const {  // "pockets:3", counted from 1
        const Place* const p = place(s.place);
        return p ? p->id + ":" + std::to_string(s.index + 1) : std::string();
    }
    Slot slotNamed(const std::string& name) const {
        const size_t at = name.rfind(':');
        if (at == std::string::npos) return {};
        for (size_t i = 0; i < page_.places.size(); ++i) if (page_.places[i].id == name.substr(0, at)) return {static_cast<int>(i), std::max(0, std::atoi(name.c_str() + at + 1) - 1)};
        return {};
    }
    Slot slotOf(const std::string& id) const {
        for (const Thing& t : page_.things) if (t.id == id) return {t.place, t.index};
        for (size_t i = 0; i < page_.rows.size(); ++i) if (rowId(page_.rows[i]) == id) return {kRows, static_cast<int>(i)};
        return {};
    }
    // For tests and pictures: straight to a moment.
    void look(const Slot& s) { focus_ = s, follow(), arrange(); }
    void tabTo(int n) { turn(n), arrange(); }
    void search(const std::string& words) { query_ = words, typing_ = true, found(), arrange(); }

private:
    struct Drag { Slot from, over; float x0 = 0.f, y0 = 0.f, x = 0.f, y = 0.f; bool on = false; };
    struct Menu { Slot of; float x = 0.f, y = 0.f; int at = 0; std::vector<MenuLine> lines; };

    static bool onYou(const Place& p) { return !p.other && !p.quick; }
    static std::string rowId(const Row& r) { return r.tab + "/" + r.id; }
    std::string idAt(const Slot& s) const { const Thing* const t = thing(s); const Row* const r = row(s); return t ? t->id : r ? rowId(*r) : std::string(); }
    std::string tabId() const { return page_.tabs.empty() ? "" : page_.tabs[static_cast<size_t>(tab_)].id; }
    bool matches(const std::string& words) const { return query_.empty() || textcore::lowerLetters(say(words)).find(textcore::lowerLetters(query_)) != std::string::npos; }
    void tell(const std::string& words, int tone) { said_ = words, saidTone_ = tone, saidFor_ = kSaidFor; }
    static const char* tooLarge(const Thing& t, const Place& p, int index) {
        if (p.quick) {
            const std::string want = index >= 0 && index < static_cast<int>(p.wants.size()) ? p.wants[static_cast<size_t>(index)] : std::string();
            if (index < 0 || index >= p.slots) return "It cannot go there";
            if (!want.empty()) return t.fits == want ? nullptr : "This place is for something else";
            return t.size == LONG || t.fits == "long" ? tooLong(t) : nullptr;
        }
        if (t.size <= p.largest) return nullptr;
        return t.size == LONG ? tooLong(t) : "Too large for your pockets. It fits into the backpack";
    }
    static const char* tooLong(const Thing& t) { return t.fits == "long" ? "Too long. It goes to quick place 2 or 3" : "Too long to be carried in there"; }

    // ---- the layout
    void rowsOf(Field& f, const std::vector<int>& places, int columns, int seen) const {
        f.columns = columns, f.seen = seen, f.rows.clear(), f.under.clear(), f.titles.clear();
        f.cards = tabId() != "all", f.tiles = false, f.h = kSlotH;
        f.w = (f.at.w - 24.f - 10.f * static_cast<float>(columns - 1)) / static_cast<float>(columns);
        if (f.cards) return cardsOf(f, places);
        for (const int p : places) {
            int all = page_.places[static_cast<size_t>(p)].slots;
            for (const Thing& t : page_.things) if (t.place == p) all = std::max(all, t.index + std::max(1, t.room));
            all = (all + columns - 1) / columns * columns;  // whole rows
            if (page_.places[static_cast<size_t>(p)].slots % columns) all = std::max(all, page_.places[static_cast<size_t>(p)].slots);
            for (int i = 0; i < all; i += columns) {
                std::vector<Slot> row;
                for (int k = i; k < i + columns; ++k) if (k < page_.places[static_cast<size_t>(p)].slots || k >= columns * ((page_.places[static_cast<size_t>(p)].slots + columns - 1) / columns) || thing({p, k})) row.push_back({p, k});
                f.rows.push_back(std::move(row));
            }
        }
        f.first = std::clamp(f.first, 0, f.furthest());
    }
    // A section: what belongs to it and nothing else, under headings, each with its name. Guns at the quick places stand here too.
    void cardsOf(Field& f, const std::vector<int>& places) const {
        const Tab& here = page_.tabs[static_cast<size_t>(tab_)];
        const bool every = here.id == kEverything, narrow = f.at.w < 600.f;
        const float inner = f.at.w - 24.f;
        f.tiles = !narrow && !asList_, f.headed = order_ == O_KIND && !every && !here.wide;
        f.columns = f.tiles ? 5 : narrow || here.wide ? 2 : 3;
        f.w = (inner - 10.f * static_cast<float>(f.columns - 1)) / static_cast<float>(f.columns), f.h = f.tiles ? 112.f : here.wide && !narrow ? 92.f : 68.f;
        struct One { int tab, rank; std::string title, name; Slot at; int n; };
        std::vector<One> all;
        for (const Thing& t : page_.things) {
            if (std::find(places.begin(), places.end(), t.place) == places.end() || !shows(t)) continue;
            int tab = 0;
            for (size_t i = 0; i < page_.tabs.size(); ++i) if (page_.tabs[i].id == t.tab) tab = static_cast<int>(i);
            all.push_back({tab, every ? 0 : t.rank, every || here.wide ? page_.tabs[static_cast<size_t>(tab)].text : t.group.empty() ? t.type : t.group, say(t.name), {t.place, t.index}, t.n});
        }
        if (!every && !here.wide)  // a wide card says itself what it is: one heading, sorted by rank. Else a heading has one rank: the lowest of its things
            for (One& a : all) for (const One& b : all) if (a.title == b.title) a.rank = std::min(a.rank, b.rank);
        if (!f.headed) for (One& a : all) a.title = here.text;
        std::sort(all.begin(), all.end(), [every, this](const One& a, const One& b) {
            if (order_ == O_COUNT && a.n != b.n) return a.n > b.n;
            if (order_ != O_KIND) return std::tie(a.name, a.at.place, a.at.index) < std::tie(b.name, b.at.place, b.at.index);
            return std::tie(every ? a.tab : a.rank, a.title, a.name, a.at.place, a.at.index) < std::tie(every ? b.tab : b.rank, b.title, b.name, b.at.place, b.at.index);
        });
        for (const One& o : all) {
            const bool fresh = f.titles.empty() || f.titles.back().first != o.title;
            if (fresh) f.titles.push_back({o.title, 0});
            ++f.titles.back().second;
            if (fresh || static_cast<int>(f.rows.back().size()) >= f.columns) f.rows.emplace_back(), f.under.push_back(static_cast<int>(f.titles.size()) - 1);
            f.rows.back().push_back(o.at);
        }
        // as many whole rows as there is room for with their headings, wherever it is turned to
        const auto high = [&f](int from, int n) {
            float y = 12.f;
            for (int r = from; r < std::min(from + n, static_cast<int>(f.rows.size())); ++r) y += f.h + 10.f + (!f.headed ? 0.f : r == from ? 36.f : f.under[static_cast<size_t>(r)] != f.under[static_cast<size_t>(r - 1)] ? 38.f : 0.f);
            return y;
        };
        const int rows = static_cast<int>(f.rows.size());
        f.seen = 6;
        const auto fits = [&](int n) { for (int r = 0; r == 0 || r + n <= rows; ++r) if (high(r, n) > f.at.h) return false; return true; };
        while (f.seen > 1 && !fits(f.seen)) --f.seen;
        f.first = std::clamp(f.first, 0, f.furthest());
    }
    void layCards(const Field& f) {
        float y = f.at.y + 12.f;
        int last = -1;
        for (int r = f.first; r < std::min(static_cast<int>(f.rows.size()), f.first + f.seen); ++r) {
            const int g = f.under[static_cast<size_t>(r)];
            if (f.headed && g != last) {
                const auto& [words, count] = f.titles[static_cast<size_t>(g)];
                shape_.heads.push_back({f.rows[static_cast<size_t>(r)].front().place, {f.at.x + 12.f, y + (last < 0 ? 0.f : 2.f), f.at.w - 24.f, 36.f}, words, count}), y += last < 0 ? 36.f : 38.f, last = g;
            }
            float x = f.at.x + 12.f;
            for (const Slot& s : f.rows[static_cast<size_t>(r)]) shape_.spots.push_back({P_SLOT, s, {x, y, f.w, f.h}}), x += f.w + 10.f;
            y += f.h + 10.f;
        }
    }
    void lay(const Field& f) {
        if (f.cards) return layCards(f);
        float y = f.at.y + 12.f;
        int last = -1;
        for (int r = f.first; r < std::min(static_cast<int>(f.rows.size()), f.first + f.seen); ++r) {
            const auto& row = f.rows[static_cast<size_t>(r)];
            const int p = row.front().place;
            if (p != last) shape_.heads.push_back({p, {f.at.x + 12.f, y + (last < 0 ? 0.f : 2.f), f.at.w - 24.f, 36.f}}), y += last < 0 ? 36.f : 38.f, last = p;
            float x = f.at.x + 12.f;
            for (const Slot& s : row) shape_.spots.push_back({P_SLOT, s, {x, y, f.w, f.h}}), x += f.w + 10.f;
            y += kStepY;
        }
    }
    void arrange() {
        const Field own = shape_.own, other = shape_.other;
        const int rowsFrom = rowsFirst_;
        shape_ = {};
        const float x0 = kCardX, y0 = kCardY;
        const Tab& here = page_.tabs[static_cast<size_t>(tab_)];
        std::vector<int> mine;
        for (size_t i = 0; i < page_.places.size(); ++i) if (onYou(page_.places[i])) mine.push_back(static_cast<int>(i));
        const int beyond = otherPlace(), quick = quickPlace();
        shape_.list = here.rows, shape_.second = beyond >= 0 && !here.rows;
        shape_.bare = !here.rows && !shape_.second && usedOnYou() == 0 && (quick < 0 || !used(quick));
        headSpots();
        tabs(x0 + kPad, y0 + 82.f);
        shape_.own = own, shape_.own.at = {x0 + kPad, y0 + 146.f, 830.f, kFieldH};
        if (here.rows) {
            for (size_t i = 0; i < page_.rows.size(); ++i) if (page_.rows[i].tab == here.id && (matches(page_.rows[i].name) || matches(page_.rows[i].sub))) shape_.rows.push_back(static_cast<int>(i));
            constexpr int kSeen = 6;
            rowsFirst_ = std::clamp(rowsFrom, 0, std::max(0, static_cast<int>(shape_.rows.size()) - kSeen));
            for (int i = 0; i < kSeen && rowsFirst_ + i < static_cast<int>(shape_.rows.size()); ++i)
                shape_.spots.push_back({P_SLOT, {kRows, shape_.rows[static_cast<size_t>(rowsFirst_ + i)]}, {x0 + kPad + 12.f, y0 + 158.f + 72.f * static_cast<float>(i), 800.f, 64.f}});
        } else {
            if (here.id != "all" && quick >= 0) mine.push_back(quick);
            rowsOf(shape_.own, mine, 6, 4);
            if (!shape_.bare) lay(shape_.own);
        }
        const Box right{x0 + kPad + 846.f, y0 + 146.f, 498.f, kFieldH};
        if (shape_.second) {
            shape_.other = other, shape_.other.at = {right.x, right.y, right.w, 344.f};
            rowsOf(shape_.other, {beyond}, 4, 3), lay(shape_.other);
            shape_.brief = {right.x, right.y + 356.f, right.w, kFieldH - 356.f};
        } else {
            shape_.details = right;
            buttons(right);
        }
        if (const Place* const q = place(quick)) {
            const float gap = 10.f, w = (kCardW - 2 * kPad - gap * static_cast<float>(q->slots - 1)) / static_cast<float>(std::max(1, q->slots));
            for (int i = 0; i < q->slots; ++i) shape_.spots.push_back({P_SLOT, {quick, i}, {x0 + kPad + static_cast<float>(i) * (w + gap), y0 + 146.f + kFieldH + 10.f, w, 92.f}});
        }
        if (menu_.of.there()) layMenu();
        if (ask_ != NOTHING) layAsk();
    }
    // From the right: the way out, your money, how much you carry, and for a section how its cards lie. The search has what is left, at most 300.
    void headSpots() {
        const float y = kCardY + 20.f;
        float right = kCardX + kCardW - kPad - 46.f;
        shape_.spots.push_back({P_CLOSE, {}, {right, y, 46.f, 46.f}});
        right -= 20.f + cashChip() + countChip();
        const Tab& here = page_.tabs[static_cast<size_t>(tab_)];
        if (!here.rows && here.id != "all") {
            shape_.spots.push_back({P_LIST, {}, {right - 56.f, y, 46.f, 46.f}}), shape_.spots.push_back({P_TILES, {}, {right - 104.f, y, 46.f, 46.f}});
            const float w = orderWide();
            shape_.spots.push_back({P_ORDER, {}, {right - 114.f - w, y, w, 46.f}}), right -= 114.f + w;
        }
        const float w = std::clamp(right - 10.f - (kCardX + kPad + 250.f), 150.f, 300.f);
        shape_.spots.push_back({P_SEARCH, {}, {right - 10.f - w, y, w, 46.f}});
    }
    static float orderWide() {  // as wide as its longest word, so that nothing moves when it is pressed
        float w = 0.f;
        for (int o = 0; o < kOrders; ++o) w = std::max(w, vhnote::wide(say(orderWord(o)), kLeast));
        return w + 66.f;
    }
    void tabs(float x, float y) {  // as they are; with long words narrower, then smaller
        const float room = kCardW - 2 * kPad;
        std::vector<float> w;
        struct Try { float pad, px; bool signs; };
        for (const Try& t : {Try{18.f, 22.f, true}, {14.f, 21.f, true}, {10.f, 20.f, true}, {15.f, 22.f, false}, {10.f, 21.f, false}, {8.f, 20.f, false}}) {
            const float pad = t.pad, px = t.px;
            shape_.tabPad = pad, shape_.tabPx = px, shape_.tabSigns = t.signs, w.clear();
            float all = 0.f;
            for (size_t i = 0; i < page_.tabs.size(); ++i) w.push_back(tabWide(static_cast<int>(i), pad, px)), all += w.back() + 6.f;
            if (all - 6.f <= room) break;
        }
        float all = -6.f;
        for (const float one : w) all += one + 6.f;
        const float least = std::min(1.f, room / std::max(1.f, all));
        for (size_t i = 0; i < w.size(); ++i) shape_.spots.push_back({P_TAB, {-1, static_cast<int>(i)}, {x, y, w[i] * least, 52.f}}), x += (w[i] + 6.f) * least;
    }
    float tabWide(int i, float pad, float px) const {
        const Tab& t = page_.tabs[static_cast<size_t>(i)];
        const int n = t.rows ? countOf(i) : 0;
        return vhnote::wide(say(t.text), px) + 2 * pad + (shape_.tabSigns ? 30.f : 0.f) + (n ? 8.f + vhnote::wide(std::to_string(n), kLeast) : 0.f);
    }
    void buttons(const Box& b) {
        const Thing* const t = thing(focus_);
        const Row* const r = row(focus_);
        const Box all{b.x + 20.f, b.y + b.h - 70.f, b.w - 40.f, 52.f};
        if (r) {
            if (r->acts.empty()) return;
            const float more = r->acts.size() > 1 ? moreWide() : 0.f;
            shape_.spots.push_back({P_MAIN, focus_, {all.x, all.y, all.w - (more > 0.f ? more + 10.f : 0.f), all.h}});
            if (more > 0.f) shape_.spots.push_back({P_MORE, focus_, {all.x + all.w - more, all.y, more, all.h}});
        } else if (t) {
            const float more = moreWide(), drop = page_.drop.empty() ? 0.f : 62.f;
            shape_.spots.push_back({P_MAIN, focus_, {all.x, all.y, all.w - more - 10.f - drop, all.h}});
            if (drop > 0.f) shape_.spots.push_back({P_DROP, focus_, {all.x + all.w - more - drop, all.y, 52.f, all.h}});
            shape_.spots.push_back({P_MORE, focus_, {all.x + all.w - more, all.y, more, all.h}});
        }
    }
    static float moreWide() { return vhnote::wide(say("More"), 22.f) + 40.f; }
    void layMenu() {
        float w = 330.f;
        for (const MenuLine& l : menu_.lines) w = std::max(w, vhnote::wide(say(l.text), 22.f) + (l.key.empty() ? 0.f : 22.f + vhnote::wide(say(l.key), kLeast)) + (l.why.empty() ? 0.f : 32.f) + 48.f);
        const float h = 20.f + 38.f + 46.f * static_cast<float>(menu_.lines.size());
        w = std::min(w, 620.f);
        const float x = std::clamp(menu_.x, kCardX + 12.f, kCardX + kCardW - w - 12.f), y = std::clamp(menu_.y, kCardY + 12.f, kCardY + kCardH - h - 12.f);
        shape_.menu = {x, y, w, h};
        for (size_t i = 0; i < menu_.lines.size(); ++i) shape_.spots.push_back({P_LINE, {-1, static_cast<int>(i)}, {x + 10.f, y + 48.f + 46.f * static_cast<float>(i), w - 20.f, 46.f}});
    }
    void layAsk() {
        const float mx = kCardX + kCardW / 2, my = kCardY + kCardH / 2;
        const auto spot = [&](int what, const Box& b) { shape_.spots.push_back({what, {}, b}); };
        if (ask_ == SPLIT) {
            const Box b{mx - 260.f, my - 175.f, 520.f, 350.f};
            shape_.ask = b;
            const float y = b.y + 26.f + 36.f + 26.f + 20.f, w = (b.w - 56.f - 10.f) / 2, low = b.y + b.h - 26.f - 52.f;
            spot(P_LESS, {mx - 77.f - 52.f, y, 52.f, 52.f}), spot(P_PLUS, {mx + 77.f, y, 52.f, 52.f});
            spot(P_ONE, {b.x + 28.f, low - 62.f, w, 52.f}), spot(P_HALF, {b.x + 38.f + w, low - 62.f, w, 52.f});
            spot(P_NO, {b.x + 28.f, low, w, 52.f}), spot(P_YES, {b.x + 38.f + w, low, w, 52.f});
            return;
        }
        const AskText q = askText();
        const float h = 28.f + 38.f * static_cast<float>(q.title.size()) + 8.f + 26.f * static_cast<float>(q.sub.size()) + 24.f + 52.f + 28.f;
        const Box b{mx - 300.f, my - h / 2, 600.f, h};
        shape_.ask = b;
        const float w = (b.w - 56.f - 12.f) / 2, low = b.y + b.h - 28.f - 52.f;
        spot(P_NO, {b.x + 28.f, low, w, 52.f}), spot(P_YES, {b.x + 40.f + w, low, w, 52.f});
    }

public:
    struct AskText { std::vector<std::string> title, sub; };
    AskText askText() const {  // of the question before something is dropped
        const Thing* const t = thing(askOf_);
        if (!t) return {};
        std::string name = say(t->name);
        if (t->n > 1) name += " (" + std::to_string(t->n) + ")";
        std::string q = say(page_.drop);
        if (const size_t at = q.find("{n}"); at != std::string::npos) q.replace(at, 3, name);
        return {vhnote::lines(q, 544.f, 27.f, 3), vhnote::lines(say(page_.dropSub), 544.f, kLeast, 4)};
    }
    float countChip() const { return 34.f + 22.f + 10.f + vhnote::wide(std::to_string(usedOnYou()) + " / " + std::to_string(slotsOnYou()), 22.f); }
    float cashChip() const { return 34.f + vhnote::wide(say("Cash"), kLeast) + 10.f + vhnote::wide(page_.cash, 22.f); }
    int rowsFirst() const { return rowsFirst_; }

private:
    // ---- what is chosen
    bool valid(const Slot& s) const {
        const bool list = page_.tabs[static_cast<size_t>(tab_)].rows;
        if (row(s)) return list && std::find(shape_.rows.begin(), shape_.rows.end(), s.index) != shape_.rows.end();
        const Place* const p = place(s.place);
        if (!p || s.index < 0) return false;
        if (p->quick) return s.index < p->slots;
        if (list || shape_.bare) return false;
        for (const Field* const f : {&shape_.own, &shape_.other}) for (const auto& r : f->rows) if (std::find(r.begin(), r.end(), s) != r.end()) return true;
        return false;
    }
    Slot firstOne() const {
        if (page_.tabs[static_cast<size_t>(tab_)].rows) return shape_.rows.empty() ? Slot{} : Slot{kRows, shape_.rows.front()};
        for (const Field* const f : {&shape_.own, &shape_.other}) for (const auto& r : f->rows) for (const Slot& s : r) if (thing(s)) return s;
        const int q = quickPlace();
        if (shape_.bare) return q >= 0 ? Slot{q, 0} : Slot{};
        return !shape_.own.rows.empty() ? shape_.own.rows.front().front() : q >= 0 ? Slot{q, 0} : Slot{};
    }
    void follow() {  // the chosen one comes into view
        arrange();
        for (Field* const f : {&shape_.own, &shape_.other})
            for (size_t r = 0; r < f->rows.size(); ++r)
                if (std::find(f->rows[r].begin(), f->rows[r].end(), focus_) != f->rows[r].end()) {
                    const int at = static_cast<int>(r);
                    f->first = at < f->first ? at : at >= f->first + f->seen ? at - f->seen + 1 : f->first;
                }
        if (focus_.place == kRows)
            for (size_t i = 0; i < shape_.rows.size(); ++i) if (shape_.rows[i] == focus_.index) {
                const int at = static_cast<int>(i);
                rowsFirst_ = at < rowsFirst_ ? at : at >= rowsFirst_ + 6 ? at - 5 : rowsFirst_;
            }
    }
    void found() {  // while somebody types: to the first one that matches
        arrange();
        if (page_.tabs[static_cast<size_t>(tab_)].rows) { if (!valid(focus_)) focus_ = firstOne(); return follow(); }
        const Thing* const on = thing(focus_);
        if (query_.empty() || (on && shows(*on))) return;
        const Thing* best = nullptr;
        for (const Thing& t : page_.things) if (shows(t) && (!best || std::pair(t.place, t.index) < std::pair(best->place, best->index))) best = &t;
        if (best) focus_ = {best->place, best->index}, follow();
    }
    void allTab() { for (size_t i = 0; i < page_.tabs.size(); ++i) if (page_.tabs[i].id == "all") tab_ = static_cast<int>(i); arrange(); }
    void turn(int to) {
        const int n = static_cast<int>(page_.tabs.size());
        tab_ = (to % n + n) % n, rowsFirst_ = 0, carry_ = {}, pinned_ = {};
        shape_.own.first = shape_.other.first = 0;
        arrange();
        const Tab& here = page_.tabs[static_cast<size_t>(tab_)];
        if (!valid(focus_) || here.rows) focus_ = firstOne();
        else if (here.id != "all") focus_ = firstOne();  // a section begins at its top
        follow();
    }
    void step(int dx, int dy) {  // to the next one in this direction. Up and down inside a field also turn its rows
        if (dy)
            for (Field* const f : {&shape_.own, &shape_.other})
                for (int r = 0; r < static_cast<int>(f->rows.size()); ++r) {
                    const auto& row = f->rows[static_cast<size_t>(r)];
                    const auto it = std::find(row.begin(), row.end(), focus_);
                    if (it == row.end() || r + dy < 0 || r + dy >= static_cast<int>(f->rows.size()) || shape_.list) continue;
                    const auto& next = f->rows[static_cast<size_t>(r + dy)];
                    focus_ = next[std::min(static_cast<size_t>(it - row.begin()), next.size() - 1)];
                    return follow();
                }
        if (dy && focus_.place == kRows)
            for (size_t i = 0; i < shape_.rows.size(); ++i)
                if (shape_.rows[i] == focus_.index && static_cast<int>(i) + dy >= 0 && i + static_cast<size_t>(dy) < shape_.rows.size()) { focus_.index = shape_.rows[i + static_cast<size_t>(dy)]; return follow(); }
        const Spot* on = nullptr;
        for (const Spot& s : shape_.spots) if (!on && s.what == P_SLOT && s.slot == focus_) on = &s;  // a card before its quick place
        if (!on) { focus_ = firstOne(); return follow(); }
        const float cx = on->at.x + on->at.w / 2, cy = on->at.y + on->at.h / 2;
        const Spot* best = nullptr;
        float least = 1e9f;
        for (const Spot& s : shape_.spots) {
            if (s.what != P_SLOT || s.slot == focus_) continue;
            // Between cards sideways only along the row or over to the other side; the quick places have the numbers, and their things a card.
            if (shape_.own.cards && (s.at.y > shape_.own.at.y + shape_.own.at.h || (dx && std::fabs(s.at.y - on->at.y) > 4.f && in(shape_.own.at, s.at.x + 1.f, s.at.y + 1.f) == in(shape_.own.at, on->at.x + 1.f, on->at.y + 1.f)))) continue;
            const float x = s.at.x + s.at.w / 2 - cx, y = s.at.y + s.at.h / 2 - cy;
            const float along = x * static_cast<float>(dx) + y * static_cast<float>(dy), beside = std::fabs(x * static_cast<float>(dy)) + std::fabs(y * static_cast<float>(dx));
            if (along < 4.f || (!dy && beside > along * 3.f + 40.f)) continue;
            if (const float v = along + beside * 2.2f; v < least) least = v, best = &s;
        }
        if (best) focus_ = best->slot, follow();
    }

    // ---- what is done
    void ask(Did d) { if (!page_.locked.empty() && d.verb != "row") return tell(page_.locked, WARN); did_.push_back(std::move(d)); }
    void move(const Slot& from, const Slot& to, int n) {
        const Thing* const t = thing(from);
        if (!t || (to.place == t->place && to.index >= t->index && to.index < t->index + std::max(1, t->room))) return;
        if (const char* const no = refuse(*t, to, n)) return tell(no, BAD);
        ask({"move", t->id, "", nameOf(to), n});
    }
    void main(const Slot& s) {
        if (const Row* const r = row(s)) { if (!r->acts.empty()) act(*r, r->acts.front()); return; }
        const Thing* const t = thing(s);
        if (!t) return;
        if (t->busy) return tell("Wait a moment, it is still on its way", WARN);
        if (!t->mainWhy.empty()) return tell(t->mainWhy, BAD);
        if (t->main.empty()) return void(carry_ = {t->place, t->index});  // nothing to do with it but to move it
        ask({"main", t->id, "", "", 1});
    }
    void act(const Row& r, const Act& a) { if (!a.why.empty()) return tell(a.why, BAD); did_.push_back({"row", r.id, a.id, r.tab, 1}); }
    void other(const Slot& s) {  // one press: to the other side, or what the large button does
        const Thing* const t = thing(s);
        if (!t) return;
        const int beyond = otherPlace();
        if (beyond < 0 || shape_.list) return main(s);
        std::vector<int> where;
        if (t->place != beyond) where.push_back(beyond);
        else for (size_t i = 0; i < page_.places.size(); ++i) if (!page_.places[i].other) where.push_back(static_cast<int>(i));
        const Slot to = placeFor(*t, where);
        if (!to.there()) return tell(refuse(*t, {where.front(), 0}, t->n) && t->size == LONG ? tooLong(*t) : "There is no free place left", BAD);
        move(s, to, t->n);
    }
    void quick(const Slot& s, int n) {
        const int q = quickPlace();
        const Thing* const t = thing(s);
        if (t && q >= 0 && n < page_.places[static_cast<size_t>(q)].slots && !(t->place == q && t->index == n)) move(s, {q, n}, t->n);
    }
    void quickAny(const Slot& s) {  // out of the menu: the first free one that takes it, else the first that takes it at all
        const int q = quickPlace();
        const Thing* const t = thing(s);
        if (!t || q < 0) return;
        for (const bool empty : {true, false})
            for (int i = 0; i < page_.places[static_cast<size_t>(q)].slots; ++i)
                if ((!empty || !thing({q, i})) && !refuse(*t, {q, i}, t->n)) return move(s, {q, i}, t->n);
        tell("This place is for something else", BAD);
    }
    void askSplit(const Slot& s, const Slot& to) {
        const Thing* const t = thing(s);
        if (!t || t->n < 2) return;
        ask_ = SPLIT, askOf_ = {t->place, t->index}, askTo_ = to, amount_ = (t->n + 1) / 2, yes_ = true;
    }
    void askDrop(const Slot& s) {
        const Thing* const t = thing(s);
        if (!t || page_.drop.empty()) return;
        if (!page_.locked.empty()) return tell(page_.locked, WARN);
        if (t->story) return tell("This belongs to a story or a job. It cannot be dropped", BAD);
        if (!t->keep.empty()) return tell(t->keep, BAD);
        if (t->busy) return tell("Wait a moment, it is still on its way", WARN);
        ask_ = DROP, askOf_ = {t->place, t->index}, yes_ = false;
    }
    void agree() {
        const int what = std::exchange(ask_, NOTHING);
        const Slot of = std::exchange(askOf_, {});
        const Thing* const t = thing(of);
        if (!t) return;
        if (what == DROP) return ask({"drop", t->id, "", "", t->n});
        if (askTo_.there()) return move(of, askTo_, amount_);
        if (amount_ >= t->n) return;
        const Place* const p = place(t->place);  // beside it, else wherever there is room on you
        for (int i = 0; p && !p->quick && i < p->slots; ++i) if (!thing({t->place, i})) return move(of, {t->place, i}, amount_);
        for (size_t k = 0; k < page_.places.size(); ++k)
            if (onYou(page_.places[k])) for (int i = 0; i < page_.places[k].slots; ++i) if (!thing({static_cast<int>(k), i}) && !refuse(*t, {static_cast<int>(k), i}, amount_)) return move(of, {static_cast<int>(k), i}, amount_);
        tell("There is no free place left", BAD);
    }
    void change(int by) { if (const Thing* const t = thing(askOf_)) amount_ = std::clamp(amount_ + by, 1, t->n); }
    void openMenu(const Slot& s, float x, float y, int at) {
        menu_ = {};
        const auto line = [&](const char* id, const std::string& text, const char* key, const std::string& why = {}, bool danger = false) { menu_.lines.push_back({id, text, key, why, danger}); };
        if (const Row* const r = row(s)) {
            for (const Act& a : r->acts) menu_.lines.push_back({"act:" + a.id, a.text, "", a.why, a.danger});
        } else if (const Thing* const t = thing(s)) {
            const Place* const p = place(t->place);
            if (!t->main.empty()) line("main", t->main, pad_ ? "A" : "Enter", t->mainWhy);
            if (const Place* const o = place(otherPlace())) line("other", t->place == otherPlace() ? "Take with you" : o->name, "Y");
            line("move", "Move it", pad_ ? "X" : "Space");
            if (p && !p->quick) line("quick", "Quick place 1 to 6", pad_ ? "" : "1-6");
            if (t->n > 1) line("split", "Split", pad_ ? "" : "T");
            for (const Act& a : t->acts) menu_.lines.push_back({"act:" + a.id, a.text, "", a.why, a.danger});
            if (!page_.drop.empty()) line("drop", "Drop", pad_ ? "" : "Del", t->story ? "This belongs to a story or a job. It cannot be dropped" : t->keep, true);
            if (pad_) line("sort", "Sort", "");
        }
        if (menu_.lines.empty()) return;
        menu_.of = s, menu_.x = x, menu_.y = y, menu_.at = std::clamp(at, 0, static_cast<int>(menu_.lines.size()) - 1);
    }
    void menuBeside(const Slot& s) {  // by a key: beside the thing
        for (const Spot& p : shape_.spots) if (p.what == P_SLOT && p.slot == s) return openMenu(s, p.at.x + std::min(p.at.w, 260.f) + 10.f, p.at.y, 0);
    }
    void run(int n) {
        if (n < 0 || n >= static_cast<int>(menu_.lines.size())) return;
        const MenuLine l = menu_.lines[static_cast<size_t>(n)];
        const Slot of = menu_.of;
        menu_ = {};
        if (!l.why.empty()) return tell(l.why, BAD);
        const Thing* const t = thing(of);
        if (l.id == "main") main(of);
        else if (l.id == "other") other(of);
        else if (l.id == "move") { if (t) { const Slot of_{t->place, t->index}; allTab(), carry_ = of_, focus_ = of_, follow(); } }  // the free places stand only there
        else if (l.id == "quick") quickAny(of);
        else if (l.id == "split") askSplit(of, {});
        else if (l.id == "drop") askDrop(of);
        else if (l.id == "sort") sort();
        else if (l.id.rfind("act:", 0) == 0) {
            const std::string id = l.id.substr(4);
            if (const Row* const r = row(of)) did_.push_back({"row", r->id, id, r->tab, 1});
            else if (t) ask({"act", t->id, id, "", 1});
        }
    }
    void sort() { page_.sort.empty() ? ask({"sort", "", "", "", 0}) : tell(page_.sort, WARN); }

    // ---- keys
    void key(const Press& p) {
        pad_ = p.pad();
        if (typing_ && typed(p)) return;
        bool held = false;
        const int k = keyOf(p, &held);
        if (!k || (p.again && !held)) return;
        const int dx = k == B_LEFT ? -1 : k == B_RIGHT ? 1 : 0, dy = k == B_UP ? -1 : k == B_DOWN ? 1 : 0;
        const bool enter = k == B_ENTER || k == B_A;
        if (drag_.on) return void(k == B_BACK ? letGo() : void());  // the mouse has it; Esc puts it back
        if (ask_ != NOTHING) {
            if (k == B_BACK) ask_ = NOTHING, askOf_ = {};
            else if (enter) { if (ask_ == DROP && !yes_) ask_ = NOTHING, askOf_ = {}; else agree(); }
            else if (ask_ == SPLIT && (dx || dy)) change(dx ? dx : -dy);
            else if (ask_ == SPLIT && k == B_PAGE_UP) change(10);
            else if (ask_ == SPLIT && k == B_PAGE_DOWN) change(-10);
            else if (ask_ == DROP && dx) yes_ = dx > 0;
            return arrange();
        }
        if (menuOpen()) {
            const int n = static_cast<int>(menu_.lines.size());
            if (k == B_BACK || k == B_MENU) menu_ = {};
            else if (dy) menu_.at = (menu_.at + dy + n) % n;
            else if (enter) run(menu_.at);
            return arrange();
        }
        if (k >= B_1) { if (!carry_.there()) quick(focus_, k - B_1); return arrange(); }
        const Thing* const t = thing(focus_);
        switch (k) {
            case B_UP: case B_DOWN: case B_LEFT: case B_RIGHT: step(dx, dy); break;
            case B_MOVE:
                if (carry_.there()) putDown();
                else if (t && !t->busy) carry_ = {t->place, t->index};
                break;
            case B_ENTER: carry_.there() ? putDown() : main(focus_); break;
            case B_A:
                if (carry_.there()) putDown();
                else if (row(focus_)) main(focus_);
                else if (t) menuBeside(focus_);
                break;
            case B_BACK:
                if (carry_.there()) focus_ = carry_, carry_ = {}, follow();
                else if (!query_.empty()) query_.clear();
                else out_ = true;
                break;
            case B_OTHER: if (!carry_.there()) other(focus_); break;
            case B_MENU: if (!carry_.there()) menuBeside(focus_); break;
            case B_SPLIT: if (!carry_.there()) askSplit(focus_, {}); break;
            case B_DROP: if (!carry_.there()) askDrop(focus_); break;
            case B_SORT: if (!carry_.there()) sort(); break;
            case B_SEARCH: typing_ = true, carry_ = {}; break;
            case B_BEFORE: turn(tab_ - 1); break;
            case B_AFTER: turn(tab_ + 1); break;
            case B_PAGE_UP: for (int i = 0; i < 3; ++i) step(0, -1); break;
            case B_PAGE_DOWN: for (int i = 0; i < 3; ++i) step(0, 1); break;
            case B_FIRST: if (const Slot s = firstOne(); s.there()) focus_ = s, follow(); break;
            default: break;
        }
        arrange();
    }
    void putDown() {
        const Slot from = std::exchange(carry_, {});
        if (const Thing* const t = thing(from)) move(from, focus_, t->n);
    }
    bool typed(const Press& p) {  // true: the search has it
        if (p.vk == 0x1B) query_.clear(), typing_ = false;
        else if (p.vk == 0x0D) typing_ = false;
        else if (p.vk == 0x08) textcore::dropLastLetter(query_);
        else if (p.pad() || (p.vk >= 0x21 && p.vk <= 0x28) || p.vk == 0x09) return typing_ = false, false;  // an arrow leads into what was found
        else if (p.text.empty()) return true;
        else if (query_.size() + p.text.size() <= 36 && !(query_.empty() && p.text == " ")) query_ += p.text;
        return found(), arrange(), true;
    }

    // ---- the mouse
    const Spot* spotAt(float x, float y) const {
        for (auto it = shape_.spots.rbegin(); it != shape_.spots.rend(); ++it) {
            if (ask_ != NOTHING && it->what < P_LESS) continue;  // the question lies over everything
            if (ask_ == NOTHING && menuOpen() && it->what != P_LINE && in(shape_.menu, x, y)) continue;
            if (in(it->at, x, y)) return &*it;
        }
        return nullptr;
    }
    static bool onCard(float x, float y) { return in({kCardX, kCardY, kCardW, kCardH}, x, y); }
    void mouse(const Input& in_) {
        const bool known = in_.mx > -0.5f || in_.my > -0.5f, moved = known && (in_.mx != lastX_ || in_.my != lastY_);
        const Spot* const there = known ? spotAt(in_.mx, in_.my) : nullptr;
        const Spot under = there ? *there : Spot{-1, {}, {}};  // a copy: arrange() lays all of them anew
        if (in_.click || in_.right || (moved && lastX_ > -0.5f)) pad_ = false;
        lastX_ = in_.mx, lastY_ = in_.my;
        if (drag_.from.there()) return dragged(in_, known);
        if (moved && ask_ == NOTHING && !carry_.there() && there) {
            if (under.what == P_LINE) menu_.at = under.slot.index;
            else if (under.what == P_SLOT && !menuOpen() && under.slot != focus_ && !(pinned_.there() && pinned_ == focus_)) focus_ = under.slot, arrange();  // what was clicked stays chosen on the way to its buttons
        }
        if (in_.wheel && ask_ == NOTHING && !menuOpen()) wheel(in_);
        if (in_.right) return rightClick(under, in_);
        if (in_.click) click(under, in_);
    }
    void rightClick(const Spot& s, const Input& in_) {
        if (ask_ != NOTHING) return void((ask_ = NOTHING, askOf_ = {}));
        if (carry_.there()) return void(carry_ = {});
        menu_ = {};
        if (s.what != P_SLOT || (!thing(s.slot) && !row(s.slot))) return;
        focus_ = s.slot, openMenu(s.slot, in_.mx + 8.f, in_.my + 8.f, 0);
    }
    void click(const Spot& s, const Input& in_) {
        if (ask_ != NOTHING) {
            switch (s.what) {
                case P_LESS: change(-1); break;
                case P_PLUS: change(1); break;
                case P_ONE: amount_ = 1; break;
                case P_HALF: if (const Thing* const t = thing(askOf_)) amount_ = (t->n + 1) / 2; break;
                case P_NO: ask_ = NOTHING, askOf_ = {}; break;
                case P_YES: agree(); break;
                default: break;
            }
            return;
        }
        if (menuOpen()) {
            if (s.what == P_LINE) return run(s.slot.index);
            if (in(shape_.menu, in_.mx, in_.my)) return;
            menu_ = {};
            if (s.what != P_SLOT) return;
        }
        typing_ = s.what == P_SEARCH;
        switch (s.what) {
            case P_TAB: return turn(s.slot.index);
            case P_MAIN: return main(focus_);
            case P_DROP: return askDrop(focus_);
            case P_ORDER: order_ = (order_ + 1) % kOrders; return follow();
            case P_TILES: case P_LIST: asList_ = s.what == P_LIST; return follow();
            case P_CLOSE: out_ = true; return;
            case P_MORE: return openMenu(focus_, s.at.x - 160.f, s.at.y - 330.f, 0);
            case P_SLOT: break;
            default: return;
        }
        if (carry_.there()) { focus_ = s.slot; return putDown(); }
        focus_ = s.slot;
        const Thing* const t = thing(s.slot);
        pinned_ = t || row(s.slot) ? s.slot : Slot{};
        if (!t) return;
        if (in_.ctrl) return other(s.slot);
        if (t->busy) return tell("Wait a moment, it is still on its way", WARN);
        drag_ = {{t->place, t->index}, s.slot, in_.mx, in_.my, in_.mx, in_.my, false};
    }
    void dragged(const Input& in_, bool known) {
        if (!known) return letGo();  // the pointer is not ours any more: it stays where it was
        drag_.x = in_.mx, drag_.y = in_.my;
        if (!drag_.on && std::hypot(drag_.x - drag_.x0, drag_.y - drag_.y0) > kDragFrom) drag_.on = true;
        const Spot* const under = spotAt(drag_.x, drag_.y);
        drag_.over = under && under->what == P_SLOT && under->slot.place != kRows ? under->slot : Slot{};
        if (in_.down) return;
        const Drag d = std::exchange(drag_, {});
        const Thing* const t = thing(d.from);
        if (!t) return;
        if (!d.on) {  // a press in one place
            const bool twice = lastUp_ == t->id && now_ - lastUpAt_ < kTwice;
            lastUp_ = twice ? std::string() : t->id, lastUpAt_ = now_;
            if (twice) other(d.from);
            return;
        }
        lastUp_.clear();
        if (d.over.there()) {
            if (in_.shift && t->n > 1 && d.over != d.from) {
                if (const char* const no = refuse(*t, d.over, 1)) return tell(no, BAD);
                return askSplit(d.from, d.over);
            }
            return move(d.from, d.over, t->n);
        }
        if (!onCard(d.x, d.y)) askDrop(d.from);  // beside the window
    }
    void wheel(const Input& in_) {
        if (shape_.list && in(shape_.own.at, in_.mx, in_.my)) rowsFirst_ -= in_.wheel;
        else if (in(shape_.own.at, in_.mx, in_.my)) shape_.own.first = std::clamp(shape_.own.first - in_.wheel, 0, shape_.own.furthest());
        else if (shape_.second && in(shape_.other.at, in_.mx, in_.my)) shape_.other.first = std::clamp(shape_.other.first - in_.wheel, 0, shape_.other.furthest());
        arrange();
    }

    Page page_ = {"", "", "", {{"all", "All", "", "", "", false}}, {}, {}, {}, "", "", "", "", ""};
    Shape shape_;
    Slot focus_, pinned_, carry_, lands_, askOf_, askTo_;
    Drag drag_;
    Menu menu_;
    std::vector<Did> did_;
    std::string query_, said_, lastUp_;
    int tab_ = 0, ask_ = NOTHING, amount_ = 1, order_ = O_KIND, saidTone_ = GOOD, rowsFirst_ = 0;
    float age_ = 0.f, landed_ = 9.f, saidFor_ = 0.f, lastX_ = -1.f, lastY_ = -1.f;
    uint64_t now_ = 0, lastUpAt_ = 0;
    bool asList_ = false, typing_ = false, yes_ = false, pad_ = false, out_ = false;
};

// Where the layout lies in a window that is WIDE times as wide as high: at the right edge, 96 from it, less where larger letters need the room.
inline vhlaunchui::Fit bagFit(float wide, float size) {
    vhlaunchui::Fit f = vhlaunchui::fitFor(wide, 1);
    const float layout = 1.f / f.kx, w = kCardW * size / kW, edge = std::min(96.f / kW, layout - w - 20.f / kW);  // in widths of the layout
    f.kx *= size, f.ky *= size;
    f.ox = (layout - edge) * f.kx / size - f.kx * (kCardX + kCardW) / kW;
    f.oy = 0.5f - f.ky * 0.5f;
    f.snap = false;
    return f;
}
}  // namespace vhbag
