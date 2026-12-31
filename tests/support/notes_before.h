// The look of the notices as it was before the small one (row "Talk and message windows": "As before"): scenes drawn with it, and what came
// out of the program before the small look existed (2026-12-26). Only sums are kept, so a changed place, size, colour or text is seen, and the
// rounding of another compiler is not. Included by notestest.cpp, which has notes_core.h.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace before {
struct Sums { int texts = 0, shapes = 0, corners = 0; double x = 0, y = 0, size = 0, colour = 0; };
inline Sums g_sums;
inline double tone(uint32_t c) { return (c >> 24) + 2.0 * (c >> 16 & 0xFF) + 3.0 * (c >> 8 & 0xFF) + 5.0 * (c & 0xFF); }
inline vhnote::Canvas canvas() {
    vhnote::Canvas c{};
    c.rect = [](float x, float y, float w, float h, uint32_t rgba) { ++g_sums.shapes, g_sums.x += (x + w) * 1920, g_sums.y += (y + h) * 1080, g_sums.colour += tone(rgba); };
    c.poly = [](const float* p, int n, uint32_t rgba) {
        ++g_sums.shapes, g_sums.corners += n, g_sums.colour += tone(rgba);
        for (int i = 0; i < n; ++i) g_sums.x += p[2 * i] * 1920, g_sums.y += p[2 * i + 1] * 1080;
    };
    c.text = [](const char* s, float x, float y, float size, uint32_t rgba, int align) {
        ++g_sums.texts, g_sums.x += x * 1920 + align, g_sums.y += y * 1080, g_sums.size += size * 1080, g_sums.colour += tone(rgba);
        for (; *s; ++s) g_sums.colour += static_cast<unsigned char>(*s);
    };
    return c;
}
struct Scene { std::string name; Sums sums; };
inline std::vector<Scene> scenes() {
    using namespace vhnote;
    std::vector<Scene> all;
    for (const float size : {0.9f, 1.f, 1.3f})
        for (int which = 0; which < 9; ++which) {
            Notes n;
            vhnote::Scene s;
            s.size = size, s.dt = 1.f / 60.f;
            s.taken = {{24.f, 838.f, 306.f, 206.f}, {1560.f, 860.f, 330.f, 190.f}};
            const char* const names[] = {"notices", "a talk beside a person", "a talk with a mark", "a talk without a person", "a call", "a decision", "somebody says something", "a result in the menu", "you stand in the way"};
            Ask a;
            a.name = "Marcus", a.text = "Hey. What is it? I have been waiting here for quite some time.";
            for (int i = 1; i <= 5; ++i) a.options.push_back({"o" + std::to_string(i), "Option " + std::to_string(i), i == 2 ? "$20" : "", i == 3 ? "Not now" : "", i == 4});
            Input in;
            float wait = 1.f;
            if (which == 0) {
                Note x;
                x.title = "Bounty", x.text = "Whoever walked with you is gone", x.amount = "+ $250", n.add(x);
                x = Note{}, x.kind = ALARM, x.title = "Police", x.text = "Somebody saw you and is calling them. Aim at them to stop the call", n.add(x);
                x = Note{}, x.kind = RECEIPT, x.text = "Car repaired", n.add(x);
                TaskLine t;
                t.key = "a", t.left = "Parcel 1 of 3", t.mid = "1:24", t.right = "$120", t.progress = 0.6f, n.task(t);
                s.place = 3;
            }
            if (which == 1 || which == 2 || which == 8) s.person = {true, {700.f, 250.f, 190.f, 300.f}};
            if (which == 2) a.level = 3, a.side = "Neutral", a.seconds = 15.f, wait = 4.f;
            if (which == 4) a.kind = CALL, a.options.clear(), a.yes = "Let's meet", a.no = "Not today";
            if (which == 5) a.kind = DECIDE, a.yes = "Treat me", a.no = "Leave", a.note = "Two missed weeks and the bailiff comes.";
            if (which == 6) a.options.clear();
            if (which == 7) { Note x; x.kind = RECEIPT, x.text = "Car repaired", n.add(x), s.menu = s.menuHead = true; }
            if (which == 8) s.self = {940.f, 250.f, 220.f, 320.f};
            if (which && which != 7) n.open(a);
            for (int i = 0; i < static_cast<int>(wait * 60.f); ++i) n.tick(s, in);
            if (which == 2 || which == 5) in.keys = {which == 2 ? K_DOWN : 2}, n.tick(s, in), in.keys.clear();
            if (which == 0) { TaskLine t; t.key = "a", t.left = "Parcel 1 of 3", t.mid = "1:24", t.right = "$120", t.progress = 0.6f, n.task(t), n.tick(s, in); }
            g_sums = {};
            const vhnote::Canvas c = canvas();
            n.draw(c, s);
            all.push_back({std::string(names[which]) + " at " + std::to_string(static_cast<int>(size * 100.f + 0.5f)) + " %", g_sums});
        }
    return all;
}
// What the program without the small look drew: one line for each scene, in their order.
inline const Sums kWas[] = {
    {10, 15, 420, 466320.2, 124072.4, 170.5, 58357},  // notices at 90 %
    {15, 16, 395, 404122.4, 179810.5, 187.4, 77552},  // a talk beside a person at 90 %
    {16, 21, 535, 569279.0, 224645.4, 199.0, 91701},  // a talk with a mark at 90 %
    {14, 15, 392, 334073.2, 344230.2, 174.1, 73518},  // a talk without a person at 90 %
    {8, 9, 252, 444382.1, 182270.5, 107.4, 42662},  // a call at 90 %
    {17, 23, 588, 531974.5, 316394.4, 219.7, 98900},  // a decision at 90 %
    {3, 3, 84, 83119.9, 77287.7, 41.4, 17113},  // somebody says something at 90 %
    {1, 3, 84, 154464.3, 9554.3, 18.0, 7667},  // a result in the menu at 90 %
    {15, 16, 395, 184385.7, 179810.5, 187.4, 77552},  // you stand in the way at 90 %
    {10, 15, 420, 463256.8, 125531.4, 189.4, 58357},  // notices at 100 %
    {15, 16, 395, 407194.4, 181530.2, 208.2, 77552},  // a talk beside a person at 100 %
    {16, 21, 535, 576350.8, 225080.1, 221.1, 91701},  // a talk with a mark at 100 %
    {14, 15, 392, 327778.2, 340499.1, 193.4, 73518},  // a talk without a person at 100 %
    {8, 9, 252, 439099.8, 184599.2, 119.3, 42662},  // a call at 100 %
    {17, 23, 588, 526228.3, 319420.0, 244.1, 98900},  // a decision at 100 %
    {3, 3, 84, 83075.4, 76892.1, 46.0, 17113},  // somebody says something at 100 %
    {1, 3, 84, 153795.7, 9753.4, 20.0, 7667},  // a result in the menu at 100 %
    {15, 16, 395, 174091.6, 181530.2, 208.2, 77552},  // you stand in the way at 100 %
    {10, 15, 420, 454066.5, 129908.2, 246.2, 58357},  // notices at 130 %
    {15, 16, 395, 416410.6, 186689.2, 270.7, 77552},  // a talk beside a person at 130 %
    {16, 21, 535, 597566.5, 226384.1, 287.4, 91701},  // a talk with a mark at 130 %
    {14, 15, 392, 308893.3, 329306.1, 251.4, 73518},  // a talk without a person at 130 %
    {8, 9, 252, 423252.9, 191585.4, 155.1, 42662},  // a call at 130 %
    {17, 23, 588, 508989.8, 328496.6, 317.3, 98900},  // a decision at 130 %
    {3, 3, 84, 82942.0, 75705.4, 59.8, 17113},  // somebody says something at 130 %
    {1, 3, 84, 151790.2, 10350.8, 26.0, 7667},  // a result in the menu at 130 %
    {15, 16, 395, 143209.5, 186689.2, 270.7, 77552},  // you stand in the way at 130 %
};
inline bool same(const Sums& a, const Sums& b) {
    const double slack = 0.05 * (a.corners + a.texts + a.shapes) + 0.5;  // a twentieth of a pixel for each corner
    return a.texts == b.texts && a.shapes == b.shapes && a.corners == b.corners && std::fabs(a.x - b.x) < slack && std::fabs(a.y - b.y) < slack && std::fabs(a.size - b.size) < 0.5 && std::fabs(a.colour - b.colour) < 12.0;
}
}  // namespace before
