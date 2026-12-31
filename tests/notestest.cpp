// Tests the notifications and dialogues without the game (menu/notes_core.h): queue, places, keys, answers, drawing.
// With the source folder as its argument the sample panels are also laid out in German and Spanish (no text may be cut).
// What it cannot see: the game, the real overlay, where a person really stands. Those need the game.
#include "../menu/car_pictures_core.h"
#include "../menu/events_core.h"
#include "../menu/notes_core.h"
#include "../menu/launch_ui.h"
#include "../menu/screens_small.h"
#include "../menu/theme.h"
#include "support/notes_before.h"

#include <cstdio>

using namespace vhnote;

static int g_pass = 0, g_fail = 0;
static bool g_small = false;  // the look the scenes are drawn in: the row "Talk and message windows"
static float g_wide = 16.f / 9.f, g_solid = 0.3f;
static bool g_dark = true;
static uint32_t (*g_colour)(uint32_t) = [](uint32_t c) { return c; };
static Scene dressed(Scene s) {
    if (g_small) wear(s, g_dark, g_colour, g_solid);
    s.wide = g_wide;
    return s;
}
static void check(const std::string& what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s%s\n", ok ? "PASS" : "FAIL", g_small ? "small look: " : "", what.c_str());
}
struct Drawn { std::string text; float x, y, size; int align; };
static std::vector<Drawn> g_texts;
static int g_shapes = 0, g_cuts = 0;
static void cRect(float, float, float, float, uint32_t) { ++g_shapes; }
static void cPoly(const float*, int, uint32_t) { ++g_shapes; }
static void cText(const char* s, float x, float y, float size, uint32_t rgba, int align) { if (rgba >> 8 || !g_small) g_texts.push_back({s, x, y, size, align}); }
static void cImage(int, float, float, float, float, float) {}
static const Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};
static bool drew(const std::string& s) {
    for (const auto& d : g_texts) if (d.text.find(s) != std::string::npos) return true;
    return false;
}
static bool wrote(const std::string& s) { return std::any_of(g_texts.begin(), g_texts.end(), [&](const auto& d) { return d.text == s; }); }  // that and nothing else
static void paint(Notes& n, const Scene& s) { g_texts.clear(); g_shapes = 0; n.draw(kCanvas, dressed(s)); }
// Every text of the open question stands inside its panel.
static bool inside(const Notes& n) {
    const Box p = n.panel();
    for (const auto& d : g_texts)
        if (d.y * kH < p.y || (d.y + d.size) * kH > p.y + p.h || d.x * kW < p.x || d.x * kW > p.x + p.w) return false;
    return p.ok() && !g_texts.empty();
}
// The small look: no two of its windows lie on each other, and none leaves the picture.
static bool apart(const Notes& n) {
    const auto& all = n.shown();
    for (size_t i = 0; i < all.size(); ++i) {
        const Box& b = all[i];
        if (b.x < 0.f || b.y < 0.f || b.x + b.w > n.across() + 0.5f || b.y + b.h > kH) return false;
        for (size_t j = 0; j < i; ++j) if (meets(b, all[j])) return false;
    }
    return !all.empty();
}
static void run(Notes& n, Scene s, float seconds, const Input& in = {}) {  // 60 frames a second
    s = dressed(s), s.dt = 1.f / 60.f;
    for (int i = 0; i < static_cast<int>(seconds * 60.f + 0.5f); ++i) n.tick(dressed(s), in);
}
static void press(Notes& n, Scene s, int key) { s = dressed(s), s.dt = 0.016f; Input in; in.keys = {key}; n.tick(dressed(s), in); }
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
        if (!g_small) check("news make room for a wide warning", high > low);
        else check("news and a warning do not meet", apart(n));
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
    {
        Notes n; Scene s;
        const auto beside = [&](const char* what) {
            paint(n, s);
            bool good = !g_texts.empty();
            for (const auto& t : g_texts) good = good && t.x * kW > 1185.f;
            check(what, good);
        };
        s.phone = {660.f, 95.f, 525.f, 934.f};
        n.add(alarm("You are very thirsty: you run out of breath quickly, and there is a long way to the next shop from here")), run(n, s, 0.6f);
        beside("the phone is out: what you have to know stands beside it");
        TaskLine t; t.key = "a", t.left = "Parcel 2 of 3", t.mid = "1:24", t.right = "$350";
        n.task(t), run(n, s, 0.1f), beside("the line of a job too");
        s.phone = {1283.f, 221.f, 437.f, 681.f};
        paint(n, s);
        bool middle = false;
        for (const auto& w : g_texts) middle = middle || std::fabs(w.x * kW - 960.f) < 4.f;
        if (!g_small) check("a phone at the side leaves the middle as it is", middle);
        else check("a phone at the side leaves the middle as it is", std::any_of(n.shown().begin(), n.shown().end(), [](const Box& b) { return std::fabs(b.x + b.w / 2 - 960.f) < 2.f; }));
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
        Input in; in.walk = true; n.tick(dressed(s), in);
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
    for (const float size : {0.9f, 1.f, 1.3f}) {  // the talk menu with the game's own two answers below its ten
        Notes n; Got g; Scene s = person(700.f, 250.f);
        s.size = size;
        n.open(talk(g, 13)), run(n, s, 0.4f), paint(n, s);
        check("twelve rows fit on the screen, a thirteenth is cut off", drew("Option 12") && !drew("Option 13") && n.panel().ok() && n.panel().y >= 0.f && n.panel().y + n.panel().h <= kH);
        check("ten have a number, the last two none", wrote("9") && wrote("0") && !wrote("11") && !wrote("12"));
        press(n, s, K_10 + 1);
        check("and no key of a number reaches them", g.times == 0 && n.current());
        for (int i = 0; i < 40 && n.marked() != 11; ++i) press(n, s, K_DOWN);
        press(n, s, K_ENTER);
        check("the arrows do", g.times == 1 && g.id == "o12");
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
// A mod that tells too much, in one moment or all evening: nothing grows without an end, and what is kept is the newest.
static void full() {
    Notes n; Scene s;
    for (int i = 0; i < 400; ++i) n.add(info("News " + std::to_string(i))), n.add(alarm("Warning " + std::to_string(i)));
    const auto has = [&n](const char* text) { for (const Note& k : n.notes()) if (k.text == text) return true; return false; };
    check("four hundred messages in one moment: five of a kind wait, not more", n.notes().size() == 10 && has("News 399") && has("Warning 399") && !has("News 0"));
    run(n, s, 0.2f);
    for (int i = 0; i < 400; ++i) n.add(info("More " + std::to_string(i)));
    check("... and with three on the screen it is eight", n.notes().size() <= 3 + 5 + 2 + 5 && has("More 399"));
    for (int round = 0; round < 600; ++round) n.add(info("Evening " + std::to_string(round))), run(n, s, 1.f);
    check("ten minutes of a new message every second: still a handful", n.notes().size() <= 13);
    run(n, s, 400.f);
    check("and then all of them are gone", n.notes().empty());
    for (int i = 0; i < 40; ++i) { TaskLine t; t.key = "job" + std::to_string(i), t.left = "Job", n.task(t); }
    check("six task lines, the others are not taken", n.tasks().size() == 6);
    Got g;
    int taken = 0, refused = 0;
    for (int i = 0; i < 40; ++i) (n.open(talk(g)) ? taken : refused)++;
    check("six questions wait, the others are refused at once", taken == 6 && refused == 34 && n.waiting() == 6);
    int prompts = 0;
    for (int i = 0; i < 100; ++i) { Prompt p; p.text = "Use"; prompts += n.prompt(p) != 0; }
    check("thirty-two prompts, the others are refused", prompts == 32 && n.prompts().size() == 32);
    run(n, s, 5.f), paint(n, s);
    check("... and the full queues still tick and draw", n.current() != nullptr);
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
// notes_rules.h in the queue (2026-12-31): two notes at a time, a danger and an answer first, one subject in one place, the same words again, the
// amount the player chose, and what never depends on it.
static void calmer() {
    const auto up = [](const Notes& n, const char* text) { for (const Note& k : n.notes()) if (k.text == text) return k.on ? 2 : 1; return 0; };  // 1 waits
    const auto titled = [](const char* from, const char* title, const char* text) { Note k; k.from = from, k.title = title, k.text = text; return k; };
    {
        Notes n; Scene s;
        s.show = rules::NORMAL;
        for (const char* t : {"one", "two", "three"}) n.add(info(t));
        run(n, s, 0.2f);
        check("normal: two notes at a time, the third waits", up(n, "one") == 2 && up(n, "two") == 2 && up(n, "three") == 1);
        n.add(alarm("danger")), run(n, s, 0.2f);
        check("a danger takes the seat of the newest message", up(n, "danger") == 2 && up(n, "one") == 2 && up(n, "two") == 1);
        n.add(receipt("done")), run(n, s, 0.2f);
        check("the answer to a key comes at once", up(n, "done") == 2 && up(n, "danger") == 2 && up(n, "one") == 1);
        run(n, s, 40.f);
        check("everything had its turn", n.notes().empty());
    }
    {
        Notes n; Scene s;
        s.show = rules::NORMAL;
        n.add(titled("mod", "Police", "pull over")), run(n, s, 0.3f);
        n.add(titled("mod", "Police", "stay in the car")), n.add(titled("mod", "Police", "your papers")), run(n, s, 0.3f);
        check("news of one mod about one thing wait as one behind the one that stands",
              n.notes().size() == 2 && up(n, "pull over") == 2 && up(n, "your papers") == 1 && !up(n, "stay in the car"));
        run(n, s, 1.5f), paint(n, s);
        check("... and take its place once it was read", n.notes().size() == 1 && up(n, "your papers") == 2 && n.notes()[0].joined == 2 && drew("+2") && !drew("pull over"));
        n.add(titled("other", "Police", "from another mod")), run(n, s, 0.2f);
        check("another mod with the same headline stands beside it", n.notes().size() == 2 && up(n, "from another mod") == 2 && up(n, "your papers") == 2);
        Note fine = titled("mod", "Police", "speeding");
        fine.amount = "- $150";
        n.add(fine), run(n, s, 0.3f);
        check("money is never joined away: it waits for a seat of its own", up(n, "speeding") == 1 && up(n, "your papers") == 2);
    }
    {
        Notes n; Scene s;
        s.show = rules::NORMAL;
        n.add(info("You are hungry")), run(n, s, 6.f);
        check("a short message had its time after six seconds", n.notes().empty());
        n.add(info("You are hungry")), run(n, s, 0.2f);
        check("the same words a moment later say nothing new: they are only kept", n.notes().empty());
        s.show = rules::EVERYTHING, n.add(info("You are hungry")), run(n, s, 0.2f);
        check("Everything shows them again", up(n, "You are hungry") == 2);
        run(n, s, 9.f), s.show = rules::NORMAL;
        Note paid = info("You are hungry");
        paid.amount = "- $5";
        n.add(paid), run(n, s, 0.2f);
        check("with money in it it is shown at every amount", up(n, "You are hungry") == 2);
    }
    {
        Notes n; Scene s; Got g;
        s.show = rules::LITTLE;
        Note wage = info("Wage");
        wage.amount = "+ $250";
        n.add(info("The shop is open")), n.add(info("Fine: $120 for speeding")), n.add(wage), n.add(alarm("You are bleeding")), n.add(receipt("Car repaired"));
        TaskLine t;
        t.key = "job", t.left = "Parcel 1 of 3", n.task(t);
        n.open(talk(g)), run(n, s, 0.3f);
        check("little: news are only kept", !up(n, "The shop is open"));
        check("little: a danger and an answer stand, money waits its turn", up(n, "You are bleeding") == 2 && up(n, "Car repaired") == 2 && up(n, "Fine: $120 for speeding") == 1 && up(n, "Wage") == 1);
        check("little: a question and a job line do not ask", n.current() && n.tasks().size() == 1);
    }
    {
        Notes n; Scene s; Got g;
        s.show = rules::NORMAL;
        n.open(talk(g)), run(n, s, 0.3f);
        n.add(info("news")), n.add(alarm("danger")), run(n, s, 0.3f);
        check("while a question is open news wait, a danger does not", n.current() && up(n, "news") == 1 && up(n, "danger") == 2);
        press(n, s, K_ESC), run(n, s, 0.3f);
        check("... and come when it is closed", !n.current() && g.times == 1 && g.id.empty() && up(n, "news") == 2);
    }
    {
        Notes n; Scene s; Got g, h;
        Ask a = talk(g);
        a.unasked = true;
        n.open(a), run(n, s, 0.4f), press(n, s, K_1);
        check("a question that came up by itself is not answered by a key of its first half second", g.times == 0 && n.current());
        run(n, s, 0.3f), press(n, s, K_1);
        check("... after that it is", g.times == 1 && g.id == "o1");
        n.open(talk(h)), run(n, s, 0.3f), press(n, s, K_1);
        check("one you asked for answers after a quarter of a second, as before", h.times == 1 && h.id == "o1");
    }
    {
        Notes n; Scene s; Got g;
        int used = 0;
        Prompt p;
        p.text = "Fill up", p.use = [&used] { ++used; };
        n.prompt(p);
        n.prompts()[0].near_ = true;
        Ask a = talk(g, 0);
        a.kind = CALL;
        n.open(a), run(n, s, 0.5f), paint(n, s);
        check("a call rings: the hint stays on the screen, since its key still works", n.current() && n.activePrompt() && drew("Fill up"));
        press(n, s, K_USE);
        check("... and the key does work", used == 1 && n.current() && g.times == 0);
    }
    {
        Notes n, m; Scene s;
        std::string words;
        for (int i = 0; i < 40; ++i) words += "word" + std::to_string(i) + " ";
        n.add(info(words)), run(n, s, 0.3f), paint(n, s);
        check("a long text is cut on the screen: four lines, the rest is in the list", drew("word0") && !drew("word39"));
        Note stays = info("Stays");
        stays.seconds = 30.f;
        m.add(stays), run(m, s, 9.5f);
        const bool there = m.notes().size() == 1;
        run(m, s, 1.f);
        check("a note stands ten seconds at most, whatever its sender asks for", there && m.notes().empty());
    }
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
                wide_ += b.w > 700.f;
            }
    printf("places: %d tried, %d low and wide\n", all, wide_);
    check("the panel never covers the face while another place is free", over == 0);
    check("the panel never leaves the screen", outside == 0);
    {
        Notes n; Got g; Scene s = person(400.f, 250.f);
        n.open(talk(g)), run(n, s, 0.5f);
        const float x = n.panel().x;
        check("the roomier side", x > 400.f + 190.f);
        {   // the picture of 2026-12-26: no room left of the person, and you stand on their right
            Notes m; Got h; Scene t = person(290.f, 430.f, 130.f, 200.f);
            t.self = {600.f, 340.f, 220.f, 320.f};
            m.open(talk(h)), run(m, t, 0.5f);
            check("on the other side of you, not over your head", !meets(m.panel(), t.self) && m.panel().x > 820.f);
            t.self = {}, run(m, t, 1.5f);
            check("and back beside the person when you step away", m.panel().x < 500.f);
        }
        s.person.face.x = 460.f, run(n, s, 1.5f);
        check("it follows the person", std::fabs(n.panel().x - x - 60.f) < 4.f);
        s.person.face.x = 1500.f;
        run(n, s, 0.3f);
        run(n, s, 1.0f);
        check("and changes sides when it has to", n.panel().x + n.panel().w < 1500.f);
        s.person.seen = false, run(n, s, 1.0f);
        if (!g_small) check("out of sight: low and wide", n.panel().w > 700.f && n.panel().y > 500.f);
        else check("out of sight: low, and as small as before", n.panel().w < 329.f && n.panel().y > 500.f);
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
            n.tick(dressed(s), in);
            in.click = true, n.tick(dressed(s), in);
            hit = g.times > 0;
        }
        check("a click on a row answers", hit && !g.id.empty());
        n.open(talk(g)), run(n, s, 0.4f), paint(n, s);
        Input in; in.mx = 5.f, in.my = 5.f, in.click = true;
        n.tick(dressed(s), in);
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
        n.tick(dressed(s), in);
        check("a click beside a decision does nothing", n.current() && g.times == 2);
        press(n, s, K_ESC), paint(n, s);
        n.open(a), run(n, s, 0.4f), paint(n, s);
        const float before = n.panel().h;
        press(n, s, K_ESC), a.facts = {{"Open bills", "$42"}, {"Your money now", "$1,310"}}, n.open(a), run(n, s, 0.4f), paint(n, s);
        check("what it is about stands over the choice", drew("Open bills") && drew("$1,310") && n.panel().h > before + 20.f && inside(n));
        press(n, s, 2), press(n, s, K_ENTER);
        check("and it answers as before", g.id == "o2" && !n.current());
    }
    {   // a hint with a key of its own, beside a shop of the game (menu/studio_place.inc)
        Notes n; Scene s; int used = 0, ours = 0;
        Prompt e, u;
        e.text = "Have something done here", e.use = [&] { ++used; };
        u.text = "Our workshop", u.key = 'U', u.use = [&] { ++ours; };
        n.prompt(e), n.prompt(u);
        for (Prompt& p : n.prompts()) p.near_ = true;
        run(n, s, 0.4f), paint(n, s);
        const auto row = [&](const char* text) { for (const Drawn& d : g_texts) if (d.text == text) return d.y * kH; return -1.f; };
        check("both hints stand there, one below the other", drew("Have something done here") && drew("Our workshop") && drew("U") && std::fabs(row("Our workshop") - row("Have something done here")) > 30.f);
        press(n, s, K_USE);
        check("the use key is the first one's", used == 1 && ours == 0);
        run(n, s, 0.8f), press(n, s, K_OWN);
        check("its own key is ours", used == 1 && ours == 1);
        s.gamePrompt = true, run(n, s, 0.8f), paint(n, s);
        check("the game's own hint hides the use key, not the other one", !n.activePrompt() && n.ownPrompt() && drew("Our workshop") && !drew("Have something done here"));
        press(n, s, K_USE);
        check("and the use key is the game's then", used == 1 && ours == 1);
        press(n, s, K_OWN);
        check("ours still answers", ours == 2);
        s.menu = true, run(n, s, 0.8f), press(n, s, K_OWN);
        check("under the menu it has no key", ours == 2 && !n.ownPrompt());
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
        // It never lies across your own character: it stands beside you, on the side the thing is on (2026-12-26).
        const auto where = [&] { for (const Drawn& d : g_texts) if (d.text == "Fill up") return d.x * kW; return -1.f; };
        const auto settle = [&] { for (int i = 0; i < 60; ++i) run(n, s, 0.017f), paint(n, s); };  // it slides there, picture by picture
        s.gamePrompt = false, s.self = {820.f, 300.f, 220.f, 260.f}, n.prompts()[0].sx = 860.f, n.prompts()[0].sy = 560.f;
        settle();
        check("left of you when the thing is on the left", where() > 0.f && where() < 820.f);
        n.prompts()[0].sx = 990.f;
        for (int i = 0; i < 60; ++i) run(n, s, 0.02f), paint(n, s);
        check("and right of you when it is on the right", where() > 1040.f);
        // The place of a door is on the ground: right in front of it the hint is at your shoulders, not at your hip.
        const auto high = [&] { for (const Drawn& d : g_texts) if (d.text == "Fill up") return d.y * kH; return -1.f; };
        n.prompts()[0].sy = 780.f, n.prompts()[0].dist = 1.2f, settle();
        check("a door you stand in front of: at your shoulders", high() > 300.f && high() < 460.f);
        n.prompts()[0].dist = 9.f, settle();
        check("a thing further away: beside the thing, as low as it lies", high() > 600.f);
        n.prompts()[0].dist = 1.2f, n.prompts()[0].sy = 560.f;
        n.prompts()[0].seen = false;
        for (int i = 0; i < 60; ++i) run(n, s, 0.02f), paint(n, s);
        check("a thing that is not in the picture: beside you, not in the middle", where() > 1040.f && where() < 1200.f);
        s.talk = true, s.talkX = 400.f, s.talkY = 400.f, paint(n, s);
        check("one hint at a time: the key before the right click", drew("Fill up") && !drew("Talk"));
        n.prompts()[0].near_ = false, run(n, s, 0.1f), paint(n, s);
        check("the right click on somebody looks the same", drew("Talk") && !drew("Fill up"));
        n.prompts()[0].near_ = true, s.talk = false, s.self = {};
        // At the wheel it stands low in the middle, over what is there already.
        const auto low = [&] {
            n.prompts()[0].seen = false, s.gamePrompt = false;
            settle();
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
        {
            TalkGuard guard;
            check("phone: free before any talk", !guard.keeps(false, false, 100000));
            check("phone: stays in the pocket while somebody talks", guard.keeps(true, false, 100050) && guard.keeps(true, false, 112000));
            check("phone: and between two answers", guard.keeps(false, false, 112000 + TalkGuard::kAfter));
            check("phone: free again a moment later", !guard.keeps(false, false, 112001 + TalkGuard::kAfter));
            check("phone: one that is out is left alone, also afterwards", !guard.keeps(true, true, 120000) && !guard.keeps(false, false, 120050));
        }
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

// ---- the two looks -------------------------------------------------------------------------------------------------------
// "As before" is what the program drew before there was a small look, scene by scene.
static void asBefore() {
    const auto now = before::scenes();
    check("every scene of the look before has its sums", now.size() == std::size(before::kWas));
    for (size_t i = 0; i < std::min(now.size(), std::size(before::kWas)); ++i) check("as before: " + now[i].name, before::same(now[i].sums, before::kWas[i]));
}
static Ask rich(Got& g, int kind, int options) {  // with everything an ask can have, in words of the program
    Ask a = talk(g, 0);
    a.kind = kind, a.name = "Hungry stranger", a.text = "I waited for you. Eight minutes, like an idiot. What happened?";
    if (kind == TALK) a.side = "Neutral", a.level = 2, a.seconds = options ? 15.f : 0.f;
    if (kind == CALL) a.yes = "That helps a lot", a.no = "I'll manage", a.text = "I heard about your home. Take my sofa for a few nights, until you have something.";
    if (kind == DECIDE) a.name = "Vice City Hospital", a.text = "Broken leg, bruise", a.yes = "Treat me", a.no = "Leave", a.note = "What your wallet does not have is written off.";
    const char* const words[] = {"What's your name?", "What time is it?", "Where are we here?", "Have you seen any police around?", "Do you have any advice for me?", "Let me ask you something else", "Provoke them", "Drip and rest: full health", "Back"};
    for (int i = 0; i < options; ++i) a.options.push_back({"o" + std::to_string(i + 1), words[i % 9], kind == DECIDE ? "$310" : i == 5 ? "\xE2\x80\xBA" : "", i == 3 ? "Not now" : "", i == 6});
    return a;
}
// Every size of window, every place of the two of you: beside them, never over a face or over you while there is room, never out of the picture.
static void smallPlaces() {
    for (const float wide_ : {16.f / 9.f, 21.f / 9.f, 32.f / 9.f, 16.f / 10.f, 4.f / 3.f}) {
        g_wide = wide_;
        const float k = 1.f / small::windowScale(wide_);  // px of the layout for one of 1920
        int all = 0, face = 0, you = 0, outside = 0, large = 0, near_ = 0, free_ = 0;
        for (const int kind : {TALK, DECIDE, CALL})
            for (float px = 60.f; px < 1800.f; px += 140.f)
                for (float mx = 60.f; mx < 1700.f; mx += 140.f)
                    for (const float high : {110.f, 230.f, 380.f}) {
                        if (std::fabs(px - mx) < 60.f) continue;
                        Notes n; Got g;
                        Scene s = person(px, 300.f, high * 0.74f / k, high);
                        s.self = {mx, 260.f, 240.f / k, 330.f};
                        s.taken = {{24.f, 838.f, 306.f, 206.f}, {1560.f, 860.f, 330.f, 190.f}, {660.f, 10.f, 600.f, 80.f}};
                        n.open(rich(g, kind, kind == CALL ? 0 : 4)), run(n, s, 0.4f);
                        const Box b = n.panel(), me{s.self.x, s.self.y, s.self.w, 660.f};
                        ++all;
                        face += kind != CALL && meets(b, s.person.face), you += meets(b, me);
                        outside += b.x < 0.f || b.y < 0.f || b.x + b.w > kW + 0.1f || b.y + b.h > kH;
                        large += b.w * k > (kind == DECIDE ? small::kDecideW : small::kTalkW) + 0.5f;
                        const Box& f = s.person.face;
                        const float w = b.w + 40.f / k;
                        const bool room = (f.x + f.w + w < kW - 30.f && !meets({f.x + f.w, f.y - 60.f, w, b.h + 120.f}, me)) || (f.x - w > 30.f && !meets({f.x - w, f.y - 60.f, w, b.h + 120.f}, me));
                        free_ += kind != CALL && room;
                        near_ += kind != CALL && room && (std::fabs(b.x - f.x - f.w) * k < 60.f || std::fabs(b.x + b.w - f.x) * k < 60.f);
                    }
        const std::string say = std::to_string(static_cast<int>(wide_ * 100.f + 0.5f)) + " to 100, " + std::to_string(all) + " places: ";
        check(say + std::to_string(face) + " over the face", face == 0);
        check(say + std::to_string(you) + " over yourself", you == 0);
        check(say + std::to_string(outside) + " out of the picture", outside == 0);
        check(say + std::to_string(large) + " wider than they may be", large == 0);
        check(say + "beside the person in " + std::to_string(near_) + " of " + std::to_string(free_) + " with room there", near_ * 100 >= free_ * 97);
    }
    g_wide = 16.f / 9.f;
}
// The mouse finds what is drawn: the middle of every row and button answers, for every window.
static void smallClicks() {
    for (const float wide_ : {16.f / 9.f, 21.f / 9.f})
        for (const float size : {0.9f, 1.f, 1.3f})
            for (const int kind : {TALK, DECIDE, CALL}) {
                g_wide = wide_;
                Got g;
                Scene s = person(900.f, 250.f, 150.f, 220.f);
                s.size = size;
                const int many = kind == CALL ? 0 : 6;
                const small::Shape o = small::shapeOf(rich(g, kind, many), size, {"J", "N"}, -1, "");
                bool good = o.rows.size() == static_cast<size_t>(many) && o.buttons.size() == (kind == TALK ? 0u : 2u), tall_ = true, in = true;
                std::vector<Box> parts;
                for (const auto* const rows : {&o.rows, &o.buttons})
                    for (const small::Row& r : *rows) {
                        parts.push_back(r.at), tall_ = tall_ && r.at.h >= 24.f && r.at.w >= 40.f;
                        in = in && r.at.x >= 0.f && r.at.y >= 0.f && r.at.x + r.at.w <= o.size.w && r.at.y + r.at.h <= o.size.h;
                        Notes n; Got mine;
                        Ask a = rich(mine, kind, many);
                        n.open(a), run(n, s, 0.6f), paint(n, s);
                        const Box b = n.panel();
                        const float k = small::windowScale(wide_);
                        Input at; at.mx = b.x + (r.at.x + r.at.w / 2) * k, at.my = b.y + r.at.y + r.at.h / 2;
                        n.tick(dressed(s), at), at.click = true, n.tick(dressed(s), at);
                        const bool blocked = kind != CALL && r.what == 3;
                        if (kind == CALL) good = good && mine.times == 0 && n.takes() == 2;  // a call leaves you the mouse: its keys only
                        else if (kind == TALK) good = good && (blocked ? mine.times == 0 : mine.times == 1 && mine.id == "o" + std::to_string(r.what + 1));
                        else if (r.what < many) good = good && mine.times == 0 && (blocked || n.chosen() == r.what);
                        else if (r.what == many) good = good && mine.times == 1 && mine.id.empty();
                        else good = good && mine.times == 0 && n.current();  // nothing was chosen yet
                    }
                for (size_t i = 0; i < parts.size(); ++i) for (size_t j = 0; j < i; ++j) in = in && !meets(parts[i], parts[j]);
                const std::string say = std::string(kind == TALK ? "a talk" : kind == CALL ? "a call" : "a decision") + ", " + std::to_string(static_cast<int>(size * 100.f + 0.5f)) + " %, window " + std::to_string(static_cast<int>(wide_ * 100.f)) + ": ";
                check(say + "a click on each part does what stands there", good);
                check(say + "the parts are large enough, inside and apart", tall_ && in);
            }
    g_wide = 16.f / 9.f;
}
// All of it at once, beside a shop's card and over its strip, in three languages: nothing cut, nothing over another, nothing over the shop.
static void smallTogether(const std::string& root) {
    using namespace vhscreen;
    if (!root.empty()) vhlang::load(root);
    for (int l = 0; l < (root.empty() ? 1 : vhlang::kCount); ++l)
        for (const float size : {0.9f, 1.f, 1.15f, 1.3f})
            for (const float wide_ : {16.f / 9.f, 21.f / 9.f}) {
                vhlang::current() = l, g_wide = wide_;
                const std::string say = std::string(vhlang::kCode[l]) + " at " + std::to_string(static_cast<int>(size * 100.f + 0.5f)) + " %, window " + std::to_string(static_cast<int>(wide_ * 100.f)) + ": ";
                const auto fill = [&](Notes& n) {
                    Note x;
                    x.title = "Bounty", x.text = "Whoever walked with you is gone", x.amount = "+ $250", n.add(x);
                    x = Note{}, x.title = "Car care", x.text = "Out of fuel. Use a can or call the roadside service (the part's page, or their keys)", n.add(x);
                    x = Note{}, x.kind = ALARM, x.title = "Police", x.text = "Somebody saw you and is calling them. Aim at them to stop the call", n.add(x);
                    x = Note{}, x.kind = RECEIPT, x.text = "Whoever walked with you goes their own way: a mission or activity began", n.add(x);
                    TaskLine t;
                    t.key = "a", t.left = "A witness calls the police", t.mid = "7 s", t.right = "$120", t.progress = 0.4f, n.task(t);
                };
                bool cut = false, meet = false, over = false;
                for (int place = 0; place < 5; ++place)
                    for (const float mx : {200.f, 600.f, 840.f, 1100.f, 1500.f})
                        for (int kind = -1; kind < 3; ++kind) {
                            Notes n; Got g; Scene s;
                            s.size = size, s.place = place, s.self = {mx, 240.f, 230.f, 330.f};
                            if (kind == TALK || kind == DECIDE) s.person = {true, {mx < 960.f ? mx + 500.f : mx - 500.f, 300.f, 130.f, 200.f}};
                            fill(n);
                            if (kind >= 0) n.open(rich(g, kind, kind == CALL ? 0 : 4));
                            run(n, s, 0.6f), g_cuts = 0, paint(n, s);
                            cut = cut || g_cuts != 0;
                            meet = meet || !apart(n);
                            const float k = n.across() / kW;
                            for (const Box& b : n.shown()) over = over || meets(b, {s.self.x * k, s.self.y, s.self.w * k, 660.f});
                        }
                check(say + "nothing is cut", !cut);
                check(say + "no window lies on another or leaves the picture", !meet);
                check(say + "none lies over yourself", !over);
                bool besideShop = true, shopCut = false;
                for (const int look : {SHELF, MACHINE, COUNTER})
                    for (const int window : {W_CARD, W_STRIP})
                        for (const float letters : {0.9f, 1.f, 1.3f})
                            for (const bool told : {false, true}) {
                                const vhlaunchui::Fit f = fitOf(wide_, look, window, letters);
                                const Box shop = window == W_CARD ? Box{1920.f - 640.f, 60.f, 600.f, 900.f} : Box{80.f, 760.f, 1760.f, 280.f};
                                const NoteSpot spot = noteSpotOf(window, shop, f, told);
                                Notes n; Scene s;
                                s.size = size, s.menu = true, s.menuMid = spot.mid, s.menuFloor = spot.floor, s.menuRoom = spot.room;
                                Note x;
                                x.kind = RECEIPT, x.text = "Whoever walked with you goes their own way: a mission or activity began", n.add(x);
                                run(n, s, 0.5f), g_cuts = 0, paint(n, s);
                                const Box there{(f.ox + f.kx * shop.x / kW) * n.across(), (f.oy + f.ky * shop.y / kH) * kH, f.kx * shop.w / kW * n.across(), f.ky * shop.h};
                                shopCut = shopCut || g_cuts != 0;
                                besideShop = besideShop && n.shown().size() == 1 && apart(n) && !meets(n.shown()[0], there);
                            }
                check(say + "a result beside the window of a shop", besideShop && !shopCut);
            }
    vhlang::current() = 0, g_wide = 16.f / 9.f;
}
// What is written stands out from the denser patch behind it, whatever the game shows there: white sand or night.
struct Layer { std::vector<float> p; uint32_t rgba; };
static std::vector<Layer> g_layers;
static double g_worst = 21.0;
static std::string g_worstSay;
static bool holds(const std::vector<float>& p, float x, float y) {
    bool in = false;
    for (size_t i = 0, j = p.size() / 2 - 1; i < p.size() / 2; j = i++)
        if ((p[2 * i + 1] > y) != (p[2 * j + 1] > y) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i]) in = !in;
    return in;
}
static double light(const double* c) {
    const auto part = [](double v) { return v /= 255.0, v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * part(c[0]) + 0.7152 * part(c[1]) + 0.0722 * part(c[2]);
}
static void lRect(float x, float y, float w, float h, uint32_t rgba) { g_layers.push_back({{x, y, x + w, y, x + w, y + h, x, y + h}, rgba}); }
static void lPoly(const float* p, int n, uint32_t rgba) { g_layers.push_back({{p, p + 2 * n}, rgba}); }
static void lText(const char* s, float x, float y, float size, uint32_t rgba, int align) {
    if (!*s || ((rgba & 0xFF) < 0xC0 && (!(rgba >> 8) || (rgba >> 8) == 0xFFFFFF))) return;  // faint black or white: the shadow under a word
    const float w = wide(s, size * kH) / kW, at = align == 2 ? x - w / 2 : align == 1 ? x : x + w / 2;
    for (const double back : {0.0, 255.0}) {
        double c[3] = {back, back, back}, ink[3];
        for (const Layer& l : g_layers) {
            if (!holds(l.p, at, y + size / 2)) continue;
            const double a = (l.rgba & 0xFF) / 255.0;
            for (int i = 0; i < 3; ++i) c[i] += ((l.rgba >> (24 - 8 * i) & 0xFF) - c[i]) * a;
        }
        const double a = (rgba & 0xFF) / 255.0;
        for (int i = 0; i < 3; ++i) ink[i] = c[i] + ((rgba >> (24 - 8 * i) & 0xFF) - c[i]) * a;
        const double one = light(c) + 0.05, two = light(ink) + 0.05, is = std::max(one, two) / std::min(one, two);
        if (is < g_worst) g_worst = is, g_worstSay = s;
    }
}
static void smallColours() {
    const Canvas c{lRect, lPoly, lText, nullptr, false, &g_cuts};
    g_colour = [](uint32_t x) { return vhtheme::colour(x); };
    for (int mode = 0; mode < vhtheme::kModeCount; ++mode)
        for (int skin = 0; skin < vhtheme::kSkinCount; ++skin)
            for (const float solid : {0.f, 0.3f, 0.7f, 1.f}) {
                vhtheme::mode() = mode, vhtheme::skin() = skin, g_dark = mode == vhtheme::DARK, g_solid = solid, g_worst = 21.0;
                float ground = 0.f;
                for (const int kind : {-1, int(TALK), int(DECIDE), int(CALL)}) {
                    Notes n; Got g; Scene s = person(900.f, 250.f, 150.f, 220.f);
                    Note x;
                    x.title = "Bounty", x.text = "Whoever walked with you is gone", x.amount = "+ $250", n.add(x);
                    x = Note{}, x.kind = ALARM, x.title = "Police", x.text = "Somebody saw you", n.add(x);
                    x = Note{}, x.kind = RECEIPT, x.text = "Car repaired", n.add(x);
                    if (kind >= 0) n.open(rich(g, kind, kind == CALL ? 0 : 7));
                    run(n, s, 1.f), g_layers.clear(), n.draw(c, dressed(s));
                    if (kind == TALK) {
                        const Box b = n.panel();
                        for (const Layer& l : g_layers) if (!l.p.empty() && std::fabs(*std::max_element(l.p.begin(), l.p.end()) - (b.x + b.w) / kW) < 0.3f && holds(l.p, (b.x + 4.f) / kW, (b.y + b.h / 2) / kH)) ground = std::max(ground, static_cast<float>(l.rgba & 0xFF) / 255.f);
                    }
                }
                const std::string say = std::string(vhtheme::modeName(mode)) + ", " + vhtheme::skinName(skin) + ", " + std::to_string(static_cast<int>(solid * 100.f + 0.5f)) + " % solid: ";
                check(say + "the words can be read, at worst " + std::to_string(g_worst).substr(0, 4) + " for \"" + g_worstSay + "\"", g_worst >= (solid < 0.2f ? 3.5 : 4.0));
                if (solid > 0.f && solid < 0.9f) check(say + "its ground is " + std::to_string(ground).substr(0, 4), mode == vhtheme::HIGH_CONTRAST ? ground > 0.87f : ground < solid + 0.1f);
            }
    vhtheme::mode() = 0, vhtheme::skin() = 0, g_dark = true, g_solid = 0.3f, g_colour = [](uint32_t x) { return x; };
}
// The row is changed while something is up: the question stays open and stands well in the other look at once.
static void switching() {
    Notes n; Got g; Scene s = person(900.f, 300.f, 150.f, 220.f);
    s.self = {500.f, 240.f, 230.f, 330.f};
    n.open(talk(g)), n.add(info("Hello"));
    for (int i = 0; i < 6; ++i) {
        g_small = i % 2 == 0;
        run(n, s, 0.1f), paint(n, s);
        const Box b = n.panel();
        check("changed while it is open: still there, clear of the face", n.current() && g.times == 0 && b.ok() && !meets(b, s.person.face) && drew("Option 2") && drew("Hello"));
    }
    g_small = true, press(n, s, 2);
    check("and it still answers once", g.times == 1 && g.id == "o2");
}

// What stood in the last picture and where: the pictures of your cars wait only for what lies on the car (2026-12-28).
static void lying() {
    using namespace vinco::carpics;
    const auto cut = [](const Notes& n, float x, float y) {  // a car 420 x 210 there
        std::array<Spot, 8> at;
        for (size_t i = 0; i < 8; ++i) at[i] = {(x + (i & 1 ? 420.f : 0.f)) / 1920.f, (y + (i & 2 ? 210.f : 0.f)) / 1080.f, true};
        std::vector<vinco::carpics::Box> lies;
        for (const auto& l : n.lying()) lies.push_back({l.at.x, l.at.y, l.at.w, l.at.h});
        return cropOf(at, 1920.f, 1080.f, lies).cut;
    };
    const auto has = [](const Notes& n, const char* what, const char* text) {
        return std::any_of(n.lying().begin(), n.lying().end(), [&](const Notes::Lying& l) { return !strcmp(l.what, what) && l.text == text && l.at.ok() && l.at.x >= 0.f && l.at.x + l.at.w <= kW; });
    };
    Notes n;
    Scene s;
    Prompt p;
    p.text = "View and buy", p.right = "$624,000", p.near_ = p.seen = true, p.sx = 700.f, p.sy = 520.f, p.dist = 6.f;
    n.prompt(p);
    s.self = {600.f, 380.f, 200.f, 260.f};
    run(n, s, 1.f), paint(n, s);
    check("a hint is said with its place", n.lying().size() == 1 && has(n, "the hint", "View and buy"));
    const vhnote::Box at = n.lying().empty() ? vhnote::Box{} : n.lying()[0].at;
    check("beside the car it holds up no picture", cut(n, 1250.f, 500.f) == Cut::ok);
    check("on the car it does", cut(n, at.x - 60.f, at.y - 60.f) == Cut::covered);
    check("in the margin round the car as well", cut(n, at.x + at.w + 10.f, at.y - 60.f) == Cut::covered);
    n.add(info("Hello")), run(n, s, 1.f), paint(n, s);
    check("a message counts as well, and lies where it is drawn", n.lying().size() == 2 && has(n, "the message", "Hello") && cut(n, 1250.f, 500.f) == Cut::ok);
    Scene off = s;
    off.hidden = true, paint(n, off);
    check("nothing drawn, nothing lies there", n.lying().empty());
    paint(n, s), n.nothingDrawn();
    check("the same when the menu does not draw it", n.lying().empty());
}

// One with a number of its own (a hint of a mod, a tip of the game): whoever told it knows whether it stands, and can take it away.
static void numbered() {
    Notes n;
    Scene s;
    Note a = info("Press the key again to stop.");
    a.title = "Fishing", a.id = 77, a.seconds = 50.f;
    n.add(a);
    check("numbered: told, not there yet", !n.stands(77) && !n.stands(0));
    Scene off = s;
    off.hidden = true, run(n, off, 0.5f);
    check("numbered: nothing stands while everything is hidden", !n.stands(77));
    run(n, s, 0.1f), paint(n, s);
    check("numbered: it stands", n.stands(77) && drew("Fishing") && drew("Press the key"));
    run(n, s, 40.f);
    check("numbered: it may stay for as long as it was asked for", n.stands(77));
    a.id = 78, n.add(a);
    check("numbered: said again it is one window, under the newest number", n.notes().size() == 1 && n.stands(78) && !n.stands(77));
    check("numbered: taken away once", !n.gone(77) && !n.gone(0) && n.gone(78) && !n.gone(78) && n.notes().empty());
}
// What a training brought: a bar under the words, and where it stood before.
static void bars() {
    Notes n, bare;
    Scene s;
    Note a = info("Level 3 of 4, up from 2. More health, more muscle.");
    a.title = "Strength";
    bare.add(a), run(bare, s, 1.f), paint(bare, s);
    const int without = g_shapes;
    a.progress = 0.75f, a.before = 0.5f;
    n.add(a), run(n, s, 1.f), paint(n, s);
    check("bar: drawn with both marks", g_shapes >= without + 3 && drew("Strength"));
    check("bar: the window is higher by it", !n.lying().empty() && !bare.lying().empty() && n.lying()[0].at.h > bare.lying()[0].at.h + 5.f);
    if (g_small) check("bar: inside the picture", apart(n));
    for (const auto& [to, from] : {std::pair{0.f, -1.f}, std::pair{1.25f, 1.f}, std::pair{0.25f, 0.5f}}) {
        Notes o;
        a.progress = to, a.before = from, o.add(a), run(o, s, 1.f), paint(o, s);
        check("bar: any value can be drawn", !o.lying().empty() && o.lying()[0].at.w < 700.f);
    }
}

int main(int argc, char** argv) {
    {
        bool in = true;
        const auto cut = vhnote::lines("Aaa: " + std::string(100, 'x') + " end", 300.f, 20.f, 9);
        for (const std::string& l : cut) in = in && vhnote::wide(l, 20.f) <= 300.5f;
        check("a very long word stays in the box", in && cut.size() > 2 && cut.back().find("end") != std::string::npos);
    }
    check("sums have their comma", vhnote::withCommas("$49999 is held, $300 and $1234567, $1,234 and 5000") == "$49,999 is held, $300 and $1,234,567, $1,234 and 5000" &&
                                       vhnote::withCommas("$") == "$" && vhnote::withCommas("-$1000.50") == "-$1,000.50");
    notes(), full(), steps(), talks(), places(), quietTimes(), callsAndDecisions(), languages(argc > 1 ? argv[1] : "");
    asBefore(), lying(), numbered(), bars(), calmer();
    g_small = true;  // the same rules in the small look
    notes(), full(), talks(), places(), quietTimes(), callsAndDecisions(), languages(argc > 1 ? argv[1] : "");
    lying(), numbered(), bars(), calmer(), smallPlaces(), smallClicks(), smallTogether(argc > 1 ? argv[1] : ""), smallColours(), switching();
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
