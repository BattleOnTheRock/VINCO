#include "weather_care.h"
#include <cstdio>
#include <cstring>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../compat.h"
#include "../fault_guard.h"
#include "../game/image.h"
#include "../host.h"
#include "../text_core.h"

namespace vinco::weather {
namespace {

using textcore::nameHash;

// ---- The game's functions used here, each once ------------------------------------------------------------------------
// The care needs all of these. (tools/used_natives.py finds a number only inside its call, so they stand there a second time.)
constexpr uint64_t kNeeded[] = {0x01F6A4A5A6E8B0E5ull, 0xECE1B51627A201A3ull, 0x9001C33C7F5C670Eull, 0x247EEB5028B53208ull, 0xA1AFF1EBFAAD1345ull, 0xED1BC94D87027417ull, 0x09D5557CAEFDE2C9ull};

void setAndStay(uint32_t hash) { vh::invoke<void>(0x01F6A4A5A6E8B0E5ull, hash, TRUE, TRUE, FALSE, 0.f, 2, FALSE); }       // SET_WEATHER_TYPE: now, stay, 2 = clouds at once
void setAndGoOn(uint32_t hash) { vh::invoke<void>(0x01F6A4A5A6E8B0E5ull, hash, TRUE, FALSE, FALSE, 0.f, FALSE, FALSE); }  // the cycle goes on from there
void clearPersist() { vh::invoke<void>(0xECE1B51627A201A3ull); }                               // CLEAR_WEATHER_TYPE_PERSIST
uint32_t nextWeather() { return vh::invoke<uint32_t>(0x09D5557CAEFDE2C9ull); }                  // GET_NEXT_WEATHER_TYPE_HASH_NAME
uint32_t weatherNow() { return vh::invoke<uint32_t>(0x4358CD16B414BD51ull); }          // GET_PREV_WEATHER_TYPE_HASH_NAME
int lookOn() { return vh::invoke<int>(0x6C1D4C2C58FAC6BDull); }                        // GET_TIMECYCLE_MODIFIER_INDEX
bool loadingScreen() { return vh::invoke<bool>(0x6F9A64F38E2B40A7ull); }               // GET_IS_LOADING_SCREEN_ACTIVE
bool screenDark() { return vh::invoke<bool>(0x20D007B80AB8D37Full); }                  // IS_SCREEN_FADED_OUT
bool switching() { return vh::invoke<bool>(0xAD6886E212DF34E0ull); }                   // IS_PLAYER_SWITCH_IN_PROGRESS
bool faulted() { return vinco::lastCall == VINCO_CALL_FAULT; }

// ---- Where the game keeps its weather: the instructions that name the place (game/image, kLinks) ----------------------
enum Place : uint32_t {
    kFrozen = 0x2370F62, kForced = 0x2370F9B, kSeason = 0x2370FA8, kSeasons = 0x2370FAE, kSeasonPart = 0x2370FB5, kHoldUntil = 0x2371055,
    kOverridden = 0x2371079, kScripted = 0x2370976, kTimed = 0x2370ECF, kStayAfter = 0x2370EEC, kReleasing = 0x2370E28, kDayShift = 0x23710A9,
    kDayPart = 0x23710C3, kSeasonCount = 0x2370891, kFactSlots = 0x00FCE84, kFacts = 0x00FCE93, kInActivity = 0x3E95DE0, kInMission = 0x3EB0740,
    kMissionPresets = 0x17F9695
};
constexpr Place kPlaces[] = {kFrozen, kForced, kSeason, kSeasons, kSeasonPart, kHoldUntil, kOverridden, kScripted, kTimed, kStayAfter, kReleasing, kDayShift,
                             kDayPart, kSeasonCount, kFactSlots, kFacts, kInActivity, kInMission, kMissionPresets};
constexpr uint32_t kTypeCount = 0xAB45E80, kTypes = 0xAB45EB8;  // the list of kinds; only read for a name

template <class T>
bool get(Place at, T& out) {
    const uint64_t from = image::reach(at);
    return from && image::read(from, out);
}
template <class T>
bool put(Place at, T value) {  // one aligned value; a page that cannot be written is a fault, and that is caught
    const uint64_t to = image::reach(at);
    return to && image::guarded([&] { *reinterpret_cast<volatile T*>(to) = value; });
}
const char* nameOf(Place at) {
    for (std::size_t i = 0; i < image::kLinkCount; ++i)
        if (image::kLinks[i].id == static_cast<uint32_t>(at)) return image::kLinks[i].name;
    return "?";
}
std::string whyNot() {  // "" when every place is where it should be
    if (!image::known()) return vinco::hook && vhcompat::find(vinco::hook->gameBuild) ? "the game's code was not found in memory; a restart of the game may help" : "only for game build 1794606036";
    for (const Place at : kPlaces)
        if (!image::reach(at)) return std::string("the weather code is not where 1.0.2.1 has it: ") + nameOf(at);
    for (const uint64_t id : kNeeded)
        if (!host::nativeExists(id)) return "this version of the game lacks a function the weather needs";
    return {};
}

bool readState(State& out) {  // without the clock
    State s;
    uint8_t frozen = 0, stay = 0, releasing = 0;
    uint32_t season = 0, part = 0;
    uint16_t seasons = 0;
    if (!get(kForced, s.forced) || !get(kOverridden, s.overridden) || !get(kFrozen, frozen) || !get(kScripted, s.scripted) || !get(kTimed, s.timed) ||
        !get(kStayAfter, stay) || !get(kReleasing, releasing) || !get(kHoldUntil, s.holdUntil) || !get(kSeason, season) || !get(kSeasonPart, part) ||
        !get(kSeasonCount, seasons) || seasons != 4 || season > 3 || part > 1)
        return false;
    s.frozen = frozen != 0, s.stayAfter = stay != 0, s.releasing = releasing != 0;
    s.season = static_cast<int>(season), s.part = static_cast<int>(part);
    out = s;
    return true;
}
int64_t gameClock() {
    int32_t shift = 0;
    float part = 0.f;
    const int epoch = vh::invoke<int>(0xED1BC94D87027417ull);
    return vinco::lastCall == VINCO_CALL_DONE && get(kDayShift, shift) && get(kDayPart, part) ? clockOf(epoch, shift, part) : -1;
}
// The hashes a season is asked for with. False: the list is not as it should be.
bool seasonHashes(int rank, uint32_t& season, uint32_t& part) {
    struct { uint32_t hash, pad; uint64_t parts; uint16_t count; uint8_t rest[6]; } entry{};
    static_assert(sizeof entry == 0x18);
    const uint32_t s = static_cast<uint32_t>(rank / 2), p = static_cast<uint32_t>(rank % 2);
    uint64_t list = 0;
    uint16_t count = 0;
    if (!get(kSeasons, list) || !get(kSeasonCount, count) || s >= count || !image::plausible(list) || !image::read(list + s * sizeof entry, entry)) return false;
    if (!entry.hash || p >= entry.count || !image::plausible(entry.parts) || !image::read(entry.parts + p * 0x28ull, part) || !part) return false;
    season = entry.hash;
    return true;
}
// How far the story is, from the game's list of what is true. -1: the list cannot be read, so nobody may act on it.
int storyRank() {
    struct Fact { uint32_t hash, more[2]; };
    static_assert(sizeof(Fact) == 12);
    static constexpr struct { uint32_t hash; int rank; } kSteps[] = {{0x98175B29, 6}, {0x47B03A5C, 4}, {0x35C1167E, 3}, {0x63F7F2EB, 2}, {0x01612DBB, 1}};
    constexpr uint32_t kBlock = 512, kMost = 1u << 18;  // the whole list is looked through: 3 MB at most, well below 2 ms
    uint64_t list = 0;
    uint32_t slots = 0;
    if (!get(kFacts, list) || !get(kFactSlots, slots) || !image::plausible(list) || !slots || slots > kMost || (slots & (slots - 1))) return -1;
    Fact block[kBlock];
    int rank = 0;
    for (uint32_t at = 0; at < slots && rank != kSteps[0].rank; at += kBlock) {
        const uint32_t n = slots - at < kBlock ? slots - at : kBlock;
        if (!image::copyOut(list + at * sizeof(Fact), block, n * sizeof(Fact))) return -1;
        for (uint32_t i = 0; i < n; ++i)
            for (const auto& step : kSteps)
                if (block[i].hash == step.hash && step.rank > rank) rank = step.rank;
    }
    return rank;
}
bool missionHasTheWeather() {  // a mission with its own light and weather; what cannot be read counts as one
    uint64_t list = 0;
    uint32_t preset = 0;
    if (!get(kMissionPresets, list)) return true;
    if (!list) return false;
    return !image::plausible(list) || !image::read(list + 4, preset) || (preset >= 1 && preset <= 999);
}
uint32_t kindHash(int32_t number) {  // the hash of a kind of the game's own list, 0 none
    uint32_t count = 0, hash = 0;
    uint64_t list = 0;
    if (number < 0 || !image::read(image::place(kTypeCount), count) || !image::read(image::place(kTypes), list) || count > 512 || !image::plausible(list)) return 0;
    return static_cast<uint32_t>(number) < count && image::read(list + static_cast<uint32_t>(number) * 0x38ull, hash) ? hash : 0;
}
std::string shownName(uint32_t hash) {
    if (std::string name = wordsOf(hash); !name.empty()) return name;
    char b[16];
    snprintf(b, sizeof b, "0x%08X", hash);
    return b;
}
std::string shownHold(const State& s) {  // the weather that is held
    uint32_t hash = kindHash(s.forced >= 0 ? s.forced : s.overridden);
    if (!hash) hash = weatherNow();
    return shownName(hash);
}

// ---- What we keep -----------------------------------------------------------------------------------------------------
enum class Bytes { asTheGame, ours, theLayers, notPossible };
struct Kept {
    // setting
    uint32_t asked = 0;            // the kind we asked for
    uint32_t made = 0;             // proven: what the game makes of it. 0 not known. keep() lets only these two be
    uint32_t named = 0;            // what the game said in the first moment. The care takes that for ours, proven or not
    uint32_t before = 0;           // what it said just before
    uint64_t setAt = 0, nextTry = 0;
    int tries = 0;                 // sets of this kind in a row that were not named
    bool owned = false;
    bool settled = true;           // the first moment is over
    bool late = false;             // the game still named the old one after the set: it answers late, or makes the old one of it
    bool refused = false, setBroken = false;
    // lent to something else
    bool lent = false, lending = false;  // the weather held is one of those; it is being set right now
    bool wanted = false, yields = false;  // somebody asks for one; the player decided otherwise meanwhile
    uint32_t lentOver = 0;                // what was there before
    int rainKind = 0;
    RainLook look;
    int onKind = 0, onNumber = -1;  // the last look that was seen to be on, and its number
    // the care
    Care care;
    bool active = false;
    uint64_t next = 0, nextStory = 0;
    int story = -1;
    int unreadable = 0;        // rounds in a row; three: rest until the next load
    bool wasLoading = false, broken = false;
    int seasons = 0, freed = 0, holds = 0;
    Bytes bytes = Bytes::asTheGame;
    int patchTries = 0;
} g;
image::Patch g_patch;  // takes the bytes back when the DLL goes

void say(const std::string& text) { host::notify("Weather fix: " + text); }

// ---- The three bytes: SET_WEATHER_TYPE keeps a timed weather for good, whatever the script asked ----------------------
constexpr uint32_t kHandler = 0x3E95141, kUpdate = 0x2370F50;
bool surroundingsFit() {  // the script's flag is kept in bl; right before the three bytes; right behind them, the call that gets the flag
    return image::atNow(0x3E950FF) && image::atNow(0x3E95131) && image::atNow(kHandler + 3);
}
void bytesBack() {
    if (g.bytes == Bytes::ours) host::logLine(g_patch.takeBack() ? "VINCO: weather care: timed weather: the game's own bytes are back" : "VINCO: weather care: timed weather: somebody changed the bytes since - left as they are");
    g.bytes = Bytes::asTheGame, g.patchTries = 0;
}
void bytesAs(bool wanted) {
    if (!wanted) return bytesBack();
    if (g.bytes != Bytes::asTheGame) return;
    const char* said = nullptr;
    if (!surroundingsFit()) {
        g.bytes = Bytes::notPossible, said = "the code round it is not as expected - left alone";
    } else {
        switch (g_patch.put(kHandler, 0, image::code("41 B0 01"), image::code("41 88 D8"))) {
        case image::PatchResult::done: g.bytes = Bytes::ours, said = "ends as the script asked now (three bytes)"; break;
        case image::PatchResult::already: g.bytes = Bytes::theLayers, said = "the layer has made the same change - nothing to do"; break;
        case image::PatchResult::changed:
            if (++g.patchTries < 3) return;  // again in a second
            [[fallthrough]];
        default: g.bytes = Bytes::notPossible, said = "the bytes cannot be changed - left alone"; break;
        }
    }
    host::logLine(std::string("VINCO: weather care: timed weather: ") + said);
}
bool layerHooks() {  // the layer's detour at the start of the game's weather update
    uint8_t first = 0;
    const uint64_t at = image::place(kUpdate);
    return at && image::read(at, first) && first == 0xE9;
}

// ---- Carrying out -----------------------------------------------------------------------------------------------------
constexpr const char* kOffNow = "switched off for this session, the game did not take it (see the log)";
void breakOff(const char* what) {  // a fault inside the game: not again in this session
    char line[160];
    snprintf(line, sizeof line, "VINCO: weather care: %s ended with 0x%08X - off for this session", what, vinco::lastFault);
    g.broken = true;
    bytesBack();
    host::logLine(line);
    say(kOffNow);
}
struct Named {
    bool said = false;  // false: the question was not answered, which proves nothing
    uint32_t hash = 0;  // 0 none
};
Named heldNow() {  // the weather the game says it is made to have
    Out<uint32_t> first, second;
    vh::invoke<void>(0x0A2C87B322A9F541ull, first.cell(), second.cell());  // _GET_FORCED_WEATHER
    if (vinco::lastCall != VINCO_CALL_DONE) return {};
    return {true, !codeOf(first.value()) && codeOf(second.value()) ? second.value() : first.value()};
}
void notOurs() { g.owned = g.late = g.lent = false, g.settled = true, g.asked = g.made = g.named = g.before = 0, g.tries = 0; }
// Each tick after a set: the game may name the new weather some frames late. Until it names the one we asked for, or a second has
// passed, its last word counts: better a script's weather taken for the player's than the player's for a script's.
void listen(uint64_t now) {
    if (!g.owned || g.settled) return;
    const Named is = heldNow();
    if (faulted()) return void(g.settled = true);
    if (is.hash) g.named = is.hash;
    g.settled = (is.hash && is.hash == g.asked) || now - g.setAt >= (is.said ? 1000u : 5000u);
}
bool takenAway(const State& s) {  // the game holds the player's weather no longer. Only what it says itself proves that
    const Named is = heldNow();
    if (is.hash && (is.hash == g.asked || is.hash == g.made || is.hash == g.named)) return false;
    if (s.forced < 0) return is.said || !s.stuck();
    if (is.hash && !g.named) return g.named = is.hash, false;  // its first word since the set
    return is.hash != 0;
}
std::string told(const State& s) {
    char b[160];
    snprintf(b, sizeof b, "forced %d, overridden %d, frozen %d, timed %d%s", s.forced, s.overridden, s.frozen ? 1 : 0, s.timed, s.stayAfter ? " (stays)" : "");
    return b;
}
bool changeSeason(const State& before, int rank) {
    uint32_t season = 0, part = 0;
    char line[200];
    if (!seasonHashes(rank, season, part)) {
        host::logLine("VINCO: weather care: the game's list of seasons cannot be read");
        return true;
    }
    vh::invoke<void>(0xA1AFF1EBFAAD1345ull, season, part);
    if (faulted()) return breakOff("changing the season"), false;
    State after = before;
    readState(after);
    snprintf(line, sizeof line, "VINCO: weather care: season %s -> %s asked (0x%08X, 0x%08X; story %d), the game has %s", kRankNames[before.rank()], kRankNames[rank], season, part,
             g.story, kRankNames[after.rank()]);
    host::logLine(line);
    return true;
}
bool letGo(const State& before, Why why) {
    static constexpr const char* const kWhy[] = {"after a mission", "after loading", "left behind"};
    const std::string name = shownHold(before);
    State s = before;
    const auto failed = [] { return faulted() ? (breakOff("letting a weather go"), true) : false; };
    if (s.frozen && (vh::invoke<void>(0x247EEB5028B53208ull, FALSE), failed())) return false;
    if (s.overridden >= 0 && (vh::invoke<void>(0x9001C33C7F5C670Eull), failed())) return false;
    if (readState(s) && s.timed >= 0 && s.stayAfter) put<uint8_t>(kStayAfter, 0);  // one came to light: it is to end by itself
    if (s.forced >= 0 && (clearPersist(), failed())) return false;
    if (readState(s) && s.forced >= 0) {
        const uint32_t next = nextWeather();
        if (failed()) return false;
        if (next && (setAndGoOn(next), failed())) return false;
    }
    readState(s);
    host::logLine("VINCO: weather care: letting go of " + name + " (" + kWhy[static_cast<int>(why)] + "): " + told(before) + " -> " + told(s));
    return true;
}
void clearHold(const State& s) {
    if (!put<int32_t>(kHoldUntil, 0)) return vinco::lastFault = EXCEPTION_ACCESS_VIOLATION, breakOff("clearing a hold");
    char line[160];
    snprintf(line, sizeof line, "VINCO: weather care: no change was to come before %d, the clock is at %lld: cleared", s.holdUntil, static_cast<long long>(s.clock));
    host::logLine(line);
    ++g.holds;
}

void oneRound(const Rows& rows, image::PlayState play, uint64_t now) {
    Seen seen;
    if (g.unreadable >= 3) return;
    if (!readState(seen.state)) {
        if (++g.unreadable == 3) host::logLine("VINCO: weather care: the game's weather cannot be read - rests until the next load");
        return;
    }
    g.unreadable = 0;
    seen.state.clock = gameClock();
    if (faulted()) return breakOff("reading the clock");
    if (now >= g.nextStory) g.nextStory = now + 5000, g.story = storyRank();
    // Ours only as long as the game still holds it: after a load or a mission it does not, and nobody pressed "Let the game choose the weather".
    if (g.owned && g.settled && now - g.setAt > 5000 && !seen.state.theirs() && takenAway(seen.state)) notOurs();
    seen.now = now, seen.story = g.story, seen.ours = host::weatherHeld();
    seen.resting = play != image::PlayState::free || missionHasTheWeather() || !host::playing() || screenDark() || switching();
    const Todo todo = g.care.step(seen, rows);

    if (todo.seasonTaken >= 0) ++g.seasons, say(std::string("season set to ") + kRankNames[todo.seasonTaken]);
    if (todo.seasonRefused >= 0) host::logLine(std::string("VINCO: weather care: the game did not take the season ") + kRankNames[todo.seasonRefused]);
    if (todo.tooOften) host::logLine("VINCO: weather care: the season was changed eight times in ten minutes and does not keep - ten minutes of rest");
    if (todo.freed) ++g.freed, say("the weather was stuck, now it changes again");
    if (todo.stays) say("the weather stays: " + shownHold(seen.state));
    if (todo.season >= 0 && !changeSeason(seen.state, todo.season)) return;
    if (todo.clearHold) clearHold(seen.state);
    if (todo.letGo && !g.broken) letGo(seen.state, todo.why);
}

}  // namespace

namespace {
bool stillHeld() {
    int32_t forced = -1;
    if (get(kForced, forced)) return forced >= 0;
    return codeOf(heldNow().hash) != nullptr;
}
}  // namespace
// ---- Setting a weather ------------------------------------------------------------------------------------------------
bool set(uint32_t hash, uint64_t now) {
    if (!hash || g.setBroken) return false;
    if (!g.lending) g.lent = false, g.yields = g.wanted;
    const Named before = heldNow();
    setAndStay(hash);
    if (vinco::lastCall != VINCO_CALL_DONE) {
        if (!g.refused) host::logLine("VINCO: weather: the game did not take " + shownName(hash));
        if (faulted()) g.setBroken = true, ::vhfault::guard(::vhfault::Guard::weather), host::notify("Weather: switched off for this session, the game did not take it (see the log)");
        g.refused = true, g.nextTry = now + 1000;
        return false;
    }
    const Named after = heldNow();
    if (hash != g.asked) g.made = 0, g.tries = 0;
    const bool open = g.late;  // the last set was not named yet, so a new name may still be that one's
    g.asked = hash, g.setAt = now, g.owned = true, g.refused = g.settled = false;
    g.named = after.hash, g.before = after.said ? after.hash : before.hash;
    g.late = after.hash != hash && (!after.said || !before.said || after.hash == before.hash);
    if (after.hash == hash || (after.hash && !g.late && !open)) g.made = after.hash, g.tries = 0;
    else if (g.tries < 100) ++g.tries;
    return true;
}
void keep(uint32_t hash, uint64_t now) {
    if (g.refused && now < g.nextTry) return;
    if (hash != g.asked) return void(set(hash, now));
    const Named is = heldNow();
    if (!is.said) return;
    if (is.hash && (is.hash == hash || is.hash == g.made)) return void((g.made = is.hash, g.late = false, g.tries = 0));
    if (g.late && is.hash == g.before) {  // named late, or this is what the game makes of it: setting it once more tells
        if (now - g.setAt < (g.tries < 2 ? 250u : 1000u)) return;
        if (g.tries >= 2 && is.hash && !g.made) return void((g.made = is.hash, g.late = false, g.tries = 0));
        int32_t forced = -1;
        if (g.tries >= 2 && !is.hash && (get(kForced, forced) ? forced >= 0 : !g.made)) return;  // it holds one and does not name it
    }
    set(hash, now);
}
bool once(uint32_t hash, uint64_t now) {
    if (!set(hash, now)) return false;  // set to stay first: so the clouds come at once, and a refusal is told as ever
    clearPersist();
    setAndGoOn(hash);
    notOurs();
    return true;
}
void letGoOn() {
    if (!g.owned || g.lent) return;
    const uint32_t hash = g.asked;
    State s;
    const bool gone = g.settled && readState(s) && takenAway(s);  // a mission has its own by now
    notOurs();
    if (gone) return;
    clearPersist();
    if (hash) setAndGoOn(hash);
    if (stillHeld()) setAndGoOn(nameHash("sunny"));
}
bool lend(uint32_t hash, uint64_t now, bool playerHolds) {
    g.wanted = true;
    if (playerHolds) g.lent = false;  // the same kind, but now it is the player's
    if (playerHolds || g.yields || (g.owned && !g.lent)) return false;
    if (!g.lent) g.lentOver = weatherNow();
    g.lending = true;
    keep(hash, now);
    g.lending = false;
    return g.lent = g.owned;
}
void lendBack() {
    g.wanted = g.yields = false;
    if (!g.lent) return;
    State s;
    const bool gone = readState(s) && takenAway(s);  // a mission has its own by now
    const uint32_t before = std::exchange(g.lentOver, 0);
    notOurs();
    if (gone) return;
    clearPersist();
    if (before) setAndGoOn(before);
    if (stillHeld()) setAndGoOn(nameHash("sunny"));
}
bool lent() { return g.lent; }
bool owned() { return g.owned; }
uint32_t held() { return g.made ? g.made : g.named; }

const char* const kRainNames[kRainKinds] = {"By the weather", "None", "Drizzle", "Light rain", "Rain", "Heavy rain"};
void rain(int kind, uint64_t now) {
    static constexpr uint32_t kLooks[kRainKinds] = {0, nameHash("w_mod_precip_0"), nameHash("w_mod_precip_100_drizzle"), nameHash("w_mod_precip_40_rain"), nameHash("w_mod_precip_100_rain"),
                                                    nameHash("w_mod_precip_100_heavyrain")};
    kind = kind < 0 ? 0 : kind >= kRainKinds ? kRainKinds - 1 : kind;
    const int on = lookOn();
    const int was = g.rainKind;
    g.rainKind = kind;
    if (!kind) {
        if (was && g.look.takeBack(on)) vh::invoke<void>(0x29CB6E04F1C0B50Dull);  // CLEAR_TIMECYCLE_MODIFIER
        return;
    }
    if (kind == was && g.look.own(on)) return;  // on already
    g.look.asked(on, now, kind == g.onKind && on == g.onNumber);
    vh::invoke<void>(0x0B7E27F3006D85F6ull, kLooks[kind], 1.f);  // SET_TRANSITION_TIMECYCLE_MODIFIER. SET_RAIN alone shows nothing
}
void tickRain(int nightVisionLook, uint64_t now) {
    if (!g.look.waiting()) return;
    const int on = lookOn();
    if (g.look.tick(on, nightVisionLook, now)) vh::invoke<void>(0x29CB6E04F1C0B50Dull);
    else if (g.rainKind && !g.look.learning(now) && g.look.own(on)) g.onKind = g.rainKind, g.onNumber = on;
}

void back(uint64_t now) {
    g.yields = g.wanted;
    rain(0, now);
    vh::invoke<void>(0xD97CF029E6C203FAull, -1.f);  // SET_RAIN
    vh::invoke<void>(0x23FB56602FF3D27Dull, -1.f);  // SET_WIND_SPEED
    clearPersist();
    if (stillHeld())
        if (const uint32_t next = nextWeather()) setAndGoOn(next);
    if (stillHeld()) setAndGoOn(nameHash("sunny"));
    g.refused = false;
    notOurs();
}

// ---- The care ---------------------------------------------------------------------------------------------------------
bool ready() {
    if (!image::known()) return false;
    for (const Place at : kPlaces)
        if (!image::reach(at)) return false;
    return true;
}
Rows changed(Rows rows, uint64_t now) {
    if (rows.on) {
        const std::string why = g.broken ? kOffNow : whyNot();
        if (!why.empty()) {
            rows.on = false;
            host::notify("Fix game weather: not available - " + why);
        }
    }
    const bool active = rows.on && host::labsOn();
    if (active && !g.active) {
        host::logLine(std::string("VINCO: weather care: on") + (layerHooks() ? "; the layer hooks the weather update as well" : ""));
        g.care.begin(now), g.unreadable = 0, g.nextStory = 0;
    }
    if (!active && g.active) host::logLine("VINCO: weather care: off");
    g.active = active;
    bytesAs(active && rows.timed);
    return rows;
}
Rows tick(Rows rows, uint64_t now) {
    listen(now);
    if (now < g.next) return rows;
    g.next = now + 1000;
    const image::PlayState play = image::playState();
    const bool loading = loadingScreen();
    g.care.note(play == image::PlayState::mission || play == image::PlayState::activity, loading, now);
    if (g.wasLoading && !loading) g.unreadable = 0, g.nextStory = 0;
    g.wasLoading = loading;
    if (rows.on || g.active) rows = changed(rows, now);  // the switches may have been changed without a word: settings put back, Labs
    if (g.active && !loading) oneRound(rows, play, now);
    if (g.broken) rows.on = false, g.active = false;
    return rows;
}

namespace {
// The first part of the status: the season and the story's. False: `t` says why nothing is known, and that is all there is to say.
bool seasonPart(uint64_t now, State& s, std::string& t) {
    if (g.broken) return t = std::string("not available: ") + kOffNow, false;
    if (const std::string why = whyNot(); !why.empty()) return t = "not available: " + why, false;
    if (!readState(s)) return t = "the game's weather cannot be read now", false;
    if (now >= g.nextStory) g.nextStory = now + 5000, g.story = storyRank();
    t = std::string("season ") + kRankNames[s.rank()] + ", story " + (g.story < 0 ? "?" : kRankNames[g.story]);
    return true;
}
}  // namespace
std::string seasonText(uint64_t now) {
    State s;
    std::string t;
    seasonPart(now, s, t);
    return t;
}
std::string status(const Rows& rows, uint64_t now) {
    State s;
    std::string t;
    if (!seasonPart(now, s, t)) return t;
    const char* const dot = kStatusDot;  // the languages know each part by itself (menu/lang.h takes such a list apart, however long)
    const image::PlayState play = image::playState();
    if (rows.on && !host::labsOn()) (t += dot) += "paused: Labs is switched off";
    else if (play == image::PlayState::mission || play == image::PlayState::activity || missionHasTheWeather()) (t += dot) += "paused: the mission or activity decides the weather";
    else if (s.theirs()) (t += dot) += "a script of the game holds the weather";
    else if (host::weatherHeld()) (t += dot) += "paused: the weather you chose stays";
    if (rows.on || g.seasons || g.freed || g.holds) {
        char b[96];
        snprintf(b, sizeof b, "put right so far: seasons %d, stuck weathers %d, blocked changes %d", g.seasons, g.freed, g.holds);
        (t += dot) += b;
    }
    if (g.bytes == Bytes::theLayers) (t += dot) += "the layer's own weather fix is on as well (VODKA: Dynamic weather fix); switch one of them off if the weather jumps";
    else if (layerHooks()) (t += dot) += "the layer hooks the weather update as well (VODKA: Dynamic weather fix or Rain Fix)";
    return t;
}

int missionNow() {
    const image::PlayState play = image::playState();
    return play == image::PlayState::unknown ? -1 : play == image::PlayState::free ? 0 : 1;
}
int activityNow() {
    const image::PlayState play = image::playState();
    return play == image::PlayState::unknown ? -1 : play == image::PlayState::activity ? 1 : 0;
}
int seasonNow() {
    State s;
    return ready() && readState(s) ? s.rank() : -1;
}
int stuckNow() {
    State s;
    return ready() && readState(s) ? s.stuck() : -1;
}

void stop() { bytesBack(); }
void startAnew() {
    stop();
    g = Kept{};
}

}  // namespace vinco::weather
