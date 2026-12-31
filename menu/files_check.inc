// The check of our own files in the menu: when the launch screen asks, the thread that reads, the answers that are kept, and the row
// "Check the files again" (SETTINGS > System). Pulled in by launch_screen.inc. The rules and the comparing are in files_check_view.h and
// files_check.h, the page in launch_files_check.h.
//   VINCO_Launch.ini   files=<version> <mark> <answer>   when it asks again (due in files_check_view.h)
//                      files_said=<version> <0 all well, signed | 1 all well, not signed | 2 findings | 3 serious | 4 not finished> <findings>
// Asked for only when a list of a release lies beside the menu (VINCO-CHECK.txt, make_release.py). A build of one's own and the test version
// have none and are never asked about: nobody signed their files, so there is nothing that could be said about them. Nor in runs that nobody
// watches. The result stays on this PC: in the log and in the Diagnostic centre; the test reports do not know it.
// Untested in the game when written (2026-12-31).
namespace vhfiles {
namespace fc = vhfilecheck;
struct Job {
    fc::Lists lists;
    fc::Setup setup;
    fc::Progress go;
    fc::Result result;                  // of the thread until OVER is true
    std::atomic<bool> over{false};
    ULONGLONG from = GetTickCount64();
};
std::atomic<int> g_threads{0};
std::atomic<bool> g_goes{false};        // the menu goes
std::shared_ptr<Job> g_start, g_again;  // the launch screen's, its thread alone; the one of the row, the script alone
fc::Lists g_lists;                      // the launch screen's thread alone
std::mutex g_lock;
fc::Result g_last;                      // the last one that came to its end in this session, under g_lock
bool g_there = false;

void logIt(const std::string& text) { logLine(("file check: " + text).c_str()); }
std::wstring modsFolder() { return dataFolder().parent_path().wstring(); }
bool offered() {
#if VINCO_RELEASE_TEST
    return false;
#else
    return !dataFolder().empty();
#endif
}

DWORD WINAPI worker(LPVOID handed) {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&worker), &self);
    {
        const std::unique_ptr<std::shared_ptr<Job>> held(static_cast<std::shared_ptr<Job>*>(handed));
        Job& job = **held;
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        try {
            job.result = fc::Check(job.setup, job.go).run(job.lists);
        } catch (...) {
            job.result = {};
        }
        job.over = true;
    }
    --g_threads;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
// Nothing but reading. Null: Windows gave no thread, or the menu goes.
std::shared_ptr<Job> begin(fc::Lists lists, uint64_t limit, DWORD breath) {
    if (g_goes) return nullptr;
    auto job = std::make_shared<Job>();
    job->lists = std::move(lists);
    job->setup.folder = modsFolder(), job->setup.key = vhmods::kModsKey, job->setup.limit = limit, job->setup.breath = [breath] { Sleep(breath); };
    auto handed = std::make_unique<std::shared_ptr<Job>>(job);
    ++g_threads;
    if (const HANDLE t = CreateThread(nullptr, 0, worker, handed.get(), 0, nullptr)) return CloseHandle(t), handed.release(), job;
    return --g_threads, nullptr;
}
int said(const fc::Result& r) { return fc::serious(r) ? 3 : r.end != fc::WHOLE ? 4 : fc::all(r) ? 2 : r.proof == fc::SIGNED ? 0 : 1; }
void keep(const fc::Result& r) {  // into the log, the Diagnostic centre and the note of what came of it
    for (const std::string& l : fc::logLines(r)) logIt(l);
    vhlaunch::changeIni({{"files_said", std::string(vhcompat::kVersion) + " " + std::to_string(said(r)) + " " + std::to_string(fc::all(r))}});
    const std::lock_guard<std::mutex> lock(g_lock);
    g_last = r, g_there = true;
}
void mark(const char* what) { vhlaunch::changeIni({{"files", fc::answerLine(vhcompat::kVersion, g_lists.mark, what)}}); }

// ---- on the launch screen's thread
void away(vhlaunchui::State& s, const char* why) {  // whatever goes wrong here leads to the page behind this one
    logIt(why);
    if (g_start) g_start->go.stop = true, g_start.reset();
    s.files.asks = false;
    if (s.page == vhlaunchui::FILES) vhlaunchui::turnTo(s, vhlaunchui::nextQuestion(s));
}
void atStart(vhlaunchui::State& s, const std::map<std::string, std::string>& ini) {
    s.files = {};
    if (!offered() || vhlicence::nobodyThere()) return;
    try {
        g_lists = fc::look(modsFolder());
        if (!g_lists.there) return;
        const auto kept = ini.find("files");
        s.files.asks = fc::due(kept == ini.end() ? std::string() : kept->second, vhcompat::kVersion, g_lists.mark, g_lists.version);
        if (!g_lists.version.empty() && g_lists.version != vhcompat::kVersion) logIt("the list is of version " + g_lists.version + ", this menu is " + vhcompat::kVersion + ": nothing is asked");
    } catch (...) {
        away(s, "the lists could not be looked at");
    }
}
void done(vhlaunchui::State& s, const fc::Result& r) {
    s.files.result = r, s.files.phase = fc::View::DONE, s.files.doneAt = s.t, s.sel = -1;
    keep(r), mark("yes");
}
void round(vhlaunchui::State& s) {  // before each picture
    if (s.files.phase != fc::View::RUN || !g_start) return;
    try {
        Job& job = *g_start;
        s.files.part = job.go.part(), s.files.at = job.go.at, s.files.of = job.go.of, s.files.file = job.go.file();
        if (job.over) return done(s, job.result), g_start.reset();
        // The thread looks at the time itself. When it hangs in one single reading, a drive that went to sleep or a network that is gone, the
        // page does not wait with it: the thread ends by itself later and nobody asks for its result.
        if (GetTickCount64() - job.from < job.setup.limit + 5000) return;
        job.go.stop = true;
        fc::Result r;
        r.end = fc::TOO_LONG, r.proof = fc::UNSIGNED, r.at = job.go.at, r.of = job.go.of;
        logIt("a file could not be read to its end");
        g_start.reset(), done(s, r);
    } catch (...) {
        away(s, "stopped by a fault");
    }
}
void act(vhlaunchui::State& s, vhlaunchui::Action what) {
    using namespace vhlaunchui;
    try {
        switch (what) {
            case FILES_YES:
                mark("started");
                logIt("the player agreed: reading begins");
                g_start = begin(g_lists, 180'000, 1);
                if (!g_start) away(s, "Windows gave no thread");
                break;
            case FILES_NO: mark("no"), logIt("not wanted for this version"); break;
            case FILES_SKIP:
                mark("skipped");
                if (g_start) logIt("skipped after " + std::to_string(g_start->go.at) + " of " + std::to_string(g_start->go.of) + " files"), g_start->go.stop = true, g_start.reset();
                break;
            case FILES_FOLDER: vhfolders::showFolder(dataFolder().parent_path()); break;
            default: break;
        }
    } catch (...) {
        away(s, "stopped by a fault");
    }
}
void leave() {  // the launch screen goes, for whatever reason
    if (g_start) logIt("the launch screen went before the check was over"), g_start->go.stop = true, g_start.reset();
}

// ---- in the menu, on the script: the row "Check the files again", and what the Diagnostic centre shows
void again() {
    if (g_again) return notify("The files are being compared: " + std::to_string(g_again->go.at) + " of " + std::to_string(g_again->go.of));
    fc::Lists lists = offered() ? fc::look(modsFolder()) : fc::Lists();
    if (!lists.there) return notify("There is no list to compare with: only a release of VINCO brings one");
    if (!lists.version.empty() && lists.version != vhcompat::kVersion) return notify("The list of the files is of version " + lists.version + ", this menu is not: copy the whole download again");
    g_again = begin(std::move(lists), 300'000, 10);  // the game runs meanwhile: slower than at the start
    notify(g_again ? "The files are being compared. Nothing is sent, nothing is changed" : "The check could not be started");
}
bool tick() {  // true: a result came
    if (!g_again || !g_again->over) return false;
    const fc::Result r = g_again->result;
    g_again.reset(), keep(r);
    switch (said(r)) {
        case 0: notify("All files are complete and unchanged. The list is signed by us"); break;
        case 1: notify("Complete and unchanged against the list that came with it. It is not signed"); break;
        case 2: notify("Files that are not as they came: " + std::to_string(fc::all(r)) + ". SETTINGS > About > Diagnostic centre names them"); break;
        case 3: notify("A program file or the list is not the one we made: look at SETTINGS > About > Diagnostic centre"); break;
        default: notify("The check of the files did not come to its end"); break;
    }
    return true;
}
struct Told { bool fine = true; std::string state; std::vector<std::string> rows; };
Told told() {
    Told t;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (g_there) {
            const std::vector<std::string> lines = fc::logLines(g_last);
            t.fine = said(g_last) <= 1, t.state = lines.front();
            t.rows.assign(lines.begin() + 1, lines.end());
            return t;
        }
    }
    const auto ini = vhlaunch::readIni();
    const auto kept = ini.find("files_said");
    const fc::Answered was = kept == ini.end() ? fc::Answered() : fc::answered(kept->second);
    if (was.version != vhcompat::kVersion) return t.state = "not compared with the list of this version yet. SETTINGS > System > Check the files again does it", t;
    t.fine = was.mark == "0" || was.mark == "1";
    t.state = was.mark == "0" ? "complete and unchanged at the last check, against a list signed by us" : was.mark == "1" ? "complete and unchanged at the last check, against a list that is not signed"
              : was.mark == "4" ? "the last check did not come to its end" : "the last check found " + was.answer + ". SETTINGS > System > Check the files again names them";
    return t;
}
// From vincoStop. True: no thread of ours is left here.
bool stop() {
    g_goes = true;
    if (g_again) g_again->go.stop = true, g_again.reset();
    for (int i = 0; i < 100 && g_threads; ++i) Sleep(10);
    return !g_threads;
}
}  // namespace vhfiles
