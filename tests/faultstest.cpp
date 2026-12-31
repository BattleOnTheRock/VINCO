// Fault reports, the pure part: menu/fault_steps.h (the steps, the situation) and menu/fault_report.h (a fault out of a crash report or a script's
// error, the faults of a session, their file and the text that is sent). What is sent is held against FORMAT.md by tests/support/fault_format.h.
#include <cstdio>
#include <map>
#include <random>

#include "../menu/fault_report.h"
#include "support/fault_format.h"

using namespace vhfault;
static int g_pass = 0, g_fail = 0;
static void check(const std::string& what, bool ok, const std::string& note = "") {
    ok ? ++g_pass : ++g_fail;
    if (!ok) printf("FAIL: %s%s%s\n", what.c_str(), note.empty() ? "" : ": ", note.c_str());
}
static const char* const kVersion = "1.0.1-preview";

static Situation situation() {
    Situation s;
    s.version = kVersion, s.game = "1.0.2.1", s.layer = "vodka", s.played = "30-120", s.foreign = "1-3", s.mods = {"pet", "taxi"};
    const char* const how[] = {"car", "no", "play", "night", "rain", "0", "30-60", "ok", "open"};
    for (int i = 0; i < kStates; ++i) s.state[i] = how[i];
    return s;
}
static Fault fault(Kind kind = Kind::crash, const char* code = "c0000005", const char* at = "menu+1a2b30") {
    Fault f;
    f.kind = kind, f.code = code, f.at = at, f.how = situation();
    f.trail = {{"mod-on:taxi", "long"}, {"enter-car", "5m"}, {"row:1f3a90bc", "30s"}, {"garage", "5s"}};
    if (kind == Kind::crash) f.native = "3fef770d40960d5a", f.stack = {"menu+1a2b30", "menu+9f10", "game+88a1c4", "other"};
    return f;
}
static Session session(std::vector<Fault> faults) { return {"2026-12-26_10-00-00", "9f2c51d07be3a846", std::move(faults)}; }

static void steps() {
    std::map<std::string, int> seen;
    for (const StepWord& w : kStepWords) {
        check(std::string("a step is a word, and stands there once: ") + w.word, isWord(w.word) && !seen[w.word]++ && *w.says);
        check(std::string("a word with something behind it does not stand alone, and the other way round: ") + w.word, isStep(w.word) == (w.behind == Behind::nothing) && !isStep(std::string(w.word) + ":Oma") && !isStep(std::string(w.word) + ":"));
    }
    for (const char* p : kPages) check(std::string("a page: ") + p, isWord(p) && isStep(std::string("page:") + p));
    for (const char* s : kStudios) check(std::string("a studio: ") + s, isStep(std::string("studio:") + s));
    for (const char* m : vhmods::kOwnMods) check(std::string("a mod of ours: ") + m, isStep(std::string("mod-on:") + m) && isStep(std::string("mod-off:") + m) && isStep(std::string("mod-row:") + m));
    for (const char* bad : {"", "row", "row:", "row:12345", "row:1F3A90BC", "row:1f3a90bcd", "mod-on:somebodys-mod", "mod-on:Taxi", "page:my-garage", "garage:my red car", "saved as my red car", "studio:x", "menu-open ", "mod-on"})
        check(std::string("no step: ") + bad, !isStep(bad));
    check("FNV-1a, known ones", fnv1a("") == 0x811c9dc5u && fnv1a("a") == 0xe40c292cu && fnv1a("foobar") == 0xbf9cf968u);
    check("a row", rowStep("Repair", true).size() == 12 && isStep(rowStep("Repair", true)) && rowStep("My red car", false) == "row-own" && rowStep("", true) == "row-own");
    check("a page's word", pageWord("INVENTORY", "Items & money") == "inventory-items-money" && pageWord("ME", "Vitals") == "me-vitals" && pageWord("GARAGE", "Annika's cars") == "other" && pageWord("", "") == "other");

    std::string text = "  400.000 s  mod-on:taxi\r\n  299.999 s  row:1f3a90bc  (Repair)\r\n  12.345 s  My red car\r\n  7.000 s  mod-on:somebodys-mod\r\n  6.1 s  garage\r\n 5.001 s  pause\r\n  5.000 s  play\r\n  0.000 s  garage";
    const std::vector<Stepped> t = trailOf(text);
    check("a trail: age in steps, and only words of ours", t.size() == 5 && t[0].step == "mod-on:taxi" && t[0].ago == "long" && t[1].step == "row:1f3a90bc" && t[1].ago == "5m" && t[2].ago == "30s" && t[3].ago == "5s" && t[4].step == "garage");
    const std::vector<Stepped> turned = trailOf("  1.000 s  pause\n  31.000 s  play\n");
    check("a trail: two threads noted at once", turned.size() == 2 && turned[0].ago == "5m" && turned[1].ago == "5m");
    std::string many;
    for (int i = 0; i < 50; ++i) many += "  1.000 s  " + std::string(i < 25 ? "pause" : "play") + "\n";
    check("a trail: the last 30", trailOf(many).size() == 30 && trailOf(many)[4].step == "pause" && trailOf(many)[5].step == "play");
}

static void situations() {
    const Situation s = situation();
    Situation r;
    check("the line of the situation, there and back", fits(s) && readSituation(lineOf(s), r) && r == s, lineOf(s));
    Situation empty = s;
    empty.mods.clear(), empty.game = "unknown";
    check("without a mod", readSituation(lineOf(empty), r) && r == empty);
    const std::string line = lineOf(s);
    for (size_t n = 0; n < line.size(); ++n)
        if (readSituation(line.substr(0, n), r) && !fits(r)) check("cut off", false, line.substr(0, n));
    const auto with = [&](const std::string& from, const std::string& to) { std::string l = line; return l.replace(l.find(from), from.size(), to); };
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{{"on=car", "on=My red car"}, {"on=car", "on=tank"}, {"mods=pet,taxi", "mods=taxi,pet"}, {"mods=pet,taxi", "mods=pet,somebodys-mod"}, {"mods=pet,taxi", "mods=pet,pet"},
                                                                                {"game=1.0.2.1", "game=1.0\\2"}, {"game=1.0.2.1", "game=123456789012345678901"}, {"version=1.0.1-preview", "version=C:\\Users\\you"}, {"layer=vodka", "layer=mine"}, {"played=30-120", "played=31"},
                                                                                {"foreign=1-3", "foreign=2"}, {"stars=0", "stars=0 stars=0"}, {"menu=open ", ""}, {"played=", "name=annika played="}})
        check("not one of the lists: " + to, !readSituation(with(from, to), r));
    check("only ours, sorted, each once", ownModsOf({"taxi", "somebodys-mod", "pet", "taxi", "My Mod"}) == std::vector<std::string>{"pet", "taxi"});
    check("in steps", std::string(playedOf(299999)) == "0-5" && std::string(playedOf(300000)) == "5-30" && std::string(playedOf(1800000)) == "30-120" && std::string(playedOf(7200000)) == "120+" && std::string(foreignOf(0)) == "0" && std::string(foreignOf(3)) == "1-3" &&
                          std::string(foreignOf(4)) == "4+" && std::string(starsOf(0)) == "0" && std::string(starsOf(2)) == "1-2" && std::string(starsOf(5)) == "3+" && std::string(starsOf(-1)) == "unknown" && std::string(fpsOf(29.9f)) == "0-30" &&
                          std::string(fpsOf(30.f)) == "30-60" && std::string(fpsOf(60.f)) == "60+" && std::string(fpsOf(0.f)) == "unknown");
}

static void requests() {
    std::vector<Fault> all{fault(), fault(Kind::script, "nil", "taxi/main:212"), fault(Kind::guard, "uniforms", "uniforms"), fault(Kind::stall, "500", "menu+ff")};
    const std::string body = json(session(all));
    format::Value v;
    const std::string wrong = format::wrongIn(body, kVersion, &v);
    check("a request keeps to FORMAT.md in every field", !body.empty() && wrong.empty(), wrong + "\n" + body);
    check("... and says what was there", v.at("faults") && v.at("faults")->items.size() == 4 && v.at("faults")->items[0].at("trail")->items.size() == 4 && v.at("faults")->items[0].at("state")->at("on")->s == "car");

    Fault big = fault();
    big.count = 999, big.how.mods = ownModsOf({std::begin(vhmods::kOwnMods), std::end(vhmods::kOwnMods)});
    big.stack.assign(12, "windows+ffffffff"), big.trail.assign(30, {"mod-off:speed-records", "long"});
    std::vector<Fault> five;
    for (const char* code : {"00000001", "00000002", "00000003", "00000004", "00000005"}) big.code = code, five.push_back(big);
    check("the largest one fits", !json(session(five)).empty() && format::wrongIn(json(session(five)), kVersion).empty());

    const auto refused = [](const char* what, auto&& change) {
        Session s = session({fault()});
        change(s);
        check(std::string("not sent: ") + what, json(s).empty());
    };
    refused("no fault", [](Session& s) { s.faults.clear(); });
    refused("six", [&](Session& s) { for (const char* c : {"00000001", "00000002", "00000003", "00000004", "00000005"}) s.faults.push_back(fault()), s.faults.back().code = c; });
    refused("the same twice", [](Session& s) { s.faults.push_back(s.faults[0]); });
    refused("two versions in one", [](Session& s) { s.faults.push_back(fault(Kind::guard, "bank", "bank")), s.faults[1].how.version = "1.0.2"; });
    refused("no number of its own", [](Session& s) { s.once = "x"; });
    refused("a step with a name", [](Session& s) { s.faults[0].trail[0].step = "garage:annikas-car"; });
    refused("a step that is not in order", [](Session& s) { s.faults[0].trail[3].ago = "long"; });
    refused("31 steps", [](Session& s) { s.faults[0].trail.assign(31, {"garage", "5s"}); });
    refused("a path in the stack", [](Session& s) { s.faults[0].stack[1] = "C:\\Users\\you\\x.dll+10"; });
    refused("another program's name", [](Session& s) { s.faults[0].at = "reshade+10"; });
    refused("13 places", [](Session& s) { s.faults[0].stack.assign(13, "other"); });
    refused("a mod of somebody else", [](Session& s) { s.faults[0].how.mods = {"somebodys-mod"}; });
    refused("an error in a mod of somebody else", [](Session& s) { s.faults[0] = fault(Kind::script, "nil", "somebodys-mod/main:3"); });
    refused("a message for a code", [](Session& s) { s.faults[0] = fault(Kind::script, "attempt to index", "taxi/main:3"); });
    refused("a guard nobody knows", [](Session& s) { s.faults[0] = fault(Kind::guard, "my-red-car", "my-red-car"); });
    refused("line 0, no line, a long line", [](Session& s) { s.faults[0] = fault(Kind::script, "nil", "taxi/main:0"); });
    refused("a count of 0", [](Session& s) { s.faults[0].count = 0; });
    refused("a count of 1000", [](Session& s) { s.faults[0].count = 1000; });

    const std::string words = explained(session(all), [](uint32_t h) { return h == 0x1f3a90bcu ? std::string("Repair") : std::string(); });
    check("in words, with the row's label", words.find("row:1f3a90bc   a row of the menu was used: Repair (at most 30 seconds before)") != std::string::npos && words.find("mod-on:taxi   one of our mods went on: taxi") != std::string::npos && words.find("is never sent") != std::string::npos, words);
}

static void kept() {
    std::vector<Fault> all;
    Fault script = fault(Kind::script, "nil", "taxi/main:212"), bank = fault(Kind::guard, "bank", "bank");
    for (int i = 0; i < 3; ++i) add(all, script);
    Fault later = bank;
    add(all, bank), later.how.state[ON] = "foot", add(all, later);
    check("the same fault only counts, and stays as it was the first time", all.size() == 2 && all[0].count == 3 && all[1].count == 2 && all[1].how.state[ON] == "car");
    for (int i = 0; i < 2000; ++i) add(all, bank);
    check("999 at most", all[1].count == 999);
    for (int i = 1; i <= 100; ++i) add(all, fault(Kind::script, "type", ("pet/main:" + std::to_string(i)).c_str()));
    check("not more than there is room for, but a crash always", all.size() == kKeptMost && add(all, fault()) && all.size() == kKeptMost + 1);
    const std::vector<Fault> five = chosen(all);
    check("five: the crash first, then by how often", five.size() == 5 && five[0].kind == Kind::crash && five[1].code == "bank" && five[2].at == "taxi/main:212");
    Fault bad = fault();
    bad.how.version = "C:\\x";
    check("what does not fit is not kept", !add(all, bad));

    std::vector<Session> two{session(five), session({fault(Kind::stall, "3000", "other")})}, r;
    two[0].stamp = "2026-12-26_09-00-00";
    const std::string text = written(two);
    check("the file, there and back", read(text, r) && written(r) == text && r.size() == 2 && json(r[0]) == json(two[0]));
    bool any = false;
    for (size_t n = 0; n < text.size(); ++n) any |= read(text.substr(0, n), r);
    check("cut off anywhere it counts for nothing", !any && r.empty());
    std::mt19937 dice(7);
    for (int i = 0; i < 400; ++i) {
        std::string t = text;
        t[dice() % t.size()] ^= static_cast<char>(1 + dice() % 127);
        any |= read(t, r);
    }
    check("a letter changed anywhere: it counts for nothing", !any);
    // Even with a right sum nothing that is not of the lists comes back in.
    const auto signedText = [](std::string body) { return body + "check=" + vhreports::sha256(body) + "\n"; };
    const std::string body = text.substr(0, text.size() - 71);
    const auto forged = [&](const std::string& from, const std::string& to) { std::string b = body; b.replace(b.find(from), from.size(), to); return !read(signedText(b), r) && r.empty(); };
    check("a file somebody wrote: a path, a name, a mod of others, more lines", read(signedText(body), r) && forged("menu+9f10", "C:\\Users\\you\\a.dll") && forged("enter-car", "annikas-car") && forged("mods=pet,taxi", "mods=pet,somebodys-mod") &&
                                                                                    forged("fault=guard bank bank", "fault=guard annika annika") && forged("session=", "name=Annika\nsession=") && forged("stack=", "words=Hello\nstack="));
}

static std::string report(const std::string& fault, const std::string& how, const std::string& steps, const std::string& places) {
    return "VINCO crash report\r\nTime: 2026-12-26 10:20:30\r\nLast action: Saved as Fault: my red car\r\nDetours: none\r\nRegisters: rax 1\r\n" + fault + how + steps + "\r\nStack (newest first):\r\n  C:\\Users\\you\\x.dll+1\r\n" + places + "\r\nPlease attach this file.\r\n";
}
static void crashes() {
    const std::string f = "Fault: c0000005 menu+1a2b30 3fef770d40960d5a menu\r\n", how = "Situation: " + lineOf(situation()) + "\r\n",
                      s = "Steps before it, the newest last:\r\n  12.345 s  mod-on:taxi\r\n  3.000 s  row:1f3a90bc  (My label)\r\n", p = "Places: menu+1a2b30 menu+9f10 game+88a1c4 other\r\n";
    Fault r;
    check("a crash report is read", readCrash(report(f, how, s, p), r) && r.code == "c0000005" && r.native == "3fef770d40960d5a" && r.stack == std::vector<std::string>{"menu+1a2b30", "menu+9f10", "game+88a1c4", "other"} && r.trail.size() == 2 && r.trail[0].ago == "30s" && r.how == situation());
    check("only its first part was written: no stack but the place itself", readCrash("VINCO\r\n" + f + how + s, r) && r.stack.size() == 1 && r.trail.size() == 2);
    check("no step yet", readCrash(report(f, how, "Steps before it, the newest last:\r\n", p), r) && r.trail.empty());
    check("without a situation, or with a broken one: nothing", !readCrash(report(f, "Situation: -\r\n", s, p), r) && !readCrash(report(f, "", s, p), r) && !readCrash(report("", how, s, p), r) && !readCrash("", r));
    check("a place of nobody ends the stack", readCrash(report(f, how, s, "Places: menu+1 C:\\x game+2\r\n"), r) && r.stack.size() == 2);
    check("a broken fault line", !readCrash(report("Fault: c0000005 annika.dll+1 none menu\r\n", how, s, p), r) && !readCrash(report("Fault: c0000005 menu+1 none\r\n", how, s, p), r));
    std::string many = "Places:";
    for (int i = 1; i < 40; ++i) many += " game+" + std::string(1, "123456789abcdef"[i % 15]);
    check("twelve at most", readCrash(report(f, how, s, many + "\r\n"), r) && r.stack.size() == 12);
    const std::string whole = report(f, how, s, p);
    for (size_t n = 0; n < whole.size(); ++n)
        if (Fault c; readCrash(whole.substr(0, n), c) && !fits(c)) check("cut off", false);
}

static void scripts() {
    const std::vector<std::string> files{"main.lua", "stage.lua", "medic_after.lua", "manifest.ini", "parts/court/main.lua", "parts/court/judge.lua", "Bad Name.lua"};
    const auto at = [&](const std::string& why) { return scriptFault("taxi", why, files).at; };
    check("in its main file", at("taxi/main.lua:212: attempt to index a nil value (local 'x')\nstack traceback:\n\ttaxi/main.lua:300: in main chunk") == "taxi/main:212");
    check("in a file it loaded, with _ in its name", at("medic_after:7: x") == "taxi/medic-after:7" && at("court:9: x") == "taxi/court:9" && at("judge:3: x") == "taxi/judge:3");
    check("in one of the menu's own functions: where the mod called it", at("vh:12: bad argument #1\nstack traceback:\n\t[C]: in function 'error'\n\tvh:12: in x\n\tstage:44: in y\n\ttaxi/main.lua:5: in main chunk") == "taxi/stage:44");
    check("no place, or a name that is not a file of the mod", at("not enough memory") == "taxi/main:1" && at("My red car:12: x") == "taxi/main:1" && at("annika:12: x") == "taxi/main:1" && at("Bad Name:3: x") == "taxi/main:1" && at("stage:0: x") == "taxi/main:1" && at("stage:123456: x") == "taxi/main:1" && at("") == "taxi/main:1");
    const std::pair<const char*, const char*> kinds[] = {{"a:1: attempt to index a nil value (field 'x')", "nil"}, {"a:1: attempt to compare number with nil", "nil"}, {"a:1: attempt to call a nil value (global 'f')", "call"}, {"a:1: attempt to index a number value", "type"}, {"a:1: number has no integer representation", "type"},
                                                        {"a:1: bad argument #2 to 'x' (number expected, got no value)", "args"}, {"not enough memory", "memory"}, {"a:1: stopped: too much work in one go (a loop that never ends?)", "time"}, {"a:1: My red car is gone", "other"}};
    for (const auto& [message, code] : kinds) check(std::string("kind: ") + message, std::string(scriptCode(message)) == code, scriptCode(message));
    check("an error a bundle only logs", errorInLog("court: error 1: court:9: attempt") == "court:9: attempt" && errorInLog("court: error: judge:3: x") == "judge:3: x" && errorInLog("court: errors none").empty() && errorInLog("My car: error: x").empty() && errorInLog("").empty() && errorInLog(": error: x").empty());
    // Lines as they stood in logs of the game (2026-12), behind "VINCO: lua: ".
    const std::vector<std::string> life{"main.lua", "parts/hospital/main.lua", "parts/hospital/stage.lua", "parts/outdoors/stage.lua", "parts/route-arrows/main.lua"};
    const auto real = [&](const std::string& line) {
        std::string folder;
        const std::string why = errorOfMod(line, folder);
        if (why.empty()) return std::string("nothing");
        const Fault f = scriptFault(folder, why, life);
        return f.code + " " + f.at;
    };
    const std::pair<const char*, const char*> lines[] = {
        {"Lua better-life: better life: hospital: error 1: stage:16: vh.native: ENTITY::DOES_ENTITY_EXIST, argument 1: an entity or nil, not the number 900007", "args better-life/stage:16"},
        {"Lua better-life: better life: outdoors: error 1: stage:306: bad argument #2 to 'format' (number expected, got entity)", "args better-life/stage:306"},
        {"Lua better-life: better life: route-arrows: error 3: attempt to compare number with nil", "nil better-life/main:1"},
        {"Lua better-life: better life: hospital off (three errors within a minute)", "nothing"},
        {"Lua better-life: better life: needs on", "nothing"},
        {"Lua cases: cases: step watch: failed after 0 s", "nothing"},
        {"Lua mod better-life 1.2.1 runs", "nothing"},
        {"Lua better-life: my red car: error 1: stage:16: x", "nothing"}};
    for (const auto& [line, want] : lines) check(std::string("a real line: ") + line, real(line) == want, real(line));
    check("a stall counts only after ten seconds of play in one piece", !stallCounts("load", 60000) && !stallCounts("pause", 60000) && !stallCounts("film", 60000) && !stallCounts("unknown", 60000) && !stallCounts("play", 9999) &&
              stallCounts("play", 10000));
    check("a stall in steps", std::string(stallCode(249.9)).empty() && std::string(stallCode(250)) == "250" && std::string(stallCode(999)) == "500" && std::string(stallCode(2999)) == "1000" && std::string(stallCode(60000)) == "3000");
}

// Which rows may be named, and which steps say nothing new.
static void rows() {
    FixedRows r;
    r.add(3, "Horn"), r.add(3, "Bodyguards:"), r.add(4, "Speed: "), r.add(3, "");
    check("rows: one of the layout", r.of(3, "Horn") == "Horn" && r.size() == 3);
    check("rows: on another page it is not one", r.of(4, "Horn").empty());
    check("rows: a name of the player is not one", r.of(3, "Annika's red car").empty() && r.of(3, "").empty() && r.of(3, "Horn ").empty());
    check("rows: behind a colon stands a value, and it is left out", r.of(3, "Bodyguards: Annika") == "Bodyguards:" && r.of(4, "Speed: 12") == "Speed: ");
    check("rows: a colon alone makes no row", r.of(3, "Annika: my car").empty() && r.of(3, ":").empty() && r.of(3, "Horn: Annika").empty());
    check("rows: the number leads back to the label", r.label(fnv1a("Horn")) == "Horn" && r.label(fnv1a("Annika")).empty());

    SameStep s;
    check("same: the first one is new", !s.again("garage", 10000) && !s.again("made-person", 10000));
    check("same: at once it is not", s.again("garage", 10500) && s.again("made-person", 12000));
    check("same: a row held down is noted once every two seconds", !s.again("garage", 12100));
    check("same: another one between makes it new", !s.again("pause", 12200) && !s.again("garage", 12300));
    check("same: people one after the other, every ten seconds", s.again("made-person", 19000) && !s.again("made-person", 20000) && !s.again("made-vehicle", 20001));
    check("same: the names of the guards are all there, each once", std::size(kGuards) == static_cast<size_t>(Guard::count) && std::set<std::string>(std::begin(kGuards), std::end(kGuards)).size() == std::size(kGuards));
}

int main() {
    rows();
    steps(), situations(), requests(), kept(), crashes(), scripts();
    guard(Guard::bank), guard(Guard::bank);
    check("a guard is counted", g_guards[static_cast<int>(Guard::bank)] == 2 && g_guards[0] == 0);
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
