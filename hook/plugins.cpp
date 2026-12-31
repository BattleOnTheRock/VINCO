// The plugins: finding their files, starting copies of them, and exchanging all of them while the game runs.
//
// A plugin is a DLL that gives vincoStart and vincoStop. It runs from a copy, so that a new build can be put over its file at any time; a reload
// (Insert) starts that one. startPlugins() runs on the start thread before the first tick, everything else on the thread of a tick, when no script
// has its turn.
//
// A plugin that had to wait behind a slow one, or that is slow itself at a reload, starts while the others run already, the menu among them. The game does
// not wait for it then, and when it does not want to run after all, the others keep what they have switched.
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "crash.h"
#include "guard_start.h"
#include "inner.h"
#include "log.h"

namespace vinco {
namespace {

// Old name on purpose: plugins for that hook come as .asi files, too, and people will put them here.
constexpr char kOtherHook[] = "ViceHook.dll";
constexpr wchar_t kMenu[] = L"VINCO.asi";
// ms for the loading of a plugin, and again for its vincoStart: so long the next one waits for its turn. After that it takes long. At the start of the
// game the caller waits for so long, which costs nothing yet. While the game runs, nobody stands still for it.
constexpr DWORD kPatience = 3000;

struct Wish {  // something that a plugin has switched in its vincoStart
    int which;  // Switch
    std::function<void()> act;
    uint64_t number = 0;  // when: the later one has the higher number
};

struct Plugin {
    std::wstring name;
    HMODULE module = nullptr;
    VincoStopFn stop = nullptr;
    std::wstring file, folder;  // what was loaded; folder: of its copy, empty when it is no copy
    std::vector<Wish> wishes;   // what it has switched in its vincoStart, until that counts
};

enum class Turn {
    kMenu,   // on the thread of the caller, however long it takes
    kStart,  // at the start of the game: no script has had its turn yet. The caller waits as long as kPatience says
    kReload,  // no script has had its turn since either, but the game stands still: the caller waits until g_goOn, for all of them together
    kTick    // the others run: the caller does not wait at all
};

struct Start {  // the copying and loading of a plugin, then the call of its vincoStart
    std::wstring name, from;    // its file
    std::wstring file, folder;  // as in Plugin
    bool isMenu = false;
    HMODULE module = nullptr;
    DWORD error = 0;
    VincoStartFn function = nullptr;
    int answer = 0;
    std::vector<Wish> wishes;  // as in Plugin
    Fault fault;
    uint64_t began = 0, ended = 0;
};
struct Late {  // a plugin whose loading or vincoStart has not come back: it needs a moment, waits for the game, or shows a window of its own
    Plugin plugin;
    std::unique_ptr<Start> call;
    HANDLE thread = nullptr;  // is in it
    uint64_t soon = 0;    // until then nobody has to know, and the next one waits for its turn. 0: that time is over
    bool logged = false;  // that it takes long
    bool told = false;    // the same to the player
    bool isLoading() const { return !call->function; }
    bool maySoonBeBack() const { return GetTickCount64() < soon; }
};
struct Found {
    std::wstring file, name;
    bool wrongPlace = false;
};

SRWLOCK g_lock = SRWLOCK_INIT;  // of everything here. A reload that is asked for while the plugins still start waits for a later tick
std::vector<Plugin> g_plugins;  // running, in the order they were started
// These change only before the first tick or on the thread of a tick, so mayRun() reads them without the lock.
std::vector<Late> g_late;
std::vector<Found> g_waiting;  // for their turn behind one that Windows did not finish loading in time
std::vector<HMODULE> g_left;  // stopped, but a thread of theirs still holds them in memory
std::atomic<int> g_copies{0};
std::atomic<bool> g_asked{false};
bool g_toldWait = false;  // that the reload waits
uint64_t g_goOn = 0;      // at a reload: from then on the game goes on, with those that are ready

class Hold {  // given back also when a fault of our own ends the reload
public:
    enum class How { kWait, kTry };
    explicit Hold(How how = How::kWait) : mine_(how == How::kWait ? (AcquireSRWLockExclusive(&g_lock), true) : TryAcquireSRWLockExclusive(&g_lock) != 0) {}
    ~Hold() {
        if (mine_) ReleaseSRWLockExclusive(&g_lock);
    }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
    explicit operator bool() const { return mine_; }

private:
    const bool mine_;
};

// ---- what a plugin switches in its vincoStart -------------------------------------------------------------------------------
// It counts when the plugin runs, that is when its vincoStart has said 1. Until then it is only noted: the others may run already, and what one of them
// has switched before could not be put back afterwards. The menu, for example, gives its text filter once and never again.
using phases::kPhases;
enum Switch : int { kFilter, kPointer, kSharp, kPlace, kDoing, kClock, kPhaseHidden, kPhaseShown = kPhaseHidden + kPhases, kSwitches = kPhaseShown + kPhases };
std::atomic<bool> g_switched[kSwitches];  // by plugins that run, since all of them were started
thread_local std::vector<Wish>* t_wishes = nullptr;  // of the plugin whose vincoStart this thread is in, or the vincoStop of one that does not run
std::atomic<uint64_t> g_number{0};

// kPointer to kDoing may be switched by any thread, so also by one that a plugin has started in its vincoStart. What such a thread switches while the
// others are still being started acts at once, and it is newer than what the vincoStart has noted. So it is kept here until all are started:
// grantAll() then goes by what was said last.
struct Direct {
    Wish wish;
    const void* from;  // the code that called: whose it is
};
SRWLOCK g_directLock = SRWLOCK_INIT;  // of these two, and held while one of the four is switched: nothing gets between a look at them and the switching
std::vector<Direct> g_direct;         // the last one from each place in the code
bool g_starting = false;
class HoldDirect {
public:
    HoldDirect() { AcquireSRWLockExclusive(&g_directLock); }
    ~HoldDirect() { ReleaseSRWLockExclusive(&g_directLock); }
    HoldDirect(const HoldDirect&) = delete;
    HoldDirect& operator=(const HoldDirect&) = delete;
};

template <class F>
int change(int which, F how) {
    if (t_wishes) return t_wishes->push_back({which, std::move(how), ++g_number}), 1;
    g_switched[which].store(true, std::memory_order_relaxed);
    return how();
}
template <class F>
void changeFromAnyThread(int which, const void* from, F how) {
    if (t_wishes) return t_wishes->push_back({which, std::move(how), ++g_number});
    const HoldDirect hold;
    g_switched[which].store(true, std::memory_order_relaxed);
    how();
    if (!g_starting) return;
    const auto same = std::find_if(g_direct.begin(), g_direct.end(), [&](const Direct& d) { return d.wish.which == which && d.from == from; });
    Direct now{{which, std::move(how), ++g_number}, from};
    if (same == g_direct.end()) g_direct.push_back(std::move(now));
    else *same = std::move(now);
}

// The table as plugins get it: the changes above are noted or done in everything that stays until somebody switches it back. The rest of what a
// plugin can take ends by itself, or has an answer that cannot wait.
const VincoHook* tableForPlugins() {
    static const VincoHook table = [] {
        VincoHook h = *hookTable();
        h.textFilter = [](VincoTextFn filter) { change(kFilter, [=] { return overlay::textFilter(filter), 1; }); };
        h.mouseMode = [](int on) { changeFromAnyThread(kPointer, _ReturnAddress(), [=] { overlay::mouseMode(on); }); };
        h.sharp = [](int on) { changeFromAnyThread(kSharp, _ReturnAddress(), [=] { overlay::sharp(on); }); };
        h.notifyPlace = [](int place) { changeFromAnyThread(kPlace, _ReturnAddress(), [=] { overlay::notifyPlace(place); }); };
        h.setDoing = [](const char* utf8) { changeFromAnyThread(kDoing, _ReturnAddress(), [text = std::string(utf8 ? utf8 : "")] { setDoing(text.c_str()); }); };
        // A plugin learns in its vincoStart already when these two are not possible: what is noted there has no answer that could reach it.
        h.freezeClock = [](int on) { return t_wishes && !clock::possible() ? 0 : change(kClock, [=] { return clock::freeze(on); }); };
        h.hidePhase = [](int phase, int on) {
            if (phase < 0 || phase >= kPhases || (t_wishes && on && !phases::possible())) return 0;
            return change(kPhaseHidden + phase, [=] { return phases::hide(phase, on); });
        };
        h.showPhase = [](int phase, int on, const uint8_t* onlyWhile) {
            if (phase >= 0 && phase < kPhases) change(kPhaseShown + phase, [=] { return phases::show(phase, on, onlyWhile), 1; });
        };
        return h;
    }();
    return &table;
}

// ---- copies ---------------------------------------------------------------------------------------------------------------------
std::wstring tempCopies() {  // where they were until 2026-12-30. TMP and TEMP are asked
    wchar_t temp[MAX_PATH + 2];
    const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(temp)), temp);
    return length && length < std::size(temp) ? std::wstring(temp, length) + L"VINCO" : std::wstring();
}
std::wstring copiesFolder() {  // the user's own folder for the data of programs; without one the folder for temporary files
    wchar_t local[MAX_PATH + 2];
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", local, static_cast<DWORD>(std::size(local)));
    return length && length < std::size(local) ? std::wstring(local, length) + L"\\VINCO" : tempCopies();
}

struct File {
    std::wstring name;
    bool folder;
};
std::vector<File> namesLike(const std::wstring& pattern) {
    std::vector<File> found;
    WIN32_FIND_DATAW entry;
    const HANDLE search = FindFirstFileW(pattern.c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) return found;
    do found.push_back({entry.cFileName, (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    while (FindNextFileW(search, &entry));
    FindClose(search);
    return found;
}

bool isRunning(DWORD process) {
    if (process == GetCurrentProcessId()) return false;  // our own have ended when this is asked; the copy of one that has not is in use and stays
    const HANDLE handle = OpenProcess(SYNCHRONIZE, FALSE, process);
    if (!handle) return GetLastError() == ERROR_ACCESS_DENIED;
    const bool runs = WaitForSingleObject(handle, 0) == WAIT_TIMEOUT;
    CloseHandle(handle);
    return runs;
}

void removeFolder(const std::wstring& folder, Turn turn = Turn::kStart) {  // of one copy. What is still in use stays, a later start removes it
    for (int tries = turn == Turn::kTick ? 1 : 20; tries; --tries) {
        for (const File& f : namesLike(folder + L"\\*"))
            if (!f.folder && !DeleteFileW((folder + L"\\" + f.name).c_str()) && GetLastError() == ERROR_ACCESS_DENIED) return;  // it still runs
        if (RemoveDirectoryW(folder.c_str()) || GetLastError() != ERROR_DIR_NOT_EMPTY) return;
        if (tries > 1) Sleep(10);  // a virus scanner looks at the file that was just closed
    }
}

void sweepCopiesIn(const std::wstring& all) {  // of runs that are over: <process id>-<number>
    if (all.empty()) return;
    for (const File& f : namesLike(all + L"\\*-*")) {
        const size_t dash = f.name.find(L'-');
        const bool numbers = f.folder && dash > 0 && dash <= 10 && dash + 1 < f.name.size() &&
                             std::all_of(f.name.begin(), f.name.end(), [](wchar_t c) { return c == L'-' || (c >= L'0' && c <= L'9'); });
        if (!numbers) continue;
        const unsigned long long process = std::wcstoull(f.name.c_str(), nullptr, 10);
        if (process <= MAXDWORD && !isRunning(static_cast<DWORD>(process))) removeFolder(all + L"\\" + f.name);
    }
}
void sweepCopies() {
    const std::wstring now = copiesFolder(), before = tempCopies();
    sweepCopiesIn(now);
    if (before != now) sweepCopiesIn(before);
}

bool copyOf(const std::wstring& file, const std::wstring& name, std::wstring& folder, DWORD& error) {
    const std::wstring all = copiesFolder();
    if (all.empty()) return error = ERROR_PATH_NOT_FOUND, false;
    CreateDirectoryW(all.c_str(), nullptr);
    for (int tries = 0; tries < 1000; ++tries) {
        folder = all + L"\\" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++g_copies);
        if (CreateDirectoryW(folder.c_str(), nullptr)) break;
        error = GetLastError();
        if (error != ERROR_ALREADY_EXISTS) return false;
        folder.clear();
    }
    const std::wstring copy = folder + L"\\" + name;
    if (!folder.empty() && CopyFileW(file.c_str(), copy.c_str(), TRUE)) {
        SetFileAttributesW(copy.c_str(), FILE_ATTRIBUTE_NORMAL);  // else a file that may only be read could not be removed
        return true;
    }
    error = GetLastError();
    if (!folder.empty()) RemoveDirectoryW(folder.c_str());
    return false;
}

void makeCopy(Start& call) {
    DWORD error = 0;
    if (copyOf(call.from, call.name, call.folder, error)) {
        call.file = call.folder + L"\\" + call.name;
        return;
    }
    call.file = call.from, call.folder.clear();
    say("plugin: no copy of %s (Windows error %lu), so the file itself runs and cannot be exchanged during the game", utf8Of(call.name).c_str(), error);
}

// ---- calling a plugin: a fault or an exception in it must not reach the game ----------------------------------------------
HMODULE load(const wchar_t* file, DWORD& error, Fault& fault) {
    __try {
        const HMODULE module = LoadLibraryExW(file, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        error = module ? 0 : GetLastError();
        return module;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    return nullptr;
}
DWORD WINAPI loadThread(void* parameter) {
    Start& call = *static_cast<Start*>(parameter);
    call.began = GetTickCount64();
    makeCopy(call);  // here, too: a virus scanner may want to see the new file first
    DWORD before = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &before);  // no window of Windows about a DLL that is missing
    call.module = load(call.file.c_str(), call.error, call.fault);
    SetThreadErrorMode(before, nullptr);
    call.ended = GetTickCount64();
    return 0;
}
int start(VincoStartFn function, Fault& fault) {
    __try {
        return function(tableForPlugins());
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    return 0;
}
DWORD WINAPI startThread(void* parameter) {
    Start& call = *static_cast<Start*>(parameter);
    call.began = GetTickCount64();
    if (!call.isMenu) t_wishes = &call.wishes;  // the menu is the first of all
    call.answer = start(call.function, call.fault);
    t_wishes = nullptr;
    call.ended = GetTickCount64();
    return 0;
}
void stop(VincoStopFn function, Fault& fault) {
    __try {
        function();
        return;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
}
void unload(HMODULE module, Fault& fault) {
    __try {
        FreeLibrary(module);
        return;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
}
void takeBack(void (*reset)()) {
    __try {
        reset();
        return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    say("plugins: a fault while taking back what they left behind");
}
std::string textOf(const Fault& fault) {
    char text[512];
    PlainText line(text, sizeof text);
    tellFault(fault, line);
    return text;
}

// ---- which files ------------------------------------------------------------------------------------------------------------------
bool sameName(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }

std::vector<std::wstring> pluginFiles(const std::wstring& folder) {
    std::vector<std::wstring> names;
    for (const File& f : namesLike(folder + L"\\*.asi"))  // finds longer endings, too, through their short names
        if (!f.folder && f.name.size() > 4 && sameName(f.name.substr(f.name.size() - 4), L".asi")) names.push_back(f.name);
    std::sort(names.begin(), names.end(),
              [](const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
    return names;
}

// ---- the end of one -------------------------------------------------------------------------------------------------------------------
void forget(HMODULE module) {
    endScriptsOf(module);
    dropKeysOf(module);
}

void end(const Plugin& p) {
    forget(p.module);
    Fault fault;
    stop(p.stop, fault);
    if (fault.code) say("plugin: %s: a fault in its vincoStop: %s", utf8Of(p.name).c_str(), textOf(fault).c_str());
}

void letGo(const Plugin& p, Turn turn = Turn::kStart) {  // its code goes
    forget(p.module);  // once more: a thread of it may have added a script or a key handler until vincoStop had waited for its end
    Fault fault;
    unload(p.module, fault);
    if (fault.code) say("plugin: %s: a fault while it was unloaded: %s", utf8Of(p.name).c_str(), textOf(fault).c_str());
    if (GetModuleHandleW(p.file.c_str())) {
        g_left.push_back(p.module);
        say("plugin: %s", (p.folder.empty() ? utf8Of(p.name) + " is still used by somebody, so it stays in memory and cannot be exchanged"
                                             : "a thread of " + utf8Of(p.name) + " is still in the old copy, so that one stays in memory. Harmless: the next "
                                               "copy has another path").c_str());
    }
    if (!p.folder.empty()) removeFolder(p.folder, turn);
}

// What a plugin that does not run may have taken all the same, for example in a thread of its own. Only before the scripts have had their first turn:
// the menu loses nothing by it then, for what is for scripts only it has not used yet, and its launch screen says in every picture anew that it wants
// the pointer and the keys. So the pictures stay: they are its own. Later on this would take away what the others have switched.
void takeBackStart() {
    takeBack(clock::resetAfterPlugin);
    takeBack(tasks::resetAfterPlugin);
    takeBack(phases::resetAfterPlugin);
    takeBack(mirror::resetAfterPlugin);
    takeBack(watch::resetAfterPlugin);
    takeBack(input::resetAfterPlugin);
    overlay::textFilter(nullptr);
    overlay::mouseMode(0);
    overlay::notifyPlace(0);
    setDoing(nullptr);
}

// ---- start --------------------------------------------------------------------------------------------------------------------------
enum class Result { kRuns, kRefused, kBroken, kLate };


bool liesIn(HMODULE module, const void* code) {  // without Windows, which may be busy with the loading of a plugin
    const auto* const base = reinterpret_cast<const uint8_t*>(module);
    const auto* const head = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* const at = static_cast<const uint8_t*>(code);
    return at >= base && at < base + head->OptionalHeader.SizeOfImage;
}
void forgetDirect(HMODULE module) {  // under the lock
    g_direct.erase(std::remove_if(g_direct.begin(), g_direct.end(), [&](const Direct& d) { return liesIn(module, d.from); }), g_direct.end());
}
// What a script switches wins over what a plugin has switched in its vincoStart, because it comes later. It wins as well when that plugin had to wait and
// comes later itself. So does what a thread of that plugin has switched meanwhile.
void grantLate(Plugin& p) {
    const HoldDirect hold;
    for (const Wish& wish : std::exchange(p.wishes, {})) {
        const bool older = std::any_of(g_direct.begin(), g_direct.end(), [&](const Direct& d) { return d.wish.which == wish.which && d.wish.number > wish.number && liesIn(p.module, d.from); });
        if (!older && !g_switched[wish.which]) wish.act();
    }
    forgetDirect(p.module);
}
// All are started: what they have switched is done, in the order in which they said it. What a thread has switched meanwhile is among it, for a plugin
// that did not run may have cost it that (takeBackStart). Where such a call came from is not known when it was the last thing a function did: then it
// is not done again, but older wishes stay away all the same.
void grantAll() {
    const HoldDirect hold;
    std::vector<Wish> all;
    for (Plugin& p : g_plugins)
        for (Wish& wish : std::exchange(p.wishes, {})) all.push_back(std::move(wish));
    std::vector<Wish> unknown;
    for (Direct& d : std::exchange(g_direct, {})) {
        if (std::any_of(g_late.begin(), g_late.end(), [&](const Late& l) { return !l.isLoading() && liesIn(l.plugin.module, d.from); })) {
            g_direct.push_back(std::move(d));  // for grantLate()
            continue;
        }
        const bool known = std::any_of(g_plugins.begin(), g_plugins.end(), [&](const Plugin& p) { return liesIn(p.module, d.from); });
        (known ? all : unknown).push_back(std::move(d.wish));
    }
    std::sort(all.begin(), all.end(), [](const Wish& a, const Wish& b) { return a.number < b.number; });
    for (const Wish& wish : all)
        if (std::none_of(unknown.begin(), unknown.end(), [&](const Wish& u) { return u.which == wish.which && u.number > wish.number; })) wish.act();
    for (auto& switched : g_switched) switched = false;
    g_starting = false;
}

Result settle(Plugin p, Start& call, Turn turn) {  // vincoStart has come back
    const std::string shown = utf8Of(p.name);
    if (call.answer && !call.fault.code) {
        say("plugin: %s runs%s%s", shown.c_str(), p.folder.empty() ? "" : ", copy ", utf8Of(p.folder.substr(p.folder.find_last_of(L'\\') + 1)).c_str());
        p.wishes = std::move(call.wishes);
        if (turn == Turn::kTick) grantLate(p);  // else when all are started: one that does not run may still come
        g_plugins.push_back(std::move(p));
        return Result::kRuns;
    }
    if (call.fault.code) say("plugin: %s was not started, a fault in its vincoStart: %s", shown.c_str(), textOf(call.fault).c_str());
    else say("plugin: %s does not want to run (its vincoStart said 0)", shown.c_str());
    std::vector<Wish> dropped;  // a tidy one gives back in its vincoStop what it has switched, but that was never done: it would be somebody else's now
    t_wishes = &dropped;
    end(p);  // it may have started threads before it gave up
    {
        const HoldDirect hold;
        forgetDirect(p.module);
    }
    t_wishes = nullptr;
    if (turn == Turn::kTick) {
        // What a thread of it may have done meanwhile cannot be told from what the others did. So its code stays: whatever leads there does no harm.
        forget(p.module);
        g_left.push_back(p.module);
    } else {
        takeBackStart();
        letGo(p);
    }
    return call.fault.code ? Result::kBroken : Result::kRefused;
}

double secondsOf(const Start& call) { return static_cast<double>(call.ended - call.began) / 1000.0; }

// The menu starts on the thread of the caller. Any other plugin gets threads of its own, one that loads it and one for its vincoStart: it should be
// back soon, and when it is not, that must neither keep the menu away nor stop the game. Null: this thread does it.
HANDLE threadFor(LPTHREAD_START_ROUTINE what, Start& call, Turn turn) {
    const HANDLE thread = turn == Turn::kMenu ? nullptr : CreateThread(nullptr, 0, what, &call, 0, nullptr);
    if (!thread) what(&call);
    return thread;
}
DWORD patienceOf(Turn turn) {
    if (turn != Turn::kReload) return turn == Turn::kTick ? 0 : kPatience;
    const uint64_t now = GetTickCount64();
    return now < g_goOn ? static_cast<DWORD>(g_goOn - now) : 0;
}
bool isBack(HANDLE thread, Turn turn) {  // or none was needed
    if (!thread) return true;
    if (WaitForSingleObject(thread, patienceOf(turn)) == WAIT_TIMEOUT) return false;
    CloseHandle(thread);
    return true;
}

void logLate(Late& l) {
    l.logged = true;
    const std::string shown = utf8Of(l.plugin.name);
    if (l.isLoading()) say("plugin: Windows has not finished loading %s after %lu s: its DllMain does not come back. Nothing else can be loaded meanwhile", shown.c_str(), kPatience / 1000);
    else say("plugin: %s has not come back from its vincoStart after %lu s. The others go on without it, its scripts and keys wait", shown.c_str(), kPatience / 1000);
}
Result goOnWithout(Late l, Turn turn) {
    if (turn != Turn::kStart) l.soon = GetTickCount64() + kPatience;  // it may only be slow, and keeps what it has taken
    else {
        logLate(l);
        if (!l.isLoading()) takeBackStart();
    }
    g_late.push_back(std::move(l));
    return Result::kLate;
}

// It has been loaded. told: the player knows that it takes long.
Result goOn(std::unique_ptr<Start> call, Turn turn, bool told = false) {
    const std::string shown = utf8Of(call->name);
    Plugin p;
    p.name = call->name, p.file = call->file, p.folder = call->folder, p.module = call->module;
    const auto startFunction = p.module ? reinterpret_cast<VincoStartFn>(GetProcAddress(p.module, "vincoStart")) : nullptr;
    p.stop = p.module ? reinterpret_cast<VincoStopFn>(GetProcAddress(p.module, "vincoStop")) : nullptr;
    if (!startFunction || !p.stop) {
        if (call->fault.code) say("plugin: %s could not be loaded: %s", shown.c_str(), textOf(call->fault).c_str());
        else if (!p.module) say("plugin: %s could not be loaded (Windows error %lu%s)", shown.c_str(), call->error, call->error == ERROR_MOD_NOT_FOUND ? ", a DLL it needs is missing" : "");
        else say("plugin: %s does not give vincoStart and vincoStop: unloaded again", shown.c_str());
        if (p.module) letGo(p, turn);
        else if (!p.folder.empty()) removeFolder(p.folder, turn);
        return Result::kBroken;
    }

    // An older one may have lain at this address, with a thread that added something at the very last.
    forget(p.module);
    g_left.erase(std::remove(g_left.begin(), g_left.end(), p.module), g_left.end());

    call->function = startFunction;
    const HANDLE thread = threadFor(startThread, *call, turn);
    if (isBack(thread, turn)) return settle(std::move(p), *call, turn);
    return goOnWithout({std::move(p), std::move(call), thread, 0, false, told}, turn);
}

Result startOne(const std::wstring& file, const std::wstring& name, Turn turn) {
    say("plugin: %s is being started", utf8Of(name).c_str());  // the last line about one that hangs while it is loaded, or about the menu
    auto call = std::make_unique<Start>();
    call->name = name, call->from = file, call->isMenu = turn == Turn::kMenu;
    if (turn == Turn::kStart) overlay::waitUntilItPaints(kPatience);  // in a tick that is long over
    const HANDLE thread = threadFor(loadThread, *call, turn);
    if (isBack(thread, turn)) return goOn(std::move(call), turn);
    Plugin p;
    p.name = name;
    return goOnWithout({std::move(p), std::move(call), thread}, turn);
}
Result startOne(const Found& f, Turn turn) {
    if (f.wrongPlace) say("plugin: %s lies beside VINCOHook.dll. VINCO\\plugins is the better place for it", utf8Of(f.name).c_str());
    return startOne(f.file, f.name, turn);
}

const Late* theLoading() {  // the one that Windows is still busy with. It loads one DLL at a time, so whoever loads or frees another one now waits for it
    const auto at = std::find_if(g_late.begin(), g_late.end(), [](const Late& l) { return l.isLoading(); });
    return at == g_late.end() ? nullptr : &*at;
}

void startThese(const std::vector<Found>& all, Turn turn) {  // at least the first one. Those for which there is no time any more, in later ticks
    for (size_t i = 0; i < all.size(); ++i) {
        const Late* const busy = theLoading();
        if (busy || (i && !patienceOf(turn))) {
            g_waiting.assign(all.begin() + static_cast<std::ptrdiff_t>(i), all.end());
            if (busy && turn == Turn::kStart)
                for (const Found& f : g_waiting) say("plugin: %s waits until %s is loaded", utf8Of(f.name).c_str(), utf8Of(busy->plugin.name).c_str());
            return;
        }
        startOne(all[i], turn);
    }
}
void startWaiting() {  // in every tick. One after the other, as at the start: the next one when the one before is back, or has had its time
    if (g_waiting.empty() || theLoading() || std::any_of(g_late.begin(), g_late.end(), [](const Late& l) { return l.maySoonBeBack(); })) return;
    const Found next = std::move(g_waiting.front());
    g_waiting.erase(g_waiting.begin());
    startOne(next, Turn::kTick);
}

void lookAfterLate() {  // in every tick
    for (size_t i = 0; i < g_late.size();) {
        if (WaitForSingleObject(g_late[i].thread, 0) == WAIT_TIMEOUT) {
            Late& l = g_late[i++];
            if (l.maySoonBeBack()) continue;
            if (!l.logged) logLate(l);
            if (std::exchange(l.told, true)) continue;
            const std::string shown = utf8Of(l.plugin.name);
            overlay::notify(inLanguage((shown + " takes long to start. VINCØ goes on without it until it is ready.").c_str(),
                                       (shown + " braucht lange zum Starten. VINCØ macht ohne es weiter, bis es bereit ist.").c_str(),
                                       (shown + " tarda en iniciarse. VINCØ sigue sin él hasta que esté listo.").c_str()));
            continue;
        }
        Late back = std::move(g_late[i]);
        g_late.erase(g_late.begin() + static_cast<std::ptrdiff_t>(i));
        CloseHandle(back.thread);
        if (back.logged) say(back.isLoading() ? "plugin: %s is loaded now, after %.1f s" : "plugin: %s has come back from its vincoStart after %.1f s", utf8Of(back.plugin.name).c_str(), secondsOf(*back.call));
        if (back.isLoading()) goOn(std::move(back.call), Turn::kTick, back.told);
        else settle(std::move(back.plugin), *back.call, Turn::kTick);
    }
}

// ---- no menu --------------------------------------------------------------------------------------------------------------------------
// The first tick is far away then, and nobody else draws: a thread shows it as a direct frame, for as long as the player had it before the eyes.
constexpr int kShowMs = 20 * 1000, kEveryMs = 100;
constexpr uint64_t kGiveUpMs = 15 * 60 * 1000;
std::atomic<bool> g_showing{false};
HANDLE g_shower = nullptr;

DWORD WINAPI showMissing(void*) {
    const char* const first = inLanguage("The folder VINCO is missing beside VINCOHook.dll.", "Der Ordner VINCO fehlt neben VINCOHook.dll.",
                                         "Falta la carpeta VINCO junto a VINCOHook.dll.");
    const char* const second = inLanguage("Copy the whole mods folder of the download.", "Kopiere den ganzen mods-Ordner aus dem Download.",
                                          "Copia toda la carpeta mods de la descarga.");
    const VincoArea card = {0.2f, 0.06f, 0.6f, 0.1f};
    VincoTextLook title = VINCO_TEXT_LOOK(0.03f, 0xFFFFFFFFu), line = VINCO_TEXT_LOOK(0.026f, 0xFFFFFFFFu);
    title.side = line.side = VINCO_TEXT_CENTRED;
    const uint64_t end = GetTickCount64() + kGiveUpMs;
    for (int shown = 0; g_showing && shown < kShowMs && GetTickCount64() < end; Sleep(kEveryMs)) {
        if (!overlay::gameInFront()) continue;
        overlay::directBegin();
        overlay::fill(&card, 0x10141CE6u);
        overlay::text(first, 0.5f, 0.072f, &title);
        overlay::text(second, 0.5f, 0.114f, &line);
        overlay::directEnd();
        shown += kEveryMs;
    }
    overlay::directBegin(), overlay::directEnd();  // an empty one: away with it
    return 0;
}
void stopShowing() {
    g_showing = false;
    if (!g_shower) return;
    WaitForSingleObject(g_shower, 2000);
    CloseHandle(g_shower);
    g_shower = nullptr;
}
void show() {
    stopShowing();
    g_showing = true;
    g_shower = CreateThread(nullptr, 0, showMissing, nullptr, 0, nullptr);
}

// ---- all of them ------------------------------------------------------------------------------------------------------------------------
enum class Kind { kFits, kForOther, kNoPlugin };

Kind look(const std::wstring& file, const std::wstring& name) {  // reads it and loads nothing
    const std::string shown = utf8Of(name);
    const DllNames names = namesOf(file);
    if (names.takesFrom(kOtherHook)) {
        // The menu tells the player, once, and loads it when they switch it on (menu/foreign_host.cpp, hook/foreign/).
        say("plugin: %s was made for another hook (it asks for %s): not loaded here. MODS > Library has a list of such files", shown.c_str(), kOtherHook);
        return Kind::kForOther;
    }
    if (names.readable && (!names.gives("vincoStart") || !names.gives("vincoStop"))) {
        say("plugin: %s is no plugin for VINCO, it does not give vincoStart and vincoStop: not loaded", shown.c_str());
        return Kind::kNoPlugin;
    }
    return Kind::kFits;  // or one that Windows has to judge
}

int startAll(Turn turn) {
    {
        const HoldDirect hold;
        g_direct.clear(), g_starting = true;
    }
    sweepCopies();
    const std::wstring& home = homeFolder();
    const std::wstring beside = home.substr(0, home.find_last_of(L'\\')), more = home + L"\\plugins";
    std::vector<std::wstring> taken;  // names: the same one is not started twice
    const auto isTaken = [&](const std::wstring& name) {
        if (std::any_of(g_late.begin(), g_late.end(), [&](const Late& l) { return sameName(l.plugin.name, name); }))
            return say("plugin: %s is still in the vincoStart of its last start: not started a second time", utf8Of(name).c_str()), true;
        if (std::none_of(taken.begin(), taken.end(), [&](const std::wstring& t) { return sameName(t, name); })) return taken.push_back(name), false;
        say("plugin: there is a second %s in another folder: left out", utf8Of(name).c_str());
        return true;
    };

    // The menu comes first, so that no bad plugin can keep it away.
    const std::wstring menu = home + L"\\" + kMenu;
    if (GetFileAttributesW(menu.c_str()) == INVALID_FILE_ATTRIBUTES) {
        say("plugin: the menu is missing: no VINCO.asi in the folder VINCO beside VINCOHook.dll. Copy the whole mods folder of the download");
        show();
    } else {
        taken.push_back(kMenu);
        const Kind is = look(menu, kMenu);
        if (is == Kind::kNoPlugin || (is == Kind::kFits && startOne(menu, kMenu, Turn::kMenu) == Result::kBroken))  // one that only refuses says itself why
            overlay::notify(inLanguage("VINCO.asi could not be started. Copy the whole mods folder of the download again.",
                                       "VINCO.asi konnte nicht gestartet werden. Kopiere den ganzen mods-Ordner noch einmal aus dem Download.",
                                       "No se pudo iniciar VINCO.asi. Copia otra vez toda la carpeta mods de la descarga."));
    }
    std::vector<Found> all;  // looked at now: one that has to wait is started in a tick, where the disk would be in the way
    for (const std::wstring& name : pluginFiles(more))
        if (!isTaken(name) && look(more + L"\\" + name, name) == Kind::kFits) all.push_back({more + L"\\" + name, name});
    for (const std::wstring& name : pluginFiles(beside)) {
        const std::wstring file = beside + L"\\" + name;
        if (namesOf(file).gives("vincoStart") && !isTaken(name) && look(file, name) == Kind::kFits) all.push_back({file, name, true});  // most files there are somebody else's business
    }
    startThese(all, turn);
    grantAll();
    return static_cast<int>(g_plugins.size());
}

int stopAll() {
    stopShowing();
    const std::vector<Plugin> plugins = std::move(g_plugins);
    g_plugins.clear(), g_waiting.clear();
    for (const Plugin& p : plugins) end(p);
    // What a plugin can leave behind, while its code is still there: a text filter, for example, is a function of it.
    takeBack(clock::resetAfterPlugin);
    takeBack(tasks::resetAfterPlugin);
    takeBack(phases::resetAfterPlugin);
    takeBack(mirror::resetAfterPlugin);
    takeBack(watch::resetAfterPlugin);
    takeBack(input::resetAfterPlugin);
    takeBack(overlay::resetAfterPlugin);
    setDoing(nullptr);
    for (const Plugin& p : plugins) letGo(p);
    return static_cast<int>(plugins.size());
}
}  // namespace

int startPlugins() {
    const Hold hold;
    return startAll(Turn::kStart);
}
int stopPlugins() {
    const Hold hold;
    return stopAll();
}

bool mayRun(const void* code) {
    if (g_late.empty() && g_left.empty()) return true;  // nearly always
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(code), &module))
        return false;  // that thread has ended meanwhile, and the code is gone
    return std::none_of(g_late.begin(), g_late.end(), [&](const Late& l) { return l.plugin.module == module; }) &&
           std::find(g_left.begin(), g_left.end(), module) == g_left.end();
}

void askReload() { g_asked = true; }

bool reloadIfAsked(uint32_t patience) {
    const Hold hold(Hold::How::kTry);
    if (!hold) return false;
    lookAfterLate();
    if (!g_asked) {
        startWaiting();
        return false;
    }
    if (const Late* const busy = theLoading()) {  // the game would stand still until that one is loaded
        if (busy->maySoonBeBack() || std::exchange(g_toldWait, true)) return false;
        const std::string shown = utf8Of(busy->plugin.name);
        say("plugins: the reload waits until Windows has finished loading %s", shown.c_str());
        overlay::notify(inLanguage(("The plugins are loaded again as soon as " + shown + " is ready.").c_str(), ("Die Plugins werden neu geladen, sobald " + shown + " bereit ist.").c_str(),
                                   ("Los plugins se cargarán de nuevo en cuanto " + shown + " esté listo.").c_str()));
        return false;
    }
    g_asked = g_toldWait = false;
    say("plugins: reload");
    const int stopped = stopAll();
    g_goOn = GetTickCount64() + patience;
    const int started = startAll(Turn::kReload);
    const std::string from = std::to_string(stopped), to = std::to_string(started);
    std::string english = "Plugins loaded again: " + from + " stopped, " + to + " started", german = "Plugins neu geladen: " + from + " beendet, " + to + " gestartet",
                spanish = "Plugins cargados de nuevo: " + from + " detenidos, " + to + " iniciados";
    if (const size_t rest = g_late.size() + g_waiting.size()) {
        say("plugins: %d stopped, %d started, %zu on their way", stopped, started, rest);
        const std::string n = std::to_string(rest);
        english += ", " + n + " on the way", german += ", " + n + " unterwegs", spanish += ", " + n + " en camino";
    } else say("plugins: %d stopped, %d started", stopped, started);
    overlay::notify(inLanguage(english.c_str(), german.c_str(), spanish.c_str()));
    return true;
}

}  // namespace vinco
