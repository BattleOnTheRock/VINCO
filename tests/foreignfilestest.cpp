// Whose is it? The recogniser of mods made for other loaders (menu/lua/foreign_files.cpp): made-up files of every kind, damaged and hostile ones, and folders
// that lead in circles. Nothing is loaded.   foreignfilestest <a real plugin, tests/testplugin.cpp>
// old names on purpose, whole file: it names the loaders those mods were made for
#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <chrono>
#include <random>

#include "../menu/foreign_files.h"
#include "../menu/foreign_served.h"
#include "support/check.h"
#include "support/made_program.h"
#include "support/temp_folder.h"

using namespace vhforeign;
using vtest::MadeProgram;

static Found look(const MadeProgram& p, const std::string& name = "thing.asi") {
    const std::string b = p.bytes();
    return lookAtProgram(reinterpret_cast<const uint8_t*>(b.data()), b.size(), name);
}
static bool is(const Found& f, Maker maker) { return f.maker == maker; }

static void programs() {
    MadeProgram hooked;
    hooked.imports = {{"KERNEL32.dll", {"Sleep"}}, {"ViceHook.dll", {"scriptRegister", "scriptWait", "nativeInit"}}};
    Found f = look(hooked, "Speed.asi");
    check("a plugin that imports ViceHook.dll is one for it", is(f, Maker::vicehook) && f.missing.empty() && f.name == "Speed", f.note);
    check("... and nothing in it speaks against unloading", f.canUnload);
    hooked.imports[1].second.insert(hooked.imports[1].second.end(), {"hookInstall", "memWrite", "hookInstall"});
    f = look(hooked);
    check("functions we do not have are named, each once", f.missing == std::vector<std::string>{"hookInstall", "memWrite"});
    hooked.imports[0].second = {"CreateThread"};
    check("one that starts threads is not unloaded", !look(hooked).canUnload);
    MadeProgram late;
    late.lateImports = {{"VICEHOOK.DLL", {"drawText", "audioPlay"}}};
    f = look(late);
    check("late imports count, and the case of the name does not", is(f, Maker::vicehook) && f.missing == std::vector<std::string>{"audioPlay"});

    MadeProgram p;
    p.exports = {"vise_plugin_init", "vise_plugin_shutdown"};
    check("vise_plugin_init: a plugin for VISE", is(look(p), Maker::vise));
    p.exports = {"shvi_plugin_load"};
    check("shvi_plugin_load: a plugin for ScriptHook VI", is(look(p), Maker::scripthook));
    p.exports = {"kerosene_addon_info", "kerosene_addon_init"};
    check("kerosene_addon_init: an addon of another menu", is(look(p), Maker::addon));
    p.exports = {"vincoStart", "vincoStop"};
    check("vincoStart: ours", is(look(p), Maker::vinco));
    p.exports = {"scriptRegister", "nativeInit", "scriptWait"};
    check("a hook itself is not taken for a plugin", is(look(p, "hook.dll"), Maker::otherLoader));
    p.exports = {};
    check("a DLL without any mark: not recognised", is(look(p, "helper.dll"), Maker::unknown));
    p.imports = {{"ScriptHookV.dll", {"?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z"}}};
    check("ScriptHookV.dll: for GTA V", is(look(p), Maker::gta5));
    p.imports = {{"ScriptHookVI.dll", {"scriptWait"}}};
    f = look(p);
    check("another script hook as a DLL: its name is what is missing", is(f, Maker::unknown) && f.missing == std::vector<std::string>{"scripthookvi.dll"});
    p.imports = {};
    p.machine = IMAGE_FILE_MACHINE_I386;
    check("32 bit: another kind of program", is(look(p), Maker::otherSystem) && look(p).note == "32 bit");
    p.machine = IMAGE_FILE_MACHINE_AMD64, p.dotNet = true;
    check(".NET: another kind of program", is(look(p), Maker::otherSystem));
    p.extra = "ScriptHookVDotNet3";
    check(".NET for ScriptHookVDotNet: for GTA V", is(look(p), Maker::gta5));
}

static void hostile() {
    MadeProgram p;
    p.imports = {{"ViceHook.dll", {"scriptRegister", "drawText"}}}, p.exports = {"vise_plugin_init", "other"};
    const std::string whole = p.bytes();
    const auto at = [&](const std::string& b) { return lookAtProgram(reinterpret_cast<const uint8_t*>(b.data()), b.size(), "x.asi"); };
    int wrong = 0;
    for (size_t n = 0; n < whole.size(); ++n)
        if (!is(at(whole.substr(0, n)), Maker::broken)) ++wrong;
    check("cut off at any place: damaged, and never taken for a plugin", wrong == 0, std::to_string(wrong));
    check("a text file with the ending of a plugin: broken", is(at("Copy this file into the mods folder."), Maker::broken));

    // Any four bytes changed in any place of the head and the tables: the reader comes back, whatever it says.
    std::mt19937 dice(12);
    const auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 60000; ++i) {
        std::string b = whole;
        for (int k = 0; k < 1 + i % 3; ++k) {
            const uint32_t v = i % 4 ? static_cast<uint32_t>(dice()) : 0x1000 + dice() % 0x400;
            std::memcpy(b.data() + dice() % (b.size() - 4), &v, 4);
        }
        at(b);
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    check("60,000 damaged files: read to the end, none of them for long", s < 30.0, std::to_string(s));

    // A table of names that never ends, in a large file.
    MadeProgram endless;
    endless.imports = {{"ViceHook.dll", {"scriptRegister"}}};
    std::string b = endless.bytes();
    IMAGE_SECTION_HEADER section;
    const size_t head = 0x80 + sizeof(IMAGE_NT_HEADERS64);
    std::memcpy(&section, b.data() + head, sizeof section);
    IMAGE_NT_HEADERS64 nt;
    std::memcpy(&nt, b.data() + 0x80, sizeof nt);
    const uint32_t from = 0x1000 + static_cast<uint32_t>(b.size() - 0x400);
    const uint64_t cell = 0x1000 + b.find("scriptRegister") - 0x400 - 2;
    for (int i = 0; i < 500000; ++i) b.append(reinterpret_cast<const char*>(&cell), 8);
    section.SizeOfRawData = section.Misc.VirtualSize = static_cast<DWORD>(b.size() - 0x400);
    std::memcpy(b.data() + head, &section, sizeof section);
    IMAGE_IMPORT_DESCRIPTOR d;
    const size_t list = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress - 0x1000 + 0x400;
    std::memcpy(&d, b.data() + list, sizeof d);
    d.OriginalFirstThunk = from;
    std::memcpy(b.data() + list, &d, sizeof d);
    check("a table of names without an end: damaged, and soon", is(at(b), Maker::broken));
}

static void scripts() {
    check("vise. in a Lua file: a script for VISE", is(lookAtScript("vise.on_tick(function(dt) end)", "a.lua"), Maker::viseScript));
    check("... not when it stands in a comment only", is(lookAtScript("-- vise.log is not used\nprint(1)", "a.lua"), Maker::luaScript));
    check("... and not inside another name", is(lookAtScript("local x = advise.me", "a.lua"), Maker::luaScript));
    check("a Luau file is one by its ending", is(lookAtScript("local x: number = 1", "a.luau"), Maker::viseScript));
    check("a translated script is not run", is(lookAtScript(std::string("\x1bLua\x54\0", 6), "a.lua"), Maker::broken));
}

// A folder that is a link to another one, as mklink /J makes it. Needs no rights.
static bool junction(const std::filesystem::path& at, const std::filesystem::path& to) {
    std::filesystem::create_directories(at);
    const HANDLE h = CreateFileW(at.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const std::wstring real = L"\\??\\" + to.wstring();
    struct Data { DWORD tag; WORD length, zero, nameAt, nameSize, shownAt, shownSize; wchar_t text[600]; } d = {};
    d.tag = IO_REPARSE_TAG_MOUNT_POINT, d.nameSize = static_cast<WORD>(real.size() * 2), d.shownAt = static_cast<WORD>(d.nameSize + 2);
    std::memcpy(d.text, real.c_str(), d.nameSize);
    d.length = static_cast<WORD>(8 + d.nameSize + 4);
    DWORD got = 0;
    const bool ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &d, d.length + 8u, nullptr, 0, &got, nullptr) != 0;
    CloseHandle(h);
    return ok;
}

static const Found* with(const Survey& s, const std::string& id) {
    const auto at = std::find_if(s.found.begin(), s.found.end(), [&](const Found& f) { return f.id == id; });
    return at == s.found.end() ? nullptr : &*at;
}

static void folders(const char* realPlugin) {
    const vtest::TempFolder t("vinco-foreign");
    MadeProgram hooked, vise;
    hooked.imports = {{"ViceHook.dll", {"scriptRegister"}}}, vise.exports = {"vise_plugin_init"};
    t.put("mods/Speed.asi", hooked.bytes()), t.put("mods/readme.txt", "x"), t.put("mods/VINCO/VINCO.asi", vise.bytes());
    t.put("mods/plugins/deep/Flow.asi", vise.bytes()), t.put("mods/plugins/Old.asi.off", vise.bytes());
    t.put("mods/scripts/fog.luau", "vise.log('x')"), t.put("mods/scripts/mine/main.lua", "vh.log('x')"), t.put("mods/scripts/one.lua", "vh.log('x')");
    t.put("mods/scripts/mine/lib.dll", "x");
    t.put("mods/loose/Red cars/common/a.meta", "x"), t.put("mods/loose/Red cars/common/b.meta", "x"), t.put("mods/rpf/big.rpf", "RPF8....");
    t.put("mods/old.rpf", "7FPR...."), t.put("mods/pack.zip", "PK"), t.put("mods/trainer.oiv", "PK"), t.put("mods/empty.asi", "");
    t.put("Beside.asi", hooked.bytes());
    const std::wstring mods = (t.path() / "mods").wstring();
    check("(a link in a circle is there)", junction(t.path() / "mods/plugins/again", t.path() / "mods") && junction(t.path() / "mods/loose/round", t.path() / "mods/loose"));

    const Survey s = lookThrough(mods);
    std::string all;
    for (const Found& f : s.found) all += "\n      " + f.id + " = " + wordFor(f.maker) + " (" + f.note + ")";
    const auto has = [&](const char* id, Maker maker) {
        const Found* const f = with(s, id);
        check(std::string("found: ") + id, f && f->maker == maker, all);
    };
    has("speed.asi", Maker::vicehook), has("plugins/deep/flow.asi", Maker::vise), has("plugins/old.asi.off", Maker::vise), has("scripts/fog.luau", Maker::viseScript);
    has("scripts/one.lua", Maker::luaScript), has("loose/red cars", Maker::gameFiles), has("rpf/big.rpf", Maker::gameFiles), has("old.rpf", Maker::gta5), has("pack.zip", Maker::packed);
    has("trainer.oiv", Maker::gta5), has("empty.asi", Maker::broken), has("../beside.asi", Maker::vicehook);
    check("nothing else: not our own folder, not the mods the host has, no link followed", s.found.size() == 12, all);
    check("a name with .off behind it counts as switched off", with(s, "plugins/old.asi.off") && with(s, "plugins/old.asi.off")->offByName && with(s, "plugins/old.asi.off")->name == "Old");
    check("game files are counted", with(s, "loose/red cars") && with(s, "loose/red cars")->files == 2);
    check("a mods folder that is not there: nothing", lookThrough(mods + L"-no").found.empty());

    for (int i = 0; i < 400; ++i) t.put("mods/plugins/many/p" + std::to_string(i) + ".asi", "x");
    Limits few;
    few.rows = 50, few.entries = 200;
    const Survey cut = lookThrough(mods, few);
    check("more than the limit: it stops and says so", cut.cutOff && cut.found.size() <= 50 && cut.looked <= 200 + 10, std::to_string(cut.looked));

    // Larger than any plugin: not read. The file takes no room on the disk.
    const std::filesystem::path huge = t.put("huge/huge.asi", "MZ");
    const HANDLE h = CreateFileW(huge.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD got = 0;
    DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &got, nullptr);
    LARGE_INTEGER size;
    size.QuadPart = 700ll << 20;
    SetFilePointerEx(h, size, nullptr, FILE_BEGIN), SetEndOfFile(h), CloseHandle(h);
    const Found big = lookAtFile(huge.wstring(), "huge.asi");
    check("a huge file is not read", is(big, Maker::broken) && big.note == "too large for a plugin", big.note);
    const HANDLE held = CreateFileW((mods + L"\\Speed.asi").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("a file that another program holds: said, no fault", lookAtFile(mods + L"\\Speed.asi", "Speed.asi").note == "it cannot be read now");
    CloseHandle(held);

    const Found real = lookAtFile(std::filesystem::path(realPlugin).wstring(), "testplugin.dll");
    check("a real plugin from the compiler is read", is(real, Maker::vinco), real.note);

    const std::filesystem::path sum = t.put("sum.bin", "abc");
    check("the sum of a file is its SHA-256", sumOfFile(sum.wstring()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", sumOfFile(sum.wstring()));
    void* keep = nullptr;
    sumOfFile(sum.wstring(), &keep);
    const HANDLE write = CreateFileW(sum.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    check("while it is kept nobody else writes to it", keep && write == INVALID_HANDLE_VALUE);
    if (keep) CloseHandle(keep);
    check("the sum of a file that is not there: none", sumOfFile(L"C:\\no\\such.file").empty());
}

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("foreignfilestest <a plugin>"), 2;
    programs(), hostile(), scripts(), folders(argv[1]);
    return vtest::finish("foreignfilestest");
}
