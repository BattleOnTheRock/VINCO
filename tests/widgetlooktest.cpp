// The looks of the displays (menu/widget_looks.h): which one a display can have, what a file or a mod may say, and whether the words of
// "Slate" and "Modern" can be read on their thin ground over a white and over a black picture, in all three colours of the menu. No game, no drawing.
#include "../menu/theme.h"
#include "../menu/widget_looks.h"

#include "support/check.h"

using vtest::check;

namespace {
uint32_t over(uint32_t top, uint32_t under) { return vhpanel::mixed(under | 0xFFu, top | 0xFFu, static_cast<float>(top & 0xFFu) / 255.f); }
std::string number(double v) { return std::to_string(v).substr(0, 5); }
}  // namespace

int main() {
    using namespace vhwlook;
    constexpr int kWidgets = 20;
    int keep = 0;
    bool right = true;
    for (int w = 0; w < kWidgets; ++w) {
        keep += keepsItsLook(w);
        for (int look = -1; look <= kLooks; ++look) {
            const bool may = look >= 0 && look < kLooks && !(look == kSlate && keepsItsLook(w));
            right = right && offered(w, look) == may && drawnAs(w, look) == (may ? look : 0);
        }
    }
    check("seven do not have Slate, thirteen do, and everything else is for all", keep == 7 && right);
    // The numbers stand in the players' files and in mods: what was there on 2026-12-30 stays where it was
    static const char* const kKeys[] = {"vinco", "gamedark", "gamelight", "clear", "glass", "pulse", "slate", "modern"};
    bool same = kLooks >= static_cast<int>(std::size(kKeys));
    for (int i = 0; same && i < static_cast<int>(std::size(kKeys)); ++i) same = std::string(kAll[i].key) == kKeys[i] && lookNamed(kKeys[i]) == i;
    check("every look keeps its number, Modern has the one behind Slate", same && kModern == 7 && lookNamed("none") == -1);
    bool placed = true, everybody = true;
    for (int w = 0; w < kWidgets; ++w) {
        int slot = 0;
        for (int look = 0; look < kLooks; ++look)
            if (offered(w, look)) placed = placed && slotOf(w, look) == slot++;
        everybody = everybody && offered(w, kModern) && looksOf(w) == kLooks;
    }
    check("the designs offered for a display stand without a gap", placed);
    check("Modern is there for all twenty", everybody);
    bool kept = true;
    for (int w = 0; w < kWidgets; ++w)
        for (int had = 0; had < kLooks; ++had) kept = kept && afterAll(w, kModern, had) == kModern && afterAll(w, kSlate, had) == (keepsItsLook(w) ? had : kSlate);
    check("a look for all: whoever has not got it keeps what it had", kept);

    int looks[kWidgets] = {};
    const auto of = [&looks](int i) { return looks[i]; };
    check("the look of all: one for all", lookOfAll(kWidgets, of) == 0);
    looks[3] = 4;
    check("... they differ", lookOfAll(kWidgets, of) == -1);
    for (int i = 0; i < kWidgets; ++i) looks[i] = keepsItsLook(i) ? i % 3 : kSlate;
    check("... Slate, whatever the seven have", lookOfAll(kWidgets, of) == kSlate);
    looks[8] = 0;
    check("... and not with one of the others missing", lookOfAll(kWidgets, of) == -1);
    for (int& look : looks) look = kModern;
    check("... Modern", lookOfAll(kWidgets, of) == kModern);
    looks[1] = 0;
    check("... and not with one of the seven missing", lookOfAll(kWidgets, of) == -1);

    static const char* const kModes[] = {"Dark", "Light", "High contrast"};
    for (int mode = 0; mode < 3; ++mode) {
        vhtheme::mode() = mode;
        const Slate s = slateOf(mode == vhtheme::DARK, vhtheme::colour);
        const std::string is = kModes[mode];
        check(is + ": the ground lets the game through", (groundOf(s, 0.f) & 0xFF) <= 0xE1 && (s.strong || (groundOf(s, 1.f) & 0xFF) < 0xD0) && (groundOf(s, 1.f) & 0xFF) >= (groundOf(s, 0.f) & 0xFF));
        // By day the game's picture can be white, at night black; a light card has to hold over both
        for (const uint32_t game : {0xFFFFFFFFu, 0x000000FFu}) {
            const uint32_t card = over(groundOf(s, game == 0xFFFFFFFFu ? 1.f : 0.f), game);
            for (const auto& [name, rgb, least] : {std::tuple{"text", 0xF2F5F8u, 4.5}, std::tuple{"quiet words", 0x8C95A3u, 3.0}, std::tuple{"mint", 0x7CF0B4u, 3.0}, std::tuple{"amber", 0xFFC45Au, 2.5}, std::tuple{"red", 0xFF6B6Bu, 2.0}}) {
                uint32_t c = 0;
                const bool known = named(s, rgb, &c);
                const double seen = vhpanel::contrast(c, card);
                check(is + ": " + name + (game == 0xFFFFFFFFu ? " over white" : " over black"), known && seen >= least, number(seen));
            }
        }
    }
    // Modern: one set of colours, a ground that is denser by day; High contrast has a dense one
    for (const bool strong : {false, true}) {
        const std::string is = strong ? "Modern, High contrast" : "Modern";
        check(is + ": the ground lets the game through", (modern::ground(0.f, strong) & 0xFF) <= (strong ? 0xF2u : 0x90u) && (modern::ground(1.f, strong) & 0xFF) <= (strong ? 0xF2u : 0xC0u) &&
                                                             (modern::ground(1.f, strong) & 0xFF) >= (modern::ground(0.f, strong) & 0xFF));
        for (const uint32_t game : {0xFFFFFFFFu, 0x000000FFu}) {
            const uint32_t card = over(modern::ground(game == 0xFFFFFFFFu ? 1.f : 0.f, strong), game);
            for (const auto& [name, c, least] : {std::tuple{"text", modern::kText, 4.5}, std::tuple{"quiet words", modern::kQuiet, 3.0}, std::tuple{"cyan", modern::kAccent, 3.0}, std::tuple{"good", modern::kGood, 3.0},
                                                 std::tuple{"amber", modern::kWarn, 3.0}, std::tuple{"red", modern::kBad, 2.0}, std::tuple{"blue", modern::kInfo, 2.5}}) {
                const double seen = vhpanel::contrast(c, card);
                check(is + ": " + name + (game == 0xFFFFFFFFu ? " over white" : " over black"), seen >= (strong ? 4.5 : least), number(seen));
            }
        }
    }
    bool once = true;
    for (const uint32_t c : {0xF2F5F8FFu, 0xAEB6C2FFu, 0x8C95A3FFu, 0xC9D1DBFFu, 0x7CF0B4FFu, 0xFFC45AFFu, 0xFF6B6BFFu, 0x6FB7FFFFu, 0xC9A0FFFFu, 0xB8BEE8FFu, 0x12345678u}) once = once && modern::named(modern::named(c)) == modern::named(c);
    check("Modern: a colour that is its own already stays, and one it has no other for", once && modern::named(0x12345678u) == 0x12345678u);
    check("... and one keeps how clear it is", modern::named(0x7CF0B440u) == ((modern::kAccent & 0xFFFFFF00u) | 0x40u));
    check("... a value: its own colour, amber when low, red when very low", modern::valueTone(0.09f, 0x7CF0B4FFu) == modern::kBad && modern::valueTone(0.10f, 0x7CF0B4FFu) == modern::kWarn &&
                                                                                modern::valueTone(0.25f, 0x7CF0B4FFu) == modern::kAccent && modern::valueTone(1.f, 0xFFC45AFFu) == modern::kFood);
    // The look VINCO: its cards are dark glass whatever the panel colours are, so its words must not turn dark with Light (found 2026-12-31).
    static constexpr uint32_t kWords[] = {0xF2F5F8FFu, 0xAEB6C2FFu, 0x8C95A3FFu, 0xC9D1DBFFu, 0x7CF0B4FFu, 0xFFC45AFFu, 0xFF6B6BFFu, 0x6FB7FFFFu, 0xFFFFFF26u};
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO, vhtheme::MODERN})
        for (const int skin : {vhtheme::STANDARD, vhtheme::SLATE}) {
            vhtheme::look() = look, vhtheme::skin() = skin;
            bool dark = true, light = true, high = true;
            for (const uint32_t c : kWords) {
                vhtheme::mode() = vhtheme::DARK;
                const uint32_t is = vhtheme::colour(c);
                dark = dark && vhtheme::onDark(c) == is;
                vhtheme::mode() = vhtheme::LIGHT, light = light && vhtheme::onDark(c) == is;
                vhtheme::mode() = vhtheme::HIGH_CONTRAST, high = high && vhtheme::onDark(c) == vhtheme::colour(c);
            }
            const std::string is = std::string(vhtheme::lookName(look)) + ", " + vhtheme::skinName(skin);
            check(is + ": Dark and High contrast are as before", dark && high);
            check(is + ": with Light the displays have the colours of Dark", light);
        }
    vhtheme::look() = vhtheme::CLASSIC, vhtheme::skin() = vhtheme::STANDARD, vhtheme::mode() = vhtheme::LIGHT;
    const uint32_t night = over(0x080B1166u, 0x000000FFu);
    check("Light: a word on the glass can be read at night", vhpanel::contrast(vhtheme::onDark(0xF2F5F8FFu), night) >= 7.0 && vhpanel::contrast(vhtheme::onDark(0xAEB6C2FFu), night) >= 4.5);
    check("... which the colours of a light page could not", vhpanel::contrast(vhtheme::colour(0xF2F5F8FFu), night) < 2.0);
    vhtheme::mode() = vhtheme::DARK;
    uint32_t none = 0x12345678;
    check("a colour it has no other for stays", !named(slateOf(true, vhtheme::colour), 0x123456, &none) && none == 0x12345678);
    return vtest::finish("widgetlooktest");
}
