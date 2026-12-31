// How the screens of our own look (screens_core.h): six looks out of one box of parts, in the menu's own colours.
//
//   shelf    groups at the left, the goods as cards, the basket with the total and the button to pay at the right
//   case     one thing large in the middle, the others at the left, its values against what you have at the right
//   mirror   all of it at the right side, so that your own figure stays in view
//   machine  a glass that says something, and few large keys under it
//   counter  a person and what they say at the left, what you want of them in the middle, their papers at the right
//   hall     a stage where a mod draws and moves things (screens_scene.h), a strip at the left, tabs over it and a bar of buttons under it
//
// The colours are the menu's: Dark, Light and High contrast, Classic and Studio, Standard and Slate (theme.h) all pass through skinOf().
// Everything is drawn in pixels of the 1920 x 1080 layout; the caller's canvas fits that into the window.
#pragma once
#include "panel_skin.h"
#include "screens_core.h"

namespace vhscreen {
using vhlaunchui::Canvas;
namespace soft = vhlaunchui;  // round shapes, rings, shadows of the launch screen (launch_look.h)

using vhpanel::contrast, vhpanel::panelSkin, vhpanel::seeThrough, vhpanel::Skin, vhpanel::skinOf, vhpanel::strong;
using vhnote::toneOf;
// The picture of a model or a thing, in parts of the canvas; false: there is none.
using Picture = std::function<bool(const std::string& what, float x, float y, float w, float h)>;

class Painter {
public:
    // SOLID: how solid the ground of a hall is, 0 to 1 (the player's row "How solid shop windows are"); the other full pages are solid.
    Painter(const Canvas& canvas, const Skin& skin, Picture picture, float solid = 1.f) : c_(canvas), k_(skin), picture_(std::move(picture)), air_(1.f - solid) {}

    void draw(const Screens& s) {
        const Def* const d = s.current();
        if (!d) return;
        s_ = &s, p_ = &s.page(), o_ = &s.plan(), d_ = d;
        if (d->look == HALL && p_->scene.there && p_->scene.deck()) {
            deck();
            if (s.receipt()) receipt();
            if (!s.asks().empty()) ask();
            return;
        }
        ground();
        head();
        if (o_->says.w > 0.f && d->look != HALL) says(o_->says);
        if (o_->groups.w > 0.f) groups();
        if (d->look == CASE) stage();
        if (d->look == HALL) {
            hall();
            if (o_->says.w > 0.f) says(o_->says);  // it lies on the ground of the list
        }
        if (d->look == MACHINE && o_->stage.w > 0.f) glass();
        if (o_->person.w > 0.f) person();
        for (int which = 0; which < 2; ++which) flow(which);
        if (o_->basket.w > 0.f) d->look == SHELF ? basket() : till();
        foot();
        if (s.receipt()) receipt();
        if (!s.asks().empty()) ask();
    }

protected:
    // ---- the parts
    void box(const Box& b, float radius, uint32_t rgba) const { if (b.w > 0.f && b.h > 0.f) soft::rounded(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, rgba); }
    void area(const Box& b, uint32_t rgba) const { c_.rect(b.x / kW, b.y / kH, b.w / kW, b.h / kH, rgba); }
    void surface(const Box& b, float radius, uint32_t fill, float lift = 10.f) const {
        if (k_.light) return ring(b, radius, 1.5f, k_.line), box({b.x + 1.5f, b.y + 1.5f, b.w - 3.f, b.h - 3.f}, radius - 1.5f, fill);
        soft::surface(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, fill, lift / kH);
    }
    void ring(const Box& b, float radius, float thick, uint32_t rgba) const { soft::ring(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, thick / kH, rgba); }
    void focus(const Box& b, float radius) const {
        if (airy()) ring({b.x - 8.f, b.y - 8.f, b.w + 16.f, b.h + 16.f}, radius + 8.f, 9.f, 0x06080EE0u);  // it has to be seen on a white beach too
        ring({b.x - 5.f, b.y - 5.f, b.w + 10.f, b.h + 10.f}, radius + 5.f, 3.f, k_.accent);
    }
    void text(const std::string& s, float x, float yMid, float size, uint32_t rgba, int align = 0, float width = 0.f) const {
        if (!s.empty()) soft::label(c_, s.c_str(), x / kW, yMid / kH, size / kH, rgba, align, width / kW);
    }
    float para(const std::string& s, float x, float y, float w, float size, float step, uint32_t rgba, size_t most, int align = 0) const {  // the first line's middle at Y
        for (const auto& l : vhnote::lines(s, w, size, most)) text(l, align == 1 ? x + w / 2 : x, y, size, rgba, align), y += step;
        return y;
    }
    void stroke(float x1, float y1, float x2, float y2, float thick, uint32_t rgba) const { soft::line(c_, x1 / kW, y1 / kH, x2 / kW, y2 / kH, thick / kH, rgba); }
    void round(float cx, float cy, float rx, float ry, float from, float to, uint32_t rgba) const {  // in degrees, clockwise from the right
        if (!c_.poly) return;
        constexpr int kN = 60;
        float p[2 * kN];
        for (int i = 0; i < kN; ++i) {
            const float a = (from + (to - from) * static_cast<float>(i) / static_cast<float>(kN - (to - from >= 360.f ? 0 : 1))) * 0.01745329f;
            p[2 * i] = (cx + std::cos(a) * rx) / kW, p[2 * i + 1] = (cy + std::sin(a) * ry) / kH;
        }
        c_.poly(p, kN, rgba);
    }
    static float wide(const std::string& s, float px) { return vhnote::wide(s, px); }
    bool isFocus(const Spot& s) const { const Spot* const f = s_->focus(); return f && f->what == s.what && f->index == s.index; }
    void chevron(float x, float y, float r, int dir, uint32_t rgba) const {
        const float s = static_cast<float>(dir) * r * 0.5f;
        stroke(x - s, y - r, x + s, y, 2.6f, rgba), stroke(x + s, y, x - s, y + r, 2.6f, rgba);
    }
    void pill(const std::string& s, float right, float yMid, float size, uint32_t fill, uint32_t ink) const {
        const float w = wide(s, size) + 22.f, h = size + 13.f;
        box({right - w, yMid - h / 2, w, h}, h / 2, fill), text(s, right - w / 2, yMid, size, ink, 1);
    }
    std::string place() const {  // "food" is a kind of place and "Ocean Drive" the name of one: only a name is shown
        const std::string& s = d_->place;
        return s.empty() || (s[0] >= 'a' && s[0] <= 'z') ? std::string() : s;
    }

    // A hall lets the game be seen: no ground over everything, only a denser patch behind words, as in the small windows (screens_small.h).
    bool airy() const { return d_->look == HALL && air_ > 0.f; }
    void patch(const Box& b, float radius, uint32_t rgba) const {  // one layer: a surface with a shadow would show it through itself
        if (!airy()) return surface(b, radius, rgba, 14.f);
        box(b, radius, soft::seen(rgba, static_cast<uint32_t>(std::lround((1.f - 0.22f * air_) * 255.f)))), ring(b, radius, 1.5f, soft::seen(k_.line, 0x90u));
    }

    // ---- ground, head and foot
    void ground() const {
        const Box& g = o_->panel;
        if (d_->look == MIRROR) {
            // over the edges of the layout as well: on a window that is not 16:9 there is something beside it
            for (int i = 4; i >= 1; --i) area({g.x - 7.f * static_cast<float>(i), -kH, kW + 7.f * static_cast<float>(i), 3 * kH}, 0x00000014u);
            area({g.x, -kH, kW, 3 * kH}, k_.ground);
            area({g.x, 0.f, g.w, kHead}, k_.bar);
            return;
        }
        if (airy()) return;
        area({0.f, 0.f, kW, kH}, k_.ground);
        area({0.f, 0.f, kW, kHead}, k_.bar);
        area({0.f, kHead, kW, 1.5f}, k_.line);
    }
    void head() const {
        const Box& g = o_->panel;
        const bool side = d_->look == MIRROR;
        const float x = g.x + (side ? 28.f : kEdge), mid = kHead / 2;
        const uint32_t sign = (d_->colour << 8) | 0xFFu;
        const Box tile{x, mid - 30.f, 60.f, 60.f};
        const std::string right = say(p_->right), title = say(p_->title.empty() ? d_->name : p_->title);
        const std::string sub = say(!p_->sub.empty() ? p_->sub : s_->depth() > 1 && !p_->title.empty() ? d_->name : place());
        const float end = g.x + g.w - (side ? 28.f : kEdge), rw = right.empty() ? 0.f : std::min(420.f, wide(right, 24.f));
        const float room = end - x - 84.f - rw - (rw > 0.f ? 30.f : 0.f);
        if (airy()) {
            patch({x - 12.f, mid - 42.f, 116.f + std::min(room, std::max(wide(title, 33.f), wide(sub, 20.f))), 84.f}, 22.f, k_.bar);
            if (rw > 0.f) patch({end - rw - 22.f, mid - 27.f, rw + 44.f, 54.f}, 18.f, k_.bar);
        }
        if (s_->depth() > 1) {
            box(tile, 16.f, k_.raised), chevron(tile.x + 30.f, mid, 11.f, -1, k_.accent);
        } else {
            box(tile, 16.f, sign);
            vhphone::Phone::sign(c_, d_->icon, tile.x + 30.f, mid, 17.f, contrast(sign, 0xFFFFFFFFu) >= 2.2 ? 0xFFFFFFFFu : 0x10181CFFu);
        }
        text(title, x + 80.f, sub.empty() ? mid : mid - 13.f, 33.f, k_.text, 0, room);
        text(sub, x + 80.f, mid + 21.f, 20.f, k_.text2, 0, room);
        text(right, end, mid, 24.f, k_.text, 2, rw + 1.f);
    }
    void keyHint(float& x, const char* key, const char* what, float end) const {
        const std::string k = say(key), w = say(what);
        const float kw = std::max(34.f, wide(k, 18.f) + 20.f), ww = wide(w, 19.f);
        if (x + kw + 10.f + ww > end) return;
        box({x, kFoot + 17.f, kw, 32.f}, 8.f, k_.raised), ring({x, kFoot + 17.f, kw, 32.f}, 8.f, 1.5f, k_.line);
        text(k, x + kw / 2, kFoot + 33.f, 18.f, k_.text, 1), text(w, x + kw + 10.f, kFoot + 33.f, 19.f, k_.text2);
        x += kw + ww + 38.f;
    }
    void foot() const {
        const Box& g = o_->panel;
        const bool side = d_->look == MIRROR;
        if (airy()) patch({g.x + kEdge - 16.f, kFoot + 8.f, g.w - 2.f * kEdge + 32.f, kH - kFoot - 16.f}, 16.f, k_.bar);
        else area({g.x, kFoot, side ? kW : g.w, kH - kFoot + (side ? kH : 0.f)}, k_.bar);
        if (!side && !airy()) area({g.x, kFoot, g.w, 1.5f}, k_.line);
        timeLine(g.x, kFoot - 4.f, g.w);
        const std::string said = say(s_->said());
        float x = g.x + (side ? 28.f : kEdge);
        const float last = g.x + g.w - (side ? 28.f : kEdge);
        const char* const away = s_->depth() > 1 ? "Back" : "Leave";
        const float end = last - wide(say("Esc"), 18.f) - 20.f - 10.f - wide(say(away), 19.f) - 38.f;  // how to leave is always there
        if (!said.empty()) {  // in place of the keys: above them it lay on the button to pay (seen in the game on 2026-12-25)
            const uint32_t k = s_->saidBad() ? k_.warn : k_.good;
            const Box b{x - 8.f, kFoot + 5.f, end - x - 6.f, kH - kFoot - 10.f};
            const auto rows = vhnote::lines(said, b.w - 32.f, 21.f, 2);
            box(b, 12.f, k_.raised), ring(b, 12.f, 2.f, k);
            float y = b.y + b.h / 2 - 12.f * static_cast<float>(rows.size() - 1);
            for (const auto& row : rows) text(row, b.x + b.w / 2, y, 21.f, k, 1, b.w - 24.f), y += 24.f;
            x = end;
            keyHint(x, "Esc", away, last + 1.f);
            return;
        }
        const Spot* const f = s_->focus();
        const Item* const i = f && f->what == S_ITEM ? &p_->items[static_cast<size_t>(f->index)] : nullptr;
        const bool grid = f && o_->form[f->area == A_SECOND] == F_CARD;
        if (i && (i->counts || i->kind == Item::STEP)) {
            if (i->button() || i->kind == Item::STEP) keyHint(x, "Enter", "Choose", end);
            else keyHint(x, "Enter", "One more", end);
            keyHint(x, grid ? "+ -" : "< >", "Change it", end);
        } else if (f) keyHint(x, "Enter", f->what == S_PAY ? "Pay" : "Choose", end);
        if (numbered(d_->look) && std::any_of(o_->spots.begin(), o_->spots.end(), [](const Spot& s) { return s.number > 0; })) keyHint(x, "1 - 9", "Straight to it", end);
        if (!p_->groups.empty()) keyHint(x, "Q E", "Other group", end);
        keyHint(x, "Esc", away, last + 1.f);
        if (!side) text("VINC\xC3\x98", last, kFoot + 33.f, 18.f, k_.text3, 2);
    }
    void says(const Box& b) const {
        box(b, 16.f, k_.card);
        const std::string name = say(p_->person.name);
        const float nw = name.empty() ? 0.f : std::min(260.f, wide(name, 22.f)) + 18.f;
        text(name, b.x + 22.f, b.y + b.h / 2, 22.f, k_.accent, 0, 260.f);
        if (d_->look != HALL) return text(say(p_->person.says), b.x + 22.f + nw, b.y + b.h / 2, 22.f, k_.text2, 0, b.w - 44.f - nw);
        const size_t n = std::max<size_t>(1, vhnote::lines(say(p_->person.says), b.w - 44.f - kNameWide, 22.f, 4).size());
        para(say(p_->person.says), b.x + 22.f + kNameWide, b.y + b.h / 2 - static_cast<float>(n - 1) * 15.f, b.w - 44.f - kNameWide, 22.f, 30.f, k_.text2, 4);
    }
    void groups() const {
        for (const Spot& s : o_->spots) {
            if (s.what != S_GROUP || !s.shown) continue;
            const Group& g = p_->groups[static_cast<size_t>(s.index)];
            const bool on = s.index == s_->group();
            const std::string right = say(g.right);
            const float mid = s.at.y + s.at.h / 2;
            box(s.at, 14.f, on ? k_.chosen : k_.card);
            if (o_->tabs) {
                if (on) box({s.at.x + 16.f, s.at.y + s.at.h - 5.f, s.at.w - 32.f, 4.f}, 2.f, k_.accent);
                const float rw = right.empty() ? 0.f : wide("  " + right, 20.f);
                text(say(g.text), s.at.x + (s.at.w - rw) / 2, mid, 22.f, on ? k_.text : k_.text2, 1, s.at.w - 30.f - rw);
                text(right, s.at.x + s.at.w - 16.f, mid, 20.f, k_.text3, 2);
            } else {
                if (on) box({s.at.x, s.at.y + 12.f, 5.f, s.at.h - 24.f}, 2.5f, k_.accent);
                const float rw = right.empty() ? 0.f : wide(right, 20.f) + 12.f;
                text(say(g.text), s.at.x + 22.f, mid, 23.f, on ? k_.text : k_.text2, 0, s.at.w - 40.f - rw);
                text(right, s.at.x + s.at.w - 18.f, mid, 20.f, k_.text3, 2);
            }
            if (isFocus(s)) focus(s.at, 14.f);
        }
    }

    // ---- items
    void flow(int which) const {
        const Flow& f = o_->flow[which];
        if (f.rows.empty()) return;
        if (d_->look == HALL && p_->scene.there) return;
        for (const Spot& s : o_->spots)
            if (s.what == S_ITEM && s.shown && s.area != A_BASKET && (s.area == A_SECOND) == (which == 1)) item(s, o_->form[which]);
        if (const auto pull = s_->drag(); pull.index >= 0) {
            const Spot *from = nullptr, *to = nullptr;
            for (const Spot& s : o_->spots) {
                if (s.what != S_ITEM || !s.shown || s.area == A_BASKET || (s.area == A_SECOND) != (which == 1)) continue;
                if (s.index == pull.index) from = &s;
                if (s.index == pull.over) to = &s;
            }
            if (from) box(from->at, 14.f, 0x00000088u);
            if (to) ring(to->at, 14.f, 4.f, k_.accent);
            if (from) {
                Spot at = *from;
                at.at.x = std::clamp(at.at.x + pull.dx, 0.f, kW - at.at.w), at.at.y = std::clamp(at.at.y + pull.dy, 0.f, kH - at.at.h);
                item(at, o_->form[which]);
            }
        }
        const int n = static_cast<int>(f.rows.size());
        if (f.first > 0 || f.last + 1 < n) {  // more than is in view
            const float x = f.at.x + f.at.w + 9.f, all = std::max(1.f, f.all());
            const float a = f.rows[static_cast<size_t>(f.first)].top / all, b = (f.rows[static_cast<size_t>(f.last)].top + f.rows[static_cast<size_t>(f.last)].h) / all;
            box({x, f.at.y, 5.f, f.at.h}, 2.5f, k_.track), box({x, f.at.y + a * f.at.h, 5.f, std::max(30.f, (b - a) * f.at.h)}, 2.5f, k_.text3);
        }
    }
    void item(const Spot& s, int form) const {
        const Item& i = p_->items[static_cast<size_t>(s.index)];
        if (i.kind == kEmpty) return nothing(s.at, i, isFocus(s));
        if (form == F_CARD && i.thing()) card(s, i);
        else if (form == F_THUMB && i.thing()) thumb(s, i);
        else if (form == F_KEY && i.kind != Item::SECTION) key(s, i);
        else plain(s, i, form);
        if (i.focus() && isFocus(s)) focus(s.at, form == F_CARD && i.thing() ? 18.f : 14.f);
    }
    // Nothing here, refused, closed (kEmpty).
    uint32_t toneOfEmpty(const Item& i) const { return i.tone == vhnote::T_PLAIN || i.tone == vhnote::T_QUIET ? k_.accent : toneOf(k_, i.tone); }
    void emptySign(const Box& b, const Item& i) const {
        const float r = kEmptyDisc / 2, cx = b.x + b.w / 2, cy = b.y + 26.f + r;
        const uint32_t k = toneOfEmpty(i);
        box({cx - r, cy - r, 2 * r, 2 * r}, r, (k & 0xFFFFFF00u) | 0x38u), ring({cx - r, cy - r, 2 * r, 2 * r}, r, 1.5f, (k & 0xFFFFFF00u) | 0x90u);
        vhphone::Phone::sign(c_, i.sign >= 0 ? i.sign : d_->icon, cx, cy, 19.f, k);
    }
    void nothing(const Box& b, const Item& i, bool on) const {
        const EmptyShape o = emptyOf(i, b.w);
        const float mid = b.x + b.w / 2;
        emptySign(b, i);
        float y = b.y + 26.f + kEmptyDisc + 18.f + o.step / 2;
        for (const auto& r : o.name) text(r, mid, y, o.px, k_.text, 1), y += o.step;
        y += 14.f - o.step / 2;
        for (const auto& r : o.sub) text(r, mid, y, 21.f, k_.text2, 1), y += 28.f;
        if (o.button <= 0.f) return;
        const Box at = emptyButton(o, b);
        box(at, 15.f, k_.raised), ring(at, 15.f, 1.5f, k_.line), text(say(i.word.empty() ? "Go on" : i.word), mid, at.y + at.h / 2, 24.f, i.refusal().empty() ? k_.text : k_.text3, 1, at.w - 24.f);
        if (on) focus(at, 15.f);
    }
    // How much time a question still has: a thin line at the top of the foot.
    void timeLine(float x, float y, float w) const {
        const float left = s_->timeLeft();
        if (left < 0.f) return;
        area({x, y, w, 4.f}, k_.track), area({x, y, w * left, 4.f}, left < 0.2f ? k_.warn : k_.accent);
    }
    // A picture on a quiet ground of its own shape (the libraries' tiles are 16 by 9), or the sign of the place.
    void image(const std::string& what, const Box& b, float half) const {
        box(b, 12.f, k_.light ? k_.chosen : 0x0C1216FFu);
        const float w = std::min(b.w, b.h * 16.f / 9.f), h = w * 9.f / 16.f;
        const Box at{b.x + (b.w - w) / 2, b.y + (b.h - h) / 2, w, h};
        if (!what.empty() && picture_ && picture_(what, at.x / kW, at.y / kH, at.w / kW, at.h / kH)) return;
        vhphone::Phone::sign(c_, d_->icon, b.x + b.w / 2, b.y + b.h / 2, half, k_.light ? 0x8A969CFFu : 0x5C6C76FFu);
    }
    float price(const Item& i, float x, float yMid, float size, int align, float width) const {  // the price, and the old one crossed out; its width
        const std::string now = say(i.price), old = say(i.oldPrice);
        const float nw = std::min(width, wide(now, size));
        text(now, x, yMid, size, !i.refusal().empty() ? k_.text3 : old.empty() ? k_.text : k_.good, align, width);
        if (old.empty()) return nw;
        const float os = size * 0.74f, ow = wide(old, os), ox = align == 2 ? x - nw - 10.f - ow : x + nw + 10.f;
        if (nw + 10.f + ow > width) return nw;
        text(old, ox, yMid + 1.f, os, k_.text3), stroke(ox - 2.f, yMid + 2.f, ox + ow + 2.f, yMid, 2.f, k_.text3);
        return nw + 10.f + ow;
    }
    void stepper(int index, const std::string& value, bool on) const {
        for (const Spot& s : o_->spots) {
            if (s.index != index || (s.what != S_MINUS && s.what != S_PLUS) || !s.shown) continue;
            const bool plus = s.what == S_PLUS;
            const float cx = s.at.x + s.at.w / 2, cy = s.at.y + s.at.h / 2;
            box(s.at, 12.f, plus && on ? k_.accent : k_.track);
            const uint32_t k = plus && on ? k_.ink : k_.text;
            stroke(cx - 8.f, cy, cx + 8.f, cy, 2.8f, k);
            if (plus) stroke(cx, cy - 8.f, cx, cy + 8.f, 2.8f, k);
            if (plus) for (const Spot& m : o_->spots) if (m.what == S_MINUS && m.index == index) {
                const float from = m.at.x + m.at.w;
                text(value, (from + s.at.x) / 2, cy, 23.f, k_.text, 1, s.at.x - from - 8.f);
            }
        }
    }
    void card(const Spot& s, const Item& i) const {
        const Box& b = s.at;
        const bool off = !i.refusal().empty(), on = i.count > 0;
        surface(b, 18.f, on ? k_.chosen : k_.card);
        float y = b.y + 14.f;
        if (!i.picture.empty()) {
            const Box p{b.x + 12.f, b.y + 12.f, b.w - 24.f, 142.f};
            image(i.picture, p, 30.f), y = p.y + p.h + 10.f;
        }
        if (!i.tag.empty()) {
            const std::string t = say(i.tag);
            pill(t, b.x + b.w - 22.f, b.y + 36.f, 17.f, k_.accent, k_.ink);
        }
        const bool tagged = !i.tag.empty() && i.picture.empty();
        text(say(i.text), b.x + 18.f, y + 15.f, 23.f, off ? k_.text3 : k_.text, 0, b.w - 36.f - (tagged ? wide(say(i.tag), 17.f) + 30.f : 0.f));
        text(off ? say(i.refusal()) : say(i.sub), b.x + 18.f, y + 43.f, 18.f, off ? k_.warn : k_.text2, 0, b.w - 36.f);
        const float mid = b.y + b.h - 37.f;
        price(i, b.x + 18.f, mid, 27.f, 0, b.w - 36.f - (i.counts && !off ? 160.f : 0.f));
        stepper(s.index, std::to_string(std::max(0, i.count)), true);
        if (!i.counts && !i.right.empty()) text(say(i.right), b.x + b.w - 18.f, mid, 19.f, toneOf(k_, i.tone == vhnote::T_PLAIN ? vhnote::T_QUIET : i.tone), 2, b.w * 0.45f);
    }
    void thumb(const Spot& s, const Item& i) const {
        const Box& b = s.at;
        const bool off = !i.refusal().empty(), big = d_->look == CASE && s_->big() == s.index;
        box(b, 14.f, big || i.count > 0 ? k_.chosen : k_.card);
        if (big) box({b.x, b.y + 14.f, 5.f, b.h - 28.f}, 2.5f, k_.accent);
        float x = b.x + 18.f;
        if (!i.picture.empty()) {
            image(i.picture, {b.x + 14.f, b.y + 9.f, 107.f, b.h - 18.f}, 18.f), x = b.x + 136.f;
            if (s.number) box({b.x + 14.f, b.y + b.h - 35.f, 26.f, 26.f}, 7.f, k_.track), text(std::to_string(s.number), b.x + 27.f, b.y + b.h - 22.f, 17.f, k_.text, 1);
        } else if (s.number) digit(b.x + 34.f, b.y + b.h / 2, s.number), x = b.x + 62.f;
        const std::string tag = say(i.tag);
        const float tw = tag.empty() ? 0.f : wide(tag, 16.f) + 30.f, steps = i.counts && !off ? 172.f : 0.f, end = b.x + b.w - 16.f - steps;
        const bool two = d_->look != MIRROR || i.sub.empty();  // the price under the name, or beside it
        if (!tag.empty()) pill(tag, end, b.y + 28.f, 16.f, k_.accent, k_.ink);
        float room = end - x - tw;
        if (!two && tag.empty()) room -= std::min(150.f, wide(say(i.price), 23.f)) + 14.f;
        text(say(i.text), x, b.y + 28.f, 23.f, off ? k_.text3 : k_.text, 0, room);
        if (off) text(say(i.refusal()), x, b.y + 58.f, 18.f, k_.warn, 0, end - x);
        else if (two) price(i, x, b.y + 58.f, 21.f, 0, end - x - (i.right.empty() ? 0.f : 130.f)), text(say(i.right), end, b.y + 58.f, 18.f, toneOf(k_, i.tone == vhnote::T_PLAIN ? vhnote::T_QUIET : i.tone), 2, 124.f);
        else price(i, end, tag.empty() ? b.y + 28.f : b.y + 60.f, 23.f, 2, 220.f), text(say(i.sub), x, b.y + 58.f, 18.f, k_.text2, 0, end - x - (tag.empty() ? 0.f : 150.f));
        if (steps > 0.f) stepper(s.index, std::to_string(std::max(0, i.count)), true);
    }
    void digit(float cx, float cy, int n) const { box({cx - 16.f, cy - 16.f, 32.f, 32.f}, 9.f, k_.track), text(std::to_string(n), cx, cy, 19.f, k_.text, 1); }
    void key(const Spot& s, const Item& i) const {  // a large key of a machine
        const Box& b = s.at;
        const bool off = !i.refusal().empty(), main = isFocus(s) && !off && !i.danger;  // the one that Enter presses
        const float mid = b.y + b.h / 2;
        surface(b, 18.f, main ? k_.accent : k_.card, 14.f);
        if (i.danger && !off) ring(b, 18.f, 2.f, k_.bad);
        float x = b.x + 26.f;
        if (s.number) {
            box({b.x + 20.f, mid - 20.f, 40.f, 40.f}, 11.f, main ? k_.ink : k_.track);
            text(std::to_string(s.number), b.x + 40.f, mid, 23.f, main ? k_.accent : k_.text, 1), x = b.x + 80.f;
        }
        const bool step = i.kind == Item::STEP || i.counts;
        const std::string right = say(step ? "" : !i.price.empty() ? i.price : i.right), sub = off ? say(i.refusal()) : say(i.sub);
        const float rw = right.empty() ? 0.f : std::min(200.f, wide(right, 27.f)), end = b.x + b.w - 26.f - (step && !off ? 292.f : rw > 0.f ? rw + 16.f : 0.f);
        const uint32_t ink = off ? k_.text3 : main ? k_.ink : i.danger ? k_.bad : k_.text;
        text(say(i.text), x, sub.empty() ? mid : mid - 15.f, 28.f, ink, 0, end - x);
        text(sub, x, mid + 21.f, 19.f, off ? k_.warn : main ? k_.ink : k_.text2, 0, end - x);
        text(right, b.x + b.w - 26.f, mid, 27.f, off ? k_.text3 : main ? k_.ink : toneOf(k_, i.tone), 2, 200.f);
        if (step && !off) stepper(s.index, i.counts ? std::to_string(std::max(0, i.count)) : say(i.right), isFocus(s));
    }
    void plain(const Spot& s, const Item& i, int form) const {  // the kinds of the phone's pages, larger
        const Box& b = s.at;
        const float mid = b.y + b.h / 2;
        const bool off = !i.refusal().empty(), on = i.focus() && isFocus(s), glass = form == F_INFO && d_->look == MACHINE;
        switch (i.kind) {
            case Item::HEAD:
                text(say(i.text), b.x + 4.f, b.y + 20.f, 21.f, k_.text2, 0, b.w - 8.f);
                text(say(i.right), b.x + 4.f, b.y + 62.f, 50.f, toneOf(k_, i.tone), 0, b.w - 8.f);
                text(say(i.sub), b.x + 4.f, b.y + (i.right.empty() ? 52.f : 108.f), 20.f, k_.text2, 0, b.w - 8.f);
                return;
            case Item::SECTION: return text(say(i.text), b.x + 4.f, b.y + b.h - 16.f, 20.f, k_.accent, 0, b.w - 8.f);
            case Item::TEXT: return void(para(say(i.text), b.x + 4.f, b.y + 18.f, b.w - 8.f, 22.f, 31.f, i.tone ? toneOf(k_, i.tone) : k_.text2, 16));
            case Item::BAR: return bar({b.x + 4.f, b.y, b.w - 8.f, b.h}, say(i.text), say(i.right), i.value, -1.f, i.tone ? toneOf(k_, i.tone) : k_.accent);
            case Item::CHART: return chart(b, i);
            case Item::CARD: return paper(b, i);
            case Item::BUTTON: {
                box(b, 16.f, off || i.danger ? k_.card : k_.accent);
                if (off || i.danger) ring(b, 16.f, 2.f, off ? k_.line : k_.bad);
                const uint32_t ink = off ? k_.text3 : i.danger ? k_.bad : k_.ink;
                const std::string right = say(!i.price.empty() ? i.price : i.right), sub = off ? say(i.refusal()) : say(i.sub);
                const float left = b.x + (s.number ? 68.f : 24.f), rw = right.empty() ? 0.f : std::min(180.f, wide(right, 24.f)) + 14.f;
                if (s.number) box({b.x + 18.f, mid - 17.f, 34.f, 34.f}, 9.f, off || i.danger ? k_.track : k_.ink), text(std::to_string(s.number), b.x + 35.f, mid, 20.f, off || i.danger ? k_.text : k_.accent, 1);
                text(say(i.text), left, sub.empty() ? mid : mid - 13.f, 25.f, ink, 0, b.x + b.w - 24.f - left - rw);
                text(sub, left, mid + 17.f, 18.f, off ? k_.warn : ink, 0, b.x + b.w - 24.f - left - rw);
                text(right, b.x + b.w - 24.f, mid, 24.f, ink, 2, 180.f);
                return;
            }
            default: break;
        }
        const bool line = !i.focus() && (glass || form == F_INFO || form == F_ROW);  // only to be read: no surface that looks like a button
        if (!line) box(b, 14.f, on ? k_.chosen : k_.card);
        else area({b.x + 4.f, b.y + b.h + 4.f, b.w - 8.f, 1.5f}, k_.line);
        float x = b.x + (line ? 4.f : 22.f);
        const float end = b.x + b.w - (line ? 4.f : 22.f);
        if (s.number) digit(b.x + 36.f, mid, s.number), x = b.x + 68.f;
        const std::string value = say(!i.price.empty() ? i.price : i.right), sub = off ? say(i.refusal()) : say(i.sub);
        const bool step = (i.kind == Item::STEP && i.act >= 0) || i.counts;
        const float arrow = !step && !i.open.empty() && (!off || (i.act < 0 && i.why.empty())) ? 26.f : 0.f, vw = value.empty() ? 0.f : std::min(wide(value, 23.f), b.w * 0.5f);
        const float room = end - x - (step && !off ? 292.f - 22.f : arrow + (vw > 0.f ? vw + 18.f : 0.f));
        text(say(i.text), x, sub.empty() ? mid : mid - 14.f, 24.f, off ? k_.text3 : i.danger ? k_.bad : i.tone == vhnote::T_QUIET ? k_.text2 : k_.text, 0, room);
        text(sub, x, mid + 17.f, 18.f, off ? k_.warn : k_.text2, 0, room);
        if (step && !off) return stepper(s.index, i.counts ? std::to_string(std::max(0, i.count)) : value, on);
        text(value, end - arrow, mid, 23.f, off ? k_.text3 : i.tone && !i.danger ? toneOf(k_, i.tone) : k_.text2, 2, b.w * 0.5f);
        if (arrow > 0.f) chevron(end - 7.f, mid, 8.f, 1, on ? k_.accent : k_.text3);
    }
    void bar(const Box& b, const std::string& name, const std::string& right, float value, float was, uint32_t colour) const {
        const float r = right.empty() ? 0.f : wide(right, 20.f) + 14.f, y = b.y + 38.f, h = 12.f;
        text(name, b.x, b.y + 16.f, 21.f, k_.text, 0, b.w - r), text(right, b.x + b.w, b.y + 16.f, 20.f, k_.text2, 2);
        const float v = std::clamp(value, 0.f, 1.f);
        box({b.x, y, b.w, h}, h / 2, k_.track);
        if (was < 0.f) { if (v > 0.005f) box({b.x, y, std::max(h, b.w * v), h}, h / 2, colour); return; }
        // against what you have: the shared part in the quiet colour, what it is better or worse in its own
        const float w = std::clamp(was, 0.f, 1.f), low = std::min(v, w), high = std::max(v, w);
        if (high > 0.005f) box({b.x, y, std::max(h, b.w * high), h}, h / 2, v >= w ? k_.good : k_.bad);
        if (low > 0.005f) box({b.x, y, std::max(h, b.w * low), h}, h / 2, high - low < 0.005f ? k_.accent : k_.text2);
        const float at = b.x + b.w * w;
        area({std::clamp(at - 1.5f, b.x, b.x + b.w - 3.f), y - 5.f, 3.f, h + 10.f}, k_.text);
    }
    void chart(const Box& b, const Item& i) const {
        box(b, 16.f, k_.card);
        text(say(i.text), b.x + 20.f, b.y + 26.f, 20.f, k_.text2, 0, b.w * 0.6f), text(say(i.right), b.x + b.w - 20.f, b.y + 26.f, 22.f, toneOf(k_, i.tone), 2);
        const size_t n = i.points.size();
        if (n < 2) return;
        const auto [lo, hi] = std::minmax_element(i.points.begin(), i.points.end());
        const float low = *lo, span = std::max(1e-4f, *hi - *lo), left = b.x + 20.f, across = b.w - 40.f, base = b.y + b.h - 20.f, up = b.h - 74.f;
        for (int g = 0; g < 3; ++g) area({left, base - up * static_cast<float>(g) / 2, across, 1.5f}, k_.line);
        const auto at = [&](size_t k) { return std::pair<float, float>{left + across * static_cast<float>(k) / static_cast<float>(n - 1), base - up * (i.points[k] - low) / span}; };
        for (size_t k = 1; k < n; ++k) { const auto a = at(k - 1), e = at(k); stroke(a.first, a.second, e.first, e.second, 3.4f, i.tone == vhnote::T_PLAIN ? k_.accent : toneOf(k_, i.tone)); }
    }
    void paper(const Box& b, const Item& i) const {  // a licence, a contract: what it is, whose, whether it counts, its fields
        const bool loud = i.tone == vhnote::T_WARN || i.tone == vhnote::T_BAD;
        const uint32_t k = loud ? toneOf(k_, i.tone) : k_.accent;
        surface(b, 16.f, k_.raised);
        box({b.x, b.y, 7.f, b.h}, 3.5f, k);
        const std::string mark = say(i.right);
        const float mw = mark.empty() ? 0.f : wide(mark, 18.f) + 30.f;
        text(say(i.text), b.x + 26.f, b.y + 30.f, 24.f, k_.text, 0, b.w - 52.f - mw);
        if (!mark.empty()) pill(mark, b.x + b.w - 20.f, b.y + 30.f, 18.f, k, loud ? k_.ground : k_.ink);
        text(say(i.sub), b.x + 26.f, b.y + 66.f, 20.f, k_.text2, 0, b.w - 52.f);
        const float cw = (b.w - 52.f) / 2;
        for (size_t f = 0; f < i.fields.size() && f < 8; ++f) {
            const float x = b.x + 26.f + cw * static_cast<float>(f % 2), y = b.y + 104.f + 58.f * static_cast<float>(f / 2);
            text(say(i.fields[f].first), x, y, 17.f, k_.text3, 0, cw - 14.f), text(say(i.fields[f].second), x, y + 24.f, 21.f, k_.text, 0, cw - 14.f);
        }
    }

    // ---- what only one look has
    void stage() const {  // a case: the thing it is about, large
        const Box& b = o_->stage;
        surface(b, 22.f, k_.card, 16.f);
        const int big = s_->big();
        if (big < 0) return;
        const Item& i = p_->items[static_cast<size_t>(big)];
        const float w = b.w - 48.f, h = std::min(w * 9.f / 16.f, b.h * 0.56f);
        image(i.picture, {b.x + 24.f, b.y + 24.f, w, h}, 76.f);
        if (!i.tag.empty()) pill(say(i.tag), b.x + b.w - 44.f, b.y + 56.f, 20.f, k_.accent, k_.ink);
        float y = b.y + 24.f + h + 44.f;
        text(say(i.text), b.x + 32.f, y, 38.f, k_.text, 0, b.w - 64.f), y += 50.f;
        price(i, b.x + 32.f, y, 34.f, 0, b.w - 64.f), y += 44.f;
        const Spot* take = nullptr;
        for (const Spot& s : o_->spots) if (s.what == S_TAKE) take = &s;
        y = para(say(i.sub), b.x + 32.f, y, b.w - 64.f, 22.f, 31.f, k_.text2, take || !i.refusal().empty() ? 2 : 3);
        if (take) {
            box(take->at, 16.f, k_.accent);
            text(say(i.act >= 0 && !i.price.empty() ? "Buy" : "Choose"), take->at.x + take->at.w / 2, take->at.y + take->at.h / 2, 26.f, k_.ink, 1, take->at.w - 24.f);
            if (isFocus(*take)) focus(take->at, 16.f);
        }
        if (!i.refusal().empty()) para(say(i.refusal()), b.x + 32.f, y + 6.f, b.w - 64.f, 22.f, 31.f, k_.warn, 2);
        if (o_->bars.w > 0.f) {
            const Box& r = o_->bars;
            surface(r, 18.f, k_.card);
            const bool against = std::any_of(i.bars.begin(), i.bars.end(), [](const Bar& a) { return a.was >= 0.f; });
            text(say(against ? "Against what you have" : "What it can do"), r.x + 24.f, r.y + 30.f, 20.f, k_.accent, 0, r.w - 48.f);
            float at = r.y + 52.f;
            for (size_t n = 0; n < i.bars.size() && n < 7; ++n, at += 56.f) {
                const Bar& a = i.bars[n];
                const int by = a.was < 0.f ? 0 : static_cast<int>(std::lround((a.value - a.was) * 100.f));
                bar({r.x + 24.f, at, r.w - 48.f, 56.f}, say(a.name), a.was < 0.f ? "" : by == 0 ? say("the same") : (by > 0 ? "+" : "") + std::to_string(by), a.value, a.was, k_.accent);
            }
        }
    }
    // A card of glass over the game. The head and the foot are the menu's: whose it is, the parts as slanted tabs, how it stands, the way out, the keys.
    void deck() const {
        const Box &g = o_->panel, &m = o_->stage;
        const auto lit = [&](float a) { return soft::seen(k_.accent, static_cast<uint32_t>(std::lround(a * 255.f))); };
        const float foot = m.y + m.h;
        box(g, 24.f, soft::seen(k_.ground, static_cast<uint32_t>(std::lround((0.62f + 0.38f * (1.f - air_)) * 255.f))));
        area({g.x + 24.f, m.y - 6.f, g.w - 48.f, 1.5f}, lit(0.35f)), area({g.x + 24.f, foot, g.w - 48.f, 1.5f}, lit(0.35f));
        ring(g, 24.f, 2.f, lit(0.6f));
        text("VINC\xC3\x98", g.x + 28.f, g.y + 40.f, 34.f, k_.text);
        text(say(p_->title.empty() ? d_->name : p_->title), g.x + 28.f, g.y + 74.f, 19.f, k_.accent, 0, 180.f);
        for (const Spot& s : o_->spots) {
            if (!s.shown) continue;
            if (s.what == S_GROUP) {
                const Group& t = p_->groups[static_cast<size_t>(s.index)];
                const bool on = s.index == s_->group();
                slanted(s.at, 8.f, on ? lit(0.10f) : k_.card, on ? lit(0.38f) : k_.card);
                if (on) area({s.at.x, s.at.y + s.at.h - 4.f, s.at.w, 4.f}, k_.accent);
                text(say(t.text), s.at.x + s.at.w / 2 + 4.f, s.at.y + s.at.h / 2, 22.f, on ? k_.text : k_.text2, 1, s.at.w - 24.f);
                if (isFocus(s)) focus(s.at, 10.f);
            } else if (s.what == S_LEAVE) {
                const float cx = s.at.x + s.at.w / 2, cy = s.at.y + s.at.h / 2;
                box(s.at, 14.f, k_.card), ring(s.at, 14.f, 1.5f, k_.line);
                const vhhall::Artist pen(c_, 0.f, 0.f);
                pen.stroke(cx - 8.f, cy - 8.f, cx + 8.f, cy + 8.f, 2.6f, k_.text), pen.stroke(cx - 8.f, cy + 8.f, cx + 8.f, cy - 8.f, 2.6f, k_.text);
                if (isFocus(s)) focus(s.at, 14.f);
            }
        }
        if (const float w = deckPill(*p_); w > 0.f) {
            const Box b{g.x + g.w - 82.f - w, g.y + 29.f, w, 42.f};
            const uint32_t dot = p_->scene.deckTone == vhnote::T_BAD ? k_.bad : p_->scene.deckTone == vhnote::T_WARN ? k_.warn : p_->scene.deckTone == vhnote::T_GOOD ? k_.good : k_.text3;
            box(b, 21.f, k_.card), ring(b, 21.f, 1.5f, k_.line), round(b.x + 21.f, b.y + 21.f, 6.f, 6.f, 0.f, 360.f, dot);
            text(say(p_->right), b.x + 37.f, b.y + 21.f, 20.f, k_.text, 0, w - 50.f);
        }
        vhhall::Artist(c_, m.x, m.y, picture_).draw(p_->scene, s_->sceneMs(), s_->now());
        for (const Spot& s : o_->spots) {
            if (s.what != S_ITEM || !s.shown) continue;
            const Item& i = p_->items[static_cast<size_t>(s.index)];
            if (!i.bare) tile(s, i);
            else if (isFocus(s)) ring({s.at.x - 4.f, s.at.y - 4.f, s.at.w + 8.f, s.at.h + 8.f}, 14.f, 2.5f, k_.accent);
        }
        if (const auto pull = s_->drag(); pull.index >= 0)
            for (const Spot& s : o_->spots) if (s.what == S_ITEM && s.index == pull.over) ring(s.at, 12.f, 3.f, k_.good);
        const float y = foot + kDeckFoot / 2;
        if (const std::string said = say(s_->said()); !said.empty()) return text(said, g.x + g.w / 2, y, 21.f, s_->saidBad() ? k_.warn : k_.good, 1, g.w - 60.f);
        const Spot* const f = s_->focus();
        const Item* const i = f && f->what == S_ITEM ? &p_->items[static_cast<size_t>(f->index)] : nullptr;
        float x = g.x + 28.f;
        const float end = g.x + g.w - 28.f;
        const auto key = [&](const char* k, const char* what) {
            const std::string a = say(k), b = say(what);
            const float kw = std::max(34.f, wide(a, 18.f) + 20.f), ww = wide(b, 19.f);
            if (x + kw + 10.f + ww > end) return;
            box({x, y - 16.f, kw, 32.f}, 8.f, k_.raised), ring({x, y - 16.f, kw, 32.f}, 8.f, 1.5f, k_.line);
            text(a, x + kw / 2, y, 18.f, k_.text, 1), text(b, x + kw + 10.f, y, 19.f, k_.text2), x += kw + ww + 38.f;
        };
        key("Enter", "Choose");
        if (i && i->kind == Item::STEP) key("< >", "Change it");
        if (!p_->groups.empty()) key("Q E", "Other group");
        key("Esc", s_->depth() > 1 ? "Back" : "Close");
    }
    void slanted(const Box& b, float lean, uint32_t top, uint32_t low) const {
        if (!c_.poly) return area(b, low);
        const float p[8] = {(b.x + lean) / kW, b.y / kH, (b.x + b.w + lean) / kW, b.y / kH, (b.x + b.w) / kW, (b.y + b.h) / kH, b.x / kW, (b.y + b.h) / kH};
        if (c_.blend && top != low) c_.blend(p, 4, top, low, 0.f, b.y / kH, 0.f, (b.y + b.h) / kH);
        else c_.poly(p, 4, low);
    }
    void hall() const {
        const Box& r = o_->rail;
        patch(r, 22.f, k_.card);
        float y = r.y + 16.f;
        if (p_->rail.there) {  // a small picture of the house: its sign over the town at night, in the colours of the shop
            const Box sky{r.x + 16.f, y, r.w - 32.f, 132.f};
            const uint32_t own = (d_->colour << 8) | 0xFFu;
            soft::roundedBlend(c_, sky.x / kW, sky.y / kH, sky.w / kW, sky.h / kH, 14.f / kH, 0x12182CFFu, vhhall::shade(own, 0.45f));
            for (int i = 0; i < 9; ++i) {
                const float w = 22.f + static_cast<float>(i * 37 % 17), h = 26.f + static_cast<float>(i * 53 % 46), x = sky.x + 8.f + static_cast<float>(i) * 28.f;
                area({x, sky.y + sky.h - h - 6.f, w, h}, 0x0B1018FFu);
                for (int k = 0; k < 4; ++k) if ((i * 7 + k * 5) % 3) area({x + 4.f + static_cast<float>(k % 2) * 9.f, sky.y + sky.h - h + 2.f + static_cast<float>(k / 2) * 11.f, 4.f, 5.f}, k % 2 ? 0xF7C94890u : 0x4FF0C070u);
            }
            area({sky.x + 8.f, sky.y + sky.h - 6.f, sky.w - 16.f, 2.f}, k_.accent);
            const vhhall::Artist hand(c_, 0.f, 0.f);
            hand.sign(p_->rail.sign.empty() ? "spade" : p_->rail.sign, sky.x + sky.w / 2, sky.y + 52.f, 32.f, 0xF6F2E6FFu);
            y += sky.h + 26.f;
            text(say(p_->rail.title), r.x + 20.f, y, 25.f, k_.text, 0, r.w - 40.f), y += 27.f;
            text(say(p_->rail.sub), r.x + 20.f, y, 17.f, k_.text2, 0, r.w - 40.f), y += 24.f;
            area({r.x + 20.f, y, r.w - 40.f, 1.5f}, k_.line), y += 22.f;
            for (const Line& l : p_->rail.lines) {
                const std::string right = say(l.right);
                const float rw = wide(right, 20.f) + 12.f;
                text(say(l.text), r.x + 20.f, y, 19.f, k_.text2, 0, r.w - 40.f - rw), text(right, r.x + r.w - 20.f, y, 20.f, l.count ? k_.good : k_.text, 2), y += 33.f;
            }
        }
        // under a scene: dark in every palette, so that a mod can draw with the same colours everywhere
        if (!p_->scene.there) patch(o_->stage, 22.f, k_.bar);
        else if (airy()) box(o_->stage, 22.f, soft::seen(0x0B1217FFu, static_cast<uint32_t>(std::lround((1.f - air_) * 255.f))));
        else surface(o_->stage, 22.f, 0x0B1217FFu, 14.f);
        if (p_->scene.there) {
            vhhall::Artist(c_, o_->stage.x, o_->stage.y, picture_).draw(p_->scene, s_->sceneMs(), s_->now());
            ring(o_->stage, 22.f, 1.5f, k_.line);
        }
        for (const Spot& s : o_->spots) {
            if (s.what != S_ITEM || !s.shown || (!p_->scene.there && s.area != A_BASKET)) continue;
            const Item& i = p_->items[static_cast<size_t>(s.index)];
            if (s.area == A_FIRST && i.bare) {  // as wide as high and large: a round button
                if (isFocus(s)) focus(s.at, std::fabs(s.at.w - s.at.h) < 1.f && s.at.w > 120.f ? s.at.w / 2.f : 12.f);
                continue;
            }
            tile(s, i);
        }
    }
    void tile(const Spot& s, const Item& i) const {  // a button of a hall
        const Box& b = s.at;
        const bool off = !i.refusal().empty(), on = i.tone == vhnote::T_GOOD, step = i.kind == Item::STEP;
        const uint32_t fill = off ? k_.card : i.main ? k_.accent : on ? k_.chosen : k_.raised, ink = off ? k_.text3 : i.main ? k_.ink : i.danger ? k_.bad : k_.text;
        box(b, 14.f, fill);
        if (!i.main || off) ring(b, 14.f, 1.5f, on && !off ? k_.accent : k_.line);
        const float mid = b.y + b.h / 2, big = i.main ? 27.f : s.area == A_BASKET ? 21.f : 23.f;
        float x = b.x + 18.f;
        if (s.number) text(std::to_string(s.number), b.x + 13.f, b.y + 15.f, 14.f, i.main && !off ? k_.ink : k_.text3, 1);
        const std::string sub = off ? say(i.refusal()) : say(i.sub), right = step ? "" : say(i.right);
        const float rw = right.empty() ? 0.f : wide(right, 21.f) + 16.f, room = b.w - 36.f - rw - (step && !off ? 210.f : 0.f);
        const bool middle = right.empty() && !step && s.area != A_BASKET;
        const float at = middle ? b.x + b.w / 2 : x;
        text(say(i.text), at, sub.empty() ? mid : mid - 12.f, big, ink, middle ? 1 : 0, room);
        text(sub, at, mid + 17.f, 17.f, off ? k_.warn : i.main ? k_.ink : k_.text2, middle ? 1 : 0, room);
        text(right, b.x + b.w - 18.f, mid, 21.f, off ? k_.text3 : i.main ? k_.ink : k_.text2, 2);
        if (step && !off) stepper(s.index, say(i.right), isFocus(s));
        if (i.focus() && isFocus(s)) focus(b, 14.f);
    }
    void glass() const {
        surface(o_->stage, 22.f, k_.bar, 14.f);
        ring(o_->stage, 22.f, 2.f, k_.line);
    }
    void person() const {
        const Box& b = o_->person;
        surface(b, 22.f, k_.card, 14.f);
        const float cx = b.x + b.w / 2, cy = b.y + 176.f;
        const uint32_t skin = k_.track;
        round(cx, cy, 126.f, 126.f, 0.f, 360.f, k_.accent), round(cx, cy, 122.f, 122.f, 0.f, 360.f, k_.chosen);
        round(cx, cy - 30.f, 41.f, 41.f, 0.f, 360.f, skin);
        // the shoulders: a half round, and under it the part of the ground that is still round
        round(cx, cy + 93.f, 79.f, 68.f, 180.f, 360.f, skin), round(cx, cy, 122.f, 122.f, 49.6f, 130.4f, skin);
        text(say(p_->person.name), cx, b.y + 344.f, 32.f, k_.text, 1, b.w - 60.f);
        text(say(place()), cx, b.y + 382.f, 20.f, k_.text3, 1, b.w - 60.f);
        if (!p_->person.says.empty()) {
            const size_t most = static_cast<size_t>(std::max(1.f, (b.h - 476.f + 2.f) / 35.f + 0.01f));
            const std::string words = say(p_->person.says);
            const size_t n = vhnote::lines(words, b.w - 100.f, 25.f, most).size();
            const Box bubble{b.x + 26.f, b.y + 416.f, b.w - 52.f, 36.f + static_cast<float>(n) * 35.f};
            box(bubble, 18.f, k_.chosen);
            para(words, bubble.x + 24.f, bubble.y + 35.f, b.w - 100.f, 25.f, 35.f, k_.text, most);
        }
    }

    // ---- the basket
    const Spot* paySpot() const { for (const Spot& s : o_->spots) if (s.what == S_PAY) return &s; return nullptr; }
    void payButton() const {
        const Spot* const s = paySpot();
        if (!s) return;
        const Basket& k = p_->basket;
        const bool off = !k.why.empty() || !k.pays;
        box(s->at, 16.f, off ? k_.track : k_.accent);
        text(say(k.button.empty() ? "Pay" : k.button), s->at.x + s->at.w / 2, s->at.y + s->at.h / 2, 26.f, off ? k_.text3 : k_.ink, 1, s->at.w - 24.f);
        if (isFocus(*s)) focus(s->at, 16.f);
    }
    int things() const { int n = 0; for (const Line& l : p_->basket.lines) n += std::max(1, l.count); return n; }
    std::string counted() const {
        const int n = things();
        return n == 0 ? say("Nothing in it yet") : n == 1 ? say("1 thing") : say(std::to_string(n) + " things");
    }
    void lines(const std::vector<Line>& all, float x, float y, float w, float floor, float step, float size, uint32_t ink, uint32_t quiet) const {
        const size_t room = static_cast<size_t>(std::max(1.f, (floor - y) / step)), n = all.size() <= room ? all.size() : room - 1;
        for (size_t i = 0; i < n; ++i, y += step) {
            const Line& l = all[i];
            const std::string right = say(l.right), count = l.count > 1 ? std::to_string(l.count) + " x " : "";
            const float rw = right.empty() ? 0.f : wide(right, size) + 16.f;
            const std::string words = count + say(l.text), sub = say(l.sub);
            const float ww = wide(words, size), sw = sub.empty() ? 0.f : wide(sub, size * 0.84f) + 12.f;
            text(words, x, y + step / 2, size, ink, 0, w - rw - (ww + sw > w - rw ? 0.f : sw));
            if (sw > 0.f && ww + sw <= w - rw) text(sub, x + ww + 12.f, y + step / 2, size * 0.84f, quiet);
            text(right, x + w, y + step / 2, size, quiet, 2);
        }
        if (n < all.size()) text(say("and " + std::to_string(all.size() - n) + " more"), x, y + step / 2, size, quiet, 0, w);
    }
    void basket() const {
        const Box& b = o_->basket;
        const Basket& k = p_->basket;
        surface(b, 22.f, k_.card, 14.f);
        vhphone::Phone::sign(c_, vhphone::I_BAG, b.x + 44.f, b.y + 42.f, 15.f, k_.accent);
        text(say("Basket"), b.x + 72.f, b.y + 42.f, 27.f, k_.text, 0, b.w - 250.f), text(counted(), b.x + b.w - 24.f, b.y + 42.f, 19.f, k_.text3, 2, 170.f);
        area({b.x + 24.f, b.y + 76.f, b.w - 48.f, 1.5f}, k_.line);
        const float low = b.y + b.h - (k.why.empty() ? 172.f : 208.f);
        lines(k.lines, b.x + 24.f, b.y + 88.f, b.w - 48.f, low - 8.f, 42.f, 21.f, k_.text, k_.text2);
        area({b.x + 24.f, low, b.w - 48.f, 1.5f}, k_.line);
        text(say("Total"), b.x + 24.f, low + 38.f, 24.f, k_.text2), text(say(k.total), b.x + b.w - 24.f, low + 38.f, 34.f, k_.text, 2, b.w - 170.f);
        if (!k.why.empty()) text(say(k.why), b.x + 24.f, low + 82.f, 19.f, k_.warn, 0, b.w - 48.f);
        payButton();
    }
    void till() const {  // the basket of the other looks: one line with the total and the button
        const Box& b = o_->basket;
        const Basket& k = p_->basket;
        surface(b, 18.f, k_.card, 14.f);
        const float room = b.w - 48.f - (paySpot() ? 276.f : 0.f), x = b.x + 26.f;
        text(k.lines.empty() ? say("Total") : counted(), x, b.y + 32.f, 20.f, k_.text2, 0, room);
        text(say(k.total), x, k.why.empty() ? b.y + 80.f : b.y + 70.f, 40.f, k_.text, 0, room);
        if (!k.why.empty()) text(say(k.why), x, b.y + 108.f, 18.f, k_.warn, 0, room);
        payButton();
    }

    // ---- what lies over everything
    void shade() const {
        const Box& g = o_->panel;
        if (d_->look == MIRROR) area({g.x, -kH, kW, 3 * kH}, 0x04070AB0u);
        else area({0.f, 0.f, kW, kH}, 0x04070AB0u);
    }
    void button(const Spot& s, const char* words, bool on, bool main, bool danger) const {
        box(s.at, 16.f, main ? danger ? k_.bad : k_.accent : k_.raised);
        if (!main) ring(s.at, 16.f, 2.f, k_.line);
        text(say(words), s.at.x + s.at.w / 2, s.at.y + s.at.h / 2, 25.f, main ? danger ? k_.ground : k_.ink : k_.text, 1, s.at.w - 20.f);
        if (on) focus(s.at, 16.f);
    }
    void ask() const {
        shade();
        const auto text_ = vhnote::lines(say(s_->asks()), 600.f, 27.f, 6);
        const float tall = 180.f + static_cast<float>(text_.size()) * 38.f, top = 606.f - tall + 108.f;
        const Box b{Screens::kMidX - 344.f, top, 688.f, tall};
        surface(b, 26.f, k_.card, 26.f);
        if (s_->asksDanger()) ring(b, 26.f, 2.5f, k_.bad);
        float y = top + 56.f;
        for (const auto& l : text_) text(l, Screens::kMidX, y, 27.f, k_.text, 1), y += 38.f;
        for (const Spot& s : s_->spots()) button(s, s.what == S_YES ? "Confirm" : "Cancel", s_->asksYes() == (s.what == S_YES), s.what == S_YES, s_->asksDanger());
    }
    void receipt() const {
        shade();
        const Receipt& r = p_->receipt;
        const uint32_t paper = 0xF4F1E8FFu, ink = 0x23292CFFu, quiet = 0x5F686BFFu;  // paper is paper in every skin
        const Box b{Screens::kMidX - 270.f, 130.f, 540.f, 816.f};
        surface(b, 20.f, paper, 26.f);
        vhphone::Phone::sign(c_, d_->icon, Screens::kMidX, b.y + 52.f, 20.f, ink);
        text(say(r.title.empty() ? "Receipt" : r.title), Screens::kMidX, b.y + 104.f, 30.f, ink, 1, b.w - 80.f);
        text(say(place().empty() ? d_->name : place()), Screens::kMidX, b.y + 138.f, 19.f, quiet, 1, b.w - 80.f);
        for (float x = b.x + 40.f; x < b.x + b.w - 40.f; x += 14.f) area({x, b.y + 168.f, 8.f, 2.f}, quiet), area({x, b.y + 560.f, 8.f, 2.f}, quiet);
        lines(r.lines, b.x + 40.f, b.y + 184.f, b.w - 80.f, b.y + 552.f, 40.f, 21.f, ink, ink);
        text(say("Total"), b.x + 40.f, b.y + 596.f, 26.f, ink), text(say(r.total), b.x + b.w - 40.f, b.y + 596.f, 32.f, ink, 2, b.w - 220.f);
        para(say(r.text), b.x + 40.f, b.y + 640.f, b.w - 80.f, 19.f, 26.f, quiet, 2, 1);
        for (const Spot& s : s_->spots())
            if (s.what == S_RECEIPT) box(s.at, 16.f, ink), text(say("OK"), s.at.x + s.at.w / 2, s.at.y + s.at.h / 2, 25.f, paper, 1, s.at.w - 20.f);
    }

    const Canvas& c_;
    const Skin& k_;
    float air_ = 0.f;
    Picture picture_;
    const Screens* s_ = nullptr;
    const Page* p_ = nullptr;
    const Plan* o_ = nullptr;
    const Def* d_ = nullptr;
};

}  // namespace vhscreen
