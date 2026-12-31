// old names on purpose, whole file: it names the loaders those mods were made for
#include "foreign_host.h"

#include <windows.h>

#include <atomic>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

#include "fault_guard.h"
#include "file_core.h"
#include "foreign_book.h"

namespace vhforeign {
namespace {

struct Asked { std::string id; std::string sum; bool yes = false; };  // sums a thread has made; yes: the player has just switched it on
struct State {
    Around around;
    Book book;
    bool bookGood = false;              // read, so it may be written
    std::vector<Found> found;
    std::map<std::string, std::string> sums;  // of files that are on, as they are now
    const VincoForeign* engine = nullptr;
    bool engineAsked = false, started = false;
    uint64_t next = 0;
    std::map<std::string, int> last;    // states at the last look
    std::set<std::string> toStop;       // it was still being loaded when the player said no
};
std::optional<State> g;
std::thread& g_worker = *new std::thread;  // never destroyed: the game may end while it looks
std::mutex g_lock;                      // of the three below
std::optional<Survey> g_survey;
std::vector<Asked> g_sums;
std::atomic<bool> g_busy{false};

std::filesystem::path bookPath() { return std::filesystem::path(g->around.data) / L"VINCO_Foreign.txt"; }
std::filesystem::path markPath() { return std::filesystem::path(g->around.data) / L"VINCO_ForeignMark.txt"; }
void log(const std::string& text) { if (g->around.log) g->around.log("foreign mods: " + text); }
void notify(const std::string& text) { if (g->around.notify) g->around.notify(text); }
void save() {
    if (!g->bookGood) return log("VINCO_Foreign.txt could not be read at the start, so it is not written over");
    if (!filecore::writeWhole(bookPath(), writeBook(g->book))) log("VINCO_Foreign.txt could not be written");
}
const Found* foundOf(const std::string& id) {
    const auto at = std::find_if(g->found.begin(), g->found.end(), [&](const Found& f) { return f.id == id; });
    return at == g->found.end() ? nullptr : &*at;
}
HMODULE engineInMemory(const VincoForeign** table = nullptr) {  // ours only
    const HMODULE module = GetModuleHandleW(L"ViceHook.dll");
    const auto ask = module ? reinterpret_cast<VincoForeignFn>(GetProcAddress(module, "vincoForeign")) : nullptr;
    if (!ask) return nullptr;
    if (table) *table = ask(g->around.hook, g->around.mods.c_str(), markPath().c_str());
    return module;
}
std::wstring partFile() { return g->around.data + L"\\foreign\\ViceHook.dll"; }
constexpr char kPartMissing[] = "Plugins made for other loaders need one more file. It is an extra download: VINCO-...-other-loaders.zip. The release page says when it is there";
const VincoForeign* engine() {
    if (!g->engine && partMissing()) return nullptr;  // asked again the next time: the player may put it in while the game runs
    if (g->engine || std::exchange(g->engineAsked, true)) return g->engine;
    if (!engineInMemory(&g->engine)) {
        if (GetModuleHandleW(L"ViceHook.dll")) return log("another ViceHook.dll is in the game: no plugins for other loaders beside it"), nullptr;
        const std::wstring file = partFile();
        if (!LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) return log("VINCO\\foreign\\ViceHook.dll cannot be loaded (Windows error " + std::to_string(GetLastError()) + ")"), nullptr;
        engineInMemory(&g->engine);
    }
    if (g->engine && (g->engine->size < sizeof(VincoForeign) || g->engine->version != VINCO_FOREIGN_VERSION)) g->engine = nullptr, log("VINCO\\foreign\\ViceHook.dll is of another version of VINCO");
    return g->engine;
}
Live liveOf(const std::string& id, std::string* why = nullptr) {
    char text[300] = "";
    const int state = g->engine ? g->engine->state(id.c_str(), text, sizeof text) : VINCO_FOREIGN_NONE;
    if (why) *why = text;
    return static_cast<Live>(state);  // both count alike
}
static_assert(static_cast<int>(Live::failed) == VINCO_FOREIGN_FAILED && static_cast<int>(Live::asleep) == VINCO_FOREIGN_ASLEEP && static_cast<int>(Live::runs) == VINCO_FOREIGN_RUNS);

void publishRows() {
    std::set<std::string> lua;  // small letters, as in the ids
    if (g->around.luaMods)
        for (std::string name : g->around.luaMods()) {
            for (char& c : name) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
            lua.insert("scripts/" + name);
        }
    std::vector<Row> rows;
    for (const Found& f : g->found) {
        if (lua.count(f.id)) continue;
        const auto choice = g->book.find(f.id);
        const auto sum = g->sums.find(f.id);
        std::string why;
        const Live live = liveOf(f.id, &why);
        const Choice* const c = choice == g->book.end() ? nullptr : &choice->second;
        rows.push_back(rowOf(f, c, live, why, c && c->on && sum != g->sums.end() && sum->second != c->sum, g->around.safe && live == Live::none));
    }
    publish(std::move(rows));
}
bool start(const Found& f) {
    const Choice& c = g->book[f.id];
    const VincoForeign* const e = engine();
    if (!e) {
        if (partMissing()) return log(f.id + ": VINCO\\foreign\\ViceHook.dll is not there, so it waits"), false;  // said once by who asked for the start
        notify("The part of VINC\xC3\x98 for plugins of other loaders cannot start. The log says why");
        return false;
    }
    VincoForeignPlugin p{};
    p.size = sizeof p, p.file = f.file.c_str(), p.id = f.id.c_str(), p.sum = c.sum.c_str(), p.canUnload = f.canUnload;
    p.maker = f.maker == Maker::vise ? VINCO_FOR_VISE : f.maker == Maker::scripthook ? VINCO_FOR_SCRIPTHOOK : VINCO_FOR_VICEHOOK;
    log(f.id + ": starts (" + f.note + ")");
    g->last[f.id] = VINCO_FOREIGN_STARTING;  // one that fails at once, a second time too, is seen as news
    return e->start(&p) != 0;
}
void startAll() {  // those that are on, unchanged, in the player's order
    if (g->around.safe) return log("safe start: plugins for other loaders stay off");
    std::vector<std::string> ids;
    for (const auto& [id, c] : g->book)
        if (const Found* const f = c.on ? foundOf(id) : nullptr; f && f->native() && f->missing.empty() && !f->offByName) {
            const auto sum = g->sums.find(id);
            if (sum != g->sums.end() && sum->second == c.sum) ids.push_back(id);
            else log(id + ": the file has changed since it was switched on, so it waits"), notify("A mod for another loader has changed and asks again: MODS > Library");
        }
    if (!ids.empty() && partMissing()) notify(kPartMissing);
    for (const std::string& id : inOrder(ids, order())) start(*foundOf(id));
}
void run(std::function<void()> work) {  // one thing at a time
    if (g_worker.joinable()) g_worker.join();
    g_busy = true;
    g_worker = std::thread([work = std::move(work)] {
        work();
        g_busy = false;
    });
}
void look() {
    std::set<std::string> on;
    for (const auto& [id, c] : g->book) if (c.on) on.insert(id);
    run([mods = g->around.mods, on] {
        Survey survey = lookThrough(mods);
        std::vector<Asked> sums;
        for (const Found& f : survey.found) if (f.native() && on.count(f.id)) sums.push_back({f.id, sumOfFile(f.file), false});
        const std::lock_guard<std::mutex> hold(g_lock);
        g_survey = std::move(survey);
        g_sums.insert(g_sums.end(), sums.begin(), sums.end());
    });
}
void tellNew() {
    int fresh = 0;
    std::string name;
    std::set<std::string> lua;
    for (const Row& r : list()) lua.insert(r.id);  // without those the Lua host has
    for (const Found& f : g->found) {
        if (!lua.count(f.id) || g->book.count(f.id)) continue;
        g->book[f.id] = {}, name = f.name, ++fresh;
        log(f.id + ": " + wordFor(f.maker) + (f.note.empty() ? "" : " (" + f.note + ")") + (f.missing.empty() ? "" : ", missing: " + namesOf(f.missing, 40)));
    }
    if (!fresh) return;
    save();
    notify(fresh == 1 ? name + " was made for another loader. MODS > Library says what VINC\xC3\x98 can do with it" : std::to_string(fresh) + " mods for other loaders were found. MODS > Library says what VINC\xC3\x98 can do with them");
}
void takeResults() {
    std::optional<Survey> survey;
    std::vector<Asked> sums;
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        survey.swap(g_survey), sums.swap(g_sums);
    }
    if (survey) {
        g->found = std::move(survey->found);
        log(std::to_string(g->found.size()) + " files for other loaders, " + std::to_string(survey->looked) + " looked at" + (survey->cutOff ? ", there were more than we look at" : ""));
    }
    for (const Asked& a : sums) {
        g->sums[a.id] = a.sum;
        const Found* const f = a.yes ? foundOf(a.id) : nullptr;
        if (!f) continue;
        if (a.sum.empty()) {
            notify("The file cannot be read, so it stays off");
            continue;
        }
        g->book[a.id] = {true, a.sum, {}};
        save();
        log(a.id + ": the player switched it on, SHA-256 " + a.sum);
        start(*f);
    }
    if (survey && !std::exchange(g->started, true)) startAll();
    if (survey) publishRows(), tellNew();
    else if (!sums.empty()) publishRows();
}
void lookAtStates() {
    if (!g->engine) return;
    bool any = false;
    for (const Found& f : g->found) {
        if (!f.native()) continue;
        std::string why;
        const Live live = liveOf(f.id, &why);
        const int before = std::exchange(g->last[f.id], static_cast<int>(live));
        if (live == Live::runs && g->toStop.erase(f.id)) g->engine->stop(f.id.c_str());
        if (before == static_cast<int>(live)) continue;
        any = true;
        if (live != Live::failed) continue;
        Choice& c = g->book[f.id];
        const bool wasOn = c.on;
        c = {false, {}, stoppedWords(why)};
        save();
        log(f.id + ": " + why);
        if (wasOn) notify(f.name + " is switched off. " + c.stopped);
    }
    if (any) publishRows();
}
}  // namespace

void begin(Around around) {
    if (g) return;
    g.emplace();
    g->around = std::move(around);
    std::string text;
    const filecore::Read got = filecore::readWhole(bookPath(), text, 1u << 20);
    g->bookGood = got == filecore::Read::done || got == filecore::Read::notThere;
    if (got == filecore::Read::done) g->book = parseBook(text);
    if (engineInMemory()) {  // Insert has loaded the menu again: the plugins run on, and the mark says nothing about a crash
        engine(), g->started = true;
    } else if (filecore::readWhole(markPath(), text, 1u << 16) == filecore::Read::done) {
        log("the last game ended while plugins for other loaders had just been started: " + namesOf(suspects(text)));
        if (applyMark(g->book, text)) save(), ::vhfault::guard(::vhfault::Guard::foreignPlugin), notify("The game ended right after a plugin for another loader had started. It is switched off: MODS > Library");
        DeleteFileW(markPath().c_str());
    }
    look();
}
bool begun() { return g.has_value(); }
void tick() {
    if (!g) return;
    if (g->engine) {
        static char name[200], json[33000];
        for (int i = 0; i < 32 && g->engine->nextEvent(name, sizeof name, json, sizeof json); ++i)
            if (g->around.event) g->around.event(name, json);
    }
    const uint64_t now = GetTickCount64();
    if (now < g->next) return;
    g->next = now + 100;
    takeResults();
    lookAtStates();
}
void end() {
    if (g_worker.joinable()) g_worker.join();
    g.reset();
    const std::lock_guard<std::mutex> hold(g_lock);
    g_survey.reset(), g_sums.clear();
}
void lookAgain() { if (g && !g_busy) look(); }
bool looking() { return g_busy; }
bool partMissing() {
    return g && !g->engine && !engineInMemory() && !GetModuleHandleW(L"ViceHook.dll") && GetFileAttributesW(partFile().c_str()) == INVALID_FILE_ATTRIBUTES;
}
bool switchOn(const std::string& id) {
    const Found* const f = g ? foundOf(id) : nullptr;
    if (!f || g_busy || !f->native() || !f->missing.empty() || f->offByName) return false;
    if (partMissing()) return notify(kPartMissing), true;  // no yes is kept for something that cannot start
    run([id, file = f->file] {
        Asked a{id, sumOfFile(file), true};
        const std::lock_guard<std::mutex> hold(g_lock);
        g_sums.push_back(std::move(a));
    });
    return true;
}
bool switchOff(const std::string& id) {
    if (!g || !g->book.count(id)) return false;
    g->book[id] = {};
    save();
    log(id + ": the player switched it off");
    if (g->engine && !g->engine->stop(id.c_str()) && liveOf(id) == Live::starting) g->toStop.insert(id);
    publishRows();
    return true;
}
void endSafe() {
    if (!g || !std::exchange(g->around.safe, false)) return;
    startAll(), publishRows();
}
void tell(const std::string& name, const std::string& json) { if (g && g->engine) g->engine->tell(name.c_str(), json.c_str()); }
std::vector<VincoForeignRow> rowsOf(const std::string& id) {
    std::vector<VincoForeignRow> out;
    if (!g || !g->engine) return out;
    out.resize(64);
    size_t have = 0;
    while (const int n = g->engine->rows(id.c_str(), static_cast<int>(have), out.data() + have, 64)) {
        have += static_cast<size_t>(n);
        if (n < 64 || have >= 1024) break;
        out.resize(have + 64);
    }
    return out.resize(have), out;
}
void useRow(int page, int item, int value) { if (g && g->engine) g->engine->useRow(page, item, value); }
std::string takeOpen() {
    const int page = g && g->engine ? g->engine->takeOpen() : 0;
    if (page)
        for (const Found& f : g->found)
            for (const VincoForeignRow& r : rowsOf(f.id)) if (r.page == page) return f.id;
    return {};
}

}  // namespace vhforeign
