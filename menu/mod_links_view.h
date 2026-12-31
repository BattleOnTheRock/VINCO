#pragma once
// How the library shows what belongs together (menu/mod_links.h): the card on a mod and the question before a switch. Draws only; what a
// click means is the caller's (menu/lua/mod_links_page.inc). tools/shelf_preview.cpp draws both without the game.
#include "mod_links.h"
#include "mod_shelf.h"

namespace vhlinks {
using vhshelf::Rect;
enum Hit { H_SWITCH, H_ALL, H_KEEP, H_ONLY, H_WITH, H_QUIET, H_BLOCK };  // H_SWITCH: index is the place in the card's rows
using HitAt = std::function<void(const Rect&, int what, int index)>;

inline std::string inWords(const std::string& name) { return vhlang::shown(name).text; }
struct Card {
    std::vector<Row> needs, better;       // of the mod that is shown
    std::string neededBy, usedBy;         // names, already cut
    bool any() const { return !needs.empty() || !better.empty() || !neededBy.empty() || !usedBy.empty(); }
    std::vector<Row> rows() const { std::vector<Row> all = needs; all.insert(all.end(), better.begin(), better.end()); return all; }
};
inline Card cardOf(const Book& book, const std::string& id, const Ask& ask) {
    Card c;
    c.needs = book.of(id, true, ask), c.better = book.of(id, false, ask);
    std::stable_sort(c.better.begin(), c.better.end(), [](const Row& a, const Row& b) { return (a.state == OFF) > (b.state == OFF); });  // what is to be gained first
    c.neededBy = names(book.neededBy(id, true, ask), 4, inWords), c.usedBy = names(book.neededBy(id, false, ask), 4, inWords);
    return c;
}
inline uint32_t colourOf(State s, bool needed) { return s == ON ? vhui::kGreen : needed ? vhui::kRed : s == OFF ? vhui::kAmber : vhui::kDimText; }
inline const char* wordOf(State s) { return s == ON ? "On" : s == OFF ? "Off" : "Not installed"; }

// The card from Y down, not lower than BOTTOM. Returns the y below it.
inline float drawCard(const Card& c, float x, float y, float w, float bottom, const HitAt& hit) {
    using namespace vhshelf;
    constexpr float kRow = 44;
    int place = 0;
    const auto list = [&](const char* head, const std::vector<Row>& rows, bool needed, float keep) {
        if (rows.empty()) { return; }
        if (y + 24 + kRow > bottom - keep) { place += static_cast<int>(rows.size()); return; }
        const int on = static_cast<int>(std::count_if(rows.begin(), rows.end(), [](const Row& r) { return r.state == ON; }));
        vhui::kicker(head, x, y, needed && on < static_cast<int>(rows.size()) ? vhui::kRed : vhui::kMint);
        TC(vhlang::Shown{std::to_string(on) + " / " + std::to_string(rows.size())}, x + w, y - 4, 20, 12, vhui::kMuted, 2);
        y += 22;
        for (size_t i = 0; i < rows.size(); ++i, ++place) {
            const Row& r = rows[i];
            if (y + kRow > bottom - keep) continue;
            const Rect box{x, y, w, kRow - 6};
            softR(box, vhui::kCardAlt, vhui::kRadControl);
            softR({x + 12, y + 14, 9, 9}, colourOf(r.state, needed), 4.5f);
            T(vhui::cutTo(r.name, 13.5f, w - 150), x + 32, y + 3, 13.5f, vhui::kText);
            T(vhui::cutTo(r.words, 11.5f, w - 110), x + 32, y + 20, 11.5f, vhui::kMuted);
            if (r.state == MISSING) TC(vhlang::shown(wordOf(r.state)), x + w - 12, y, kRow - 6, 11.5f, vhui::kDimText, 2);
            else {
                vhhub::switchGraphic(x + w - 12, y + (kRow - 6) / 2, r.state == ON, true);
                hit({x + w - 80, y, 80, kRow - 6}, H_SWITCH, place);
            }
            y += kRow;
        }
        y += 6;
    };
    const float tail = (c.neededBy.empty() ? 0.f : 22.f) + (c.usedBy.empty() ? 0.f : 22.f);
    int off = 0;
    for (const Row& r : c.needs) off += r.state == OFF;
    for (const Row& r : c.better) off += r.state == OFF;
    list("What it needs", c.needs, true, tail);
    list("Better with", c.better, false, tail + (off > 1 ? 38.f : 0.f));
    if (off > 1 && y + 34 + tail <= bottom) {
        const Rect b{x, y, w, 32};
        vhui::button(b, vhlang::shown("Switch on what is off: " + std::to_string(off)), vhui::kOutline, 12);
        hit(b, H_ALL, 0);
        y += 40;
    }
    const auto line = [&](const char* head, const std::string& who, uint32_t colour) {
        if (who.empty() || y + 20 > bottom) return;
        const vhlang::Shown h = vhlang::shown(head);
        T(h, x, y, 12.5f, colour);
        const float in = vhui::textW(h, 12.5f) + 8;
        T(vhui::cutTo(vhlang::Shown{who}, 12.5f, w - in), x + in, y, 12.5f, vhui::kSoft);
        y += 22;
    };
    line("Needed by:", c.neededBy, vhui::kAmber);
    line("Others do more with it:", c.usedBy, vhui::kMuted);
    return y;
}
// One line for the short view: what is missing, or how much of it is there.
inline float drawShort(const Card& c, float x, float y, float w, float bottom, const HitAt& hit) {
    using namespace vhshelf;
    if (c.needs.empty() && c.better.empty() || y + 34 > bottom) return y;
    std::vector<Row> lost, off;
    for (const Row& r : c.needs) if (r.state != ON) lost.push_back(r);
    for (const Row& r : c.better) if (r.state == OFF) off.push_back(r);
    const bool bad = !lost.empty();
    const uint32_t colour = bad ? vhui::kRed : off.empty() ? vhui::kGreen : vhui::kAmber;
    const bool button = std::any_of(lost.begin(), lost.end(), [](const Row& r) { return r.state == OFF; }) || !off.empty();
    const Rect box{x, y, w, 46};
    softR(box, alpha(colour, 0x1C), vhui::kRadControl);
    softR({x + 12, y + 18, 9, 9}, colour, 4.5f);
    T(vhlang::shown(bad ? "It lacks" : off.empty() ? "All it works with is on" : "It does more with"), x + 32, y + (bad || !off.empty() ? 6.f : 14.f), 12.5f, vhui::kSoft);
    if (bad || !off.empty()) T(vhui::cutTo(vhlang::Shown{names(bad ? lost : off, 3, inWords)}, 12.5f, w - 32 - (button ? 130.f : 12.f)), x + 32, y + 24, 12.5f, vhui::kText);
    if (button) {
        const Rect b{x + w - 118, y + 8, 108, 30};
        vhui::button(b, vhlang::shown(std::string("Switch on")), vhui::kOutline, 12);
        hit(b, H_ALL, 0);
    }
    return y + 58;
}

// The question. FOCUS: 0 keep, 1 only this one, 2 with them.
struct AskView {
    Question q;
    int focus = 0;
    bool quiet = false;                   // only asked when something stops
};
inline Rect askBox(const Question& q) {  // as high as its lists need
    const size_t soft = q.on ? 0 : q.soft.size();
    const float lists = (q.hard.empty() ? 0.f : 36.f + 24.f * q.hard.size()) + (soft ? 36.f + 24.f * soft : 0.f), h = std::clamp(228.f + lists, 300.f, 640.f);
    return {520, 540 - h / 2, 880, h};
}
inline int buttons(const Question& q) { return q.canAll() ? 3 : 2; }
inline Rect buttonAt(const Rect& box, int i, int count) {
    const float gap = 12, w = (box.w - 64 - gap * (count - 1)) / count;
    return {box.x + 32 + i * (w + gap), box.y + box.h - 82, w, 50};
}
inline void drawAsk(const AskView& v, const HitAt& hit) {
    using namespace vhshelf;
    const Question& q = v.q;
    const Rect card = askBox(q);
    const uint32_t accent = q.hard.empty() ? vhui::kAmber : vhui::kRed;
    hit({0, 0, vhhub::kRefW, vhhub::kRefH}, H_BLOCK, 0);
    vhhub::R(0, 0, vhhub::kRefW, vhhub::kRefH, 0x03050990);
    softR(card, kGlass, 14);
    softFrame(card, alpha(accent, 0xB0), 14);
    const float x = card.x + 32, w = card.w - 64, bottom = card.y + card.h - 128;
    float y = card.y + 26;
    vhui::kicker(q.on ? "Before it goes on" : "Before it goes off", x, y, accent);
    y += 22;
    T(vhui::cutTo(q.name, 25, w), x, y, 25, vhui::kText);
    y += 44;
    const auto list = [&](const char* head, const std::vector<Row>& rows, uint32_t colour, float keep) {
        if (rows.empty()) return;
        T(vhlang::shown(head), x, y, 14.5f, colour);
        y += 26;
        size_t shown = 0;
        for (const Row& r : rows) {
            const bool last = shown + 1 == rows.size();
            if (y + (last ? 24 : 46) > bottom - keep) break;
            softR({x + 4, y + 7, 7, 7}, colour, 3.5f);
            const vhlang::Shown name = vhui::cutTo(r.name, 14, 250);
            T(name, x + 22, y, 14, vhui::kText);
            T(vhui::cutTo(r.state == MISSING ? std::string("Not installed") : r.words, 13, w - 300), x + 290, y + 1, 13, vhui::kMuted);
            y += 24, ++shown;
        }
        if (shown < rows.size()) T(vhlang::shown("and " + std::to_string(rows.size() - shown) + " more"), x + 22, y, 13, vhui::kDimText), y += 24;
        y += 10;
    };
    const float room = q.soft.empty() || q.on ? 0.f : 84.f;   // the second list keeps a place
    list(q.on ? "It cannot work without:" : "This stops with it:", q.hard, vhui::kRed, room);
    if (!q.on) list("This goes on and loses something:", q.soft, vhui::kAmber, 0);
    if (!q.on) {
        const Rect box{x, card.y + card.h - 116, 18, 18};
        softR(box, vhui::kTrack, 4), softFrame(box, v.quiet ? vhui::kMint : vhui::kLine, 4);
        if (v.quiet) sign(S_TICK, box.x + 9, box.y + 9, 12, vhui::kMint, 2);
        T(vhlang::shown(std::string("Ask only when something stops")), x + 28, box.y, 13, vhui::kMuted);
        hit({x, box.y - 6, 420, 30}, H_QUIET, 0);
    }
    const int count = buttons(q);
    const char* const words[3] = {q.on ? "Leave it off" : "Keep it", q.on ? "Only this one" : "Switch off anyway", q.on ? "Switch those on too" : "Switch those off too"};
    const int looks[3] = {vhui::kQuiet, q.on ? vhui::kOutline : count == 3 ? vhui::kOutline : vhui::kDanger, q.on ? vhui::kPrimary : vhui::kDanger};
    const int codes[3] = {H_KEEP, H_ONLY, H_WITH};
    for (int i = 0; i < count; ++i) {
        const Rect b = buttonAt(card, i, count);
        vhui::button(b, vhlang::shown(std::string(words[i])), looks[i], 14);
        if (v.focus == i) vhui::focusRing(b, vhui::kRadControl);
        hit(b, codes[i], 0);
    }
}
}  // namespace vhlinks
