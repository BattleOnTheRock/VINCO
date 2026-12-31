// Every mod and every part of Better Life is switched on, used and switched off again, alone and then all of them in any order many times
// over; and afterwards the pretend world must be as it was before. What is looked at: marks on the map, people and cars the mods made,
// what they did to you and to the game (frozen, unseen, a slower time, a camera), the dark screen, lines of jobs, questions, prompts,
// apps on the phone, meters, rows of the menu, the look of the widgets, and calls that come from a mod that is off.
//   lifecycletest <mods-builtin/scripts> <work folder> [only this mod or part] [-v] [-7: another order]
#define ONLY_THE_WORLD
#include "modtest.cpp"

#include <random>
#include <set>

#include "../menu/mod_meters.h"

namespace {
// What a mod has to put back. VALUE: the cell with it; WHO: the first two cells are an entity. NORMAL: how it is without mods.
struct Held { const char* native; int value; bool who, number; float normal; };
constexpr Held kHeld[] = {
    {"FREEZE_ENTITY_POSITION", 2, true, false, 0}, {"SET_ENTITY_VISIBLE", 2, true, false, 1}, {"SET_ENTITY_COLLISION", 2, true, false, 1}, {"SET_ENTITY_INVINCIBLE", 2, true, false, 0},
    {"SET_ENABLE_HANDCUFFS", 2, true, false, 0}, {"SET_PED_INFINITE_AMMO_CLIP", 2, true, false, 0}, {"_SET_PED_DRUNKNESS", 2, true, false, 0}, {"SET_PED_MOVE_RATE_OVERRIDE", 2, true, true, 1},
    {"_SET_STAMINA_RECHARGE_MULTIPLIER", 2, true, true, 1}, {"_SET_STAMINA_DEPLETION_MULTIPLIER", 2, true, true, 1}, {"_SET_HEALTH_RECHARGE_MULTIPLIER", 2, true, true, 1},
    {"SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", 2, true, true, 1}, {"SET_POLICE_IGNORE_PLAYER", 2, true, false, 0}, {"SET_EVERYONE_IGNORE_PLAYER", 2, true, false, 0},
    {"SET_TIME_SCALE", 0, false, true, 1}, {"RENDER_SCRIPT_CAMS", 0, false, false, 0}, {"SET_ENTITY_MAX_HEALTH", 2, true, false, 200}, {"SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER", 0, false, true, 1},
};
struct Counting : World {
    std::map<std::string, float> held;                       // what is not as it was
    std::set<uint64_t> made_;                                // what the mods made and nobody took away
    std::map<std::string, std::string> rows, looks;          // rows of the menu, looks of widgets that are not as they were
    std::set<std::string> tasks, apps;
    std::map<int, vhnote::Ask> panels;
    int nextPanel = 0;
    float dark = 0;
    uint64_t calls = 0;
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* c, int count) override {
        ++calls;
        const std::string_view s = nameOf(id);
        for (const Held& h : kHeld) {
            if (s != h.native || count <= h.value) continue;
            const float v = h.number ? f(c, h.value) : static_cast<float>(n(c, h.value));
            if (s == "SET_ENTITY_MAX_HEALTH" && c[0] != 1) continue;  // other people keep what they got
            const std::string key = std::string(s) + (h.who ? c[0] == 1 ? " on you" : " on " + std::to_string(c[0]) : "");
            if (v == h.normal) held.erase(key); else held[key] = v;
        }
        if (s == "GET_ENTITY_MAX_HEALTH" && count && c[0] == 1) {
            const auto it = held.find("SET_ENTITY_MAX_HEALTH on you");
            lh::NativeAnswer a;
            return put(a.cell, it == held.end() ? 200 : static_cast<int>(it->second)), a;
        }
        if (s == "SHAKE_GAMEPLAY_CAM") held["the camera shakes"] = 1;
        if (s == "STOP_GAMEPLAY_CAM_SHAKING") held.erase("the camera shakes");
        if (s == "_ANIMPOSTFX_PLAY_TAG") held["an effect on the screen"] = 1;
        if (s == "_ANIMPOSTFX_STOP_STACKHASH_POSTFX") held.erase("an effect on the screen");
        if (s == "START_SCRIPT_FIRE") held["a fire"] = 1;
        if (s == "STOP_FIRE_IN_RANGE") held.erase("a fire");
        if (s == "RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER") held.erase("SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER");
        if (id == 0x42E65B68B32C7387ull && count) gone(*reinterpret_cast<const uint64_t*>(c[0]));  // DELETE_ENTITY, by the address of the reference
        if (s == "DELETE_PED" || s == "DELETE_VEHICLE") gone(c[0]);
        if (s == "SET_ENTITY_AS_NO_LONGER_NEEDED") made_.erase(c[0]);
        return World::callNative(id, c, count);
    }
    void gone(uint64_t who) {  // what is deleted is neither frozen nor hidden any more
        made_.erase(who);
        const std::string on = " on " + std::to_string(who);
        for (auto it = held.begin(); it != held.end();) if (it->first.size() > on.size() && it->first.compare(it->first.size() - on.size(), on.size(), on) == 0) it = held.erase(it); else ++it;
    }
    Entity create(uint64_t m, lh::ModelKind kind, Vector3 p, float h) override { const Entity e = World::create(m, kind, p, h); return made_.insert(e.a), e; }
    // The host lets go of what a mod made and left when the mod ends. The world is as it was then, but the mod did not tidy up: that is
    // still told, as it was before the host did so. A mod that releases something has taken it off its list before the game hears of it.
    const std::vector<std::unique_ptr<lh::Mod>>* mods = nullptr;
    int leftToHost = 0, givenBackByHost = 0;
    bool release(Entity e) override {
        if (mods) for (const auto& m : *mods) leftToHost += static_cast<int>(std::count_if(m->spawned.begin(), m->spawned.end(), [&e](const Entity& one) { return one.a == e.a && one.b == e.b; }));
        return made_.erase(e.a), held.erase("FREEZE_ENTITY_POSITION on " + std::to_string(e.a)), true;
    }
    std::set<uint64_t> taken_;                               // of the street, taken over (vh.adopt, or the game's name for it) and not given back
    std::string adopt(Entity e) override { const std::string why = World::adopt(e); if (why.empty()) taken_.insert(e.a); return why; }
    bool giveBack(Entity e, bool forgotten) override { return givenBackByHost += forgotten ? 1 : 0, taken_.erase(e.a), World::giveBack(e, forgotten); }
    bool nearbyPeople(float, int most, std::vector<Entity>* out) override { for (uint64_t i = 0; i < 6 && i < static_cast<uint64_t>(most); ++i) out->push_back({90 + i, 90 + i}); return true; }
    bool nearbyVehicles(float, int most, std::vector<Entity>* out) override { for (uint64_t i = 0; i < 3 && i < static_cast<uint64_t>(most); ++i) out->push_back({9000 + i, 9000 + i}); return true; }
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string*) override {
        const std::string key = tab + " > " + row;
        const int was = rows.count(key) ? 1 : 0, is = mode == 2 ? was : mode == 1 ? value : !was;
        if (is && key != "View > Arrange widgets on the screen" && key.rfind("Built-in > ", 0) != 0) rows[key] = std::to_string(is); else rows.erase(key);  // the player's own work: that one, and the mods a chosen kind of game switched on (Creator's Choice in Better Life)
        return *state = is, true;
    }
    bool widgetLook(const std::string& name, int* s, int* o, int* d) override {
        int is[3] = {2, 2, 0};
        if (looks.count(name)) (void)sscanf_s(looks[name].c_str(), "%d %d %d", &is[0], &is[1], &is[2]);
        int* const want[3] = {s, o, d};
        for (int i = 0; i < 3; ++i) if (*want[i] >= 0) is[i] = *want[i]; else *want[i] = is[i];
        if (name == "all" || (is[0] == 2 && is[1] == 2 && is[2] == 0)) looks.erase(name);  // all: the page of the bundle, a choice of the player
        else looks[name] = std::to_string(is[0]) + " " + std::to_string(is[1]) + " " + std::to_string(is[2]);
        return true;
    }
    bool note(const vhnote::Note&) override { return true; }
    void taskLine(const vhnote::TaskLine& t) override { tasks.insert(t.key); }
    void taskEnd(const std::string& key) override { tasks.erase(key); }
    int ask(vhnote::Ask a, Entity) override { return panels[++nextPanel] = std::move(a), nextPanel; }
    int prompt(vhnote::Prompt p, const Vector3*, Entity, float) override { return panels[++nextPanel] = {}, (void)p, nextPanel; }
    void panelClose(int id) override { panels.erase(id); }
    bool phoneApp(vhphone::App a) override { return apps.insert(a.key), true; }
    void phoneRemove(const std::string& key) override { apps.erase(key); }
    void dim(float alpha, uint32_t, const std::string&) override { dark = alpha; }
    int64_t cash() override { return 50000; }
    int64_t bank() override { return 500000; }
    bool cashAdd(int64_t, std::string*) override { return true; }
    bool cashTake(int64_t, std::string*) override { return true; }
    bool bankMove(int64_t, std::string*) override { return true; }
    bool itemMove(uint32_t, int, std::string*) override { return true; }
    // "": all is as it was.
    std::string left() const {
        std::string all;
        const auto say = [&](const std::string& what) { all += (all.empty() ? "" : "; ") + what; };
        for (const auto& [what, v] : held) say(what + " = " + std::to_string(v).substr(0, 5));
        if (!markers.empty()) say(std::to_string(markers.size()) + " marks on the map");
        if (!made_.empty()) say(std::to_string(made_.size()) + " made things, first " + std::to_string(*made_.begin()));
        if (leftToHost) say(std::to_string(leftToHost) + " made things left for the host to let go");
        if (!taken_.empty()) say(std::to_string(taken_.size()) + " of the street still taken over, first " + std::to_string(*taken_.begin()));
        for (const auto& [row, v] : rows) say("row " + row + " = " + v);
        for (const auto& [w, v] : looks) say("widget " + w + " = " + v);
        for (const std::string& t : tasks) say("line of a job " + t);
        for (const std::string& t : apps) say("app " + t);
        if (!panels.empty()) say(std::to_string(panels.size()) + " questions or prompts");
        if (dark > 0) say("the screen is dark");
        for (const auto& m : vhmeter::all()) say("meter " + m.mod + "/" + m.id);
        return all;
    }
    void clear() { leftToHost = givenBackByHost = 0, held.clear(), made_.clear(), taken_.clear(), rows.clear(), looks.clear(), tasks.clear(), apps.clear(), panels.clear(), markers.clear(), vhmeter::all().clear(), dark = 0; }
};
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return printf("lifecycletest <mods-builtin/scripts> <work folder> [only] [-v]\n"), 2;
    std::string only;
    bool verbose = false;
    unsigned seed = 20261224;
    for (int i = 3; i < argc; ++i) if (std::string(argv[i]) == "-v") verbose = true; else if (argv[i][0] == '-') seed = static_cast<unsigned>(atoi(argv[i] + 1)); else only = argv[i];
    vinco::sample::Game sample;
    sample.use();
    for (uint64_t ms = 0; ms < 60000 && !vinco::goods::list(); ms += 100) vinco::goods::tick(ms);
    const fs::path from = fs::absolute(argv[1]), base = fs::absolute(argv[2]), work = base / "scripts";
    if (const char* wrong = takeWork(from, base, false)) return printf("lifecycletest: FAIL - the work folder %s\n", wrong), 2;
    std::vector<std::string> mods, parts;
    for (const auto& it : fs::directory_iterator(from)) {
        const std::string folder = it.path().filename().u8string();
        if (!it.is_directory() || folder[0] == '.') continue;
        fs::copy(it.path(), work / it.path().filename(), fs::copy_options::recursive);
        mods.push_back(folder);
        if (folder == "better-life") for (const auto& p : fs::directory_iterator(it.path() / "parts")) parts.push_back(p.path().filename().u8string());
    }
    int failed = 0, runs = 0;
    std::mt19937 dice(seed);
    const auto roll = [&](size_t n) { return n ? static_cast<size_t>(dice() % n) : 0; };
    const auto stores = [&](const std::string& part) {  // empty stores; of the bundle only PART is on ("*": all as they come)
        std::error_code e;
        for (const std::string& m : mods) fs::remove(work / m / "store.json", e);
        if (part == "*") return;
        std::string s = "{";
        for (const std::string& p : parts) s += (s.size() > 1 ? ",\"on." : "\"on.") + p + "\":" + (p == part ? "true" : "false");
        // A file that was just deleted may be held for a moment by whoever scans it: without this store ALL parts would run (2026-12-30).
        const fs::path file = work / "better-life" / "store.json";
        for (int tries = 0; tries < 200; ++tries) {
            write(file, s + "}");
            std::ifstream in(file, std::ios::binary);
            if (in && std::string(std::istreambuf_iterator<char>(in), {}) == s + "}") return;
            Sleep(25);
        }
        ++failed, printf("FAIL %s: its store could not be written\n", part.c_str());
    };
    Counting w;
    w.verbose = verbose;
    lh::Host host(w);
    w.mods = &host.mods();
    int givenBack = 0;  // people and cars of the street that a mod took over and never released: the host gave them back when it ended
    const auto frames = [&](int ms) { for (int t = 0; t < ms; t += 50) w.now += 50, w.minutes += 0.025, host.frame(false), (void)host.takeWishes(); };
    const auto use = [&] {  // the player does something: a key, a row, an answer, an event of the game
        const size_t what = roll(10);
        if (what == 0) {  // another body, and it has nothing of what was done to the last one
            for (auto it = w.held.begin(); it != w.held.end();) if (it->first.size() > 7 && it->first.compare(it->first.size() - 7, 7, " on you") == 0) it = w.held.erase(it); else ++it;
            host.event("player_spawned", "{}");
        }
        else if (what < 4 && !w.panels.empty()) {
            auto it = w.panels.begin();
            std::advance(it, static_cast<std::ptrdiff_t>(roll(w.panels.size())));
            const vhnote::Ask a = std::move(it->second);
            w.panels.erase(it);
            const std::string option = !roll(4) ? "" : a.options.empty() ? "yes" : a.options[roll(a.options.size())].id;
            if (a.answer) a.answer(option, option.empty() ? "closed" : "");
        } else {
            std::vector<size_t> on;
            for (size_t i = 0; i < host.mods().size(); ++i) if (host.mods()[i]->on) on.push_back(i);
            if (on.empty()) return;
            const size_t mod = on[roll(on.size())];
            lh::Mod& m = *host.mods()[mod];
            if (what < 7 && !m.keys.empty()) return void(host.hotkey(m.keys[roll(m.keys.size())].first));
            if (m.pages.empty()) return;
            const size_t page = roll(m.pages.size());
            if (m.pages[page].rows.empty()) return;
            const size_t row = roll(m.pages[page].rows.size());
            lh::Item& item = m.pages[page].rows[row];
            if (item.kind == lh::Item::TOGGLE && item.on) *item.on = !*item.on;
            else if ((item.kind == lh::Item::CHOICE || item.kind == lh::Item::SLIDER) && item.value && !item.options.empty()) *item.value = static_cast<int>(roll(item.options.size()));
            else if (item.kind != lh::Item::ACTION) return;
            host.select(host.generation(), mod, page, row);
        }
    };
    const auto at = [&](const std::string& folder) { for (size_t i = 0; i < host.mods().size(); ++i) if (host.mods()[i]->folder == folder) return i; return SIZE_MAX; };
    const auto over = [&](const std::string& what) {  // all mods are off: what is left?
        frames(1000);
        const uint64_t before = w.calls;
        frames(3000);
        std::string left = w.left();
        if (w.calls != before) left += (left.empty() ? "" : "; ") + std::to_string(w.calls - before) + " calls into the game";
        for (const std::string& e : w.errors) left += (left.empty() ? "" : "; ") + e;
        ++runs;
        if (w.givenBackByHost) givenBack += w.givenBackByHost, printf("note %s: %d of the street were never released by a mod; the host gave them back at its end\n", what.c_str(), w.givenBackByHost);
        if (!left.empty()) ++failed, printf("FAIL %s: %s\n", what.c_str(), left.c_str());
        else if (verbose) printf("pass %s\n", what.c_str());
        w.clear(), w.errors.clear();
    };
    {  // The test itself: a mod that puts nothing back is found out, for each thing it left
        const fs::path bad = base / "bad";
        std::error_code e;
        fs::remove_all(bad, e), fs::create_directories(bad / "leaver", e);
        write(bad / "leaver" / "manifest.ini", "name = Leaver\npermissions = natives, spawn, menu\n");
        write(bad / "leaver" / "main.lua", "local me = vh.native('PLAYER::PLAYER_PED_ID')\nvh.native('ENTITY::FREEZE_ENTITY_POSITION', me, true)\nvh.native('MISC::SET_TIME_SCALE', 0.5)\n"
                                            "vh.after(500, function() vh.spawn_vehicle(vh.find_model('x'), {x = 1, y = 2, z = 3}, 0) end)\nvh.row('View', 'Something', true)\n"
                                            "vh.adopt(vh.nearby_people()[1])\nvh.native('ENTITY::SET_ENTITY_AS_MISSION_ENTITY', vh.nearby_vehicles()[1], true, true)\n");
        host.setChoices({});
        host.loadAll(bad.wstring());
        const bool runs_ = host.mods().size() == 1 && host.mods()[0]->on;
        frames(2000);
        if (runs_) host.setOn(0, false);
        frames(1000);
        const std::string left = w.left();
        if (!runs_ || left.find("FREEZE_ENTITY_POSITION on you") == std::string::npos || left.find("SET_TIME_SCALE") == std::string::npos || left.find("1 made things left for the host") == std::string::npos || left.find("row View") == std::string::npos ||
            w.givenBackByHost != 2 || !w.taken_.empty())  // the car it made and whom it took over: the host has let go of them, and the test says that the mod did not
            ++failed, printf("FAIL the test does not see what a mod leaves: %s %s\n", left.c_str(), host.mods().empty() ? "" : host.mods()[0]->error.c_str());
        w.clear(), w.errors.clear();
    }
    // Each alone, three times over with other hands
    std::vector<std::pair<std::string, std::string>> each;
    for (const std::string& m : mods) if (m != "better-life") each.emplace_back(m, "");
    for (const std::string& p : parts) each.emplace_back("better-life", p);
    for (const auto& [mod, part] : each) {
        const std::string name = part.empty() ? mod : part;
        if (!only.empty() && only != name) continue;
        for (int round = 0; round < 3; ++round) {
            stores(part);
            std::map<std::string, bool> on;
            for (const std::string& m : mods) on[m] = m == mod;
            host.setChoices(on);
            host.loadAll(work.wstring());
            const size_t i = at(mod);
            if (i == SIZE_MAX || !host.mods()[i]->on) { ++failed, printf("FAIL %s: does not start\n", name.c_str()); break; }
            frames(3000);
            for (int k = 0; k < 40; ++k) use(), frames(static_cast<int>(200 + roll(8) * 200));
            if (!host.mods()[i]->on && !host.mods()[i]->switchedOff) ++failed, printf("FAIL %s: went off: %s\n", name.c_str(), host.mods()[i]->error.c_str());
            host.setOn(i, false);
            over(name);
        }
    }
    // All together: on, off, loaded again and another save, in any order
    if (only.empty()) for (int round = 0; round < 8; ++round) {
        stores("*");
        host.setChoices({});
        host.loadAll(work.wstring());
        frames(2000);
        for (int k = 0; k < 250; ++k) {
            const size_t what = roll(20);
            if (what < 8) host.setOn(roll(host.mods().size()), roll(2) != 0);
            else if (what == 8) host.loadAll(work.wstring());
            else if (what == 9) {
                auto texts = host.stores(work.wstring());
                for (auto it = texts.begin(); it != texts.end();) if (roll(3)) it = texts.erase(it); else it->second = roll(2) ? "" : it->second, ++it;
                host.putStores(work.wstring(), texts);
            } else use();
            frames(static_cast<int>(50 + roll(10) * 100));
        }
        for (size_t i = 0; i < host.mods().size(); ++i) host.setOn(i, false);
        over("all together, round " + std::to_string(round + 1));
    }
    printf("lifecycletest: %s - %d runs of %d mods and parts, %d failed; %d of the street given back by the host\n", failed || !runs ? "FAIL" : "PASS", runs, static_cast<int>(each.size()), failed, givenBack);
    return failed || !runs ? 1 : 0;
}
