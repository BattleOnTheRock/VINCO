// Tests the notifications and dialogues without the game (menu/notes_core.h): queue, places, keys, answers, drawing.
// With the source folder as its argument the sample panels are also laid out in German and Spanish (no text may be cut).
// What it cannot see: the game, the real overlay, where a person really stands. Those need the game.
#include "../menu/events_core.h"
#include "../menu/notes_core.h"

#include <cstdio>

using namespace vhnote;

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}
struct Drawn { std::string text; float x, y, size; int align; };
static std::vector<Drawn> g_texts;
static int g_shapes = 0, g_cuts = 0;
static void cRect(float, float, float, float, uint32_t) { ++g_shapes; }
static void cPoly(const float*, int, uint32_t) { ++g_shapes; }
static void cText(const char* s, float x, float y, float size, uint32_t, int align) { g_texts.push_back({s, x, y, size, align}); }
static void cImage(int, float, float, float, float, float) {}
static const Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};
static bool drew(const std::string& s) {
    for (const auto& d : g_texts) if (d.text.find(s) != std::string::npos) return true;
    return false;
}
static void paint(Notes& n, const Scene& s) { g_texts.clear(); g_shapes = 0; n.draw(kCanvas, s); }
// Every text of the open question stands inside its panel.
static bool inside(const Notes& n) {
    const Box p = n.panel();
    for (const auto& d : g_texts)
        if (d.y * kH < p.y || (d.y + d.size) * kH > p.y + p.h || d.x * kW < p.x || d.x * kW > p.x + p.w) return false;
    return p.ok() && !g_texts.empty();
}
static void run(Notes& n, Scene s, float seconds, const Input& in = {}) {  // 60 frames a second
    s.dt = 1.f / 60.f;
    for (int i = 0; i < static_cast<int>(seconds * 60.f + 0.5f); ++i) n.tick(s, in);
}
static void press(Notes& n, Scene s, int key) { s.dt = 0.016f; Input in; in.keys = {key}; n.tick(s, in); }
static Note info(const std::string& t) { Note n; n.text = t; return n; }
static Note receipt(const std::string& t) { Note n; n.kind = RECEIPT, n.text = t; return n; }
static Note alarm(const std::string& t) { Note n; n.kind = ALARM, n.text = t; return n; }

struct Got { int times = 0; std::string id, why; };
static Ask talk(Got& g, int options = 3) {
    Ask a;
    a.name = "Marcus", a.text = "Hey. What is it?";
    for (int i = 0; i < options; ++i) a.options.push_back({"o" + std::to_string(i + 1), "Option " + std::to_string(i + 1), "", "", false});
    a.answer = [&g](const std::string& id, const std::string& why) { ++g.times, g.id = id, g.why = why; };
    return a;
}
static Scene person(float x, float y, float w = 190.f, float h = 300.f) {
    Scene s;
    s.person.seen = true, s.person.face = {x, y, w, h};
    return s;
}

static void notes() {
    {
        Notes n; Scene s;
        s.place = 3, s.size = 1.3f, s.still = true;
        n.add(info("News in the corner at the top right, long enough for two lines of text")), n.add(alarm("A warning that is so long that it reaches into the corner where the news are"));
        run(n, s, 0.5f), paint(n, s);
        float low = 0.f, high = 9999.f;
        for (const auto& d : g_texts) (d.x > 0.76f ? high : low) = d.x > 0.76f ? std::min(high, d.y * kH) : std::max(low, (d.y + d.size) * kH);
        check("news make room for a wide warning", high > low);
    }
    {
        Notes n; Scene s;
        n.add(receipt("One")), n.add(receipt("Two"));
        run(n, s, 0.1f), paint(n, s);
        check("a new receipt replaces the old one", n.notes().size() == 1 && drew("Two") && !drew("One"));
        run(n, s, 2.2f);
        check("a short receipt is gone after about two seconds", n.notes().empty());
        s.menu = true;
        n.add(receipt("In the menu")), run(n, s, 0.3f), paint(n, s);
        check("a receipt also shows with the menu open", drew("In the menu"));
        s.menuHead = true, paint(n, s);
        check("on a page it stands beside the title, over no row", drew("In the menu") && g_texts[0].y * kH > 80.f && (g_texts[0].y + g_texts[0].size) * kH < 150.f && g_texts[0].x * kW > 1300.f);
        s.menuHead = false, s.menuFloor = 580.f, paint(n, s);
        check("in a studio it stands above the shelf", (g_texts[0].y + g_texts[0].size) * kH < 580.f && std::fabs(g_texts[0].x * kW - 960.f) < 2.f);
        s.menuMid = 1078.f, s.menuFloor = 840.f, paint(n, s);
        check("in the wardrobe in its free middle", (g_texts[0].y + g_texts[0].size) * kH < 840.f && std::fabs(g_texts[0].x * kW - 1078.f) < 2.f);
    }
    {
        Notes n; Scene s;
        n.add(info("Same")), n.add(info("Same")), n.add(info("Same"));
        run(n, s, 0.1f), paint(n, s);
        check("equal messages are counted", n.notes().size() == 1 && n.notes()[0].count == 3 && drew("\xC3\x97 3"));
    }
    {
        Notes n; Scene s;
        for (int i = 0; i < 5; ++i) n.add(info("Number " + std::to_string(i)));
        run(n, s, 0.1f), paint(n, s);
        int on = 0;
        for (const auto& x : n.notes()) on += x.on;
        check("three messages at a time, the others wait", on == 3 && n.notes().size() == 5);
        check("they stand apart", [&] {
            std::vector<float> y;
            for (const auto& d : g_texts) y.push_back(d.y);
            std::sort(y.begin(), y.end());
            for (size_t i = 1; i < y.size(); ++i) if (y[i] - y[i - 1] < 0.03f) return false;
            return y.size() == 3;
        }());
        run(n, s, 20.f);
        check("all of them had their turn", n.notes().empty());
    }
    {
        Notes n; Scene s;
        check("the first alarm counts", n.add(alarm("Bleeding")));
        run(n, s, 12.f);
        check("the same alarm does not come twice in half a minute", !n.add(alarm("Bleeding")) && n.notes().empty());
        run(n, s, 20.f);
        check("later it may", n.add(alarm("Bleeding")));
    }
    {
        Notes n; Scene s;
        s.menu = true;
        n.add(info("While the menu is open"));
        run(n, s, 40.f), paint(n, s);
        check("a message waits while the menu is open", n.notes().size() == 1 && !drew("While"));
        s.menu = false, run(n, s, 0.2f), paint(n, s);
        check("and shows afterwards", drew("While"));
        s.hidden = true, run(n, s, 0.1f), paint(n, s);
        check("nothing at all in a scene", g_texts.empty() && g_shapes == 0);
        s.hidden = false, s.show = 2, run(n, s, 0.1f);
        check("alarms only: no other messages", n.notes().empty());
    }
    {
        Notes n; Scene s;
        TaskLine t;
        t.key = "a", t.left = "Parcel 2 of 3", t.mid = "1:24", t.right = "320 m", t.progress = 0.5f;
        n.task(t), t.mid = "1:23", n.task(t);
        run(n, s, 0.1f), paint(n, s);
        check("a task line is changed in place", n.tasks().size() == 1 && drew("1:23") && !drew("1:24"));
        check("and goes when the job ends", n.taskEnd("a") && n.tasks().empty() && !n.taskEnd("a"));
        n.task(t), run(n, s, 0.8f), n.task(t), run(n, s, 0.8f);
        check("a line that is told again stays", n.tasks().size() == 1);
        run(n, s, 0.4f);
        check("one that nobody tells any more goes by itself", n.tasks().empty());
    }
    {
        Notes n; Scene s;
        s.taken = {{29.f, 700.f, 300.f, 130.f}};  // a widget where the messages stand
        n.add(info("Hello")), run(n, s, 0.6f), paint(n, s);
        check("messages stand clear of the widgets", !g_texts.empty() && g_texts[0].y * kH < 700.f);
    }
}
static void talks() {
    {
        Notes n; Got g; Scene s = person(700.f, 250.f);
        n.open(talk(g));
        run(n, s, 0.1f);
        press(n, s, K_1);
        check("nothing counts in the first moment", g.times == 0 && n.current());
        run(n, s, 0.3f), press(n, s, 2);
        check("number 2 answers with the second option", g.times == 1 && g.id == "o2" && g.why.empty() && !n.current());
        run(n, s, 1.f), press(n, s, K_1);
        check("an answer comes once", g.times == 1);
    }
    {
        Notes n; Got g; Scene s = person(700.f, 250.f);
        n.open(talk(g)), run(n, s, 0.4f), press(n, s, K_ESC);
        check("Esc closes without an answer", g.times == 1 && g.id.empty() && g.why == "closed");
        n.open(talk(g)), run(n, s, 0.4f);
        Input in; in.walk = true; n.tick(s, in);
        check("walking on closes too", g.times == 2 && g.why == "closed");
        n.open(talk(g)), run(n, s, 0.4f);
        s.menu = true, run(n, s, 0.1f);
        check("so does the menu", g.times == 3 && !n.current());
        s.menu = false;
        n.open(talk(g)), run(n, s, 0.4f), n.end("gone");
        check("the person left", g.times == 4 && g.why == "gone");
        const int id = n.open(talk(g));
        run(n, s, 0.4f);
        check("closed by its owner: no answer", n.close(id) && !n.current() && g.times == 4);
        n.open(talk(g)), run(n, s, 0.4f), s.hidden = true, run(n, s, 0.6f);
        check("a scene ends it", g.times == 5 && g.why == "scene");
    }
    {
        Notes n; Got g; Scene s = person(700.f, 250.f);
        Ask a = talk(g);
        a.options[0].danger = true, a.options[1].why = "He has no money";
        n.open(std::move(a)), run(n, s, 0.4f);
        check("a dangerous option is not marked beforehand", n.marked() == 2);
        press(n, s, 2);
        paint(n, s);
        check("a blocked option says why and stays", g.times == 0 && n.current() && drew("He has no money"));
        press(n, s, K_UP), press(n, s, K_ENTER);
        check("arrows and Enter work", g.times == 1 && g.id == "o1");
    }
    {
        Notes n; Got g; Scene s = person(300.f, 250.f);
        Ask a = talk(g);
        a.keep = true;
        n.open(std::move(a)), run(n, s, 0.4f), press(n, s, 1), press(n, s, 2);
        check("a kept talk goes on after an answer", g.times == 2 && n.current());
    }
    {
        Notes n; Got g1, g2; Scene s = person(300.f, 250.f);
        n.open(talk(g1)), n.open(talk(g2));
        run(n, s, 0.4f);
        check("one question at a time", n.current() && n.waiting() == 1);
        press(n, s, 1), run(n, s, 0.4f), press(n, s, 3);
        check("then the next", g1.id == "o1" && g2.id == "o3");
        n.open(talk(g1)), n.open(talk(g2)), run(n, s, 35.f);
        check("one that waited too long is told so", g2.times == 2 && g2.why == "unseen" && n.current());
    }
}
// hud_scene.h says when: news wait during a fight and come afterwards, at most three, the newest. The rest does not wait.
static void quietTimes() {
    const auto news = [](const char* text) { Note k; k.kind = INFO, k.text = text; return k; };
    const auto up = [](const Notes& n, const char* text) { for (const Note& k : n.notes()) if (k.text == text) return k.on ? 2 : 1; return 0; };  // 1 waits
    Notes n; Scene s = person(300.f, 250.f);
    n.add(news("before")), run(n, s, 0.4f);
    s.quiet = true;
    for (const char* t : {"one", "two", "three", "four", "five"}) n.add(news(t));
    Note k; k.kind = ALARM, k.text = "alarm", n.add(k), k.kind = RECEIPT, k.text = "receipt", n.add(k);
    run(n, s, 0.4f);
    check("news wait, what is there may stay", up(n, "before") == 2 && up(n, "five") == 1 && up(n, "three") == 1);
    check("the newest three wait, older ones are gone", !up(n, "one") && !up(n, "two") && up(n, "four") == 1);
    check("a warning and a result do not wait", up(n, "alarm") == 2 && up(n, "receipt") == 2);
    run(n, s, 60.f);
    check("a minute later they still wait", up(n, "three") == 1 && up(n, "five") == 1 && !up(n, "before"));
    s.quiet = false, run(n, s, 0.4f);
    check("afterwards they come", up(n, "three") == 2 && up(n, "four") == 2 && up(n, "five") == 2);
    s.quiet = true, n.add(news("late")), run(n, s, 130.f);
    check("what waited too long is no news any more", !up(n, "late"));
    s.quiet = false, n.add(news("again")), run(n, s, 0.4f);
    check("and all is as before", up(n, "again") == 2);
}
static void places() {
    int over = 0, outside = 0, all = 0, wide_ = 0;
    for (float x = -100.f; x < 1900.f; x += 50.f)
        for (float y = 40.f; y < 700.f; y += 60.f)
            for (const float size : {90.f, 190.f, 420.f}) {
                Notes n; Got g; Scene s = person(x, y, size, size * 1.45f);
                s.taken = {{kEdge, 840.f, 300.f, 200.f}, {1600.f, 700.f, 290.f, 320.f}, {660.f, 10.f, 600.f, 80.f}};
                n.open(talk(g, 5)), run(n, s, 0.4f);
                const Box b = n.panel();
                ++all;
                // The face may only be covered when even the low place has no room left for both.
                const Box low = {(kW - b.w) / 2.f, kH - kEdge - b.h, b.w, b.h};
                over += meets(b, s.person.face) && !meets(low, s.person.face);
                outside += b.x < 0.f || b.y < 0.f || b.x + b.w > kW || b.y + b.h > kH;
                wide_ += b.w > 800.f;
            }
    printf("places: %d tried, %d low and wide\n", all, wide_);
    check("the panel never covers the face while another place is free", over == 0);
    check("the panel never leaves the screen", outside == 0);
    {
        Notes n; Got g; Scene s = person(400.f, 250.f);
        n.open(talk(g)), run(n, s, 0.5f);
        const float x = n.panel().x;
        check("the roomier side", x > 400.f + 190.f);
        s.person.face.x = 460.f, run(n, s, 1.5f);
        check("it follows the person", std::fabs(n.panel().x - x - 60.f) < 4.f);
        s.person.face.x = 1500.f;
        run(n, s, 0.3f);
        run(n, s, 1.0f);
        check("and changes sides when it has to", n.panel().x + n.panel().w < 1500.f);
        s.person.seen = false, run(n, s, 1.0f);
        check("out of sight: low and wide", n.panel().w > 800.f && n.panel().y > 500.f);
        s.person.seen = true, s.person.face.x = 600.f, run(n, s, 2.2f);
        check("back beside the person", n.panel().w < 500.f);
        const Box before = n.panel();
        Input in; in.mx = before.x + 60.f, in.my = before.y + before.h / 2;
        s.person.face.x = 560.f, run(n, s, 1.f, in);
        check("it stands still under the mouse", std::fabs(n.panel().x - before.x) < 1.f);
    }
    {
        Notes n; Got g; Scene s = person(700.f, 250.f);
        n.open(talk(g)), run(n, s, 0.4f), paint(n, s);
        const Box b = n.panel();
        bool hit = false;  // a click on some row of the panel answers
        for (float y = b.y + 60.f; y < b.y + b.h - 20.f && !hit; y += 12.f) {
            Input in; in.mx = b.x + b.w / 2, in.my = y;
            n.tick(s, in);
            in.click = true, n.tick(s, in);
            hit = g.times > 0;
        }
        check("a click on a row answers", hit && !g.id.empty());
        n.open(talk(g)), run(n, s, 0.4f), paint(n, s);
        Input in; in.mx = 5.f, in.my = 5.f, in.click = true;
        n.tick(s, in);
        check("a click beside it closes", g.times == 2 && g.why == "closed");
    }
}
static void callsAndDecisions() {
    {
        Notes n; Got g; Scene s;
        Ask a = talk(g, 0);
        a.kind = CALL;
        n.open(a), run(n, s, 0.4f);
        check("a call takes yes and no only", n.takes() == 2);
        press(n, s, K_ESC), press(n, s, K_ENTER), press(n, s, K_1);
        check("no other key answers a call", g.times == 0);
        press(n, s, K_YES);
        check("yes", g.times == 1 && g.id == "yes");
        n.open(a), run(n, s, 21.f);
        check("not answered is no yes", g.times == 2 && g.id.empty() && g.why == "timeout");
        s.busy = true, n.open(a), run(n, s, 5.f);
        check("a call waits while there is a fight", !n.current() && n.waiting() == 1);
        s.busy = false, run(n, s, 0.4f), press(n, s, K_NO);
        check("no", g.times == 3 && g.id == "no");
    }
    {
        Notes n; Got g; Scene s;
        Ask a = talk(g, 3);
        a.kind = DECIDE, a.yes = "Take the loan", a.no = "Leave", a.note = "Two missed weeks and the bailiff comes.";
        n.open(a), run(n, s, 0.4f), press(n, s, 2);
        check("choosing alone decides nothing", g.times == 0 && n.chosen() == 1);
        press(n, s, K_ENTER);
        check("the confirmation does", g.times == 1 && g.id == "o2");
        n.open(a), run(n, s, 0.4f), press(n, s, K_UP), press(n, s, K_ENTER), run(n, s, 0.1f), paint(n, s);
        check("no confirmation without a choice", g.times == 1 && n.current() && drew("Choose something first"));
        press(n, s, K_ESC);
        check("Esc leaves", g.times == 2 && g.why == "closed");
        s.moving = true, n.open(a), run(n, s, 3.f);
        check("no decision while driving", !n.current());
        s.moving = false, run(n, s, 0.4f), paint(n, s);
        Input in; in.mx = 5.f, in.my = 5.f, in.click = true;
        n.tick(s, in);
        check("a click beside a decision does nothing", n.current() && g.times == 2);
    }
    {
        Notes n; Scene s; int used = 0;
        Prompt p;
        p.text = "Fill up", p.right = "$ 40", p.use = [&] { ++used; };
        const int id = n.prompt(p);
        press(n, s, K_USE);
        check("a prompt out of reach has no key", used == 0 && !n.activePrompt());
        n.prompts()[0].near_ = n.prompts()[0].seen = true, n.prompts()[0].sx = 900.f, n.prompts()[0].sy = 500.f;
        run(n, s, 0.4f), press(n, s, K_USE), press(n, s, K_USE);
        check("one press, one use", used == 1);
        run(n, s, 1.f), paint(n, s);
        check("the prompt stands beside the thing", drew("Fill up") && drew("$ 40"));
        s.gamePrompt = true, run(n, s, 0.1f), press(n, s, K_USE);
        check("the game's own prompt goes first", used == 1 && !n.activePrompt());
        // With no place of its own it stands low in the middle, over what is there already.
        const auto low = [&] {
            n.prompts()[0].seen = false, s.gamePrompt = false;
            run(n, s, 0.1f), paint(n, s);
            for (const Drawn& d : g_texts) if (d.text == "Fill up") return d.y * kH;
            return -1.f;
        };
        const float free = low();
        s.taken = {{680.f, 880.f, 560.f, 160.f}};
        const float over = low();
        check("a prompt in the middle stands over the widget there", free > 860.f && over > 700.f && over < 870.f);
        check("a prompt can be taken away", n.close(id) && n.prompts().empty());
    }
    {
        Notes n; Got g; Scene s;
        Ask a = talk(g, 0);
        n.open(a), run(n, s, 0.4f);
        check("somebody only says something: the keys stay with the game", n.takes() == 0);
        run(n, s, 13.f);
        check("and it goes by itself", g.times == 1 && g.why == "read");
    }
}
static void languages(const std::string& root) {  // the system's own texts, in each language: nothing may be cut
    if (root.empty()) return;
    vhlang::load(root);
    for (int l = 0; l < vhlang::kCount; ++l) {
        vhlang::current() = l;
        for (const float size : {0.9f, 1.f, 1.3f}) {
            g_cuts = 0;
            Notes n; Got g; Scene s = person(700.f, 250.f);
            s.size = size;
            Ask a = talk(g, 6);
            n.open(a), run(n, s, 0.4f), paint(n, s);
            check("the first picture already has the right size", inside(n));
            press(n, s, K_ESC);
            a.kind = DECIDE, a.yes = "Confirm", a.no = "Leave";
            n.open(a), run(n, s, 0.4f), paint(n, s);
            check("a decision is inside its panel", inside(n));
            press(n, s, K_ENTER), paint(n, s), press(n, s, K_ESC);
            a = talk(g, 0), a.kind = CALL;
            n.open(a), run(n, s, 0.4f), paint(n, s);
            check((std::string("nothing is cut: ") + vhlang::kCode[l] + " at " + std::to_string(static_cast<int>(size * 100)) + " %").c_str(), g_cuts == 0);
            if (l) check("the texts are translated", vhlang::tr(std::string("Esc or walking on closes")) != "Esc or walking on closes");
        }
    }
    vhlang::current() = 0;
}

// The lines of a guide.txt that wait for the player (menu/events_core.h), as docs/lua-api.md describes them.
static void steps() {
    using namespace vhevents;
    struct Case { const char* line; vhevents::Wait wait; const char* arg; const char* text; };
    const Case cases[] = {
        {"do key flash: Press {flash}: now", vhevents::KEY_, "flash", "Press {flash}: now"},
        {"do event taxi_boarded:   Ask for a fare", vhevents::EVENT, "taxi_boarded", "Ask for a fare"},
        {"do car: Get into a car", vhevents::CAR, "", "Get into a car"},
        {"do foot: Get out", vhevents::FOOT, "", "Get out"},
        {"do menu:Open the menu", vhevents::MENU, "", "Open the menu"},
        {"do car:", vhevents::CAR, "", ""},
        {"Read this: it is short", vhevents::READ, "", "Read this: it is short"},
        {"do key: Press it", vhevents::READ, "", "do key: Press it"},
        {"do event : Do it", vhevents::READ, "", "do event : Do it"},
        {"do swim: Into the water", vhevents::READ, "", "do swim: Into the water"},
        {"do car and foot", vhevents::READ, "", "do car and foot"},
        {"do", vhevents::READ, "", "do"},
        {"", vhevents::READ, "", ""},
    };
    for (const Case& c : cases) {
        const CardStep s = parseStep(c.line);
        check((std::string("a step of a guide: ") + c.line).c_str(), s.wait == c.wait && s.arg == c.arg && s.text == c.text && s.vk == 0);
    }
}

int main(int argc, char** argv) {
    notes(), steps(), talks(), places(), quietTimes(), callsAndDecisions(), languages(argc > 1 ? argv[1] : "");
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
