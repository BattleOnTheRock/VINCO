// The camera of the studios as pure numbers (menu/studio_view.h): what a view shows, and how it glides from one to the next. No game.
#include "../menu/file_core.h"
#include "../menu/studio_view.h"

#include <initializer_list>
#include <limits>

#include "support/check.h"

using namespace studioview;

namespace {
bool near(float a, float b, float most = 0.001f) { return std::fabs(a - b) <= most; }

// How far above the middle of the picture a point HIGH over the character's middle stands: 1 = the upper edge, -1 = the lower one.
float inPicture(const View& v, float high) {
    const float down = std::atan2(v.up - v.look, v.dist), to = std::atan2(high - v.up, v.dist);
    return std::tan(to + down) / std::tan(v.fov * 0.5f * 0.01745329252f);
}
}  // namespace

int main(int argc, char** argv) {
    for (const auto& [middle, height] : {std::pair{0.62f, 0.80f}, {0.28f, 1.00f}, {-0.48f, 1.20f}, {-0.05f, 2.20f}}) {
        const View v = viewOf(middle, height);
        const std::string of = " of " + std::to_string(height) + " m";
        check("the middle is the middle of the picture" + of, near(inPicture(v, middle), 0.f));
        check("the top lies on the upper edge" + of, near(inPicture(v, middle + height / 2), 1.f, 0.03f), std::to_string(inPicture(v, middle + height / 2)));
        check("the bottom lies on the lower edge" + of, near(inPicture(v, middle - height / 2), -1.f, 0.03f), std::to_string(inPicture(v, middle - height / 2)));
    }
    check("never closer than 1.2 m", near(viewOf(0.68f, 0.30f).dist, 1.2f) && viewOf(0.f, 0.f).dist >= 1.2f);
    const View knees = viewOf(-0.5f, 1.2f), feet = viewOf(-0.85f, 0.7f, kLens, kRiseFeet);
    check("the camera stands a twentieth of the distance above what it looks at", near(knees.up - knees.look, knees.dist / 20.f));
    check("for the feet a fifth", near(feet.up - feet.look, feet.dist / 5.f));
    check("a shot is a view with a turn", near(shotOf(0.38f, 1.f, 180.f).turn, 180.f) && near(shotOf(0.38f, 1.f).dist, viewOf(0.38f, 1.f).dist));

    check("no time, no way", glide(1.f, 5.f, 0.f) == 1.f && glide(1.f, 5.f, -1.f) == 1.f);
    check("not a number for the time: stay", glide(1.f, 5.f, std::numeric_limits<float>::quiet_NaN()) == 1.f);
    check("two steps of 8 ms are one of 16 ms", near(glide(glide(1.f, 5.f, 0.008f), 5.f, 0.008f), glide(1.f, 5.f, 0.016f), 0.00001f));
    const auto after = [](int frames, float seconds) {
        float v = 0.f;
        for (int i = 0; i < frames; ++i) v = glide(v, 1.f, seconds / static_cast<float>(frames));
        return v;
    };
    check("a quarter of a second does 95 % of the way", near(after(1, 0.25f), 0.95f, 0.005f));
    check("the frame rate does not matter", near(after(4, 0.25f), after(60, 0.25f), 0.0005f));
    check("a long pause does not pass the goal", glide(0.f, 1.f, 30.f) <= 1.f && glide(3.f, 1.f, 30.f) >= 1.f);
    Shot s = shotOf(-0.05f, 2.2f);
    const Shot to = shotOf(0.38f, 1.f, 180.f), before = s;
    glide(s, to, 0.1f);
    const auto between = [](float a, float v, float b) { return a == b ? v == a : (v - a) * (b - v) > 0.f; };
    check("a shot glides in all its values", between(before.dist, s.dist, to.dist) && between(before.up, s.up, to.up) && between(before.look, s.look, to.look) &&
                                                 between(before.fov, s.fov, to.fov) && between(before.turn, s.turn, to.turn));

    // The clock of both studios: ten seconds are ten seconds at every frame rate, and no tick is counted longer than it was.
    using Time = Steps::Clock::time_point;
    using std::chrono::nanoseconds;
    for (const int fps : {15, 30, 60, 120, 240, 1000}) {
        Steps steps;
        Time t{nanoseconds(5'000'000'000)};
        steps.next(t);
        const nanoseconds one(1'000'000'000 / fps);
        double all = 0;
        bool even = true;
        for (int i = 0; i < fps * 10; ++i) {
            const float step = steps.next(t += one);
            all += step, even = even && near(step, 1.f / static_cast<float>(fps), 0.00001f);
        }
        check("ten seconds at " + std::to_string(fps) + " fps, all steps alike", even && std::fabs(all - 10.0) < 0.01, std::to_string(all));
    }
    Steps steps;
    const Time t{nanoseconds(5'000'000'000)};
    check("the first tick counts as one of 60 fps", near(steps.next(t), 0.016f));
    check("the same moment again: no time", steps.next(t) == 0.f);
    check("a pause counts as a tenth of a second", near(steps.next(t + std::chrono::minutes(1)), 0.1f));
    check("a clock that goes back: no time", steps.next(t) == 0.f);
    // A loading screen or the player's death closes an open studio; a body that is dead for one look does not.
    {
        TakenOver taken;
        check("playing: nothing takes over", !taken.look(false, false, 1000) && !taken.look(false, false, 999999));
        check("a loading screen: at once", taken.look(true, false, 1000) && !taken.look(false, false, 1016));
        check("dead: not at the first look", !taken.look(false, true, 2000) && !taken.look(false, true, 2000 + TakenOver::kDeadFor - 1));
        check("... but when it stays", taken.look(false, true, 2000 + TakenOver::kDeadFor) && taken.look(false, true, 9000));
        check("alive again: over", !taken.look(false, false, 9016));
        check("dead for one look while a body is exchanged: nothing", !taken.look(false, true, 10000) && !taken.look(false, false, 10016) && !taken.look(false, true, 10000 + TakenOver::kDeadFor + 100));
        TakenOver early;
        check("dead at a clock of 0 counts from there", !early.look(false, true, 0) && early.look(false, true, TakenOver::kDeadFor));
    }
    for (const auto& [studio, asks] : {std::pair{"vehicle_studio.inc", "if (g_open && gameTakesOver()) close(), tellTakenOver();"},
                                       std::pair{"character_studio.inc", "if (g_open && vstudio::gameTakesOver()) close(), vstudio::tellTakenOver();"},
                                       std::pair{"weapon_studio.inc", "if (g_open && vstudio::gameTakesOver()) close(), vstudio::tellTakenOver();"}}) {
        std::string source;
        if (argc < 2) break;
        const bool there = filecore::readWhole(std::filesystem::path(argv[1]) / studio, source) == filecore::Read::done;
        const size_t tick = source.find("\nvoid tick() {\n"), asked = source.find(asks, tick == std::string::npos ? 0 : tick);
        check(std::string("its tick closes it when the game takes over: ") + studio, there && tick != std::string::npos && asked != std::string::npos && asked - tick < 400);
    }
    for (const char* studio : {"character_studio.inc", "wardrobe_studio.inc"}) {
        std::string source;
        if (argc < 2) break;
        const bool there = filecore::readWhole(std::filesystem::path(argv[1]) / studio, source) == filecore::Read::done;
        const size_t set = source.find("g_dt = steps.next()");
        check(std::string("its time comes from there and from nowhere else: ") + studio, there && set != std::string::npos && source.find("g_dt = ", set + 1) == std::string::npos);
    }
    return vtest::finish("studioviewtest");
}
