// The check of our own files as the menu runs it (menu/files_check.inc): asked once, on a thread of its own, what is kept of the answer, that
// nothing goes on after Skip or after the end of the screen, and what the row and the Diagnostic centre say. The rest of the menu is a few
// stand-ins here; the page is the real one (menu/launch_ui.h), without drawing. No game.
#include "../menu/cheats.h"
#include "../menu/files_check.h"
#include "../menu/launch_files.h"
#include "../menu/launch_ui.h"
#include "support/check.h"
#include "support/temp_folder.h"
#include "support/test_key.h"

#include <atomic>
#include <memory>
#include <mutex>

namespace fs = std::filesystem;
#define VINCO_RELEASE_TEST 0

// ---- what the menu has around it
fs::path g_data;
bool g_nobody = false;
std::vector<std::string> g_log, g_notes;
int g_shown = 0;
fs::path dataFolder() { return g_data; }
void logLine(const char* text) { g_log.push_back(text); }
void notify(const std::string& text) { g_notes.push_back(text); }
namespace vhcompat { const char kVersion[] = "1.1.0"; }
namespace vhlicence { bool nobodyThere() { return g_nobody; } }
namespace vhfolders { void showFolder(const fs::path&) { ++g_shown; } }
namespace vhmods { uint8_t kModsKey[64]; }
namespace vhlaunch {
std::map<std::string, std::string> g_ini;
std::map<std::string, std::string> readIni() { return g_ini; }
bool changeIni(const std::map<std::string, std::string>& changes) { for (const auto& [k, v] : changes) g_ini[k] = v; return true; }
}  // namespace vhlaunch
#include "../menu/files_check.inc"

namespace {
using namespace vhlaunchui;
using vhfilecheck::View;
void cRect(float, float, float, float, uint32_t) {}
void cPoly(const float*, int, uint32_t) {}
void cImage(int, float, float, float, float, float) {}
void cText(const char*, float, float, float, uint32_t, int) {}
int g_cuts = 0;
const Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};

struct Release {
    vtest::TempFolder folder{"vinco-filecheckrun"};
    explicit Release(const vtest::TestKey& key, size_t large = 0) {
        std::map<std::string, std::string> files = {{"VINCOHook.dll", "hook"}, {"VINCO/VINCO.asi", "menu"}, {"scripts/taxi/main.lua", "x\n"}, {"scripts/taxi/manifest.ini", "name = Taxi\nauthor = VINC\n"}};
        for (size_t i = 0; i < large; ++i) files["VINCO/thumbs/" + std::to_string(i) + ".webp"] = std::string(16u << 20, 'p');
        std::string list = "VINCO-CHECK 1\nversion 1.1.0\nmods 1.1.0.0\nfiles " + std::to_string(files.size()) + "\n";
        for (const auto& [n, t] : files) folder.put(fs::u8path(n), t), list += "file " + vhmods::signedlist::sha256Hex(t) + " " + std::to_string(t.size()) + " " + n + "\n";
        folder.put("VINCO/VINCO-CHECK.txt", list), folder.put("VINCO/VINCO-CHECK.sig", key.sign(list));
        g_data = folder.path() / "VINCO";
        vhlaunch::g_ini.clear(), g_log.clear(), g_notes.clear();
    }
};
State begin() {
    State s;
    s.setupDone = true;
    vhfiles::atStart(s, vhlaunch::readIni());
    turnTo(s, nextQuestion(s));
    return s;
}
Action picture(State& s, const Input& in = {}) {  // one round of the launch screen
    vhfiles::round(s);
    const Action a = frame(kCanvas, s, in);
    vhfiles::act(s, a);
    return a;
}
Input key(int which) {
    Input in;
    (which == 0 ? in.enter : which == 1 ? in.esc : which == 2 ? in.left : in.right) = true;
    return in;
}
bool logged(const char* part) {
    return std::any_of(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}
std::string kept() { const std::string v = vhlaunch::g_ini["files"]; return v.substr(v.find_last_of(' ') + 1); }
bool threadsGone(int ms) {
    for (; ms > 0 && vhfiles::g_threads; ms -= 5) Sleep(5);
    return !vhfiles::g_threads;
}
}  // namespace

int main() {
    const vtest::TestKey sign;
    std::copy(sign.open(), sign.open() + 64, vhmods::kModsKey);
    {
        Release r(sign);
        State s = begin();
        check("asked at the first start of a version", s.page == FILES && s.files.asks);
        picture(s, key(2)), picture(s, key(0));
        check("Yes: the thread goes, and the ini already says so, in case the game ends here", s.files.phase == View::RUN && kept() == "started" && vhfiles::g_start);
        for (int i = 0; i < 400 && s.files.phase == View::RUN; ++i) Sleep(5), picture(s);
        check("its result comes to the page", s.files.phase == View::DONE && vhfilecheck::good(s.files.result) && s.files.result.proof == vhfilecheck::SIGNED && kept() == "yes");
        check("... into the log, with the prefix", logged("file check: finished, the list is signed by us"));
        check("... and into the note for later sessions", vhlaunch::g_ini["files_said"] == "1.1.0 0 0", vhlaunch::g_ini["files_said"]);
        const auto told = vhfiles::told();
        check("the Diagnostic centre says it, with the two sums", told.fine && told.rows.size() == 2 && told.rows[0].rfind("VINCOHook.dll ", 0) == 0);
        picture(s, key(0));
        check("then the first page, and the next start does not ask", s.page == HOME && begin().page == HOME && threadsGone(1000));
        r.folder.put("VINCO/VINCO-MODS.txt", "newer"), r.folder.put("VINCO/VINCO-MODS.sig", "x");
        check("other mods: asked once more", begin().page == FILES);
    }
    {
        Release r(sign);
        State s = begin();
        picture(s, key(1));
        check("No: no thread, kept for this version", s.page == HOME && kept() == "no" && !vhfiles::g_threads && begin().page == HOME);
    }
    {
        Release r(sign, 12);
        State s = begin();
        picture(s, key(2)), picture(s, key(0)), Sleep(20), picture(s);
        const ULONGLONG from = GetTickCount64();
        picture(s, key(1));
        const bool gone = threadsGone(1000);
        const ULONGLONG took = GetTickCount64() - from;
        check("Skip: the page goes at once, the thread within a tenth of a second", s.page == HOME && gone && took <= 110 && kept() == "skipped" && !vhfiles::g_start, std::to_string(took) + " ms");
        picture(s);
        check("Skip: no result comes afterwards, and it is no finding", !vhlaunch::g_ini.count("files_said") && logged("skipped after"));
        check("Skip: not asked again for the same files", begin().page == HOME);
    }
    {
        Release r(sign, 12);
        State s = begin();
        picture(s, key(2)), picture(s, key(0)), Sleep(10);
        vhfiles::leave();
        check("the launch screen goes: the thread, too", threadsGone(200) && !vhfiles::g_start && logged("the launch screen went"));
    }
    {
        Release r(sign);
        g_nobody = true;
        check("a run that nobody watches is not asked", begin().page == HOME);
        g_nobody = false;
        fs::remove(g_data / "VINCO-CHECK.txt");
        check("a build without a list is not asked", begin().page == HOME);
        vhfiles::again();
        check("... and the row says why", !vhfiles::g_again && g_notes.size() == 1 && g_notes[0].rfind("There is no list", 0) == 0);
    }
    {
        Release r(sign);
        r.folder.put("VINCO/VINCO.asi", "menU");
        State s = begin();
        picture(s, key(2)), picture(s, key(0));
        for (int i = 0; i < 400 && s.files.phase == View::RUN; ++i) Sleep(5), picture(s);
        check("a program file changed: serious, and it stays on the page", s.page == FILES && vhfilecheck::serious(s.files.result) && vhlaunch::g_ini["files_said"] == "1.1.0 3 1");
        picture(s, key(3)), picture(s, key(0));
        check("the folder can be shown from there", g_shown == 1 && s.page == FILES);
        vhfiles::again(), vhfiles::again();
        check("the row: one check at a time", g_notes.size() == 2 && g_notes[1].find(" of ") != std::string::npos);
        bool came = false;
        for (int i = 0; i < 400 && !came; ++i) Sleep(5), came = vhfiles::tick();
        check("the row: its result is told, and named in the Diagnostic centre", came && g_notes.back().find("A program file") == 0 && !vhfiles::told().fine && vhfiles::told().rows.back() == "program file changed: VINCO/VINCO.asi", g_notes.back());
        check("the row: told once", !vhfiles::tick());
    }
    {
        Release r(sign, 12);
        vhfiles::again(), Sleep(10);
        const ULONGLONG from = GetTickCount64();
        const bool stopped = vhfiles::stop();
        check("the menu goes: nothing of ours is left within a tenth of a second", stopped && GetTickCount64() - from <= 110 && !vhfiles::g_threads);
        g_notes.clear(), vhfiles::again();
        check("... and nothing begins any more", !vhfiles::g_again && !vhfiles::g_threads);
    }
    return vtest::finish("filecheckruntest");
}
