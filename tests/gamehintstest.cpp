// The game's own hints out of its memory: pure reading, with a memory made here (menu/features/game_hints.h).
#include "../menu/features/game_hints.h"
#include "../menu/features/hand_meal.h"
#include "../menu/features/key_game.h"

#include <map>

#include "support/check.h"

using namespace vinco::gamehints;
namespace {
constexpr uint64_t kBase = 0x140000000, kMan = 0x200000000, kList = 0x210000000, kHintAt = 0x220000000, kTextAt = 0x230000000;
std::map<uint64_t, uint8_t> g_memory;
template <class T> void put(uint64_t at, T v) { uint8_t b[sizeof v]; std::memcpy(b, &v, sizeof v); for (std::size_t i = 0; i < sizeof v; ++i) g_memory[at + i] = b[i]; }
template <class T> bool get(uint64_t at, T& v) {
    uint8_t b[sizeof v];
    for (std::size_t i = 0; i < sizeof v; ++i) { const auto it = g_memory.find(at + i); if (it == g_memory.end()) return false; b[i] = it->second; }
    std::memcpy(&v, b, sizeof v);
    return true;
}
const auto kGet = [](uint64_t at, auto& v) { return get(at, v); };
void hint(int i, const std::string& text, uint8_t on = 1, uint8_t visible = 1, uint32_t why = 0) {
    const uint64_t h = kHintAt + i * 0x1000ull, t = kTextAt + i * 0x1000ull;
    put(kList + 8ull * i, h), put(h, kBase + kKind), put<uint32_t>(h + 0x30, 0x20273), put<uint32_t>(h + 0x40, 1), put(h + 0xC0, on), put(h + 0x124, visible), put(h + 0xBD8, why);
    put<uint64_t>(h + 0xB50, 0), put<uint64_t>(h + 0xB58, 0);
    if (text.size() < 15) {
        for (std::size_t k = 0; k < text.size(); ++k) put(h + 0xB50 + k, text[k]);
        put<uint8_t>(h + 0xB5F, static_cast<uint8_t>(0x80 | text.size()));
    } else {
        for (std::size_t k = 0; k <= text.size(); ++k) put(t + k, k < text.size() ? text[k] : '\0');
        put(h + 0xB50, t), put<uint16_t>(h + 0xB58, static_cast<uint16_t>(text.size()));
    }
    uint16_t n = 0;
    get(kMan + 0x120, n), put<uint16_t>(kMan + 0x120, std::max<uint16_t>(n, static_cast<uint16_t>(i + 1)));
}
void fresh() { g_memory.clear(), put(kBase + kManager, kMan), put(kMan + 0x118, kList), put<uint16_t>(kMan + 0x120, 0); }
}  // namespace

int main() {
    using vtest::check;
    std::vector<Hint> out;
    check("nothing readable is not the same as none", !shown(kBase, kGet, out));
    fresh();
    check("none", shown(kBase, kGet, out) && out.empty());
    hint(0, "Dive"), hint(1, "~BLIP_STYLE_PSI_HEALTH~  Bench press");
    check("a short text inside and a long one outside, without the game's signs", shown(kBase, kGet, out) && out.size() == 2 && out[0].text == "Dive" && out[1].text == "Bench press" && out[0].key == 0x20273);
    hint(2, "Off", 0), hint(3, "Not seen", 1, 0), hint(4, "Too far away", 1, 1, 9), hint(5, "");
    check("switched off, not visible, with a reason or without a text: not shown", shown(kBase, kGet, out) && out.size() == 2);
    check("asked for: the one with a grey key as well, and told apart", shown(kBase, kGet, out, true) && out.size() == 3 && out[0].able && out[1].able && !out[2].able && out[2].text == "Off");
    put(kHintAt, uint64_t{1});
    check("what is no hint is left out", shown(kBase, kGet, out) && out.size() == 1);
    put<uint16_t>(kHintAt + 0x1000 + 0xB58, 5000);
    check("a length nobody believes is left out", shown(kBase, kGet, out) && out.empty());
    put<uint16_t>(kMan + 0x120, 999);
    check("a number nobody believes: not readable", !shown(kBase, kGet, out));
    fresh();
    hint(0, "Cigarettes (full)");
    constexpr uint64_t kAct = 0x240000000, kOne = 0x250000000, kLink = 0x260000000;
    Action a;
    check("the actions not readable", !action(kBase, 7, kGet, a));
    put(kBase + kActions, kAct), put<uint32_t>(kAct + 0xAC, 2);
    for (int i = 0; i < 2; ++i) put(kAct + 0xB0 + 8 * i, kOne + i * 0x1000ull), put<uint32_t>(kOne + i * 0x1000ull + 0x24, 6 + i), put<uint64_t>(kOne + i * 0x1000ull + 0x610, 0);
    check("the action without a hint", action(kBase, 7, kGet, a) && !a.there);
    put(kOne + 0x1610, kLink), put(kLink, kHintAt);
    check("the action and what it says", action(kBase, 7, kGet, a) && a.there && a.stands && a.text == "Cigarettes (full)");
    std::vector<Offer> offered;
    check("the action by its number", offers(kBase, kGet, offered) && offered.size() == 1 && offered[0].kind == 7 && offered[0].able && offered[0].text == "Cigarettes (full)");
    put<uint8_t>(kHintAt + 0xC0, 0);
    check("... and with a grey key", offers(kBase, kGet, offered) && offered.size() == 1 && !offered[0].able);
    check("a grey key: there, and nothing to take over", action(kBase, 7, kGet, a) && a.there && !a.stands && a.grey);
    put<uint8_t>(kHintAt + 0xC0, 1);
    put<uint32_t>(kHintAt + 0xBD8, 3);
    check("there, but not shown, with the reason", action(kBase, 7, kGet, a) && a.there && !a.stands && !a.grey && a.why == 3);

    int sets = 0;
    bool hidden = false;
    const auto hide = [&](bool on) { ++sets, hidden = on; };
    const Action none, on{true, true, 0, "Cigarettes"}, two{true, true, 0, "Bottle"}, grey{true, false, 0, "Cigarettes (full)", true};
    const std::string is = "Cigarettes";
    {
        TakeOver t;
        check("nothing there, nothing done", t.tick(1000, true, none, false, true, false, hide).empty() && !sets);
        check("you walk: the game's stays", t.tick(1008, true, on, false, false, false, hide).empty() && !sets);
        check("ours comes first, the game's stays until ours was drawn", t.tick(1016, true, on, false, true, false, hide) == is && !sets);
        check("ours was drawn: the game's goes", t.tick(1032, true, on, true, true, false, hide) == is && hidden && sets == 1);
        bool stays = true;  // as seen on 2026-12-28: from the next tick on the game says there is none
        for (uint64_t now = 1048; now < 7000; now += 16) stays = stays && t.tick(now, true, none, true, true, false, hide) == is;
        check("the game has no hint while it is hidden: ours stays, the switch is set once", stays && sets == 1);
        check("not for ever: after six seconds the game has it back", t.tick(7040, true, none, true, true, false, hide).empty() && !hidden && t.rests());
        check("... and keeps it until you take a step", t.tick(7056, true, on, true, true, false, hide).empty() && t.tick(9000, true, on, false, false, false, hide).empty() && t.tick(9500, true, on, false, true, false, hide) == is);
        t.tick(9516, true, on, true, true, false, hide);
        check("a step: at once back", hidden && t.tick(9532, true, none, true, false, false, hide).empty() && !hidden);
        t.tick(10000, true, on, false, true, false, hide), t.tick(10016, true, on, true, true, false, hide);
        check("a mission begins: at once back", hidden && t.tick(10032, false, none, true, true, false, hide).empty() && !hidden && !t.held());
        t.tick(10100, true, on, true, true, false, hide);
        check("ours is not drawn any more: the game's is back", hidden && !t.tick(10200, true, none, false, true, false, hide).empty() && t.tick(10260, true, none, false, true, false, hide).empty() && !hidden);
        t.tick(10300, true, on, true, true, false, hide);
        check("full in the meantime: back", hidden && t.tick(10316, true, grey, true, true, false, hide).empty() && !hidden);
        t.tick(10400, true, on, true, true, false, hide), t.end(hide);
        check("the end puts it back", !hidden && !t.held());
    }
    const auto press = [&](TakeOver& t, uint64_t now, const Action& after) {  // held, then the key for 120 ms, then what the game shows
        t.tick(now, true, on, false, true, false, hide), t.tick(now + 16, true, on, true, true, false, hide);
        const bool was = hidden;
        for (uint64_t k = 32; k < 1400; k += 16) t.tick(now + k, true, k < 100 ? on : after, false, true, k < 152, hide);
        return was;
    };
    {
        TakeOver t;
        check("the key: the game has its own back at once", press(t, 20000, none) && !hidden);
        check("the key picked it up: nothing is given up", !t.left());
        check("another thing lay below", press(t, 30000, two) && !t.left());
        check("now it is full", press(t, 40000, grey) && !t.left());
        check("the key did nothing: left to the game for good", press(t, 50000, on) && t.left() == TakeOver::KEY && !hidden && t.tick(60000, true, on, true, true, false, hide).empty() && !hidden);
    }
    {
        Standing s;
        check("standing: not at once", !s.tick(1000, 0, 0, 0, 10, 350) && !s.tick(1300, 0, 0, 0, 10, 350) && s.tick(1400, 0.1f, 0, 0, 12, 2));
        check("standing: a step", !s.tick(1416, 0.4f, 0, 0, 12, 2) && s.tick(1900, 0.4f, 0, 0, 12, 2));
        check("standing: the camera turns, over north too", !s.tick(1916, 0.4f, 0, 0, 12, 330) && s.tick(2400, 0.4f, 0, 0, 12, 345) && !s.tick(2416, 0.4f, 0, 0, 60, 345));
    }
    check("plain: signs, a space that does not break, a lonely ~", plain(" ~r~Binoculars (1\xC2\xA0$)~s~ ") == "Binoculars (1 $)" && plain("a ~ b") == "a  b" && plain("~x~").empty());
    {
        HandMeal m;
        const auto shows = [](std::initializer_list<const char*> words) { std::vector<Hint> v; for (const char* w : words) { Hint h; h.text = w; h.able = true; v.push_back(h); } return v; };
        const auto run = [&](uint64_t from, uint64_t to, const std::vector<Hint>& l) { HandMeal::Eaten e; for (uint64_t t = from; t < to; t += 16) if (const auto r = m.tick(t, &l); r.is) e = r; return e; };
        run(1000, 2000, shows({"Flaming Os Chili Chips (3 $)"})), run(2000, 5000, shows({"Essen", "Wegwerfen"})), run(5000, 14000, shows({"Essen"}));
        const auto e = run(14000, 15000, shows({}));
        check("eaten out of the hand: once, with its name", e.is && !e.drink && e.what == "Flaming Os Chili Chips" && !run(15000, 20000, shows({})).is);
        run(30000, 33000, shows({"Drink", "Throw Away"}));
        check("thrown away: nothing", !run(33000, 35000, shows({})).is);
        run(40000, 41000, shows({"Trinken", "Wegwerfen"})), run(41000, 45000, shows({"Trinken"}));
        check("a drink", run(45000, 46000, shows({})).drink);
        run(50000, 55000, shows({"Essen"}));
        check("food that only stands there: nothing", !run(55000, 56000, shows({})).is);
        KeyGame g;
        const auto play = [&](uint64_t from, uint64_t to, const std::vector<Hint>& l, int key, float moved = 0.f) { bool up = false; for (uint64_t t = from; t < to; t += 16) up = g.tick(t, &l, key, moved, false); return up; };
        play(100000, 101000, shows({"Einbrechen", "Schl\xC3\xBCssel klonen"}), 0), play(101000, 101100, shows({"Einbrechen", "Schl\xC3\xBCssel klonen"}), 'E');
        check("cloning a key: the display stands after its hint has gone", play(101100, 108000, shows({}), 0) && g.with() == 'E');
        check("until you walk away", !play(108000, 108100, shows({}), 0, 7.f));
        play(200000, 201000, shows({"Aufbrechen"}), 0);
        check("only walked past: nothing", !play(201000, 205000, shows({}), 0));
        play(300000, 301000, shows({"Aufbrechen"}), 'F'), play(301000, 302000, shows({}), 0);
        check("it ends by itself", g.up() && !play(302000, 327000, shows({}), 0));
        check("another hint is no such game", (play(400000, 401000, shows({"\xC3\x96" "ffnen"}), 'E'), !play(401000, 402000, shows({}), 0)));
    }
    return vtest::finish("gamehintstest");
}
