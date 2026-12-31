// What menu/hub_ui.h decides without drawing a page: moving in a grid, which page comes next, texts broken into lines and cut to a
// width, and what can be clicked in the dialog "Identify model". And what the small pieces draw that every page uses: the texts and the
// caret of that dialog, the switch, a text in a button, a key with its label. No game, no window, nothing is painted.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "support/check.h"
#include "support/hook_table.h"

#include "../menu/hub_ui.h"

namespace {

using vhhub::Rect;

void grid() {
    struct { int cursor, count, columns, dx, dy, to; } const moves[] = {
        {0, 15, 5, 1, 0, 1},  {4, 15, 5, 1, 0, 0},   {5, 15, 5, -1, 0, 9}, {2, 15, 5, 0, 1, 7},  {12, 15, 5, 0, 1, 12},
        {2, 15, 5, 0, -1, 2}, {99, 15, 5, 0, 0, 14}, {3, 0, 5, 1, 0, 0},   {3, 7, 5, 0, 1, 6},   {6, 7, 5, 1, 0, 5}};
    for (const auto& m : moves) {
        const int got = vhhub::gridMove(m.cursor, m.count, m.columns, m.dx, m.dy);
        check("grid: " + std::to_string(m.cursor) + " of " + std::to_string(m.count) + " moves " + std::to_string(m.dx) + ", " + std::to_string(m.dy),
              got == m.to, std::to_string(got));
    }
    bool exists = true, sameRow = true, sameColumn = true;
    for (int count = 1; count <= 23; ++count)
        for (int columns = 1; columns <= 6; ++columns)
            for (int cursor = -3; cursor < count + 3; ++cursor)
                for (int d = -3; d <= 3; ++d) {
                    const int from = std::clamp(cursor, 0, count - 1);
                    const int side = vhhub::gridMove(cursor, count, columns, d, 0), up = vhhub::gridMove(cursor, count, columns, 0, d);
                    exists &= side >= 0 && side < count && up >= 0 && up < count;
                    sameRow &= side / columns == from / columns;
                    sameColumn &= up % columns == from % columns || up == count - 1;  // the last row may be too short
                }
    check("grid: every move ends on a cell that exists", exists);
    check("grid: sideways stays in the row", sameRow);
    check("grid: up and down stays in the column", sameColumn);
    check("grid: no columns", vhhub::gridMove(3, 5, 0, 1, 0) == 0);
}

void groups() {
    vhhub::Groups g;
    g.pages = {{0}, {1, 2, 14}, {3, 9}, {10, 16, 11, 17, 12}, {4, 5, 6, 7, 8}, {13, 15, 18, 19}};
    g.names.resize(g.pages.size()), g.lastPage.resize(g.pages.size());
    bool home = true;
    for (int page = 0; page < 20; ++page) {
        int in = 0;
        for (const auto& list : g.pages) in += static_cast<int>(std::count(list.begin(), list.end(), page));
        const int group = g.groupOf(page);
        home &= in == 1 && g.pages[static_cast<size_t>(group)][static_cast<size_t>(g.indexInGroup(group, page))] == page;
    }
    check("groups: every page is found in its one group", home);
    check("groups: page 17 is the fourth of group 3", g.groupOf(17) == 3 && g.indexInGroup(3, 17) == 3);
    check("groups: a page nobody has belongs to the first", g.groupOf(77) == 0 && g.indexInGroup(1, 77) == 0);
    check("groups: next and previous group", g.stepGroup(0, 1) == 1 && g.stepGroup(0, -1) == 13);
    check("groups: pages go round", g.stepPage(12, 1) == 10 && g.stepPage(10, -1) == 12 && g.stepPage(0, 1) == 0);
    check("groups: pages in order", g.stepPage(15, 1) == 18 && g.stepPage(18, 1) == 19 && g.stepPage(19, 1) == 13);
    g.remember(17);
    check("groups: opens on the page used last", g.stepGroup(3, 1) == 17 && g.pageOfGroup(3) == 17 && g.pageOfGroup(-3) == 17 && g.stepGroup(9, 1) == 17);
    g.lastPage[3] = 99;
    check("groups: a remembered place that is gone", g.pageOfGroup(3) == 12);
}

std::string without(std::string s, char c) { return s.erase(static_cast<size_t>(std::remove(s.begin(), s.end(), c) - s.begin())), s; }
std::string joined(const std::vector<std::string>& lines) {
    std::string all;
    for (const std::string& line : lines) all += line;
    return all;
}
bool within(const std::vector<std::string>& lines, size_t most) {
    return std::all_of(lines.begin(), lines.end(), [&](const std::string& line) { return !line.empty() && line.size() <= most; });
}
bool dots(const std::string& s) { return s.size() > 3 && s.compare(s.size() - 3, 3, "...") == 0; }
using Lines = std::vector<std::string>;

void lines() {
    const auto wrapText = [](const std::string& english, size_t chars, size_t most) {
        Lines out;
        for (const vhlang::Shown& line : vhhub::wrapText(english, chars, most)) out.push_back(line.text);
        return out;
    };
    const std::string text = "Keeps the wanted level at zero while it is on and 0123456789ABCDEF0123456789ABCDEF012 is a word of 35 letters";
    const Lines nine = wrapText(text, 24, 9);
    check("lines: none is longer than 24 letters", within(nine, 24) && nine.size() > 4);
    check("lines: nothing of the text is lost", without(joined(nine), ' ') == without(text, ' '), joined(nine));
    check("lines: the word of 35 letters is cut once", std::count(nine.begin(), nine.end(), "0123456789ABCDEF01234567") == 1);
    const Lines two = wrapText(text, 24, 2);
    check("lines: two of them, the second ends with three dots", two.size() == 2 && two[0] == "Keeps the wanted level" && two[1] == "at zero while it is on...", joined(two));
    check("lines: an empty text gives none", wrapText("", 24, 9).empty() && wrapText("   ", 24, 9).empty() && wrapText("text", 24, 0).empty());
    check("lines: all of it has room, no dots", wrapText("aaaa bbbb", 4, 2) == Lines{"aaaa", "bbbb"} && wrapText("aaaa bbbb ", 4, 2) == Lines{"aaaa", "bbbb"});
    check("lines: only the last word has no room", wrapText("aaaa bbbb cccc", 4, 2) == Lines{"aaaa", "bbbb..."});
    check("lines: the end of a long word has no room", wrapText("0123456789", 4, 2) == Lines{"0123", "4567..."});
    const std::string letters = "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F\xE2\x80\xA6";  // two bytes each, the last one three
    check("lines: a long word is cut between two letters", wrapText(letters, 5, 9) == Lines{letters.substr(0, 4), letters.substr(4, 4), letters.substr(8)});
    check("lines: a width of nothing still ends", wrapText("ab", 0, 3) == Lines{"a", "b"} && wrapText(letters, 1, 9).size() == 5);
}

// ---- texts and widths
std::string bare(const std::string& s) {  // without the mark for what was cut off
    for (const std::string& mark : {std::string("\xE2\x80\xA6"), std::string("...")})
        if (s.size() >= mark.size() && s.compare(s.size() - mark.size(), mark.size(), mark) == 0) return s.substr(0, s.size() - mark.size());
    return s;
}

void widths() {
    using vhhub::textWidth;
    const auto cutTo = [](const std::string& english, float px, float most) { return vhhub::cutTo(english, px, most).text; };
    check("widths: O and L of the font's table", std::fabs(textWidth("OL", 200.f) - 249.f) < 0.01f, std::to_string(textWidth("OL", 200.f)));
    check("widths: an umlaut is one letter", textWidth("\xC3\x96", 20.f) == textWidth("O", 20.f));
    check("widths: measured in capitals", textWidth("Repair", 20.f, true) == textWidth("REPAIR", 20.f));
    const std::string texts[] = {"Never wanted", "Cash & Banking", "W", "iiiiiiiiiiiiiiii", "a b c d e f g h i j", "Unresolved model 0x3D45E1E69EC09232",
                                 "Stra\xC3\x9F" "enk\xC3\xA4mpfer \xC3\xBC" "ber \xC3\x9C" "bung  \xE2\x80\xBA  \xC2\xBFQu\xC3\xA9?"};
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO, vhtheme::MODERN}) {
        vhtheme::look() = look;
        size_t cuts = 0;
        std::string wrong;
        for (const std::string& text : texts)
            for (const float px : {10.f, 13.f, 15.5f, 44.f})
                for (float most = px * 1.5f; most < px * 24.f; most += px * 0.37f) {
                    const std::string cut = cutTo(text, px, most);
                    if (textWidth(text, px) <= most) {
                        if (cut != text) wrong = "changed though it fits: " + cut;
                        continue;
                    }
                    ++cuts;
                    const std::string kept = bare(cut), mark = cut.substr(kept.size());
                    // The longest front that has room with the mark: between two letters, and no blank before the mark.
                    std::string best;
                    for (size_t at = 0; at < text.size();) {
                        textcore::nextLetter(text, at);
                        const std::string front = text.substr(0, at);
                        if (front.back() != ' ' && textWidth(front + mark, px) <= most + 0.001f) best = front;
                    }
                    if (mark.empty() || textWidth(cut, px) > most + 0.01f || kept != best) wrong = "[" + cut + "] in place of [" + best + mark + "], " + std::to_string(px) + " px, room for " + std::to_string(most);
                }
        check(std::string("widths: a cut text fits and is the longest that does (") + vhtheme::lookName(look) + ")",
              wrong.empty() && cuts > 200, wrong);
    }
    for (const int look : {vhtheme::STUDIO, vhtheme::MODERN}) {
        vhtheme::look() = look;
        check(std::string("widths: small texts count as 12 px in the look ") + vhtheme::lookName(look), textWidth("OL", 10.f) == textWidth("OL", 12.f));
    }
    vhtheme::look() = vhtheme::CLASSIC;
    check("widths: small texts as they are in the Classic look", textWidth("OL", 10.f) < textWidth("OL", 12.f));

    auto& store = vhlang::detail::store();
    store.table[vhlang::DE]["Repair"] = "Reparieren";
    store.loaded = true;
    vhlang::current() = vhlang::DE;
    check("widths: the text of the chosen language is measured and cut", textWidth("Repair", 20.f) == textWidth("Reparieren", 20.f) && cutTo("Repair", 20.f, 500.f) == "Reparieren" &&
                                                                               bare(cutTo("Repair", 20.f, 80.f)).rfind("Repari", 0) == 0,
          cutTo("Repair", 20.f, 80.f));
    vhlang::current() = vhlang::EN;
}

// ---- the dialog: what it draws and what can be clicked
struct Hit { Rect at; int kind, arg; };
std::vector<Hit> g_hits;
struct Box { Rect at; uint32_t colour; };
struct Word { std::string text; float x, y, size; uint32_t colour; int align; };
std::vector<Box> g_boxes;  // what was drawn, in pixels of the page
std::vector<Word> g_words;
Rect onPage(float x, float y, float w, float h) { return {x * vhhub::kRefW, y * vhhub::kRefH, w * vhhub::kRefW, h * vhhub::kRefH}; }
bool inside(const Rect& in, const Rect& out) {
    return in.w > 0 && in.h > 0 && in.x >= out.x - 0.01f && in.y >= out.y - 0.01f && in.x + in.w <= out.x + out.w + 0.01f && in.y + in.h <= out.y + out.h + 0.01f;
}
bool same(const Rect& a, const Rect& b) { return inside(a, b) && inside(b, a); }
Rect around(const Rect& a, const Rect& b) {
    const float x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
}

void drawnBox(const VincoArea* a, uint32_t rgba) { g_boxes.push_back({onPage(a->x, a->y, a->w, a->h), rgba}); }
void drawnWord(const char* s, float x, float y, const VincoTextLook* look) { g_words.push_back({s, x * vhhub::kRefW, y * vhhub::kRefH, look->height * vhhub::kRefH, look->rgba, look->side}); }
void clean() { g_boxes.clear(), g_words.clear(), g_hits.clear(); }
bool alike(float a, float b) { return std::fabs(a - b) < 0.02f; }
Rect areaOf(uint32_t colour) {  // round everything drawn in this colour
    Rect all{};
    for (const Box& b : g_boxes)
        if (b.colour == vhtheme::colour(colour)) all = all.w > 0 ? around(all, b.at) : b.at;
    return all;
}
const Word* wordOf(const std::string& text) {
    const auto at = std::find_if(g_words.begin(), g_words.end(), [&](const Word& w) { return w.text == text; });
    return at == g_words.end() ? nullptr : &*at;
}
std::string said(const Rect& r) { return std::to_string(r.x) + ", " + std::to_string(r.y) + ", " + std::to_string(r.w) + " x " + std::to_string(r.h); }

// A switch says on or off twice: by its colour and by the side of its knob. On is mint with the knob on the right.
void switches() {
    const float right = 500, middle = 300;
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO}) {
        vhtheme::look() = look;
        const bool studio = look == vhtheme::STUDIO;
        const std::string with = studio ? "switch, Studio look: " : "switch, Classic look: ";
        const Rect track = studio ? Rect{right - 44, middle - 11, 44, 22} : Rect{right - 52, middle - 12, 52, 24};
        const float w = studio ? 16.f : 20.f, h = studio ? 16.f : 18.f;
        const Rect knobLeft{track.x + 3, track.y + 3, w, h}, knobRight{track.x + track.w - w - 3, track.y + 3, w, h};
        const struct { bool on, enabled; uint32_t track, knob; const char* what; } all[] = {
            {true, true, vhhub::kMint, studio ? 0x06231CFFu : 0x0A2A23FFu, "on: mint, the knob on the right"},
            {false, true, studio ? 0x3A4055FFu : 0x2A3443FFu, studio ? 0x9AA2B5FFu : vhhub::kMuted, "off: grey, the knob on the left"},
            {true, false, 0x2A2F38FFu, 0x454B55FFu, "on, but locked: dark, the knob on the right"},
            {false, false, 0x2A2F38FFu, 0x454B55FFu, "off and locked: dark, the knob on the left"}};
        for (const auto& s : all) {
            clean();
            vhhub::switchGraphic(right, middle, s.on, s.enabled);
            const Rect base = areaOf(s.track), knob = areaOf(s.knob);
            bool others = false;
            for (const Box& b : g_boxes) others |= b.colour != vhtheme::colour(s.track) && b.colour != vhtheme::colour(s.knob);
            check(with + s.what, same(base, track) && same(knob, s.on ? knobRight : knobLeft) && !others, "track " + said(base) + ", knob " + said(knob));
        }
    }
    vhtheme::look() = vhtheme::MODERN;  // the mod manager's: green, the knob always light
    for (const bool on : {true, false}) {
        clean();
        vhhub::switchGraphic(right, middle, on);
        const Rect track = areaOf(on ? vhhub::kGreen : vhhub::trackOff()), knob = areaOf(0xF7FAFCFF);
        check(std::string("switch, Modern look: ") + (on ? "on: green, the knob on the right" : "off: grey, the knob on the left"),
              same(track, {right - 40, middle - 11, 40, 22}) && same(knob, {on ? right - 21 : right - 38, middle - 9, 18, 18}), "track " + said(track) + ", knob " + said(knob));
    }
    vhtheme::look() = vhtheme::CLASSIC;
}

// A text in a button: as asked for where it fits, else smaller, but never under 80 %, and what still sticks out is cut off.
void buttonTexts() {
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO, vhtheme::MODERN}) {
        vhtheme::look() = look;
        const std::string with = std::string("button text, ") + vhtheme::lookName(look) + " look: ", text = "Reset the whole page";
        const float px = 14, full = vhhub::textWidth(text, px);
        const auto draw = [&](float most, float size) -> Word {
            clean();
            vhhub::TCin(text, 700, 400, 40, size, most, vhhub::kText);
            return g_words.size() == 1 ? g_words[0] : Word{};
        };
        const auto placed = [](const Word& w) { return alike(w.x, 700) && alike(w.y, 400 + (40 - w.size * 1.33f) * 0.5f) && w.align == 1 && w.colour == vhtheme::colour(vhhub::kText); };
        const Word fits = draw(full + 1, px), smaller = draw(full * 0.9f, px), least = draw(full * 0.8f + 0.1f, px), cut = draw(full * 0.5f, px);
        check(with + "it fits: as asked for", fits.text == text && alike(fits.size, px) && placed(fits), fits.text + ", " + std::to_string(fits.size) + " px");
        check(with + "a little too wide: smaller, all of it", smaller.text == text && alike(smaller.size, px * 0.9f) && placed(smaller), smaller.text + ", " + std::to_string(smaller.size) + " px");
        check(with + "80 % is still all of it", least.text == text && least.size >= px * 0.8f - 0.01f && least.size < px * 0.81f, least.text + ", " + std::to_string(least.size) + " px");
        check(with + "far too wide: 80 % and cut off", alike(cut.size, px * 0.8f) && placed(cut) && bare(cut.text) != cut.text && bare(cut.text).size() > 4 && text.rfind(bare(cut.text), 0) == 0 &&
                         vhfont::width(cut.text, cut.size) <= full * 0.5f + 0.51f, cut.text + ", " + std::to_string(cut.size) + " px");
        const float small = draw(500, 9).size;
        check(with + (look != vhtheme::CLASSIC ? "nothing under 12 px" : "small ones stay small"), alike(small, look != vhtheme::CLASSIC ? 12.f : 9.f), std::to_string(small));
    }
    vhtheme::look() = vhtheme::CLASSIC;
    vhlang::current() = vhlang::DE;  // widths() has put a German word in
    clean();
    vhhub::TCin("Repair", 700, 400, 40, 14, vhhub::textWidth("Repair", 14) * 0.9f, vhhub::kText);
    check("button text: the chosen language is what has to fit", g_words.size() == 1 && g_words[0].text == "Reparieren" && alike(g_words[0].size, 14 * 0.9f));
    vhlang::current() = vhlang::EN;
}

// Keys in a row at the bottom of a page: each says where the next one starts.
void keys() {
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO, vhtheme::MODERN}) {
        vhtheme::look() = look;
        const std::string with = std::string("keys, ") + vhtheme::lookName(look) + " look: ";
        for (const auto& [key, label] : {std::pair("5", "Run"), std::pair("PGUP/PGDN", "Next group of pages")}) {
            clean();
            const float next = vhhub::keycap(100, 900, key, vhhub::kMint, label);
            const Rect cap = areaOf(0x222B38FF);
            const Word *const k = wordOf(key), *const l = wordOf(label);
            const std::string what = with + key + " " + label + ": ";
            if (!check(what + "the key and its label are drawn", k && l && g_words.size() == 2)) continue;
            check(what + "the key stands in the middle of its box", same(cap, {100, 887, std::max(34.f, 18 + vhhub::textWidth(key, 12.5f)), 26}) && alike(k->x, cap.x + cap.w / 2) && k->align == 1 &&
                             k->colour == vhtheme::colour(vhhub::kMint), said(cap));
            const float end = l->x + vhhub::textWidth(label, 13);
            check(what + "the label is beside it", alike(l->x, cap.x + cap.w + 8) && l->align == 0 && alike(end, 100 + vhhub::keycapWidth(key, label)), std::to_string(end));
            check(what + "the next one starts 24 px behind the label", alike(next, end + 24), std::to_string(next));
        }
    }
    vhtheme::look() = vhtheme::CLASSIC;
}

void dialogTexts() {
    const struct { const char* text; uint32_t ink, fill; int arg; } buttons[] = {
        {"SAVE", vhhub::kGreen, 0x145D53FF, 2}, {"CLEAR NAME", vhhub::kAmber, 0x3A2A2EFF, 3}, {"CANCEL", vhhub::kText, 0x2A3443FF, 4}};
    const auto draw = [](int field, const char* name, bool caret) {
        vhhub::NameDialogView v;
        v.text = name, v.field = field, v.caret = caret;
        clean();
        vhhub::drawNameDialog(v, [](float x, float y, float w, float h, int kind, int arg) { g_hits.push_back({onPage(x, y, w, h), kind, arg}); }, 42);
    };
    draw(0, "Beach vendor", true);
    for (const auto& b : buttons) {  // what a button says is what a click on it does
        const Word* const w = wordOf(b.text);
        const auto h = std::find_if(g_hits.begin(), g_hits.end(), [&](const Hit& one) { return one.arg == b.arg; });
        check(std::string("dialog: ") + b.text + " stands on its own button", w && h != g_hits.end() && alike(w->x, h->at.x + h->at.w / 2) && w->align == 1 && w->y > h->at.y &&
                  w->y + w->size < h->at.y + h->at.h && w->colour == b.ink && same(areaOf(b.fill), h->at), w ? std::to_string(w->x) : "not drawn");
    }
    check("dialog: the caret stands behind the name", wordOf("Beach vendor|") && !wordOf("Beach vendor"));
    draw(0, "Beach vendor", false);
    check("dialog: the caret blinks", wordOf("Beach vendor") && !wordOf("Beach vendor|"));
    draw(1, "Beach vendor", true);
    check("dialog: no caret while another field has the focus", wordOf("Beach vendor") && !wordOf("Beach vendor|"));
    draw(0, "", true);
    check("dialog: only the caret in an empty name", wordOf("|") && !wordOf("e.g. Coupe white, rear spoiler"));
    draw(1, "", true);
    check("dialog: an example in place of an empty name", !wordOf("|") && wordOf("e.g. Coupe white, rear spoiler"));
}

void dialog() {
    const Rect screen{0, 0, vhhub::kRefW, vhhub::kRefH}, card = vhhub::kNameDialogCard;
    for (int field = 0; field < 5; ++field) {
        vhhub::NameDialogView v;
        v.entityType = "pedestrian", v.keyText = "0x3D45E1E69EC09232", v.text = "Beach vendor", v.field = field;
        clean();
        vhhub::drawNameDialog(v, [](float x, float y, float w, float h, int kind, int arg) { g_hits.push_back({onPage(x, y, w, h), kind, arg}); }, 42);
        std::vector<int> args;
        bool shown = true, kinds = true, apart = true;
        for (const Hit& h : g_hits) {
            args.push_back(h.arg), kinds &= h.kind == 42;
            shown &= inside(h.at, &h == &g_hits[0] ? screen : card);
            for (const Hit& o : g_hits) {  // side by side is fine
                const Rect smaller{o.at.x + 0.01f, o.at.y + 0.01f, o.at.w - 0.02f, o.at.h - 0.02f};
                apart &= &o == &h || &h == &g_hits[0] || &o == &g_hits[0] || !h.at.overlaps(smaller);
            }
        }
        const std::string with = "dialog, field " + std::to_string(field) + ": ";
        if (!check(with + "what can be clicked, in this order", args == std::vector<int>{-1, 0, 10, 11, 2, 3, 4} && kinds)) continue;
        check(with + "the background is the whole screen", same(g_hits[0].at, screen));
        check(with + "all areas are inside the card, none covers another", shown && apart);

        const Rect fields[] = {g_hits[1].at, around(g_hits[2].at, g_hits[3].at), g_hits[4].at, g_hits[5].at, g_hits[6].at};
        // Everything in the colour of the focus but the line on top of the card belongs to one frame.
        Rect frame{};
        int parts = 0;
        float area = 0;
        bool thick = true;
        for (const auto& [r, colour] : g_boxes)
            if (colour == vhhub::kMint && r.y > card.y + 1) frame = parts++ ? around(frame, r) : r, area += r.w * r.h, thick &= alike(std::min(r.w, r.h), 3);
        const Rect& f = fields[field];
        check(with + "the mint frame is round it and nothing else", parts == 4 && same(frame, {f.x - 3, f.y - 3, f.w + 6, f.h + 6}),
              std::to_string(parts) + " parts at " + std::to_string(frame.x) + ", " + std::to_string(frame.y));
        check(with + "the frame is 3 px thick and closed", thick && std::fabs(area - 6 * (f.w + f.h + 6)) < 1, std::to_string(area));
    }
    clean();
    vhhub::drawNameDialog({}, nullptr, 42);
    check("dialog: draws without anybody asking for clicks", g_hits.empty());
}

}  // namespace

int main() {
    grid();
    groups();
    lines();
    widths();
    VincoHook table = vtest::makeHook();
    table.fill = drawnBox, table.text = drawnWord;
    vinco::hook = &table;
    dialog();
    dialogTexts();
    switches();
    buttonTexts();
    keys();
    vinco::hook = nullptr;
    return vtest::finish("navtest");
}
