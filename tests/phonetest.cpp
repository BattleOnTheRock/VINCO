// The apps on the phone (menu/phone_core.h) without the game: focus, keys, confirming, pages that change or vanish, places.
#include <windows.h>

#include "../menu/phone_core.h"

#include <cstdio>

using namespace vhphone;
static int g_bad = 0, g_all = 0;
static void expect(bool ok, const char* what) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL  %s\n", what);
}
static const Box kGlass{1400.f, 300.f, 400.f, 700.f};
static Phone g_p;
static void run(float t) { for (; t > 0.f; t -= 0.05f) g_p.tick(0.05f, {}, kGlass); }
static void press(int k) {
    run(0.3f);
    Input in;
    in.keys = {k};
    g_p.tick(0.01f, in, kGlass);
}
static Item row(const char* text, int act, const char* open = "") {
    Item i;
    i.text = text, i.act = act, i.open = open;
    return i;
}
static int g_cuts = 0, g_out = 0, g_texts = 0;
static float g_l, g_t, g_r, g_b;
static std::string g_saw;  // the texts drawn, one after the other
static void seen(float x, float y) {
    if (x < g_l - 0.001f || x > g_r + 0.001f || y < g_t - 0.001f || y > g_b + 0.001f) ++g_out;
}
static void dRect(float x, float y, float w, float h, uint32_t) { seen(x, y), seen(x + w, y + h); }
static void dPoly(const float* p, int n, uint32_t) { for (int i = 0; i < n; ++i) seen(p[2 * i], p[2 * i + 1]); }
static void dText(const char* s, float x, float y, float size, uint32_t, int align) {
    const float w = vhlaunchui::textWidth(s, size);
    x -= align == 1 ? w / 2 : align == 2 ? w : 0.f;
    g_saw += s, g_saw += "|";
    ++g_texts, seen(x, y), seen(x + w, y + size);
}
static void draw() {
    const Canvas c{dRect, dPoly, dText, nullptr, false, &g_cuts};
    g_l = kGlass.x / kW, g_t = kGlass.y / kH, g_r = (kGlass.x + kGlass.w) / kW, g_b = (kGlass.y + kGlass.h) / kH;
    g_out = g_texts = 0, g_saw.clear();
    g_p.draw(c, kGlass, "12:34", "VINC");
}

int main() {
    static int money = 100, step = 1, asked = 0;
    static bool there = true;
    App bank;
    bank.key = "m:bank", bank.name = "Bank", bank.icon = I_BANK, bank.badge = 3;
    bank.fill = [](const std::string& path, Page& out) {
        ++asked;
        if (!there) return false;
        out.title = path.empty() ? "Bank" : path;
        Item head;
        head.kind = Item::HEAD, head.text = "Account", head.right = "$" + std::to_string(money);
        out.items.push_back(head);
        if (path == "long") {
            for (int i = 0; i < 40; ++i) out.items.push_back(row(("Row " + std::to_string(i)).c_str(), i));
            return true;
        }
        if (path == "paper") {  // a contract: a card, much to read, and one dangerous button far down
            out.items.clear();
            Item k, t, b = row("End it", 9);
            k.kind = Item::CARD, k.text = "Contract", k.sub = "Owner", k.right = "valid";
            for (int i = 0; i < 6; ++i) k.fields.emplace_back("Field " + std::to_string(i), "value");
            t.kind = Item::TEXT, t.text = "A paragraph of the contract that is long enough to take three lines on the glass, so that all of them together do not fit on it.";
            b.danger = true, b.confirm = "Really?";
            out.items = {k, t, t, t, t, t, t, b};
            return true;
        }
        if (path == "words") {
            Item t;
            t.kind = Item::TEXT, t.text = "Only something to read, and nothing to choose in it.";
            for (int i = 0; i < 12; ++i) out.items.push_back(t);
            return true;
        }
        out.items.push_back(row("Bills", -1, "bills"));
        out.items.push_back(row("Pay", 7));
        Item s = row("How much", 8);
        s.kind = Item::STEP, s.right = std::to_string(step);
        out.items.push_back(s);
        Item b = row("Take the loan", 9);
        b.kind = Item::BUTTON, b.confirm = "Really?";
        out.items.push_back(b);
        b.text = "Bankrupt", b.act = 10, b.danger = true;
        out.items.push_back(b);
        b = row("Off", 11), b.why = "Not today";
        out.items.push_back(b);
        out.items.push_back(row("All rows", -1, "long"));
        Item k;
        k.kind = Item::CARD, k.text = "Licence", k.sub = "Somebody", k.right = "valid", k.fields = {{"Points", "0"}, {"Since", "day 4"}, {"Class", "E"}};
        out.items.push_back(k);
        k = {}, k.kind = Item::CHART, k.text = "Price", k.right = "$12", k.points = {1.f, 2.f, 1.5f, 3.f};
        out.items.push_back(k);
        return true;
    };
    static int last = 0;
    bank.press = [](int act, int dir) {
        last = act;
        if (act == 7) money -= 10;
        if (act == 8) step += dir;
        if (act == 12) g_p.remove("m:bank");
    };
    expect(g_p.add(bank), "an app is taken");
    App mail = bank;
    mail.key = "m:mail", mail.name = "Mail", mail.badge = 0;
    mail.fill = [](const std::string&, Page& out) { out.title = "Mail", out.items.push_back(row("Take me away", 12)); return true; };
    g_p.add(mail);
    App none;
    none.key = "x";
    expect(!g_p.add(none), "an app without a page is refused");
    expect(g_p.add(mail) && g_p.apps().size() == 2, "the same app twice stays one");
    expect(g_p.badges() == 3, "badges are summed");

    press(K_ENTER);
    expect(!g_p.isOpen() && g_p.app().empty(), "closed: no key does anything");
    g_p.open();
    draw();
    expect(g_out == 0 && g_texts > 4, "the home screen stays on the glass");
    Input now;
    now.keys = {K_ENTER};
    g_p.tick(0.01f, now, kGlass);
    expect(g_p.app().empty(), "nothing counts in the first quarter of a second");
    press(K_ENTER);
    expect(g_p.app() == "m:bank" && g_p.page().title == "Bank", "Enter opens the first app");
    expect(g_p.focus() == 1, "the focus starts on the first thing to choose");
    draw();
    expect(g_out == 0, "an app's page stays on the glass");
    press(K_ENTER);
    expect(g_p.path() == "bills", "a row leads to its page");
    press(K_BACK);
    expect(g_p.path().empty() && g_p.app() == "m:bank" && g_p.focus() == 1, "Backspace goes back to the same row");
    press(K_DOWN), press(K_ENTER);
    expect(money == 90 && last == 7, "Enter does it once");
    expect(g_p.page().items[0].right == "$90", "and the page shows the new value at once");
    now.keys = {K_ENTER, K_ENTER, K_ENTER};
    run(0.3f), g_p.tick(0.01f, now, kGlass);
    expect(money == 80, "three presses in one frame count once");
    press(K_DOWN), press(K_RIGHT), press(K_RIGHT), press(K_LEFT);
    expect(step == 2, "left and right change a value");
    press(K_DOWN), press(K_ENTER);
    expect(g_p.asking() && last == 8, "a question before it is done");
    draw();
    expect(g_out == 0, "the question stays on the glass");
    press(K_LEFT), press(K_ENTER);
    expect(!g_p.asking() && last == 8, "Cancel does nothing");
    press(K_ENTER), press(K_ENTER);
    expect(last == 9, "Confirm does it");
    press(K_DOWN), press(K_ENTER), press(K_ENTER);
    expect(last == 9 && !g_p.asking(), "a dangerous one starts on Cancel");
    press(K_ENTER), press(K_BACK);
    expect(last == 9 && !g_p.asking() && g_p.app() == "m:bank", "Backspace leaves the question, not the app");
    press(K_ENTER), asked = 0, run(3.f);
    expect(g_p.asking() && asked == 0, "the page does not change under an open question: the answer belongs to the row that was asked for");
    press(K_BACK);
    press(K_ENTER), press(K_RIGHT), press(K_ENTER);
    expect(last == 10, "and is done after a choice");
    press(K_DOWN), press(K_ENTER);
    expect(last == 10, "what is off does nothing");
    draw();
    press(K_DOWN), press(K_ENTER);
    expect(g_p.path() == "long", "a long page");
    for (int i = 0; i < 60; ++i) press(K_DOWN), draw();
    expect(g_p.focus() == 40 && g_out == 0, "the focus reaches the last row, nothing leaves the glass");
    for (int i = 0; i < 60; ++i) press(K_UP);
    expect(g_p.focus() == 1, "and the first again");
    // the mouse
    draw();
    Input m;
    m.mx = kGlass.x + 200.f, m.my = kGlass.y + 34.f + 54.f + 76.f + 46.f + 20.f;
    run(0.3f), g_p.tick(0.01f, m, kGlass);
    expect(g_p.focus() == 2, "the pointer takes the focus");
    last = 0, m.click = true, g_p.tick(0.01f, m, kGlass);
    expect(last == 1, "a click chooses");
    draw(), run(0.3f);
    m.mx = kGlass.x + 20.f, m.my = kGlass.y + 60.f, g_p.tick(0.01f, m, kGlass);
    expect(g_p.path().empty(), "the arrow at the top goes back");
    // only text
    expect(g_p.openApp("m:bank", "words"), "opened at a page");
    press(K_DOWN), press(K_ENTER), draw();
    expect(g_p.path() == "words" && g_out == 0, "a page without a choice can be read");
    // a page whose only choice is far down
    expect(g_p.openApp("m:bank", "paper"), "a paper opens");
    draw();
    const auto saw = [](const char* s) { return g_saw.find(s) != std::string::npos; };
    expect(saw("Contract|") && saw("Field 5|") && !saw("End it|") && g_out == 0, "a page opens at its top, not at its button");
    press(K_ENTER), draw();
    expect(!g_p.asking() && saw("End it|"), "Enter does nothing to what is out of view: it shows it first");
    press(K_ENTER);
    expect(g_p.asking(), "and then it asks");
    press(K_BACK);
    for (int i = 0; i < 12; ++i) press(K_UP), draw(), expect(g_out == 0, "nothing leaves the glass on the way up");
    expect(saw("Contract|") && !saw("End it|"), "Up reads back to the top");
    run(1.2f), draw();
    expect(saw("Contract|"), "and a page made anew stays where it was read");
    press(K_DOWN), draw();
    expect(!saw("Contract|") && saw("Field 5|") && g_out == 0, "a card half out of view: what is left of it is drawn");
    for (int i = 0; i < 12; ++i) press(K_DOWN);
    press(K_ENTER);
    expect(g_p.asking(), "Down reads on to the button");
    press(K_BACK), press(K_BACK), press(K_BACK);
    g_p.openApp("m:bank"), press(K_BACK);
    expect(g_p.isOpen() && g_p.app().empty(), "back to the home screen");
    // refreshed by itself, and an app that has nothing or goes
    g_p.openApp("m:bank");
    asked = 0, money = 5, run(1.2f);
    expect(asked >= 1 && asked <= 2 && g_p.page().items[0].right == "$5", "asked again about once a second");
    there = false, run(1.2f);
    expect(g_p.page().items.size() == 1 && g_p.focus() < 0, "an app without a page says so");
    press(K_ENTER), press(K_DOWN), draw();
    there = true;
    expect(!g_p.want("nobody", ""), "an app that is not there is not opened");
    expect(g_p.want("m:mail", "") && g_p.app() == "m:bank", "another app opens with the next tick");
    run(0.05f);
    expect(g_p.app() == "m:mail", "and then it is there");
    g_p.remove("m:mail");
    expect(g_p.isOpen() && g_p.app().empty() && g_p.apps().size() == 1, "an app that goes leads home");
    press(K_BACK);
    expect(!g_p.isOpen(), "Backspace on the home screen closes it");
    // an app that takes itself away in its own function
    App self = mail;
    g_p.add(self), g_p.open(), g_p.openApp("m:mail");
    press(K_ENTER);
    expect(g_p.apps().size() == 1, "an app may remove one from its own function");
    // the place of the glass
    const float x[4] = {1500.f, 1760.f, 1505.f, 1765.f}, y[4] = {500.f, 505.f, 960.f, 965.f};
    const Box b = glassBox(x, y);
    expect(b.ok() && b.x == 1500.f && b.w == 265.f && b.h == 465.f, "a phone held upright is found");
    const float tx[4] = {1500.f, 1700.f, 1300.f, 1500.f}, ty[4] = {300.f, 500.f, 500.f, 700.f};
    expect(!glassBox(tx, ty).ok(), "a turned one is not");
    const float sx[4] = {900.f, 930.f, 900.f, 930.f}, sy[4] = {500.f, 500.f, 560.f, 560.f};
    expect(!glassBox(sx, sy).ok(), "a small one in the hand is not");
    // a page that had nothing to choose at first (it waits for the answers of other mods): the first row can be chosen when it comes
    {
        static bool rows = false;
        static int done = 0;
        App late;
        late.key = "m:late", late.name = "Late";
        late.fill = [](const std::string&, Page& out) {
            out.title = "Late";
            Item t;
            t.kind = Item::TEXT, t.text = "Nobody yet.";
            out.items.push_back(t);
            if (rows) out.items.push_back(row("First", 1)), out.items.push_back(row("Second", 2));
            return true;
        };
        late.press = [](int act, int) { done = act; };
        g_p.shut(), g_p.add(late), g_p.open(), g_p.openApp("m:late");
        press(K_DOWN), press(K_ENTER);
        draw();
        expect(done == 0 && g_saw.find("Enter chooses") == std::string::npos && g_saw.find("Backspace goes back") != std::string::npos, "nothing to choose: the foot does not say Enter");
        rows = true;
        run(1.3f), draw();
        expect(g_p.focus() == 1 && g_saw.find("Enter chooses") != std::string::npos, "the first row that comes has the focus");
        press(K_DOWN), press(K_ENTER);
        expect(done == 2, "and the keys go on from there");
        g_p.remove("m:late");
    }
    // where ours stands
    {
        const float unknown[4] = {};
        const Spot over = spotOf(true, x, y, false, 0);
        expect(over.how == Spot::OVER && over.glass.x == 1500.f && over.glass.h == 465.f && !over.hintLeft, "an upright phone: over it");
        // the corners of the glass in the pictures of 2026-12-22 (1600 wide there), the phone at a slant close to the eyes
        const float px[4] = {792.f, 1149.6f, 687.6f, 1051.2f}, py[4] = {188.4f, 206.4f, 843.6f, 896.4f};
        for (const int size : {0, 1, 2}) for (const bool seen : {true, false}) {
            const Spot s = spotOf(seen, seen ? px : unknown, seen ? py : unknown, true, size);
            expect(s.how == Spot::BESIDE && s.glass.x >= s.hand.x + s.hand.w && s.glass.x + s.glass.w <= kW && s.glass.y >= 0.f && s.glass.y + s.glass.h <= kH, "a slanted one: beside it, clear of it, on the screen");
            expect(s.hintLeft && s.hintX == s.glass.x, "and our key is named where the apps open");
        }
        for (const int size : {0, 1, 2}) for (const bool seen : {true, false}) {  // ours open: one phone, where the handset was
            const Spot s = spotOf(seen, seen ? px : unknown, seen ? py : unknown, true, size, true);
            expect(std::fabs(s.glass.x + s.glass.w / 2 - s.hand.x - s.hand.w / 2) < 1.f && s.glass.h >= 0.55f * kH && s.glass.y >= 0.f && s.glass.y + s.glass.h <= kH && s.glass.x >= 0.f, "ours open: in the place of the handset, on the screen");
        }
        const float rx[4] = {1500.f, 1850.f, 1400.f, 1750.f}, ry[4] = {200.f, 220.f, 850.f, 900.f};
        const Spot left = spotOf(true, rx, ry, true, 1);
        expect(left.how == Spot::BESIDE && left.glass.x + left.glass.w <= 1400.f, "no room at the right: at its left");
        const float wild[4] = {-9000.f, 9000.f, -9000.f, 9000.f}, tiny[4] = {900.f, 910.f, 900.f, 910.f};
        expect(spotOf(true, wild, wild, false, 0).how == Spot::USUAL && spotOf(true, tiny, tiny, false, 0).how == Spot::USUAL && spotOf(false, unknown, unknown, false, 0).how == Spot::USUAL, "nonsense or nothing: the usual place");
        for (const int size : {0, 1, 2}) {
            const Spot s = spotOf(false, unknown, unknown, false, size);
            expect(s.glass.x >= 0.f && s.glass.y >= 0.f && s.glass.x + s.glass.w <= kW && s.glass.y + s.glass.h <= kH && s.hintY > 0.f, "the usual place is on the screen in each size");
        }
    }
    std::printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
