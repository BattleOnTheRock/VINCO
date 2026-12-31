// The screens of the mods (menu/screens_core.h, screens_look.h) without the game: when one may open, when it has to go, keys, mouse,
// groups, pages, the basket, a mod that dies in the middle; then all five looks in every colour of the menu, language and size: nothing
// outside of its place, nothing on top of each other, no text cut, every text readable.
// Usage: screenstest <source folder>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/screens_small.h"
#include "../menu/screens_sample.h"
#include "../menu/theme.h"

#include <cstdio>
#include <set>

using namespace vhscreen;
namespace sample = vhscreen::sample;
static int g_bad = 0, g_all = 0;
static const char* g_part = "";  // in front of what went wrong
static void expect(bool ok, const std::string& what) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL  %s%s\n", g_part, what.c_str());
}

// ---- a stage with one mod's screens
static Signs g_now;
static std::map<std::string, int> g_parts;  // the game's screens: 1 open, 0 not, -1 cannot tell
static Screens g_s;
static int g_window = W_FULL;  // what the player chose
static float g_letters = 1.f;
static int g_presses = 0, g_closing = 0;  // how often the game's key was wished for
static void tick(float dt = 0.05f, const Input& in = {}) {
    g_now.now += static_cast<uint64_t>(dt * 1000.f + 0.5f);
    if (g_s.tick(dt, g_now, in)) ++g_closing;
}
static void run(float t) { for (; t > 0.f; t -= 0.05f) tick(); }
static void press(int k) {
    run(0.3f);
    Input in;
    in.keys = {k};
    tick(0.01f, in);
}
static void mouse(float x, float y, bool click = true) {
    run(0.3f);
    Input in;
    in.mx = x, in.my = y;
    tick(0.01f, in);
    in.click = click;
    tick(0.01f, in);
}
static const Spot* spot(int what, int index) {
    for (const Spot& s : g_s.plan().spots) if (s.what == what && s.index == index) return &s;
    return nullptr;
}
static void clickOn(int what, int index) {
    for (const Spot& s : g_s.spots()) if (s.what == what && s.index == index) return mouse(s.at.x + s.at.w / 2, s.at.y + s.at.h / 2);
    expect(false, "there is something to click on: " + std::to_string(what) + "/" + std::to_string(index));
}
static std::vector<int> g_closed;
static std::string g_why;
static bool open(const std::string& key, const std::string& path = "") {
    g_why.clear();
    const bool taken = g_s.open(key, path, g_now, &g_why);
    tick();
    return taken && g_s.phase() == Screens::UP && g_s.key() == key;
}
static Def simple(const std::string& key, int look, const std::string& over = "") {
    Def d;
    d.key = key, d.name = "Test", d.look = look, d.over = over;
    d.fill = [](const std::string& path, Page& p) {
        p.title = path.empty() ? "First" : path;
        Item a;
        a.text = "Go on", a.open = "second", p.items.push_back(a);
        a = {}, a.text = "Do it", a.act = 2, p.items.push_back(a);
        a = {}, a.text = "Not now", a.act = 3, a.why = "It is closed", p.items.push_back(a);
        a = {}, a.text = "Away with it", a.act = 4, a.confirm = "Really?", a.danger = true, p.items.push_back(a);
        return true;
    };
    d.press = [](int, int, int) { return ++g_presses, std::string(); };
    d.closed = [](int why) { g_closed.push_back(why); };
    return d;
}
static void fresh() {
    g_s.shutNow(CLOSED);
    g_s = Screens{};
    g_now = Signs{};
    g_now.window = g_window, g_now.size = g_letters;
    g_now.now = 100000, g_now.shown = [](const std::string& part) { const auto it = g_parts.find(part); return it == g_parts.end() ? 0 : it->second; };
    g_parts.clear(), g_closed.clear(), g_presses = g_closing = 0;
    sample::g_state = {};
}

static void whenItMayOpen() {
    fresh();
    g_s.add(simple("m:own", MACHINE)), g_s.add(simple("m:shop", SHELF, "shop_menu")), g_s.add(simple("m:atm", MACHINE, "atm")), g_s.add(simple("n:own", COUNTER));
    expect(kindOf("") == PLACES && kindOf("shop_menu") == SHOPS && kindOf("atm") == MACHINES && kindOf("0x04802F75") == SHOPS, "each kind of place has its switch");
    expect(!open("m:nothing") && !g_why.empty(), "an unknown screen does not open, and says why");
    expect(!open("m:shop") && g_why == "the game's own screen is not open", "one over the game's needs the game's");
    g_parts["shop_menu"] = -1;
    expect(!open("m:shop"), "cannot tell is no yes");
    g_parts["shop_menu"] = 1;
    const struct { const char* what; std::function<void()> on, off; } reasons[] = {
        {"the emergency file", [] { g_now.emergency = true; }, [] { g_now.emergency = false; }},
        {"the switch for all", [] { g_now.all = false; }, [] { g_now.all = true; }},
        {"the switch for shops", [] { g_now.on[SHOPS] = false; }, [] { g_now.on[SHOPS] = true; }},
        {"our menu", [] { g_now.menu = true; }, [] { g_now.menu = false; }},
        {"a mission", [] { g_now.mission = true; }, [] { g_now.mission = false; }},
        {"a question of the game", [] { g_now.question = true; }, [] { g_now.question = false; }},
        {"a scene", [] { g_now.scene = "a scene"; }, [] { g_now.scene = nullptr; }},
        {"danger", [] { g_now.danger = "you are wanted"; }, [] { g_now.danger = nullptr; }}};
    for (const auto& r : reasons) {
        r.on();
        expect(!open("m:shop") && !g_why.empty(), std::string("it does not open with ") + r.what);
        expect(!g_s.up() && !g_s.blocks(), std::string("and nothing is blocked with ") + r.what);
        r.off();
    }
    expect(open("m:shop"), "now it opens over the game's shop");
    expect(g_s.blocks(), "and the game gets no key");
    g_now.on[MACHINES] = false, g_now.on[PLACES] = false;
    run(0.2f);
    expect(g_s.up(), "the switches of the other kinds do not touch it");
    expect(!open("n:own") && g_s.key() == "m:shop", "another mod's screen does not push it away");
    g_now.on[PLACES] = true;
    expect(open("m:own") && g_closed == std::vector<int>{CLOSED}, "a mod may go on from one of its screens to another");
}

static void whenItGoes() {
    const struct { const char* what; std::function<void()> on; int why; } ends[] = {
        {"the emergency file", [] { g_now.emergency = true; }, OFF}, {"the switch for all", [] { g_now.all = false; }, OFF}, {"its own switch", [] { g_now.on[SHOPS] = false; }, OFF},
        {"our menu", [] { g_now.menu = true; }, CLOSED}, {"a mission", [] { g_now.mission = true; }, MISSION}, {"danger", [] { g_now.danger = "you are hurt"; }, DANGER},
        {"a question of the game", [] { g_now.question = true; }, SCENE}, {"a scene", [] { g_now.scene = "a scene"; }, SCENE}};
    for (const auto& e : ends) {
        fresh();
        g_s.add(simple("m:shop", SHELF, "shop_menu")), g_parts["shop_menu"] = 1;
        expect(open("m:shop"), "it is open");
        e.on();
        tick();
        expect(!g_s.up() && !g_s.blocks(), std::string("gone within one frame: ") + e.what);
        expect(g_closed == std::vector<int>{e.why}, std::string("the mod hears the reason once: ") + e.what);
        run(3.f);
        expect(g_closing == 0, std::string("the game's own is left alone: ") + e.what);
    }
    fresh();
    g_s.add(simple("m:shop", SHELF, "shop_menu")), g_parts["shop_menu"] = 1, open("m:shop");
    g_parts["shop_menu"] = 0, tick(), g_parts["shop_menu"] = 1, run(1.f);
    expect(g_s.up(), "the game's blinks for one frame: ours stays");
    g_parts["shop_menu"] = 0, run(0.4f);
    expect(!g_s.up() && g_closed == std::vector<int>{GONE}, "the game's is gone, and ours with it");
    fresh();
    g_s.add(simple("m:shop", SHELF, "shop_menu")), g_parts["shop_menu"] = 1, open("m:shop");
    g_parts["shop_menu"] = -1, run(1.f);
    expect(g_s.up(), "it cannot be read for a second: ours stays");
    run(1.f);
    expect(!g_s.up(), "but not for ever");
}

static void leaving() {
    fresh();
    g_s.add(simple("m:own", MACHINE)), g_s.add(simple("m:shop", SHELF, "shop_menu"));
    open("m:own"), press(K_BACK);
    tick();
    expect(!g_s.up() && g_closed == std::vector<int>{CLOSED} && g_closing == 0, "leaving a place of its own: no key for the game");
    g_parts["shop_menu"] = 1, open("m:shop");
    g_now.held = true;
    press(K_BACK), tick();
    expect(g_s.phase() == Screens::LETS_GO && g_s.blocks(), "the key is still down: the game does not see it");
    run(0.3f);
    expect(g_closing == 0, "and is told nothing yet");
    g_now.held = false, tick();
    expect(g_closing == 1 && !g_s.blocks() && g_s.up(), "it is up: the game's own is told to go, with the keys free for it, and ours still covers it");
    g_why.clear();
    expect(!g_s.open("m:own", "", g_now, &g_why) && !g_why.empty(), "nothing else opens meanwhile");
    run(0.4f);
    g_parts["shop_menu"] = 0, tick();
    expect(!g_s.up() && g_closing == 1, "it went: once is enough");
    expect(g_s.left().tried && g_s.left().gone && g_s.left().ms >= 300 && g_s.left().over == "shop_menu", "how long the game took is kept");
    expect(g_closed == std::vector<int>({CLOSED, CLOSED}), "the mod hears it when everything is over");
    g_parts["shop_menu"] = 1, open("m:shop"), g_now.held = true, press(K_BACK), run(1.f);
    expect(g_closing == 2, "a key that hangs holds it up for 0.7 s only");
    g_now.held = false, run(3.f);
    expect(!g_s.up() && g_s.left().tried && !g_s.left().gone, "the game's own does not go: ours goes all the same, and it is known");
    open("m:shop"), g_s.close("m:shop"), run(0.2f);
    expect(g_closing == 3, "closed by the mod: the game's own goes too");
    run(3.f), g_closed.clear(), open("m:shop"), g_s.close("m:shop");
    expect(g_s.open("m:shop", "next", g_now, &g_why), "closed and opened again by the mod in the same moment: it may");
    run(0.5f);
    expect(g_s.phase() == Screens::UP && g_s.path() == "next" && g_closing == 3 && g_closed.empty(), "it stays, on the new page: nobody is told, the game's own stays, too");
    // on 2026-12-25 the casino kept your chips: opened and closed within one tick, and its mod never heard of the end
    fresh();
    g_s.add(simple("m:own", COUNTER)), g_s.add(simple("m:two", COUNTER));
    expect(g_s.open("m:own", "", g_now, &g_why) && g_closed.empty(), "it may open");
    g_s.close("m:own");
    expect(g_closed.empty(), "never told inside of the mod's own function");
    run(0.1f);
    expect(!g_s.up() && g_closed == std::vector<int>{CLOSED}, "opened and closed before anybody saw it: its end is told once");
    g_closed.clear(), g_s.open("m:own", "", g_now, &g_why), g_s.close("m:own"), g_s.open("m:own", "next", g_now, &g_why), run(0.1f);
    expect(g_s.up() && g_s.path() == "next" && g_closed.empty(), "opened again at once: it is there, and no end is told");
    fresh();
    g_s.add(simple("m:own", COUNTER)), g_s.add(simple("m:two", COUNTER));
    g_s.open("m:own", "", g_now, &g_why), g_s.open("m:two", "", g_now, &g_why), run(0.1f);
    expect(g_s.up() && g_s.key() == "m:two" && g_closed == std::vector<int>{CLOSED}, "another one comes instead: the first one's end is told");
    fresh();
    g_s.add(simple("m:own", COUNTER)), g_s.open("m:own", "", g_now, &g_why), g_s.close("m:own"), g_s.drop("m:own"), run(0.1f);
    expect(!g_s.up() && g_closed.empty(), "dropped: nobody is told");
}

static void aModThatDies() {
    fresh();
    static bool dies = false;
    dies = false;
    Def d = simple("m:own", COUNTER);
    d.fill = [](const std::string&, Page& p) {
        if (dies) return g_s.remove("m:own"), false;  // as the host does it when a function of the mod fails
        Item a;
        a.text = "Press me", a.act = 1, p.items.push_back(a);
        return true;
    };
    d.press = [](int, int, int) { return g_s.remove("m:own"), std::string("too late"); };
    g_s.add(d);
    expect(open("m:own"), "open");
    dies = true;
    run(1.5f);
    expect(!g_s.up() && !g_s.blocks() && g_s.count() == 0, "its page fails: the screen is gone and the game has its keys");
    expect(g_closed.empty(), "nothing of a dead mod is called");
    dies = false, g_s.add(d), open("m:own"), press(K_ENTER);
    expect(!g_s.up() && !g_s.blocks(), "it fails while something is pressed: the same");
    g_s.add(simple("m:shop", SHELF, "shop_menu")), g_parts["shop_menu"] = 1, open("m:shop"), g_s.close("m:shop"), tick(), g_s.remove("m:shop"), tick();
    expect(!g_s.up() && !g_s.blocks(), "it fails while it closes: the same");
    g_s.add(simple("m:own", COUNTER)), g_s.add(simple("n:own", COUNTER)), open("m:own"), g_s.remove("n:own"), tick();
    expect(g_s.up(), "another mod's end does not touch it");
}

static void pagesAndQuestions() {
    fresh();
    g_s.add(simple("m:own", COUNTER));
    open("m:own");
    Input in;
    in.keys = {K_ENTER};
    tick(0.01f, in);
    expect(g_s.path().empty(), "nothing counts in the first quarter of a second");
    press(K_ENTER);
    expect(g_s.path() == "second" && g_s.depth() == 2, "Enter turns to the page");
    press(K_BACK);
    expect(g_s.path().empty() && g_s.up(), "back is one step");
    press(K_DOWN), press(K_ENTER);
    expect(g_presses == 1, "a thing that does something is done once");
    press(K_DOWN), press(K_ENTER);
    expect(g_presses == 1 && g_s.said() == "It is closed", "a thing that is off says why");
    press(K_DOWN), press(K_ENTER);
    expect(g_s.asks() == "Really?" && !g_s.asksYes(), "a dangerous one asks, and Cancel is marked");
    press(K_ENTER);
    expect(g_s.asks().empty() && g_presses == 1, "Cancel does nothing");
    press(K_ENTER), press(K_RIGHT), press(K_ENTER);
    expect(g_presses == 2, "the yes does it");
    press(K_ENTER), press(K_BACK);
    expect(g_s.asks().empty() && g_s.up() && g_presses == 2, "Esc is never a yes and does not leave the page");
    press(K_0 + 1);
    expect(g_s.path() == "second", "a digit chooses");
    expect(g_s.open("m:own", "", g_now, &g_why), "the mod turns the page of an open screen"), run(0.1f);
    expect(g_s.path().empty() && g_s.depth() == 1, "to its first one");
    press(K_LAST), press(K_FIRST);
    expect(g_s.focus() && g_s.focus()->index == 0, "End and Pos1");
    in.keys.clear(), in.back = true, run(0.3f), tick(0.01f, in), tick();
    expect(!g_s.up(), "the right button leaves");
}

static void shelf() {
    fresh();
    g_s.add(sample::def(SHELF)), open("vinco-sample:shelf");
    expect(g_s.group() == 0 && g_s.page().groups.size() == 4, "the first group is chosen");
    const Plan& p = g_s.plan();
    expect(p.flow[0].rows.size() >= 3 && p.flow[0].rows[0].items.size() >= 3, "cards stand side by side");
    expect(g_s.focus() && g_s.focus()->what == S_ITEM && g_s.focus()->index == 0, "the focus begins on the first card");
    press(K_RIGHT);
    expect(g_s.focus()->index == 1, "right");
    press(K_ENTER), press(K_PLUS), press(K_PLUS), press(K_MINUS);
    expect(sample::g_state.basket["Coconut water and a very long name"] == 2, "Enter and plus put it in the basket, minus takes one out");
    press(K_0 + 7);
    expect(sample::g_state.basket["Coconut water and a very long name"] == 7, "a digit is the number");
    tick(0.01f, Input{{K_0 + 1}}), tick(0.01f, Input{{K_0 + 5}});
    expect(sample::g_state.basket["Coconut water and a very long name"] == 15, "two digits quickly are one number");
    press(K_0), press(K_MINUS);
    expect(sample::g_state.basket["Coconut water and a very long name"] == 0, "never below nothing");
    press(K_DOWN);
    const int below = g_s.focus()->index;
    expect(below > 1 && g_s.focus()->shown, "down goes to the row below");
    press(K_UP);
    expect(g_s.focus()->index == 1, "and up comes back");
    for (int i = 0; i < 8; ++i) press(K_DOWN);
    expect(g_s.focus()->shown && g_s.plan().flow[0].first > 0, "the focus stays in view while the goods scroll");
    for (int i = 0; i < 6; ++i) press(K_LEFT);
    expect(g_s.focus()->what == S_GROUP, "left of the goods are the groups");
    press(K_GROUP_AFTER);
    expect(g_s.group() == 1, "the next group");
    expect(g_s.plan().flow[0].rows.size() == 1, "with its own goods only");
    press(K_RIGHT), press(K_ENTER);
    expect(sample::g_state.basket["Coffee"] == 1, "coffee");
    press(K_NEXT);
    expect(g_s.focus()->what == S_PAY, "Tab goes on to the button that pays");
    press(K_ENTER);
    expect(sample::g_state.paidTimes == 1 && g_s.receipt(), "paid, and there is a receipt");
    press(K_ENTER);
    expect(!g_s.receipt() && !sample::g_state.paid && g_s.up(), "Enter puts it away and the mod hears it");
    press(K_NEXT);
    for (int i = 0; i < 4 && g_s.focus()->what != S_PAY; ++i) press(K_NEXT);
    press(K_ENTER);
    expect(sample::g_state.paidTimes == 1 && g_s.said() == "Your basket is empty", "an empty basket cannot be paid, and it says so");
    clickOn(S_GROUP, 0);
    clickOn(S_PLUS, 0);
    expect(sample::g_state.basket["Breakfast burrito"] == 1, "the mouse: plus");
    clickOn(S_MINUS, 0);
    expect(sample::g_state.basket["Breakfast burrito"] == 0, "the mouse: minus");
    clickOn(S_ITEM, 1);
    expect(sample::g_state.basket["Coconut water and a very long name"] == 1, "a click on the card is one more");
    clickOn(S_ITEM, 5);
    expect(g_s.said() == "Sold out until tomorrow" && !sample::g_state.basket.count("Swordfish"), "what is sold out cannot be taken");
    run(0.3f);
    Input in;
    in.mx = g_s.plan().flow[0].at.x + 40.f, in.my = 500.f, in.wheel = -1;
    const int first = g_s.plan().flow[0].first;
    tick(0.01f, in);
    expect(g_s.plan().flow[0].first == first + 1, "the wheel moves the goods by one row");
    press(K_PAGE_DOWN), press(K_PAGE_DOWN), press(K_PAGE_DOWN);
    expect(g_s.plan().flow[0].last + 1 == static_cast<int>(g_s.plan().flow[0].rows.size()) && g_s.focus()->shown, "page down ends at the end");
    clickOn(S_GROUP, 3);
    expect(g_s.path() == "more" && g_s.depth() == 1, "a group can lead to a page of its own, no step deeper");
    press(K_BACK), tick();
    expect(!g_s.up(), "and Esc leaves from there");
}

static void groupsThatArePages() {  // as "Shops and counters" does it: a first page in front of the groups, each group a page
    fresh();
    Def d = simple("m:shop", SHELF, "shop_menu");
    d.fill = [](const std::string& path, Page& p) {
        p.title = "Shop";
        for (const char* g : {"g1", "g2", "g3"}) p.groups.push_back({g, g, "", g, path == g, -1});
        Item a;
        a.text = path.empty() ? "Special" : path + " thing", a.price = "$3", a.count = 0, a.counts = true, p.items.push_back(a);
        return true;
    };
    g_s.add(d), g_parts["shop_menu"] = 1, open("m:shop");
    expect(g_s.group() == -1, "the first page is in front of the groups");
    press(K_GROUP_AFTER);
    expect(g_s.path() == "g1" && g_s.group() == 0 && g_s.depth() == 2, "E goes to the first one, a step");
    press(K_GROUP_AFTER);
    expect(g_s.path() == "g2" && g_s.depth() == 2, "and on to its neighbour, no step deeper");
    press(K_BACK);
    expect(g_s.path().empty() && g_s.up(), "Esc is the first page again");
    clickOn(S_GROUP, 2);
    expect(g_s.path() == "g3" && g_s.group() == 2, "a click on a group");
    press(K_BACK), press(K_BACK), tick();
    expect(g_s.phase() == Screens::LETS_GO || g_s.phase() == Screens::WAITS, "and Esc leaves from the first page");
    fresh();
    g_s.add(simple("m:shop", SHELF, "shop_menu"));
    expect(g_s.open("m:shop", "", g_now, nullptr, true), "a test shows it without the game's own under it"), run(3.f);
    expect(g_s.up(), "and it stays");
    press(K_BACK), tick();
    expect(!g_s.up() && g_closing == 0, "leaving it presses no key");
}

static void barePages() {  // as the gun shop and the cash machine of "Shops and counters" give them
    fresh();
    Def d = simple("m:case", CASE);
    static bool bars = false;
    bars = false;
    d.fill = [](const std::string&, Page& p) {
        for (int n = 0; n < 3; ++n) {
            Item a;
            a.text = "Thing " + std::to_string(n), a.price = "$5", a.act = n + 1;
            if (bars && n == 1) a.bars = {{"Reach", 0.5f}};
            p.items.push_back(a);
        }
        return true;
    };
    g_s.add(d), open("m:case");
    const float whole = g_s.plan().stage.x + g_s.plan().stage.w;
    expect(whole > kW - kEdge - 1.f && whole < kW - kEdge + 1.f && g_s.plan().bars.w == 0.f, "nothing beside it: the large thing has the room");
    clickOn(S_TAKE, 0);
    expect(g_presses == 1, "the button under it takes it with one click");
    press(K_DOWN), press(K_DOWN), press(K_LEFT), press(K_DOWN), press(K_RIGHT), press(K_ENTER);
    expect(g_presses == 2, "and with the keys");
    bars = true, g_s.refresh("m:case"), run(0.2f);
    const float narrow = g_s.plan().stage.w;
    expect(g_s.plan().stage.x + narrow < kW * 0.7f, "one of the things has bars: they have their place");
    press(K_LEFT), press(K_FIRST);
    expect(g_s.plan().stage.w == narrow, "and nothing jumps from one thing to the next");
    d = simple("m:machine", MACHINE);
    d.fill = [](const std::string&, Page& p) {
        const auto add = [&](int kind, const char* text, int act) { Item a; a.kind = kind, a.text = text, a.act = act, p.items.push_back(a); };
        add(Item::SECTION, "Account", -1), add(Item::TEXT, "All is well", -1), add(Item::SECTION, "Transfers", -1), add(Item::ROW, "Take out", 1), add(Item::SECTION, "The end", -1);
        return true;
    };
    g_s.add(d), open("m:machine");
    expect(spot(S_ITEM, 0)->area == A_FIRST && spot(S_ITEM, 2)->area == A_SECOND && spot(S_ITEM, 4)->area == A_SECOND, "a heading stands where the things under it stand");
}

static void theOtherLooks() {
    fresh();
    for (int look = 0; look < kLooks; ++look) g_s.add(sample::def(look));
    open("vinco-sample:case");
    expect(g_s.big() == 0, "a case shows its first thing");
    press(K_DOWN);
    expect(g_s.big() == 1, "the next one");
    press(K_RIGHT);
    expect(g_s.focus()->what == S_TAKE && g_s.big() == 1, "to the button under it: it stays the thing it is about");
    press(K_RIGHT);
    expect(g_s.focus()->area == A_SECOND && g_s.big() == 1, "on to the buttons at the right");
    press(K_LEFT), press(K_LEFT);
    expect(g_s.focus()->what == S_ITEM && g_s.focus()->index == 1 && g_s.big() == 1, "and back to the same thing in the list");
    mouse(spot(S_ITEM, 0)->at.x + 30.f, spot(S_ITEM, 0)->at.y + 30.f, false);
    expect(g_s.big() == 1, "the pointer passing over the list changes nothing");
    clickOn(S_ITEM, 0);
    expect(g_s.big() == 0 && g_s.asks().empty(), "a click shows it");
    clickOn(S_ITEM, 0);
    expect(!g_s.asks().empty(), "the next click takes it, with a question");
    press(K_ENTER);
    expect(sample::g_state.paidTimes == 1 && g_s.receipt(), "bought");
    press(K_ENTER), press(K_0 + 3), press(K_ENTER);
    expect(g_s.big() == 2 && g_s.said().find("licence") != std::string::npos, "a digit shows one, and what is locked says why");
    expect(!spot(S_TAKE, 0), "what is locked has no button to take it");
    press(K_GROUP_AFTER);
    expect(g_s.big() == 3, "another group shows its own first thing");
    expect(open("vinco-sample:machine"), "machine");
    press(K_0 + 5);
    press(K_RIGHT), press(K_RIGHT), press(K_LEFT);
    expect(sample::g_state.amount == 150, "a digit goes to the amount, left and right change it");
    press(K_0 + 1);
    expect(!g_s.said().empty(), "a digit presses its key");
    expect(open("vinco-sample:counter"), "counter");
    expect(g_s.plan().person.w > 0.f && !g_s.plan().flow[1].rows.empty(), "a person, and their papers");
    press(K_0 + 5);
    expect(!g_s.asks().empty() && !g_s.asksYes(), "closing the account asks");
    press(K_BACK);
    expect(open("vinco-sample:mirror"), "mirror");
    expect(g_s.plan().panel.x > kW * 0.6f, "a mirror leaves the figure in view");
    for (const Spot& s : g_s.plan().spots) if (s.shown) expect(s.at.x >= g_s.plan().panel.x, "everything of a mirror stands at its side");
}

// ---- how it looks -------------------------------------------------------------------------------------------------------------
static int g_out = 0, g_cuts = 0, g_small = 0, g_texts = 0;
static float g_least = 1.f, g_heightPx = 1080.f;
static bool g_mirror = false;
static std::set<std::string> g_words;
static void seen(float x, float y) { if (!g_mirror && (x < -0.0005f || x > 1.0005f || y < -0.0005f || y > 1.0005f)) ++g_out; }
static void dRect(float x, float y, float w, float h, uint32_t) { seen(x, y), seen(x + w, y + h); }
static void dPoly(const float* p, int n, uint32_t) { for (int i = 0; i < n; ++i) seen(p[2 * i], p[2 * i + 1]); }
static float g_wide = 16.f / 9.f;
static void dText(const char* s, float x, float y, float size, uint32_t, int align) {
    const float w = vhlaunchui::textWidth(s, size) * (16.f / 9.f) / g_wide;
    x -= align == 1 ? w / 2 : align == 2 ? w : 0.f;
    if (x < -0.001f || x + w > 1.001f || y < -0.001f || y + size > 1.02f) ++g_out;
    if (size * g_heightPx < 10.5f) ++g_small;
    ++g_texts, g_words.insert(s);
}
static bool overlaps(const Box& a, const Box& b) { return a.w > 0 && b.w > 0 && a.x + 0.5f < b.x + b.w && b.x + 0.5f < a.x + a.w && a.y + 0.5f < b.y + b.h && b.y + 0.5f < a.y + a.h; }

static void places(const std::string& where) {  // nothing on top of each other, everything inside
    const Plan& p = g_s.plan();
    const std::pair<const char*, Box> parts[] = {{"groups", p.groups}, {"stage", p.stage}, {"bars", p.bars}, {"person", p.person}, {"basket", p.basket}, {"words", p.says}, {"first", p.flow[0].rows.empty() ? Box{} : p.flow[0].at}, {"second", p.flow[1].rows.empty() ? Box{} : p.flow[1].at}};
    const bool machine = g_s.current()->look == MACHINE;
    for (const auto& a : parts) {
        if (a.second.w <= 0.f) continue;
        expect(a.second.x >= p.panel.x && a.second.x + a.second.w <= p.panel.x + p.panel.w && a.second.y >= kHead && a.second.y + a.second.h <= kFoot + 0.5f, where + ": inside of the page: " + a.first);
        for (const auto& b : parts)
            if (a.first < b.first && !((machine || (p.strip.w > 0.f && !g_s.page().scene.there)) && (!strcmp(a.first, "stage") || !strcmp(b.first, "stage")))) expect(!overlaps(a.second, b.second), where + ": " + a.first + " lies on " + b.first);
    }
    for (const Spot& s : p.spots) {
        if (!s.shown || (s.what != S_ITEM && s.what != S_GROUP && s.what != S_PAY && s.what != S_TAKE)) continue;
        if (s.what == S_ITEM && !p.strip.w) {  // in a hall they stand on the stage, in its bar and in its strip
            const Flow& f = p.flow[s.area == A_SECOND];
            const bool one = f.first == f.last;  // a text that is longer than the page: nothing to be done about it
            expect(one || s.at.y + s.at.h <= f.at.y + f.at.h + 13.f, where + ": an item reaches out of its list");
        }
        for (const Spot& o : p.spots) if (&o != &s && o.shown && (o.what == S_ITEM || o.what == S_GROUP || o.what == S_PAY || o.what == S_TAKE)) expect(!overlaps(s.at, o.at), where + ": two things to choose on top of each other");
    }
}
static void looks(const char* source) {
    vhlang::load(source);
    const struct { const char* name; float wide, tall; } sizes[] = {{"1080p", 16.f / 9.f, 1080.f}, {"1440p", 16.f / 9.f, 1440.f}, {"4K", 16.f / 9.f, 2160.f}, {"21:9", 3440.f / 1440.f, 1440.f}, {"32:9", 32.f / 9.f, 1440.f}, {"16:10", 1.6f, 1200.f}};
    static const char* const states[] = {"open", "basket", "scrolled", "ask", "receipt", "deeper"};
    for (int lang = 0; lang < 3; ++lang)
        for (int look = 0; look < kLooks; ++look)
            for (int state = 0; state < 6; ++state) {
                vhlang::current() = lang;
                fresh();
                g_s.add(sample::def(look));
                if (state) sample::g_state.basket = {{"Breakfast burrito", 2}, {"Coffee", 1}, {"Coconut water and a very long name", 12}, {"Pasta", 1}, {"Rice and beans", 1}, {"Water", 1}};
                if (state == 4) sample::g_state.paid = true;
                open(sample::def(look).key, state == 5 ? "more" : "");
                run(0.4f);
                if (state == 2) press(K_PAGE_DOWN);
                if (state == 3) look == COUNTER ? press(K_0 + 5) : press(K_ENTER);
                run(0.3f);
                const std::string where = std::string(lookWord(look)) + ", " + states[state] + ", language " + std::to_string(lang);
                places(where);
                for (const auto& size : sizes) {
                    g_wide = size.wide, g_heightPx = size.tall, g_mirror = look == MIRROR, g_out = g_cuts = g_small = g_texts = 0, g_words.clear();
                    const Canvas window{dRect, dPoly, dText, nullptr, false, &g_cuts};
                    const Skin skin = skinOf(vhtheme::colour);
                    const vhlaunchui::Fitting fit(window, vhlaunchui::fitFor(size.wide, look == MIRROR ? 1 : 0));
                    Painter(fit.fitted, skin, nullptr).draw(g_s);
                    expect(g_out == 0, where + ", " + size.name + ": " + std::to_string(g_out) + " things outside of the picture");
                    if (state != 3 && state != 4) expect(g_words.count("Esc") == 1, where + ", " + size.name + ": it says how to leave");
                    expect(g_texts > 4, where + ", " + size.name + ": there is something to read");
                    expect(g_small == 0, where + ", " + size.name + ": " + std::to_string(g_small) + " texts too small to read");
                    // the sample has one name and one text that are longer than their place on purpose
                    expect(g_cuts <= (look == SHELF ? 4 : 0), where + ", " + size.name + ": " + std::to_string(g_cuts) + " texts cut");
                }
            }
    vhlang::current() = 0;
}
static void colours() {
    const vhtheme::PagesDrawn pages;  // the look Modern has its own colours on the menu's pages
    for (int mode = 0; mode < vhtheme::kModeCount; ++mode)
        for (int look = 0; look < vhtheme::kLookCount; ++look)
            for (int skin = 0; skin < vhtheme::kSkinCount; ++skin) {
                vhtheme::mode() = mode, vhtheme::look() = look, vhtheme::skin() = skin;
                const Skin s = skinOf(vhtheme::colour);
                const std::string name = std::string(vhtheme::modeName(mode)) + ", " + vhtheme::lookName(look) + ", " + vhtheme::skinName(skin);
                const struct { const char* what; uint32_t ink, on; } pairs[] = {
                    {"text on the ground", s.text, s.ground}, {"text on a card", s.text, s.card}, {"text on the chosen one", s.text, s.chosen}, {"help on a card", s.text2, s.card},
                    {"help on the chosen one", s.text2, s.chosen}, {"quiet text on a card", s.text3, s.card}, {"text on the accent", s.ink, s.accent}, {"the accent on a card", s.accent, s.card},
                    {"a warning on a card", s.warn, s.card}, {"danger on a card", s.bad, s.card}, {"good on a card", s.good, s.card}, {"text on a small button", s.text, s.track}};
                for (const auto& p : pairs) expect(contrast(p.ink, p.on) >= 4.5, name + ": " + p.what + " has only " + std::to_string(contrast(p.ink, p.on)));
                expect(contrast(s.accent, s.ground) >= 3.0, name + ": the ring of the focus is seen");
            }
    vhtheme::mode() = 0, vhtheme::look() = 0, vhtheme::skin() = 0;
}

// A hall: buttons come and go with each round, and Enter alone plays it.
static int g_round = 0;  // 0 before, 1 it moves, 2 a question is open; g_noChips: nothing can be staked
static bool g_noChips = false;
static void aHall() {
    fresh();
    Def d;
    d.key = "m:hall", d.name = "Hall", d.look = HALL;
    d.fill = [](const std::string& path, Page& p) {
        const auto add = [&](const char* text, int act) -> Item& { Item i; i.text = text, i.act = act; p.items.push_back(i); return p.items.back(); };
        p.title = "Hall";
        for (const char* t : {"Desk", "Odds"}) { Item i; i.text = t, i.open = "read", i.rail = true; p.items.push_back(i); }
        if (path == "read") {
            p.person.name = "Dana", p.person.says = "One line";
            if (g_noChips) for (int i = 0; i < 40; ++i) p.person.says += " and a word more";
            add("Row", 9);
            return true;
        }
        p.scene.there = true, p.scene.clock = g_round;
        Item& field = add("Field", 5);
        field.spot = {100.f, 100.f, 200.f, 80.f}, field.bare = true;
        if (g_round == 0) {
            add("Ten", 6), add("Twenty", 7);
            Item& go = add("Play", 1);
            go.main = true, go.why = g_noChips ? "No chips" : "";
        } else if (g_round == 1) add("Show", 2).main = true;
        else add("Another", 3), add("Stand", 4);
        return true;
    };
    d.press = [](int, int act, int) { ++g_presses; if (act == 1) g_round = 1; else if (act == 2) g_round = 2; else if (act == 4) g_round = 0; g_s.refresh("m:hall"); return std::string(); };
    g_s.add(d);
    const auto on = [] { const Spot* const f = g_s.focus(); return f && f->what == S_ITEM ? g_s.page().items[static_cast<size_t>(f->index)].text : std::string("-"); };
    g_round = 0, g_noChips = false;
    expect(open("m:hall") && on() == "Play", "a page of a hall begins with its large button: " + on());
    press(K_ENTER), run(0.2f);
    expect(g_round == 1 && on() == "Show", "while it moves, on the one to see the end: " + on());
    press(K_ENTER), run(0.2f);
    expect(g_round == 2 && on() == "Another", "no large one: the first of the bar: " + on());
    press(K_RIGHT);
    expect(on() == "Stand", "to its neighbour: " + on());
    press(K_ENTER), run(0.2f);
    expect(g_round == 0 && on() == "Play", "and round again: " + on());
    while (on() != "Twenty" && g_presses < 99) press(K_LEFT), ++g_presses;
    g_s.refresh("m:hall"), run(0.2f);
    expect(on() == "Twenty", "a page given again leaves it where it was: " + on());
    clickOn(S_ITEM, 2);
    g_round = 1, g_s.refresh("m:hall"), run(0.2f);
    expect(on() == "Field", "so does another round, when the button is still there: " + on());
    int numbers = 0;
    for (const Spot& s : g_s.plan().spots) numbers += s.number > 0;
    expect(numbers == 1, "only the bar has numbers");
    g_round = 0, g_noChips = true;
    g_s.shutNow(CLOSED);
    expect(open("m:hall") && on() == "Field", "the large button cannot be pressed: what stands on the stage comes first: " + on());
    clickOn(S_ITEM, 0), run(0.2f);
    expect(g_s.path() == "read" && on() == "Row", "a page to read begins with its list: " + on());
    const float tall = g_s.plan().says.h;
    expect(tall > 140.f && spot(S_ITEM, 2)->at.y >= g_s.plan().says.y + tall, "long words get their lines, and the list stands under them");
    g_noChips = false, g_s.refresh("m:hall"), run(0.2f);
    expect(g_s.plan().says.h < 70.f, "short ones do not");
    press(K_BACK), run(0.2f);
    expect(on() == "Desk", "back: where it was: " + on());
}

// ---- the full page is what it was ----------------------------------------------------------------------------------------------
// Everything a full page draws as one number, for each look, state, shape of the window and colour: taken on 2026-12-26 from the page as it
// was before there were smaller windows. One that differs means that the full page looks different now.
static uint64_t g_print = 0;
static void note(float v) { g_print = (g_print ^ static_cast<uint64_t>(static_cast<int64_t>(std::llround(static_cast<double>(v) * 20000.0)))) * 1099511628211ull; }
static void note(uint32_t v) { g_print = (g_print ^ v) * 1099511628211ull; }
static void pRect(float x, float y, float w, float h, uint32_t k) { note(1u), note(x), note(y), note(w), note(h), note(k); }
static void pPoly(const float* p, int n, uint32_t k) {
    note(2u), note(k);
    for (int i = 0; i < 2 * n; ++i) note(p[i]);
}
static void pText(const char* s, float x, float y, float size, uint32_t k, int align) {
    note(3u), note(x), note(y), note(size), note(k), note(static_cast<uint32_t>(align));
    for (; *s; ++s) note(static_cast<uint32_t>(static_cast<unsigned char>(*s)));
}
static void todaysPage() {
    static const uint64_t was[HALL][6] = {
        {0x5D5AC7AB67CE62D1ull, 0xAF77DBAD6AA7CC66ull, 0x792BCCFA3B5570E4ull, 0x20A9EE7A98DFEF97ull, 0xA3866E944CD2888Eull, 0xB5605D6121125B53ull},
        {0xFF8CBA086CED5008ull, 0xFF8CBA086CED5008ull, 0x13B9536BC43E59E6ull, 0xEA88A9A7D65A0BF5ull, 0xB9A48477D8643C53ull, 0x726342665F2BC285ull},
        {0x63E1822041E74766ull, 0x52FA9352CD61AEBAull, 0x0661F7CC2925BC12ull, 0x0258CC99B3EE1DD8ull, 0x2AC403A73EFEC6C6ull, 0x33DA08113062341Cull},
        {0x57A236CA9D885022ull, 0x57A236CA9D885022ull, 0x398FE1A5FEA4095Aull, 0x19DBFDBA4096BCFDull, 0xC62AC4C5B2DE876Dull, 0xC1F62E75035164D7ull},
        {0xF314B12AA5E76081ull, 0xF314B12AA5E76081ull, 0xB970F48A9A0230CDull, 0xF42FF418F4A1C38Aull, 0x6DD38BDBC344565Bull, 0xC6620473B592D296ull}};
    vhlang::current() = 0;
    for (int look = 0; look < HALL; ++look)
        for (int state = 0; state < 6; ++state) {
            fresh();
            g_s.add(sample::def(look));
            if (state) sample::g_state.basket = {{"Breakfast burrito", 2}, {"Coffee", 1}, {"Coconut water and a very long name", 12}, {"Pasta", 1}, {"Rice and beans", 1}, {"Water", 1}};
            if (state == 4) sample::g_state.paid = true;
            open(sample::def(look).key, state == 5 ? "more" : "");
            run(0.4f);
            if (state == 2) press(K_PAGE_DOWN);
            if (state == 3) look == COUNTER ? press(K_0 + 5) : press(K_ENTER);
            run(0.3f);
            g_print = 14695981039346656037ull;
            for (const Spot& s : g_s.spots()) note(static_cast<uint32_t>(s.what)), note(static_cast<uint32_t>(s.index)), note(s.at.x / kW), note(s.at.y / kH), note(s.at.w / kW), note(s.at.h / kH), note(s.shown ? 1u : 0u);
            for (const float wide : {16.f / 9.f, 3440.f / 1440.f, 1.6f})
                for (int mode = 0; mode < vhtheme::kModeCount; ++mode) {
                    vhtheme::mode() = mode;
                    const Canvas window{pRect, pPoly, pText, nullptr, false, nullptr};
                    const Skin skin = skinOf(vhtheme::colour);
                    const vhlaunchui::Fitting fit(window, vhlaunchui::fitFor(wide, look == MIRROR ? 1 : 0));
                    Painter(fit.fitted, skin, nullptr).draw(g_s);
                }
            vhtheme::mode() = 0;
            char now[32];
            std::snprintf(now, sizeof now, "0x%016llXull", static_cast<unsigned long long>(g_print));
            expect(g_print == was[look][state], std::string("the full page is what it was: ") + lookWord(look) + ", state " + std::to_string(state) + ", now " + now);
        }
}

// ---- the card and the strip -------------------------------------------------------------------------------------------------------
static const char* const kWindowSay[] = {"as designed", "card", "strip", "full page"};
static void whichWindow() {
    fresh();
    expect(windowOf("") == W_DESIGNED && windowOf("card") == W_CARD && windowOf("strip") == W_STRIP && windowOf("full") == W_FULL && windowOf("round") < 0, "the words for the windows");
    Def shop = simple("m:shop", SHELF), bank = simple("m:bank", COUNTER), casino = simple("m:casino", COUNTER);
    bank.window = W_STRIP, casino.window = W_FULL;
    const int want[kWindows][3] = {{W_CARD, W_STRIP, W_FULL}, {W_CARD, W_CARD, W_FULL}, {W_STRIP, W_STRIP, W_FULL}, {W_FULL, W_FULL, W_FULL}};
    for (int choice = 0; choice < kWindows; ++choice) {
        const Def* const defs[] = {&shop, &bank, &casino};
        for (int d = 0; d < 3; ++d) {
            fresh(), g_now.window = choice;
            g_s.add(*defs[d]), open(defs[d]->key);
            expect(g_s.window() == want[choice][d], std::string(kWindowSay[choice]) + ": " + defs[d]->key + " is a " + kWindowSay[g_s.window()]);
        }
    }
    // chosen anew while one is open
    fresh(), g_now.window = W_CARD;
    g_s.add(sample::def(SHELF)), open("vinco-sample:shelf");
    press(K_GROUP_AFTER), press(K_ENTER);
    const int at = g_s.focus() ? g_s.focus()->index : -1;
    for (const int w : {W_STRIP, W_FULL, W_CARD}) {
        g_now.window = w, tick();
        expect(g_s.up() && g_s.window() == w && g_s.group() == 1 && g_s.focus() && g_s.focus()->index == at && sample::g_state.basket.size() == 1 && g_closed.empty(), std::string("another window while it is open keeps everything: ") + kWindowSay[w]);
    }
    const float before = g_s.plan().panel.h;
    g_now.size = 1.3f, tick();
    expect(g_s.size() == 1.3f && g_s.plan().panel.h > 0.f && g_s.plan().panel.h <= before + 1.f, "larger letters: the window has less room in its own pixels");
    g_now.window = W_FULL, tick();
    expect(g_s.size() == 1.f, "the full page has its own size");
}
static void keysInSmallOnes() {  // everything can be reached with the arrows, and is in view then; every place that is drawn answers the mouse
    for (int window = W_CARD; window <= W_STRIP; ++window)
        for (const float size : {1.f, 1.3f})
            for (int look = 0; look < HALL; ++look) {
                fresh(), g_now.window = window, g_now.size = size;
                g_s.add(sample::def(look)), open(sample::def(look).key);
                const std::string where = std::string(kWindowSay[window]) + ", " + lookWord(look) + ", size " + std::to_string(size).substr(0, 3);
                std::set<int> want, got;
                for (const Spot& s : g_s.plan().spots) if (s.what == S_ITEM && g_s.page().items[static_cast<size_t>(s.index)].focus()) want.insert(s.index);
                bool shown = true;
                const auto look_ = [&] { if (const Spot* const f = g_s.focus()) { shown = shown && f->shown; if (f->what == S_ITEM) got.insert(f->index); } };
                look_();
                uint32_t dice = 7;
                for (int i = 0; i < 1500 && (i < 200 || got != want); ++i) {  // a walk without a plan: whatever cannot be left or reached shows
                    static const int ways[] = {K_RIGHT, K_DOWN, K_LEFT, K_UP, K_DOWN, K_RIGHT};
                    dice = dice * 1664525u + 1013904223u, press(ways[(dice >> 16) % 6]), look_();
                    if (i % 40 == 39) press(K_FIRST), press(K_NEXT), press(K_FIRST), look_();
                }
                std::string missing;
                for (const int i : want) if (!got.count(i)) missing += " " + std::to_string(i);
                expect(missing.empty(), where + ": the arrows never come to" + missing);
                expect(shown, where + ": the focus is always in view");
                expect(g_s.up(), where + ": and it is still open");
            }
    for (int window = W_CARD; window <= W_STRIP; ++window) {
        const std::string where = kWindowSay[window];
        fresh(), g_now.window = window;
        g_s.add(sample::def(SHELF)), open("vinco-sample:shelf");
        clickOn(S_ITEM, 0);
        expect(g_s.focus()->index == 0 && sample::g_state.basket["Breakfast burrito"] == 1, where + ": a click takes one");
        const Spot card = *spot(S_ITEM, 0);
        mouse(card.at.x + card.at.w - 30.f, card.at.y + card.at.h - 30.f);
        expect(sample::g_state.basket["Breakfast burrito"] == 2, where + ": plus on the tile");
        mouse(card.at.x + card.at.w - 14.f - small::kSmallStep + 14.f, card.at.y + card.at.h - 30.f);
        expect(sample::g_state.basket["Breakfast burrito"] == 1, where + ": minus on the tile");
        Input wheel;
        wheel.mx = card.at.x + 20.f, wheel.my = card.at.y + 20.f, wheel.wheel = -1;
        tick(0.01f, wheel), tick();
        expect(g_s.plan().flow[0].first > 0, where + ": the wheel scrolls the goods");
        clickOn(S_GROUP, 1);
        expect(g_s.group() == 1, where + ": a click on a group");
        clickOn(S_PAY, 0);
        expect(g_s.receipt(), where + ": paid with the mouse");
        clickOn(S_RECEIPT, 0);
        expect(!g_s.receipt() && g_s.up(), where + ": the receipt goes with a click");
        fresh(), g_now.window = window;
        g_s.add(sample::def(COUNTER)), open("vinco-sample:counter");
        press(K_0 + 5);
        expect(!g_s.asks().empty() && !g_s.asksYes(), where + ": a digit goes straight to it, and it asks");
        const std::vector<Spot> two = g_s.spots();
        const Box& p = g_s.plan().panel;
        for (const Spot& b : two) if (b.shown) expect(b.at.x >= p.x && b.at.x + b.at.w <= p.x + p.w && b.at.y + b.at.h <= kH, where + ": the question belongs to the window");
        clickOn(S_NO, 0);
        expect(g_s.asks().empty() && g_s.up(), where + ": Cancel with the mouse");
        clickOn(S_LEAVE, 0), run(0.3f);
        expect(!g_s.up(), where + ": the sign at its head leaves");
    }
}

// What lies behind a text: every shape that was drawn before it, over a white picture and over a black one.
struct Drawn { std::vector<float> p; uint32_t a, b; float x0, y0, x1, y1; };
static std::vector<Drawn> g_shapes;
static double g_worst = 21.0;
static std::string g_worstSay;
static void sPoly(const float* p, int n, uint32_t k) { dPoly(p, n, k), g_shapes.push_back({{p, p + 2 * n}, k, k, 0.f, 0.f, 0.f, 0.f}); }
static void sRect(float x, float y, float w, float h, uint32_t k) { dRect(x, y, w, h, k), g_shapes.push_back({{x, y, x + w, y, x + w, y + h, x, y + h}, k, k, 0.f, 0.f, 0.f, 0.f}); }
static void sBlend(const float* p, int n, uint32_t a, uint32_t b, float x0, float y0, float x1, float y1) { dPoly(p, n, a), g_shapes.push_back({{p, p + 2 * n}, a, b, x0, y0, x1, y1}); }
static bool holdsPoint(const std::vector<float>& p, float x, float y) {
    bool in = false;
    for (size_t i = 0, j = p.size() / 2 - 1; i < p.size() / 2; j = i++)
        if ((p[2 * i + 1] > y) != (p[2 * j + 1] > y) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i]) in = !in;
    return in;
}
static void sText(const char* s, float x, float y, float size, uint32_t k, int align) {
    dText(s, x, y, size, k, align);
    if ((k & 0xFF) < 0xC0) return;  // a shadow
    const float w = vhlaunchui::textWidth(s, size) * (16.f / 9.f) / g_wide, left = x - (align == 1 ? w / 2 : align == 2 ? w : 0.f);
    for (const float part : {0.02f, 0.5f, 0.98f})
        for (const float under : {0.f, 255.f}) {
            float c[3] = {under, under, under};
            const float px = left + w * part, py = y + size * 0.55f;
            for (const Drawn& d : g_shapes) {
                if (!holdsPoint(d.p, px, py)) continue;
                const float dx = d.x1 - d.x0, dy = d.y1 - d.y0, all = dx * dx + dy * dy, t = all > 0.f ? std::clamp(((px - d.x0) * dx + (py - d.y0) * dy) / all, 0.f, 1.f) : 0.f;
                const auto at = [&](int by) { return static_cast<float>((d.a >> by) & 0xFF) * (1.f - t) + static_cast<float>((d.b >> by) & 0xFF) * t; };
                const float a = at(0) / 255.f;
                for (int i = 0; i < 3; ++i) c[i] += (at(24 - 8 * i) - c[i]) * a;
            }
            const uint32_t back = static_cast<uint32_t>(c[0]) << 24 | static_cast<uint32_t>(c[1]) << 16 | static_cast<uint32_t>(c[2]) << 8 | 0xFFu;
            if (const double have = contrast(k, back); have < g_worst) g_worst = have, g_worstSay = std::string("\"") + s + "\" over " + (under > 0.f ? "a white picture" : "a black one");
        }
}
static void smallPlaces(const std::string& where) {
    const Plan& p = g_s.plan();
    const bool card = p.window == W_CARD;
    const float size = g_s.size(), top = card ? kH / 2 - kH / 2 / size : kH - kH / size;
    expect(p.panel.y >= top - 0.5f && p.panel.y + p.panel.h <= (card ? kH / 2 + kH / 2 / size : kH) + 0.5f, where + ": the window is as high as the picture at most");
    if (card) expect(kW - (kW - p.panel.x) * size > 60.f, where + ": the place at the left stays free");
    const std::pair<const char*, Box> parts[] = {{"groups", p.groups}, {"stage", p.stage}, {"basket", p.basket}, {"words", p.says}, {"about", p.about}, {"foot", p.foot}, {"head", p.head.at}, {"aside", p.aside},
                                                 {"first", p.flow[0].rows.empty() ? Box{} : p.flow[0].at}, {"second", p.flow[1].rows.empty() ? Box{} : p.flow[1].at}};
    const auto within = [](const char* a, const char* b) { return (!strcmp(a, "first") && !strcmp(b, "stage")) || (!strcmp(a, "second") && !strcmp(b, "aside")) || (!strcmp(a, "groups") && !strcmp(b, "head")); };
    for (const auto& a : parts) {
        if (a.second.w <= 0.f) continue;
        expect(a.second.x >= p.panel.x - 0.5f && a.second.x + a.second.w <= p.panel.x + p.panel.w + 0.5f && a.second.y >= p.panel.y - 0.5f && a.second.y + a.second.h <= p.panel.y + p.panel.h + 0.5f, where + ": inside of the window: " + a.first);
        for (const auto& b : parts) if (strcmp(a.first, b.first) < 0 && !within(a.first, b.first) && !within(b.first, a.first)) expect(!overlaps(a.second, b.second), where + ": " + a.first + " lies on " + b.first);
    }
    for (const Spot& s : p.spots) {
        if (!s.shown) continue;
        if (s.what == S_ITEM) {
            const Flow& f = p.flow[s.area == A_SECOND];
            expect(s.at.y + s.at.h <= f.at.y + f.at.h + 1.f && s.at.x + s.at.w <= f.at.x + f.at.w + 1.f, where + ": an item reaches out of its list, " + g_s.page().items[static_cast<size_t>(s.index)].text);
        }
        if (s.what == S_GROUP) expect(s.at.x >= p.groups.x - 0.5f && s.at.x + s.at.w <= p.groups.x + p.groups.w + 0.5f, where + ": a group reaches out of its row");
        for (const Spot& o : p.spots) if (&o != &s && o.shown && s.what != S_LEAVE && o.what != S_LEAVE && !(s.index == o.index && (s.what == S_ITEM || o.what == S_ITEM))) expect(!overlaps(s.at, o.at), where + ": two things to choose on top of each other");
    }
}
static Def longWords() {  // what a mod may ask for: long names everywhere, many groups, a long text
    Def d = simple("m:long", SHELF);
    d.name = "Supermarket at the corner of the boulevard";
    d.fill = [](const std::string&, Page& p) {
        p.title = "The supermarket at the corner of the long boulevard", p.sub = "Open from seven in the morning until late at night", p.right = "Cash $1,260,000";
        p.person.name = "Bartholomew", p.person.says = "Take your time and look at everything we have. If there is something you cannot find on the shelves, ask me: there may be one left at the back.";
        for (int i = 0; i < 11; ++i) p.groups.push_back({"g" + std::to_string(i), "Group with a long name " + std::to_string(i), std::to_string(i), "", false, -1});
        for (int i = 0; i < 9; ++i) {
            Item a;
            a.text = i % 3 ? "Thing " + std::to_string(i) : "A thing with a name that goes on and on", a.sub = i % 2 ? "" : "What it is like, told in a sentence that is not short at all", a.price = "$1,234,567", a.counts = i % 2 == 0, a.count = i, a.act = i + 1;
            if (i == 4) a.lock = "You need a licence for this one, and you have to be known here";
            if (i == 5) a.oldPrice = "$2,345,678", a.tag = "Special offer";
            p.items.push_back(a);
        }
        Item t;
        t.kind = Item::TEXT, t.text = "A long text that stands under the goods and says what the shop thinks about its prices, its people, the weather, the traffic in front of the door and the state of the world.", p.items.push_back(t);
        t = {}, t.kind = Item::STEP, t.text = "How many of them at once", t.right = "a hundred and twenty", t.act = 40, p.items.push_back(t);
        p.basket.there = p.basket.pays = true, p.basket.total = "$123,456,789", p.basket.button = "Pay for all of it", p.basket.why = "";
        for (int i = 0; i < 14; ++i) p.basket.lines.push_back({"A thing with a name that goes on " + std::to_string(i), "$1,234,567", i});
        return true;
    };
    return d;
}
static void hallShinesThrough() {  // the player's row says how solid it is
    for (const float solid : {0.f, 0.3f, 1.f}) {
        fresh(), vhlang::current() = 0;
        const Def d = sample::def(HALL);
        g_s.add(d), open(d.key), run(0.6f);
        expect(g_s.window() == W_FULL, "a hall takes the whole picture");
        g_wide = 16.f / 9.f, g_shapes.clear(), g_worst = 21.0;
        const Canvas whole{sRect, sPoly, sText, nullptr, false, &g_cuts, sBlend};
        const vhlaunchui::Fitting fit(whole, fitOf(g_wide, HALL, W_FULL, 1.f));
        paintScreen(fit.fitted, g_s, true, vhtheme::colour, solid, nullptr);
        bool all = false;  // something solid over a corner of the picture where a hall has nothing
        for (const Drawn& s : g_shapes) all = all || ((s.a & 0xFF) > 0x20 && holdsPoint(s.p, 0.6f, 0.02f));
        expect(all == (solid >= 1.f), "how solid " + std::to_string(solid) + ": the game is seen beside the parts of a hall");
    }
}
static void smallLooks(const char* source) {
    vhlang::load(source);
    const struct { const char* name; float wide, tall; } sizes[] = {{"1080p", 16.f / 9.f, 1080.f}, {"21:9", 3440.f / 1440.f, 1440.f}, {"32:9", 32.f / 9.f, 1440.f}, {"16:10", 1.6f, 1200.f}};
    static const char* const states[] = {"open", "basket", "scrolled", "ask", "receipt", "deeper"};
    for (int window = W_CARD; window <= W_STRIP; ++window)
        for (const float letters : {0.9f, 1.f, 1.15f, 1.3f})
            for (int lang = 0; lang < 3; ++lang)
                for (int look = 0; look <= 2 * HALL; ++look)  // the samples, and one page of long words in each look
                    for (int state = 0; state < 6; ++state) {
                        const bool own = look >= HALL;
                        if (look == 2 * HALL || (own && state != 0 && state != 2)) continue;
                        vhlang::current() = lang;
                        fresh(), g_now.window = window, g_now.size = letters;
                        Def d = own ? longWords() : sample::def(look);
                        d.look = look % HALL;
                        g_s.add(d);
                        if (state) sample::g_state.basket = {{"Breakfast burrito", 2}, {"Coffee", 1}, {"Coconut water and a very long name", 12}, {"Pasta", 1}, {"Rice and beans", 1}, {"Water", 1}};
                        if (state == 4) sample::g_state.paid = true;
                        open(d.key, state == 5 ? "more" : "");
                        run(0.4f);
                        if (state == 2) press(K_PAGE_DOWN);
                        if (state == 3) look == COUNTER ? press(K_0 + 5) : press(K_ENTER);
                        run(0.3f);
                        const std::string where = std::string(kWindowSay[window]) + ", " + (own ? "long words as " : "") + lookWord(d.look) + ", " + states[state] + ", language " + std::to_string(lang) + ", letters " + std::to_string(letters).substr(0, 4);
                        smallPlaces(where);
                        for (const auto& size : sizes) {
                            g_wide = size.wide, g_heightPx = size.tall, g_mirror = false, g_out = g_cuts = g_small = g_texts = 0, g_words.clear(), g_shapes.clear(), g_worst = 21.0;
                            const bool read = size.tall == 1080.f && letters == 1.f;
                            const Canvas whole{read ? sRect : dRect, read ? sPoly : dPoly, read ? sText : dText, nullptr, false, &g_cuts, read ? sBlend : nullptr};
                            const vhlaunchui::Fitting fit(whole, fitOf(size.wide, d.look, g_s.window(), g_s.size()));
                            paintScreen(fit.fitted, g_s, true, vhtheme::colour, 0.3f, nullptr);
                            const std::string there = where + ", " + size.name + ": ";
                            expect(g_out == 0, there + std::to_string(g_out) + " things outside of the picture");
                            if (state != 3 && state != 4) expect(g_words.count("Esc") == 1, there + "it says how to leave");
                            expect(g_texts > 4, there + "there is something to read");
                            expect(g_small == 0, there + std::to_string(g_small) + " texts too small to read");
                            expect(g_cuts == 0, there + std::to_string(g_cuts) + " texts cut");
                            if (read && state != 3 && state != 4) expect(g_worst >= 4.0, there + "only " + std::to_string(g_worst) + " between a text and what may be behind it: " + g_worstSay);
                        }
                    }
    // every colour of the menu, and how solid the player may have the ground
    vhlang::current() = 0;
    for (int mode = 0; mode < vhtheme::kModeCount; ++mode)
        for (int skin = 0; skin < vhtheme::kSkinCount; ++skin)
            for (const float solid : {0.f, 0.3f, 0.7f, 1.f})
                for (int window = W_CARD; window <= W_STRIP; ++window)
                    for (int look = 0; look < HALL; ++look)
                        for (const char* over : {"", "shop_menu"}) {
                            vhtheme::mode() = mode, vhtheme::skin() = skin;
                            fresh(), g_now.window = window, g_parts["shop_menu"] = 1;
                            const Def d = sample::def(look, over);
                            g_s.add(d), open(d.key), run(0.3f);
                            g_wide = 16.f / 9.f, g_shapes.clear(), g_worst = 21.0;
                            const Canvas whole{sRect, sPoly, sText, nullptr, false, &g_cuts, sBlend};
                            const vhlaunchui::Fitting fit(whole, fitOf(g_wide, look, window, 1.f));
                            paintScreen(fit.fitted, g_s, mode == vhtheme::DARK, vhtheme::colour, solid, nullptr);
                            if (window == W_CARD && solid < 0.9f && !*over) {  // its ground, drawn first: as thin as the player wants it, dense in High contrast
                                const float ground = static_cast<float>(g_shapes[0].a & 0xFF) / 255.f;
                                expect(mode == vhtheme::HIGH_CONTRAST ? ground > 0.87f : std::fabs(ground - solid) < 0.01f, std::string(vhtheme::modeName(mode)) + ": the ground of the card is " + std::to_string(ground) + " solid");
                            }
                            if (*over) {
                                bool dense = false, dark = false;
                                for (const Drawn& s : g_shapes) dense = dense || (s.a & 0xFF) >= 0xEC || (s.b & 0xFF) >= 0xE3, dark = dark || (window == W_CARD && holdsPoint(s.p, 0.02f, 0.5f));
                                expect(dense, "over a menu of the game the window is nearly solid");
                                expect(!dark, "and the rest of the picture is not made darker");
                            }
                            const std::string there = std::string(vhtheme::modeName(mode)) + ", " + vhtheme::skinName(skin) + ", " + kWindowSay[window] + ", " + lookWord(look) + (*over ? " over a shop" : "") + ", " + std::to_string(static_cast<int>(solid * 100.f + 0.5f)) + " % solid: ";
                            expect(g_worst >= (solid < 0.2f ? 3.5 : 4.0), there + "only " + std::to_string(g_worst) + " for " + g_worstSay);
                        }
    vhtheme::mode() = 0, vhtheme::skin() = 0;
}

// Nothing here, refused, closed; a question of a mod with its time; a bill on paper.
static Page g_given;
static int g_did = -1;
static Def given(int look) {
    Def d = simple("m:given", look);
    d.question = true;
    d.fill = [](const std::string&, Page& p) { return p = g_given, true; };
    d.press = [](int what, int index, int) { return g_did = what * 10000 + index, std::string(); };
    return d;
}
static void questionsOfABundle() {
    fresh();
    const auto named = [](const char* key, bool question) { Def d = simple(key, MACHINE); return d.question = question, d; };
    g_s.add(named("b:shops.till", false)), g_s.add(named("b:home.window0", true)), g_s.add(named("b:home.window1", true)), g_s.add(named("b:home.plans", false));
    expect(open("b:shops.till") && !open("b:home.window0") && g_s.key() == "b:shops.till", "a question of one part leaves the counter of another one alone");
    g_s.shutNow(CLOSED);
    expect(open("b:home.window0") && open("b:home.window1"), "the next question of the same part follows the last one");
    expect(open("b:home.plans"), "and what is no question goes on as it always did");
}
static Item emptyItem(bool button) {
    Item i;
    i.kind = kEmpty, i.text = "Nothing on the shelf today", i.sub = "New goods come tomorrow morning, when the van was here and everything is unpacked.", i.tone = vhnote::T_WARN;
    if (button) i.act = kEmptyAct, i.word = "Another part of the shop";
    return i;
}
static void nothingAndTime() {
    for (int look = 0; look < kLooks; ++look) {
        const std::string name = std::string(lookWord(look)) + ": ";
        fresh(), g_given = {}, g_given.title = "Test", g_did = -1;
        g_s.add(given(look));
        for (bool* const sign : {&g_now.asked, &g_now.phone}) {
            *sign = true;
            expect(!open("m:given") && !g_why.empty() && g_s.open("m:given", "", g_now, nullptr, true), name + "a question waits for another one and for the phone, not in a test");
            g_s.drop("m:given"), *sign = false;
        }
        expect(open("m:given") && g_s.page().items.size() == 1 && g_s.page().items[0].kind == kEmpty && !g_s.focus(), name + "a page without anything says so");
        expect(g_s.timeLeft() < 0.f, name + "and has no time");
        g_now.asked = g_now.phone = true, run(0.3f);
        expect(g_s.up(), name + "one that is open stays when something else asks");
        g_now.asked = g_now.phone = false;
        // a group without goods
        Item a;
        a.text = "Go on", a.act = 1, a.group = "one";
        g_given.items = {a}, g_given.groups = {{"one", "One"}, {"two", "Two"}};
        g_s.refresh("m:given"), run(0.3f), press(K_GROUP_AFTER);
        const auto shown = [] { int n = 0, kind = -1; for (const Spot& s : g_s.plan().spots) if (s.what == S_ITEM && s.shown) ++n, kind = g_s.page().items[static_cast<size_t>(s.index)].kind; return n == 1 ? kind : -1; };
        expect(shown() == kEmpty, name + "a group without anything says so");
        press(K_GROUP_BEFORE);
        expect(shown() == Item::ROW, name + "and the others are as they were");
        // the mod's own words, with a button
        g_given = {}, g_given.title = "Test", g_given.items = {emptyItem(true)}, g_given.left = 5.f, g_given.all = 10.f;
        g_s.refresh("m:given"), run(0.3f);
        expect(g_s.focus() && g_s.page().items[0].kind == kEmpty && g_s.focus()->number == 0, name + "its button can be chosen, without a digit");
        press(K_ENTER);
        expect(g_did == D_ITEM * 10000 + kEmptyAct, name + "and it is told by its own number");
        const float left = g_s.timeLeft();
        tick(0.5f);
        expect(left > 0.4f && left <= 0.5f && g_s.timeLeft() < left - 0.04f, name + "the time runs between two looks at the page");
        // how it is drawn
        for (int window = W_CARD; window <= W_FULL; ++window)
            for (int mode = 0; mode < vhtheme::kModeCount; ++mode)
                for (const bool paper : {false, true}) {
                    vhtheme::mode() = mode, g_given.paper = paper, g_now.window = window;
                    g_s.refresh("m:given"), run(0.3f);
                    g_wide = 16.f / 9.f, g_shapes.clear(), g_words.clear(), g_out = g_small = g_cuts = 0, g_worst = 21.0;
                    const Canvas whole{sRect, sPoly, sText, nullptr, false, &g_cuts, sBlend};
                    const vhlaunchui::Fitting fit(whole, fitOf(g_wide, look, window, 1.f));
                    paintScreen(fit.fitted, g_s, mode == vhtheme::DARK, vhtheme::colour, 0.3f, nullptr);
                    const std::string there = name + kWindowSay[window] + ", " + vhtheme::modeName(mode) + (paper ? ", on paper: " : ": ");
                    expect((g_out == 0 || (look == MIRROR && window == W_FULL)) && g_small == 0 && g_cuts == 0, there + "it is whole and can be read, " + std::to_string(g_out) + ", " + std::to_string(g_small) + ", " + std::to_string(g_cuts));  // the full mirror goes over the edges on purpose
                    expect(g_words.count("Another part of the shop") == 1, there + "the button says what it does");
                    if (window != W_FULL) expect(g_worst >= 4.0, there + "only " + std::to_string(g_worst) + " for " + g_worstSay);
                }
        vhtheme::mode() = 0;
    }
}

static void aWordOrPapers() {  // a hotel had an empty field beside its rooms for one sentence (2026-12-26)
    const auto item = [](int kind, const char* text) { Item i; i.kind = kind, i.text = text; if (kind == Item::ROW) i.act = 1; return i; };
    fresh(), g_now.window = W_CARD, g_given = {}, g_given.title = "Hotel", g_s.add(given(COUNTER));
    g_given.items = {item(Item::HEAD, "A room?"), item(Item::ROW, "Small room"), item(Item::ROW, "Suite")};
    open("m:given"), run(0.3f);
    const float narrow = g_s.plan().panel.w;
    expect(g_s.plan().flow[1].rows.empty() && g_s.plan().flow[0].rows.size() == 3 && g_s.focus() && g_s.focus()->index == 1, "a sentence stands over the rooms, and the first room is chosen");
    g_given.items = {item(Item::HEAD, "A room?"), item(Item::TEXT, "One"), item(Item::TEXT, "Two"), item(Item::ROW, "Small room")};
    g_s.refresh("m:given"), run(0.3f);
    expect(!g_s.plan().flow[1].rows.empty() && g_s.plan().panel.w > narrow + 100.f, "more to read lies beside it, and the card is wider");
}

// The inventory: a look with a window of its own (bag_core.h has its own test). Here: when it comes and when it goes.
static std::vector<vhbag::Did> g_bagDid;
static std::string g_where;  // where its one thing lies
static Def inventory(bool hidden) {
    Def d;
    d.key = "m:bag", d.name = "Bag", d.look = BAG, d.hidden = hidden;
    d.fill = [](const std::string&, Page& p) {
        p.bag = std::make_shared<vhbag::Page>();
        vhbag::Place a, b;
        a.id = "pockets", a.name = "Pockets", a.slots = 12, a.largest = vhbag::SMALL, b.id = "quick", b.name = "Quick", b.slots = 6, b.quick = true;
        p.bag->places = {a, b}, p.bag->tabs = {{"all", "All"}};
        vhbag::Thing t;
        t.id = "1", t.name = "Bar", t.n = 4, t.stack = 5, t.main = "Eat", t.place = g_where[0] == 'q' ? 1 : 0, t.index = g_where.back() - '1';
        p.bag->things = {t};
        return true;
    };
    d.act = [](const vhbag::Did& did) {
        g_bagDid.push_back(did);
        if (did.verb == "move") g_where = did.to;
        return did.verb == "main" ? vhbag::Answer{"Not hungry", false} : vhbag::Answer{};
    };
    d.closed = [](int why) { g_closed.push_back(why); };
    return d;
}
static const vhbag::Thing* bagThing() {
    const auto& all = g_s.bag().page().things;
    return all.empty() ? nullptr : &all.front();
}
static void rawKey(int vk) {
    run(0.3f);
    Input in;
    in.raw = {{vk, false, false, false, {}}};
    tick(0.01f, in);
}
static void theInventory() {
    const auto again = [](bool hidden = true) { fresh(), g_bagDid.clear(), g_where = "pockets:1", g_s.add(inventory(hidden)); };
    again(), g_now.on[SHOPS] = g_now.on[MACHINES] = g_now.on[PLACES] = false;
    expect(open("m:bag") && bagThing(), "the switches for shops and places are not its own");
    g_now.all = false, tick();
    expect(!g_s.up() && g_closed == std::vector<int>{OFF}, "the switch for all of them is");
    // the police
    again(), g_now.wanted = "you are wanted", g_now.seen = true;
    expect(!open("m:bag") && g_why == "you are wanted", "seen by an officer: it does not open");
    g_now.seen = false;
    expect(open("m:bag"), "wanted, and nobody sees the player: it opens");
    run(2.f);
    expect(g_s.up(), "and stays");
    g_now.seen = true, tick();
    expect(!g_s.up() && !g_s.blocks() && g_closed == std::vector<int>{DANGER}, "seen: gone within one frame, and the game has its keys");
    again(false), g_now.wanted = "you are wanted", g_now.seen = false;
    expect(!open("m:bag"), "a mod that did not ask for it: closed as every other one");
    again(), g_s.add(simple("m:own", MACHINE)), g_now.wanted = "you are wanted", g_now.seen = false;
    expect(!open("m:own") && g_why == "you are wanted", "the exception is for the inventory only");
    g_now.wanted = nullptr;
    expect(open("m:own"), "without stars the others open");
    g_now.wanted = "you are wanted", tick();
    expect(!g_s.up(), "and close with the first star, seen or not");
    // every end, with a thing in the hand
    const struct { const char* what; std::function<void()> on; int why; } ends[] = {
        {"the emergency file", [] { g_now.emergency = true; }, OFF}, {"our menu", [] { g_now.menu = true; }, CLOSED}, {"a mission", [] { g_now.mission = true; }, MISSION},
        {"danger", [] { g_now.danger = "you are hurt"; }, DANGER}, {"a question of the game", [] { g_now.question = true; }, SCENE}, {"a scene, a load, a death", [] { g_now.scene = "the game is loading"; }, SCENE},
        {"another window in front", [] { g_now.front = false; }, CLOSED}, {"the mod is gone", [] { g_s.drop("m:bag"); }, -1}};
    for (const auto& e : ends) for (const bool drag : {false, true}) {
        again();
        expect(open("m:bag"), "it is open");
        run(0.4f);
        if (drag) {
            const vhbag::Spot* from = nullptr;
            for (const vhbag::Spot& s : g_s.bag().shape().spots) if (!from && s.what == vhbag::P_SLOT) from = &s;
            Input in;
            in.known = true, in.mx = from->at.x + 40.f, in.my = from->at.y + 40.f, in.click = in.down = true, tick(0.02f, in);
            in.click = false, in.mx += 150.f, tick(0.02f, in), tick(0.02f, in);
            expect(g_s.bag().dragging(), "a thing is being dragged");
        } else rawKey(VK_SPACE);
        expect(g_s.bag().held().there(), "a thing is in the hand");
        e.on(), tick(0.02f);
        expect(!g_s.up() && !g_s.blocks() && g_bagDid.empty() && g_where == "pockets:1", std::string("gone within one frame, nothing was moved, the game has its keys: ") + e.what);
        expect(e.why < 0 ? g_closed.empty() : g_closed == std::vector<int>{e.why}, std::string("told once: ") + e.what);
        if (e.why < 0) continue;
        g_now.emergency = g_now.menu = g_now.mission = g_now.question = false, g_now.danger = g_now.scene = nullptr, g_now.front = true;
        expect(open("m:bag") && !g_s.bag().held().there() && !g_s.bag().dragging(), std::string("opened again: the hand is empty: ") + e.what);
    }
    // what the player does
    again(), open("m:bag"), rawKey('3');
    expect(g_bagDid.size() == 1 && g_bagDid[0].verb == "move" && g_bagDid[0].id == "1" && g_bagDid[0].to == "quick:3" && bagThing()->place == 1 && bagThing()->index == 2, "a key: the mod is asked, and its new page is shown at once");
    rawKey(VK_RETURN);
    expect(g_bagDid.size() == 2 && g_bagDid[1].verb == "main", "Enter: what one does with it");
    rawKey(VK_ESCAPE), run(0.3f);
    expect(!g_s.up() && g_closed == std::vector<int>{CLOSED}, "Esc leaves");
    again(), g_s.add([] { Def d = inventory(true); d.act = [](const vhbag::Did&) { g_s.drop("m:bag"); return vhbag::Answer{"gone"}; }; return d; }()), open("m:bag"), rawKey(VK_RETURN), run(0.3f);
    expect(!g_s.up() && !g_s.blocks(), "a mod that ends inside of its own act: nothing hangs");
    again(), g_s.add([] { Def d = inventory(true); d.fill = [](const std::string&, Page&) { return false; }; return d; }());
    expect(!open("m:bag") || (run(3.f), true), "a page that cannot be had"), run(3.f);
    expect(!g_s.blocks() || g_s.up(), "never blocks without a window");
}

static void dragging() {
    fresh();
    std::vector<std::string> order{"one", "two", "three", "four"};
    Def d = simple("m:film", SHELF);
    d.fill = [&](const std::string&, Page& p) {
        Item a;
        a.text = "Make it", a.act = 1, p.items.push_back(a);
        for (size_t i = 0; i < order.size(); ++i) a = {}, a.text = order[i], a.act = static_cast<int>(i) + 2, a.moves = true, p.items.push_back(a);
        return true;
    };
    int chosen = 0;
    d.press = [&](int did, int index, int value) {
        if (did == D_ITEM) chosen = index;
        if (did == D_MOVE) { const std::string s = order[static_cast<size_t>(index - 2)]; order.erase(order.begin() + index - 2), order.insert(order.begin() + value - 1, s); }
        return std::string();
    };
    g_s.add(d);
    expect(open("m:film"), "the panel with a list to sort opens");
    run(0.5f);
    const auto at = [](int i) { const Spot* const s = spot(S_ITEM, i); return s ? s->at : Box{}; };
    const auto hold = [&](const Box& b, float dx, bool down, bool click) { Input in; in.mx = b.x + b.w / 2 + dx, in.my = b.y + b.h / 2, in.down = down, in.click = click, in.known = true; tick(0.02f, in); };
    hold(at(1), 0, false, false), hold(at(1), 0, true, true), hold(at(1), 20, true, false), hold(at(3), 0, true, false);
    expect(g_s.drag().index == 1 && g_s.drag().over == 3, "pulled over another one: it says where it would go");
    hold(at(3), 0, false, false);
    expect(order == std::vector<std::string>{"two", "three", "one", "four"} && !chosen, "let go: it has that place, and nothing was chosen");
    run(0.5f);
    hold(at(2), 0, false, false), hold(at(2), 0, true, true), hold(at(2), 2, false, false);
    expect(chosen == 3, "pressed and let go at the same place: chosen as ever");
    run(0.5f);
    hold(at(1), 0, false, false), hold(at(1), 0, true, true), hold(at(0), 0, true, false), hold(at(0), 0, false, false);
    expect(order.front() == "two", "over something that does not move: nothing");
}
int main(int argc, char** argv) {
    for (const int window : {W_CARD, W_STRIP, W_FULL}) {  // none of this depends on how large the window is
        g_window = window, g_part = window == W_CARD ? "in a card: " : window == W_STRIP ? "in a strip: " : "";
        whenItMayOpen();
        whenItGoes();
        leaving();
        aModThatDies();
        pagesAndQuestions();
        groupsThatArePages();
    }
    theInventory();
    aWordOrPapers();
    shelf();
    barePages();
    theOtherLooks();
    aHall();
    hallShinesThrough();
    whichWindow();
    dragging();
    keysInSmallOnes();
    colours();
    todaysPage();
    nothingAndTime();
    questionsOfABundle();
    if (argc > 1) looks(argv[1]), smallLooks(argv[1]);
    std::printf("screenstest: %d checks, %d failed\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
