// So many shots a pull (hook/shots.h), with a gun of the test: it shoots as long as the trigger is held and the game has not stopped it, at
// most once a frame, and not faster than its rate. What a frame has shot is seen in the next one, as in the game.
#include "../hook/shots.h"

#include <initializer_list>
#include <string>
#include <vector>

#include "support/check.h"

using namespace vinco::shots;
namespace {
struct Gun {
    int every = 80, magazine = 1000, most = 1;  // ms between two shots
    bool finish = true, sticky = false;
    int total = 0;
    uint64_t now = 100000, lastShot = 0;
    bool held = false, sign = false;
    int stopped = 0, heldOn = 0;
    float last = 0;
    Pull pull;
    Shot shot;
    // One frame. finger: the player's; the shots that fall in it.
    int frame(int ms, bool finger) {
        now += static_cast<uint64_t>(ms);
        const bool fell = shot.fell(sign, static_cast<float>(now - lastShot) / 1000.f, static_cast<float>(ms) / 1000.f);
        const Order o = pull.step({now, finger || held, fell, most, finish});
        held = o.hold, stopped += o.stop, heldOn += o.hold;
        const bool shoots = (finger || held) && !o.stop && magazine > 0 && now - lastShot >= static_cast<uint64_t>(every);
        sign = shoots || (sticky && sign && now - lastShot < 60);
        if (shoots) lastShot = now, --magazine, ++total;
        return shoots;
    }
    int press(const std::vector<int>& frames, int fingerMs, int restMs) {  // the shots of one pull and the rest after it
        const int before = total;
        int spent = 0;
        for (size_t i = 0; spent < fingerMs + restMs; ++i) {
            const int ms = frames[i % frames.size()];
            frame(ms, spent < fingerMs), spent += ms;
        }
        return total - before;
    }
};
const std::vector<std::vector<int>> kRates = {{16}, {35}, {60}, {100}, {150}, {35, 150}, {150, 35, 35, 80, 16}, {16, 16, 150}};
std::string text(const std::vector<int>& r) { std::string s; for (int ms : r) s += (s.empty() ? "" : "/") + std::to_string(ms); return s + " ms"; }
}  // namespace

int main() {
    for (const auto& r : kRates)
        for (const int every : {60, 90, 130})
            for (const bool sticky : {false, true}) {
                const std::string x = " (" + text(r) + ", a shot every " + std::to_string(every) + (sticky ? ", a sign that stays)" : ")");
                bool one = true, three = true, early = true;
                std::string saw;
                for (int again = 0; again < 5; ++again) {
                    Gun g;
                    g.every = every, g.sticky = sticky && every == 130;
                    g.frame(16, false);
                    for (int i = 0; i < again; ++i) g.frame(7, false);
                    one = one && g.press(r, 1500, 500) == 1 && g.press(r, 1500, 500) == 1;
                    g.most = 3;
                    const int n = g.press(r, 2000, 500);
                    three = three && n == 3;
                    const int e = g.press(r, 160, 1500);
                    early = early && e == 3;
                    saw += std::to_string(n) + "," + std::to_string(e) + " ";
                }
                check("single: one a pull" + x, one);
                check("burst: three a pull" + x, three, saw);
                check("burst: three also when let go early" + x, early, saw);
            }
    {
        Gun g;
        g.most = 0;
        check("automatic: as the game", g.press({16}, 1000, 200) > 10 && !g.stopped && !g.heldOn);
        g.most = 1;
        for (int i = 0; i < 4; ++i) g.frame(16, false);
        const int before = g.total;
        int pulls = 0;
        for (int i = 0; i < 10; ++i) pulls += g.press({16}, 60, 100) == 1;
        check("single: quick clicks, one each", pulls == 10 && g.total - before == 10, std::to_string(g.total - before));
        check("single never holds the trigger on", !g.heldOn);
    }
    {
        Gun g;
        g.most = 3, g.magazine = 2;
        g.press({16}, 60, 1500);
        check("burst with two rounds left: let go after the time", g.total == 2 && !g.held && g.heldOn * 16 < 700, std::to_string(g.heldOn));
        g.magazine = 100;
        check("... and the next pull is a whole one", g.press({16}, 60, 1000) == 3);
        g.finish = false;
        const int n = g.press({16}, 40, 600);
        check("burst that may not be held on: ends with the trigger", n >= 1 && n < 3, std::to_string(n));
    }
    {
        Gun g;
        g.most = 3;
        for (int i = 0; i < 6; ++i) g.frame(16, i < 3);
        const bool held = g.held;
        g.most = 0, g.frame(16, false);
        check("switched off in the middle of a burst: let go at once", held && !g.held);
        check("... and what was counted can still be read", g.pull.pulls() == 1 && g.pull.count() > 0);
        const int counted = g.pull.count();
        g.most = 1, g.frame(16, false);
        check("a shot nobody pulled for stops nothing", g.pull.count() == counted && !g.pull.step({g.now + 16, false, true, 1, false}).stop);
    }
    return vtest::finish("shotstest");
}
