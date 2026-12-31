// What the comparison of the two pictures of the real mirror measures and concludes (menu/release_mirror_judge.h), on made-up pictures: a soft
// and noisy reflection against a sharp picture, one that is only noisier, a white ground, a strip, one that is washed out, no pictures.
#include <cmath>
#include <string>
#include <vector>

#include "../menu/release_mirror_judge.h"
#include "support/check.h"

using namespace vhcompare;
using vtest::check;

namespace {
Look seen(made::Kind kind, bool evening, bool car = false, unsigned seed = 1, int many = 8) {
    made::Scene s;
    s.kind = kind, s.evening = evening, s.car = car, s.seed = seed;
    return look(made::series(s, many));
}
Measured measure(made::Kind kind) {
    Measured m;
    m.tries = 2, m.drawn = 99.0, m.sway = 0.02, m.drivingWhite = m.drivingWhiteA = 1.0, m.steady = m.back = Answer::yes, m.paceA = {10.0, 10.0}, m.paceB = {10.5, 10.7};
    for (std::size_t i = 0; i < 2; ++i) {
        const bool late = i == 1;
        const Look a = seen(made::reflection, late, false, 11), again = seen(made::reflection, late, false, 77), b = seen(kind, late, false, 5), after = seen(kind, late, false, 91), car = seen(kind, late, true, 6);
        m.third[i] = thirds(a, b), m.calm[i] = thirds(a, again), m.compared[i] = true;
        m.road[i] = late ? 70.0 : 150.0;
        m.ground[i] = groundOf({b.white, a.white, b.flat, m.road[i], changed(b, car, made::kCar), changed(b, after, made::kCar)});
        m.sharp[i] = sharpness(a, b);
    }
    return m;
}
std::string all(const Verdict& v) { return v.word + ": " + v.why + " | " + v.filled.why + " | " + v.ground.why + " | " + v.sharper.why; }

void sharp() {
    const Look a = seen(made::reflection, false, false, 3), b = seen(made::sharp, false, false, 4), loud = seen(made::noisy, false, false, 5), again = seen(made::reflection, false, false, 6);
    const Sharp up = sharpness(a, b), same = sharpness(a, loud), self = sharpness(a, again);
    check("the sharp one is sharper", up.gain() > kSharper, std::to_string(up.gain()));
    check("more noise alone is not sharper", std::fabs(same.gain() - 1.0) < 0.1, std::to_string(same.gain()) + " with noise " + std::to_string(loud.noise) + " against " + std::to_string(a.noise));
    check("the noise is told", loud.noise > 1.8 * a.noise && a.noise > 5.0 && b.noise < 3.0);
    check("the same again is the same", std::fabs(self.gain() - 1.0) < 0.05, std::to_string(self.gain()));
    // a plain measure of edges would be fooled: that is what this one is for
    const auto plain = [](const Image& p) { double s = 0; for (int y = 0; y < p.h; ++y) for (int x = 1; x < p.w; ++x) { const double d = light(p, x, y) - light(p, x - 1, y); s += d * d; } return s; };
    made::Scene quiet, noisy;
    noisy.kind = made::noisy;
    check("the plain measure takes noise for detail", plain(made::picture(noisy)) > 2.0 * plain(made::picture(quiet)));
    // brighter and with more contrast: not sharper
    auto brighter = made::series({made::reflection, false, true, 8}, 8);
    for (Image& p : brighter) for (uint8_t& c : p.px) c = static_cast<uint8_t>(std::min(255, c * 2));
    const Sharp bright = sharpness(seen(made::reflection, true, false, 9), look(brighter));
    check("more contrast is not sharper", std::fabs(bright.gain() - 1.0) < 0.1, std::to_string(bright.gain()));
    // a glass that sways by a point or two
    auto sways = made::series({made::sharp, false, false, 10}, 8);
    for (std::size_t i = 0; i < sways.size(); ++i) {
        const Image was = sways[i];
        const int by = static_cast<int>(i % 3);
        for (int y = 0; y < was.h; ++y) for (int x = 0; x < was.w; ++x) for (int k = 0; k < 3; ++k) sways[i].px[static_cast<std::size_t>((y * was.w + x) * 3 + k)] = was.px[static_cast<std::size_t>((y * was.w + std::min(was.w - 1, x + by)) * 3 + k)];
    }
    const Look swayed = look(sways);
    check("a sway is taken out", swayed.moved == 2 && sharpness(b, swayed).gain() > 0.9, std::to_string(sharpness(b, swayed).gain()) + ", moved " + std::to_string(swayed.moved));
    check("two pictures are too few", !sharpness(a, seen(made::sharp, false, false, 4, 2)).ok());
    check("a white glass has no sharpness", !sharpness(a, look(std::vector<Image>(8, {480, 168, std::vector<uint8_t>(480 * 168 * 3, 255)}))).ok());
}
void ground() {
    const auto at = [](double white, double flat, double road, double car, double calm) { return groundOf({white, 1.0, flat, road, car, calm}); };
    check("a car that shows on a dark ground", at(2, 20, 150, 60, 1) == Ground::there);
    check("a car in a ground too bright", at(70, 20, 150, 60, 1) == Ground::washed);
    check("white, the road is not, no car: missing", at(99, 0, 150, 0, 0) == Ground::missing);
    check("one flat colour that is not white: missing", at(0, 0.5, 150, 0, 0) == Ground::missing);
    check("white, and so is the road: cannot be told", at(99, 0, 254, 0, 0) == Ground::unknown);
    check("white, and the road was not measured", at(99, 0, NAN, 0, 0) == Ground::unknown);
    check("white, and no car could be put there", at(99, 0, 150, NAN, NAN) == Ground::unknown);
    check("something drove by", at(99, 0, 150, 30, 25) == Ground::unknown);
    check("a picture without the car", at(3, 20, 150, 1, 1) == Ground::unknown);
    check("no picture", groundOf({}) == Ground::unknown);
}
void verdicts() {
    Verdict v = judge(measure(made::sharp));
    check("the good one is kept", v.word == "KEEP", all(v));
    v = judge(measure(made::whiteGround));
    check("a white ground goes", v.word == "REMOVE" && v.ground.is == Answer::no, all(v));
    v = judge(measure(made::strip));
    check("a strip goes", v.word == "REMOVE" && v.filled.is == Answer::no, all(v));
    v = judge(measure(made::washedOut));
    check("washed out: look", v.word == "LOOK" && v.ground.is == Answer::open, all(v));
    v = judge(measure(made::noisy));
    check("only noisier is never kept", v.word == "LOOK" && v.sharper.is != Answer::yes, all(v));
    v = judge({});
    check("nothing measured is no pass", v.word == "LOOK" && v.filled.is == Answer::open && v.ground.is == Answer::open && v.sharper.is == Answer::open && v.cost.is == Answer::open && v.steady.is == Answer::open, all(v));
    const auto with = [](auto change) { Measured m = measure(made::sharp); change(m); return judge(m); };
    check("refused twice", with([](Measured& m) { m.refusals = 2, m.refused = "the game did not take it"; }).word == "REMOVE");
    check("refused once", with([](Measured& m) { m.refusals = 1, m.refused = "the game did not take it"; }).word == "LOOK");
    check("a fault", with([](Measured& m) { m.faults = 1; }).word == "REMOVE");
    for (const double drawn : {0.0, static_cast<double>(NAN)}) {
        const Verdict none = with([drawn](Measured& m) { m.drawn = drawn; });
        check("not drawn: nothing is known about it", none.word == "LOOK" && none.filled.is == Answer::open && none.ground.is == Answer::open && none.sharper.is == Answer::open, all(none));
    }
    check("drawn now and then", with([](Measured& m) { m.drawn = 70.0; }).word == "LOOK");
    check("not sharper", with([](Measured& m) { m.sharp[0].b = m.sharp[0].a, m.sharp[1].b = m.sharp[1].a; }).word == "REMOVE");
    check("dear", with([](Measured& m) { m.paceB = {13.0, 13.0}; }).word == "LOOK");
    check("cost not measured", with([](Measured& m) { m.paceA.clear(), m.paceB.clear(); }).word == "LOOK");
    check("not steady", with([](Measured& m) { m.steady = Answer::no; }).word == "LOOK");
    check("no evening", with([](Measured& m) { m.ground[1] = Ground::unknown; }).word == "LOOK");
    check("white only while driving", with([](Measured& m) { m.drivingWhite = 60.0; }).word == "LOOK" && with([](Measured& m) { m.drivingWhite = NAN; }).word == "LOOK");
    check("washed out at noon where everything is", with([](Measured& m) { m.ground[0] = Ground::washed, m.road[0] = 250.0; }).word == "KEEP");
    check("the reflection itself differs a lot", with([](Measured& m) { m.sway = 5.0; }).sharper.is != Answer::yes);
}
void rest() {
    check("too few pictures give no pace", !std::isfinite(paceOf(std::vector<float>(59, 10.f)).middle));
    std::vector<float> ms(200, 10.f);
    ms[7] = ms[9] = ms[11] = 40.f;
    check("the middle and the worst of a hundred", paceOf(ms).middle == 10.0 && paceOf(ms).worst == 40.0);
    check("no picture, no look", !look({}).ok() && !look({Image{}, Image{}}).ok());
    std::vector<Image> mixed = made::series({}, 2);
    made::Scene small;
    small.w = 240;
    mixed.push_back(made::picture(small));
    check("a picture of another size is left out", look(mixed).pictures == 2);
    check("white is measured below the horizon", seen(made::whiteGround, false).white > 95.0 && seen(made::sharp, false).white < 1.0);
    check("different sizes are not compared", std::isnan(changed(seen(made::sharp, false), look(made::series(small, 4)), {})));
}
}  // namespace

int main() {
    sharp(), ground(), verdicts(), rest();
    return vtest::finish("mirrorcomparetest");
}
