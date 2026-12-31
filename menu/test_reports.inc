// Test reports in the menu: what it hands to test_reports_run.h, when a report goes, and what the launch screen asks. Pulled in by
// launch_screen.inc; the page in SETTINGS is test_reports_page.inc, what is a fault at all is seen in faults.inc. The rules are in test_reports.h.
//   VINCO_TestReports.txt   the answer, beside the menu's other files and once more in %temp%
//   VINCO_Faults.txt        only after a yes: the faults of a session, as fixed codes, until the next start of the game has sent them
//   sent-reports            in mods\VINCO: word for word what was sent, the newest ten
//   reports-preview         in mods\VINCO: what "Show what would be sent" wrote: the text the server would get. Writing it sends nothing
// As long as kAddress in test_reports.h is empty nothing in here does anything: no question, no file, no page, no thread.
// Untested in the game when written (2026-12-25, for fixed codes 2026-12-26).
namespace vhfault { using namespace ::vhfault; }  // fault_report.h lands inside of our unnamed namespace, its words (fault_steps.h) lie outside
#include "release_time.h"
#include "test_reports_run.h"

namespace vhreports {
Reports g_reports;
std::once_flag g_once;
std::atomic<int> g_threads{0};     // of ours, under way
std::atomic<bool> g_goes{false};   // the menu goes
std::atomic<int> g_shown{-2};      // what "Show what would be sent" came to, for the page: the reports in the folder, -1 none could be written, -2 nothing to say
std::atomic<bool> g_keeping{false};
std::vector<vhfault::Fault> g_toKeep;  // the script fills it, then the thread has it alone until g_keeping is false again

// Once in one run of the game, also when the plugins are loaded again in it (Insert): the mark belongs to the process and goes with it.
bool firstTime(const wchar_t* what) {
    const std::wstring me = std::to_wstring(GetCurrentProcessId());
    if (vhfolders::setting(what) == me) return false;
    return SetEnvironmentVariableW(what, me.c_str()) != FALSE;
}
std::string utf8(const std::wstring& s) { return std::filesystem::path(s).u8string(); }
std::string stampNow() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char s[32];
    snprintf(s, sizeof s, "%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return s;
}
// Which folder of an account this is: its path and its number on the disk it lies on, which another PC does not have. A file that was copied to
// another PC does not count there. If Windows ever gives the folder another number, the player is asked once more and nothing is sent before.
// It stays on this PC: only its salted hash is written, into the player's own two files. Not the MachineGuid of the registry: that number
// stands for the whole PC, and we need no such thing.
std::string thisPc() {
    std::wstring home = vhfolders::setting(L"USERPROFILE");
    if (home.empty()) return {};
    // No right is asked for but to look: a folder that is in use answers as well.
    const HANDLE folder = CreateFileW(home.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (folder == INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION f{};
    const bool known = GetFileInformationByHandle(folder, &f) && (f.nFileIndexHigh || f.nFileIndexLow);
    CloseHandle(folder);
    if (!known) return {};
    char number[40];
    snprintf(number, sizeof number, "%08lx-%08lx%08lx", f.dwVolumeSerialNumber, f.nFileIndexHigh, f.nFileIndexLow);
    CharLowerBuffW(home.data(), static_cast<DWORD>(home.size()));
    return std::string(number) + "|" + utf8(home);
}
// Reads the answer, once. Only when the licence is accepted: before that no file of ours is touched.
Reports& reports() {
    std::call_once(g_once, [] {
        if (!address(kAddress).good || vhlicence::nobodyThere() || dataFolder().empty()) return;
        Setup s;
        s.channel = *vhcompat::kReleaseStage ? Channel::preview : Channel::finished;
        std::error_code ec;
        s.mod = dataFolder(), s.temp = std::filesystem::temp_directory_path(ec), s.logs = logsFolder(), s.copies = dataFolder() / L"sent-reports",
        s.shown = dataFolder() / L"reports-preview";
        s.pc = thisPc(), s.running = sessionOf(vhfolders::runLog("VINCOHook").filename().u8string());
        s.version = versionId(vhcompat::kVersion, vhcompat::kReleaseStage), s.released = s.version == kReleasedFor ? kReleasedAt : "";
        s.label = [](uint32_t number) { return vhfault::g_fixedRows.label(number); };
        s.now = stampNow, s.seconds = [] { return static_cast<long long>(std::time(nullptr)); };
        s.ticks = [] { return static_cast<unsigned long long>(GetTickCount64()); };
        s.goOn = [] { return vhlaunch::g_ticks.load() == 0; };  // the game still loads: once you play, no further report is begun
        s.log = [](const std::string& t) { logLine(t.c_str()); };
        g_reports.begin(std::move(s));
    });
    return g_reports;
}
bool offeredHere() { return reports().offered(); }

// A thread of ours holds the menu's module until it is out of it, as in platform_pages.inc (askThread).
DWORD WINAPI worker(LPVOID what) {
    const bool keep = what == &g_toKeep, show = what == &g_shown;
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&worker), &self);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    try {
        if (show) g_shown = g_reports.show();  // reads and writes on this PC, asks no server
        else if (keep) g_reports.keep(g_toKeep);
        else g_reports.send();
    } catch (const std::exception& e) {
        if (show) g_shown = -1;
        logLine((std::string("test reports: stopped: ") + e.what()).c_str());
    }
    if (keep) g_keeping = false;
    --g_threads;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
bool start(LPVOID what) {
    if (g_goes) return false;
    ++g_threads;
    if (const HANDLE t = CreateThread(nullptr, 0, worker, what, 0, nullptr)) return CloseHandle(t), true;
    return --g_threads, false;
}
bool showWhatGoes() { return start(&g_shown); }
// From the menu's script (faults.inc). False: not now, the list before this one is still being written.
bool keepFaults(const std::vector<vhfault::Fault>& all) {
    if (g_keeping.exchange(true)) return false;
    g_toKeep = all;
    return start(&g_toKeep) || (g_keeping = false);
}
// From the launch screen's thread, when the licence is accepted and the game loads.
void atStart() {
    if (reports().on() && firstTime(L"VINCO_REPORTS_SENT")) start(nullptr);
}
bool asksNow() { return reports().asks() && firstTime(L"VINCO_REPORTS_ASKED"); }

// From vincoStop. True: no thread of ours is left here.
bool stop() {
    g_goes = true;
    g_reports.end();
    for (int i = 0; i < 100 && g_threads; ++i) Sleep(10);
    return !g_threads;
}
}  // namespace vhreports
