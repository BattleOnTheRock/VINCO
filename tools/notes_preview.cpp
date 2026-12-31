// Draws the notification and question panels (menu/notes_core.h) without the game: prints what it draws (preview_records.h);
// tools/launch_preview.py turns that into a picture. Usage: notes_preview <scene> <lang 0|1|2> <source folder> [size]
// scene: notes, talk, edge, call, decide, more, long (ten answers), answers (the talk menu, the game's own two below; read: with its words), says (somebody only says something), result (one line), guide (small look only)
// At the end, as many as you like: --look small|before (default small, as in the menu), --solid 0 to 1, --mode 0 to 2 (the menu's colours),
// --wide 1.777 (the window), --place 0 to 4 (news), --person x y w h, --self x y w h (pixels of 1920 x 1080), --shop mid floor room (beside the
// window of a shop), --bare (no made-up widgets)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/notes_core.h"
#include "../menu/theme.h"
#include "preview_records.h"

#include <cstdio>
#include <cstdlib>

using namespace vhnote;
static int g_cuts = 0;
static void px(float x, float y, float w, float h, uint32_t c) {  // a piece of the made-up street
    const preview::StandIn mark;
    preview::rect(x / kW, y / kH, w / kW, h / kH, c);
}
static void person(float x, float y, float h) {  // a stand-in: head and body
    px(x - h * 0.16f, y, h * 0.32f, h * 0.36f, 0xB98F72FF), px(x - h * 0.34f, y + h * 0.38f, h * 0.68f, h * 1.9f, 0x46566EFF);
}
int main(int argc, char** argv) {
    bool small = true, bare = false;
    float solid = 0.3f, wide = 16.f / 9.f, shop[3] = {0.f, 0.f, 0.f};
    int news = 3, mode = 0;
    Box who{}, self{};
    const auto number = [&](int i) { return i < argc ? static_cast<float>(std::atof(argv[i])) : 0.f; };
    int plain = argc;
    for (int i = 1; i < argc; ++i) {
        const std::string word = argv[i];
        if (word.rfind("--", 0) == 0) plain = std::min(plain, i);
        if (word == "--look" && i + 1 < argc) small = std::string(argv[i + 1]) != "before";
        else if (word == "--solid") solid = number(i + 1);
        else if (word == "--mode") mode = static_cast<int>(number(i + 1));
        else if (word == "--wide") wide = number(i + 1);
        else if (word == "--place") news = static_cast<int>(number(i + 1));
        else if (word == "--person") who = {number(i + 1), number(i + 2), number(i + 3), number(i + 4)};
        else if (word == "--self") self = {number(i + 1), number(i + 2), number(i + 3), number(i + 4)};
        else if (word == "--shop") shop[0] = number(i + 1), shop[1] = number(i + 2), shop[2] = number(i + 3);
        else if (word == "--bare") bare = true;
    }
    argc = plain;
    const std::string scene = argc > 1 ? argv[1] : "talk";
    if (argc > 3) vhlang::load(argv[3]);
    vhlang::current() = argc > 2 ? std::atoi(argv[2]) : 0;
    Canvas c{preview::rect, preview::shape, preview::text, preview::picture, false, &g_cuts, preview::blend};
    vhtheme::mode() = std::clamp(mode, 0, vhtheme::kModeCount - 1);
    Scene s;
    if (small) wear(s, vhtheme::mode() == vhtheme::DARK, vhtheme::colour, solid);
    s.wide = wide;
    s.still = true, s.dt = 0.02f, s.size = argc > 4 ? static_cast<float>(std::atof(argv[4])) : 1.f, s.place = news;
    const auto wait = [&](Notes& n, float t) { for (; t > 0.f; t -= 0.02f) n.tick(s, {}); };
    px(0, 0, 1920, 620, 0x8FA9BFFF), px(0, 620, 1920, 460, 0x6C6A62FF), px(0, 300, 420, 420, 0x9C8F80FF), px(1450, 240, 470, 480, 0xA79A8AFF);
    if (!bare) {
        s.taken = {{24.f, 838.f, 306.f, 206.f}, {1560.f, 860.f, 330.f, 190.f}};
        px(24, 838, 306, 206, 0x1A2230FF), px(1560, 860, 330, 190, 0x0E1118B0);
    }
    s.self = self;
    if (shop[1] > 0.f) s.menu = true, s.menuMid = shop[0], s.menuFloor = shop[1], s.menuRoom = shop[2];
    Notes n;
    Ask a;
    const bool edge = scene == "edge";
    if (scene == "notes" || scene == "more") {
        Note x;
        x.kind = RECEIPT, x.text = "Notifications look like this now", n.add(x);
        x = {}, x.kind = INFO, x.title = "Car care", x.text = "Out of fuel. Use a can or call the roadside service (the part's page, or their keys)", n.add(x);
        x = {}, x.kind = INFO, x.title = "Bounty", x.text = "Whoever walked with you is gone", x.amount = "+ $250", n.add(x);
        x = {}, x.kind = ALARM, x.title = "Police", x.text = "Somebody saw you and is calling them. Aim at them to stop the call", n.add(x);
        TaskLine t;
        t.key = "a", t.left = "Parcel 1 of 3", t.mid = "1:24", t.right = "$120", t.progress = 0.6f, n.task(t);
        t.key = "b", t.left = "A witness calls the police", t.mid = "7 s", t.right = "", t.progress = 0.55f, t.warn = true, n.task(t);
        t = {}, t.key = "c", t.left = "The hitchhiker wants your money: stop and throw them out, or lose $150", t.right = "64 s", n.task(t);
        Prompt p;
        p.text = "Fill up", p.right = "$42", p.near_ = p.seen = true, p.sx = 1180.f, p.sy = 600.f, n.prompt(p);
        wait(n, 0.5f);
    } else if (scene == "tips") {  // the game's tips, a mod's hint and what a training brought, in our look
        Note x;
        x.title = "Good to know", x.text = "Eating protein after a workout halves the time you need to recover.", x.id = 1, n.add(x);
        x = {}, x.title = "Fishing", x.text = "Press the key again to stop.", x.id = 2, n.add(x);
        x = {}, x.title = "Strength", x.text = "Level 3 of 4, up from 2. More health, more muscle.", x.progress = 0.75f, x.before = 0.5f, n.add(x);
        wait(n, 0.5f);
    } else if (scene == "training") {
        Note x;
        x.title = "Cardio", x.text = "Workout counted: 2. Level 2 of 4.", x.progress = 0.5f, n.add(x);
        x = {}, x.title = "Focus", x.text = "Level 2 of 4, down from 3. It drops when you do not train.", x.progress = 0.5f, x.before = 0.75f, n.add(x);
        TaskLine t;
        t.key = "train", t.left = "Training", t.mid = "14 s", t.right = "", t.progress = 0.55f, n.task(t);
        wait(n, 0.5f);
    } else if (scene == "talk" || edge) {
        const float x = edge ? 1500.f : 1010.f;
        if (!who.ok()) person(x, 330.f, 230.f), person(700.f, 420.f, 260.f), who = {x - 90.f, 320.f, 180.f, 260.f}, s.self = {610.f, 410.f, 190.f, 300.f};
        s.person = {true, who};
        a.kind = TALK, a.name = "Hungry stranger", a.text = "\"Could you spare something to eat?\"", a.level = 3;
        a.options = {{"a", "Buy a meal", "$15", "", false}, {"b", "Keep the money", "", "", true}, {"c", "Pain injection", "", "Not now", false}, {"d", "Not today", "", "", false}};
        n.open(a), wait(n, 0.6f);
    } else if (scene == "long" || scene == "says") {
        s.person = {who.ok(), who};
        a.kind = TALK, a.name = "Office worker", a.side = "Neutral", a.level = 2, a.text = scene == "says" ? "Do you have time? We could meet." : "I waited for you. Eight minutes, like an idiot. What happened?", a.seconds = 15.f;
        if (scene == "says") a.level = -1, a.side = "", a.seconds = 0.f;
        else a.options = {{"1", "What's your name?", "", "", false}, {"2", "What time is it?", "", "", false}, {"3", "Where are we here?", "", "", false}, {"4", "Where can I find ...", "\xE2\x80\xBA", "", false}, {"5", "Have you seen any police around?", "", "", false}, {"6", "Do you have any advice for me?", "", "", false}, {"7", "Let me ask you something else", "\xE2\x80\xBA", "", false}, {"8", "Provoke them", "", "", true}, {"9", "Back", "", "", false}};
        n.open(a), wait(n, scene == "says" ? 0.6f : 5.f);
    } else if (scene == "answers" || scene == "read") {
        if (!who.ok()) person(1010.f, 330.f, 230.f), person(700.f, 420.f, 260.f), who = {920.f, 320.f, 180.f, 260.f}, s.self = {610.f, 410.f, 190.f, 300.f};
        s.person = {true, who};
        a.kind = TALK, a.name = "Beach visitor", a.side = "Friendly", a.sideTone = T_GOOD, a.level = 3, a.text = "They greet you back";
        for (const char* t : {"Greet", "Compliment", "Small talk", "Give $20", "Come along", "Wait here", "Apologise", "Insult", "Threaten", "Send away"}) a.options.push_back({t, t, "", "", false});
        a.options[0].right = a.options[7].right = "spoken", a.options[7].danger = a.options[8].danger = true;
        const bool read = scene == "read";
        a.options.push_back({"game1", read ? "\"Ablehnen\"" : "The game's first answer", "the game's", "", false}), a.options.push_back({"game2", read ? "\"Zigarette geben\"" : "The game's second answer", "the game's", "", false});
        n.open(a), wait(n, 0.6f);
    } else if (scene == "result") {
        Note x;
        x.kind = RECEIPT, x.text = "Whoever walked with you goes their own way: a mission or activity began", n.add(x), wait(n, 0.5f);
    } else if (scene == "guide") {
        small::Guide g;
        g.title = say("Air service"), g.at = 2, g.all = 7, g.waits = true, g.next = "skip";
        const std::string step = say("Get into a machine. None there? At a landing pad or an airfield press *Put a helicopter here*: it costs a fifth of your pay.");
        bool bright = false, space = true;
        std::string word;
        const auto put = [&] { if (!word.empty()) g.words.push_back({word, bright ? 1 : 0, std::exchange(space, false)}); word.clear(); };
        for (const char ch : step) {
            if (ch == '*') put(), bright = !bright;
            else if (ch == ' ') put(), space = true;
            else word += ch;
        }
        put(), g.words.push_back({"Num 5", 2, true});
        const vhlaunchui::Fit f{nullptr, small::windowScale(wide)};
        const vhlaunchui::Fitting fit(c, f);
        const small::GuideShape o = small::guideOf(g, s.size);
        small::draw(small::Brush(fit.fitted, s.skin, s.solid, 1.f), g, o, 36.f, 96.f, s.size, 1.f);
    } else if (scene == "call") {
        a.kind = CALL, a.name = "Kim", a.text = "Do you have time? We could meet.", a.yes = "Let's meet", a.no = "Not today";
        n.open(a), wait(n, 5.f);
    } else {
        a.kind = DECIDE, a.name = "Vice City Hospital", a.text = "Broken leg, bruise", a.yes = "Treat me", a.no = "Leave", a.facts = {{"Open bills", "$420"}, {"Your money now", "$1,310"}};
        a.options = {{"a", "Full treatment", "$310", "", false}, {"b", "Drip and rest: full health", "$100", "", false}, {"c", "Pain injection", "$20", "", false}, {"d", "Everything the clinic offers", "", "", false}};
        n.open(a), wait(n, 0.6f);
        Input in;
        in.keys = {K_1};
        n.tick(s, in), wait(n, 0.2f);
    }
    n.draw(c, s);
    std::fprintf(stderr, "cuts %d\n", g_cuts);
}
