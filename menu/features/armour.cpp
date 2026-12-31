#include "armour.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include "../../sdk/vinco/invoke.h"
#include "../game/bag.h"
#include "../game/ledger.h"
#include "../host.h"
#include "../text_core.h"
#include "dresser.game.h"
#include "dresser.h"

namespace vinco::armour {
namespace {

constexpr int kArmour = 1;  // among the values of a body: health, armour ...
float valueOf(Ped p) { return vh::invoke<float>(0x8A0D044446E8FB87ull, p, kArmour); }          // VI_GET_PED_VITAL
float mostOf(Ped p) { return vh::invoke<float>(0x9B2B5774602469A3ull, p, kArmour); }           // VI_GET_PED_VITAL_MAX
void set(Ped p, float value) { vh::invoke<void>(0xC3357AF4A6E5DEC9ull, p, value, kArmour); }   // VI_SET_PED_VITAL
void profile(Ped p) { vh::invoke<void>(0x3A50383585BB93AAull, p, textcore::nameHash("standard_player_armour")); }  // which armour a body can have
void fillUp(Ped p, float most) { profile(p), set(p, most); }
bool dead(Ped p) { return vh::invoke<BOOL>(0x18AFB44582A4E077ull, p) != FALSE; }               // IS_ENTITY_DEAD
bool loadingScreen() { return vh::invoke<BOOL>(0x6F9A64F38E2B40A7ull) != FALSE; }              // GET_IS_LOADING_SCREEN_ACTIVE

enum class Phase {
    none,
    profile,   // set, perhaps that is enough
    files,     // of the vest are on their way
    onBody,    // it is on, the game may need a moment
    turn,      // the wardrobe: another booking is under way, or the game saves or loads
    added,     // booked, not in the list yet
    wardrobe,  // marked as worn there
    filled     // read back until the game shows it
};
struct State {
    Clock clock = nullptr;
    Phase phase = Phase::none;
    bool quiet = false, added = false;
    Ped you{};
    uint32_t vest = 0;
    uint64_t since = 0, next = 0, last = 0, waited = 0;  // the time while clothes go on does not count
    dresser::game::Load load;
    // the wish that it never runs out
    Ped keepYou{};
    uint64_t keepNext = 0, tryNext = 0;
    int tries = 0;
} g;
bool g_wardrobeOff = false;  // the game's code faulted there: not again in this session

uint64_t now() { return g.clock ? g.clock() : GetTickCount64(); }
void log(const std::string& text) { host::logLine("VINCO: armour: " + text); }
std::string text(Ped p) {
    char b[48];
    snprintf(b, sizeof b, "%.0f / %.0f", static_cast<double>(valueOf(p)), static_cast<double>(mostOf(p)));
    return b;
}
bool good(float most) { return std::isfinite(most) && most > 0; }
bool isFull(Ped p) {
    const float most = mostOf(p), value = valueOf(p);
    return good(most) && std::isfinite(value) && value >= most - .5f;
}

void end(const std::string& sentence) {
    if (!sentence.empty()) {
        if (g.quiet) host::logForNotify(sentence);
        else host::notify(sentence);
    }
    g.phase = Phase::none;
}
void enter(Phase phase, uint64_t t) { g.phase = phase, g.since = t; }
bool storyPerson() { return host::bodyWho() == 0 || host::bodyWho() == 1; }

// ---- Through the wardrobe ---------------------------------------------------------------------------------------------
constexpr uint32_t kBagMs = 500;  // looking through the whole inventory is not for every step
const Bag::Thing* vestOf(const Bag& bag, uint32_t vest) {  // one that is yours: the other character has a wardrobe, too
    const Bag::Thing* const you = bag.yours(host::bodyWho());
    if (!you) return nullptr;
    for (const Bag::Thing* thing : bag.find(vest)) {
        const Bag::Thing* at = thing;
        for (int deep = 0; at && deep < 8; ++deep, at = bag.ownerOf(*at))
            if (at == you) return thing;
    }
    return nullptr;
}
std::string headless(const std::string& why) {
    constexpr char kHead[] = "Wardrobe: ";
    return why.rfind(kHead, 0) == 0 ? why.substr(sizeof kHead - 1) : why;
}
void notAdded(const std::string& why) { end("Armour: the vest could not be added - " + headless(why)); }
bool waits(uint64_t t) {  // for its turn: false when that took too long
    if (g.phase != Phase::turn) enter(Phase::turn, t);
    return t - g.since < kTurnMs;
}
void wardrobeFaulted() {  // that is never only for the log: whoever saves now may keep what went wrong
    g_wardrobeOff = true, g.quiet = false;
    end(ledger::stopped("Armour"));
}
void wearIt(const Bag::Thing& vest, uint64_t t) {  // a booking like the others: the saves are copied first, and all others wait for it
    const int inventory = bag::inventoryId();  // the number natives know it by, not the one out of memory
    if (const std::string why = ledger::copySaves(nullptr, L"wardrobe"); !why.empty()) return end("Armour: " + why);
    vinco::lastCall = VINCO_CALL_DONE;
    const int taken = bag::wear(inventory, vest.guid, true, ledger::kReasonDefault);
    const bool fault = vinco::lastCall == VINCO_CALL_FAULT;
    ledger::booked(ledger::Kind::wardrobe);
    if (fault) {
        char code[16];
        snprintf(code, sizeof code, "0x%08X", vinco::lastFault);
        log(std::string("FAULT ") + code + " when the vest in the wardrobe was marked as worn - the wardrobe is not used again in this session");
        return wardrobeFaulted();
    }
    // 0: nothing was booked. That is also the answer for a vest that is marked already, for example when a load has taken the armour away.
    const bool already = !taken && Bag::marked(vest);
    log(already ? "the vest in the wardrobe was marked as worn already" : "the vest in the wardrobe is marked as worn, the game says " + std::to_string(taken));
    if (!taken && !already) return end("Armour: the vest is not reachable in your wardrobe - put it on at a wardrobe, then fill again");
    enter(Phase::wardrobe, t);
}
void throughWardrobe(uint64_t t) {
    g.next = now() + kBagMs;
    if (!storyPerson()) return end("Armour: the game gives this body none (a vest was tried). As Jason or Lucia the wardrobe is tried too");
    if (g_wardrobeOff) return end("Armour: switched off for this session after a fault (see the VINCOHook log)");
    if (std::string why; !ledger::mayBook(ledger::Kind::wardrobe, &why)) {  // for a vest that lies there as for one that is booked
        if (!waits(t)) end("Armour: " + headless(why));
        return;
    }
    const ledger::Access access = ledger::open("Armour");
    if (!access.ok) return end(access.text);
    const Bag bag = Bag::read(access.inv);
    if (!bag.ok()) return log("the inventory could not be read: " + bag.why()), notAdded("the inventory cannot be read right now");
    if (const Bag::Thing* const vest = vestOf(bag, g.vest)) return wearIt(*vest, t);
    if (g.added) {  // looked for until its time is over
        if (t - g.since >= kAddMs) end("Armour: the game did not add the vest to your wardrobe - see the VINCOHook log");
        return;
    }
    const Answer in = ledger::wardrobeIn(g.vest);
    if (in.outcome == Outcome::busy && waits(t)) return;
    if (in.outcome == Outcome::fault) return wardrobeFaulted();
    if (!in.ok()) return notAdded(in.text.empty() ? "the game did not take it" : in.text);
    g.added = true;
    enter(Phase::added, t);
}

// ---- The steps --------------------------------------------------------------------------------------------------------
void begin(Ped you, bool quiet) {
    const uint64_t t = now();
    const Clock clock = g.clock;
    State fresh;
    fresh.clock = clock, fresh.keepYou = g.keepYou, fresh.keepNext = g.keepNext, fresh.tryNext = g.tryNext, fresh.tries = g.tries;
    g = fresh;
    g.quiet = quiet, g.you = you, g.last = t, g.next = t;
    log("now " + text(you));
    profile(you);
    enter(Phase::profile, t);
}
void vestGoesOn(uint64_t t) {
    const std::optional<dresser::game::Body> body = dresser::game::bodyOf(g.you);
    if (!body) {  // another build, or the body cannot be read: the wardrobe may still work, the kind is the character's
        if (!storyPerson()) return end("Armour: the game gives this body none (a vest was tried). As Jason or Lucia the wardrobe is tried too");
        g.vest = kVest[host::bodyWho()];
        log("the body cannot be read, so the vest does not go on it directly");
        return throughWardrobe(t);
    }
    g.vest = kVest[body->kind];
    g.load.begin(g.vest, 0, {0, 0}, t);
    enter(Phase::files, t);
}
void stepFiles(uint64_t t) {
    using Step = dresser::game::Load::Step;
    const Step step = g.load.step(g.you, t);
    if (step == Step::waiting) return;
    if (step == Step::on) return log("the vest is on the body"), enter(Phase::onBody, t);
    log(step == Step::late ? "the files of the vest did not load" : step == Step::refused ? "the game did not take the vest" : "the game has no vest for this body");
    throughWardrobe(t);
}
void stepFilled(uint64_t t) {
    if (!isFull(g.you) && t - g.since < kReadBackMs) return;
    end(isFull(g.you) ? "Armour on: " + text(g.you) : "Armour: the game keeps it at " + text(g.you));
}
void step(uint64_t t) {
    if (g.phase == Phase::filled) return stepFilled(t);
    if (const float most = mostOf(g.you); good(most)) {  // it has a maximum now, whatever did it
        log(std::string(g.phase == Phase::profile ? "from the profile" : g.phase == Phase::onBody ? "from the vest on the body" : g.phase == Phase::wardrobe ? "from the wardrobe vest" : "meanwhile") + ": " + text(g.you));
        fillUp(g.you, most);
        return enter(Phase::filled, t), stepFilled(t);
    }
    const uint64_t took = t - g.since;
    switch (g.phase) {
    case Phase::profile:
        if (took >= kProfileMs) vestGoesOn(t);
        break;
    case Phase::files: stepFiles(t); break;
    case Phase::onBody:
        if (took >= kBodyMs) log("4 s after the vest on the body: " + text(g.you)), throughWardrobe(t);
        break;
    case Phase::turn:
    case Phase::added: throughWardrobe(t); break;
    case Phase::wardrobe:
        if (took >= kWardrobeMs) log("8 s after the wardrobe vest: " + text(g.you)), end("Armour: still none after the vest. It is in your wardrobe: put it on there, then fill again");
        break;
    case Phase::filled:
    case Phase::none: break;
    }
}

}  // namespace

bool busy() { return g.phase != Phase::none; }

Answer fill(bool quiet) {
    const Ped you = host::me();
    if (!you.valid() || dead(you)) return {Outcome::refused, 0, "Armour: no player character right now"};
    if (busy() && g.you == you) return g.quiet = g.quiet && quiet, Answer{Outcome::busy, 0, "Armour: the vest is on its way - a moment"};
    const float most = mostOf(you);
    if (!good(most)) {
        begin(you, quiet);
        return {Outcome::waiting, 0, "Armour: no vest on - putting one on..."};
    }
    const float before = valueOf(you);
    fillUp(you, most);
    if (isFull(you)) return {std::isfinite(before) && before >= most - .5f ? Outcome::nothing : Outcome::done, static_cast<int64_t>(most), "Armour filled: " + text(you)};
    begin(you, quiet);  // the game shows it a moment later: the first look of the tick tells
    return {Outcome::waiting, 0, {}};
}
void keepFull() {
    const uint64_t t = now();
    if (t < g.keepNext) return;
    g.keepNext = t + kKeepMs;
    const Ped you = host::me();
    if (loadingScreen() || you != g.keepYou) g.keepYou = you, g.tries = 0, g.tryNext = 0;  // a load took the vest off again
    if (!you.valid() || dead(you) || loadingScreen()) return;
    const float most = mostOf(you);
    if (good(most)) {
        if (!isFull(you)) fillUp(you, most);
        return;
    }
    if (busy() || dresser::busy() || !host::playing() || g.tries >= kTries || t < g.tryNext) return;
    ++g.tries, g.tryNext = t + kTryAgainMs;
    const Answer answer = fill(g.tries > 1);
    if (g.tries == 1) host::tell(answer);
    else host::logForNotify(answer.text);
}
Reading reading() { return {valueOf(host::me()), mostOf(host::me())}; }
bool full() { return host::me().valid() && isFull(host::me()); }
void forget() { g.tries = 0, g.tryNext = g.keepNext = 0; }

void tick() {
    if (!busy()) return;
    const uint64_t t = now();
    if (dresser::busy()) g.waited += t - g.last;  // clothes go on and off: this job stands still
    g.last = t;
    if (dresser::busy() || t < g.next) return;
    g.next = t + kLookMs;
    if (host::me() != g.you || dead(g.you)) return log("stopped, you are somebody else now, or dead"), end({});
    step(t - g.waited);
}

void startAnew(Clock clock) { g = State{}, g.clock = clock, g_wardrobeOff = false; }

}  // namespace vinco::armour
