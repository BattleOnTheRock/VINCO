// Phone apps (2026-12-22): apps of the menu and of the Lua mods on the phone the game's characters hold.
//
// The game's phone stays the game's: its calls start story missions, so nothing here replaces it, ends its script or takes
// its key. While it is out, one key opens our home screen over its glass; any change of the phone's own state (a call comes in,
// it is put away) ends ours at once (menu/phone.inc).
//
// An app gives a page as a list of items; this file knows how they look, where the focus is and what a key does. A page can
// be asked for again at any time, so it always shows what is true now. No Windows and no natives in here: tests/phonetest.cpp
// runs all of it and tools/phone_preview.cpp draws it without the game.
//
// Rules, whatever an app does:
//   - what costs money or cannot be undone has a question of its own ("confirm"); a dangerous one starts on Cancel,
//   - nothing counts in the first quarter of a second of a page, so one key never presses two things,
//   - an item that is off says why.
// Inside, lengths are units of a glass 400 wide; the canvas takes fractions of the screen.
#pragma once
#include "id_pictures_core.h"
#include "notes_core.h"
#include "phone_houses.h"
#include "place_icons.h"

#include <array>
#include <cctype>
#include <cstring>
#include <map>
#include <set>

namespace vhphone {
using vhlaunchui::Canvas;
using vhnote::Box;
using vhnote::ink;
using vhnote::kH;
using vhnote::kW;
using vhnote::say;

constexpr float kUnits = 400.f, kAspect = 1206.f / 690.f;  // the glass of the game's phone, as measured in the game
constexpr float kGuard = 0.25f, kRefresh = 1.f, kPad = 18.f, kTop = 34.f, kTitle = 54.f, kFoot = 30.f;
// The larger phone (2026-12-26): 500 x 889 with its edge of 10. No text on it is smaller than 20 px, and what does not fit goes on in the next line.
constexpr float kLargeEdge = 10.f, kLargeWide = 500.f - 2 * kLargeEdge, kLargeHigh = 889.f - 2 * kLargeEdge, kLeast = 20.f * kUnits / kLargeWide;
struct Style {
    bool large = false;
    float text = 1.f;    // how large the words of the larger one are ("Panel text size")
    bool still = false;  // no movement
    bool tabs = false;   // the look of 2026-12-30, only with LARGE: fifteen apps with tabs (phone_houses.h), glass, a skyline
    float solid = 1.f;   // of that look: how much of the game its ground covers, 0 to 1
    bool operator==(const Style& o) const { return large == o.large && text == o.text && still == o.still && tabs == o.tabs && solid == o.solid; }
};
// What is outside, for the home screen: as the game says it. What it does not say stays empty and is not shown.
struct Around {
    enum Sky { NONE, SUN, PART, CLOUD, RAIN, STORM, FOG, SNOW };
    std::string date, weather, place;
    int sky = NONE;
    float hour = 12.f;
};

enum Icon { I_DOT, I_BANK, I_CHART, I_MAIL, I_CARD, I_CALL, I_GLOBE, I_TAX, I_CAR, I_HEART, I_BAG, I_HOME, I_SHIELD, I_NOTE, I_GEAR, I_CALENDAR, I_WORK, I_ROUTE, I_LEAF, I_CART, kIcons };
inline int iconOf(const std::string& s) {
    static const char* const kNames[kIcons] = {"dot", "bank", "chart", "mail", "card", "call", "globe", "tax", "car", "heart", "bag", "home", "shield", "note", "gear", "calendar", "work", "route", "leaf", "cart"};
    for (int i = 0; i < kIcons; ++i) if (s == kNames[i]) return i;
    const int place = vhplace::find(s);  // the symbols of places too: scissors, a cup, a pump ... (place_icons.h)
    return place >= 0 ? kIcons + place : I_DOT;
}

struct Item {
    enum Kind { ROW, HEAD, SECTION, TEXT, BUTTON, STEP, BAR, CHART, CARD, PHOTO, INPUT, SWITCH, CHOICE, NOTICE };
    int kind = ROW, tone = vhnote::T_PLAIN;
    std::string text, sub, right, why;  // why: it is off, and this is the reason
    std::string open;                   // the page it leads to
    std::string confirm;                // asked before it is done
    bool danger = false;
    int act = -1;                       // the app's own number for what it does
    float value = 0.f;                  // BAR: 0 to 1
    std::vector<float> points;          // CHART
    std::vector<std::pair<std::string, std::string>> fields;  // CARD
    std::string picture;                // ROW, STEP, CARD, PHOTO: a model or a thing of the menu's libraries, by key, hash or name (library_pictures.inc)
    bool face = false;                  // CARD: a place for a face. It shows a sign
    std::string whose;                  // with FACE: "lucia" or "jason", their picture when there is one (id_pictures.inc), marked as a placeholder
    std::string typed;                  // INPUT: what is written there now
    int letters = 40;                   // INPUT: so many characters at most
    bool number = false;                // INPUT: digits only
    bool search = false;                // INPUT: it looks for something
    int chosen = 0;                     // CHOICE: which of its FIELDS (a word, a number beside it) is on, from 1. A press gives the number
    bool half = false;                  // ROW, BUTTON: beside the next one, when that is a half as well
    bool top = false;                   // BUTTON: in the line of the title
    bool paper = false;                 // CARD: issued by the state
    std::string app;                    // the app it belongs to; empty: the one that is open
    bool root = false;                  // it leads to the first page of APP
    bool pictured() const { return kind == PHOTO || (!picture.empty() && (kind == ROW || kind == STEP || (kind == CARD && !face))); }
    bool focus() const { return act >= 0 || !open.empty() || root; }
};
struct Page {
    std::string title;
    std::vector<Item> items;
};
// Draws a picture of the libraries (16 by 9) in parts of the canvas; false: there is none. FROM and TO: the part of its height that is
// to be seen, 0 to 1; y and h are the place of that part. It is called for what is in view only, so nothing else is ever loaded.
using Picture = std::function<bool(const std::string& what, float x, float y, float w, float h, float from, float to)>;
struct App {
    std::string key, name;
    int icon = I_DOT, badge = 0;
    uint32_t colour = vhslate::kMintDim;  // 0xRRGGBB
    std::function<bool(const std::string& path, Page& out)> fill;  // false: it has nothing to show now
    std::function<void(int act, int dir)> press;                   // dir: -1 or 1 for a STEP, else 0
    std::function<void(int act, const std::string& text)> type;    // what was written into an INPUT
    bool inside = false;                                           // of the menu itself: only in a tab, it has no tile
};
// Something to write, over the page that is open: with the keyboard, or key by key on the glass with the mouse or the arrows.
struct Writing {
    std::string title, text, hint;  // the head of the page, the question, a line under the field
    std::string typed;
    int most = 40;                  // characters
    size_t bytes = 240;
    bool number = false;
    std::function<void(bool kept, const std::string& text)> then;
};

enum Key { K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_BACK, K_ESC, K_YES, K_NO, K_PREV, K_NEXT, K_CHAR = 0x1000000 };  // K_CHAR | the character: something was typed
struct Input {
    std::vector<int> keys;
    float mx = -1.f, my = -1.f;  // px
    bool click = false;
    int wheel = 0;               // notches, up is positive
};

// "Mon, 21/4/2025" as each language writes it; empty when the game says something that is no date.
// The game counts its years from 1970 (seen on 2026-12-30). 56 more is 2026, with the same weekdays and the same leap years.
inline int shownYear(int year) { return year > 0 && year < 2000 ? year + 56 : year; }
inline std::string dateText(int weekday, int day, int month, int year, int lang) {
    static const char* const kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    if (weekday < 0 || weekday > 6 || day < 1 || day > 31 || month < 1 || month > 12 || year < 1900 || year > 9999) return "";
    char b[32];
    std::snprintf(b, sizeof b, lang == 1 ? ". %02d.%02d.%04d" : lang == 2 ? ", %02d/%02d/%04d" : ", %02d/%02d/%04d", lang == 0 ? month : day, lang == 0 ? day : month, year);
    return say(kDays[weekday]) + b;
}

class Phone {
public:
    // ---- the apps -------------------------------------------------------------------------------------------------
    static constexpr size_t kMost = 48;  // apps of all mods together
    bool add(App a) {
        if (a.key.empty() || !a.fill) return false;
        for (App& o : apps_) if (o.key == a.key) return o = std::move(a), sorted_ = false, true;
        if (apps_.size() >= kMost) return false;  // the phone is full
        apps_.push_back(std::move(a)), sorted_ = false;
        return true;
    }
    void remove(const std::string& key) {
        if (app_ == key) write_ = {}, writing_ = false, home();
        apps_.erase(std::remove_if(apps_.begin(), apps_.end(), [&](const App& a) { return a.key == key; }), apps_.end());
        sorted_ = false, sinceFill_ = kRefresh;
        tile_ = std::clamp(tile_, 0, std::max(0, static_cast<int>(tiles().size()) - 1));
    }
    void badge(const std::string& key, int n) { for (App& a : apps_) if (a.key == key) a.badge = std::clamp(n, 0, 99); }
    void pictures(Picture draws) { picture_ = std::move(draws); }
    int badges() const { int n = 0; for (const App& a : apps_) n += a.badge; return n; }
    const std::vector<App>& apps() const { return apps_; }
    bool any() const { return std::any_of(apps_.begin(), apps_.end(), [](const App& a) { return !a.inside; }); }
    void around(Around a) { around_ = std::move(a); }
    void skin(const vhpanel::Skin& s) { skin_ = s; }

    // ---- the apps with tabs (phone_houses.h)
    struct Tile { std::string name; int icon, badge; uint32_t colour; const House* house; std::string app; };
    std::vector<Tile> tiles() const {
        std::vector<Tile> out;
        const auto single = [&out](const App& a) { out.push_back({a.name, a.icon, a.badge, a.colour, nullptr, a.key}); };
        if (!housed()) {
            for (const App& a : apps_) if (!a.inside) single(a);
            return out;
        }
        for (const LiveHouse& h : live()) {
            int n = 0;
            for (const LiveTab& t : h.tabs) n += badgeOf(t);
            out.push_back({h.is->name, iconOf(h.is->icon), std::min(n, 99), h.is->colour, h.is, ""});
        }
        for (const App& a : apps_) if (!a.inside && !hasHouse(a.key)) single(a);
        return out;
    }
    std::string house() const { return in_ ? in_->id : ""; }
    std::string tab() const { return in_ && on_ ? on_->name : ""; }
    std::vector<std::string> tabs() const {
        std::vector<std::string> out;
        if (const LiveHouse* h = here()) for (const LiveTab& t : h->tabs) out.push_back(t.is->name);
        return out;
    }
    bool openHouse(const std::string& id, const std::string& tab = "") {
        for (const LiveHouse& h : live())
            if (id == h.is->id) for (const LiveTab& t : h.tabs) if (tab.empty() || tab == t.is->name) return enter(h.is, t.is), true;
        return false;
    }

    // ---- open and shut --------------------------------------------------------------------------------------------
    bool isOpen() const { return open_; }
    void open() { open_ = true, wanted_ = {}, home(), learn(); }
    void shut() {
        open_ = false, wanted_ = {}, home();
        hangUp("closed");  // last: both may call a mod
        writeEnd(false);
    }
    bool openApp(const std::string& key, const std::string& path = "") {
        if (std::none_of(apps_.begin(), apps_.end(), [&key](const App& a) { return a.key == key; })) return false;
        if (housed()) {
            if (key == webKey() && !path.empty() && !known(path)) learn();
            const LiveHouse* to = nullptr;
            const LiveTab* tab = nullptr;
            bool itself = false;
            size_t best = 0;
            for (const LiveHouse& h : live()) for (const LiveTab& t : h.tabs) for (const LiveFrom& f : t.from) {
                if (f.key != key) continue;
                const bool same = !f.row && path == f.is->path;
                const size_t fits = same ? 1000 : f.row && path == f.is->path ? 900 : ownsPath(f.is->owns, path) * 2 + (f.row ? 1 : 2);
                if (fits > best) best = fits, to = &h, tab = &t, itself = same;
            }
            if (to) {
                const bool shown = itself || (path.empty() && best < 900);
                const House* const h = to->is;
                const Tab* const t = tab->is;
                if (shown) return enter(h, t), true;
                enter(h, t, false), app_ = key, paths_.push_back({path, 0, 0.f, key}), turned();
                return true;
            }
        }
        in_ = nullptr, on_ = nullptr;
        app_ = key, paths_ = {{"", 0, 0.f, key}};
        const auto all = tiles();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].app == key) tile_ = static_cast<int>(i);
        if (!path.empty()) paths_.push_back({path, 0, 0.f, key});
        turned();
        return true;
    }
    // From inside an app's own function: the page turns with the next tick, never while that function still runs.
    bool want(const std::string& key, const std::string& path) {
        for (const App& a : apps_) if (a.key == key) return wanted_ = {key, path}, true;
        return false;
    }
    const std::string& app() const { return app_; }
    std::string path() const { return paths_.empty() ? "" : paths_.back().path; }
    const Page& page() const { return page_; }
    int focus() const { return app_.empty() ? tile_ : paths_.empty() ? 0 : paths_.back().focus; }
    bool asking() const { return !ask_.empty(); }
    void refreshSoon() { sinceFill_ = kRefresh; }
    void style(const Style& s) {
        if (s == style_) return;
        const bool other = s.tabs != style_.tabs || s.large != style_.large;
        style_ = s, heights_.clear();
        if (other) tile_ = 0, app_.empty() ? void() : home();
    }
    const Style& style() const { return style_; }

    // ---- writing, calls, messages ---------------------------------------------------------------------------------
    bool write(Writing w) {  // false: the phone is away, or somebody is on the line
        if (!open_ || call_.id) return false;
        writeEnd(false);
        write_ = std::move(w), writing_ = true, age_ = 0.f, mark_ = -1;
        return true;
    }
    bool writing() const { return writing_; }
    const std::string& written() const { return write_.typed; }
    // Somebody on the line: a page of its own over the app. MINE: you called them, so the first answer is marked. Else it rings, and Enter, which
    // you may have pressed for something else, does nothing yet. 0: the phone is away, or it is busy.
    int ring(vhnote::Ask a, int icon, bool mine) {
        if (!open_ || call_.id || writing_) return 0;
        const bool goesOn = a.name == lastCall_ && sinceCall_ < 1.5f;
        plain_ = a.options.empty();
        if (plain_) a.options = {{"yes", a.yes, "", "", false}};
        if (a.options.size() > 4) a.options.resize(4);
        a.id = nextId();
        call_ = std::move(a), icon_ = icon, mine_ = mine || goesOn, idle_ = 0.f, age_ = goesOn ? kGuard : 0.f, flash_ = 0.f, mark_ = -1;
        if (!goesOn) line_ = 0.f;
        if (mine_) for (size_t i = 0; i < call_.options.size() && mark_ < 0; ++i) if (call_.options[i].why.empty() && !call_.options[i].danger) mark_ = static_cast<int>(i);
        return call_.id;
    }
    bool ringing(int id) const { return id && call_.id == id; }
    bool plainCall() const { return call_.id && plain_; }  // a yes and a no
    const vhnote::Ask* call() const { return call_.id ? &call_ : nullptr; }
    bool drop(int id) { return ringing(id) && (endCall(), true); }  // by the one who called: nobody is told
    int nextId() { return lastId_ = lastId_ >= 0x7FFFFFF0 ? kFirstId : lastId_ + 1; }
    static constexpr int kFirstId = 0x50000000;  // the panels count from 1 (notes_core.h)
    // What an app says after something was done in it: a strip at the top of the glass.
    void strip(vhnote::Note n) {
        n.left = std::clamp(4.f + (static_cast<float>(n.title.size() + n.text.size()) - 90.f) * 0.03f, 4.f, 8.f), n.age = 0.f, n.count = 1;
        for (vhnote::Note& o : strips_) if (o.title == n.title && o.text == n.text && o.amount == n.amount) { o.left = std::max(o.left, n.left); return; }
        if (strips_.size() >= 5) strips_.erase(strips_.begin() + 1);
        strips_.push_back(std::move(n));
    }
    const std::vector<vhnote::Note>& strips() const { return strips_; }
    std::vector<vhnote::Note> unread() {  // those that nobody has seen: they go where all others go
        std::vector<vhnote::Note> out;
        for (vhnote::Note& n : strips_) if (n.age < 1.f) out.push_back(std::move(n));
        return strips_.clear(), out;
    }

    // ---- one frame ------------------------------------------------------------------------------------------------
    void tick(float dt, const Input& in, const Box& glass) {
        if (!open_) return;
        age_ += dt, sinceFill_ += dt, sinceKnown_ += dt, sinceTile_ += dt, flash_ = std::max(0.f, flash_ - dt), sinceCall_ += dt;
        glass_ = glass;
        if (!strips_.empty()) {
            vhnote::Note& n = strips_.front();
            n.age += dt, n.left -= dt * (strips_.size() > 1 ? 1.6f : 1.f);
            if (n.left <= 0.f) strips_.erase(strips_.begin());
        }
        if (!wanted_.first.empty()) {
            const auto to = wanted_;
            wanted_ = {};
            openApp(to.first, to.second);
        }
        if (!app_.empty() && ask_.empty() && !writing_ && sinceFill_ >= kRefresh) {
            if (housed() && sinceKnown_ > 12.f) learn();
            refill();
        } else if (app_.empty() && housed() && sinceKnown_ > (looks_ < 3 ? 1.5f : 12.f)) learn();  // not under a question: its answer belongs to the row it was asked for
        if (call_.id) {
            line_ += dt, idle_ += dt;
            if (idle_ >= (call_.seconds > 0.f ? call_.seconds : 20.f)) return hangUp("timeout");
        }
        if (age_ < (call_.id && !mine_ ? 0.6f : kGuard)) return;
        for (const int k : in.keys) {
            if (call_.id) { if (callKey(k)) return; continue; }
            if (writing_) { if (writeKey(k)) return; continue; }
            if (k >= K_CHAR) continue;
            key(k);
            if (!open_ || age_ < kGuard) return;  // another page now: what is left was not meant for it
        }
        if (in.wheel && app_.empty() && !call_.id && !writing_) {
            const int to = tile_ + (in.wheel > 0 ? -kColumns : kColumns);
            if (to >= 0 && to < static_cast<int>(tiles().size())) tile_ = to, sinceTile_ = 0.f;
        }
        if (in.wheel && !app_.empty() && !call_.id && !writing_) scrollBy(in.wheel > 0 ? -70.f : 70.f);
        const bool moved = in.mx != lastX_ || in.my != lastY_;
        lastX_ = in.mx, lastY_ = in.my;
        if (!moved && !in.click) return;
        for (const Hit& h : hits_)
            if (vhnote::holds(h.at, in.mx, in.my)) {
                if (h.what == H_ITEM && moved) setFocus(h.index);
                if (h.what == H_TILE && moved && tile_ != h.index) tile_ = h.index, sinceTile_ = 0.f;
                if (h.what == H_CHIP && moved) setFocus(h.index / 16);
                if (h.what == H_ASK && moved) askYes_ = h.index == 1;
                if ((h.what == H_CALL || h.what == H_KEY) && moved) mark_ = h.index, pointed_ = true;
                if (in.click) click(h);
                return;
            }
    }

    // ---- drawing --------------------------------------------------------------------------------------------------
    // GLASS in px. STATUS: the clock; CARRIER: what stands at the right of it.
    void draw(const Canvas& c, const Box& glass, const std::string& clock, const std::string& carrier) {
        glass_ = glass, z_ = glass.w / kUnits;
        hits_.clear();
        if (housed()) ground(c);
        else box(c, {0.f, 0.f, kUnits, tall()}, corner(), ink(vhslate::kBg, 1.f));
        const bool sky = housed() && app_.empty() && !call_.id && !writing_;
        if (sky) skyline(c);
        if (app_.empty() && !style_.large && !call_.id && !writing_) box(c, {0.f, 0.f, kUnits, 170.f}, 26.f, ink(vhslate::kSurface, 1.f)), box(c, {0.f, 140.f, kUnits, 30.f}, 0.f, ink(vhslate::kBg, 1.f));
        text(c, clock, 26.f, 20.f, f(15.f), ink(sky ? 0xFFFFFF : vhslate::kText, 1.f));
        text(c, carrier, kUnits - 26.f, 20.f, f(14.f), ink(sky ? 0xFFFFFF : vhslate::kText2, 1.f), 2);
        if (call_.id) drawCall(c);
        else if (writing_) drawWriting(c);
        else {
            if (app_.empty()) drawHome(c, clock);
            else drawApp(c);
            if (!ask_.empty()) drawAsk(c);
        }
        if (!strips_.empty()) drawStrip(c);
    }

    // One of its signs anywhere on the screen, for the screens of the mods (screens_look.h): the middle and half the size in px.
    static void sign(const Canvas& c, int which, float cx, float cy, float half, uint32_t rgba) {
        Phone p;
        p.glass_ = {0.f, 0.f, kUnits, kUnits}, p.z_ = 1.f;
        p.icon(c, which, cx, cy, half, rgba);
    }

private:
    struct Place { std::string path; int focus; float scroll; std::string app; };
    struct LiveFrom { const From* is; std::string key; bool row; };
    struct LiveTab { const Tab* is; std::vector<LiveFrom> from; };
    struct LiveHouse { const House* is; std::vector<LiveTab> tabs; };
    bool housed() const { return style_.tabs && style_.large; }
    std::string webKey() const { for (const App& a : apps_) if (sameApp(a.key, "phone.web")) return a.key; return ""; }
    bool known(const std::string& path) const { return known_.count(path.substr(0, path.find('#'))) != 0; }
    static bool lists(const std::string& key) { return sameApp(key, "phone.web") || sameApp(key, "phone.docs"); }
    // Which sites and documents there are now: the first pages of the browser and of the documents say it. A tab for one that is not there would lead nowhere.
    void learn() {
        if (!housed()) return;
        sinceKnown_ = 0.f, ++looks_;
        std::set<std::string> now;
        std::vector<std::function<bool(const std::string&, Page&)>> ask;
        for (const App& a : apps_) if (lists(a.key)) ask.push_back(a.fill);  // a copy: it may take itself away
        for (const auto& fill : ask) {
            Page p;
            if (fill("", p)) for (const Item& i : p.items) if (!i.open.empty()) now.insert(i.open);
        }
        if (now != known_) known_ = std::move(now), sorted_ = false;
        if (!app_.empty()) refill();  // the table of the page that shows has to be the last one it gave: a press runs against that
    }
    const std::vector<LiveHouse>& live() const {
        if (sorted_) return live_;
        sorted_ = true, live_.clear();
        std::set<std::pair<std::string, std::string>> shown;  // pages that stand in a tab themselves
        for (const House& h : houses()) {
            LiveHouse one{&h, {}};
            for (const Tab& t : h.tabs) {
                LiveTab tab{&t, {}};
                if (&t == &h.tabs.front()) for (const char* name : h.locked) for (const App& a : apps_) if (sameApp(a.key, name)) tab.from.push_back({lockedFrom(), a.key, false});
                for (const From& f : t.from) for (const App& a : apps_) {
                    if (!sameApp(a.key, f.app)) continue;
                    if (lists(a.key) && *f.path && !known(f.path)) break;
                    tab.from.push_back({&f, a.key, f.link != nullptr});
                    if (!f.link) shown.insert({a.key, f.path});
                    break;
                }
                if (!tab.from.empty()) one.tabs.push_back(std::move(tab));
            }
            if (!one.tabs.empty()) live_.push_back(std::move(one));
        }
        for (size_t n = 0; n < live_.size();) {  // a tab of pointers only: what stands nowhere else is shown at once, the rest is no tab
            auto& tabs = live_[n].tabs;
            for (size_t k = 0; k < tabs.size();) {
                auto& from = tabs[k].from;
                if (std::all_of(from.begin(), from.end(), [](const LiveFrom& f) { return f.row; })) {
                    from.erase(std::remove_if(from.begin(), from.end(), [&](const LiveFrom& f) { return shown.count({f.key, f.is->path}) != 0 || sameApp(f.key, "vinco:notes"); }), from.end());
                    if (from.size() == 1) from[0].row = false;
                }
                if (from.empty()) tabs.erase(tabs.begin() + static_cast<std::ptrdiff_t>(k));
                else ++k;
            }
            if (tabs.empty()) live_.erase(live_.begin() + static_cast<std::ptrdiff_t>(n));
            else ++n;
        }
        return live_;
    }
    static const From* lockedFrom() { static const From f{""}; return &f; }
    bool hasHouse(const std::string& key) const {
        for (const LiveHouse& h : live()) for (const LiveTab& t : h.tabs) for (const LiveFrom& f : t.from) if (f.key == key) return true;
        return false;
    }
    int badgeOf(const LiveTab& t) const {
        int n = 0;
        for (const LiveFrom& f : t.from) if (f.is->badge) for (const App& a : apps_) if (a.key == f.key) n += a.badge;
        return std::min(n, 99);
    }
    const LiveHouse* here() const { if (in_) for (const LiveHouse& h : live()) if (h.is == in_) return &h; return nullptr; }
    const LiveTab* hereTab() const { if (const LiveHouse* h = here()) for (const LiveTab& t : h->tabs) if (t.is == on_) return &t; return nullptr; }
    bool atTab() const { return in_ && paths_.size() == 1; }
    size_t tabCount() const { const LiveHouse* const h = here(); return h ? h->tabs.size() : 0; }
    void enter(const House* h, const Tab* t, bool turns = true) {
        in_ = h, on_ = t;
        const LiveTab* const tab = hereTab();
        app_ = tab ? tab->from[0].key : "", paths_ = {{"", 0, 0.f, app_}};
        const auto all = tiles();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].house == h) tile_ = static_cast<int>(i);
        if (turns) turned();
    }
    void nextTab(int dir) {
        const LiveHouse* const h = here();
        if (!h || h->tabs.size() < 2) return;
        const int n = static_cast<int>(h->tabs.size());
        int at = 0;
        for (int i = 0; i < n; ++i) if (h->tabs[static_cast<size_t>(i)].is == on_) at = i;
        enter(in_, h->tabs[static_cast<size_t>((at + dir + n) % n)].is);
    }
    // The page of a tab: what its sources say, one after the other, each item with the app it belongs to. False: the phone turned meanwhile.
    bool compose(Page& out) {
        const LiveTab* const tab = hereTab();
        if (!tab) return false;
        const LiveTab t = *tab;  // a copy: an app may come or go while it is asked
        const int was = turns_;
        const auto pages = std::count_if(t.from.begin(), t.from.end(), [](const LiveFrom& f) { return !f.row; });
        out.title = in_->name;
        for (const LiveFrom& f : t.from) {
            if (f.row) {
                Item i;
                i.text = f.is->link, i.sub = f.is->sub, i.app = f.key, i.open = f.is->path, i.root = !*f.is->path;
                out.items.push_back(std::move(i));
                continue;
            }
            std::function<bool(const std::string&, Page&)> fill;
            std::string name;
            for (const App& a : apps_) if (a.key == f.key) fill = a.fill, name = a.name;
            Page p;
            const bool good = fill && fill(f.is->path, p);
            if (turns_ != was) return false;
            if (!good) {
                if (pages > 1) continue;
                Item i;
                i.kind = Item::TEXT, i.text = "Nothing here right now", p.items = {i};
            }
            // The tab above is the way: a row to a page that has a tab here would be a second one. What is left over (`rest`) goes without the tabs of all houses.
            p.items.erase(std::remove_if(p.items.begin(), p.items.end(), [&](const Item& i) { return !i.open.empty() && i.act < 0 && elsewhere(f.key, i.open, t.is->rest); }), p.items.end());
            if (pages > 1 && !p.items.empty()) {
                Item i;
                i.kind = Item::SECTION, i.text = p.title.empty() ? name : p.title;
                out.items.push_back(std::move(i));
            }
            for (Item& i : p.items) i.app = f.key, out.items.push_back(std::move(i));
        }
        if (out.items.empty()) {
            Item i;
            i.kind = Item::TEXT, i.text = "Nothing here right now", out.items = {i};
        }
        return true;
    }
    bool elsewhere(const std::string& key, const std::string& path, bool any) const {
        for (const LiveHouse& h : live()) if (any || h.is == in_) for (const LiveTab& t : h.tabs) if (t.is != on_) for (const LiveFrom& f : t.from) if (f.key == key && path == f.is->path) return true;
        return false;
    }
    // The blocks of the new look, as the older ones know them.
    void plain(Page& p) const {
        if (housed()) {  // and the older ones in the new look, so that every app has it: "on" and "off" are a switch, a card with your picture is a paper, two short buttons stand side by side
            const auto brief = [&](const Item& i) { return i.kind == Item::BUTTON && !i.half && !i.top && i.sub.empty() && wide(say(i.text) + (i.right.empty() ? "" : "  " + say(i.right)), f(15.5f)) <= kUnits / 2 - kPad - 34.f; };
            for (size_t n = 0; n < p.items.size();)  // a name with nothing under it
                if (p.items[n].kind == Item::SECTION && (n + 1 == p.items.size() || p.items[n + 1].kind == Item::SECTION)) p.items.erase(p.items.begin() + static_cast<std::ptrdiff_t>(n)); else ++n;
            for (size_t n = 0; n < p.items.size(); ++n) {
                Item& i = p.items[n];
                if ((i.kind == Item::ROW || i.kind == Item::BUTTON) && i.act >= 0 && i.open.empty() && !i.pictured() && (i.right == "on" || i.right == "off")) i.kind = Item::SWITCH, i.value = i.right == "on" ? 1.f : 0.f, i.right.clear();
                if (i.kind == Item::CARD && i.face) i.paper = true;
                if (brief(i)) {
                    size_t end = n + 1;
                    while (end < p.items.size() && p.items[end].kind == Item::BUTTON) ++end;
                    if (end == n + 2 && brief(p.items[n + 1]) && p.items[n + 1].app == i.app) i.half = p.items[n + 1].half = true;
                    n = end - 1;
                }
            }
            return;
        }
        for (Item& i : p.items) {
            i.half = i.top = i.paper = false;
            if (i.kind == Item::NOTICE) i.kind = Item::TEXT, i.text += i.sub.empty() ? "" : ". " + say(i.sub), i.sub.clear();
            else if (i.kind == Item::SWITCH) i.kind = Item::ROW, i.right = i.value > 0.5f ? "on" : "off";
            else if (i.kind == Item::CHOICE) i.kind = Item::STEP, i.right = i.chosen > 0 && i.chosen <= static_cast<int>(i.fields.size()) ? i.fields[static_cast<size_t>(i.chosen - 1)].first : "";
        }
    }
    // What is half scrolled out of the page is cut at its edges: areas exactly, a line of text is there or not.
    struct Cut { const Canvas* to; float top, bottom; };
    static Cut& cut() { static Cut k{}; return k; }
    static Canvas cutting(const Canvas& c, float top, float bottom) {
        cut() = {&c, top, bottom};
        Canvas k = c;
        k.rect = [](float x, float y, float w, float h, uint32_t rgba) {
            const float a = std::max(y, cut().top), b = std::min(y + h, cut().bottom);
            if (b > a) cut().to->rect(x, a, w, b - a, rgba);
        };
        if (c.poly) k.poly = [](const float* xy, int count, uint32_t rgba) {  // all shapes here are convex
            std::vector<float> in(xy, xy + count * 2), out;
            for (const int side : {0, 1}) {
                const float at = side ? cut().bottom : cut().top;
                const auto inside = [&](float y) { return side ? y <= at : y >= at; };
                out.clear();
                for (size_t i = 0; i + 1 < in.size(); i += 2) {
                    const size_t j = (i + 2) % in.size();
                    if (inside(in[i + 1])) out.push_back(in[i]), out.push_back(in[i + 1]);
                    if (inside(in[i + 1]) != inside(in[j + 1])) out.push_back(in[i] + (in[j] - in[i]) * (at - in[i + 1]) / (in[j + 1] - in[i + 1])), out.push_back(at);
                }
                in = out;
            }
            if (in.size() >= 6) cut().to->poly(in.data(), static_cast<int>(in.size() / 2), rgba);
        };
        k.text = [](const char* s, float x, float y, float size, uint32_t rgba, int align) {
            if (y >= cut().top && y + size * 1.2f <= cut().bottom) cut().to->text(s, x, y, size, rgba, align);
        };
        return k;
    }
    enum What { H_TILE, H_ITEM, H_BACK, H_ASK, H_CALL, H_KEY, H_STRIP, H_TAB, H_CHIP };
    struct Hit { Box at; int what, index; };

    float tall() const { return glass_.w > 0.f ? glass_.h / glass_.w * kUnits : kUnits * kAspect; }
    void turned() { ++turns_, age_ = 0.f, ask_.clear(), why_.clear(), flash_ = 0.f, refill(true); }
    void home() { ++turns_, in_ = nullptr, on_ = nullptr, app_.clear(), paths_.clear(), page_ = {}, heights_.clear(), ask_.clear(), why_.clear(), flash_ = 0.f, age_ = 0.f; }
    App* current() { for (App& a : apps_) if (a.key == app_) return &a; return nullptr; }
    // ---- the words and measures of the larger one; of the one as before nothing is changed
    float f(float size) const { return style_.large ? std::max(kLeast, size * (size > 30.f ? 1.12f : 1.17f) * style_.text) : size; }
    float fitSize(const std::string& s, float size, float room) const {  // what has no second line grows only as far as there is room
        const float has = wide(s, size);
        return has <= room ? size : std::max(kLeast, size * room / has);
    }
    void title(const Canvas& c, const std::string& s, float x, float room) const {  // the larger one: a long one is smaller, a very long one has two lines
        const float mid = kTop + kTitle / 2, small = std::min(f(16.f), 20.f);
        if (!style_.large || wide(s, kLeast + 1.3f) <= room) return text(c, s, x, mid, style_.large ? fitSize(s, f(23.f), room) : 23.f, ink(vhslate::kText, 1.f), 0, room);
        const auto ls = vhnote::lines(s, room, small, 2);
        words(c, ls, x, mid - static_cast<float>(ls.size()) * small * 0.59f, small, small * 1.18f, ink(vhslate::kText, 1.f));
    }
    void footer(const Canvas& c, const std::string& s) const {
        text(c, s, kUnits / 2, footMid(), style_.large ? fitSize(s, f(13.5f), kUnits - 24.f) : 13.5f, ink(vhslate::kText3, 1.f), 1, kUnits - 20.f);
    }
    float u(float length) const { return style_.large ? length * 1.17f * std::max(1.f, style_.text) : length; }
    float corner() const { return style_.large ? 28.5f : 26.f; }
    float foot() const { return style_.large ? 38.f : kFoot; }
    float footMid() const { return tall() - (style_.large ? 21.f : 16.f); }
    void refill(bool fresh = false) {  // FRESH: another page than before. A page opens at its top, also when the first choice is further down
        sinceFill_ = 0.f;
        const bool seen = !fresh && paths_.size() && inView(paths_.back().focus);
        App* a = current();
        if (!a || paths_.empty()) return home();
        Page p;
        const std::string key = app_, name = a->name, path = paths_.back().path;  // copies: the app may take itself away meanwhile
        const auto fill = a->fill;
        if (atTab() && !hereTab()) return home();  // its last source went
        const int was = turns_;
        const bool good = atTab() ? compose(p) : fill(path, p);
        if (turns_ != was || app_ != key || paths_.empty()) return;  // the app went while it was asked
        if (!good) {
            p = {};
            p.title = name;
            Item t;
            t.kind = Item::TEXT, t.text = "Nothing here right now";
            p.items.push_back(t);
        }
        if (p.items.size() > 80) p.items.resize(80);
        plain(p), page_ = std::move(p), heights_.clear();
        Place& at = paths_.back();
        if (at.focus < 0 || at.focus >= count() || !page_.items[static_cast<size_t>(at.focus)].focus()) at.focus = nextFocus(std::max(at.focus, 0) - 1, 1);  // from the top when there was nothing to choose before
        if (seen) follow();
        else clampScroll();
    }
    int count() const { return static_cast<int>(page_.items.size()); }
    int nextFocus(int from, int dir) const {  // -1: there is none that way
        for (int i = from + dir; i >= 0 && i < count(); i += dir) if (page_.items[static_cast<size_t>(i)].focus()) return i;
        if (dir > 0) for (int i = std::min(from, count() - 1); i >= 0; --i) if (page_.items[static_cast<size_t>(i)].focus()) return i;
        return -1;
    }
    void setFocus(int i) { if (!paths_.empty() && i >= 0 && i < count() && page_.items[static_cast<size_t>(i)].focus()) paths_.back().focus = i; }

    // ---- keys
    void key(int k) {
        if (!ask_.empty()) {
            if (k == K_LEFT || k == K_UP) askYes_ = false;
            else if (k == K_RIGHT || k == K_DOWN) askYes_ = true;
            else if (k == K_BACK) ask_.clear(), age_ = 0.f;
            else if (k == K_ENTER) answer(askYes_);
            return;
        }
        if (app_.empty()) {
            const auto all = tiles();
            const int n = static_cast<int>(all.size());
            if (k == K_BACK) return shut();
            if (!n || k == K_PREV || k == K_NEXT) return;
            sinceTile_ = 0.f;
            if (k == K_ENTER) return openTile(all[static_cast<size_t>(std::clamp(tile_, 0, n - 1))]);
            const int to = tile_ + (k == K_LEFT ? -1 : k == K_RIGHT ? 1 : k == K_UP ? -kColumns : kColumns);
            if (to >= 0 && to < n) tile_ = to;
            else if (k == K_DOWN && tile_ / kColumns < (n - 1) / kColumns) tile_ = n - 1;
            return;
        }
        if (k == K_BACK) return back();
        if (k == K_PREV || k == K_NEXT) return nextTab(k == K_PREV ? -1 : 1);
        Place& at = paths_.back();
        if (k == K_UP || k == K_DOWN) {
            const int dir = k == K_UP ? -1 : 1;
            const int to = nextSeen(dir);
            // nothing to choose near by: what stands between can still be read
            if (to < 0 || !reach(to)) scrollBy(static_cast<float>(dir) * 90.f);
            else at.focus = to, follow();
            return;
        }
        if (at.focus < 0 || at.focus >= count()) return;
        if (!inView(at.focus)) return follow();  // nobody presses what they can't see: the first press shows it
        const Item& i = page_.items[static_cast<size_t>(at.focus)];
        if (const int other = beside(at.focus); other >= 0 && page_.items[static_cast<size_t>(other)].focus() && k == (other > at.focus ? K_RIGHT : K_LEFT)) { at.focus = other; return; }
        if (i.kind == Item::STEP || i.kind == Item::CHOICE) {
            if (k == K_LEFT || k == K_RIGHT) press(i, k == K_LEFT ? -1 : 1);
            else if (k == K_ENTER) press(i, 1);
        } else if (k == K_ENTER || (k == K_RIGHT && !i.open.empty())) choose(i);
        else if (k == K_LEFT) back();
    }
    void click(const Hit& h) {
        if (h.what == H_STRIP) { if (!strips_.empty()) strips_.erase(strips_.begin()); return; }
        if (h.what == H_CALL) { if (call_.id) pressCall(h.index); return; }
        if (h.what == H_KEY) { if (writing_) pressKey(h.index); return; }
        if (call_.id || writing_) return;
        if (h.what == H_ASK) return answer(h.index == 1);
        if (!ask_.empty()) return;
        if (h.what == H_TILE) {
            if (const auto all = tiles(); h.index < static_cast<int>(all.size())) openTile(all[static_cast<size_t>(h.index)]);
            return;
        }
        if (h.what == H_TAB) {
            if (const LiveHouse* const to = here(); to && h.index < static_cast<int>(to->tabs.size())) enter(in_, to->tabs[static_cast<size_t>(h.index)].is);
            return;
        }
        if (h.what == H_CHIP) {
            if (h.index / 16 >= count()) return;
            setFocus(h.index / 16);
            const Item i = page_.items[static_cast<size_t>(h.index / 16)];
            return choice(i, h.index % 16);
        }
        if (h.what == H_BACK) return back();
        if (h.what != H_ITEM || h.index >= count()) return;
        setFocus(h.index);
        const Item& i = page_.items[static_cast<size_t>(h.index)];
        if (i.kind == Item::CHOICE) return;  // beside its words
        if (i.kind == Item::STEP) press(i, lastX_ < h.at.x + h.at.w / 2 ? -1 : 1);
        else choose(i);
    }
    void openTile(const Tile& t) {
        if (!t.house) { openApp(std::string(t.app)); return; }
        for (const LiveHouse& h : live()) if (h.is == t.house) return enter(h.is, h.tabs[0].is);
    }
    void back() {
        if (paths_.size() > 1) paths_.pop_back(), app_ = paths_.back().app, turned();
        else home();
    }
    void choose(const Item& i) {
        if (!i.why.empty()) { why_ = i.why, flash_ = 2.5f; return; }
        if (i.kind == Item::INPUT) {
            Writing w;
            w.title = page_.title, w.text = i.text, w.hint = i.sub, w.typed = i.typed, w.most = i.letters, w.number = i.number;
            const std::string of = i.app.empty() ? app_ : i.app, page = app_;
            const int act = i.act;
            w.then = [this, of, page, act](bool kept, const std::string& text) {
                const App* a = byKey(of);
                if (!kept || app_ != page || !a || !a->type) return;
                const auto does = a->type;
                does(act, text);
            };
            write(std::move(w));
            return;
        }
        if (!i.confirm.empty()) { ask_ = i.confirm, askDanger_ = i.danger, askYes_ = !i.danger, askAct_ = i.act, askOpen_ = i.open, askApp_ = i.app, askRoot_ = i.root, age_ = 0.f; return; }
        go(i.act, i.open, i.app, i.root);
    }
    void go(int act, std::string open, std::string of, bool root = false) {  // copies: the page is made anew on the way
        if (of.empty()) of = app_;
        if (act >= 0) if (App* a = byKey(of); a && a->press) {
            const int was = turns_;
            const auto press = a->press;
            press(act, 0);
            if (turns_ != was || paths_.empty()) return;
        }
        if (open.empty() && !root) { age_ = 0.f, refill(); return; }
        if (const LiveHouse* const h = here())  // a page that has a tab of this app: that tab, not a copy of it
            for (const LiveTab& t : h->tabs) for (const LiveFrom& f : t.from) if (!f.row && f.key == of && open == f.is->path) return enter(in_, t.is);
        if (!byKey(of)) return refill();
        if (paths_.size() < 12) app_ = of, paths_.push_back({open, 0, 0.f, of});
        turned();
    }
    void choice(const Item& i, int which) {
        if (!i.why.empty()) { why_ = i.why, flash_ = 2.5f; return; }
        if (which >= 1 && which <= static_cast<int>(i.fields.size())) sends(i, which);
    }
    App* byKey(const std::string& key) { for (App& a : apps_) if (a.key == key) return &a; return nullptr; }
    void press(const Item& i, int dir) {
        if (!i.why.empty()) { why_ = i.why, flash_ = 2.5f; return; }
        if (const int n = static_cast<int>(i.fields.size()); i.chosen > 0 && n > 0) return sends(i, (i.chosen - 1 + dir + n) % n + 1);  // a CHOICE
        sends(i, dir);
    }
    void sends(const Item& i, int number) {
        const int act = i.act, was = turns_;
        if (App* a = byKey(i.app.empty() ? app_ : i.app); a && a->press && act >= 0) {
            const auto does = a->press;
            does(act, number);
        }
        if (turns_ == was && !paths_.empty()) refill();
    }
    void answer(bool yes) {
        const int act = askAct_;
        const std::string open = askOpen_, of = askApp_;
        const bool root = askRoot_;
        ask_.clear(), age_ = 0.f;
        if (yes) go(act, open, of, root);
    }

    // ---- a call
    void endCall() { lastCall_ = call_.name, sinceCall_ = 0.f, call_ = {}, age_ = 0.f, mark_ = -1, flash_ = 0.f, sinceFill_ = kRefresh; }
    void finishCall(const std::string& option, const char* why) {
        const auto answer = call_.answer;
        endCall();
        if (answer) answer(option, why);  // last: they may go on asking
    }
    void hangUp(const char* why) { if (call_.id) finishCall("", why); }
    void pressCall(int i) {  // the last one: hang up. A plain call is turned down with it
        const int n = static_cast<int>(call_.options.size());
        if (i < 0 || i > n) return;
        mark_ = i;
        if (i == n) return plain_ ? finishCall("no", "") : hangUp("closed");
        const vhnote::Option& o = call_.options[static_cast<size_t>(i)];
        if (!o.why.empty()) { why_ = o.why, flash_ = 2.5f; return; }
        finishCall(std::string(o.id), "");
    }
    bool callKey(int k) {  // true: the call is over, or another one
        const int id = call_.id, all = static_cast<int>(call_.options.size()) + 1;
        if (k == K_ESC || k == K_BACK) pressCall(all - 1);
        else if (k == K_ENTER) { if (mark_ >= 0) pressCall(mark_); }
        else if (k == K_UP || k == K_LEFT) mark_ = mark_ < 0 ? all - 1 : (mark_ + all - 1) % all;
        else if (k == K_DOWN || k == K_RIGHT) mark_ = (mark_ + 1) % all;
        else if (k == K_YES && plain_) pressCall(0);
        else if (k == K_NO && plain_) pressCall(1);
        else if (k > K_CHAR + '0' && k < K_CHAR + '0' + all) pressCall(k - K_CHAR - '1');
        return call_.id != id;
    }
    // ---- writing
    void writeEnd(bool kept) {
        if (!writing_) return;
        const Writing w = std::move(write_);
        write_ = {}, writing_ = false, age_ = 0.f, mark_ = -1;
        if (w.then) w.then(kept, w.typed);
        if (open_) refreshSoon();
    }
    static int letters(const std::string& s) { int n = 0; for (const char ch : s) n += (ch & 0xC0) != 0x80; return n; }
    void put(const std::string& s) {
        if (s.empty() || letters(write_.typed) >= write_.most || write_.typed.size() + s.size() > write_.bytes) return;
        if (write_.number && (s[0] < '0' || s[0] > '9')) return;
        write_.typed += s;
    }
    void dropLetter() {
        std::string& t = write_.typed;
        while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
    }
    static std::string utf8(uint32_t ch) {
        std::string s;
        if (ch < 0x80) s += static_cast<char>(ch);
        else if (ch < 0x800) s += static_cast<char>(0xC0 | ch >> 6), s += static_cast<char>(0x80 | (ch & 0x3F));
        else if (ch < 0x10000) s += static_cast<char>(0xE0 | ch >> 12), s += static_cast<char>(0x80 | (ch >> 6 & 0x3F)), s += static_cast<char>(0x80 | (ch & 0x3F));
        else s += static_cast<char>(0xF0 | ch >> 18), s += static_cast<char>(0x80 | (ch >> 12 & 0x3F)), s += static_cast<char>(0x80 | (ch >> 6 & 0x3F)), s += static_cast<char>(0x80 | (ch & 0x3F));
        return s;
    }
    bool writeKey(int k) {  // true: it is over
        if (k >= K_CHAR) put(utf8(static_cast<uint32_t>(k - K_CHAR))), mark_ = -1;
        else if (k == K_BACK) dropLetter();
        else if (k == K_ESC) return writeEnd(false), true;
        else if (k == K_ENTER) { if (mark_ < 0 || pointed_) return writeEnd(true), true; pressKey(mark_); return !writing_; }  // where the pointer lies nobody chose: it lay on Cancel, and Enter threw the text away (2026-12-28)
        else if (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT) moveKey(k);
        return false;
    }
    // The keys on the glass, and the two buttons over them: one list for the drawing, the pointer and the arrows.
    enum { KEY_CANCEL = -3, KEY_DONE = -2, KEY_DROP = -1, KEY_LETTER = 0 };
    struct GlassKey { Box at; std::string letter; int does; };
    std::vector<GlassKey> glassKeys(float buttonsAt) const {
        std::vector<GlassKey> out;
        const float bw = (kUnits - 2 * kPad - 10.f) / 2, high = u(44.f);
        out.push_back({{kPad, buttonsAt, bw, high}, "Cancel", KEY_CANCEL});
        out.push_back({{kPad + bw + 10.f, buttonsAt, bw, high}, "Done", KEY_DONE});
        const int lang = std::clamp(vhlang::current().load(std::memory_order_relaxed), 0, 2);
        static const std::vector<std::string> kRows[3] = {{"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
                                                          {"1234567890", "QWERTZUIOP\xC3\x9C", "ASDFGHJKL\xC3\x96\xC3\x84", "YXCVBNM"},
                                                          {"1234567890", "QWERTYUIOP", "ASDFGHJKL\xC3\x91", "ZXCVBNM"}};
        static const std::vector<std::string> kDigits = {"123", "456", "789", "0"};
        const std::vector<std::string>& rows = write_.number ? kDigits : kRows[lang];
        const std::string& t = write_.typed;
        const bool capitals = t.empty() || t.back() == ' ' || t.back() == '-';  // as a phone does it: the first letter of a word
        const size_t many = rows.size() + (write_.number ? 0 : 1);
        const float pitch = std::min(style_.large ? 50.f : 38.f, (tall() - foot() - (buttonsAt + high + 12.f)) / static_cast<float>(many)), top = tall() - foot() - pitch * static_cast<float>(many);
        const float across = kUnits - 20.f, one = write_.number ? 96.f : across / 11.f;
        for (size_t r = 0; r < rows.size(); ++r) {
            std::vector<std::string> row;
            for (const char ch : rows[r]) { if ((ch & 0xC0) == 0x80) row.back() += ch; else row.push_back(std::string(1, ch)); }
            const bool last = r + 1 == rows.size();
            const float drop = last ? one * (write_.number ? 1.f : 1.6f) : 0.f, w = one * static_cast<float>(row.size()) + drop, y = top + pitch * static_cast<float>(r);
            float x = (kUnits - w) / 2;
            for (std::string& s : row) {
                if (!capitals && !write_.number) { if (s.size() == 1 && s[0] >= 'A') s[0] += 32; else if (s.size() == 2) s[1] = static_cast<char>(s[1] + 0x20); }
                out.push_back({{x + 2.f, y + 2.5f, one - 4.f, pitch - 5.f}, s, KEY_LETTER}), x += one;
            }
            if (last) out.push_back({{x + 2.f, y + 2.5f, drop - 4.f, pitch - 5.f}, "", KEY_DROP});
        }
        if (!write_.number) {
            const float y = top + pitch * static_cast<float>(rows.size());
            float x = (kUnits - one * 9.f) / 2;
            for (const char* s : {"-", " ", ".", "'"}) {
                const float w = *s == ' ' ? one * 6.f : one;
                out.push_back({{x + 2.f, y + 2.5f, w - 4.f, pitch - 5.f}, s, KEY_LETTER}), x += w;
            }
        }
        return out;
    }
    void pressKey(int i) {
        const auto keys = glassKeys(buttons_);
        if (i < 0 || i >= static_cast<int>(keys.size())) return;
        const GlassKey k = keys[static_cast<size_t>(i)];
        if (k.does == KEY_CANCEL) writeEnd(false);
        else if (k.does == KEY_DONE) writeEnd(true);
        else if (k.does == KEY_DROP) dropLetter();
        else put(k.letter);
    }
    void moveKey(int k) {  // to the nearest one that way; the first arrow marks Done
        pointed_ = false;
        const auto keys = glassKeys(buttons_);
        if (mark_ < 0 || mark_ >= static_cast<int>(keys.size())) { mark_ = 1; if (k != K_DOWN) return; }
        const Box from = keys[static_cast<size_t>(mark_)].at;
        const float cx = from.x + from.w / 2, cy = from.y + from.h / 2;
        float best = 1e9f;
        int to = mark_;
        for (size_t i = 0; i < keys.size(); ++i) {
            const Box& b = keys[i].at;
            const float dx = b.x + b.w / 2 - cx, dy = b.y + b.h / 2 - cy;
            const bool side = k == K_LEFT || k == K_RIGHT, that = side ? std::fabs(dy) < 4.f && (k == K_LEFT ? dx < -1.f : dx > 1.f) : k == K_UP ? dy < -4.f : dy > 4.f;
            const float way = side ? std::fabs(dx) : std::fabs(dy) * 8.f + std::fabs(dx);
            if (that && way < best) best = way, to = static_cast<int>(i);
        }
        mark_ = to;
    }

    // ---- places
    static constexpr int kColumns = 4;
    float tabsTall() const { return housed() && !app_.empty() && tabCount() > 1 ? std::max(40.f, f(15.f) * 1.24f + 20.f) : 0.f; }
    float viewTop() const { return kTop + kTitle + tabsTall(); }
    bool halves() const { return housed() && style_.text < 1.2f; }  // with very large words there is no room for two side by side
    int beside(int n) const {  // the other half of a pair, -1 none. Pairs are counted from the first half of a run
        const auto is = [this](int i) { return i >= 0 && i < count() && page_.items[static_cast<size_t>(i)].half && !page_.items[static_cast<size_t>(i)].top; };
        if (!halves() || !is(n)) return -1;
        int first = n;
        while (is(first - 1)) --first;
        const int other = (n - first) % 2 ? n - 1 : n + 1;
        return is(other) ? other : -1;
    }
    float viewTall() const { return tall() - viewTop() - foot(); }
    static float wide(const std::string& s, float px) { return vhnote::wide(s, px); }
    static constexpr float kPhotoWide = kUnits - 2 * kPad + 8.f, kPhotoTall = kPhotoWide * 9.f / 16.f, kThumbTall = 46.f, kThumbWide = kThumbTall * 16.f / 9.f;
    // A card: ASIDE is the place of its picture or its face at the left, under the title. The name stands beside it, and as many fields as
    // have room there; the others follow below in the whole width.
    struct CardPlan { float aside, tall; size_t beside; };
    static constexpr float kAsideTall = 72.f, kFaceWide = 60.f, kCardPicture = kAsideTall * 16.f / 9.f;
    // The fields of a card of the larger one: a long one has a line of its own, and its words go on in the next one.
    struct CardField { size_t which; float x, y, w; std::vector<std::string> name, value; };
    std::vector<CardField> cardFields(const Item& i, float* end) const {
        std::vector<CardField> out;
        const float in = kUnits - 2 * kPad + 8.f - 24.f, half = in / 2;
        const float aside = i.face ? kFaceWide + 12.f : i.pictured() ? kCardPicture + 12.f : 0.f;
        float y = cardName(i) + static_cast<float>(nameLines(i).size()) * f(18.5f) * 1.2f + 4.f, x = 0.f, row = 0.f;
        bool beside = aside > 0.f;  // the first lines stand at the right of the picture
        const float under = cardBand(i) + 8.f + kAsideTall + 10.f;
        for (size_t n = 0; n < i.fields.size() && n < 8; ++n) {
            const std::string name = say(i.fields[n].first), value = say(i.fields[n].second);
            if (beside && x <= 0.f && y + f(12.5f) * 2.6f > under) beside = false, y = std::max(y, under);
            const float left = beside ? aside : 0.f, full = in - left, part = beside ? full : half;
            const bool longOne = beside || wide(name, f(12.5f)) > part - 8.f || wide(value, f(15.5f)) > part - 8.f;
            if (x > 0.f && longOne) y += row, x = row = 0.f;
            CardField k{n, left + x, y, longOne ? full : part - 8.f, {}, {}};
            k.name = vhnote::lines(name, k.w, f(12.5f), 2), k.value = vhnote::lines(value, k.w, f(15.5f), 4);
            const float tallOne = static_cast<float>(k.name.size()) * f(12.5f) * 1.2f + static_cast<float>(k.value.size()) * f(15.5f) * 1.24f + 7.f;
            out.push_back(std::move(k));
            row = std::max(row, tallOne);
            if (longOne || x > 0.f) y += row, x = row = 0.f;
            else x = half;
        }
        y += row;
        if (aside > 0.f) y = std::max(y, under);
        if (end) *end = y;
        return out;
    }
    float markWide(const Item& i) const { return i.right.empty() ? 0.f : std::min(wide(say(i.right), f(14.f)) + 20.f, (kUnits - 2 * kPad + 8.f) * 0.5f); }
    std::vector<std::string> bandLines(const Item& i) const {  // what the card is: smaller, then two lines
        const float room = kUnits - 2 * kPad + 8.f - 24.f - markWide(i);
        if (i.paper) {
            auto ls = vhnote::lines(say(i.text), room, f(14.f), 3);
            return ls.insert(ls.begin(), "LEONIDA"), ls;
        }
        return wide(say(i.text), kLeast) <= room ? std::vector<std::string>{say(i.text)} : vhnote::lines(say(i.text), room, f(14.f), 3);
    }
    float cardBand(const Item& i) const { return u(34.f) + static_cast<float>(bandLines(i).size() - 1) * f(14.f) * 1.24f; }
    float cardName(const Item& i) const { return cardBand(i) + 10.f; }
    std::vector<std::string> nameLines(const Item& i) const {
        const float aside = i.face ? kFaceWide + 12.f : i.pictured() ? kCardPicture + 12.f : 0.f;
        return i.sub.empty() ? std::vector<std::string>{} : vhnote::lines(say(i.sub), kUnits - 2 * kPad + 8.f - 24.f - aside, f(18.5f), 3);
    }
    CardPlan cardPlan(const Item& i) const {
        const size_t n = std::min<size_t>(i.fields.size(), 8);
        const float aside = i.face ? kFaceWide : i.pictured() ? kCardPicture : 0.f;
        if (style_.large) {
            float end = 0.f;
            cardFields(i, &end);
            return {aside, end + 14.f, 0};
        }
        if (aside <= 0.f) return {0.f, 86.f + static_cast<float>((n + 1) / 2) * 44.f, 0};
        const size_t beside = std::min<size_t>(n, i.face ? 2 : 1);
        return {aside, 130.f + static_cast<float>((n - beside + 1) / 2) * 44.f, beside};
    }
    // A row of the larger one: its words go on in the next line, and it grows with them.
    struct RowPlan { std::vector<std::string> main, sub, below; float past, arrow, value, room, tall; };  // BELOW: a value too long to stand beside the name
    RowPlan rowPlan(const Item& i) const {
        RowPlan p;
        const float w = kUnits - 2 * kPad;
        const bool step = i.kind == Item::STEP;
        const std::string value = say(i.right);
        p.past = i.pictured() ? kThumbWide + 8.f : 0.f, p.arrow = i.kind == Item::SWITCH ? 56.f : step || (i.open.empty() && !i.root) ? 0.f : 18.f;
        const float full = w - 12.f - p.past - p.arrow;
        p.value = value.empty() ? 0.f : wide(value, f(16.5f));
        if (p.value > (step ? w * 0.5f : std::max(w * 0.5f, full - wide(say(i.text), f(17.5f)) - 12.f))) p.below = vhnote::lines(value, step ? full - 40.f : full, f(16.5f), 3), p.value = 0.f;
        p.room = full - (!p.below.empty() ? 0.f : step ? std::max(p.value, 70.f) + 56.f : p.value > 0.f ? p.value + 12.f : 0.f);
        const std::string name = say(i.text);
        if (wide(name, f(17.5f)) <= p.room * 1.1f) p.main = {name};  // a hair too long: a little smaller (label)
        else p.main = vhnote::lines(name, p.room, f(17.5f), 5);
        if (!i.sub.empty()) p.sub = vhnote::lines(say(i.sub), step ? p.room : full, f(14.f), 6);
        const float words = static_cast<float>(p.main.size()) * f(17.5f) * 1.24f + static_cast<float>(p.sub.size()) * f(14.f) * 1.24f + static_cast<float>(p.below.size()) * f(16.5f) * 1.24f + (p.below.empty() ? 0.f : 4.f);
        p.tall = std::max(i.pictured() ? 66.f : 54.f, words + 24.f);
        return p;
    }
    // A name with a value at its right; when there is no room for both, the name goes on below and the value stands under it. -> how high
    float pair(const Canvas* c, const Item& i, float x, float y, float w, float size, uint32_t name, uint32_t value) const {
        const std::string l = say(i.text), r = say(i.right);
        const float next = size * 1.24f, rw = r.empty() ? 0.f : wide(r, size) + 12.f;
        if (wide(l, size) + rw <= w) {
            if (c) text(*c, l, x, y + next / 2, size, name), text(*c, r, x + w, y + next / 2, size, value, 2);
            return next;
        }
        const auto a = vhnote::lines(l, w, size, 4), b = r.empty() ? std::vector<std::string>{} : vhnote::lines(r, w, size, 2);
        if (c) words(*c, b, x, words(*c, a, x, y, size, next, name), size, next, value);
        return static_cast<float>(a.size() + b.size()) * next;
    }
    // What a button says under its words: the price or state, and the explanation.
    static std::string under(const Item& i) {
        const std::string right = say(i.right), sub = say(i.sub);
        return right.empty() || sub.empty() ? right + sub : right + ". " + sub;
    }
    float heightLarge(const Item& i) const {
        const float w = kUnits - 2 * kPad;
        switch (i.kind) {
            case Item::HEAD: return (i.right.empty() ? 14.f : u(52.f) - f(15.5f) * 0.5f) + static_cast<float>(vhnote::lines(say(i.text), w, f(15.5f), 3).size()) * f(15.5f) * 1.24f + (i.sub.empty() ? 6.f : static_cast<float>(vhnote::lines(say(i.sub), w, f(14.5f), 4).size()) * f(14.5f) * 1.24f + 10.f);
            case Item::SECTION: return u(38.f) + static_cast<float>(vhnote::lines(say(i.text), w, f(14.5f), 3).size() - 1) * f(14.5f) * 1.24f;
            case Item::TEXT: return static_cast<float>(vhnote::lines(say(i.text), w, f(16.5f), 24).size()) * f(16.5f) * 1.32f + 12.f;
            case Item::BUTTON: return static_cast<float>(vhnote::lines(say(i.text), w - 24.f, f(17.5f), 3).size()) * f(17.5f) * 1.24f + 38.f +
                (under(i).empty() ? 0.f : static_cast<float>(vhnote::lines(under(i), w - 24.f, f(14.f), 2).size()) * f(14.f) * 1.24f);
            case Item::BAR: return pair(nullptr, i, 0.f, 0.f, w, f(15.5f), 0, 0) + 30.f;
            case Item::CHART: return u(103.f) + pair(nullptr, i, 0.f, 0.f, w - 12.f, f(15.f), 0, 0) + 8.f;
            case Item::CARD: return cardPlan(i).tall;
            case Item::PHOTO: {
                const float value = i.right.empty() ? 0.f : std::min(wide(say(i.right), f(16.5f)), w * 0.5f) + 12.f;
                const float words = (i.text.empty() && i.right.empty() ? 0.f : static_cast<float>(std::max<size_t>(1, vhnote::lines(say(i.text), w - value, f(17.5f), 3).size())) * f(17.5f) * 1.24f) +
                                    (i.sub.empty() ? 0.f : static_cast<float>(vhnote::lines(say(i.sub), w, f(14.f), 4).size()) * f(14.f) * 1.24f);
                return kPhotoTall + words + 18.f;
            }
            case Item::NOTICE: return static_cast<float>(vhnote::lines(say(i.text), w - 16.f, f(16.f), 8).size()) * f(16.f) * 1.28f + (i.sub.empty() ? 0.f : static_cast<float>(vhnote::lines(say(i.sub), w - 16.f, f(14.f), 4).size()) * f(14.f) * 1.24f) + 30.f;
            case Item::CHOICE: return (i.text.empty() ? 0.f : static_cast<float>(vhnote::lines(say(i.text), w, f(15.f), 3).size()) * f(15.f) * 1.24f + 6.f) + chipTall(i) * static_cast<float>(chipRows(i)) + 10.f;
            case Item::INPUT: return static_cast<float>(vhnote::lines(say(i.text), w, f(15.f), 3).size()) * f(15.f) * 1.24f + u(44.f) + 18.f;
            default: return rowPlan(i).tall;
        }
    }
    // ---- the blocks of the look with tabs
    int chipColumns(const Item& i) const {  // two side by side, as long as every word has room in one or two lines
        for (const auto& o : i.fields) if (vhnote::lines(say(o.first), 150.f, f(15.f), 3).size() > 1 || !halves()) return 1;
        return i.fields.size() > 1 ? 2 : 1;
    }
    int chipRows(const Item& i) const { const int k = chipColumns(i); return (static_cast<int>(i.fields.size()) + k - 1) / k; }
    float chipWide(const Item& i) const { return chipColumns(i) == 2 ? (kUnits - 2 * kPad + 12.f - 8.f) / 2 : kUnits - 2 * kPad + 12.f; }
    float chipTall(const Item& i) const {
        size_t most = 1;
        for (const auto& o : i.fields) most = std::max(most, vhnote::lines(say(o.first), chipWide(i) - 40.f - (o.second.empty() ? 0.f : wide(say(o.second), f(14.f)) + 8.f), f(15.f), 4).size());
        return static_cast<float>(most) * f(15.f) * 1.24f + 28.f;
    }
    static constexpr float kHalf = (kUnits - 2 * kPad + 12.f - 8.f) / 2;
    float heightHalf(const Item& i) const {
        if (i.kind == Item::BUTTON) return static_cast<float>(vhnote::lines(say(i.text), kHalf - 20.f, f(16.f), 3).size()) * f(16.f) * 1.24f + (under(i).empty() ? 0.f : static_cast<float>(vhnote::lines(under(i), kHalf - 20.f, f(14.f), 3).size()) * f(14.f) * 1.24f) + 38.f;
        return static_cast<float>(vhnote::lines(say(i.text), kHalf - 24.f, f(14.f), 2).size()) * f(14.f) * 1.24f + (i.right.empty() ? 0.f : f(21.f) * 1.3f) +
               (i.sub.empty() ? 0.f : static_cast<float>(vhnote::lines(say(i.sub), kHalf - 24.f, f(14.f), 3).size()) * f(14.f) * 1.24f) + 28.f;
    }
    void drawHalf(const Canvas& c, const Item& i, int index, float y, float h) {
        const bool second = beside(index) < index, on = paths_.back().focus == index && i.focus(), off = !i.why.empty();
        const Box b{kPad - 6.f + (second ? kHalf + 8.f : 0.f), y + 4.f, kHalf, h - 8.f};
        if (i.focus()) hits_.push_back({px({b.x, std::max(b.y, viewTop()), b.w, std::min(b.y + b.h, viewTop() + viewTall()) - std::max(b.y, viewTop())}), H_ITEM, index});
        if (i.kind == Item::BUTTON) {
            const bool plainOne = second && !i.danger;  // the first one is what most want
            if (on) box(c, {b.x - 4.f, b.y - 4.f, b.w + 8.f, b.h + 8.f}, 16.f, ink(vhslate::kMint, 1.f)), box(c, {b.x - 2.f, b.y - 2.f, b.w + 4.f, b.h + 4.f}, 14.f, ink(vhslate::kBg, 1.f));
            if (off || i.danger || plainOne) framed(c, b, 12.f, ink(off ? vhslate::kLine : i.danger ? vhslate::kRed : vhslate::kLineHot, 1.f), ink(vhslate::kRaised, 1.f));
            else box(c, b, 12.f, ink(vhslate::kMint, 1.f));
            const uint32_t k = ink(off ? vhslate::kText3 : i.danger ? vhslate::kRed : plainOne ? vhslate::kText : vhslate::kInk, 1.f);
            const auto a = vhnote::lines(say(i.text), kHalf - 20.f, f(16.f), 3), m = under(i).empty() ? decltype(a){} : vhnote::lines(under(i), kHalf - 20.f, f(14.f), 3);
            const float top = b.y + (b.h - static_cast<float>(a.size()) * f(16.f) * 1.24f - static_cast<float>(m.size()) * f(14.f) * 1.24f) / 2;
            words(c, m, b.x + b.w / 2, words(c, a, b.x + b.w / 2, top, f(16.f), f(16.f) * 1.24f, k, 1), f(14.f), f(14.f) * 1.24f, k, 1);
            return;
        }
        framed(c, b, 12.f, ink(on ? vhslate::kMint : vhslate::kLine, 1.f), ink(on ? vhslate::kTint : vhslate::kRaised, 1.f));
        float at = words(c, vhnote::lines(say(i.text), kHalf - 24.f, f(14.f), 2), b.x + 12.f, b.y + 10.f, f(14.f), f(14.f) * 1.24f, ink(vhslate::kText2, 1.f));
        if (!i.right.empty()) text(c, say(i.right), b.x + 12.f, at + f(21.f) * 0.65f, fitSize(say(i.right), f(21.f), kHalf - 24.f), ink(off ? vhslate::kText3 : vhnote::toneOf(i.tone), 1.f), 0, kHalf - 24.f), at += f(21.f) * 1.3f;
        if (!i.sub.empty()) words(c, vhnote::lines(say(i.sub), kHalf - 24.f, f(14.f), 3), b.x + 12.f, at, f(14.f), f(14.f) * 1.24f, ink(vhslate::kText2, 1.f));
    }
    void drawChoice(const Canvas& c, const Item& i, int index, float y, bool on) {
        if (!i.text.empty()) y = words(c, vhnote::lines(say(i.text), kUnits - 2 * kPad, f(15.f), 3), kPad, y + 2.f, f(15.f), f(15.f) * 1.24f, ink(vhslate::kText2, 1.f)) + 4.f;
        else y += 4.f;
        const int columns = chipColumns(i);
        const float w = chipWide(i), h = chipTall(i);
        for (int n = 0; n < static_cast<int>(i.fields.size()); ++n) {
            const auto& o = i.fields[static_cast<size_t>(n)];
            const Box b{kPad - 6.f + static_cast<float>(n % columns) * (w + 8.f), y + static_cast<float>(n / columns) * h, w, h - 7.f};
            const bool is = n + 1 == i.chosen;
            framed(c, b, 11.f, ink(is ? on ? vhslate::kMint : vhslate::kMintDim : vhslate::kLine, 1.f), ink(is ? vhslate::kTint : vhslate::kRaised, 1.f));
            const float mid = b.y + b.h / 2, value = o.second.empty() ? 0.f : wide(say(o.second), f(14.f)) + 8.f;
            ring(c, b.x + 15.f, mid, 6.f, 1.5f, ink(is ? vhslate::kMint : vhslate::kText3, 1.f));
            if (is) disc(c, b.x + 15.f, mid, 3.4f, ink(vhslate::kMint, 1.f));
            const auto ls = vhnote::lines(say(o.first), w - 40.f - value, f(15.f), 4);
            words(c, ls, b.x + 29.f, mid - static_cast<float>(ls.size()) * f(15.f) * 0.62f, f(15.f), f(15.f) * 1.24f, ink(!i.why.empty() ? vhslate::kText3 : vhslate::kText, 1.f));
            if (value > 0.f) text(c, say(o.second), b.x + b.w - 11.f, mid, f(14.f), ink(vhslate::kText2, 1.f), 2);
            const float top = std::max(b.y, viewTop()), end = std::min(b.y + b.h, viewTop() + viewTall());
            if (end > top && i.act >= 0) hits_.insert(hits_.begin(), {px({b.x, top, b.w, end - top}), H_CHIP, index * 16 + n + 1});
        }
    }
    void drawNotice(const Canvas& c, const Item& i, float y, float h) const {
        const float x = kPad - 6.f, w = kUnits - 2 * kPad + 12.f;
        const uint32_t k = i.tone == vhnote::T_PLAIN || i.tone == vhnote::T_QUIET ? vhslate::kMint : vhnote::toneOf(i.tone);
        box(c, {x, y + 4.f, w, h - 8.f}, 8.f, ink(vhslate::kRaised, 1.f)), box(c, {x, y + 4.f, 4.f, h - 8.f}, 2.f, ink(k, 1.f));
        const float at = words(c, vhnote::lines(say(i.text), w - 28.f, f(16.f), 8), x + 15.f, y + 14.f, f(16.f), f(16.f) * 1.28f, ink(vhslate::kText, 1.f));
        if (!i.sub.empty()) words(c, vhnote::lines(say(i.sub), w - 28.f, f(14.f), 4), x + 15.f, at, f(14.f), f(14.f) * 1.24f, ink(vhslate::kText2, 1.f));
    }
    void drawTabs(const Canvas& c) {
        const LiveHouse* const h = here();
        const float high = tabsTall();
        if (!h || high <= 0.f) return;
        const float top = kTop + kTitle, size = f(15.f), mid = top + high / 2;
        std::vector<std::pair<float, float>> at;  // left, width
        float x = 0.f, from = 0.f, to = 0.f;
        for (const LiveTab& t : h->tabs) {
            const int n = badgeOf(t);
            const float w = wide(say(t.is->name), size) + 22.f + (n ? wide(std::to_string(n), f(14.f)) + 14.f : 0.f);
            if (t.is == on_) from = x, to = x + w;
            at.emplace_back(x, w), x += w;
        }
        const float room = kUnits - 16.f, last = x - room;
        float shift = x <= room ? 0.f : std::clamp((from + to) / 2 - room / 2, 0.f, last);
        if (shift > 0.f) for (const auto& tab : at) if (tab.first >= shift + 13.f) {  // the first one that is whole stands at the edge, no gap before it
            if (to - (tab.first - 14.f) <= room - 14.f) shift = tab.first - 14.f;
            break;
        }
        bool before = false, after = false;
        const float stretch = x < room ? (room - x) / static_cast<float>(at.size()) : 0.f, edge = shift > 0.f ? 14.f : 0.f, end = room - (x - shift > room ? 14.f : 0.f);
        line(c, 2.f, top + high - 1.f, kUnits - 2.f, top + high - 1.f, 1.f, ink(vhslate::kLine, 1.f));
        for (size_t i = 0; i < at.size(); ++i) {
            const LiveTab& t = h->tabs[i];
            const bool on = t.is == on_;
            const float w = at[i].second + stretch, left = at[i].first + stretch * static_cast<float>(i) - shift;
            if (!on && left < edge - 1.f) { before = true; continue; }
            if (!on && left + w > end + 1.f) { after = true; continue; }
            const int n = badgeOf(t);
            const float number = n ? wide(std::to_string(n), f(14.f)) + 14.f : 0.f, cx = 8.f + left + (w - number) / 2;
            text(c, say(t.is->name), cx, mid - 1.f, size, ink(on ? vhslate::kMint : vhslate::kText2, 1.f), 1);
            if (n) {
                const float bx = cx + wide(say(t.is->name), size) / 2 + 5.f, bw = number - 4.f, bh = f(14.f) * 1.15f;
                box(c, {bx, mid - 1.f - bh / 2, bw, bh}, bh / 2, ink(vhslate::kRed, 1.f)), text(c, std::to_string(n), bx + bw / 2, mid - 1.f, f(14.f), ink(onBad(), 1.f), 1);
            }
            if (on) box(c, {8.f + left + 6.f, top + high - 4.f, w - 12.f, 3.f}, 1.5f, ink(vhslate::kMint, 1.f));
            hits_.push_back({px({8.f + left, top, w, high}), H_TAB, static_cast<int>(i)});
        }
        if (before) lines(c, 9.f, mid, 6.f, {{0.5f, -1.f, -0.5f, 0.f}, {-0.5f, 0.f, 0.5f, 1.f}}, 2.f, ink(vhslate::kText2, 1.f));
        if (after) lines(c, kUnits - 9.f, mid, 6.f, {{-0.5f, -1.f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 1.f}}, 2.f, ink(vhslate::kText2, 1.f));
    }
    float height(const Item& i) const {
        if (style_.large) return heightLarge(i);
        const float w = kUnits - 2 * kPad;
        switch (i.kind) {
            case Item::INPUT: return static_cast<float>(vhnote::lines(say(i.text), w, 15.f, 3).size()) * 20.f + 58.f;
            case Item::HEAD: return i.sub.empty() ? 76.f : 98.f;
            case Item::SECTION: return 38.f;
            case Item::TEXT: return static_cast<float>(vhnote::lines(say(i.text), w, 16.5f, 14).size()) * 23.f + 12.f;
            case Item::BUTTON: return under(i).empty() ? 54.f : 68.f;
            case Item::STEP: return i.sub.empty() ? 52.f : 60.f;
            case Item::BAR: return 48.f;
            case Item::CHART: return 132.f;
            case Item::CARD: return cardPlan(i).tall;
            case Item::PHOTO: return kPhotoTall + (i.text.empty() && i.right.empty() ? 12.f : i.sub.empty() ? 40.f : 60.f);
            default: return i.sub.empty() && !i.pictured() ? 46.f : 60.f;
        }
    }
    float topOf(int n) const {  // the tops are kept: to measure words is the dear part
        if (heights_.size() != page_.items.size() + 1) {
            heights_.clear();
            float y = 0.f;
            for (int i = 0; i < count(); ++i) {
                const Item& it = page_.items[static_cast<size_t>(i)];
                const int other = beside(i);
                const float h = it.top && housed() ? 0.f : other < 0 ? height(it) : std::max(heightHalf(it), heightHalf(page_.items[static_cast<size_t>(other)]));
                heights_.push_back({y, h});
                if (other < i) y += h;  // the second half stands beside the first
            }
            heights_.push_back({y, 0.f});
        }
        return heights_[static_cast<size_t>(std::clamp(n, 0, count()))].first;
    }
    float tallOf(int n) const { return topOf(n), heights_[static_cast<size_t>(std::clamp(n, 0, count()))].second; }
    void clampScroll() {
        float& s = paths_.back().scroll;
        s = std::clamp(s, 0.f, std::max(0.f, topOf(count()) - viewTall()));
    }
    bool inView(int n) const {
        if (paths_.empty() || n < 0 || n >= count()) return false;
        if (page_.items[static_cast<size_t>(n)].top && housed()) return true;
        const float y = topOf(n) - paths_.back().scroll;
        return y >= -1.f && y + tallOf(n) <= viewTall() + 1.f;
    }
    bool reach(int n) const {  // in view after one more step
        const float y = topOf(n) - paths_.back().scroll;
        return y >= -90.f && y + tallOf(n) <= viewTall() + 90.f;
    }
    int nextSeen(int dir) const {  // the next choice that way; from a focus that is out of view, the next one from what is in view
        const int from = paths_.back().focus;
        if (from < 0 || from >= count()) return -1;
        if (inView(from)) {
            int to = nextFocus(from, dir);
            if (to >= 0 && to == beside(from)) to = nextFocus(to, dir);  // up and down leave the pair
            return to == from || to == beside(from) ? -1 : to;
        }
        for (int i = dir > 0 ? 0 : count() - 1; i >= 0 && i < count(); i += dir) {
            if (!page_.items[static_cast<size_t>(i)].focus()) continue;
            const float y = topOf(i) - paths_.back().scroll;
            if (dir > 0 ? y >= -1.f : y + tallOf(i) <= viewTall() + 1.f) return i;
        }
        return -1;
    }
    void scrollBy(float d) { if (!paths_.empty()) paths_.back().scroll += d, clampScroll(); }
    void follow() {  // the focus stays in view; what stands above the first choice too
        Place& at = paths_.back();
        clampScroll();
        if (at.focus < 0 || at.focus >= count()) return;
        const float y = topOf(at.focus), h = tallOf(at.focus);
        if (y - at.scroll < 0.f) at.scroll = y;
        if (y + h - at.scroll > viewTall()) at.scroll = y + h - viewTall();
        if (nextFocus(at.focus, -1) < 0 && y + h <= viewTall()) at.scroll = 0.f;
        clampScroll();
    }

    // ---- drawing, in units
    // The Slate colours of the older looks, as the player's skin has them in the look with tabs. Any other colour stays what it is.
    uint32_t ink(uint32_t rgb, float a) const {
        if (!housed()) return vhnote::ink(rgb, a);
        const uint32_t k = rgb == vhslate::kBg || rgb == vhslate::kBar ? skin_.bar : rgb == vhslate::kSurface ? skin_.ground : rgb == vhslate::kRaised ? skin_.card : rgb == vhslate::kTint ? skin_.chosen :
                           rgb == vhslate::kLine ? (skin_.light ? vhpanel::mixed(skin_.track, skin_.text3, 0.35f) : skin_.track) : rgb == vhslate::kLineHot ? skin_.line : rgb == vhslate::kText ? skin_.text : rgb == vhslate::kText2 ? skin_.text2 : rgb == vhslate::kText3 ? skin_.text3 :
                           rgb == vhslate::kMint ? skin_.accent : rgb == vhslate::kMintDim ? vhpanel::mixed(skin_.accent, skin_.light ? 0xFFFFFFFFu : 0x10201EFFu, skin_.light ? 0.f : 0.45f) : rgb == vhslate::kInk ? skin_.ink :
                           rgb == vhslate::kAmber ? skin_.warn : rgb == vhslate::kRed ? skin_.bad : rgb << 8 | 0xFFu;
        return vhnote::ink(k >> 8, a);
    }
    uint32_t onBad() const { return skin_.light && housed() ? 0xFFFFFF : 0x2A0F0C; }
    void fade(const Canvas& c, const Box& b, float radius, uint32_t from, uint32_t to, bool roundTop = true, bool roundEnd = true) const {
        if (!c.poly) return box(c, b, radius, from);
        float p[60];
        int n = 0;
        const float cx[4] = {b.x + b.w - radius, b.x + radius, b.x + radius, b.x + b.w - radius}, cy[4] = {b.y + b.h - radius, b.y + b.h - radius, b.y + radius, b.y + radius};
        const auto put = [&](float x, float y) { p[n++] = (glass_.x + x * z_) / kW, p[n++] = (glass_.y + y * z_) / kH; };
        for (int k = 0; k < 4; ++k) {
            if (k < 2 ? !roundEnd : !roundTop) { put(k == 0 || k == 3 ? b.x + b.w : b.x, k < 2 ? b.y + b.h : b.y); continue; }
            for (int i = 0; i <= 6; ++i) {
                const float a = (static_cast<float>(k) * 90.f + static_cast<float>(i) * 15.f) * 0.0174533f;
                put(cx[k] + std::cos(a) * radius, cy[k] + std::sin(a) * radius);
            }
        }
        const float x = (glass_.x + b.x * z_) / kW, y0 = (glass_.y + b.y * z_) / kH, y1 = (glass_.y + (b.y + b.h) * z_) / kH;
        if (c.blend) return c.blend(p, n / 2, from, to, x, y0, x, y1);
        c.poly(p, n / 2, vhpanel::mixed(from, to, 0.5f));
    }
    // The ground of the look with tabs: glass, a little of the game shines through, darker to the bottom, with a fine light edge.
    static uint32_t pure(uint32_t rgba) {  // the same hue without the white in it
        const uint32_t least = std::min({rgba >> 24, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF}) * 4 / 5;
        return rgba - (least << 24) - (least << 16) - (least << 8);
    }
    void ground(const Canvas& c) const {
        const float a = vhpanel::strong(skin_) ? 1.f : vhpanel::dense(style_.solid);
        const uint32_t base = skin_.light ? skin_.ground : vhpanel::mixed(skin_.bar, skin_.accent, 0.05f);
        const uint32_t deep = skin_.light ? vhpanel::mixed(skin_.ground, skin_.accent, 0.07f) : vhpanel::mixed(vhpanel::mixed(skin_.bar, 0x000000FFu, 0.6f), pure(skin_.accent), 0.2f);
        const float t = tall();
        box(c, {0.f, 0.f, kUnits, t}, corner(), vhnote::ink(skin_.accent >> 8, 0.55f * a));
        fade(c, {1.3f, 1.3f, kUnits - 2.6f, t - 2.6f}, corner() - 1.3f, vhnote::ink(base >> 8, a), vhnote::ink(deep >> 8, a));
    }    Box px(const Box& b) const { return {glass_.x + b.x * z_, glass_.y + b.y * z_, b.w * z_, b.h * z_}; }
    void box(const Canvas& c, const Box& b, float radius, uint32_t rgba) const {
        const Box p = px(b);
        vhlaunchui::box(c, p.x / kW, p.y / kH, p.w / kW, p.h / kH, radius * z_ / kH, rgba);
    }
    void framed(const Canvas& c, const Box& b, float radius, uint32_t rim, uint32_t fill) const {
        box(c, b, radius, rim), box(c, {b.x + 1.6f, b.y + 1.6f, b.w - 3.2f, b.h - 3.2f}, radius - 1.6f, fill);
    }
    void text(const Canvas& c, const std::string& s, float x, float yMid, float size, uint32_t rgba, int align = 0, float width = 0.f) const {
        vhlaunchui::label(c, s.c_str(), (glass_.x + x * z_) / kW, (glass_.y + yMid * z_) / kH, size * z_ / kH, rgba, align, width * z_ / kW);
    }
    void line(const Canvas& c, float x1, float y1, float x2, float y2, float thick, uint32_t rgba) const {
        vhlaunchui::line(c, (glass_.x + x1 * z_) / kW, (glass_.y + y1 * z_) / kH, (glass_.x + x2 * z_) / kW, (glass_.y + y2 * z_) / kH, thick * z_ / kH, rgba);
    }
    void lines(const Canvas& c, float x, float y, float s, std::initializer_list<std::array<float, 4>> list, float thick, uint32_t rgba) const {
        for (const auto& l : list) line(c, x + l[0] * s, y + l[1] * s, x + l[2] * s, y + l[3] * s, thick, rgba);
    }
    void icon(const Canvas& c, int which, float cx, float cy, float s, uint32_t k) const {  // S: half its size
        if (which >= kIcons && which - kIcons < static_cast<int>(std::size(vhplace::kIcons))) {
            vhplace::symbol(c, vhplace::kIcons[which - kIcons], (glass_.x + cx * z_) / kW, (glass_.y + cy * z_) / kH, 2.2f * s * z_ / kH, k);
            return;
        }
        const float t = s * 0.17f;
        switch (which) {
            case I_BANK: lines(c, cx, cy, s, {{-1.f, -0.35f, 0.f, -0.95f}, {0.f, -0.95f, 1.f, -0.35f}, {-1.f, -0.35f, 1.f, -0.35f}, {-0.65f, -0.2f, -0.65f, 0.6f}, {0.f, -0.2f, 0.f, 0.6f}, {0.65f, -0.2f, 0.65f, 0.6f}, {-1.f, 0.8f, 1.f, 0.8f}}, t, k); break;
            case I_CHART: lines(c, cx, cy, s, {{-0.95f, 0.6f, -0.35f, -0.05f}, {-0.35f, -0.05f, 0.15f, 0.3f}, {0.15f, 0.3f, 0.95f, -0.7f}, {0.4f, -0.7f, 0.95f, -0.7f}, {0.95f, -0.7f, 0.95f, -0.15f}}, t * 1.2f, k); break;
            case I_MAIL: lines(c, cx, cy, s, {{-1.f, -0.65f, 1.f, -0.65f}, {1.f, -0.65f, 1.f, 0.65f}, {1.f, 0.65f, -1.f, 0.65f}, {-1.f, 0.65f, -1.f, -0.65f}, {-1.f, -0.6f, 0.f, 0.15f}, {0.f, 0.15f, 1.f, -0.6f}}, t, k); break;
            case I_CARD: lines(c, cx, cy, s, {{-1.f, -0.65f, 1.f, -0.65f}, {1.f, -0.65f, 1.f, 0.65f}, {1.f, 0.65f, -1.f, 0.65f}, {-1.f, 0.65f, -1.f, -0.65f}, {0.1f, -0.2f, 0.7f, -0.2f}, {0.1f, 0.2f, 0.7f, 0.2f}}, t, k), box(c, {cx - 0.7f * s, cy - 0.3f * s, 0.5f * s, 0.6f * s}, 0.1f * s, k); break;
            case I_CALL: lines(c, cx, cy, s, {{-0.72f, -0.6f, -0.62f, -0.12f}, {-0.62f, -0.12f, -0.33f, 0.33f}, {-0.33f, 0.33f, 0.12f, 0.62f}, {0.12f, 0.62f, 0.6f, 0.72f}}, t * 1.9f, k), lines(c, cx, cy, s, {{-0.7f, -0.68f, -0.34f, -0.74f}, {0.68f, 0.7f, 0.74f, 0.34f}}, t * 2.8f, k); break;
            case I_GLOBE: ring(c, cx, cy, s * 0.95f, t, k), lines(c, cx, cy, s, {{-0.9f, 0.f, 0.9f, 0.f}, {0.f, -0.9f, 0.f, 0.9f}, {-0.75f, -0.5f, 0.75f, -0.5f}, {-0.75f, 0.5f, 0.75f, 0.5f}}, t * 0.8f, k); break;
            case I_TAX: line(c, cx - 0.6f * s, cy + 0.75f * s, cx + 0.6f * s, cy - 0.75f * s, t * 1.2f, k), ring(c, cx - 0.55f * s, cy - 0.5f * s, 0.32f * s, t, k), ring(c, cx + 0.55f * s, cy + 0.5f * s, 0.32f * s, t, k); break;
            case I_CAR: lines(c, cx, cy, s, {{-1.f, 0.3f, -1.f, -0.05f}, {-1.f, -0.05f, -0.6f, -0.15f}, {-0.6f, -0.15f, -0.3f, -0.6f}, {-0.3f, -0.6f, 0.35f, -0.6f}, {0.35f, -0.6f, 0.7f, -0.1f}, {0.7f, -0.1f, 1.f, 0.f}, {1.f, 0.f, 1.f, 0.3f}, {-1.f, 0.3f, 1.f, 0.3f}}, t, k), disc(c, cx - 0.5f * s, cy + 0.38f * s, 0.24f * s, k), disc(c, cx + 0.52f * s, cy + 0.38f * s, 0.24f * s, k); break;
            case I_HEART: lines(c, cx, cy, s, {{0.f, -0.75f, 0.f, 0.75f}, {-0.75f, 0.f, 0.75f, 0.f}}, t * 2.6f, k); break;
            case I_BAG: lines(c, cx, cy, s, {{-0.95f, -0.35f, 0.95f, -0.35f}, {0.95f, -0.35f, 0.95f, 0.7f}, {0.95f, 0.7f, -0.95f, 0.7f}, {-0.95f, 0.7f, -0.95f, -0.35f}, {-0.35f, -0.35f, -0.35f, -0.75f}, {-0.35f, -0.75f, 0.35f, -0.75f}, {0.35f, -0.75f, 0.35f, -0.35f}, {-0.95f, 0.15f, 0.95f, 0.15f}}, t, k); break;
            case I_HOME: lines(c, cx, cy, s, {{-1.f, 0.f, 0.f, -0.85f}, {0.f, -0.85f, 1.f, 0.f}, {-0.7f, -0.1f, -0.7f, 0.8f}, {-0.7f, 0.8f, 0.7f, 0.8f}, {0.7f, 0.8f, 0.7f, -0.1f}}, t, k); break;
            case I_SHIELD: lines(c, cx, cy, s, {{0.f, -0.95f, 0.8f, -0.6f}, {0.8f, -0.6f, 0.65f, 0.35f}, {0.65f, 0.35f, 0.f, 0.95f}, {0.f, 0.95f, -0.65f, 0.35f}, {-0.65f, 0.35f, -0.8f, -0.6f}, {-0.8f, -0.6f, 0.f, -0.95f}, {-0.3f, 0.f, -0.05f, 0.25f}, {-0.05f, 0.25f, 0.35f, -0.3f}}, t, k); break;
            case I_NOTE: lines(c, cx, cy, s, {{-0.65f, -0.9f, 0.65f, -0.9f}, {0.65f, -0.9f, 0.65f, 0.9f}, {0.65f, 0.9f, -0.65f, 0.9f}, {-0.65f, 0.9f, -0.65f, -0.9f}, {-0.3f, -0.4f, 0.3f, -0.4f}, {-0.3f, 0.f, 0.3f, 0.f}, {-0.3f, 0.4f, 0.1f, 0.4f}}, t, k); break;
            case I_GEAR: ring(c, cx, cy, 0.55f * s, t * 1.4f, k), lines(c, cx, cy, s, {{0.f, -0.95f, 0.f, -0.6f}, {0.f, 0.6f, 0.f, 0.95f}, {-0.95f, 0.f, -0.6f, 0.f}, {0.6f, 0.f, 0.95f, 0.f}, {-0.67f, -0.67f, -0.43f, -0.43f}, {0.43f, 0.43f, 0.67f, 0.67f}, {-0.67f, 0.67f, -0.43f, 0.43f}, {0.43f, -0.43f, 0.67f, -0.67f}}, t * 1.4f, k); break;
            case I_CALENDAR: lines(c, cx, cy, s, {{-0.85f, -0.65f, 0.85f, -0.65f}, {0.85f, -0.65f, 0.85f, 0.85f}, {0.85f, 0.85f, -0.85f, 0.85f}, {-0.85f, 0.85f, -0.85f, -0.65f}, {-0.85f, -0.2f, 0.85f, -0.2f}, {-0.42f, -0.95f, -0.42f, -0.45f}, {0.42f, -0.95f, 0.42f, -0.45f}}, t, k), box(c, {cx - 0.5f * s, cy + 0.1f * s, 0.36f * s, 0.36f * s}, 0.05f * s, k); break;
            case I_WORK: lines(c, cx, cy, s, {{-0.6f, 0.75f, 0.42f, -0.27f}, {-0.05f, -0.75f, 0.9f, 0.2f}, {-0.05f, -0.75f, 0.3f, -0.95f}, {0.9f, 0.2f, 0.98f, -0.25f}, {0.3f, -0.95f, 0.98f, -0.25f}}, t * 1.5f, k); break;
            case I_ROUTE: ring(c, cx - 0.62f * s, cy + 0.65f * s, 0.26f * s, t, k), ring(c, cx + 0.62f * s, cy - 0.65f * s, 0.26f * s, t, k), lines(c, cx, cy, s, {{-0.32f, 0.65f, 0.5f, 0.65f}, {0.5f, 0.65f, 0.72f, 0.33f}, {0.72f, 0.33f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 0.f}, {-0.5f, 0.f, -0.72f, -0.33f}, {-0.72f, -0.33f, -0.5f, -0.65f}, {-0.5f, -0.65f, 0.32f, -0.65f}}, t, k); break;
            case I_LEAF: lines(c, cx, cy, s, {{0.f, 0.95f, 0.f, 0.45f}, {-0.72f, 0.45f, 0.72f, 0.45f}, {-0.72f, 0.45f, 0.f, -0.3f}, {0.72f, 0.45f, 0.f, -0.3f}, {-0.5f, -0.1f, 0.5f, -0.1f}, {-0.5f, -0.1f, 0.f, -0.9f}, {0.5f, -0.1f, 0.f, -0.9f}}, t, k); break;
            case I_CART: lines(c, cx, cy, s, {{-1.f, -0.75f, -0.68f, -0.75f}, {-0.68f, -0.75f, -0.35f, 0.4f}, {-0.35f, 0.4f, 0.75f, 0.4f}, {-0.6f, -0.45f, 1.f, -0.45f}, {1.f, -0.45f, 0.75f, 0.4f}}, t, k), disc(c, cx - 0.2f * s, cy + 0.75f * s, 0.18f * s, k), disc(c, cx + 0.62f * s, cy + 0.75f * s, 0.18f * s, k); break;
            default: disc(c, cx, cy, 0.4f * s, k); break;
        }
    }
    void solidShape(const Canvas& c, float cx, float cy, float s, std::initializer_list<std::array<float, 2>> corners, uint32_t k) const {
        float p[16];
        int n = 0;
        for (const auto& at : corners) if (n < 16) p[n++] = (glass_.x + (cx + at[0] * s) * z_) / kW, p[n++] = (glass_.y + (cy + at[1] * s) * z_) / kH;
        c.poly(p, n / 2, k);
    }
    // The signs of the home screen: filled, `k` is their colour, `soft` a second one beside it and `cut` the glass behind, for what is cut out.
    void bigSign(const Canvas& c, int which, float cx, float cy, float s, uint32_t k, uint32_t soft, uint32_t cut) const {
        const auto part = [&](float x, float y, float w, float h, float round, uint32_t rgba) { box(c, {cx + x * s, cy + y * s, w * s, h * s}, round * s, rgba); };
        const float t = s * 0.14f;
        switch (which) {
            case I_MAIL:
                part(-1.f, -0.7f, 2.f, 1.4f, 0.16f, k), solidShape(c, cx, cy, s, {{-0.94f, -0.68f}, {0.94f, -0.68f}, {0.f, 0.18f}}, soft);
                lines(c, cx, cy, s, {{-0.94f, -0.6f, 0.f, 0.22f}, {0.f, 0.22f, 0.94f, -0.6f}}, t, cut);
                break;
            case I_CARD:
                part(-1.f, -0.7f, 2.f, 1.4f, 0.16f, k), part(-0.78f, -0.42f, 0.7f, 0.84f, 0.1f, soft);
                disc(c, cx - 0.43f * s, cy - 0.12f * s, 0.17f * s, cut), part(-0.68f, 0.14f, 0.5f, 0.26f, 0.12f, cut);
                lines(c, cx, cy, s, {{0.14f, -0.28f, 0.76f, -0.28f}, {0.14f, 0.f, 0.76f, 0.f}, {0.14f, 0.28f, 0.5f, 0.28f}}, t, cut);
                break;
            case I_BANK:
                solidShape(c, cx, cy, s, {{-1.f, -0.38f}, {0.f, -1.f}, {1.f, -0.38f}}, k), disc(c, cx, cy - 0.58f * s, 0.12f * s, cut);
                for (const float x : {-0.78f, -0.36f, 0.12f, 0.54f}) part(x, -0.24f, 0.24f, 0.72f, 0.03f, soft);
                part(-0.92f, 0.54f, 1.84f, 0.16f, 0.03f, k), part(-1.f, 0.76f, 2.f, 0.18f, 0.03f, k);
                break;
            case I_HOME:
                part(-0.68f, -0.1f, 1.36f, 1.f, 0.08f, soft), solidShape(c, cx, cy, s, {{-1.05f, 0.04f}, {0.f, -0.95f}, {1.05f, 0.04f}}, k), part(-0.2f, 0.3f, 0.4f, 0.6f, 0.05f, cut);
                break;
            case I_CAR:
                solidShape(c, cx, cy, s, {{-0.62f, -0.08f}, {-0.36f, -0.62f}, {0.36f, -0.62f}, {0.62f, -0.08f}}, k), solidShape(c, cx, cy, s, {{-0.42f, -0.1f}, {-0.26f, -0.46f}, {0.26f, -0.46f}, {0.42f, -0.1f}}, cut);
                part(-0.92f, -0.12f, 1.84f, 0.62f, 0.2f, k), part(-0.8f, 0.4f, 0.34f, 0.34f, 0.08f, soft), part(0.46f, 0.4f, 0.34f, 0.34f, 0.08f, soft);
                part(-0.76f, 0.06f, 0.34f, 0.18f, 0.08f, cut), part(0.42f, 0.06f, 0.34f, 0.18f, 0.08f, cut), part(-0.26f, 0.12f, 0.52f, 0.1f, 0.04f, soft);
                break;
            case I_ROUTE:   // a pin on its place
                part(-0.6f, 0.68f, 1.2f, 0.24f, 0.12f, soft), solidShape(c, cx, cy, s, {{-0.56f, -0.1f}, {0.56f, -0.1f}, {0.f, 0.82f}}, k), disc(c, cx, cy - 0.34f * s, 0.62f * s, k), disc(c, cx, cy - 0.34f * s, 0.25f * s, cut);
                break;
            case I_SHIELD:
                solidShape(c, cx, cy, s, {{0.f, -1.f}, {0.84f, -0.66f}, {0.7f, 0.34f}, {0.f, 0.98f}, {-0.7f, 0.34f}, {-0.84f, -0.66f}}, k), solidShape(c, cx, cy, s, {{0.f, -1.f}, {0.84f, -0.66f}, {0.7f, 0.34f}, {0.f, 0.98f}}, soft);
                lines(c, cx, cy, s, {{-0.36f, -0.04f, -0.06f, 0.26f}, {-0.06f, 0.26f, 0.42f, -0.34f}}, t * 1.4f, cut);
                break;
            case I_CART:
                solidShape(c, cx, cy, s, {{-0.56f, -0.5f}, {1.02f, -0.5f}, {0.8f, 0.24f}, {-0.36f, 0.24f}}, k);
                lines(c, cx, cy, s, {{-1.f, -0.8f, -0.68f, -0.8f}, {-0.68f, -0.8f, -0.32f, 0.44f}, {-0.32f, 0.44f, 0.82f, 0.44f}}, t * 1.1f, soft), lines(c, cx, cy, s, {{-0.02f, -0.5f, 0.06f, 0.24f}, {0.44f, -0.5f, 0.4f, 0.24f}, {-0.46f, -0.14f, 0.92f, -0.14f}}, t * 0.8f, cut);
                disc(c, cx - 0.16f * s, cy + 0.78f * s, 0.18f * s, k), disc(c, cx + 0.64f * s, cy + 0.78f * s, 0.18f * s, k);
                break;
            case I_CALENDAR:
                part(-0.88f, -0.7f, 1.76f, 1.6f, 0.18f, k), part(-0.88f, -0.7f, 1.76f, 0.46f, 0.18f, soft);
                lines(c, cx, cy, s, {{-0.44f, -0.98f, -0.44f, -0.52f}, {0.44f, -0.98f, 0.44f, -0.52f}}, t * 1.3f, k);
                for (const float y : {0.f, 0.44f}) for (const float x : {-0.6f, -0.14f, 0.32f}) part(x, y, 0.28f, 0.26f, 0.05f, x > 0.f && y > 0.f ? soft : cut);
                break;
            case I_WORK:    // a briefcase
                lines(c, cx, cy, s, {{-0.36f, -0.5f, -0.36f, -0.82f}, {-0.36f, -0.82f, 0.36f, -0.82f}, {0.36f, -0.82f, 0.36f, -0.5f}}, t * 1.2f, soft);
                part(-1.f, -0.54f, 2.f, 1.36f, 0.18f, k), lines(c, cx, cy, s, {{-1.f, 0.08f, 1.f, 0.08f}}, t * 0.8f, cut), part(-0.17f, -0.08f, 0.34f, 0.32f, 0.07f, soft);
                break;
            case I_GLOBE:
                disc(c, cx, cy, s * 0.95f, k), lines(c, cx, cy, s, {{-0.93f, 0.f, 0.93f, 0.f}, {0.f, -0.93f, 0.f, 0.93f}, {-0.78f, -0.5f, 0.78f, -0.5f}, {-0.78f, 0.5f, 0.78f, 0.5f}, {0.f, -0.92f, -0.46f, -0.4f}, {-0.46f, -0.4f, -0.46f, 0.4f}, {-0.46f, 0.4f, 0.f, 0.92f}, {0.f, -0.92f, 0.46f, -0.4f}, {0.46f, -0.4f, 0.46f, 0.4f}, {0.46f, 0.4f, 0.f, 0.92f}}, t * 0.75f, cut);
                break;
            case I_LEAF:    // a tree
                part(-0.12f, 0.4f, 0.24f, 0.56f, 0.03f, soft), solidShape(c, cx, cy, s, {{-0.86f, 0.56f}, {0.f, -0.36f}, {0.86f, 0.56f}}, k), solidShape(c, cx, cy, s, {{-0.6f, 0.02f}, {0.f, -0.96f}, {0.6f, 0.02f}}, k);
                break;
            default: icon(c, which, cx, cy, s, k); break;
        }
    }
    void disc(const Canvas& c, float cx, float cy, float r, uint32_t k) const { box(c, {cx - r, cy - r, 2 * r, 2 * r}, r, k); }
    void ring(const Canvas& c, float cx, float cy, float r, float thick, uint32_t k) const {
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * 0.3926991f, b = a + 0.3926991f;
            line(c, cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, thick, k);
        }
    }
    void drawHome(const Canvas& c, const std::string& clock) {
        if (style_.large) return drawHomeLarge(c, clock);
        text(c, clock, kUnits / 2, 88.f, 54.f, ink(vhslate::kText, 1.f), 1);
        const float cell = (kUnits - 2 * 14.f) / kColumns, side = 62.f, first = 196.f, row = 112.f;
        const auto all = tiles();
        const int n = static_cast<int>(all.size()), rows = std::max(1, static_cast<int>((tall() - first - kFoot) / row));
        const int from = std::max(0, tile_ / kColumns - rows + 1) * kColumns;
        if (!n) text(c, say("No apps yet: switch on a mod that brings some"), kUnits / 2, first + 40.f, 15.f, ink(vhslate::kText2, 1.f), 1, kUnits - 2 * kPad);
        for (int i = from; i < n && i < from + rows * kColumns; ++i) {
            const Tile& a = all[static_cast<size_t>(i)];
            const float x = 14.f + cell * static_cast<float>(i % kColumns), y = first + row * static_cast<float>((i - from) / kColumns), bx = x + (cell - side) / 2;
            const bool on = i == tile_;
            if (on) box(c, {bx - 5.f, y - 5.f, side + 10.f, side + 10.f}, 21.f, ink(vhslate::kMint, 1.f)), box(c, {bx - 2.5f, y - 2.5f, side + 5.f, side + 5.f}, 18.5f, ink(vhslate::kBg, 1.f));
            box(c, {bx, y, side, side}, 16.f, ink(a.colour, 1.f));
            icon(c, a.icon, bx + side / 2, y + side / 2, 17.f, ink(0xFFFFFF, 0.96f));
            text(c, say(a.name), x + cell / 2, y + side + 18.f, 14.f, ink(on ? vhslate::kText : vhslate::kText2, 1.f), 1, cell - 4.f);
            if (a.badge) badge(c, bx + side - 4.f, y + 4.f, a.badge);
            hits_.push_back({px({x, y - 5.f, cell, row - 8.f}), H_TILE, i});
        }
        footer(c, say("Enter opens") + "   \xC2\xB7   " + say("Backspace closes"));
    }
    void badge(const Canvas& c, float cx, float cy, int n) const {
        const std::string s = std::to_string(n);
        const float w = std::max(22.f, wide(s, 14.f) + 13.f);
        box(c, {cx - w / 2, cy - 11.f, w, 22.f}, 11.f, ink(vhslate::kRed, 1.f));
        text(c, s, cx, cy, 14.f, ink(vhslate::kBg, 1.f), 1);
    }
    void drawApp(const Canvas& c) {
        const float top = viewTop(), tallView = viewTall(), scroll = paths_.back().scroll;
        lines(c, 26.f, kTop + kTitle / 2, 9.f, {{0.5f, -1.f, -0.5f, 0.f}, {-0.5f, 0.f, 0.5f, 1.f}}, 2.6f, ink(vhslate::kMint, 1.f));
        hits_.push_back({px({0.f, kTop, 60.f, kTitle}), H_BACK, 0});
        float room = kUnits - 70.f;
        if (housed()) {
            room -= drawTop(c);
            drawTabs(c);
        }
        title(c, say(atTab() ? std::string(in_->name) : page_.title), 50.f, room);
        for (int i = 0; i < count(); ++i) {
            const Item& it = page_.items[static_cast<size_t>(i)];
            const float h = tallOf(i), y = top - scroll + topOf(i);
            if (it.top && housed()) continue;
            if (y >= top - 1.f && y + h <= top + tallView + 1.f) drawItem(c, it, i, y, h);
            else if (y < top + tallView && y + h > top) drawItem(cutting(c, (glass_.y + top * z_) / kH, (glass_.y + (top + tallView) * z_) / kH), it, i, y, h);
        }
        const float all = topOf(count());
        if (all > tallView + 1.f) {
            const float part = tallView / all, at = scroll / all;
            box(c, {kUnits - 7.f, top + at * tallView, 3.f, std::max(24.f, part * tallView)}, 1.5f, ink(vhslate::kLineHot, 1.f));
        }
        if (flash_ > 0.f) drawWhy(c);
        else if (ask_.empty()) {  // under a question its own two buttons say what the keys do
            const int at = paths_.back().focus;
            const bool any = at >= 0 && at < count(), step = any && page_.items[static_cast<size_t>(at)].kind == Item::STEP;
            if (housed()) return keys(c, any, step);
            footer(c, (any ? (step ? say("Left and right change it") : say("Enter chooses")) + "   \xC2\xB7   " : std::string()) + say("Backspace goes back"));
        }
    }
    // The buttons in the line of the title: how much room they take.
    float drawTop(const Canvas& c) {
        float right = kUnits - 14.f;
        const float mid = kTop + kTitle / 2, high = std::max(34.f, f(15.f) * 1.24f + 12.f);
        for (int i = count() - 1; i >= 0; --i) {
            const Item& it = page_.items[static_cast<size_t>(i)];
            if (!it.top) continue;
            const float w = std::min(wide(say(it.text), f(15.f)) + 22.f, 170.f);
            const Box b{right - w, mid - high / 2, w, high};
            const bool on = paths_.back().focus == i && it.focus(), off = !it.why.empty();
            framed(c, b, 10.f, ink(on ? vhslate::kMint : it.danger ? vhslate::kRed : vhslate::kLineHot, 1.f), ink(on ? vhslate::kTint : vhslate::kRaised, 1.f));
            text(c, say(it.text), b.x + b.w / 2, mid, fitSize(say(it.text), f(15.f), w - 16.f), ink(off ? vhslate::kText3 : it.danger ? vhslate::kRed : vhslate::kText, 1.f), 1, w - 14.f);
            if (it.focus()) hits_.push_back({px(b), H_ITEM, i});
            right -= w + 8.f;
        }
        return kUnits - 14.f - right;
    }
    // The line at the bottom: a key in a frame and what it does, as many as have room, the way back first.
    void keys(const Canvas& c, bool any, bool step) const {
        struct One { std::string key, does; };
        std::vector<One> all = {{"\xE2\x86\x90", say("Back")}};
        if (tabCount() > 1) all.push_back({"Q/E", say("Tabs")});
        if (any) all.push_back({step ? "\xE2\x86\x94" : say("Enter"), say(step ? "Change" : "Choose")});
        const float size = kLeast, mid = footMid(), high = size * 1.2f + 4.f;
        const auto widthOf = [&](const One& o) { return wide(o.key, size) + 12.f + 6.f + wide(o.does, size) + 14.f; };
        float w = -14.f;
        for (const One& o : all) w += widthOf(o);
        while (w > kUnits - 24.f && all.size() > 1) w -= widthOf(all.back()), all.pop_back();
        float x = (kUnits - w) / 2;
        for (const One& o : all) {
            const float kw = wide(o.key, size) + 12.f;
            framed(c, {x, mid - high / 2, kw, high}, 6.f, ink(vhslate::kLineHot, 1.f), ink(vhslate::kRaised, 1.f));
            text(c, o.key, x + kw / 2, mid, size, ink(vhslate::kText, 1.f), 1);
            text(c, o.does, x + kw + 6.f, mid, size, ink(vhslate::kText2, 1.f));
            x += widthOf(o);
        }
    }
    void drawItem(const Canvas& c, const Item& i, int index, float y, float h) {
        const float x = kPad, w = kUnits - 2 * kPad, mid = y + h / 2;
        const bool on = paths_.back().focus == index && i.focus(), off = !i.why.empty();
        if (beside(index) >= 0) return drawHalf(c, i, index, y, h);
        if (i.kind == Item::NOTICE) return drawNotice(c, i, y, h);
        const uint32_t main = off ? vhslate::kText3 : i.danger ? vhslate::kRed : i.tone == vhnote::T_QUIET ? vhslate::kText2 : vhslate::kText;
        if (i.focus()) {
            const float a = std::max(y, viewTop()), b = std::min(y + h, viewTop() + viewTall());
            hits_.push_back({px({x - 8.f, a, w + 16.f, b - a}), H_ITEM, index});
        }
        if (i.kind == Item::CHOICE) return drawChoice(c, i, index, y, on);
        if (i.kind == Item::INPUT) return drawInput(c, i, y, h, on);
        if (style_.large && i.kind != Item::CHART) return drawLarge(c, i, y, h, on, main);
        switch (i.kind) {
            case Item::HEAD:
                text(c, say(i.text), x, y + 16.f, 15.5f, ink(vhslate::kText2, 1.f), 0, w);
                text(c, say(i.right), x, y + 46.f, 36.f, ink(vhnote::toneOf(i.tone), 1.f), 0, w);
                if (!i.sub.empty()) text(c, say(i.sub), x, y + 74.f, 14.5f, ink(vhslate::kText2, 1.f), 0, w);
                return;
            case Item::SECTION:
                text(c, say(i.text), x, y + h - 13.f, 14.5f, ink(vhslate::kMint, 1.f), 0, w);
                return;
            case Item::TEXT: {
                float ty = y + 14.f;
                for (const auto& l : vhnote::lines(say(i.text), w, 16.5f, 14)) text(c, l, x, ty, 16.5f, ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kText2, 1.f)), ty += 23.f;
                return;
            }
            case Item::BAR: {
                const float r = i.right.empty() ? 0.f : wide(say(i.right), 15.f) + 10.f;
                text(c, say(i.text), x, y + 14.f, 16.f, ink(vhslate::kText, 1.f), 0, w - r);
                text(c, say(i.right), x + w, y + 14.f, 15.f, ink(vhslate::kText2, 1.f), 2);
                box(c, {x, y + 30.f, w, 7.f}, 3.5f, ink(vhslate::kLine, 1.f));
                const float v = std::clamp(i.value, 0.f, 1.f);
                if (v > 0.01f) box(c, {x, y + 30.f, std::max(7.f, w * v), 7.f}, 3.5f, ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kMint, 1.f));
                return;
            }
            case Item::CHART: return drawChart(c, i, y, h);
            case Item::CARD: return drawCard(c, i, y, h);
            case Item::PHOTO: return drawPhoto(c, i, y, h, on);
            case Item::BUTTON:
                if (on) box(c, {x - 4.f, y + 2.f, w + 8.f, h - 4.f}, 14.f, ink(vhslate::kMint, 1.f)), box(c, {x - 2.f, y + 4.f, w + 4.f, h - 8.f}, 12.f, ink(vhslate::kBg, 1.f));
                if (off || i.danger) framed(c, {x, y + 6.f, w, h - 12.f}, 10.f, ink(off ? vhslate::kLine : vhslate::kRed, 1.f), ink(vhslate::kSurface, 1.f));
                else box(c, {x, y + 6.f, w, h - 12.f}, 10.f, ink(vhslate::kMint, 1.f));
                text(c, say(i.text), x + w / 2, under(i).empty() ? mid : mid - 9.f, 18.f, ink(off ? vhslate::kText3 : i.danger ? vhslate::kRed : vhslate::kInk, 1.f), 1, w - 20.f);
                if (!under(i).empty()) text(c, under(i), x + w / 2, mid + 11.f, 14.f, ink(off ? vhslate::kText3 : i.danger ? vhslate::kRed : vhslate::kInk, 1.f), 1, w - 20.f);
                return;
            default: break;
        }
        // ROW and STEP
        framed(c, {x - 6.f, y + 2.f, w + 12.f, h - 4.f}, 10.f, ink(on ? vhslate::kMint : vhslate::kSurface, 1.f), ink(on ? vhslate::kTint : vhslate::kSurface, 1.f));
        const std::string value = say(i.right);
        const float arrow = i.kind == Item::STEP ? 0.f : i.open.empty() ? 0.f : 18.f, vw = value.empty() ? 0.f : std::min(wide(value, 16.5f), w * 0.55f);
        const float past = i.pictured() ? kThumbWide + 8.f : 0.f;  // the words stand behind the picture
        if (past > 0.f) picture(c, i.picture, {x - 1.f, y + (h - kThumbTall) / 2, kThumbWide, kThumbTall}, 13.f, off);
        const float room = w - 12.f - past - arrow - (i.kind == Item::STEP ? std::max(vw, 70.f) + 56.f : vw + 14.f), line1 = i.sub.empty() ? mid : y + 21.f;
        text(c, say(i.text), x + 6.f + past, line1, 17.5f, ink(main, 1.f), 0, room);
        if (!i.sub.empty()) text(c, say(i.sub), x + 6.f + past, y + 42.f, 14.f, ink(vhslate::kText2, 1.f), 0, i.kind == Item::STEP ? room : w - 14.f - past - arrow);
        if (i.kind == Item::STEP) {
            const float vx = x + w - 28.f - std::max(vw, 70.f) / 2, d = std::max(vw, 70.f) / 2 + 14.f;
            text(c, value, vx, mid, 16.5f, ink(off ? vhslate::kText3 : vhslate::kText, 1.f), 1, w * 0.55f);
            const uint32_t k = ink(on ? vhslate::kMint : vhslate::kText3, 1.f);
            lines(c, vx - d, mid, 6.f, {{0.5f, -1.f, -0.5f, 0.f}, {-0.5f, 0.f, 0.5f, 1.f}}, 2.2f, k), lines(c, vx + d, mid, 6.f, {{-0.5f, -1.f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 1.f}}, 2.2f, k);
            return;
        }
        const uint32_t tone = off ? vhslate::kText3 : i.tone && !i.danger ? vhnote::toneOf(i.tone) : vhslate::kText2;
        if (!value.empty()) text(c, value, x + w - 6.f - arrow, line1, 16.5f, ink(tone, 1.f), 2, w * 0.55f);
        if (arrow > 0.f) lines(c, x + w - 9.f, mid, 6.f, {{-0.5f, -1.f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 1.f}}, 2.2f, ink(on ? vhslate::kMint : vhslate::kText3, 1.f));
    }
    void drawChart(const Canvas& c, const Item& i, float y, float h) const {
        const float x = kPad, w = kUnits - 2 * kPad;
        framed(c, {x - 6.f, y + 2.f, w + 12.f, h - 8.f}, 10.f, ink(vhslate::kSurface, 1.f), ink(vhslate::kSurface, 1.f));
        float head = 62.f;
        if (style_.large) head = 28.f + pair(&c, i, x + 6.f, y + 10.f, w - 12.f, f(15.f), ink(vhslate::kText2, 1.f), ink(vhnote::toneOf(i.tone), 1.f)) + 20.f;
        else text(c, say(i.text), x + 6.f, y + 19.f, 14.5f, ink(vhslate::kText2, 1.f), 0, w * 0.6f), text(c, say(i.right), x + w - 6.f, y + 19.f, 15.f, ink(vhnote::toneOf(i.tone), 1.f), 2);
        const size_t n = i.points.size();
        if (n < 2) return;
        const auto [lo, hi] = std::minmax_element(i.points.begin(), i.points.end());
        const float low = *lo, span = std::max(1e-4f, *hi - *lo), left = x + 4.f, wide = w - 8.f, base = y + h - 20.f, up = h - head;
        for (int g = 0; g < 3; ++g) line(c, left, base - up * static_cast<float>(g) / 2, left + wide, base - up * static_cast<float>(g) / 2, 1.f, ink(vhslate::kLine, 1.f));
        const auto at = [&](size_t k) { return std::pair<float, float>{left + wide * static_cast<float>(k) / static_cast<float>(n - 1), base - up * (i.points[k] - low) / span}; };
        for (size_t k = 1; k < n; ++k) {
            const auto a = at(k - 1), b = at(k);
            line(c, a.first, a.second, b.first, b.second, 2.6f, ink(i.tone == vhnote::T_PLAIN ? vhslate::kMint : vhnote::toneOf(i.tone), 1.f));
        }
        const auto end = at(n - 1);
        disc(c, end.first, end.second, 4.5f, ink(vhslate::kText, 1.f));
    }
    // A picture of the libraries on a quiet ground, or the sign of the app when there is none. OFF: it cannot be chosen now.
    void picture(const Canvas& c, const std::string& what, const Box& b, float half, bool off = false) {
        box(c, b, 6.f, ink(vhslate::kBg, 1.f));
        const float top = std::max(b.y, viewTop()), end = std::min(b.y + b.h, viewTop() + viewTall());
        if (end - top < 0.5f) return;
        const Box p = px({b.x, top, b.w, end - top});
        if (!what.empty() && picture_ && picture_(what, p.x / kW, p.y / kH, p.w / kW, p.h / kH, (top - b.y) / b.h, (end - b.y) / b.h)) {
            if (off) box(c, b, 0.f, ink(vhslate::kSurface, 0.55f));
            return;
        }
        const App* const a = current();
        icon(c, a ? a->icon : I_DOT, b.x + b.w / 2, b.y + b.h / 2, half, ink(vhslate::kText3, 1.f));
    }
    // The place for a face on a licence: the picture the player took of Lucia or Jason, else head and shoulders as a sign.
    void face(const Canvas& c, const Box& b, const std::string& whose) const {
        box(c, b, 7.f, ink(vhslate::kBg, 1.f));
        if (!whose.empty() && picture_) {
            const float top = std::max(b.y, viewTop()), end = std::min(b.y + b.h, viewTop() + viewTall());
            if (end - top < 0.5f) return;
            const Box p = px({b.x, top, b.w, end - top});
            if (picture_(vinco::idpic::kWord + whose, p.x / kW, p.y / kH, p.w / kW, p.h / kH, (top - b.y) / b.h, (end - b.y) / b.h)) return placeholder(c, b);
        }
        const uint32_t k = ink(vhslate::kLineHot, 1.f);
        const float cx = b.x + b.w / 2, r = b.w * 0.19f, wide = b.w * 0.66f, up = b.h * 0.60f;
        disc(c, cx, b.y + b.h * 0.36f, r, k);
        box(c, {cx - wide / 2, b.y + up, wide, b.h * 0.32f}, wide * 0.32f, k), box(c, {cx - wide / 2, b.y + b.h * 0.78f, wide, b.h * 0.14f}, 3.f, k);
    }
    // Under the picture, on it: that it is a placeholder. As large as its longest word has room, in as many lines as it has words.
    void placeholder(const Canvas& c, const Box& b) const {
        std::vector<std::string> all;
        const std::string mark = say("Placeholder");
        for (size_t from = 0; from <= mark.size();) {
            const size_t to = std::min(mark.find(' ', from), mark.size());
            if (to > from) all.push_back(mark.substr(from, to - from));
            from = to + 1;
        }
        float size = 12.5f;
        for (const auto& s : all) if (const float has = wide(s, size); has > b.w - 4.f) size *= (b.w - 4.f) / has;
        const float next = size * 1.2f, h = next * static_cast<float>(all.size()) + 4.f;
        box(c, {b.x, b.y + b.h - h, b.w, h}, 0.f, ink(vhslate::kBg, 0.82f));
        for (size_t i = 0; i < all.size(); ++i) text(c, all[i], b.x + b.w / 2, b.y + b.h - h + 2.f + next * (static_cast<float>(i) + 0.5f), size, ink(vhslate::kText, 1.f), 1);
    }
    void drawPhoto(const Canvas& c, const Item& i, float y, float h, bool on) {
        const float x = kPad - 4.f, w = kPhotoWide, words = y + 8.f + kPhotoTall + 14.f;
        if (on) framed(c, {x - 5.f, y + 1.f, w + 10.f, h - 2.f}, 11.f, ink(vhslate::kMint, 1.f), ink(vhslate::kTint, 1.f));
        picture(c, i.picture, {x, y + 6.f, w, kPhotoTall}, 44.f, !i.why.empty());
        const std::string value = say(i.right);
        const float vw = value.empty() ? 0.f : std::min(wide(value, 16.5f), w * 0.5f) + 12.f;
        text(c, say(i.text), x + 4.f, words, 17.5f, ink(!i.why.empty() ? vhslate::kText3 : vhslate::kText, 1.f), 0, w - 8.f - vw);
        if (!value.empty()) text(c, value, x + w - 4.f, words, 16.5f, ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kText2, 1.f), 2, w * 0.5f);
        if (!i.sub.empty()) text(c, say(i.sub), x + 4.f, words + 21.f, 14.f, ink(vhslate::kText2, 1.f), 0, w - 8.f);
    }
    // A licence or a paper: what it is, who has it, whether it counts, and its fields two by two.
    void drawCard(const Canvas& c, const Item& i, float y, float h) {
        const float x = kPad - 4.f, w = kUnits - 2 * kPad + 8.f;
        const uint32_t k = i.tone == vhnote::T_PLAIN || i.tone == vhnote::T_GOOD ? vhslate::kMintDim : i.tone == vhnote::T_QUIET ? vhslate::kLineHot : vhnote::toneOf(i.tone);
        const Box b{x, y + 4.f, w, h - 12.f};
        framed(c, b, 14.f, ink(k, 1.f), ink(vhslate::kRaised, 1.f));
        box(c, {b.x, b.y, b.w, 34.f}, 14.f, ink(k, 1.f)), box(c, {b.x, b.y + 17.f, b.w, 17.f}, 0.f, ink(k, 1.f));
        const std::string mark = say(i.right);
        const float mw = mark.empty() ? 0.f : wide(mark, 14.f) + 20.f;
        text(c, say(i.text), b.x + 12.f, b.y + 17.f, 16.f, ink(i.tone >= vhnote::T_WARN && i.tone != vhnote::T_QUIET ? vhslate::kBg : 0xFFFFFF, 1.f), 0, w - 24.f - mw);
        if (!mark.empty()) box(c, {b.x + b.w - mw - 6.f, b.y + 6.f, mw, 22.f}, 11.f, ink(vhslate::kBg, 0.85f)), text(c, mark, b.x + b.w - 6.f - mw / 2, b.y + 17.f, 14.f, ink(vhslate::kText, 1.f), 1);
        const CardPlan plan = cardPlan(i);
        const float past = plan.aside > 0.f ? plan.aside + 12.f : 0.f;
        if (i.face) face(c, {b.x + 12.f, b.y + 42.f, plan.aside, kAsideTall}, i.whose);
        else if (past > 0.f) picture(c, i.picture, {b.x + 12.f, b.y + 42.f, plan.aside, kAsideTall}, 20.f);
        text(c, say(i.sub), b.x + 12.f + past, b.y + 54.f, 18.5f, ink(vhslate::kText, 1.f), 0, w - 24.f - past);
        const float half = (w - 24.f) / 2, first = plan.beside ? (w - 24.f - past) / static_cast<float>(plan.beside) : 0.f;
        for (size_t f = 0; f < i.fields.size() && f < 8; ++f) {
            const bool besides = f < plan.beside;
            const size_t n = besides ? f : f - plan.beside;
            const float cw = besides ? first : half, fx = b.x + 12.f + (besides ? past + first * static_cast<float>(n) : half * static_cast<float>(n % 2));
            const float fy = b.y + 80.f + (besides || past <= 0.f ? 0.f : 44.f) + (besides ? 0.f : 44.f * static_cast<float>(n / 2));
            text(c, say(i.fields[f].first), fx, fy, 12.5f, ink(vhslate::kText3, 1.f), 0, cw - 8.f);
            text(c, say(i.fields[f].second), fx, fy + 18.f, 15.5f, ink(vhslate::kText, 1.f), 0, cw - 8.f);
        }
    }
    void drawAsk(const Canvas& c) {
        hits_.clear();
        box(c, {0.f, 0.f, kUnits, tall()}, corner(), ink(0x0B0F12, 0.62f));
        const auto ls = vhnote::lines(say(ask_), kUnits - 72.f, f(18.f), style_.large ? 9 : 6);
        const float next = style_.large ? f(18.f) * 1.3f : 25.f, h = 110.f + static_cast<float>(ls.size()) * next, y = tall() - h - 14.f;
        framed(c, {12.f, y, kUnits - 24.f, h}, 18.f, ink(askDanger_ ? vhslate::kRed : vhslate::kLine, 1.f), ink(vhslate::kSurface, 1.f));
        float ty = y + 32.f;
        for (const auto& l : ls) text(c, l, 36.f, ty, f(18.f), ink(vhslate::kText, 1.f)), ty += next;
        const float bw = (kUnits - 24.f - 36.f) / 2, by = y + h - 64.f;
        for (int k = 0; k < 2; ++k) {
            const Box b{24.f + static_cast<float>(k) * (bw + 12.f), by, bw, 46.f};
            const bool on = askYes_ == (k == 1);
            if (on) box(c, {b.x - 4.f, b.y - 4.f, b.w + 8.f, b.h + 8.f}, 13.f, ink(vhslate::kMint, 1.f)), box(c, {b.x - 2.f, b.y - 2.f, b.w + 4.f, b.h + 4.f}, 11.f, ink(vhslate::kSurface, 1.f));
            if (k) box(c, b, 10.f, ink(askDanger_ ? vhslate::kRed : vhslate::kMint, 1.f));
            else framed(c, b, 10.f, ink(vhslate::kLineHot, 1.f), ink(vhslate::kRaised, 1.f));
            text(c, say(k ? "Confirm" : "Cancel"), b.x + b.w / 2, b.y + b.h / 2, f(18.f), ink(k ? vhslate::kInk : vhslate::kText, 1.f), 1, b.w - 12.f);
            hits_.push_back({px(b), H_ASK, k});
        }
    }

    void drawWhy(const Canvas& c) const {
        const auto ls = vhnote::lines(say(why_), kUnits - 44.f, f(15.f), style_.large ? 3 : 1);
        const float next = f(15.f) * 1.3f, h = style_.large ? 26.f + static_cast<float>(ls.size()) * next : 46.f, y = tall() - 12.f - h;
        box(c, {10.f, y, kUnits - 20.f, h}, 10.f, ink(vhslate::kRaised, 1.f));
        if (!style_.large) return text(c, say(why_), kUnits / 2, tall() - 35.f, 15.f, ink(vhslate::kAmber, 1.f), 1, kUnits - 44.f);
        for (size_t i = 0; i < ls.size(); ++i) text(c, ls[i], kUnits / 2, y + h / 2 + (static_cast<float>(i) - static_cast<float>(ls.size() - 1) / 2) * next, f(15.f), ink(vhslate::kAmber, 1.f), 1);
    }
    float words(const Canvas& c, const std::vector<std::string>& ls, float x, float top, float size, float next, uint32_t k, int align = 0, float width = 0.f) const {  // -> under them
        for (const std::string& l : ls) text(c, l, x, top + next / 2, size, k, align, width), top += next;
        return top;
    }

    // ---- the larger one
    static uint32_t blendRgb(uint32_t a, uint32_t b, float part) { return vhpanel::mixed(a << 8 | 0xFFu, b << 8 | 0xFFu, std::clamp(part, 0.f, 1.f)) >> 8; }
    static constexpr float kSky = 268.f;
    // The city in the evening, by night and by day, drawn by us: the sky of the hour, sun or moon, clouds and rain when there are some, towers, a palm.
    // White words read on every colour of it.
    void skyline(const Canvas& c) const {
        struct Hour { float at; uint32_t top, low; };
        static const Hour kDay[] = {{0.f, 0x0A1322, 0x21304A}, {4.5f, 0x0D172A, 0x2A3653}, {6.5f, 0x2A3157, 0x94606C}, {8.5f, 0x23566E, 0x47757F}, {16.f, 0x235A72, 0x467883}, {18.f, 0x33305F, 0xA05668},
                                    {19.5f, 0x241F4C, 0x94467A}, {21.f, 0x111A33, 0x3A3560}, {24.f, 0x0A1322, 0x21304A}};
        const float hour = std::clamp(around_.hour, 0.f, 23.99f);
        size_t n = 1;
        while (kDay[n].at < hour) ++n;
        const float part = (hour - kDay[n - 1].at) / (kDay[n].at - kDay[n - 1].at);
        uint32_t top = blendRgb(kDay[n - 1].top, kDay[n].top, part), low = blendRgb(kDay[n - 1].low, kDay[n].low, part);
        const bool wet = around_.sky == Around::RAIN || around_.sky == Around::STORM, grey = wet || around_.sky == Around::CLOUD || around_.sky == Around::FOG || around_.sky == Around::SNOW, dark = hour < 6.2f || hour > 19.f;
        if (grey) top = blendRgb(top, 0x27323A, 0.55f), low = blendRgb(low, dark ? 0x2C3A44 : 0x4E626B, 0.6f);
        const float solid = vhpanel::strong(skin_) ? 1.f : 0.96f;
        fade(c, {1.3f, 1.3f, kUnits - 2.6f, 200.f}, corner() - 1.3f, vhnote::ink(top, solid), vhnote::ink(low, solid), true, false);
        fade(c, {1.3f, 201.3f, kUnits - 2.6f, kSky - 201.3f}, 0.f, vhnote::ink(low, solid), vhnote::ink(low, 0.f), false, false);
        if (dark && !grey) for (int i = 0; i < 26; ++i) disc(c, 14.f + static_cast<float>((i * 97) % 372), 34.f + static_cast<float>((i * 53) % 96), i % 4 ? 0.7f : 1.2f, vhnote::ink(0xFFFFFF, 0.55f));
        if (!wet && around_.sky != Around::FOG) {  // sun and moon go from the left to the right
            const float way = dark ? std::fmod(hour + 5.f, 24.f) / 12.f : (hour - 6.f) / 13.f, x = 40.f + 320.f * std::clamp(way, 0.f, 1.f), y = 178.f - 118.f * std::sin(std::clamp(way, 0.f, 1.f) * 3.14159f);
            const uint32_t k = dark ? 0xE6EDF7 : blendRgb(0xFFE2A0, 0xFFA36E, hour > 16.f ? (hour - 16.f) / 3.f : hour < 8.f ? (8.f - hour) / 2.f : 0.f);
            for (const float r : {30.f, 21.f}) disc(c, x, y, r, vhnote::ink(k, 0.07f));
            disc(c, x, y, dark ? 9.f : 13.f, vhnote::ink(k, grey ? 0.25f : dark ? 0.55f : 0.45f));
        }
        if (grey || around_.sky == Around::PART) for (int i = 0; i < (grey ? 6 : 3); ++i) {
            const float x = 44.f + static_cast<float>((i * 131) % 312), y = 58.f + static_cast<float>((i * 41) % 74);
            box(c, {x - 34.f, y, 68.f, 13.f}, 6.5f, vhnote::ink(0xDDE6EE, 0.09f)), box(c, {x - 17.f, y - 9.f, 40.f, 18.f}, 9.f, vhnote::ink(0xDDE6EE, 0.08f));
        }
        const uint32_t behind = blendRgb(low, 0x141A2C, 0.45f), front = blendRgb(low, 0x0B1018, 0.78f);
        static const float kFar[][2] = {{0, 44}, {26, 62}, {50, 38}, {78, 84}, {102, 54}, {128, 70}, {152, 96}, {178, 60}, {204, 78}, {232, 50}, {258, 88}, {284, 58}, {310, 72}, {338, 46}, {364, 64}};
        static const float kNear[][3] = {{4, 34, 32}, {44, 26, 58}, {76, 40, 36}, {122, 24, 74}, {150, 38, 44}, {194, 30, 62}, {230, 44, 34}, {280, 26, 54}, {312, 36, 30}, {354, 30, 48}};
        const float floor = 246.f;
        for (const auto& b : kFar) box(c, {b[0] + 2.f, floor - b[1], 24.f, b[1]}, 0.f, vhnote::ink(behind, 0.85f));
        for (const auto& b : kNear) {
            box(c, {b[0], floor - b[2], b[1], b[2]}, 0.f, vhnote::ink(front, 0.95f));
            if (hour < 7.f || hour > 17.5f) for (int i = 0; i < 9; ++i) {
                const float wx = b[0] + 4.f + static_cast<float>((i * 7 + static_cast<int>(b[0])) % std::max(1, static_cast<int>(b[1]) - 9)), wy = floor - b[2] + 6.f + static_cast<float>((i * 11) % std::max(1, static_cast<int>(b[2]) - 12));
                box(c, {wx, wy, 2.4f, 2.8f}, 0.f, vhnote::ink(i % 3 ? 0xFFD79A : 0x9FE4E0, 0.6f));
            }
        }
        fade(c, {1.3f, floor - 34.f, kUnits - 2.6f, 34.f}, 0.f, vhnote::ink(front, 0.f), vhnote::ink(front, 0.75f), false, false);
        const uint32_t palm = vhnote::ink(blendRgb(front, 0x05080C, 0.6f), 1.f);
        lines(c, 356.f, 0.f, 1.f, {{4.f, 246.f, 1.f, 214.f}, {1.f, 214.f, -3.f, 182.f}, {-3.f, 182.f, -4.f, 158.f}}, 4.f, palm);
        for (int i = 0; i < 7; ++i) {
            const float a = 3.3f + static_cast<float>(i) * 0.95f * 0.52f, x = 352.f + std::cos(a) * 24.f, y = 158.f + std::sin(a) * 13.f;
            line(c, 352.f, 158.f, x, y, 3.2f, palm), line(c, x, y, x + std::cos(a) * 12.f, y + 13.f, 2.4f, palm);
        }
        fade(c, {1.3f, floor, kUnits - 2.6f, 60.f}, 0.f, vhnote::ink(front, 0.75f), vhnote::ink(front, 0.f), false, false);
        if (wet) for (int i = 0; i < 34; ++i) {
            const float x = 16.f + static_cast<float>((i * 83) % 368), y = 40.f + static_cast<float>((i * 59) % 190);
            line(c, x, y, x - 3.f, y + 10.f, 1.f, vhnote::ink(0xCFE3F2, 0.28f));
        }
    }
    void weatherSign(const Canvas& c, int sky, float cx, float cy, float s, uint32_t k) const {
        const auto cloud = [&](float y) { box(c, {cx - s, cy + y, 2 * s, 0.75f * s}, 0.37f * s, k), disc(c, cx - 0.25f * s, cy + y, 0.5f * s, k), disc(c, cx + 0.4f * s, cy + y + 0.1f * s, 0.38f * s, k); };
        const auto sun = [&](float x, float y, float r) {
            disc(c, x, y, r, k);
            for (int i = 0; i < 8; ++i) { const float a = static_cast<float>(i) * 0.7854f; line(c, x + std::cos(a) * r * 1.4f, y + std::sin(a) * r * 1.4f, x + std::cos(a) * r * 1.9f, y + std::sin(a) * r * 1.9f, s * 0.13f, k); }
        };
        const bool night = around_.hour < 6.f || around_.hour >= 20.f;
        if (sky == Around::SUN) night ? disc(c, cx, cy, 0.7f * s, k) : sun(cx, cy, 0.52f * s);
        else if (sky == Around::PART) night ? disc(c, cx + 0.5f * s, cy - 0.5f * s, 0.4f * s, k) : sun(cx + 0.5f * s, cy - 0.5f * s, 0.3f * s), cloud(0.15f * s);
        else if (sky == Around::FOG) lines(c, cx, cy, s, {{-0.9f, -0.5f, 0.6f, -0.5f}, {-0.6f, 0.f, 0.9f, 0.f}, {-0.9f, 0.5f, 0.5f, 0.5f}}, s * 0.17f, k);
        else if (sky != Around::NONE) {
            cloud(sky == Around::CLOUD ? -0.1f * s : -0.4f * s);
            if (sky == Around::RAIN) lines(c, cx, cy, s, {{-0.5f, 0.55f, -0.65f, 0.95f}, {0.f, 0.55f, -0.15f, 0.95f}, {0.5f, 0.55f, 0.35f, 0.95f}}, s * 0.14f, k);
            else if (sky == Around::STORM) lines(c, cx, cy, s, {{0.15f, 0.4f, -0.2f, 0.75f}, {-0.2f, 0.75f, 0.15f, 0.75f}, {0.15f, 0.75f, -0.15f, 1.1f}}, s * 0.15f, k);
            else if (sky == Around::SNOW) for (const float x : {-0.5f, 0.f, 0.5f}) disc(c, cx + x * s, cy + (x == 0.f ? 0.95f : 0.7f) * s, 0.12f * s, k);
        }
    }
    void drawHomeTabs(const Canvas& c, const std::string& clock) {
        const uint32_t white = vhnote::ink(0xFFFFFF, 1.f);
        text(c, clock, kUnits / 2, 92.f, 84.f, white, 1);
        if (!around_.date.empty()) text(c, around_.date, kUnits / 2, 146.f, fitSize(around_.date, f(16.f), kUnits - 60.f), white, 1, kUnits - 40.f);
        const float size = f(15.f), next = size * 1.24f;
        float y = 200.f - (around_.place.empty() ? 0.f : next / 2);
        const bool sign = around_.sky != Around::NONE;
        const std::string sky = say(around_.weather);
        const float room = 250.f, wideOne = std::max(wide(sky, size), wide(around_.place, size));
        if (wideOne > 0.f) box(c, {16.f, y - next / 2 - 6.f, std::min(room, wideOne) + (sign ? 46.f : 20.f), (sky.empty() || around_.place.empty() ? next : 2 * next) + 12.f}, 12.f, vhnote::ink(0x0B1018, 0.42f));  // the words stand over the towers
        if (sign) weatherSign(c, around_.sky, 38.f, y + (around_.place.empty() ? 0.f : next / 2), 11.f, white);
        const float x = sign ? 58.f : 26.f;
        if (!sky.empty()) text(c, sky, x, y, fitSize(sky, size, room), white, 0, room), y += next;
        if (!around_.place.empty()) text(c, around_.place, x, y, fitSize(around_.place, size, room), white, 0, room);

        const auto all = tiles();
        const int n = static_cast<int>(all.size());
        const float first = kSky - 2.f, gap = 8.f, cell = (kUnits - 28.f - gap * (kColumns - 1)) / kColumns, name = f(14.f);
        constexpr int rows = 4;
        const float high = (tall() - foot() - 4.f - first - gap * (rows - 1)) / static_cast<float>(rows);
        tile_ = std::clamp(tile_, 0, std::max(0, n - 1));
        const int from = std::max(0, tile_ / kColumns - rows + 1) * kColumns;
        if (!n) words(c, vhnote::lines(say("No apps yet: switch on a mod that brings some"), kUnits - 2 * kPad, f(15.f), 4), kUnits / 2, first + 40.f, f(15.f), f(15.f) * 1.3f, ink(vhslate::kText2, 1.f), 1);
        const float in = style_.still ? 1.f : std::min(1.f, sinceTile_ / 0.14f);
        for (int i = from; i < n && i < from + rows * kColumns; ++i) {
            const Tile& t = all[static_cast<size_t>(i)];
            const Box b{14.f + (cell + gap) * static_cast<float>(i % kColumns), first + (high + gap) * static_cast<float>((i - from) / kColumns), cell, high};
            const bool on = i == tile_;
            if (on) for (const float e : {7.f, 5.f, 3.f}) box(c, {b.x - e, b.y - e, b.w + 2 * e, b.h + 2 * e}, 16.f + e, ink(vhslate::kMint, 0.13f * in));
            box(c, b, 16.f, on ? ink(vhslate::kMint, 1.f) : vhnote::ink(vhpanel::mixed(skin_.line, skin_.accent, 0.4f) >> 8, 0.75f));
            const float e = on ? 2.4f : 1.2f;
            const uint32_t card = on ? skin_.chosen : skin_.light ? skin_.card : vhpanel::mixed(skin_.card, skin_.bar, 0.45f), foot2 = skin_.light ? vhpanel::mixed(card, skin_.accent, 0.06f) : vhpanel::mixed(card, 0x000000FFu, 0.28f);
            fade(c, {b.x + e, b.y + e, b.w - 2 * e, b.h - 2 * e}, 16.f - e, vhnote::ink(card >> 8, 1.f), vhnote::ink(foot2 >> 8, 1.f));
            const uint32_t sign2 = skin_.light ? blendRgb(t.colour, 0x000000, 0.42f) : blendRgb(t.colour, 0xFFFFFF, 0.32f);
            const uint32_t second = skin_.light ? blendRgb(t.colour, 0x000000, 0.12f) : blendRgb(t.colour, 0x000000, 0.06f);
            const auto ls = tileName(say(t.name), cell - 8.f, name);
            const float small = ls.second, tallName = static_cast<float>(ls.first.size()) * small * 1.12f, half = 17.f;
            const float topAt = b.y + (b.h - 2 * half - 9.f - tallName) / 2;
            bigSign(c, t.icon, b.x + b.w / 2, topAt + half, half, vhnote::ink(sign2, 1.f), vhnote::ink(second, 1.f), vhnote::ink(card >> 8, 1.f));
            words(c, ls.first, b.x + b.w / 2, topAt + 2 * half + 9.f, small, small * 1.12f, ink(vhslate::kText, 1.f), 1);
            if (t.badge) {
                const std::string s = std::to_string(t.badge);
                const float w = std::max(24.f, wide(s, kLeast) + 12.f);
                box(c, {b.x + b.w - w + 4.f, b.y - 6.f, w, 24.f}, 12.f, vhnote::ink(0xD8433C, 1.f)), text(c, s, b.x + b.w - w / 2 + 4.f, b.y + 6.f, kLeast, white, 1);
            }
            hits_.push_back({px({b.x - gap / 2, b.y - gap / 2, b.w + gap, b.h + gap}), H_TILE, i});
        }
        const int all2 = (n + kColumns - 1) / kColumns;
        if (all2 > rows) {
            const float run = 4 * high + 3 * gap, part = static_cast<float>(rows) / static_cast<float>(all2);
            box(c, {kUnits - 8.f, first + run * static_cast<float>(from / kColumns) / static_cast<float>(all2), 3.f, run * part}, 1.5f, ink(vhslate::kLineHot, 1.f));
        }
        footer(c, say("Enter opens") + "   \xC2\xB7   " + say("Backspace closes"));
        box(c, {kUnits / 2 - 52.f, tall() - 7.f, 104.f, 3.f}, 1.5f, ink(vhslate::kText2, 0.8f));
    }
    // A name inside a tile: one line, or a line for each half of it; smaller only when a word has no room, and never under the least size.
    std::pair<std::vector<std::string>, float> tileName(const std::string& s, float room, float size) const {
        if (wide(s, kLeast) <= room) return {{s}, fitSize(s, size, room)};
        if (s.find(' ') == std::string::npos && s.size() > 5) {  // one long word: parted in the middle, with the sign for it
            size_t at = s.size() / 2;
            const auto hard = [&s](size_t i) { return std::isalpha(static_cast<unsigned char>(s[i])) && !std::strchr("aeiouyAEIOUY", s[i]); };  // between two consonants, near the middle: Unter-wegs
            for (const int d : {0, -1, 1, -2, 2})
                if (const size_t to = static_cast<size_t>(static_cast<int>(s.size() / 2) + d); to > 2 && to + 2 < s.size() && hard(to - 1) && hard(to)) { at = to; break; }
            while (at < s.size() && (s[at] & 0xC0) == 0x80) ++at;
            const std::string one = s.substr(0, at) + "-", two = s.substr(at);
            if (std::max(wide(one, kLeast), wide(two, kLeast)) <= room) return {{one, two}, std::min(fitSize(one, size, room), fitSize(two, size, room))};
        }
        for (float px = size; ; px = std::max(kLeast, px * 0.95f)) {
            auto ls = vhnote::lines(s, room, px, 2);
            const bool fits = std::all_of(ls.begin(), ls.end(), [&](const std::string& l) { return wide(l, px) <= room && l.find("\xE2\x80\xA6") == std::string::npos; });
            if (fits) return {std::move(ls), px};
            if (px > kLeast) continue;
            return {std::move(ls), px};
        }
    }
    void drawHomeLarge(const Canvas& c, const std::string& clock) {
        if (housed()) return drawHomeTabs(c, clock);
        text(c, clock, kUnits / 2, 92.f, f(54.f), ink(vhslate::kText, 1.f), 1);
        const float name = f(14.f), cell = (kUnits - 28.f) / kColumns, side = 73.f, first = 158.f, row = std::max(118.f, side + 14.f + name * 1.9f);
        const auto all = tiles();
        const int n = static_cast<int>(all.size()), rows = std::max(1, static_cast<int>((tall() - first - foot()) / row));
        const int from = std::max(0, tile_ / kColumns - rows + 1) * kColumns;
        if (!n) words(c, vhnote::lines(say("No apps yet: switch on a mod that brings some"), kUnits - 2 * kPad, f(15.f), 4), kUnits / 2, first + 20.f, f(15.f), f(15.f) * 1.3f, ink(vhslate::kText2, 1.f), 1);
        for (int i = from; i < n && i < from + rows * kColumns; ++i) {
            const Tile& a = all[static_cast<size_t>(i)];
            const float x = 14.f + cell * static_cast<float>(i % kColumns), y = first + row * static_cast<float>((i - from) / kColumns), bx = x + (cell - side) / 2;
            const bool on = i == tile_;
            if (on) box(c, {bx - 5.5f, y - 5.5f, side + 11.f, side + 11.f}, 23.f, ink(vhslate::kMint, 1.f)), box(c, {bx - 3.f, y - 3.f, side + 6.f, side + 6.f}, 20.5f, ink(vhslate::kBg, 1.f));
            box(c, {bx, y, side, side}, 18.f, ink(a.colour, 1.f));
            icon(c, a.icon, bx + side / 2, y + side / 2, 20.f, ink(0xFFFFFF, 0.96f));
            text(c, say(a.name), x + cell / 2, y + side + 8.f + name * 0.62f, fitSize(say(a.name), name, cell - 3.f), ink(on ? vhslate::kText : vhslate::kText2, 1.f), 1, cell - 3.f);
            if (a.badge) badge(c, bx + side - 5.f, y + 5.f, a.badge);
            hits_.push_back({px({x, y - 5.f, cell, row - 8.f}), H_TILE, i});
        }
        footer(c, say("Enter opens") + "   \xC2\xB7   " + say("Backspace closes"));
    }
    void drawInput(const Canvas& c, const Item& i, float y, float h, bool on) const {
        const float x = kPad, w = kUnits - 2 * kPad, size = f(15.f), next = style_.large ? size * 1.24f : 20.f, high = style_.large ? u(44.f) : 44.f;
        words(c, vhnote::lines(say(i.text), w, size, 3), x, y + 4.f, size, next, ink(vhslate::kText2, 1.f));
        const Box b{x - 6.f, y + h - high - 6.f, w + 12.f, high};
        const bool off = !i.why.empty(), none = i.typed.empty();
        framed(c, b, 11.f, ink(on ? vhslate::kMint : vhslate::kLineHot, 1.f), ink(vhslate::kBar, 1.f));
        const float mid = b.y + b.h / 2, px1 = b.x + b.w - 22.f;
        text(c, none ? say(i.sub.empty() ? "Nothing yet" : i.sub) : i.typed, b.x + 13.f, mid, f(none ? 15.f : 17.5f), ink(off || none ? vhslate::kText3 : vhslate::kText, 1.f), 0, b.w - 58.f);
        if (i.search) return ring(c, px1 - 2.f, mid - 2.f, 6.5f, 1.8f, ink(on ? vhslate::kMint : vhslate::kText3, 1.f)), line(c, px1 + 3.f, mid + 3.f, px1 + 8.5f, mid + 8.5f, 2.2f, ink(on ? vhslate::kMint : vhslate::kText3, 1.f));
        lines(c, px1, mid, 8.f, {{-0.9f, 0.9f, -0.6f, 0.2f}, {-0.6f, 0.2f, 0.5f, -0.9f}, {0.5f, -0.9f, 0.9f, -0.5f}, {0.9f, -0.5f, -0.2f, 0.6f}, {-0.2f, 0.6f, -0.9f, 0.9f}}, 1.8f, ink(on ? vhslate::kMint : vhslate::kText3, 1.f));  // a pencil
    }
    void drawLarge(const Canvas& c, const Item& i, float y, float h, bool on, uint32_t main) {
        const float x = kPad, w = kUnits - 2 * kPad, mid = y + h / 2;
        const bool off = !i.why.empty();
        switch (i.kind) {
            case Item::HEAD: {
                const float under = words(c, vhnote::lines(say(i.text), w, f(15.5f), 3), x, y + 6.f, f(15.5f), f(15.5f) * 1.24f, ink(vhslate::kText2, 1.f));
                text(c, say(i.right), x, under + u(19.f), fitSize(say(i.right), f(36.f), w), ink(vhnote::toneOf(i.tone), 1.f), 0, w);
                if (!i.sub.empty()) words(c, vhnote::lines(say(i.sub), w, f(14.5f), 4), x, under + (i.right.empty() ? 5.f : u(40.f)), f(14.5f), f(14.5f) * 1.24f, ink(vhslate::kText2, 1.f));
                return;
            }
            case Item::SECTION: {
                const auto ls = vhnote::lines(say(i.text), w, f(14.5f), 3);
                words(c, ls, x, y + h - u(13.f) - (static_cast<float>(ls.size()) - 0.5f) * f(14.5f) * 1.24f, f(14.5f), f(14.5f) * 1.24f, ink(vhslate::kMint, 1.f));
                return;
            }
            case Item::TEXT:
                words(c, vhnote::lines(say(i.text), w, f(16.5f), 24), x, y + 4.f, f(16.5f), f(16.5f) * 1.32f, ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kText2, 1.f));
                return;
            case Item::BAR: {
                const float v = std::clamp(i.value, 0.f, 1.f), by = y + 13.f + pair(&c, i, x, y + 8.f, w, f(15.5f), ink(vhslate::kText, 1.f), ink(vhslate::kText2, 1.f));
                box(c, {x, by, w, 8.f}, 4.f, ink(vhslate::kLine, 1.f));
                if (v > 0.01f) box(c, {x, by, std::max(8.f, w * v), 8.f}, 4.f, ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kMint, 1.f));
                return;
            }
            case Item::BUTTON: {
                const Box b{x - 4.f, y + 5.f, w + 8.f, h - 10.f};
                if (on) box(c, {b.x - 4.5f, b.y - 4.5f, b.w + 9.f, b.h + 9.f}, 16.5f, ink(vhslate::kMint, 1.f)), box(c, {b.x - 2.f, b.y - 2.f, b.w + 4.f, b.h + 4.f}, 14.f, ink(vhslate::kBg, 1.f));
                if (off || i.danger) framed(c, b, 12.f, ink(off ? vhslate::kLine : vhslate::kRed, 1.f), ink(vhslate::kSurface, 1.f));
                else box(c, b, 12.f, ink(vhslate::kMint, 1.f));
                const auto ls = vhnote::lines(say(i.text), w - 24.f, f(17.5f), 3);
                const auto more = under(i).empty() ? decltype(ls){} : vhnote::lines(under(i), w - 24.f, f(14.f), 2);
                const auto shade = ink(off ? vhslate::kText3 : i.danger ? vhslate::kRed : vhslate::kInk, 1.f);
                const float tallest = static_cast<float>(ls.size()) * f(17.5f) * 1.24f, top = mid - (tallest + static_cast<float>(more.size()) * f(14.f) * 1.24f) / 2;
                words(c, ls, x + w / 2, top, f(17.5f), f(17.5f) * 1.24f, shade, 1);
                if (!more.empty()) words(c, more, x + w / 2, top + tallest, f(14.f), f(14.f) * 1.24f, shade, 1);
                return;
            }
            case Item::CARD: return drawCardLarge(c, i, y, h);
            case Item::PHOTO: {
                const float px0 = kPad - 4.f, pw = kPhotoWide;
                if (on) framed(c, {px0 - 5.f, y + 1.f, pw + 10.f, h - 2.f}, 13.f, ink(vhslate::kMint, 1.f), ink(vhslate::kTint, 1.f));
                picture(c, i.picture, {px0, y + 6.f, pw, kPhotoTall}, 44.f, off);
                const std::string value = say(i.right);
                const float vw = value.empty() ? 0.f : std::min(wide(value, f(16.5f)), w * 0.5f) + 12.f, top = y + 6.f + kPhotoTall + 5.f, next = f(17.5f) * 1.24f;
                float under = top;
                if (!i.text.empty() || !value.empty()) under = std::max(top + next, words(c, vhnote::lines(say(i.text), w - vw, f(17.5f), 3), x, top, f(17.5f), next, ink(off ? vhslate::kText3 : vhslate::kText, 1.f)));
                if (!value.empty()) text(c, value, x + w, top + next / 2, f(16.5f), ink(i.tone ? vhnote::toneOf(i.tone) : vhslate::kText2, 1.f), 2, w * 0.5f);
                if (!i.sub.empty()) words(c, vhnote::lines(say(i.sub), w, f(14.f), 4), x, under, f(14.f), f(14.f) * 1.24f, ink(vhslate::kText2, 1.f));
                return;
            }
            default: break;
        }
        // ROW and STEP
        const RowPlan p = rowPlan(i);
        const bool flat = !i.focus();
        framed(c, {x - 6.f, y + 3.f, w + 12.f, h - 6.f}, 12.f, ink(on ? vhslate::kMint : flat ? vhslate::kSurface : vhslate::kRaised, 1.f), ink(on ? vhslate::kTint : flat ? vhslate::kSurface : vhslate::kRaised, 1.f));
        if (p.past > 0.f) picture(c, i.picture, {x - 1.f, y + (h - kThumbTall) / 2, kThumbWide, kThumbTall}, 13.f, off);
        const float nm = f(17.5f) * 1.24f, ns = f(14.f) * 1.24f, nv = f(16.5f) * 1.24f, low = p.below.empty() ? 0.f : static_cast<float>(p.below.size()) * nv + 4.f;
        const float top = mid - (static_cast<float>(p.main.size()) * nm + static_cast<float>(p.sub.size()) * ns + low) / 2;
        const float under = words(c, p.main, x + 6.f + p.past, top, f(17.5f), nm, ink(main, 1.f), 0, p.room);
        const float next = words(c, p.sub, x + 6.f + p.past, under, f(14.f), ns, ink(vhslate::kText2, 1.f)) + 4.f;
        const std::string value = say(i.right);
        if (i.kind == Item::STEP) {
            const bool own = !p.below.empty();
            const float half = own ? (w - 12.f - p.past) / 2 - 20.f : std::max(p.value, 70.f) / 2, vx = own ? x + 6.f + p.past + half + 20.f : x + w - 28.f - half, d = half + (own ? 12.f : 14.f);
            const uint32_t ground = ink(off ? vhslate::kText3 : vhslate::kText, 1.f);
            if (own) words(c, p.below, vx, next, f(16.5f), nv, ground, 1);
            else text(c, value, vx, mid, f(16.5f), ground, 1);
            const float line = own ? next + (low - 4.f) / 2 : y + h / 2;
            const uint32_t k = ink(on ? vhslate::kMint : vhslate::kText3, 1.f);
            lines(c, vx - d, line, 7.f, {{0.5f, -1.f, -0.5f, 0.f}, {-0.5f, 0.f, 0.5f, 1.f}}, 2.4f, k), lines(c, vx + d, line, 7.f, {{-0.5f, -1.f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 1.f}}, 2.4f, k);
            return;
        }
        const uint32_t tone = off ? vhslate::kText3 : i.tone && !i.danger ? vhnote::toneOf(i.tone) : vhslate::kText2;
        if (i.kind == Item::SWITCH) {
            const bool lit = i.value > 0.5f;
            const Box b{x + w - 46.f, mid - 13.f, 46.f, 26.f};
            framed(c, b, 13.f, ink(lit && !off ? vhslate::kMint : vhslate::kLineHot, 1.f), ink(lit && !off ? vhslate::kMint : vhslate::kLine, 1.f));
            disc(c, lit ? b.x + b.w - 13.f : b.x + 13.f, mid, 9.f, ink(lit && !off ? vhslate::kInk : vhslate::kText2, 1.f));
        }
        if (!p.below.empty()) words(c, p.below, x + 6.f + p.past, next, f(16.5f), nv, ink(tone, 1.f));
        else if (!value.empty()) text(c, value, x + w - 6.f - p.arrow, top + nm / 2, f(16.5f), ink(tone, 1.f), 2);
        if (p.arrow > 0.f && i.kind != Item::SWITCH) lines(c, x + w - 9.f, mid, 7.f, {{-0.5f, -1.f, 0.5f, 0.f}, {0.5f, 0.f, -0.5f, 1.f}}, 2.4f, ink(on ? vhslate::kMint : vhslate::kText3, 1.f));
    }
    void drawCardLarge(const Canvas& c, const Item& i, float y, float h) {
        const Box b{kPad - 4.f, y + 4.f, kUnits - 2 * kPad + 8.f, h - 10.f};
        const uint32_t k = i.tone == vhnote::T_PLAIN || i.tone == vhnote::T_GOOD ? vhslate::kMintDim : i.tone == vhnote::T_QUIET ? vhslate::kLineHot : vhnote::toneOf(i.tone);
        const float band = cardBand(i), in = b.x + 12.f, aside = i.face ? kFaceWide : i.pictured() ? kCardPicture : 0.f;
        framed(c, b, 15.f, ink(k, 1.f), ink(vhslate::kRaised, 1.f));
        box(c, {b.x, b.y, b.w, band}, 15.f, ink(k, 1.f)), box(c, {b.x, b.y + band / 2, b.w, band / 2}, 0.f, ink(k, 1.f));
        const std::string mark = say(i.right);
        const float mw = markWide(i), room = b.w - 24.f - mw;
        const uint32_t on = ink(i.tone >= vhnote::T_WARN && i.tone != vhnote::T_QUIET ? vhslate::kBg : 0xFFFFFF, 1.f);
        const auto what = bandLines(i);
        if (what.size() < 2) text(c, say(i.text), in, b.y + band / 2, fitSize(say(i.text), f(16.f), room), on, 0, room);
        else words(c, what, in, b.y + (band - static_cast<float>(what.size()) * f(14.f) * 1.24f) / 2, f(14.f), f(14.f) * 1.24f, on);
        const float mh = u(34.f) - 12.f;
        if (!mark.empty()) box(c, {b.x + b.w - mw - 6.f, b.y + 6.f, mw, mh}, mh / 2, ink(vhslate::kBg, 0.85f)), text(c, mark, b.x + b.w - 6.f - mw / 2, b.y + 6.f + mh / 2, f(14.f), ink(vhslate::kText, 1.f), 1, mw - 14.f);
        if (i.face) face(c, {in, b.y + band + 8.f, aside, kAsideTall}, i.whose);
        else if (aside > 0.f) picture(c, i.picture, {in, b.y + band + 8.f, aside, kAsideTall}, 20.f);
        words(c, nameLines(i), in + (aside > 0.f ? aside + 12.f : 0.f), b.y + cardName(i) - 4.f, f(18.5f), f(18.5f) * 1.2f, ink(vhslate::kText, 1.f));
        for (const CardField& n : cardFields(i, nullptr)) {
            const float under = words(c, n.name, in + n.x, b.y + n.y, f(12.5f), f(12.5f) * 1.2f, ink(vhslate::kText3, 1.f));
            words(c, n.value, in + n.x, under, f(15.5f), f(15.5f) * 1.24f, ink(vhslate::kText, 1.f));
        }
    }

    // ---- a call, writing, a message
    void head(const Canvas& c, const std::string& title) {
        const App* const a = current();
        icon(c, a ? a->icon : I_NOTE, 29.f, kTop + kTitle / 2, 10.f, ink(vhslate::kMint, 1.f));
        this->title(c, title, 52.f, kUnits - 72.f);
    }
    void drawCall(const Canvas& c) {
        const int n = static_cast<int>(call_.options.size());
        const float size = f(17.5f), next = size * 1.24f, w = kUnits - 28.f, x = 14.f, gap = style_.large ? 8.f : 6.f;
        // from the bottom up: hang up, the answers, what they say; what is left over is for the sign and the name
        const float bar = style_.large ? 53.f : 44.f, off = tall() - foot() - 6.f - bar;
        std::vector<std::vector<std::string>> answers;
        std::vector<float> highs;
        float top = off - gap;
        for (const vhnote::Option& o : call_.options) {
            const float right = o.right.empty() ? 0.f : wide(say(o.right), f(15.f)) + 12.f;
            answers.push_back(vhnote::lines(say(o.text), w - 62.f - right, size, 3));
            highs.push_back(std::max(bar, static_cast<float>(answers.back().size()) * next + 22.f));
            top -= highs.back() + gap;
        }
        float says = f(17.5f);
        auto ls = vhnote::lines(say(call_.text), w - 34.f, says, 14);
        const float least = 206.f;  // the clock, a small sign, the name and the line under it
        if (static_cast<float>(ls.size()) * says * 1.3f + 30.f > top - least) says = f(14.f), ls = vhnote::lines(say(call_.text), w - 34.f, says, 14);
        const float tallText = ls.empty() ? 0.f : static_cast<float>(ls.size()) * says * 1.3f + 26.f;
        const float room = top - tallText - 14.f - 32.f, names = f(25.f) * 1.3f + f(16.f) * 1.4f, r = std::clamp((room - names - 22.f) / 2, 18.f, style_.large ? 58.f : 44.f);
        const float cy = 32.f + std::max(0.f, (room - names - 2 * r - 14.f) * 0.45f) + r;
        disc(c, kUnits / 2, cy, r, ink(vhslate::kTint, 1.f));
        icon(c, icon_, kUnits / 2, cy, r * 0.42f, ink(vhslate::kMint, 1.f));
        const float nameY = cy + r + 12.f + f(25.f) * 0.6f;
        text(c, say(call_.name), kUnits / 2, nameY, f(25.f), ink(vhslate::kText, 1.f), 1, w - 10.f);
        char time[16];
        std::snprintf(time, sizeof time, "%d:%02d", static_cast<int>(line_) / 60, static_cast<int>(line_) % 60);
        text(c, mine_ ? std::string(time) : say("is calling you"), kUnits / 2, nameY + f(25.f) * 0.65f + f(16.f) * 0.7f, f(16.f), ink(vhslate::kMint, 1.f), 1, w);
        if (!ls.empty()) {
            const Box b{x, top - tallText - 4.f, w, tallText};
            box(c, b, 13.f, ink(vhslate::kSurface, 1.f));
            words(c, ls, b.x + 17.f, b.y + 13.f, says, says * 1.3f, ink(vhslate::kText, 1.f));
        }
        for (int i = 0; i <= n; ++i) {
            const bool on = mark_ == i;
            if (i == n) {
                const Box b{x, off, w, bar};
                if (on) box(c, {b.x - 4.5f, b.y - 4.5f, b.w + 9.f, b.h + 9.f}, 16.5f, ink(vhslate::kMint, 1.f)), box(c, {b.x - 2.f, b.y - 2.f, b.w + 4.f, b.h + 4.f}, 14.f, ink(vhslate::kBg, 1.f));
                box(c, b, 12.f, ink(vhslate::kRed, 1.f));
                text(c, say(plain_ ? call_.no : std::string("Hang up")), kUnits / 2, off + bar / 2, size, ink(0x3A1512, 1.f), 1, w - 20.f);
                hits_.push_back({px(b), H_CALL, i});
                break;
            }
            const vhnote::Option& o = call_.options[static_cast<size_t>(i)];
            const float high = highs[static_cast<size_t>(i)], y = top + gap;
            const bool shut = !o.why.empty();
            const Box b{x, y, w, high};
            framed(c, b, 12.f, ink(on ? vhslate::kMint : vhslate::kRaised, 1.f), ink(on ? vhslate::kTint : vhslate::kRaised, 1.f));
            const float key = 26.f, mid = y + high / 2;
            framed(c, {x + 11.f, mid - key / 2, key, key}, 7.f, ink(vhslate::kLineHot, 1.f), ink(vhslate::kBg, 1.f));
            text(c, std::to_string(i + 1), x + 11.f + key / 2, mid, f(13.f), ink(vhslate::kText, 1.f), 1);
            const auto& a = answers[static_cast<size_t>(i)];
            words(c, a, x + 48.f, mid - static_cast<float>(a.size()) * next / 2, size, next, ink(shut ? vhslate::kText3 : o.danger ? vhslate::kRed : vhslate::kText, 1.f));
            if (!o.right.empty()) text(c, say(o.right), x + w - 14.f, mid, f(15.f), ink(vhslate::kText2, 1.f), 2);
            hits_.push_back({px(b), H_CALL, i});
            top = y + high;
        }
        if (flash_ > 0.f) return drawWhy(c);
        footer(c, say("Up and down choose") + "   \xC2\xB7   " + say(plain_ ? "Esc declines" : "Esc hangs up"));
    }
    void drawWriting(const Canvas& c) {
        head(c, say(write_.title));
        const float x = kPad, w = kUnits - 2 * kPad, size = f(16.f);
        float y = words(c, vhnote::lines(say(write_.text), w, size, 4), x, viewTop(), size, size * 1.28f, ink(vhslate::kText2, 1.f)) + 8.f;
        const Box b{x - 4.f, y, w + 8.f, u(48.f)};
        framed(c, b, 12.f, ink(vhslate::kMint, 1.f), ink(vhslate::kBar, 1.f));
        const std::string count = std::to_string(letters(write_.typed)) + " / " + std::to_string(write_.most);
        const float cw = wide(count, f(14.f)), room = b.w - 44.f - cw, mid = b.y + b.h / 2, big = f(19.f);
        std::string shown = write_.typed;
        while (!shown.empty() && wide(shown, big) > room) {  // its end is what you write at
            shown.erase(0, 1);
            while (!shown.empty() && (shown[0] & 0xC0) == 0x80) shown.erase(0, 1);
        }
        text(c, shown, b.x + 14.f, mid, big, ink(vhslate::kText, 1.f));
        if (style_.still || std::fmod(age_, 1.f) < 0.6f) box(c, {b.x + 15.f + wide(shown, big), mid - big * 0.6f, 2.f, big * 1.2f}, 0.f, ink(vhslate::kMint, 1.f));
        text(c, count, b.x + b.w - 12.f, mid, f(14.f), ink(vhslate::kText2, 1.f), 2);
        y = b.y + b.h + 8.f;
        const std::string under = write_.hint.empty() ? say("Just write on the keyboard. The mouse and the arrows can use the keys below.") : say(write_.hint);
        buttons_ = words(c, vhnote::lines(under, w, f(14.f), 3), x, y, f(14.f), f(14.f) * 1.28f, ink(vhslate::kText2, 1.f)) + 10.f;
        const auto keys = glassKeys(buttons_);
        float top = tall();
        for (const GlassKey& k : keys) if (k.does >= KEY_DROP) top = std::min(top, k.at.y);
        box(c, {0.f, top - 7.f, kUnits, tall() - foot() - top + 10.f}, 0.f, ink(vhslate::kBar, 1.f));
        for (size_t i = 0; i < keys.size(); ++i) {
            const GlassKey& k = keys[i];
            const bool on = mark_ == static_cast<int>(i), done = k.does == KEY_DONE;
            const Box& at = k.at;
            const float cx = at.x + at.w / 2, cy = at.y + at.h / 2;
            if (on) box(c, {at.x - 2.f, at.y - 2.f, at.w + 4.f, at.h + 4.f}, k.does <= KEY_DONE ? 14.f : 9.f, ink(done ? vhslate::kText : vhslate::kMint, 1.f));
            if (done) box(c, at, 12.f, ink(vhslate::kMint, 1.f));
            else if (k.does == KEY_CANCEL) framed(c, at, 12.f, ink(vhslate::kLineHot, 1.f), ink(vhslate::kRaised, 1.f));
            else box(c, at, 7.f, ink(on ? vhslate::kTint : vhslate::kRaised, 1.f));
            if (k.does <= KEY_DONE) text(c, say(k.letter), cx, cy, f(17.5f), ink(done ? vhslate::kInk : vhslate::kText, 1.f), 1, at.w - 12.f);
            else if (k.does == KEY_DROP) lines(c, cx, cy, 9.f, {{-1.f, 0.f, -0.35f, -0.75f}, {-0.35f, -0.75f, 1.1f, -0.75f}, {1.1f, -0.75f, 1.1f, 0.75f}, {1.1f, 0.75f, -0.35f, 0.75f}, {-0.35f, 0.75f, -1.f, 0.f}, {0.05f, -0.32f, 0.7f, 0.32f}, {0.05f, 0.32f, 0.7f, -0.32f}}, 1.7f, ink(vhslate::kText, 1.f));
            else if (k.letter == " ") line(c, cx - 26.f, cy + 3.f, cx + 26.f, cy + 3.f, 2.f, ink(vhslate::kText3, 1.f));
            else text(c, k.letter, cx, cy, f(16.5f), ink(vhslate::kText, 1.f), 1);
            hits_.push_back({px(at), H_KEY, static_cast<int>(i)});
        }
        footer(c, say("Enter keeps it") + "   \xC2\xB7   " + say("Esc cancels"));
    }
    void drawStrip(const Canvas& c) {
        const vhnote::Note& n = strips_.front();
        const bool bad = n.error || (!n.amount.empty() && n.kind == vhnote::ALARM), warn = !bad && n.kind == vhnote::ALARM;
        const uint32_t k = bad ? vhslate::kRed : warn ? vhslate::kAmber : vhslate::kMint;
        const float x = 6.f, w = kUnits - 12.f, size = f(16.5f), small = f(14.f), amount = n.amount.empty() ? 0.f : wide(n.amount, size) + 14.f, room = w - 60.f - amount;
        const std::string title = vhnote::say(n, n.title), body = vhnote::say(n, n.text);
        const auto first = title.empty() ? std::vector<std::string>{} : vhnote::lines(title, room, size, 2);
        const float under = title.empty() ? size : small;
        const auto rest = vhnote::lines(body, room, under, 6);
        const float words1 = static_cast<float>(first.size()) * size * 1.25f, all = words1 + static_cast<float>(rest.size()) * under * 1.28f;
        const float h = std::max(style_.large ? 112.f / 1.2f : 66.f, all + 24.f), in = style_.still ? 1.f : std::min(1.f, n.age / 0.16f);
        const float y = style_.large ? 37.f : 33.f;
        const Box b{x, y - (1.f - in) * 12.f, w, h};
        const float a = 0.35f + 0.65f * in;
        box(c, {b.x + 2.f, b.y + 5.f, b.w - 4.f, b.h}, 16.f, ink(0x0B0F12, 0.45f * a));
        framed(c, b, 16.f, ink(vhslate::kLineHot, a), ink(vhslate::kTint, a));
        const float cx = b.x + 27.f, cy = b.y + b.h / 2;
        if (bad || warn) line(c, cx, cy - 9.f, cx, cy + 3.f, 2.8f, ink(k, a)), disc(c, cx, cy + 9.f, 1.9f, ink(k, a));
        else if (n.kind == vhnote::INFO) disc(c, cx, cy - 8.f, 2.f, ink(k, a)), line(c, cx, cy - 2.f, cx, cy + 9.f, 2.8f, ink(k, a));
        else lines(c, cx, cy, 10.f, {{-0.9f, 0.05f, -0.25f, 0.7f}, {-0.25f, 0.7f, 0.9f, -0.65f}}, 2.6f, ink(k, a));
        float ty = b.y + (h - all) / 2;
        ty = words(c, first, b.x + 52.f, ty, size, size * 1.25f, ink(vhslate::kText, a));
        words(c, rest, b.x + 52.f, ty, under, under * 1.28f, ink(title.empty() ? vhslate::kText : vhslate::kText2, a));
        if (!n.amount.empty()) text(c, n.amount, b.x + b.w - 14.f, cy, size, ink(n.amount.find('-') != std::string::npos || bad ? vhslate::kRed : vhslate::kMint, a), 2);
        hits_.insert(hits_.begin(), {px(b), H_STRIP, 0});
    }

    Picture picture_;
    mutable std::vector<LiveHouse> live_;  // the apps with tabs that are there now
    mutable bool sorted_ = false;          // LIVE is of the apps as they are
    std::set<std::string> known_;          // the pages of the browser and the documents
    const House* in_ = nullptr;
    const Tab* on_ = nullptr;
    Around around_;
    vhpanel::Skin skin_ = vhpanel::panelSkin(true, [](uint32_t c) { return c; });
    std::string askApp_;
    bool askRoot_ = false;
    int turns_ = 0, looks_ = 0;            // TURNS: another page, another app or none since then
    float sinceKnown_ = 0.f, sinceTile_ = 1.f;
    std::vector<App> apps_;
    std::vector<Place> paths_;
    std::vector<Hit> hits_;
    std::vector<vhnote::Note> strips_;  // the first one shows
    mutable std::vector<std::pair<float, float>> heights_;  // where an item begins, and how high it is
    Style style_;
    Page page_;
    Box glass_;
    Writing write_;
    vhnote::Ask call_;
    std::string lastCall_;  // who was on the line a moment ago: the next question goes on with it
    bool writing_ = false, plain_ = false, mine_ = false, pointed_ = false;  // POINTED: the pointer set the mark, not the arrows
    int icon_ = I_CALL, mark_ = -1, lastId_ = kFirstId;  // MARK: of a call or while writing, -1 none
    float line_ = 0.f, idle_ = 0.f, sinceCall_ = 9.f, buttons_ = 0.f;
    std::string app_, ask_, askOpen_, why_;
    std::pair<std::string, std::string> wanted_;
    bool open_ = false, askYes_ = false, askDanger_ = false;
    int tile_ = 0, askAct_ = -1;
    float z_ = 1.f, age_ = 0.f, sinceFill_ = 0.f, flash_ = 0.f, lastX_ = -1.f, lastY_ = -1.f;
};

// The phone's own edge around our picture, and the small line above the phone that says which key opens the apps (px).
inline void rim(const Canvas& c, const Box& b, bool large = false, float solid = 1.f) {  // SOLID: under glass that lets the game through
    const float e = large ? b.w * kLargeEdge / kLargeWide : b.w * 0.022f;
    vhlaunchui::box(c, (b.x - e) / kW, (b.y - e) / kH, (b.w + 2 * e) / kW, (b.h + 2 * e) / kH, (large ? b.w * 44.f / kLargeWide : b.w * 0.082f) / kH, ink(0x0A0C0E, solid));
}
inline Box hint(const Canvas& c, float end, float yMid, const std::string& key, const std::string& text, int news, bool left = false) {  // END: its right end, with LEFT its left one
    const vhnote::Notes::Pill look{key, text, "", 1.f, 1.f, news};  // the one look of every hint (2026-12-26)
    Box b = vhnote::Notes::pillSize(look);
    b.x = std::clamp(left ? end : end - b.w, 8.f, std::max(8.f, kW - 8.f - b.w)), b.y = yMid - b.h / 2;
    vhnote::Notes::pill(c, look, b);
    return b;
}

// Where the glass is on the screen, from its four corners there (px, any order). It lies flat enough in the game's phone view
// to be taken as upright; when it does not (turned, cut off, too small to read) the answer is not ok and the caller takes
// a place of its own.
inline Box glassBox(const float (&x)[4], const float (&y)[4]) {
    float l = x[0], r = x[0], t = y[0], b = y[0], cx = 0.f, cy = 0.f;
    for (int i = 0; i < 4; ++i) l = std::min(l, x[i]), r = std::max(r, x[i]), t = std::min(t, y[i]), b = std::max(b, y[i]), cx += x[i] / 4, cy += y[i] / 4;
    const float w = r - l, h = b - t;
    if (w < 170.f || h < 260.f || l < 0.f || t < 0.f || r > kW || b > kH || h / w < 1.35f || h / w > 2.5f) return {};
    float inner = 1e9f;  // every corner has to be near a corner of the box, or it is turned
    for (int i = 0; i < 4; ++i) inner = std::min(inner, std::min(std::fabs(x[i] - cx) / (w / 2), std::fabs(y[i] - cy) / (h / 2)));
    if (inner < 0.80f) return {};
    return {l, t, w, h};
}

// Where our apps are drawn, and where the line that names their key stands (its right end or its left end, and its middle).
//   over    the handset is held upright: exactly over it, larger as chosen
//   beside  it is held at a slant, close to the eyes (seen in the game on 2026-12-22): a straight picture over a slanted phone
//           looks wrong and hides what the game says, so ours stands at its right, on the same height
//   usual   nobody knows where the handset is: its place in the corner at 16:9, as measured in the game
struct Spot {
    enum How { OVER, BESIDE, USUAL };
    int how = USUAL;
    Box glass, hand;            // ours; the handset (when it is known)
    float hintX = 0.f, hintY = 0.f;
    bool hintLeft = false;      // hintX is the left end of the line, else the right one
};
// The slanted handset of 2026-12-22 on the screen: game state 9, a chat close to the eyes, measured in the pictures of that test.
inline Box closeUp() { return {667.f, 156.f, 515.f, 810.f}; }
// INSTEAD: ours is open and the game's handset is out of sight (2026-12-22, reported: two phones side by side): ours stands
// upright where the handset was, as high as it was, so it is one phone that changes its face.
// LARGE: the larger phone of 2026-12-26: always the same size, in the middle of the hand, and as low as it.
inline Spot spotOf(bool seen, const float (&x)[4], const float (&y)[4], bool slanted, int size, bool instead = false, bool large = false) {
    static const float kGrow[3] = {1.f, 1.3f, 1.6f};
    const float grow = kGrow[std::clamp(size, 0, 2)];
    Spot s;
    Box at{0.775f * kW, 0.445f * kH, 0.175f * kW, 0.485f * kH};
    if (seen) {
        const Box up = glassBox(x, y);
        float l = x[0], r = x[0], t = y[0], b = y[0];
        for (int i = 1; i < 4; ++i) l = std::min(l, x[i]), r = std::max(r, x[i]), t = std::min(t, y[i]), b = std::max(b, y[i]);
        const bool close = b - t > 0.35f * kH && b - t < 1.6f * kH && r - l > 0.08f * kW && r - l < 0.6f * kW && r > 0.f && l < kW && b > 0.f && t < kH;
        if (up.ok()) s.how = Spot::OVER, s.hand = at = up;
        else if (close) s.how = Spot::BESIDE, s.hand = {l, t, r - l, b - t};
    }
    if (s.how == Spot::USUAL && slanted) s.how = Spot::BESIDE, s.hand = closeUp();
    if (instead && large) {
        const Box from = s.hand.ok() ? s.hand : at;
        const float side = 20.f + kLargeEdge, low = std::min(from.y + from.h, 0.93f * kH);
        s.glass = {std::clamp(from.x + from.w / 2 - kLargeWide / 2, side, kW - side - kLargeWide), std::clamp(low - kLargeHigh, side, kH - side - kLargeHigh), kLargeWide, kLargeHigh};
        s.hintX = s.glass.x + s.glass.w, s.hintY = 26.f;
        return s;
    }
    if (instead && s.how == Spot::BESIDE) {
        const float high = std::clamp(s.hand.h * (size ? size == 1 ? 1.08f : 1.16f : 1.f), 0.55f * kH, kH - 60.f), across = high * 0.5625f;
        s.glass = {std::clamp(s.hand.x + s.hand.w / 2 - across / 2, 20.f, kW - 20.f - across), std::clamp(s.hand.y + s.hand.h / 2 - high / 2, 30.f, kH - 30.f - high), across, high};
        s.hintX = s.glass.x + s.glass.w, s.hintY = 26.f;
        return s;
    }
    const float h = std::min((s.how == Spot::BESIDE ? 0.485f * kH : at.h) * grow, kH - 40.f), w = std::min((s.how == Spot::BESIDE ? 0.175f * kW : at.w) * grow, h * 0.72f);
    if (s.how == Spot::BESIDE) {  // the thumb lies at the right of the phone, so there is some room between; at its left when the right side is too narrow
        const float gap = 0.17f * s.hand.w, right = s.hand.x + s.hand.w + gap, left = s.hand.x - gap - w;
        s.glass = {right + w > kW - 20.f && left >= 20.f ? left : right, s.hand.y + s.hand.h / 2 - h / 2, w, h};
    } else s.glass = {at.x + at.w / 2 - w / 2, at.y + at.h - h, w, h};
    s.glass.x = std::clamp(s.glass.x, 20.f, kW - 20.f - w), s.glass.y = std::clamp(s.glass.y, 20.f, kH - 20.f - h);
    s.hintLeft = s.how == Spot::BESIDE;
    if (s.hintLeft) s.hintX = s.glass.x, s.hintY = s.glass.y + 20.f;            // where the apps are going to open
    else s.hintX = at.x + at.w, s.hintY = std::max(26.f, at.y - 34.f);          // above the phone
    return s;
}

// "Bank: the investigation is over" on a strip: who says it stands above, and the rest begins with a capital.
inline void whoAbove(vhnote::Note& n) {
    const size_t at = n.title.empty() ? n.text.find(": ") : std::string::npos;
    if (at == std::string::npos || at < 2 || at > 26 || n.text.find('"') <= at || at + 2 >= n.text.size()) return;
    n.title = n.text.substr(0, at), n.text.erase(0, at + 2);
    const size_t first = n.text.rfind("\xC2\xBF", 0) == 0 ? 2 : 0;  // after the Spanish question mark
    if (first < n.text.size() && n.text[first] >= 'a' && n.text[first] <= 'z') n.text[first] = static_cast<char>(n.text[first] - 'a' + 'A');
}

// Questions of the mods that came while you were reading ours (2026-12-26): they wait until it is away, one after the other, and their time
// begins when they are shown. What is urgent does not come here.
class Held {
public:
    static constexpr size_t kMost = 6;
    static constexpr float kStale = 180.f;  // seconds: after that nobody waits for an answer any more
    // OPENS shows it and says under which number it stands now, 0: it was not possible. LOST: nobody will answer it.
    bool add(int id, std::function<int()> opens, std::function<void()> lost) {
        if (list_.size() >= kMost) return false;
        list_.push_back({id, 0.f, std::move(opens), std::move(lost)});
        return true;
    }
    size_t size() const { return list_.size(); }
    // The mod takes it back. True: it had not been shown yet. SHOWN: its number on the screen, else 0.
    bool close(int id, int* shown) {
        *shown = 0;
        const auto it = std::find_if(list_.begin(), list_.end(), [id](const One& o) { return o.id == id; });
        if (it != list_.end()) return list_.erase(it), true;
        for (const auto& [ours, there] : given_) if (ours == id) *shown = there;
        return false;
    }
    // FREE: the phone is away and nothing else asks.
    void tick(float dt, bool free) {
        for (size_t i = 0; i < list_.size();) {
            if ((list_[i].waited += dt) < kStale) { ++i; continue; }
            const auto lost = std::move(list_[i].lost);
            list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(i));
            if (lost) lost();
        }
        free_ = free ? free_ + dt : 0.f;
        if (list_.empty() || free_ < 0.4f) return;
        const One one = std::move(list_.front());
        list_.erase(list_.begin()), free_ = 0.f;
        const int there = one.opens ? one.opens() : 0;
        if (!there) { if (one.lost) one.lost(); return; }
        if (given_.size() >= 32) given_.erase(given_.begin());
        given_.emplace_back(one.id, there);
    }
  private:
    struct One { int id; float waited; std::function<int()> opens; std::function<void()> lost; };
    std::vector<One> list_;
    std::vector<std::pair<int, int>> given_;  // our number, the one on the screen
    float free_ = 0.f;
};

// Is the phone out? In the film of 2026-12-27 the game took its word back 41 ms after our key had brought the phone, for 50 s, while the
// phone stayed on the screen, and ours was shut. In that first moment what the game draws counts as well, until it draws it no more.
struct StillOut {
    bool held = false;
    bool asks(bool said, bool justCame) const { return !said && (held || justCame); }  // only then is the picture asked
    bool of(bool said, bool justCame, bool drawn) { return held = asks(said, justCame) && drawn, said || held; }
};
// Ours straight from the pocket (menu/phone_take.inc): what is pressed when, and how long the game's handset stays out of sight.
struct Fetch {
    enum At { POCKET, COMING, OURS, GOING };
    enum Do { NOTHING, PHONE_DOWN, BACK_DOWN, KEY_UP, OPEN, FAILED, DONE };
    At at = POCKET;
    uint64_t since = 0, pressed = 0;
    int presses = 0;
    bool down = false;
    bool hides() const { return at != POCKET; }
    // The game's phone goes through states of its own while it comes and goes; later a change is a call, and that goes first.
    bool settles(uint64_t now) const { return at == COMING || at == GOING || (at == OURS && now - since < 400); }
    void ask(uint64_t now) {
        if (at != COMING) at = COMING, since = now, presses = 0;  // still out, on its way back: it opens at once, nothing is pressed
    }
    void let() { at = POCKET; }  // the game's phone is the game's again
    Do tick(uint64_t now, bool out, bool open, bool may) {
        if (down) {  // a key is never left held, whatever else happens
            if (now - pressed < 120) return NOTHING;
            return down = false, KEY_UP;
        }
        switch (at) {
            case POCKET: return NOTHING;
            case COMING:
                if (out) return at = OURS, since = now, OPEN;
                if (now - since > 3000) return at = POCKET, FAILED;
                if (may && presses < 2 && (!presses || now - pressed > 1300)) return hit(now), PHONE_DOWN;
                return NOTHING;
            case OURS:
                if (!out) return at = POCKET, DONE;
                if (!open) at = GOING, since = now, presses = 0;
                return NOTHING;
            case GOING:
                if (!out) return at = POCKET, DONE;
                if (!may) return since = now, NOTHING;  // the menu or a question is open: later
                if (presses >= 4 && now - pressed > 1200) return at = POCKET, FAILED;
                if (presses < 4 && (!presses || now - pressed > 700)) return hit(now), BACK_DOWN;
                return NOTHING;
        }
        return NOTHING;
    }
  private:
    void hit(uint64_t now) { ++presses, pressed = now, down = true; }
};
}  // namespace vhphone
