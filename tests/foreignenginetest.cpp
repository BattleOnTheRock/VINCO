// The engine for native plugins (hook/foreign/) as the DLL it ships as, with a hook of its own for the test: loading, turns, errors, taking away.
// The plugins are ours (foreignplugin.cpp). Arguments: the engine, a folder of its own, then role=file for each plugin.
// old names on purpose, whole file: it names the loaders those mods were made for
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <map>

#include "../hook/foreign/engine.h"
#include "../menu/foreign_files.h"
#include "../menu/foreign_served.h"
#include "support/check.h"
#include "support/foreign_stage.h"
#include "support/made_program.h"

namespace fs = std::filesystem;
using namespace vtest::stage;
namespace {

struct Folder {  // not one that goes at the end: Windows holds the plugins that sleep until the program is over
    fs::path at;
    const fs::path& path() const { return at; }
    void put(const char* name, const std::string& bytes) const { std::ofstream(at / name, std::ios::binary) << bytes; }
    std::string read(const char* name) const { std::ifstream in(at / name, std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); }
} g_folder;
std::map<std::string, fs::path> g_roles;
const VincoForeign* g_engine = nullptr;

std::string put(const std::string& role, const std::string& as) {
    fs::create_directories((g_folder.path() / as).parent_path());
    fs::copy_file(g_roles.at(role), g_folder.path() / as, fs::copy_options::overwrite_existing);
    return as;
}
int start(const std::string& id, const std::string& sum = "") {
    const std::wstring file = (g_folder.path() / id).make_preferred().wstring();
    const vhforeign::Found f = vhforeign::lookAtFile(file, id);
    const std::string real = vhforeign::sumOfFile(file);
    const VincoForeignPlugin p{sizeof p, file.c_str(), id.c_str(), sum.empty() ? real.c_str() : sum.c_str(),
                               f.maker == vhforeign::Maker::vise ? VINCO_FOR_VISE : f.maker == vhforeign::Maker::scripthook ? VINCO_FOR_SCRIPTHOOK : VINCO_FOR_VICEHOOK, f.canUnload};
    return g_engine->start(&p);
}
int state(const std::string& id) { return g_engine->state(id.c_str(), nullptr, 0); }
std::string why(const std::string& id) {
    char text[300];
    g_engine->state(id.c_str(), text, sizeof text);
    return text;
}
bool comes(const std::string& id, int wanted) { return until([&] { return state(id) == wanted; }); }
bool inMemory(const std::string& id) { return GetModuleHandleW((g_folder.path() / id).make_preferred().c_str()) != nullptr; }
void press(int vk) { g_keys(static_cast<unsigned long>(vk), 1, 0, 0, 0, 0, 0), g_keys(static_cast<unsigned long>(vk), 1, 0, 0, 0, 1, 1); }
std::string marks() { return g_folder.read("mark.txt"); }

void good() {
    put("GOOD", "good.asi");
    check("ViceHook: it is put in the row", start("good.asi") == 1 && state("good.asi") == VINCO_FOREIGN_STARTING);
    check("... and runs", comes("good.asi", VINCO_FOREIGN_RUNS) && until([] { return count("features") > 0; }), why("good.asi") + log());
    check("... the mark on the disk names it", marks() == "running good.asi\n", marks());
    check("... ViceHookOnLoad came before its scripts", lineOf("on load") >= 0 && lineOf("on load") < lineOf("begins"));
    check("... natives in its start are refused, in its script they work", count("a native outside of a script") == 1 && count("ped ABC") == 1 && g_natives.size() == 1);
    check("... a vehicle is waited for", count("car 1 CA5") == 1);
    check("... it can ask what works", count("features 1 -1") == 1);
    check("... a second script", count("second script") == 1);
    tick();
    check("... its picture, each tick", g_fills.size() == 1 && g_texts == std::vector<std::string>{"drawn"});
    press('K'), tick(2);
    check("... its keys", count("key 75 down") == 1 && count("key 75 up") == 1);
    char name[200], json[400];
    check("... its event comes out, a bad name does not", g_engine->nextEvent(name, 200, json, 400) == 1 && !strcmp(name, "good:hello") && !strcmp(json, "{\"a\":1}") && !g_engine->nextEvent(name, 200, json, 400));
    g_engine->tell("game:ping", "{\"x\":1}"), g_engine->tell("other", "1"), tick(2);
    check("... it hears the event it asked for", count("event game:ping {\"x\":1} 7") == 1 && count("event other") == 0);
    VincoForeignRow rows[8];
    check("... its page", g_engine->rows("good.asi", 0, rows, 8) == 4 && rows[0].item == -1 && !strcmp(rows[0].label, "Good page") && rows[2].value == 50 && rows[2].max == 90 && !strcmp(rows[3].options, "red\ngreen"));
    const uint32_t version = g_engine->rowsVersion();
    g_engine->useRow(rows[1].page, 0, 1), g_engine->useRow(rows[1].page, 1, 500), g_engine->useRow(rows[1].page, 77, 1), g_engine->useRow(999, 0, 1), tick(2);
    check("... its rows answer, within their limits", count("row 0 is 1") == 1 && count("row 1 is 90") == 1 && g_engine->rowsVersion() != version);
    check("nothing was asked of the hook from a wrong place", g_wrongPlace == 0);

    const bool off = g_engine->stop("good.asi") == 1 && comes("good.asi", VINCO_FOREIGN_NONE);
    check("switched off", off, why("good.asi") + std::to_string(state("good.asi")) + log());
    check("... it said goodbye once, and out of memory it is", count("goodbye after 1 rounds") == 1 && !inMemory("good.asi"));
    check("... no picture, no page, no key, no mark", (tick(2), g_fills.empty()) && g_engine->rows("good.asi", 0, rows, 8) == 0 && (press('K'), tick(2), count("key 75 down") == 1) && marks().empty());
    check("... its file is free", fs::remove(g_folder.path() / "good.asi"));
    put("GOOD", "good.asi");
    check("switched on again: it begins anew", start("good.asi") && comes("good.asi", VINCO_FOREIGN_RUNS) && until([] { return count("begins") == 2; }));
}

void sleeps() {
    put("THREAD", "sub/thread.asi");
    check("a plugin with threads of its own runs", start("sub/thread.asi") && comes("sub/thread.asi", VINCO_FOREIGN_RUNS) && until([] { return count("thread.asi: features") == 1; }), why("sub/thread.asi"));
    tick();
    check("... two draw now", g_fills.size() == 2);
    g_engine->stop("sub/thread.asi");
    check("... switched off it sleeps in memory", comes("sub/thread.asi", VINCO_FOREIGN_ASLEEP) && inMemory("sub/thread.asi"));
    tick(2);
    const int keys = count("thread.asi: key");
    press('J'), tick(3);
    check("... and does nothing", g_fills.size() == 1 && count("thread.asi: key") == keys);
    check("... awake again it goes on where it was", start("sub/thread.asi") && until([] { return g_fills.size() == 2; }) && count("thread.asi: begins") == 1);
    g_engine->stop("sub/thread.asi"), comes("sub/thread.asi", VINCO_FOREIGN_ASLEEP);
    check("... another file under its name has to wait for the next start", !start("sub/thread.asi", std::string(64, 'a')) && why("sub/thread.asi").find("still in memory") != std::string::npos);
}

void broken() {
    const auto fails = [](const std::string& role, const std::string& as, const std::string& reason) {
        put(role, as);
        start(as);
        const bool ended = comes(as, VINCO_FOREIGN_FAILED);
        check(role + ": off with the reason", ended && why(as).find(reason) != std::string::npos, why(as));
        check(role + ": nothing of it stays", !inMemory(as) && marks().find(as) == std::string::npos, marks());
    };
    const int never = count("must never run");
    fails("CRASH_ATTACH", "crash1.asi", "its start failed");
    fails("CRASH_START", "crash2.asi", "crashed in its start");
    fails("REFUSES", "refuses.asi", "its start failed");
    fails("FAULTS", "faults.asi", "after three errors");
    tick(5);
    check("a script of one that crashed in its start never runs", count("must never run") == never);
    check("the faults are named with their place", count("faults.asi: a script: access violation") == 1 && count("stack overflow") == 1 && count("C++ exception") == 1, log());

    start("good.asi", std::string(64, '0'));
    check("one that runs is not started twice", state("good.asi") == VINCO_FOREIGN_RUNS);
    put("GOOD", "changed.asi"), start("changed.asi", std::string(64, '0'));
    check("a file that has changed is not loaded", comes("changed.asi", VINCO_FOREIGN_FAILED) && why("changed.asi").find("has changed") != std::string::npos && !inMemory("changed.asi"));
    start("gone.asi", std::string(64, '0'));
    check("a file that is gone", comes("gone.asi", VINCO_FOREIGN_FAILED) && why("gone.asi").find("cannot be read") != std::string::npos);
    vtest::MadeProgram made;
    made.imports = {{"ViceHook.dll", {"drawRect", "hookInstall"}}};
    const auto bytes = made.bytes();
    g_folder.put("missing.asi", std::string(bytes.begin(), bytes.end())), start("missing.asi");
    check("one that needs what we lack is not loaded", comes("missing.asi", VINCO_FOREIGN_FAILED) && why("missing.asi").find("hookInstall") != std::string::npos, why("missing.asi"));
    g_folder.put("text.asi", "no program"), start("text.asi");
    check("a file that is no program", comes("text.asi", VINCO_FOREIGN_FAILED) && !why("text.asi").empty());

    put("CLINGS", "clings.asi"), start("clings.asi"), comes("clings.asi", VINCO_FOREIGN_RUNS), tick(10);
    g_engine->stop("clings.asi");
    check("a script that catches its own end is left asleep", comes("clings.asi", VINCO_FOREIGN_ASLEEP) && inMemory("clings.asi"), why("clings.asi"));
    const size_t natives = g_natives.size();
    put("ONLINE", "online.asi"), start("online.asi"), comes("online.asi", VINCO_FOREIGN_RUNS);
    check("the online world stays closed", until([] { return count("online gave 0") == 1; }) && count("a native of the online world") == 1 && g_natives.size() == natives);
    check("all this time the good one went on", state("good.asi") == VINCO_FOREIGN_RUNS && (tick(), g_fills.size() == 1));
}

void hosts() {
    put("VISE", "vise.asi");
    check("VISE: it runs", start("vise.asi") && comes("vise.asi", VINCO_FOREIGN_RUNS), why("vise.asi"));
    check("... what we do not have, we say", count("natives 1 hooks 0 pause 3") == 1);
    check("... its tick, a native by name, its fiber", until([] { return count("fiber went on") == 1; }) && count("native 0 ABC") == 1);
    tick();
    check("... its drawing, from pixels to parts of the window", g_fills.size() == 2 && g_fills[0].w == 0.5f && g_fills[0].h == 0.5f && std::count(g_texts.begin(), g_texts.end(), "vise text") == 1);
    check("... its event reaches itself and the Lua mods", count("heard vise:hello {\"b\":2}") == 1);
    press('V'), tick(2);
    check("... its keys", count("vise key 86 1 0") == 1 && count("vise key 86 0 0") == 1);
    g_engine->stop("vise.asi");
    check("... switched off", (comes("vise.asi", VINCO_FOREIGN_NONE), count("shut down") == 1) && !inMemory("vise.asi"), why("vise.asi"));

    put("SHVI", "shvi.asi");
    check("ScriptHook VI: it runs", start("shvi.asi") && comes("shvi.asi", VINCO_FOREIGN_RUNS), why("shvi.asi"));
    check("... a native by the hash of its name, no hooks into the game", until([] { return count("by name ABC hook -4") == 1; }) && g_natives.back() == 0x6471F11FF69D8A77ull, log());
    press('S');
    check("... its tick and its keys", until([] { return count("third tick") == 1 && count("shvi key 83 0") == 1; }));
    g_engine->stop("shvi.asi");
    check("... switched off", (comes("shvi.asi", VINCO_FOREIGN_NONE), count("shvi.asi: unloaded") == 1) && !inMemory("shvi.asi"));
}

void order() {
    put("GOOD", "z.asi"), put("GOOD", "a.asi"), put("GOOD", "m.asi");
    for (const char* id : {"z.asi", "a.asi", "m.asi"}) start(id);
    check("they start in the order they were asked for", comes("m.asi", VINCO_FOREIGN_RUNS) && until([] { return lineOf("m.asi: runs") >= 0; }) && lineOf("z.asi: runs") < lineOf("a.asi: runs") && lineOf("a.asi: runs") < lineOf("m.asi: runs") && lineOf("z.asi: runs") >= 0);
    put("GOOD", "w1.asi"), put("GOOD", "w2.asi"), start("w1.asi"), start("w2.asi");
    check("one that still waits can be taken back", g_engine->stop("w2.asi") == 1 && state("w2.asi") == VINCO_FOREIGN_NONE);
    comes("w1.asi", VINCO_FOREIGN_RUNS);
    check("one that ran for 20 seconds loses its mark", until([] { return marks().find("m.asi") == std::string::npos; }, 25000), marks());
    check("a menu that was loaded again finds everything as it was", state("good.asi") == VINCO_FOREIGN_RUNS && count("must never run") == 0 && g_wrongPlace == 0);
}

}  // namespace

int main(int argc, char** argv) {
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e) -> LONG {  // what was said until then
        void* base = nullptr;
        RtlPcToFileHeader(e->ExceptionRecord->ExceptionAddress, &base);
        wchar_t file[512] = L"";
        GetModuleFileNameW(static_cast<HMODULE>(base), file, 512);
        std::printf("FAIL  crashed: 0x%08lX in %ls+0x%llX%s\n", e->ExceptionRecord->ExceptionCode, file, static_cast<unsigned long long>(static_cast<char*>(e->ExceptionRecord->ExceptionAddress) - static_cast<char*>(base)), log().c_str());
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    });
    if (argc < 3) return 2;
    std::error_code left;
    fs::remove_all(g_folder.at = fs::absolute(argv[2]) / "mods", left);
    fs::create_directories(g_folder.at);
    for (int i = 3; i < argc; ++i)
        if (const std::string a = argv[i]; a.find('=') != std::string::npos) g_roles[a.substr(0, a.find('='))] = a.substr(a.find('=') + 1);
    const HMODULE engine = LoadLibraryW(fs::path(argv[1]).wstring().c_str());
    const auto ask = engine ? reinterpret_cast<VincoForeignFn>(GetProcAddress(engine, "vincoForeign")) : nullptr;
    check("the engine is there", ask != nullptr && g_roles.size() >= 10);
    if (!ask) return vtest::finish("foreignenginetest");
#define VINCO_ONE(n) if (!GetProcAddress(engine, #n)) check("it exports " #n, false);
    VINCO_SERVED_VICEHOOK(VINCO_ONE)
#undef VINCO_ONE
    g_main = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
    static const VincoHook table = makeTable();
    const std::wstring mods = g_folder.path().wstring(), mark = mods + L"\\mark.txt";
    g_engine = ask(&table, mods.c_str(), mark.c_str());
    check("it takes the hook, and again after a reload of the menu", g_engine && ask(&table, mods.c_str(), mark.c_str()) == g_engine && g_scripts.size() == 1);
    good(), sleeps(), broken(), hosts(), order();
    return vtest::finish("foreignenginetest");
}
