// How the two small windows of a mod's screen look (2026-12-26): the card at the right side and the strip along the bottom. The game goes on
// being seen beside them. Where everything stands is worked out in screens_plan.h; here the same measures are asked for again and drawn.
//
//   the card    a surface with round corners: head, groups, the page, a foot with the keys
//   the strip   no surface of its own: a breath of dark towards the bottom, and the parts stand on that
//
// The game stays visible through both (the user, 2026-12-26: what covers the game disturbs). The ground is thin, SOLID says how thin; behind
// words lies a denser patch, only as large as they are, and the words have a shadow. The rest of the picture is never made darker. Over a menu
// of the game that is still open behind it a window is nearly solid: two texts through each other cannot be read.
//
// paintScreen() draws whichever of the three the open screen has, the full page (screens_look.h) among them; fitOf() is the matching place in
// the window. Both are for everybody who draws one: the menu, the preview and the test.
#pragma once
#include "screens_look.h"

namespace vhscreen {

class SmallPainter : public Painter {
public:
    SmallPainter(const Canvas& canvas, const Skin& skin, Picture picture, float solid) : Painter(canvas, skin, std::move(picture)), solid_(solid) {}
    static constexpr float kOver = 0.93f, kStrong = vhpanel::kStrong;  // at least: over a menu of the game; in High contrast
    static float solidOf(float asked, bool over, bool strong) { return std::clamp(std::max(asked, over ? kOver : strong ? kStrong : 0.f), 0.f, 1.f); }

    void draw(const Screens& s) {
        const Def* const d = s.current();
        if (!d) return;
        s_ = &s, p_ = &s.page(), o_ = &s.plan(), d_ = d, card_ = s.window() == W_CARD;
        if (s.receipt() && card_) return paper();  // it takes the card's place
        ground();
        head();
        if (o_->says.w > 0.f) saying();
        if (o_->groups.w > 0.f) tabs();
        if (o_->aside.w > 0.f) field(o_->aside);
        if (o_->stage.w > 0.f) d->look == MACHINE ? field(o_->stage) : large();
        for (int which = 0; which < 2; ++which) list(which);
        if (o_->about.w > 0.f) about();
        if (o_->basket.w > 0.f) d->look == SHELF || !card_ ? side() : till();
        foot();
        if (!s.said().empty()) told();
        if (s.receipt()) dim(), paper();
        if (!s.asks().empty()) dim(), question();
    }

protected:  // the inventory (bag_look.h) is made of the same parts
    using Rows = small::Rows;

    // ---- the parts
    float put(const Rows& rows, float x, float y, float px, float step, uint32_t rgba, int align = 0) const {  // from the top Y; the bottom
        for (const auto& r : rows) text(r, x, y + step / 2, px, rgba, align), y += step;
        return y;
    }
    // A surface with words on it: what the game may still be seen through. Buttons and marks are solid.
    uint32_t patch(uint32_t c) const { return c == k_.card || c == k_.bar || c == k_.chosen || c == k_.ground ? vhlaunchui::seen(c, static_cast<uint32_t>(std::lround(vhpanel::dense(solid_) * 255.f))) : c; }
    bool thin() const { return solid_ < 0.9f; }
    void behind(const Box& b, float radius = 14.f) const { if (thin() || !card_) box(b, radius, patch(k_.bar)); }  // words that stand on the ground itself
    void text(const std::string& s, float x, float yMid, float size, uint32_t rgba, int align = 0, float width = 0.f) const {
        if (thin() && rgba != k_.ink) Painter::text(s, x + 1.5f, yMid + 1.5f, size, k_.light ? 0xFFFFFFA0u : 0x000000B0u, align, width);
        Painter::text(s, x, yMid, size, rgba, align, width);
    }
    void field(const Box& b, float radius = 18.f) const {  // a darker part of the ground
        box(b, radius, patch(k_.bar));
        if (bright()) ring(b, radius, 1.5f, k_.line);
    }
    bool bright() const { return k_.light || strong(k_) || contrast(k_.card, k_.bar) < 1.06; }  // the surfaces alone do not tell the parts apart: lines do
    void plate(const Box& b, float radius, uint32_t rgba) const {
        box(b, radius, patch(rgba));
        if (bright()) ring(b, radius, 1.5f, k_.line);
    }
    void marked(const Box& b, float radius) const {
        if (thin()) ring({b.x - 5.f, b.y - 5.f, b.w + 10.f, b.h + 10.f}, radius + 5.f, 7.f, k_.light ? 0xFFFFFFC0u : 0x000000A0u);  // on a beach the accent alone is lost
        ring({b.x - 3.f, b.y - 3.f, b.w + 6.f, b.h + 6.f}, radius + 3.f, 3.f, k_.accent);
    }
    void caps(const Box& b, float radius, bool top, uint32_t rgba) const {  // round at one end only
        if (!c_.poly) return area(b, rgba);
        float p[64];
        const float x = b.x / kW, y = b.y / kH, w = b.w / kW, h = b.h / kH, ry = radius / kH, rx = radius / kW;
        int n = 0;
        if (top) {
            p[n++] = x + w, p[n++] = y + h, p[n++] = x, p[n++] = y + h;
            n += soft::arc(p + n, x + rx, y + ry, rx, ry, 180.f, 270.f, 8), n += soft::arc(p + n, x + w - rx, y + ry, rx, ry, 270.f, 360.f, 8);
        } else {
            n += soft::arc(p + n, x + w - rx, y + h - ry, rx, ry, 0.f, 90.f, 8), n += soft::arc(p + n, x + rx, y + h - ry, rx, ry, 90.f, 180.f, 8);
            p[n++] = x, p[n++] = y, p[n++] = x + w, p[n++] = y;
        }
        c_.poly(p, n / 2, rgba);
    }
    void ground() const {
        const Box& g = o_->panel;
        if (!card_) {
            const uint32_t none = k_.ground & 0xFFFFFF00u;
            soft::vblend(c_, 0.f, (g.y - 80.f) / kH, 1.f, 1.f - (g.y - 80.f) / kH, none, none | static_cast<uint32_t>(std::lround(solid_ * 250.f)));
            return;
        }
        const uint32_t fill = vhlaunchui::seen(k_.ground, static_cast<uint32_t>(std::lround(solid_ * 255.f)));
        if (!thin()) soft::shadow(c_, g.x / kW, g.y / kH, g.w / kW, g.h / kH, 24.f / kH, 22.f / kH);  // through a thin ground it would be seen itself
        caps({g.x, g.y, g.w, g.h - small::kFootH}, 24.f, true, fill);
        caps(o_->foot, 24.f, false, patch(k_.bar));
        if (bright()) area({g.x, o_->foot.y, g.w, 1.5f}, k_.line);
        ring(g, 24.f, bright() ? 2.f : 1.5f, bright() ? k_.line : vhlaunchui::seen(k_.line, 0x90u));
    }
    void head() const {
        const HeadShape& h = o_->head;
        const float cx = h.tile.x + h.tile.w / 2, cy = h.tile.y + h.tile.h / 2;
        const float words = std::max(small::widest(h.title, h.px), small::widest(h.sub, small::kLeast)), top = std::min(h.tile.y, h.text.y) - 6.f;
        behind({h.tile.x - 6.f, top, h.text.x + words + 20.f - h.tile.x, std::max(h.tile.y + h.tile.h, h.text.y + h.text.h) + 6.f - top}, 18.f);
        plate(h.tile, 15.f, k_.chosen);
        if (s_->depth() > 1) chevron(cx, cy, 10.f, -1, k_.accent);
        else vhphone::Phone::sign(c_, d_->icon, cx, cy, 15.f, k_.accent);
        put(h.sub, h.text.x, put(h.title, h.text.x, h.text.y, h.px, h.px * 1.2f, k_.text), small::kLeast, 26.f, k_.text2);
        if (h.right.w > 0.f) plate(h.right, 14.f, k_.bar), text(say(p_->right), h.right.x + h.right.w / 2, h.right.y + h.right.h / 2, 22.f, k_.text, 1, h.right.w - 20.f);
    }
    void saying() const {
        const Box& b = o_->says;
        const float px = card_ ? small::kTextPx : 24.f, step = card_ ? small::kTextStep : 33.f, left = b.x + (card_ ? 20.f : 0.f);
        const small::Saying q = small::sayingOf(p_->person, b.w - (card_ ? 40.f : 0.f), px);
        if (card_) field(b, 16.f);
        else behind({b.x - 14.f, b.y - 5.f, small::widest(q.rows, px) + 28.f, b.h + 10.f});
        float y = b.y + (card_ ? 12.f : 0.f) + step / 2;
        const std::string name = say(p_->person.name), head = p_->person.says.empty() ? name : name + ": ";
        for (size_t n = 0; n < q.rows.size(); ++n, y += step) {
            const std::string& row = q.rows[n];
            if (n || name.empty() || row.size() < name.size() || row.compare(0, name.size(), name) != 0) { text(row, left, y, px, k_.text); continue; }
            text(row.substr(0, std::min(row.size(), head.size())), left, y, px, k_.accent);
            if (row.size() > head.size()) text(row.substr(head.size()), left + q.name, y, px, k_.text);
        }
    }
    void tabs() const {
        for (const Spot& s : o_->spots) {
            if (s.what != S_GROUP || !s.shown) continue;
            const float mid = s.at.y + s.at.h / 2;
            if (s.more) { behind(s.at); chevron(s.at.x + s.at.w / 2, mid, 9.f, s.more, k_.accent); if (isFocus(s)) marked(s.at, 14.f); continue; }
            const Group& g = p_->groups[static_cast<size_t>(s.index)];
            const bool on = s.index == s_->group();
            const std::string right = say(g.right);
            if (!on) behind(s.at);
            if (on) plate(s.at, 14.f, k_.chosen), box({s.at.x + 14.f, s.at.y + s.at.h - 4.f, s.at.w - 28.f, 3.f}, 1.5f, k_.accent);
            const float rw = right.empty() ? 0.f : wide(right, 20.f) + 12.f;
            text(say(g.text), s.at.x + 18.f, mid, 23.f, on ? k_.accent : k_.text2, 0, s.at.w - 36.f - rw);
            text(right, s.at.x + s.at.w - 18.f, mid, 20.f, k_.text3, 2);
            if (isFocus(s)) marked(s.at, 14.f);
        }
    }

    // ---- what is on the page
    void list(int which) const {
        const Flow& f = o_->flow[which];
        if (f.rows.empty()) return;
        for (const Spot& s : o_->spots)
            if (s.what == S_ITEM && s.shown && (s.area == A_SECOND) == (which == 1)) one(s, o_->form[which]);
        const int n = static_cast<int>(f.rows.size());
        if (f.first <= 0 && f.last + 1 >= n) return;
        const float x = f.at.x + f.at.w + 7.f, all = std::max(1.f, f.all());  // more than is in view
        const float a = f.rows[static_cast<size_t>(f.first)].top / all, b = (f.rows[static_cast<size_t>(f.last)].top + f.rows[static_cast<size_t>(f.last)].h) / all;
        if (thin()) box({x - 3.f, f.at.y - 3.f, 12.f, f.at.h + 6.f}, 6.f, patch(k_.bar));
        box({x, f.at.y, 6.f, f.at.h}, 3.f, k_.track), box({x, f.at.y + a * f.at.h, 6.f, std::max(24.f, (b - a) * f.at.h)}, 3.f, k_.accent);
    }
    void one(const Spot& s, int form) const {
        const Item& i = p_->items[static_cast<size_t>(s.index)];
        const int as = small::formOf(i, form);
        if (as == F_GOOD) good(s, i);
        else if (as == F_TILE) tile(s, i);
        else if (i.kind == kEmpty) nothing(s.at, i, isFocus(s));
        else if (as == F_READ) read(s, i);
        else line(s, i, as == F_BRIEF);
        if (i.focus() && i.kind != kEmpty && isFocus(s)) marked(s.at, as == F_GOOD ? 16.f : 14.f);
    }
    void nothing(const Box& b, const Item& i, bool on) const {  // as Painter::nothing, readable over the game
        const EmptyShape o = emptyOf(i, b.w);
        const float mid = b.x + b.w / 2, top = b.y + 26.f + kEmptyDisc + 18.f, words = std::max(small::widest(o.name, o.px), small::widest(o.sub, 21.f));
        if (!inField(b)) behind({mid - std::max(words, kEmptyDisc) / 2 - 24.f, b.y + 10.f, std::max(words, kEmptyDisc) + 48.f, o.h - 20.f}, 18.f);
        emptySign(b, i);
        put(o.sub, mid, put(o.name, mid, top, o.px, o.step, k_.text, 1), 21.f, 28.f, k_.text2, 1);
        if (o.button > 0.f) press(emptyButton(o, b), say(i.word.empty() ? "Go on" : i.word), false, false, !i.refusal().empty(), on);
    }
    void frame(const std::string& what, const Box& b, float half) const {  // a picture, or the sign of the place
        box(b, 10.f, k_.light ? k_.chosen : 0x17222FFFu);
        const float w = std::min(b.w, b.h * 16.f / 9.f), h = w * 9.f / 16.f;
        if (!what.empty() && picture_ && picture_(what, (b.x + (b.w - w) / 2) / kW, (b.y + (b.h - h) / 2) / kH, w / kW, h / kH)) return;
        vhphone::Phone::sign(c_, d_->icon, b.x + b.w / 2, b.y + b.h / 2, half, k_.light ? 0x8A969CFFu : 0x6B7C86FFu);
    }
    void lockSign(float cx, float cy) const {
        soft::ring(c_, (cx - 6.f) / kW, (cy - 12.f) / kH, 12.f / kW, 16.f / kH, 6.f / kH, 2.4f / kH, k_.warn), box({cx - 9.f, cy - 2.f, 18.f, 13.f}, 3.f, k_.warn);
    }
    void steps(const Spot& s, const Item& i) const { stepper(s.index, small::stepValue(i), isFocus(s)); }
    void badge(float x, float mid, int n, uint32_t fill, uint32_t ink) const { box({x, mid - 16.f, 32.f, 32.f}, 9.f, fill), text(std::to_string(n), x + 16.f, mid, 20.f, ink, 1); }
    void line(const Spot& s, const Item& i, bool brief) const {
        const Box& b = s.at;
        const bool plain = small::readOnly(i), off = !i.refusal().empty(), button = i.kind == Item::BUTTON && !off && !i.danger, shown = brief && s_->big() == s.index;
        const small::LineShape l = small::lineOf(i, b.w, numbered(d_->look) && !plain && s.area == (d_->look == MACHINE ? A_SECOND : A_FIRST) && !(d_->look == CASE && !brief), plain, brief);
        if (plain && !inField(b)) behind({b.x - 4.f, b.y, b.w + 8.f, b.h}, 12.f);
        if (plain) area({b.x + 4.f, b.y + b.h + 3.f, b.w - 8.f, 1.5f}, vhlaunchui::seen(k_.line, bright() ? 0xFFu : 0x70u));
        else plate(b, 14.f, isFocus(s) || shown ? k_.chosen : k_.card);
        if (!plain && i.danger && !off) ring(b, 14.f, 1.5f, k_.bad);
        const float mid = b.y + (b.h - (l.stepUnder ? 54.f : 0.f)) / 2;
        const float digits = b.x + l.pad;
        if (s.number) badge(digits - 4.f, mid, s.number, k_.track, k_.text);
        if (l.pic > 0.f) frame(i.picture, {b.x + l.pic, mid - small::kLinePic * 9.f / 32.f, small::kLinePic, small::kLinePic * 9.f / 16.f}, 15.f);
        const uint32_t ink = off ? k_.text3 : isFocus(s) || shown ? k_.text : i.danger ? k_.bad : i.tone == vhnote::T_QUIET ? k_.text2 : button ? k_.accent : k_.text;  // on the blue of the chosen one only white can be read
        const float x = b.x + l.left;
        float y = mid - (small::tall(l.name, 30.f) + small::tall(l.sub, 26.f) + (l.under ? small::tall(l.value, 28.f) : 0.f)) / 2;
        y = put(l.name, x, y, 24.f, 30.f, ink), y = put(l.sub, x, y, small::kLeast, 26.f, off ? k_.warn : k_.text2);
        if (small::stepper(i)) return steps(s, i);
        const float arrow = small::leads(i) ? 26.f : 0.f, end = b.x + b.w - l.pad;
        const uint32_t value = off ? k_.text3 : i.tone && !i.danger ? toneOf(k_, i.tone) : !i.price.empty() || plain ? k_.text : k_.text2;
        if (l.under) put(l.value, x, y, 22.f, 28.f, value);
        else if (!l.value.empty()) text(l.value[0], end - arrow, mid, 22.f, value, 2);
        if (arrow > 0.f) chevron(end - 7.f, mid, 8.f, 1, isFocus(s) ? k_.accent : k_.text3);
    }
    void good(const Spot& s, const Item& i) const {
        const Box& b = s.at;
        const small::GoodShape g = small::goodOf(i, b.w);
        const bool off = !i.refusal().empty(), shown = d_->look == CASE && s_->big() == s.index;
        plate(b, 16.f, isFocus(s) || shown || i.count > 0 ? k_.chosen : k_.card);
        float y = b.y + g.tag;
        if (g.pic > 0.f) frame(i.picture, {b.x + 6.f, b.y + 6.f, b.w - 12.f, g.pic - 6.f}, 26.f), y = b.y + g.pic;
        if (!i.tag.empty()) {
            const std::string t = say(i.tag);
            const float px = small::sizeFor(t, b.w - 44.f, small::kLeast, 17.f), w = wide(t, px) + 22.f;
            pill(t, g.pic > 0.f ? b.x + b.w - 12.f : b.x + 14.f + w, b.y + 28.f, px, k_.accent, k_.ink);
        }
        if (s.number && g.pic > 0.f) badge(b.x + 12.f, b.y + 28.f, s.number, k_.track, k_.text);
        y = put(g.name, b.x + 14.f, y + 12.f, 23.f, 28.f, off ? k_.text3 : k_.text);
        put(g.right, b.x + 14.f, y, small::kLeast, 26.f, toneOf(k_, i.tone == vhnote::T_PLAIN ? vhnote::T_QUIET : i.tone));
        const float mid = b.y + b.h - 29.f - (g.stepUnder ? 46.f : 0.f);
        text(say(i.price), b.x + 14.f, mid, g.price, off ? k_.text3 : i.oldPrice.empty() ? k_.text : k_.good);
        if (small::stepper(i)) stepper(s.index, std::to_string(std::max(0, i.count)), isFocus(s) || i.count > 0);
        else if (!i.lock.empty()) lockSign(b.x + b.w - 26.f, mid);
    }
    void tile(const Spot& s, const Item& i) const {
        const Box& b = s.at;
        const bool numbers = numbered(d_->look), off = !i.refusal().empty(), on = isFocus(s);
        const small::TileShape t = small::tileOf(i, b.w, numbers, small::sectionOf(*p_, s.index));
        plate(b, 16.f, on ? k_.chosen : k_.card);
        if (i.danger && !off) ring(b, 16.f, 1.5f, k_.bad);
        const float x = b.x + 20.f, end = b.x + b.w - 20.f;
        const float top = put(t.caption, x, b.y + 18.f, small::kLeast, 26.f, k_.accent) + 17.f;
        if (s.number) badge(x, top, s.number, k_.track, k_.text);
        const uint32_t value = off ? k_.text3 : i.tone && !i.danger ? toneOf(k_, i.tone) : k_.text;
        if (!t.value.empty() && !t.valueUnder) text(t.value[0], end, top, 24.f, value, 2);
        else if (small::leads(i)) chevron(end - 6.f, top, 8.f, 1, on ? k_.accent : k_.text3);
        float y = b.y + b.h - 16.f - (small::stepper(i) ? 56.f : 0.f) - small::tall(t.name, 32.f) - small::tall(t.sub, 26.f) - (t.valueUnder ? small::tall(t.value, 28.f) : 0.f);
        y = put(t.name, x, y, 25.f, 32.f, off ? k_.text3 : on ? k_.text : i.danger ? k_.bad : i.kind == Item::BUTTON ? k_.accent : k_.text);
        y = put(t.sub, x, y, small::kLeast, 26.f, off ? k_.warn : k_.text2);
        if (t.valueUnder) put(t.value, x, y, 22.f, 28.f, value);
        if (small::stepper(i)) steps(s, i);
    }
    void read(const Spot& s, const Item& i) const {  // a headline, a heading, words, a bar, a course, a paper
        const Box& b = s.at;
        const float x = b.x + 4.f, end = b.x + b.w - 4.f;
        if (i.kind != Item::CARD && i.kind != Item::CHART && !inField(b)) behind({b.x - 8.f, b.y, b.w + 14.f, b.h}, i.kind == Item::TEXT ? 0.f : 12.f);
        if (i.kind == Item::TEXT) {
            const Rows all = small::textRows(i, b.w);
            float y = b.y;
            for (int n = s.line; n < s.line + s.lines && n < static_cast<int>(all.size()); ++n, y += small::kTextStep) text(all[static_cast<size_t>(n)], x, y + small::kTextStep / 2, small::kTextPx, i.tone ? toneOf(k_, i.tone) : k_.text2);
            return;
        }
        const small::InfoShape o = small::infoOf(i, b.w);
        const uint32_t tone = i.tone ? toneOf(k_, i.tone) : k_.accent;
        switch (i.kind) {
            case Item::HEAD: put(o.sub, x, put(o.right, x, put(o.name, x, b.y + 6.f, 21.f, 28.f, k_.text2), o.px, o.px * 1.24f, toneOf(k_, i.tone)), small::kLeast, 26.f, k_.text2); return;
            case Item::SECTION: put(o.name, x, b.y + 14.f, small::kLeast, 26.f, k_.accent); return;
            case Item::BAR: {
                float y = put(o.name, x, b.y + 6.f, 21.f, 28.f, k_.text);
                if (o.under) y = put(o.right, x, y, small::kLeast, 26.f, k_.text2);
                else text(say(i.right), end, b.y + 20.f, small::kLeast, k_.text2, 2);
                return track({x, y + 4.f, b.w - 8.f, 10.f}, i.value, -1.f, tone);
            }
            case Item::CHART: return course(b, i, o);
            default: return card(b, i, o);
        }
    }
    void track(const Box& b, float value, float was, uint32_t colour) const {  // a bar; against what you have when WAS is known
        const float r = b.h / 2, v = std::clamp(value, 0.f, 1.f), w = std::clamp(was, 0.f, 1.f);
        box(b, r, bright() ? k_.track : k_.line);
        const auto part = [&](float to, uint32_t rgba) { if (to > 0.005f) box({b.x, b.y, std::max(b.h, b.w * to), b.h}, r, rgba); };
        if (was < 0.f) return part(v, colour);
        part(std::max(v, w), v >= w ? k_.good : k_.bad), part(std::min(v, w), std::fabs(v - w) < 0.005f ? k_.accent : k_.text2);
        area({std::clamp(b.x + b.w * w - 1.5f, b.x, b.x + b.w - 3.f), b.y - 4.f, 3.f, b.h + 8.f}, k_.text);
    }
    void course(const Box& b, const Item& i, const small::InfoShape& o) const {
        plate(b, 14.f, k_.card);
        float y = put(o.name, b.x + 20.f, b.y + 10.f, small::kLeast, 28.f, k_.text2);
        if (o.under) y = put(o.right, b.x + 20.f, y, 22.f, 28.f, toneOf(k_, i.tone));
        else text(say(i.right), b.x + b.w - 20.f, b.y + 24.f, 22.f, toneOf(k_, i.tone), 2);
        const size_t n = i.points.size();
        if (n < 2) return;
        const auto [lo, hi] = std::minmax_element(i.points.begin(), i.points.end());
        const float low = *lo, span = std::max(1e-4f, *hi - *lo), left = b.x + 20.f, across = b.w - 40.f, base = b.y + b.h - 18.f, up = base - y - 14.f;
        for (int g = 0; g < 3; ++g) area({left, base - up * static_cast<float>(g) / 2, across, 1.5f}, vhlaunchui::seen(k_.line, 0x80u));
        const auto at = [&](size_t k) { return std::pair<float, float>{left + across * static_cast<float>(k) / static_cast<float>(n - 1), base - up * (i.points[k] - low) / span}; };
        for (size_t k = 1; k < n; ++k) { const auto a = at(k - 1), e = at(k); stroke(a.first, a.second, e.first, e.second, 3.4f, i.tone == vhnote::T_PLAIN ? k_.accent : toneOf(k_, i.tone)); }
    }
    void card(const Box& b, const Item& i, const small::InfoShape& o) const {  // a licence, a contract
        const bool loud = i.tone == vhnote::T_WARN || i.tone == vhnote::T_BAD;
        const uint32_t k = loud ? toneOf(k_, i.tone) : k_.accent;
        const float x = b.x + 22.f;
        plate(b, 14.f, k_.card), box({b.x, b.y + 12.f, 5.f, b.h - 24.f}, 2.5f, k);
        float y = put(o.name, x, b.y + 14.f, 24.f, 32.f, k_.text);
        if (const std::string mark = say(i.right); !mark.empty()) {
            const float w = wide(mark, small::kLeast) + 22.f;
            pill(mark, o.under ? x + w : b.x + b.w - 14.f, o.under ? y + 18.f : b.y + 30.f, small::kLeast, k, k_.ink);
            if (o.under) y += 40.f;
        }
        put(o.sub, x, y, small::kLeast, 28.f, k_.text2);
        for (const small::FieldShape& f : o.fields) put(f.value, x + f.at.x, put(f.name, x + f.at.x, b.y + f.at.y, small::kLeast, 25.f, k_.text3), 21.f, 27.f, k_.text);
    }
    void about() const {  // about the one you are at: what it is like or why it cannot be had, and what it cost before
        const Spot* const f = s_->focus();
        const Box& b = o_->about;
        const Item* const i = f && f->what == S_ITEM ? &p_->items[static_cast<size_t>(f->index)] : nullptr;
        if (!i || !i->thing() || (i->oldPrice.empty() && small::aboutOf(*i).empty())) return;
        field(b, 14.f);
        float end = b.x + b.w - 20.f;
        if (!i->oldPrice.empty()) {
            const std::string old = say(i->oldPrice), now = say(i->price);
            const float mid = b.y + b.h / 2, nw = wide(now, 22.f), ow = wide(old, small::kLeast);
            text(now, end, mid, 22.f, k_.good, 2), text(old, end - nw - 12.f, mid, small::kLeast, k_.text3, 2);
            stroke(end - nw - 14.f - ow, mid + 2.f, end - nw - 10.f, mid, 2.f, k_.text3), end -= nw + ow + 30.f;
        }
        const Rows rows = small::rowsOf(small::aboutOf(*i), b.w - 40.f - (i->oldPrice.empty() ? 0.f : b.x + b.w - 20.f - end), small::kLeast, 4);
        put(rows, b.x + 20.f, b.y + (b.h - small::tall(rows, 26.f)) / 2, small::kLeast, 26.f, i->refusal().empty() ? k_.text2 : k_.warn);
    }
    void large() const {  // a case: the thing it is about
        const Box& b = o_->stage;
        const small::StageShape& g = o_->large;
        field(b);
        const int big = s_->big();
        if (big < 0) return;
        const Item& i = p_->items[static_cast<size_t>(big)];
        const bool off = !i.refusal().empty();
        const float room = small::stageText(g, b.w), x = b.x + 20.f + (g.pic > 0.f ? g.pic + 20.f : 0.f);
        if (g.pic > 0.f) frame(i.picture, {b.x + 20.f, b.y + 18.f, g.pic, g.pic * 9.f / 16.f}, 40.f);
        float y = b.y + 18.f;
        if (!i.tag.empty()) {
            const std::string t = say(i.tag);
            if (g.pic > 0.f) pill(t, b.x + 12.f + g.pic, b.y + 42.f, small::kLeast, k_.accent, k_.ink);
            else pill(t, x + wide(t, small::kLeast) + 22.f, y + 15.f, small::kLeast, k_.accent, k_.ink), y += 38.f;
        }
        put(small::rowsOf(i.sub, room, small::kLeast, 7), x, put(small::rowsOf(i.text, room, 28.f, 4), x, y, 28.f, 36.f, k_.text), small::kLeast, 26.f, k_.text2);
        y = b.y + 18.f + g.top + 12.f;
        if (!i.bars.empty()) {
            text(say(g.against ? "Against what you have" : "What it can do"), b.x + 20.f, y + 13.f, small::kLeast, k_.accent);
            const float cw = (b.w - 40.f - 20.f * static_cast<float>(g.columns - 1)) / static_cast<float>(g.columns);
            float name = 0.f;
            for (const Bar& a : i.bars) name = std::max(name, wide(say(a.name), small::kLeast));
            name = std::min(name + 16.f, cw * 0.55f);
            const std::string same = say("the same");
            const float note = g.against ? std::max(52.f, wide(same, small::kLeast) + 12.f) : 0.f;
            for (size_t n = 0; n < i.bars.size() && n < 7; ++n) {
                const Bar& a = i.bars[n];
                const float left = b.x + 20.f + static_cast<float>(n % static_cast<size_t>(g.columns)) * (cw + 20.f), mid = y + 30.f + 34.f * static_cast<float>(n / static_cast<size_t>(g.columns)) + 17.f;
                const int by = a.was < 0.f ? 0 : static_cast<int>(std::lround((a.value - a.was) * 100.f));
                text(say(a.name), left, mid, small::kLeast, k_.text2, 0, name - 10.f);
                track({left + name, mid - 5.f, cw - name - note, 10.f}, a.value, a.was, k_.accent);
                if (a.was >= 0.f) text(by == 0 ? same : (by > 0 ? "+" : "") + std::to_string(by), left + cw, mid, small::kLeast, by == 0 ? k_.text2 : by > 0 ? k_.good : k_.bad, 2);
            }
        }
        const float low = b.y + b.h - 47.f;
        if (off) { const Rows why = small::rowsOf(i.refusal(), b.w - 40.f, small::kLeast, 3); put(why, b.x + 20.f, b.y + b.h - 84.f - small::tall(why, 26.f), small::kLeast, 26.f, k_.warn); }
        const Spot* take = nullptr;
        for (const Spot& s : o_->spots) if (s.what == S_TAKE) take = &s;
        const float left = b.w - 40.f - (take ? g.take + 16.f : 0.f);
        price(i, b.x + 20.f, low, small::sizeFor(say(i.price), left, 34.f, 22.f), 0, left);
        if (take) press(take->at, say(i.act >= 0 && !i.price.empty() ? "Buy" : "Choose"), true, false, false, isFocus(*take));
    }

    // ---- the basket
    void press(const Box& b, const std::string& words, bool main, bool danger, bool off, bool on) const {
        plate(b, 15.f, off ? k_.track : !main ? k_.card : danger ? k_.bad : k_.accent);
        if (!main && !off) ring(b, 15.f, 1.5f, k_.line);
        text(words, b.x + b.w / 2, b.y + b.h / 2, 25.f, off ? k_.text2 : main ? k_.ink : k_.text, 1, b.w - 24.f);
        if (on) marked(b, 15.f);
    }
    void pay() const {
        const Basket& k = p_->basket;
        if (const Spot* const s = paySpot()) press(s->at, say(k.button.empty() ? "Pay" : k.button), true, false, !k.why.empty() || !k.pays, isFocus(*s));
    }
    float bought(const std::vector<Line>& all, const std::vector<Rows>& rows, size_t shown, float x, float y, float w, float gap, uint32_t ink, uint32_t quiet) const {
        for (size_t n = 0; n < shown; ++n) {
            const float top = y;
            y = put(rows[n], x, y, 21.f, 27.f, ink) + gap;
            text(say(all[n].right), x + w, top + 13.5f, 21.f, ink, 2);
        }
        if (shown < all.size()) put(small::rowsOf("and " + std::to_string(all.size() - shown) + " more", w, 21.f, 1), x, y, 21.f, 27.f, quiet), y += 32.f;
        return y;
    }
    void side() const {
        const Box& b = o_->basket;
        const Basket& k = p_->basket;
        const small::BasketShape o = small::basketOf(k, b.w, card_);
        const float x = b.x + 20.f, w = b.w - 40.f;
        field(b);
        const std::string much = counted();
        const float name = wide(say("Basket"), 24.f), rest = w - name - 16.f;
        text(say("Basket"), x, b.y + 32.f, 24.f, k_.text);
        const bool beside = wide(much, small::kLeast) <= rest;
        if (beside) text(much, x + w, b.y + 32.f, small::kLeast, k_.text2, 2);
        area({x, b.y + 56.f, w, 1.5f}, k_.line);
        const float low = b.y + b.h - (paySpot() ? 92.f : 12.f) - small::tall(o.why, 26.f) - 52.f;
        float y = b.y + 68.f;
        if (!beside) y = put(small::rowsOf(k.lines.empty() ? "Nothing in it yet" : much, w, small::kLeast, 2), x, y, small::kLeast, 26.f, k_.text2) + 6.f;
        if (card_) {
            size_t shown = 0;
            float high = y;
            for (const Rows& r : o.lines) {
                const float h = small::tall(r, 27.f) + 11.f;
                if (high + h > low - (shown + 1 < o.lines.size() ? 34.f : 4.f)) break;
                high += h, ++shown;
            }
            bought(k.lines, o.lines, shown, x, y, w, 11.f, k_.text, k_.text2);
            area({x, low - 4.f, w, 1.5f}, k_.line);
        }
        text(say("Total"), x, low + 26.f, 24.f, k_.text2), text(say(k.total), x + w, low + 26.f, o.total, k_.text, 2);
        put(o.why, x, low + 52.f, small::kLeast, 26.f, k_.warn);
        pay();
    }
    void till() const {
        const Box& b = o_->basket;
        const Basket& k = p_->basket;
        const small::TillShape o = small::tillOf(k, b.w);
        field(b);
        const float x = b.x + 20.f, room = b.w - 40.f - (o.button > 0.f ? o.button + 20.f : 0.f), high = 26.f + 44.f + small::tall(o.why, 26.f);
        float y = b.y + (b.h - high) / 2;
        text(k.lines.empty() ? say("Total") : counted(), x, y + 13.f, small::kLeast, k_.text2, 0, room), y += 26.f;
        text(say(k.total), x, y + 22.f, small::sizeFor(say(k.total), room, 34.f, 22.f), k_.text), y += 44.f;
        put(o.why, x, y, small::kLeast, 26.f, k_.warn);
        pay();
    }

    // ---- the keys, and what lies over it
    void hint(float& x, const char* key, const char* what, float end) const {
        const std::string k = say(key), w = say(what);
        const float kw = std::max(34.f, wide(k, small::kLeast) + 20.f), ww = wide(w, 21.f), mid = o_->foot.y + o_->foot.h / 2;
        if (x + kw + 10.f + ww > end) return;
        if (!card_) behind({x - 5.f, mid - 22.f, kw + ww + 25.f, 44.f});
        box({x, mid - 17.f, kw, 34.f}, 9.f, k_.card), ring({x, mid - 17.f, kw, 34.f}, 9.f, 1.5f, k_.line);
        text(k, x + kw / 2, mid, small::kLeast, k_.text, 1), text(w, x + kw + 10.f, mid, 21.f, k_.text2);
        x += kw + ww + 34.f;
    }
    void foot() const {
        const Box& b = o_->foot;
        timeLine(b.x, card_ ? b.y : b.y - 8.f, b.w);
        const Spot* const f = s_->focus();
        const Item* const i = f && f->what == S_ITEM ? &p_->items[static_cast<size_t>(f->index)] : nullptr;
        float x = b.x + (card_ ? small::kPad : 0.f), last = b.x + b.w - (card_ ? small::kPad : 0.f);
        // where you are among them, when not all are in view
        const Flow& flow = o_->flow[f && f->area == A_SECOND ? 1 : 0];
        if (f && f->what == S_ITEM && (flow.first > 0 || flow.last + 1 < static_cast<int>(flow.rows.size()))) {
            int at = 0, all = 0;
            for (const Spot& s : o_->spots) if (s.what == S_ITEM && s.area == f->area && p_->items[static_cast<size_t>(s.index)].focus()) ++all, at = s.index == f->index ? all : at;
            const std::string where = std::to_string(at) + " / " + std::to_string(all);
            if (!card_) behind({last - wide(where, 21.f) - 14.f, b.y + b.h / 2 - 22.f, wide(where, 21.f) + 28.f, 44.f});
            text(where, last, b.y + b.h / 2, 21.f, k_.text2, 2), last -= wide(where, 21.f) + 24.f;
        }
        const char* const away = s_->depth() > 1 ? "Back" : "Leave";
        const float end = last - std::max(34.f, wide(say("Esc"), small::kLeast) + 20.f) - 10.f - wide(say(away), 21.f) - 34.f;  // how to leave is always there
        if (i && (i->counts || i->kind == Item::STEP) && i->refusal().empty()) hint(x, "Enter", i->button() && i->kind != Item::STEP ? "Choose" : "One more", end), hint(x, "+ -", "Change it", end);
        else if (f) hint(x, "Enter", f->what == S_PAY ? "Pay" : "Choose", end);
        if (!p_->groups.empty()) hint(x, "Q E", "Other group", end);
        if (numbered(d_->look) && std::any_of(o_->spots.begin(), o_->spots.end(), [](const Spot& s) { return s.number > 0; })) hint(x, "1 - 9", "Straight to it", end);
        hint(x, "Esc", away, last + 1.f);
    }
    void told() const {  // what the mod answers: under the card or over the strip, so that it never lies on a button
        const float size = s_->size(), w = card_ ? std::min(o_->panel.w, 760.f) : 900.f, edge = kH / 2 + (kH / 2 - 16.f) / size;
        const Rows rows = vhnote::lines(say(s_->said()), w - 48.f, 22.f, 5);
        const float h = small::tall(rows, 29.f) + 28.f;
        const Box b = card_ ? Box{o_->panel.x + (o_->panel.w - w) / 2, std::min(o_->panel.y + o_->panel.h + 12.f, edge - h), w, h} : Box{(kW - w) / 2, o_->panel.y - h - 10.f, w, h};
        const uint32_t k = s_->saidBad() ? k_.warn : k_.good;
        box(b, 16.f, patch(k_.bar)), ring(b, 16.f, 2.f, k), put(rows, b.x + b.w / 2, b.y + 14.f, 22.f, 29.f, k, 1);
    }
    void dim() const {  // only its own window
        if (card_) return box(o_->panel, 24.f, k_.light ? 0x20262B9Eu : 0x080B0D9Eu);
        area({0.f, o_->panel.y, kW, kH - o_->panel.y}, k_.light ? 0x20262B9Eu : 0x080B0D9Eu);
    }
    void question() const {
        const AskShape a = askOf(*o_, s_->asks(), s_->size());
        soft::shadow(c_, a.at.x / kW, a.at.y / kH, a.at.w / kW, a.at.h / kH, 22.f / kH, 20.f / kH);
        box(a.at, 22.f, bright() ? k_.ground : k_.card), ring(a.at, 22.f, s_->asksDanger() ? 2.5f : 1.5f, s_->asksDanger() ? k_.bad : k_.line);
        float y = a.first;
        for (const auto& r : a.rows) text(r, a.at.x + a.at.w / 2, y, a.px, k_.text, 1), y += a.step;
        press(a.no, say("Cancel"), false, false, false, !s_->asksYes()), press(a.yes, say("Confirm"), true, s_->asksDanger(), false, s_->asksYes());
    }
    void paper() const {
        const Receipt& r = p_->receipt;
        const ReceiptShape o = receiptOf(*o_, *p_, *d_, s_->size());
        const uint32_t ground = 0xF1EEE4FFu, ink = 0x2A2A26FFu, quiet = 0x5A5C55FFu;  // paper is paper in every skin
        const float x = o.at.x + 28.f, w = o.at.w - 56.f, mid = o.at.x + o.at.w / 2;
        soft::shadow(c_, o.at.x / kW, o.at.y / kH, o.at.w / kW, o.at.h / kH, 12.f / kH, 22.f / kH);
        box(o.at, 12.f, ground);
        float y = put(o.place, mid, put(o.title, mid, o.at.y + 26.f, 28.f, 36.f, ink, 1), small::kLeast, 26.f, quiet, 1) + 9.f;
        area({x, y, w, 1.5f}, 0xC9C5B8FFu), y += 9.f;
        y = bought(r.lines, o.lines, o.shown, x, y, w, 9.f, ink, quiet) + 9.f;
        area({x, y, w, 1.5f}, 0xC9C5B8FFu), y += 9.f;
        text(say("Total"), x, y + 29.f, 25.f, ink), text(say(r.total), x + w, y + 29.f, o.total, ink, 2), y += 58.f;
        put(o.text, mid, y, small::kLeast, 26.f, quiet, 1);
        box(o.ok, 15.f, ink), text(say("OK"), o.ok.x + o.ok.w / 2, o.ok.y + o.ok.h / 2, 25.f, ground, 1);
    }

    bool inField(const Box& b) const {  // it lies on a part of the ground that is a patch already
        for (const Box* const f : {&o_->aside, &o_->stage}) if (f->w > 0.f && b.x >= f->x - 1.f && b.x < f->x + f->w && b.y >= f->y - 1.f && b.y < f->y + f->h) return true;
        return false;
    }

    bool card_ = true;
    float solid_ = 1.f;
};

// Where the layout of 1920 x 1080 lies in a window that is WIDE times as wide as high.
inline vhlaunchui::Fit fitOf(float wide, int look, int window, float size) {
    if (look == BAG) return vhbag::bagFit(wide, size);
    if (window == W_FULL) return vhlaunchui::fitFor(wide, look == MIRROR ? 1 : 0);
    vhlaunchui::Fit f = vhlaunchui::fitFor(wide, window == W_CARD ? 1 : 0);  // the card keeps to the right edge
    if (window == W_STRIP) f.oy = 1.f - f.ky;  // a window that is less wide: at its lower edge all the same
    // larger letters: everything grows, the card from the middle of the right edge, the strip from the middle of the bottom
    const float x = window == W_CARD ? 1.f : 0.5f, y = window == W_CARD ? 0.5f : 1.f;
    f.ox += f.kx * x * (1.f - size), f.oy += f.ky * y * (1.f - size), f.kx *= size, f.ky *= size;
    f.snap = true;  // what darkens the picture reaches its edges
    return f;
}
// Where a result of the notifications stands beside the open window, in the 1920 x 1080 the notices count in: MID its middle, FLOOR its lower edge,
// ROOM how wide it may be. FIT: where the window lies, TOLD: the mod says something over it.
struct NoteSpot { float mid = 1420.f, floor = 1072.f, room = 860.f; };  // the full page: right of the keys in its foot line. Above it the result lay on the sum (roulette, 2026-12-25)
inline NoteSpot noteSpotOf(int window, const Box& panel, const vhlaunchui::Fit& fit, bool told) {
    NoteSpot s;
    if (window == W_CARD) {  // at the left under the figure, as far as the card leaves room
        const float left = 24.f, right = (fit.ox + fit.kx * panel.x / kW) * kW - 16.f;
        s.mid = 440.f, s.room = std::max(260.f, right - left);
        if (s.mid + 430.f > right) s.mid = std::max(left + 130.f, (left + right) / 2);
        s.room = std::min(s.room, 2.f * std::min(s.mid - left, right - s.mid));
    } else if (window == W_STRIP) {  // over the strip, and over what the mod answers there
        s.mid = 960.f, s.room = 1800.f, s.floor = (fit.oy + fit.ky * panel.y / kH) * kH - (told ? 100.f : 12.f);
    }
    return s;
}
// Draws the open one. FITTED: a canvas in that place. DARK, COLOUR: the player's colours (theme.h).
// SOLID: how solid the ground of the card and the strip is, 0 to 1.
template <class Colour> void paintScreen(const Canvas& fitted, const Screens& s, bool dark, Colour&& colour, float solid, Picture picture) {
    if (s.window() == W_FULL) {
        const Skin k = s.page().paper ? vhpanel::paperSkin() : skinOf(colour);
        if (s.current() && s.current()->look == HALL) {
            const float thick = SmallPainter::solidOf(solid, !s.current()->over.empty(), strong(k));
            if (s.page().scene.there && s.page().scene.deck()) return Painter(fitted, vhpanel::deckSkin(), std::move(picture), thick).draw(s);  // always the dark one: the mod draws on it
            return Painter(fitted, seeThrough(k, thick), std::move(picture), thick).draw(s);
        }
        return Painter(fitted, k, std::move(picture)).draw(s);
    }
    const Def* const d = s.current();
    const Skin full = s.page().paper ? vhpanel::paperSkin() : panelSkin(dark, colour);
    solid = SmallPainter::solidOf(solid, d && (!d->over.empty() || s.page().paper), strong(full));
    const Skin k = seeThrough(full, solid);
    SmallPainter(fitted, k, std::move(picture), solid).draw(s);
}
}  // namespace vhscreen
