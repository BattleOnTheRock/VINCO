// The weather against a made-up game: its state as memory at the addresses the code reads them from, natives that change it as the game
// does, and a clock that is set by hand. With VINCO_GAME_EXE the place of the three bytes is looked up in the user's own file; only read.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../menu/features/weather_care.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../menu/lang.h"
#include "../menu/text_core.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"

namespace weather = vinco::weather;
namespace image = vinco::image;
using weather::Why;

namespace {

VincoHook g_table;
constexpr uint32_t kImageSize = 0xB06D000;

// The game's places, written down a second time on purpose.
constexpr uint32_t kForced = 0xAB461CC, kFrozen = 0xAB461D0, kTimed = 0xAB461B0, kStayAfter = 0xAB461C5, kReleasing = 0xAB461C6, kHoldUntil = 0xAB461C8, kScripted = 0xAB461E8,
                   kOverridden = 0xAB46418, kDayShift = 0xAB46140, kDayPart = 0xAB46144, kSeasons = 0xAB46538, kSeasonCount = 0xAB46540, kSeason = 0xAB46548, kSeasonPart = 0xAB4654C,
                   kTypes = 0xAB45EB8, kTypeCount = 0xAB45E80, kFacts = 0x9DF7A30, kFactSlots = 0x9DF7A28, kMission = 0x98F84A8, kActivity = 0x9E40E38, kPresets = 0x856E340;
constexpr uint32_t kPatch = 0x3E95141, kUpdate = 0x2370F50;
constexpr uint32_t kRound[] = {0x3E950FF, 0x3E95131, kPatch + 3};  // the rows that prove the place of the three bytes

constexpr uint32_t kSunny = 0x614A1F91, kFog = 0xD61BDE01, kThunder = 0xB677829F, kRain = 0x54A69840, kHurricane = 0x320D0951;
constexpr uint32_t kKinds[] = {kSunny, kFog, kThunder, kRain, kHurricane};

struct Call {
    uint64_t id;
    std::vector<uint64_t> cells;
};
struct World {
    std::map<uint64_t, int> faults;   // these natives fault
    std::map<uint64_t, bool> missing;
    std::vector<Call> calls;
    std::string notes, log;
    bool labs = true, playing = true, hold = false;
    bool loading = false, dark = false, switching = false;
    int epoch = 1000000;
    uint32_t next = kSunny;
    bool stubborn = false;       // whoever holds the weather does not let go
    bool overrideHidesTimed = false;
    bool seasonSticks = true;
    int look = -1, comingLook = -1;
    bool mapsFog = false;
    int lateHeld = 0;            // the game names the old weather for so many questions
    uint32_t oldHeld = 0;
} w;

uint8_t* g_at = nullptr;
template <class T>
void put(uint32_t rva, T value) { std::memcpy(g_at + rva, &value, sizeof value); }
template <class T>
T get(uint32_t rva) {
    T value;
    std::memcpy(&value, g_at + rva, sizeof value);
    return value;
}
int kindNumber(uint32_t hash) {
    const auto it = std::find(std::begin(kKinds), std::end(kKinds), hash);
    return it == std::end(kKinds) ? -1 : static_cast<int>(it - std::begin(kKinds));
}

struct SeasonEntry { uint32_t hash, pad; uint64_t parts; uint16_t count; uint8_t rest[6]; } g_seasons[4];
struct SeasonPart { uint32_t hash; uint8_t rest[0x24]; } g_parts[4][2];
uint8_t g_kinds[std::size(kKinds)][0x38];
struct Fact { uint32_t hash, a, b; } g_facts[2048];
uint32_t g_preset[2] = {};

void commit(uint32_t rva, std::size_t bytes, DWORD access = PAGE_READWRITE) { VirtualAlloc(g_at + rva, bytes, MEM_COMMIT, access); }
void bytes(uint32_t rva, const char* hex) {
    const image::Code c = image::code(hex);
    std::memcpy(g_at + rva, c.byte, c.size);
}
void fresh() {  // free roam in early winter, nothing forced, the story at its beginning
    weather::startAnew();
    w = World{};
    for (std::size_t i = 0; i < image::kLinkCount; ++i) {
        const auto& s = image::kLinks[i].build[0];
        put<int32_t>(s.rva + s.distanceAt, static_cast<int32_t>(static_cast<int64_t>(s.target) - s.rva - s.length));
    }
    put<int32_t>(kForced, -1), put<int32_t>(kTimed, -1), put<int32_t>(kScripted, -1), put<int32_t>(kOverridden, -1), put<int32_t>(kHoldUntil, 0);
    put<uint8_t>(kFrozen, 0), put<uint8_t>(kStayAfter, 0), put<uint8_t>(kReleasing, 0), put<uint8_t>(kMission, 0), put<uint8_t>(kActivity, 0);
    put<int32_t>(kDayShift, 0), put<float>(kDayPart, 0.f), put<uint32_t>(kSeason, 0), put<uint32_t>(kSeasonPart, 0), put<uint16_t>(kSeasonCount, 4);
    put<uint64_t>(kPresets, reinterpret_cast<uint64_t>(g_preset)), g_preset[1] = 0;
    for (uint32_t s = 0; s < 4; ++s) {
        g_seasons[s] = {0x5EA50000 + s, 0, reinterpret_cast<uint64_t>(g_parts[s]), 2, {}};
        for (uint32_t p = 0; p < 2; ++p) g_parts[s][p].hash = 0x9A270000 + p;
    }
    put<uint64_t>(kSeasons, reinterpret_cast<uint64_t>(g_seasons));
    for (std::size_t i = 0; i < std::size(kKinds); ++i) std::memcpy(g_kinds[i], &kKinds[i], 4);
    put<uint64_t>(kTypes, reinterpret_cast<uint64_t>(g_kinds)), put<uint32_t>(kTypeCount, static_cast<uint32_t>(std::size(kKinds)));
    std::memset(g_facts, 0, sizeof g_facts);
    put<uint64_t>(kFacts, reinterpret_cast<uint64_t>(g_facts)), put<uint32_t>(kFactSlots, 8);
    for (const uint32_t round : kRound) vtest::putFirstBytes(g_at, round);
    bytes(kPatch, "41 B0 01");
    bytes(kUpdate, "41 57 41 56 41");
    image::startAnew();
}

float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}
int native(uint64_t id, const uint64_t* c, int count, uint64_t* r, uint32_t* fault) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (w.missing.count(id)) return VINCO_CALL_UNKNOWN;
    if (w.faults.count(id)) return ++w.faults[id], *fault = 0xC0000005, VINCO_CALL_FAULT;
    const auto keepCall = [&] { w.calls.push_back({id, {c, c + count}}); };
    switch (id) {
    case 0x01F6A4A5A6E8B0E5ull: {  // SET_WEATHER_TYPE
        keepCall();
        uint32_t hash = static_cast<uint32_t>(c[0]);
        if (w.mapsFog && hash == kFog) hash = kHurricane;
        const int before = get<int32_t>(kForced);
        if (c[2]) w.oldHeld = before >= 0 ? kKinds[before] : 0;
        if (c[2]) put<int32_t>(kForced, kindNumber(hash));
        else if (!w.stubborn) put<int32_t>(kForced, -1), w.next = hash;
        break;
    }
    case 0xECE1B51627A201A3ull: keepCall(); break;  // it alone does not free this one: the game's own next weather has to
    case 0x9001C33C7F5C670Eull:
        keepCall();
        if (!w.stubborn) put<int32_t>(kOverridden, -1);
        if (w.overrideHidesTimed) put<int32_t>(kTimed, 2), put<uint8_t>(kStayAfter, 1);
        break;
    case 0x247EEB5028B53208ull:
        keepCall();
        if (!w.stubborn) put<uint8_t>(kFrozen, c[0] != 0);
        break;
    case 0xA1AFF1EBFAAD1345ull:
        keepCall();
        if (w.seasonSticks) put<uint32_t>(kSeason, static_cast<uint32_t>(c[0]) - 0x5EA50000), put<uint32_t>(kSeasonPart, static_cast<uint32_t>(c[1]) - 0x9A270000);
        break;
    case 0xED1BC94D87027417ull: r[0] = static_cast<uint32_t>(w.epoch); break;
    case 0x09D5557CAEFDE2C9ull: case 0x4358CD16B414BD51ull: r[0] = w.next; break;
    case 0x0A2C87B322A9F541ull: {  // two targets; the game stores 16 bytes in each
        const int forced = get<int32_t>(kForced);
        uint32_t cell[4] = {forced >= 0 ? kKinds[forced] : 0};
        if (w.lateHeld > 0) --w.lateHeld, cell[0] = w.oldHeld;
        if (c[0] % 16 || c[1] % 16 || count != 2) return *fault = 0xC0000005, VINCO_CALL_FAULT;
        std::memcpy(reinterpret_cast<void*>(c[0]), cell, 16);
        cell[0] = 1;
        std::memcpy(reinterpret_cast<void*>(c[1]), cell, 16);
        break;
    }
    case 0x6C1D4C2C58FAC6BDull: r[0] = static_cast<uint32_t>(w.look); break;
    case 0x0B7E27F3006D85F6ull: keepCall(); break;
    case 0x29CB6E04F1C0B50Dull: keepCall(), w.look = -1; break;
    case 0xD97CF029E6C203FAull: case 0x23FB56602FF3D27Dull: keepCall(); break;
    case 0x6F9A64F38E2B40A7ull: r[0] = w.loading; break;
    case 0x20D007B80AB8D37Full: r[0] = w.dark; break;
    case 0xAD6886E212DF34E0ull: r[0] = w.switching; break;
    default: printf("a native the test does not know: 0x%016llX\n", static_cast<unsigned long long>(id)); return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}
int asked(uint64_t id) {
    return static_cast<int>(std::count_if(w.calls.begin(), w.calls.end(), [&](const Call& c) { return c.id == id; }));
}
const Call* lastOf(uint64_t id) {
    for (auto it = w.calls.rbegin(); it != w.calls.rend(); ++it)
        if (it->id == id) return &*it;
    return nullptr;
}
constexpr uint64_t kSetWeather = 0x01F6A4A5A6E8B0E5ull, kSetSeason = 0xA1AFF1EBFAAD1345ull, kClearPersist = 0xECE1B51627A201A3ull, kClearOverride = 0x9001C33C7F5C670Eull,
                   kFreeze = 0x247EEB5028B53208ull, kLook = 0x0B7E27F3006D85F6ull, kClearLook = 0x29CB6E04F1C0B50Dull;
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

}  // namespace

namespace host {
void notify(const std::string& text) { w.notes += text + "\n"; }
void logLine(const std::string& text) { w.log += text + "\n"; }
bool nativeExists(uint64_t id) { return !w.missing.count(id); }
bool labsOn() { return w.labs; }
bool playing() { return w.playing; }
bool weatherHeld() { return weather::owned() || w.hold; }
}  // namespace host

namespace {

uint64_t g_now = 1000000;
weather::Rows g_rows;
// seasonText() is the first part of status(), word for word, and asks the game for less.
void seasonAgrees(const char* when, const weather::Rows& rows, const char* begins) {
    const std::string all = weather::status(rows, g_now);
    const std::size_t before = w.calls.size();
    const std::string season = weather::seasonText(g_now);
    check(std::string("season text: the first part of the status, ") + when, season == all.substr(0, all.find(weather::kStatusDot)) && season.rfind(begins, 0) == 0 && w.calls.size() == before, season + " | " + all);
}
void seconds(int n, bool clockRuns = true) {  // so many seconds of play, 20 ticks each
    for (int i = 0; i < n; ++i) {
        if (clockRuns) w.epoch += 30;
        for (int t = 0; t < 20; ++t) g_rows = weather::tick(g_rows, g_now += 50);
    }
}
void on(weather::Rows rows = {}) {
    rows.on = true;
    g_rows = weather::changed(rows, g_now);
}
int secondsUntil(int most, bool (*reached)()) {
    for (int i = 0; i <= most; ++i) {
        if (reached()) return i;
        seconds(1);
    }
    return -1;
}
std::string many(int n) { return std::to_string(n); }

// ---- Names ------------------------------------------------------------------------------------------------------------
void names() {
    bool right = true, once = true;
    for (std::size_t i = 0; i < weather::kNameCount; ++i) {
        right &= textcore::nameHash(weather::kNames[i].code) == weather::kNames[i].hash;
        for (std::size_t j = 0; j < i; ++j) once &= weather::kNames[i].hash != weather::kNames[j].hash;
    }
    check("names: 168 kinds, as the game has them", weather::kNameCount == 168, many(static_cast<int>(weather::kNameCount)));
    check("names: each hash is the hash of its name", right);
    check("names: no kind twice", once);
    check("names: capitals do not count", textcore::nameHash("SUNNY") == kSunny);
    check("names: a kind we do not know", !weather::codeOf(0x12345678) && weather::wordsOf(0x12345678).empty() && !weather::codeOf(0));
    const struct { const char *code, *said; } words[] = {
        {"am_scattered_clouds_su", "Scattered clouds"}, {"sunny", "Sunny"}, {"am_mission_escort", "Mission weather"}, {"highpressure", "High pressure"},
        {"am_highpressure_cooln_w", "High pressure cool"}, {"am_heavyshowerb_au", "Heavy showers"}, {"am_thunder_lightning_au", "Thunder and lightning"},
        {"am_shower_mixed_su", "Sun and showers"}, {"am_shower_mixedh_su", "Sun and heavy showers"}, {"am_shower_clear_sp", "Sun shower"},
        {"am_shower_thick_sp", "Heavy showers"}, {"overcastdark", "Dark overcast"}, {"am_patchymist_w", "Patchy mist"}, {"am_veryhaze", "Very hazy"},
        {"am_seafog", "Sea fog"}, {"am_thunder_storm", "Thunderstorm"}, {"", ""}, {"am_", ""}};
    for (const auto& x : words) check(std::string("names: ") + x.code, weather::words(x.code) == x.said, weather::words(x.code));
}

// ---- The rules alone --------------------------------------------------------------------------------------------------
void rules() {
    constexpr int64_t kNow = 1000000;
    check("clock: days and part of a day are added", weather::clockOf(1000, 2, 0.5f) == 1000 + 2 * 86400 + 43200);
    check("clock: unknown without a date or with nonsense", weather::clockOf(0, 0, 0.f) == -1 && weather::clockOf(1000, 0, INFINITY) == -1 && weather::clockOf(1000, -100, 0.f) == -1);
    check("hold: none", !weather::holdIsWrong(0, kNow));
    check("hold: before now", weather::holdIsWrong(static_cast<int32_t>(kNow) - 1, kNow));
    check("hold: now and within the day stays", !weather::holdIsWrong(static_cast<int32_t>(kNow), kNow) && !weather::holdIsWrong(static_cast<int32_t>(kNow) + 86400, kNow));
    check("hold: more than a day ahead", weather::holdIsWrong(static_cast<int32_t>(kNow) + 86401, kNow));
    check("hold: not with an unknown clock", !weather::holdIsWrong(5, -1));

    // nine changes of season in ten minutes: somebody else sets it back each time
    weather::Care care;
    care.note(false, false, 0), care.begin(0);
    weather::Rows rows;
    rows.season = 5;
    weather::Seen seen;
    seen.state.clock = 1;
    std::vector<uint64_t> changes;
    int refused = 0;
    uint64_t rested = 0;
    for (uint64_t t = 1000; t <= 1500000; t += 1000) {
        seen.now = t;
        const weather::Todo todo = care.step(seen, rows);
        if (todo.season >= 0) changes.push_back(t), check("season: the one that was picked", todo.season == 4);
        refused += todo.seasonRefused == 4;
        if (todo.tooOften && !rested) rested = t;
    }
    check("season: not before five seconds", !changes.empty() && changes[0] == 5000, changes.empty() ? "" : many(static_cast<int>(changes[0])));
    bool apart = true;
    for (std::size_t i = 1; i < changes.size(); ++i) apart &= changes[i] - changes[i - 1] >= 10000;
    check("season: ten seconds between two changes", apart);
    check("season: eight changes, the ninth is a rest", std::count_if(changes.begin(), changes.end(), [](uint64_t t) { return t < 600000; }) == 8 && rested && rested < 600000);
    const auto after = std::find_if(changes.begin(), changes.end(), [&](uint64_t t) { return t > rested; });
    check("season: ten minutes of rest", after != changes.end() && *after - rested == 600000, after == changes.end() ? "none" : many(static_cast<int>(*after - rested)));
    check("season: each one that did not hold is told", refused == static_cast<int>(changes.size()), many(refused));

    // the rain's look
    weather::RainLook look;
    look.asked(-1, 1000);
    check("rain look: nothing yet", !look.tick(-1, 9, 1100) && look.waiting());
    check("rain look: the night vision's is not ours", !look.tick(9, 9, 1200) && !look.own(9));
    check("rain look: learned", !look.tick(4, 9, 1300) && look.own(4) && !look.waiting());
    check("rain look: a later one is not", !look.tick(7, 9, 1400) && !look.own(7));
    check("rain look: taken back by its number only", look.takeBack(4) && !look.takeBack(7) && !look.takeBack(-1));
    look = {};
    look.asked(3, 1000);
    check("rain look: the one before is not ours", !look.tick(3, -1, 1100) && !look.own(3));
    check("rain look: taken back before it showed", !look.takeBack(3) && look.tick(5, -1, 4900));
    look = {};
    look.asked(3, 1000), look.takeBack(3);
    check("rain look: after four seconds a new one is somebody else's", !look.tick(5, -1, 5001) && !look.own(5) && !look.waiting());
    look = {};
    look.asked(-1, 1000), look.asked(-1, 1050);
    check("rain look: two in a row, both ours", !look.tick(4, -1, 1100) && !look.tick(5, -1, 1200) && look.own(4) && look.own(5) && !look.waiting());
}

// ---- The care on made-up memory ---------------------------------------------------------------------------------------
void following() {
    fresh();
    g_facts[2] = {0x35C1167E, 1, 1};  // rank 3
    on();
    check("care: possible", g_rows.on && w.notes.empty(), w.notes);
    seconds(4);
    check("care: nothing in the first five seconds", asked(kSetSeason) == 0);
    seconds(3);
    check("season: follows the story", get<uint32_t>(kSeason) == 1 && get<uint32_t>(kSeasonPart) == 1 && asked(kSetSeason) == 1);
    check("season: asked with the two hashes", lastOf(kSetSeason) && lastOf(kSetSeason)->cells == std::vector<uint64_t>{0x5EA50001, 0x9A270001});
    check("season: told once it was read back", has(w.notes, "Weather fix: season set to Late spring"), w.notes);
    check("status: words", has(weather::status(g_rows, g_now), "season Late spring, story Late spring") && has(weather::status(g_rows, g_now), "put right so far: seasons 1, stuck weathers 0, blocked changes 0"), weather::status(g_rows, g_now));
    seasonAgrees("while it works", g_rows, "season Late spring, story Late spring");
    seconds(30);
    check("season: once is enough", asked(kSetSeason) == 1);

    g_facts[2] = {0x01612DBB, 0, 0};  // the story back at rank 1, as after loading an older save
    seconds(20);
    check("season: never backwards while it follows", asked(kSetSeason) == 1 && get<uint32_t>(kSeason) == 1);
    g_rows.season = 1;
    seconds(2);
    check("season: a picked one goes back as well", asked(kSetSeason) == 2 && get<uint32_t>(kSeason) == 0 && get<uint32_t>(kSeasonPart) == 0);
    g_rows.season = 8;
    seconds(5);
    check("season: the next change waits", asked(kSetSeason) == 2);
    seconds(6);
    check("season: and comes", get<uint32_t>(kSeason) == 3 && get<uint32_t>(kSeasonPart) == 1);
    g_rows.season = 0;
    seconds(15);
    check("season: following again leaves the later one", asked(kSetSeason) == 3);

    fresh();
    w.seasonSticks = false;
    on({true, true, true, 5});
    seconds(8);
    check("season: not taken is no success", !has(w.notes, "season set") && has(w.log, "did not take the season Early summer"), w.log);
}

int storyOf(uint32_t slots, std::initializer_list<std::pair<uint32_t, uint32_t>> facts) {  // place, hash. -1: no change and "story ?"
    fresh();
    put<uint32_t>(kFactSlots, slots);
    for (const auto& [at, hash] : facts) g_facts[at] = {hash, 1, 1};
    const std::string t = weather::status({}, g_now += 10000);
    if (has(t, "story ?")) return -1;
    for (int i = 0; i < weather::kRanks; ++i)
        if (has(t, (std::string("story ") + weather::kRankNames[i]).c_str())) return i;
    return -2;
}
void story() {
    const uint32_t steps[] = {0x01612DBB, 0x63F7F2EB, 0x35C1167E, 0x47B03A5C, 0x98175B29};
    const int ranks[] = {1, 2, 3, 4, 6};
    for (int i = 0; i < 5; ++i) check("story: step " + many(i + 1), storyOf(8, {{steps[i] & 7, steps[i]}}) == ranks[i], many(storyOf(8, {{steps[i] & 7, steps[i]}})));
    check("story: none is early winter", storyOf(8, {}) == 0);
    check("story: the furthest counts", storyOf(8, {{1, steps[0]}, {2, steps[3]}, {3, steps[1]}}) == 4);
    check("story: a full list without one ends", storyOf(8, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}, {7, 8}}) == 0);
    check("story: a full list, found behind its end", storyOf(8, {{0, steps[2]}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}, {7, 8}}) == 3);
    check("story: more than one block", storyOf(2048, {{1700, steps[3]}}) == 4);
    check("story: behind the list nothing counts", storyOf(8, {{8, steps[4]}}) == 0);
    check("story: three slots are no list", storyOf(3, {{0, steps[4]}}) == -1);
    check("story: no slots, too many slots", storyOf(0, {}) == -1 && storyOf(1u << 30, {}) == -1);
    fresh();
    put<uint64_t>(kFacts, 0x20000);  // nothing there
    on();
    seconds(12);
    check("story: not readable, no change", asked(kSetSeason) == 0 && has(weather::status(g_rows, g_now), "story ?"));
    seasonAgrees("without the story's season", g_rows, "season ");
}

void lettingGo() {
    const auto freed = [] { return asked(kClearPersist) > 0; };
    fresh();
    on();
    seconds(700);  // the load is long ago
    put<int32_t>(kForced, 2);
    int n = secondsUntil(400, freed);
    check("stuck: 180 s when nothing happened lately", n >= 180 && n <= 183, many(n));
    check("stuck: the game's own next weather, without staying", lastOf(kSetWeather) && lastOf(kSetWeather)->cells[0] == kSunny && lastOf(kSetWeather)->cells[1] == 1 && lastOf(kSetWeather)->cells[2] == 0);
    seconds(2);
    check("stuck: told and counted", has(w.notes, "Weather fix: the weather was stuck, now it changes again") && has(weather::status(g_rows, g_now), "stuck weathers 1"), w.notes);
    check("stuck: before and after in the log", has(w.log, "letting go of Thunder (left behind): forced 2, overridden -1, frozen 0, timed -1 -> forced -1"), w.log);

    fresh();
    on();
    seconds(6);
    put<int32_t>(kForced, 2);
    n = secondsUntil(400, freed);
    check("stuck: 30 s behind a load", n >= 30 && n <= 32, many(n));

    fresh();
    on();
    seconds(700);
    put<uint8_t>(kMission, 1), put<int32_t>(kForced, 2);
    seconds(100);
    check("stuck: never in a mission", w.calls.empty());
    check("status: a mission", has(weather::status(g_rows, g_now), "paused: the mission or activity decides the weather"));
    seasonAgrees("in a mission", g_rows, "season ");
    put<uint8_t>(kMission, 0);
    n = secondsUntil(400, freed);
    check("stuck: 20 s after a mission", n >= 20 && n <= 22, many(n));

    fresh();
    on();
    put<int32_t>(kForced, 2);
    for (int i = 0; i < 60; ++i) seconds(1, false);
    check("stuck: seconds count only while the game's clock runs", w.calls.empty());
    n = secondsUntil(400, freed);
    check("stuck: then as always", n >= 29 && n <= 32, many(n));

    fresh();  // frozen and overridden, and a timed weather that was hidden under it
    on();
    put<uint8_t>(kFrozen, 1), put<int32_t>(kOverridden, 3), w.overrideHidesTimed = true;
    n = secondsUntil(100, [] { return asked(kFreeze) > 0; });
    check("let go: freeze off, override off", n > 0 && lastOf(kFreeze)->cells[0] == 0 && asked(kClearOverride) == 1 && !get<uint8_t>(kFrozen) && get<int32_t>(kOverridden) == -1);
    check("let go: only what is needed", asked(kClearPersist) == 0 && asked(kSetWeather) == 0);
    check("let go: the timed one will end by itself", get<uint8_t>(kStayAfter) == 0 && get<int32_t>(kTimed) == 2);

    fresh();  // somebody does not let go
    w.stubborn = true;
    on();
    put<int32_t>(kForced, 2);
    seconds(600);
    check("let go: three tries for the same state", asked(kClearPersist) == 3, many(asked(kClearPersist)));
    check("let go: then it says so, once", has(w.notes, "Weather fix: the weather stays: Thunder") && w.notes.find("stays") == w.notes.rfind("stays") && !has(w.notes, "let go of"), w.notes);
    put<int32_t>(kForced, 3);
    seconds(400);
    check("let go: another weather, three more", asked(kClearPersist) == 6, many(asked(kClearPersist)));

    fresh();  // let go each time, and taken again each time
    on();
    for (int i = 0; i < 1200; ++i) put<int32_t>(kForced, 2), seconds(1);
    check("let go: whoever takes it again at once is not fought for ever", asked(kClearPersist) == 3, many(asked(kClearPersist)));

    fresh();
    on({true, false, true, 0});
    put<int32_t>(kForced, 2);
    seconds(400);
    check("let go: not with its row off", w.calls.empty() && get<int32_t>(kForced) == 2);
}

void holds() {
    const auto after = [](int32_t hold, int32_t shift = 0, float part = 0.f) {
        fresh();
        put<int32_t>(kDayShift, shift), put<float>(kDayPart, part), put<int32_t>(kHoldUntil, hold);
        on();
        for (int i = 0; i < 10; ++i) seconds(1, false);
        return get<int32_t>(kHoldUntil);
    };
    check("hold: over already: cleared", after(999000) == 0);
    check("hold: counted", has(weather::status(g_rows, g_now), "blocked changes 1") && has(w.log, "no change was to come before 999000, the clock is at 1000000: cleared"), w.log);
    check("hold: within the day: stays", after(1050000) == 1050000);
    check("hold: days ahead: cleared", after(1200000) == 0);
    check("hold: with the days that were added", after(1200000, 2, 0.25f) == 1200000 && after(1150000, 2, 0.25f) == 0);
}

void handsOff() {
    const auto untouched = [](const char* what, void (*make)(), const char* status = nullptr) {
        fresh();
        g_facts[2] = {0x98175B29, 1, 1};
        put<int32_t>(kForced, 2), put<int32_t>(kHoldUntil, 5), put<uint8_t>(kStayAfter, 1);
        make();
        on();
        seconds(300);
        check(std::string("hands off: ") + what, w.calls.empty() && get<int32_t>(kHoldUntil) == 5 && get<uint8_t>(kStayAfter) == 1 && get<int32_t>(kForced) == 2, many(static_cast<int>(w.calls.size())));
        if (status) check(std::string("status: ") + what, has(weather::status(g_rows, g_now), status), weather::status(g_rows, g_now));
    };
    untouched("the screen is dark", [] { w.dark = true; });
    untouched("characters are switched", [] { w.switching = true; });
    untouched("a scene of the game", [] { w.playing = false; });
    untouched("a load", [] { w.loading = true; });
    untouched("a mission", [] { put<uint8_t>(kMission, 1); }, "paused: the mission or activity decides the weather");
    untouched("an activity", [] { put<uint8_t>(kActivity, 1); }, "paused: the mission or activity decides the weather");
    untouched("a mission with its own light", [] { g_preset[1] = 999; }, "paused: the mission or activity decides the weather");
    untouched("the menu keeps a weather", [] { w.hold = true; }, "paused: the weather you chose stays");
    untouched("a script has it", [] { put<int32_t>(kScripted, 1); }, "a script of the game holds the weather");
    untouched("a timed weather", [] { put<int32_t>(kTimed, 1); }, "a script of the game holds the weather");
    untouched("a timed weather ends", [] { put<uint8_t>(kReleasing, 1); });
    untouched("Labs is off", [] { w.labs = false; }, "paused: Labs is switched off");
    fresh();
    g_preset[1] = 1000;
    put<int32_t>(kForced, 2);
    on();
    seconds(40);
    check("mission light: 1000 is none", asked(kClearPersist) == 1);
    fresh();
    put<uint64_t>(kPresets, 0);
    put<int32_t>(kForced, 2);
    on();
    seconds(40);
    check("mission light: no list, no mission", asked(kClearPersist) == 1);

    fresh();
    weather::set(kRain, g_now);
    on();
    seconds(400);
    check("hands off: a weather that was set here", get<int32_t>(kForced) == 3 && asked(kClearPersist) == 0);
    put<int32_t>(kForced, 2);  // a mission of the game put its own in its place and went away
    seconds(400);
    check("set here: not any more when the game holds another one", !weather::owned() && get<int32_t>(kForced) == -1);
    fresh();
    on();
    weather::set(kRain, g_now);
    put<int32_t>(kForced, -1);  // loaded
    seconds(3);
    check("set here: ours for the first seconds", weather::owned());
    seconds(5);
    check("set here: not any more after a load", !weather::owned() && weather::held() == 0);
}

void notPossible() {
    fresh();
    put<int32_t>(0x2370FAE + 3, 77);  // the instruction leads elsewhere
    image::startAnew();
    on();
    check("not possible: the row goes off and says which place", !g_rows.on && has(w.notes, "Fix game weather: not available - the weather code is not where 1.0.2.1 has it: seasons"), w.notes);
    check("not possible: nobody reads", !weather::ready() && weather::seasonNow() == -1 && weather::stuckNow() == -1 && has(weather::status(g_rows, g_now), "not available: "));
    seasonAgrees("when the code is not there", g_rows, "not available: ");
    seconds(20);
    check("not possible: nothing is called or changed", w.calls.empty() && get<uint8_t>(kPatch + 1) == 0xB0);
    for (std::size_t i = 0; i < image::kLinkCount; ++i) {
        fresh();
        put<int32_t>(image::kLinks[i].build[0].rva + image::kLinks[i].build[0].distanceAt, 77);
        image::startAnew();
        const uint32_t id = image::kLinks[i].id;
        const bool notices = id == 0x44CD502 || id == 0x237EA62 || id == 0x23C0425 || id == 0x23C0433 ||  // of menu/hud.inc and features/snow.cpp: the weather goes on without them
                             id == 0x022F352 || id == 0x0F6C919 || id == 0x3A07D10 || id == 0x3A07D1C || id == 0x5BFE728 || id == 0x5BFE88C || id == 0x3A07945 || id == 0x0E5F985 || id == 0x33A30F6 || id == 0x0E5F9BC || id == 0x0E5FBA0 || id == 0x0E5FB90 || id == 0x0E5FA8E || id == 0x0E5F923 ||
                             id == 0x506F4AC || id == 0x3A0797A || id == 0x3A0796B || id == 0x3A079AB || id == 0x0498219 ||  // of menu/air_probe.inc
                             id == 0x0E4B224 || id == 0x0206ED7 || id == 0x11A9430;  // only for the log of the snow
        check(std::string(notices ? "a place of others does not count: " : "every place counts: ") + image::kLinks[i].name, weather::ready() == notices);
    }
    for (const uint64_t id : {kSetWeather, kClearPersist, kClearOverride, kFreeze, kSetSeason, 0xED1BC94D87027417ull, 0x09D5557CAEFDE2C9ull}) {
        fresh();
        w.missing[id] = true;
        on();
        check("not possible: a native is missing", !g_rows.on && has(w.notes, "lacks a function the weather needs"));
    }
    fresh();
    g_table.gameBuild = 5;
    on();
    check("not possible: another build", !g_rows.on && has(w.notes, "only for game build 1794606036") && weather::missionNow() == -1 && weather::activityNow() == -1);
    check("another build: the menu still sets a weather", weather::set(kSunny, g_now) && weather::owned());
    g_table.gameBuild = 1794606036u;
    void* const base = g_table.gameBase;
    fresh();
    g_table.gameBase = nullptr;
    on();
    check("not possible: no image", !g_rows.on && has(w.notes, "the game's code was not found in memory"), w.notes);
    g_table.gameBase = static_cast<decltype(g_table.gameBase)>(base);

    fresh();
    on();
    put<uint16_t>(kSeasonCount, 5), put<int32_t>(kForced, 2);
    seconds(20);
    check("not readable: rests after three rounds", has(w.log, "cannot be read - rests") && has(weather::status(g_rows, g_now), "cannot be read now"));
    seasonAgrees("when the weather cannot be read", g_rows, "the game's weather cannot be read now");
    put<uint16_t>(kSeasonCount, 4);
    seconds(100);
    check("not readable: until the next load", w.calls.empty());
    w.loading = true, seconds(3), w.loading = false;
    seconds(40);
    check("not readable: then it goes on", asked(kClearPersist) == 1);

    fresh();
    g_facts[1] = {0x98175B29, 1, 1}, w.faults[kSetSeason] = 0;
    on();
    seconds(60);
    check("a fault in the game: once and never again", w.faults[kSetSeason] == 1 && !g_rows.on, many(w.faults[kSetSeason]));
    check("a fault in the game: told, with the number in the log", has(w.notes, "switched off for this session") && has(w.log, "changing the season ended with 0xC0000005"), w.notes + w.log);
    check("a fault in the game: the bytes are back", get<uint8_t>(kPatch + 1) == 0xB0);
    on();
    check("a fault in the game: stays off", !g_rows.on);
    for (const uint64_t id : {kFreeze, kClearOverride, kClearPersist, kSetWeather}) {
        fresh();
        put<uint8_t>(kFrozen, 1), put<int32_t>(kOverridden, 1), put<int32_t>(kForced, 1), w.faults[id] = 0;
        on();
        seconds(200);
        check("a fault while letting go: once", w.faults[id] == 1 && !g_rows.on, many(w.faults[id]));
    }
}

void threeBytes() {
    const auto now = [] { return std::string(reinterpret_cast<const char*>(g_at + kPatch), 3); };
    const std::string games = "\x41\xB0\x01", ours = "\x41\x88\xD8";
    fresh();
    on();
    check("bytes: changed with the row", now() == ours);
    g_rows.timed = false, seconds(1);
    check("bytes: back with their own row", now() == games);
    g_rows.timed = true, seconds(1);
    check("bytes: and again", now() == ours);
    put<uint8_t>(kMission, 1), seconds(2);
    check("bytes: stay in a mission, that is what they are for", now() == ours);
    w.labs = false, seconds(1);
    check("bytes: back when Labs goes off", now() == games);
    w.labs = true, seconds(1);
    g_rows.on = false, g_rows = weather::changed(g_rows, g_now);
    check("bytes: back when the row goes off", now() == games);
    on(), weather::stop();
    check("bytes: back when the menu ends", now() == games);

    fresh();
    bytes(kPatch, "41 88 D8");
    on();
    check("bytes: the layer was first", now() == ours && has(weather::status(g_rows, g_now), "the layer's own weather fix is on as well"), weather::status(g_rows, g_now));
    g_rows.on = false, g_rows = weather::changed(g_rows, g_now);
    check("bytes: the layer's are not taken back", now() == ours);

    for (const uint32_t round : kRound)
        for (const uint32_t at : {round, round + 5, round + 15}) {  // the first, one in the middle, the last of the sixteen
            fresh();
            g_at[at] ^= 0x40;
            on();
            check("bytes: untouched when other code is round them: " + many(static_cast<int>(at - kPatch)), g_rows.on && now() == games && has(w.log, "left alone"));
        }
    fresh();
    bytes(kPatch, "41 B0 02");
    on(), seconds(5);
    check("bytes: others there: untouched", now() == "\x41\xB0\x02");
    fresh();
    on();
    bytes(kPatch, "90 90 90");
    g_rows.on = false, g_rows = weather::changed(g_rows, g_now);
    check("bytes: somebody changed them since: left", now() == "\x90\x90\x90" && has(w.log, "somebody changed the bytes since"));
    fresh();
    bytes(kUpdate, "E9 00 00 00 00");
    on();
    check("bytes: the layer's detour is named", has(weather::status(g_rows, g_now), "the layer hooks the weather update as well"));
}

// ---- The player's own weather, with the care on --------------------------------------------------------------------------
void ownWeather() {
    const auto stands = [] { return get<int32_t>(kForced) == 2 && asked(kClearPersist) == 0 && weather::owned(); };
    for (const int late : {0, 1, 2, 3, 10, 1000}) {
        fresh(), on(), seconds(10);
        w.lateHeld = late, weather::set(kThunder, g_now), seconds(400);
        check("own weather: stays, named late by " + many(late), stands(), w.log);
        fresh(), on(), put<int32_t>(kForced, 3), seconds(10);  // over one that was there before
        w.lateHeld = late, weather::set(kThunder, g_now), seconds(400);
        check("own weather: over another one, named late by " + many(late), stands(), w.log);
    }
    for (const int late : {0, 2, 8}) {
        fresh(), on(), seconds(10);
        w.mapsFog = true, w.lateHeld = late, weather::set(kFog, g_now), seconds(400);
        check("own weather: the game makes another kind of it, named late by " + many(late), get<int32_t>(kForced) == 4 && weather::owned() && weather::held() == kHurricane, w.log);
        fresh(), on(), seconds(10);
        w.lateHeld = late, weather::set(kThunder, g_now), weather::set(kRain, g_now += 16), w.lateHeld = late;
        w.mapsFog = true, weather::set(kFog, g_now += 16), seconds(400);
        check("own weather: three picked in a row, named late by " + many(late), get<int32_t>(kForced) == 4 && weather::owned(), w.log);
    }
    constexpr uint64_t kAsk = 0x0A2C87B322A9F541ull;
    for (const int from : {0, 1, 5, 10}) {  // seconds after the set
        fresh(), on(), seconds(10), weather::set(kThunder, g_now), seconds(from);
        w.missing[kAsk] = true, seconds(from ? 1 : 8), w.missing.clear(), seconds(400);
        check("own weather: stays when a question is not answered, " + many(from) + " s after", stands(), w.log);
    }
    fresh(), on(), seconds(10), w.missing[kAsk] = true, weather::set(kThunder, g_now), seconds(400);
    check("own weather: stays when it is never answered", get<int32_t>(kForced) == 2 && weather::owned());
    fresh(), on(), seconds(10), weather::set(kThunder, g_now), w.faults[kAsk] = 0, seconds(3);
    check("own weather: a question that faults is not asked each tick", w.faults[kAsk] <= 1, many(w.faults[kAsk]));

    // but what is no longer the player's is looked after again
    fresh(), on(), seconds(700), w.lateHeld = 2, weather::set(kThunder, g_now), seconds(20);
    put<int32_t>(kForced, 3);
    const int n = secondsUntil(400, [] { return asked(kClearPersist) > 0; });
    check("own weather: another one took its place and is let go", n >= 180 && n <= 184 && !weather::owned(), many(n));
    fresh(), on(), seconds(10), weather::set(kThunder, g_now), seconds(20);
    put<int32_t>(kForced, -1), put<uint8_t>(kFrozen, 1), seconds(200);
    check("own weather: gone, and a frozen one behind it is let go", !weather::owned() && asked(kFreeze) == 1);
}

// ---- Setting, keeping, rain, back -------------------------------------------------------------------------------------
void setting() {
    fresh();
    check("set: taken", weather::set(kThunder, g_now) && weather::owned() && weather::held() == kThunder);
    const Call* c = lastOf(kSetWeather);
    check("set: at once, it stays, with clouds", c && c->cells == std::vector<uint64_t>({kThunder, 1, 1, 0, 0, 2, 0}));
    for (int i = 0; i < 100; ++i) weather::keep(kThunder, g_now += 16);
    check("keep: nothing to do while the game holds it", asked(kSetWeather) == 1);
    put<int32_t>(kForced, 0);
    weather::keep(kThunder, g_now += 16);
    check("keep: again when something else is held", asked(kSetWeather) == 2 && get<int32_t>(kForced) == 2);
    weather::keep(kRain, g_now += 16);
    check("keep: another one at once", asked(kSetWeather) == 3 && get<int32_t>(kForced) == 3);
    put<int32_t>(kForced, 0);
    weather::keep(kRain, g_now += 16);
    check("keep: not fooled by a script in the first moment", get<int32_t>(kForced) == 3);

    fresh();
    check("once: there, and the game goes on from it", weather::once(kThunder, g_now) && !weather::owned() && get<int32_t>(kForced) == -1 && lastOf(kSetWeather) && lastOf(kSetWeather)->cells[2] == 0);
    fresh();
    weather::set(kThunder, g_now), seconds(3), weather::letGoOn();
    check("no longer kept: it stays for now, and nothing holds it", !weather::owned() && get<int32_t>(kForced) == -1 && lastOf(kSetWeather)->cells[0] == kThunder);
    weather::letGoOn();
    fresh(), weather::set(kThunder, g_now), seconds(3), put<int32_t>(kForced, 3), w.lateHeld = 0;
    const auto before = asked(kSetWeather);
    weather::letGoOn();
    check("no longer kept, but a mission has its own by now: that one stays", asked(kSetWeather) == before && get<int32_t>(kForced) == 3);

    fresh();
    w.mapsFog = true;
    weather::set(kFog, g_now);
    for (int i = 0; i < 100; ++i) weather::keep(kFog, g_now += 16);
    check("keep: the game makes another kind of it, that one counts", asked(kSetWeather) == 1 && weather::held() == kHurricane);

    fresh();
    w.lateHeld = 6;
    weather::set(kThunder, g_now);
    for (int i = 0; i < 100; ++i) weather::keep(kThunder, g_now += 16);
    check("keep: the game may name it some frames late", asked(kSetWeather) == 1 && weather::held() == kThunder, many(asked(kSetWeather)));

    const auto keep = [](uint32_t hash, int times) { for (int i = 0; i < times; ++i) weather::keep(hash, g_now += 16); };
    for (const int late : {0, 1, 3, 6}) {
        fresh();  // the same weather pressed again, and a script takes it at once
        weather::set(kThunder, g_now), keep(kThunder, 60);
        w.lateHeld = late, weather::set(kThunder, g_now += 16), put<int32_t>(kForced, 0);
        keep(kThunder, 1000);
        check("keep: the picked weather comes back after pressing it again, late by " + many(late), get<int32_t>(kForced) == 2, many(get<int32_t>(kForced)));
        fresh();  // the first set, and a script puts back what was there before, or something else
        put<int32_t>(kForced, 0), w.oldHeld = kSunny, w.lateHeld = late, weather::set(kThunder, g_now), put<int32_t>(kForced, 0);
        keep(kThunder, 1000);
        check("keep: a script puts the old one back at once, late by " + many(late), get<int32_t>(kForced) == 2);
        fresh();
        w.lateHeld = late, weather::set(kThunder, g_now), put<int32_t>(kForced, 3);
        keep(kThunder, 1000);
        check("keep: a script sets another one at once, late by " + many(late), get<int32_t>(kForced) == 2);
        fresh();  // a load right behind the set
        w.lateHeld = late, weather::set(kThunder, g_now);
        for (int i = 0; i < 300; ++i) put<int32_t>(kForced, -1), keep(kThunder, 1);
        keep(kThunder, 200);
        check("keep: comes back after a load, late by " + many(late), get<int32_t>(kForced) == 2);
        fresh();  // the kind the game makes of it was on already
        w.mapsFog = true, put<int32_t>(kForced, 4), w.oldHeld = kHurricane, w.lateHeld = late, weather::set(kFog, g_now);
        keep(kFog, 2000);
        const int sets = asked(kSetWeather);
        check("keep: the game makes of it what was on: it asks twice at most, late by " + many(late), sets <= 2 && weather::held() == kHurricane, many(sets));
        put<int32_t>(kForced, 0), keep(kFog, 200);
        check("keep: and holds that one", get<int32_t>(kForced) == 4);
    }

    fresh();
    w.missing[kSetWeather] = true;
    for (int i = 0; i < 100; ++i) weather::keep(kThunder, g_now += 16);
    check("set: refused is not ours, and one line in the log", !weather::owned() && w.log.find("did not take Thunder") == w.log.rfind("did not take Thunder") && has(w.log, "did not take Thunder"), w.log);
    fresh();
    w.faults[kSetWeather] = 0;
    for (int i = 0; i < 400; ++i) weather::keep(kThunder, g_now += 16);
    check("set: a fault: never again", w.faults[kSetWeather] == 1 && has(w.notes, "Weather: switched off for this session"), many(w.faults[kSetWeather]));

    fresh();
    weather::set(kThunder, g_now);
    weather::back(g_now);
    c = lastOf(kSetWeather);
    check("back: the game's own weather", !weather::owned() && weather::held() == 0 && get<int32_t>(kForced) == -1 && asked(kClearPersist) == 1);
    check("back: with the next one, which does not stay", c && c->cells[0] == kSunny && c->cells[2] == 0 && asked(kSetWeather) == 2);
    const Call *wet = lastOf(0xD97CF029E6C203FAull), *wind = lastOf(0x23FB56602FF3D27Dull);
    check("back: rain and wind by the weather", wet && number(wet->cells[0]) == -1.f && wind && number(wind->cells[0]) == -1.f);
    fresh();
    weather::set(kThunder, g_now), w.stubborn = true, w.next = kRain;
    weather::back(g_now);
    c = lastOf(kSetWeather);
    check("back: still held: sunny", asked(kSetWeather) == 3 && c && c->cells[0] == kSunny && c->cells[2] == 0);
    fresh();
    weather::back(g_now);
    check("back: nothing held: no weather is set", asked(kSetWeather) == 0);
}
// The sky that comes with the snow. The player comes first, and what was there goes on afterwards.
void lending() {
    const auto lend = [](int times, bool holds = false) { bool has = false; for (int i = 0; i < times; ++i) has = weather::lend(kThunder, g_now += 16, holds); return has; };
    fresh();
    w.next = kFog;
    check("lend: there, and held", lend(100) && weather::lent() && weather::owned() && get<int32_t>(kForced) == 2 && asked(kSetWeather) == 1, many(asked(kSetWeather)));
    weather::lendBack();
    const Call* c = lastOf(kSetWeather);
    check("lend: the one from before goes on, and does not stay", !weather::lent() && !weather::owned() && get<int32_t>(kForced) == -1 && c && c->cells[0] == kFog && c->cells[2] == 0);
    const int sets = asked(kSetWeather);
    weather::lendBack();
    check("lend: given back once", asked(kSetWeather) == sets);

    fresh(), weather::set(kRain, g_now);
    check("lend: the player's own weather stays", !lend(50) && get<int32_t>(kForced) == 3 && !weather::lent());
    weather::lendBack();
    check("lend: and is not given back with it", weather::owned() && get<int32_t>(kForced) == 3);
    weather::back(g_now += 16);
    check("lend: once the player let it go, the next snow has its sky", lend(5) && get<int32_t>(kForced) == 2);

    fresh(), lend(20), weather::set(kRain, g_now += 16);
    check("lend: a weather chosen meanwhile takes the place", !lend(50) && get<int32_t>(kForced) == 3 && weather::owned() && !weather::lent());
    weather::lendBack();
    check("lend: and stays when the snow goes", weather::owned() && get<int32_t>(kForced) == 3);

    fresh(), lend(20), weather::back(g_now += 16);
    check("lend: \"let the game choose\" counts as well", !lend(50) && !weather::owned() && get<int32_t>(kForced) == -1);
    weather::lendBack();
    check("lend: until the snow comes the next time", lend(2) && weather::lent());

    fresh(), lend(20);
    check("lend: the row that holds a weather comes first", !lend(3, true) && !weather::lent() && weather::owned());
    weather::lendBack();
    check("lend: the held one is the player's now", get<int32_t>(kForced) == 2 && weather::owned());

    fresh(), lend(80), put<int32_t>(kForced, 0);
    check("lend: something else takes it in free roam: ours again", lend(100) && get<int32_t>(kForced) == 2);
    put<int32_t>(kForced, 3);
    weather::lendBack();
    check("lend: a mission has its own weather by now: left alone", get<int32_t>(kForced) == 3 && !weather::owned() && asked(kClearPersist) == 0);

    fresh(), w.missing[kSetWeather] = true;
    check("lend: the game does not take it: nothing is ours", !lend(20) && !weather::lent());
    weather::lendBack();
}
void raining() {
    fresh();
    const char* const looks[] = {"w_mod_precip_0", "w_mod_precip_100_drizzle", "w_mod_precip_40_rain", "w_mod_precip_100_rain", "w_mod_precip_100_heavyrain"};
    for (int i = 1; i < weather::kRainKinds; ++i) {
        weather::rain(i, g_now);
        const Call* const c = lastOf(kLook);
        check(std::string("rain: ") + weather::kRainNames[i], c && c->cells[0] == textcore::nameHash(looks[i - 1]) && number(c->cells[1]) == 1.f);
        w.look = 10 + i, weather::tickRain(-1, g_now += 50);
    }
    weather::rain(5, g_now);
    check("rain: the same again changes nothing", asked(kLook) == 5);
    weather::rain(0, g_now);
    check("rain: off takes the look off", w.look == -1 && asked(kClearLook) == 1);
    weather::rain(4, g_now), w.look = 14, weather::tickRain(-1, g_now += 50);
    w.look = 30;  // a vision filter took its place
    weather::rain(0, g_now);
    check("rain: off leaves somebody else's look", w.look == 30 && asked(kClearLook) == 1);
    weather::rain(4, g_now), weather::rain(0, g_now);
    check("rain: off before it showed", w.look == 30);
    w.look = 14, weather::tickRain(-1, g_now += 100);
    check("rain: cleared as soon as it shows", w.look == -1 && asked(kClearLook) == 2);
    fresh();
    weather::rain(3, g_now);
    w.look = 40, weather::tickRain(40, g_now += 50);
    weather::rain(0, g_now);
    check("rain: the night vision's look is left", w.look == 40);
    // Fast through the row: the game shows only the last one. Then the player's vision filter.
    for (const uint64_t later : {600ull, 1500ull, 3500ull}) {
        fresh();
        weather::rain(1, g_now), weather::rain(2, g_now += 100), weather::rain(3, g_now += 100);
        w.look = 13, weather::tickRain(-1, g_now += 100);
        w.look = 30, weather::tickRain(-1, g_now += later);
        weather::rain(0, g_now += 100);
        check("rain: after a fast walk somebody else's look is left, " + many(static_cast<int>(later)) + " ms", w.look == 30, many(w.look));
    }
    fresh();  // away and back: the look that is on already is the one asked for
    weather::rain(3, g_now), w.look = 13, weather::tickRain(-1, g_now += 100);
    weather::rain(4, g_now += 1000), weather::rain(3, g_now += 100), weather::tickRain(-1, g_now += 100);
    w.look = 30, weather::tickRain(-1, g_now += 1000), weather::rain(0, g_now += 100);
    check("rain: away and back, then somebody else's look", w.look == 30, many(w.look));
    fresh();  // taken back while two are still under way
    weather::rain(3, g_now), w.look = 13, weather::tickRain(-1, g_now += 100);
    weather::rain(4, g_now += 1000), weather::rain(3, g_now += 50), weather::rain(0, g_now += 50);
    check("rain: off at once", w.look == -1);
    weather::tickRain(-1, g_now += 16), w.look = 14, weather::tickRain(-1, g_now += 50);
    check("rain: the first straggler goes", w.look == -1);
    weather::tickRain(-1, g_now += 16), w.look = 13, weather::tickRain(-1, g_now += 50);
    check("rain: the second one, too", w.look == -1);
    // A number outside of the row: above it the heaviest rain, below it "by the weather", which asks for no look and takes ours back.
    fresh();
    weather::rain(99, g_now);
    const Call* const most = lastOf(kLook);
    check("rain: a number above the row is the heaviest rain", asked(kLook) == 1 && most && most->cells[0] == textcore::nameHash("w_mod_precip_100_heavyrain") && number(most->cells[1]) == 1.f);
    w.look = 15, weather::tickRain(-1, g_now += 100);
    weather::rain(-5, g_now += 100);
    check("rain: a number below it is \"by the weather\": no look is asked for, ours is taken back", asked(kLook) == 1 && asked(kClearLook) == 1 && w.look == -1);
    fresh();
    weather::rain(-5, g_now);
    check("rain: and with nothing on it asks the game for nothing", asked(kLook) == 0 && asked(kClearLook) == 0);
}
void others() {
    fresh();
    check("play: free", weather::missionNow() == 0 && weather::activityNow() == 0);
    put<uint8_t>(kActivity, 1);
    check("play: an activity counts for both", weather::missionNow() == 1 && weather::activityNow() == 1);
    put<uint8_t>(kMission, 1);
    check("play: a mission", weather::missionNow() == 1 && weather::activityNow() == 0);
    put<uint32_t>(kSeason, 2);
    check("season for the tests", weather::seasonNow() == 4 && weather::stuckNow() == 0);
    put<uint8_t>(kFrozen, 1);
    check("a frozen weather is a stuck one", weather::stuckNow() == 1);
    check("status: no numbers while nothing was done", !has(weather::status({}, g_now), "season changes"));
}

// ---- In the languages --------------------------------------------------------------------------------------------------
std::string textOf(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::string t{std::istreambuf_iterator<char>(f), {}};
    t.erase(std::remove(t.begin(), t.end(), '\r'), t.end());
    return t;
}
bool tables(const std::string& source) {  // the real tables, as the menu reads them
    vhlang::load(source);
    return vhlang::entries(vhlang::DE) > 1000 && vhlang::entries(vhlang::ES) > 1000;
}
void inLanguages(const std::string& source) {
    if (!check("languages: the tables are there", tables(source), source)) return;
    int all = 0;
    const auto whole = [&](const std::string& english) {
        static const char* const kEnglish[] = {"season ", "story ?;", "Early ", "Late ", "waiting", "weather held", "weathers", "blocked", "put right", "the layer", "jumps", " set ", "let go", "the weather", "not available"};
        for (int l = 1; l < vhlang::kCount; ++l) {
            vhlang::current() = l;
            const std::string said = vhlang::tr(english);
            const bool ok = said != english && std::none_of(std::begin(kEnglish), std::end(kEnglish), [&](const char* part) { return has(said, part); });
            ++all;
            if (!ok) check("languages: nothing stays English", false, said);
        }
        vhlang::current() = vhlang::EN;
    };
    for (int why = 0; why < 5; ++why)
        for (int layer = 0; layer < 3; ++layer)
            for (const bool counts : {true, false})
                for (const bool known : {true, false}) {
                    fresh();
                    if (!known) put<uint32_t>(kFactSlots, 3);
                    if (layer == 1) bytes(kUpdate, "E9 00 00 00 00");
                    if (layer == 2) bytes(kPatch, "41 88 D8");
                    weather::Rows rows;
                    rows.on = counts;
                    if (counts) rows = weather::changed(rows, g_now);
                    if (why == 1) w.labs = false;
                    if (why == 2) put<uint8_t>(kMission, 1);
                    if (why == 3) put<int32_t>(kScripted, 1);
                    if (why == 4) w.hold = true;
                    const std::string status = weather::status(rows, g_now += 10000);
                    whole(status), whole("Weather fix: " + status);
                }
    for (const char* const season : weather::kRankNames) whole(std::string("Weather fix: season set to ") + season);
    whole("Weather fix: the weather was stuck, now it changes again"), whole("Weather fix: the weather stays: Thunder");
    check("languages: all of the texts were asked for", all == 2 * (2 * 60 + 10), many(all));
}
// The end of the menu, also after a fault of its script: the bytes go back there and not only when Windows unloads the DLL.
void atTheEnd(const std::string& source) {
    const std::string menu = textOf(source + "/menu/menu.cpp");
    const std::size_t from = menu.find("\nvoid shutdownMenuPlugin() {"), to = from == std::string::npos ? from : menu.find("\n}", from);
    check("end of the menu: gives the bytes back", to != std::string::npos && has(menu.substr(from, to - from), "\n    vinco::weather::stop();"));
    fresh(), on();
    const std::size_t before = w.calls.size();
    weather::stop(), weather::stop();
    check("end of the menu: twice does no harm, one line, no native", w.calls.size() == before && has(w.log, "own bytes are back") && w.log.find("own bytes are back") == w.log.rfind("own bytes are back"));
}

// ---- The real file ----------------------------------------------------------------------------------------------------
void realGame() {
    wchar_t path[1024];
    const DWORD n = GetEnvironmentVariableW(L"VINCO_GAME_EXE", path, 1024);
    if (!n || n >= 1024) return void(std::puts("not run: the three bytes in the real game file (VINCO_GAME_EXE is not set)"));
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (!check("game file: readable", file != INVALID_HANDLE_VALUE)) return;
    const auto at = [&](uint64_t from, void* to, DWORD count) {
        OVERLAPPED o{};
        DWORD got = 0;
        o.Offset = static_cast<DWORD>(from), o.OffsetHigh = static_cast<DWORD>(from >> 32);
        return ReadFile(file, to, count, &got, &o) && got == count;
    };
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    std::vector<IMAGE_SECTION_HEADER> sections;
    if (check("game file: a program", at(0, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && at(static_cast<uint32_t>(dos.e_lfanew), &nt, sizeof nt) && nt.Signature == IMAGE_NT_SIGNATURE)) {
        if (nt.FileHeader.TimeDateStamp != 1794606036u) std::printf("not run: the game file is another build (%lu)\n", nt.FileHeader.TimeDateStamp);
        else {
            sections.resize(nt.FileHeader.NumberOfSections);
            at(static_cast<uint32_t>(dos.e_lfanew) + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader, sections.data(), static_cast<DWORD>(sections.size() * sizeof sections[0]));
            const auto code = [&](uint32_t rva, void* to, DWORD count) {
                for (const auto& s : sections)
                    if (rva >= s.VirtualAddress && rva + count <= s.VirtualAddress + s.SizeOfRawData) return at(static_cast<uint64_t>(s.PointerToRawData) + rva - s.VirtualAddress, to, count) != FALSE;
                return false;
            };
            uint8_t handler[3] = {}, now[16] = {}, update = 0;
            int32_t distance = 0;
            check("game file: the three bytes", code(kPatch, handler, 3) && !std::memcmp(handler, "\x41\xB0\x01", 3));
            for (const uint32_t round : kRound) check("game file: what is round them", code(round, now, 16) && image::fits(image::rowOf(round)->build[0].first, now));
            std::memcpy(&distance, now + 1, 4);  // the last of them is the call
            check("game file: the call leads to the game's routine", static_cast<int64_t>(kPatch) + 8 + distance == 0x2370EB0);
            check("game file: no detour at the update", code(kUpdate, &update, 1) && update != 0xE9);
        }
    }
    CloseHandle(file);
}

}  // namespace

int main(int argc, char** argv) {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    g_at = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
    if (!g_at) return std::puts("no room for the made-up image"), 1;
    g_table.gameBase = g_at, g_table.gameSize = kImageSize;
    for (const uint32_t rva : {kForced, kOverridden, kSeason, kTypes, kTypeCount, kFacts, kMission, kActivity, kPresets, kPatch - 16, 0x3E950FFu, kUpdate}) commit(rva & ~15u, 48);
    for (std::size_t i = 0; i < image::kLinkCount; ++i) commit(image::kLinks[i].build[0].rva, 16);
    names();
    rules();
    following();
    story();
    lettingGo();
    holds();
    handsOff();
    notPossible();
    threeBytes();
    ownWeather();
    setting();
    lending();
    raining();
    others();
    if (argc > 1) inLanguages(argv[1]), atTheEnd(argv[1]);
    else std::puts("not run: the languages and the end of the menu (the folder of the source is the argument)");
    realGame();
    weather::startAnew();
    return vtest::finish("weathertest");
}
