// Smooth driving with the keyboard: pedals and wheel that grow, and all that must never wait (menu/soft_drive_core.h). No game.
#include "../menu/soft_drive_core.h"

#include <limits>
#include <string>

#include "support/check.h"

using namespace vinco::softdrive;
using vtest::check;

namespace {
Hands hold(std::initializer_list<Key> keys) {
    Hands h;
    for (const Key k : keys) h.down[k] = true;
    return h;
}
bool near_(float a, float b, float off = 0.03f) { return std::fabs(a - b) <= off; }
// Seconds from the touch until the key is all of it.
float timeOf(int strength, Key k, float speed, float frame) {
    Driver d;
    for (int i = 0; i < 1000; ++i) if (d.step(strength, hold({k}), speed, frame).value[k] >= 1.f) return static_cast<float>(i) * frame;
    return -1.f;
}
std::string say(float v) { return std::to_string(v); }

// Stands in for the game: keys, controls and frames as they were read in its program, and two ways it could be with a given value.
struct Game {
    bool stands = false;         // a given value stays until another one comes; else it counts for one frame
    int leaveOut = 0;            // every so many frames one passes without a tick
    bool key[kKeys] = {};
    bool kept[kKeys] = {};
    float next[kControls] = {}, now[kControls] = {};
    float forward = 20.f;
    int strength = kMedium;
    bool rests = false;
    Smooth smooth;
    int frame = 0, last = 0;
    int zeros = 0;               // a 0 was given

    float device(int c) const {
        float v = 0.f;
        for (int k = 0; k < kKeys; ++k)
            for (const int of : kControlOf[k])
                if (of == c && key[k] && !kept[k] && c != kCarAccelerate) v += c == kMoveLr && k == kLeft ? -1.f : 1.f;
        return v;
    }
    void picture() {
        ++frame;
        for (int c = 0; c < kControls; ++c) {
            const float d = device(c);
            now[c] = std::fabs(d) > std::fabs(next[c]) ? d : next[c];
            if (!stands) next[c] = 0.f;
        }
        if (leaveOut && frame % leaveOut == 0) return;
        In in;
        in.strength = strength, in.rests = rests, in.forward = forward, in.speed = std::fabs(forward), in.seconds = .04f, in.frames = frame - last;
        last = frame;
        for (int k = 0; k < kKeys; ++k) in.hands.down[k] = key[k];
        for (int c = 0; c < kControls; ++c) in.reads[c] = now[c];
        const Out out = smooth.step(in);
        for (int k = 0; k < kKeys; ++k) kept[k] = out.keep[k];
        for (int c = 0; c < kControls; ++c) if (out.give[c]) next[c] = out.value[c], zeros += out.value[c] == 0.f;
    }
    void run(int pictures) { while (pictures-- > 0) picture(); }
    void learn() {  // each key once
        for (int k = 0; k < kKeys; ++k) run(8), key[k] = true, run(8), key[k] = false;
        run(30);
    }
    bool learnt() const { return smooth.proven(kGas) && smooth.proven(kBrake) && smooth.proven(kLeft) && smooth.proven(kRight); }
    float most() const {
        float m = 0.f;
        for (const float v : now) m = std::max(m, std::fabs(v));
        return m;
    }
};
}  // namespace

int main() {
    const float kNan = std::numeric_limits<float>::quiet_NaN();
    {
        Driver d;
        const Feet f = d.step(kOff, hold({kGas, kLeft}), 5.f, .016f), g = d.step(99, hold({kGas}), 5.f, .016f), h = d.step(-1, hold({kBrake}), 5.f, .016f);
        check("off, and a number that is no strength: nothing", f.value[kGas] == 0.f && f.value[kLeft] == 0.f && g.value[kGas] == 0.f && h.value[kBrake] == 0.f);
    }
    for (const float frame : {1.f / 144, 1.f / 60, 1.f / 30}) {
        const std::string at = " at " + std::to_string(static_cast<int>(1.f / frame + .5f)) + " pictures a second";
        for (int s = kLight; s < kStrengths; ++s) {
            const float t = timeOf(s, kGas, 10.f, frame);
            check("the accelerator is down in its time, strength " + std::to_string(s) + at, near_(t, kTimes[s].pedal, 2.5f * frame), say(t));
            const float slow = timeOf(s, kLeft, 0.f, frame), fast = timeOf(s, kLeft, 30.f, frame), faster = timeOf(s, kLeft, 200.f, frame);
            check("the wheel at rest, strength " + std::to_string(s) + at, near_(slow, kTimes[s].wheel, 2.5f * frame), say(slow));
            check("softer at speed, but not without an end" + at, fast > slow + frame * .5f && faster >= fast && faster < 1.3f, say(fast) + " " + say(faster));
        }
        check("stronger is slower" + at, timeOf(kLight, kGas, 5.f, frame) < timeOf(kMedium, kGas, 5.f, frame) && timeOf(kMedium, kGas, 5.f, frame) < timeOf(kStrong, kGas, 5.f, frame));
    }
    for (int s = kLight; s < kStrengths; ++s) {
        const std::string as = ", strength " + std::to_string(s);
        Driver d;
        Feet f = d.step(s, {}, 20.f, .016f);
        check("nothing pressed: nothing, and S would go to the game as it is" + as, f.value[kGas] == 0.f && f.value[kBrake] == 0.f && f.value[kLeft] == 0.f && f.whole[kBrake] && !f.whole[kGas]);
        f = d.step(s, hold({kBrake}), 20.f, .016f);
        check("a full brake is whole in its first frame, and the key itself" + as, f.value[kBrake] == 1.f && f.whole[kBrake]);
        for (float v = 20.f; v > -2.f; v -= .5f) f = d.step(s, hold({kBrake}), v, .016f), check("and stays so until you let go" + as, f.value[kBrake] == 1.f && f.whole[kBrake], say(v));
        f = d.step(s, {}, -2.f, .016f);
        check("let go while it stands: at once" + as, f.value[kBrake] == 0.f);
        f = d.step(s, hold({kBrake}), 0.f, .016f);
        check("S from standing grows" + as, near_(f.value[kBrake], kFirstPush) && !f.whole[kBrake], say(f.value[kBrake]));
        d.let();
        for (int i = 0; i < 200; ++i) f = d.step(s, hold({kGas}), 20.f, .016f);
        check("the accelerator is down" + as, f.value[kGas] == 1.f && !f.whole[kGas]);
        f = d.step(s, hold({kGas, kBrake}), 20.f, .016f);
        check("the brake counts whole beside the accelerator" + as, f.value[kBrake] == 1.f && f.whole[kBrake]);
        f = d.step(s, hold({kBrake}), 20.f, .016f);
        check("from one pedal to the other: the first is up at once" + as, f.value[kGas] == 0.f && f.value[kBrake] == 1.f);
        d.let();
        for (int i = 0; i < 200; ++i) f = d.step(s, hold({kGas}), 20.f, .016f);
        float gone = 0.f;
        for (int i = 0; i < 200 && f.value[kGas] > 0.f; ++i) f = d.step(s, {}, 20.f, .016f), gone += .016f;
        check("let go: up in about a third of the time" + as, near_(gone, kTimes[s].pedal * kComesUp, .04f), say(gone));
        f = d.step(s, hold({kGas}), -5.f, .016f);
        check("W while it rolls backwards is a brake: whole at once" + as, f.value[kGas] == 1.f && f.whole[kGas]);
        d.let();
        for (int i = 0; i < 100; ++i) f = d.step(s, hold({kLeft}), 30.f, .016f);
        check("all the way to the left" + as, f.value[kLeft] == 1.f && f.value[kRight] == 0.f);
        f = d.step(s, hold({kRight}), 30.f, .016f);
        check("to the other side: as much of it at once" + as, f.value[kRight] == 1.f && f.value[kLeft] == 0.f, say(f.value[kRight]));
        f = d.step(s, {}, 30.f, .016f);
        check("the wheel let go: straight at once" + as, f.value[kRight] == 0.f && f.value[kLeft] == 0.f);
        f = d.step(s, hold({kRight}), 30.f, .016f);
        check("a tap turns a little, in the same frame" + as, near_(f.value[kRight], kFirstTurn), say(f.value[kRight]));
        f = d.step(s, hold({kLeft, kRight}), 30.f, .016f);
        check("both sides: straight" + as, f.value[kRight] == 0.f && f.value[kLeft] == 0.f);
        f = d.step(s, hold({kLeft}), 10.f, .016f);
        const float one = f.value[kLeft];
        f = d.step(s, hold({kLeft}), 10.f, 5.f);
        check("a hitch of five seconds counts as a tenth" + as, f.value[kLeft] - one <= (1.f - kFirstTurn) * kLongestStep / kTimes[s].wheel + .001f, say(f.value[kLeft]));
        f = d.step(s, hold({kLeft}), 10.f, kNan);
        check("no time: it stays" + as, std::isfinite(f.value[kLeft]));
        f = d.step(s, hold({kBrake, kGas}), kNan, .016f);
        check("the speed is not known: the keys themselves" + as, f.whole[kBrake] && f.whole[kGas] && f.value[kBrake] == 1.f);
        bool inside = true;
        d.let();
        for (int i = 0; i < 3000; ++i) {  // all keys in every order, at every speed
            Hands h;
            for (int k = 0; k < kKeys; ++k) h.down[k] = (i * 7919 >> (k + 3)) & 1;
            f = d.step(s, h, static_cast<float>(i % 90) - 20.f, .016f);
            for (int k = 0; k < kKeys; ++k) inside &= f.value[k] >= 0.f && f.value[k] <= 1.f && (!h.down[k] || k > kBrake || f.value[k] >= kFirstPush - .001f);
        }
        check("never outside of 0 to 1, and a pushed pedal is never less than the first touch" + as, inside);
    }

    {
        Proof p;
        const float none[2] = {0.f, 0.f}, first[2] = {1.f, 0.f}, left[2] = {-1.f, 1.f}, odd[2] = {kNan, .4f};
        for (int i = 0; i < 50; ++i) p.look(true, first);
        check("no proof: it was pushed before the key was looked at", !p.given());
        for (int i = 0; i < 5; ++i) p.look(false, first);
        for (int i = 0; i < 5; ++i) p.look(true, first);
        check("no proof: it is pushed without the key as well", !p.given());
        for (int i = 0; i < 5; ++i) p.look(false, none);
        for (int i = 0; i < 50; ++i) p.look(true, none);
        check("no proof: the key does something else", !p.given() && p.full(0) == 0.f);
        for (int i = 0; i < 5; ++i) p.look(false, none);
        for (int i = 0; i < 50; ++i) p.look(true, odd);
        check("no proof: half of it, or no number", !p.given());
        for (int i = 0; i < 5; ++i) p.look(false, none);
        p.look(true, none), p.look(true, first), p.look(true, first);
        check("twice is not enough", !p.given());
        p.look(true, first);
        check("three times in a row: proven, and only the one that moved", p.given() && p.full(0) == 1.f && p.full(1) == 0.f);
        for (int i = 0; i < 50; ++i) p.look(true, none);
        check("it stays, whatever is read later", p.given());
        p.forget();
        check("forgotten", !p.given());
        for (int i = 0; i < 5; ++i) p.look(false, none);
        for (int i = 0; i < 5; ++i) p.look(true, left);
        check("left is -1 on one name and 1 on the other", p.given() && p.full(0) == -1.f && p.full(1) == 1.f);
    }
    {
        Watch w;
        bool stop = false;
        for (int i = 0; i < 500; ++i) stop |= w.look(.6f, i % 7 == 6 ? 0.f : .6f);
        check("one frame in seven is missing: no fault", !stop && w.failed() == 0);
        for (int i = 0; i < 500; ++i) stop |= w.look(.2f, 0.f);
        check("very little given says nothing", !stop);
        int n = 0;
        while (!w.look(.8f, 0.f) && n < 100) ++n;
        check("nothing arrives: over after six looks", n == 5 && w.failed() == 1 && !w.gaveUp(), std::to_string(n));
        n = 0;
        while (!w.look(.8f, -.8f) && n < 100) ++n;
        check("to the left it reads below 0: that is right", n == 100);
        for (int i = 0; i < Watch::kSound; ++i) w.look(.8f, .8f);
        check("a long good time wipes it out", w.failed() == 0);
        for (int i = 0; i < 18; ++i) w.look(1.f, kNan);
        check("three times: it gives up", w.gaveUp());
        for (int i = 0; i < 3 * Watch::kSound; ++i) w.look(.8f, .8f);
        check("and stays so", w.gaveUp());
        w.forget();
        check("the row was changed: from the beginning", !w.gaveUp() && w.failed() == 0);
    }
    {
        Gaps g;
        bool said = false;
        for (int i = 0; i < 2000; ++i) said |= g.look(i % 7 ? 1 : 2);
        check("one frame in seven is missing: that is as usual", !said && !g.many(), say(g.share()));
        int times = 0;
        for (int i = 0; i < 1000; ++i) times += g.look(i % 2 ? 1 : 2);
        check("every other one: too many, and said once", times == 1 && g.many(), std::to_string(times));
        for (int i = 0; i < 1000; ++i) g.look(1);
        check("better again", !g.many());
    }
    // The whole of it, in a game that lets a value stand and in one that forgets it with the frame, with and without frames that pass us by.
    for (const bool stands : {false, true}) for (const int leaveOut : {0, 7, 5}) {
        const std::string in = std::string(stands ? ", a value stands" : ", a value counts once") + (leaveOut ? ", every " + std::to_string(leaveOut) + "th frame without a tick" : "");
        const auto fresh = [&] {
            Game g;
            g.stands = stands, g.leaveOut = leaveOut;
            g.learn();
            return g;
        };
        {
            Game g = fresh();
            check("each key is known after one press" + in, g.learnt());
            check("and nothing is pushed" + in, g.most() == 0.f, say(g.most()));
            g.key[kGas] = true, g.picture();
            check("the first frame of a press is ours" + in, g.now[kAccelerate] < .5f, say(g.now[kAccelerate]));
            g.run(5);
            check("the pedal is on its way" + in, g.now[kAccelerate] < .95f, say(g.now[kAccelerate]));
            g.run(30);
            bool all = true;
            for (int i = 0; i < 60; ++i) g.picture(), all &= g.now[kAccelerate] == 1.f;
            check("all the way down there is no gap, whatever passes us by" + in, all);
            g.smooth.changed(kStrong), g.strength = kStrong;
            check("another strength: the keys stay known" + in, g.learnt());
            g.smooth.changed(kOff), g.strength = kOff;
            check("off: they are asked anew" + in, !g.smooth.proven(kGas));
        }
        for (const float speed : {20.f, 4.f}) {
            Game g = fresh();
            g.forward = speed;
            g.key[kGas] = true, g.run(30), g.key[kGas] = false, g.key[kBrake] = true, g.picture();
            check("the whole brake in the first frame" + in, g.now[kBrakes] == 1.f, say(g.now[kBrakes]));
            bool all = true;
            for (int i = 0; i < 30; ++i) g.picture(), all &= g.now[kBrakes] == 1.f, all &= i < 2 || g.now[kAccelerate] == 0.f;
            check("and in all that follow, without the accelerator" + in, all);
        }
        {
            Game g = fresh();
            g.key[kLeft] = true, g.run(30), g.key[kLeft] = false, g.key[kRight] = true, g.run(3);
            check("the 0 of the left does not wipe out the right" + in, g.now[kMoveLr] == 1.f || leaveOut, say(g.now[kMoveLr]));
            g.key[kRight] = false, g.run(3);
            check("straight at once" + in, g.now[kMoveLr] == 0.f, say(g.now[kMoveLr]));
        }
        // Whatever ends it: nothing stays pushed. Long (all the way down) and short (on its way).
        for (int k = 0; k < kKeys; ++k) for (const int held : {4, 40}) for (const float speed : {20.f, 0.f, -5.f}) for (int how = 0; how < 5; ++how) {
            static const char* const kHow[] = {"let go", "the row is switched off", "got out, the menu opens, a mission", "a game is loaded", "too many frames are missing"};
            Game g = fresh();
            g.forward = speed;
            g.key[k] = true, g.run(held);
            const bool pushed = g.most() > .2f || leaveOut;
            if (how == 1) g.smooth.changed(kOff), g.strength = kOff;
            if (how == 2) g.rests = true;
            if (how == 3) g.smooth.loaded(), g.rests = true;
            if (how == 4) g.leaveOut = 2, g.run(200);
            g.key[k] = false;
            g.run(how == 4 ? 60 : 20);
            check(std::string("nothing stays pushed: ") + kHow[how] + ", key " + std::to_string(k) + ", " + std::to_string(held) + " frames, " + std::to_string(static_cast<int>(speed)) + " m/s" + in,
                  pushed && g.most() == 0.f, say(g.most()));
        }
    }
    {
        Game g;
        g.leaveOut = 2;
        g.run(400);
        check("every other frame without a tick: the keys are the game's", g.smooth.gaps().many() && !g.kept[kGas]);
        g.key[kGas] = true, g.run(2);
        check("and whole at once", g.now[kAccelerate] == 1.f);
    }
    {
        Game g;  // something of the game takes all that is given
        g.learn(), g.key[kGas] = true;
        for (int i = 0; i < 40; ++i) g.next[kAccelerate] = 0.f, g.picture();
        check("the game does not take it: the key counts", g.now[kAccelerate] == 1.f && g.smooth.watch().failed() == 1, say(g.now[kAccelerate]));
    }
    {
        Driver d;
        const Feet f = d.step(kStrong, hold({kBrake}), 1.f, .016f, 15.f);
        check("sliding sideways: S is the whole brake, too", f.whole[kBrake] && f.value[kBrake] == 1.f);
    }
    return vtest::finish("softdrivetest");
}
