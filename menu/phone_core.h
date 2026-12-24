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
#include "notes_core.h"

#include <array>
#include <map>

namespace vhphone {
using vhlaunchui::Canvas;
using vhnote::Box;
using vhnote::ink;
using vhnote::kH;
using vhnote::kW;
using vhnote::say;

constexpr float kUnits = 400.f, kAspect = 1206.f / 690.f;  // the glass of the game's phone, as measured in the game
constexpr float kGuard = 0.25f, kRefresh = 1.f, kPad = 18.f, kTop = 34.f, kTitle = 54.f, kFoot = 30.f;

enum Icon { I_DOT, I_BANK, I_CHART, I_MAIL, I_CARD, I_CALL, I_GLOBE, I_TAX, I_CAR, I_HEART, I_BAG, I_HOME, I_SHIELD, I_NOTE, I_GEAR, kIcons };
inline int iconOf(const std::string& s) {
    static const char* const kNames[kIcons] = {"dot", "bank", "chart", "mail", "card", "call", "globe", "tax", "car", "heart", "bag", "home", "shield", "note", "gear"};
    for (int i = 0; i < kIcons; ++i) if (s == kNames[i]) return i;
    return I_DOT;
}

struct Item {
    enum Kind { ROW, HEAD, SECTION, TEXT, BUTTON, STEP, BAR, CHART, CARD };
    int kind = ROW, tone = vhnote::T_PLAIN;
    std::string text, sub, right, why;  // why: it is off, and this is the reason
    std::string open;                   // the page it leads to
    std::string confirm;                // asked before it is done
    bool danger = false;
    int act = -1;                       // the app's own number for what it does
    float value = 0.f;                  // BAR: 0 to 1
    std::vector<float> points;          // CHART
    std::vector<std::pair<std::string, std::string>> fields;  // CARD
    bool focus() const { return act >= 0 || !open.empty(); }
};
struct Page {
    std::string title;
    std::vector<Item> items;
};
struct App {
    std::string key, name;
    int icon = I_DOT, badge = 0;
    uint32_t colour = vhslate::kMintDim;  // 0xRRGGBB
    std::function<bool(const std::string& path, Page& out)> fill;  // false: it has nothing to show now
    std::function<void(int act, int dir)> press;                   // dir: -1 or 1 for a STEP, else 0
};

enum Key { K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_BACK };
struct Input {
    std::vector<int> keys;
    float mx = -1.f, my = -1.f;  // px
    bool click = false;
    int wheel = 0;               // notches, up is positive
};

class Phone {
public:
    // ---- the apps -------------------------------------------------------------------------------------------------
    static constexpr size_t kMost = 48;  // apps of all mods together
    bool add(App a) {
        if (a.key.empty() || !a.fill) return false;
        for (App& o : apps_) if (o.key == a.key) return o = std::move(a), true;
        if (apps_.size() >= kMost) return false;  // the phone is full
        apps_.push_back(std::move(a));
        return true;
    }
    void remove(const std::string& key) {
        if (app_ == key) home();
        apps_.erase(std::remove_if(apps_.begin(), apps_.end(), [&](const App& a) { return a.key == key; }), apps_.end());
        tile_ = std::clamp(tile_, 0, std::max(0, static_cast<int>(apps_.size()) - 1));
    }
    void badge(const std::string& key, int n) { for (App& a : apps_) if (a.key == key) a.badge = std::clamp(n, 0, 99); }
    int badges() const { int n = 0; for (const App& a : apps_) n += a.badge; return n; }
    const std::vector<App>& apps() const { return apps_; }

    // ---- open and shut --------------------------------------------------------------------------------------------
    bool isOpen() const { return open_; }
    void open() { open_ = true, wanted_ = {}, home(); }
    void shut() { open_ = false, wanted_ = {}, home(); }
    bool openApp(const std::string& key, const std::string& path = "") {
        for (size_t i = 0; i < apps_.size(); ++i)
            if (apps_[i].key == key) {
                app_ = key, tile_ = static_cast<int>(i), paths_ = {{"", 0, 0.f}};
                if (!path.empty()) paths_.push_back({path, 0, 0.f});
                turned();
                return true;
            }
        return false;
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

    // ---- one frame ------------------------------------------------------------------------------------------------
    void tick(float dt, const Input& in, const Box& glass) {
        if (!open_) return;
        age_ += dt, sinceFill_ += dt, flash_ = std::max(0.f, flash_ - dt);
        glass_ = glass;
        if (!wanted_.first.empty()) {
            const auto to = wanted_;
            wanted_ = {};
            openApp(to.first, to.second);
        }
        if (!app_.empty() && ask_.empty() && sinceFill_ >= kRefresh) refill();  // not under a question: its answer belongs to the row it was asked for
        if (age_ < kGuard) return;
        for (const int k : in.keys) {
            key(k);
            if (!open_ || age_ < kGuard) return;  // another page now: what is left was not meant for it
        }
        if (in.wheel && !app_.empty()) scrollBy(in.wheel > 0 ? -70.f : 70.f);
        const bool moved = in.mx != lastX_ || in.my != lastY_;
        lastX_ = in.mx, lastY_ = in.my;
        if (!moved && !in.click) return;
        for (const Hit& h : hits_)
            if (vhnote::holds(h.at, in.mx, in.my)) {
                if (h.what == H_ITEM && moved) setFocus(h.index);
                if (h.what == H_TILE && moved) tile_ = h.index;
                if (h.what == H_ASK && moved) askYes_ = h.index == 1;
                if (in.click) click(h);
                return;
            }
    }

    // ---- drawing --------------------------------------------------------------------------------------------------
    // GLASS in px. STATUS: the clock; CARRIER: what stands at the right of it.
    void draw(const Canvas& c, const Box& glass, const std::string& clock, const std::string& carrier) {
        glass_ = glass, z_ = glass.w / kUnits;
        hits_.clear();
        box(c, {0.f, 0.f, kUnits, tall()}, 26.f, ink(vhslate::kBg, 1.f));
        if (app_.empty()) box(c, {0.f, 0.f, kUnits, 170.f}, 26.f, ink(vhslate::kSurface, 1.f)), box(c, {0.f, 140.f, kUnits, 30.f}, 0.f, ink(vhslate::kBg, 1.f));
        text(c, clock, 26.f, 20.f, 15.f, ink(vhslate::kText, 1.f));
        text(c, carrier, kUnits - 26.f, 20.f, 14.f, ink(vhslate::kText2, 1.f), 2);
        if (app_.empty()) drawHome(c, clock);
        else drawApp(c);
        if (!ask_.empty()) drawAsk(c);
    }

private:
    struct Place { std::string path; int focus; float scroll; };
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
            if (y >= cut().top && y + size <= cut().bottom) cut().to->text(s, x, y, size, rgba, align);
        };
        return k;
    }
    enum What { H_TILE, H_ITEM, H_BACK, H_ASK };
    struct Hit { Box at; int what, index; };

    float tall() const { return glass_.w > 0.f ? glass_.h / glass_.w * kUnits : kUnits * kAspect; }
    void turned() { age_ = 0.f, ask_.clear(), why_.clear(), flash_ = 0.f, refill(true); }
    void home() { app_.clear(), paths_.clear(), page_ = {}, ask_.clear(), why_.clear(), flash_ = 0.f, age_ = 0.f; }
    App* current() { for (App& a : apps_) if (a.key == app_) return &a; return nullptr; }
    void refill(bool fresh = false) {  // FRESH: another page than before. A page opens at its top, also when the first choice is further down
        sinceFill_ = 0.f;
        const bool seen = !fresh && paths_.size() && inView(paths_.back().focus);
        App* a = current();
        if (!a || paths_.empty()) return home();
        Page p;
        const std::string key = app_, name = a->name;
        const auto fill = a->fill;  // copies: the app may take itself away meanwhile
        const bool good = fill(paths_.back().path, p);
        if (app_ != key || paths_.empty()) return;  // the app went while it was asked
        if (!good) {
            p = {};
            p.title = name;
            Item t;
            t.kind = Item::TEXT, t.text = "Nothing here right now";
            p.items.push_back(t);
        }
        if (p.items.size() > 80) p.items.resize(80);
        page_ = std::move(p);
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
            const int n = static_cast<int>(apps_.size());
            if (k == K_BACK) return shut();
            if (!n) return;
            if (k == K_ENTER) { openApp(apps_[static_cast<size_t>(tile_)].key); return; }
            const int to = tile_ + (k == K_LEFT ? -1 : k == K_RIGHT ? 1 : k == K_UP ? -kColumns : kColumns);
            if (to >= 0 && to < n) tile_ = to;
            else if (k == K_DOWN && tile_ / kColumns < (n - 1) / kColumns) tile_ = n - 1;
            return;
        }
        if (k == K_BACK) return back();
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
        if (i.kind == Item::STEP) {
            if (k == K_LEFT || k == K_RIGHT) press(i, k == K_LEFT ? -1 : 1);
            else if (k == K_ENTER) press(i, 1);
        } else if (k == K_ENTER || (k == K_RIGHT && !i.open.empty())) choose(i);
        else if (k == K_LEFT) back();
    }
    void click(const Hit& h) {
        if (h.what == H_ASK) return answer(h.index == 1);
        if (!ask_.empty()) return;
        if (h.what == H_TILE && h.index < static_cast<int>(apps_.size())) { openApp(apps_[static_cast<size_t>(h.index)].key); return; }
        if (h.what == H_BACK) return back();
        if (h.what != H_ITEM || h.index >= count()) return;
        setFocus(h.index);
        const Item& i = page_.items[static_cast<size_t>(h.index)];
        if (i.kind == Item::STEP) press(i, lastX_ < h.at.x + h.at.w / 2 ? -1 : 1);
        else choose(i);
    }
    void back() {
        if (paths_.size() > 1) paths_.pop_back(), turned();
        else home();
    }
    void choose(const Item& i) {
        if (!i.why.empty()) { why_ = i.why, flash_ = 2.5f; return; }
        if (!i.confirm.empty()) { ask_ = i.confirm, askDanger_ = i.danger, askYes_ = !i.danger, askAct_ = i.act, askOpen_ = i.open, age_ = 0.f; return; }
        go(i.act, i.open);
    }
    void go(int act, std::string open) {  // a copy: the page is made anew on the way
        if (act >= 0) if (App* a = current(); a && a->press) {
            const std::string key = app_;
            const auto press = a->press;
            press(act, 0);
            if (app_ != key || paths_.empty()) return;
        }
        if (open.empty()) { age_ = 0.f, refill(); return; }
        if (paths_.size() < 12) paths_.push_back({open, 0, 0.f});
        turned();
    }
    void press(const Item& i, int dir) {
        if (!i.why.empty()) { why_ = i.why, flash_ = 2.5f; return; }
        const std::string key = app_;
        const int act = i.act;
        if (App* a = current(); a && a->press && act >= 0) {
            const auto does = a->press;
            does(act, dir);
        }
        if (app_ == key && !paths_.empty()) refill();
    }
    void answer(bool yes) {
        const int act = askAct_;
        const std::string open = askOpen_;
        ask_.clear(), age_ = 0.f;
        if (yes) go(act, open);
    }

    // ---- places
    static constexpr int kColumns = 4;
    float viewTop() const { return kTop + kTitle; }
    float viewTall() const { return tall() - viewTop() - kFoot; }
    static float wide(const std::string& s, float px) { return vhnote::wide(s, px); }
    float height(const Item& i) const {
        const float w = kUnits - 2 * kPad;
        switch (i.kind) {
            case Item::HEAD: return i.sub.empty() ? 76.f : 98.f;
            case Item::SECTION: return 38.f;
            case Item::TEXT: return static_cast<float>(vhnote::lines(say(i.text), w, 16.5f, 14).size()) * 23.f + 12.f;
            case Item::BUTTON: return 54.f;
            case Item::STEP: return i.sub.empty() ? 52.f : 60.f;
            case Item::BAR: return 48.f;
            case Item::CHART: return 132.f;
            case Item::CARD: return 74.f + static_cast<float>((i.fields.size() + 1) / 2) * 44.f + 12.f;
            default: return i.sub.empty() ? 46.f : 60.f;
        }
    }
    float topOf(int n) const {
        float y = 0.f;
        for (int i = 0; i < n && i < count(); ++i) y += height(page_.items[static_cast<size_t>(i)]);
        return y;
    }
    void clampScroll() {
        float& s = paths_.back().scroll;
        s = std::clamp(s, 0.f, std::max(0.f, topOf(count()) - viewTall()));
    }
    bool inView(int n) const {
        if (paths_.empty() || n < 0 || n >= count()) return false;
        const float y = topOf(n) - paths_.back().scroll;
        return y >= -1.f && y + height(page_.items[static_cast<size_t>(n)]) <= viewTall() + 1.f;
    }
    bool reach(int n) const {  // in view after one more step
        const float y = topOf(n) - paths_.back().scroll;
        return y >= -90.f && y + height(page_.items[static_cast<size_t>(n)]) <= viewTall() + 90.f;
    }
    int nextSeen(int dir) const {  // the next choice that way; from a focus that is out of view, the next one from what is in view
        const int from = paths_.back().focus;
        if (from < 0 || from >= count()) return -1;
        if (inView(from)) { const int to = nextFocus(from, dir); return to == from ? -1 : to; }
        for (int i = dir > 0 ? 0 : count() - 1; i >= 0 && i < count(); i += dir) {
            if (!page_.items[static_cast<size_t>(i)].focus()) continue;
            const float y = topOf(i) - paths_.back().scroll;
            if (dir > 0 ? y >= -1.f : y + height(page_.items[static_cast<size_t>(i)]) <= viewTall() + 1.f) return i;
        }
        return -1;
    }
    void scrollBy(float d) { if (!paths_.empty()) paths_.back().scroll += d, clampScroll(); }
    void follow() {  // the focus stays in view; what stands above the first choice too
        Place& at = paths_.back();
        clampScroll();
        if (at.focus < 0 || at.focus >= count()) return;
        const float y = topOf(at.focus), h = height(page_.items[static_cast<size_t>(at.focus)]);
        if (y - at.scroll < 0.f) at.scroll = y;
        if (y + h - at.scroll > viewTall()) at.scroll = y + h - viewTall();
        if (nextFocus(at.focus, -1) < 0 && y + h <= viewTall()) at.scroll = 0.f;
        clampScroll();
    }

    // ---- drawing, in units
    Box px(const Box& b) const { return {glass_.x + b.x * z_, glass_.y + b.y * z_, b.w * z_, b.h * z_}; }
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
            default: disc(c, cx, cy, 0.4f * s, k); break;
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
        text(c, clock, kUnits / 2, 88.f, 54.f, ink(vhslate::kText, 1.f), 1);
        const float cell = (kUnits - 2 * 14.f) / kColumns, side = 62.f, first = 196.f, row = 112.f;
        const int n = static_cast<int>(apps_.size()), rows = std::max(1, static_cast<int>((tall() - first - kFoot) / row));
        const int from = std::max(0, tile_ / kColumns - rows + 1) * kColumns;
        if (!n) text(c, say("No apps yet: switch on a mod that brings some"), kUnits / 2, first + 40.f, 15.f, ink(vhslate::kText2, 1.f), 1, kUnits - 2 * kPad);
        for (int i = from; i < n && i < from + rows * kColumns; ++i) {
            const App& a = apps_[static_cast<size_t>(i)];
            const float x = 14.f + cell * static_cast<float>(i % kColumns), y = first + row * static_cast<float>((i - from) / kColumns), bx = x + (cell - side) / 2;
            const bool on = i == tile_;
            if (on) box(c, {bx - 5.f, y - 5.f, side + 10.f, side + 10.f}, 21.f, ink(vhslate::kMint, 1.f)), box(c, {bx - 2.5f, y - 2.5f, side + 5.f, side + 5.f}, 18.5f, ink(vhslate::kBg, 1.f));
            box(c, {bx, y, side, side}, 16.f, ink(a.colour, 1.f));
            icon(c, a.icon, bx + side / 2, y + side / 2, 17.f, ink(0xFFFFFF, 0.96f));
            text(c, say(a.name), x + cell / 2, y + side + 18.f, 14.f, ink(on ? vhslate::kText : vhslate::kText2, 1.f), 1, cell - 4.f);
            if (a.badge) badge(c, bx + side - 4.f, y + 4.f, a.badge);
            hits_.push_back({px({x, y - 5.f, cell, row - 8.f}), H_TILE, i});
        }
        text(c, say("Enter opens") + "   \xC2\xB7   " + say("Backspace closes"), kUnits / 2, tall() - 16.f, 13.5f, ink(vhslate::kText3, 1.f), 1, kUnits - 20.f);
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
        text(c, say(page_.title), 50.f, kTop + kTitle / 2, 23.f, ink(vhslate::kText, 1.f), 0, kUnits - 70.f);
        float y = top - scroll;
        for (int i = 0; i < count(); ++i) {
            const Item& it = page_.items[static_cast<size_t>(i)];
            const float h = height(it);
            if (y >= top - 1.f && y + h <= top + tallView + 1.f) drawItem(c, it, i, y, h);
            else if (y < top + tallView && y + h > top) drawItem(cutting(c, (glass_.y + top * z_) / kH, (glass_.y + (top + tallView) * z_) / kH), it, i, y, h);
            y += h;
        }
        const float all = topOf(count());
        if (all > tallView + 1.f) {
            const float part = tallView / all, at = scroll / all;
            box(c, {kUnits - 7.f, top + at * tallView, 3.f, std::max(24.f, part * tallView)}, 1.5f, ink(vhslate::kLineHot, 1.f));
        }
        if (flash_ > 0.f) {
            box(c, {10.f, tall() - 58.f, kUnits - 20.f, 46.f}, 10.f, ink(vhslate::kRaised, 1.f));
            text(c, say(why_), kUnits / 2, tall() - 35.f, 15.f, ink(vhslate::kAmber, 1.f), 1, kUnits - 44.f);
        } else if (ask_.empty()) {  // under a question its own two buttons say what the keys do
            const int f = paths_.back().focus;
            const bool any = f >= 0 && f < count(), step = any && page_.items[static_cast<size_t>(f)].kind == Item::STEP;
            text(c, (any ? (step ? say("Left and right change it") : say("Enter chooses")) + "   \xC2\xB7   " : std::string()) + say("Backspace goes back"), kUnits / 2, tall() - 16.f, 13.5f,
                 ink(vhslate::kText3, 1.f), 1, kUnits - 20.f);
        }
    }
    void drawItem(const Canvas& c, const Item& i, int index, float y, float h) {
        const float x = kPad, w = kUnits - 2 * kPad, mid = y + h / 2;
        const bool on = paths_.back().focus == index && i.focus(), off = !i.why.empty();
        const uint32_t main = off ? vhslate::kText3 : i.danger ? vhslate::kRed : i.tone == vhnote::T_QUIET ? vhslate::kText2 : vhslate::kText;
        if (i.focus()) {
            const float a = std::max(y, viewTop()), b = std::min(y + h, viewTop() + viewTall());
            hits_.push_back({px({x - 8.f, a, w + 16.f, b - a}), H_ITEM, index});
        }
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
            case Item::BUTTON:
                if (on) box(c, {x - 4.f, y + 2.f, w + 8.f, h - 4.f}, 14.f, ink(vhslate::kMint, 1.f)), box(c, {x - 2.f, y + 4.f, w + 4.f, h - 8.f}, 12.f, ink(vhslate::kBg, 1.f));
                if (off || i.danger) framed(c, {x, y + 6.f, w, h - 12.f}, 10.f, ink(off ? vhslate::kLine : vhslate::kRed, 1.f), ink(vhslate::kSurface, 1.f));
                else box(c, {x, y + 6.f, w, h - 12.f}, 10.f, ink(vhslate::kMint, 1.f));
                text(c, say(i.text), x + w / 2, mid, 18.f, ink(off ? vhslate::kText3 : i.danger ? vhslate::kRed : vhslate::kInk, 1.f), 1, w - 20.f);
                return;
            default: break;
        }
        // ROW and STEP
        framed(c, {x - 6.f, y + 2.f, w + 12.f, h - 4.f}, 10.f, ink(on ? vhslate::kMint : vhslate::kSurface, 1.f), ink(on ? vhslate::kTint : vhslate::kSurface, 1.f));
        const std::string value = say(i.right);
        const float arrow = i.kind == Item::STEP ? 0.f : i.open.empty() ? 0.f : 18.f, vw = value.empty() ? 0.f : std::min(wide(value, 16.5f), w * 0.55f);
        const float room = w - 12.f - arrow - (i.kind == Item::STEP ? std::max(vw, 70.f) + 56.f : vw + 14.f), line1 = i.sub.empty() ? mid : y + 21.f;
        text(c, say(i.text), x + 6.f, line1, 17.5f, ink(main, 1.f), 0, room);
        if (!i.sub.empty()) text(c, say(i.sub), x + 6.f, y + 42.f, 14.f, ink(vhslate::kText2, 1.f), 0, i.kind == Item::STEP ? room : w - 14.f - arrow);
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
        text(c, say(i.text), x + 6.f, y + 19.f, 14.5f, ink(vhslate::kText2, 1.f), 0, w * 0.6f);
        text(c, say(i.right), x + w - 6.f, y + 19.f, 15.f, ink(vhnote::toneOf(i.tone), 1.f), 2);
        const size_t n = i.points.size();
        if (n < 2) return;
        const auto [lo, hi] = std::minmax_element(i.points.begin(), i.points.end());
        const float low = *lo, span = std::max(1e-4f, *hi - *lo), left = x + 4.f, wide = w - 8.f, base = y + h - 20.f, up = h - 62.f;
        for (int g = 0; g < 3; ++g) line(c, left, base - up * static_cast<float>(g) / 2, left + wide, base - up * static_cast<float>(g) / 2, 1.f, ink(vhslate::kLine, 1.f));
        const auto at = [&](size_t k) { return std::pair<float, float>{left + wide * static_cast<float>(k) / static_cast<float>(n - 1), base - up * (i.points[k] - low) / span}; };
        for (size_t k = 1; k < n; ++k) {
            const auto a = at(k - 1), b = at(k);
            line(c, a.first, a.second, b.first, b.second, 2.6f, ink(i.tone == vhnote::T_PLAIN ? vhslate::kMint : vhnote::toneOf(i.tone), 1.f));
        }
        const auto end = at(n - 1);
        disc(c, end.first, end.second, 4.5f, ink(vhslate::kText, 1.f));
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
        text(c, say(i.sub), b.x + 12.f, b.y + 54.f, 18.5f, ink(vhslate::kText, 1.f), 0, w - 24.f);
        const float cw = (w - 24.f) / 2;
        for (size_t f = 0; f < i.fields.size() && f < 8; ++f) {
            const float fx = b.x + 12.f + cw * static_cast<float>(f % 2), fy = b.y + 80.f + 44.f * static_cast<float>(f / 2);
            text(c, say(i.fields[f].first), fx, fy, 12.5f, ink(vhslate::kText3, 1.f), 0, cw - 8.f);
            text(c, say(i.fields[f].second), fx, fy + 18.f, 15.5f, ink(vhslate::kText, 1.f), 0, cw - 8.f);
        }
    }
    void drawAsk(const Canvas& c) {
        hits_.clear();
        box(c, {0.f, 0.f, kUnits, tall()}, 26.f, ink(0x0B0F12, 0.62f));
        const auto ls = vhnote::lines(say(ask_), kUnits - 72.f, 18.f, 6);
        const float h = 110.f + static_cast<float>(ls.size()) * 25.f, y = tall() - h - 14.f;
        framed(c, {12.f, y, kUnits - 24.f, h}, 18.f, ink(askDanger_ ? vhslate::kRed : vhslate::kLine, 1.f), ink(vhslate::kSurface, 1.f));
        float ty = y + 32.f;
        for (const auto& l : ls) text(c, l, 36.f, ty, 18.f, ink(vhslate::kText, 1.f)), ty += 25.f;
        const float bw = (kUnits - 24.f - 36.f) / 2, by = y + h - 64.f;
        for (int k = 0; k < 2; ++k) {
            const Box b{24.f + static_cast<float>(k) * (bw + 12.f), by, bw, 46.f};
            const bool on = askYes_ == (k == 1);
            if (on) box(c, {b.x - 4.f, b.y - 4.f, b.w + 8.f, b.h + 8.f}, 13.f, ink(vhslate::kMint, 1.f)), box(c, {b.x - 2.f, b.y - 2.f, b.w + 4.f, b.h + 4.f}, 11.f, ink(vhslate::kSurface, 1.f));
            if (k) box(c, b, 10.f, ink(askDanger_ ? vhslate::kRed : vhslate::kMint, 1.f));
            else framed(c, b, 10.f, ink(vhslate::kLineHot, 1.f), ink(vhslate::kRaised, 1.f));
            text(c, say(k ? "Confirm" : "Cancel"), b.x + b.w / 2, b.y + b.h / 2, 18.f, ink(k ? vhslate::kInk : vhslate::kText, 1.f), 1, b.w - 12.f);
            hits_.push_back({px(b), H_ASK, k});
        }
    }

    std::vector<App> apps_;
    std::vector<Place> paths_;
    std::vector<Hit> hits_;
    Page page_;
    Box glass_;
    std::string app_, ask_, askOpen_, why_;
    std::pair<std::string, std::string> wanted_;
    bool open_ = false, askYes_ = false, askDanger_ = false;
    int tile_ = 0, askAct_ = -1;
    float z_ = 1.f, age_ = 0.f, sinceFill_ = 0.f, flash_ = 0.f, lastX_ = -1.f, lastY_ = -1.f;
};

// The phone's own edge around our picture, and the small line above the phone that says which key opens the apps (px).
inline void rim(const Canvas& c, const Box& b) {
    const float e = b.w * 0.022f;
    vhlaunchui::box(c, (b.x - e) / kW, (b.y - e) / kH, (b.w + 2 * e) / kW, (b.h + 2 * e) / kH, b.w * 0.082f / kH, ink(0x0A0C0E, 1.f));
}
inline void hint(const Canvas& c, float end, float yMid, const std::string& key, const std::string& text, int news, bool left = false) {  // END: its right end, with LEFT its left one
    const float px = 17.f, cap = std::max(27.f, vhnote::wide(key, px) + 14.f), tw = vhnote::wide(text, px);
    const std::string n = news > 0 ? std::to_string(news) : "";
    const float nw = news > 0 ? std::max(24.f, vhnote::wide(n, 14.f) + 13.f) : 0.f, w = 10.f + cap + 10.f + tw + (news > 0 ? nw + 10.f : 0.f) + 14.f, x = std::clamp(left ? end : end - w, 8.f, std::max(8.f, kW - 8.f - w));
    const auto box = [&](float bx, float by, float bw, float bh, float r, uint32_t k) { vhlaunchui::box(c, bx / kW, by / kH, bw / kW, bh / kH, r / kH, k); };
    box(x, yMid - 20.f, w, 40.f, 10.f, ink(vhslate::kLine, 1.f)), box(x + 1.5f, yMid - 18.5f, w - 3.f, 37.f, 8.5f, ink(vhslate::kSurface, 1.f));
    box(x + 10.f, yMid - 13.f, cap, 26.f, 5.f, ink(vhslate::kMint, 1.f));
    vhlaunchui::label(c, key.c_str(), (x + 10.f + cap / 2) / kW, yMid / kH, 16.f / kH, ink(vhslate::kInk, 1.f), 1);
    vhlaunchui::label(c, text.c_str(), (x + 20.f + cap) / kW, yMid / kH, px / kH, ink(vhslate::kText, 1.f), 0);
    if (news <= 0) return;
    box(x + w - 14.f - nw, yMid - 11.f, nw, 22.f, 11.f, ink(vhslate::kRed, 1.f));
    vhlaunchui::label(c, n.c_str(), (x + w - 14.f - nw / 2) / kW, yMid / kH, 14.f / kH, ink(vhslate::kBg, 1.f), 1);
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
inline Spot spotOf(bool seen, const float (&x)[4], const float (&y)[4], bool slanted, int size, bool instead = false) {
    static const float kGrow[3] = {1.f, 1.3f, 1.6f};
    const float grow = kGrow[std::clamp(size, 0, 2)];
    Spot s;
    Box at{0.775f * kW, 0.445f * kH, 0.175f * kW, 0.485f * kH};
    if (seen) {
        const Box up = glassBox(x, y);
        float l = x[0], r = x[0], t = y[0], b = y[0];
        for (int i = 1; i < 4; ++i) l = std::min(l, x[i]), r = std::max(r, x[i]), t = std::min(t, y[i]), b = std::max(b, y[i]);
        const bool large = b - t > 0.35f * kH && b - t < 1.6f * kH && r - l > 0.08f * kW && r - l < 0.6f * kW && r > 0.f && l < kW && b > 0.f && t < kH;
        if (up.ok()) s.how = Spot::OVER, s.hand = at = up;
        else if (large) s.how = Spot::BESIDE, s.hand = {l, t, r - l, b - t};
    }
    if (s.how == Spot::USUAL && slanted) s.how = Spot::BESIDE, s.hand = closeUp();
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
}  // namespace vhphone
