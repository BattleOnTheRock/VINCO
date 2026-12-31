// The game's own menu from ours (menu/game_bridge_core.h) in a made-up memory: the switch of the idle camera, the settings, when
// the game is told of a change, the list of saves, the settings file and the names of keys. With a settings file of the game as
// the argument it also prints what is found in it; that needs no game and changes nothing.
#include "../menu/game_bridge_core.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

using namespace vhbridge;
static int g_bad = 0, g_all = 0;
static void check(bool ok, const std::string& what) { ++g_all, g_bad += ok ? 0 : 1; std::printf("%s %s\n", ok ? "pass" : "FAIL", what.c_str()); }
struct Memory {
    std::map<uint64_t, uint8_t> bytes;
    std::set<uint64_t> locked;  // cannot be written
    std::vector<uint64_t> written;
    template <class T> void put(uint64_t at, T v) { uint8_t b[sizeof(T)]; std::memcpy(b, &v, sizeof(T)); for (size_t i = 0; i < sizeof(T); ++i) bytes[at + i] = b[i]; }
    template <class T> T get(uint64_t at) { T v{}; uint8_t b[sizeof(T)] = {}; for (size_t i = 0; i < sizeof(T); ++i) b[i] = bytes.count(at + i) ? bytes[at + i] : 0; std::memcpy(&v, b, sizeof(T)); return v; }
    void routine(uint64_t image, uint32_t rva) {  // its first bytes, as the table has them
        for (size_t i = 0; i < vinco::image::kFirstBytes; ++i) bytes[image + rva + i] = vinco::image::rowOf(rva)->build[0].first.byte[i];
    }
    void code(uint64_t at, const uint8_t* b, size_t n) { for (size_t i = 0; i < n; ++i) bytes[at + i] = b[i]; }
};
struct Read {
    Memory* m;
    template <class T> bool operator()(uint64_t at, T& out) const {
        uint8_t b[sizeof(T)];
        for (size_t i = 0; i < sizeof(T); ++i) { const auto f = m->bytes.find(at + i); if (f == m->bytes.end()) return false; b[i] = f->second; }
        return std::memcpy(&out, b, sizeof(T)), true;
    }
};
struct Write {
    Memory* m;
    template <class T> bool operator()(uint64_t at, T v) const {
        if (m->locked.count(at)) return false;
        m->written.push_back(at), m->put(at, v);
        return true;
    }
};
constexpr uint64_t kImage = 0x140000000, kMgr = 0x200000000, kProv = 0x210000000, kDir = 0x220000000, kMeta = 0x230000000;

static Memory world() {
    Memory m;
    // the idle camera's code, its question, its answer
    m.routine(kImage, kIdleCode);
    const uint8_t ask[] = {0x80, 0x3D, 0, 0, 0, 0, 0x01, 0x0F, 0x85};
    m.code(kImage + kIdleAsk, ask, sizeof(ask));
    m.put<int32_t>(kImage + kIdleAsk + 2, static_cast<int32_t>(kIdleMay - (kIdleAsk + 7)));
    m.put<uint8_t>(kImage + kIdleMay, 1);
    m.put<uint64_t>(kImage + kDirector, kDir), m.put<uint32_t>(kDir + 0xA7C, 1234), m.put<uint8_t>(kDir + 0xA90, 0), m.put<uint8_t>(kDir + 0xA91, 1);
    m.put<uint64_t>(kDir + 0x270, kMeta), m.put<uint32_t>(kMeta + 0x204, 45000);
    // the settings
    m.routine(kImage, kGetFn), m.routine(kImage, kDirtyFn);
    m.put<uint64_t>(kImage + kManager, kMgr), m.put<uint64_t>(kMgr, kImage + kManagerVt), m.put<uint64_t>(kMgr + 8, kProv);
    m.put<uint64_t>(kProv, kImage + kProviderVt), m.put<uint64_t>(kImage + kProviderVt + 0x48, kImage + kGetFn), m.put<uint64_t>(kImage + kProviderVt + 0x70, kImage + kDirtyFn);
    for (const Def& d : defs())
        for (const uint32_t block : {kUsed, kSaved}) d.type == BYTE1 ? m.put<uint8_t>(kProv + block + d.at, static_cast<uint8_t>(d.usual)) : m.put<uint32_t>(kProv + block + d.at, d.usual);
    m.put<uint32_t>(kProv + kPhase, 2), m.put<uint8_t>(kProv + kBusyBits, 0), m.put<uint8_t>(kProv + kBusy, 0), m.put<uint8_t>(kProv + kDirty, 0), m.put<uint8_t>(kProv + kDirty + 1, 0);
    // the saves: nothing there
    for (int i = 0; i < kSaveCount; ++i)
        for (uint64_t k = 0; k < 0x138; ++k) m.put<uint8_t>(kImage + kSaves + i * 0x138ull + k, 0);
    return m;
}
static void save(Memory& m, int i, uint64_t when, const std::u16string& title, const char* box) {
    const uint64_t at = kImage + kSaves + i * 0x138ull;
    m.put<uint64_t>(at, when);
    for (size_t k = 0; k < title.size() && k < 64; ++k) m.put<char16_t>(at + 8 + k * 2, title[k]);
    for (size_t k = 0; box[k]; ++k) m.put<char>(at + 0x108 + k, box[k]);
}

static void idle() {
    Memory m = world();
    check(idleKnown(kImage, Read{&m}), "the code of the idle camera is recognised");
    Idle s;
    s.step(kImage, false, Read{&m}, Write{&m});
    check(s.state == 1 && !s.ours && m.written.empty(), "row off: nothing is written");
    s.step(kImage, true, Read{&m}, Write{&m});
    check(s.state == 0 && s.ours && m.get<uint8_t>(kImage + kIdleMay) == 0 && m.written.size() == 1 && m.written[0] == kImage + kIdleMay, "row on: this one byte is 0");
    for (int i = 0; i < 100; ++i) s.step(kImage, true, Read{&m}, Write{&m});
    check(m.written.size() == 1, "written once, not each frame");
    m.put<uint8_t>(kImage + kIdleMay, 1), s.step(kImage, true, Read{&m}, Write{&m});
    check(s.state == 0 && m.written.size() == 2, "the game loaded its value again: held off again");
    s.step(kImage, false, Read{&m}, Write{&m});
    check(s.state == 1 && !s.ours && m.get<uint8_t>(kImage + kIdleMay) == 1, "row off again: the old value is back");
    m.put<uint8_t>(kImage + kIdleMay, 0), m.written.clear();
    Idle other;
    other.step(kImage, true, Read{&m}, Write{&m}), other.step(kImage, false, Read{&m}, Write{&m});
    check(m.written.empty() && other.state == 0, "a 0 that was the game's own is never turned into a 1");
    m.put<uint8_t>(kImage + kIdleMay, 7), other.step(kImage, true, Read{&m}, Write{&m});
    check(other.state == -1 && m.written.empty(), "neither 0 nor 1: not touched");
    m = world(), m.locked.insert(kImage + kIdleMay);
    Idle stuck;
    stuck.step(kImage, true, Read{&m}, Write{&m});
    check(stuck.state == 1 && !stuck.ours, "a byte that cannot be written is told as it is");
    m = world(), m.put<uint8_t>(kImage + kIdleCode + 3, 0x90);
    check(!idleKnown(kImage, Read{&m}), "another build: other code");
    m = world(), m.put<int32_t>(kImage + kIdleAsk + 2, 0x100);
    check(!idleKnown(kImage, Read{&m}), "another build: the code asks another byte");
    Memory none;
    check(!idleKnown(kImage, Read{&none}), "nothing readable");
    m = world();
    IdleClock c;
    check(idleClock(kImage, c, Read{&m}) && c.counted == 1234 && c.onFoot == 45000 && !c.idle && c.was, "the game's own count");
}
static void settingsTable() {
    std::set<uint32_t> keys, places;
    bool text = true, kinds = true, inside = true;
    for (const Def& d : defs()) {
        keys.insert(d.key);
        for (uint32_t i = 0; i < (d.type == BYTE1 ? 1u : 4u); ++i) if (!places.insert(d.at + i).second) inside = false;
        text = text && *d.name && *d.help;
        kinds = kinds && (d.kind == vhgame::CHOICE ? d.choices.size() == d.top - d.low + 1 && d.type == WORD4 : d.choices.empty()) && (d.kind != vhgame::TOGGLE || d.top == 1 || d.key == kSubtitles) && d.usual >= d.low && d.usual <= d.top;
        inside = inside && d.at >= 0x10 && d.at + 4 <= 0x6F8 && (d.type == BYTE1 || d.at % 4 == 0) && d.group < vhgame::GROUPS;
    }
    check(keys.size() == defs().size() && defs().size() == 19, "19 settings, each once");
    check(inside, "every one has a place of its own inside the block");
    check(text && kinds, "names, help, one text for each value");
}
static void settings() {
    Memory m = world();
    const char* why = nullptr;
    const uint64_t p = provider(kImage, Read{&m}, &why);
    check(p == kProv && !why, "the settings are found");
    check(p && free(p, Read{&m}) && unsaved(p, Read{&m}) == 0, "free to change, nothing unsaved");
    bool every = true;
    for (const Def& d : defs()) {
        for (uint32_t v = d.low; v <= d.top; ++v) {
            uint32_t r = 0, back = 99;
            const double show = shown(d, v);
            every = every && rawFor(d, show, v, r) && r == v && put(p, d, r, Read{&m}, Write{&m}) && raw(p + kUsed, d, back, Read{&m}) && back == v && (v == d.usual || unsaved(p, Read{&m}) == 1);
        }
        uint32_t none = 0;
        every = every && !rawFor(d, -1, 0, none) && !rawFor(d, d.key == kSubtitles ? 2.0 : d.top - d.low + 1.0, 0, none) && !rawFor(d, std::strtod("nan", nullptr), 0, none);
        put(p, d, d.usual, Read{&m}, Write{&m});
    }
    check(every && unsaved(p, Read{&m}) == 0, "every value of every setting goes in and comes back, others are refused");
    uint32_t r = 0;
    const Def& sub = *defOf(kSubtitles);
    check(rawFor(sub, 1, 1, r) && r == 1 && rawFor(sub, 1, 0, r) && r == 2 && rawFor(sub, 0, 1, r) && r == 0 && shown(sub, 4) == 1.0, "subtitles: on brings back the kind that was there");
    const Def& far = *defOf(0xb7ab4813);
    check(shown(far, 1) == 0.0 && shown(far, 2) == 1.0 && shown(far, 0) < 0.0 && rawFor(far, 0, 0, r) && r == 1, "units: the game's page begins at 1, the rows at 0; \"none\" is shown as nothing");
    m.written.clear();
    put(p, *defOf(0x125b4637), 0, Read{&m}, Write{&m});
    check(m.written.size() == 1 && m.get<uint8_t>(kProv + kUsed + 0x36C) == 0 && m.get<uint8_t>(kProv + kSaved + 0x36D) == 1, "a yes or no writes its own byte only, not the saved copy");

    const auto broken = [](auto change, const char* what) {
        Memory b = world();
        change(b);
        const char* reason = nullptr;
        check(provider(kImage, Read{&b}, &reason) == 0 && reason && *reason, std::string("not touched: ") + what + (reason ? std::string(" (") + reason + ")" : ""));
    };
    broken([](Memory& b) { b.put<uint8_t>(kImage + kGetFn + 3, 0x90); }, "other code");
    broken([](Memory& b) { b.put<uint8_t>(kImage + kDirtyFn, 0xE9); }, "a jump of another mod in it");
    broken([](Memory& b) { b.put<uint64_t>(kImage + kManager, 0); }, "no manager yet");
    broken([](Memory& b) { b.put<uint64_t>(kImage + kManager, kMgr + 1); }, "a crooked pointer");
    broken([](Memory& b) { b.put<uint64_t>(kMgr, kImage + 0x1234); }, "another manager");
    broken([](Memory& b) { b.put<uint64_t>(kProv, kImage + 0x1234); }, "another provider");
    broken([](Memory& b) { b.put<uint64_t>(kImage + kProviderVt + 0x48, kImage + 0x10); }, "another way to the block");
    broken([](Memory& b) { b.put<uint32_t>(kProv + kUsed + 0x414, 77); }, "a value out of its range");
}
static void telling() {
    Memory m = world();
    const Def& tips = *defOf(0x0459f938);
    Teller t;
    check(t.step(kProv, 5000, Read{&m}, Write{&m}) == Teller::NOTHING && m.written.empty(), "nothing changed: the game is not told");
    put(kProv, tips, 0, Read{&m}, Write{&m}), t.changed = 5000, m.written.clear();
    check(t.step(kProv, 5100, Read{&m}, Write{&m}) == Teller::NOTHING && m.written.empty(), "not at once: more changes may follow");
    check(t.step(kProv, 5701, Read{&m}, Write{&m}) == Teller::TOLD && m.get<uint8_t>(kProv + kDirty) == 1 && m.get<uint8_t>(kProv + kDirty + 1) == 1 && m.written.size() == 2, "then with the two bytes of the game's own page, nothing else");
    check(t.step(kProv, 9000, Read{&m}, Write{&m}) == Teller::NOTHING, "once");
    m = world(), t = {};
    put(kProv, tips, 0, Read{&m}, Write{&m}), t.changed = 5000, put(kProv, tips, 1, Read{&m}, Write{&m}), m.written.clear();
    check(t.step(kProv, 6000, Read{&m}, Write{&m}) == Teller::SAME && m.written.empty() && !t.changed, "changed and put back: the game is not told, so it saves nothing");
    put(kProv, tips, 0, Read{&m}, Write{&m}), t.changed = 7000, t.hold = true, m.written.clear();
    check(t.step(kProv, 60000, Read{&m}, Write{&m}) == Teller::NOTHING && m.written.empty(), "held: never told, however long it takes");
    t.hold = false, m.put<uint8_t>(kProv + kBusy, 1);
    check(!free(kProv, Read{&m}) && t.step(kProv, 8000, Read{&m}, Write{&m}) == Teller::NOTHING && t.changed == 7000, "the game is saving: wait");
    m.put<uint8_t>(kProv + kBusy, 0);
    check(t.step(kProv, 8100, Read{&m}, Write{&m}) == Teller::TOLD, "it is done: told");
    m = world(), put(kProv, tips, 0, Read{&m}, Write{&m}), t = {}, t.changed = 7000, m.put<uint32_t>(kProv + kPhase, 1);
    check(t.step(kProv, 40000, Read{&m}, Write{&m}) == Teller::LATER && !t.changed && m.get<uint8_t>(kProv + kDirty) == 0, "busy for half a minute: given up, and said so");
    for (const uint32_t phase : {0u, 1u}) { m.put<uint32_t>(kProv + kPhase, phase); check(!free(kProv, Read{&m}), "the game's phase " + std::to_string(phase) + " is not free"); }
    m.put<uint32_t>(kProv + kPhase, 2);
    for (const uint8_t bits : {uint8_t(1), uint8_t(2)}) { m.put<uint8_t>(kProv + kBusyBits, bits); check(!free(kProv, Read{&m}), "the game's bit " + std::to_string(bits) + " is not free"); }
}
static void tipsOff() {
    const Def& tips = *defOf(kTips);
    const auto used = [&](Memory& m) { uint32_t v = 9; raw(kProv + kUsed, tips, v, Read{&m}); return v; };
    Memory m = world();
    put(kProv, tips, 1, Read{&m}, Write{&m}), m.put<uint8_t>(kProv + kSaved + tips.at, 1), m.written.clear();
    TipsOff t;
    check(calm(kProv, Read{&m}), "tips: a calm moment");
    t.step(kProv, false, Read{&m}, Write{&m});
    check(m.written.empty() && !t.ours, "tips: not wanted, nothing is written");
    t.step(kProv, true, Read{&m}, Write{&m}), t.step(kProv, true, Read{&m}, Write{&m});
    check(t.ours && used(m) == 0 && m.written == std::vector<uint64_t>{kProv + kUsed + tips.at}, "tips: held off by one byte, written once, and the game is not told");
    check(!t.stained(kProv, Read{&m}), "tips: what was last saved is the player's own");
    m.put<uint8_t>(kProv + kUsed + tips.at, 1), t.step(kProv, true, Read{&m}, Write{&m});
    check(t.ours && used(m) == 0, "tips: the game read its settings anew: held off again");
    m.put<uint8_t>(kProv + kSaved + tips.at, 0);
    check(t.stained(kProv, Read{&m}), "tips: the game saved meanwhile, and ours is in it");
    t.step(kProv, false, Read{&m}, Write{&m});
    check(!t.ours && used(m) == 1 && !t.stained(kProv, Read{&m}), "tips: given back");
    Teller tell;
    tell.changed = 1000;
    check(tell.step(kProv, 2000, Read{&m}, Write{&m}) == Teller::TOLD, "tips: and the right value goes into the game's file");
    check(!calm(kProv, Read{&m}), "tips: the game is told to save: no calm moment");
    m = world(), put(kProv, tips, 0, Read{&m}, Write{&m}), t = {}, m.written.clear();
    t.step(kProv, true, Read{&m}, Write{&m}), t.step(kProv, false, Read{&m}, Write{&m});
    check(m.written.empty() && used(m) == 0, "tips: the player has them off already: never switched on");
    put(kProv, tips, 1, Read{&m}, Write{&m}), t.step(kProv, true, Read{&m}, Write{&m});
    m.locked.insert(kProv + kUsed + tips.at), t.step(kProv, false, Read{&m}, Write{&m});
    check(t.ours, "tips: it could not be given back: tried again");
    m.locked.clear(), t.step(kProv, false, Read{&m}, Write{&m});
    check(!t.ours && used(m) == 1, "tips: and then it is");
}
static void saveList() {
    Memory m = world();
    std::vector<Save> s;
    check(saves(kImage, Read{&m}, s) && s.empty(), "no saves: an empty list");
    save(m, 0, 1766400000, u"Beach", "SARC0000"), save(m, 3, 1766430000, u"", "SARC0003"), save(m, 15, 1766420000, u"Müller \xD83D\xDE00", "SARC0015");
    s.clear();
    check(saves(kImage, Read{&m}, s) && s.size() == 3, "three saves");
    check(s.size() == 3 && s[0].slot.id == 3 && s[1].slot.id == 15 && s[2].slot.id == 0, "the newest first");
    check(s.size() == 3 && s[1].slot.automatic && !s[0].slot.automatic && s[0].slot.detail == "SARC0003", "the one the game writes by itself");
    check(s.size() == 3 && s[2].slot.name == "Beach" && s[0].slot.name == "Save 4" && s[1].slot.name == "M\xC3\xBCller \xF0\x9F\x98\x80", "titles in every script, a name for one without");
    m.put<uint64_t>(kImage + kSaves, 5), s.clear();
    check(saves(kImage, Read{&m}, s) && s.size() == 3 && s[2].slot.id == 0 && s[2].at == 0, "a date that is none: no date");
    m = world(), save(m, 2, 1766400000, u"x", "SARC0007"), s.clear();
    check(!saves(kImage, Read{&m}, s), "a name in the wrong place: this is not the list");
    m = world(), save(m, 2, 1766400000, std::u16string(80, u'y'), "SARC0002"), s.clear();
    check(saves(kImage, Read{&m}, s) && s.size() == 1 && s[0].slot.name.size() == 64, "a title that fills its place ends there");
    Memory none;
    s.clear();
    check(!saves(kImage, Read{&none}, s), "nothing readable");
}
static void file(const char* path) {
    const std::string text = std::string("ASAV\0\1junk", 10) +
        "{\"$0x8c1c3948\":{\"$0x1141d443\":6,\"$0x17d82a47\":{\"$0xf11f9fe5\":{\"$x\":1.0,\"$y\":1.0},\"$0xb8462278\":{\"$0x75953d64\":2,\"$0xf1a2e99b\":false},"
        "\"$0x944fa9d9\":{\"$0xc89952df\": 1,\"$0x0459f938\":true}},\"$0x25584db6\":{\"$0xe76cda01\":{\"$0x6a510681\":13}},"
        "\"$0x6b34fe60\":{\"$0x4b62d3b2\":{\"$data\":\"0x64cb58da\"},\"$0xb7ab4813\":2,\"$0x0459f938\":false}}}";
    double v = -1;
    check(inFile(text, *defOf(0x75953d64), v) && v == 2, "file: a choice");
    check(inFile(text, *defOf(0xf1a2e99b), v) && v == 0, "file: no");
    check(inFile(text, *defOf(0x0459f938), v) && v == 1, "file: yes, and the same name in another group is not taken");
    check(inFile(text, *defOf(0x6a510681), v) && v == 13 && inFile(text, *defOf(kSubtitles), v) && v == 1, "file: numbers");
    check(inFile(text, *defOf(0xb7ab4813), v) && v == 2, "file: a value of a group without a second one, after a group of data");
    check(!inFile(text, *defOf(0x3301e662), v) && !inFile("", *defOf(0x3301e662), v) && !inFile("{\"$0x8c1c3948\":{", *defOf(0x3301e662), v), "file: not in there, empty, cut off");
    if (!path) return;
    std::ifstream in(path, std::ios::binary);
    const std::string all((std::istreambuf_iterator<char>(in)), {});
    int found = 0, sane = 0;
    for (const Def& d : defs()) {
        const bool there = inFile(all, d, v);
        found += there, sane += there && v >= 0 && v <= d.top;
        std::printf("     %08x %-26s %s\n", d.key, d.name, there ? std::to_string(static_cast<int>(v)).c_str() : "not there");
    }
    check(found == static_cast<int>(defs().size()) && sane == found, "the file of the game: " + std::to_string(found) + " settings found, " + std::to_string(sane) + " in range");
}
static void keys() {
    const std::vector<const char*> map = {"map", "openmap", "view", "back"}, pause = {"menu", "start", "pause", "options"};
    std::istringstream a("[keys]\nBack = Q\nView = M, Tab ; the map\n#Map = Z\nStart = P, Esc\nnonsense\n"), b(a.str()), none("A = Space\n"), mouse("View = mouse4\nBack=F9\n");
    check(keyFor(a, map) == 'M', "keys: the better name wins, a remark does not count");
    check(keyFor(b, pause) == 0x1B, "keys: Esc before others on the same line");
    check(keyFor(none, map) == 0 && keyFor(mouse, map) == 0x78, "keys: nothing found, and a mouse button is none");
    std::istringstream far("Map = mouse5, F13\n"), later("back = O\nview = none\n");
    check(keyFor(far, map) == 0x7C && keyFor(later, map) == 'O', "keys: the first key after a mouse button, and a name whose keys nobody knows gives way");
}
int main(int argc, char** argv) {
    idle(), settingsTable(), settings(), telling(), tipsOff(), saveList(), file(argc > 1 ? argv[1] : nullptr), keys();
    std::printf("bridgetest: %d checks, %d wrong\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
