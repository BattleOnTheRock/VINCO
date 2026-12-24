// Draws the notification and question panels (menu/notes_core.h) without the game: prints what it draws (preview_records.h);
// tools/launch_preview.py turns that into a picture. Usage: notes_preview <scene> <lang 0|1|2> <source folder> [size]
// scene: notes, talk, edge, call, decide, more
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/notes_core.h"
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
    const std::string scene = argc > 1 ? argv[1] : "talk";
    if (argc > 3) vhlang::load(argv[3]);
    vhlang::current() = argc > 2 ? std::atoi(argv[2]) : 0;
    Canvas c{preview::rect, preview::shape, preview::text, preview::picture, false, &g_cuts};
    Scene s;
    s.still = true, s.dt = 0.02f, s.size = argc > 4 ? static_cast<float>(std::atof(argv[4])) : 1.f, s.place = 3;
    const auto wait = [&](Notes& n, float t) { for (; t > 0.f; t -= 0.02f) n.tick(s, {}); };
    px(0, 0, 1920, 620, 0x8FA9BFFF), px(0, 620, 1920, 460, 0x6C6A62FF), px(0, 300, 420, 420, 0x9C8F80FF), px(1450, 240, 470, 480, 0xA79A8AFF);
    s.taken = {{24.f, 838.f, 306.f, 206.f}, {1560.f, 860.f, 330.f, 190.f}};
    px(24, 838, 306, 206, 0x1A2230FF), px(1560, 860, 330, 190, 0x0E1118B0);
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
    } else if (scene == "talk" || edge) {
        const float x = edge ? 1500.f : 1010.f;
        person(x, 330.f, 230.f), person(700.f, 420.f, 260.f);
        s.person = {true, {x - 90.f, 320.f, 180.f, 260.f}}, s.self = {610.f, 410.f, 190.f, 300.f};
        a.kind = TALK, a.name = "Hungry stranger", a.text = "\"Could you spare something to eat?\"", a.level = 3;
        a.options = {{"a", "Buy a meal", "$15", "", false}, {"b", "Keep the money", "", "", true}, {"c", "Pain injection", "", "Not now", false}, {"d", "Not today", "", "", false}};
        n.open(a), wait(n, 0.6f);
    } else if (scene == "call") {
        a.kind = CALL, a.name = "Kim", a.text = "Do you have time? We could meet.", a.yes = "Let's meet", a.no = "Not today";
        n.open(a), wait(n, 5.f);
    } else {
        a.kind = DECIDE, a.name = "Vice City Hospital", a.text = "Broken leg, bruise", a.yes = "Treat me", a.no = "Leave";
        a.options = {{"a", "Full treatment", "$310", "", false}, {"b", "Drip and rest: full health", "$100", "", false}, {"c", "Pain injection", "$20", "", false}, {"d", "Everything the clinic offers", "", "", false}};
        n.open(a), wait(n, 0.6f);
        Input in;
        in.keys = {K_1};
        n.tick(s, in), wait(n, 0.2f);
    }
    n.draw(c, s);
    std::fprintf(stderr, "cuts %d\n", g_cuts);
}
