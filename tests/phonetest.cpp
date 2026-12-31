// The apps on the phone (menu/phone_core.h) without the game: focus, keys, confirming, pages that change or vanish, places.
#include <windows.h>

#include "../menu/phone_core.h"

#include <cstdio>
#include <set>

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

// Writing, a call, what an app says, questions that wait (2026-12-26), in both sizes.
static int keyAt(const char* sign) {  // presses that key of the glass with the mouse; 0: it is not there
    run(0.3f), draw();
    for (float y = kGlass.y + kGlass.h - 4.f; y > kGlass.y; y -= 6.f) for (float x = kGlass.x + 2.f; x < kGlass.x + kGlass.w; x += 6.f) {
        const std::string was = g_p.written();
        Input in;
        in.mx = x, in.my = y, in.click = true, g_p.tick(0.001f, in, kGlass);
        if (!g_p.writing()) return 0;
        if (g_p.written() == was + sign) return 1;
        if (g_p.written().size() < was.size()) in = {}, in.keys = {K_CHAR + was.back()}, g_p.tick(0.001f, in, kGlass);  // that was Backspace
        if (g_p.written() != was) while (g_p.written().size() > was.size()) in = {}, in.keys = {K_BACK}, g_p.tick(0.001f, in, kGlass);
    }
    return 0;
}
static void newTests() {
    {
        vhnote::Note a, b, c;
        a.text = "Bank: where does it come from?", b.text = "Banco: \xC2\xBF" "de d\xC3\xB3nde sale?";
        whoAbove(a), whoAbove(b);
        expect(a.title == "Bank" && a.text == "Where does it come from?" && b.title == "Banco" && b.text == "\xC2\xBF" "De d\xC3\xB3nde sale?", "who says it stands above, the rest with a capital");
        c.text = "He said \"no: never\"", whoAbove(c);
        expect(c.title.empty() && c.text == "He said \"no: never\"", "nothing is torn out of what somebody says");
    }
    for (const bool large : {false, true}) for (const float size : {1.f, 1.3f}) {
        if (!large && size > 1.f) continue;
        g_p = Phone();
        g_p.style({large, size});
        static std::string typed, answered, closed;
        static int types = 0, fills = 0;
        typed = answered = closed = "", types = fills = 0;
        App app;
        app.key = "m:one", app.name = "One";
        app.fill = [](const std::string&, Page& out) {
            ++fills;
            Item i;
            out.title = "One", i.kind = Item::INPUT, i.text = "Your name", i.typed = typed.empty() ? "Ann" : typed, i.letters = 6, i.act = 1;
            out.items = {i, row("Below", -1, "two")};
            return true;
        };
        app.type = [](int act, const std::string& t) { types += act, typed = t; };
        g_p.add(app), g_p.open(), g_p.openApp("m:one"), run(0.5f), draw();
        expect(!g_cuts && !g_out && g_saw.find("Ann") != std::string::npos, "a field shows what is written in it");
        press(K_ENTER);
        expect(g_p.writing() && g_p.written() == "Ann", "Enter: writing, with what was there");
        const int had = fills;
        run(2.5f), draw();
        expect(fills == had, "the page stays as it was while you write");
        expect(!g_cuts && !g_out && g_saw.find("3 / 6") != std::string::npos, "everything on the glass, and how much room is left");
        press(K_CHAR + 0xE4), press(K_CHAR + ' '), press(K_CHAR + 'b'), press(K_CHAR + 'c');
        expect(g_p.written() == "Ann\xC3\xA4 b", "letters of every language, a blank, no more than there is room for");
        press(K_BACK), press(K_BACK), press(K_BACK);
        expect(g_p.written() == "Ann" && g_p.isOpen(), "Backspace takes whole letters back and never leaves");
        press(K_ENTER);
        expect(!g_p.writing() && types == 1 && typed == "Ann" && g_p.app() == "m:one", "Enter gives it to the app");
        press(K_ENTER), press(K_CHAR + 'x'), press(K_ESC);
        expect(!g_p.writing() && types == 1 && g_p.isOpen() && g_p.app() == "m:one", "Esc leaves it as it was, the page stays");
        press(K_ENTER);
        expect(keyAt("t") == 1 && g_p.written() == "Annt", "the keys on the glass, with the mouse");
        for (int i = 0; i < 4; ++i) press(K_BACK);
        expect(g_p.written().empty() && keyAt("T") == 1, "a word begins with a capital there");
        press(K_UP), press(K_DOWN), press(K_ENTER);
        expect(g_p.writing() && g_p.written().size() == 2, "and with the arrows");
        g_p.shut();
        expect(!g_p.writing() && types == 1, "shut while writing: nothing is kept");
        {   // the pointer lies anywhere on the glass, also on Cancel: who has written and presses Enter keeps it (2026-12-28)
            int tries = 0, kept = 0;
            for (float y = kGlass.y + 10.f; y < kGlass.y + kGlass.h; y += 30.f) for (float x = kGlass.x + 10.f; x < kGlass.x + kGlass.w; x += 60.f) {
                g_p.open(), g_p.openApp("m:one"), run(0.5f), draw(), press(K_ENTER);
                if (!g_p.writing()) continue;
                press(K_BACK), press(K_CHAR + 'k'), draw();
                Input over;
                over.mx = x, over.my = y, g_p.tick(0.001f, over, kGlass), run(0.3f);
                const int before = types;
                Input enter;
                enter.mx = x, enter.my = y, enter.keys = {K_ENTER}, g_p.tick(0.001f, enter, kGlass);
                ++tries, kept += types == before + 1 && !g_p.writing(), typed.clear(), g_p.shut();
            }
            expect(tries > 100 && kept == tries, "Enter keeps what was written, wherever the pointer lies");
            types = 1;
        }
        std::string number;
        g_p.open();
        Writing w;
        w.title = "Bank", w.text = "How much?", w.number = true, w.most = 4, w.then = [&number](bool kept, const std::string& t) { number = kept ? t : "no"; };
        expect(g_p.write(w), "writing without a field of a page");
        press(K_CHAR + '4'), press(K_CHAR + 'x'), press(K_CHAR + '2'), draw();
        expect(!g_cuts && !g_out && g_p.written() == "42", "a number takes digits only");
        press(K_ENTER);
        expect(number == "42", "and is given back");

        // a call
        const auto call = [](bool options) {
            vhnote::Ask a;
            a.kind = vhnote::CALL, a.name = "Control room", a.text = "What happened? Tell me where you are and stay on the line until somebody is with you.", a.seconds = 5.f, a.yes = "Come", a.no = "Later";
            if (options) a.options = {{"fire", "A fire", "", "", false}, {"police", "The police", "", "Not now", false}, {"both", "Somebody is hurt, and there is a fire as well", "$50", "", false}};
            a.answer = [](const std::string& o, const std::string& why) { answered = o, closed = why; };
            return a;
        };
        expect(!Phone().ring(call(true), I_SHIELD, true), "no call while the phone is away");
        g_p.openApp("m:one"), run(0.5f);
        const int id = g_p.ring(call(true), I_SHIELD, true);
        expect(id > Phone::kFirstId && g_p.ringing(id) && !g_p.ring(call(true), I_SHIELD, true) && !g_p.write(w), "one call at a time");
        run(0.4f), draw();
        expect(!g_cuts && !g_out && g_saw.find("Hang up") != std::string::npos && g_saw.find("0:00") != std::string::npos, "the call page: all of it on the glass");
        press(K_CHAR + '2');
        expect(g_p.ringing(id) && answered.empty(), "what is not possible now is not chosen");
        press(K_CHAR + '3');
        expect(!g_p.call() && answered == "both" && closed.empty() && g_p.app() == "m:one", "a number answers, and the app is back");
        g_p.ring(call(true), I_SHIELD, true), press(K_ENTER);
        expect(answered == "fire", "Enter takes the first answer of a call you made");
        g_p.ring(call(true), I_SHIELD, true), press(K_ESC);
        expect(answered.empty() && closed == "closed" && g_p.isOpen(), "Esc hangs up, the phone stays");
        g_p.ring(call(true), I_SHIELD, true), run(6.f);
        expect(closed == "timeout" && !g_p.call(), "nobody answers for ever");
        g_p.ring(call(true), I_SHIELD, true), g_p.shut();
        expect(closed == "closed", "the phone is put away: hung up");
        g_p.open(), run(2.f), closed = answered = "";
        g_p.ring(call(false), I_CAR, false);
        expect(g_p.plainCall(), "one who calls you wants a yes or a no");
        press(K_ENTER), run(0.6f), press(K_ENTER), draw();
        expect(g_p.call() && !g_cuts && !g_out, "Enter alone answers nothing: it was meant for the page");
        press(K_YES);
        expect(answered == "yes", "the key for yes");
        run(2.f), g_p.ring(call(false), I_CAR, false), run(0.7f), press(K_NO);
        expect(answered == "no" && closed.empty(), "the key for no");
        run(2.f), g_p.ring(call(false), I_CAR, false), run(0.7f), press(K_DOWN), press(K_ENTER);
        expect(answered == "yes", "with the arrows");
        answered = "-";
        const int back = g_p.ring(call(true), I_CAR, true);
        expect(g_p.drop(back) && !g_p.drop(back) && answered == "-", "taken back by the caller: nobody is told");

        // a strip
        vhnote::Note n;
        n.title = "Bank", n.text = "Your loan is paid out", n.amount = "+ $1,000";
        g_p.strip(n), g_p.strip(n), run(0.5f), draw();
        expect(g_p.strips().size() == 1 && g_saw.find("+ $1,000") != std::string::npos && !g_cuts && !g_out, "what an app says stands on the glass, once");
        run(2.8f);
        expect(g_p.strips().size() == 1, "long enough");
        run(1.f);
        expect(g_p.strips().empty(), "then it goes");
        g_p.strip(n), n.text = "Another one", g_p.strip(n), run(1.2f), g_p.shut();
        const auto rest = g_p.unread();
        expect(rest.size() == 1 && rest[0].text == "Another one" && g_p.strips().empty(), "put away: what nobody has read goes where the others go");
    }
    // questions that wait
    Held h;
    int opened = 0, lost = 0, shown = 0;
    const auto opens = [&opened] { return ++opened + 100; };
    const auto gone = [&lost] { ++lost; };
    for (int i = 1; i <= 7; ++i) expect(h.add(i, opens, gone) == (i <= 6), "six of them at most");
    h.tick(5.f, false);
    expect(!opened, "nothing is asked while the phone is out");
    h.tick(0.3f, true);
    expect(!opened, "not in the same moment");
    h.tick(0.2f, true), h.tick(0.1f, false), h.tick(0.1f, false);
    expect(opened == 1 && h.size() == 5, "then the first one, and the next when that is answered");
    expect(!h.close(1, &shown) && shown == 101, "taken back when it is shown: under its number there");
    expect(h.close(2, &shown) && h.size() == 4 && !lost, "taken back before: it never comes");
    h.tick(200.f, false);
    expect(lost == 4 && !h.size(), "after three minutes nobody waits any more");
}
// The look with tabs (2026-12-30): apps of the mods in fifteen houses, each thing once.
static int g_pressed = 0, g_dir = 0;
static std::string g_by;
static std::set<std::string> g_sites;
static App part(const char* key, int badge = 0) {
    App a;
    a.key = key, a.name = key, a.badge = badge;
    a.fill = [key = std::string(key)](const std::string& path, Page& out) {
        out.title = key + "/" + path;
        if ((key == "better-life:phone.web" || key == "better-life:phone.docs") && path.empty()) {
            for (const std::string& s : g_sites) if ((s[0] == 'd') == (key == "better-life:phone.docs")) out.items.push_back(row(s.c_str(), -1, s.c_str()));
            return true;
        }
        out.items.push_back(row((key + " does it").c_str(), 1));
        if (key == "better-life:economy.bank" && path.empty()) out.items.push_back(row("Bills", -1, "bills")), out.items.push_back(row("Book", -1, "book"));
        if (key == "better-life:phone.contacts" && path.empty()) out.items.push_back(row("Missed calls", -1, "missed:"));
        return true;
    };
    a.press = [key = std::string(key)](int act, int dir) { g_pressed += act, g_dir = dir, g_by = key; };
    return a;
}
static bool saw(const char* s) { return g_saw.find(s) != std::string::npos; }
static void houseTests() {
    const Style look{true, 1.f, false, true, 0.3f};
    // the table itself
    std::set<std::string> ids;
    for (const House& h : houses()) {
        expect(ids.insert(h.id).second && !h.tabs.empty() && iconOf(h.icon) != I_DOT, h.id);
        for (const Tab& t : h.tabs) {
            std::set<std::string> apps;
            int content = 0;
            for (const From& f : t.from) if (!f.link) ++content, expect(apps.insert(f.app).second, "an app stands once in a tab: the host keeps one table of it");
            expect(content > 0, "a tab has a page of its own");
        }
    }
    expect(houses().size() == 15, "fifteen apps");
    expect(ownsPath("bills bill:", "bill:4") == 5 && ownsPath("bills bill:", "bills") == 5 && !ownsPath("lic", "licence:car") && ownsPath("office* lost", "office:post") == 6 && !ownsPath("", "x"), "the words of a path");

    g_p = Phone(), g_p.style(look);
    g_sites = {"news", "calendar:", "ads:", "site:work|jobs", "site:match|league"};
    for (const char* key : {"better-life:phone.contacts", "better-life:phone.mail", "better-life:phone.web", "better-life:phone.docs", "better-life:economy.bank", "better-life:economy.invest", "better-life:market.conch", "other:thing"}) g_p.add(part(key, sameApp(key, "economy.bank") ? 3 : 0));
    App past = part("vinco:notes");
    past.inside = true, g_p.add(past);
    g_p.around({"Mon, 04/21/2025", "Clear", "Ocean Beach", Around::SUN, 18.8f});
    g_p.open(), draw();
    const auto tiles = g_p.tiles();
    expect(tiles.size() == 9 && tiles.back().app == "other:thing", "a house for what is there, and a tile for an app no house knows");
    expect(g_cuts == 0 && g_out == 0 && saw("Money") && saw("Ocean Beach") && saw("Mon, 04/21/2025") && saw("12:34") && !saw("Past notes"), "the home screen: clock, date, place, the houses");
    int badge = 0;
    for (const auto& t : tiles) if (t.name == "Money") badge = t.badge;
    expect(badge == 3, "the number of the bills is on Money");
    expect(g_p.openApp("better-life:economy.bank") && g_p.house() == "money" && g_p.tab() == "Account" && g_p.path().empty(), "the old way in opens the house at its tab");
    expect(g_p.tabs() == std::vector<std::string>{"Account", "Bills", "Credit and cover", "Invest"}, "no tab without its app");
    draw();
    expect(!g_out && saw("Account") && saw("Money"), "title and tabs are drawn");
    press(K_NEXT);
    expect(g_p.tab() == "Bills" && g_p.page().items[0].app == "better-life:economy.bank", "E: the next tab");
    press(K_PREV), press(K_PREV);
    expect(g_p.tab() == "Invest", "Q: back, and round");
    run(0.3f), draw();
    expect(g_p.page().items.size() == 2 && g_p.page().items[1].root, "a page and a pointer to another app");
    press(K_DOWN), press(K_ENTER);
    expect(g_p.app() == "better-life:market.conch" && g_p.path().empty() && g_p.house() == "money", "the pointer leads there, inside the house");
    g_pressed = 0, press(K_ENTER);
    expect(g_pressed == 1 && g_by == "better-life:market.conch", "a press goes to the app that is shown");
    press(K_BACK);
    expect(g_p.tab() == "Invest" && g_p.app() == "better-life:economy.invest", "Backspace: back to the tab");
    press(K_BACK);
    expect(g_p.app().empty() && g_p.isOpen(), "and home");
    g_p.openApp("better-life:economy.bank");
    expect(g_p.page().items.size() == 2 && g_p.page().items[1].open == "book", "no row to a page that has a tab above");
    press(K_DOWN), press(K_ENTER);
    expect(g_p.tab() == "Account" && g_p.path() == "book", "the others are there");
    g_p.openApp("better-life:economy.bank", "bill:7");
    expect(g_p.tab() == "Bills" && g_p.path() == "bill:7", "a page below a tab");
    press(K_BACK);
    expect(g_p.tab() == "Bills" && g_p.path().empty(), "goes back to it");
    g_p.openApp("better-life:economy.bank", "book");
    expect(g_p.tab() == "Account" && g_p.path() == "book", "what has no tab stands under the first");
    // the browser: what has a place elsewhere is not listed again, a site nobody claims is
    g_p.openHouse("web", "Sites"), draw();
    expect(g_p.page().items.size() == 1 && g_p.page().items[0].open == "site:match|league", "the browser lists what has no place of its own");
    expect(g_p.openApp("better-life:phone.web", "site:work|jobs") && g_p.house() == "work" && g_p.tabs().size() == 2, "a site with a house opens there");
    expect(g_p.openApp("better-life:phone.web", "site:match|league") && g_p.house() == "web" && g_p.path() == "site:match|league", "any other in the browser");
    g_p.openHouse("phone"), run(0.1f);
    expect(g_p.page().items.size() == 1, "Contacts without the rows that have a tab");
    // several apps on one page
    g_p.add(part("better-life:city-services.city")), g_p.add(part("better-life:first-week.steps"));
    expect(g_p.openHouse("today") && g_p.tab() == "Today", "Today");
    run(0.1f);
    int heads = 0;
    std::set<std::string> from;
    for (const Item& i : g_p.page().items) heads += i.kind == Item::SECTION, from.insert(i.app);
    expect(heads == 3 && from.count("better-life:city-services.city") && from.count("better-life:first-week.steps") && from.count("vinco:notes"), "three pages, each under its name, and the past notes");
    g_pressed = 0;
    for (int i = 0; i < 8 && g_by != "better-life:city-services.city"; ++i) press(K_ENTER), press(K_DOWN);
    expect(g_by == "better-life:city-services.city", "every row goes to its own app");
    // an app goes while it is open; a stand-in
    g_p.openHouse("money"), g_p.remove("better-life:economy.bank"), run(0.3f);
    expect(g_p.app().empty(), "the app that was open went: home");
    g_p.add(part("better-life:first-week.bank")), g_p.remove("better-life:economy.invest"), g_p.remove("better-life:market.conch");
    expect(g_p.openApp("better-life:first-week.bank") && g_p.house() == "money" && g_p.tabs().size() == 1, "not open yet: the house with one page and no tabs");
    // everything there, nothing there, three
    g_p = Phone(), g_p.style(look), g_p.open(), draw();
    expect(!g_p.tiles().size() && saw("No apps yet"), "nothing there: it says so");
    press(K_ENTER), press(K_DOWN), press(K_NEXT);
    expect(g_p.isOpen(), "and no key breaks it");
    for (const House& h : houses()) for (const Tab& t : h.tabs) for (const From& f : t.from) {
        g_p.add(part((std::string(f.app) == "vinco:notes" || std::string(f.app) == "my-plane:hangar" ? f.app : *new std::string("better-life:" + std::string(f.app))).c_str()));
        if ((std::string(f.app) == "phone.web" || std::string(f.app) == "phone.docs") && *f.path) g_sites.insert(std::string(f.path).substr(0, std::string(f.path).find('#')));
    }
    for (int i = 0; i < 4; ++i) g_p.add(part((*new std::string("mod" + std::to_string(i) + ":app")).c_str()));
    g_p.shut(), g_p.open();
    int all = 0;
    for (const auto& t : g_p.tiles()) all += t.house != nullptr;
    expect(all == 15, "with every part there are all fifteen");
    for (const House& h : houses()) {
        g_p.openHouse(h.id);
        expect(g_p.tabs().size() == h.tabs.size(), h.id);
    }
    for (const int lang : {0, 1, 2}) for (const float size : {0.9f, 1.f, 1.15f, 1.3f}) {
        vhlang::current() = lang;
        Style s = look;
        s.text = size, g_p.style(s);
        g_p.shut(), g_p.open(), g_cuts = 0;
        for (int i = 0; i < 25; ++i) { draw(); expect(!g_cuts && !g_out, "the home screen in every language and size, scrolled through"); press(K_RIGHT), press(i % 4 == 3 ? K_DOWN : K_LEFT); }
        for (const House& h : houses()) for (const Tab& t : h.tabs) {
            g_p.openHouse(h.id, t.name), run(0.1f), draw();
            expect(!g_out && saw(say(t.name).c_str()) && saw(say(h.name).c_str()), t.name);
        }
    }
    vhlang::current() = 0;
    App lengthy = part("mod1:app");
    lengthy.name = "Kellergeister";
    g_p.add(lengthy), g_p.shut(), g_p.open();
    for (int i = 0; i < 5 && !saw("Keller-"); ++i) draw(), press(K_DOWN);
    expect(saw("Keller-") && saw("geister"), "a long word on a tile is parted where one would");
    g_p.remove("mod1:app"), g_p.shut(), g_p.open();
    // the mouse: a tile, a tab
    g_p.style(look), g_p.openHouse("money"), run(0.4f), draw();
    std::set<std::string> hit;
    for (float x = kGlass.x + 4.f; x < kGlass.x + kGlass.w; x += 8.f) {
        run(0.3f), draw();
        Input in;
        in.mx = x, in.my = kGlass.y + 88.f + 20.f, in.click = true, g_p.tick(0.01f, in, kGlass), hit.insert(g_p.tab());
    }
    expect(hit.size() == 5, "the mouse reaches every tab, also those that begin outside");
    // the blocks
    static int chosen = 2;
    static bool lit = false;
    App b;
    b.key = "m:blocks", b.name = "Blocks";
    b.fill = [](const std::string&, Page& out) {
        out.title = "Blocks";
        Item top = row("Clear", 5), s = row("Pay by themselves", 1), c = row("Show", 2), l = row("Buy", 3), r = row("Sell", 4), n, tile = row("Open", -1), tile2 = tile;
        top.kind = Item::BUTTON, top.top = true, s.kind = Item::SWITCH, s.value = lit ? 1.f : 0.f;
        c.kind = Item::CHOICE, c.fields = {{"All", "8"}, {"Cars", ""}, {"Boats", "2"}}, c.chosen = chosen;
        l.kind = r.kind = Item::BUTTON, l.half = r.half = true, l.right = "$40", r.why = "Not yours";
        n.kind = Item::NOTICE, n.text = "Two bills are late", n.sub = "They grow every day", n.tone = vhnote::T_WARN;
        tile.right = "$264", tile2.text = "Wallet", tile2.right = "$310", tile.half = tile2.half = true;
        out.items = {top, s, c, l, r, n, tile, tile2};
        return true;
    };
    b.press = [](int act, int dir) { g_pressed = act, g_dir = dir; if (act == 1) lit = !lit; if (act == 2) chosen = dir; };
    for (const Style& st : {look, Style{true, 1.3f, false, true, 0.3f}, Style{true, 1.f}, Style{}}) {
        g_p = Phone(), g_p.style(st), g_p.add(b), chosen = 2, lit = false, g_p.open(), g_p.openApp("m:blocks"), run(0.3f), g_cuts = 0, draw();
        expect(!g_cuts && !g_out && saw("Clear") && saw("Boats") == st.tabs && saw("Two bills are late"), "every block in every look");
        press(K_DOWN), press(K_ENTER);
        expect(lit && g_pressed == 1, "a switch");
        press(K_DOWN), press(K_RIGHT);
        expect(chosen == 3 && g_dir == 3, "a choice gives its number");
        press(K_RIGHT);
        expect(chosen == 1, "and goes round");
        press(K_DOWN);
        const int buy = g_p.focus();
        press(K_ENTER);
        expect(g_pressed == 3, "the first of two buttons");
        press(st.tabs && st.text < 1.2f ? K_RIGHT : K_DOWN), g_pressed = 0, press(K_ENTER), draw();
        expect(g_p.focus() == buy + 1 && !g_pressed && saw("Not yours"), "the second says why not");
        press(K_UP);
        expect(g_p.focus() == (st.tabs && st.text < 1.2f ? 2 : buy), "up leaves the pair");
    }
    {   // on the page every chip takes the mouse
        g_p = Phone(), g_p.style(look), g_p.add(b), chosen = 1, g_p.open(), g_p.openApp("m:blocks");
        std::set<int> got;
        for (float y = kGlass.y + 90.f; y < kGlass.y + kGlass.h - 40.f; y += 6.f) for (const float x : {kGlass.x + 60.f, kGlass.x + 300.f}) {
            run(0.3f), draw();
            Input in;
            in.mx = x, in.my = y, in.click = true, g_pressed = 0, g_p.tick(0.01f, in, kGlass);
            if (g_pressed == 2) got.insert(g_dir);
        }
        expect(got == std::set<int>{1, 2, 3}, "the mouse takes any of a choice");
    }
    expect(shownYear(1970) == 2026 && shownYear(1972) == 2028 && shownYear(2025) == 2025 && shownYear(0) == 0, "the years of the game, which begin at 1970");
    expect(dateText(1, 21, 4, 2025, 0) == "Mon, 04/21/2025" && dateText(1, 21, 4, 2025, 1) == "Mon. 21.04.2025" && dateText(9, 1, 1, 2025, 0).empty() && dateText(1, 0, 1, 2025, 0).empty(), "a date, or nothing");
}
int main() {
    // The symbols of places are signs of a page as well; the phone's own come first, and what nobody knows is a dot.
    expect(iconOf("bank") == I_BANK && iconOf("shield") == I_SHIELD && iconOf("no such sign") == I_DOT, "the phone's own signs");
    {
        static int shapes;
        vhlaunchui::Canvas c{};
        c.rect = [](float, float, float, float, uint32_t) {};
        c.poly = [](const float* xy, int n, uint32_t) { for (int i = 0; i < n; ++i) if (xy[2 * i] > .3f && xy[2 * i] < .7f && xy[2 * i + 1] > .3f && xy[2 * i + 1] < .7f) ++shapes; else shapes -= 1000; };
        for (const char* name : {"scissors", "pump", "cup", "needle"}) {
            shapes = 0;
            Phone::sign(c, iconOf(name), kW / 2, kH / 2, 15.f, 0xFFFFFFFFu);
            expect(iconOf(name) >= kIcons && shapes > 0, name);
        }
    }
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
        if (path == "prices") {  // buttons with a price or a word under them
            Item b = row("Renew it", 9);
            out.items.clear();
            b.kind = Item::BUTTON, b.right = "$40", out.items.push_back(b);
            b.text = "Shared", b.sub = "Cheaper", b.right = "off", out.items.push_back(b);
            b.text = "Plain", b.sub = b.right = "", out.items.push_back(b);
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
    // a button also says its price or state and its explanation
    g_p.openApp("m:bank", "prices"), g_saw.clear(), draw();
    expect(g_saw.find("Renew it|$40|") != std::string::npos, "the price stands under the button's words");
    expect(g_saw.find("Shared|off. Cheaper|") != std::string::npos, "the state and the explanation too");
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
    // pictures of the libraries, and the place for a face
    {
        struct Asked { std::string what; float x, y, w, h, from, to; };
        static std::vector<Asked> seen_;
        static bool have = true;
        static int chosen = 0;
        App shop;
        shop.key = "m:shop", shop.name = "Shop", shop.icon = I_CAR;
        shop.fill = [](const std::string&, Page& out) {
            out.title = "Shop";
            for (int n = 0; n < 24; ++n) {
                Item i = row("A car", n, "");
                i.sub = "Good as new", i.right = "$9,000", i.picture = "car" + std::to_string(n);
                if (n == 1) i.kind = Item::STEP;
                if (n == 2) i.why = "Sold";
                if (n == 3) i.kind = Item::PHOTO;
                if (n == 4) i.kind = Item::CARD, i.act = -1, i.fields = {{"Price", "$1"}, {"Seller", "Kim"}, {"Since", "today"}, {"Miles", "3"}};
                if (n == 5) i.kind = Item::CARD, i.act = -1, i.face = true, i.fields = {{"Number", "L3"}, {"Since", "day 2"}, {"Allows", "Cars"}};
                if (n == 6) i.kind = Item::HEAD, i.act = -1;  // a kind without a place for one
                if (n == 7) i.picture.clear();
                out.items.push_back(i);
            }
            return true;
        };
        shop.press = [](int act, int) { chosen = act; };
        g_p.pictures([](const std::string& what, float x, float y, float w, float h, float from, float to) {
            seen_.push_back({what, x, y, w, h, from, to});
            seen(x, y), seen(x + w, y + h);
            return have;
        });
        g_p.shut(), g_p.add(shop), g_p.open(), g_p.openApp("m:shop"), run(0.5f);
        std::set<std::string> all;
        float least = 1.f;
        size_t most = 0;
        int out = 0, wrong = 0, cutsBefore = g_cuts;
        const auto look = [&] {
            seen_.clear(), draw();
            out += g_out, most = std::max(most, seen_.size());
            for (const Asked& a : seen_) {
                all.insert(a.what), least = std::min(least, a.to - a.from);
                // the shown part always belongs to a picture of 16 by 9: nothing is squeezed while it leaves the page
                const float wide = a.w * kW, tall = a.h * kH / std::max(0.001f, a.to - a.from);
                wrong += a.from < 0.f || a.to > 1.f || a.to <= a.from || std::fabs(wide / tall - 16.f / 9.f) > 0.02f;
            }
        };
        look();
        expect(seen_.size() == 5 && all.count("car4"), "the pictures in view are asked for, and no others");
        Input wheel;
        wheel.wheel = -1;
        for (int i = 0; i < 40; ++i) {
            g_p.tick(0.05f, wheel, kGlass);
            for (int part = 0; part < 3; ++part) look();
        }
        expect(all.size() == 24 - 3 && !all.count("car5") && !all.count("car6"), "each one once it is scrolled to; a card with a face and a headline have none");
        expect(out == 0 && wrong == 0 && least < 0.9f, "half out of view: only the visible part, inside the glass, never squeezed");
        expect(most <= 14, "so few at a time that twelve pages of the libraries are enough");
        expect(g_cuts == cutsBefore, "every text has its room beside a picture");
        have = false, g_p.openApp("m:shop"), run(0.5f), look();
        expect(out == 0 && !seen_.empty(), "without a picture the app's sign stands there");
        for (int i = 0; i < 3; ++i) press(K_DOWN);
        press(K_ENTER);
        expect(chosen == 3, "a large picture can be chosen");
        g_p.pictures(nullptr), draw();
        expect(g_out == 0, "nobody draws pictures: the sign as well");
        g_p.remove("m:shop");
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
        for (const bool slanted : {true, false}) for (const bool seen : {true, false}) {  // the larger one of 2026-12-26: 500 x 889 with its edge
            const Spot s = spotOf(seen, seen ? px : unknown, seen ? py : unknown, slanted, 1, true, true);
            const Box& glass = s.glass;
            expect(glass.w + 2 * kLargeEdge == 500.f && glass.h + 2 * kLargeEdge == 889.f && glass.x > kLargeEdge && glass.y > kLargeEdge && glass.x + glass.w + kLargeEdge < kW && glass.y + glass.h + kLargeEdge < kH, "the larger one: its size, on the screen");
            const float hand = s.hand.ok() ? s.hand.x + s.hand.w / 2 : 0.8625f * kW;
            expect(std::fabs(glass.x + glass.w / 2 - std::clamp(hand, 270.f, kW - 270.f)) < 1.f, "where the hand is");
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
    newTests();
    // ours straight from the pocket (2026-12-26): the game's phone comes 150 ms after its key, and goes with the way back
    {
        using F = Fetch;
        struct World { F f; uint64_t t = 1000, key = 0, gone = 0; bool out = false, open = false, may = true, comes = true, goes = true; int phone = 0, back = 0, up = 0, failed = 0, done = 0, naked = 0; } w;
        const auto run = [](World& v, int ms) {
            for (const uint64_t end = v.t + static_cast<uint64_t>(ms); v.t < end; v.t += 16) {
                if (v.key && v.t - v.key > 150) v.key = 0, v.out = v.comes;
                if (v.gone && v.t - v.gone > 150) v.gone = 0, v.out = !v.goes;
                switch (v.f.tick(v.t, v.out, v.open, v.may)) {
                    case F::PHONE_DOWN: ++v.phone, v.key = v.t; break;
                    case F::BACK_DOWN: ++v.back, v.gone = v.t; break;
                    case F::KEY_UP: ++v.up; break;
                    case F::OPEN: v.open = true; break;
                    case F::FAILED: ++v.failed; break;
                    case F::DONE: ++v.done; break;
                    default: break;
                }
                v.naked += v.out && !v.f.hides();  // the game's phone could be seen
            }
        };
        run(w, 2000);
        expect(!w.phone && !w.f.hides(), "nothing is pressed by itself");
        w.f.ask(w.t), run(w, 500);
        expect(w.open && w.phone == 1 && w.up == 1 && !w.naked, "from the pocket: ours opens, the game's was never in sight");
        run(w, 5000);
        expect(w.open && w.phone == 1 && !w.back, "and stays");
        w.open = false, run(w, 600);
        expect(!w.out && w.back == 1 && w.done == 1 && w.up == 2 && !w.naked && !w.f.hides(), "shut: back into the pocket, unseen");
        World quick; quick.f.ask(quick.t), run(quick, 500), quick.open = false, run(quick, 48);
        expect(quick.back == 1, "shut: the game's is sent back at once, not a moment later");
        World again; again.f.ask(again.t), run(again, 500), again.open = false, run(again, 90), again.f.ask(again.t), run(again, 200);
        expect(again.phone == 1 && !again.naked && again.up == 1 + again.back, "asked again on the way back: no key is left held");
        World never; never.comes = false, never.f.ask(never.t), run(never, 4000);
        expect(never.failed == 1 && never.phone == 2 && never.up == 2 && !never.f.hides(), "the game does not let it out: two tries, then it is said");
        World stuck; stuck.goes = false, stuck.f.ask(stuck.t), run(stuck, 500), stuck.open = false, run(stuck, 8000);
        expect(stuck.back == 4 && stuck.failed == 1 && !stuck.f.hides() && stuck.up == 5, "it does not go back: four tries, then it is seen again");
        World menu; menu.f.ask(menu.t), run(menu, 500), menu.open = false, menu.may = false, run(menu, 3000);
        expect(!menu.back && menu.f.hides(), "the menu is open: no key into it, and still out of sight");
        menu.may = true, run(menu, 600);
        expect(menu.back == 1 && menu.done == 1 && !menu.naked, "then back into the pocket");
        World sleep; sleep.out = sleep.open = true, sleep.f.ask(sleep.t), run(sleep, 100);
        expect(sleep.f.at == F::OURS && !sleep.phone, "asked while it is out: ours, and nothing pressed");
        sleep.out = false, sleep.f.ask(sleep.t), run(sleep, 500);
        expect(sleep.open && sleep.out && sleep.phone == 1 && !sleep.failed && !sleep.naked, "the game's phone fell asleep: taken out again behind ours");
        World call; call.f.ask(call.t), run(call, 1500);
        expect(!call.f.settles(call.t), "a change later on is a call");
        call.f.let(), call.open = false, run(call, 2000);
        expect(!call.back && call.naked > 0, "a call: the game's phone is the game's, nothing is pressed");
    }
    {  // the game takes its word back while the phone stays on the screen (2026-12-27)
        StillOut o;
        expect(!o.of(false, false, true) && !o.asks(true, true), "in the pocket, whatever is drawn; and no question while the game says it is out");
        expect(o.of(true, true, true) && !o.held && o.of(false, true, true) && o.held, "just come, taken back, still drawn: it is out");
        expect(o.of(false, false, true) && o.held, "and later too");
        expect(o.of(true, false, true) && !o.held && !o.of(false, false, true), "the game says it again: from then on its word counts");
        expect(o.of(false, true, true) && !o.of(false, false, false) && !o.held, "drawn no more: away");
        expect(!o.of(false, true, false), "just come and put away for real");
    }
    houseTests();
    std::printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
