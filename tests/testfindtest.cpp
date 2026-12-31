// T.need, T.get and T.set of a mod's test find a local variable by its name and the name of its chunk (menu/lua/testing.cpp). With two
// chunks of one name (a file each part of a bundle loads, or a part that was started twice) the first find counted, in the order of a
// hash table: another one in every run. Here: the test of a part finds what is that part's, each time; where nothing can say whose
// variable is meant, that is said. Run with a number to repeat the first group that often (the old code fails it in about half of them).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdlib>
#include <string>

#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/temp_folder.h"

using vtest::ScriptedGame;
using vtest::TempFolder;

namespace {
struct Rig {
    TempFolder folder{"vinco-testfind"};
    ScriptedGame game;
    lh::Host host{game};
    void load() { host.loadAll(folder.path().wstring()); }
    void tick(int times = 1) { while (times--) game.clock += 50, host.frame(); }
    size_t at(const std::string& name) {
        for (size_t i = 0; i < host.mods().size(); ++i)
            if (host.mods()[i]->folder == name) return i;
        return SIZE_MAX;
    }
    lh::Item* row(const std::string& mod, const std::string& label, size_t* page, size_t* number) {
        auto& pages = host.mods().at(at(mod))->pages;
        for (size_t p = 0; p < pages.size(); ++p)
            for (size_t i = 0; i < pages[p].rows.size(); ++i)
                if (pages[p].rows[i].label == label) return *page = p, *number = i, &pages[p].rows[i];
        return nullptr;
    }
    bool turn(const std::string& mod, const std::string& label, bool on) {  // as a click on a switch does
        size_t page = 0, number = 0;
        lh::Item* it = row(mod, label, &page, &number);
        if (!it || !it->on) return false;
        *it->on = on;
        host.select(host.generation(), at(mod), page, number);
        return tick(4), true;
    }
    // Runs a test to its end. What it said, as "name=verdict detail; ...", and the lines of its log of the kind "twice".
    std::string test(const std::string& mod, const std::string& source, const std::string& part, const std::string& code, std::string* twice = nullptr) {
        std::string why;
        if (!host.testStart(at(mod), source, part.empty() ? mod : part, code, part, &why)) return "did not start: " + why;
        for (int i = 0; i < 4000 && host.tap.busy; ++i) tick(), host.tap.shot.clear();
        std::string out;
        for (const auto& s : host.tap.said) out += (out.empty() ? "" : "; ") + s.name + "=" + std::to_string(s.verdict) + (s.detail.empty() ? "" : " " + s.detail);
        if (twice)
            for (const auto& l : host.tap.log)
                if (l.kind == "twice") *twice += l.text + "\n";
        host.tap.said.clear(), host.tap.log.clear();
        return host.tap.busy ? "did not end: " + out : out;
    }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

const char* const kParts[] = {"alpha", "bravo", "charlie", "delta", "echo", "foxtrot", "golf", "hotel"};
// Each part loads a file of the same name, as the parts of a bundle do with stage.lua, and keeps it where its functions reach it.
const char kPart[] = R"(
local stage = load("local id = ... local count = {of = id} local S = {} function S.count() return count end return S", "=stage")(vh.part.id)
local runs = (vh.store.get("runs") or 0) + 1
vh.store.set("runs", runs)
local mark = {run = runs}
vh.every(1000, function() return stage.count(), mark end)
vh.on("ping", function() vh.log(vh.part.id, stage.count().of, mark.run) end)
vh.on_frame(function() return stage end)
local page = vh.page("Of " .. vh.part.id)
page:action("Count", function() vh.log(stage.count().of) end)
if vh.part.id == "alpha" then _G.lent = function() return mark end end                                   -- something another part takes ...
if vh.part.id == "bravo" then local lent = _G.lent vh.on("lent", function() vh.log("lent", lent().run) end) end  -- ... and keeps
if vh.part.id == "delta" then local kept vh.on("take", function() kept = _G.lent end) vh.on("kept", function() return kept end) end  -- on a word
)";
void bundle(Rig& r) {
    std::string parts;
    for (const char* id : kParts) parts += std::string(parts.empty() ? "" : ", ") + "{id = '" + id + "', name = '" + id + "', on = true}";
    r.folder.put("b\\manifest.ini", "name = Bundle"), r.folder.put("b\\main.lua", "vh.bundle{" + parts + "}");
    for (const char* id : kParts) r.folder.put(std::string("b\\parts\\") + id + "\\main.lua", kPart);
    r.load(), r.tick(3);
}
const char kOwn[] = R"(
T.case("own", function()
  local c = T.need("count", "=stage")
  T.ok("the stage of this part", c.of == T.label, c.of)
  T.set("count", {of = T.label, set = true}, "=stage")
  T.ok("and set there", T.need("count", "=stage").set == true and T.get("count", "=stage").of == T.label)
end)
)";

// The test of a part asks for a variable of a file every part has loaded: its own, each time.
int ownChunk(int rounds) {
    int wrong = 0;
    for (int round = 0; round < rounds; ++round) {
        Rig r;
        bundle(r);
        for (const char* id : {"charlie", "golf", "alpha"}) {
            const std::string said = r.test("b", std::string("=") + id, id, kOwn);
            const std::string name = std::string(id) + ": ";
            if (!has(said, name + "the stage of this part=0") || !has(said, name + "and set there=0") || has(said, "=1")) {
                if (!wrong++) std::printf("note  round %d, %s: %s\n", round, id, said.c_str());
            }
        }
    }
    return wrong;
}

void restarted() {
    Rig r;
    bundle(r);
    check("restart: the part runs, and another part holds a function of it", r.game.wasLogged("alpha on") && r.turn("b", "alpha", false) && r.turn("b", "alpha", true));
    r.host.event("lent", "null"), r.host.event("ping", "null"), r.tick(2);
    check("restart: what the other part holds is of the first run, the part itself is in its second", r.game.wasLogged("lent\t1") && r.game.wasLogged("alpha\talpha\t2"));
    const std::string said = r.test("b", "=alpha", "alpha", R"(T.case("now", function() T.ok("the run of now", T.need("mark").run == 2, T.need("mark").run) T.set("mark", {run = 7}) end))");
    check("restart: the test finds the variable of the run of now, not of the one before", has(said, "the run of now=0") && !has(said, "=1"), said);
    r.game.lines.clear(), r.host.event("lent", "null"), r.host.event("ping", "null"), r.tick(2);
    check("restart: and sets it there", r.game.wasLogged("alpha\talpha\t7") && r.game.wasLogged("lent\t1"));
}

void said() {
    {   // the bundle's own test asks for something each part has: the first part by its id, and the log says so
        Rig r;
        bundle(r);
        std::string twice;
        const std::string said = r.test("b", "@b/main.lua", "", R"(T.case("any", function() T.ok("of the first part", T.need("count", "=stage").of == "alpha", T.need("count", "=stage").of) end))", &twice);
        check("said: in the bundle's own test the first part by its id is taken", has(said, "of the first part=0") && !has(said, "=1"), said);
        check("said: and the log of the test says that there were eight", has(twice, "count is in 8 chunks named =stage: the one of the part alpha is taken"), twice);
        // A part that is off, and two other parts still hold a function of two of its runs: what is left can be read as before, with a line
        // in the log, but not set.
        r.turn("b", "alpha", false), r.turn("b", "alpha", true);
        r.host.event("take", "null"), r.tick(2);
        r.turn("b", "alpha", false), twice.clear();
        const std::string off = r.test("b", "=alpha", "alpha", R"(
T.case("read", function() T.ok("still read", T.get("mark") ~= nil) end)
T.case("set", function() T.set("mark", {}) end))", &twice);
        check("said: a part that does not run, two other parts still hold a run of it: read from the first of them by its id, and the log says so", has(off, "still read=0") && has(twice, "mark is in 2 chunks named =alpha: the one of the part bravo is taken"), off + " | " + twice);
        check("said: setting it there is an error", has(off, "alpha: set=1") && has(off, "the part under test does not run now"), off);
    }
    {   // a mod without parts that loaded one name twice: nothing can say which one is meant
        Rig r;
        r.folder.put("p\\manifest.ini", "name = Plain");
        r.folder.put("p\\main.lua", "local function make(tag) return load('local v = ... return function() return v end', '=twin')(tag) end\nlocal a, b, one = make('a'), make('b'), 1\nvh.on_frame(function() return a(), b(), one end)");
        r.load(), r.tick(2);
        const std::string said = r.test("p", "@p/main.lua", "", R"(
T.case("one", function() T.ok("a variable there is once", T.need("one") == 1) end)
T.case("two", function() T.need("v", "=twin") end)
T.case("none", function() T.ok("has says no", not T.has("nothing")) T.need("nothing") end))");
        check("said: a name there is once is found as ever", has(said, "a variable there is once=0"), said);
        check("said: a name two chunks have is an error that says so", has(said, "p: two=1") && has(said, "the variable v is in 2 chunks named =twin at once"), said);
        check("said: and a name nobody has is the old error", has(said, "has says no=0") && has(said, "p: none=1") && has(said, "the mod has no variable nothing"), said);
    }
}
}  // namespace

int main(int argc, char** argv) {
    const int rounds = argc > 1 ? std::max(1, std::atoi(argv[1])) : 12;
    try {
        const int wrong = ownChunk(rounds);
        check("own: the test of a part finds its own chunk of a name every part has, in each of " + std::to_string(rounds) + " rounds of three parts", !wrong, std::to_string(wrong) + " wrong");
        restarted();
        said();
    } catch (const std::exception& e) {
        check("to its end", false, e.what());
    }
    return vtest::finish("testfindtest");
}
