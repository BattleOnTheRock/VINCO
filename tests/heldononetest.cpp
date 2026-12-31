// What the menu holds on a body or a car follows you: the one you leave gets its own value back (menu/held_on_one.h; code review B12, B25).
// No game. The second part reads the source: the four values that stayed behind before go through it.
//   heldononetest <source folder>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../menu/held_on_one.h"

#include "support/check.h"

namespace {
struct Thing {
    int id = 0;
    bool valid() const { return id != 0; }
    bool operator==(const Thing& o) const { return id == o.id; }
    bool operator!=(const Thing& o) const { return id != o.id; }
};
struct Game {
    std::vector<int> gone, undone;
    bool exists(const Thing& t) const { return std::find(gone.begin(), gone.end(), t.id) == gone.end(); }
};
std::string list(const std::vector<int>& v) {
    std::string s;
    for (const int n : v) s += (s.empty() ? "" : " ") + std::to_string(n);
    return s;
}
int times(const std::string& text, const std::string& what) {
    int n = 0;
    for (std::size_t at = 0; (at = text.find(what, at)) != std::string::npos; ++at) ++n;
    return n;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return std::puts("usage: heldononetest <source folder>"), 2;
    Game g;
    vhheld::OnOne<Thing> body;
    const auto step = [&](vhheld::OnOne<Thing>& held, int now, bool wanted, bool leftWhenNone = false) {
        return held.follow(Thing{now}, wanted, [&](const Thing& t) { return g.exists(t); }, [&](const Thing& t) { g.undone.push_back(t.id); }, leftWhenNone);
    };
    check("on: the body you are in gets it", step(body, 1, true) && body.on.id == 1 && g.undone.empty());
    check("again on the same body: nothing is taken back", step(body, 1, true) && g.undone.empty());
    check("nobody for a moment (a load, a change of the character): nothing is known, nothing changes", !step(body, 0, true) && body.on.id == 1 && g.undone.empty());
    check("another body: the one you left gets its own back, once", step(body, 2, true) && body.on.id == 2 && list(g.undone) == "1", list(g.undone));
    check("... and not again", step(body, 2, true) && list(g.undone) == "1");
    check("off: the caller takes it off the body you are in, nothing else is touched", step(body, 2, false) && !body.on.valid() && list(g.undone) == "1");
    step(body, 3, true);
    check("switched off in another body than the one that has it: that one gets its own back too", step(body, 4, false) && !body.on.valid() && list(g.undone) == "1 3", list(g.undone));
    step(body, 5, true), g.gone.push_back(5);
    check("the body you left is gone: nothing is called for it, and it is forgotten", step(body, 6, true) && body.on.id == 6 && list(g.undone) == "1 3", list(g.undone));

    // A car: getting out is leaving it.
    g.undone.clear();
    vhheld::OnOne<Thing> car;
    check("car: at the wheel it has the power", step(car, 10, true, true) && car.on.id == 10);
    check("car: you got out: it has its own again, and nothing is to be set", !step(car, 0, true, true) && !car.on.valid() && list(g.undone) == "10", list(g.undone));
    check("car: on foot nothing more happens", !step(car, 0, true, true) && list(g.undone) == "10");
    check("car: in again: it has the power again", step(car, 10, true, true) && car.on.id == 10 && list(g.undone) == "10");
    check("car: straight into the next one: the first has its own again", step(car, 11, true, true) && car.on.id == 11 && list(g.undone) == "10 10", list(g.undone));
    check("car: row back to x1 at the wheel: the row itself sets it, nothing is held any more", step(car, 11, false, true) && !car.on.valid() && list(g.undone) == "10 10");

    // The source: each of the four goes through it.
    const std::filesystem::path root = argv[1];
    const auto text = [&](const char* file) {
        std::ifstream in(root / file, std::ios::binary);
        std::stringstream all;
        all << in.rdbuf();
        return all.str();
    };
    const std::string menu = text("menu/menu.cpp"), kept = text("menu/kept_switches.inc");
    check("source: zero damage and the endless reserve follow the body", times(menu, "g_zeroDamageOn.follow(") == 1 && times(menu, "g_reserveAmmoOn.follow(") == 1);
    check("source: nothing sets the endless reserve past it", times(menu, "_0xB97496400434A90C(me()") == 0, std::to_string(times(menu, "_0xB97496400434A90C(me()")));
    check("source: the weapon factor is taken back on the body that has it", times(menu, "PED::_0x8260873322470EBB(g_moreWeaponOn, g_moreWeapon, 1.0f)") == 1 && times(menu, "PED::_0x8260873322470EBB(me(), g_moreWeapon, 1.0f)") == 0);
    check("source: the engine power follows the car", times(kept, "pushOn.follow(") == 1);
    return vtest::finish("heldononetest");
}
