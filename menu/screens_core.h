// Screens of our own (2026-12-24): a shop, a cash machine or a counter of a mod over the whole picture, either over the game's own
// screen while that one is open, or by itself where the game has none. What the mods write for it: docs/lua-api.md, "Screens".
//
// In here is everything that can be decided without the game: whether one may open, when it has to go, the pages, where each thing
// stands (the six looks), the keys and the mouse, the basket. menu/screens_look.h draws it, menu/screens.inc is the game's side.
// No Windows and no natives: tests/screenstest.cpp runs all of it and tools/screens_preview.cpp draws it.
//
// Rules, whatever a mod does:
//   - never in a mission, never while the game asks something; gone at once by danger, a scene, the end of the player or of the mod,
//   - nothing counts in the first quarter of a second of a page, and nobody presses what is out of view,
//   - what costs money or cannot be undone can have a question ("confirm"); a dangerous one starts on Cancel,
//   - a function of a mod may take its screen away while it runs: after each call the screen is looked up again.
// Places are pixels of a layout of 1920 x 1080; the caller fits that into the window (launch_look.h).
#pragma once
#include "bag_core.h"
#include "phone_core.h"
#include "screens_scene.h"

#include <cstdlib>
#include <functional>
#include <memory>

namespace vhscreen {
using vhnote::Box;
using vhnote::kH;
using vhnote::kW;
using vhnote::say;

enum Look { SHELF, CASE, MIRROR, MACHINE, COUNTER, HALL, kLooks, BAG = 100 };  // BAG: the inventory (bag_core.h), a window of its own with other rules
inline const char* lookWord(int look) {
    static const char* const kWords[kLooks] = {"shelf", "case", "mirror", "machine", "counter", "hall"};
    return look == BAG ? "bag" : look >= 0 && look < kLooks ? kWords[look] : "";
}
inline int lookOf(const std::string& word) {
    for (int i = 0; i < kLooks; ++i) if (word == lookWord(i)) return i;
    return word == "bag" ? static_cast<int>(BAG) : -1;
}
enum Kind { SHOPS, MACHINES, PLACES, kKinds };  // each has a switch of its own
inline int kindOf(const std::string& over) { return over.empty() ? PLACES : over == "atm" ? MACHINES : SHOPS; }

// How much of the picture one takes. The player chooses it for all of them ("Shop windows"); W_DESIGNED: each as it was made.
enum Window { W_DESIGNED, W_CARD, W_STRIP, W_FULL, kWindows };
inline const char* windowWord(int w) {
    static const char* const kWords[kWindows] = {"", "card", "strip", "full"};
    return w >= 0 && w < kWindows ? kWords[w] : "";
}
inline int windowOf(const std::string& word) {
    for (int i = 0; i < kWindows; ++i) if (word == windowWord(i)) return i;
    return -1;
}

enum Why { CLOSED, MISSION, DANGER, GONE, SCENE, OFF };
inline const char* whyWord(int why) {
    static const char* const kWords[] = {"closed", "mission", "danger", "gone", "scene", "off"};
    return why >= CLOSED && why <= OFF ? kWords[why] : "closed";
}

// ---- what a mod gives ---------------------------------------------------------------------------------------------------------
struct Bar {
    std::string name;
    float value = 0.f, was = -1.f;  // 0 to 1; was: what you have now, below 0: nothing to compare with
};
constexpr int kEmpty = vhphone::Item::INPUT + 1;  // a kind only screens have: a sign, a sentence and perhaps a button in place of the page
constexpr int kEmptyAct = 1000;                    // the "act" of its button: no item of a page has that number
struct Item : vhphone::Item {
    std::string price, oldPrice, tag, group;
    std::string lock;              // the reason why it cannot be bought
    int count = -1, most = 99;     // -1: it has no count
    bool counts = false;           // there is a function for its count
    bool slides = false;           // where on it the pointer is counts, also while it is held: on_slide
    bool moves = false;            // it can be dragged to the place of another one that moves
    int sign = -1;                 // kEmpty: its icon, -1: that of the screen
    std::string word;              // kEmpty: the words on its button
    std::vector<Bar> bars;
    // in a hall: on the stage at this place (w 0: no), in the strip at the left, the one large button; bare: the mod has drawn it on the stage
    Box spot;
    bool rail = false, main = false, bare = false;
    bool thing() const { return kind == ROW && (!picture.empty() || !price.empty() || count >= 0 || !bars.empty()); }
    bool button() const { return act >= 0 || !open.empty(); }
    bool focus() const { return button() || counts || (thing() && !lock.empty()); }
    const std::string& refusal() const { return lock.empty() ? why : lock; }
};
struct Group {
    std::string id, text, right, open;  // open: the page it leads to; without one it only sorts the items of this page
    bool chosen = false;
    int act = -1;
};
struct Line { std::string text, right; int count = 0; std::string sub; };  // sub: "2 x $4", quietly behind it
struct Basket {
    bool there = false, pays = false;  // pays: there is a function
    std::vector<Line> lines;
    std::string total, why, confirm, button;
};
struct Person { std::string name, says; };
struct Rail { bool there = false; std::string title, sub, sign; std::vector<Line> lines; };  // the strip at the left of a hall
struct Receipt {
    std::string title, total, text;
    std::vector<Line> lines;
    bool there = false;
    std::string print() const {  // to know it again
        std::string s = title + '\n' + total + '\n' + text;
        for (const Line& l : lines) s += '\n' + l.text + '\t' + l.right + '\t' + std::to_string(l.count);
        return s;
    }
};
struct Page {
    std::string title, sub, right;  // right: at the right of the head, what you have in your wallet
    std::vector<Item> items;
    std::vector<Group> groups;
    Basket basket;
    Person person;
    Receipt receipt;
    vhhall::Scene scene;  // of a hall
    Rail rail;
    bool paper = false;           // a bill, a letter: dark on paper in every skin
    std::shared_ptr<vhbag::Page> bag;  // of the look BAG: all there is of it
    float left = 0.f, all = 0.f;  // a question with a time: so many seconds are left of all; all 0: it waits
};
enum Did { D_ITEM, D_COUNT, D_PAY, D_GROUP, D_RECEIPT, D_MOVE, D_SLIDE };  // what was pressed: its number, and a direction or the new count
struct Def {
    std::string key, name, place, over;  // over: the game's screen it lies on
    int look = SHELF, icon = vhphone::I_BAG;
    int window = W_DESIGNED;             // what its mod made it for; W_FULL: it needs the whole picture, whatever the player chose
    bool question = false;               // it stands for a question of the panels: it comes over no other question and not over the phone
    uint32_t colour = 0x55817B;          // 0xRRGGBB
    std::function<bool(const std::string& path, Page& out)> fill;         // false: it has nothing to show now
    std::function<std::string(int did, int index, int value)> press;      // the answer: what the player is told, often nothing
    std::function<void(int why)> closed;
    std::function<vhbag::Answer(const vhbag::Did& did)> act;               // of a BAG, in place of press: what the player wants done
    bool hidden = false;                 // while the police want the player it stays, as long as no officer sees them
    bool anytime = false;                // a tool: it also opens while the player drives, fights or is wanted, and stays then
    int kind() const { return kindOf(over); }
    int shown(int choice) const { return look == BAG ? W_CARD : window == W_FULL || look == HALL ? W_FULL : choice > W_DESIGNED && choice < kWindows ? choice : window == W_STRIP ? W_STRIP : W_CARD; }
};

// ---- the moment ---------------------------------------------------------------------------------------------------------------
struct Signs {
    uint64_t now = 0;                              // ms
    bool all = true, on[kKinds] = {true, true, true};
    bool emergency = false;                        // the file that keeps every page of ours away
    bool menu = false, mission = false, question = false;
    bool asked = false, phone = false;             // a panel asks the player something already; the phone is in their hand
    const char* scene = nullptr;                   // what it is; null: none
    const char* danger = nullptr;
    const char* wanted = nullptr;                  // the police want the player. SEEN: an officer has them in sight
    bool seen = true, front = true;                // FRONT: the game is the window in front
    std::function<int(const std::string&)> shown;  // is this screen of the game open? 1 yes, 0 no, -1 cannot tell
    bool held = false;                             // a key or a button is down
    int window = W_DESIGNED;                       // what the player chose for all of them
    float size = 1.f;                              // and how large the letters of the small windows are
};
enum Key { K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_BACK, K_PLUS, K_MINUS, K_NEXT, K_PAGE_UP, K_PAGE_DOWN, K_FIRST, K_LAST, K_GROUP_BEFORE, K_GROUP_AFTER, K_0 = 50 };
struct Input {
    std::vector<int> keys;
    float mx = -1.f, my = -1.f;  // px of the layout; below 0: not known
    bool click = false, back = false;  // the buttons of the mouse that went down
    int wheel = 0;               // notches, up is positive
    // for a BAG: the keys as they are, and what is held
    std::vector<vhbag::Press> raw;
    bool known = false, down = false, shift = false, ctrl = false;
};

// ---- where things stand ---------------------------------------------------------------------------------------------------------
enum SpotKind { S_ITEM, S_MINUS, S_PLUS, S_GROUP, S_PAY, S_TAKE, S_LEAVE, S_YES, S_NO, S_RECEIPT };
enum Area { A_GROUPS, A_FIRST, A_SECOND, A_BASKET, A_HEAD, A_ASK };
struct Spot {
    int what = S_ITEM, index = 0, area = A_FIRST;
    Box at;
    bool shown = true;
    int number = 0;  // the digit that chooses it, 0: none
    int line = 0, lines = 0;  // of a long text only these rows (small windows)
    int more = 0;    // a group out of view, reached by the narrow button at this end of the groups: -1 left, 1 right (small windows)
    bool focus() const { return what == S_ITEM || what == S_GROUP || what == S_PAY || what == S_TAKE; }  // S_TAKE: the button under the large thing of a case
};
struct Row { std::vector<int> items; float top = 0.f, h = 0.f; int line = 0, lines = 0; };
struct Flow {        // items under each other, or cards side by side; shown from the row FIRST on, whole rows only
    Box at;
    std::vector<Row> rows;
    int first = 0, last = -1;  // the rows in view
    float cell = 0.f;          // how wide one of those side by side is (small windows)
    float all() const { return rows.empty() ? 0.f : rows.back().top + rows.back().h; }
};
enum Form { F_ROW, F_CARD, F_THUMB, F_KEY, F_MATTER, F_INFO, F_LINE, F_BRIEF, F_GOOD, F_TILE, F_OFFER, F_READ };  // how an item is drawn; from F_LINE on: in the small windows
struct HeadShape {  // of a small window
    Box at, tile, text, right;
    std::vector<std::string> title, sub;
    float px = 33.f;     // the size of the title
    bool under = false;  // what you have stands under the title
};
namespace small { struct StageShape { float top = 0.f, bars = 0.f, lock = 0.f, h = 0.f, pic = 0.f, take = 0.f; int columns = 1; bool against = false; }; }  // of the large thing of a case; pic: how wide
struct Plan {
    Box panel;                   // the ground everything stands on; of a mirror only one side
    Box groups, stage, bars, person, basket, says, rail, strip;  // w 0: not there
    Flow flow[2];
    int form[2] = {F_ROW, F_ROW};
    std::vector<Spot> spots;
    bool tabs = false;           // the groups stand side by side
    int window = W_FULL;
    // the small windows only (screens_plan.h)
    HeadShape head;
    small::StageShape large;
    Box foot, aside, about;      // aside: the field with what is read; about: the line under the goods, about the one you are at
    float tall = 0.f;            // how high the part between head and foot is
};
constexpr float kHead = 104.f, kFoot = 1016.f, kEdge = 64.f, kGap = 20.f;
constexpr float kPanelX = 1196.f;  // a mirror's page begins here

inline bool numbered(int look) { return look != SHELF; }  // a digit chooses; on a shelf it is the count

inline float textTall(const std::string& s, float w, float px, float step, size_t most) { return static_cast<float>(vhnote::lines(say(s), w, px, most).size()) * step; }
// Nothing here, refused, closed: a sign, under it what is the matter, under that perhaps what to do about it. All in the middle.
struct EmptyShape { std::vector<std::string> name, sub; float px = 27.f, step = 34.f, button = 0.f, h = 0.f; };
constexpr float kEmptyDisc = 84.f;
inline EmptyShape emptyOf(const Item& i, float w) {
    EmptyShape o;
    const auto rows = [](const std::string& s, float wide, float px, size_t most) { return s.empty() ? std::vector<std::string>{} : vhnote::lines(say(s), wide, px, most); };
    const float in = std::min(w - 24.f, 560.f);
    o.name = rows(i.text, in, o.px, 5);
    if (o.name.size() > 2) o.px = 22.f, o.step = 30.f, o.name = rows(i.text, in, o.px, 6);  // more than a heading
    o.sub = rows(i.refusal().empty() ? i.sub : i.refusal(), in, 21.f, 6);
    if (i.button()) o.button = std::min(in, std::max(200.f, vhnote::wide(say(i.word.empty() ? "Go on" : i.word), 24.f) + 56.f));
    o.h = 26.f + kEmptyDisc + 18.f + static_cast<float>(o.name.size()) * o.step + static_cast<float>(o.sub.size()) * 28.f + (o.button > 0.f ? 20.f + 58.f : 0.f) + 26.f;
    return o;
}
inline Box emptyButton(const EmptyShape& o, const Box& b) { return {b.x + (b.w - o.button) / 2, b.y + o.h - 26.f - 58.f, o.button, 58.f}; }

inline float heightOf(const Item& i, int form, float w) {
    if (i.kind == kEmpty) return emptyOf(i, w).h;
    if (form == F_CARD) return i.picture.empty() ? 176.f : 296.f;
    if (form == F_THUMB) return i.sub.empty() || !i.picture.empty() ? 88.f : 92.f;
    switch (i.kind) {
        case Item::HEAD: return (i.sub.empty() ? 108.f : 138.f) - (i.right.empty() ? 56.f : 0.f);
        case Item::SECTION: return 56.f;
        case Item::TEXT: return textTall(i.text, w - 8.f, 22.f, 31.f, 16) + 18.f;
        case Item::BAR: return 66.f;
        case Item::CHART: return 190.f;
        case Item::CARD: return 98.f + static_cast<float>((i.fields.size() + 1) / 2) * 58.f + 14.f;
        default: break;
    }
    if (form == F_KEY) return 112.f;
    if (form == F_MATTER) return i.sub.empty() ? 82.f : 98.f;
    return i.kind == Item::STEP || !i.sub.empty() ? 82.f : 70.f;
}

// The rows of a flow. Items of the form that stands side by side fill a row; everything else has a row of its own.
inline void fillFlow(Flow& f, const Page& p, const std::vector<int>& items, int form, float cell) {
    f.rows.clear();
    const auto side = [&](const Item& i) { return (form == F_CARD && i.thing()) || (form == F_KEY && i.focus() && i.kind != Item::STEP && i.kind != kEmpty); };
    const int most = cell > 0.f ? std::max(1, static_cast<int>((f.at.w + kGap) / (cell + kGap))) : 1;
    float y = 0.f;
    for (const int n : items) {
        const Item& i = p.items[static_cast<size_t>(n)];
        const int as = form == F_CARD && !i.thing() ? F_ROW : form == F_THUMB && !i.thing() ? F_ROW : form;
        const float w = side(i) ? (f.at.w - kGap * static_cast<float>(most - 1)) / static_cast<float>(most) : f.at.w;
        const float h = heightOf(i, as, w) + (side(i) ? kGap : 10.f);
        if (side(i) && !f.rows.empty() && static_cast<int>(f.rows.back().items.size()) < most && side(p.items[static_cast<size_t>(f.rows.back().items.front())])) {
            Row& r = f.rows.back();
            r.items.push_back(n), r.h = std::max(r.h, h), y = r.top + r.h;
            continue;
        }
        f.rows.push_back({{n}, y, h});
        y += h;
    }
}
inline int lastFrom(const Flow& f, int first) {  // the last row that is whole in view; at least the first one
    int last = first;
    while (last + 1 < static_cast<int>(f.rows.size()) && f.rows[static_cast<size_t>(last) + 1].top + f.rows[static_cast<size_t>(last) + 1].h - f.rows[static_cast<size_t>(first)].top <= f.at.h + 12.f) ++last;
    return last;
}
inline int lastFirst(const Flow& f) {  // the furthest row a view can begin with, so that the end stands at the bottom
    int i = static_cast<int>(f.rows.size()) - 1;
    while (i > 0 && f.rows.back().top + f.rows.back().h - f.rows[static_cast<size_t>(i) - 1].top <= f.at.h + 12.f) --i;
    return std::max(0, i);
}

constexpr float kNameWide = 170.f;  // the name before what somebody says, on a page of a hall without a stage
// What of a hall stands neither in a list nor in the head: the buttons of the strip at the left, of the stage, and of the bar under it.
inline void hall(Plan& o, const Page& p, const std::vector<int>& items) {
    std::vector<int> rail, bar;
    for (const int n : items) {
        const Item& i = p.items[static_cast<size_t>(n)];
        if (i.rail && !p.scene.deck()) rail.push_back(n);
        else if (!p.scene.there) continue;
        else if (i.spot.w > 0.f) o.spots.push_back({S_ITEM, n, A_FIRST, {o.stage.x + i.spot.x, o.stage.y + i.spot.y, i.spot.w, i.spot.h}, true, 0});
        else bar.push_back(n);
    }
    const float h = 56.f;
    float y = o.rail.y + o.rail.h - 16.f - static_cast<float>(rail.size()) * (h + 8.f) + 8.f;
    for (const int n : rail) o.spots.push_back({S_ITEM, n, A_BASKET, {o.rail.x + 16.f, y, o.rail.w - 32.f, h}, true, 0}), y += h + 8.f;
    // the bar: as wide as their words, the large one at the right; when it gets too much they share the room
    float all = 0.f;
    std::vector<float> w;
    for (const int n : bar) {
        const Item& i = p.items[static_cast<size_t>(n)];
        const float words = std::max(vhnote::wide(say(i.text), i.main ? 27.f : 23.f), vhnote::wide(say(i.refusal().empty() ? i.sub : i.refusal()), 17.f)) + (i.right.empty() ? 0.f : vhnote::wide(say(i.right), 21.f) + 18.f);
        w.push_back(std::clamp(words + 74.f, i.main ? 240.f : 104.f, 420.f) + (i.kind == Item::STEP ? 160.f : 0.f)), all += w.back();
    }
    const float gaps = 12.f * static_cast<float>(bar.empty() ? 0 : bar.size() - 1), least = std::min(1.f, (o.strip.w - gaps) / std::max(1.f, all));
    float x = o.strip.x, right = o.strip.x + o.strip.w;
    int number = 0;
    for (size_t k = 0; k < bar.size(); ++k) {
        const Item& i = p.items[static_cast<size_t>(bar[k])];
        const float wide = w[k] * least;
        Box at{x, o.strip.y + 4.f, wide, o.strip.h - 12.f};
        if (i.main) at.x = right -= wide, right -= 12.f;
        else x += wide + 12.f;
        if (i.kind == Item::STEP && i.act >= 0 && i.why.empty()) {
            const float m = 48.f, ty = at.y + (at.h - m) / 2;
            o.spots.push_back({S_PLUS, bar[k], A_SECOND, {at.x + at.w - 12.f - m, ty, m, m}, true, 0});
            o.spots.push_back({S_MINUS, bar[k], A_SECOND, {at.x + at.w - 12.f - 2 * m - 96.f, ty, m, m}, true, 0});
        }
        o.spots.push_back({S_ITEM, bar[k], A_SECOND, at, true, i.focus() && number < 9 ? ++number : 0});
    }
}

constexpr float kDeckHead = 104.f, kDeckFoot = 58.f;
inline float deckPill(const Page& p) { return p.right.empty() ? 0.f : std::min(260.f, vhnote::wide(say(p.right), 20.f) + 56.f); }
// Where everything of a page stands. FIRST: the rows the two flows begin with. CHOSEN: the group that counts, -1: there are none.
inline Plan plan(const Page& p, int look, int chosen, const int (&first)[2], int bigOne) {
    Plan o;
    const bool groups = !p.groups.empty(), basket = p.basket.there, person = !p.person.name.empty() || !p.person.says.empty();
    const float top = kHead + 24.f, bottom = kFoot - 20.f;
    o.panel = {0.f, 0.f, kW, kH};
    std::vector<int> a, b;
    const auto second = [look](const Item& i) { return look == CASE ? !i.thing() : look == MACHINE ? i.focus() : look == COUNTER ? !i.focus() : false; };
    std::vector<int> heads;  // a heading stands where the first thing under it stands
    bool compared = false;   // something of this page has bars
    for (int n = 0; n < static_cast<int>(p.items.size()); ++n) {
        const Item& i = p.items[static_cast<size_t>(n)];
        if (chosen >= 0 && !i.group.empty() && i.group != p.groups[static_cast<size_t>(chosen)].id) continue;
        compared = compared || !i.bars.empty();
        if (i.kind == Item::SECTION) { heads.push_back(n); continue; }
        std::vector<int>& to = second(i) ? b : a;
        to.insert(to.end(), heads.begin(), heads.end()), heads.clear(), to.push_back(n);
    }
    (b.empty() ? a : b).insert((b.empty() ? a : b).end(), heads.begin(), heads.end());  // nothing under it
    const auto flow = [&](int which, const Box& at, int form, const std::vector<int>& items, float cell) {
        o.flow[which].at = at, o.form[which] = form;
        fillFlow(o.flow[which], p, items, form, cell);
    };
    if (look == HALL && p.scene.there && p.scene.deck()) {  // a card of glass over the game: the head and the foot are ours, the room between them the mod's
        const float w = std::clamp(p.scene.deckW, 760.f, 1600.f), h = std::clamp(p.scene.deckH, 200.f, 820.f);
        o.panel = {(kW - w) / 2, (kH - h - kDeckHead - kDeckFoot) / 2, w, h + kDeckHead + kDeckFoot};
        o.stage = {o.panel.x, o.panel.y + kDeckHead, w, h};
        o.strip = {o.panel.x + 24.f, o.stage.y + h - 86.f, w - 48.f, 86.f};
        if (groups) o.groups = {o.panel.x + 218.f, o.panel.y + 22.f, w - 218.f - 90.f - deckPill(p), 64.f}, o.tabs = true;
    } else if (look == HALL) {  // the stage has one size, so that a mod can draw for it
        o.rail = {32.f, top - 6.f, 304.f, bottom - top + 10.f};
        o.stage = {360.f, 184.f, vhhall::kWide, vhhall::kTall};
        if (groups) o.groups = {360.f, 116.f, vhhall::kWide, 58.f}, o.tabs = true;
        o.strip = {360.f, 916.f, vhhall::kWide, 86.f};
        if (!p.scene.there) {  // a page to read and to choose from: a list where else the stage is
            std::vector<int> list;
            for (const int n : a) if (!p.items[static_cast<size_t>(n)].rail) list.push_back(n);
            Box at{o.stage.x + 24.f, o.stage.y + 20.f, o.stage.w - 48.f, bottom - o.stage.y - 24.f};
            if (person) {  // as tall as its words, up to four lines
                const float tall = 34.f + 30.f * static_cast<float>(std::max<size_t>(1, vhnote::lines(say(p.person.says), at.w - 44.f - kNameWide, 22.f, 4).size()));
                o.says = {at.x, at.y, at.w, tall}, at.y += tall + 16.f, at.h -= tall + 16.f;
            }
            o.stage.h = bottom - o.stage.y;
            fillFlow(o.flow[0] = {at, {}, 0, -1}, p, list, F_MATTER, 0.f), o.form[0] = F_MATTER;
        }
    }
    Box body{kEdge, top, kW - 2 * kEdge, bottom - top};
    if (look == MIRROR) o.panel = {kPanelX, 0.f, kW - kPanelX, kH}, body = {kPanelX + 36.f, top, kW - kPanelX - 72.f, bottom - top};
    const auto cutTop = [](Box& from, float h) { const Box out{from.x, from.y, from.w, h}; from.y += h + 16.f, from.h -= h + 16.f; return out; };
    const auto cutBottom = [](Box& from, float h) { from.h -= h + 16.f; return Box{from.x, from.y + from.h + 16.f, from.w, h}; };
    if (person && look != COUNTER && look != HALL) o.says = cutTop(body, 64.f);
    if (look == SHELF) {
        if (groups) o.groups = {body.x, body.y, 268.f, body.h}, body.x += 296.f, body.w -= 296.f;
        if (basket) o.basket = {body.x + body.w - 416.f, body.y, 416.f, body.h}, body.w -= 444.f;
        flow(0, body, F_CARD, a, 280.f);
    } else if (look == CASE) {
        if (groups) o.groups = cutTop(body, 58.f), o.tabs = true;
        const bool side = basket || compared || !b.empty();  // else the large thing has the whole width beside the list
        Box left{body.x, body.y, side ? 440.f : 620.f, body.h}, right{body.x + body.w - (side ? 560.f : -28.f), body.y, side ? 560.f : 0.f, body.h};
        o.stage = {left.x + left.w + 28.f, body.y, right.x - left.x - left.w - 56.f, body.h};
        if (basket) o.basket = cutBottom(right, 132.f);
        const size_t bars = bigOne >= 0 ? p.items[static_cast<size_t>(bigOne)].bars.size() : 0;
        if (bars) o.bars = cutTop(right, 74.f + static_cast<float>(std::min<size_t>(bars, 7)) * 56.f);
        flow(0, left, F_THUMB, a, 0.f);
        flow(1, right, F_ROW, b, 0.f);
    } else if (look == MIRROR) {
        if (groups) o.groups = cutTop(body, 58.f), o.tabs = true;
        if (basket) o.basket = cutBottom(body, 132.f);
        flow(0, body, F_THUMB, a, 0.f);
    } else if (look == MACHINE) {
        body = {kW / 2 - 560.f, body.y, 1120.f, body.h};
        if (o.says.w > 0.f) o.says.x = body.x, o.says.w = body.w;
        if (groups) o.groups = cutTop(body, 58.f), o.tabs = true;
        if (basket) o.basket = cutBottom(body, 132.f);
        flow(1, body, F_KEY, b, 540.f);
        flow(0, {body.x + 32.f, body.y + 24.f, body.w - 64.f, body.h}, F_INFO, a, 0.f);
        // the glass is as high as what it says, at most half of the machine; the keys have the rest
        const float want = a.empty() ? 0.f : o.flow[0].all() + 38.f, room = std::max(body.h * 0.5f, body.h - o.flow[1].all() - 16.f);
        const float glass = std::min(want, room);
        if (glass > 0.f) o.stage = {body.x, body.y, body.w, glass}, o.flow[0].at.h = glass - 48.f, o.flow[1].at.y += glass + 16.f, o.flow[1].at.h -= glass + 16.f;
    } else if (look == COUNTER) {
        if (person) {  // as high as what they say
            const float words = p.person.says.empty() ? 0.f : textTall(p.person.says, 420.f, 25.f, 35.f, 11) + 54.f;
            o.person = {body.x, body.y, 520.f, std::min(body.h, 422.f + words)}, body.x += 548.f, body.w -= 548.f;
        }
        if (groups) o.groups = cutTop(body, 58.f), o.tabs = true;
        if (basket) o.basket = cutBottom(body, 132.f);
        Box left = body, right{};
        if (!b.empty() && !a.empty()) right = {body.x + body.w * 0.52f + 14.f, body.y, body.w * 0.48f - 14.f, body.h}, left.w = body.w * 0.52f - 14.f;
        else if (a.empty()) right = body, left.w = 0.f;
        flow(0, left, F_MATTER, a, 0.f);
        flow(1, right, F_INFO, b, 0.f);
    }

    // the spots: what the pointer and the focus can be on
    const bool deck = look == HALL && p.scene.there && p.scene.deck();
    if (deck) o.spots.push_back({S_LEAVE, 0, A_HEAD, {o.panel.x + o.panel.w - 70.f, o.panel.y + 27.f, 46.f, 46.f}, true, 0});
    else o.spots.push_back({S_LEAVE, 0, A_HEAD, {o.panel.x + 16.f, 16.f, 76.f, 72.f}, true, 0});
    if (groups && !o.tabs) {
        const float h = std::min(64.f, o.groups.h / static_cast<float>(p.groups.size()));
        for (size_t i = 0; i < p.groups.size(); ++i) o.spots.push_back({S_GROUP, static_cast<int>(i), A_GROUPS, {o.groups.x, o.groups.y + h * static_cast<float>(i), o.groups.w, h - 6.f}, true, 0});
    } else if (groups) {
        // side by side, as many as there is room for, the chosen one among them
        std::vector<float> w;
        for (const Group& g : p.groups) w.push_back(std::min(320.f, vhnote::wide(say(g.text) + (g.right.empty() ? "" : "  " + say(g.right)), 22.f) + 44.f));
        size_t from = 0;
        const size_t at = static_cast<size_t>(std::max(0, chosen));
        const auto span = [&](size_t f, size_t l) { float s = 0.f; for (size_t i = f; i <= l; ++i) s += w[i] + 8.f; return s; };
        while (from < at && span(from, std::min(at + 1, w.size() - 1)) > o.groups.w) ++from;
        float x = o.groups.x;
        for (size_t i = 0; i < w.size(); ++i) {
            const bool in = i >= from && x + w[i] <= o.groups.x + o.groups.w + 0.5f;
            o.spots.push_back({S_GROUP, static_cast<int>(i), A_GROUPS, {in ? x : i < from ? o.groups.x - 400.f : o.groups.x + o.groups.w + 400.f, o.groups.y, w[i], o.groups.h - 8.f}, in, 0});
            if (i >= from) x += w[i] + 8.f;
        }
    }
    if (look == HALL) hall(o, p, a);
    const int digits = look == MACHINE ? 1 : 0;  // the flow whose items have the digits
    int number = 0;
    for (int which = 0; which < 2; ++which) {
        Flow& f = o.flow[which];
        if (f.rows.empty()) continue;
        f.first = std::clamp(first[which], 0, lastFirst(f));
        f.last = lastFrom(f, f.first);
        const bool sided = o.form[which] == F_CARD || o.form[which] == F_KEY;
        for (int r = 0; r < static_cast<int>(f.rows.size()); ++r) {
            const Row& row = f.rows[static_cast<size_t>(r)];
            const bool shown = r >= f.first && r <= f.last;
            const float cell = o.form[which] == F_CARD ? 280.f : 540.f;
            const int most = std::max(1, static_cast<int>((f.at.w + kGap) / (cell + kGap)));
            for (size_t k = 0; k < row.items.size(); ++k) {
                const Item& i = p.items[static_cast<size_t>(row.items[k])];
                const bool side = sided && (o.form[which] == F_CARD ? i.thing() : i.focus() && i.kind != Item::STEP && i.kind != kEmpty);
                const float w = side ? (f.at.w - kGap * static_cast<float>(most - 1)) / static_cast<float>(most) : f.at.w;
                const Box at{f.at.x + (side ? static_cast<float>(k) * (w + kGap) : 0.f), f.at.y + row.top - f.rows[static_cast<size_t>(f.first)].top, w, row.h - (side ? kGap : 10.f)};
                Spot s{S_ITEM, row.items[k], which ? A_SECOND : A_FIRST, at, shown, 0};
                if (i.focus() && i.kind != kEmpty && numbered(look) && which == digits && number < 9) s.number = ++number;
                if (i.count >= 0 && i.counts && i.refusal().empty()) {  // its two buttons come first, so that a click finds them
                    const float m = side ? 46.f : 44.f, y = side ? at.y + at.h - m - 14.f : at.y + (at.h - m) / 2;
                    const float right = at.x + at.w - 14.f;
                    o.spots.push_back({S_PLUS, s.index, s.area, {right - m, y, m, m}, shown, 0});
                    o.spots.push_back({S_MINUS, s.index, s.area, {right - 2 * m - 54.f, y, m, m}, shown, 0});
                } else if (i.kind == Item::STEP && i.act >= 0 && i.why.empty()) {
                    const float m = 44.f, y = at.y + (at.h - m) / 2;
                    o.spots.push_back({S_PLUS, s.index, s.area, {at.x + at.w - 14.f - m, y, m, m}, shown, 0});
                    o.spots.push_back({S_MINUS, s.index, s.area, {at.x + at.w - 14.f - 2 * m - 190.f, y, m, m}, shown, 0});
                }
                o.spots.push_back(s);
            }
        }
    }
    if (basket && (p.basket.pays || !p.basket.why.empty())) {
        const Box& k = o.basket;
        const Box at = look == SHELF ? Box{k.x + 24.f, k.y + k.h - 92.f, k.w - 48.f, 68.f} : Box{k.x + k.w - 276.f, k.y + (k.h - 72.f) / 2, 252.f, 72.f};
        o.spots.push_back({S_PAY, 0, A_BASKET, at, true, 0});
    }
    if (look == CASE && bigOne >= 0) {
        const Item& i = p.items[static_cast<size_t>(bigOne)];
        if (i.button() && i.refusal().empty()) o.spots.push_back({S_TAKE, 0, A_BASKET, {o.stage.x + 32.f, o.stage.y + o.stage.h - 92.f, o.stage.w - 64.f, 68.f}, true, 0});
    }
    return o;
}

}  // namespace vhscreen
#include "screens_plan.h"
namespace vhscreen {

// ---- the screens and the one that is open ---------------------------------------------------------------------------------------
class Screens {
public:
    static constexpr size_t kMost = 192;    // of all mods together
    static constexpr float kGuard = 0.25f, kRefresh = 1.f, kSaid = 3.2f;
    static constexpr uint64_t kLetGo = 700, kGameGoes = 2600, kGoneFor = 200, kUnreadable = 1500;  // ms
    enum Phase { SHUT, UP, LETS_GO, WAITS };  // LETS_GO: until no key is down; WAITS: the game's own is asked to go

    bool add(Def d) {
        if (d.key.empty() || !d.fill || d.look < 0 || (d.look >= kLooks && d.look != BAG)) return false;
        for (Def& o : defs_) if (o.key == d.key) {
            if (key_ == d.key && o.over != d.over) moved_ = true;  // it is another place now: it goes with the next tick
            return o = std::move(d), sinceFill_ = kRefresh, true;
        }
        if (defs_.size() >= kMost) return false;
        defs_.push_back(std::move(d));
        return true;
    }
    void remove(const std::string& ofKey) {  // its mod ends or takes it away: nothing of it is called any more
        const std::string key = ofKey;
        defs_.erase(std::remove_if(defs_.begin(), defs_.end(), [&](const Def& d) { return d.key == key; }), defs_.end());
        if (key_ == key) why_ = GONE, end();
    }
    const Def* def(const std::string& key) const {
        for (const Def& d : defs_) if (d.key == key) return &d;
        return nullptr;
    }
    size_t count() const { return defs_.size(); }

    // ---- open and shut
    static bool police(const Def& d, const Signs& s) { return s.wanted && (s.seen || !d.hidden); }  // it has to go because of them
    // Null: it may open now. Else the reason, in words for the author and the log.
    // ALONE: a test of the mod shows it, without the game's own screen under it.
    static const char* refuses(const Def& d, const Signs& s, bool alone = false) {
        if (s.emergency) return "the file VINCO_NoLaunch.txt keeps every page away";
        if (!s.all) return "screens of the mods are switched off";
        if (d.look != BAG && !s.on[d.kind()]) return d.kind() == SHOPS ? "screens for shops are switched off" : d.kind() == MACHINES ? "screens for cash machines are switched off" : "screens for other places are switched off";
        if (s.menu) return "the menu is open";
        if (s.mission) return "a mission runs";
        if (s.question) return "the game asks something";
        if (s.scene) return s.scene;
        if (s.danger) return s.danger;
        if (police(d, s)) return s.wanted;
        if (d.look == BAG && !s.front) return "the game is not in front";
        if (d.question && !alone && s.phone) return "the phone is open";
        if (d.question && !alone && s.asked) return "somebody asks something already";
        if (!alone && !d.over.empty() && (!s.shown || s.shown(d.over) != 1)) return "the game's own screen is not open";
        return nullptr;
    }
    bool open(const std::string& key, const std::string& path, const Signs& s, std::string* why, bool alone = false) {
        const auto no = [why](const char* text) { return why ? void(*why = text) : void(), false; };
        const Def* const d = def(key);
        if (!d) return no("there is no such screen");
        if (phase_ == UP && key_ == key) return leave_ = false, wants({key, path, alone}), true;  // it is open: it turns to that page. Closed a
                                                                                           // moment ago by the same mod: then it stays
        if (phase_ == UP && def(key_) && (ownerOf(key_) != ownerOf(key) || (d->question && partOf(key_) != partOf(key)))) return no("another screen is open");  // a question pushes nothing of another part away
        if (phase_ == LETS_GO || phase_ == WAITS) return no("the last screen is still closing");
        if (const char* const reason = refuses(*d, s, alone)) return no(reason);
        wants({key, path, alone});
        return true;
    }
    void close(const std::string& key) {  // by the mod; with the next tick, never inside of its function
        if (key_ == key && phase_ == UP) leave_ = true;
        else if (want_.key == key) unseen_.push_back(key);  // open() said yes and nobody has seen it yet: its end is told all the same
        if (want_.key == key) want_ = {};
    }
    void refresh(const std::string& key) { if (key_ == key) sinceFill_ = kRefresh; }
    void shutNow(int why) { if (phase_ == UP) shut(why); else if (phase_ != SHUT) end(); }
    void drop(const std::string& key) { if (key_ == key) end(); if (want_.key == key) want_ = {}; forget(key); }  // at once, and nobody is told
    void actedNow() { sinceAct_ = 0.f; }

    // ---- one frame
    // True: ours lets the game's screen go now, press its key (once).
    bool tick(float dt, const Signs& s, const Input& in) {
        now_ = s.now;
        age_ += dt, sinceFill_ += dt, sinceAct_ += dt, saidFor_ = std::max(0.f, saidFor_ - dt), move_ = std::min(1.f, move_ + dt / 0.18f);
        bool press = false;
        if (choice_ != s.window || size_ != s.size) {  // chosen anew, also while one is open
            choice_ = s.window, size_ = s.size, tall_ = 0.f;
            if (phase_ == UP) arrange(), follow();
        }
        if (phase_ == LETS_GO && (!s.held || s.now - since_ > kLetGo)) phase_ = WAITS, since_ = s.now, press = true;
        else if (phase_ == WAITS) {
            const int up = s.shown ? s.shown(over_) : 0;
            if (up == 0 || s.now - since_ > kGameGoes) {
                left_.tried = true, left_.gone = up == 0, left_.ms = static_cast<int>(s.now - since_), left_.over = over_, ++left_.times;
                tell(why_), end();
            }
        }
        for (const std::string& key : std::exchange(unseen_, {})) tellClosed(key, CLOSED);
        if (phase_ == UP) watch(s);
        if (phase_ == UP && std::exchange(leave_, false)) leave(s);
        if (!want_.key.empty() && (phase_ == SHUT || phase_ == UP)) {
            const Want w = std::exchange(want_, {});
            const Def* const d = def(w.key);
            if (d && phase_ == UP && key_ == w.key) {
                if (path() != w.path) paths_ = w.path.empty() ? Paths{{"", {}, {}}} : Paths{{"", {}, {}}, {w.path, {}, {}}}, turned();
                else sinceFill_ = kRefresh;
            } else if (d && !refuses(*d, s, w.alone)) {
                if (phase_ == UP) shut(CLOSED);
                if (phase_ == SHUT) begin(w, s);
            } else if (d) {
                tellClosed(w.key, reasonOf(s));  // it was promised with this moment, and the moment has passed
            }
        }
        if (phase_ != UP) return press;
        if (sinceFill_ >= kRefresh && ask_.empty()) refill(false);
        if (phase_ == UP) bag_.pass(dt);
        if (phase_ == UP) input(in);
        return press;
    }

    Phase phase() const { return phase_; }
    bool up() const { return phase_ != SHUT; }              // something of ours lies over the picture
    bool blocks() const { return phase_ == UP || phase_ == LETS_GO; }  // the game gets no key; not while it is told to close its own
    const std::string& key() const { return key_; }
    const Def* current() const { return def(key_); }
    std::string path() const { return paths_.empty() ? "" : paths_.back().path; }
    const Page& page() const { return page_; }
    const Plan& plan() const { return plan_; }
    int group() const { return group_; }
    int big() const { return big_; }                        // the thing a case shows large
    const Spot* focus() const { return phase_ == UP ? spotOf(focus_) : nullptr; }
    const std::string& asks() const { return ask_; }
    bool asksDanger() const { return askDanger_; }
    bool asksYes() const { return askYes_; }
    bool receipt() const { return page_.receipt.there && page_.receipt.print() != seenReceipt_; }
    const vhbag::Window& bag() const { return bag_; }       // of the look BAG
    std::string said() const { return saidFor_ > 0.f ? said_ : std::string(); }
    bool saidBad() const { return saidBad_; }
    float arrived() const { return move_; }
    float sceneMs() const { return static_cast<float>(now_ - sceneAt_); }  // how long the stage has been running
    uint64_t now() const { return now_; }
    float timeLeft() const { return page_.all > 0.f ? std::clamp((page_.left - sinceFill_) / page_.all, 0.f, 1.f) : -1.f; }  // below 0: it waits
    bool actedLately() const { return sinceAct_ < 3.f; }   // what the player holds now may come from the mod
    size_t depth() const { return paths_.size(); }
    struct Left { bool tried = false, gone = false; int ms = 0, times = 0; std::string over; };
    const Left& left() const { return left_; }              // how the game's own screen took it, for the log and the release test
    // for the pointer and the tests: the spots of a question and of a receipt lie over everything
    std::vector<Spot> spots() const {
        if (!ask_.empty()) {
            const AskShape a = askOf(plan_, ask_, size_);
            return {{S_NO, 0, A_ASK, a.no, true, 0}, {S_YES, 0, A_ASK, a.yes, true, 0}};
        }
        if (const Def* const d = receipt() ? def(key_) : nullptr) return {{S_RECEIPT, 0, A_ASK, receiptOf(plan_, page_, *d, size_).ok, true, 0}};
        return plan_.spots;
    }
    struct Drag { int index = -1, over = -1; float dx = 0.f, dy = 0.f; };
    Drag drag() const { return dragLive_ ? Drag{drag_, dragOver_, lastX_ - dragX_, lastY_ - dragY_} : Drag{}; }
    int window() const { return plan_.window; }             // W_CARD, W_STRIP or W_FULL: how the open one stands there
    float size() const { return plan_.window == W_FULL ? 1.f : size_; }
    static constexpr float kMidX = kW / 2;

private:
    struct Mark { int what = S_ITEM, index = -1; };
    struct Place { std::string path; Mark focus; int first[2]; };
    using Paths = std::vector<Place>;
    struct Want { std::string key, path; bool alone = false; };
    int drag_ = -1, dragOver_ = -1;
    float dragX_ = 0.f, dragY_ = 0.f;
    bool dragLive_ = false;

    void forget(const std::string& key) { unseen_.erase(std::remove(unseen_.begin(), unseen_.end(), key), unseen_.end()); }
    void wants(Want w) {  // the one that was to come before it never does, and its mod hears so
        if (!want_.key.empty() && want_.key != w.key && !(phase_ == UP && key_ == want_.key)) unseen_.push_back(want_.key);
        forget(w.key), want_ = std::move(w);
    }
    static std::string ownerOf(const std::string& key) { return key.substr(0, key.find(':')); }
    static std::string partOf(const std::string& key) {  // "better-life:home.window1": the part of a bundle writes its name in front
        const size_t at = key.find(':'), dot = at == std::string::npos ? at : key.find('.', at);
        return dot == std::string::npos ? ownerOf(key) : key.substr(0, dot);
    }
    static int reasonOf(const Signs& s) { return s.emergency || !s.all ? OFF : s.menu ? CLOSED : s.mission ? MISSION : s.danger || s.wanted ? DANGER : s.question || s.scene ? SCENE : GONE; }

    void begin(const Want& w, const Signs& s) {
        const std::string& path = w.path;
        bag_.begin();
        key_ = w.key, over_ = w.alone ? "" : def(w.key)->over, phase_ = UP, since_ = s.now, seen_ = s.now, why_ = CLOSED;
        paths_ = {{"", {}, {}}};
        if (!path.empty()) paths_.push_back({path, {}, {}});
        leave_ = false, groupId_.clear(), seenReceipt_.clear(), said_.clear(), saidFor_ = 0.f, move_ = 0.f, lastX_ = lastY_ = -1.f, sinceAct_ = 99.f;
        turned();
    }
    void end() {  // nothing of it is left; the caller of tick() sees blocks() false and gives everything back
        key_.clear(), over_.clear(), phase_ = SHUT, leave_ = moved_ = false, paths_.clear(), page_ = {}, plan_ = {}, ask_.clear(), focus_ = {}, said_.clear(), saidFor_ = 0.f, seenReceipt_.clear();
    }
    void tellClosed(const std::string& key, int why) {
        const Def* const d = def(key);
        if (!d || !d->closed) return;
        const auto closed = d->closed;  // a copy: it may take itself away
        closed(why);
    }
    void tell(int why) { tellClosed(std::string(key_), why); }
    void shut(int why) {  // at once, the game's own stays as it is
        const std::string key = key_;
        why_ = why;
        end();
        tellClosed(key, why);
    }
    void watch(const Signs& s) {  // has it to go?
        const Def* const d = def(key_);
        if (!d) return end();
        if (moved_) return shut(GONE);
        if (s.emergency || !s.all || (d->look != BAG && !s.on[d->kind()])) return shut(OFF);
        if (s.danger || police(*d, s)) return shut(DANGER);
        if (d->look == BAG && !s.front) return shut(CLOSED);  // nobody is looking at it, and what was being dragged stays where it was
        if (s.mission) return shut(MISSION);
        if (s.question || s.scene) return shut(SCENE);
        if (s.menu) return shut(CLOSED);
        if (over_.empty()) return;
        const int up = s.shown ? s.shown(over_) : -1;
        if (up == 1) seen_ = s.now;
        else if (s.now - seen_ > (up == 0 ? kGoneFor : kUnreadable)) shut(GONE);  // it blinks, or cannot be read for a moment
    }
    void leave(const Signs& s) {  // the player or the mod is done: the game's own goes too
        if (over_.empty()) return shut(CLOSED);
        why_ = CLOSED, phase_ = LETS_GO, since_ = s.now, ask_.clear();
    }

    // ---- the page
    void turned() { drag_ = -1, dragLive_ = false, tall_ = 0.f, age_ = 0.f, typedFor_ = -1, ask_.clear(), refill(true); }
    void refill(bool fresh) {
        sinceFill_ = 0.f;
        const Def* const d = def(key_);
        if (!d || paths_.empty()) return;
        const std::string key = key_, at = paths_.back().path;
        const auto fill = d->fill;
        Page p;
        const bool hall = d->look == HALL;
        const bool on = focus_.what == S_ITEM && focus_.index >= 0 && focus_.index < static_cast<int>(page_.items.size());
        const std::string wasText = !fresh && on ? page_.items[static_cast<size_t>(focus_.index)].text : std::string();
        const bool good = fill(at, p);
        if (key_ != key || phase_ != UP || paths_.empty()) return;  // it went while it was asked
        if (!good) {
            p = {};
            p.title = def(key_)->name;
        }
        if (def(key_)->look == BAG) {
            if (p.bag) bag_.take(std::move(*p.bag)), p.bag.reset();
            return page_ = std::move(p), arrange();
        }
        if (p.items.size() > 200) p.items.resize(200);
        if (p.groups.size() > 24) p.groups.resize(24);
        if (fresh || !page_.scene.there || p.scene.clock != page_.scene.clock) sceneAt_ = now_;
        page_ = std::move(p);
        if (!page_.receipt.there) seenReceipt_.clear();
        group_ = -1;
        for (size_t i = 0; i < page_.groups.size(); ++i) if (page_.groups[i].chosen) group_ = static_cast<int>(i);
        for (size_t i = 0; i < page_.groups.size() && group_ < 0; ++i) if (!groupId_.empty() && page_.groups[i].id == groupId_) group_ = static_cast<int>(i);
        if (group_ < 0 && !page_.groups.empty() && page_.groups[0].open.empty()) group_ = 0;  // groups that lead to pages: this may be the page in front of them
        if (!hall || !page_.scene.there) nothingHere();  // a stage is never blank: between two rounds it may stand without a button
        if (fresh) focus_ = paths_.back().focus;
        if (hall) hallFocus(wasText);
        arrange();
        if (!spotOf(focus_)) focus_ = nearestTo(focus_);
        arrange();
        if (fresh) follow();
    }
    // In a hall buttons come and go with each round. The focus stays on what it was on; when that is gone it goes to the large button,
    // else to the first of the bar, so that Enter alone plays a round. A new page begins with the large button.
    void hallFocus(const std::string& wasText) {
        if (focus_.what != S_ITEM) return;
        const int n = static_cast<int>(page_.items.size());
        const auto item = [&](int i) -> const Item& { return page_.items[static_cast<size_t>(i)]; };
        if (!wasText.empty()) {
            if (focus_.index < n && item(focus_.index).text == wasText && item(focus_.index).focus()) return;
            for (int i = 0; i < n; ++i) if (item(i).focus() && item(i).text == wasText) { focus_.index = i; return; }
        } else if (focus_.index >= 0) {
            return;  // back on a page: where it was
        }
        int large = -1, bar = -1, first = -1;
        for (int i = 0; i < n; ++i) {
            const Item& t = item(i);
            if (!t.focus() || t.rail) continue;
            if (t.main && large < 0) large = i;
            if (!t.main && t.spot.w <= 0.f && bar < 0) bar = i;
            if (first < 0) first = i;
        }
        const bool lost = !wasText.empty();
        if (large >= 0 && (lost || item(large).refusal().empty())) focus_.index = large;
        else if (lost && bar >= 0) focus_.index = bar;
        else if (first >= 0) focus_.index = first;
    }
    // A page, or the group that is open, without a single thing on it says so: it never stands there blank.
    void nothingHere() {
        const bool sorts = group_ >= 0 && page_.groups[static_cast<size_t>(group_)].open.empty();
        const auto here = [&](const Item& i) { return !sorts || i.group.empty() || i.group == page_.groups[static_cast<size_t>(group_)].id; };
        if (std::any_of(page_.items.begin(), page_.items.end(), here)) return;
        if (page_.basket.there && !page_.basket.lines.empty() && !sorts) return;
        Item t;
        t.kind = kEmpty, t.text = sorts ? "Nothing in this part right now" : "Nothing here right now";
        if (sorts) t.group = page_.groups[static_cast<size_t>(group_)].id;
        page_.items.push_back(std::move(t));
    }
    void arrange() {
        const Def* const d = def(key_);
        if (!d || paths_.empty()) return;
        const int look = d->look;
        if (look == BAG) return plan_ = {}, plan_.window = W_CARD, void(plan_.panel = {vhbag::kCardX, vhbag::kCardY, vhbag::kCardW, vhbag::kCardH});
        const auto big = [&](int i) { return i >= 0 && i < static_cast<int>(page_.items.size()) && page_.items[static_cast<size_t>(i)].thing(); };
        if (look != CASE) big_ = -1;
        else if (focus_.what == S_ITEM && big(focus_.index)) big_ = focus_.index;
        else if (!big(big_)) {
            big_ = -1;
            for (int i = 0; i < static_cast<int>(page_.items.size()) && big_ < 0; ++i) if (big(i)) big_ = i;
        }
        Place& at = paths_.back();
        const auto lay = [&] {
            const int window = d->shown(choice_);
            const Frame f{size_, tall_, paths_.size()};
            plan_ = window == W_CARD ? planCard(page_, *d, group_, at.first, big_, f) : window == W_STRIP ? planStrip(page_, *d, group_, at.first, big_, f) : vhscreen::plan(page_, look, group_, at.first, big_);
            tall_ = plan_.tall;
        };
        lay();
        if (look == CASE && big_ >= 0 && group_ >= 0 && !spotOf({S_ITEM, big_})) {  // of another group: the first of this one
            big_ = -1;
            for (const Spot& s : plan_.spots) if (big_ < 0 && s.what == S_ITEM && big(s.index)) big_ = s.index;
            lay();
        }
        for (int i = 0; i < 2; ++i) at.first[i] = plan_.flow[i].first;
        at.focus = focus_;
    }
    const Spot* spotOf(const Mark& m) const {
        for (const Spot& s : plan_.spots)
            if (s.focus() && s.what == m.what && s.index == m.index && (m.what != S_ITEM || page_.items[static_cast<size_t>(m.index)].focus())) return &s;
        return nullptr;
    }
    bool wants(const Spot& s) const { return s.focus() && (s.what != S_ITEM || page_.items[static_cast<size_t>(s.index)].focus()); }
    Mark nearestTo(const Mark& m) const {  // the one that stands where it stood, else the first thing to choose
        const Spot* best = nullptr;
        for (const Spot& s : plan_.spots)
            if (wants(s) && s.what == S_ITEM && (!best || std::abs(s.index - m.index) < std::abs(best->index - m.index))) best = &s;
        for (const Spot& s : plan_.spots) if (!best && wants(s)) best = &s;
        return best ? Mark{best->what, best->index} : Mark{};
    }
    int rowOf(int which, int item) const {
        const Flow& f = plan_.flow[which];
        for (size_t r = 0; r < f.rows.size(); ++r)
            if (std::find(f.rows[r].items.begin(), f.rows[r].items.end(), item) != f.rows[r].items.end()) return static_cast<int>(r);
        return -1;
    }
    void follow() {  // the focus comes into view
        if (focus_.what != S_ITEM || paths_.empty()) return;
        for (int which = 0; which < 2; ++which) {
            const int r = rowOf(which, focus_.index);
            if (r < 0) continue;
            int& first = paths_.back().first[which];
            const Flow& f = plan_.flow[which];
            bool before = false;  // is there anything to choose above it?
            for (int k = 0; k < r && !before; ++k) for (const int i : f.rows[static_cast<size_t>(k)].items) before = before || page_.items[static_cast<size_t>(i)].focus();
            if (r < f.first) first = r;
            else while (first < r && lastFrom(f, first) < r) ++first;
            if (!before && lastFrom(f, 0) >= r) first = 0;  // what stands above the first choice is seen too
            arrange();
        }
    }
    void to(const Spot& s) { focus_ = {s.what, s.index}, arrange(), follow(); }
    void scroll(int which, int by) {
        if (paths_.empty()) return;
        int& first = paths_.back().first[which];
        first = std::clamp(first + by, 0, plan_.flow[which].rows.empty() ? 0 : lastFirst(plan_.flow[which]));
        arrange();
    }

    // ---- keys
    void input(const Input& in) {
        if (const Def* const d = def(key_); d && d->look == BAG) return bagInput(in);
        if (age_ < kGuard) { lastX_ = in.mx, lastY_ = in.my; return; }
        const std::string key = key_;
        for (const int k : in.keys) {
            onKey(k);
            if (phase_ != UP || key_ != key || age_ < kGuard) return;  // another page now: the rest was not meant for it
        }
        if (in.back) return onKey(K_BACK);
        if (in.wheel && ask_.empty() && !receipt()) wheel(in);
        const bool moved = in.mx != lastX_ || in.my != lastY_;
        lastX_ = in.mx, lastY_ = in.my;
        if (slide_ >= 0) return sliding(in);
        if (drag_ >= 0) return dragging(in);
        if (!moved && !in.click) return;
        for (const Spot& s : spots()) {
            if (!s.shown || !vhnote::holds(s.at, in.mx, in.my)) continue;
            if (s.what == S_YES || s.what == S_NO) { if (moved) askYes_ = s.what == S_YES; }
            else if (wants(s) && moved && !shows(s)) focus_ = {s.what, s.index}, arrange();
            if (in.click) click(s);
            return;
        }
    }
    // A slider: where the pointer is along it, 0 at its left end and 1 at its right one; a little beyond while it is held.
    void sliding(const Input& in) {
        const Spot* on = nullptr;
        for (const Spot& s : plan_.spots) if (s.what == S_ITEM && s.index == slide_) on = &s;
        if (!on || !on->shown || !in.down || !ask_.empty() || !page_.items[static_cast<size_t>(slide_)].slides) return void(slide_ = -1);
        const int at = static_cast<int>(std::lround(std::clamp((in.mx - on->at.x) / std::max(1.f, on->at.w), -4.f, 5.f) * 1000.f));
        if (at == slideAt_ || in.mx < 0.f) return;
        const int index = slide_;
        slideAt_ = at;
        if (did(D_SLIDE, index + 1, at)) refill(false);
        else slide_ = -1;
        slideAt_ = at;
    }
    bool moves(int i) const { return i >= 0 && i < static_cast<int>(page_.items.size()) && page_.items[static_cast<size_t>(i)].moves; }
    // A thing that can be moved: pressed and let go it is chosen as ever, pulled away it goes to the place of the one under the pointer.
    void dragging(const Input& in) {
        const int from = drag_;
        if (!moves(from) || !ask_.empty() || receipt()) return void((drag_ = -1, dragLive_ = false));
        if (std::hypot(in.mx - dragX_, in.my - dragY_) > 10.f) dragLive_ = true;
        dragOver_ = -1;
        for (const Spot& s : spots()) if (s.shown && s.what == S_ITEM && s.index != from && moves(s.index) && vhnote::holds(s.at, in.mx, in.my)) dragOver_ = s.index;
        if (in.down) return;
        const bool live = std::exchange(dragLive_, false);
        const int to = std::exchange(dragOver_, -1);
        drag_ = -1;
        if (!live) return choose();
        if (to < 0) return;
        int place = 0;  // counted among those that move, from 1
        for (int i = 0; i <= to; ++i) place += moves(i);
        focus_ = {S_ITEM, to}, sinceAct_ = 0.f;
        if (did(D_MOVE, from + 1, place)) refill(false);
    }
    // The inventory has its own window. What the player wants done goes to the mod, and what the mod then says is there is shown.
    void bagInput(const Input& in) {
        if (age_ < kGuard) return;
        vhbag::Window::Input i;
        i.keys = in.raw, i.wheel = in.wheel;
        if (in.known) i.mx = in.mx, i.my = in.my, i.click = in.click, i.right = in.back;
        i.down = in.down, i.shift = in.shift, i.ctrl = in.ctrl;
        bag_.input(i, 0.f, now_);
        if (bag_.wantsOut()) leave_ = true;
        const std::string key = key_;
        for (const vhbag::Did& d : bag_.took()) {
            const Def* const mine = def(key_);
            const auto act = mine ? mine->act : nullptr;  // a copy: it may take itself away
            if (!act) return;
            sinceAct_ = 0.f;
            const vhbag::Answer a = act(d);
            if (key_ != key || phase_ != UP || paths_.empty()) return;
            refill(false);
            if (key_ != key || phase_ != UP) return;
            bag_.answered(a, d);
        }
    }
    // Does choosing it only mean to look at it? The things of a case: the pointer passes over them on its way to the buttons.
    bool shows(const Spot& s) const {
        const Def* const d = def(key_);
        return d && d->look == CASE && s.what == S_ITEM && page_.items[static_cast<size_t>(s.index)].thing();
    }
    void wheel(const Input& in) {
        int which = plan_.flow[1].rows.empty() ? 0 : -1;
        for (int i = 0; i < 2; ++i) if (vhnote::holds(plan_.flow[i].at, in.mx, in.my)) which = i;
        if (vhnote::holds(plan_.groups, in.mx, in.my)) return turnGroup(in.wheel > 0 ? -1 : 1);
        if (which < 0) which = plan_.flow[0].rows.empty() ? 1 : 0;
        scroll(which, in.wheel > 0 ? -1 : 1);
    }
    void click(const Spot s) {  // a copy: arrange() makes the spots anew
        switch (s.what) {
            case S_YES: return answer(true);
            case S_NO: return answer(false);
            case S_RECEIPT: return putReceiptAway();
            case S_LEAVE: return back();
            case S_MINUS: case S_PLUS: focus_ = {S_ITEM, s.index}, arrange(); return step(s.index, s.what == S_PLUS ? 1 : -1);
            default: {
                const bool first = shows(s) && big_ != s.index;  // in a case the first click puts it on the stage, the next one takes it
                focus_ = {s.what, s.index}, arrange();
                if (s.what == S_ITEM && page_.items[static_cast<size_t>(s.index)].slides && page_.items[static_cast<size_t>(s.index)].refusal().empty()) {
                    Input here;
                    here.mx = lastX_, here.my = lastY_, here.down = true, slide_ = s.index, slideAt_ = -9999;
                    return sliding(here);
                }
                if (s.what == S_ITEM && moves(s.index)) return void((drag_ = s.index, dragX_ = lastX_, dragY_ = lastY_, dragLive_ = false, dragOver_ = -1));
                return first ? void() : choose();
            }
        }
    }
    void onKey(int k) {
        if (!ask_.empty()) {
            if (k == K_LEFT || k == K_UP) askYes_ = false;
            else if (k == K_RIGHT || k == K_DOWN) askYes_ = true;
            else if (k == K_BACK) answer(false);
            else if (k == K_ENTER) answer(askYes_);
            return;
        }
        if (receipt()) {
            if (k == K_ENTER || k == K_BACK) putReceiptAway();
            return;
        }
        const Spot* const f = focus();
        const Item* const item = f && f->what == S_ITEM ? &page_.items[static_cast<size_t>(f->index)] : nullptr;
        if (k >= K_0 && k <= K_0 + 9) return digit(k - K_0, item);
        switch (k) {
            case K_BACK: return back();
            case K_UP: case K_DOWN:
                if (item && f->shown && item->kind == Item::STEP && plan_.window == W_STRIP) return step(f->index, k == K_UP ? 1 : -1);  // left and right go to its neighbours there
                return go(0, k == K_UP ? -1 : 1);
            case K_LEFT: case K_RIGHT:
                if (item && f->shown && item->kind == Item::STEP && plan_.window != W_STRIP) return step(f->index, k == K_LEFT ? -1 : 1);
                if (item && f->shown && item->counts && !sideways(*f)) return step(f->index, k == K_LEFT ? -1 : 1);
                return go(k == K_LEFT ? -1 : 1, 0);
            case K_PLUS: case K_MINUS: if (item && f->shown) step(f->index, k == K_PLUS ? 1 : -1); return;
            case K_NEXT: return nextArea();
            case K_PAGE_UP: case K_PAGE_DOWN: return pages(k == K_PAGE_UP ? -1 : 1);
            case K_FIRST: case K_LAST: return ends(k == K_LAST);
            case K_GROUP_BEFORE: case K_GROUP_AFTER: return turnGroup(k == K_GROUP_BEFORE ? -1 : 1);
            case K_ENTER: return choose();
            default: return;
        }
    }
    bool sideways(const Spot& f) const {  // left and right go on to the next one there
        const int form = plan_.form[f.area == A_SECOND];
        return form == F_CARD || form == F_TILE || form == F_OFFER || (form == F_GOOD && page_.items[static_cast<size_t>(f.index)].thing());
    }
    // The next thing that way: in the same part of the page first, by where they stand; sideways then in the others.
    void go(int dx, int dy) {
        const Spot* const f = focus();
        if (!f) { if (dy) scroll(plan_.flow[0].rows.empty() ? 1 : 0, dy); return; }
        if (f->what == S_ITEM && !f->shown) return follow();
        const Def* const mine = def(key_);
        const bool d_hall = mine && mine->look == HALL;  // its parts lie far from each other: any way that points there leads there
        if (dx && plan_.window == W_STRIP && f->what == S_ITEM && f->area == A_FIRST) {  // one long row, also where it goes on out of view
            const Spot* before = nullptr;
            const Spot* next = nullptr;
            for (const Spot& s : plan_.spots) {
                if (s.area != A_FIRST || !wants(s)) continue;
                if (s.index == f->index) next = &s;
                else if (!next) before = &s;
                else if (dx > 0) return to(s);
            }
            if (dx < 0 && before) return to(*before);
        }
        const auto find = [&](bool same) {
            const Spot* best = nullptr;
            float least = 1e9f;
            const float cx = f->at.x + f->at.w / 2, cy = f->at.y + f->at.h / 2;
            for (const Spot& s : plan_.spots) {
                if (&s == f || !wants(s) || (s.area == f->area) != same || (!same && !s.shown)) continue;
                const float x = s.at.x + s.at.w / 2 - cx, y = s.at.y + s.at.h / 2 - cy;
                const float along = dx ? x * static_cast<float>(dx) : y * static_cast<float>(dy), across = std::fabs(dx ? y : x);
                if (along < 6.f || (same && dx && across > f->at.h * 0.6f) || (!same && dy && !d_hall && across > (f->at.w + s.at.w) / 2)) continue;
                const float cost = along + across * (same ? 2.f : 0.6f);
                if (cost < least) least = cost, best = &s;
            }
            return best;
        };
        if (const Spot* const s = find(true)) return to(*s);
        const int which = f->area == A_SECOND ? 1 : 0;
        if (dy && (f->area == A_FIRST || f->area == A_SECOND)) {  // what stands beyond the last choice can still be read
            const Flow& flow = plan_.flow[which];
            if (dy > 0 ? flow.last + 1 < static_cast<int>(flow.rows.size()) : flow.first > 0) return scroll(which, dy);
        }
        if (const Spot* const s = find(false)) {
            const Spot* const shown = shows(*s) ? spotOf({S_ITEM, big_}) : nullptr;  // back to the list of a case: to the thing it shows
            to(shown ? *shown : *s);
        } else if (dy && plan_.window == W_STRIP && f->what == S_ITEM && f->area == A_FIRST) go(dy, 0);  // nothing under it: on to its neighbour
    }
    void nextArea() {
        const Spot* const f = focus();
        const int from = f ? f->area : -1;
        for (int step = 1; step <= 4; ++step) {
            const int area = (std::max(from, 0) + step) % 4;
            for (const Spot& s : plan_.spots) {
                if (s.area != area || !wants(s) || !s.shown) continue;
                if (s.what == S_GROUP && s.index != group_) continue;
                return to(s);
            }
        }
    }
    void pages(int dir) {
        const Spot* const f = focus();
        int which = f && f->area == A_SECOND ? 1 : plan_.flow[0].rows.empty() ? 1 : 0;
        const auto whole = [&](int n) { return plan_.flow[n].last - plan_.flow[n].first + 1 >= static_cast<int>(plan_.flow[n].rows.size()); };
        if (plan_.window != W_FULL && whole(which) && !whole(1 - which)) return scroll(1 - which, dir * std::max(1, plan_.flow[1 - which].last - plan_.flow[1 - which].first));  // what is read beside it
        const Flow& flow = plan_.flow[which];
        const int seen = std::max(1, flow.last - flow.first + 1);
        const int was = flow.first;
        scroll(which, dir * seen);
        const Flow& now = plan_.flow[which];
        const Spot* best = nullptr;  // the focus goes along: the first one in view, or the last when the page is at its end already
        for (const Spot& s : plan_.spots)
            if (s.what == S_ITEM && wants(s) && s.shown && (s.area == A_SECOND) == (which == 1) && (!best || (dir > 0 && now.first == was))) best = &s;
        if (best) focus_ = {S_ITEM, best->index}, arrange();
    }
    void ends(bool last) {
        const Spot* best = nullptr;
        const Spot* const f = focus();
        const int area = f ? f->area : static_cast<int>(A_FIRST);
        for (const Spot& s : plan_.spots) if (wants(s) && s.area == area && (!best || last)) best = &s;
        if (best) to(*best);
    }
    void turnGroup(int by) {
        if (page_.groups.empty()) return;
        const int n = static_cast<int>(page_.groups.size());
        pick(group_ < 0 ? (by > 0 ? 0 : n - 1) : (group_ + by + n) % n);
    }
    void pick(int g) {
        if (g < 0 || g >= static_cast<int>(page_.groups.size())) return;
        const Group chosen = page_.groups[static_cast<size_t>(g)];
        const bool onGroups = focus_.what == S_GROUP, among = group_ >= 0;
        groupId_ = chosen.id, group_ = g;
        paths_.back().first[0] = paths_.back().first[1] = 0;
        if (chosen.act >= 0 && !did(D_GROUP, chosen.act, 0)) return;
        if (!chosen.open.empty() && !among && paths_.size() < 12) {  // from the page in front of them: a step, and Esc comes back
            paths_.push_back({chosen.open, {}, {}}), turned();
            if (phase_ == UP && onGroups) focus_ = {S_GROUP, g}, arrange();
            return;
        }
        if (!chosen.open.empty()) paths_.back().path = chosen.open;  // a neighbour, no step deeper
        focus_ = onGroups ? Mark{S_GROUP, g} : Mark{};
        refill(false);
        if (phase_ == UP && !onGroups) follow();
    }
    void digit(int d, const Item* item) {
        const Def* const def_ = def(key_);
        if (!def_) return;
        if (!numbered(def_->look)) {
            if (item && item->counts) {
                const bool more = typedFor_ == focus_.index && age_ - typedAt_ < 1.2f && item->count > 0 && item->count * 10 + d <= item->most;  // "1", "2" quickly: twelve
                typedFor_ = focus_.index, typedAt_ = age_;
                setCount(focus_.index, more ? item->count * 10 + d : d);
            }
            return;
        }
        for (const Spot s : plan_.spots)  // a copy: to() makes the spots anew
            if (d && s.number == d) {
                to(s);
                const Item& i = page_.items[static_cast<size_t>(s.index)];
                if (i.kind != Item::STEP && !(def_->look == CASE && i.thing())) choose();  // in a case the digit shows it, Enter takes it
                return;
            }
    }
    void step(int index, int dir) {
        if (index < 0 || index >= static_cast<int>(page_.items.size())) return;
        const Item& i = page_.items[static_cast<size_t>(index)];
        if (!i.refusal().empty()) return tellPlayer(i.refusal(), true);
        if (i.counts) return setCount(index, std::max(0, i.count) + dir);
        if (i.kind == Item::STEP && i.act >= 0 && did(D_ITEM, i.act, dir)) refill(false);
    }
    void setCount(int index, int n) {
        const Item& i = page_.items[static_cast<size_t>(index)];
        if (!i.refusal().empty()) return tellPlayer(i.refusal(), true);
        n = std::clamp(n, 0, i.most);
        if (n == std::max(0, i.count)) return;
        if (did(D_COUNT, index + 1, n)) refill(false);
    }
    void choose() {
        const Spot* const f = focus();
        if (!f) return;
        if (f->what == S_GROUP) return pick(f->index);
        if (f->what == S_PAY) {
            const Basket& b = page_.basket;
            if (!b.why.empty() || !b.pays) return tellPlayer(b.why, true);
            if (!b.confirm.empty()) return question(b.confirm, false, D_PAY, 0, "");
            return act(D_PAY, 0, "");
        }
        if (!f->shown) return follow();  // nobody presses what they cannot see: the first press shows it
        const Item i = page_.items[static_cast<size_t>(f->what == S_TAKE ? big_ : f->index)];
        if (!i.refusal().empty() && !(i.act < 0 && !i.open.empty() && i.why.empty())) return tellPlayer(i.refusal(), true);  // a page about it can still be read
        if (i.kind == Item::STEP) return step(f->index, 1);
        if (!i.button()) return step(f->index, 1);
        if (!i.confirm.empty()) return question(i.confirm, i.danger, D_ITEM, i.act, i.open);
        act(D_ITEM, i.act, i.open);
    }
    void question(const std::string& text, bool danger, int what, int index, const std::string& opens) {
        ask_ = text, askDanger_ = danger, askYes_ = !danger, askWhat_ = what, askIndex_ = index, askOpen_ = opens, age_ = 0.f;
    }
    void answer(bool yes) {
        const int what = askWhat_, index = askIndex_;
        const std::string opens = askOpen_;
        ask_.clear(), age_ = 0.f;
        if (yes) act(what, index, opens);
    }
    void act(int what, int index, const std::string& opens) {
        if (what == D_PAY) seenReceipt_.clear();
        if ((index >= 0 || what == D_PAY) && !did(what, index, 0)) return;
        if (opens.empty()) { age_ = 0.f, refill(false); return; }
        if (paths_.size() < 12) paths_.push_back({opens, {}, {}});
        groupId_.clear();
        turned();
    }
    bool did(int what, int index, int value) {  // false: the screen is not there any more, or turned away
        const Def* const d = def(key_);
        if (!d) return false;
        const std::string key = key_;
        sinceAct_ = 0.f;
        std::string words;
        if (const auto press = d->press) words = press(what, index, value);
        if (key_ != key || phase_ != UP || paths_.empty()) return false;
        if (!words.empty()) tellPlayer(words, true);
        return true;
    }
    void tellPlayer(const std::string& words, bool bad) { if (!words.empty()) said_ = words, saidBad_ = bad, saidFor_ = kSaid; }
    void putReceiptAway() {
        seenReceipt_ = page_.receipt.print(), age_ = 0.f;
        if (did(D_RECEIPT, 0, 0)) refill(false);
    }
    void back() {
        if (paths_.size() > 1) paths_.pop_back(), groupId_.clear(), turned();
        else leave_ = true;
    }

    std::vector<Def> defs_;
    std::string key_, over_, ask_, askOpen_, groupId_, seenReceipt_, said_;
    Want want_;
    std::vector<std::string> unseen_;  // opened and closed again within one tick
    Phase phase_ = SHUT;
    Paths paths_;
    Page page_;
    Plan plan_;
    vhbag::Window bag_;
    Mark focus_;
    Left left_;
    uint64_t now_ = 0, since_ = 0, seen_ = 0, sceneAt_ = 0;
    int choice_ = W_DESIGNED;
    float size_ = 1.f, tall_ = 0.f;  // tall_: of the page that is open
    float age_ = 0.f, sinceFill_ = 0.f, sinceAct_ = 99.f, saidFor_ = 0.f, move_ = 1.f, lastX_ = -1.f, lastY_ = -1.f, typedAt_ = -9.f;
    int why_ = CLOSED, group_ = -1, big_ = -1, askWhat_ = D_ITEM, askIndex_ = -1, typedFor_ = -1, slide_ = -1, slideAt_ = 0;
    bool leave_ = false, moved_ = false, askDanger_ = false, askYes_ = false, saidBad_ = false;
};

}  // namespace vhscreen
