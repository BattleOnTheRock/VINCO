// Where everything stands in the two small windows of a mod's screen (2026-12-26): the card at the right side, only as large as what is on
// it, and the strip along the bottom. The full page is plan() in screens_core.h, which includes this file; menu/screens_small.h draws it.
//
// Nothing is cut here: a text that is too long for its line goes on in the next one, and what holds it grows. So every size begins with
// the texts, and the painter asks the same functions (lineOf, goodOf, tileOf, infoOf ...) again. No letter is smaller than kLeast.
// The player's text size makes the whole window larger; SIZE is that number, and the window then has less room in its own pixels.
#pragma once

namespace vhscreen {
namespace small {
using Rows = std::vector<std::string>;
constexpr float kLeast = 20.f, kPad = 28.f, kSpace = 12.f, kSide = 96.f, kFootH = 60.f, kTabH = 50.f;
constexpr float kLarge = 1296.f, kMedium = 920.f, kNarrow = 720.f, kSmall = 560.f;  // the widths of a card
constexpr float kTallest = 800.f, kStripTallest = 330.f;                            // a card; what stands between the title and the keys of a strip
constexpr float kStripFoot = 1000.f, kStripW = 1728.f;

inline Rows rowsOf(const std::string& english, float w, float px, size_t most) {
    const std::string s = say(english);
    return s.empty() ? Rows{} : vhnote::lines(s, std::max(40.f, w), px, most);
}
inline float tall(const Rows& r, float step) { return static_cast<float>(r.size()) * step; }
inline float widest(const Rows& r, float px) {
    float w = 0.f;
    for (const auto& s : r) w = std::max(w, vhnote::wide(s, px));
    return w;
}
inline float sizeFor(const std::string& s, float w, float px, float least) {  // as large as it fits, never below LEAST
    const float all = vhnote::wide(s, px);
    return all <= w || all <= 0.f ? px : std::max(least, px * w / all);
}
inline const std::string& valueOf(const Item& i) { return !i.price.empty() ? i.price : i.right; }
inline bool stepper(const Item& i) { return i.refusal().empty() && ((i.kind == Item::STEP && i.act >= 0) || (i.counts && i.count >= 0)); }
inline std::string stepValue(const Item& i) { return i.counts ? std::to_string(std::max(0, i.count)) : say(i.right); }
inline bool leads(const Item& i) { return !i.open.empty() && (i.refusal().empty() || (i.act < 0 && i.why.empty())); }

// ---- a line: what you can choose in a card, and a value that is only read
struct LineShape {
    Rows name, sub, value;
    float left = 0.f, pad = 0.f, room = 0.f, step = 0.f, h = 0.f;  // step: the width of its two buttons and the value between them, 0: none
    float pic = 0.f;                                               // where its picture begins, 0: it has none
    bool under = false, stepUnder = false;                         // the value, or the buttons, have a line of their own
};
constexpr float kButtonW = 44.f, kLinePic = 92.f;
inline LineShape lineOf(const Item& i, float w, bool number, bool plain, bool brief = false) {  // BRIEF: what it is like stands somewhere else
    LineShape o;
    o.pad = plain ? 4.f : 20.f, o.left = o.pad + (number ? 46.f : 0.f);
    if (!i.picture.empty() && !plain) o.pic = number ? o.left : 10.f, o.left = o.pic + kLinePic + 14.f;
    const float all = w - o.left - o.pad - (leads(i) ? 26.f : 0.f);
    float beside = 0.f;
    if (stepper(i)) {
        o.step = 2 * kButtonW + std::clamp(vhnote::wide(stepValue(i), 22.f) + 24.f, 56.f, w * 0.5f);
        o.stepUnder = all - o.step - 16.f < std::min(170.f, vhnote::wide(say(i.text), 24.f)), beside = o.stepUnder ? 0.f : o.step + 16.f;
    } else if (const std::string value = say(valueOf(i)); !value.empty()) {
        const float v = vhnote::wide(value, 22.f);
        o.under = v > all * 0.42f && v + 18.f + vhnote::wide(say(i.text), 24.f) > all;
        o.value = o.under ? rowsOf(valueOf(i), all, 22.f, 4) : Rows{value}, beside = o.under ? 0.f : v + 18.f;
    }
    o.room = all - beside;
    o.name = rowsOf(i.text, o.room, 24.f, 5), o.sub = rowsOf(brief ? std::string() : i.refusal().empty() ? i.sub : i.refusal(), o.room, kLeast, 8);
    o.h = std::max(plain ? 40.f : o.pic > 0.f ? 72.f : 62.f, tall(o.name, 30.f) + tall(o.sub, 26.f) + (o.under ? tall(o.value, 28.f) : 0.f) + (plain ? 12.f : 26.f)) + (o.stepUnder ? 54.f : 0.f);
    return o;
}

// ---- a thing to buy: its picture, its name, its price. What it is like stands once under all of them, for the one you are at
struct GoodShape {
    Rows name, right;
    float pic = 0.f, tag = 0.f, price = 27.f, h = 0.f;  // price: the size of its letters
    bool stepUnder = false;
};
constexpr float kSmallStep = 112.f;  // both buttons and the number between them
inline GoodShape goodOf(const Item& i, float w) {
    GoodShape o;
    const float in = w - 28.f;
    o.pic = i.picture.empty() ? 0.f : std::min(120.f, std::round(w * 9.f / 16.f));
    o.tag = i.tag.empty() || o.pic > 0.f ? 0.f : 38.f;
    o.name = rowsOf(i.text, in, 23.f, 5);
    const std::string now = say(i.price), right = i.counts ? std::string() : say(i.right);
    const bool step = stepper(i), locked = !i.lock.empty();
    float room = in - (step ? kSmallStep + 8.f : locked ? 30.f : 0.f);
    o.price = sizeFor(now, room, 27.f, kLeast);
    if (step && vhnote::wide(now, o.price) > room + 1.f) o.stepUnder = true, room = in, o.price = sizeFor(now, room, 27.f, kLeast);
    if (!right.empty()) o.right = rowsOf(i.right, in, kLeast, 3);
    o.h = o.pic + o.tag + 12.f + tall(o.name, 28.f) + tall(o.right, 26.f) + (now.empty() && !step && !locked ? 0.f : 46.f) + (o.stepUnder ? 46.f : 0.f) + 8.f;
    return o;
}
inline const std::string& aboutOf(const Item& i) { return i.refusal().empty() ? i.sub : i.refusal(); }

// ---- a key of a machine that needs no more than its name: two of them stand side by side
inline bool shortKey(const Item& i, float cell) { return i.focus() && i.kind != kEmpty && i.kind != Item::STEP && !i.counts && i.sub.empty() && valueOf(i).empty() && i.refusal().empty() && vhnote::wide(say(i.text), 24.f) + 80.f <= cell; }

// ---- a tile of the strip
struct TileShape {
    Rows caption, name, sub, value;
    bool head = false, valueUnder = false;  // head: a line with its digit and its value
    float h = 0.f;
};
inline TileShape tileOf(const Item& i, float w, bool number, const std::string& section) {
    TileShape o;
    const float in = w - 40.f;
    o.caption = rowsOf(section, in, kLeast, 2);
    if (const std::string v = stepper(i) ? std::string() : say(valueOf(i)); !v.empty())
        o.valueUnder = vhnote::wide(v, 24.f) > in - (number ? 46.f : 0.f), o.value = o.valueUnder ? rowsOf(valueOf(i), in, 22.f, 3) : Rows{v};
    o.head = number || (!o.value.empty() && !o.valueUnder);
    o.name = rowsOf(i.text, in, 25.f, 4), o.sub = rowsOf(aboutOf(i), in, kLeast, 6);
    o.h = 18.f + tall(o.caption, 26.f) + (o.head ? 46.f : 0.f) + tall(o.name, 32.f) + tall(o.sub, 26.f) + (o.valueUnder ? tall(o.value, 28.f) : 0.f) + (stepper(i) ? 56.f : 0.f) + 16.f;
    return o;
}

// ---- what is only read: a headline with a number, a heading, a bar, a paper
struct FieldShape { Box at; Rows name, value; };
struct InfoShape {
    Rows name, right, sub;
    float px = 0.f, h = 0.f;  // px: the size of the large number
    bool under = false;       // right has a line of its own
    std::vector<FieldShape> fields;
};
inline InfoShape infoOf(const Item& i, float w) {
    InfoShape o;
    const float in = w - 8.f;
    switch (i.kind) {
        case Item::HEAD:
            o.name = rowsOf(i.text, in, 21.f, 3), o.sub = rowsOf(i.sub, in, kLeast, 5), o.px = sizeFor(say(i.right), in, 44.f, 28.f), o.right = rowsOf(i.right, in, o.px, 3);
            o.h = 6.f + tall(o.name, 28.f) + tall(o.right, o.px * 1.24f) + tall(o.sub, 26.f) + 8.f;
            return o;
        case Item::SECTION: o.name = rowsOf(i.text, in, kLeast, 2), o.h = 14.f + tall(o.name, 26.f); return o;
        case Item::BAR:
            o.under = vhnote::wide(say(i.text), 21.f) + vhnote::wide(say(i.right), kLeast) + 16.f > in;
            o.right = rowsOf(i.right, in, kLeast, 2), o.name = rowsOf(i.text, in, 21.f, 3);
            o.h = 6.f + tall(o.name, 28.f) + (o.under ? tall(o.right, 26.f) : 0.f) + 24.f;
            return o;
        case Item::CHART:
            o.under = vhnote::wide(say(i.text), kLeast) + vhnote::wide(say(i.right), 22.f) + 56.f > w;
            o.name = rowsOf(i.text, w - 40.f, kLeast, 2), o.right = rowsOf(i.right, w - 40.f, 22.f, 2), o.h = 160.f + (o.under ? tall(o.right, 28.f) : 0.f) + tall(o.name, 28.f) - 28.f;
            return o;
        case Item::CARD: {
            const float room = w - 44.f, mark = i.right.empty() ? 0.f : vhnote::wide(say(i.right), kLeast) + 34.f;
            o.under = mark > 0.f && vhnote::wide(say(i.text), 24.f) + mark > room;
            o.name = rowsOf(i.text, room - (o.under ? 0.f : mark), 24.f, 3), o.sub = rowsOf(i.sub, room, kLeast, 3);
            float y = 14.f + tall(o.name, 32.f) + (o.under ? 40.f : 0.f) + tall(o.sub, 28.f) + 6.f, x = 0.f, line = 0.f;
            const float half = (room - 14.f) / 2;
            for (size_t f = 0; f < i.fields.size() && f < 8; ++f) {
                const auto& [name, value] = i.fields[f];
                const bool fits = vhnote::wide(say(name), kLeast) <= half && vhnote::wide(say(value), 21.f) <= half;
                if (x > 0.f && !fits) y += line, x = line = 0.f;
                FieldShape s{{x, y, fits ? half : room, 0.f}, rowsOf(name, fits ? half : room, kLeast, 2), rowsOf(value, fits ? half : room, 21.f, 3)};
                s.at.h = tall(s.name, 25.f) + tall(s.value, 27.f) + 10.f, line = std::max(line, s.at.h);
                o.fields.push_back(std::move(s));
                if (x > 0.f || !fits) y += line, x = line = 0.f;
                else x = half + 14.f;
            }
            o.h = y + (x > 0.f ? line : 0.f) + 6.f;
            return o;
        }
        case kEmpty: o.h = emptyOf(i, w).h; return o;
        default: o.h = lineOf(i, w, false, true).h; return o;
    }
}

// ---- the basket, the large thing of a case, what somebody says, the head
struct BasketShape { Rows why; std::vector<Rows> lines; float h = 0.f, total = 36.f; };
inline Rows basketLine(const Line& l, float w) { return vhnote::lines((l.count > 1 ? std::to_string(l.count) + " x " : "") + say(l.text), w - (l.right.empty() ? 0.f : vhnote::wide(say(l.right), 21.f) + 16.f), 21.f, 4); }
inline BasketShape basketOf(const Basket& b, float w, bool lines) {  // at the side, from top to bottom
    BasketShape o;
    const float in = w - 40.f;
    o.why = rowsOf(b.why, in, kLeast, 4);
    const float most = in - vhnote::wide(say("Total"), 24.f) - 16.f;
    o.total = sizeFor(say(b.total), most, 36.f, 24.f);
    float all = 0.f;
    if (lines) for (const Line& l : b.lines) o.lines.push_back(basketLine(l, in)), all += tall(o.lines.back(), 27.f) + 11.f;
    o.h = 60.f + std::min(all, 260.f) + 14.f + 56.f + tall(o.why, 26.f) + (b.pays || !b.why.empty() ? 80.f : 0.f) + 12.f;
    return o;
}
struct TillShape { Rows why; float h = 0.f, button = 0.f; };
inline float payW(const Basket& b) { return !b.pays && b.why.empty() ? 0.f : std::max(200.f, vhnote::wide(say(b.button.empty() ? "Pay" : b.button), 26.f) + 56.f); }
inline TillShape tillOf(const Basket& b, float w) {  // under everything: one line with the total and the button
    TillShape o;
    o.button = std::min(payW(b), w * 0.5f), o.why = rowsOf(b.why, w - 40.f - (o.button > 0.f ? o.button + 20.f : 0.f), kLeast, 5);
    o.h = std::max(92.f, 26.f + 44.f + tall(o.why, 26.f) + 24.f);
    return o;
}
inline float stageText(const StageShape& s, float w) { return w - 40.f - (s.pic > 0.f ? s.pic + 20.f : 0.f); }
inline StageShape stageOf(const Page& p, const std::vector<int>& things, float w, bool pictures) {  // the same for all of them, so that nothing jumps from one to the next
    StageShape o;
    size_t bars = 0;
    float name = 0.f;
    for (const int n : things) if (pictures && !p.items[static_cast<size_t>(n)].picture.empty()) o.pic = 256.f;
    for (const int n : things) {
        const Item& i = p.items[static_cast<size_t>(n)];
        if (!i.thing()) continue;
        const float room = stageText(o, w);
        o.top = std::max(o.top, (i.tag.empty() || o.pic > 0.f ? 0.f : 38.f) + tall(rowsOf(i.text, room, 28.f, 4), 36.f) + tall(rowsOf(i.sub, room, kLeast, 7), 26.f));
        o.lock = std::max(o.lock, tall(rowsOf(i.refusal(), w - 40.f, kLeast, 3), 26.f));
        bars = std::max(bars, std::min<size_t>(i.bars.size(), 7));
        for (const Bar& b : i.bars) name = std::max(name, vhnote::wide(say(b.name), kLeast)), o.against = o.against || b.was >= 0.f;
        o.take = std::max(o.take, vhnote::wide(say(i.act >= 0 && !i.price.empty() ? "Buy" : "Choose"), 25.f) + 64.f);
    }
    o.take = std::max(200.f, o.take);
    if (o.pic > 0.f) o.top = std::max(o.top, o.pic * 9.f / 16.f);
    o.columns = bars > 3 && name < (w - 60.f) / 2 * 0.45f ? 2 : 1;
    if (bars) o.bars = 30.f + static_cast<float>((bars + static_cast<size_t>(o.columns) - 1) / static_cast<size_t>(o.columns)) * 34.f + 8.f;
    o.h = 18.f + o.top + 12.f + o.bars + (o.lock > 0.f ? o.lock + 8.f : 0.f) + 62.f + 18.f;
    return o;
}
struct Saying { Rows rows; float name = 0.f; };  // name: how much of the first row is the name
inline Saying sayingOf(const Person& who, float w, float px) {
    Saying o;
    const std::string name = say(who.name), says = say(who.says);
    if (name.empty() && says.empty()) return o;
    const std::string head = name.empty() || says.empty() ? name : name + ": ";
    o.rows = vhnote::lines(head + says, w, px, 12), o.name = vhnote::wide(head, px);
    return o;
}
inline std::string placeOf(const Def& d) { return d.place.empty() || (d.place[0] >= 'a' && d.place[0] <= 'z') ? std::string() : d.place; }  // "food" is a kind of place and "Ocean Drive" a name
inline std::string titleOf(const Page& p, const Def& d) { return p.title.empty() ? d.name : p.title; }
inline std::string subOf(const Page& p, const Def& d, size_t depth) { return !p.sub.empty() ? p.sub : depth > 1 && !p.title.empty() ? d.name : placeOf(d); }

// ---- which form an item has
inline bool readOnly(const Item& i) { return !i.focus() && (i.kind != Item::ROW || !i.thing()); }
inline int formOf(const Item& i, int form) {  // FORM: that of its flow. F_OFFER: what has a price is a tile like the others there
    if ((form == F_GOOD || form == F_TILE) && i.thing()) return F_GOOD;
    if (i.kind == Item::HEAD || i.kind == Item::SECTION || i.kind == Item::TEXT || i.kind == Item::BAR || i.kind == Item::CHART || i.kind == Item::CARD || i.kind == kEmpty) return F_READ;
    return form == F_TILE || form == F_OFFER ? F_TILE : form == F_BRIEF && i.thing() ? F_BRIEF : F_LINE;
}
inline std::string sectionOf(const Page& p, int item) {  // the heading over it
    for (int n = item; n-- > 0;) if (p.items[static_cast<size_t>(n)].kind == Item::SECTION) return p.items[static_cast<size_t>(n)].text;
    return {};
}
constexpr size_t kPiece = 3;  // so many rows of a long text stay together: it can be scrolled through where there is little room
constexpr float kTextPx = 21.f, kTextStep = 29.f;
inline Rows textRows(const Item& i, float w) { return rowsOf(i.text, w - 8.f, kTextPx, 40); }

// The rows of a flow. CELL: how wide the things that stand side by side are at least; 0: everything has a row of its own.
inline void fill(Flow& f, const Page& p, const std::vector<int>& items, int form, float cell, bool numbers, float equal = 0.f) {
    f.rows.clear();
    const int most = cell > 0.f ? std::max(1, static_cast<int>((f.at.w + kSpace) / (cell + kSpace))) : 1;
    f.cell = most > 1 ? (f.at.w - kSpace * static_cast<float>(most - 1)) / static_cast<float>(most) : f.at.w;
    if (form == F_TILE || form == F_OFFER) f.cell = std::min(f.cell, form == F_TILE && cell < 310.f ? 330.f : 430.f);
    float y = 0.f;
    int filled = 0;  // in the last row; 0: nothing may stand beside it
    for (const int n : items) {
        const Item& i = p.items[static_cast<size_t>(n)];
        const int as = formOf(i, form);
        if (i.kind == Item::TEXT) {
            const size_t all = textRows(i, f.at.w).size();
            for (size_t from = 0; from < std::max<size_t>(all, 1); from += kPiece) {
                const size_t part = std::min(kPiece, all - std::min(all, from));
                const float h = static_cast<float>(part) * kTextStep + (from + kPiece >= all ? 14.f : 0.f);
                f.rows.push_back({{n}, y, h, static_cast<int>(from), static_cast<int>(part)}), y += h;
            }
            filled = 0;
            continue;
        }
        const bool side = as == F_GOOD || as == F_TILE || (cell > 0.f && as == F_LINE && form == F_KEY && shortKey(i, f.cell));
        const float w = side ? f.cell : f.at.w, gap = as == F_READ ? 8.f : 10.f;
        float h = as == F_GOOD ? goodOf(i, w).h : as == F_TILE ? tileOf(i, w, numbers, sectionOf(p, n)).h : as == F_READ ? infoOf(i, w).h : lineOf(i, w, numbers && i.focus(), readOnly(i), as == F_BRIEF).h;
        if (side) h = std::max(h, equal);
        h += side ? kSpace : gap;
        if (side && filled > 0 && filled < most) {
            Row& r = f.rows.back();
            r.items.push_back(n), r.h = std::max(r.h, h), y = r.top + r.h, ++filled;
            continue;
        }
        f.rows.push_back({{n}, y, h}), y += h, filled = side ? 1 : 0;
    }
}
inline float highest(const Flow& f) {  // the highest row: a list is never less high
    float h = 0.f;
    for (const Row& r : f.rows) h = std::max(h, r.h - 8.f);
    return h;
}
inline float need(const Flow& f) { return f.rows.empty() ? 0.f : f.all() - 8.f; }  // without the gap after the last row
}  // namespace small

// What a page has, sorted. FIRST: what you choose from; SECOND: what is read, or what stands beside a large thing.
struct Sorted { std::vector<int> first, second, things; bool pictures = false; };
template <class Second> Sorted sorted(const Page& p, int chosen, Second&& second) {
    Sorted o;
    std::vector<int> heads;  // a heading stands where the first thing under it stands
    for (int n = 0; n < static_cast<int>(p.items.size()); ++n) {
        const Item& i = p.items[static_cast<size_t>(n)];
        if (chosen >= 0 && !i.group.empty() && i.group != p.groups[static_cast<size_t>(chosen)].id) continue;
        if (i.kind == Item::SECTION) { if (!i.text.empty()) heads.push_back(n); continue; }  // without words it only ends the one before
        std::vector<int>& to = second(i) ? o.second : o.first;
        to.insert(to.end(), heads.begin(), heads.end()), heads.clear(), to.push_back(n);
        if (i.thing()) o.things.push_back(n), o.pictures = o.pictures || !i.picture.empty();
    }
    std::vector<int>& rest = o.second.empty() ? o.first : o.second;
    rest.insert(rest.end(), heads.begin(), heads.end());  // nothing under it
    return o;
}

// The head: who it is, and at the right what you have. That goes under the title when both do not fit side by side.
inline void planHead(Plan& o, const Page& p, const Def& d, size_t depth, float x, float y, float w) {
    using namespace small;
    HeadShape& h = o.head;
    const std::string title = say(titleOf(p, d)), right = say(p.right);
    const float own = right.empty() ? 0.f : std::min(w - 2 * kPad, vhnote::wide(right, 22.f) + 36.f), all = w - 2 * kPad - 72.f;
    const auto fits = [&](float room) { return vhnote::wide(title, 27.f) <= room && vhnote::wide(say(subOf(p, d, depth)), kLeast) <= room; };
    h.under = own > 0.f && !fits(all - own - 20.f);
    const float room = all - (own > 0.f && !h.under ? own + 20.f : 0.f);
    h.px = sizeFor(title, room, 33.f, 26.f), h.title = vhnote::lines(title, room, h.px, 3), h.sub = rowsOf(subOf(p, d, depth), room, kLeast, 3);
    h.tile = {x + kPad, y + 18.f, 54.f, 54.f};
    const float words = tall(h.title, h.px * 1.2f) + tall(h.sub, 26.f);
    h.text = {x + kPad + 72.f, y + 18.f + std::max(0.f, (54.f - words) / 2), room, words};
    float bottom = y + 18.f + std::max(54.f, words);
    if (own > 0.f) h.right = h.under ? Box{x + kPad, bottom + 12.f, own, 46.f} : Box{x + w - kPad - own, y + 22.f, own, 46.f};
    if (h.under) bottom += 58.f;
    h.at = {x, y, w, bottom + 14.f - y};
}
// The groups side by side in AT, the chosen one among them. Where there are more than fit, a narrow button at each end leads on.
inline void planTabs(Plan& o, const Page& p, int chosen) {
    constexpr float kMore = 34.f;
    const Box& at = o.groups;
    std::vector<float> w;
    float all = -8.f;
    for (const Group& g : p.groups) w.push_back(std::min(at.w - 2 * kMore - 16.f, vhnote::wide(say(g.text), 23.f) + (g.right.empty() ? 0.f : vhnote::wide(say(g.right), 20.f) + 12.f) + 36.f)), all += w.back() + 8.f;
    size_t from = 0, to = w.size();
    const bool more = all > at.w;
    const float room = at.w - (more ? 2 * (kMore + 8.f) : 0.f);
    if (more) {
        const size_t c = static_cast<size_t>(std::max(0, chosen));
        const auto span = [&](size_t f, size_t l) { float s = -8.f; for (size_t i = f; i <= l; ++i) s += w[i] + 8.f; return s; };
        while (from < c && span(from, std::min(c + 1, w.size() - 1)) > room) ++from;
        for (to = from + 1; to < w.size() && span(from, to) <= room; ++to) {}
        while (from > 0 && span(from - 1, to - 1) <= room) --from;
    }
    float x = at.x + (more ? kMore + 8.f : 0.f);
    for (size_t i = 0; i < w.size(); ++i) {
        const bool in = i >= from && i < to, before = more && i + 1 == from, after = more && i == to;
        Box b{in ? x : before ? at.x : after ? at.x + at.w - kMore : i < from ? at.x - 400.f : at.x + at.w + 400.f, at.y, in ? w[i] : kMore, at.h};
        o.spots.push_back({S_GROUP, static_cast<int>(i), A_GROUPS, b, in || before || after, 0});
        o.spots.back().more = before ? -1 : after ? 1 : 0;
        if (in) x += w[i] + 8.f;
    }
}
inline void planSpots(Plan& o, const Page& p, int look, int digits, const int (&first)[2]) {  // everything of the two flows
    using namespace small;
    int number = 0;
    for (int which = 0; which < 2; ++which) {
        Flow& f = o.flow[which];
        if (f.rows.empty()) continue;
        f.first = std::clamp(first[which], 0, lastFirst(f)), f.last = lastFrom(f, f.first);
        for (int r = 0; r < static_cast<int>(f.rows.size()); ++r) {
            const Row& row = f.rows[static_cast<size_t>(r)];
            const bool shown = r >= f.first && r <= f.last;
            for (size_t k = 0; k < row.items.size(); ++k) {
                const Item& i = p.items[static_cast<size_t>(row.items[k])];
                const int as = formOf(i, o.form[which]);
                const bool side = as == F_GOOD || as == F_TILE || (o.form[which] == F_KEY && f.cell < f.at.w && shortKey(i, f.cell));
                const float w = side ? f.cell : f.at.w, gap = i.kind == Item::TEXT ? 0.f : side ? kSpace : as == F_READ ? 8.f : 10.f;
                const Box at{f.at.x + (side ? static_cast<float>(k) * (w + kSpace) : 0.f), f.at.y + row.top - f.rows[static_cast<size_t>(f.first)].top, w, row.h - gap};
                Spot s{S_ITEM, row.items[k], which ? A_SECOND : A_FIRST, at, shown, 0};
                if (i.kind == Item::TEXT) s.at.h = std::min(row.h, static_cast<float>(row.lines) * kTextStep);
                s.line = row.line, s.lines = row.lines;
                if (i.focus() && i.kind != kEmpty && numbered(look) && which == digits && number < 9) s.number = ++number;
                if (stepper(i)) {  // its two buttons come first, so that a click finds them
                    float m = kButtonW, right = at.x + at.w - 14.f, y = at.y + (at.h - m) / 2, all = 0.f;
                    if (as == F_GOOD) m = 38.f, right = at.x + at.w - 14.f, y = at.y + at.h - m - 10.f, all = kSmallStep;
                    else if (as == F_TILE) right = at.x + at.w - 20.f, y = at.y + at.h - m - 16.f, all = at.w - 40.f;
                    else {
                        const LineShape l = lineOf(i, w, numbered(look) && which == digits, false, as == F_BRIEF);
                        all = l.step, y = l.stepUnder ? at.y + at.h - m - 12.f : y;
                        if (l.stepUnder) all = at.w - l.left - 14.f;
                    }
                    o.spots.push_back({S_PLUS, s.index, s.area, {right - m, y, m, m}, shown, 0});
                    o.spots.push_back({S_MINUS, s.index, s.area, {right - all, y, m, m}, shown, 0});
                }
                o.spots.push_back(s);
            }
        }
    }
}
inline float aboutH(const Page& p, const std::vector<int>& things, float w) {  // the line under the goods: as high as the longest of them needs it
    size_t rows = 0;
    for (const int n : things) {
        const Item& i = p.items[static_cast<size_t>(n)];
        rows = std::max(rows, small::rowsOf(small::aboutOf(i), w - 40.f - (i.oldPrice.empty() ? 0.f : vhnote::wide(say(i.price), 22.f) + vhnote::wide(say(i.oldPrice), 20.f) + 30.f), small::kLeast, 4).size());
        if (!i.oldPrice.empty()) rows = std::max<size_t>(rows, 1);
    }
    return rows ? static_cast<float>(rows) * 26.f + 18.f : 0.f;
}

struct Frame { float size = 1.f, keep = 0.f; size_t depth = 1; bool quiet = false; };  // KEEP: how high the body of this page was before, so that it does not jump; QUIET: no room for what somebody says
inline float saysH(const small::Saying& s) { return s.rows.empty() ? 0.f : small::tall(s.rows, 29.f) + 24.f; }

inline Plan planCard(const Page& p, const Def& d, int chosen, const int (&first)[2], int bigOne, const Frame& f) {
    using namespace small;
    Plan o;
    o.window = W_CARD;
    const int look = d.look;
    const bool groups = !p.groups.empty(), basket = p.basket.there;
    // Papers lie beside what you want of a counter. A sentence or two are none: they stand over it, and the card is narrower (until 2026-12-26
    // a hotel had an empty field on the right for "Breakfast is part of it").
    int words = 0;
    bool lies = false;
    for (const Item& i : p.items)
        if (!i.focus() && i.kind != Item::SECTION) ++words, lies = lies || (i.kind != Item::HEAD && i.kind != Item::TEXT);
    lies = lies || words > 2;
    const Sorted s = sorted(p, chosen, [look, lies](const Item& i) { return look == CASE ? !i.thing() : look == MACHINE ? i.focus() : look == COUNTER ? lies && !i.focus() : false; });
    size_t things = 0;  // of all groups: the card is as wide on each of them
    for (const Item& i : p.items) things += i.thing() ? 1 : 0;
    const bool goods = things > 0 && look != COUNTER && look != MACHINE;
    const float wide = look == MACHINE ? kSmall : look == COUNTER ? (s.second.empty() || s.first.empty() ? kNarrow : kMedium) : !goods && !basket ? kMedium : look == CASE || (look == SHELF && (groups || things > 6)) ? kLarge : kMedium;
    const float w = std::min(wide, 1790.f / f.size), x = kW - kSide - w, in = w - 2 * kPad, left = x + kPad;
    const float most = std::min(d.question ? 950.f : (look == CASE || look == MIRROR) && goods ? 880.f : kTallest, 1010.f / f.size);
    planHead(o, p, d, f.depth, x, 0.f, w);
    float y = o.head.at.h;
    if (groups) o.groups = {left, y, in, kTabH}, y += kTabH + 14.f;
    const bool bubble = look == COUNTER;  // it stands over what you want of them, beside the papers
    if (const float h = bubble || f.quiet ? 0.f : saysH(sayingOf(p.person, in - 40.f, kTextPx)); h > 0.f) o.says = {left, y, in, h}, y += h + kSpace;
    const float top = y;
    float room = most - top - kFootH - 22.f;

    Flow &a = o.flow[0], &b = o.flow[1];
    const TillShape till = basket && look != SHELF ? tillOf(p.basket, look == CASE && goods ? in - 444.f : in) : TillShape{};
    const float under = till.h > 0.f ? till.h + kSpace : 0.f;
    int digits = 0;
    float body = 0.f;
    bool tight = false;
    // As high as it needs, and as it was; a list that is longer than the room ends with a whole row. BESIDE: what else needs to be as high,
    // LIST: the one that scrolls, REST: what stands over and under it.
    const auto finish = [&](float beside, const Flow& list, float rest) {
        room = std::max(room, std::min(1010.f / f.size - top - kFootH - 22.f, highest(list) + rest));  // each of its rows has room
        tight = highest(list) + rest > room;
        body = std::min(room, std::max(beside, need(list) + rest));
        if (need(list) + rest > room) {
            float whole = 0.f;
            for (const Row& r : list.rows) if (r.top + r.h - 8.f + rest <= room) whole = r.top + r.h - 8.f;
            for (const Row& r : list.rows) whole = std::max(whole, std::min(room - rest, r.h));  // and there is room for each of its rows
            body = std::max(std::min(beside, room), whole + rest);
        }
        body = std::max(body, std::min(f.keep, room));
    };
    if (look == CASE && goods) {
        const float list = std::min(420.f, in * 0.36f), rest = in - list - 24.f;
        a.at = {left, top, list, 0.f}, b.at = {left + list + 24.f, 0.f, rest, 0.f}, o.form[0] = F_BRIEF, o.form[1] = F_LINE;
        fill(a, p, s.first, F_BRIEF, 0.f, true), fill(b, p, s.second, F_LINE, 0.f, false);
        StageShape stage = stageOf(p, s.things, rest, s.pictures);
        const float least = b.rows.empty() ? 0.f : b.rows.front().h + kSpace;  // one row of what stands under it is always there
        if (stage.h + least + under > room) stage = stageOf(p, s.things, rest, false);
        finish(stage.h + (b.rows.empty() ? 0.f : need(b) + kSpace) + under, a, 0.f);
        const float high = b.rows.empty() ? body - under : stage.h;
        o.stage = {b.at.x, top, rest, high}, o.large = stage;
        a.at.h = body, b.at.y = top + high + kSpace, b.at.h = body - high - kSpace - under;
        if (basket) o.basket = {b.at.x, top + body - till.h, rest, till.h};
    } else if (look == SHELF || look == CASE || look == MIRROR) {
        const float side = basket && look == SHELF ? std::min(340.f, in * 0.42f) : 0.f, main = in - (side > 0.f ? side + 24.f : 0.f);
        const float about = goods ? aboutH(p, s.things, main) : 0.f, line = about > 0.f ? about + kSpace : 0.f;
        a.at = {left, top, main, 0.f}, o.form[0] = F_GOOD;
        fill(a, p, s.first, F_GOOD, look == MIRROR ? 260.f : 205.f, false);
        std::vector<int> rest = s.second;
        b.at = a.at, o.form[1] = F_LINE, fill(b, p, rest, F_LINE, 0.f, false);
        if (a.rows.empty()) std::swap(o.flow[0], o.flow[1]), std::swap(o.form[0], o.form[1]);
        finish(side > 0.f ? basketOf(p.basket, side, true).h : 0.f, a, line + under);
        a.at.h = body - line - under;
        if (about > 0.f) o.about = {left, top + a.at.h + kSpace, main, about};
        if (side > 0.f) o.basket = {left + main + 24.f, top, side, body};
        else if (basket) o.basket = {left, top + body - till.h, in, till.h};
    } else if (look == MACHINE) {
        digits = 1;
        a.at = {left + 20.f, top + 18.f, in - 40.f, 0.f}, b.at = {left, top, in, 0.f}, o.form[0] = F_LINE, o.form[1] = F_KEY;
        fill(a, p, s.first, F_LINE, 0.f, false), fill(b, p, s.second, F_KEY, (in - kSpace) / 2, true);
        const float glass = a.rows.empty() ? 0.f : need(a) + 32.f;
        const float half = room * 0.5f, papers = d.question ? std::max(half, room - need(b) - kSpace - under) : half;  // a question shows what it is about
        finish(0.f, b.rows.empty() ? a : b, b.rows.empty() ? 32.f + under : std::min(glass, papers) + (glass > 0.f ? kSpace : 0.f) + under);
        const float keys = b.rows.empty() ? 0.f : need(b) + kSpace, high = glass <= 0.f ? 0.f : b.rows.empty() ? body - under : std::min({glass, std::max(body * 0.5f, body - keys - under), std::max(120.f, body - highest(b) - kSpace - under)});
        if (high > 0.f) o.stage = {left, top, in, high}, a.at.h = high - 32.f, b.at.y = top + high + kSpace;
        b.at.h = top + body - under - b.at.y;
        if (basket) o.basket = {left, top + body - till.h, in, till.h};
    } else {
        const bool both = !s.first.empty() && !s.second.empty();
        const float side = both ? std::min(330.f, in * 0.42f) : 0.f, main = in - (both ? side + 20.f : 0.f);
        const float says = f.quiet ? 0.f : saysH(sayingOf(p.person, main - 40.f, kTextPx)), line = says > 0.f ? says + kSpace : 0.f;
        if (says > 0.f) o.says = {left, top, main, says};
        a.at = {left, top + line, main, 0.f}, b.at = both ? Box{left + main + 38.f, top + 16.f, side - 36.f, 0.f} : Box{left, top + line, main, 0.f}, o.form[0] = o.form[1] = F_LINE;
        fill(a, p, s.first, F_LINE, 0.f, true), fill(b, p, s.second, F_LINE, 0.f, false);
        finish(both ? need(b) + 32.f + under : 0.f, a.rows.empty() ? b : a, line + under);
        a.at.h = body - line - under, b.at.h = body - under - (both ? 32.f : line);
        if (both) o.aside = {left + main + 20.f, top, side, body - under};
        if (basket) o.basket = {left, top + body - till.h, in, till.h};
    }
    if (tight && !f.quiet && o.says.w > 0.f) {
        Frame g = f;
        return g.quiet = true, planCard(p, d, chosen, first, bigOne, g);
    }
    o.tall = body;

    // it stands in the middle of the height
    const float h = top + body + 22.f + kFootH, down = (kH - h) / 2;
    o.panel = {x, down, w, h}, o.foot = {x, down + h - kFootH, w, kFootH};
    for (Box* const m : {&o.head.at, &o.head.tile, &o.head.text, &o.head.right, &o.groups, &o.says, &o.stage, &o.basket, &o.aside, &o.about, &a.at, &b.at}) m->y += down;
    o.spots.push_back({S_LEAVE, 0, A_HEAD, {o.head.tile.x - 8.f, o.head.tile.y - 8.f, o.head.tile.w + 16.f, o.head.tile.h + 16.f}, true, 0});
    if (groups) planTabs(o, p, chosen);
    planSpots(o, p, look, digits, first);
    if (basket && (p.basket.pays || !p.basket.why.empty())) {
        const Box& k = o.basket;
        o.spots.push_back({S_PAY, 0, A_BASKET, look == SHELF ? Box{k.x + 20.f, k.y + k.h - 80.f, k.w - 40.f, 62.f} : Box{k.x + k.w - 18.f - till.button, k.y + (k.h - 60.f) / 2, till.button, 60.f}, true, 0});
    }
    if (look == CASE && goods && bigOne >= 0)
        if (const Item& i = p.items[static_cast<size_t>(bigOne)]; i.button() && i.refusal().empty()) o.spots.push_back({S_TAKE, 0, A_BASKET, {o.stage.x + o.stage.w - 18.f - o.large.take, o.stage.y + o.stage.h - 76.f, o.large.take, 58.f}, true, 0});
    return o;
}

inline Plan planStrip(const Page& p, const Def& d, int chosen, const int (&first)[2], int bigOne, const Frame& f) {
    using namespace small;
    Plan o;
    o.window = W_STRIP;
    const int look = d.look;
    const bool groups = !p.groups.empty(), basket = p.basket.there;
    const Sorted s = sorted(p, chosen, [](const Item& i) { return !i.thing() && (!i.focus() || formOf(i, F_TILE) != F_TILE); });
    const bool numbers = numbered(look), large = look == CASE && !s.things.empty();
    const float w = std::min(kStripW, 1840.f / f.size), x = (kW - w) / 2, bottom = kStripFoot - 18.f;
    const float tight = std::clamp((w - 900.f) / (kStripW - 900.f), 0.f, 1.f);  // with larger letters there is less room for each part

    // from the right: the basket, what is read, the large thing; the rest is for what you choose from
    float end = x + w;
    const auto cut = [&](float wide) { end -= wide; const Box at{end, 0.f, wide, 0.f}; return end -= 20.f, at; };
    Flow &a = o.flow[0], &b = o.flow[1];
    // goods have a picture, a number of them or an old price; what only has a price is a tile like the others
    const bool goods = std::any_of(s.things.begin(), s.things.end(), [&](int n) { const Item& i = p.items[static_cast<size_t>(n)]; return i.counts || !i.picture.empty() || !i.oldPrice.empty() || !i.tag.empty(); });
    o.form[0] = goods || large ? F_TILE : F_OFFER, o.form[1] = F_LINE;
    if (basket) o.basket = cut(300.f + 90.f * tight);
    const bool papers = !s.second.empty() && !s.first.empty();
    const bool textOnly = std::all_of(s.second.begin(), s.second.end(), [&](int n) { const int k = p.items[static_cast<size_t>(n)].kind; return k == Item::TEXT || k == Item::SECTION; });
    if (papers) o.aside = cut(basket && textOnly ? 260.f : 280.f + 100.f * tight);
    if (large) o.stage = cut((basket || papers ? 420.f : 460.f) + (basket && papers ? 60.f : 160.f) * tight);
    const float main = end + 20.f - x - (end + 20.f < x + w ? 20.f : 0.f);
    const float about = !large && goods ? aboutH(p, s.things, main) : 0.f, line = about > 0.f ? about + kSpace : 0.f;
    float tile = 0.f, body = 0.f;
    std::function<void(float)> again;  // the tiles once more, as high as this
    if (!s.first.empty()) {
        bool more = false;  // is there more on them than a name?
        size_t n = 0;
        for (const int k : s.first)
            if (const Item& i = p.items[static_cast<size_t>(k)]; i.kind != Item::SECTION) ++n, more = more || !aboutOf(i).empty() || vhnote::wide(say(i.text), 25.f) > 260.f;
        const float cell = std::min(main, goods || large ? 230.f : more ? 310.f : 236.f);
        a.at = {x, 0.f, main, 0.f};
        std::vector<int> tiles;  // a heading stands on the tiles themselves
        for (const int k : s.first) if (p.items[static_cast<size_t>(k)].kind != Item::SECTION) tiles.push_back(k);
        const int fit = std::max(1, static_cast<int>((main + kSpace) / (cell + kSpace)));
        const float wider = n > 0 && static_cast<int>(n) < fit ? std::min(goods || large ? 330.f : 430.f, (main - kSpace * static_cast<float>(n - 1)) / static_cast<float>(n)) : cell;
        fill(a, p, tiles, o.form[0], wider, numbers);
        for (const Row& r : a.rows) tile = std::max(tile, r.h - kSpace);
        fill(a, p, tiles, o.form[0], wider, numbers, tile);
        again = [&, tiles, wider](float high) { fill(a, p, tiles, o.form[0], wider, numbers, high); };
    }
    if (!s.second.empty()) b.at = papers ? Box{o.aside.x + 18.f, 0.f, o.aside.w - 36.f, 0.f} : Box{x, 0.f, std::min(main, 1160.f), 0.f}, fill(b, p, s.second, F_LINE, 0.f, false);
    if (large) o.large = stageOf(p, s.things, o.stage.w, false);
    const float papersH = b.rows.empty() ? 0.f : need(b) + (papers ? 32.f : 0.f), fixed = std::max({tile > 0.f ? tile + line : 0.f, o.large.h, basket ? basketOf(p.basket, o.basket.w, false).h : 0.f, 130.f, highest(b) + (papers ? 32.f : 0.f)});
    const float limit = std::max(fixed, kStripTallest);
    body = std::clamp(std::max({need(a) + line, papersH, f.keep}), fixed, limit);
    if (need(a) + line > body) body = std::max(fixed, std::max(std::min(papersH, limit), std::min(f.keep, limit)));  // whole rows only
    o.tall = body;
    const float top = bottom - body;
    a.at.y = top, a.at.h = body - line;
    if (tile > 0.f) {  // what the parts beside them need more is not left empty
        const float seen = std::min(static_cast<float>(a.rows.size()), std::max(1.f, std::floor((a.at.h + kSpace) / (tile + kSpace))));
        again(std::max(tile, std::min(tile + 70.f, (a.at.h - kSpace * (seen - 1.f)) / seen)));
    }
    b.at.y = top + (papers ? 16.f : 0.f), b.at.h = body - (papers ? 32.f : 0.f);
    if (about > 0.f) o.about = {x, bottom - about, main, about};
    for (Box* const m : {&o.basket, &o.aside, &o.stage}) if (m->w > 0.f) m->y = top, m->h = body;

    // over it the title, the groups and what you have; over that what somebody says
    HeadShape& h = o.head;
    const std::string title = say(titleOf(p, d)), right = say(p.right);
    const float own = right.empty() ? 0.f : vhnote::wide(right, 22.f) + 36.f, titles = std::min(w * 0.44f, w - own - 100.f);
    h.px = sizeFor(title, titles, 33.f, 26.f), h.title = vhnote::lines(title, titles, h.px, 3), h.sub = rowsOf(subOf(p, d, f.depth), titles, kLeast, 3);
    const float words = tall(h.title, h.px * 1.2f) + tall(h.sub, 26.f), high = std::max(54.f, words), used = 64.f + std::max(widest(h.title, h.px), widest(h.sub, kLeast)) + 28.f;
    float tabs = -8.f;
    for (const Group& g : p.groups) tabs += vhnote::wide(say(g.text), 23.f) + (g.right.empty() ? 0.f : vhnote::wide(say(g.right), 20.f) + 12.f) + 44.f;
    const float between = w - used - (own > 0.f ? own + 24.f : 0.f);
    const bool below = groups && tabs > between && between < 620.f;  // the groups have a line of their own
    float y = top - 16.f;
    if (below) y -= kTabH, o.groups = {x, y, w, kTabH}, y -= 12.f;
    y -= high;
    if (groups && !below) o.groups = {x + used, y + (high - kTabH) / 2, between, kTabH};
    h.at = {x, y, w, high}, h.tile = {x, y + (high - 48.f) / 2, 48.f, 48.f}, h.text = {x + 64.f, y + (high - words) / 2, titles, words};
    if (own > 0.f) h.right = {x + w - own, y + (high - 46.f) / 2, own, 46.f};
    if (const Saying q = sayingOf(p.person, w * 0.8f, 24.f); !q.rows.empty()) o.says = {x, y - 14.f - tall(q.rows, 33.f), w * 0.8f, tall(q.rows, 33.f)}, y = o.says.y;
    o.panel = {0.f, y - 26.f, kW, kH - y + 26.f}, o.foot = {x, kStripFoot, w, 44.f};

    o.spots.push_back({S_LEAVE, 0, A_HEAD, {h.tile.x - 8.f, h.tile.y - 8.f, h.tile.w + 16.f, h.tile.h + 16.f}, true, 0});
    if (groups) planTabs(o, p, chosen);
    planSpots(o, p, look, 0, first);
    if (basket && (p.basket.pays || !p.basket.why.empty())) o.spots.push_back({S_PAY, 0, A_BASKET, {o.basket.x + 20.f, bottom - 80.f, o.basket.w - 40.f, 62.f}, true, 0});
    if (large && bigOne >= 0)
        if (const Item& i = p.items[static_cast<size_t>(bigOne)]; i.button() && i.refusal().empty()) o.spots.push_back({S_TAKE, 0, A_BASKET, {o.stage.x + o.stage.w - 18.f - o.large.take, bottom - 76.f, o.large.take, 58.f}, true, 0});
    return o;
}

// ---- what lies over the window: a question, a receipt
struct AskShape { Box at, no, yes; small::Rows rows; float px = 27.f, step = 38.f, first = 0.f; };  // first: the middle of the first row
inline AskShape askOf(const Plan& p, const std::string& text, float size) {
    AskShape o;
    if (p.window == W_FULL) {
        o.rows = vhnote::lines(say(text), 600.f, 27.f, 6);
        const float high = 180.f + static_cast<float>(o.rows.size()) * 38.f, top = 606.f - high + 108.f;
        o.at = {kW / 2 - 344.f, top, 688.f, high}, o.no = {kW / 2 - 300.f, 606.f, 288.f, 72.f}, o.yes = {kW / 2 + 12.f, 606.f, 288.f, 72.f}, o.first = top + 56.f;
        return o;
    }
    const float w = p.window == W_CARD ? std::min(600.f, p.panel.w - 48.f) : 760.f, middle = p.window == W_CARD ? p.panel.x + p.panel.w / 2 : kW / 2;
    o.px = 25.f, o.step = 34.f, o.rows = vhnote::lines(say(text), w - 60.f, o.px, 12);
    const float high = 30.f + small::tall(o.rows, o.step) + 24.f + 62.f + 26.f, edge = 24.f / size;
    float y = p.window == W_CARD ? p.panel.y + (p.panel.h - high) / 2 : small::kStripFoot - 18.f - high;
    if (p.window == W_CARD) y = std::clamp(y, kH / 2 - kH / 2 / size + edge, std::max(kH / 2 - kH / 2 / size + edge, kH / 2 + kH / 2 / size - edge - high));  // never out of the picture
    const float half = (w - 60.f - 14.f) / 2;
    o.at = {middle - w / 2, y, w, high}, o.no = {o.at.x + 30.f, y + high - 88.f, half, 62.f}, o.yes = {o.no.x + half + 14.f, o.no.y, half, 62.f}, o.first = y + 30.f + o.step / 2;
    return o;
}
struct ReceiptShape { Box at, ok; small::Rows title, place, text; std::vector<small::Rows> lines; size_t shown = 0; float total = 32.f; };
inline ReceiptShape receiptOf(const Plan& p, const Page& page, const Def& d, float size) {
    using namespace small;
    ReceiptShape o;
    const Receipt& r = page.receipt;
    if (p.window == W_FULL) return o.at = {kW / 2 - 270.f, 130.f, 540.f, 816.f}, o.ok = {kW / 2 - 230.f, 850.f, 460.f, 72.f}, o;
    const float w = 460.f, in = w - 56.f, most = std::min(p.window == W_CARD ? 900.f : 880.f, 1020.f / size);
    o.title = rowsOf(r.title.empty() ? "Receipt" : r.title, in, 28.f, 2), o.place = rowsOf(placeOf(d).empty() ? d.name : placeOf(d), in, kLeast, 2), o.text = rowsOf(r.text, in, kLeast, 5);
    o.total = sizeFor(say(r.total), in - vhnote::wide(say("Total"), 25.f) - 16.f, 34.f, 22.f);
    const float fixed = 26.f + tall(o.title, 36.f) + tall(o.place, 26.f) + 18.f + 18.f + 58.f + (o.text.empty() ? 0.f : tall(o.text, 26.f) + 8.f) + 14.f + 62.f + 26.f;
    float high = 0.f, all = 0.f;
    for (const Line& l : r.lines) o.lines.push_back(basketLine(l, in)), all += tall(o.lines.back(), 27.f) + 9.f;
    const float room = most - fixed;
    for (const Rows& l : o.lines) {
        const float h = tall(l, 27.f) + 9.f;
        if (all > room && high + h > room - 32.f) break;
        high += h, ++o.shown;
    }
    if (o.shown < o.lines.size()) high += 32.f;  // "and 3 more"
    const float tallAll = fixed + high;
    o.at = p.window == W_CARD ? Box{kW - kSide - w, (kH - tallAll) / 2, w, tallAll} : Box{(kW - w) / 2, kH - 36.f / size - tallAll, w, tallAll};
    o.ok = {o.at.x + 28.f, o.at.y + tallAll - 88.f, in, 62.f};
    return o;
}
}  // namespace vhscreen
