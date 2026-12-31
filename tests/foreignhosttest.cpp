// The menu's side of mods made for other loaders (menu/foreign_host.cpp, foreign_book.h, foreign_mods.h) with the real engine and plugins of ours:
// the player's yes, the file that changed, the start that ended the game, the order, the list. One start of the game after another is played by
// taking the menu away and giving it back; what only a new process shows is tried with the book alone.
// old names on purpose, whole file: it names the loaders those mods were made for
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <map>

#include "../menu/foreign_book.h"
#include "../menu/foreign_host.h"
#include "support/check.h"
#include "support/foreign_stage.h"
#include "support/made_program.h"

namespace fs = std::filesystem;
using namespace vtest::stage;
namespace vf = vhforeign;
namespace {

fs::path g_root;
std::map<std::string, fs::path> g_roles;
std::vector<std::string> g_notes, g_menuLog, g_events, g_lua;
VincoHook g_table;

void put(const std::string& file, const std::string& bytes) {
    const fs::path at = g_root / "mods" / file;
    fs::create_directories(at.parent_path());
    std::ofstream(at, std::ios::binary) << bytes;
}
void putRole(const std::string& role, const std::string& file) {
    fs::create_directories((g_root / "mods" / file).parent_path());
    fs::copy_file(g_roles.at(role), g_root / "mods" / file, fs::copy_options::overwrite_existing);
}
std::string bytesOf(const std::string& file) {
    std::ifstream in(g_root / "mods" / file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
void beginMenu(bool safe = false) {
    vf::Around a;
    a.hook = &g_table, a.mods = (g_root / "mods").wstring(), a.data = (g_root / "mods" / "VINCO").wstring(), a.safe = safe;
    a.notify = [](const std::string& t) { g_notes.push_back(t); };
    a.log = [](const std::string& t) { g_menuLog.push_back(t); };
    a.event = [](const std::string& n, const std::string& j) { g_events.push_back(n + " " + j); };
    a.luaMods = [] { return g_lua; };
    vf::begin(a);
}
template <class Done> bool plays(Done done, int ms = 10000) { return until([&] { vf::tick(); return done(); }, ms); }
vf::Row row(const std::string& id) {
    for (const vf::Row& r : vf::list()) if (r.id == id) return r;
    return {};
}
bool stateIs(const std::string& id, const std::string& state) { return plays([&] { return row(id).state == state; }); }
bool holds(const std::vector<std::string>& list, const std::string& part) { return std::any_of(list.begin(), list.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }); }
std::string all(const std::vector<std::string>& list) { std::string out; for (const auto& l : list) out += "\n      " + l; return out; }

void book() {
    const std::string sum(64, 'a');
    vf::Book b;
    b["plugins/a b=c.asi"] = {true, sum, {}}, b["x.asi"] = {false, {}, "why, in words"}, b["y.asi"] = {};
    const vf::Book back = vf::parseBook(vf::writeBook(b));
    check("the book comes back as it was written", back.size() == 3 && back.at("plugins/a b=c.asi").on && back.at("plugins/a b=c.asi").sum == sum && back.at("x.asi").stopped == "why, in words" && !back.at("y.asi").on);
    const vf::Book bad = vf::parseBook("on\t\tz.asi\non\t" + std::string(64, 'G') + "\tq.asi\non\t" + sum + "\r\non\nyes\t1\t2\n\n\t\t\n# x\ty\tz\n");
    check("a line somebody has spoilt is no yes", std::none_of(bad.begin(), bad.end(), [](const auto& c) { return c.second.on; }));
    check("who was there when the game ended: the one that was being loaded", vf::suspects("running a.asi\nloading b.asi\n") == std::vector<std::string>{"b.asi"});
    check("... else each that had just been started", vf::suspects("running a.asi\r\nrunning c.asi\n") == std::vector<std::string>{"a.asi", "c.asi"} && vf::suspects("nonsense").empty());
    check("... it is off the next time, with the reason", vf::applyMark(b, "loading plugins/a b=c.asi\n") && !b["plugins/a b=c.asi"].on && b["plugins/a b=c.asi"].stopped == vf::kEndedWithIt && !vf::applyMark(b, "loading plugins/a b=c.asi\nloading none.asi\n"));
    check("the order: those the player named, then the others", vf::inOrder({"c", "a", "b", "d"}, {"d", "x", "b"}) == std::vector<std::string>{"d", "b", "a", "c"});
    for (int m = 0; m <= static_cast<int>(vf::Maker::unknown); ++m) {
        vf::Found f;
        f.maker = static_cast<vf::Maker>(m), f.id = "x", f.name = "x";
        if (f.native()) f.missing = {"hookInstall"};
        const vf::Row r = vf::rowOf(f, nullptr, vf::Live::none, "", false, false);
        check(std::string("every kind has a reason and a way out: ") + r.kind, r.state == "Cannot run" && !r.why.empty() && !r.todo.empty() && !r.can);
    }
}

void menu() {
    putRole("GOOD", "good.asi"), putRole("THREAD", "plugins/thread.asi"), putRole("CRASH_START", "crash.asi"), putRole("FAULTS", "faults.asi");
    vtest::MadeProgram lacks;
    lacks.imports = {{"ViceHook.dll", {"drawRect", "hookInstall"}}};
    put("lacks.asi", lacks.bytes());
    put("scripts/tick.luau", "vise.on_tick(function() end)"), put("scripts/what.lua", "print(1)");
    g_lua = {"Tick.luau"};
    putRole("GOOD", "ended.asi");  // the last game ended while this one was being loaded
    put("VINCO/VINCO_Foreign.txt", "on\t" + vf::sumOfFile((g_root / "mods/ended.asi").wstring()) + "\tended.asi\n");
    put("VINCO/VINCO_ForeignMark.txt", "loading ended.asi\n");
    beginMenu();
    check("the list is there soon", plays([] { return !vf::list().empty(); }));
    check("plugins are off and can be switched on", row("good.asi").state == "Off" && row("good.asi").can && row("plugins/thread.asi").kind == "Plugin for ViceHook" && !row("good.asi").on);
    check("one that lacks something says what", row("lacks.asi").state == "Cannot run" && row("lacks.asi").why.find("hookInstall") != std::string::npos && !row("lacks.asi").can);
    check("a script that our Lua host has is not in here twice, one that it has not is", row("scripts/tick.luau").id.empty() && row("scripts/what.lua").state == "Cannot run", all(g_menuLog));
    check("the player is told once", g_notes.size() == 2 && holds(g_notes, "mods for other loaders were found"), all(g_notes));
    check("the one the last game ended with is off, with the reason, and the mark is gone", row("ended.asi").state == "Stopped" && row("ended.asi").why == vf::kEndedWithIt && !row("ended.asi").on && holds(g_notes, "The game ended right after") && !fs::exists(g_root / "mods/VINCO/VINCO_ForeignMark.txt"));
    check("nothing was loaded for that", !GetModuleHandleW(L"ViceHook.dll") && g_scripts.empty());
    check("what cannot run cannot be switched on", !vf::switchOn("lacks.asi") && !vf::switchOn("scripts/what.lua") && !vf::switchOn("../../x"));

    const fs::path part = g_root / "mods/VINCO/foreign/ViceHook.dll", away = g_root / "part-away.dll";
    fs::rename(part, away);
    check("without the extra download: it says so, and keeps no yes", vf::partMissing() && vf::switchOn("good.asi") && holds(g_notes, "other-loaders.zip") && !vf::looking() && !row("good.asi").on &&
          !GetModuleHandleW(L"ViceHook.dll"), all(g_notes));
    fs::rename(away, part);
    check("... put in while the game runs: no restart", !vf::partMissing());

    check("switched on: it runs", vf::switchOn("good.asi") && stateIs("good.asi", "On") && row("good.asi").on, all(g_menuLog) + log());
    check("... the book has the sum of the file", bytesOf("VINCO/VINCO_Foreign.txt").find("on\t" + vf::sumOfFile((g_root / "mods/good.asi").wstring()) + "\tgood.asi") != std::string::npos);
    check("... its event reaches the Lua mods, ours reach it", plays([] { return holds(g_events, "good:hello {\"a\":1}"); }) && (vf::tell("game:ping", "{}"), plays([] { return count("event game:ping") == 1; })));
    const auto rows = vf::rowsOf("good.asi");
    check("... its rows", rows.size() == 4 && !strcmp(rows[1].label, "Lamp"));
    vf::useRow(rows[1].page, 0, 1);
    check("... one is used", plays([] { return count("row 0 is 1") == 1; }));

    vf::switchOn("crash.asi");
    check("one that crashes in its start is off, and stays off", stateIs("crash.asi", "Stopped") && !row("crash.asi").on && row("crash.asi").why == "It crashed in its start." && holds(g_notes, "is switched off. It crashed in its start."), all(g_notes));
    plays([] { return !vf::looking(); }), vf::switchOn("crash.asi"), plays([] { return row("crash.asi").on || count("crash.asi: it crashed") > 1; }, 3000);
    check("... a second time as well", stateIs("crash.asi", "Stopped") && plays([] { return !row("crash.asi").on; }), all(g_menuLog));
    plays([] { return !vf::looking(); }), vf::switchOn("faults.asi");
    check("one with three errors as well", stateIs("faults.asi", "Stopped") && row("faults.asi").why.find("three errors") != std::string::npos);
    plays([] { return !vf::looking(); }), vf::switchOn("plugins/thread.asi"), stateIs("plugins/thread.asi", "On"), vf::switchOff("plugins/thread.asi");
    check("one that cannot be taken out of memory says so", stateIs("plugins/thread.asi", "Asleep") && row("plugins/thread.asi").why.find("until the game ends") != std::string::npos);

    // Insert: the menu goes and comes back, the plugins run on.
    const int begins = count("good.asi: begins");
    vf::end(), g_notes.clear();
    beginMenu();
    check("the menu was loaded again: the plugin runs on, nobody calls it a crash", stateIs("good.asi", "On") && row("good.asi").on && count("good.asi: begins") == begins && g_notes.empty(), all(g_notes) + all(g_menuLog));

    check("switched off", vf::switchOff("good.asi") && stateIs("good.asi", "Off") && !row("good.asi").on);
    putRole("REFUSES", "good.asi");
    vf::lookAgain(), plays([] { return !vf::looking(); });
    fs::remove(g_root / "mods/good.asi");
    vf::switchOn("good.asi");
    check("a file that is gone when it is to be switched on", plays([] { return holds(g_notes, "cannot be read"); }) && !row("good.asi").on, all(g_notes));
    vf::end();
}

void nextStart() {  // the engine is in memory now, so begin() takes it for a reload; what a new game does is asked with a changed file and a safe start
    putRole("GOOD", "late.asi"), putRole("GOOD", "changed.asi"), putRole("THREAD", "a_first_by_name.asi");
    put("VINCO/VINCO_Foreign.txt", "on\t" + std::string(64, 'b') + "\tchanged.asi\non\t" + vf::sumOfFile((g_root / "mods/late.asi").wstring()) + "\tlate.asi\non\t" + vf::sumOfFile((g_root / "mods/a_first_by_name.asi").wstring()) + "\ta_first_by_name.asi\n");
    vf::setOrder({"late.asi", "nobody.asi", "a_first_by_name.asi"});
    g_notes.clear(), g_menuLog.clear();
    beginMenu(true);
    check("a file that has changed asks again", stateIs("changed.asi", "Asks again") && !GetModuleHandleW((g_root / "mods/changed.asi").make_preferred().c_str()));
    check("a safe start starts none", row("late.asi").state == "Waits" && row("late.asi").on);
    vf::endSafe();
    check("... until the player ends it", stateIs("late.asi", "On"), all(g_menuLog));
    const auto place = [](const std::string& part) { return std::find_if(g_menuLog.begin(), g_menuLog.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }); };
    check("... in the order the player has set, not by name", place("late.asi: starts") < place("a_first_by_name.asi: starts") && holds(g_menuLog, "a_first_by_name.asi: starts"), all(g_menuLog));
    check("... the changed one still waits", row("changed.asi").state == "Asks again" && holds(g_notes, "has changed and asks again"));
    vf::end();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    std::error_code left;
    fs::remove_all(g_root = fs::absolute(argv[2]) / "game", left);
    for (int i = 3; i < argc; ++i)
        if (const std::string a = argv[i]; a.find('=') != std::string::npos) g_roles[a.substr(0, a.find('='))] = a.substr(a.find('=') + 1);
    fs::create_directories(g_root / "mods/VINCO/foreign");
    fs::copy_file(argv[1], g_root / "mods/VINCO/foreign/ViceHook.dll");
    g_main = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
    g_table = makeTable();
    book(), menu(), nextStart();
    return vtest::finish("foreignhosttest");
}
