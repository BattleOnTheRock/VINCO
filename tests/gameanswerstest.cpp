// Whose is this person just now: what the game's hints and its scripts' markers say (menu/features/game_answers.h), with made-up hints and a made-up memory.
#include "../menu/features/game_answers.h"

#include <map>

#include "support/check.h"

using namespace vinco::gameanswers;
using vinco::gamehints::Hint;
using vinco::gamehints::Offer;
namespace {
using vtest::check;
const std::vector<Line> kNone;
const std::vector<Line> kOwn{{"Greet", false}, {"Taunt", false}}, kAsk{{"Decline", true}, {"Give cigarette", true}};

void lines() {
    const auto l = linesOf({{1, "Greet", true}, {2, "Decline", true}, {3, "Full", false}}, {{9, true, "Greet"}});
    check("what is none of the player's actions comes from a script, a grey key counts for nothing", l.size() == 2 && !l[0].script && l[1].script && l[1].text == "Decline" && scriptsIn(l) == 1);
}
void passer() {
    Told t;
    uint64_t now = 100000;
    for (int i = 0; i < 3; ++i) t.look(now += 250, 0, false, {{"Open", true}});
    check("somebody is under the button, the first look alone says nothing", !t.look(now += 60, 5, true, kOwn) && t.words(now, 5).empty());
    check("the second one does", t.look(now += 60, 5, true, kOwn) && t.words(now, 5) == std::vector<std::string>{"Greet", "Taunt"});
    for (int i = 0; i < 40; ++i) t.look(now += 60, 5, true, {{"Greet", false}, {"Taunt", false}, {"Open", true}});
    check("the game's own answers make nobody the game's, nor does what stood there before", !t.asked(now, 5) && t.words(now, 5).size() == 2);
    check("the words belong to that person alone", t.words(now, 6).empty());
    t.look(now += 60, 0, false, kOwn), t.look(now += 250, 0, false, kNone);
    for (int i = 0; i < 3; ++i) t.look(now += 60, 6, true, kOwn);
    check("what still stands when the button is up is not taken for something that always stands there", t.words(now, 6).size() == 2);
    check("after ten minutes nobody knows them any more", t.words(now + kKnown + 1, 6).empty());
}
void event() {
    Told t;
    uint64_t now = 100000;
    t.look(now, 0, false, kNone);
    for (int i = 0; i < 4; ++i) t.look(now += 60, 5, true, kAsk);
    check("a short click says nothing about them", !t.asked(now, 5));
    bool told = false;
    for (int i = 0; i < 8; ++i) told = t.look(now += 60, 5, true, kAsk) || told;
    check("held longer, a script that asks makes them the game's, and it is told once", told && t.asked(now, 5) && !t.look(now += 60, 5, true, kAsk) && !t.asked(now, 6));
    check("for a minute", t.asked(now + kAsked, 5) && !t.asked(now + kAsked + 1, 5));
    t.look(now += 60, 0, false, kNone);
    for (int i = 0; i < 12; ++i) t.look(now += 60, 6, true, kAsk);
    check("the same words at a second person: those are everybody's, and neither of the two is the game's", !t.asked(now, 6) && !t.asked(now, 5));
    t.forget();
    check("after a load nobody is known", !t.asked(now, 5) && t.words(now, 5).empty());
}
void choice() {
    Told t;
    uint64_t now = 100000;
    t.look(now, 0, false, {{"Open", true}});
    check("one hint of a script is no choice: a door", !t.choice(now));
    t.look(now += 250, 0, false, kAsk);
    check("two are one", t.choice(now) && t.choice(now + 700) && !t.choice(now + 701));
    t.look(now += 100, 5, true, kAsk);
    check("it stays one while the button is down", (t.look(now += 900, 5, true, kAsk), t.choice(now)));
    t.look(now += 60, 0, false, kNone);
    check("and is over when it is gone", !t.choice(now + 800));
    t.look(now += 250, 0, false, kOwn), t.look(now += 2000, 0, false, kOwn);
    check("two of your own actions are none", !t.choice(now));
}
void window() {
    Window w;
    uint64_t now = 100000;
    w.idle(now, {{"Open", true}});
    check("what stood there before our window is nothing new", w.look(now += 100, 5, {{"Open", true}}).empty() && w.look(now += 150, 5, {{"Open", true}}).empty());
    check("nor what stands there right after the click that opened it", w.look(now += 150, 5, {{"Taunt", true}}).empty() && w.look(now += 700, 5, {{"Taunt", true}}).empty() && w.look(now += 150, 5, {{"Taunt", true}}).empty());
    check("one look is not enough", w.look(now += 150, 5, kAsk).empty());
    check("the second one closes it", w.look(now += 150, 5, kAsk) == "Decline");
    Window v;
    v.idle(now, kNone);
    for (int i = 0; i < 6; ++i) v.look(now += 150, 5, kNone);
    check("your own actions close nothing", v.look(now += 150, 5, kOwn).empty() && v.look(now += 150, 5, kOwn).empty());
    now += 1000, v.look(now, 5, kAsk);
    check("the next window about the same person goes on from the first", v.look(now += 150, 5, kAsk) == "Decline");
    now += 5000;
    check("a later one begins anew", v.look(now, 5, kAsk).empty() && v.look(now += 700, 5, kAsk).empty() && v.look(now += 150, 5, kAsk).empty());
}

constexpr uint64_t kBase = 0x140000000, kTable = 0x200000000, kScript = 0x210000000, kList = 0x220000000, kThing = 0x230000000, kPed = 0x240000000;
std::map<uint64_t, uint8_t> g_memory;
template <class T> void put(uint64_t at, T v) { uint8_t b[sizeof v]; std::memcpy(b, &v, sizeof v); for (std::size_t i = 0; i < sizeof v; ++i) g_memory[at + i] = b[i]; }
const auto kGet = [](uint64_t at, auto& v) {
    uint8_t b[sizeof v];
    for (std::size_t i = 0; i < sizeof v; ++i) { const auto it = g_memory.find(at + i); if (it == g_memory.end()) return false; b[i] = it->second; }
    std::memcpy(&v, b, sizeof v);
    return true;
};
void thing(int i, uint16_t kind, uint64_t on, uint64_t next) { const uint64_t t = kThing + i * 0x100ull; put(t + 8, kind), put(t + 0x28, next), put(t + 0x38, on); }
void someone(int i, uint8_t type, float x) { const uint64_t p = kPed + i * 0x100ull; put(p + 0x30, type), put(p + 0x70, x), put(p + 0x74, 2.f), put(p + 0x78, 3.f); }
void markers() {
    std::vector<Spot> out;
    check("not readable is not the same as none", !markedPeople(kBase, kGet, out));
    put<uint32_t>(kBase + kContexts, 2), put(kBase + kContexts + 8, kTable);
    put<uint32_t>(kTable, 7), put(kTable + 8, kScript), put<uint32_t>(kTable + 16, 8), put(kTable + 24, kScript + 0x1000);
    put(kScript, kBase + kContext), put(kScript + 0x378, kList), put(kScript + 0x1000, kBase + 0x1234);  // the second is something else
    put<uint64_t>(kList + 0x30, 0);
    check("a script that made nothing", markedPeople(kBase, kGet, out) && out.empty());
    put(kList + 0x30, kThing);
    thing(0, kMarker, 0, kThing + 0x100), thing(1, 5, kPed, kThing + 0x200), thing(2, kMarker, kPed + 0x100, kThing + 0x300), thing(3, kMarker, kPed, 0);
    someone(0, kPerson, 10.f), someone(1, 4, 20.f);
    check("a marker on the map, another thing, a marker on a car: only the one on a person counts", markedPeople(kBase, kGet, out) && out.size() == 1 && out[0].x == 10.f && out[0].z == 3.f);
    check("who stands there is the one, who stands beside is not", marked(out, 10.2f, 2.f, 3.f) && !marked(out, 11.f, 2.f, 3.f) && !marked({}, 10.f, 2.f, 3.f));
    thing(3, kMarker, kPed, kThing);
    check("a list that runs in a circle comes to an end", markedPeople(kBase, kGet, out));
    put<uint32_t>(kBase + kContexts, 5000);
    check("a number nobody believes: not readable", !markedPeople(kBase, kGet, out));
}
}  // namespace

int main() {
    lines(), passer(), event(), choice(), window(), markers();
    return vtest::finish("gameanswerstest");
}
