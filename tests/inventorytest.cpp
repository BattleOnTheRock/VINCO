// The inventory's window (menu/bag_core.h, bag_look.h) without the game: what fits where, dragging and everything that can come between,
// the keys, the pad, the search, the questions; 20,000 presses at random, after which nothing is lost; then the drawing in every size,
// language and colour: nothing beside the picture, nothing cut, only shapes the overlay can fill.
// Usage: inventorytest <source folder>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/bag_look.h"
#include "../menu/theme.h"
#include "../tools/inventory_sample.h"

#include <cstdio>
#include <random>
#include <set>

using namespace vhbag;
static int g_bad = 0, g_all = 0;
static void expect(bool ok, const std::string& what) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL  %s\n", what.c_str());
}

// ---- a window with the sample's mod behind it
static Window g_w;
static sample::Mod g_mod;
static uint64_t g_now = 1000;
static std::vector<Did> g_did;
static bool g_mute = false;  // the mod does not answer
static void tick(const Window::Input& in = {}, float dt = 0.02f) {
    g_w.input(in, dt, g_now += static_cast<uint64_t>(dt * 1000.f));
    for (const Did& d : g_w.took()) {
        g_did.push_back(d);
        if (g_mute) continue;
        const Answer a = g_mod.does(d);
        g_w.answered(a, d), g_w.take(g_mod.page());
    }
}
static void fresh(bool full = false) {
    g_mod = {}, g_did.clear(), g_mute = false;
    full ? g_mod.full() : g_mod.normal();
    g_w.begin(), g_w.take(g_mod.page());
}
static void press(int vk, const std::string& text = {}, bool ctrl = false) { Window::Input in; in.keys = {{vk, false, false, ctrl, text}}; tick(in); }
static void typed(const char* s) { for (; *s; ++s) press(*s, std::string(1, *s)); }
static Slot at(const char* name) { return g_w.slotNamed(name); }
static const Thing* thing(const char* name) { return g_w.thing(at(name)); }
static std::string kindAt(const char* name) { const Thing* const t = thing(name); return t ? t->name : ""; }
static const Spot* spotOf(const Slot& s) { for (const Spot& p : g_w.shape().spots) if (p.what == P_SLOT && p.slot == s) return &p; return nullptr; }
static const Spot* spotOf(int what, int n = -9) { for (const Spot& p : g_w.shape().spots) if (p.what == what && (n == -9 || p.slot.index == n)) return &p; return nullptr; }
struct Hand {  // the mouse
    float x = 900.f, y = 40.f;
    bool shift = false, ctrl = false;
    Window::Input in(bool click, bool down, bool right = false) const { Window::Input i; i.mx = x, i.my = y, i.click = click, i.down = down, i.right = right, i.shift = shift, i.ctrl = ctrl; return i; }
    void go(const Spot* s) { if (s) x = s->at.x + s->at.w / 2, y = s->at.y + s->at.h / 2; else expect(false, "there is something to point at"); }
    void click() { tick(in(false, false)), tick(in(true, true)), tick(in(false, false)); }
    void rightClick() { tick(in(false, false)), tick(in(false, false, true)); }
    void take(const char* from) { go(spotOf(at(from))), tick(in(false, false)), tick(in(true, true)); }
    void over(const char* to) { go(spotOf(at(to))), tick(in(false, true)); }
    void let() { tick(in(false, false)); }
    void drag(const char* from, const char* to) { take(from), over(to), let(); }
};
static std::map<std::string, int> totals() { std::map<std::string, int> t; for (const auto& o : g_mod.own) t[o.kind] += o.n; return t; }

// ---- what fits where
static void whatFits() {
    fresh();
    const Thing smg = *thing("pack:1"), rifle = *thing("quick:2"), pistol = *thing("quick:1"), gauze = *thing("pockets:1"), bat = *thing("quick:4");
    const auto no = [](const Thing& t, const char* to, int n = 0) { return g_w.refuse(t, at(to), n ? n : t.n); };
    expect(no(smg, "pockets:4") && std::string(no(smg, "pockets:4")).find("backpack") != std::string::npos, "something medium does not go into a pocket, and it says where it does");
    expect(!no(smg, "pack:4"), "but into the backpack");
    expect(no(rifle, "pack:4") && std::string(no(rifle, "pack:4")).find("2 or 3") != std::string::npos, "a long gun goes nowhere but places 2 and 3");
    expect(!no(rifle, "quick:3") && no(rifle, "quick:1") && no(rifle, "quick:4") && no(rifle, "quick:5"), "a long gun at the quick places");
    expect(!no(gauze, "quick:5") && no(gauze, "quick:1") && no(gauze, "quick:2"), "small things go to 5 and 6 only");
    expect(!no(bat, "pack:4") && no(bat, "quick:3"), "a bat goes to 4 or into the backpack");
    expect(!no(pistol, "pack:1"), "a pistol and a submachine gun change places");
    expect(no(pistol, "quick:4"), "a pistol is no bat");
    expect(no(gauze, "pack:1"), "no change of places when the other one does not fit back");
    expect(!no(gauze, "quick:6"), "bandages come to bandages");
    expect(no(gauze, "pockets:2", 2), "half a pile changes places with nothing");
    expect(no(gauze, "pockets:13") && no(gauze, "quick:7") && no(gauze, "nowhere:1"), "there is no place 13, 7 or nowhere");
    g_mod.ground = true, g_w.take(g_mod.page());
    expect(!no(rifle, "ground:2"), "the ground takes a rifle");
    // an outfit takes two places side by side (plan 34)
    g_mod.own.push_back({"suit1", "suit", 1, 9, 1, -1}), g_w.take(g_mod.page());
    expect(g_w.thing(at("pack:10")) && g_w.thing(at("pack:10")) == g_w.thing(at("pack:11")) && !g_w.thing(at("pack:12")), "a large thing lies in two places");
    const Thing suit = *thing("pack:10");
    expect(!no(suit, "pack:11") && no(suit, "pack:12") && no(suit, "pack:3") && no(suit, "pockets:4"), "and needs two free ones side by side");
    expect(g_w.usedOnYou() == 9 + 8 + 2, "it counts as two");
    g_w.look(at("pack:11")), press(0x2E);
    expect(g_w.asks() == Window::DROP && g_w.askedOf() == at("pack:10"), "its second place stands for the thing itself");
    press(0x1B);
}

// ---- the mouse
static void byMouse() {
    fresh();
    Hand m;
    const auto before = totals();
    m.drag("pockets:1", "pockets:4");
    expect(kindAt("pockets:4") == "Bandage" && kindAt("pockets:1").empty(), "dragged to an empty place");
    expect(g_did.size() == 1 && g_did[0].verb == "move" && g_did[0].to == "pockets:4" && g_did[0].n == 4, "the mod heard it once");
    m.drag("pockets:4", "quick:6");
    expect(thing("quick:6")->n == 10 && kindAt("pockets:4").empty(), "onto a pile of the same: one pile");
    m.drag("pack:1", "pockets:4");
    expect(kindAt("pack:1") == "Vom Feuer VF5" && g_w.saidTone() == Window::BAD && !g_w.said().empty() && g_did.size() == 2, "what does not fit stays, and it says why");
    m.drag("quick:1", "pack:1");
    expect(kindAt("pack:1") == "Klose K17" && kindAt("quick:1") == "Vom Feuer VF5", "two that change places");
    // pressed and let go without moving: nothing; twice: it is used
    m.go(spotOf(at("pockets:2"))), m.click();
    expect(g_did.size() == 3 && g_w.focus() == at("pockets:2"), "one click only chooses");
    m.click();
    expect(g_did.size() == 4 && g_did.back().verb == "main", "a double click does what the large button does");
    expect(g_mod.total("water") == before.at("water") - 1, "one of them");
    m.go(spotOf(P_MAIN)), m.click();
    expect(g_did.size() == 5 && g_did.back().verb == "main", "and so does the button");
    // shift splits
    m.shift = true, m.drag("pockets:3", "pockets:1"), m.shift = false;
    expect(g_w.asks() == Window::SPLIT && g_w.amount() == 3 && g_did.size() == 5, "with shift it asks how many");
    m.go(spotOf(P_LESS)), m.click(), m.go(spotOf(P_YES)), m.click();
    expect(thing("pockets:1") && thing("pockets:1")->n == 2 && thing("pockets:3")->n == 3 && g_mod.total("bar") == before.at("bar"), "two there, three here");
    // beside the window
    m.take("pockets:1"), m.x = 300.f, m.y = 500.f, tick(m.in(false, true)), m.let();
    expect(g_w.asks() == Window::DROP && !g_w.yes(), "let go beside the window: it asks, and starts on Cancel");
    m.go(spotOf(P_NO)), m.click();
    expect(g_w.asks() == Window::NOTHING && thing("pockets:1"), "Cancel: it is still there");
    m.take("pockets:1"), m.x = 1100.f, m.y = kCardY + 30.f, tick(m.in(false, true)), m.let();
    expect(g_w.asks() == Window::NOTHING && thing("pockets:1"), "let go on the head of the window: nothing");
    m.take("pack:7"), m.x = 300.f, m.y = 500.f, tick(m.in(false, true)), m.let();
    expect(g_w.asks() == Window::NOTHING && g_w.said().find("story") != std::string::npos, "what belongs to a story cannot be dropped");
    // the right button
    m.go(spotOf(at("pockets:8"))), m.rightClick();
    expect(g_w.menuOpen() && g_w.menuOf() == at("pockets:8"), "the right button: its menu");
    int split = -1;
    for (size_t i = 0; i < g_w.menuLines().size(); ++i) if (g_w.menuLines()[i].id == "split") split = static_cast<int>(i);
    m.go(spotOf(P_LINE, split)), m.click();
    expect(!g_w.menuOpen() && g_w.asks() == Window::SPLIT, "a line of it");
    m.rightClick();
    expect(g_w.asks() == Window::NOTHING, "the right button puts a question away");
    m.go(spotOf(at("pockets:8"))), m.rightClick(), m.x = kCardX + 600.f, m.y = kCardY + 700.f, m.go(spotOf(at("quick:4"))), m.click();
    expect(!g_w.menuOpen() && g_w.focus() == at("quick:4"), "a click beside the menu closes it and counts for what is there");
    m.go(spotOf(P_TAB, 2)), m.click();
    expect(g_w.tab() == 2 && g_w.thing(g_w.focus())->tab == "food", "a section: to its first thing");
    m.go(spotOf(P_TAB, 0)), m.click();
    m.go(spotOf(P_SEARCH)), m.click(), typed("wat");
    expect(g_w.query() == "wat" && g_w.typing(), "a click into the search, and it writes");
    Window::Input none;
    none.wheel = 0, tick(none);
    press(0x1B);
    expect(!g_w.typing() && g_w.query().empty(), "Esc clears it");
}

// ---- what can come between while the mouse holds something
static void letGoOfIt() {
    Hand m;
    const auto held = [&] { fresh(), m = {}, m.take("pockets:1"), m.over("pockets:4"); expect(g_w.dragging(), "it is on its way"); };
    const auto same = [&](const char* what) { m.let(), tick(); expect(!g_w.dragging() && !g_w.held().there() && kindAt("pockets:1") == "Bandage" && kindAt("pockets:4").empty() && g_did.empty(), what); };
    held();
    Window::Input away = m.in(false, true);
    away.front = false, tick(away);
    same("the game is not in front any more: it stays where it was");
    held();
    Window::Input unknown;
    unknown.down = true, tick(unknown);
    same("the pointer is not known any more: the same");
    held(), press(0x1B);
    expect(!g_w.wantsOut(), "Esc while dragging does not close the window");
    same("it puts the thing back");
    held(), g_mod.own.erase(g_mod.own.begin()), g_w.take(g_mod.page());
    expect(!g_w.dragging() && !g_w.held().there(), "the thing itself is gone: the pointer is empty");
    m.let();
    expect(g_did.empty(), "and nothing is asked of the mod");
    held(), std::swap(g_mod.own[0].index, g_mod.own[4].index), g_w.take(g_mod.page());
    expect(g_w.dragging() && g_w.thing(g_w.held())->name == "Bandage", "it lies elsewhere now: the pointer still holds the same thing");
    m.go(spotOf(at("pockets:4"))), tick(m.in(false, true)), m.let();
    expect(kindAt("pockets:4") == "Bandage", "and it goes where it is let go");
    held(), press('T'), press(0x2E), press(0x0D);
    expect(g_did.empty() && g_w.asks() == Window::NOTHING, "keys do nothing else meanwhile");
    held(), g_w.begin(), g_w.take(g_mod.page());
    same("the window closes and opens: nothing has happened");
    // the mod does not answer, or says no
    held(), g_mute = true, m.let();
    expect(g_did.size() == 1 && kindAt("pockets:1") == "Bandage" && !g_w.dragging(), "no answer: it is shown where the mod says it is");
    fresh(), g_mod.locked = "Not now", g_w.take(g_mod.page()), m.drag("pockets:1", "pockets:4"), press('R'), press(0x2E);
    expect(g_did.empty() && g_w.said() == "Not now" && g_w.asks() == Window::NOTHING, "only to be looked at: nothing goes to the mod");
}

// ---- keys and pad
static void byKeys() {
    fresh();
    expect(g_w.focus() == at("pockets:1"), "it begins with the first thing");
    press('D'), press(0x28);
    expect(g_w.focus() == at("pockets:8"), "right and down");
    press(0x26), press(0x25), press(0x20);
    expect(g_w.held() == at("pockets:1"), "Space takes it");
    press(0x27), press(0x27), press(0x27), press(0x20);
    expect(kindAt("pockets:4") == "Bandage" && !g_w.held().there(), "and puts it down");
    press(0x20), press(0x25), press(0x1B);
    expect(g_w.focus() == at("pockets:4") && !g_w.held().there() && !g_w.wantsOut(), "Esc puts it back and stays");
    press('5');
    expect(kindAt("quick:5") == "Bandage" && kindAt("pockets:4") == "Flares", "a digit: to that quick place, and what was there comes back");
    g_w.look(at("quick:1")), press('2');
    expect(kindAt("quick:1") == "Klose K17" && g_w.saidTone() == Window::BAD, "not everything goes everywhere");
    g_w.look(at("pockets:8")), press('T');
    expect(g_w.asks() == Window::SPLIT && g_w.amount() == 3, "T splits");
    press(0x27), press(0x27), press(0x27), press(0x27);
    expect(g_w.amount() == 6, "not more than there are");
    press(0x25), press(0x25), press(0x0D);
    expect(thing("pockets:8")->n == 2 && g_mod.total("pills") == 6, "four of them beside it");
    press(0x2E);
    expect(g_w.asks() == Window::DROP && !g_w.yes(), "Del asks first");
    press(0x0D);
    expect(g_w.asks() == Window::NOTHING && g_mod.total("pills") == 6, "Enter on Cancel: nothing");
    press(0x2E), press(0x27), press(0x0D);
    expect(g_mod.total("pills") < 6, "to the right and Enter: dropped");
    press('R');
    expect(g_did.back().verb == "sort", "R sorts");
    press('E');
    expect(g_w.tab() == 1, "E: the next section");
    {
        bool own = !g_w.shape().spots.empty(), any = false;
        for (const Spot& s : g_w.shape().spots) if (s.what == P_SLOT) { const Thing* const t = g_w.thing(s.slot); if (t && g_mod.page().places[static_cast<size_t>(s.slot.place)].id != "quick") any = true, own = own && t->tab == g_mod.page().tabs[1].id; }
        expect(own && any, "a section shows only what belongs to it");
    }
    press('Q'), press('Q');
    expect(g_w.tab() == 7, "Q: round to the last one");
    press('Q'), press('Q'), press('Q'), press('Q');
    expect(g_w.tab() == 3 && g_w.shape().list && g_w.row(g_w.focus()), "the keys are a list");
    press(0x28), press(0x0D);
    expect(g_did.back().verb == "row" && g_did.back().act == "do" && g_did.back().id == "2" && g_did.back().to == "keys", "Enter on a key: what its button says");
    press('M');
    expect(g_w.menuOpen() && g_w.menuLines().size() == 1, "its menu");
    press(0x1B), press(0x1B);
    expect(g_w.wantsOut(), "Esc closes one after the other, then the window");
    fresh(), press('/', "/"), typed("ammu");
    expect(g_w.query() == "ammu" && g_w.thing(g_w.focus())->tab == "guns", "the search finds by kind, too, and goes there");
    press(0x0D);
    expect(!g_w.typing() && g_w.query() == "ammu", "Enter ends typing, the search stays");
    press(0x1B);
    expect(g_w.query().empty() && !g_w.wantsOut(), "Esc clears it first");
    press('F', "", true), typed("012345678901234567890123456789012345678901234567");
    expect(g_w.query().size() <= 36, "a search has an end");
    press(0x08);
    expect(g_w.query().size() == 35, "and Backspace takes one away");
    // the pad
    fresh(), press(0xCE), press(0xCE);
    expect(g_w.byPad() && g_w.focus() == at("pockets:3"), "the pad's cross");
    press(0xC3);
    expect(g_w.menuOpen(), "A: what can be done with it");
    bool sorts = false;
    for (const MenuLine& l : g_w.menuLines()) sorts = sorts || l.id == "sort";
    expect(sorts, "sorting is in there, too");
    press(0xC4), press(0xC5), press(0xCE), press(0xC5);
    expect(kindAt("pockets:4") == "Snack bar", "X takes and puts down");
    press(0xC6);
    expect(g_did.back().verb == "main", "Y does what the button does while nothing else is within reach");
    press(0xC8);
    expect(g_w.tab() == 7, "the shoulders turn the sections");
    press(0xC4);
    expect(g_w.wantsOut(), "B closes");
    // the other side
    fresh(), g_mod.ground = true, g_w.take(g_mod.page());
    expect(g_w.shape().second, "something lies here");
    press('Y');
    expect(kindAt("ground:2") == "Bandage", "Y: over to the other side");
    g_w.look(at("ground:3")), press('Y');
    expect(thing("ground:3")->n == 2 && thing("pockets:2")->n == 6 && g_mod.total("water") == 8, "and back, onto the pile there, as many as fit");
    g_w.look(at("ground:3")), press('Y');
    expect(kindAt("ground:3").empty() && g_mod.total("water") == 8, "and the rest to a place of its own");
    fresh(true), g_mod.ground = true, g_w.take(g_mod.page()), g_w.look(at("ground:1")), press('Y');
    expect(kindAt("ground:1") == "Old film reel" || g_mod.total("film") == 5, "full pockets lose nothing");
}

static void tooMuch() {
    fresh(true);
    expect(g_w.usedOnYou() == 26 && g_w.slotsOnYou() == 24, "over the limit it is all still there");
    expect(g_w.tooMuch(at("pack:13")) && !g_w.tooMuch(at("pack:12")), "and what is too much says so");
    for (int i = 0; i < 6; ++i) press(0x28);
    expect(spotOf(g_w.focus()), "the keys bring it into view");
    Hand m;
    g_w.look(at("pack:13"));
    m.drag("pack:13", "pack:14");
    expect(g_w.saidTone() == Window::BAD, "nobody puts more on top of too much");
    const auto before = totals();
    press('R');
    expect(totals() == before && g_w.saidTone() == Window::BAD, "sorting that cannot work changes nothing");
}

// ---- anything at all, in any order
static void atRandom() {
    fresh();
    std::mt19937 dice(33);
    const auto roll = [&](int n) { return static_cast<int>(dice() % static_cast<unsigned>(n)); };
    static const int keys[] = {0x25, 0x26, 0x27, 0x28, 0x20, 0x20, 0x20, 'T', 'R', 'Y', 'M', 'Q', 'E', '1', '2', '3', '4', '5', '6', 0x0D, 0x1B, 0xC3, 0xC5, 0xC6, 0xCE, 0xCC};
    auto have = totals();
    int moved = 0, lost = 0, stray = 0;
    Hand m;
    bool down = false;
    for (int i = 0; i < 20000; ++i) {
        const size_t before = g_did.size();
        if (i % 700 == 0) g_mod.ground = !g_mod.ground, g_w.take(g_mod.page());
        if (roll(3)) press(keys[roll(static_cast<int>(std::size(keys)))]);
        else {
            const auto& all = g_w.shape().spots;
            if (roll(8)) m.go(&all[static_cast<size_t>(roll(static_cast<int>(all.size())))]);
            else m.x = static_cast<float>(roll(1920)), m.y = static_cast<float>(roll(1080));
            m.shift = roll(6) == 0, m.ctrl = roll(9) == 0;
            const bool was = down;
            down = roll(2) == 0;
            Window::Input in = m.in(down && !was, down, !down && roll(9) == 0);
            in.wheel = roll(12) ? 0 : roll(2) ? 1 : -1, in.front = roll(60) != 0;
            tick(in);
        }
        for (size_t k = before; k < g_did.size(); ++k) moved += g_did[k].verb == "move";
        const auto now = totals();
        std::map<std::string, int> used;
        for (size_t k = before; k < g_did.size(); ++k) if (g_did[k].verb == "main" || g_did[k].verb == "drop") used["any"] = 1;
        if (now != have && used.empty()) ++lost;
        have = now;
        std::set<std::pair<int, int>> places;
        for (const auto& o : g_mod.own) if (!places.insert({o.place, o.index}).second) ++stray;
        if (g_w.wantsOut() || g_mod.own.size() < 8) fresh(), have = totals(), down = false;
    }
    expect(moved > 500, "a good many things were moved: " + std::to_string(moved));
    expect(lost == 0, "nothing was lost or doubled by it: " + std::to_string(lost));
    expect(stray == 0, "and no two things in one place");
}

// ---- how it looks
static int g_out = 0, g_cuts = 0, g_bent = 0, g_many = 0, g_shapes = 0, g_tiny = 0;
static float g_wide = 16.f / 9.f, g_tall = 1080.f;
static std::set<std::string> g_words, g_untold;
static void seen(float x, float y) { if (x < -0.0005f || x > 1.0005f || y < -0.0005f || y > 1.0005f) ++g_out; }
static void dRect(float x, float y, float w, float h, uint32_t) { ++g_shapes, seen(x, y), seen(x + w, y + h); }
static void dPoly(const float* p, int n, uint32_t) {
    ++g_shapes;
    if (n > 32) ++g_many;
    if (n == 32) return;  // half of a ring: the overlay fills that one as a strip
    float turn = 0.f;
    for (int i = 0; i < n; ++i) {
        seen(p[2 * i], p[2 * i + 1]);
        const float *a = p + 2 * i, *b = p + 2 * ((i + 1) % n), *c = p + 2 * ((i + 2) % n);
        const float k = ((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])) * g_wide * g_tall * g_tall;  // px * px
        if (std::fabs(k) < 0.6f) continue;
        if (turn != 0.f && (k > 0.f) != (turn > 0.f)) { ++g_bent; break; }
        turn = k;
    }
}
static void dText(const char* s, float x, float y, float size, uint32_t, int align) {
    const float w = vhlaunchui::textWidth(s, size) * (16.f / 9.f) / g_wide;
    x -= align == 1 ? w / 2 : align == 2 ? w : 0.f;
    if (x < -0.001f || x + w > 1.001f || y < -0.001f || y + size > 1.02f) ++g_out;
    if (size * g_tall < 11.5f) ++g_tiny;
    g_words.insert(s);
}
static bool overlaps(const Box& a, const Box& b) { return a.w > 0 && b.w > 0 && a.x + 0.5f < b.x + b.w && b.x + 0.5f < a.x + a.w && a.y + 0.5f < b.y + b.h && b.y + 0.5f < a.y + a.h; }

// The sections with cards: each thing once under its heading, the quick places too, and every one of them can be reached with the keys and the wheel.
static void inSections() {
    fresh(false);
    g_mod.today = true, g_w.take(g_mod.page());
    const size_t all = g_mod.page().things.size();
    for (int tab = 0; tab < 7; ++tab) {
        g_w.tabTo(tab);
        const Field& f = g_w.shape().own;
        const std::string id = g_mod.page().tabs[static_cast<size_t>(tab)].id;
        size_t wanted = 0, there = 0;
        for (const Thing& t : g_mod.page().things) wanted += id == kEverything || t.tab == id;
        std::set<std::pair<int, int>> once;
        for (const auto& row : f.rows) for (const Slot& s : row) ++there, once.insert({s.place, s.index});
        expect(f.cards && there == wanted && once.size() == there, "section " + id + ": each thing once, " + std::to_string(there) + " of " + std::to_string(wanted));
        int counted = 0;
        std::set<std::string> heads;
        for (const auto& [words, n] : f.titles) counted += n, heads.insert(words);
        expect(counted == static_cast<int>(there) && heads.size() == f.titles.size(), "section " + id + ": a heading stands once and counts right");
        if (id != kEverything) continue;
        expect(there == all, "All: really all of them");
        std::set<std::pair<int, int>> been;
        for (size_t i = 0; i < 2 * all; ++i) {
            for (int k = 0; k < 3; ++k) been.insert({g_w.focus().place, g_w.focus().index}), press(0x27);
            for (int k = 0; k < 3; ++k) press(0x25), been.insert({g_w.focus().place, g_w.focus().index});
            press(0x28);
        }
        expect(been.size() >= there, "All: the arrows come to every card, " + std::to_string(been.size()) + " of " + std::to_string(there));
        Window::Input down;
        down.wheel = -1, down.mx = f.at.x + 40.f, down.my = f.at.y + 4.f;
        for (size_t i = 0; i < all; ++i) tick(down);
        expect(f.first == f.furthest(), "All: the wheel comes to the end");
    }
    g_mod.today = false;
}
static void howItLooks() {
    struct Screen { const char* name; float wide, tall; };
    static const Screen screens[] = {{"1280 x 720", 16.f / 9.f, 720.f}, {"1920 x 1080", 16.f / 9.f, 1080.f}, {"2560 x 1440", 16.f / 9.f, 1440.f}, {"3840 x 2160", 16.f / 9.f, 2160.f}, {"3440 x 1440", 3440.f / 1440.f, 1440.f}, {"1920 x 1200", 1.6f, 1200.f}};
    static const char* const scenes[] = {"normal", "full", "empty", "ground", "empty ground", "menu", "split", "drop", "drag yes", "drag no", "keys", "nothing found", "said", "pad", "long", "long keys", "locked", "today all", "today guns", "today food", "today health", "today places", "today ground"};
    int most = 0;
    for (int lang = 0; lang < 3; ++lang)
        for (const float size : {0.9f, 1.f, 1.15f, 1.3f})
            for (const Screen& s : screens)
                for (const char* const name : scenes) {
                    const std::string scene = name, where = scene + ", language " + std::to_string(lang) + ", " + s.name + ", letters " + std::to_string(size).substr(0, 4);
                    vhlang::current() = lang;
                    fresh(scene == "full");
                    const bool pad = scene == "pad";
                    if (scene == "empty" || scene == "empty ground") g_mod.own.clear();
                    g_mod.ground = scene.find("ground") != std::string::npos || scene == "drag no", g_mod.longest = scene.rfind("long", 0) == 0;
                    if (scene == "locked") g_mod.locked = "In a mission the game's own wheel applies. Your things stay where they are.";
                    g_mod.today = scene.rfind("today", 0) == 0;
                    g_w.take(g_mod.page());
                    if (pad) press(0xCE);
                    if (g_mod.today) g_w.tabTo(scene == "today guns" ? 1 : scene == "today food" ? 2 : scene == "today health" ? 3 : scene == "today places" ? 9 : 0);
                    if (scene == "menu") g_w.look(at("pack:7")), press('M');
                    if (scene == "split") press('T');
                    if (scene == "drop") press(0x2E);
                    if (scene == "keys" || scene == "long keys") g_w.tabTo(3);
                    if (scene == "nothing found") g_w.tabTo(3), g_w.search("zzz");
                    if (scene == "said") g_w.look(at("pack:7")), press(0x2E);
                    if (scene == "locked") press('R');
                    Hand m;
                    if (scene == "drag yes") m.take("pockets:1"), m.over("pockets:4"), tick(m.in(false, true));
                    if (scene == "drag no") m.take("pack:1"), m.over("pockets:4"), tick(m.in(false, true));
                    g_wide = s.wide, g_tall = s.tall, g_out = g_cuts = g_bent = g_many = g_shapes = g_tiny = 0, g_words.clear();
                    Window::Input still = m.in(false, true);
                    if (scene.rfind("drag", 0) != 0) still = {};
                    g_w.input(still, 1.f, g_now += 1000);
                    if (scene == "said") g_w.answered({"This belongs to a story or a job. It cannot be dropped", false}, {});
                    const vhlaunchui::Canvas window{dRect, dPoly, dText, nullptr, false, &g_cuts};
                    const vhlaunchui::Fitting fit(window, bagFit(s.wide, size));
                    paintBag(fit.fitted, g_w, true, vhtheme::colour, 0.3f, true, nullptr);
                    most = std::max(most, g_shapes);
                    expect(g_out == 0, where + ": " + std::to_string(g_out) + " things beside the picture");
                    expect(g_bent == 0, where + ": " + std::to_string(g_bent) + " shapes the overlay cannot fill");
                    expect(g_many == 0, where + ": " + std::to_string(g_many) + " shapes with too many corners");
                    expect(g_tiny == 0 || g_mod.longest, where + ": " + std::to_string(g_tiny) + " words too small");
                    if (!g_mod.longest) expect(g_cuts == 0, where + ": " + std::to_string(g_cuts) + " texts cut");
                    if (s.tall != 1080.f || size != 1.f) continue;
                    const auto& all = g_w.shape().spots;
                    for (size_t a = 0; a < all.size(); ++a)
                        for (size_t b = a + 1; b < all.size(); ++b)
                            if (!g_w.menuOpen() && g_w.asks() == Window::NOTHING) expect(!overlaps(all[a].at, all[b].at), where + ": two things to choose on top of each other");
                    for (const Spot& p : all) expect(p.at.x >= kCardX && p.at.x + p.at.w <= kCardX + kCardW && p.at.y >= kCardY && p.at.y + p.at.h <= kCardY + kCardH, where + ": something to choose beside the card");
                    for (const std::string& word : g_words) if (lang && word.find_first_of("abcdefghijklmnopqrstuvwxyz") != std::string::npos) g_untold.insert(std::to_string(lang) + " " + word);
                }
    g_mod.today = false;
    vhlang::current() = 0;
    std::printf("  at most %d shapes in one picture\n", most);
}
// Every sentence of the window itself has its German and its Spanish.
static void inEveryLanguage() {
    static const char* const words[] = {"Inventory", "Search", "Quick place 1 to 6", "Take with you", "Other side", "Your pockets are empty", "What you find, buy or get appears here by itself.",
        "Too large for your pockets. It fits into the backpack", "Too long. It goes to quick place 2 or 3", "Too long to be carried in there", "This place is for something else", "There is no free place left",
        "What lies there does not fit where this one is", "Wait a moment, it is still on its way", "This belongs to a story or a job. It cannot be dropped", "Belongs to a story or a job", "Stolen: the police take it", "It cannot go there",
        "Compared with", "same", "One", "Half", "How many?", "Nothing found", "Nothing here has that in its name.", "Nothing chosen", "Point at a thing to see what it is.", "Drag something over, or press Y.", "Nothing in here yet",
        "Put here", "Section", "Quick place", "Anything small"};
    for (int lang = 1; lang < 3; ++lang) {
        vhlang::current() = lang;
        int none = 0;
        for (const char* const w : words) if (say(w) == w) ++none, std::printf("  no words in language %d: %s\n", lang, w);
        expect(none == 0, std::to_string(none) + " sentences of the window have no translation");
    }
    vhlang::current() = 0;
}

int main(int argc, char** argv) {
    if (argc > 1) vhlang::load(argv[1]);
    vhtheme::mode() = 0, vhtheme::look() = 0, vhtheme::skin() = 1;
    whatFits();
    byMouse();
    letGoOfIt();
    byKeys();
    tooMuch();
    atRandom();
    inSections();
    howItLooks();
    inEveryLanguage();
    if (argc > 2) for (const std::string& w : g_untold) std::printf("  %s\n", w.c_str());
    std::printf("%s: %d checks, %d wrong\n", g_bad ? "FAILED" : "ok", g_all, g_bad);
    return g_bad != 0;
}
