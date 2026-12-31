// What stands on the screen when (menu/hud_scene.h): every situation by itself, every change from one to another, and quick changes back
// and forth, which must not flicker. No game.
//   scenetest            the checks
//   scenetest --table    the rules as a table for docs/WIDGETS.md and the wiki
#include "../menu/hud_scene.h"

#include "support/check.h"

#include <cstring>
#include <functional>
#include <string>
#include <vector>

using namespace vhscene;

namespace {
struct Situation { const char* name; const char* word; std::function<void(Facts&)> make; };
void drives(Facts& f) { f.seated = f.driver = true, f.need |= bit(SPEED_) | bit(NAV_) | bit(MIRROR_); }
const std::vector<Situation> kAll = {
    {"on foot, calm", "calm", [](Facts&) {}},
    {"on foot, armed", "armed", [](Facts& f) { f.armed = true; }},
    {"fight", "fight", [](Facts& f) { f.armed = f.fight = true, f.need |= bit(WEAPON_); }},
    {"wanted, on foot", "wanted", [](Facts& f) { f.stars = 2, f.urgent |= bit(WANTED_); }},
    {"driving", "driving", drives},
    {"chase", "wanted", [](Facts& f) { drives(f), f.stars = 3, f.urgent |= bit(WANTED_); }},
    {"passenger", "passenger", [](Facts& f) { f.seated = true; }},
    {"flying", "flying", [](Facts& f) { f.seated = f.driver = f.air = true; }},
    {"boat", "boat", [](Facts& f) { f.seated = f.driver = f.water = true; }},
    {"swimming", "swimming", [](Facts& f) { f.swims = true; }},
    {"talk, a question", "talk", [](Facts& f) { f.talk = true; }},
    {"call", "call", [](Facts& f) { f.call = true; }},
    {"phone", "phone", [](Facts& f) { f.phone = true; }},
    {"the game talks", "conversation", [](Facts& f) { f.conversation = true; }},
    {"mission", "mission", [](Facts& f) { f.mission = true; }},
    {"prison", "prison", [](Facts& f) { f.prison = true; }},
    {"idle", "idle", [](Facts& f) { f.still = 60.f; }},
    {"driving, from inside", "driving", [](Facts& f) { drives(f), f.inside = true; }},
    {"dark, asleep", "dark", [](Facts& f) { f.dark = true; }},
    {"arrested", "arrested", [](Facts& f) { f.arrested = true, f.stars = 2; }},
    {"dead", "dead", [](Facts& f) { f.dead = true; }},
    {"photo", "photo", [](Facts& f) { f.photo = true; }},
    {"our menu", "menu", [](Facts& f) { f.menu = true; }},
    {"studio, wardrobe", "studio", [](Facts& f) { f.studio = f.menu = true; }},
    {"shop", "shop", [](Facts& f) { f.shop = true; }},
    {"pause, map", "pause", [](Facts& f) { f.pause = true; }},
    {"scene", "film", [](Facts& f) { f.film = true; }},
    {"loading", "loading", [](Facts& f) { f.loading = true; }},
};
Facts factsOf(size_t i) { Facts f; kAll[i].make(f); return f; }
size_t named(const char* name) {
    for (size_t i = 0; i < kAll.size(); ++i) if (!std::strcmp(kAll[i].name, name)) return i;
    std::printf("no such situation: %s\n", name);
    std::exit(2);
}
constexpr float kStep = 1.f / 30.f;
uint64_t can(const Facts& f) {  // what a display itself would show then: a speedometer only at the wheel, a gun only in the hand
    uint64_t all = ~0ull;
    if (!f.driver) all &= ~(bit(SPEED_) | bit(MIRROR_));
    if (f.seated && !f.driver) all &= ~bit(NAV_);
    if (!f.armed) all &= ~bit(WEAPON_);
    return all;
}
struct Run {
    Director d;
    uint64_t has = ~0ull;      // what has something to show, as far as it can in the situation
    int changes[kKindsMost] = {};
    float jump = 0.f;          // the largest step of a strength in one frame, cuts to another picture left out
    explicit Run(int mode) { d.mode = mode; }
    void frame(const Facts& f) {
        Level before[kKindsMost];
        float was[kKindsMost];
        const bool ran = ran_;
        for (int i = 0; i < kBuiltIn; ++i) before[i] = d.level(i), was[i] = d.strength(i);
        const uint64_t there = has & can(f);
        for (int i = 0; i < kBuiltIn; ++i) d.says(i, (there >> i) & 1);
        d.tick(f, kStep);
        for (int i = 0; i < kBuiltIn && ran; ++i) changes[i] += ((there >> i) & 1) && d.level(i) != before[i], jump = std::max(jump, std::fabs(d.strength(i) - was[i]));
        ran_ = true;
    }
    void go(const Facts& f, float seconds) { for (float t = 0.f; t < seconds; t += kStep) frame(f); }
    void forget() { std::memset(changes, 0, sizeof changes), jump = 0.f; }
    int most() const { return *std::max_element(changes, changes + kBuiltIn); }
    std::string levels(uint64_t of = ~0ull) const { std::string s; for (int i = 0; i < kBuiltIn; ++i) s += (of >> i) & 1 ? static_cast<char>('0' + d.level(i)) : '.'; return s; }
private:
    bool ran_ = false;
};
Event eventOf(size_t i) { Run r(CALM_MODE); r.go(factsOf(i), 5.f); return r.d.event(); }
std::string settled(int mode, size_t i, uint64_t of = ~0ull) {
    static std::string known[kModes][64];
    std::string& all = known[mode][i];
    if (all.empty()) { Run r(mode); r.go(factsOf(i), 12.f), all = r.levels(); }
    std::string s = all;
    for (int k = 0; k < kBuiltIn; ++k) if (!((of >> k) & 1)) s[static_cast<size_t>(k)] = '.';
    return s;
}

void each() {
    for (size_t i = 0; i < kAll.size(); ++i) {
        const std::string name = kAll[i].name;
        Run r(CALM_MODE);
        r.go(factsOf(i), 12.f);
        check(name + ": its word", std::string(r.d.word()) == kAll[i].word, r.d.word());
        check(name + ": within the room there is", r.d.room() <= kRoom[CALM_MODE], std::to_string(r.d.room()));
        check(name + ": as before and everything leave all of it there",
              settled(AS_BEFORE, i) == std::string(kBuiltIn, '2') && settled(EVERYTHING, i) == std::string(kBuiltIn, '2'));
        const std::string calm = settled(CALM_MODE, i), little = settled(LITTLE, i);
        check(name + ": little shows nothing faint", little.find('1') == std::string::npos, little);
        Run l(LITTLE);
        l.go(factsOf(i), 12.f);
        check(name + ": little stays within its room", l.d.room() <= kRoom[LITTLE], std::to_string(l.d.room()));
        if (r.d.event() >= DEAD) check(name + ": a warning of a mod is there", calm[MOD_WARNING_] == '2' && little[MOD_WARNING_] == '2', calm);
        else check(name + ": nothing of ours, but the weather in the menu", calm == (r.d.event() == MENU ? "2" : "0") + std::string(kBuiltIn - 1, '0'), calm);
    }
}

// What a player would miss, or be annoyed by.
void sentences() {
    const auto is = [&](const char* what, const char* name, int kind, char level, int mode = CALM_MODE) {
        const std::string s = settled(mode, named(name));
        check(what, s[static_cast<size_t>(kind)] == level, s);
    };
    is("fight: your values", "fight", STATUS_, '2');
    is("fight: your gun", "fight", WEAPON_, '2');
    is("fight: the bars and arrows of the enemies", "fight", MOD_THREAT_, '2');
    is("fight: no weather", "fight", WEATHER_, '0');
    is("fight: no money", "fight", MONEY_, '0');
    is("fight: a guide waits", "fight", CARD_, '0');
    is("chase: the stars", "chase", WANTED_, '2');
    is("chase: the speed", "chase", SPEED_, '2');
    is("chase: the way", "chase", NAV_, '2');
    is("chase: the mirror", "chase", MIRROR_, '2');
    is("driving: the speed", "driving", SPEED_, '2');
    is("driving: the mirror, also beside a guide", "driving", MIRROR_, '2');
    is("driving: the guide", "driving", CARD_, '2');
    is("little, in a fight: your values", "fight", STATUS_, '2', LITTLE);
    is("little, in a fight: your gun", "fight", WEAPON_, '2', LITTLE);
    is("little, a chase: the way", "chase", NAV_, '2', LITTLE);
    is("little, calm: your values are away", "on foot, calm", STATUS_, '0', LITTLE);
    is("driving: nobody to talk to", "driving", TALK_HINT_, '0');
    is("passenger: no mirror", "passenger", MIRROR_, '0');
    is("passenger: no arrows on the road", "passenger", MOD_GUIDE_, '0');
    is("from inside: the car has its own mirror", "driving, from inside", MIRROR_, '0');
    is("a talk: no weather", "talk, a question", WEATHER_, '0');
    is("a talk: no empty stars", "talk, a question", WANTED_, '0');
    is("a fight nobody has called the police for: the stars are faint", "fight", WANTED_, '1');
    is("a talk: no compass", "talk, a question", COMPASS_, '0');
    is("asleep: nothing", "dark, asleep", STATUS_, '0');
    is("dead: nothing", "dead", WANTED_, '0');
    is("calm: the talk hint", "on foot, calm", TALK_HINT_, '2');
    is("calm: no gun in hand, no gun on the screen", "on foot, calm", WEAPON_, '0');
    is("calm: your values are faint", "on foot, calm", STATUS_, '1');
    is("idle: they are gone", "idle", STATUS_, '0');

    Facts f = factsOf(named("on foot, calm"));
    f.need = bit(STATUS_) | bit(MONEY_);
    Run r(CALM_MODE);
    r.has = ~(bit(CARD_) | bit(NAV_));
    r.go(factsOf(named("on foot, calm")), 5.f), r.go(f, 0.2f);
    check("what matters now comes at once", r.d.level(STATUS_) == SHOWN && r.d.level(MONEY_) == SHOWN, r.levels());
    r.go(factsOf(named("on foot, calm")), 3.f);
    check("... stays for a moment", r.d.level(STATUS_) == SHOWN);
    r.go(factsOf(named("on foot, calm")), 3.f);
    check("... and steps back", r.d.level(STATUS_) == FAINT, r.levels());

    // a display that comes and goes takes nobody along
    r = Run(CALM_MODE), r.go(factsOf(named("driving")), 6.f), r.forget();
    for (int i = 0; i < 12; ++i) r.has = i % 2 ? ~0ull : ~bit(NAV_), r.go(factsOf(named("driving")), 0.9f);
    check("one that comes and goes does not move the others", r.most() <= 1, std::to_string(r.most()));

    f = factsOf(named("talk, a question")), f.need = bit(MONEY_), f.urgent = bit(STATUS_);
    r = Run(CALM_MODE), r.go(f, 3.f);
    check("in a talk only what is urgent", r.d.level(MONEY_) == FAINT && r.d.level(STATUS_) == SHOWN, r.levels());
    f = factsOf(named("dark, asleep")), f.urgent = ~0ull;
    r = Run(CALM_MODE), r.go(f, 3.f);
    check("asleep not even that", r.d.level(STATUS_) == HIDDEN, r.levels());

    r = Run(CALM_MODE), r.d.when[WEATHER_] = ALWAYS, r.d.when[MONEY_] = WHEN_NEEDED, r.d.when[STATUS_] = WHEN_NEEDED;
    r.go(factsOf(named("fight")), 3.f);
    check("always is always, when needed is not without a need", r.d.level(WEATHER_) == SHOWN && r.d.level(MONEY_) == HIDDEN && r.d.level(STATUS_) == HIDDEN, r.levels());
    f = factsOf(named("fight")), f.need = bit(STATUS_), r.go(f, 0.5f);
    check("... and there with one", r.d.level(STATUS_) == SHOWN, r.levels());
    r = Run(CALM_MODE), f = factsOf(named("fight")), f.armed = false, r.go(f, 3.f);
    check("bare hands: no gun on the screen", r.d.level(WEAPON_) == HIDDEN, r.levels());
    r = Run(CALM_MODE), r.d.when[MIRROR_] = ALWAYS, r.go(factsOf(named("driving, from inside")), 3.f);
    check("the mirror from inside, for whoever wants it always", r.d.level(MIRROR_) == SHOWN, r.levels());
    r = Run(AS_BEFORE), r.d.when[STATUS_] = WHEN_NEEDED, r.go(factsOf(0), 3.f);
    check("a widget's own choice counts in every mode", r.d.level(STATUS_) == HIDDEN && r.d.level(WEATHER_) == SHOWN, r.levels());

    r = Run(CALM_MODE), r.has = bit(WEATHER_) | bit(COMPASS_), r.go(factsOf(0), 3.f);
    check("what has nothing to show takes nobody's room", r.d.room() == 4, std::to_string(r.d.room()));
    check("a kind that has nothing says no", !r.d.says(MONEY_, false) && r.d.says(WEATHER_, true));
    r = Run(EVERYTHING), r.go(factsOf(0), 1.f);
    check("everything: also what has nothing new", r.d.says(MONEY_, false) && r.d.says(WANTED_, false) && !r.d.says(NAV_, false) && !r.d.says(WEAPON_, false));
    r = Run(AS_BEFORE), r.go(factsOf(0), 1.f);
    check("as before: a display decides for itself", !r.d.says(MONEY_, false) && r.d.says(MONEY_, true) && r.d.strength(MONEY_) == 1.f);
    check("before the first look all is there", Director().level(WEATHER_) == SHOWN && Director().strength(WEATHER_) == 1.f && Director().says(WEATHER_, true) && !Director().newsWait());
}

void news() {
    for (size_t i = 0; i < kAll.size(); ++i) {
        const auto waits = [&](int mode) { Run r(mode); r.go(factsOf(i), 3.f); return r.d.newsWait(); };
        const std::string w = kAll[i].word;
        const bool quiet = w == "fight" || w == "wanted" || w == "talk" || w == "call" || w == "conversation" || w == "dark" || w == "arrested" || w == "dead";
        check(std::string(kAll[i].name) + ": news " + (quiet ? "wait" : "come"), waits(CALM_MODE) == quiet && !waits(AS_BEFORE) && !waits(EVERYTHING) && waits(LITTLE) == (quiet || w == "mission"));
    }
}

// From everything to everything else: the same picture as when it had always been so, on a straight way there.
void pairs() {
    int count = 0;
    std::string other, restless, jumps, late;
    for (const int mode : {CALM_MODE, LITTLE})
        for (size_t a = 0; a < kAll.size(); ++a)
            for (size_t b = 0; b < kAll.size(); ++b) {
                if (a == b) continue;
                ++count;
                const std::string name = std::string(kAll[a].name) + " -> " + kAll[b].name;
                Run r(mode);
                r.go(factsOf(a), 12.f), r.forget();
                r.go(factsOf(b), 0.1f);
                const uint64_t of = can(factsOf(b));
                const std::string soon = r.levels(of), goal = settled(mode, b, of);
                r.go(factsOf(b), 16.f);
                // a panel keeps the picture it came up with; what is stronger than a panel goes on for a moment
                const bool kept = factsOf(b).talk && eventOf(a) > TALK;
                if (r.levels(of) != (kept ? soon : goal)) other += name + ": " + r.levels(of) + " and not " + (kept ? soon : goal) + "\n";
                if (r.most() > 3) restless += name + ": " + std::to_string(r.most()) + " changes of one display\n";
                if (r.jump > kStep / kFadeIn + 0.001f) jumps += name + ": " + std::to_string(r.jump) + "\n";
                // another picture, a black screen or a panel goes on for a moment, and nobody fights from the water within a tenth of a second
                const Event from = eventOf(a);
                if (factsOf(b).fight && from > TALK && !factsOf(a).swims && soon[WEAPON_] != '2') late += name + ": " + soon + "\n";
                if (factsOf(b).stars && !factsOf(b).arrested && from >= TALK && soon[WANTED_] != '2') late += name + ": " + soon + "\n";
            }
    check(std::to_string(count) + " changes: afterwards the picture is that of the new situation", other.empty(), other.substr(0, 1500));
    check("... no display changes more than three times on the way", restless.empty(), restless.substr(0, 1500));
    check("... nothing jumps", jumps.empty(), jumps.substr(0, 1500));
    check("... a fight and the stars are there within a tenth of a second", late.empty(), late.substr(0, 1500));
}

// Back and forth, as a situation at its border does: a car that stops and rolls, a gap between two shots, a need that comes and goes.
void flicker() {
    std::string bad;
    int count = 0;
    for (size_t a = 0; a < kAll.size(); ++a)
        for (size_t b = a + 1; b < kAll.size(); ++b) {
            const Facts fa = factsOf(a), fb = factsOf(b);
            if (eventOf(a) < DEAD || eventOf(b) < DEAD) continue;  // another picture: ours come and go with it
            for (const float every : {0.05f, 0.2f, 0.45f, 0.9f}) {
                ++count;
                Run r(CALM_MODE);
                r.go(fa, 10.f), r.forget();
                for (float t = 0.f; t < 20.f; t += 2 * every) r.go(fb, every), r.go(fa, every);
                if (r.most() > 4) bad += std::string(kAll[a].name) + " <-> " + kAll[b].name + " every " + std::to_string(every) + " s: " + std::to_string(r.most()) + " changes in 20 s\n";
            }
        }
    check(std::to_string(count) + " times back and forth for 20 s: no display changes more than four times", bad.empty(), bad.substr(0, 2500));
}

void panels() {
    Run r(CALM_MODE);
    Facts f = factsOf(named("driving"));
    r.go(f, 5.f);
    f.talk = true, r.go(f, 1.f);
    const std::string open = r.levels();
    r.forget();
    f.driver = f.seated = false, f.stars = 0, f.armed = true, f.need = ~0ull, f.mission = true, f.still = 100.f;
    r.go(f, 8.f);
    check("while a panel is open nothing changes", r.levels() == open && r.most() == 0, open + " -> " + r.levels());
    f.urgent = bit(WANTED_) | bit(STATUS_), r.go(f, 0.2f);
    check("... but the stars and a low health come", r.d.level(WANTED_) == SHOWN && r.d.level(STATUS_) == SHOWN, r.levels());
    f.talk = false, f.urgent = 0, f.mission = false, f.need = 0, f.still = 0.f, r.go(f, 12.f);
    check("... afterwards it is as it should be", r.levels() == settled(CALM_MODE, named("on foot, armed")), r.levels());

    // the ways of moving
    r = Run(CALM_MODE), f = factsOf(named("driving")), r.go(f, 4.f), f.air = true, r.go(f, 1.5f);
    check("a hop is no flight", r.d.way() == DRIVE);
    r.go(f, 2.f), check("three seconds are", r.d.way() == FLY);
    f.air = false, r.go(f, 2.f), check("a touch of the ground is no landing", r.d.way() == FLY);
    r.go(f, 3.f), check("staying there is one", r.d.way() == DRIVE);
    r = Run(CALM_MODE), f = factsOf(named("fight")), r.go(f, 4.f), f.fight = false, r.go(f, 4.f);
    check("a fight is over some seconds after the last shot", r.d.event() == FIGHT);
    r.go(f, 3.f), check("... then you are only armed", r.d.event() == ARMED);
    f = factsOf(named("fight")), r.go(f, 2.f), f = factsOf(named("dead")), r.go(f, 2.f), r.go(factsOf(0), 1.5f);
    check("a new life begins calm", r.d.event() == CALM, r.d.word());
    Director told;
    told.mode = CALM_MODE;
    int said = 0;
    for (int i = 0; i < 300; ++i) told.tick(factsOf(i < 150 ? 0 : named("wanted, on foot")), kStep), said += told.changed();
    check("a change is told once: the beginning and the stars", said == 2, std::to_string(said));
    Run fast(CALM_MODE);
    fast.d.still = true, fast.go(factsOf(0), 2.f), fast.frame(factsOf(named("dark, asleep")));
    check("without motion it is gone at once", fast.d.strength(WEATHER_) == 0.f);
}

void kindsOfMods() {
    check("the parts of a bundle", kindDrawn("enemy-bars", Drawn::rect, 0.1f, 0.01f) == MOD_THREAT_ && kindDrawn("route-arrows", Drawn::arrow3d, 1, 1) == MOD_GUIDE_ &&
                                       kindDrawn("map-markers", Drawn::text, 0, 0.02f) == MOD_MARK_ && kindDrawn("dashboard", Drawn::text, 0, 0.055f) == SPEED_ &&
                                       kindDrawn("hardcore", Drawn::text, 0, 0.018f) == MOD_WARNING_);
    check("another mod goes by what it draws", kindDrawn("mine", Drawn::rect, 0.1f, 0.1f) == MOD_DISPLAY_ && kindDrawn("mine", Drawn::rect, 1, 1) == MOD_EFFECT_ && kindDrawn("mine", Drawn::rect, 0.02f, 1) == MOD_EFFECT_ &&
                                                   kindDrawn("mine", Drawn::icon, 0.03f, 0.03f) == MOD_MARK_ && kindDrawn("mine", Drawn::arrow, 0.03f, 0.03f) == MOD_GUIDE_ &&
                                                   kindDrawn("mine", Drawn::mark, 0.03f, 0.03f) == MOD_THREAT_ && kindDrawn("mine", Drawn::text, 0, 0.02f) == MOD_DISPLAY_);
    check("a countdown is always there", kindDrawn("street-race", Drawn::text, 0, 0.10f) == MOD_WARNING_ && kindDrawn("mine", Drawn::text, 0, 0.09f) == MOD_WARNING_);
    check("the words of vh.draw_as", kindSaid("warning") == MOD_WARNING_ && kindSaid("display") == MOD_DISPLAY_ && kindSaid("weather") == -1 && kindSaid("") == -1);
}

void rules() {
    bool whole = true, widgets = true;
    for (int i = 0; i < kBuiltIn; ++i) {
        const Rule& r = kinds().all[static_cast<size_t>(i)];
        whole = whole && std::strlen(r.events) == static_cast<size_t>(kColumns) && std::string(r.events).find_first_not_of("012") == std::string::npos && r.rank >= 0 && r.rank <= 100;
        for (int j = 0; j < i; ++j) whole = whole && r.rank != kinds().all[static_cast<size_t>(j)].rank;
        if (i < 11) widgets = widgets && r.widget == i && kindOfWidget(i) == i;
    }
    check("every rule is whole and has a rank of its own", whole && kColumns == 14);
    check("the widgets are in their order", widgets && kindOfWidget(11) == -1);
    const int tide = add({"tide", 45, 1, true, false, {2, 1, 1, 1, 2, 2}, "00001110021112", 11});
    check("a new widget registers its kind", tide == kBuiltIn && kindOfWidget(11) == tide);
    check("a rule that is not whole is refused, and its display is always there", add({"half", 1, 1, false, false, {2, 2, 2, 2, 2, 2}, "012"}) == -1 && Director().says(-1, true) && Director().level(-1) == SHOWN);
    Director d;
    d.mode = CALM_MODE;
    for (int i = 0; i < 200; ++i) d.says(tide, true), d.tick(factsOf(named("fight")), kStep);
    check("... and obeys", d.level(tide) == FAINT && std::fabs(d.strength(tide) - kFaint) < 0.001f);
    for (int i = kinds().count; i < kKindsMost; ++i) add({"more", 1, 0, false, false, {2, 2, 2, 2, 2, 2}, "22222222222222"});
    check("no room for more than there is", add({"more", 1, 0, false, false, {2, 2, 2, 2, 2, 2}, "22222222222222"}) == -1);
}

// "As before", no display "when needed", no mod that listens: nobody asks any more, and what was hidden or faint in that moment has to be
// there again in full. In our menu everything of ours is hidden, and that is where the row is switched.
void asBefore() {
    for (const char* from : {"our menu", "fight"}) {
        Run r(CALM_MODE);
        r.go(factsOf(named("fight")), 12.f), r.go(factsOf(named(from)), 2.f);
        const bool was = r.d.level(MONEY_) == HIDDEN && r.d.strength(MOD_DISPLAY_) < 1.f;
        r.d.mode = AS_BEFORE;
        r.d.allThere();
        bool all = true, full = true;
        for (int i = 0; i < kBuiltIn; ++i) all = all && r.d.level(i) == SHOWN, full = full && r.d.strength(i) == 1.f;
        check(std::string("as before, switched in: ") + from + ": something was hidden", was);
        check(std::string("as before, switched in: ") + from + ": all of it is there again", all, r.levels());
        check(std::string("as before, switched in: ") + from + ": and in full", full);
    }
    Run r(CALM_MODE);
    r.go(factsOf(named("on foot, calm")), 12.f);
    r.go(factsOf(named("fight")), 1.2f);  // the money has gone in this moment: its level changed less than a moment ago
    check("as before, right after a change: something was hidden", r.d.level(MONEY_) == HIDDEN, r.levels());
    r.d.mode = AS_BEFORE;
    r.d.allThere();
    check("as before, right after a change: all of it is there again", r.levels() == std::string(kBuiltIn, '2'), r.levels());
}

void table() {  // Calm, everything there that can be there
    static const char* const kSay[3] = {"\xE2\x80\x93", "faint", "yes"};
    std::printf("| What |");
    for (const auto& s : kAll) { Run r(CALM_MODE); r.go(factsOf(static_cast<size_t>(&s - kAll.data())), 0.1f); if (r.d.event() >= DEAD) std::printf(" %s |", s.name); }
    std::printf("\n|---|");
    for (const auto& s : kAll) { Run r(CALM_MODE); r.go(factsOf(static_cast<size_t>(&s - kAll.data())), 0.1f); if (r.d.event() >= DEAD) std::printf("---|"); }
    for (int k = 0; k < kBuiltIn; ++k) {
        std::printf("\n| %s |", kRules[k].key);
        for (size_t i = 0; i < kAll.size(); ++i) {
            Run r(CALM_MODE);
            r.has = bit(k);  // by itself: the room is another rule
            if (!(can(factsOf(i)) & bit(k))) { if (r.go(factsOf(i), 0.1f), r.d.event() >= DEAD) std::printf(" %s |", kSay[0]); continue; }
            r.go(factsOf(i), 12.f);
            if (r.d.event() >= DEAD) std::printf(" %s |", kSay[r.d.level(k)]);
        }
    }
    std::printf("\n");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "--table")) return table(), 0;
    each(), sentences(), news(), panels(), kindsOfMods(), pairs(), flicker(), asBefore(), rules();
    return vtest::finish("scenetest");
}
