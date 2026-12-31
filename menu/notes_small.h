// The small look of everything the menu and the mods say or ask while you play (2026-12-26, the user's choice): conversations, questions,
// calls, what somebody says, notices, results, warnings, job lines and the guide card. Included by notes_core.h, after what is shown and before
// the queue. The look before it is drawn in notes_core.h itself and stays a choice; the one hint for a key belongs to both and is drawn there.
//
// One family with the shop windows (screens_small.h): the game stays visible. The ground is thin, SOLID says how thin; behind words lies a denser
// patch, and the words have a shadow. Every colour comes from panel_skin.h, so theme, High contrast and the player's own accent count here too.
// Nothing is cut: a text that is too long for its line takes another one. All lengths are pixels of a layout 1080 high, times the text size.
#pragma once
#include "panel_skin.h"

namespace vhnote {
inline uint32_t toneOf(const vhpanel::Skin& k, int t) { return t == T_GOOD ? k.good : t == T_WARN ? k.warn : t == T_BAD ? k.bad : t == T_QUIET ? k.text2 : k.text; }

namespace small {
using Rows = std::vector<std::string>;
constexpr float kTalkW = 328.f, kDecideW = 392.f;  // how wide they are
constexpr float kPad = 9.f, kIn = 11.f, kGap = 5.f;  // edge to patch, patch to words, between two of them
constexpr float kRound = 14.f, kPatch = 9.f;
constexpr float kName = 18.f, kText = 16.f, kQuiet = 13.5f, kLeast = 13.f;  // sizes of letters
constexpr float kNameStep = 24.f, kTextStep = 21.5f, kQuietStep = 18.5f;

// How much of a 1920 wide layout's width a window takes that is WIDE times as wide as high: nothing is pulled wide on 21:9.
inline float windowScale(float wide) { return !(wide > 0.5f && wide < 8.f) || std::fabs(wide - kW / kH) < 0.004f ? 1.f : kW / kH / wide; }
inline Rows rowsOf(const std::string& s, float width, float px, size_t most = 14) { return s.empty() ? Rows{} : lines(s, width, px, most); }
inline float widest(const Rows& rows, float px) {
    float w = 0.f;
    for (const auto& r : rows) w = std::max(w, wide(r, px));
    return w;
}
inline float tall(const Rows& rows, float step) { return static_cast<float>(rows.size()) * step; }

// ---- the brush --------------------------------------------------------------------------------------------------------
class Brush {
public:
    Brush(const Canvas& canvas, const vhpanel::Skin& skin, float solid, float seen) : c(canvas), k(skin), solid_(solid), a_(std::clamp(seen, 0.f, 1.f)) {}
    const Canvas& c;
    const vhpanel::Skin& k;
    bool thin() const { return solid_ < 0.9f; }
    uint32_t faint(uint32_t rgba, float by = 1.f) const { return vhlaunchui::seen(rgba, static_cast<uint32_t>(std::lround(static_cast<float>(rgba & 0xFFu) * a_ * by))); }
    void box(const Box& b, float radius, uint32_t rgba) const { if (b.ok()) vhlaunchui::rounded(c, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, faint(rgba)); }
    void ring(const Box& b, float radius, float thick, uint32_t rgba) const { vhlaunchui::ring(c, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, thick / kH, faint(rgba)); }
    void patch(const Box& b, float radius, uint32_t rgba) const { box(b, radius, vhlaunchui::seen(rgba, static_cast<uint32_t>(std::lround(vhpanel::dense(solid_) * 255.f)))); }
    bool lines() const { return k.light || vhpanel::strong(k); }  // the surfaces alone do not tell the parts apart
    void ground(const Box& b, float z) const {
        if (!thin()) vhlaunchui::shadow(c, b.x / kW, b.y / kH, b.w / kW, b.h / kH, kRound * z / kH, 14.f * z / kH, static_cast<uint32_t>(13.f * a_));
        box(b, kRound * z, vhlaunchui::seen(k.ground, static_cast<uint32_t>(std::lround(solid_ * 255.f))));
        edge(b, kRound * z);
    }
    void edge(const Box& b, float radius) const { ring(b, radius, lines() ? 1.8f : 1.3f, lines() ? k.line : vhlaunchui::seen(k.line, 0x90u)); }
    void words(const Box& b, float radius) const { patch(b, radius, k.bar); }  // words that stand on the ground itself
    void plate(const Box& b, float radius, uint32_t rgba) const {
        patch(b, radius, rgba);
        if (lines()) ring(b, radius, 1.3f, k.line);
    }
    void marked(const Box& b, float radius) const {
        if (thin()) ring({b.x - 1.6f, b.y - 1.6f, b.w + 3.2f, b.h + 3.2f}, radius + 1.6f, 1.6f, k.light ? 0xFFFFFFC0u : 0x000000A0u);  // on a beach the accent alone is lost
        ring(b, radius, 2.f, k.accent);
    }
    // One line, the middle of its capitals on YMID.
    void text(const std::string& s, float x, float yMid, float px, uint32_t rgba, int align = 0, float width = 0.f) const {
        if (s.empty()) return;
        if (thin() && rgba != k.ink) vhlaunchui::label(c, s.c_str(), (x + 1.f) / kW, (yMid + 1.f) / kH, px / kH, faint(k.light ? 0xFFFFFFA0u : 0x000000B0u), align, width / kW);
        vhlaunchui::label(c, s.c_str(), x / kW, yMid / kH, px / kH, faint(rgba), align, width / kW);
    }
    float put(const Rows& rows, float x, float y, float px, float step, uint32_t rgba, int align = 0) const {  // from the top Y; the bottom
        for (const auto& r : rows) text(r, x, y + step / 2, px, rgba, align), y += step;
        return y;
    }
    static float keyWidth(const std::string& key, float px) { return std::max(px * 1.55f, wide(key, px) + px * 0.9f); }
    float key(float x, float yMid, const std::string& name, bool on, float px) const {
        const float h = px * 1.55f, w = keyWidth(name, px);
        box({x, yMid - h / 2, w, h}, 5.f, on ? k.accent : k.track);
        if (!on) ring({x, yMid - h / 2, w, h}, 5.f, 1.f, k.line);
        text(name, x + w / 2, yMid, px, on ? k.ink : k.text, 1);
        return w;
    }

private:
    float solid_, a_;
};

// ---- a question: where everything stands on it -----------------------------------------------------------------------------
struct Row {
    Box at;         // the plate, which is also where a click counts
    int what = 0;   // an option; for the two buttons of a decision: how many options there are, and one more
    Rows text, right;
    bool under = false;  // what is at the right stands under the words
};
struct Shape {
    Box size;                    // w and h
    Box face, head, facts, note, foot, bar;  // face: the round sign of a caller
    Rows name, side, text, notes, flash;
    float marks = 0.f;           // where the five marks begin, 0: none
    bool beside = true;          // SIDE stands in the line of the name
    std::vector<Row> rows, buttons, told;  // told: the facts of a decision
};
struct Keys { std::string yes, no; };
inline bool bubble(const Ask& a) { return a.kind == TALK && a.options.empty(); }  // somebody only says something
inline float limitOf(const Ask& a) { return a.seconds > 0.f ? a.seconds : a.kind == CALL ? 20.f : 0.f; }
inline Row rowOf(const std::string& words, const std::string& right, float w, float key, float z, float least) {
    Row r;
    r.at.w = w;
    const std::string t = say(words), v = say(right);
    const float px = kText * z, room = w - key - kIn * z, rw = v.empty() ? 0.f : wide(v, px * 0.94f) + 12.f * z;
    r.under = rw > room * 0.45f;
    r.text = rowsOf(t, room - (r.under ? 0.f : rw), px), r.right = r.under ? rowsOf(v, room, px * 0.94f) : v.empty() ? Rows{} : Rows{v};
    r.at.h = std::max(least * z, tall(r.text, 20.f * z) + (r.under ? tall(r.right, 19.f * z) : 0.f) + 11.f * z);
    return r;
}
inline Shape shapeOf(const Ask& a, float z, const Keys& keys, int chosen, const std::string& flash) {
    Shape o;
    const bool says = bubble(a), ask = a.kind == DECIDE, call = a.kind == CALL;
    const float w = (ask ? kDecideW : kTalkW) * z, pad = says ? 0.f : kPad * z, in = kIn * z, px = kText * z, gap = kGap * z;
    float y = pad;
    // who, how they feel about you, what they say: one patch
    const float round = call ? 38.f * z : 0.f, left = pad + in + (call ? round + 10.f * z : 0.f), room = w - left - in - pad;
    const std::string name = say(a.name), side = say(a.side);
    const float marks = a.level >= 0 ? 5.f * 11.f * z - 3.f * z : 0.f, sideW = (side.empty() ? 0.f : wide(side, kQuiet * z)) + marks + (marks > 0.f && !side.empty() ? 7.f * z : 0.f);
    o.beside = sideW <= 0.f || wide(name, kName * z) + sideW + 12.f * z <= room;
    o.name = rowsOf(name, room, kName * z, 3), o.side = side.empty() ? Rows{} : o.beside ? Rows{side} : rowsOf(side, room - marks - 8.f * z, kQuiet * z, 2);
    o.text = rowsOf(say(a.text), room, px);
    float words = tall(o.name, kNameStep * z) + (o.beside ? 0.f : std::max(1.f, static_cast<float>(o.side.size())) * kQuietStep * z);
    if (!o.name.empty() && !o.text.empty()) words += 2.f * z;
    words += tall(o.text, kTextStep * z);
    o.size.w = w;
    if (says) o.size.w = std::max({widest(o.name, kName * z) + (o.beside && sideW > 0.f ? sideW + 12.f * z : 0.f), widest(o.text, px), o.beside ? 0.f : sideW}) + 2.f * in + 1.f;
    if (words > 0.f || call) {
        o.head = {pad, y, o.size.w - 2.f * pad, std::max(words, round) + 14.f * z};
        if (call) o.face = {pad + in, y + 7.f * z, round, round};
        y += o.head.h + gap;
    }
    if (marks > 0.f) o.marks = (o.beside ? o.size.w - pad - in - marks : left + (side.empty() ? 0.f : widest(o.side, kQuiet * z) + 8.f * z));
    if (says) { o.size.h = o.head.h; return o; }
    // what you can do
    const float across = w - 2.f * pad, cap = 9.f * z + Brush::keyWidth("0", kLeast * z) + 9.f * z;
    if (ask && !a.facts.empty()) {  // what it is about: one patch, a line for each
        float fy = y + 6.f * z;
        for (const Fact& f : a.facts) {
            Row r = rowOf(f.name, f.value, across, in, z, 23.f);
            r.at.h -= 5.f * z, r.at.h = std::max(r.at.h, 23.f * z), r.at.x = pad, r.at.y = fy, fy += r.at.h;
            o.told.push_back(std::move(r));
        }
        o.facts = {pad, y, across, fy + 6.f * z - y}, y += o.facts.h + gap;
    }
    if (!call)
        for (size_t i = 0; i < a.options.size(); ++i) {
            Row r = rowOf(a.options[i].text, a.options[i].right, across, cap, z, a.options.size() > 7 ? 29.f : 32.f);
            r.what = static_cast<int>(i), r.at.x = pad, r.at.y = y, y += r.at.h + gap * 0.8f;
            o.rows.push_back(std::move(r));
        }
    if (!a.note.empty()) {
        o.notes = rowsOf(say(a.note), across - 2.f * in, px);
        o.note = {pad, y, across, tall(o.notes, kTextStep * z) + 14.f * z}, y += o.note.h + gap;
    }
    if (call || ask) {
        // the way out at the left, yes at the right, each with its key; one above the other when the words need it
        const int n = static_cast<int>(a.options.size());
        const std::string price = ask && chosen >= 0 && chosen < n ? "  " + say(a.options[static_cast<size_t>(chosen)].right) : "";
        const std::string yes = call ? (n ? a.options[0].text : a.yes) : say(a.yes) + (price.size() > 2 ? price : ""), no = call && n ? (n > 1 ? a.options[1].text : "") : a.no;
        const auto button = [&](const std::string& what, const std::string& key, int id, float bw) {
            const float kw = 9.f * z + Brush::keyWidth(key, kLeast * z) + 9.f * z;
            Row r = rowOf(what, "", bw, kw, z, 34.f);
            r.what = id;
            return r;
        };
        const std::string kNo = call ? keys.no : say("Esc"), kYes = call ? keys.yes : say("Enter");
        const auto needs = [&](const std::string& what, const std::string& key) { return 9.f * z + Brush::keyWidth(key, kLeast * z) + 9.f * z + wide(say(what), px) + in + 1.f; };
        if (y > pad) y += ask ? 2.f * z : 0.f;
        const float nw = no.empty() ? 0.f : needs(no, kNo), yw = needs(yes, kYes), free = across - gap - nw - yw;
        if (nw <= 0.f || free < 0.f) {
            for (const bool one : {true, false}) {
                if (!one && no.empty()) break;
                Row r = button(one ? yes : no, one ? kYes : kNo, call ? !one : n + one, across);
                r.at.x = pad, r.at.y = y, y += r.at.h + gap;
                o.buttons.push_back(std::move(r));
            }
        } else {
            Row b = button(no, kNo, call ? 1 : n, nw + free * 0.35f), g = button(yes, kYes, call ? 0 : n + 1, yw + free * 0.65f);
            b.at.x = pad, g.at.x = pad + b.at.w + gap, b.at.y = g.at.y = y, b.at.h = g.at.h = std::max(b.at.h, g.at.h), y += b.at.h + gap;
            o.buttons.push_back(std::move(b)), o.buttons.push_back(std::move(g));
        }
    }
    // how to leave, the time that is left, or why something cannot be chosen
    o.flash = rowsOf(say(flash), across - 2.f * in, kQuiet * z);
    const bool clock = limitOf(a) > 0.f;
    if (!o.flash.empty()) o.foot = {pad, y, across, tall(o.flash, kQuietStep * z) + 9.f * z}, y += o.foot.h + gap;
    else if (a.kind == TALK) o.foot = {pad, y, 6.f * z + Brush::keyWidth(say("Esc"), kLeast * z) + 7.f * z + wide(say("Leave"), kQuiet * z) + in, 25.f * z}, y += o.foot.h + gap;
    if (clock) {
        const bool same = o.flash.empty() && o.foot.w > 0.f;  // beside the way out
        const float x = same ? o.foot.x + o.foot.w + 10.f * z : pad + 2.f * z;
        o.bar = {x, same ? o.foot.y + o.foot.h / 2 - 2.f * z : y + 1.f * z, w - pad - 2.f * z - x, 4.f * z};
        if (!same) y += 6.f * z + gap;
    }
    o.size.h = y - gap + pad;
    return o;
}
// What is marked: HOT under the pointer, MARK by the keys, CHOSEN of a decision. LEFT: the part of the time that is left.
struct State { int hot = -1, mark = -1, chosen = -1; float left = 1.f; };
inline void draw(const Brush& p, const Ask& a, const Shape& o, const Box& at, float z, const Keys& keys, const State& s) {
    const vhpanel::Skin& k = p.k;
    const auto here = [&](const Box& b) { return Box{at.x + b.x, at.y + b.y, b.w, b.h}; };
    const float in = kIn * z, px = kText * z;
    const bool says = bubble(a);
    if (!says) p.ground({at.x, at.y, o.size.w, o.size.h}, z);
    if (o.head.ok()) {
        const Box h = here(o.head);
        p.words(h, says ? 12.f * z : kPatch * z);
        if (says) p.edge(h, 12.f * z);
        float x = h.x + in, y = h.y + 7.f * z;
        if (o.face.ok()) {
            const Box f = here(o.face);
            const std::string name = say(a.name);
            size_t first = name.empty() ? 0 : 1;
            while (first < name.size() && (static_cast<unsigned char>(name[first]) & 0xC0) == 0x80) ++first;
            p.box(f, f.h / 2, k.chosen), p.ring(f, f.h / 2, 1.5f, k.accent);
            p.text(name.empty() ? "?" : name.substr(0, first), f.x + f.w / 2, f.y + f.h / 2, kName * z, k.accent, 1);
            x = f.x + f.w + 10.f * z;
            const float words = tall(o.name, kNameStep * z) + (o.beside ? 0.f : tall(o.side, kQuietStep * z)) + tall(o.text, kTextStep * z);
            y += std::max(0.f, (f.h - words) / 2);
        }
        const uint32_t tone = toneOf(k, a.sideTone);
        const auto marks = [&](float mid) {
            for (int i = 0; i < 5 && o.marks > 0.f; ++i) p.box({at.x + o.marks + 11.f * z * static_cast<float>(i), mid - 3.f * z, 8.f * z, 6.f * z}, 3.f * z, i <= a.level ? tone : k.track);
        };
        if (o.beside) {
            const float mid = y + kNameStep * z / 2;
            marks(mid);
            if (!o.side.empty()) p.text(o.side[0], o.marks > 0.f ? at.x + o.marks - 7.f * z : h.x + h.w - in, mid, kQuiet * z, tone, 2);
        }
        y = p.put(o.name, x, y, kName * z, kNameStep * z, k.text);
        if (!o.beside) marks(y + kQuietStep * z / 2), p.put(o.side, x, y, kQuiet * z, kQuietStep * z, tone), y += std::max(1.f, static_cast<float>(o.side.size())) * kQuietStep * z;
        if (!o.name.empty() && !o.text.empty()) y += 2.f * z;
        p.put(o.text, x, y, px, kTextStep * z, o.name.empty() || !says ? k.text2 : k.text);
    }
    const auto words = [&](const Row& r, const Box& b, float x, uint32_t ink, uint32_t quiet) {
        float y = b.y + (b.h - tall(r.text, 20.f * z) - (r.under ? tall(r.right, 19.f * z) : 0.f)) / 2;
        y = p.put(r.text, x, y, px, 20.f * z, ink);
        if (r.under) p.put(r.right, x, y, px * 0.94f, 19.f * z, quiet);
        else if (!r.right.empty()) p.text(r.right[0], b.x + b.w - in, b.y + b.h / 2, px * 0.94f, quiet, 2);
    };
    if (o.facts.ok()) {
        p.words(here(o.facts), kPatch * z);
        for (const Row& r : o.told) { const Box b = here(r.at); words(r, b, b.x + in, k.text2, k.text); }
    }
    const int n = static_cast<int>(a.options.size());
    for (const Row& r : o.rows) {
        const Box b = here(r.at);
        const Option& q = a.options[static_cast<size_t>(r.what)];
        const bool on = r.what == (s.hot >= 0 && s.hot < n ? s.hot : s.mark), done = a.kind == DECIDE && r.what == s.chosen, off = !q.why.empty();
        p.plate(b, kPatch * z, on || done ? k.chosen : k.card);
        if (on) p.marked(b, kPatch * z);
        else if (done) p.ring(b, kPatch * z, 1.3f, k.accent);
        const float key = r.what < 10 ? p.key(b.x + 9.f * z, b.y + b.h / 2, rowKey(r.what), on || done, kLeast * z) : Brush::keyWidth("0", kLeast * z);
        words(r, b, b.x + 18.f * z + key, off ? k.text3 : q.danger ? k.bad : k.text, off ? k.text3 : k.text2);
    }
    if (o.note.ok()) {
        const Box b = here(o.note);
        p.words(b, kPatch * z), p.ring(b, kPatch * z, 1.3f, k.warn), p.put(o.notes, b.x + in, b.y + 7.f * z, px, kTextStep * z, k.warn);
    }
    for (const Row& r : o.buttons) {
        const Box b = here(r.at);
        const bool call = a.kind == CALL, yes = call ? r.what == 0 : r.what == n + 1, ready = call || !yes || !n || s.chosen >= 0;
        const bool on = !call && (r.what == s.hot || (s.hot < 0 && r.what == s.mark));
        const std::string name = call ? (yes ? keys.yes : keys.no) : say(yes ? "Enter" : "Esc");
        if (yes && ready) p.box(b, kPatch * z, k.accent);
        else p.plate(b, kPatch * z, k.card);
        if (!yes) p.ring(b, kPatch * z, 1.3f, k.line);
        if (on) {
            p.ring({b.x - 3.f, b.y - 3.f, b.w + 6.f, b.h + 6.f}, kPatch * z + 3.f, 2.f, yes && ready ? k.text : k.accent);
        }
        const float key = Brush::keyWidth(name, kLeast * z), mid = b.y + b.h / 2;
        if (yes && ready) {  // the cap on the button's own colour
            const float h = kLeast * z * 1.55f;
            p.box({b.x + 9.f * z, mid - h / 2, key, h}, 5.f, k.ink), p.text(name, b.x + 9.f * z + key / 2, mid, kLeast * z, k.accent, 1);
        } else p.key(b.x + 9.f * z, mid, name, false, kLeast * z);
        words(r, b, b.x + 18.f * z + key, yes ? (ready ? k.ink : k.text3) : k.text, k.text2);
    }
    if (o.foot.ok()) {
        const Box b = here(o.foot);
        p.words(b, 8.f * z);
        if (!o.flash.empty()) p.put(o.flash, b.x + in, b.y + 4.5f * z, kQuiet * z, kQuietStep * z, k.warn);
        else p.text(say("Leave"), b.x + 13.f * z + p.key(b.x + 6.f * z, b.y + b.h / 2, say("Esc"), false, kLeast * z), b.y + b.h / 2, kQuiet * z, k.text2);
    }
    if (o.bar.ok()) {
        const Box b = here(o.bar);
        p.box({b.x - 1.f, b.y - 1.f, b.w + 2.f, b.h + 2.f}, b.h / 2 + 1.f, vhlaunchui::seen(k.bar, 0xD0u)), p.box(b, b.h / 2, k.track);
        if (s.left > 0.01f) p.box({b.x, b.y, std::max(b.h, b.w * s.left), b.h}, b.h / 2, s.left < 0.25f ? k.warn : k.accent);
    }
}

// ---- notices ----------------------------------------------------------------------------------------------------------------
struct Notice { Box size; Rows title, text; std::string amount; float bar = 0.f; };  // size: w and h, only as large as the words
inline uint32_t amountTone(const vhpanel::Skin& k, const std::string& s) { return s.find('-') != std::string::npos || s.find("\xE2\x88\x92") != std::string::npos ? k.bad : k.good; }
inline Notice noticeOf(const Note& n, float z, float most) {  // MOST: how wide it may be
    Notice o;
    const float left = 2.f * kIn * z + (n.kind == ALARM ? 32.f * z : 0.f), aw = n.amount.empty() || n.kind != INFO ? 0.f : wide(n.amount, kName * z) + 14.f * z, room = most - left - aw;
    std::string body = say(n, n.text);
    if (n.kind == INFO && n.count > 1) body += "  \xC3\x97 " + std::to_string(n.count);
    if (n.kind == RECEIPT && !n.title.empty()) body = say(n, n.title) + ": " + body;
    else o.title = rowsOf(headOf(n), room, kQuiet * z, 2);
    o.text = rowsOf(body, room, kText * z, rules::rowsMost(n.kind)), o.amount = aw > 0.f ? n.amount : "";  // the whole text: the list of past notes
    o.size.w = std::max(widest(o.title, kQuiet * z), widest(o.text, kText * z)) + left + aw + 1.f;
    o.size.h = std::max(tall(o.title, kQuietStep * z) + tall(o.text, kTextStep * z), n.kind == ALARM ? 24.f * z : 0.f) + 13.f * z;
    if (n.progress >= 0.f && n.kind == INFO) o.bar = 10.f * z, o.size.h += o.bar, o.size.w = std::max(o.size.w, std::min(most, 230.f * z));
    return o;
}
inline void draw(const Brush& p, const Note& n, const Notice& o, const Box& b, float z) {
    const vhpanel::Skin& k = p.k;
    const uint32_t tone = n.kind == ALARM ? (n.error ? k.bad : k.warn) : n.error ? k.warn : k.accent;
    const float round = 11.f * z;
    p.words(b, round);
    if (n.kind == ALARM || n.error) p.ring(b, round, 1.5f, tone);
    else p.edge(b, round);
    float x = b.x + kIn * z, y = b.y + (b.h - o.bar - tall(o.title, kQuietStep * z) - tall(o.text, kTextStep * z)) / 2;
    if (n.kind == ALARM) {
        const float d = 22.f * z;
        p.box({x, b.y + b.h / 2 - d / 2, d, d}, d / 2, tone), p.text("!", x + d / 2, b.y + b.h / 2, d * 0.7f, k.ink, 1), x += 32.f * z;
    }
    y = p.put(o.title, x, y, kQuiet * z, kQuietStep * z, tone);
    p.put(o.text, n.kind == RECEIPT ? b.x + b.w / 2 : x, y, kText * z, kTextStep * z, k.text, n.kind == RECEIPT ? 1 : 0);
    if (!o.amount.empty()) p.text(o.amount, b.x + b.w - kIn * z, b.y + (b.h - o.bar) / 2, kName * z, amountTone(k, o.amount), 2);
    if (o.bar <= 0.f) return;
    const Box bar{b.x + kIn * z, b.y + b.h - 11.f * z, b.w - 2.f * kIn * z, 4.f * z};
    const auto fill = [&](float to, uint32_t rgba) { if (to > 0.01f) p.box({bar.x, bar.y, bar.w * std::min(1.f, to), bar.h}, bar.h / 2, rgba); };
    fill(1.f, k.track), fill(std::max(n.progress, n.before), n.before > n.progress ? k.bad : n.before >= 0.f ? k.good : k.accent);  // what came or went
    if (n.before >= 0.f) fill(std::min(n.progress, n.before), k.accent);
}
struct Job { Box size; Rows left; std::string mid, right; float midW = 0.f, rightW = 0.f; };
inline Job jobOf(const TaskLine& t, float z, float most) {
    Job o;
    const auto still = [](std::string s) { for (char& c : s) if (c >= '0' && c <= '9') c = '0'; return s; };  // a clock that counts does not make it wider and narrower
    std::string l = say(t.left);
    o.mid = say(t.mid), o.right = say(t.right);
    if (l.empty()) l.swap(o.mid);
    o.midW = o.mid.empty() ? 0.f : std::max(wide(o.mid, kName * z), wide(still(o.mid), kName * z)), o.rightW = o.right.empty() ? 0.f : std::max(wide(o.right, kText * z), wide(still(o.right), kText * z));
    const float gaps = ((o.mid.empty() ? 0.f : 16.f) + (o.right.empty() ? 0.f : 16.f)) * z, fixed = 2.f * (kIn + 2.f) * z + gaps + o.midW + o.rightW;
    o.left = rowsOf(l, std::max(80.f * z, most - fixed), kText * z);
    o.size.w = widest(o.left, kText * z) + fixed + 1.f;
    o.size.h = std::max(1.f, static_cast<float>(o.left.size())) * kTextStep * z + 11.f * z + (t.progress >= 0.f ? 5.f * z : 0.f);
    return o;
}
inline void draw(const Brush& p, const TaskLine& t, const Job& o, const Box& b, float z) {
    const vhpanel::Skin& k = p.k;
    const float in = (kIn + 2.f) * z, mid = b.y + (b.h - (t.progress >= 0.f ? 5.f * z : 0.f)) / 2;
    p.words(b, 11.f * z), p.edge(b, 11.f * z);
    p.put(o.left, b.x + in, mid - tall(o.left, kTextStep * z) / 2, kText * z, kTextStep * z, t.left.empty() ? (t.warn ? k.warn : k.text) : k.accent);
    if (!o.mid.empty()) p.text(o.mid, b.x + b.w - in - (o.right.empty() ? 0.f : o.rightW + 16.f * z) - o.midW / 2, mid, kName * z, t.warn ? k.warn : k.text, 1);
    if (!o.right.empty()) p.text(o.right, b.x + b.w - in, mid, kText * z, k.text2, 2);
    if (t.progress < 0.f) return;
    const Box bar{b.x + in, b.y + b.h - 8.f * z, b.w - 2.f * in, 3.f * z};
    p.box(bar, bar.h / 2, k.track);
    if (t.progress > 0.01f) p.box({bar.x, bar.y, bar.w * std::min(1.f, t.progress), bar.h}, bar.h / 2, t.warn ? k.warn : k.accent);
}

// ---- the guide card (guide_card.inc) --------------------------------------------------------------------------------------------
struct Word { std::string text; int kind = 0; bool space = true; };  // kind: 0 text, 1 highlighted, 2 a key cap
struct Guide {
    std::string title;
    std::vector<Word> words;
    size_t at = 0, all = 1;
    bool waits = false, done = false;  // a step that waits until you did it
    float held = 0.f;                  // the key that closes it, 0 to 1
    std::string next;                  // what the key does now: "next", "skip", "finish"
};
// Lays the words out from X, Y in W, and draws them when P is given. The height.
inline float flow(const Brush* p, const std::vector<Word>& words, float x, float y, float w, float z) {
    const float px = kText * z, step = kTextStep * z * 1.06f, space = wide(" ", px), cap = px * 0.84f;
    const auto widthOf = [&](const Word& v) { return v.kind == 2 ? Brush::keyWidth(v.text, cap) : wide(v.text, px); };
    float cx = x, cy = y;
    for (size_t i = 0; i < words.size(); ++i) {
        const Word& q = words[i];
        const float own = widthOf(q);
        float need = own;
        for (size_t j = i + 1; j < words.size() && !words[j].space; ++j) need += widthOf(words[j]);  // a comma stays with its word
        if (cx > x && q.space) {
            if (cx + space + need > x + w) cx = x, cy += step;
            else cx += space;
        }
        if (own > w && q.kind != 2) {  // a word longer than the card
            const Rows parts = rowsOf(q.text, w, px);
            for (size_t n = 0; n < parts.size(); ++n) {
                if (n) cy += step;
                if (p) p->text(parts[n], x, cy + step / 2, px, q.kind ? p->k.accent : p->k.text);
                cx = x + wide(parts[n], px);
            }
            continue;
        }
        if (p && q.kind == 2) p->key(cx, cy + step / 2, q.text, true, cap);
        else if (p) p->text(q.text, cx, cy + step / 2, px, q.kind ? p->k.accent : p->k.text);
        cx += own;
    }
    return cy - y + step;
}
struct GuideShape { Box size, head, wait, foot; Rows title, waits; float body = 0.f; bool dots = true; };
inline std::string countOf(const Guide& g) { return std::to_string(g.at + 1) + " / " + std::to_string(g.all); }
inline GuideShape guideOf(const Guide& g, float z) {
    GuideShape o;
    const float w = 360.f * z, pad = kPad * z, in = kIn * z, across = w - 2.f * pad, room = across - 2.f * in;
    o.title = rowsOf(g.title, room - wide(countOf(g), kQuiet * z) - 12.f * z, kQuiet * z, 3);
    o.body = flow(nullptr, g.words, 0.f, 0.f, room, z);
    o.head = {pad, pad, across, 14.f * z + tall(o.title, kQuietStep * z) + 3.f * z + o.body};
    float y = pad + o.head.h + kGap * z;
    if (g.waits) {
        o.waits = rowsOf(say(g.done ? "Done" : "Try it now, the guide waits for you"), room - 18.f * z, kQuiet * z);
        o.wait = {pad, y, across, tall(o.waits, kQuietStep * z) + 9.f * z}, y += o.wait.h + kGap * z;
    }
    const float key = Brush::keyWidth("Num .", kLeast * z), said = 6.f * z + key + 7.f * z + wide(say(g.next), kQuiet * z) + 16.f * z + wide(say("hold: close"), kQuiet * z) + in;
    const float dots = 10.f * z * static_cast<float>(std::min<size_t>(g.all, 12)) + 12.f * z;
    o.dots = g.all > 1 && said + dots + 12.f * z <= across;
    o.foot = {w - pad - said, y, said, 25.f * z}, y += o.foot.h;
    o.size = {0.f, 0.f, w, y + pad};
    return o;
}
// BLINK: the light of a step that waits, 0 to 1.
inline void draw(const Brush& p, const Guide& g, const GuideShape& o, float x, float y, float z, float blink) {
    const vhpanel::Skin& k = p.k;
    const auto here = [&](const Box& b) { return Box{x + b.x, y + b.y, b.w, b.h}; };
    const float in = kIn * z;
    const uint32_t tone = g.waits ? k.warn : k.accent;
    p.ground({x, y, o.size.w, o.size.h}, z);
    const Box h = here(o.head);
    p.words(h, kPatch * z);
    p.text(countOf(g), h.x + h.w - in, h.y + 7.f * z + kQuietStep * z / 2, kQuiet * z, k.text2, 2);
    flow(&p, g.words, h.x + in, p.put(o.title, h.x + in, h.y + 7.f * z, kQuiet * z, kQuietStep * z, tone) + 3.f * z, h.w - 2.f * in, z);
    if (o.wait.ok()) {
        const Box b = here(o.wait);
        const uint32_t c = g.done ? k.good : k.warn;
        p.words(b, 8.f * z), p.ring(b, 8.f * z, 1.3f, c);
        p.box({b.x + in, b.y + b.h / 2 - 4.f * z, 8.f * z, 8.f * z}, 4.f * z, vhlaunchui::seen(c, static_cast<uint32_t>(255.f * (g.done ? 1.f : blink))));
        p.put(o.waits, b.x + in + 18.f * z, b.y + 4.5f * z, kQuiet * z, kQuietStep * z, c);
    }
    const Box f = here(o.foot);
    const float mid = f.y + f.h / 2;
    p.words(f, 8.f * z);
    const float after = f.x + 13.f * z + p.key(f.x + 6.f * z, mid, "Num .", false, kLeast * z);
    p.text(say(g.next), after, mid, kQuiet * z, k.text), p.text(say("hold: close"), f.x + f.w - in, mid, kQuiet * z, k.text2, 2);
    if (o.dots) {
        const size_t many = std::min<size_t>(g.all, 12);
        const float left = x + kPad * z;
        p.words({left, mid - 8.f * z, 10.f * z * static_cast<float>(many) + 12.f * z, 16.f * z}, 8.f * z);
        for (size_t i = 0; i < many; ++i) p.box({left + 8.f * z + 10.f * z * static_cast<float>(i), mid - 3.f * z, 6.f * z, 6.f * z}, 3.f * z, i <= g.at ? k.accent : k.track);
    }
    if (g.held > 0.f) p.box({h.x, y + o.size.h - 6.f * z, h.w * std::min(1.f, g.held), 3.f * z}, 1.5f * z, k.bad);
}
}  // namespace small
}  // namespace vhnote
