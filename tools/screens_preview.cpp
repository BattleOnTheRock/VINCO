// Draws the screens of the mods (menu/screens_look.h) without the game: prints what it draws (preview_records.h); tools/launch_preview.py
// turns that into a picture. Usage: screens_preview <look> <lang 0|1|2> <source folder> [mode look skin] [width by height] [state]
//   look    shelf, case, mirror, machine, counter          mode look skin   the menu's: 0 to 2, 0 or 1, 0 or 1
//   state   full (things in the basket), ask, receipt, said, more, down (scrolled), empty; default: as it opens
//   --window designed, card, strip or full, --size 0.9 to 1.3, --solid 0 to 1   at the end, before --mod: how the player has the windows (default: designed, 1, 0.3)
//   --mod <folder with mods> <mod:id> [path]   at the end: a screen of a Lua mod instead of the sample, in the look the mod gives it. The mod
//   runs without a game, so what it asks of the game is empty
// On standard error: the look and how many texts had to be cut.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/luahost.h"
#include "../menu/screens_small.h"
#include "../menu/screens_sample.h"
#include "../menu/theme.h"
#include "preview_records.h"

using namespace vhscreen;
namespace {
struct NoGame : lh::Game {  // what a mod asks for is not there; its screens are kept
    Screens& screens;
    uint64_t now = 1000;
    explicit NoGame(Screens& s) : screens(s) {}
    uint64_t ticks() override { return now += 20; }
    uint64_t runNumber() override { return 1; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { std::fprintf(stderr, "%s\n", t.c_str()); }
    void notify(const std::string&) override {}
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    void playerActs(bool) override {}
    bool screenAdd(Def d) override { return screens.add(std::move(d)); }
    void screenRemove(const std::string& key) override { screens.remove(key); }
};
}  // namespace
int main(int argc, char** argv) {
    std::string mods, key, path;
    for (int i = 1; i + 2 < argc; ++i)
        if (std::string(argv[i]) == "--mod") mods = argv[i + 1], key = argv[i + 2], path = i + 3 < argc ? argv[i + 3] : "", argc = i;
    int window = W_DESIGNED;
    float size = 1.f, solid = 0.3f;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string word = argv[i], value = argv[i + 1];
        if (word == "--window") window = value == "designed" ? W_DESIGNED : std::max(0, windowOf(value));
        else if (word == "--size") size = static_cast<float>(std::atof(value.c_str()));
        else if (word == "--solid") solid = static_cast<float>(std::atof(value.c_str()));
        else continue;
        for (int k = i; k + 2 < argc; ++k) argv[k] = argv[k + 2];
        argc -= 2, i -= 1;
    }
    int look = std::max(0, lookOf(argc > 1 ? argv[1] : "shelf"));
    if (argc > 3) vhlang::load(argv[3]);
    vhlang::current() = argc > 2 ? std::atoi(argv[2]) : 0;
    vhtheme::mode() = argc > 4 ? std::atoi(argv[4]) : 0, vhtheme::look() = argc > 5 ? std::atoi(argv[5]) : 0, vhtheme::skin() = argc > 6 ? std::atoi(argv[6]) : 1;
    const float wide = argc > 7 ? static_cast<float>(std::atof(argv[7])) : 16.f / 9.f;
    const std::string state = argc > 8 ? argv[8] : "";
    static int cuts = 0;
    const Canvas whole{preview::rect, preview::shape, preview::text, nullptr, false, &cuts, preview::blend};
    {
        const preview::StandIn mark;
        preview::rect(0, 0, 1, 0.6f, 0x8296A4FF), preview::rect(0, 0.6f, 1, 0.4f, 0x66645CFF);
    }
    Screens s;
    NoGame game(s);
    lh::Host host(game);
    if (mods.empty()) s.add(sample::def(look)), key = sample::def(look).key;
    else host.loadAll(std::filesystem::u8path(mods).wstring()), host.frame();
    if (const Def* const d = s.def(key)) look = d->look;
    Signs now;
    now.now = 1000, now.window = window, now.size = size;
    std::string why;
    if (!s.open(key, path, now, &why, true)) return std::fprintf(stderr, "%s\n", why.c_str()), 1;
    const auto wait = [&] { for (int i = 0; i < 12; ++i) now.now += 50, s.tick(0.05f, now, {}); };
    const auto press = [&](int k) { wait(); Input in; in.keys = {k}; now.now += 10, s.tick(0.01f, now, in); };
    if (state == "full" || state == "receipt" || state == "ask" || state == "said") sample::g_state.basket = {{"Breakfast burrito", 2}, {"Coffee", 1}, {"Coconut water and a very long name", 3}, {"Key lime pie", 1}};
    if (state == "receipt") sample::g_state.paid = true;
    wait();
    if (state == "more") press(K_LAST), press(K_ENTER);
    if (state == "down") press(K_PAGE_DOWN);
    if (state == "said") press(K_LAST), press(K_ENTER);
    if (state == "ask" && look == COUNTER) press(K_0 + 5);
    else if (state == "ask") press(K_ENTER);
    if (state != "said") wait();
    const vhlaunchui::Fitting fit(whole, fitOf(wide, look, s.window(), s.size()));
    paintScreen(fit.fitted, s, vhtheme::mode() == vhtheme::DARK, vhtheme::colour, solid, [](const std::string& what, float x, float y, float w, float h) {
        const preview::StandIn mark;  // where the model's picture goes
        const float s_ = static_cast<float>(what.back() % 7) * 0.02f, p[8] = {vhlaunchui::fitX(x), vhlaunchui::fitY(y), vhlaunchui::fitX(x + w), vhlaunchui::fitY(y), vhlaunchui::fitX(x + w), vhlaunchui::fitY(y + h), vhlaunchui::fitX(x), vhlaunchui::fitY(y + h)};
        preview::blend(p, 4, 0x7FA6B8FFu + (static_cast<uint32_t>(s_ * 900.f) << 24), 0x3B4C55FFu, p[0], p[1], p[4], p[5]);
        return true;
    });
    std::fprintf(stderr, "%s: %d shortened\n", lookWord(look), cuts);
    return 0;
}
