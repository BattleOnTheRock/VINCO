// The check of our own files (menu/files_check_view.h, menu/files_check.h): every finding on folders of its own, the list and its signature,
// what stops it, and when the question comes. The key that signs is made at run time (tests/support/test_key.h). No game, no drawing.
//   filechecktest                 the tests
//   filechecktest --measure DIR   only reads: how long a check of the mods folder DIR takes (DIR\VINCO\VINCO-CHECK.txt has to be there)
#include "../menu/files_check.h"
#include "support/check.h"
#include "support/temp_folder.h"
#include "support/test_key.h"

#include <chrono>
#include <thread>

namespace fs = std::filesystem;
using namespace vhfilecheck;

namespace {
std::string sumOf(const std::string& text) { return sl::sha256Hex(text); }
std::string plain(std::string text) {
    for (size_t at; (at = text.find("\r\n")) != std::string::npos;) text.erase(at, 1);
    return text;
}

struct Package {  // a mods folder as a release leaves it
    vtest::TempFolder folder{"vinco-filecheck"};
    std::map<std::string, std::string> files;
    std::string version = "1.1.0", mods = "1.1.0.0";
    Package() {
        files = {{"VINCOHook.dll", "the hook"}, {"VINCO/VINCO.asi", std::string(700'000, 'm')}, {"VINCO/VincoStudio.dll", "studio"}, {"VINCO/lang/de.txt", "a => b\r\n"}, {"VINCO/thumbs/page 1.webp", "picture"},
                 {"scripts/taxi/main.lua", "return 1\r\n"}, {"scripts/taxi/manifest.ini", "name = Taxi\r\nauthor = VINC\xC3\x98\r\n"}, {"scripts/pet/main.lua", "return 2\n"}, {"scripts/pet/parts/a.lua", "a\n"}};
        for (const auto& [n, t] : files) put(n, t);
    }
    void put(const std::string& name, const std::string& text) { folder.put(fs::u8path(name), text); }
    void remove(const std::string& name) { fs::remove_all(folder.path() / fs::u8path(name)); }
    std::string list() const {
        std::string out = "VINCO-CHECK 1\nversion " + version + "\nmods " + mods + "\nfiles " + std::to_string(files.size()) + "\n";
        for (const auto& [n, t] : files) out += "file " + sumOf(t) + " " + std::to_string(t.size()) + " " + n + "\n";
        return out;
    }
    void write(const vtest::TestKey* key) {
        put("VINCO/VINCO-CHECK.txt", list());
        if (key) put("VINCO/VINCO-CHECK.sig", key->sign(list()));
    }
};
std::string modsList(const std::string& version, const std::map<std::string, std::string>& taxi) {
    std::string out = "VINCO-MODS 1\nversion " + version + "\nmenu 1.1.0\nmod taxi " + std::to_string(taxi.size()) + "\n";
    for (const auto& [n, t] : taxi) out += "file " + n + " " + sumOf(plain(t)) + "\n";
    return out;
}
Setup setupFor(const Package& p, const uint8_t* key) {
    Setup s;
    s.folder = p.folder.path().wstring(), s.key = key, s.breath = [] {};
    return s;
}
Result run(const Package& p, const uint8_t* key) {
    Progress go;
    return Check(setupFor(p, key), go).run(look(p.folder.path().wstring()));
}
std::string names(const Result& r) {
    std::string out;
    for (const Found& f : r.found) out += std::to_string(f.kind) + ":" + f.path + " ";
    return out + "(end " + std::to_string(r.end) + ", proof " + std::to_string(r.proof) + ", " + r.why + ")";
}
bool only(const Result& r, Kind kind, const std::string& path) { return all(r) == 1 && r.found.size() == 1 && r.found[0].kind == kind && r.found[0].path == path; }

void whatIsFound(const vtest::TestKey& key) {
    {
        Package p;
        p.write(&key);
        const Result r = run(p, key.open());
        check("all well: signed, every file looked at", good(r) && r.proof == SIGNED && !serious(r) && r.at == 9 && r.of == 9, names(r));
        check("all well: the sums of the two program files are told", r.hookSum == sumOf("the hook") && r.menuSum == sumOf(p.files["VINCO/VINCO.asi"]));
        check("all well: the log names the end, the signature and the time, and no folder of the PC", logLines(r)[0].find("finished, the list is signed by us") == 0 && logLines(r)[0].find(":\\") == std::string::npos, logLines(r)[0]);
        const uint8_t none[64] = {};
        const Result u = run(p, none);
        check("no key in the program: complete, and never called signed", good(u) && u.proof == UNSIGNED, names(u));
        check("no key at all behaves the same", run(p, nullptr).proof == UNSIGNED);
        const vtest::TestKey other;
        const Result o = run(p, other.open());
        check("a signature of another key: not ours, nothing is compared, serious", o.proof == NOT_OURS && o.end == NOTHING && serious(o) && !good(o) && o.at == 0, names(o));
        check("... and the two sums are there all the same", o.hookSum == sumOf("the hook") && !o.menuSum.empty());
        p.put("VINCO/VINCO-CHECK.txt", p.list() + "file " + sumOf("x") + " 1 VINCO/more.txt\n");
        check("the list changed after signing: not ours", run(p, key.open()).proof == NOT_OURS);
        p.write(&key), p.put("VINCO/VINCO-CHECK.sig", "hello");
        check("a signature that is none: not ours", run(p, key.open()).proof == NOT_OURS);
        p.remove("VINCO/VINCO-CHECK.sig");
        check("no signature beside the list: compared, but not called signed", good(run(p, key.open())) && run(p, key.open()).proof == UNSIGNED);
    }
    const auto after = [&](const char* what, Kind kind, const std::string& path, const std::function<void(Package&)>& change, bool grave = false) {
        Package p;
        p.write(&key);
        change(p);
        const Result r = run(p, key.open());
        check(what, r.end == WHOLE && only(r, kind, path) && serious(r) == grave && !good(r), [&] { return names(r); });
    };
    after("the hook changed: serious", PROGRAM, "VINCOHook.dll", [](Package& p) { p.put("VINCOHook.dll", "the hooK"); }, true);
    after("the menu changed in its last byte, same size: serious", PROGRAM, "VINCO/VINCO.asi", [](Package& p) { p.put("VINCO/VINCO.asi", std::string(699'999, 'm') + "n"); }, true);
    after("a mod changed: no alarm", MOD, "scripts/taxi/main.lua", [](Package& p) { p.put("scripts/taxi/main.lua", "return 3\r\n"); });
    after("a language file changed", DATA, "VINCO/lang/de.txt", [](Package& p) { p.put("VINCO/lang/de.txt", "a => c\r\n"); });
    after("a picture is missing", MISSING, "VINCO/thumbs/page 1.webp", [](Package& p) { p.remove("VINCO/thumbs/page 1.webp"); });
    after("a mod that was thrown out is one finding", MISSING, "scripts/pet", [](Package& p) { p.remove("scripts/pet"); });
    after("a mod of somebody else in a folder of that name is one finding", MOD, "scripts/taxi", [](Package& p) { p.put("scripts/taxi/manifest.ini", "name = X\nauthor = Somebody\n"), p.put("scripts/taxi/other.lua", "x"); });
    after("a program that nobody listed", EXTRA, "VINCO/version.dll", [](Package& p) { p.put("VINCO/version.dll", "x"); });
    after("code that nobody listed, deep in a mod of ours", EXTRA, "scripts/taxi/sub/More.LUA", [](Package& p) { p.put("scripts/taxi/sub/More.LUA", "x"); });
    {
        Package p;
        p.write(&key);
        for (const char* mine : {"VINCO/VINCO_Settings.ini", "VINCO/logs/a.exe", "VINCO/plugins/mine.asi", "VINCO/foreign/ViceHook.dll", "VINCO/lang/pl.txt", "VINCO/mapnames/20-mine.tsv", "VINCO/radio/song.mp3",  // old name on purpose: our file for plugins of other loaders
                                 "VINCO/VINCO-FILES.txt", "scripts/taxi/store.json", "scripts/taxi/settings.json", "scripts/taxi/my-riddle.txt", "scripts/taxi/test.lua", "scripts/taxi/parts/x_test.lua",
                                 "scripts/recorder-of-mine/main.lua", "other.asi", "somebody/else.dll", "VINCO-backups/1.0.0/VINCO.asi"})
            p.put(mine, "the player's");
        const Result r = run(p, key.open());
        check("what the player and the mods write, own mods, plugins and other people's files are no finding", good(r), names(r));
    }
    {
        Package p;
        p.write(&key);
        const auto held = p.folder.path() / "VINCO" / "lang" / "de.txt";
        const HANDLE h = CreateFileW(held.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);  // somebody lets nobody in
        const Result r = run(p, key.open());
        CloseHandle(h);
        check("a file that cannot be read is named, and is no change", only(r, UNREAD, "VINCO/lang/de.txt") && !serious(r) && r.end == WHOLE, names(r));
    }
    {
        Package p;
        p.write(&key);
        p.put("VINCO/VINCO.asi", "short"), p.put("scripts/pet/main.lua", "x"), p.remove("VINCO/lang/de.txt"), p.put("VINCO/a.exe", "x"), p.put("VINCO/thumbs/page 1.webp", "other");
        const Result r = run(p, key.open());
        check("many findings: in the order of what matters", r.found.size() == 5 && r.found[0].kind == PROGRAM && r.found[1].kind == EXTRA && r.found[2].kind == DATA && r.found[3].kind == MOD && r.found[4].kind == MISSING && serious(r), names(r));
    }
    {
        Package p;
        p.write(&key);
        for (const auto& [n, t] : p.files) SetFileAttributesW((p.folder.path() / fs::u8path(n)).c_str(), FILE_ATTRIBUTE_READONLY);
        const Result r = run(p, key.open());
        const HANDLE own = CreateFileW((p.folder.path() / "VINCOHook.dll").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const Result inUse = run(p, key.open());
        CloseHandle(own);
        for (const auto& [n, t] : p.files) SetFileAttributesW((p.folder.path() / fs::u8path(n)).c_str(), FILE_ATTRIBUTE_NORMAL);
        check("files that are only for reading, and one a running program holds as Windows does", good(r) && good(inUse), names(r) + names(inUse));
        const HANDLE ours = CreateFileW(under(reach(p.folder.path().wstring()), "VINCOHook.dll").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        const File reading(under(reach(p.folder.path().wstring()), "VINCO/VINCO.asi"));
        std::error_code ec;
        fs::rename(p.folder.path() / "VINCO" / "VINCO.asi", p.folder.path() / "VINCO" / "away.asi", ec);
        check("while a file is read, others may rename it", !ec && reading.state == Got::done, ec.message());
        CloseHandle(ours);
    }
}

void newerMods(const vtest::TestKey& key) {
    const std::map<std::string, std::string> taxi = {{"main.lua", "return 9\r\n"}, {"manifest.ini", "name = Taxi\nauthor = VINC\n"}, {"new.lua", "n\n"}, {"test.lua", "t\n"}};
    const auto bring = [&](Package& p, const std::string& version, const vtest::TestKey* sign) {
        const std::string list = modsList(version, taxi);
        for (const auto& [n, t] : taxi) if (n != "test.lua") p.put("scripts/taxi/" + n, t);
        p.remove("scripts/pet"), p.put("VINCO/VINCO-MODS.txt", list);
        if (sign) p.put("VINCO/VINCO-MODS.sig", sign->sign(list));
    };
    {
        Package p;
        p.write(&key), bring(p, "1.1.0.1", &key);
        const Result r = run(p, key.open());
        check("newer mods with a list of ours: it counts for them, line ends as LF, and its test may lack", good(r) && r.mods == "1.1.0.1", names(r));
        p.put("scripts/taxi/test.lua", "t\r\n");
        check("... the test out of the testers' pack is known", good(run(p, key.open())));
        p.put("scripts/taxi/new.lua", "m\n");
        check("... and a change of one of them is found", only(run(p, key.open()), MOD, "scripts/taxi/new.lua"), names(run(p, key.open())));
        const Result u = run(p, nullptr);
        check("... in a program without a key it counts as well, unsigned", u.proof == UNSIGNED && only(u, MOD, "scripts/taxi/new.lua"), names(u));
    }
    {
        Package p;
        p.write(&key), bring(p, "1.1.0.1", nullptr);
        const Result r = run(p, key.open());
        check("newer mods whose list is not signed: the first list counts, and that list is named", r.count[DATA] == 1 && r.count[MOD] > 0 && r.count[MISSING] == 1 && r.mods.empty(), names(r));
    }
    {
        Package p;
        p.write(&key), bring(p, "1.0.0.9", &key);
        const Result r = run(p, key.open());
        check("an older list of ours does not count: nobody brings back old mods with it", r.count[MOD] > 0 && r.mods.empty(), names(r));
    }
}

void theList(const vtest::TestKey& key) {
    Package p;
    List l;
    std::string why;
    const std::string text = p.list(), sum(64, 'a');
    check("a list reads", parse(text, &l, &why) && l.version == "1.1.0" && l.mods == "1.1.0.0" && l.files.size() == 9 && l.files[0].path == "VINCO/VINCO.asi" && l.files[0].size == 700'000, why);
    const auto refuses = [&](const std::string& t) { return !parse(t, &l, &why) && l.files.empty() && !why.empty(); };
    bool cut = true;
    for (size_t n = 0; n < text.size(); n += 7) cut = cut && refuses(text.substr(0, n));
    check("a list that is cut off anywhere is none", cut);
    check("an empty list, one of a later form, one with other line ends", refuses("") && refuses("VINCO-CHECK 2\n" + text.substr(14)) && refuses("VINCO-CHECK 1\r\n" + text.substr(14)));
    const std::string head = "VINCO-CHECK 1\nversion 1.1.0\nmods 1.1.0.0\nfiles 1\n";
    check("one line alone", parse(head + "file " + sum + " 3 VINCO/a b\xC3\xA4.txt\n", &l, &why) && l.files[0].path == "VINCO/a b\xC3\xA4.txt", why);
    for (const char* bad : {"../saves.txt", "VINCO/../../x", "VINCO/..", "C:/x", "VINCO/a:b", "VINCO\\a.txt", "VINCO//a", "VINCO/a.", "VINCO/a ", "/VINCO/a", "other.asi", "scripts/loose.lua", "VINCO/logs/x.log",
                            "VINCO/VINCO-CHECK.txt", "VINCO/VINCO-MODS.sig", "VINCO/\xFF.txt", "VINCO/a?", "VINCO/a\tb", ""})
        check(std::string("a path that no list may name: ") + bad, refuses(head + "file " + sum + " 3 " + bad + "\n"));
    check("a sum or a size that is none", refuses(head + "file " + std::string(63, 'a') + " 3 VINCO/a\n") && refuses(head + "file " + std::string(64, 'G') + " 3 VINCO/a\n") && refuses(head + "file " + sum + " -3 VINCO/a\n") &&
                                               refuses(head + "file " + sum + "  VINCO/a\n") && refuses(head + "file " + sum + " 9999999999999 VINCO/a\n"));
    check("a file twice, also in other letters", refuses("VINCO-CHECK 1\nversion 1.1.0\nmods 1.1.0.0\nfiles 2\nfile " + sum + " 3 VINCO/a\nfile " + sum + " 3 vinco/A\n"));
    check("more or fewer files than it says", refuses(head) && refuses(head + "file " + sum + " 3 VINCO/a\nfile " + sum + " 3 VINCO/b\n"));
    p.write(&key), p.put("VINCO/VINCO-CHECK.txt", text.substr(0, 200));
    p.remove("VINCO/VINCO-CHECK.sig");
    const Result r = run(p, key.open());
    check("a damaged list: nothing is compared, and it says so", r.end == NOTHING && r.proof == UNREADABLE && serious(r) && !r.why.empty(), names(r));
    const Lists seen = look(p.folder.path().wstring());
    check("a damaged list is there, without a version", seen.there && seen.version.empty() && !seen.mark.empty());
    p.remove("VINCO/VINCO-CHECK.txt");
    check("no list: nothing to ask about", !look(p.folder.path().wstring()).there);
    check("a folder that is not there: nothing to ask about", !look(L"C:\\no such folder at all").there);
}

void whatStopsIt(const vtest::TestKey& key) {
    Package p;
    p.write(&key);
    const Lists lists = look(p.folder.path().wstring());
    {
        Progress go;
        Setup s = setupFor(p, key.open());
        go.stop = true;
        const Result r = Check(s, go).run(lists);
        check("stopped before it begins", r.end == STOPPED && !good(r) && !serious(r) && r.at == 0, names(r));
    }
    {
        Progress go;
        Setup s = setupFor(p, key.open());
        int asked = 0;
        s.clock = [&]() -> uint64_t { if (++asked == 6) go.stop = true; return 0; };  // in the middle of the large file
        const Result r = Check(s, go).run(lists);
        check("stopped in the middle of a file: what was not read is no finding", r.end == STOPPED && r.at < r.of && all(r) == 0, names(r));
    }
    {
        Progress go;
        Setup s = setupFor(p, key.open());
        uint64_t now = 0;
        s.limit = 5, s.clock = [&] { return now++; };
        const Result r = Check(s, go).run(lists);
        check("the time is over: it ends and says so", r.end == TOO_LONG && r.at < r.of && !serious(r), names(r));
    }
    {
        Progress go;
        Setup s = setupFor(p, key.open());
        s.clock = [&]() -> uint64_t { if (go.at.load() == 3) throw std::runtime_error("a fault"); return 0; };
        Result r;
        bool threw = false;
        try { r = Check(s, go).run(lists); } catch (...) { threw = true; }  // the clock throws once more at the end: the thread's own catch is for that
        check("a fault in the middle does not pass for a good result", threw || r.end == FAULT);
    }
    {  // on a thread, large files, as in the game
        Package big;
        for (int i = 0; i < 6; ++i) big.files["VINCO/thumbs/big" + std::to_string(i) + ".webp"] = std::string(24u << 20, static_cast<char>('a' + i));
        for (const auto& [n, t] : big.files) big.put(n, t);
        big.write(&key);
        Progress go;
        Setup s = setupFor(big, key.open());
        s.breath = [] { Sleep(1); };
        const Lists of = look(big.folder.path().wstring());
        Result r;
        std::thread t([&] { r = Check(s, go).run(of); });
        while (go.done == 0 && go.at < 5) std::this_thread::yield();
        const auto from = std::chrono::steady_clock::now();
        go.stop = true, t.join();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count();
        check("stopped from another thread: over within a tenth of a second", ms < 100, std::to_string(ms) + " ms");
        Progress again;
        const Result whole = Check(s, again).run(of);
        check("the same, to its end: the bar arrives at its end", good(whole) && again.part() == 1.f && again.at == again.of, names(whole));
    }
}

void manyAndLong(const vtest::TestKey& key) {
    Package p;
    for (int i = 0; i < 3000; ++i) p.files["VINCO/thumbs/p" + std::to_string(i) + ".webp"] = "picture " + std::to_string(i);
    std::string deep = "VINCO/thumbs";
    for (int i = 0; i < 4; ++i) deep += "/" + std::string(60, static_cast<char>('a' + i));
    p.files[deep + "/end.webp"] = "far down";
    p.files["VINCO/thumbs/\xD0\xA0\xD1\x83\xD1\x81 \xC3\xA4\xE2\x82\xAC.webp"] = "letters";
    const std::wstring root = reach(p.folder.path().wstring());
    for (const auto& [n, t] : p.files) {
        const std::wstring at = under(root, n);
        fs::create_directories(fs::path(at.substr(0, at.find_last_of(L'\\'))));
        std::ofstream(fs::path(at), std::ios::binary) << t;
    }
    p.write(&key);
    const Result r = run(p, key.open());
    check("3000 files, a path over 260 signs, letters of other scripts", good(r) && r.of == 3011 && under(root, deep + "/end.webp").size() > 270, names(r).substr(0, 300));
    for (int i = 0; i < 1000; ++i) p.put("VINCO/thumbs/p" + std::to_string(i) + ".webp", "x");
    p.put("VINCOHook.dll", "x");
    const Result many = run(p, key.open());
    check("a thousand changes: all counted, few kept, and the program file is still the first", many.count[DATA] == 1000 && many.found.size() <= kKept && many.found[0].kind == PROGRAM);
    fs::remove_all(fs::path(under(root, "VINCO/thumbs")));  // the long path: the folder's own end may not reach it
}

void whenItAsks() {
    const std::string v = "1.1.0", m = "0123456789abcdef";
    check("due: the first start of a version", due("", v, m, v) && due(answerLine("1.0.1", m, "yes"), v, m, v) && due("rubbish", v, m, v));
    check("due: not again after an answer", !due(answerLine(v, m, "yes"), v, m, v) && !due(answerLine(v, m, "skipped"), v, m, v) && !due(answerLine(v, m, "started"), v, m, v) && !due(answerLine(v, m, "no"), v, m, v));
    check("due: again when newer mods came", due(answerLine(v, "fedcba9876543210", "yes"), v, m, v) && due(answerLine(v, "fedcba9876543210", "skipped"), v, m, v));
    check("due: a No holds for the version, also with newer mods, and not for the next version", !due(answerLine(v, "fedcba9876543210", "no"), v, m, v) && due(answerLine("1.0.1", m, "no"), v, m, v));
    check("due: a list of another version is of other program files", !due("", v, m, "1.0.1"));
    check("due: a list that cannot be read is asked about, no list is not", due("", v, m, "") && !due("", v, "", ""));
    check("the kinds of a path", kindOf("vincohook.dll") == PROGRAM && kindOf("scripts/taxi/main.lua") == MOD && kindOf("vinco/lang/de.txt") == DATA && modOf("scripts/taxi/a/b") == "taxi" && modOf("scripts/taxi").empty());
}

int measure(const char* dir) {
    const std::wstring at = fs::u8path(dir).wstring();
    const Lists lists = look(at);
    if (!lists.there) return puts("no VINCO-CHECK.txt there"), 2;
    for (const DWORD breath : {1ul, 10ul}) {
        Setup s;
        s.folder = at, s.breath = [breath] { Sleep(breath); };
        Progress go;
        const Result r = Check(s, go).run(lists);
        printf("breath %lu ms: %s\n", breath, logLines(r)[0].c_str());
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 2 && std::string(argv[1]) == "--measure") return measure(argv[2]);
    const vtest::TestKey key;
    whatIsFound(key), newerMods(key), theList(key), whatStopsIt(key), manyAndLong(key), whenItAsks();
    return vtest::finish("filechecktest");
}
