// The light bar and the triggers of a DualSense, with a pretended SDL: what is sent, when, and what is given back (hook/pad_feel.h). Then the
// menu's side: which colour and which triggers for what goes on (menu/pad_feel_core.h). Neither a pad nor the game is needed.
#include "../hook/pad_feel.h"
#include "../menu/pad_feel_core.h"

#include <string>
#include <vector>

#include "support/check.h"

using namespace vinco::feel;
using vtest::check;

namespace {
struct Pretended final : Sdl {
    std::vector<Pad> there;
    bool locked = false, sound = true, takesLight = true, takesReports = true;
    std::vector<uint32_t> lights;
    std::vector<Report> reports;
    std::vector<void*> to;
    void lock() override { sound = sound && !locked, locked = true; }
    void unlock() override { sound = sound && locked, locked = false; }
    int pads(Pad* out, int most) override {
        sound = sound && locked;
        int n = 0;
        for (const Pad& p : there) if (n < most) out[n++] = p;
        return n;
    }
    bool light(void* pad, uint8_t r, uint8_t g, uint8_t b) override { return sound = sound && locked, to.push_back(pad), lights.push_back(static_cast<uint32_t>(r) << 16 | static_cast<uint32_t>(g) << 8 | b), takesLight; }
    bool send(void* pad, const Report& report) override { return sound = sound && locked, to.push_back(pad), reports.push_back(report), takesReports; }
};
int things[4];
Pad dualSense(uint32_t id = 1, bool wired = true) { return {id, &things[id % 4], true, wired, 0}; }
VincoPadFeel lit(uint8_t r, uint8_t g, uint8_t b) {
    VincoPadFeel f{};
    return f.light = 1, f.red = r, f.green = g, f.blue = b, f;
}
VincoPadFeel stiff(uint8_t left, uint8_t right, uint8_t strength = 255) {
    VincoPadFeel f{};
    return f.triggers = 1, f.left = left, f.right = right, f.leftStrength = f.rightStrength = strength, f;
}
struct Stand {
    Feel feel;
    Pretended sdl;
    uint64_t now = 1000000;
    bool more = false;
    Stand() { sdl.there = {dualSense()}; }
    void run(const VincoPadFeel* want, int ms) {
        for (const uint64_t end = now + static_cast<uint64_t>(ms); now < end; now += 30) more = feel.step(sdl, want, now);
    }
};
const Report kFree = triggerReport(VincoPadFeel{});

void bytes() {
    const Report r = triggerReport(stiff(VINCO_TRIGGER_WEIGHT, VINCO_TRIGGER_CLICK));
    bool rest = true;
    for (int i = 1; i < kReport; ++i) rest = rest && (r[static_cast<size_t>(i)] == 0 || (i >= 10 && i < 32));
    check("a report means the two triggers and nothing else", r.size() == 47 && r[0] == 0x0C && rest);
    check("the right one clicks", r[10] == 0x25 && r[11] == 0x28 && r[12] == 0 && r[13] == 7);
    check("the left one has the same weight in nine zones", r[21] == 0x21 && r[22] == 0xFE && r[23] == 0x03 && r[24] == 0xF8 && r[25] == 0xFF && r[26] == 0xFF && r[27] == 0x3F);
    check("free, and no strength at all", kFree[10] == 0x05 && kFree[21] == 0x05 && triggerReport(stiff(1, 2, 0)) == kFree);
    const Report soft = triggerReport(stiff(VINCO_TRIGGER_FREE, VINCO_TRIGGER_CLICK, 40));
    check("a small strength is a small force", soft[13] == 1 && soft[21] == 0x05);
}
void lights() {
    Stand s;
    const VincoPadFeel red = lit(255, 0, 0), blue = lit(0, 0, 255);
    s.run(&red, 2000);
    check("one colour is sent once", s.sdl.lights == std::vector<uint32_t>{0xFF0000} && s.sdl.reports.empty() && s.more && s.sdl.sound);
    check("... and it is said", s.feel.state().light == VINCO_PAD_WORKS && s.feel.state().wired == 1 && s.feel.state().triggers == VINCO_PAD_IDLE);
    for (int i = 0; i < 100; ++i) s.run(i % 2 ? &red : &blue, 30);
    check("colours that change all the time go out five times a second at most", s.sdl.lights.size() <= 17, std::to_string(s.sdl.lights.size()));
    s.run(nullptr, 600);
    check("over: SDL's own colour for the first player, and nothing is left to do", s.sdl.lights.back() == 0x000040 && !s.more);
    const size_t sent = s.sdl.to.size();
    s.run(nullptr, 5000);
    check("... and it stays quiet", s.sdl.to.size() == sent);

    Stand own;
    own.feel.layerLit(0x112233), own.run(&red, 300);
    check("the layer had a colour: ours comes", own.sdl.lights.back() == 0xFF0000);
    own.feel.layerLit(0x445566), own.run(&red, 300);
    check("the layer sets another one: ours again", own.sdl.lights.size() == 2 && own.sdl.lights.back() == 0xFF0000);
    own.run(nullptr, 300);
    check("over: the layer's last one", own.sdl.lights.back() == 0x445566);
    for (int i = 0; i < 20; ++i) own.feel.layerLit(static_cast<uint32_t>(i)), own.run(&red, 210);
    const size_t before = own.sdl.lights.size();
    own.run(&red, 3000);
    check("the layer sets it again and again: we stay away", own.sdl.lights.size() == before && before < 14 && own.feel.state().light == VINCO_PAD_TAKEN);
    own.run(nullptr, 300);
    check("... and touch nothing at the end", own.sdl.lights.size() == before && !own.more);
}
void triggers() {
    Stand s;
    const VincoPadFeel car = stiff(VINCO_TRIGGER_WEIGHT, VINCO_TRIGGER_WEIGHT), gun = stiff(VINCO_TRIGGER_FREE, VINCO_TRIGGER_CLICK), none = stiff(VINCO_TRIGGER_FREE, VINCO_TRIGGER_FREE);
    s.run(&car, 3000);
    check("one weight is sent once", s.sdl.reports.size() == 1 && s.sdl.reports[0] == triggerReport(car) && s.sdl.lights.empty());
    s.feel.vibration.began(500, s.now);
    s.run(&gun, 480);
    check("a vibration goes first: nothing is sent, and it is said", s.sdl.reports.size() == 1 && s.feel.state().triggers == VINCO_PAD_WAITS);
    s.run(&gun, 200);
    check("... and after it the gun's", s.sdl.reports.size() == 2 && s.sdl.reports.back() == triggerReport(gun));
    s.feel.vibration.began(0, s.now), s.run(&none, 90000);
    check("a vibration without an end: we wait as long", s.sdl.reports.size() == 2);
    s.feel.vibration.ended(s.now), s.run(&none, 100);
    check("... until it is told to stop", s.sdl.reports.size() == 3 && s.sdl.reports.back() == kFree);
    s.run(&car, 100), s.feel.vibration.began(300, s.now), s.run(nullptr, 200);
    check("over in the middle of a vibration: there is something left to do", s.more && s.sdl.reports.back() == triggerReport(car));
    s.run(nullptr, 400);
    check("... then they are free", !s.more && s.sdl.reports.back() == kFree && s.sdl.sound);

    Stand after;
    after.run(&none, 300);
    check("the first time also free is sent: the last game may have been killed", after.sdl.reports == std::vector<Report>{kFree});
    Stand taken;
    taken.run(&car, 100), taken.feel.layerSent(), taken.run(&gun, 1000);
    check("the layer sends reports itself: we stay away", taken.sdl.reports.size() == 1 && taken.feel.state().triggers == VINCO_PAD_TAKEN);
}
void padsOfAllKinds() {
    Stand s;
    s.sdl.there = {{7, &things[0], false, true, 0}};
    VincoPadFeel all = lit(1, 2, 3);
    all.triggers = 1, all.left = all.right = VINCO_TRIGGER_WEIGHT, all.leftStrength = all.rightStrength = 200;
    s.run(&all, 3000);
    check("another pad gets nothing, and is counted", s.sdl.to.empty() && s.feel.state().others == 1 && s.feel.state().wired + s.feel.state().wireless == 0);
    s.sdl.there.push_back(dualSense(2, false)), s.run(&all, 1200);
    check("a DualSense comes: only that one", s.sdl.to == std::vector<void*>({&things[2], &things[2]}) && s.feel.state().wireless == 1);
    s.sdl.there.pop_back(), s.run(&all, 1200), s.sdl.there.push_back(dualSense(3)), s.run(&all, 1200);
    check("it goes and comes with another number: everything again", s.sdl.to.size() == 4 && s.sdl.to.back() == &things[3]);
    s.sdl.there.clear(), s.run(&all, 1200), s.run(nullptr, 300);
    check("gone at the end: nothing to give back", !s.more && s.sdl.to.size() == 4);
    Stand no;
    no.sdl.takesLight = no.sdl.takesReports = false;
    no.run(&all, 9000);
    check("SDL says no: asked again every three seconds, not more", no.sdl.lights.size() == 3 && no.sdl.reports.size() == 3 && no.feel.state().light == VINCO_PAD_REFUSED && no.feel.state().triggers == VINCO_PAD_REFUSED);
    no.run(nullptr, 300);
    check("... and it ends", !no.more);
    Stand quiet;
    quiet.run(nullptr, 5000);
    check("nobody wants anything: SDL is not even asked", !quiet.more && quiet.sdl.to.empty() && !quiet.sdl.locked);
}
}  // namespace

// ---- the menu's side --------------------------------------------------------------------------------------------------------------------------
using namespace vinco::padfeel;
static void choice() {
    Wish w;
    w.light = w.triggers = true;
    Now calm;
    const auto colour = [](const VincoPadFeel& f) { return static_cast<uint32_t>(f.red) << 16 | static_cast<uint32_t>(f.green) << 8 | f.blue; };
    check("off: nothing", !choose(Wish{}, calm, 0).light && !choose(Wish{}, calm, 0).triggers);
    check("nothing goes on: your colour at half brightness, both triggers free", choose(w, calm, 0).light && colour(choose(w, calm, 0)) == 0x196E50 && !choose(w, calm, 0).left && !choose(w, calm, 0).right,
          std::to_string(colour(choose(w, calm, 0))));
    Now hunted = calm;
    hunted.stars = 3, hunted.health = 0.1f;
    int changes = 0, reds = 0, blues = 0;
    for (uint64_t at = 0, was = 0; at < 10000; at += 20) {
        const uint32_t c = colour(choose(w, hunted, at));
        if (at && c != was) ++changes;
        was = c, reds += c == 0x800000, blues += c == 0x000080;
    }
    check("wanted: red and blue in turn, whatever your health is", reds == 250 && blues == 250, std::to_string(reds) + " " + std::to_string(blues));
    check("... twice a second and never faster: more flashes can be a danger to people with epilepsy", changes == 19, std::to_string(changes));
    Now hurt = calm;
    hurt.health = 0.2f;
    check("hurt: red, and it does not blink", colour(choose(w, hurt, 0)) == 0x800000 && colour(choose(w, hurt, 700)) == 0x800000);
    hurt.health = 0.31f;
    check("not that much", colour(choose(w, hurt, 0)) == 0x196E50);
    w.wanted = w.hurt = false, hunted.health = 0.1f;
    check("both switched off: your colour", colour(choose(w, hunted, 0)) == 0x196E50);
    w.brightness = 100, w.colour = 0x102030;
    check("full brightness", colour(choose(w, calm, 0)) == 0x102030);

    Now drive = calm;
    drive.driving = true, drive.armed = true, drive.rounds = 5;
    VincoPadFeel f = choose(w, drive, 0);
    check("at the wheel: brake and accelerator, no gun", f.left == VINCO_TRIGGER_WEIGHT && f.right == VINCO_TRIGGER_WEIGHT && f.leftStrength > f.rightStrength && f.rightStrength > 0);
    w.pedals = 0;
    check("... switched off: free", !choose(w, drive, 0).left && !choose(w, drive, 0).right);
    Now gun = calm;
    gun.armed = true, gun.rounds = 5;
    f = choose(w, gun, 0);
    check("a gun: a click on the right, the left stays free", f.right == VINCO_TRIGGER_CLICK && f.left == VINCO_TRIGGER_FREE && f.rightStrength == 127);
    gun.rounds = 0;
    f = choose(w, gun, 0);
    check("an empty magazine: a soft pull without a click", f.right == VINCO_TRIGGER_WEIGHT && f.rightStrength > 0 && f.rightStrength < 60);
    w.empty = false;
    check("... switched off: the click stays", choose(w, gun, 0).right == VINCO_TRIGGER_CLICK);
    gun.rounds = -1, w.empty = true;
    check("nobody knows the rounds: the click", choose(w, gun, 0).right == VINCO_TRIGGER_CLICK);
    w.gun = 0;
    check("no strength for guns: free", !choose(w, gun, 0).right);
    gun.playing = drive.playing = false;
    check("the menu, a film, a loading screen: free, and the light as before", !choose(w, drive, 0).triggers && !choose(w, drive, 0).light);

    VincoPadState s{};
    check("the row says: no pad", why(s, true) == Why::none);
    s.others = 1;
    check("... another pad", why(s, true) == Why::other);
    s.wired = 1, s.light = VINCO_PAD_WORKS, s.triggers = VINCO_PAD_WAITS;
    check("... works", why(s, true) == Why::works);
    s.light = VINCO_PAD_REFUSED;
    check("... half of it", why(s, true) == Why::half);
    s.triggers = VINCO_PAD_REFUSED;
    check("... refused", why(s, true) == Why::refused);
    s.light = s.triggers = VINCO_PAD_TAKEN;
    check("... the layer does it", why(s, true) == Why::layer);
    check("... the hook cannot", why(s, false) == Why::cannot);
}

int main() {
    bytes(), lights(), triggers(), padsOfAllKinds(), choice();
    return vtest::finish("padfeeltest");
}
