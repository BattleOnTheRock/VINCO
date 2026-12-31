// Where you start after a load (menu/start_place_core.h), without the game: the text of the place, what is noted at a save, and the way back
// with the times of real loads (logs of 2026-12-23 to 26: the game goes dark a second time 8.4 to 12.1 s after its loading screen, for 2 s).
// What it cannot see: whether the game lets itself be moved in that dark. That is for the game run.
#include "../menu/start_place_core.h"

#include "support/check.h"

using namespace vhstart;
using vtest::check;

namespace {
Stand calm() { Stand s; s.there = true; s.height = 1.f; return s; }

// A load played in steps of 50 ms. The world of the test: where you are, and what the game does to you.
struct World {
    uint64_t darkFrom = 9200, darkTo = 11200;  // the second dark; both 0: it does not come
    uint64_t groundAfter = 900;                // ms after the first move
    uint64_t gamePutsAt = 0;                   // the game puts you at its own spot again, once
    bool putsAlways = false;
    uint64_t missionAt = ~0ull, deadAt = ~0ull, wantedAt = ~0ull;
    float away = 800.f, start = 800.f;         // m between the game's spot and the place; how far off you are at first
    uint64_t walkAt = ~0ull;                   // you go away yourself
    // what came out
    int moves = 0, dims = 0, lands = 0;
    uint64_t movedAt = 0, landedAt = 0, endAt = 0;
    bool movedInBlack = false;
    Way::Do end = Way::NOTHING;
    std::string why;
    void play(uint64_t loadedAt = 0, uint64_t from = 4000) {
        Way w;
        float off = start;
        w.begin(from, loadedAt);
        for (uint64_t t = from; t < 120000 && w.runs(); t += 50) {
            if (gamePutsAt && t == gamePutsAt) off = away;
            if (putsAlways && moves) off = away;
            if (t >= walkAt) off = 60.f;
            Signs s;
            s.now = t, s.black = t >= darkFrom && t < darkTo, s.there = t < deadAt, s.story = t >= missionAt, s.wanted = t >= wantedAt;
            s.off = off, s.fromGame = std::fabs(away - off), s.ground = moves && t - movedAt >= groundAfter;
            const Way::Do d = w.step(s);
            if (d == Way::DIM) ++dims;
            if (d == Way::MOVE) { ++moves, movedAt = t, movedInBlack = s.black, off = 0.f; }
            if (d == Way::LAND) ++lands, landedAt = t;
            if (d == Way::DONE || d == Way::SELF || d == Way::STOP) end = d, endAt = t, why = w.why;
        }
    }
};
}  // namespace

int main() {
    // ---- the text
    Place p;
    p.any = true, p.x = -4001.25f, p.y = 5714.5f, p.z = 90.5f, p.h = 2.2f, p.side = -1.5f, p.up = .25f, p.gun = 0xFFEEDDCCu, p.who = 1, p.late = 7, p.car = 0xF00DFACE12345678ull, p.whole = true, p.parts = {1u, 0xFFFFFFFFu, 0xABCDu};
    const Place q = read(write(p));
    check("written and read: the same", q.any && q.x == p.x && q.y == p.y && q.z == p.z && std::fabs(q.h - p.h) < .001f && std::fabs(q.side + 1.5f) < .001f && std::fabs(q.up - .25f) < .001f && q.gun == 0xFFEEDDCCu && q.who == 1 && q.late == 7 && q.car == p.car && q.whole && q.parts == p.parts && !q.water);
    p.whole = false, p.water = true;
    check("a car whose parts could not be read", read(write(p)).car == p.car && !read(write(p)).whole && read(write(p)).parts.empty() && read(write(p)).water);
    p.whole = true, p.parts.clear();
    check("a car without parts is not one whose parts are unknown", read(write(p)).whole && read(write(p)).parts.empty());
    p.car = 0;
    check("on foot", read(write(p)).any && !read(write(p)).car);
    for (const char* bad : {"", "{}", "x", "{\"x\":1,\"y\":2}", "{\"x\":0,\"y\":0,\"z\":5}", "{\"x\":\"nan\",\"y\":1,\"z\":1}", "{\"x\":1e9,\"y\":1,\"z\":1}", "[]"}) check(std::string("no place: ") + bad, !read(bad).any);
    check("nothing is written as nothing", write({}) == "{}");
    p.x = NAN;
    check("a broken number is never written", write(p) == "{}");
    check("no folder can be called like the store", std::string(kStoreName).find(':') == 0);

    // ---- what is noted
    Place now, before;
    now.any = before.any = true, now.x = 1.f, before.x = 2.f;
    check("standing: this moment", forSave(calm(), now, before, 5000).x == 1.f && forSave(calm(), now, before, 5000).late == 0);
    const auto with = [](void (*change)(Stand&)) { Stand s = calm(); change(s); return s; };
    for (const Stand& s : {with([](Stand& s) { s.dead = true; }), with([](Stand& s) { s.falling = true; }), with([](Stand& s) { s.water = s.dives = true; }), with([](Stand& s) { s.height = 30.f; }),
                           with([](Stand& s) { s.inCar = true; }), with([](Stand& s) { s.dark = true; }), with([](Stand& s) { s.height = NAN; })}) {
        const Place got = forSave(s, now, before, 7300);
        check(std::string("the calm place of before: ") + (unfit(s) ? unfit(s) : "?"), unfit(s) && got.x == 2.f && got.late == 7);
    }
    check("driving, also through water in a boat", !unfit(with([](Stand& s) { s.inCar = s.driving = true; })) && !unfit(with([](Stand& s) { s.inCar = s.driving = s.water = true, s.height = 40.f; })));
    check("swimming at the surface, however deep it is there", !unfit(with([](Stand& s) { s.water = true, s.height = 40.f; })));
    check("on another seat of a car nobody drives", !unfit(with([](Stand& s) { s.inCar = s.alone = true; })));
    check("in a plane in the air: no", unfit(with([](Stand& s) { s.inCar = s.driving = true, s.height = 200.f; })) != nullptr);
    check("a mission: nothing at all", !forSave(with([](Stand& s) { s.mission = true; }), now, before, 1000).any);
    check("a calm place that is too old", !forSave(with([](Stand& s) { s.dead = true; }), now, before, 601000).any && !forSave(with([](Stand& s) { s.dead = true; }), now, {}, 0).any);

    { Place then = before; then.vx = 20.f, then.health = 90, then.ammo = 12, then.armour = 50.f, then.car = 5, then.worn.engine = .5f;
      const Place got = forSave(with([](Stand& s) { s.falling = true; }), now, then, 3000);
      check("the calm place of before brings its car and not its speed, health or ammunition", got.vx == 0.f && got.health == -1 && got.ammo == -1 && got.armour < 0.f && got.worn.engine == .5f && got.car == 5); }

    // ---- you, almost exactly
    {
        Place e;
        e.any = true, e.x = 10.f, e.y = 20.f, e.z = 3.f, e.h = 1.f;
        const std::string plain = write(e);
        for (const char* key : {"health", "armour", "ammo", "pose", "room", "seat", "vx", "engine", "open"}) check(std::string("what is not known is not written: ") + key, plain.find(key) == std::string::npos, plain);
        e.health = 137, e.armour = 42.5f, e.ammoKind = 0xCAFE0001u, e.ammo = 0, e.pose = Place::POSES, e.scene = 0x74A70E3Au, e.room = 521729, e.seat = 1, e.vx = -12.25f, e.vy = 3.5f;
        e.car = 0x1234ull, e.worn.engine = .62f, e.worn.hull = .8f, e.worn.dirt = .4f, e.worn.open = 9, e.worn.lost = 2, e.worn.flat = 0x81, e.worn.down = 3, e.worn.runs = 1, e.worn.siren = 0;
        const Place f = read(write(e));
        check("health, armour, ammunition, also none", f.health == 137 && std::fabs(f.armour - 42.5f) < .1f && f.ammoKind == 0xCAFE0001u && f.ammo == 0);
        check("posture, room and seat", f.pose == Place::POSES && f.scene == 0x74A70E3Au && f.room == 521729 && f.seat == 1);
        check("the speed", f.vx == -12.25f && f.vy == 3.5f && f.vz == 0.f);
        check("the vehicle", std::fabs(f.worn.engine - .62f) < .01f && std::fabs(f.worn.hull - .8f) < .01f && std::fabs(f.worn.dirt - .4f) < .01f && f.worn.open == 9 && f.worn.lost == 2 && f.worn.flat == 0x81 && f.worn.down == 3 && f.worn.runs == 1 && f.worn.siren == 0);
        const Place old = read("{\"x\":1.000,\"y\":2.000,\"z\":3.000,\"h\":0.5,\"who\":0,\"late\":0,\"side\":0,\"up\":0,\"gun\":\"00000000\",\"car\":\"0000000000001234\",\"water\":0}");
        check("a text of before: the place, and nothing is made up", old.any && old.car == 0x1234 && old.health == -1 && old.armour < 0.f && old.ammo == -1 && old.seat == -1 && !old.worn.known() && speedFor(old, false, 500.f) == 0.f);
        const Place odd = read("{\"x\":1,\"y\":2,\"z\":3,\"vx\":\"nan\",\"vy\":9999,\"engine\":7,\"armour\":\"nan\",\"open\":4095,\"pose\":77,\"seat\":900}");
        check("nonsense in it does no harm", odd.any && odd.vx == 0.f && odd.vy <= kFastest && odd.worn.engine <= 1.f && odd.armour < 0.f && odd.worn.open == 63 && odd.pose <= Place::POSES && odd.seat <= 14);
        check("a car on fire is not put under you", engineFor(0.f) >= .8f + .2f * kEngineLeast - .001f && std::fabs(engineFor(1.f) - 1.f) < .001f);
        check("the body is read back as it was", std::fabs(.2f + .8f * hullFor(.6f) - .6f) < .001f && hullFor(1.f) == 1.f && hullFor(0.f) == 0.f);
        Place h;
        h.health = 500, h.armour = 80.f;
        check("never more than your body can have", healthFor(h, 200) == 200 && armourFor(h, 50.f) == 50.f);
        h.health = 30;
        check("little stays little, and nobody comes back dead", healthFor(h, 200) == 30 && healthFor({}, 200) == -1);
        check("no vest, no armour", armourFor(h, 0.f) < 0.f && armourFor({}, 100.f) < 0.f);
    }
    {   // the car goes on
        Place d;
        d.any = true, d.x = 5.f, d.y = 5.f, d.car = 9, d.h = 0.f, d.vy = 25.f, d.worn.runs = 1;
        check("as fast as it was", speedFor(d, false, 1000.f) == 25.f);
        check("slower when somebody stands there", speedFor(d, false, 20.f) > 5.f && speedFor(d, false, 20.f) <= 10.1f && speedFor(d, false, 3.f) == 0.f);
        check("not from another place than its own", speedFor(d, true, 1000.f) == 0.f);
        d.h = 1.5707963f;
        check("a skid to the side does not come back", speedFor(d, false, 1000.f) == 0.f);
        d.vy = 0.f, d.vx = -25.f;
        check("to the west is a quarter to the left", std::fabs(speedFor(d, false, 1000.f) - 25.f) < .01f);
        d.vx = 5.f;
        check("backwards, slowly", speedFor(d, false, 1000.f) < -4.f && speedFor(d, false, 1000.f) >= -15.f);
        d.vx = -25.f, d.late = 3;
        check("not when the place is from before the save", speedFor(d, false, 1000.f) == 0.f);
        d.late = 0, d.seat = 0;
        check("not from another seat", speedFor(d, false, 1000.f) == 0.f);
        d.seat = -1, d.worn.runs = 0;
        check("not with the engine off", speedFor(d, false, 1000.f) == 0.f);
        Rolling w;
        check("nothing planned: nothing happens", w.step(0, true, true, 0.f) == Rolling::WAIT);
        w.begin(1000);
        bool early = false;
        for (uint64_t t = 1000; t < 9000; t += 50) early = early || w.step(t, false, true, 0.f) != Rolling::WAIT;
        check("behind the loading page it stands", !early && w.on);
        check("in the light a moment later, once", w.step(9000, true, true, 0.f) == Rolling::WAIT && w.step(9650, true, true, 0.f) == Rolling::WAIT && w.step(9700, true, true, 0.f) == Rolling::GO && !w.on);
        w.begin(0);
        check("you drove off yourself, or got out", w.step(50, true, true, 8.f) == Rolling::NEVER && (w.begin(0), w.step(50, true, false, 0.f)) == Rolling::NEVER);
        w.begin(0);
        check("after forty seconds it is forgotten", w.step(41000, true, true, 0.f) == Rolling::NEVER);
    }

    // ---- the way back
    { World w; w.play(); check("a normal load: moved once, in the game's own dark, and there before it is light", w.end == Way::DONE && w.moves == 1 && w.dims == 0 && w.movedInBlack && w.landedAt < 11200 && w.lands == 1, std::to_string(w.landedAt)); }
    { World w; w.darkFrom = w.darkTo = 0; w.play(); check("the second dark does not come: after 16 s with one of ours", w.end == Way::DONE && w.moves == 1 && w.dims == 1 && w.movedAt >= 16000 && w.movedAt < 17000, std::to_string(w.movedAt)); }
    { World w; w.play(0, 10000); check("the save is recognised late, in the middle of the dark", w.end == Way::DONE && w.moves == 1 && w.movedInBlack && w.movedAt < 10100); }
    { World w; w.darkFrom = 12100, w.darkTo = 14050; w.play(); check("the latest second dark of all logs is still waited for", w.end == Way::DONE && w.dims == 0 && w.movedInBlack && w.moves == 1); }
    { World w; w.play(0, 20000); check("... or long after it", w.end == Way::DONE && w.dims == 1 && w.movedAt < 21000); }
    { World w; w.darkFrom = 0, w.darkTo = 2000; w.play(0, 1000); check("the dark of the load itself is not the second one", w.end == Way::DONE && w.movedAt >= 16000, std::to_string(w.movedAt)); }
    { World w; w.gamePutsAt = 10500; w.play(); check("the game puts you back at its spot: once more", w.end == Way::DONE && w.moves == 2, std::to_string(w.moves)); }
    { World w; w.gamePutsAt = 9700; w.play(); check("... while you are held", w.end == Way::DONE && w.moves == 2); }
    { World w; w.putsAlways = true; w.play(); check("the game does it each time: it is left alone after three", w.end == Way::STOP && w.moves == 3, w.why); }
    { World w; w.groundAfter = 999999; w.play(); check("the ground does not load: given up", w.end == Way::STOP && w.lands == 0 && w.endAt - w.movedAt < 13000, w.why); }
    { World w; w.missionAt = 0; w.play(); check("a mission runs: you stay", w.end == Way::STOP && w.moves == 0, w.why); }
    { World w; w.wantedAt = 0; w.play(); check("the police are after you: you stay", w.end == Way::STOP && w.moves == 0); }
    { World w; w.start = 1.f; w.play(); check("you are there already", w.end == Way::SELF && w.moves == 0 && w.dims == 0); }
    { World w; w.deadAt = 8500; w.play(); check("you die on the way", w.end == Way::STOP); }
    { World w; w.deadAt = 0; w.play(); check("you never come into the game: it ends by itself", w.end == Way::STOP && w.moves == 0 && w.endAt < 70000); }
    { World w; w.walkAt = 11500; w.play(); check("you walk away: nobody brings you back", w.end == Way::DONE && w.moves == 1); }
    { World w; w.away = 15.f, w.start = 15.f; w.walkAt = 11500; w.play(); check("the game's spot is close by: no back and forth", w.end == Way::DONE && w.moves == 1); }
    {   // the floor of a room is not there after all: back to the game's own spot, not down for ever
        Way w;
        w.begin(4000, 0);
        Way::Do last = Way::NOTHING;
        bool moved = false, landed = false;
        for (uint64_t t = 4000; t < 60000 && w.runs(); t += 50) {
            Signs s;
            s.now = t, s.black = t >= 9200 && t < 11200, s.there = true, s.off = moved ? 0.f : 800.f, s.fromGame = moved ? 800.f : 0.f, s.ground = moved, s.fell = landed;
            const Way::Do d = w.step(s);
            moved = moved || d == Way::MOVE, landed = landed || d == Way::LAND;
            if (d == Way::DONE || d == Way::STOP) last = d;
        }
        check("the floor gives way: you go back", last == Way::STOP && w.moved && !w.landed, w.why);
    }
    { Way w; check("nothing to do: nothing happens", !w.runs() && w.arrived() && w.step({}) == Way::NOTHING); }

    // ---- the car
    Place c;
    c.any = true, c.x = 100.f, c.y = 200.f, c.h = 0.f;
    Spot s{};
    check("room where it stood", freeSpot(c, {{110.f, 200.f}}, &s) && s.x == 100.f && s.y == 200.f);
    check("somebody parks there: ahead", freeSpot(c, {{100.5f, 200.f}}, &s) && std::fabs(s.x - 100.f) < .01f && std::fabs(s.y - 207.f) < .01f);
    check("... and behind when ahead is taken", freeSpot(c, {{100.f, 200.f}, {100.f, 207.f}}, &s) && std::fabs(s.y - 193.f) < .01f);
    c.h = 1.5707963f;
    check("a quarter to the left is west", freeSpot(c, {{100.f, 200.f}}, &s) && std::fabs(s.x - 93.f) < .01f && std::fabs(s.y - 200.f) < .01f);
    check("no room at all", !freeSpot(c, {{100.f, 200.f}, {93.f, 200.f}, {107.f, 200.f}, {86.f, 200.f}, {114.f, 200.f}}, &s));
    return vtest::finish("startplacetest");
}
