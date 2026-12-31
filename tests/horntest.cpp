// The horn: short, twice, long; it always ends, also when the car goes in the middle (menu/horn_core.h). No game.
#include "../menu/horn_core.h"

#include <string>
#include <vector>

#include "support/check.h"

using namespace vinco::horn;
using vtest::check;
namespace {
struct Heard { uint64_t at; uint32_t ms; bool stop; };
// Ticks every `frame` ms; from `gone` on the car is not there any more.
std::vector<Heard> run(Way way, uint64_t frame, uint64_t gone = ~0ull, uint64_t* ended = nullptr) {
    Horn h;
    std::vector<Heard> all;
    const uint64_t t0 = 5000;
    h.begin(way, t0);
    uint64_t t = t0;
    for (int i = 0; i < 2000 && h.on(); ++i, t += frame) {
        const Horn::Order o = h.step(t, t - t0 < gone);
        if (o.what != Horn::Do::nothing) all.push_back({t - t0, o.ms, o.what == Horn::Do::stop});
    }
    if (ended) *ended = h.on() ? ~0ull : t - t0;
    return all;
}
}  // namespace

int main() {
    for (const uint64_t frame : {5ull, 16ull, 35ull, 70ull, 150ull}) {
        const std::string at = " at " + std::to_string(frame) + " ms a frame";
        uint64_t end = 0;
        auto s = run(Way::shortly, frame, ~0ull, &end);
        check("short: one, at once" + at, s.size() == 1 && s[0].at == 0 && s[0].ms == 200 && !s[0].stop);
        check("short: over soon" + at, end <= 200 + 2 * frame, std::to_string(end));
        s = run(Way::twice, frame, ~0ull, &end);
        check("twice: two, the second after the first has ended" + at, s.size() == 2 && s[1].at >= s[0].at + s[0].ms + 100 && s[1].at <= 430 + frame);
        s = run(Way::longer, frame, ~0ull, &end);
        check("long: one, with an end" + at, s.size() == 1 && s[0].ms == 1600 && end <= 1600 + 2 * frame);
        s = run(Way::longer, frame, 500);
        check("the car goes: told to stop once" + at, s.size() == 2 && s[1].stop && s[1].at >= 500 && s[1].at < 500 + frame);
        s = run(Way::twice, frame, 300, &end);
        check("the car goes between the two: no second one, and nothing to stop" + at, s.size() == 1 && end != ~0ull);
    }
    Horn h;
    check("nothing asked: nothing", !h.on() && h.step(1, true).what == Horn::Do::nothing);
    h.begin(Way::twice, 1000);
    (void)h.step(1000, true);
    check("the game stood for five seconds: the second one is left out", h.step(6000, true).what == Horn::Do::nothing && !h.on());
    h.begin(Way::shortly, 1000);
    check("gone before the first tick: never sounded, so nothing to stop", h.step(1000, false).what == Horn::Do::nothing && !h.on());
    h.begin(Way::longer, 1000), (void)h.step(1000, true), h.begin(Way::shortly, 1200);
    check("pressed again: begins anew", h.step(1200, true).ms == 200);
    bool forever = false;
    for (const Way w : {Way::shortly, Way::twice, Way::longer})
        for (std::size_t i = 0; i < blastsOf(w).count; ++i) forever |= blastsOf(w).first[i].ms == 0 || blastsOf(w).first[i].ms > 2000;
    check("every one has an end the game itself knows, two seconds at most", !forever);
    return vtest::finish("horntest");
}
