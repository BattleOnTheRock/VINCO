// How the inventory looks (2026-12-27): the card at the right side, made of the same parts and colours as a mod's card (screens_small.h). What
// stands where is worked out in bag_core.h; the symbols are in bag_signs.h.
//
// Only what is needed is drawn: the rows in view, at most 24 places on you, 12 beside them and the 6 quick ones. Nothing darkens the game.
#pragma once
#include "bag_core.h"
#include "bag_signs.h"
#include "screens_small.h"

namespace vhbag {

class BagPainter : public vhscreen::SmallPainter {
public:
    using Rows = std::vector<std::string>;
    BagPainter(const vhscreen::Canvas& canvas, const vhscreen::Skin& skin, const vhscreen::Skin& full, vhscreen::Picture picture, float solid, bool motion)
        : SmallPainter(canvas, skin, std::move(picture), solid), full_(full), motion_(motion) {}

    void draw(const Window& w) {
        w_ = &w, g_ = &w.shape(), p_ = &w.page();
        const Arrives comes(motion_ ? w.age() : 1.f);
        ground();
        head();
        sections();
        left();
        if (g_->second) field(g_->other.at), places(g_->other), brief();
        else details();
        for (const Spot& s : g_->spots) if (s.what == P_SLOT && s.slot.place >= 0 && s.slot.place == w.quickPlace() && s.at.y > g_->own.at.y + g_->own.at.h) quick(s);
        foot();
        if (w.menuOpen()) menu();
        if (w.asks() != Window::NOTHING) question();
        ghost();
    }

private:
    // It comes from 35 px further right, in a fifth of a second.
    struct Arrives {
        float dx = vhlaunchui::g_fit.dx, alpha = vhlaunchui::g_fit.alpha;
        explicit Arrives(float age) {
            const float t = vhlaunchui::easeOut(age / kComes);
            vhlaunchui::g_fit.dx += (1.f - t) * 35.f / kW, vhlaunchui::g_fit.alpha *= t;
        }
        ~Arrives() { vhlaunchui::g_fit.dx = dx, vhlaunchui::g_fit.alpha = alpha; }
        Arrives(const Arrives&) = delete;
        Arrives& operator=(const Arrives&) = delete;
    };
    struct Dim {  // what is drawn while it lives is this much weaker
        float was = vhlaunchui::g_fit.alpha;
        explicit Dim(float part) { vhlaunchui::g_fit.alpha *= part; }
        ~Dim() { vhlaunchui::g_fit.alpha = was; }
        Dim(const Dim&) = delete;
        Dim& operator=(const Dim&) = delete;
    };
    static uint32_t seen(uint32_t c, float part) { return vhlaunchui::seen(c, static_cast<uint32_t>(std::lround(part * 255.f))); }
    bool deck() const { return !k_.light && !strong(k_); }  // the dark window with lit edges; Light and High contrast keep their own colours
    uint32_t soft() const { return seen(k_.line, bright() ? 1.f : 0.56f); }
    uint32_t held() const { return k_.light || strong(k_) ? k_.card : vhpanel::mixed(k_.card, k_.raised, 0.35f); }  // a place with a thing in it
    uint32_t patched(uint32_t c) const { return seen(c, vhpanel::dense(solid_)); }
    void tilePlate(const Box& b, float radius, uint32_t c) const {
        box(b, radius, patched(c));
        if (bright()) ring(b, radius, 1.5f, k_.line);
    }

    // ---- symbols
    void thingSign(const std::string& name, float x, float y, float wide_, uint32_t rgba) const {
        const int16_t* const s = thingShape(name);
        const uint32_t own = k_.light || strong(k_) || rgba != k_.text ? 0u : tintOf(name);  // a colour of its own on a dark ground
        drawShape(c_, s ? s : thingShape("parcel"), x / kW, y / kH, wide_ / 64.f / kH, own ? own : rgba, own ? 0.34f : 0.16f);
    }
    void mark(const char* name, float x, float y, float size, uint32_t rgba) const { drawShape(c_, markShape(name), x / kW, y / kH, size / 24.f / kH, rgba); }
    void face(const std::string& picture, const std::string& icon, const Box& b, float wide_) const {  // a picture when there is one, else its symbol, in the middle of B
        const float h = std::min(b.h - 8.f, (b.w - 8.f) * 9.f / 16.f), w = h * 16.f / 9.f;
        if (!picture.empty() && picture_ && picture_(picture, (b.x + (b.w - w) / 2) / kW, (b.y + (b.h - h) / 2) / kH, w / kW, h / kH)) return;
        thingSign(icon, b.x + (b.w - wide_) / 2, b.y + (b.h - wide_ * 40.f / 64.f) / 2, wide_, k_.text);
    }

    // ---- the frame
    void ground() const {
        const Box g{kCardX, kCardY, kCardW, kCardH}, low{kCardX, kCardY + kCardH - 60.f, kCardW, 60.f};
        if (!thin()) vhscreen::soft::shadow(c_, g.x / kW, g.y / kH, g.w / kW, g.h / kH, 24.f / kH, 22.f / kH);
        caps({g.x, g.y, g.w, g.h - 60.f}, 24.f, true, vhlaunchui::seen(k_.ground, static_cast<uint32_t>(std::lround((deck() ? 0.5f + 0.5f * solid_ : solid_) * 255.f))));
        caps(low, 24.f, false, patched(k_.bar));
        if (bright()) area({g.x, low.y, g.w, 1.5f}, k_.line);
        ring(g, 24.f, deck() ? 2.f : 1.5f, deck() ? seen(k_.accent, 0.55f) : soft());
    }
    void head() const {
        const float x = kCardX + kPad, y = kCardY;
        const Spot* find = nullptr;
        for (const Spot& s : g_->spots) if (s.what == P_SEARCH) find = &s;
        const float room = find->at.x - 12.f - x;
        const std::string name = say(p_->title), who = say(p_->sub), both = who.empty() ? name : name + ", " + who;
        text("VINC\xC3\x98", x, y + 30.f, 34.f, k_.text);
        text(wide(both, kLeast) <= room ? both : name, x, y + 62.f, kLeast, k_.text2, 0, room);
        // the search, how many places are taken, what is in your wallet
        const Box& q = find->at;
        const float mid = q.y + q.h / 2;
        field(q, 14.f);
        if (w_->typing()) ring(q, 14.f, 3.f, k_.accent);
        mark("search", q.x + 14.f, mid - 11.f, 22.f, k_.text2);
        const bool empty = w_->query().empty();
        if (empty && !w_->typing()) text(say("Search"), q.x + 46.f, mid, 22.f, k_.text2, 0, q.w - 60.f);
        else {
            std::string shown = w_->query();  // its end, when it is long
            while (!shown.empty() && wide(shown, 22.f) > q.w - 66.f) { size_t n = 1; while (n < shown.size() && (static_cast<unsigned char>(shown[n]) & 0xC0) == 0x80) ++n; shown.erase(0, n); }
            text(shown, q.x + 46.f, mid, 22.f, k_.text);
            if (w_->typing()) area({q.x + 48.f + wide(shown, 22.f), mid - 12.f, 2.f, 24.f}, k_.accent);
        }
        const int used = w_->usedOnYou(), all = w_->slotsOnYou();
        const bool over = used > all;
        const float end = kCardX + kCardW - kPad - 56.f;
        const Box c{end - w_->cashChip(), q.y, w_->cashChip(), 46.f}, n{c.x - 10.f - w_->countChip(), q.y, w_->countChip(), 46.f};
        for (const Spot& s : g_->spots) headButton(s);
        field(n, 14.f);
        if (over) ring(n, 14.f, 2.f, k_.warn);
        mark(over ? "warn" : "bag", n.x + 16.f, mid - 11.f, 22.f, over ? k_.warn : k_.text);
        text(std::to_string(used) + " / " + std::to_string(all), n.x + n.w - 18.f, mid, 22.f, over ? k_.warn : k_.text, 2);
        field(c, 14.f);
        text(say("Cash"), c.x + 16.f, mid, kLeast, k_.text2), text(p_->cash, c.x + c.w - 18.f, mid, 22.f, k_.text, 2);
    }
    bool pointed(const Box& b) const { return in(b, w_->mouseX(), w_->mouseY()); }
    void edged(const Box& b, float radius, bool lit) const { ring(b, radius, 1.5f, lit ? k_.accent : soft()); }
    void headButton(const Spot& s) const {  // the order of the cards, tiles or a list, the way out
        if (s.what != P_ORDER && s.what != P_TILES && s.what != P_LIST && s.what != P_CLOSE) return;
        const Box& b = s.at;
        const float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
        const bool on = s.what == P_TILES ? !w_->asList() : s.what == P_LIST && w_->asList();
        on ? tilePlate(b, 14.f, k_.chosen) : field(b, 14.f);
        edged(b, 14.f, on || pointed(b));
        const uint32_t c = on ? k_.accent : k_.text2;
        if (s.what == P_ORDER) {
            text(say(orderWord(w_->order())), b.x + 16.f, cy, kLeast, k_.text, 0, b.w - 48.f);
            stroke(b.x + b.w - 30.f, cy - 4.f, b.x + b.w - 23.f, cy + 4.f, 2.4f, k_.accent), stroke(b.x + b.w - 23.f, cy + 4.f, b.x + b.w - 16.f, cy - 4.f, 2.4f, k_.accent);
        } else if (s.what == P_TILES) {
            for (const float dx : {-10.f, 2.f}) for (const float dy : {-10.f, 2.f}) box({cx + dx, cy + dy, 8.f, 8.f}, 2.f, c);
        } else if (s.what == P_LIST) {
            for (const float dy : {-8.f, 0.f, 8.f}) area({cx - 10.f, cy + dy - 1.5f, 3.f, 3.f}, c), area({cx - 4.f, cy + dy - 1.5f, 14.f, 3.f}, c);
        } else {
            stroke(cx - 8.f, cy - 8.f, cx + 8.f, cy + 8.f, 2.6f, k_.text), stroke(cx - 8.f, cy + 8.f, cx + 8.f, cy - 8.f, 2.6f, k_.text);
        }
    }
    void slanted(const Box& b, float lean, uint32_t top, uint32_t low) const {
        if (!c_.poly) return area(b, low);
        const float p[8] = {(b.x + lean) / kW, b.y / kH, (b.x + b.w + lean) / kW, b.y / kH, (b.x + b.w) / kW, (b.y + b.h) / kH, b.x / kW, (b.y + b.h) / kH};
        if (c_.blend && top != low) c_.blend(p, 4, top, low, 0.f, b.y / kH, 0.f, (b.y + b.h) / kH);
        else c_.poly(p, 4, low);
    }
    // The sign of a section, in a box of 22: lines, as the rest of the window.
    void sectionSign(const std::string& id, float x, float y, uint32_t c) const {
        const auto L = [&](float a, float b, float d, float e) { stroke(x + a, y + b, x + d, y + e, 2.f, c); };
        const auto O = [&](float a, float b, float w, float h, float r) { ring({x + a, y + b, w, h}, r, 2.f, c); };
        const auto thing = [&](const char* name) { drawShape(c_, thingShape(name), (x - 5.f) / kW, (y + 1.f) / kH, 0.5f / kH, c); };
        if (id == kEverything) { for (const float a : {1.f, 13.f}) for (const float b : {1.f, 13.f}) O(a, b, 9.f, 9.f, 2.f); }
        else if (id == "guns") L(1, 6, 21, 6), L(21, 6, 21, 11), L(21, 11, 10, 11), L(10, 11, 8, 19), L(8, 19, 2, 19), L(2, 19, 4, 11), L(4, 11, 1, 6);
        else if (id == "food") L(2, 9, 6, 3), L(6, 3, 16, 3), L(16, 3, 20, 9), L(20, 9, 2, 9), L(1, 13, 21, 13), L(3, 17, 19, 17), L(3, 17, 4, 20), L(4, 20, 18, 20), L(18, 20, 19, 17);
        else if (id == "health") O(1, 1, 20, 20, 5), L(11, 6, 11, 16), L(6, 11, 16, 11);
        else if (id == "tools") L(3, 19, 13, 9), O(11, 1, 10, 10, 5);
        else if (id == "clothes") L(7, 2, 1, 6), L(1, 6, 4, 10), L(4, 10, 6, 9), L(6, 9, 6, 20), L(6, 20, 16, 20), L(16, 20, 16, 9), L(16, 9, 18, 10), L(18, 10, 21, 6), L(21, 6, 15, 2), L(15, 2, 11, 5), L(11, 5, 7, 2);
        else if (id == "loot") L(6, 3, 16, 3), L(16, 3, 21, 9), L(21, 9, 11, 20), L(11, 20, 1, 9), L(1, 9, 6, 3), L(1, 9, 21, 9);
        else if (id == "keys") O(1, 6, 10, 10, 5), L(11, 11, 21, 11), L(17, 11, 17, 16), L(21, 11, 21, 15);
        else if (id == "papers") O(4, 1, 15, 20, 2), L(8, 7, 15, 7), L(8, 11, 15, 11), L(8, 15, 12, 15);
        else if (id == "all") O(2, 5, 18, 16, 4), L(7, 5, 7, 2), L(7, 2, 15, 2), L(15, 2, 15, 5), L(2, 12, 20, 12);
        else thing("parcel");
    }
    void sections() const {
        for (const Spot& s : g_->spots) {
            if (s.what != P_TAB) continue;
            const Tab& t = p_->tabs[static_cast<size_t>(s.slot.index)];
            const bool on = s.slot.index == w_->tab();
            const float mid = s.at.y + s.at.h / 2;
            constexpr float kLean = 6.f;
            const Box plate_{s.at.x + 1.f, s.at.y, s.at.w - 1.f, s.at.h};
            slanted(plate_, kLean, patched(k_.bar), patched(k_.bar));
            if (on) slanted(plate_, kLean, seen(k_.accent, 0.10f), seen(k_.accent, 0.34f)), area({plate_.x, s.at.y + s.at.h - 4.f, plate_.w, 4.f}, k_.accent);
            else if (pointed(s.at)) slanted(plate_, kLean, seen(k_.accent, 0.12f), seen(k_.accent, 0.12f));
            const float sign = g_->tabSigns ? 30.f : 0.f;
            if (sign > 0.f) sectionSign(t.id, s.at.x + g_->tabPad, mid - 11.f, on ? k_.accent : k_.text2);
            const int n = t.rows ? w_->countOf(s.slot.index) : 0;
            const std::string many = n ? std::to_string(n) : std::string();
            text(say(t.text), s.at.x + g_->tabPad + sign, mid, g_->tabPx, on ? k_.text : k_.text2, 0, s.at.w - 2 * g_->tabPad - sign + 1.f - (n ? wide(many, kLeast) + 8.f : 0.f));
            if (n) text(many, s.at.x + s.at.w - g_->tabPad, mid + 1.f, kLeast, k_.text3, 2);
        }
    }

    // ---- the places
    struct State { bool on = false, away = false, yes = false, no = false, dim = false; float lands = 1.f; };
    State stateOf(const Slot& s, const Thing* t) const {
        State o;
        const Slot held_ = w_->held(), over = w_->over();
        o.on = w_->focus() == s && !w_->dragging();
        const Thing* const h = held_.there() ? w_->thing(held_) : nullptr;
        if (h && t == h) o.away = true;
        else if (h && over == s) (w_->refuse(*h, s, h->n) ? o.no : o.yes) = true;
        o.dim = t && !w_->shows(*t);
        o.lands = motion_ ? w_->landing(s) : 1.f;
        return o;
    }
    static void scale(Box& b, float by) { b = {b.x + b.w * (1.f - by) / 2, b.y + b.h * (1.f - by) / 2, b.w * by, b.h * by}; }
    void broken(const Box& b, float radius, float thick, uint32_t rgba) const {  // an edge of dashes
        std::vector<float> p;
        const float r = radius - thick / 2, x0 = b.x + thick / 2, y0 = b.y + thick / 2, x1 = b.x + b.w - thick / 2, y1 = b.y + b.h - thick / 2;
        const auto corner = [&](float cx, float cy, float from) { for (int i = 0; i <= 3; ++i) { const float a = (from + 30.f * static_cast<float>(i)) * 0.01745329f; p.push_back(cx + std::cos(a) * r), p.push_back(cy + std::sin(a) * r); } };
        corner(x0 + r, y0 + r, 180.f), corner(x1 - r, y0 + r, 270.f), corner(x1 - r, y1 - r, 0.f), corner(x0 + r, y1 - r, 90.f);
        p.push_back(p[0]), p.push_back(p[1]);
        constexpr float kOn = 9.f, kOff = 6.f;
        float gone = 0.f;
        for (size_t i = 0; i + 3 < p.size(); i += 2) {
            const float dx = p[i + 2] - p[i], dy = p[i + 3] - p[i + 1], l = std::hypot(dx, dy);
            for (float at = 0.f; at < l - 0.01f;) {
                const float phase = std::fmod(gone + at, kOn + kOff), left_ = phase < kOn ? kOn - phase : kOn + kOff - phase, to = std::min(l, at + std::max(0.05f, left_));
                if (phase < kOn) stroke(p[i] + dx * at / l, p[i + 1] + dy * at / l, p[i] + dx * to / l, p[i + 1] + dy * to / l, thick, rgba);
                at = to;
            }
            gone += l;
        }
    }
    void stripes(const Box& b, uint32_t rgba) const {  // slanted, inside of B
        if (!c_.poly) return;
        constexpr float kWide = 6.f * 1.41421356f, kStep = 14.f * 1.41421356f;
        for (float at = kStep; at < b.w + b.h + kWide; at += kStep) {  // between two lines x + y = AT and AT - kWide, cut at the box
            float p[16];
            int n = 0;
            const auto add = [&](float x, float y) { if (n < 14) p[n++] = (b.x + x) / kW, p[n++] = (b.y + y) / kH; };
            const float lo = std::max(0.f, at - kWide), hi = at;
            const auto topRight = [&](float s) { s <= b.w ? add(s, 0.f) : add(b.w, s - b.w); };
            const auto lowLeft = [&](float s) { s <= b.h ? add(0.f, s) : add(s - b.h, b.h); };
            if (lo >= b.w + b.h) break;
            const float end = std::min(hi, b.w + b.h);
            topRight(lo);
            if (lo < b.w && end > b.w) add(b.w, 0.f);
            topRight(end), lowLeft(end);
            if (lo < b.h && end > b.h) add(0.f, b.h);
            lowLeft(lo);
            c_.poly(p, n / 2, rgba);
        }
    }
    void answer(const Box& b, const State& o) const {  // does what is held fit in here? An edge, a filling and a sign say it
        if (!o.yes && !o.no) return;
        if (o.yes) box(b, 14.f, seen(k_.good, 0.18f)), ring(b, 14.f, 3.f, k_.good);
        else stripes({b.x + 5.f, b.y + 5.f, b.w - 10.f, b.h - 10.f}, seen(k_.bad, 0.3f)), broken(b, 14.f, 3.f, k_.bad);
        token(b.x + b.w - 32.f, b.y + 6.f, o.yes);
    }
    void token(float x, float y, bool yes) const { box({x, y, 26.f, 26.f}, 13.f, yes ? k_.good : k_.bad), mark(yes ? "plus" : "cross", x + 5.f, y + 5.f, 16.f, k_.ink); }
    void state(const Box& b, int cond) const {
        const Box t{b.x + 10.f, b.y + b.h - 12.f, 44.f, 5.f};
        box(t, 2.5f, k_.track);
        if (cond > 0) box({t.x, t.y, std::max(5.f, t.w * static_cast<float>(cond) / 100.f), t.h}, 2.5f, cond < 35 ? k_.bad : cond < 65 ? k_.warn : k_.good);
    }
    void slot(const Spot& s) const {
        const Thing* const t = w_->thing(s.slot);
        const State o = stateOf(s.slot, t);
        const bool too = t && w_->tooMuch(s.slot);
        Box b = s.at;
        if (o.lands < 1.f) scale(b, 0.92f + 0.08f * vhlaunchui::easeOut(o.lands));
        if (!t) ring(b, 14.f, 1.5f, soft()), stroke(b.x + b.w / 2 - 7.f, b.y + b.h / 2, b.x + b.w / 2 + 7.f, b.y + b.h / 2, 2.f, k_.track), stroke(b.x + b.w / 2, b.y + b.h / 2 - 7.f, b.x + b.w / 2, b.y + b.h / 2 + 7.f, 2.f, k_.track);
        else {
            tilePlate(b, 14.f, held()), edged(b, 14.f, false);
            if (too) ring(b, 14.f, 2.f, k_.warn);
            const bool more = s.slot.index != t->index;  // the second place of something large
            const Dim weak(o.away ? 0.25f : o.dim ? 0.22f : more || t->busy ? 0.45f : 1.f);
            const bool low = t->cond >= 0 || t->n > 1;
            if (!t->picture.empty()) face(t->picture, t->icon, {b.x + 14.f, b.y + (low ? 8.f : 14.f), b.w - 28.f, 60.f}, 72.f);
            else thingSign(t->icon, b.x + (b.w - 72.f) / 2, b.y + (low ? 14.f : 21.f), 72.f, k_.text);
            if (!more) {
                if (t->story) mark("star", b.x + 8.f, b.y + 8.f, 20.f, k_.accent);
                else if (t->hot) mark("flag", b.x + 8.f, b.y + 8.f, 20.f, k_.warn);
                else if (too) mark("warn", b.x + 8.f, b.y + 8.f, 20.f, k_.warn);
                if (t->hand) mark("hand", b.x + b.w - 30.f, b.y + 8.f, 22.f, k_.accent);
                if (t->busy) mark("slow", b.x + b.w - 30.f, b.y + 8.f, 22.f, k_.text);
                if (t->cond >= 0) state(b, t->cond);
                if (t->n > 1) text(std::to_string(t->n), b.x + b.w - 10.f, b.y + b.h - 19.f, kLeast, k_.text, 2);
            }
        }
        answer(b, o);
        if (o.on) marked(b, 14.f);
    }
    // A thing of a section as a tile: its picture, how many there are at the right above, its name below.
    void tile(const Spot& s) const {
        const Thing* const t = w_->thing(s.slot);
        if (!t) return;
        const State o = stateOf(s.slot, t);
        Box b = s.at;
        if (o.lands < 1.f) scale(b, 0.92f + 0.08f * vhlaunchui::easeOut(o.lands));
        tilePlate(b, 12.f, t->hand || o.on ? k_.chosen : held()), edged(b, 12.f, t->hand);
        const Dim weak(o.away ? 0.25f : t->busy ? 0.45f : 1.f);
        const Rows name = vhnote::lines(say(t->name), b.w - 16.f, kLeast, 2);
        const bool two = name.size() > 1;
        const float pic = two ? 72.f : 92.f;
        if (!t->picture.empty()) face(t->picture, t->icon, {b.x + 8.f, b.y + 4.f, b.w - 16.f, two ? 56.f : 74.f}, pic);
        else thingSign(t->icon, b.x + (b.w - pic) / 2, b.y + (two ? 11.f : 14.f), pic, k_.text);
        const std::string many = !t->amount.empty() ? t->amount : t->n > 1 ? std::to_string(t->n) : std::string();
        text(many, b.x + b.w - 10.f, b.y + 17.f, 21.f, k_.text, 2);
        float y = b.y + b.h - (two ? 38.f : 21.f);
        for (const std::string& l : name) text(l, b.x + b.w / 2, y, kLeast, o.on ? k_.text : k_.text2, 1, b.w - 14.f), y += 22.f;
        const char* const sign = t->busy ? "slow" : t->hand ? "hand" : t->story ? "star" : t->hot ? "flag" : nullptr;
        if (sign) mark(sign, b.x + 8.f, b.y + 7.f, 20.f, t->busy ? k_.text : t->hot && !t->hand && !t->story ? k_.warn : k_.accent);
        if (t->cond >= 0) {  // along the lower edge
            const float w = b.w - 28.f;
            box({b.x + 14.f, b.y + b.h - 6.f, w, 3.f}, 1.5f, k_.track);
            if (t->cond > 0) box({b.x + 14.f, b.y + b.h - 6.f, std::max(3.f, w * static_cast<float>(t->cond) / 100.f), 3.f}, 1.5f, t->cond < 35 ? k_.bad : t->cond < 65 ? k_.warn : k_.good);
        }
        answer(b, o);
        if (o.on) marked(b, 12.f);
    }
    // The same in the list: its symbol, its name, how many there are. WIDE: a gun with what it is and its rounds.
    void card(const Spot& s, bool wide_) const {
        const Thing* const t = w_->thing(s.slot);
        if (!t) return;
        const State o = stateOf(s.slot, t);
        const Box& b = s.at;
        tilePlate(b, 14.f, t->hand ? k_.chosen : held());
        const Dim weak(o.away ? 0.25f : t->busy ? 0.45f : 1.f);
        const float pic = wide_ ? 100.f : 54.f, x = b.x + pic + (wide_ ? 24.f : 12.f), mid = b.y + b.h / 2;
        face(t->picture, t->icon, {b.x + (wide_ ? 10.f : 6.f), b.y + 6.f, pic + 4.f, b.h - 12.f}, pic);
        const std::string many = wide_ && !t->amount.empty() ? t->amount : t->n > 1 ? std::to_string(t->n) : std::string();
        const float mw = many.empty() ? 0.f : wide(many, 22.f) + 10.f, room = b.x + b.w - 12.f - x - (wide_ ? std::max(mw, 32.f) : mw);
        text(many, b.x + b.w - 12.f, wide_ ? b.y + 28.f : mid, 22.f, k_.text, 2);
        const char* const sign = t->busy ? "slow" : t->hand ? "hand" : t->story ? "star" : t->hot ? "flag" : nullptr;
        const uint32_t ink = t->busy ? k_.text : t->hot && !t->hand && !t->story ? k_.warn : k_.accent;
        if (wide_) {
            text(say(t->name), x, b.y + 32.f, 22.f, k_.text, 0, room);
            text(say(t->type), x, b.y + 61.f, kLeast, k_.text2, 0, room);
            if (sign) mark(sign, b.x + b.w - 34.f, b.y + 52.f, 22.f, ink);
        } else {
            const Rows name = vhnote::lines(say(t->name), room, kLeast, 2);
            float y = mid - 12.f * static_cast<float>(name.size() - (name.empty() ? 0 : 1));
            for (const std::string& l : name) text(l, x, y, kLeast, k_.text, 0, room + 1.f), y += 24.f;
            if (sign) mark(sign, b.x + 5.f, b.y + 5.f, 18.f, ink);
        }
        if (t->cond >= 0) state(b, t->cond);
        answer(b, o);
        if (o.on) marked(b, 14.f);
    }
    void places(const Field& f) const {
        for (const Head& h : g_->heads) {
            if (h.at.x < f.at.x || h.at.x > f.at.x + f.at.w) continue;
            if (!h.words.empty()) {
                const std::string n = std::to_string(h.count);
                text(say(h.words), h.at.x + 4.f, h.at.y + 15.f, kLeast, k_.accent, 0, h.at.w - 60.f), text(n, h.at.x + h.at.w - 4.f, h.at.y + 15.f, kLeast, k_.text2, 2);
                continue;
            }
            const Place& p = p_->places[static_cast<size_t>(h.place)];
            const int used = w_->used(h.place);
            const bool over = used > p.slots;
            const float mid = h.at.y + 15.f;
            const std::string many = std::to_string(used) + " / " + std::to_string(p.slots);
            float right = h.at.x + h.at.w - 4.f;
            text(many, right, mid, kLeast, k_.text2, 2), right -= wide(many, kLeast) + 16.f;
            const std::string name = say(p.name), words = over ? say(std::to_string(used - p.slots) + " too many") : std::string();
            const float room = right - h.at.x - 4.f - (over ? wide(words, kLeast) + 38.f : 0.f);
            text(name, h.at.x + 4.f, mid, kLeast, k_.accent, 0, room);
            if (over) {
                const float x = h.at.x + 4.f + std::min(wide(name, kLeast), room) + 10.f;
                mark("warn", x, mid - 10.f, 20.f, k_.warn), text(words, x + 28.f, mid, kLeast, k_.warn);
            }
        }
        for (const Spot& s : g_->spots)
            if (s.what == P_SLOT && s.slot.place >= 0 && s.at.x >= f.at.x && s.at.x < f.at.x + f.at.w && s.at.y < f.at.y + f.at.h) f.tiles ? tile(s) : f.cards ? card(s, f.h > 80.f) : slot(s);
        bar(f.at, f.first, f.seen, static_cast<int>(f.rows.size()));
    }
    void bar(const Box& b, int first, int seen_, int all) const {
        if (all <= seen_) return;
        const Box t{b.x + b.w - 9.f, b.y + 14.f, 6.f, b.h - 28.f};
        box(t, 3.f, k_.track), box({t.x, t.y + t.h * static_cast<float>(first) / static_cast<float>(all), t.w, t.h * static_cast<float>(seen_) / static_cast<float>(all)}, 3.f, k_.accent);
    }
    void left() const {
        field(g_->own.at);
        const Tab& here = p_->tabs[static_cast<size_t>(w_->tab())];
        if (g_->bare) return nothing(g_->own.at, "pack", "Your pockets are empty", "What you find, buy or get appears here by itself.");
        if (!g_->list && g_->own.rows.empty() && here.id != "all") {
            if (!w_->query().empty()) return nothing(g_->own.at, "pack", "Nothing found", "Nothing here has that in its name.");
            return nothing(g_->own.at, "pack", "Nothing here yet", here.emptySub);
        }
        if (!g_->list) return places(g_->own);
        if (g_->rows.empty()) {
            if (!w_->query().empty()) return nothing(g_->own.at, here.icon, "Nothing found", "Nothing here has that in its name.");
            return nothing(g_->own.at, here.icon, here.empty.empty() ? "Nothing here yet" : here.empty, here.emptySub);
        }
        for (const Spot& s : g_->spots) if (s.what == P_SLOT && s.slot.place == kRows) row(s);
        bar(g_->own.at, w_->rowsFirst(), 6, static_cast<int>(g_->rows.size()));
    }
    void row(const Spot& s) const {
        const Row& r = p_->rows[static_cast<size_t>(s.slot.index)];
        const Box& b = s.at;
        const bool on = w_->focus() == s.slot;
        tilePlate(b, 14.f, held());
        thingSign(r.icon, b.x + 16.f, b.y + 14.5f, 56.f, k_.text);
        const uint32_t quiet = r.tone ? tone(r.tone) : k_.text2;
        const std::string right = say(r.right);
        const float rw = right.empty() ? 0.f : std::min(wide(right, kLeast), 200.f) + 14.f, x = b.x + 86.f, room = b.w - 102.f - rw;
        const bool two = !r.sub.empty();
        text(say(r.name), x, b.y + (two ? 21.f : 32.f), 22.f, k_.text, 0, room);
        if (two) text(say(r.sub), x, b.y + 45.f, kLeast, quiet, 0, room);
        text(right, b.x + b.w - 16.f, b.y + 32.f, kLeast, quiet, 2, 200.f);
        if (on) marked(b, 14.f);
    }
    uint32_t tone(int t) const { return t == vhnote::T_GOOD ? k_.good : t == vhnote::T_WARN ? k_.warn : t == vhnote::T_BAD ? k_.bad : t == vhnote::T_QUIET ? k_.text3 : k_.text; }
    float middle(const Rows& rows, float x, float y, float px, float step, uint32_t rgba) const { return put(rows, x, y, px, step, rgba, 1); }
    void nothing(const Box& b, const std::string& icon, const std::string& name, const std::string& sub) const {
        const Rows a = vhnote::lines(say(name), b.w - 60.f, 26.f, 2), c = vhnote::lines(say(sub), std::min(420.f, b.w - 60.f), kLeast, 4);
        const float h = 84.f + 10.f + static_cast<float>(a.size()) * 34.f + 10.f + static_cast<float>(c.size()) * 26.f, mid = b.x + b.w / 2;
        float y = b.y + (b.h - h) / 2;
        box({mid - 42.f, y, 84.f, 84.f}, 42.f, patched(k_.chosen)), thingSign(icon.empty() ? "parcel" : icon, mid - 28.f, y + 24.5f, 56.f, k_.accent);
        y = middle(a, mid, y + 94.f, 26.f, 34.f, k_.text) + 10.f;
        middle(c, mid, y, kLeast, 26.f, k_.text2);
    }

    // ---- the quick places
    void quick(const Spot& s) const {
        const Place& p = p_->places[static_cast<size_t>(s.slot.place)];
        const Thing* const t = w_->thing(s.slot);
        const State o = stateOf(s.slot, t);
        Box b = s.at;
        if (o.lands < 1.f) scale(b, 0.92f + 0.08f * vhlaunchui::easeOut(o.lands));
        tilePlate(b, 14.f, !t ? k_.bar : t->hand ? k_.chosen : held());
        if (!t) ring(b, 14.f, 1.5f, soft());
        {
            const Dim weak(o.away ? 0.25f : t && t->busy ? 0.45f : 1.f);
            box({b.x + 10.f, b.y + 10.f, 28.f, 28.f}, 8.f, full_.chosen), text(std::to_string(s.slot.index + 1), b.x + 24.f, b.y + 24.f, kLeast, k_.text, 1);
            if (!t) text(say(s.slot.index < static_cast<int>(p.names.size()) ? p.names[static_cast<size_t>(s.slot.index)] : "Anything small"), b.x + 12.f, b.y + b.h - 20.f, kLeast, k_.text3, 0, b.w - 24.f);
            else {
                if (!t->picture.empty()) face(t->picture, t->icon, {b.x + 44.f, b.y + 5.f, 90.f, 54.f}, 76.f);
                else thingSign(t->icon, b.x + 50.f, b.y + 8.f, 76.f, k_.text);
                text(!t->amount.empty() ? t->amount : t->n > 1 ? std::to_string(t->n) : std::string(), b.x + b.w - 12.f, b.y + 24.f, kLeast, k_.text, 2);
                if (t->hand) mark("hand", b.x + b.w - 32.f, b.y + 42.f, 22.f, k_.accent);
                else if (t->hot) mark("flag", b.x + b.w - 32.f, b.y + 42.f, 20.f, k_.warn);
                text(say(t->name), b.x + 12.f, b.y + b.h - 20.f, kLeast, k_.text, 0, b.w - 24.f);
            }
        }
        answer(b, o);
        if (o.on) marked(b, 14.f);
    }

    // ---- about the one you are at
    void button(const Box& b, const std::string& words, bool main, bool danger, bool off, bool on) const {
        const uint32_t fill = off || (!main && !danger) ? full_.card : danger ? k_.bad : k_.accent;
        box(b, 15.f, fill);
        if (off || (!main && !danger)) ring(b, 15.f, 1.5f, k_.line);
        plain(words, b.x + b.w / 2, b.y + b.h / 2, 22.f, off ? k_.text3 : main || danger ? k_.ink : k_.text, 1, b.w - 20.f);
        if (on) marked(b, 15.f);
    }
    void plain(const std::string& s, float x, float y, float px, uint32_t rgba, int align = 0, float width = 0.f) const { Painter::text(s, x, y, px, rgba, align, width); }  // on a full ground: no shadow
    void line(float x, float y, float w) const { area({x, y, w, 1.5f}, soft()); }
    float fact(const Fact& f, float x, float y, float w) const {
        const std::string name = say(f.name), value = say(f.value);
        const float vw = std::min(wide(value, kLeast), w * 0.62f), nw = w - vw - 16.f;
        text(name, x, y + 14.5f, kLeast, k_.text2, 0, nw), text(value, x + w, y + 14.5f, kLeast, f.tone ? tone(f.tone) : k_.text, 2, w - std::min(wide(name, kLeast), nw) - 16.f);
        return y + 29.f;
    }
    float compared(const Thing& t, const Thing* o, float x, float y, float w) const {
        text(o ? say("Compared with") + " " + say(o->name) : say("Details"), x, y + 13.f, kLeast, k_.accent, 0, w), y += 28.f;
        for (size_t i = 0; i < t.stats.size() && i < 3; ++i, y += 29.f) {
            const Stat& a = t.stats[i];
            const Stat* b = nullptr;
            for (const Stat& s : o ? o->stats : std::vector<Stat>{}) if (s.name == a.name) { was_ = s, b = &was_; break; }
            const float mid = y + 14.5f, bx = x + 144.f, bw = w - 144.f - 128.f, most = std::max(1.f, a.most);
            text(say(a.name), x, mid, kLeast, k_.text2, 0, 134.f);
            box({bx, mid - 4.f, bw, 8.f}, 4.f, k_.track);
            if (a.value > 0.f) box({bx, mid - 4.f, std::max(8.f, bw * std::min(1.f, a.value / most)), 8.f}, 4.f, deck() ? k_.accent : k_.text2);
            if (b) box({bx + (bw - 3.f) * std::min(1.f, b->value / most), mid - 9.f, 3.f, 18.f}, 1.5f, k_.text);
            const int by = b ? static_cast<int>(std::lround(a.value - b->value)) : 0;
            const std::string much = b ? by == 0 ? say("same") : (by > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::abs(by)) : std::string();
            float right = x + w;
            if (b) text(much, right, mid, kLeast, by == 0 ? k_.text3 : by > 0 ? k_.good : k_.bad, 2), right -= wide(much, kLeast) + 6.f;
            text(std::to_string(static_cast<int>(std::lround(a.value))) + a.unit, right, mid, kLeast, k_.text, 2);
        }
        return y;
    }
    void noteLine(const Thing& t, float x, float& y, float w) const {
        const std::string words = t.story ? "Belongs to a story or a job" : t.hot ? "Stolen: the police take it" : t.note;
        if (words.empty()) return;
        const uint32_t c = t.story ? k_.accent : t.hot ? k_.warn : t.noteTone ? tone(t.noteTone) : k_.text2;
        const bool sign = t.story || t.hot || t.noteTone >= vhnote::T_WARN;
        y += 4.f;
        if (sign) mark(t.story ? "star" : t.hot ? "flag" : "warn", x, y + 3.f, 20.f, c);
        put(vhnote::lines(say(words), w - (sign ? 28.f : 0.f), kLeast, 2), x + (sign ? 28.f : 0.f), y, kLeast, 26.f, c);
        y += 26.f * static_cast<float>(vhnote::lines(say(words), w - (sign ? 28.f : 0.f), kLeast, 2).size());
    }
    void stagePlate(const Box& b) const {  // what lies in the light: a glow from below in the colour of the window
        tilePlate(b, 14.f, held());
        if (deck()) vhlaunchui::roundedBlend(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, 14.f / kH, seen(k_.accent, 0.04f), seen(k_.accent, 0.22f));
        edged(b, 14.f, false);
    }
    void details() const {
        const Box& b = g_->details;
        const Thing* const t = w_->thing(w_->focus());
        const vhbag::Row* const r = w_->row(w_->focus());
        field(b);
        if (!t && !r) return nothing(b, "hand", "Nothing chosen", "Point at a thing to see what it is.");
        const float x = b.x + 20.f, w = b.w - 40.f, low = b.y + b.h - 80.f;
        float y = b.y + 18.f;
        if (r) {
            tilePlate({x, y, w, 150.f}, 14.f, held()), face(r->picture, r->icon, {x, y, w, 150.f}, 170.f), y += 166.f;
            y = put(vhnote::lines(say(r->name), w, 26.f, 2), x, y, 26.f, 34.f, k_.text);
            y = put(vhnote::lines(say(r->sub), w, kLeast, 2), x, y, kLeast, 26.f, r->tone ? tone(r->tone) : k_.text2);
            float rest = low - y - 12.f - (r->facts.empty() ? 0.f : 22.f);
            const size_t facts = std::min(r->facts.size(), static_cast<size_t>(std::max(0.f, rest / 29.f)));
            rest -= static_cast<float>(facts) * 29.f;
            if (!r->about.empty() && rest > 38.f) y = put(vhnote::lines(say(r->about), w, kLeast, static_cast<size_t>(std::min(5.f, (rest - 12.f) / 26.f))), x, y + 12.f, kLeast, 26.f, k_.text2);
            if (facts) line(x, y + 10.f, w), y += 21.f;
            for (size_t i = 0; i < facts; ++i) y = fact(r->facts[i], x, y, w);
        } else {
            const size_t facts = std::min<size_t>(t->facts.size(), 5), stats = std::min<size_t>(t->stats.size(), 3);
            const bool noted = t->story || t->hot || !t->note.empty();
            {   // the picture is as large as what stands under it leaves room for; with much to say it goes beside the name
                const Rows name = vhnote::lines(say(t->name), w, 28.f, 2), type = vhnote::lines(say(t->type), w, kLeast, 1);
                const float words = 34.f * static_cast<float>(name.size()) + 26.f * static_cast<float>(type.size()) + 8.f;
                const float under = (facts ? 21.f + 29.f * static_cast<float>(facts) : 0.f) + (stats ? 49.f + 29.f * static_cast<float>(stats) : 0.f) + (noted ? 34.f : 0.f) + (t->about.empty() ? 0.f : 14.f + 26.f * static_cast<float>(vhnote::lines(say(t->about), w, kLeast, 2).size()));
                const float high = std::min(168.f, low - 12.f - y - words - under);
                if (high >= 84.f) {
                    stagePlate({x, y, w, high}), face(t->picture, t->icon, {x, y, w, high}, std::min(210.f, (high - 16.f) * 1.6f));
                    y = put(type, x, put(name, x, y + high + 8.f, 28.f, 34.f, k_.text), kLeast, 26.f, k_.text2);
                } else {
                    const Rows small = vhnote::lines(say(t->name), w - 164.f, 26.f, 2), kind = vhnote::lines(say(t->type), w - 164.f, kLeast, small.size() > 1 ? 1 : 2);
                    stagePlate({x, y, 148.f, 82.f}), face(t->picture, t->icon, {x, y, 148.f, 82.f}, 112.f);
                    put(kind, x + 164.f, put(small, x + 164.f, y + (82.f - static_cast<float>(small.size()) * 32.f - static_cast<float>(kind.size()) * 26.f) / 2, 26.f, 32.f, k_.text), kLeast, 26.f, k_.text2);
                    y += 82.f;
                }
            }
            const float fixed = (facts ? 21.f + 29.f * static_cast<float>(facts) : 0.f) + (stats ? 21.f + 28.f + 29.f * static_cast<float>(stats) : 0.f) + (noted ? 30.f : 0.f);
            const float rest = low - y - fixed - 12.f;
            if (!t->about.empty() && rest >= 26.f) y = put(vhnote::lines(say(t->about), w, kLeast, static_cast<size_t>(std::min(6.f, rest / 26.f))), x, y + 12.f, kLeast, 26.f, k_.text2);
            noteLine(*t, x, y, w);
            if (facts) line(x, y + 10.f, w), y += 21.f;
            for (size_t i = 0; i < facts; ++i) y = fact(t->facts[i], x, y, w);
            if (stats) line(x, y + 10.f, w), y = compared(*t, w_->against(*t), x, y + 21.f, w);
        }
        if (!p_->note.empty() && y + 38.f <= low) put(vhnote::lines(say(p_->note), w, kLeast, 1), x, low - 30.f, kLeast, 26.f, k_.text3);
        for (const Spot& s : g_->spots) {
            if (s.what == P_DROP) {
                const bool off = t && (t->story || !t->keep.empty() || t->busy);
                const float cx = s.at.x + s.at.w / 2, cy = s.at.y + s.at.h / 2;
                const uint32_t c = off ? k_.text3 : pointed(s.at) ? k_.bad : k_.text;
                box(s.at, 15.f, full_.card), ring(s.at, 15.f, 1.5f, pointed(s.at) && !off ? k_.bad : k_.line);
                stroke(cx - 11.f, cy - 8.f, cx + 11.f, cy - 8.f, 2.2f, c), stroke(cx - 4.f, cy - 12.f, cx + 4.f, cy - 12.f, 2.2f, c);
                stroke(cx - 8.f, cy - 8.f, cx - 7.f, cy + 12.f, 2.2f, c), stroke(cx + 8.f, cy - 8.f, cx + 7.f, cy + 12.f, 2.2f, c), stroke(cx - 7.f, cy + 12.f, cx + 7.f, cy + 12.f, 2.2f, c);
                stroke(cx - 2.5f, cy - 3.f, cx - 2.5f, cy + 7.f, 2.f, c), stroke(cx + 2.5f, cy - 3.f, cx + 2.5f, cy + 7.f, 2.f, c);
            }
            if (s.what == P_MORE) button(s.at, say("More"), false, false, false, false);
            if (s.what != P_MAIN) continue;
            if (r) button(s.at, say(r->acts.front().text), true, false, !r->acts.front().why.empty(), false);
            else button(s.at, say(t->main.empty() ? "Move it" : t->main), true, false, !t->mainWhy.empty() || t->busy, false);
        }
    }
    void brief() const {  // the same, small, while something else within reach has the room above
        const Box& b = g_->brief;
        const Slot h = w_->held();
        const Thing* const t = w_->thing(h.there() ? h : w_->focus());
        field(b);
        const Box pic{b.x + 16.f, b.y + 18.f, 104.f, 88.f};
        tilePlate(pic, 14.f, held());
        const float x = b.x + 136.f, w = b.w - 152.f;
        if (!t) {
            const bool empty = w_->used(w_->otherPlace()) == 0;
            thingSign("pack", pic.x + 16.f, pic.y + 21.5f, 72.f, k_.accent);
            const Rows sub = vhnote::lines(say(empty ? "Drag something over, or press Y." : "Point at a thing to see what it is."), w, kLeast, 2);
            const float all = (empty ? 30.f : 0.f) + 26.f * static_cast<float>(sub.size());
            float y = b.y + (b.h - all) / 2;
            if (empty) text(say("Nothing in here yet"), x, y + 15.f, 24.f, k_.text, 0, w), y += 30.f;
            put(sub, x, y, kLeast, 26.f, k_.text2);
            return;
        }
        face(t->picture, t->icon, pic, 84.f);
        const bool noted = t->story || t->hot;
        const Rows sub = vhnote::lines(say(t->story ? "Belongs to a story or a job" : t->hot ? "Stolen: the police take it" : t->about.empty() ? t->type : t->about), w, kLeast, 3);
        float y = b.y + (b.h - 30.f - 25.f * static_cast<float>(sub.size())) / 2;
        text(say(t->name), x, y + 15.f, 24.f, k_.text, 0, w), y += 30.f;
        put(sub, x, y, kLeast, 25.f, noted ? t->story ? k_.accent : k_.warn : k_.text2);
    }

    // ---- the keys, and what is said
    float hintWide(const std::string& key, const std::string& what) const { return std::max(34.f, wide(key, kLeast) + 18.f) + 9.f + wide(what, kLeast); }
    float hint(float x, const std::string& key, const std::string& what) const {
        const float w = std::max(34.f, wide(key, kLeast) + 18.f), mid = kCardY + kCardH - 30.f;
        const Box b{x, mid - 17.f, w, 34.f};
        box(b, w_->byPad() ? 17.f : 9.f, full_.card), ring(b, w_->byPad() ? 17.f : 9.f, 1.5f, k_.line);
        plain(key, x + w / 2, mid, kLeast, k_.text, 1);
        text(what, x + w + 9.f, mid, kLeast, k_.text2);
        return x + w + 9.f + wide(what, kLeast) + 22.f;
    }
    void foot() const {
        const float left_ = kCardX + kPad, right = kCardX + kCardW - kPad, mid = kCardY + kCardH - 30.f;
        const bool carries = w_->held().there();
        float x = left_;
        if (const std::string said = w_->said(); !said.empty() && !carries) {
            const uint32_t c = w_->saidTone() == Window::GOOD ? k_.good : w_->saidTone() == Window::WARN ? k_.warn : k_.bad;
            mark(w_->saidTone() == Window::GOOD ? "tick" : "warn", x, mid - 12.f, 24.f, c);
            const Rows rows = vhnote::lines(say(said), right - x - 33.f, kLeast, 2);
            put(rows, x + 33.f, mid - 12.f * static_cast<float>(rows.size()), kLeast, 24.f, k_.text);
            return;
        }
        if (!p_->locked.empty() && !carries) {  // only to be looked at: why
            mark("lock", x, mid - 12.f, 24.f, k_.accent);
            const Rows rows = vhnote::lines(say(p_->locked), right - x - 33.f, kLeast, 2);
            put(rows, x + 33.f, mid - 12.f * static_cast<float>(rows.size()), kLeast, 24.f, k_.text);
            return;
        }
        const bool pad = w_->byPad();
        std::vector<std::pair<std::string, std::string>> all;
        const auto add = [&](const char* key, const std::string& what) { all.push_back({say(key), say(what)}); };
        const Thing* const t = w_->thing(w_->focus());
        const vhbag::Row* const r = w_->row(w_->focus());
        const Thing* const h = carries ? w_->thing(w_->held()) : nullptr;
        if (carries) {
            if (!w_->dragging()) add(pad ? "A" : "Space", "Put here");
            else if (h && h->n > 1) add("Hold Shift", "Split");
            add(pad ? "B" : "Esc", "Cancel");
        }
        else if (w_->asks() != Window::NOTHING) {
            if (w_->asks() == Window::SPLIT || w_->yes()) add(pad ? "A" : "Enter", w_->asks() == Window::SPLIT ? "Take" : "Drop");
            add(pad ? "B" : "Esc", "Cancel");
        }
        else if (w_->typing()) add("Enter", "Done"), add("Esc", "Clear it");
        else {
            if (r) { if (!r->acts.empty()) add(pad ? "A" : "Enter", r->acts.front().text); }
            else if (pad) {
                if (t) add("A", "Options"), add("X", "Move it");
                if (g_->second) add("Y", "Other side");
                else if (t && !t->main.empty()) add("Y", t->main);
            } else {
                if (t && !t->main.empty()) add("Enter", t->main);
                if (t) add("Space", "Move it");
                if (g_->second) add("Y", "Other side");
                else if (t) add("1-6", "Quick place");
            }
            add(pad ? "LB RB" : "Q E", "Section");
            if (!pad && !r) add("R", "Sort");
            add(pad ? "B" : "Esc", "Close");
        }
        const float last = hintWide(all.back().first, all.back().second);  // the way out is always there
        for (size_t i = 0; i < all.size(); ++i) {
            const float w = hintWide(all[i].first, all[i].second);
            if (i + 1 < all.size() && x + w + 22.f + last > right) continue;
            x = hint(x, all[i].first, all[i].second);
        }
        const char* const why = h && w_->over().there() && !(w_->over() == w_->held()) ? w_->refuse(*h, w_->over(), h->n) : nullptr;
        if (why) {  // why it does not go there
            mark("warn", x, mid - 12.f, 24.f, k_.bad);
            const Rows rows = vhnote::lines(say(why), right - x - 33.f, kLeast, 2);
            put(rows, x + 33.f, mid - 12.f * static_cast<float>(rows.size()), kLeast, 24.f, k_.text);
        }
    }

    // ---- what lies over it
    void sheet(const Box& b, float radius = 18.f) const {
        vhscreen::soft::shadow(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, 22.f / kH);
        box(b, radius, full_.ground), ring(b, radius, 1.5f, k_.line);
    }
    void menu() const {
        const Box& b = g_->menu;
        const Thing* const t = w_->thing(w_->menuOf());
        const vhbag::Row* const r = w_->row(w_->menuOf());
        sheet(b);
        plain(say(t ? t->name : r ? r->name : ""), b.x + 24.f, b.y + 27.f, kLeast, full_.text2, 0, b.w - 48.f);
        const auto& lines = w_->menuLines();
        for (const Spot& s : g_->spots) {
            if (s.what != P_LINE) continue;
            const MenuLine& l = lines[static_cast<size_t>(s.slot.index)];
            const float mid = s.at.y + s.at.h / 2;
            const bool off = !l.why.empty(), on = w_->menuAt() == s.slot.index;
            if (on) box(s.at, 12.f, full_.chosen), ring(s.at, 12.f, 2.f, k_.accent);
            float x = s.at.x + 14.f;
            if (off) mark("lock", x, mid - 10.f, 20.f, full_.text3), x += 32.f;
            const std::string key = say(l.key);
            const float kw = key.empty() ? 0.f : wide(key, kLeast) + 22.f;
            plain(say(l.text), x, mid, 22.f, off ? full_.text3 : full_.text, 0, s.at.x + s.at.w - 14.f - kw - x);
            plain(key, s.at.x + s.at.w - 14.f, mid, kLeast, full_.text3, 2);
        }
    }
    void question() const {
        box({kCardX, kCardY, kCardW, kCardH}, 24.f, k_.light ? 0x20262B9Eu : 0x080B0D9Eu);
        const Box& b = g_->ask;
        const Thing* const t = w_->thing(w_->askedOf());
        if (!t) return;
        sheet(b);
        const float mid = b.x + b.w / 2;
        if (w_->asks() == Window::SPLIT) {
            plain(say("How many?"), mid, b.y + 44.f, 27.f, full_.text, 1);
            plain(say(t->name) + ", " + std::to_string(t->n), mid, b.y + 75.f, kLeast, full_.text2, 1, b.w - 40.f);
            plain(std::to_string(w_->amount()), mid, b.y + 134.f, 44.f, full_.text, 1);
            const Box s{b.x + 34.f, b.y + 172.f, b.w - 68.f, 8.f};
            box(s, 4.f, full_.track), box({s.x, s.y, std::max(8.f, s.w * static_cast<float>(w_->amount()) / static_cast<float>(t->n)), 8.f}, 4.f, k_.accent);
        } else {
            const Window::AskText q = w_->askText();
            float y = b.y + 28.f;
            for (const auto& l : q.title) plain(l, mid, y + 19.f, 27.f, full_.text, 1), y += 38.f;
            y += 8.f;
            for (const auto& l : q.sub) plain(l, mid, y + 13.f, kLeast, full_.text2, 1), y += 26.f;
        }
        for (const Spot& s : g_->spots) switch (s.what) {
            case P_LESS: case P_PLUS:
                box(s.at, 14.f, full_.card), ring(s.at, 14.f, 1.5f, k_.line);
                area({s.at.x + 17.f, s.at.y + 24.5f, 18.f, 3.f}, k_.text);
                if (s.what == P_PLUS) area({s.at.x + 24.5f, s.at.y + 17.f, 3.f, 18.f}, k_.text);
                break;
            case P_ONE: button(s.at, say("One"), false, false, false, false); break;
            case P_HALF: button(s.at, say("Half"), false, false, false, false); break;
            case P_NO: button(s.at, say("Cancel"), false, false, false, w_->asks() == Window::DROP && !w_->yes()); break;
            case P_YES: w_->asks() == Window::DROP ? button(s.at, say("Drop"), false, true, false, w_->yes()) : button(s.at, say("Take"), true, false, false, true); break;
            default: break;
        }
    }
    void ghost() const {  // what is on its way, at the pointer or beside the place that is chosen
        const Slot from = w_->held();
        const Thing* const t = from.there() ? w_->thing(from) : nullptr;
        if (!t) return;
        float x = w_->ghostX(), y = w_->ghostY();
        const Slot over = w_->over();
        if (!w_->dragging()) {
            const Spot* at = nullptr;
            for (const Spot& s : g_->spots) if (s.what == P_SLOT && s.slot == over) at = &s;
            if (!at) return;
            x = at->at.x + at->at.w / 2 + 18.f, y = at->at.y + at->at.h / 2 - 16.f;
        }
        tilted(x, y + 8.f, kSlotW + 10.f, kSlotH + 8.f, 18.f, 0x00000038u);
        tilted(x, y, kSlotW, kSlotH, 14.f, k_.accent), tilted(x, y, kSlotW - 4.f, kSlotH - 4.f, 12.f, full_.chosen);
        thingSign(t->icon, x - 36.f, y - 26.f, 72.f, full_.text);
        if (t->n > 1) plain(std::to_string(t->n), x + 44.f, y + 25.f, kLeast, full_.text, 2);
        if (over.there() && over != from) token(x + 36.f, y - 52.f, w_->refuse(*t, over, t->n) == nullptr);
    }
    void tilted(float cx, float cy, float w, float h, float r, uint32_t rgba) const {  // two degrees to the left
        if (!c_.poly) return area({cx - w / 2, cy - h / 2, w, h}, rgba);
        float p[64];
        int n = 0;
        constexpr float kCos = 0.99939083f, kSin = -0.0348995f;
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < 8; ++i) {
                const float a = (90.f * static_cast<float>(k) + 90.f * static_cast<float>(i) / 7.f) * 0.01745329f;
                const float x = (k == 0 || k == 3 ? 1.f : -1.f) * (w / 2 - r) + std::cos(a) * r, y = (k < 2 ? 1.f : -1.f) * (h / 2 - r) + std::sin(a) * r;
                p[n++] = (cx + x * kCos - y * kSin) / kW, p[n++] = (cy + x * kSin + y * kCos) / kH;
            }
        c_.poly(p, n / 2, rgba);
    }

    const Window* w_ = nullptr;
    const Shape* g_ = nullptr;
    const vhbag::Page* p_ = nullptr;
    vhscreen::Skin full_;  // the same colours on a ground nothing shines through
    mutable Stat was_;
    bool motion_ = true;
};

// FITTED: a canvas in the place of bagFit(). MOTION: the player's switch for motion in the menu.
template <class Colour> void paintBag(const vhscreen::Canvas& fitted, const Window& w, bool dark, Colour&& colour, float solid, bool motion, vhscreen::Picture picture) {
    const vhscreen::Skin full = dark ? vhpanel::deckSkin() : vhpanel::panelSkin(dark, colour);
    solid = vhscreen::SmallPainter::solidOf(solid, false, vhpanel::strong(full));
    BagPainter(fitted, vhpanel::seeThrough(full, solid), full, std::move(picture), solid, motion).draw(w);
}
}  // namespace vhbag
