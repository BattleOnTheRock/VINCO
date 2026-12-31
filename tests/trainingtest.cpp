// Training: the rules, the file of what is frozen, the search for the values in a made-up block of the story's script machine, setting
// with everything that follows a level, and freezing. The game is made up: a few pages of its image, 2 MB of memory, its natives.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../menu/features/training.h"
#include "../menu/game/image.h"
#include "../menu/game/ledger.h"
#include "../menu/game/story_memory.h"
#include "../menu/host.h"
#include "../menu/lang.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/temp_folder.h"

namespace train = vinco::training;
namespace story = vinco::story;
using train::kCardio;
using train::kFocus;
using train::kStrength;
using train::Value;
using vinco::Outcome;

namespace {

constexpr std::size_t kImage = 0xABD0000, kBlock = 0x200000;
constexpr Entity kYou{1, 0x100}, kOther{2, 0x200};  // another body: after a load or a switch of characters
constexpr int kIds[2] = {0, 7};  // a character's number may well be 0
constexpr uint32_t kScopes[2] = {0x25350E5C, 0xB3634B85}, kCharacters[2] = {0x072B3FF4, 0xD058819F};
constexpr uint32_t kStatSkill[3] = {0xBA36579A, 0x151FA137, 0xE391E9E5};

VincoHook g_table;
uint8_t* g_image = nullptr;

struct World {
    uint64_t now = 1000;
    Ped you = kYou;
    int played = 0;
    bool loading = false, switching = false, dark = false, saving = false;
    std::string notes, log, copyFails;
    int copies = 0;
    std::filesystem::path folder;
    bool writes = true;
    std::map<std::pair<int, int>, int> body;                   // {id, attribute}
    std::map<int, int> rank;                                   // attribute of the ped
    std::map<std::pair<uint32_t, uint32_t>, int> stats;        // {skill, scope}
    int statSets = 0, bodySets = 0;
    uint64_t faultIn = 0;                                      // this native faults
    bool noIds = false;
    std::function<void()> onStat;
} g;

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t* fault) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    if (id == g.faultIn) {
        if (fault) *fault = 0xC0000005u;
        return VINCO_CALL_FAULT;
    }
    const auto stat = [&] {
        struct { uint32_t group, value, scope; int32_t last; } s;
        std::memcpy(&s, reinterpret_cast<const void*>(c[0]), sizeof s);
        return s.group == 0x29BF0DEE && s.last == -1 && c[0] % 16 == 0 ? g.stats.find({s.value, s.scope}) : g.stats.end();
    };
    switch (id) {
    case 0x6F9A64F38E2B40A7ull: r[0] = g.loading; break;
    case 0xAD6886E212DF34E0ull: r[0] = g.switching; break;
    case 0x20D007B80AB8D37Full: r[0] = g.dark; break;
    case 0xE368BC003B701E68ull: r[0] = stat() != g.stats.end(); break;
    case 0x37FD10C1898043D5ull:
        if (const auto it = stat(); it != g.stats.end()) std::memcpy(reinterpret_cast<void*>(c[1]), &it->second, 4), r[0] = 1;
        break;
    case 0x6A19A1115B220A20ull:
        if (const auto it = stat(); it != g.stats.end()) it->second = static_cast<int>(c[1]), ++g.statSets, r[0] = 1;
        if (g.onStat) g.onStat();
        break;
    case 0x0CDE8ACB5D22736Dull: {
        const int number = g.noIds ? -1 : static_cast<uint32_t>(c[0]) == kCharacters[0] ? kIds[0] : static_cast<uint32_t>(c[0]) == kCharacters[1] ? kIds[1] : -1;
        r[0] = static_cast<uint32_t>(number);
        break;
    }
    case 0x5BEA2E0B99571F5Aull: r[0] = static_cast<uint32_t>(g.body[{static_cast<int>(c[0]), static_cast<int>(c[1])}]); break;
    case 0xC9441974E6FA0BD7ull: g.body[{static_cast<int>(c[0]), static_cast<int>(c[1])}] = static_cast<int>(c[2]), ++g.bodySets; break;
    case 0xA2B82B1AA25ED1FDull: g.rank[static_cast<int>(c[2])] = static_cast<int>(c[3]); break;  // the ped takes two cells
    default: return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}

// ---- The made-up memory -----------------------------------------------------------------------------------------------
struct Memory {
    uint8_t* block = nullptr;
    std::size_t size = kBlock;
    Memory(std::size_t bytes = kBlock) : size(bytes) { block = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)); }
    ~Memory() { VirtualFree(block, 0, MEM_RELEASE); }
    Memory(const Memory&) = delete;
    Memory& operator=(const Memory&) = delete;
    uint64_t at(std::size_t offset) const { return reinterpret_cast<uint64_t>(block + offset); }
    template <class T>
    void set(std::size_t offset, const T& v) { std::memcpy(block + offset, &v, sizeof v); }
    void use() const {
        const uint64_t a = at(0), s = size;
        std::memcpy(g_image + 0xABCE178, &a, 8), std::memcpy(g_image + 0xABCE1B0, &s, 8);
    }
    story::Map map(uint32_t count, uint32_t room) const { return {reinterpret_cast<uint64_t>(g_image + 0xABC4750), count, room, 24, 0, 0}; }
    void owner(int person, std::size_t offset, std::size_t physique) {
        set(offset + 0x0C, kCharacters[person]), set(offset + 0x10, person), set(offset + 0x14, kScopes[person]), set(offset + 0x50, at(physique));
    }
    void entry(int person, std::size_t mapAt, uint32_t index, std::size_t ownerAt) {
        set(mapAt + 40 + index * 24, story::Entry{index, kCharacters[person], at(ownerAt)});
    }
    train::Record record(std::size_t physique) const {
        train::Record r;
        std::memcpy(&r, block + physique + 8, sizeof r);
        return r;
    }
};
train::Record profile(int person) {
    train::Record r{};
    r.character = kCharacters[person], r.weight = 1, r.weightPoints = 12, r.weightChange = 0.25f, r.stamp = 77;
    r.strength = person ? Value{1, 30, 2} : Value{2, 50, 1}, r.cardio = {1, 100, 3}, r.focusLevel = 0, r.focusPoints = 50;
    r.build = train::buildFor(r.strength.level, r.weight);
    return r;
}
constexpr std::size_t kMap = 0x123450, kOwner[2] = {0x8000, 0x9000}, kBody[2] = {0x1A0000, 0x1B0010};
void fill(Memory& m, std::size_t mapAt = kMap) {
    m.set(mapAt, m.map(2, 8));
    for (int p = 0; p < 2; ++p) m.owner(p, kOwner[p], kBody[p]), m.entry(p, mapAt, p ? 5 : 0, kOwner[p]), m.set(kBody[p] + 8, profile(p));
}

void fresh() {
    const auto folder = g.folder;
    g = World{};
    g.folder = folder;
    for (int p = 0; p < 2; ++p) {
        g.body[{kIds[p], 29}] = 60, g.body[{kIds[p], 30}] = 200, g.body[{kIds[p], 31}] = 75;
        for (int s = 0; s < 3; ++s) g.stats[{kStatSkill[s], kScopes[p]}] = 1;
    }
    std::error_code e;
    std::filesystem::remove(folder / L"VINCO_Training.ini", e);
    train::startAnew(), vinco::image::startAnew();
}
void ticks(int n, uint64_t step = 16) {
    for (int i = 0; i < n; ++i) g.now += step, train::tick(g.now);
}
void put(const std::string& text) { std::ofstream(g.folder / L"VINCO_Training.ini", std::ios::binary) << text; }
std::string file() {
    std::ifstream in(g.folder / L"VINCO_Training.ini", std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void choose(int person, int skill) {
    train::rows().who = person, train::rows().skill = skill;
    train::refresh(g.now);
}
bool said(const char* text) { return g.notes.find(text) != std::string::npos; }
bool logged(const char* text) { return g.log.find(text) != std::string::npos; }
std::string show(const Value& v) { return std::to_string(v.level) + "," + std::to_string(v.points) + "," + std::to_string(v.workouts); }

// ---- The rules --------------------------------------------------------------------------------------------------------
void rules() {
    check("limits: level 3 for all, 4 only for Lucia's strength", train::highest(0, kStrength) == 3 && train::highest(1, kStrength) == 4 && train::highest(1, kCardio) == 3 && train::highest(1, kFocus) == 3);
    check("limits: values", train::within(0, kStrength, {3, 100, 3}) && !train::within(0, kStrength, {4, 0, 0}) && train::within(1, kStrength, {4, 0, 0}) && !train::within(1, kCardio, {4, 0, 0}) &&
                                !train::within(0, kCardio, {-1, 0, 0}) && !train::within(0, kCardio, {1, 0, 4}) && !train::within(0, kFocus, {1, 0, 1}) && !train::within(0, kCardio, {1, 2000000, 0}) &&
                                !train::within(2, kCardio, {1, 0, 0}) && !train::within(0, 3, {1, 0, 0}));
    train::Record r = profile(0);
    check("limits: a usual record", train::within(0, r));
    const auto with = [&](auto change) { train::Record c = profile(0); change(c); return train::within(0, c); };
    check("limits: a record with a level 7", !with([](train::Record& c) { c.cardio.level = 7; }) && !with([](train::Record& c) { c.focusLevel = 7; }));
    check("limits: build", with([](train::Record& c) { c.build = 15; }) && !with([](train::Record& c) { c.build = 16; }) && !with([](train::Record& c) { c.build = -1; }));
    r = profile(1), r.build = 19;
    check("limits: Lucia's build may be 19", train::within(1, r));
    check("limits: weight and its change", !with([](train::Record& c) { c.weight = 4; }) && !with([](train::Record& c) { c.weightChange = NAN; }));
    check("build: 4 a level and the weight, at most 16", train::buildFor(0, 0) == 0 && train::buildFor(2, 1) == 9 && train::buildFor(3, 3) == 15 && train::buildFor(4, 3) == 16);
    check("muscles by level", train::musclesFor(1, 0) == 40 && train::musclesFor(1, 1) == 60 && train::musclesFor(1, 2) == 80 && train::musclesFor(1, 3) == 90 && train::musclesFor(1, 4) == 100 &&
                                  train::musclesFor(0, 3) == 100 && train::musclesFor(0, 2) == 80);
    check("reward: 10 a level, from 1 to 1,000", train::rewarded(75, 2) == 95 && train::rewarded(95, -2) == 75 && train::rewarded(15, -3) == 1 && train::rewarded(990, 3) == 1000 && train::rewarded(200, 0) == 200);

    const train::Frozen f = train::readFrozen("\xEF\xBB\xBF# note\r\njason.strength=3,50,1\r\n lucia.strength = 4 , 0 , 0 \nJASON.CARDIO=2,0,0\nlucia.cardio=4,0,0\njason.focus=1,5\nlucia.focus=1,5,1\n"
                                              "jason.focus=x,1,0\nbob.focus=1,1,0\nnothing\n=1,2,3\njason.cardio2=1,1,1\n");
    check("file: good lines", f.of[0][kStrength].on && f.of[0][kStrength].value == Value{3, 50, 1} && f.of[1][kStrength].on && f.of[1][kStrength].value.level == 4 && f.of[0][kCardio].on && f.of[0][kCardio].value.level == 2);
    check("file: bad lines are left out", !f.of[1][kCardio].on && !f.of[0][kFocus].on && !f.of[1][kFocus].on);
    const std::string text = train::writeFrozen(f);
    check("file: written as it is read", text == "# VINCO training freezes: who.skill=level,points,workouts (level counts from 0)\njason.strength=3,50,1\njason.cardio=2,0,0\nlucia.strength=4,0,0\n", text);
    check("file: nothing frozen", !train::readFrozen("").any(0) && !train::readFrozen("").any(1) && f.any(0) && f.any(1));

    train::Patience p;
    const auto again = [](train::Patience& of, uint64_t now) { return of.enough(now) || (of.putBack(now), false); };  // true: it rests
    check("patience: three times in a minute", !again(p, 10) && !again(p, 20) && !again(p, 30) && p.may(30));
    check("patience: then a minute of rest", again(p, 40) && !p.may(41) && !p.may(60039) && p.may(60040) && !again(p, 60040));
    train::Patience slow;
    bool rests = false;
    for (int i = 0; i < 10; ++i) rests = again(slow, 1 + 30000ull * i) || rests;
    check("patience: once in half a minute goes on for ever", !rests);
}

// ---- The search -------------------------------------------------------------------------------------------------------
bool fits(int person, const void* bytes) {
    train::Record r;
    std::memcpy(&r, bytes, sizeof r);
    return r.character == kCharacters[person] && train::within(person, r);
}
struct Search {
    story::Finder f{{0x50, 8, 56, fits}};
    uint64_t now = 100000;
    int run(int most = 100, unsigned people = 3) {  // ticks until everybody is there for certain
        for (int i = 1; i <= most; ++i) {
            const auto s = f.tick(now += 16, people);
            if (s == story::Finder::State::ready && f.sure()) return i;
        }
        return 0;
    }
};
void searching() {
    using State = story::Finder::State;
    {
        Memory m;
        fill(m), m.use();
        Search s;
        check("search: 2 MB take two ticks", s.run() == 2);
        check("search: both records", s.f.record(0) == m.at(kBody[0] + 8) && s.f.record(1) == m.at(kBody[1] + 8));
        check("search: nobody else", !s.f.record(2) && !s.f.record(-1));
        check("search: told where", s.f.news().find("person 1 found: map +0x123450, entry 5") != std::string::npos);
        // things are moved: the owner's pointer leads elsewhere, the old record stays as it was
        m.set(0x150008, profile(0)), m.set(kOwner[0] + 0x50, m.at(0x150000));
        check("chain: the record has moved", s.f.record(0) == m.at(0x150008));
        // the map itself has gone
        fill(m, 0x60000), m.set(kMap, uint64_t{0});
        check("chain: the map has gone, nobody is found through the old place", !s.f.record(0) && !s.f.record(1));
        check("search: rests two seconds, then looks again", s.f.tick(s.now += 16, 3) == State::resting && s.run(300) > 100 && s.f.record(0));
        s.f.forget();
        check("forget: nobody", !s.f.record(0) && !s.f.sure() && !s.f.knows());
        s.f.tick(s.now += 16, 3);
        check("hint: there at once from where it was, but not for certain", s.f.record(0) && s.f.record(1) && !s.f.sure());
        check("hint: confirmed by the whole search", s.run() == 1 && s.f.sure());
    }
    {
        Memory m, n;
        fill(m), m.use();
        Search s;
        s.run();
        fill(n), n.use();
        check("block moved: the old one counts no more", !s.f.record(0));
        check("block moved: found in the new one", s.run() > 0 && s.f.record(0) == n.at(kBody[0] + 8));
        const uint64_t none = 0;
        std::memcpy(g_image + 0xABCE178, &none, 8);
        check("no block: nobody", !s.f.record(0) && s.f.tick(s.now += 16, 3) == State::resting && !s.f.knows());
    }
    const auto spoiled = [](const char* what, auto change, bool first, bool second) {
        Memory m;
        fill(m), change(m), m.use();
        Search s;
        s.run(20);
        check(what, (s.f.record(0) != 0) == first && (s.f.record(1) != 0) == second);
    };
    spoiled("false: size of an entry", [](Memory& m) { auto h = m.map(2, 8); h.entrySize = 32, m.set(kMap, h); }, false, false);
    spoiled("false: more entries than room", [](Memory& m) { m.set(kMap, m.map(9, 8)); }, false, false);
    spoiled("false: room for 257", [](Memory& m) { m.set(kMap, m.map(2, 257)); }, false, false);
    spoiled("false: no entries", [](Memory& m) { m.set(kMap, m.map(0, 8)); }, false, false);
    spoiled("false: a small map with other things in front of the right one", [](Memory& m) { auto h = m.map(2, 8); h.entrySize = 16, m.set(0x1000, h), m.set(0x2000, m.map(1, 1)); }, true, true);
    spoiled("false: owner with the wrong scope", [](Memory& m) { m.set(kOwner[0] + 0x14, 0x11111111u); }, false, true);
    spoiled("false: owner with the wrong number", [](Memory& m) { m.set(kOwner[1] + 0x10, 0); }, true, false);
    spoiled("false: owner of somebody else", [](Memory& m) { m.set(kOwner[1] + 0x0C, 5u); }, true, false);
    spoiled("false: record of somebody else", [](Memory& m) { m.set(kBody[1] + 8, 5u); }, true, false);
    spoiled("false: a level 7", [](Memory& m) { m.set(kBody[0] + 8 + 32, 7); }, false, true);
    spoiled("false: a pointer to nowhere", [](Memory& m) { m.set(kOwner[0] + 0x50, uint64_t{0x7FF000000000}); }, false, true);
    spoiled("false: an owner that is nowhere", [](Memory& m) { m.set(kMap + 40 + 16, uint64_t{0x7FF000000000}); }, false, true);
    static struct { uint64_t head; train::Record record; } outside;
    outside.record = profile(0);
    spoiled("false: a record outside of the block", [](Memory& m) { m.set(kOwner[0] + 0x50, reinterpret_cast<uint64_t>(&outside)); }, false, true);
    spoiled("twice: two maps, two records of Jason: neither", [](Memory& m) {
        m.set(0x40000, m.map(1, 4)), m.entry(0, 0x40000, 1, 0xA000), m.owner(0, 0xA000, 0xB000), m.set(0xB008, profile(0));
    }, false, true);
    // The same for longer than one pass. The first one finds Lucia and with her a hint, and in the hinted map stands Jason, too.
    const auto twin = [](Memory& m) { m.set(0x40000, m.map(1, 4)), m.entry(0, 0x40000, 1, 0xA000), m.owner(0, 0xA000, 0xB000), m.set(0xB008, profile(0)); };
    {
        Memory m;
        fill(m), twin(m), m.use();
        Search s;
        int passes = 0, given = 0, lucia = 0;
        bool was = false;
        for (int i = 0; i < 6000; ++i) {
            s.f.tick(s.now += 16, 3);
            passes += s.f.passing() && !was, was = s.f.passing();
            given += s.f.record(0) != 0, lucia += s.f.sure() && s.f.record(1);
        }
        check("twice: not used in any later pass either", passes >= 5 && !given, std::to_string(passes) + " passes, given " + std::to_string(given) + " times");
        check("twice: the other lead is there for certain between the passes", lucia > 5900, std::to_string(lucia));
        m.set(0x40000, uint64_t{0});
        check("twice no longer: he is there", s.run(2000) && s.f.record(0) == m.at(kBody[0] + 8));
        // after a load the hint may be read again, but not written before the search has ended
        twin(m), s.f.forget(), s.f.tick(s.now += 16, 3);
        check("twice after a load: the hint is not certain", s.f.passing() && !s.f.sure());
        for (int i = 0; i < 5; ++i) s.f.tick(s.now += 16, 3);
        check("twice after a load: then nobody", !s.f.passing() && s.f.sure() && !s.f.record(0) && s.f.record(1));
    }
    {   // the first pass was all right, then the machine puts its things elsewhere: nothing is certain before the next one has ended
        Memory m(8u << 20);
        fill(m), m.use();
        Search s;
        const bool found = s.run() > 0;
        m.set(kMap + 40, story::Entry{0, 0, 0}), m.owner(0, 0xC000, 0xD000), m.set(0xD008, profile(0)), m.entry(0, kMap, 3, 0xC000);
        m.set(0x700000, m.map(1, 4)), m.owner(0, 0xA000, 0xB000), m.set(0xB008, profile(0)), m.entry(0, 0x700000, 1, 0xA000);
        check("moved: he is not where he was", found && !s.f.record(0) && s.f.record(1));
        s.f.hurry(s.now);
        int early = 0, during = 0;
        for (int i = 0; i < 1000; ++i) {
            s.f.tick(s.now += 16, 3);
            during += s.f.passing(), early += s.f.passing() && s.f.sure();
            early += s.f.sure() && s.f.record(0) != 0;
        }
        check("moved: nothing is certain while the search goes on, and he is there twice", during >= 7 && !early, std::to_string(during) + ", " + std::to_string(early));
    }
    spoiled("twice: two maps, the same record: he is there", [](Memory& m) { m.set(0x40000, m.map(1, 4)), m.entry(0, 0x40000, 1, kOwner[0]); }, true, true);
    spoiled("edge: a map at the very end of the block", [](Memory& m) { m.set(kBlock - 16, reinterpret_cast<uint64_t>(g_image + 0xABC4750)); }, true, true);
    {
        Memory m;
        fill(m), m.use();
        DWORD was = 0;
        VirtualProtect(m.block + 0x100000, 0x1000, PAGE_READONLY, &was);
        Search s;
        check("pages: one that cannot be written, the block is not used", !s.run(400) && !s.f.record(0) && s.f.news().find("cannot be used") != std::string::npos);
    }
    {
        Memory m(0x800);  // the page is there, the size says too little
        m.use();
        Search s;
        check("block: too small", !s.run(5) && !s.f.knows());
    }
    {
        Memory m(5 << 20);
        fill(m, 0x4F0000), m.use();
        Search s;
        check("search: 1 MB a tick", s.run() == 5);
    }
    {
        Memory m;
        for (std::size_t i = 0; i < 0x4000; ++i) m.set(0x20000 + i * 8, reinterpret_cast<uint64_t>(g_image + 0xABC4750));
        fill(m), m.use();
        Search s;
        const int n = s.run();
        check("search: 16,384 false maps are spread over ticks", n >= 5 && s.f.record(0), std::to_string(n));
    }
    {
        Memory m;
        m.use();
        Search s;
        int passes = 0;
        bool was = false;
        std::vector<uint64_t> begins;
        for (int i = 0; i < 6000; ++i) {
            s.f.tick(s.now += 16, 1);
            if (s.f.passing() && !was) ++passes, begins.push_back(s.now);
            was = s.f.passing();
        }
        std::string apart;
        for (std::size_t i = 1; i < begins.size(); ++i) apart += std::to_string((begins[i] - begins[i - 1] + 500) / 1000) + " ";
        check("not there: again after 2, 4, 8, 16, 30 s", apart.rfind("2 4 8 16 30 ", 0) == 0, apart);
        s.f.hurry(s.now);
        s.f.tick(s.now += 16, 1);
        check("not there: a row asks, no long rest", s.f.passing());
    }
}

// ---- Setting ----------------------------------------------------------------------------------------------------------
void setting() {
    Memory m;
    fill(m), m.use(), fresh();
    ticks(1);
    check("rows: on whoever you play", train::who() == 0 && train::names().size() == 2);
    g.played = 1, train::startAnew(), ticks(1);
    check("rows: on Lucia when you play her", train::who() == 1);
    // the menu puts the saved skill back, perhaps before it is known whom you play
    train::startAnew(), train::rows().skill = 1, train::refresh(g.now), ticks(1);
    check("rows: a skill put back at the start chooses nobody", train::who() == 1);
    choose(0, 1), ticks(3);
    check("rows: the other lead, once chosen, stays", train::who() == 0);
    train::followYou(), ticks(1);
    check("rows: after a reset on whoever you play again", train::who() == 1 && train::rows().skill == 1);
    choose(0, 0);
    check("low: the question names him", train::lowQuestion() == "Set Jason's strength, cardio and focus back to level 1? Max health and stamina drop with it.", train::lowQuestion());
    choose(1, 1);
    check("low: and warns of what nothing brings back", train::lowQuestion() == "Set Lucia's strength back to level 1? Max health drops with it. If her strength is at level 5: nothing brings that level back.", train::lowQuestion());
    choose(1, 1 + kCardio);
    check("low: cardio", train::lowQuestion() == "Set Lucia's cardio back to level 1? Max stamina drops with it.", train::lowQuestion());
    choose(1, 1 + kFocus);
    check("low: focus", train::lowQuestion() == "Set Lucia's focus back to level 1?", train::lowQuestion());
    fresh();
    ticks(3);
    check("idle: nothing is searched while nobody asks", !logged("found"));

    choose(1, 1 + kCardio);
    vinco::Answer a = train::setLevel(3, g.now);
    check("set: looks first", a.outcome == Outcome::waiting && a.text == "Training: looking for Lucia's values (a second or two)", a.text);
    ticks(3);
    train::Record r = m.record(kBody[1]);
    check("set: Lucia's cardio 1 -> 3", r.cardio == Value{3, 0, 0} && said("Lucia: cardio at level 4  \xC2\xB7  max stamina +20"), g.notes);
    check("set: nothing else in the record", r.strength == profile(1).strength && r.build == profile(1).build && r.focusLevel == 0 && r.focusPoints == 50 && r.stamp == 77);
    check("set: stamina 75 -> 95", g.body[{kIds[1], 31}] == 95 && g.body[{kIds[1], 30}] == 200 && g.body[{kIds[1], 29}] == 60);
    check("set: the statistic", g.stats[{kStatSkill[kCardio], kScopes[1]}] == 3 && g.statSets == 1);
    check("set: she is not the one you play", g.rank.empty());
    check("set: the saves were copied first", g.copies == 1);
    a = train::setLevel(3, g.now);
    check("set: twice the same changes nothing", a.outcome == Outcome::nothing && a.text == "Lucia: already there" && g.body[{kIds[1], 31}] == 95, a.text);

    choose(0, 0);
    a = train::setLevel(3, g.now);
    r = m.record(kBody[0]);
    check("set: all three at once, known already", a.ok() && a.text == "Jason: strength, cardio and focus at level 4  \xC2\xB7  max health +10  \xC2\xB7  max stamina +20", a.text);
    check("set: Jason", r.strength == Value{3, 0, 0} && r.cardio == Value{3, 0, 0} && r.focusLevel == 3 && r.focusPoints == 0 && r.build == 13);
    check("set: muscles, for him also on the ped", g.body[{kIds[0], 29}] == 100 && g.rank[29] == 100 && g.rank[30] == 210 && g.rank[31] == 95);
    a = train::setLevel(0, g.now);
    check("set: low", a.text == "Jason: strength, cardio and focus at level 1  \xC2\xB7  max health -30  \xC2\xB7  max stamina -30" && g.body[{kIds[0], 30}] == 180 && g.body[{kIds[0], 29}] == 40, a.text);
    check("set: progress only, no reward", train::setOne(0, kCardio, {0, 40, 1}).ok() && g.body[{kIds[0], 31}] == 65 && m.record(kBody[0]).cardio == Value{0, 40, 1});
    train::Record read;
    check("read: as it is", train::read(0, read) && read.cardio.points == 40 && !train::read(2, read) && train::bodyValue(0, 31) == 65);
    check("text: counted as the phone does", train::text(1) == "Lucia: strength 2  \xC2\xB7  cardio 4  \xC2\xB7  focus 1", train::text(1));
    check("set: outside of the limits", train::setOne(0, kStrength, {4, 0, 0}).outcome == Outcome::refused && train::setOne(0, kFocus, {1, 0, 1}).outcome == Outcome::refused);

    // Lucia's special level
    auto special = profile(1);
    special.strength = {4, 10, 0}, special.build = 16;
    m.set(kBody[1] + 8, special);
    choose(1, 1);
    a = train::setLevel(3, g.now);
    check("special level: Set max leaves it", a.text == "Lucia: already there" && m.record(kBody[1]).strength == Value{4, 10, 0}, a.text);
    choose(1, 0);
    a = train::setLevel(3, g.now);
    check("special level: the others rise", a.text == "Lucia: cardio and focus at level 4  \xC2\xB7  strength stays at level 5  \xC2\xB7  max stamina +20" && m.record(kBody[1]).strength.level == 4, a.text);
    choose(1, 1);
    for (int level : {0, 1, 2}) {
        a = train::setLevel(level, g.now);
        check("special level: Set this level leaves it and says so", a.outcome == Outcome::nothing && a.text == "Lucia: strength stays at level 5 - only 'Set low' takes it away, for good" && m.record(kBody[1]).strength == Value{4, 10, 0} && m.record(kBody[1]).build == 16, a.text);
    }
    choose(1, 0);
    a = train::setLevel(1, g.now);
    check("special level: Set this level changes the others", a.ok() && a.text.find("Lucia: cardio and focus at level 2  \xC2\xB7  strength stays at level 5") == 0 && m.record(kBody[1]).strength.level == 4 && m.record(kBody[1]).cardio.level == 1, a.text);
    choose(1, 1);
    a = train::setLevel(0, g.now, true);
    check("special level: Set low is a word", a.ok() && m.record(kBody[1]).strength.level == 0 && m.record(kBody[1]).build == 1);
    check("special level: nothing of ours brings it back", train::setOne(1, kStrength, {4, 0, 0}).outcome == Outcome::refused && m.record(kBody[1]).strength.level == 0);

    // what stands in the way
    fresh(), fill(m), choose(0, 0);
    g.copyFails = "save backup failed (no room) - nothing changed";
    train::setLevel(3, g.now), ticks(3);
    check("no copy of the saves: nothing is written", said("Training: save backup failed (no room) - nothing changed") && m.record(kBody[0]).strength == profile(0).strength && !g.statSets && !g.bodySets, g.notes);
    fresh(), fill(m), choose(0, 1);
    g.saving = true;
    train::setLevel(3, g.now), ticks(10);
    check("the game saves: it waits", m.record(kBody[0]).strength == profile(0).strength);
    g.saving = false, ticks(1);
    check("the game has saved: written", m.record(kBody[0]).strength.level == 3);
    fresh(), fill(m), choose(0, 1);
    g.loading = true;
    train::setLevel(3, g.now), ticks(10);
    check("a load: nothing is read", !logged("found") && m.record(kBody[0]).strength == profile(0).strength);
    g.loading = false, g.dark = true, ticks(10);
    check("a dark screen: nothing either", !logged("found"));
    g.dark = false, g.switching = true, ticks(10);
    check("another character: nothing either", !logged("found"));
    g.switching = false, g.you = {}, ticks(10);
    check("no body: nothing either", !logged("found"));
    g.you = kYou, ticks(5);
    check("then it is done", m.record(kBody[0]).strength.level == 3);
    fresh(), choose(0, 1);
    Memory empty;
    empty.use();
    train::setLevel(3, g.now), ticks(900);
    check("not there: said after 15 s, not before", !said("not found"));
    ticks(100);
    check("not there: said once", said("Training: the values were not found - play as that character, then try again"));
    m.use();

    fresh(), fill(m), choose(0, 1);
    g_table.gameBuild = 5;
    a = train::setLevel(3, g.now);
    check("another build: said, nothing done", a.outcome == Outcome::notHere && a.text == "Training: needs game build 1.0.2.1", a.text);
    ticks(5);
    check("another build: nothing in the log", g.log.empty(), g.log);
    g_table.gameBuild = 1794606036u;

    fresh(), fill(m), choose(0, 1);
    g.body[{kIds[0], 30}] = 0;
    train::setLevel(3, g.now), ticks(3);
    check("health that cannot be read is left alone", m.record(kBody[0]).strength.level == 3 && g.body[{kIds[0], 30}] == 0 && logged("max health left alone"));
    fresh(), fill(m), choose(0, 1), g.noIds = true;
    train::setLevel(3, g.now), ticks(3);
    check("no number for the character: only the ped's muscles", m.record(kBody[0]).strength.level == 3 && !g.bodySets && g.rank[29] == 100 && !g.rank.count(30));
    fresh(), fill(m), choose(0, 1), g.stats.clear();
    train::setLevel(3, g.now), ticks(3);
    check("no such statistic: nothing set", !g.statSets && logged("no statistic") && m.record(kBody[0]).strength.level == 3);

    fresh(), fill(m), choose(0, 0), g.faultIn = 0x6A19A1115B220A20ull;
    train::setLevel(3, g.now), ticks(3);
    check("a fault in the game: off for this session, said once", said("Training: switched off for this session") && g.notes.find("switched off") == g.notes.rfind("switched off") && logged("0xC0000005"), g.notes);
    a = train::setLevel(2, g.now);
    check("a fault in the game: the rows say so", a.outcome == Outcome::fault && m.record(kBody[0]).cardio.level == 1);

    // Jason is there twice, with two records: neither is written, however long somebody asks
    {
        const auto untouched = [](const Memory& t) {
            const train::Record a = t.record(kBody[0]), b = t.record(0xB000), was = profile(0);
            return !std::memcmp(&a, &was, sizeof was) && !std::memcmp(&b, &was, sizeof was) && !g.statSets && !g.bodySets && g.body[{kIds[0], 31}] == 75;
        };
        const auto twins = [](Memory& t) {
            fill(t), t.set(0x40000, t.map(1, 4)), t.entry(0, 0x40000, 1, 0xA000), t.owner(0, 0xA000, 0xB000), t.set(0xB008, profile(0));
        };
        Memory two;
        twins(two), two.use(), fresh(), choose(0, 1 + kCardio);
        for (int level : {3, 0, 2}) train::setLevel(level, g.now, true);
        ticks(1100);
        check("there twice: no row writes him", untouched(two) && logged("person 0 is there twice"), g.notes + g.log);
        check("there twice: said after 15 s", said("Training: the values were not found - play as that character, then try again"), g.notes);
        train::rows().frozen = true, train::freeze(true, g.now), ticks(1100);
        check("there twice: nothing is frozen, the switch goes back", !train::frozenNow().any(0) && !train::rows().frozen && file().empty());
        fresh(), put("jason.cardio=3,0,0\nlucia.cardio=1,100,3\n"), ticks(6000);
        check("there twice: a freeze does not write him", untouched(two), g.log);
        two.set(kBody[1] + 8 + 32, Value{1, 5, 0}), ticks(200);
        check("there twice: the other lead is put back all the same", two.record(kBody[1]).cardio == Value{1, 100, 3}, show(two.record(kBody[1]).cardio));

        // known once, then the machine rearranges its map and he is there twice
        Memory large(8u << 20);
        fill(large), large.use(), fresh(), choose(0, 1 + kCardio);
        train::whenFound(0, [] {}, g.now), ticks(400);
        large.set(kMap + 40, story::Entry{0, 0, 0}), large.set(kBody[0] + 8, profile(0));
        large.owner(0, 0xA000, 0xB000), large.set(0xB008, profile(0)), large.entry(0, kMap, 3, 0xA000);
        large.set(0x700000, large.map(1, 4)), large.owner(0, 0xC000, 0xD000), large.set(0xD008, profile(0)), large.entry(0, 0x700000, 1, 0xC000);
        train::setLevel(3, g.now), ticks(1100);
        check("there twice after the map changed: not written", untouched(large) && large.record(0xD000).cardio == profile(0).cardio && said("not found"), g.notes + g.log);
        m.use();
    }

    // the build cannot be written: strength lies in a page that can, the build in one that cannot
    fresh();
    Memory split;
    const std::size_t physique = 0x30000 - 28;  // the record begins 20 bytes before the page, strength exactly on it
    fill(split), split.set(kOwner[0] + 0x50, split.at(physique)), split.set(physique + 8, profile(0));
    split.use(), choose(0, 1);
    train::whenFound(0, [] {}, g.now), ticks(3);
    DWORD was = 0;
    VirtualProtect(split.block + 0x2F000, 0x1000, PAGE_READONLY, &was);
    a = train::setLevel(3, g.now);
    check("the build cannot be written: the level goes back", a.outcome == Outcome::failed && split.record(physique).strength == profile(0).strength && !g.statSets && !g.bodySets &&
                                                                  a.text == "Training: 1 value(s) could not be written - try again outside menus and cutscenes" && logged("level put back"), a.text);
    m.use();
}

// ---- Freezing ---------------------------------------------------------------------------------------------------------
void freezing() {
    Memory m;
    fill(m), m.use(), fresh(), choose(1, 1 + kCardio);
    train::rows().frozen = true;
    vinco::Answer a = train::freeze(true, g.now);
    check("freeze: looks first, the switch stays on meanwhile", a.outcome == Outcome::waiting && train::rows().frozen);
    train::tick(g.now += 16);
    check("freeze: still on while it is being looked for", train::rows().frozen && file().empty());
    ticks(3);
    check("freeze: said and kept", said("Lucia: cardio frozen at what it is now (kept after loads)") && file().find("lucia.cardio=1,100,3\n") != std::string::npos && train::rows().frozen, g.notes);
    check("freeze: the text", train::text(1) == "Lucia: strength 2  \xC2\xB7  cardio 2 (frozen)  \xC2\xB7  focus 1", train::text(1));
    choose(1, 0);
    check("freeze: all three are not frozen", !train::rows().frozen);
    choose(1, 1 + kCardio);
    check("freeze: cardio is", train::rows().frozen);

    m.set(kBody[1] + 8 + 32, Value{0, 80, 0}), g.body[{kIds[1], 31}] = 65, g.stats[{kStatSkill[kCardio], kScopes[1]}] = 0;
    ticks(70);
    check("frozen: put back within a second, stamina with it", m.record(kBody[1]).cardio == Value{1, 100, 3} && g.body[{kIds[1], 31}] == 75 && g.stats[{kStatSkill[kCardio], kScopes[1]}] == 1,
          show(m.record(kBody[1]).cardio));
    check("frozen: the saves were copied first", g.copies >= 1);
    for (int i = 0; i < 5; ++i) m.set(kBody[1] + 8 + 32, Value{1, 90 - i, 3}), ticks(70);
    check("frozen: progress goes back as often as it changes, one line in the log", m.record(kBody[1]).cardio.points == 100 && g.bodySets == 1 && g.log.find("points 90") == std::string::npos, g.log);
    for (int i = 0; i < 6; ++i) m.set(kBody[1] + 8 + 32, Value{0, 0, 0}), ticks(70);
    check("frozen: somebody else pulls at it: left alone after three times", m.record(kBody[1]).cardio.level == 0 && logged("left alone for a minute") && g.body[{kIds[1], 31}] <= 105);
    ticks(70, 900);
    check("frozen: after a minute once more", m.record(kBody[1]).cardio.level == 1);

    train::setLevel(2, g.now);
    check("frozen: setting a level moves it along", m.record(kBody[1]).cardio == Value{2, 0, 0} && file().find("lucia.cardio=2,0,0\n") != std::string::npos);
    ticks(130);
    check("frozen: and it stays", m.record(kBody[1]).cardio == Value{2, 0, 0});
    a = train::freeze(false, g.now);
    check("frozen no longer", a.text == "Lucia: cardio no longer frozen" && file().find("lucia") == std::string::npos && !train::rows().frozen, a.text);
    m.set(kBody[1] + 8 + 32, Value{0, 0, 0}), ticks(130);
    check("frozen no longer: left as the game has it", m.record(kBody[1]).cardio == Value{0, 0, 0});

    // after a start
    fresh(), fill(m), put("jason.strength=3,0,0\njason.cardio=9,0,0\n");
    ticks(1);
    check("start: the file is read, the switch follows the row", !train::rows().frozen);
    choose(0, 1);
    check("start: strength is frozen", train::rows().frozen);
    ticks(100);
    check("start: put back without a click", m.record(kBody[0]).strength == Value{3, 0, 0} && m.record(kBody[0]).cardio == profile(0).cardio && m.record(kBody[0]).build == 13);
    // a load: all is looked for anew, in another block
    Memory other;
    fill(other), g.loading = true, ticks(3), other.use(), g.loading = false, ticks(100);
    check("load: put back in the new story", other.record(kBody[0]).strength.level == 3);
    m.use();

    // Lucia's special level
    fresh(), fill(m), put("lucia.strength=4,0,0\n");
    ticks(150);
    check("special level: not given to a save that has not got it", m.record(kBody[1]).strength == profile(1).strength && logged("does not have yet") && g.log.find("does not have yet") == g.log.rfind("does not have yet"));
    auto special = profile(1);
    special.strength = {4, 0, 0}, special.build = 16;
    m.set(kBody[1] + 8, special), ticks(70);
    special.strength.level = 3, special.build = 12, m.set(kBody[1] + 8, special), ticks(70);
    check("special level: what the game took is put back", m.record(kBody[1]).strength.level == 4 && m.record(kBody[1]).build == 16);
    fresh(), fill(m), put("lucia.strength=2,0,0\n");
    special.strength = {4, 5, 0}, special.build = 16, m.set(kBody[1] + 8, special), ticks(130);
    check("special level: a lower freeze never takes it", m.record(kBody[1]).strength == Value{4, 5, 0} && file().find("lucia.strength=4,5,0") != std::string::npos);

    // the file
    fresh(), fill(m), put("jason.focus=2,0,0\n");
    HANDLE held = CreateFileW((g.folder / L"VINCO_Training.ini").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    choose(0, 2);
    a = train::freeze(true, g.now);
    check("file held by another program: said, nothing lost", a.text == "Training: VINCO_Training.ini cannot be read right now - try again" && !train::rows().frozen, a.text);
    CloseHandle(held);
    ticks(130);
    train::freeze(true, g.now), ticks(3);
    check("file free again: both are in it", file().find("jason.cardio=1,100,3\njason.focus=2,0,0\n") != std::string::npos, file());
    g.writes = false;
    a = train::freeze(false, g.now);
    check("file cannot be written: said", a.text == "Training: VINCO_Training.ini could not be written - after a restart it is frozen again", a.text);

    // off again while the values are still being looked for
    fresh(), fill(m), choose(1, 1 + kCardio);
    train::rows().frozen = true, a = train::freeze(true, g.now), ticks(1);
    check("off again: it still waits", a.outcome == Outcome::waiting && train::rows().frozen);
    train::rows().frozen = false, a = train::freeze(false, g.now);
    check("off again: said", a.text == "Lucia: cardio no longer frozen" && !train::rows().frozen, a.text);
    ticks(130);
    check("off again: it stays off", !train::rows().frozen && !train::frozenNow().any(1) && !said("frozen at what it is now") && file().find("lucia") == std::string::npos, g.notes + file());
    fresh(), fill(m), choose(0, 0), g.loading = true;
    train::freeze(true, g.now), ticks(100), train::freeze(false, g.now), ticks(100), g.loading = false, ticks(130);
    check("off again: behind a loading screen too", !train::frozenNow().any(0) && !train::rows().frozen);
    fresh(), fill(m), choose(0, 0), g.loading = true;
    train::freeze(true, g.now), choose(0, 1 + kCardio);
    check("off again: the switch shows the freeze that waits", train::rows().frozen);
    train::freeze(false, g.now);
    check("off again: one of three", !train::rows().frozen);
    choose(1, 1 + kCardio), train::freeze(false, g.now), g.loading = false, ticks(5);  // the other lead's is another matter
    check("off again: the other two are frozen", said("Jason: strength and focus frozen at what it is now (kept after loads)") && train::frozenNow().of[0][kStrength].on && train::frozenNow().of[0][kFocus].on && !train::frozenNow().of[0][kCardio].on, g.notes);

    // what is frozen cannot be written
    fresh(), fill(m), put("jason.cardio=3,0,0\njason.focus=2,0,0\n"), g.copyFails = "save backup failed (no room) - nothing changed";
    ticks(1200);
    check("not put back: the log says why, what was asked and what is there", m.record(kBody[0]).cardio == profile(0).cardio &&
              logged("Jason cardio: frozen at level 3, points 0, workouts 0, is level 1, points 100, workouts 3: not put back, try 1: save backup failed (no room) - nothing changed; again in 5 s") && logged("try 2") && !logged("times in a minute"), g.log);
    check("not put back: the player hears it once", said("Training: Jason's cardio is frozen, but could not be put back: save backup failed (no room) - nothing changed") && g.notes.find("could not be put back") == g.notes.rfind("could not be put back"), g.notes);
    g.copyFails.clear(), ticks(2600);
    check("not put back: tried again until it works", m.record(kBody[0]).cardio == Value{3, 0, 0} && m.record(kBody[0]).focusLevel == 2, show(m.record(kBody[0]).cardio));
    {
        const std::size_t physique = 0x30000 - 40;  // cardio is the first thing in a page that cannot be written
        Memory shut;
        fill(shut), shut.set(kOwner[0] + 0x50, shut.at(physique)), shut.set(physique + 8, profile(0)), shut.use(), fresh(), choose(0, 1 + kCardio);
        train::freeze(true, g.now), ticks(3), shut.set(physique + 8 + 32, Value{0, 5, 0});
        DWORD was = 0;
        VirtualProtect(shut.block + 0x30000, 0x1000, PAGE_READONLY, &was);
        ticks(70);
        check("not written: the log has asked, was and is", logged("Jason cardio (frozen): NOT written: asked for level 1, points 100, workouts 3, was level 0, points 5, workouts 0, is level 0, points 5, workouts 0") && said("could not be put back: the value could not be written"), g.log);
        m.use();
    }

    // the file is held by another program for a long time: looking at the values does not need it
    fresh(), fill(m), put("jason.focus=2,0,0\n");
    held = CreateFileW((g.folder / L"VINCO_Training.ini").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    g.played = 1;
    train::whenFound(0, [] { host::notify(train::text(0)); }, g.now), ticks(10);
    check("file held: the values are shown, and that the rest is not known", said("Jason: strength 3  \xC2\xB7  cardio 2  \xC2\xB7  focus 1  \xC2\xB7  what is frozen cannot be read right now"), g.notes);
    check("file held: the row stands on whoever you play", train::who() == 1);
    train::startAnew(), g.notes.clear(), g.loading = true;
    train::whenFound(0, [] {}, g.now), ticks(1000);
    check("file held: after 15 s it says that nothing was found", said("Training: the values were not found - play as that character, then try again"), g.notes);
    g.loading = false, choose(0, 1 + kFocus);
    CloseHandle(held);
    ticks(130);
    check("file free: the switch and the value follow", train::rows().frozen && m.record(kBody[0]).focusLevel == 2);

    // the game faults while a freeze still waits: nothing will carry it out, so the switch goes back
    fresh(), fill(m), m.set(kOwner[1] + 0x0C, 5u), put("jason.cardio=3,0,0\n"), choose(1, 1 + kFocus);
    train::rows().frozen = true, a = train::freeze(true, g.now);
    g.faultIn = 0x6A19A1115B220A20ull;
    check("fault while a freeze waits: it waits", a.outcome == Outcome::waiting && train::rows().frozen);
    for (int i = 0; i < 200 && !said("switched off for this session"); ++i) ticks(1);
    check("fault while a freeze waits: said, the switch goes back at once", said("Training: switched off for this session") && !train::rows().frozen && !train::frozenNow().any(1) && logged("1 click(s) still waited"), g.notes + g.log);
    choose(0, 1 + kCardio);
    check("fault while a freeze waits: what is in the file stays shown", train::rows().frozen && file() == "jason.cardio=3,0,0\n", file());
    // the same with a fault that comes from outside of the tick
    fresh(), fill(m), choose(1, 1 + kFocus), g.loading = true, train::rows().frozen = true, train::freeze(true, g.now), ticks(2);
    g.faultIn = 0x0CDE8ACB5D22736Dull, train::bodyValue(0, 31);
    ticks(1);
    check("fault outside of the tick: the switch goes back too", said("Training: switched off for this session") && !train::rows().frozen, g.notes);

    // more wishes than are kept
    fresh(), fill(m), choose(0, 1), g.loading = true;
    int waits = 0, busy = 0, ran = 0;
    for (int i = 0; i < 12; ++i) {
        a = train::whenFound(0, [&] { ++ran; }, g.now);
        waits += a.outcome == Outcome::waiting, busy += a.outcome == Outcome::busy && a.text == "Training: 8 clicks are waiting for the values already - try again in a few seconds";
    }
    train::rows().frozen = true, a = train::freeze(true, g.now);
    check("wishes: one too many is told, not swallowed", waits == 8 && busy == 4 && a.outcome == Outcome::busy && !train::rows().frozen, a.text);
    g.loading = false, ticks(5);
    check("wishes: all that were taken are carried out", ran == 8, std::to_string(ran));

    // several wishes
    fresh(), fill(m), choose(0, 1);
    int runs = 0;
    train::whenFound(0, [&] { ++runs; g.notes += "[asked " + train::text(0) + "]"; }, g.now);
    train::setLevel(3, g.now);
    choose(1, 0);
    ticks(4);
    check("wishes: in their order, for the person they were meant for", runs == 1 && g.notes.find("[asked Jason: strength 3") < g.notes.find("Jason: strength at level 4") && m.record(kBody[1]).strength == profile(1).strength, g.notes);
    ticks(1, 5000);
    check("the tick stood still: all is looked for anew", train::whenFound(0, [] {}, g.now).outcome == Outcome::waiting);
}

// ---- The steps of the release test, on this game ----------------------------------------------------------------------
namespace steps {
enum Verdict { PASS, FAIL, LOOK, SKIP };
struct Step { std::string say; ULONGLONG most; std::function<bool(ULONGLONG)> run; };
std::deque<Step> list;
std::vector<std::pair<int, std::string>> results;
std::vector<std::pair<int*, int>> kept;

int rehearsal() { return 0; }
int bodyWho() { return g.played; }
namespace vhcompat { bool known() { return vinco::image::known(); } }
void add(std::string say, ULONGLONG most, std::function<bool(ULONGLONG)> run) { list.push_back({std::move(say), most, std::move(run)}); }
void shot(const std::string& name, std::function<bool()>) { add("picture " + name, 6000, [](ULONGLONG t) { return t >= 4000; }); }  // so long that nobody has asked for the values for a while
void rowResult(int verdict, const std::string& key, const std::string& detail) { results.push_back({verdict, key + " - " + detail}); }
template <class... A>
std::string fmt(const char* format, A... a) {
    char text[600];
    snprintf(text, sizeof text, format, a...);
    return text;
}
bool ends(const std::string& key, const char* with) { const std::string w = with; return key.size() >= w.size() && !key.compare(key.size() - w.size(), w.size(), w); }
bool press(const std::string& key, int to = 1) {
    train::Rows& rows = train::rows();
    if (ends(key, "SET")) return host::tell(train::setLevel(rows.level, g.now)), true;
    if (ends(key, "Freeze training (never drops)")) return rows.frozen = to != 0, host::tell(train::freeze(rows.frozen, g.now)), true;
    int* const value = ends(key, "Training of") ? &rows.who : ends(key, "Skill") ? &rows.skill : ends(key, "Level") ? &rows.level : nullptr;
    if (!value) return false;
    kept.push_back({value, *value}), *value = to;
    if (value != &rows.level) train::refresh(g.now);
    return true;
}
void putBack(const std::string& key) {
    if (ends(key, "Freeze training (never drops)")) press(key, 0);
}
#define VH_IN " > "
#define GetTickCount64() g.now
#include "../menu/release_training.inc"
#undef GetTickCount64
#undef VH_IN

// Runs them as the menu does, a frame of 16 ms each; `between` sees the number of steps left and the time in the running one. True from it: the run is stopped.
void walk(const std::function<bool(const std::string& step, ULONGLONG t)>& between = {}) {
    list.clear(), results.clear(), kept.clear(), g_trained = {};
    addTraining();
    while (!list.empty()) {
        const uint64_t since = g.now;
        for (;;) {
            const ULONGLONG t = g.now - since;
            if (between && between(list.front().say, t)) return list.clear(), void(trainedBack());  // rowsEnd(): asked once, and never again
            if (list.front().run(t) || t > list.front().most) break;
            ticks(1);
        }
        list.pop_front(), ticks(1);
    }
}
std::string told() {
    std::string text;
    for (const auto& r : results) text += (r.first == PASS ? "PASS " : r.first == FAIL ? "FAIL " : "SKIP ") + r.second + "; ";
    return text;
}
bool passed() { return results.size() == 3 && std::all_of(results.begin(), results.end(), [](const auto& r) { return r.first == PASS; }); }
}  // namespace steps

void releaseTest() {
    const auto asBefore = [](const Memory& m) {
        const train::Record r = m.record(kBody[0]), was = profile(0);
        return !std::memcmp(&r, &was, sizeof r) && g.body[{kIds[0], 31}] == 75 && !train::givingBack();
    };
    const auto state = [](const Memory& m) { return show(m.record(kBody[0]).cardio) + ", stamina " + std::to_string(g.body[{kIds[0], 31}]) + "; " + steps::told() + g.log; };
    const std::string set = "Vitals > Training level > SET", back = set + ": back";
    const auto again = [](Memory& m) { fill(m), m.use(), fresh(), ticks(1); };

    Memory m;
    again(m), steps::walk();
    check("release test: one level up and back, and a freeze", steps::passed() && asBefore(m), state(m));

    // The known place gets lost while nothing of the menu waits for it: at each of its steps, once right away and once a moment later.
    struct Loss { const char* what; std::function<void(Memory&)> does; };
    const Loss losses[] = {
        {"a tick 1.2 s late", [](Memory&) { ticks(1, 1200); }},
        {"dark for 3 ticks", [](Memory&) { g.dark = true, ticks(3), g.dark = false; }},
        {"the map moves its entry", [](Memory& of) {
             const story::Entry none{0, 0, 0};
             const bool first = std::memcmp(of.block + kMap + 40, &none, sizeof none) != 0;
             of.set(kMap + 40 + (first ? 0 : 3) * 24, none), of.entry(0, kMap, first ? 3 : 0, kOwner[0]);
         }},
    };
    for (const Loss& loss : losses)
        for (const std::string& step : {set, "picture row-" + set, back, std::string("Vitals > Freeze training (never drops)"), std::string("training: as before")})
            for (const ULONGLONG at : {0, 16, 1600}) {
                again(m);
                bool lost = false;
                steps::walk([&](const std::string& now, ULONGLONG t) {
                    if (!lost && now == step && t >= at) lost = true, loss.does(m);
                    return false;
                });
                if (lost) check(std::string("release test: ") + loss.what + " in '" + step + "', " + std::to_string(at) + " ms", steps::passed() && asBefore(m), state(m));
            }
    {
        Memory other;
        again(m);
        bool lost = false;
        steps::walk([&](const std::string& now, ULONGLONG) {
            if (!lost && now == back) lost = true, std::memcpy(other.block, m.block, m.size), fill(other), other.set(kBody[0] + 8, m.record(kBody[0])), other.use();
            return false;
        });
        check("release test: the machine moves its block", steps::passed() && asBefore(other), state(other));
    }

    // Stopped in the middle: asked once, then nobody asks any more.
    const auto stopIn = [&](const std::string& step, const std::function<void()>& before = {}) {
        steps::walk([&](const std::string& now, ULONGLONG) { return now == step && (before ? before() : void(), true); });
    };
    again(m), stopIn(back), ticks(3);
    check("stopped: the level goes back", asBefore(m), state(m));
    again(m), stopIn(back, [] { g.dark = true, ticks(3), g.dark = false; });
    check("stopped, the place is lost: not yet", train::givingBack() && m.record(kBody[0]).cardio.level == 2);
    ticks(10);
    check("stopped, the place is lost: found again, the level goes back", asBefore(m), state(m));
    again(m), stopIn(back, [] { g.saving = true; }), ticks(3000);
    check("stopped while the game saves: it waits, however long", train::givingBack() && m.record(kBody[0]).cardio.level == 2);
    g.saving = false, ticks(3);
    check("stopped while the game saves: then the level goes back", asBefore(m), state(m));
    again(m), g.saving = true;
    steps::walk([&](const std::string& now, ULONGLONG t) { return now == set && t > 500; });
    g.saving = false, ticks(1500);
    check("stopped while the click waits: it is not carried out any more", asBefore(m) && logged("1 click(s) of the test still waited") && !g.bodySets, state(m));
    again(m), stopIn(back, [] { g.copyFails = "no room"; }), ticks(700);
    check("cannot be written: tried again, not in every tick", train::givingBack() && logged("not given back, try 2") && !logged("try 4"), g.log);
    steps::walk();
    check("cannot be written: another run does not take the raised level for yours", steps::results.size() == 2 && steps::results[0].first == steps::SKIP && train::givingBack(), steps::told());
    g.copyFails.clear(), ticks(4000);
    check("can be written again: the level goes back", asBefore(m), state(m));

    // What must not be touched
    again(m), stopIn(back, [] { g.loading = true; }), ticks(3), g.loading = false, ticks(400);
    check("a load: the values of that save stay", m.record(kBody[0]).cardio == Value{2, 0, 0} && !train::givingBack() && logged("the game loads"), state(m));
    again(m), stopIn(back, [&] { ticks(1, 1200), m.set(kBody[0] + 8 + 32, Value{3, 7, 0}); }), ticks(400);
    check("another level is there by now: left as it is", m.record(kBody[0]).cardio == Value{3, 7, 0} && !train::givingBack() && logged("left as it is"), state(m));
    again(m), stopIn(back, [] { g.saving = true; }), ticks(1);
    choose(0, 1 + kCardio), train::setLevel(2, g.now), g.saving = false, ticks(400);
    check("a click afterwards counts more", m.record(kBody[0]).cardio == Value{2, 0, 0} && !train::givingBack(), state(m));
    again(m), stopIn(back, [] { g.faultIn = 0x6A19A1115B220A20ull; }), ticks(3);
    check("a fault while it goes back: over, the value is back", !train::givingBack() && m.record(kBody[0]).cardio == profile(0).cardio && logged("given back, but perhaps not all") && !logged("not given back"), g.log);
    again(m), stopIn(back, [] { g.saving = true; }), g.faultIn = 0x0CDE8ACB5D22736Dull, train::bodyValue(0, 31), ticks(3);
    check("a fault before: over, and the log says what it was", !train::givingBack() && logged("Jason cardio: not given back, it was level 1, points 100, workouts 3"), g.log);

    // A load while the level is still raised, before anybody asks for it back: the loaded save has the very level the test had made, as its own.
    const std::string picture = "picture row-" + set, freeze = "Vitals > Freeze training (never drops)";
    const Value own{2, 66, 2};
    const auto loaded = [&](Memory& of) { fill(of), of.set(kBody[0] + 8 + 32, own), g.body[{kIds[0], 31}] = 85; };
    const auto untouched = [&](const Memory& of) { return of.record(kBody[0]).cardio == own && g.body[{kIds[0], 31}] == 85 && !train::givingBack(); };
    const Loss loads[] = {
        {"a loading screen", [&](Memory& of) { g.loading = true, ticks(200), loaded(of), g.loading = false; }},
        {"a load between two ticks", [&](Memory& of) { loaded(of), g.you = kOther, ticks(1, 20000); }},
        {"a load not seen by our tick yet", [&](Memory& of) { loaded(of), g.you = kOther; }},
        {"a load between two ticks, with the same body", [&](Memory& of) { loaded(of), ticks(1, 20000); }},
    };
    for (const Loss& load : loads)
        for (const std::string& step : {picture, back})
            for (const bool stopped : {false, true}) {
                again(m);
                bool done = false;
                steps::walk([&](const std::string& now, ULONGLONG t) {
                    if (done || now != step || (step == picture && t < 1600)) return false;
                    return done = true, load.does(m), stopped;
                });
                ticks(400);
                check(std::string("release test: ") + load.what + " in '" + step + (stopped ? "', stopped" : "', goes on"), done && untouched(m) && logged("not given back, it was level 1"), state(m));
            }
    // The ticks stand still without a load, and you go on before the place is found again: a few points more are your own. The step before counts
    // 4 s and asks for no value, so the place has to be looked for all the same.
    {
        Memory big(32u << 20);
        const auto gain = [&](int points) { Value v = big.record(kBody[0]).cardio; v.points += points, big.set(kBody[0] + 8 + 32, v); };
        for (const ULONGLONG from : {1600, 3400})
            for (const int after : {0, 10, 30})
                for (const bool stopped : {false, true}) {
                    again(big);
                    bool done = false;
                    steps::walk([&](const std::string& now, ULONGLONG t) {
                        if (done || now != picture || t < from) return false;
                        done = true, ticks(1, 1200);
                        if (!stopped) ticks(after), gain(1);
                        return stopped;
                    });
                    if (stopped) ticks(after), gain(1);
                    ticks(400);
                    check("no load, a tick 1.2 s late after " + std::to_string(from) + " ms, a point gained " + std::to_string(after) + " ticks later" + (stopped ? ", stopped" : ", goes on") + ": the level goes back",
                          done && asBefore(big) && !logged("another save is there"), state(big));
                }
        again(big), stopIn(back, [&] { gain(3), ticks(1), ticks(1, 1200), ticks(5), gain(1), ticks(1, 1200), ticks(5), gain(1); }), ticks(400);
        check("no load, two late ticks one after the other: the level goes back", asBefore(big), state(big));
        again(big);
        bool late = false;
        steps::walk([&](const std::string& now, ULONGLONG t) {
            if (late || now != picture || t < 3400) return false;
            return late = true, ticks(1, 1200), ticks(60), gain(200), false;  // nobody asks for the value yet, but it is known again
        });
        ticks(400);
        check("no load, a late tick: judged as soon as the place is there, not only when somebody asks", late && asBefore(big), state(big));

        // What is no gain: the loaded save has the raised level as its own, and not much progress in it.
        for (const Value& of : {Value{2, 5, 0}, Value{2, 0, 1}, Value{2, 11, 0}}) {
            again(big), stopIn(picture, [&] { big.set(kBody[0] + 8 + 32, of), ticks(1, 1200); }), ticks(400);
            check("a load between two ticks, " + show(of) + " in that save: it stays", big.record(kBody[0]).cardio == of && !train::givingBack() && logged("another save is there"), state(big));
        }
        // The old story's place still reads as before, the search finds the new one.
        for (const Value& of : {Value{2, 11, 0}, Value{2, -1, 0}, Value{2, 1, 1}}) {
            again(big), stopIn(picture, [&] {
                ticks(1, 1200);
                big.set(kMap, uint64_t{0}), big.set(0x700000, big.map(2, 8));
                for (int p = 0; p < 2; ++p) big.owner(p, 0xC000 + 0x1000 * p, 0x1C0000 + 0x1000 * p), big.entry(p, 0x700000, p, 0xC000 + 0x1000 * p), big.set(0x1C0008 + 0x1000 * p, profile(p));
                big.set(0x1C0008 + 32, of);
            }), ticks(400);
            check("a load, found at another place with " + show(of) + ": it stays", big.record(0x1C0000).cardio == of && !train::givingBack() && logged("another save is there"), state(big));
            big.set(0x700000, uint64_t{0});
        }
    }
    again(m), stopIn(back, [] { g.saving = true; }), ticks(3);
    check("put-back under way: it waits", train::givingBack());
    loaded(m), g.you = kOther, g.saving = false, ticks(1, 20000), ticks(400);
    check("put-back under way, a load between two ticks: the values of that save stay", untouched(m), state(m));
    again(m), g.saving = true;
    steps::walk([&](const std::string& now, ULONGLONG t) { return now == set && t > 500 && (loaded(m), g.you = kOther, g.saving = false, ticks(400), true); });
    check("a load while the click waits: it is not carried out in that save", untouched(m) && logged("1 click(s) of the test still waited"), state(m));
    again(m);
    bool down = false;
    steps::walk([&](const std::string& now, ULONGLONG) {
        if (now != freeze || m.record(kBody[0]).cardio.level != 0) return false;
        return down = true, train::freeze(false, g.now), loaded(m), g.you = kOther, true;  // the menu switches the freeze off when a run is stopped
    });
    ticks(400);
    check("a load while a level is taken away: the values of that save stay", down && untouched(m), state(m));
    // The test's own freeze ends with the load, before and after the level was taken away: it would put the old value into the loaded save.
    for (const Loss& load : {loads[0], loads[1], loads[3]})
        for (const bool taken : {false, true})
            for (const bool stopped : {false, true}) {
                again(m);
                bool done = false;
                steps::walk([&](const std::string& now, ULONGLONG t) {
                    if (done || now != freeze || (taken ? m.record(kBody[0]).cardio.level != 0 : t < 800)) return false;
                    done = train::frozenNow().of[0][kCardio].on;
                    load.does(m), ticks(100);
                    if (stopped) steps::putBack(freeze);
                    return stopped;
                });
                ticks(400);
                check(std::string("release test: ") + load.what + " while it freezes" + (taken ? ", level taken away" : "") + (stopped ? ", stopped" : ", goes on"),
                      done && untouched(m) && !train::frozenNow().any(0) && !train::rows().frozen && file().find("jason") == std::string::npos, state(m) + file());
            }
    // What you froze yourself is not the test's: it outlasts a load.
    again(m), stopIn(picture, [&] { choose(0, 1 + kStrength), train::freeze(true, g.now), loaded(m), ticks(1, 20000); }), ticks(400);
    check("a load during a run: your own freeze stays", train::frozenNow().of[0][kStrength].on && file().find("jason.strength=2,50,1") != std::string::npos && untouched(m), state(m) + file());
    // A switch of characters gives you another body as well, but the save is the same.
    again(m), stopIn(picture, [] { g.switching = true, ticks(5), g.you = kOther, g.played = 1, ticks(5), g.switching = false, ticks(5); }), ticks(400);
    check("a switch of characters is no load: the level goes back", asBefore(m), state(m));
    again(m), stopIn(picture, [] { g.switching = true, ticks(5), g.switching = false, ticks(5), g.you = kOther, ticks(5); });
    check("another body after the switch was over: a load", !train::givingBack() && logged("you have another body") && m.record(kBody[0]).cardio.level == 2, state(m));

    // Reading and setting by hand look for a person who is not known, and only as long as somebody asks.
    again(m);
    train::Record r;
    check("read: not known yet", !train::read(0, r));
    ticks(3);
    check("read: asked for, so it was looked for", train::read(0, r) && r.cardio == profile(0).cardio);
    ticks(400), ticks(1, 1200), g.log.clear(), ticks(1000);
    check("read: nobody asks, nobody is looked for", g.log.empty() && !train::read(0, r), g.log);
}

// ---- The texts, with the real tables ----------------------------------------------------------------------------------
void texts(const char* source) {
    vhlang::load(source);
    for (int lang : {vhlang::DE, vhlang::ES}) {
        vhlang::current() = lang;
        const auto shown = [&](const std::string& english, std::initializer_list<const char*> never) {
            const std::string text = vhlang::tr(english);
            bool ok = text != english;
            for (const char* word : never) ok = ok && text.find(word) == std::string::npos;
            check("texts: " + std::string(vhlang::kCode[lang]) + ": " + english, ok, text);
        };
        for (int person : {0, 1})
            for (int skill : {0, 1, 2, 3}) choose(person, skill), shown(train::lowQuestion(), {"strength", "drop", "level", "Set "});
        for (const char* why : {"no room", "a file is not whole", "a file cannot be read", "There is not enough space on the disk."}) {
            const std::string reason = std::string("save backup failed (") + why + ") - nothing changed";
            shown("Training: " + reason, {"nothing changed"});
            shown("Training: Lucia's strength is frozen, but could not be put back: " + reason, {"nothing changed", "could not", "strength"});
        }
        shown("Training: Jason's cardio is frozen, but could not be put back: the value could not be written", {"could not"});
        shown("Training: 8 clicks are waiting for the values already - try again in a few seconds", {"clicks are"});
        for (int skill : {0, 1, 2})
            for (const auto& [was, is] : {std::pair{Value{1, 0, 1}, Value{1, 0, 2}}, std::pair{Value{1, 0, 0}, Value{2, 0, 0}}, std::pair{Value{2, 0, 0}, Value{1, 0, 0}}, std::pair{Value{3, 0, 0}, Value{4, 0, 0}}})
                if (is.level < 4 || skill == 0) shown(train::words({1, skill, was, is}).text, {"Level", "up from", "Workout", "train."});
        shown("Lucia: strength stays at level 5 - only 'Set low' takes it away, for good", {"stays"});
        shown("Jason: strength 3 (frozen)  \xC2\xB7  cardio 2  \xC2\xB7  focus 1  \xC2\xB7  what is frozen cannot be read right now", {"what is", "strength"});
        shown("Jason: strength and focus frozen at what it is now (kept after loads)", {"strength", "frozen"});
        shown("Jason: strength and cardio no longer frozen", {"strength", "frozen"});
        shown("Reset all values: frozen training stays frozen, ME > Vitals > Freeze training switches it off", {"frozen"});
    }
    vhlang::current() = vhlang::EN;
}

// What comes or goes by itself: told once, and never what a row, a freeze or a load has made of it.
void byItself() {
    std::vector<train::Gained> out;
    train::Watch w;
    train::Record r = profile(0);
    w.look(0, &r, out);
    r.cardio.points += 7, w.look(0, &r, out);
    check("watch: points alone are not told", out.empty());
    r.strength.workouts = 2, w.look(0, &r, out);
    check("watch: a workout is", out.size() == 1 && out[0].person == 0 && out[0].skill == kStrength && out[0].is == Value{2, 50, 2});
    r.strength = {3, 0, 0}, r.focusLevel = 1, w.look(0, &r, out);
    check("watch: a level up, two at once, and the workouts that begin anew are none", out.size() == 3 && out[1].was.level == 2 && out[1].is.level == 3 && out[2].skill == kFocus);
    out.clear(), w.look(0, nullptr, out), r.strength.level = 0, w.look(0, &r, out);
    check("watch: not readable in between: another save, nothing is told", out.empty());
    r.cardio.level = 3, w.ours(0, kCardio, r.cardio), w.look(0, &r, out), w.look(7, &r, out);
    check("watch: what we wrote ourselves is not told", out.empty());

    const auto say = [](int skill, Value was, Value is) { const auto t = train::words({1, skill, was, is}); return t.title + "|" + t.text; };
    check("words: a workout", say(kCardio, {1, 5, 1}, {1, 9, 2}) == "Cardio|Workout counted: 2. Level 2 of 4.", say(kCardio, {1, 5, 1}, {1, 9, 2}));
    check("words: a level up", say(kStrength, {1, 0, 0}, {2, 0, 0}) == "Strength|Level 3 of 4, up from 2. More health, more muscle.", say(kStrength, {1, 0, 0}, {2, 0, 0}));
    check("words: Lucia's fifth", say(kStrength, {3, 0, 0}, {4, 0, 0}) == "Strength|Level 5, up from 4. More health, more muscle.");
    check("words: a level down", say(kFocus, {2, 0, 0}, {1, 0, 0}) == "Focus|Level 2 of 4, down from 3. It drops when you do not train.");
    const auto t = train::words({0, kStrength, {1, 0, 0}, {2, 0, 0}});
    check("words: the bar", t.progress == 0.75f && t.before == 0.5f && train::words({0, kCardio, {1, 0, 1}, {1, 0, 2}}).before < 0.f);

    Memory m;
    fill(m), m.use(), fresh();
    ticks(200);
    check("by itself: nobody asked, nothing is searched", !logged("found") && train::gained().empty());
    train::watch(true), ticks(200);
    check("by itself: found, and what is there is no news", logged("found") && train::gained().empty(), g.log);
    const auto change = [&](int person, const std::function<void(train::Record&)>& f) { train::Record x = m.record(kBody[person]); f(x), m.set(kBody[person] + 8, x); };
    change(0, [](train::Record& x) { ++x.strength.workouts; }), ticks(70);
    auto news = train::gained();
    check("by itself: a workout of the one you play", news.size() == 1 && news[0].skill == kStrength && train::gained().empty());
    change(1, [](train::Record& x) { ++x.focusLevel; }), ticks(70);
    check("by itself: the other one is not asked for", train::gained().empty());
    choose(0, 1 + kCardio), train::setLevel(3, g.now), ticks(70);
    check("by itself: a row is no training", m.record(kBody[0]).cardio.level == 3 && train::gained().empty());
    g.loading = true, ticks(5), change(0, [](train::Record& x) { x.focusLevel = 2; }), g.loading = false, ticks(300);
    check("by itself: a load is none either", train::gained().empty());
    change(0, [](train::Record& x) { x.focusLevel = 3; }), ticks(70);
    check("by itself: and after it training is told again", train::gained().size() == 1);
    choose(0, 1 + kFocus), train::freeze(true, g.now), ticks(70), change(0, [](train::Record& x) { x.focusLevel = 1; }), ticks(140);
    check("by itself: a frozen value goes nowhere", m.record(kBody[0]).focusLevel == 3 && train::gained().empty());
    train::freeze(false, g.now), train::watch(false), change(0, [](train::Record& x) { x.focusLevel = 1; }), ticks(140);
    check("by itself: switched off, nothing is told", train::gained().empty());
}

}  // namespace

// ---- The menu's side --------------------------------------------------------------------------------------------------
namespace host {
void notify(const std::string& text) { if (!text.empty()) g.notes += text + "\n"; }
void logLine(const std::string& text) { g.log += text + "\n"; }
void tell(const vinco::Answer& answer) { notify(answer.text); }
Ped me() { return g.you; }
int bodyWho() { return g.played; }
bool gameIsSaving() { return g.saving; }
std::filesystem::path menuFile(const wchar_t* name) { return g.folder / name; }
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) {
    if (!g.writes) return false;
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
    return true;
}
bool nativeExists(uint64_t) { return true; }
}  // namespace host
namespace vinco::ledger {
std::string copySaves(std::string*, const wchar_t*) { return ++g.copies, g.copyFails; }
}  // namespace vinco::ledger

int main(int argc, char** argv) {
    g_image = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImage, MEM_RESERVE, PAGE_NOACCESS));
    if (!check("room for a made-up game", g_image && VirtualAlloc(g_image + 0xABCE000, 0x1000, MEM_COMMIT, PAGE_READWRITE))) return vtest::finish("trainingtest");
    g_table = vtest::makeHook();
    g_table.gameBase = g_image, g_table.gameSize = kImage, g_table.callNative = native;
    vinco::hook = &g_table;
    vtest::TempFolder folder("training");
    g.folder = folder.path();
    rules();
    searching();
    setting();
    freezing();
    releaseTest();
    byItself();
    if (check("the source folder is given", argc > 1)) texts(argv[1]);
    return vtest::finish("trainingtest");
}
