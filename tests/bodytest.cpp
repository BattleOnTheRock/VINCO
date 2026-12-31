// Who you are, the borrowed body as a chain of states, and the shape of the body, against a made-up game: natives that keep a few
// persons, and an image in which the game's three functions of the body stand with their real first bytes.
#include <windows.h>

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/fault_guard.h"
#include "../menu/features/body.h"
#include "../menu/features/viewing.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "../sdk/vinco/natives.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"

namespace body = vinco::body;
namespace shape = vinco::body::shape;
using body::Phase;
using vinco::Answer;
using vinco::Outcome;

namespace {

VincoHook g_table;
constexpr Entity kJason{1, 0x100}, kLucia{2, 0x200}, kStranger{3, 0x300}, kCar{4, 0x400};
constexpr uint64_t kJasonModel = 0x1111, kLuciaModel = 0x2222, kMandy = 0x95460BFDB3907738ull, kBrian = 0x9E6EA7CB5629A1D7ull;
constexpr Hash kJasonHash = 0x072B3FF4u, kLuciaHash = 0xD058819Fu;

struct Person {
    uint64_t model = 0;
    Vector3 at{};
    float heading = 0;
    bool visible = true, solid = true, still = false, unhurt = false, ours = false, dead = false, arrested = false;
};
struct World {
    std::map<uint64_t, Person> people;
    Ped you = kJason;
    Vehicle car{};
    host::OwnRows rows;
    bool saving = false, loading = false, faded = false, switching = false, ghost = false;
    // who you are
    bool saysHash = false;                 // the native that knows the character of a person answers
    std::map<uint64_t, Hash> hashes;       // its answers
    std::map<Hash, Entity> played;         // by whom a story person is played, for the permanent records
    int records = 0, hashAsked = 0;
    bool noRecords = false;
    // spawning
    uint32_t ticket = 0;
    uint64_t wantedModel = 0;
    int state = 1;                         // of the ticket
    bool refuse = false;
    std::vector<uint64_t> made;            // everybody made
    Vector3 madeAt{};
    // changing
    bool moves = true;                     // the game does what the native asks
    int changes = 0;
    int flags = 0;
    std::set<uint64_t> deleted;
    int cameraOff = 0;
    std::string notes, log;
    bool crooked = false;
} g;
uint64_t g_nextPerson = 0x1000;

void give(uint64_t* r, float v) { std::memcpy(r, &v, 4); }
void give(uint64_t* r, const Vector3& v) { std::memcpy(r, &v, 12); }
void give(uint64_t* r, const Entity& e) { r[0] = e.a, r[1] = e.b; }

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    const auto it = g.people.find(c ? c[1] : 0);
    Person nobody;
    Person& p = it == g.people.end() ? nobody : it->second;
    switch (id) {
    case 0x6C660BB25792A0F9ull: give(r, p.at); break;
    case 0xD1F0E9882BD42914ull: r[0] = it != g.people.end(); break;
    case 0x18AFB44582A4E077ull: r[0] = p.dead; break;
    case 0x6DEF2C9A2589560Cull: r[0] = p.model; break;
    case 0x91D0AAF83DCF226Aull: give(r, p.heading); break;
    case 0xBA3B9AE430D463F9ull: std::memcpy(&p.heading, c + 2, 4); break;
    case 0x294E68AB82610485ull: p.still = c[2] != 0; break;
    case 0x37B27ED0E86B4B03ull: p.visible = c[2] != 0; break;
    case 0xF6BAC47309907DF6ull: p.solid = c[2] != 0; break;
    case 0x3BD903475A3C78C9ull: p.unhurt = c[2] != 0; break;
    case 0xF7D1A79123E63D77ull: p.ours = true; break;
    case 0xBA0129776F5F60C5ull: r[0] = p.arrested; break;
    case 0x6F9A64F38E2B40A7ull: r[0] = g.loading; break;
    case 0x20D007B80AB8D37Full: r[0] = g.faded; break;
    case 0xAD6886E212DF34E0ull: r[0] = g.switching; break;
    case 0x26A8372BB81C7A4Full: r[0] = 7; break;
    case 0x0AB768C90340657Cull:
        ++g.changes, g.flags = static_cast<int>(c[3] * 4 + c[4] * 2 + c[5]);
        if (c[0] != 7) g.crooked = true;
        if (g.moves) g.you = {c[1], c[2]};
        r[0] = 1;
        break;
    case 0xE14D40F7F7B2B95Dull: ++g.hashAsked, r[0] = g.saysHash ? g.hashes[c[1]] : 0; break;
    case 0x9A7C26AEB0891C98ull:
        ++g.records;
        if (!g.noRecords) give(r, Entity{0x77, c[0]});
        break;
    case 0x9351E011CE38F58Eull: give(r, g.played[static_cast<Hash>(c[1])]); break;
    case 0x42E65B68B32C7387ull: {
        Entity e;
        g.crooked = g.crooked || c[0] % 16 != 0;
        std::memcpy(&e, reinterpret_cast<const void*>(c[0]), 16);
        if (!g.people[e.b].ours) g.crooked = true;
        g.deleted.insert(e.b), g.people.erase(e.b);
        break;
    }
    default: printf("a native the test does not know: 0x%016llX\n", static_cast<unsigned long long>(id)); return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}

std::filesystem::path g_folder;
bool g_noFolder = false, g_noWriting = false;
int g_writes = 0;

}  // namespace

namespace host {
void notify(const std::string& text) { g.notes += text + "\n"; }
void logLine(const std::string& text) { g.log += text + "\n"; }
Ped me() { return g.you; }
Vehicle myVehicle() { return g.car; }
void placeAt(Entity e, Vector3 at) {
    if (g.people.count(e.b)) g.people[e.b].at = at;
}
OwnRows ownRows() { return g.rows; }
bool gameIsSaving() { return g.saving; }
float distanceBetween(const Vector3& a, const Vector3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float) {
    if (g.refuse) return 0;
    g.wantedModel = model, g.madeAt = at;
    return ++g.ticket;
}
int spawnPersonState(uint32_t ticket, Entity* out) {
    if (g.state != 2) return ticket > g.ticket ? 3 : g.state;
    *out = Entity{9, ++g_nextPerson};
    Person p;
    p.model = g.wantedModel, p.at = g.madeAt, p.visible = false;  // the game makes them hidden
    g.people[out->b] = p, g.made.push_back(out->b);
    return 2;
}
std::filesystem::path menuFile(const wchar_t* name) { return g_noFolder ? std::filesystem::path{} : g_folder / name; }
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) {
    ++g_writes;
    if (g_noWriting) return false;
    std::ofstream(path, std::ios::binary) << text;
    return true;
}
}  // namespace host
namespace vinco::viewing {
void freeCameraOff(const char*) { ++g.cameraOff; }
bool ghostRuns() { return g.ghost; }
}  // namespace vinco::viewing

namespace {

uint64_t g_now = 1000000;
body::Options g_options;
bool near2(float a, float b, float by = 0.001f) { return std::fabs(a - b) <= by; }
bool near3(const Vector3& a, const Vector3& b, float by = 0.01f) { return near2(a.x, b.x, by) && near2(a.y, b.y, by) && near2(a.z, b.z, by); }
bool logged(const char* text) { return g.log.find(text) != std::string::npos; }
void fresh() {
    g = World{};
    g.people[kJason.b].model = kJasonModel, g.people[kJason.b].at = {10, 20, 30}, g.people[kJason.b].heading = 1.5f;
    g.people[kLucia.b].model = kLuciaModel;
    g.people[kStranger.b].model = kMandy;
    g.played = {{kJasonHash, kJason}, {kLuciaHash, kLucia}};
    body::startAnew();
    g_options = {};
    g_now += 1000000;
}
Answer tick(uint64_t ms = 16) { return body::tick(g_options, g_now += ms); }
Answer until(uint64_t ms) {  // the last answer with a text on the way
    Answer last;
    for (uint64_t end = g_now + ms; g_now < end;)
        if (Answer a = tick(); !a.text.empty()) last = a;
    return last;
}
Person& of(const Ped& p) { return g.people[p.b]; }
bool hidden(const Ped& p) { return !of(p).visible && !of(p).solid && of(p).still && of(p).unhurt; }
bool shown(const Ped& p) { return of(p).visible && of(p).solid && !of(p).still && !of(p).unhurt; }
Ped become(uint64_t model = kMandy) {  // all the way
    body::become(model, "test", g_now);
    g.state = 2, tick(), g.state = 1, tick();
    return g.you;
}

// ---- Who you are ------------------------------------------------------------------------------------------------------
void who() {
    fresh();
    g.saysHash = true, g.hashes = {{kJason.b, kJasonHash}, {kLucia.b, kLuciaHash}};
    check("who: Jason by the character of the person", body::who(g_now) == 0 && g.records == 0);
    g.you = kLucia;
    check("who: Lucia at once, another person is asked anew", body::who(g_now) == 1);
    g.hashes[kLucia.b] = 0, g.played.clear();
    check("who: kept for two seconds", body::who(g_now + 1999) == 1 && g.hashAsked == 2);
    check("who: then asked again", body::who(g_now + 2000) == -1 && g.hashAsked == 3);
    fresh();
    check("who: by the permanent record when the character says 0", body::who(g_now) == 0 && g.records == 1);
    g.you = kLucia;
    check("who: the same for Lucia, one record each", body::who(g_now) == 1 && g.records == 2);
    g.you = kStranger;
    for (int i = 0; i < 20; ++i) body::who(g_now += 2000);
    check("who: somebody else, and no record is asked for again", body::who(g_now) == -1 && g.records == 2);
    g.you = {};
    check("who: nobody", body::who(g_now) == -1);
    fresh();
    g.noRecords = true;
    for (int i = 0; i < 14; ++i) body::who(g_now += 2000);
    check("who: no record: asked once", g.records == 2 && body::who(g_now) == -1);
    for (int i = 0; i < 2; ++i) body::who(g_now += 2000);
    check("who: and again after thirty seconds", g.records == 4);
    fresh();
    become();
    check("who: a borrowed body is nobody", body::who(g_now) == -1);
}

// ---- The borrowed body ------------------------------------------------------------------------------------------------
void going() {
    fresh();
    check("become: at the start you are yourself", body::phase() == Phase::self && !body::changing() && !body::borrowed() && !body::ownPerson().valid());
    check("become: asked", body::become(kMandy, "test", g_now).outcome == Outcome::waiting && body::changing() && !body::borrowed());
    check("become: half a metre above you, the free camera goes off", near3(g.madeAt, {10, 20, 30.5f}) && g.cameraOff == 1);
    const Answer twice = body::become(kBrian, "test", g_now);
    check("become: not two at a time", twice.outcome == Outcome::busy && twice.text == "Body change: still switching, try again in a moment");
    until(5000);
    check("become: waits for the person without a word", g.changes == 0 && body::changing() && g.you == kJason);
    of(kJason).at = {11, 21, 31};  // you walk on meanwhile
    g.state = 2, tick(), g.state = 1;
    check("become: asked with our flags, for a person of ours", g.changes == 1 && g.flags == 4 && !g.crooked && g.people[g.made[0]].ours);
    const Answer done = tick();
    const Ped you = g.you;
    check("become: done", done.outcome == Outcome::done && done.text == "Body change done - use 'Back to my character' before you save", done.text);
    check("become: you are the new person", you.b == g.made[0] && body::phase() == Phase::borrowed && body::borrowed() && body::ownPerson() == kJason);
    check("become: where and as you stood", near3(of(you).at, {11, 21, 31}) && near2(of(you).heading, 1.5f));
    check("become: your own person is hidden 25 m below", hidden(kJason) && near3(of(kJason).at, {11, 21, 6}));
    tick();
    check("become: the new one is seen", of(you).visible);
    of(you).visible = false, until(1000);
    check("become: for two seconds, whatever the game does", of(you).visible);
    until(1500), of(you).visible = false, until(100);
    check("become: later not any more", !of(you).visible);
    of(you).at = {100, 0, 5}, of(kJason).visible = true, until(1100);
    check("borrowed: your own person follows below, hidden again", near3(of(kJason).at, {100, 0, -20}) && hidden(kJason));

    // Into the next one.
    const Ped second = become(kBrian);
    check("become: from one body into the next", second != you && g.deleted == std::set<uint64_t>{you.b} && body::ownPerson() == kJason && hidden(kJason) && body::borrowed());
    // And back.
    check("back: asked", body::back(g_options, g_now).outcome == Outcome::waiting && body::phase() == Phase::returning && body::borrowed());
    check("back: not twice", body::back(g_options, g_now).outcome == Outcome::busy);
    const Answer home = tick();
    check("back: done", home.outcome == Outcome::done && home.text == "Back to your story character" && g.you == kJason, home.text);
    check("back: seen, solid, where you stood", shown(kJason) && near3(of(kJason).at, {100, 0, 5}));
    check("back: the borrowed one is gone", g.deleted.count(second.b) && body::phase() == Phase::self && !body::borrowed() && !body::ownPerson().valid());
    check("back: nothing to do", body::back(g_options, g_now).text == "Body change: you are your own character");
    check("become: everybody that was made is gone again", g.made.size() == 2 && g.deleted.size() == 2 && !g.crooked);

    fresh();
    g_options.gameFlags = true;
    become();
    check("become: with the game's own flags", g.flags == 2);
    fresh();
    g.rows.unseen = true;
    of(become()).visible = false, until(500);
    check("become: whoever is invisible stays so", !of(g.you).visible);
    fresh();
    g.ghost = true;
    of(become()).visible = false, until(500);
    check("become: a ghost as well", !of(g.you).visible);
}
void notPossible() {
    const auto refused = [](const char* what, const char* text, uint64_t model = kMandy) {
        const Answer a = body::become(model, "test", g_now);
        check(what, !a.ok() && a.text == text && g.ticket == 0 && body::phase() == Phase::self, a.text);
    };
    const char* const later = "Body change: not now - wait until you are alive and free and the game neither loads nor saves";
    fresh(), g.car = kCar;
    refused("become: not in a vehicle", "Body change: get out of the vehicle first");
    fresh();
    refused("become: not what you are", "Body change: you already are that model", kJasonModel);
    refused("become: no model", "Body change: the game did not create the ped (see the VINCOHook log)", 0);
    g.refuse = true;
    refused("become: the hook makes no person", "Body change: the game did not create the ped (see the VINCOHook log)");
    for (bool World::*what : {&World::saving, &World::loading, &World::faded, &World::switching}) fresh(), g.*what = true, refused("become: not while the game loads, saves or switches", later);
    fresh(), of(kJason).dead = true, refused("become: not dead", later);
    fresh(), of(kJason).arrested = true, refused("become: not arrested", later);
    fresh(), g.you = {}, refused("become: nobody there", later);

    fresh();
    body::become(kMandy, "test", g_now), g.state = 3;
    check("become: the game makes no such person", tick().text == "Body change: the game did not create the ped (see the VINCOHook log)" && body::phase() == Phase::self && shown(kJason));
    fresh();
    body::become(kMandy, "test", g_now);
    until(19900);
    check("become: twenty seconds of patience", body::changing());
    check("become: then no more", until(200).outcome == Outcome::failed && body::phase() == Phase::self);
    g.state = 2, tick(), g.state = 1;
    check("become: who comes too late is sent away", g.made.size() == 1 && g.deleted.size() == 1 && g.changes == 0 && g.you == kJason);
    fresh();
    body::become(kMandy, "test", g_now);
    g.car = kCar, g.state = 2;
    check("become: you got into a car meanwhile", tick().text == "Body change: get out of the vehicle first" && g.deleted.size() == 1 && g.changes == 0 && body::phase() == Phase::self);

    fresh();
    g.moves = false;
    become();
    check("not moved: a second and a half to do it", body::changing());
    const Answer a = until(1600);
    check("not moved: nothing changed", a.text == "Body change: control did not move to the new ped - nothing changed" && g.deleted.size() == 1 && shown(kJason) && g.you == kJason && body::phase() == Phase::self, a.text);
    fresh();
    const Ped first = become();
    g.moves = false, become(kBrian), until(1600);
    check("not moved: from a borrowed body you stay in that one", g.you == first && body::phase() == Phase::borrowed && g.people.count(first.b) && hidden(kJason) && g.deleted.size() == 1);
    g.moves = true, body::back(g_options, g_now), tick();
    check("not moved: and still find back", g.you == kJason && shown(kJason) && g.deleted.size() == 2);
}
// From one borrowed body into the next you walk on while it loads and while the control moves, whenever that falls between two holds.
void walkingOn() {
    int wrong = 0, notBelow = 0;
    std::string first;
    const auto walk = [](uint64_t ms) {
        for (uint64_t end = g_now + ms; g_now < end;) of(g.you).at.x += 0.1f, of(g.you).heading += 0.001f, tick();
    };
    for (const uint64_t slow : {0, 300, 1200})
        for (uint64_t extra = 0; extra < 1100; extra += 16) {
            fresh(), become(), until(1100);
            body::become(kBrian, "test", g_now), walk(3000 + extra);
            g.moves = !slow, g.state = 2, tick(), g.state = 1;
            if (slow) {
                walk(slow);
                if (std::fabs(of(kJason).at.x - of(g.you).at.x) > 7.f || !near2(of(kJason).at.z, 5.f) || !hidden(kJason)) ++notBelow;
                g.you = {9, g.made.back()};
            }
            const Person stood = of(g.people.count(g.made[0]) ? Ped{9, g.made[0]} : g.you);
            tick();
            const Person& now = of(g.you);
            if (g.you.b != g.made.back() || !near3(now.at, stood.at) || !near2(now.heading, stood.heading)) {
                if (!wrong++) first = "stood at " + std::to_string(stood.at.x) + ", put to " + std::to_string(now.at.x);
            }
        }
    check("next body: where and as you stood, at every moment", !wrong, std::to_string(wrong) + " wrong; " + first);
    check("next body: until the control moves your own person is below you, not below the new one", !notBelow, std::to_string(notBelow));
}
void comingBack() {
    // The game does not give the control back.
    fresh();
    Ped you = become();
    g.moves = false;
    body::back(g_options, g_now);
    check("back: your own person is shown first", shown(kJason));
    const Answer a = until(1600);
    check("back: did not come back", a.text == "Body change: control did not come back - try again" && hidden(kJason) && body::phase() == Phase::borrowed && g.people.count(you.b), a.text);
    check("back: hidden below again", near3(of(kJason).at, {10, 20, 5}));
    g.moves = true, body::back(g_options, g_now), tick();
    check("back: the second time", g.you == kJason && shown(kJason));
    fresh();
    you = become(), g.car = kCar, of(you).heading = 0;
    body::back(g_options, g_now);
    check("back: out of a car, beside it", near3(of(kJason).at, {7.5f, 20, 30}));

    // Asked for while the way there still runs.
    fresh();
    body::become(kMandy, "test", g_now), tick();
    check("back: while the person is under way", body::back(g_options, g_now).ok());
    tick();
    check("back: then nothing happens at all", body::phase() == Phase::self && g.changes == 0);
    g.state = 2, until(100);
    check("back: and who comes is sent away", g.deleted.size() == 1 && g.you == kJason);
    fresh();
    body::become(kMandy, "test", g_now), g.state = 2, tick(), g.state = 1;
    body::back(g_options, g_now), tick(), tick();
    check("back: while the control moves", g.you == kJason && shown(kJason) && body::phase() == Phase::self && g.deleted.size() == 1 && g.changes == 2);

    fresh();
    you = become(), g.moves = false, body::become(kBrian, "test", g_now), g.state = 2, tick(), g.state = 1;
    check("back: while the control moves into the next body", body::back(g_options, g_now).outcome == Outcome::waiting);
    until(1400), g.moves = true;
    const Answer home = until(300);
    check("back: that move fails, you get home all the same", home.text == "Back to your story character" && g.you == kJason && shown(kJason) && body::phase() == Phase::self && g.deleted.size() == 2, home.text);
    fresh();
    g.moves = false, body::become(kMandy, "test", g_now), g.state = 2, tick(), g.state = 1, body::back(g_options, g_now);
    check("back: the first move fails: you are yourself, and nothing is said", until(3000).text.empty() && g.you == kJason && shown(kJason) && body::phase() == Phase::self && g.deleted.size() == 1);

    // Control came back by itself.
    fresh();
    you = become();
    of(you).at = {50, 50, 50}, until(1100), g.you = kJason, tick();
    check("scene: your own person is yourself again", shown(kJason) && near3(of(kJason).at, {50, 50, 50}) && body::phase() == Phase::self && !g.people.count(you.b));
    fresh();
    you = become();
    of(kJason).at = {-5, -5, 1}, g.you = kJason, tick();
    check("scene: and stays where it put you", near3(of(kJason).at, {-5, -5, 1}) && shown(kJason));
    fresh();
    become(), until(1100), g.you = kLucia, tick();
    check("switch to Lucia: Jason is free again, where you were", shown(kJason) && near3(of(kJason).at, {10, 20, 30}) && body::phase() == Phase::self && g.people.count(kLucia.b) && body::who(g_now) == 1);
    fresh();
    body::become(kMandy, "test", g_now), g.you = kLucia, tick();
    check("switch to Lucia on the way: nobody is deleted", g.people.count(kJason.b) && g.people.count(kLucia.b) && g.changes == 0 && body::phase() == Phase::self);
    fresh();
    g.moves = false, body::become(kMandy, "test", g_now), g.state = 2, tick(), g.state = 1, g.you = kLucia, tick();
    check("switch to Lucia while the control moves: only the new one goes", g.people.count(kJason.b) && g.people.count(kLucia.b) && g.deleted.size() == 1 && body::phase() == Phase::self);

    // Into somebody else, alive and well: a scene, a switch.
    const auto somebody = [&](const char* what, const Ped& other) {
        until(1100);
        const Ped before = g.you;
        g.you = other, tick();
        check(what, body::phase() == Phase::self && shown(kJason) && near3(of(kJason).at, {10, 20, 30}) && !g.people.count(before.b));
        body::back(g_options, g_now), until(3000);
        check("scene: whom the game gave you is never deleted", g.people.count(other.b) == 1 && g.you == other);
    };
    fresh(), become(), g.people[0x950].model = 0x9999;
    somebody("scene: a person of another kind", {9, 0x950});
    fresh(), become(), g.people[0x951].model = kMandy;
    somebody("scene: one of the same kind while yours lives", {9, 0x951});
    fresh(), of(become()).dead = true, g.people[0x952].model = 0x9999;
    g_options.byItself = false;
    somebody("scene: another kind after a death", {9, 0x952});
    fresh(), g.noRecords = true, become();
    somebody("switch to Lucia, whom the game does not name", kLucia);

    // Asked for while nobody is there.
    fresh();
    you = become(), until(1100), of(you).at = {40, 50, 60}, g.you = {};
    check("back: nobody is there, it waits", body::back(g_options, g_now).outcome == Outcome::waiting && g.changes == 1 && hidden(kJason));
    until(1000);
    check("back: your own person stays hidden where it was", hidden(kJason) && near3(of(kJason).at, {10, 20, 5}));
    g.you = you, tick(), tick();
    check("back: then where you stand", g.you == kJason && shown(kJason) && near3(of(kJason).at, {40, 50, 60}) && !g.people.count(you.b));
    fresh();
    you = become(), until(1100), g.you = {}, body::back(g_options, g_now), g.you = kJason, tick();
    check("back: or where the game puts you back", shown(kJason) && near3(of(kJason).at, {10, 20, 30}) && body::phase() == Phase::self);
    fresh();
    you = become(), until(1100), g.people.erase(you.b), body::back(g_options, g_now);
    check("back: a person that is no more is no place either", near3(of(kJason).at, {10, 20, 5}) && hidden(kJason));

    // Many called off: each comes sooner or later, and goes.
    fresh();
    for (int i = 0; i < 12; ++i) body::become(kMandy, "test", g_now), tick(), body::back(g_options, g_now), tick();
    g.state = 2, until(100);
    check("back: twelve called off, all twelve sent away", g.made.size() == 12 && g.deleted.size() == 12 && g.you == kJason, std::to_string(g.deleted.size()));

    // Gone.
    fresh();
    you = become();
    g.people.erase(kJason.b);
    const Answer gone = until(3000);
    check("own person gone: load the last save", gone.text == "Body change: your story character is gone - load the last save" && g.you == you, gone.text);
    check("own person gone: said once", until(3000).text.empty());
    check("own person gone: back says it again", body::back(g_options, g_now).text == gone.text && body::borrowed());
    fresh();
    become();
    g.people.clear(), g.people[0x900].model = kJasonModel, g.you = {9, 0x900}, g.played = {{kJasonHash, g.you}};
    const Answer load = tick();
    check("load: all forgotten, without a word", load.text.empty() && body::phase() == Phase::self && body::who(g_now += 40000) == 0);
    fresh();
    you = become(), g.you = {}, until(3000);
    check("load: nobody there for a while", body::phase() == Phase::borrowed);
    g.you = you, tick();
    check("load: and then as before", body::phase() == Phase::borrowed && hidden(kJason));
}
// The menu is loaded anew while you play a borrowed body.
void reloaded() {
    fresh();
    const Ped you = become();
    body::startAnew();
    g.you = {};
    check("reload: nobody there yet", !body::takeUp(kJason, g_now) && body::phase() == Phase::self);
    g.you = you;
    check("reload: taken up", body::takeUp(kJason, g_now) && body::borrowed() && body::ownPerson() == kJason && hidden(kJason) && until(3000).text.empty() && body::phase() == Phase::borrowed);
    body::back(g_options, g_now);
    const Answer home = until(3000);
    check("reload: and the way back works", g.you == kJason && shown(kJason) && home.text == "Back to your story character" && !g.people.count(you.b), home.text);
    fresh();
    become(), body::startAnew(), g.you = kJason;
    check("reload: you are yourself again: seen, solid, free", body::takeUp(kJason, g_now) && shown(kJason) && !body::borrowed());
    fresh();
    body::become(kMandy, "test", g_now);
    check("reload: nobody made yet", !body::onTheWay().valid());
    g.state = 2, tick();
    check("reload: made, but without the control", body::onTheWay().valid() == body::changing());
}
void byItself() {
    fresh();
    Ped you = become();
    of(you).dead = true;
    until(2400);
    check("death: two seconds and a half", body::phase() == Phase::borrowed);
    const Answer died = until(300);
    check("death: back to your own", died.text == "The borrowed ped died: back to your story character" && g.you == kJason && shown(kJason), died.text);
    fresh();
    you = become();
    of(you).dead = true, until(2000), of(you).dead = false, until(1000), of(you).dead = true, until(2000);
    check("death: revived counts from the start", body::phase() == Phase::borrowed);
    fresh();
    you = become();
    of(you).arrested = true, until(10000);
    check("arrest: as long as it lasts nothing", body::phase() == Phase::borrowed);
    of(you).arrested = false, until(1900);
    check("arrest: two seconds after it", body::phase() == Phase::borrowed);
    const Answer free = until(200);
    check("arrest: back to your own", free.text == "Arrested as the borrowed ped: back to your story character" && g.you == kJason, free.text);
    fresh();
    g_options.byItself = false;
    you = become();
    of(you).dead = true, until(10000), of(you).dead = false, of(you).arrested = true, until(1000), of(you).arrested = false, until(5000);
    check("switched off: you stay", g.you == you && body::phase() == Phase::borrowed);
    g_options.byItself = true, until(5000);
    check("switched on later: the past does not count", g.you == you);
    fresh();
    you = become();
    g.moves = false, of(you).dead = true;
    until(60000);
    check("death: three tries, then it waits for you", g.changes == 1 + 3, std::to_string(g.changes));
    fresh();
    you = become();
    of(you).dead = true, until(500);
    g.people[0x901].model = kMandy, g.people[0x901].at = {1, 1, 1}, g.you = {9, 0x901}, until(1100);
    check("a new person of the same kind after a death: still borrowed", body::phase() == Phase::borrowed && hidden(kJason) && near3(of(kJason).at, {1, 1, -24}));
    body::back(g_options, g_now), tick();
    check("and the way back is open", g.you == kJason && shown(kJason) && !g.people.count(0x901));
    check("a new person of the same kind: the dead one is gone as well", !g.people.count(you.b));

    // The same while the next body or your own person is on its way.
    fresh();
    you = become(), body::become(kBrian, "test", g_now), tick();
    of(you).dead = true, g.people[0x902].model = kMandy, g.you = {9, 0x902}, tick();
    check("a new person while the next body is on its way: it goes on", body::changing() && g.changes == 1 && !g.people.count(you.b) && hidden(kJason));
    g.state = 3, tick(), body::back(g_options, g_now), tick();
    check("and the way back is open", g.you == kJason && shown(kJason) && !g.people.count(0x902));
    fresh();
    you = become(), g.moves = false, of(you).dead = true, body::back(g_options, g_now);
    g.people[0x903].model = kMandy, g.you = {9, 0x903}, until(1600);
    check("a new person on the way back: still borrowed", body::phase() == Phase::borrowed && hidden(kJason) && !g.people.count(you.b));
    g.moves = true, body::back(g_options, g_now), tick();
    check("and back the second time", g.you == kJason && shown(kJason) && !g.people.count(0x903));
    fresh();
    you = become(), of(you).arrested = true, until(500);
    g.people[0x904].model = kMandy, g.you = {9, 0x904}, tick();
    check("a new person after an arrest: still borrowed, then back by itself", body::phase() == Phase::borrowed && until(2100).outcome == Outcome::done && g.you == kJason && !g.people.count(0x904));
    // The same with the way back by itself switched off: recognised for a minute, however long nobody is there.
    const auto later = [&](uint64_t freeMs, uint64_t awayMs) {
        fresh(), g_options.byItself = false;
        you = become(), of(you).arrested = true, until(3000), of(you).arrested = false, until(freeMs);
        if (awayMs) g.you = {}, until(awayMs);
        g.people[0x906].model = kMandy, g.you = {9, 0x906}, tick();
        return body::borrowed();
    };
    check("switched off, a new person after an arrest: still borrowed", later(100, 0) && hidden(kJason) && !g.people.count(you.b));
    until(10000);
    check("and you stay", g.you.b == 0x906 && body::phase() == Phase::borrowed);
    body::back(g_options, g_now), tick();
    check("and the way back is open", g.you == kJason && shown(kJason) && !g.people.count(0x906));
    check("the same after a long load", later(5000, 90000));
    check("long after the arrest it is a scene", !later(61000, 0) && shown(kJason) && g.people.count(0x906));

    // The body dies or is arrested while the next one is still on its way.
    fresh();
    you = become(), g.state = 1, body::become(kBrian, "test", g_now), until(1000), of(you).dead = true, until(2400);
    check("death while the next body loads: two seconds and a half", body::phase() == Phase::going);
    const Answer dead = until(300);
    check("death while the next body loads: back to your own", dead.text == "The borrowed ped died: back to your story character" && g.you == kJason && shown(kJason) && body::phase() == Phase::self, dead.text);
    g.state = 2, until(100);
    check("death while the next body loads: who comes later is sent away", g.you == kJason && g.made.size() == 2 && g.deleted.size() == 2);
    fresh();
    you = become(), g.state = 1, body::become(kBrian, "test", g_now), of(you).arrested = true, until(1000), of(you).arrested = false, until(1900);
    check("arrest while the next body loads: two seconds after it", body::phase() == Phase::going);
    const Answer let = until(200);
    check("arrest while the next body loads: back to your own", let.text == "Arrested as the borrowed ped: back to your story character" && g.you == kJason, let.text);
    fresh(), g_options.byItself = false;
    you = become(), g.state = 1, body::become(kBrian, "test", g_now), of(you).dead = true, until(5000);
    check("death while the next body loads, switched off: it goes on", g.you == you && body::phase() == Phase::going);
    fresh();
    you = become(), of(you).dead = true, until(2000), g.you = {}, until(5000), g.people[0x907].model = kMandy, g.you = {9, 0x907}, until(3000);
    check("a new person long after the death: alive, so it does not go home", g.you.b == 0x907 && body::phase() == Phase::borrowed);
    // A body whose successor could not be made: the kind of the one you wear counts, not of the one you asked for.
    fresh();
    you = become(), g.state = 3, body::become(kBrian, "test", g_now), tick(), of(you).dead = true, tick();
    g.people[0x905].model = kMandy, g.you = {9, 0x905}, tick();
    check("a new person after a change that failed: still borrowed", body::phase() == Phase::borrowed && !g.people.count(you.b));
    fresh();
    body::remove(kJason), become(), body::remove(kJason);
    check("remove: never you, never your hidden person", g.people.count(kJason.b) == 1);
}

// ---- The character replacer -------------------------------------------------------------------------------------------
void replacer() {
    const Answer waiting{Outcome::waiting, 0, {}}, quiet{}, done{Outcome::done, 1, {}}, failed{Outcome::failed, 0, {}};
    uint64_t t = 1000;
    const auto attempt = [&](body::Tries& r, const Answer& end) {
        r.begun(waiting, t += 5000);
        r.seen(quiet, true, t += 16), r.seen(end, false, t += 16);
        r.seen(quiet, false, t += 16);
    };
    body::Tries r;
    attempt(r, failed), attempt(r, failed);
    check("replacer: after two failures the third try", !r.resting(t));
    r.begun(waiting, t += 5000);
    check("replacer: while it runs nothing is known", !r.resting(t));
    r.seen(quiet, true, t += 16), r.seen(done, false, t += 16);
    check("replacer: it works: no rest", !r.resting(t));
    attempt(r, failed), attempt(r, failed);
    check("replacer: and the count begins anew", !r.resting(t));
    attempt(r, failed);
    check("replacer: three in a row fail: a minute of rest", r.resting(t) && r.resting(t + 59900) && !r.resting(t + 60000));
    t += 70000;
    attempt(r, failed), attempt(r, failed);
    check("replacer: after it three more", !r.resting(t));
    r.begun(failed, t += 5000);
    check("replacer: a try that cannot even begin counts", r.resting(t));
    r = {};
    for (int i = 0; i < 9; ++i) attempt(r, quiet), r.seen(failed, false, t += 16);
    check("replacer: called off or by hand, that is no failure of it", !r.resting(t));

    // With the real changes, in the order of the menu's tick.
    fresh(), r = {};
    const auto real = [&](bool works) {
        g.moves = works;
        r.begun(body::become(kMandy, "test", g_now), g_now), g.state = 2;
        for (int i = 0; i < 120; ++i, g.state = 1) {
            const Answer a = tick();
            r.seen(a, body::changing(), g_now);
        }
        return r.resting(g_now);
    };
    check("replacer: the third real try works", !real(false) && !real(false) && !real(true) && body::borrowed());
    fresh(), r = {};
    check("replacer: the third real try fails", !real(false) && !real(false) && real(false) && !body::borrowed());
}

// ---- The shape: what it asks for --------------------------------------------------------------------------------------
void arithmetic() {
    std::set<uint32_t> ids;
    std::set<std::string> names;
    int with = 0, groups = 0;
    for (int i = 0; i < shape::kControls; ++i) {
        const auto& c = shape::kList[i];
        ids.insert(c.more), names.insert(c.name);
        if (c.less) ids.insert(c.less), ++with;
        groups += i == 0 || shape::kList[i - 1].group != c.group;
    }
    check("list: 36 controls with their own ids and names, 19 with a second id", names.size() == 36 && with == 19 && ids.size() == 55 && !ids.count(0));
    check("list: the controls of a group stand together", groups == shape::kRegions);
    check("list: found by both ids", shape::find(0xFBC18785u) == shape::find(0x47164EB7u) && shape::find(0xFBC18785u) >= 0 && shape::find(0) == -1 && shape::find(1) == -1);

    const int chestFat = shape::find(0xFBC18785u), chestMuscle = shape::find(0xF8CA1901u), bust = shape::find(0x377B0101u);
    shape::Rows r;
    check("wish: nothing", shape::wished(r, 0, chestFat) == 0);
    r.fat = 3, r.muscle = 0, r.group[0] = 4;
    check("wish: region + overall + single", shape::wished(r, 5, chestFat) == 80 && shape::wished(r, 5, chestMuscle) == 5 && shape::wished(r, 5, bust) == 55);
    r.fat = 6;
    check("wish: not above 100", shape::wished(r, 100, chestFat) == 100);
    r.fat = r.group[0] = 0;
    check("wish: not below -100", shape::wished(r, -50, chestFat) == -100);
    r.fat = 99, r.group[0] = -7;
    check("wish: rows with nonsense", shape::wished(r, 0, chestFat) == 50);

    const auto is = [](shape::Pair p, float more, float less) { return near2(p.more, more) && near2(p.less, less); };
    check("aim: more", is(shape::aimed({0.25f, 0.125f}, true, 50), 0.75f, 0.125f));
    check("aim: less goes onto the other id", is(shape::aimed({0.25f, 0.125f}, true, -50), 0.25f, 0.625f));
    check("aim: without the other id it goes below", is(shape::aimed({0.25f, 0}, false, -50), -0.25f, 0));
    check("aim: between -0.5 and 1.5", is(shape::aimed({1.f, 0}, false, 100), 1.5f, 0) && is(shape::aimed({-0.25f, 0}, false, -100), -0.5f, 0));
    check("aim: 0 is the own value, whatever it is", is(shape::aimed({1.7f, -0.9f}, true, 0), 1.7f, -0.9f));

    shape::Fights f;
    bool any = false;
    for (int i = 0; i < 45; ++i) any = any || f.again(3, 1000 + i * 60);
    check("fight: 45 times within three seconds are all right", !any && !f.left(3) && f.count() == 0);
    check("fight: the 46th time it is left alone", f.again(3, 3999) && f.left(3) && f.count() == 1 && !f.left(4));
    for (int i = 0; i < 1000; ++i) any = any || f.again(4, 100000 + i * 100);
    check("fight: ten a second go on for ever", !any && f.count() == 1);

    shape::Rest rest;
    check("rest: at first none", rest.over(0));
    rest.after(0.02, 1000);
    check("rest: twenty times the work", !rest.over(1000.39) && rest.over(1000.41));
    rest.after(80, 1000);
    check("rest: half a second at most", !rest.over(1499) && rest.over(1500));
}

// ---- The shape: in made-up memory -------------------------------------------------------------------------------------
struct Entry {
    uint32_t id, type;
    uint16_t other, place;
};
constexpr uint32_t kType = 0x2DEEFADD;
struct Memory {
    alignas(16) uint8_t object[0x100] = {}, holder[0x900] = {}, outer[0x20] = {}, inner[0x900] = {}, element[0x20] = {}, data[0x400] = {}, store[0x80] = {};
    std::vector<Entry> list;
    std::vector<float> value;
    int sets = 0;
    bool faultLookup = false, faultHolder = false, faultSetter = false;
    int lookups = 0, holders = 0, slow = 0;
    Ped asked{};
    float scale = 1.03f;  // of the height
    int locked = 0, taken = 0, heights = 0, scaled = 0;
} m;
std::map<uint32_t, float> g_own;  // what the game gives this body
template <class T>
void at(uint8_t* where, uint32_t offset, const T& v) { std::memcpy(where + offset, &v, sizeof v); }
uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }
void breakDown() { *reinterpret_cast<volatile int*>(8) = 1; }

uint64_t bodyOf(const Ped* p) {
    ++m.lookups;
    m.asked = *p;
    if (m.slow) Sleep(static_cast<DWORD>(m.slow));
    if (m.faultLookup) breakDown();
    return g.people.count(p->b) ? address(m.object) : 0;
}
uint64_t partsHolder(uint32_t id) {  // 0 is a place in the game's table like any other: somebody's record stands there
    ++m.holders;
    if (m.faultHolder) breakDown();
    return id == 0x4711 || !id ? address(m.holder) : 0;
}
void setControl(uint64_t store, uint32_t id, float v) {
    if (m.faultSetter) breakDown();
    ++m.sets;
    if (store != address(m.store)) return;
    for (const Entry& e : m.list)
        if (e.id == id) m.value[e.place] = v;
}

constexpr uint8_t kN1 = 0x21, kN2 = 0x42, kN3 = 0x07, kIndex = 5;
void wire() {  // everything in its place
    m = Memory{};
    at(m.object, 0x9C, 0x4711u);
    const auto put = [](uint8_t* holder, uint8_t number, uint8_t slot, int nth, const void* target) {
        uint8_t slots[6];
        std::fill(std::begin(slots), std::end(slots), uint8_t{0x1E});
        slots[nth] = slot;
        std::memcpy(holder + 0x18 + number * 6, slots, 6);
        at(holder, 0xA0u + slot * 8u, address(target));
    };
    // The lists of slots reach over the pointers when the numbers are high: the made-up ones stay clear of that.
    put(m.holder, kN1, 0xF0, 0, m.outer);
    at(m.outer, 8, address(m.inner));
    put(m.inner, kN2, 0xE0, 3, m.element);
    at(m.element, 0x18, address(m.data));
    at(m.data, 0xC0u + kN3, kIndex);
    at(m.data, 0x10u + kIndex * 8u, address(m.store));
    // Some of ours, some of others, in no order, with holes.
    g_own.clear();
    uint16_t place = 3;
    m.list.push_back({0xAAAAAAAA, 0x12345678, 0, 1});
    for (int i = shape::kControls - 1; i >= 0; --i)
        for (const uint32_t id : {shape::kList[i].less, shape::kList[i].more}) {
            if (!id || i == shape::kControls - 1) continue;  // the last control is not on this body
            m.list.push_back({id, kType, 0, place});
            m.value.resize(place + 1u, 9.f);
            m.value[place] = g_own[id] = 0.01f * static_cast<float>(place % 40);
            place += 2;
        }
    m.list.push_back({shape::kList[0].more, 0x55555555, 0, 1});  // the right id of another kind
    at(m.store, 0x20, address(m.list.data())), at(m.store, 0x50, static_cast<uint32_t>(m.list.size())), at(m.store, 0x68, address(m.value.data()));
}
float now(uint32_t id) {
    for (const Entry& e : m.list)
        if (e.id == id && e.type == kType) return m.value[e.place];
    return NAN;
}

constexpr uint32_t kSize = 0xB06D000, kBodyOf = 0x526E340, kPartsHolder = 0x4D9FA40, kSetControl = 0x4F95310;
constexpr uint32_t kNumbers[] = {0xABC3B18, 0x99A9FE8, 0xA95DF30};
uint8_t* g_game = nullptr;
bool makeGame() {
    g_game = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_NOACCESS));
    if (!g_game) return false;
    for (const uint32_t rva : kNumbers) VirtualAlloc(g_game + rva, 1, MEM_COMMIT, PAGE_READWRITE);
    g_game[kNumbers[0]] = kN1, g_game[kNumbers[1]] = kN2, g_game[kNumbers[2]] = kN3;
    if (!vtest::standIn(g_game, kBodyOf, &bodyOf) || !vtest::standIn(g_game, kPartsHolder, &partsHolder) || !vtest::standIn(g_game, kSetControl, &setControl)) return false;
    g_table.gameBase = g_game, g_table.gameSize = kSize;
    return true;
}
void freshShape() {
    fresh(), wire();
    vinco::image::startAnew();
}

void way() {
    freshShape();
    shape::Values v;
    const bool there = shape::read(kJason, v);
    int right = 0;
    for (int i = 0; i < shape::kControls; ++i) {
        const auto& c = shape::kList[i];
        right += v.has[i * 2] && near2(v.value[i * 2], g_own[c.more]);
        right += c.less && v.has[i * 2 + 1] && near2(v.value[i * 2 + 1], g_own[c.less]);
    }
    check("way: all values of this body, none of others", there && v.count == 54 && right == 54 && m.asked == kJason, std::to_string(v.count) + " " + std::to_string(right) + " " + shape::whyNot());
    const auto broken = [](const char* what, auto&& breakIt) {
        freshShape();
        breakIt();
        shape::Values w;
        check(what, !shape::read(kJason, w) && w.count == 0 && shape::usable());
    };
    broken("way: no body", [] { g.people.clear(); });
    broken("way: no holder", [] { at(m.object, 0x9C, 1u); });
    broken("way: somebody who is being removed has no number", [] { at(m.object, 0x9C, 0u); });
    check("way: the number 0 is not looked up", m.lookups == 1 && m.holders == 0, std::to_string(m.holders));
    broken("way: no first slot", [] { std::memset(m.holder + 0x18 + kN1 * 6, 0x1E, 6); });
    broken("way: no first part", [] { at(m.holder, 0xA0 + 0xF0 * 8, uint64_t{0}); });
    broken("way: nothing inside", [] { at(m.outer, 8, uint64_t{0}); });
    broken("way: no second slot", [] { std::memset(m.inner + 0x18 + kN2 * 6, 0x1E, 6); });
    broken("way: no second part", [] { at(m.inner, 0xA0 + 0xE0 * 8, uint64_t{0}); });
    broken("way: no data", [] { at(m.element, 0x18, uint64_t{0}); });
    broken("way: no index", [] { at(m.data, 0xC0u + kN3, uint8_t{0xFF}); });
    broken("way: no store", [] { at(m.data, 0x10u + kIndex * 8u, uint64_t{0}); });
    broken("way: no list", [] { at(m.store, 0x20, uint64_t{0}); });
    broken("way: an empty list", [] { at(m.store, 0x50, 0u); });
    broken("way: a list without end", [] { at(m.store, 0x50, 4097u); });
    broken("way: no values", [] { at(m.store, 0x68, uint64_t{0}); });
    broken("way: memory that is gone", [] { at(m.element, 0x18, uint64_t{0x123456789000}); });
}

int none[shape::kControls] = {};
struct Wish {
    int percent[shape::kControls] = {};
};
Wish wish(std::initializer_list<std::pair<uint32_t, int>> list) {
    Wish w;
    for (const auto& [id, percent] : list) w.percent[shape::find(id)] = percent;
    return w;
}
void passes() {
    constexpr uint32_t kChest = 0xFBC18785u, kChestLess = 0x47164EB7u, kWidth = 0x6C83D62Bu, kBicep = 0xC0FD5915u;
    freshShape();
    shape::Fights fights;
    shape::Shape s;
    check("pass: nothing wanted, the game is not asked", s.pass(kJason, none, g_now, fights) == 0 && m.lookups == 0);
    const Wish w = wish({{kChest, 60}, {kWidth, -25}});
    const float chest = g_own[kChest], less = g_own[kChestLess], width = g_own[kWidth];
    check("pass: three values are held", s.pass(kJason, w.percent, g_now, fights) == 3 && s.holds() && s.found() == 54);
    check("pass: more, less and below", near2(now(kChest), chest + 0.6f) && near2(now(kChestLess), less) && near2(now(kWidth), width - 0.25f) && m.sets == 2, std::to_string(m.sets));
    s.pass(kJason, w.percent, g_now += 16, fights);
    check("pass: what is right is not written again", m.sets == 2);
    const Wish other = wish({{kChest, -30}, {kWidth, -25}});
    s.pass(kJason, other.percent, g_now += 16, fights);
    check("pass: from more to less", near2(now(kChest), chest) && near2(now(kChestLess), less + 0.3f));
    check("pass: back to the own values", s.pass(kJason, none, g_now += 16, fights) == 0 && near2(now(kChest), chest) && near2(now(kChestLess), less) && near2(now(kWidth), width) && !s.holds());
    const int sets = m.sets;
    for (const Entry& e : m.list)
        if (e.id == kChest) m.value[e.place] = 0.99f;
    s.pass(kJason, none, g_now += 16, fights);
    check("pass: once, then the game has them", m.sets == sets && near2(now(kChest), 0.99f));

    // The game changes the store: the values lie elsewhere.
    s.pass(kJason, w.percent, g_now += 16, fights);
    m.list.push_back({0xBBBBBBBB, kType, 0, 0});
    for (Entry& e : m.list) e.place ^= 1;
    m.value.resize(200, 0.f);
    for (std::size_t i = 0; i + 1 < m.value.size(); i += 2) std::swap(m.value[i], m.value[i + 1]);
    at(m.store, 0x20, address(m.list.data())), at(m.store, 0x50, static_cast<uint32_t>(m.list.size())), at(m.store, 0x68, address(m.value.data()));
    for (const Entry& e : m.list)
        if (e.id == kChest) m.value[e.place] = 0.5f;
    s.pass(kJason, w.percent, g_now += 16, fights);
    check("pass: a new list is looked through at once", near2(now(kChest), chest + 0.6f), std::to_string(now(kChest)));

    // No number.
    freshShape();
    s = {};
    for (const Entry& e : m.list)
        if (e.id == kChest) m.value[e.place] = NAN;
    s.pass(kJason, w.percent, g_now, fights);
    check("pass: a value that is no number is left out", std::isnan(now(kChest)) && near2(now(kWidth), g_own[kWidth] - 0.25f) && m.sets == 1);

    // An animation sets a value back.
    freshShape();
    s = {}, fights = {};
    const Wish arms = wish({{kBicep, 50}, {kWidth, 50}});
    const auto setBack = [&] {
        for (const Entry& e : m.list)
            if (e.id == kBicep) m.value[e.place] = g_own[kBicep];
    };
    s.pass(kJason, arms.percent, g_now, fights);
    for (int i = 0; i < 45; ++i) setBack(), s.pass(kJason, arms.percent, g_now += 16, fights);
    check("animation: 45 times it is written again", near2(now(kBicep), g_own[kBicep] + 0.5f) && fights.count() == 0 && m.sets == 47);
    setBack(), s.pass(kJason, arms.percent, g_now += 16, fights);
    check("animation: the 46th time it is left to the game", near2(now(kBicep), g_own[kBicep]) && fights.count() == 1 && logged("Biceps") && m.sets == 47);
    s.pass(kJason, arms.percent, g_now += 60000, fights);
    check("animation: for the session, the others go on", near2(now(kBicep), g_own[kBicep]) && near2(now(kWidth), g_own[kWidth] + 0.5f) && s.holds());
    fights = {};
    for (int i = 0; i < 400; ++i) s.pass(kJason, wish({{kWidth, i % 100 + 1}}).percent, g_now += 16, fights);
    check("animation: moving a slider is none", fights.count() == 0 && s.holds());

    // Another person.
    freshShape();
    s = {}, fights = {};
    s.pass(kJason, w.percent, g_now, fights);
    m.value[m.list[1].place] = 0.3f;
    s.pass(kLucia, none, g_now, fights);
    check("pass: somebody else starts anew", !s.holds() && s.person() == kLucia);

    // Memory that cannot be read.
    freshShape();
    s = {};
    at(m.element, 0x18, uint64_t{0x123456789000});
    for (int i = 0; i < 100; ++i) s.pass(kJason, w.percent, g_now += 16, fights);
    const int asked = m.lookups;
    at(m.element, 0x18, address(m.data));
    s.pass(kJason, w.percent, g_now += 60000, fights);
    check("unreadable: three rounds half a second apart, then rest", asked == 3 && m.lookups == 3 && !s.holds() && logged("three times in a row"), std::to_string(asked));
    check("unreadable: another person is tried", s.pass(kLucia, w.percent, g_now, fights) == 3);

    // Faults.
    const auto faults = [&](const char* what, bool Memory::*which, const char* why) {
        freshShape();
        s = {}, m.*which = true;
        const int held = s.pass(kJason, w.percent, g_now, fights);
        m.*which = false;
        const int before = m.lookups;
        s.pass(kJason, w.percent, g_now += 60000, fights);
        check(what, held == shape::Shape::kNone && !shape::usable() && shape::whyNot() == why && m.lookups == before && g.notes == std::string("Body shape: locked - ") + why + "\n" && logged("C0000005"),
              shape::whyNot() + g.log);
    };
    faults("fault: looking for the body", &Memory::faultLookup, "a fault in the ped lookup - switched off for this session");
    faults("fault: looking for its parts", &Memory::faultHolder, "a fault in the entity lookup - switched off for this session");
    faults("fault: writing", &Memory::faultSetter, "a fault in the body setter - switched off for this session");

    // Another build, other code.
    freshShape();
    g_table.gameBuild = 1;
    check("build: another one", !shape::usable() && shape::whyNot() == "needs game build 1.0.2.1" && s.pass(kLucia, w.percent, g_now, fights) == shape::Shape::kNone && m.lookups == 0);
    g_table.gameBuild = 1794606036u;
    for (const uint32_t rva : {kBodyOf, kPartsHolder, kSetControl}) {
        freshShape();
        g_game[rva + 2] ^= 1;
        shape::Values v;
        check("build: one other byte in any of the three", !shape::usable() && shape::whyNot() == "the game's body routines differ from 1.0.2.1" && !shape::read(kJason, v) && m.lookups == 0);
        g_game[rva + 2] ^= 1;
    }
}

// ---- Your own shape ---------------------------------------------------------------------------------------------------
void yours() {
    constexpr uint32_t kChest = 0xFBC18785u, kBelly = 0xEFC858C0u;
    freshShape();
    shape::Rows rows;
    shape::tick(rows, g_now);
    check("yours: all rows at own, the game is not asked", m.lookups == 0 && g.hashAsked == 0);
    rows.fat = 3;
    shape::tick(rows, g_now), shape::tick(rows, g_now += 900);
    check("yours: a second after a load nothing is touched", m.sets == 0 && m.lookups == 0);
    Sleep(1), shape::tick(rows, g_now += 200);
    check("yours: then the overall fat", near2(now(kChest), g_own[kChest] + 0.25f) && near2(now(kBelly), g_own[kBelly] + 0.25f) && logged("Jason, 54 values"));
    shape::setSingle(shape::find(kChest), 25);
    shape::tick(rows, g_now += 16, true);
    check("yours: and a single value", near2(now(kChest), g_own[kChest] + 0.5f));
    const int sets = m.sets, before = m.lookups;
    body::become(kMandy, "test", g_now), g.state = 2, tick(), g.state = 1, tick();
    m.value.assign(m.value.size(), 0.2f);
    shape::tick(rows, g_now += 5000, true);
    check("yours: never a borrowed body", m.sets == sets && m.lookups == before);
    body::back(g_options, g_now), tick();
    shape::tick(rows, g_now += 5000, true);
    check("yours: again when you are yourself", m.sets > sets && near2(now(kChest), g_own[kChest] + 0.5f));
    rows = {}, shape::setSingle(shape::find(kChest), 0);
    shape::tick(rows, g_now += 16, true);
    check("yours: all back", near2(now(kChest), g_own[kChest]) && near2(now(kBelly), g_own[kBelly]) && shape::leftToGame() == 0);

    // The rest between two passes, with a game that needs 5 ms for each.
    freshShape();
    rows.fat = 3, m.slow = 5;
    shape::tick(rows, g_now), g_now += 2000;
    for (const ULONGLONG from = GetTickCount64(); GetTickCount64() - from < 350;) shape::tick(rows, g_now += 1);
    const int passes = m.lookups;
    check("yours: at most a twentieth of the time", passes >= 1 && passes <= 4, std::to_string(passes));
    for (int i = 0; i < 10; ++i) shape::tick(rows, g_now += 1, true);
    check("yours: unless it has to be at once", m.lookups == passes + 10);
}
std::string fileText() {
    std::ifstream in(g_folder / L"VINCO_Body.ini", std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void file() {
    const std::filesystem::path path = g_folder / L"VINCO_Body.ini";
    const auto now = [] { return GetTickCount64(); };
    const char* const head = "# VINCO: single body controls set in the character editor, in per cent. Keep this file on an update.\n";
    fresh();
    std::filesystem::remove(path);
    shape::keepSingle(now());
    check("file: none at first, none is written", g_writes == 0 && fileText().empty());
    const int chest = shape::find(0xFBC18785u), bicep = shape::find(0xC0FD5915u);
    shape::setSingle(chest, 25), shape::setSingle(bicep, -999), shape::setSingle(-1, 5), shape::setSingle(36, 5);
    check("single: within its limits", shape::single()[chest] == 25 && shape::single()[bicep] == -50);
    shape::setSingle(bicep, 43);
    check("single: in steps of five", shape::single()[bicep] == 45);
    const uint64_t changed = shape::singleChanged();
    shape::keepSingle(changed + 999);
    check("file: not before a second has passed", changed && g_writes == 0);
    shape::keepSingle(changed + 1000);
    check("file: written once", g_writes == 1 && fileText() == std::string(head) + "C0FD5915=45\nFBC18785=25\n" && !shape::singleChanged(), fileText());
    shape::keepSingle(changed + 9000), shape::setSingle(chest, 25), shape::keepSingle(changed + 19000);
    check("file: and not without a change", g_writes == 1);

    fresh();
    std::ofstream(path, std::ios::binary) << "# a remark\r\nFBC18785=25\r\n0BADF00D=70\r\nnonsense\r\n47164EB7\r\nc0fd5915=-20\r\n";
    shape::keepSingle(now());
    check("file: read by the ids", shape::single()[chest] == 25 && shape::single()[bicep] == -20 && !shape::singleChanged() && logged("2 single values"));

    fresh();
    const HANDLE other = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    shape::keepSingle(1000), shape::setSingle(bicep, 60), shape::keepSingle(now() + 100000);
    check("file: held by another program it is not written over", g_writes == 1);
    CloseHandle(other);
    shape::keepSingle(now() + 200000);
    check("file: but read when it is free", shape::single()[chest] == 25 && shape::single()[bicep] == 60);
    g_noWriting = true;
    shape::keepSingle(now() + 300000);
    shape::keepSingle(now() + 304000);
    check("file: cannot be written, tried again after five seconds", g_writes == 2 && shape::singleChanged() && logged("could not be written"));
    g_noWriting = false;
    shape::keepSingle(now() + 306000);
    check("file: and then it is", g_writes == 3 && fileText() == std::string(head) + "C0FD5915=60\nFBC18785=25\n");

    // Written directly, for a test or while the key for your own body is held: that never gets into the file.
    fresh();
    std::filesystem::remove(path);
    shape::keepSingle(1000), shape::setSingle(chest, 25);
    const uint64_t pending = shape::singleChanged();
    shape::single()[chest] = 60, shape::single()[bicep] = 60, shape::keepSingle(pending + 1000);
    check("file: a direct write over a change that still waits", shape::single()[chest] == 60 && fileText() == std::string(head) + "FBC18785=25\n", fileText());
    shape::setSingle(chest, 60), shape::keepSingle(now() + 60000);
    check("file: the same value set by the player is kept", fileText() == std::string(head) + "FBC18785=60\n", fileText());
    shape::single()[chest] = 0, shape::setSingle(chest, 60);
    check("file: set again over a direct write it counts at once", shape::single()[chest] == 60 && !shape::singleChanged());
    const int writes = g_writes;
    fresh();
    g_noFolder = true;
    shape::setSingle(chest, 50), shape::keepSingle(now() + 5000), shape::keepSingle(now() + 50000);
    check("file: without a folder the values still count", shape::single()[chest] == 50 && g_writes == writes);
    g_noFolder = false;
}

}  // namespace

// ---- The height: the file as the menu pulls it in, with the few things it needs of the menu ------------------------------
namespace menu_side {
bool g_labsEnabled = true;
Ped me() { return g.you; }
void logLine(const std::string& text) { g.log += text + "\n"; }
void notify(const std::string& text) { g.notes += text + "\n"; }
#include "../menu/character_height.inc"
}  // namespace menu_side
namespace {
void takeLock(uint64_t) { ++m.locked, ++m.taken; }
void giveLock(uint64_t) { --m.locked; }
uint64_t heightBody(uint32_t id) {  // 0 is a place in the game's table like any other: somebody's record stands there
    ++m.heights;
    return id == 0x4711 || !id ? address(&m.scale) : 0;
}
float scaleNow(uint64_t of) { return *reinterpret_cast<const float*>(of); }
void setScale(uint64_t of, float v, float) { ++m.scaled, *reinterpret_cast<float*>(of) = v; }
void clearScale(uint64_t of, float) { ++m.scaled, *reinterpret_cast<float*>(of) = 1.f; }
void applyScale() {}
void height() {
    namespace high = menu_side::vhheight;
    const bool stand = vtest::standIn(g_game, high::kRvaTake, &takeLock) && vtest::standIn(g_game, high::kRvaGive, &giveLock) && vtest::standIn(g_game, high::kRvaBody, &heightBody) &&
                       vtest::standIn(g_game, high::kRvaScaleNow, &scaleNow) && vtest::standIn(g_game, high::kRvaSetScale, &setScale) && vtest::standIn(g_game, high::kRvaClear, &clearScale) &&
                       vtest::standIn(g_game, high::kRvaApply, &applyScale);
    freshShape();
    float was = 0, now = 0;
    check("height: the game's functions are there", stand && high::ready(), g.log);
    check("height: set", high::scale(kJason, 1.2f, &was, &now) == high::kDone && near2(was, 1.03f) && near2(now, 1.2f) && near2(m.scale, 1.2f) && m.heights == 1 && !m.locked);
    check("height: only read", high::scale(kJason, -1.f, &was, &now) == high::kDone && near2(now, 1.2f) && m.scaled == 1 && !m.locked);
    check("height: the own one again", high::scale(kJason, 0.f, &was, &now) == high::kDone && near2(m.scale, 1.f) && m.scaled == 2 && !m.locked);
    for (const float want : {1.2f, 0.f, -1.f}) {
        freshShape();
        at(m.object, 0x9C, 0u);
        was = now = 7;
        const int answer = high::scale(kJason, want, &was, &now);
        check("height: somebody who is being removed has no number, and 0 is not looked up", answer == high::kNobody && !m.heights && !m.scaled && near2(m.scale, 1.03f) && near2(was, 7) && near2(now, 7),
              std::to_string(m.heights) + " " + std::to_string(m.scaled));
        check("height: the lock is given back", m.taken == 1 && !m.locked && high::ready());
    }
    // One of the game's functions breaks down with the lock held: the answer is a fault and not a crash, the lock is given back, nobody's
    // height was touched, and the height is off until the game ends, with a word to the player.
    freshShape();
    m.faultLookup = true;
    was = now = 7;
    const int broken = high::scale(kJason, 1.2f, &was, &now);
    check("height: a function of the game breaks down: a fault, the lock given back, nothing set", broken == high::kFault && m.taken == 1 && !m.locked && !m.scaled && near2(m.scale, 1.03f) && near2(was, 7) && near2(now, 7));
    check("height: ... off for this session, and said", !high::ready() && high::g_pick == high::kOwn && g.notes.find("Character height: switched off for this session") != std::string::npos, g.notes);
    m.faultLookup = false;
    check("height: ... and it stays off", !high::ready());
    high::g_faulted = false;  // the next part of the test starts as a new session would
}
}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    g_folder = g_table.folder;
    who();
    going();
    notPossible();
    walkingOn();
    comingBack();
    byItself();
    reloaded();
    replacer();
    arithmetic();
    file();
    if (check("a made-up game", makeGame())) way(), passes(), yours(), height();
    return vtest::finish("bodytest");
}
