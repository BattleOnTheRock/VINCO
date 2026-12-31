// Events in the real Lua host with many listeners: what the limit says, that every listener has a value of its own, and what one event
// costs (a budget, so that the next change shows in a number). The rules of the events themselves: tests/luatest.cpp.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/temp_folder.h"

using vtest::ScriptedGame;
using vtest::TempFolder;

namespace {
struct Rig {
    TempFolder folder{"vinco-luaevents"};
    ScriptedGame game;
    lh::Host host{game};
    void put(const std::string& mod, const std::string& code) { folder.put(mod + "\\manifest.ini", "name = " + mod), folder.put(mod + "\\main.lua", code); }
    void load() { host.loadAll(folder.path().wstring()); }
    lh::Mod* mod(const std::string& name) {
        for (const auto& m : host.mods())
            if (m->folder == name) return m.get();
        return nullptr;
    }
    void tick(int times = 1) { while (times--) game.clock += 50, host.frame(); }
};
double msOf(LARGE_INTEGER from) {
    LARGE_INTEGER now, second;
    QueryPerformanceCounter(&now), QueryPerformanceFrequency(&second);
    return 1000.0 * static_cast<double>(now.QuadPart - from.QuadPart) / static_cast<double>(second.QuadPart);
}
// A value as the economy of a big mod sends it every few seconds.
const char kValue[] = R"({"owe":0,"pay":0.5,"cost":1.5,"shops":6,"balance":2,"prices":{"food":1.2,"fuel":1.4,"rent":1.1},"papers":{"licence":true,"forged":false},"day":12,"taxes":{"road":40,"income":0.2}})";

void limit() {
    Rig r;
    r.put("many", "for i = 1, " + std::to_string(lh::kListenersMost) + " do vh.on('e' .. (i % 50), function() end) end\nvh.log('all on')\nvh.on('one_more', function() end)\nvh.log('not reached')");
    r.put("calm", "local ok, why = pcall(function() for i = 1, " + std::to_string(lh::kListenersMost + 1) + " do vh.on('x', function() end) end end)\nvh.log('caught', ok, why)");
    r.load();
    const lh::Mod* many = r.mod("many");
    const std::string most = "at most " + std::to_string(lh::kListenersMost) + " listeners for one mod";
    check("limit: room for 8,192 listeners (a bundle of 62 parts holds 1,737 today)", lh::kListenersMost >= 8192 && r.game.wasLogged("all on"));
    check("limit: one more is an error that names the limit, in the library and in the log, and never a silent no", many && !many->on && many->error.find(most) != std::string::npos && r.game.wasLogged(most) && !r.game.wasLogged("not reached"),
          many ? many->error : "no mod");
    check("limit: a mod that catches it reads the same words and goes on", r.mod("calm") && r.mod("calm")->on && r.game.wasLogged("caught\tfalse") && r.game.wasLogged(most));
}

void ownValues() {
    Rig r;
    r.put("two", R"(
vh.on("e", function(_, v) vh.log("first", v.n, v.t.a); v.n = 99; v.t.a = "changed"; v.more = true end)
vh.on("e", function(_, v) vh.log("second", v.n, v.t.a, v.more) end)
vh.on("*", function(name, v) if name == "e" then vh.log("star", v.n, v.t.a, v.more) end end))");
    r.load();
    r.host.event("e", R"({"n":1,"t":{"a":"as sent"}})"), r.tick();
    std::string all;
    for (const std::string& line : r.game.lines) all += line + " | ";
    check("values: what one listener changes, the next one does not see", r.game.wasLogged("first\t1\tas sent") && r.game.wasLogged("second\t1\tas sent\tnil") && r.game.wasLogged("star\t1\tas sent\tnil"), all);
}

// One event with 200 listeners, beside 2,000 listeners of the same mod that wait for other events: the median of 40 rounds.
double oneEvent(const char* value, int listeners, int others) {
    Rig r;
    r.put("big", "local n = 0\nfor i = 1, " + std::to_string(others) + " do vh.on('other' .. (i % 97), function() end) end\nfor i = 1, " + std::to_string(listeners) +
                     " do vh.on('e', function(v) n = n + 1 end) end\nvh.on('count', function() vh.log('heard', n) end)");
    r.load();
    r.host.event("e", value), r.tick();  // the first one may have things to set up
    std::vector<double> took;
    for (int round = 0; round < 40; ++round) {
        r.host.event("e", value);
        r.game.clock += 50;
        LARGE_INTEGER from;
        QueryPerformanceCounter(&from);
        r.host.frame();
        took.push_back(msOf(from));
    }
    r.host.event("count", "null"), r.tick();
    check("budget: every listener heard every event", r.game.wasLogged("heard\t" + std::to_string(41 * listeners)));
    std::sort(took.begin(), took.end());
    return took[took.size() / 2];
}
void budget() {
    const double idle = oneEvent("null", 0, 2000), plain = oneEvent("null", 200, 2000), value = oneEvent(kValue, 200, 2000), alone = oneEvent(kValue, 200, 0), full = oneEvent(kValue, 200, 7900);
    std::printf("one event: nobody listens, 2,000 others %.3f ms; 200 listeners, no value %.3f ms; with a value of %zu bytes %.3f ms (%.1f us a listener, of that the value %.1f us); without the others %.3f ms; "
                "with 7,900 others %.3f ms\n",
                idle, plain, sizeof kValue - 1, value, value * 1000.0 / 200, (value - plain) * 1000.0 / 200, alone, full);
    // Measured on 2026-12-26 (the numbers are in the line above; berichte/audit-kern2.md has them). The limits are several times what was
    // measured: they catch a change that makes an event cost an order more, not a busy computer.
    check("budget: one event with a value to 200 listeners takes under 6 ms", value < 6.0, std::to_string(value));
    check("budget: listeners that wait for other events cost an event under 0.5 ms for 2,000 of them", idle < 0.5, std::to_string(idle));
}
}  // namespace

int main() {
    const std::pair<const char*, void (*)()> groups[] = {{"limit", limit}, {"ownValues", ownValues}, {"budget", budget}};
    for (const auto& [name, run] : groups) {
        try { run(); } catch (const std::exception& e) { check(std::string(name) + ": to its end", false, e.what()); }
    }
    return vtest::finish("luaeventstest");
}
