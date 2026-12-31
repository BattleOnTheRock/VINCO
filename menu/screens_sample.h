// A small shop for each of the looks, with nothing behind it: no money and no goods of the game. The release test opens them in
// the game (release_screens.inc), tests/screenstest.cpp plays them through and tools/screens_preview.cpp draws them.
#pragma once
#include "screens_core.h"

namespace vhscreen::sample {

struct State {
    std::map<std::string, int> basket;  // name -> how many
    bool paid = false, sure = false;
    int amount = 100, paidTimes = 0, closed = -1, closes = 0;
    long long wallet = 1260;
};
inline State g_state;

inline std::string money(long long n) {
    std::string s = std::to_string(n < 0 ? -n : n);
    for (int at = static_cast<int>(s.size()) - 3; at > 0; at -= 3) s.insert(static_cast<size_t>(at), ",");
    return (n < 0 ? "-$" : "$") + s;
}
struct Goods { const char* group; const char* name; const char* sub; const char* picture; int price, old; const char* tag; const char* lock; };
inline const std::vector<Goods>& goods() {  // the pictures: three cars whose models the menu knows for certain
    static const std::vector<Goods> all = {
        {"food", "Breakfast burrito", "Fills you up for hours", "0x1E4C5B339626C217", 9, 12, "New", ""},
        {"food", "Coconut water and a very long name", "Cold from the shelf", "0xBF0A70C52349C98F", 4, 0, "", ""},
        {"food", "Key lime pie", "A slice", "0xAFB9906D03F76A66", 6, 0, "", ""},
        {"food", "Fried chicken", "Eight pieces", "", 14, 0, "", ""},
        {"food", "Fruit salad", "Mango, melon, pineapple", "", 7, 0, "", ""},
        {"food", "Swordfish", "Fresh from the harbour", "", 32, 0, "", "Sold out until tomorrow"},
        {"food", "Pasta", "For two", "", 11, 0, "", ""},
        {"food", "Cookies", "", "", 3, 0, "", ""},
        {"food", "Doughnuts", "A box of six", "", 8, 10, "", ""},
        {"food", "Rice and beans", "", "", 5, 0, "", ""},
        {"food", "Hot dog", "With everything", "", 6, 0, "", ""},
        {"food", "Waffles", "", "", 7, 0, "", ""},
        {"food", "Toast", "", "", 2, 0, "", ""},
        {"drink", "Coffee", "Black", "0x1E4C5B339626C217", 3, 0, "", ""},
        {"drink", "Water", "Half a litre", "", 2, 0, "", ""},
        {"drink", "Beer", "Six cans", "", 12, 0, "", "Only from 21"},
        {"health", "Bandage", "Stops a light bleeding", "", 18, 0, "", ""},
    };
    return all;
}
inline Item row(const std::string& text, const std::string& right = "", const std::string& sub = "", int kind = Item::ROW, int tone = 0) {
    Item i;
    i.kind = kind, i.text = text, i.right = right, i.sub = sub, i.tone = tone;
    return i;
}
inline long long total() {
    long long n = 0;
    for (const Goods& g : goods()) if (const auto it = g_state.basket.find(g.name); it != g_state.basket.end()) n += static_cast<long long>(it->second) * g.price;
    return n;
}
inline void addBasket(Page& p, bool always) {
    p.basket.there = always || total() > 0;
    for (const Goods& g : goods())
        if (const auto it = g_state.basket.find(g.name); it != g_state.basket.end() && it->second > 0) p.basket.lines.push_back({g.name, money(static_cast<long long>(it->second) * g.price), it->second});
    p.basket.total = money(total()), p.basket.pays = true;
    if (!total()) p.basket.why = "Your basket is empty";
    else if (total() > g_state.wallet) p.basket.why = "You do not have that much with you";
}
inline bool fill(int look, const std::string& path, Page& p) {
    const auto put = [&p](Item i) { p.items.push_back(std::move(i)); };
    p.right = "Wallet " + money(g_state.wallet);
    if (g_state.paid) {
        p.receipt.there = true, p.receipt.lines = {{"Breakfast burrito", "$18", 2}, {"Coffee", "$3", 1}}, p.receipt.total = "$21";
        p.receipt.text = "Thank you, and have a nice day. Nothing was really paid here.";
    }
    if (path == "more") {
        p.title = "More about it";
        put(row("Everything here is made up. No money moves and nothing goes into your bag.", "", "", Item::TEXT));
        return true;
    }
    if (look == SHELF) {
        p.title = "Corner shop", p.groups = {{"food", "Food", "13", "", false, -1}, {"drink", "Drinks", "3", "", false, -1}, {"health", "Health", "1", "", false, -1}, {"more", "About this shop", "", "more", false, -1}};
        for (const Goods& g : goods()) {
            Item i = row(g.name, "", g.sub);
            i.group = g.group, i.picture = g.picture, i.price = money(g.price), i.tag = g.tag, i.lock = g.lock;
            if (g.old) i.oldPrice = money(g.old);
            const auto it = g_state.basket.find(g.name);
            i.count = it == g_state.basket.end() ? 0 : it->second, i.counts = true, i.most = 20;
            put(i);
        }
        addBasket(p, true);
    } else if (look == CASE) {
        p.title = "Show room", p.groups = {{"new", "New", "", "", false, -1}, {"used", "Second hand", "", "", false, -1}};
        const struct { const char* name; const char* pic; const char* sub; int price, old; float speed, room, brakes; const char* tag; const char* lock; const char* group; } cars[] = {
            {"Gauntlet", "0x1E4C5B339626C217", "Two doors, a lot of noise. Goes to 100 in under five seconds.", 48500, 52000, 0.82f, 0.35f, 0.6f, "Offer", "", "new"},
            {"Stanier", "0xBF0A70C52349C98F", "Four doors and room for everybody.", 18200, 0, 0.5f, 0.7f, 0.45f, "", "", "new"},
            {"Minivan", "0xAFB9906D03F76A66", "For a family, or for a lot of boxes.", 15900, 0, 0.35f, 0.95f, 0.4f, "", "You need a driving licence for this one", "new"},
            {"Stanier, second hand", "0xBF0A70C52349C98F", "One owner, no papers.", 6400, 0, 0.45f, 0.7f, 0.3f, "", "", "used"}};
        for (const auto& c : cars) {
            Item i = row(c.name, "", c.sub);
            i.picture = c.pic, i.price = money(c.price), i.tag = c.tag, i.lock = c.lock, i.group = c.group, i.act = 1;
            i.confirm = "Buy the " + std::string(c.name) + " for " + money(c.price) + "?";
            if (c.old) i.oldPrice = money(c.old);
            i.bars = {{"Speed", c.speed, 0.6f}, {"Room", c.room, 0.35f}, {"Brakes", c.brakes, 0.6f}};
            put(i);
        }
        Item s = row("Instalments", "12 months", "At 2.0 % a month", Item::STEP);
        s.act = 5, put(s);
        Item b = row("Take a test drive", "", "", Item::BUTTON);
        b.act = 6, put(b);
        Item m = row("More about it");
        m.open = "more", put(m);
    } else if (look == MIRROR) {
        p.title = "Clothes shop", p.groups = {{"top", "Tops", "", "", false, -1}, {"legs", "Trousers", "", "", false, -1}, {"feet", "Shoes", "", "", false, -1}, {"hats", "Hats", "", "", false, -1}};
        static const char* const names[] = {"Linen shirt", "Striped shirt", "Bowling shirt", "Tank top", "Hoodie", "Leather jacket", "Rain coat", "T-shirt", "Sweater", "Vest"};
        int n = 0;
        for (const char* name : names) {
            Item i = row(name, "", n % 3 == 0 ? "Cotton, four colours" : "Cotton");
            i.group = "top", i.picture = n % 2 ? "" : "0x1E4C5B339626C217", i.price = money(35 + 15 * n), i.act = 10 + n;
            if (n == 1) i.tag = "You wear it";
            if (n == 5) i.lock = "Not in your size";
            put(i), ++n;
        }
        Item off = row("Put your own things back on", "", "", Item::BUTTON);
        off.act = 30, off.danger = true, put(off);
        addBasket(p, true);
    } else if (look == MACHINE) {
        p.title = "Cash machine";
        put(row("Your account", "$8,420", "Wallet " + money(g_state.wallet), Item::HEAD));
        for (const int n : {20, 100, 500}) {
            Item i = row("Take out " + money(n), "", "", Item::BUTTON);
            i.act = 40 + n, put(i);
        }
        Item all = row("Pay everything in", money(g_state.wallet), "Into your account");
        all.act = 41, put(all);
        Item s = row("Another amount", money(g_state.amount), "", Item::STEP);
        s.act = 42, put(s);
        Item b = row("The last bookings");
        b.open = "more", put(b);
        Item l = row("Loan", "", "");
        l.act = 43, l.lock = "Only at the counter", put(l);
    } else if (look == HALL) {  // a stage with one of everything that can be drawn there
        p.title = "Game room", p.groups = {{"one", "The table", "", "", true, -1}, {"two", "About it", "", "more", false, -1}};
        p.rail.there = true, p.rail.title = "Game room", p.rail.sub = "Level 2", p.rail.sign = "crown", p.rail.lines = {{"Visits", "12", 0}, {"Rounds won", "48 %", 1}};
        const auto thing = [&p](int kind, float x, float y, float w, float h, float r, uint32_t colour) -> vhhall::Thing& {
            vhhall::Thing t;
            t.kind = kind, t.x = x, t.y = y, t.w = w, t.h = h, t.r = r, t.colour = colour;
            return p.scene.things.push_back(t), p.scene.things.back();
        };
        p.scene.there = true, p.scene.clock = 1;
        thing(vhhall::BOX, 0, 0, 1520, 720, 22, 0x101A21FFu), thing(vhhall::RING, 30, 30, 700, 300, 20, 0xF7C948FFu).thick = 3, thing(vhhall::DISC, 380, 180, 500, 240, 0, 0x0F5A44FFu), thing(vhhall::GLOW, 380, 180, 400, 200, 0, 0xFFFFFFFFu).alpha = 0.3f;
        { auto& t = thing(vhhall::WEDGE, 1400, 120, 0, 0, 60, 0xE5383BFFu); t.a0 = 0, t.a1 = 90; }
        { auto& t = thing(vhhall::LINE, 40, 350, 0, 0, 0, 0x4FF0C0FFu); t.x2 = 700, t.y2 = 350, t.thick = 3; }
        thing(vhhall::TEXT, 60, 70, 0, 0, 0, 0xF2F6FAFFu).text = "Place your stake", p.scene.things.back().size = 26;
        for (int i = 0; i < 4; ++i) { auto& t = thing(vhhall::CARD, 200.f + 110.f * static_cast<float>(i), 190, 92, 0, 0, 0xFFFFFFFFu); t.rank = 1 + i * 4, t.suit = 1 + i, t.down = i == 3, t.at = 200.f * static_cast<float>(i), t.ms = 300, t.has[0] = true, t.fx = 1200; }
        thing(vhhall::CHIP, 640, 250, 0, 0, 24, 0xC02739FFu).text = "25", p.scene.things.back().count = 4;
        { auto& t = thing(vhhall::WHEEL, 1000, 230, 0, 0, 170, 0xFFFFFFFFu); t.inner = 80, t.size = 15, t.turn = 40, t.ball = 30, t.fturn = 0, t.has[2] = true, t.ms = 2000; for (int i = 0; i < 37; ++i) t.parts.push_back({std::to_string(i), !i ? 0x1F8A5BFFu : i % 2 ? 0xB3202FFFu : 0x161D23FFu}); }
        { auto& t = thing(vhhall::REEL, 60, 390, 160, 270, 0, 0xFFFFFFFFu); t.count = 3, t.value = 4, t.to = 0x101A21FFu; for (const char* n : {"seven", "bar", "cherry", "bell", "gem", "star", "coin", "palm", "sun"}) t.parts.push_back({n, 0}); }
        { int n = 0; for (const char* name : {"heart", "diamonds", "spade", "club", "crown", "trophy", "gift", "ticket", "arrows", "cards", "wheel", "reels"}) { thing(vhhall::SIGN, 290.f + 74.f * static_cast<float>(n % 6), 430.f + 90.f * static_cast<float>(n / 6), 0, 0, 30, 0xFFFFFFFFu).name = name; ++n; } }
        thing(vhhall::DICE, 800, 520, 90, 0, 0, 0xFAFAF5FFu).value = 5, thing(vhhall::PERSON, 960, 520, 0, 0, 56, 0x2458B8FFu).to = 0xC98F6BFFu;
        { auto& t = thing(vhhall::BURST, 1300, 420, 0, 0, 200, 0xF7C948FFu); t.count = 30, t.ms = 2000; }
        for (int i = 0; i < 3; ++i) {
            Item b = row(i == 0 ? "The table" : i == 1 ? "The wheel" : "The reel", "", "Look closer");
            b.bare = true, b.act = 1 + i;
            const float at[3][4] = {{30, 30, 700, 300}, {820, 50, 360, 360}, {60, 390, 160, 270}};
            b.spot.x = at[i][0], b.spot.y = at[i][1], b.spot.w = at[i][2], b.spot.h = at[i][3], put(b);
        }
        Item a = row("$10"); a.act = 5, a.tone = vhnote::T_GOOD, put(a);
        a = row("$50"), a.act = 6, a.lock = "Not enough chips", put(a);
        a = row("Take everything back"), a.act = 7, a.danger = true, a.confirm = "Take everything off the table?", put(a);
        a = row("Play", "", "$10"), a.act = 8, a.main = true, put(a);
        a = row("The rules"), a.open = "more", a.rail = true, put(a);
    } else {
        p.title = "Bank", p.sub = "Counter 2";
        p.person = {"Mrs. Alvarez", "Good morning. What can I do for you today? If it is about a loan, I need to see your licence and the last three wage slips."};
        Item a = row("Pay money in", "", "From your wallet into the account");
        a.act = 1, put(a);
        a = row("A loan", "", "Your credit score is 684"), a.open = "more", put(a);
        a = row("Fixed deposit", "2.4 %", "Seven days"), a.act = 2, put(a);
        a = row("How much", "$1,000", "", Item::STEP), a.act = 3, put(a);
        a = row("Close the account", "", "", Item::BUTTON), a.act = 4, a.danger = true, a.confirm = "Close the account and take out everything? This cannot be undone.", put(a);
        a = row("A safe deposit box", "", ""), a.act = 5, a.lock = "All of them are taken", put(a);
        a = row("Driving licence", "valid", "Lucia", Item::CARD, vhnote::T_GOOD), a.fields = {{"Number", "L3F2-D1084"}, {"Since", "day 12"}, {"Allows", "Cars, motorcycles"}, {"Points", "3 of 12"}}, put(a);
        a = row("Loan contract", "late", "Leonida Savings", Item::CARD, vhnote::T_WARN), a.fields = {{"Still open", "$2,400"}, {"Next instalment", "tomorrow"}}, put(a);
        put(row("Account", "$8,420")), put(row("Wages this week", "$1,250", "", Item::ROW, vhnote::T_GOOD));
    }
    return true;
}
inline std::string press(int look, int did, int index, int value) {
    State& s = g_state;
    if (did == D_COUNT) {
        size_t n = static_cast<size_t>(index - 1);  // the items of the shelf stand in the order of the goods
        if (look == SHELF && n < goods().size()) s.basket[goods()[n].name] = value;
    } else if (did == D_PAY) {
        s.paid = true, ++s.paidTimes, s.basket.clear();
    } else if (did == D_RECEIPT) {
        s.paid = false;
    } else if (did == D_ITEM && index == 42) {
        s.amount = std::clamp(s.amount + 50 * (value < 0 ? -1 : 1), 50, 2000);
    } else if (did == D_ITEM && look == CASE && index == 1) {
        s.paid = true, ++s.paidTimes;
    } else if (did == D_ITEM) {
        return "This is only a sample: nothing happens here";
    }
    return {};
}
inline Def def(int look, const std::string& over = {}) {
    static const char* const names[kLooks] = {"Corner shop", "Show room", "Clothes shop", "Cash machine", "Bank", "Game room"};
    static const char* const places[kLooks] = {"Washington Beach", "Rockford Hills", "Ocean Drive", "Leonida Savings", "Leonida Savings", "Ocean Drive"};
    static const int icons[kLooks] = {vhphone::I_BAG, vhphone::I_CAR, vhphone::I_HEART, vhphone::I_CARD, vhphone::I_BANK, vhphone::I_CARD};
    static const uint32_t colours[kLooks] = {0x3E7F5B, 0x9A4F5C, 0x5A5F9E, 0x35658A, 0x7A5C2E, 0x7B4FC4};
    Def d;
    d.key = std::string("vinco-sample:") + lookWord(look) + (over.empty() ? "" : "-over"), d.name = names[look], d.place = places[look], d.look = look, d.over = over;
    d.icon = icons[look], d.colour = colours[look];
    d.fill = [look](const std::string& path, Page& p) { return fill(look, path, p); };
    d.press = [look](int did, int index, int value) { return press(look, did, index, value); };
    d.closed = [](int why) { g_state.closed = why, ++g_state.closes; };
    return d;
}

}  // namespace vhscreen::sample
