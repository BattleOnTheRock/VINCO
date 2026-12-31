#include "ledger.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <mutex>
#include <system_error>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../bank_later.h"
#include "../fault_guard.h"
#include "../folders.h"
#include "../layers.h"
#include "../host.h"
#include "../money_queue.h"
#include "../save_guard.h"
#include "image.h"

#pragma warning(disable : 4324)  // what the game reads or writes has to stand at a multiple of 16; the filling behind it is meant

namespace fs = std::filesystem;

namespace vinco::ledger {
namespace {

// ---- The game's functions: address in build 1.0.2.1 and what they take --------------------------------------------------
template <class Signature>
struct Fn {
    uint32_t id;
    const char* name;
};
constexpr uint32_t kImageMark = 0x1BAE8BD;  // not called: tells that the code lies where we think
constexpr Fn<uint64_t(uint32_t)> kInventoryOf{0x50AB0D0, "inventoryOf"};
constexpr Fn<uint32_t(uint32_t, uint64_t)> kUsable{0x0129270, "usable"};
constexpr Fn<uint64_t(uint32_t)> kBucketRules{0x3338D40, "bucketRules"};
constexpr Fn<uint64_t(uint64_t, uint32_t, uint8_t, uint64_t)> kOpen{0x2EC2410, "open"};
constexpr Fn<uint8_t(uint64_t, uint32_t, int64_t, void*, uint64_t, uint64_t)> kFindRoom{0x08F8C70, "findRoom"};
constexpr Fn<void(void*, uint32_t, int64_t, uint64_t, uint32_t, uint8_t, uint32_t, const void*, uint64_t, uint8_t)> kMakeEntry{0x2EBA520, "makeEntry"};
constexpr Fn<uint8_t(uint64_t, void*, uint8_t)> kAddEntry{0x15A4F20, "addEntry"};
constexpr Fn<uint8_t(uint64_t, void*, uint8_t)> kAddRemoval{0x1D82990, "addRemoval"};
constexpr Fn<void(void*)> kDropEntry{0x0BFE920, "dropEntry"};
constexpr Fn<void(uint64_t, uint32_t*, uint64_t*)> kCommit{0x0DAABA0, "commit"};
constexpr Fn<void(uint64_t)> kHeapFree{0x4D9C130, "heapFree"};
constexpr Fn<void(uint64_t, uint64_t, void*)> kWalk{0x2EB7360, "walk"};
using LookUp = uint64_t (*)(uint64_t things, uint16_t count, uint32_t goods, uint32_t slot);
constexpr Fn<uint64_t(uint64_t, uint16_t, uint32_t, uint32_t)> kGoodsInSlot{0x2EB6CA0, "goodsInSlot"};
constexpr Fn<void()> kVisitorCopy{0x08D04C0, "visitorCopy"}, kVisitorEnd{0x0004380, "visitorEnd"};  // only handed to the walk
constexpr Fn<int64_t(uint64_t, uint32_t, uint32_t)> kBalance{0x0B1EF00, "balance"};
constexpr Fn<void(uint64_t, void*, uint32_t, uint64_t, uint32_t, uint8_t*)> kPayIn{0x11FC930, "payIn"};
constexpr Fn<void(uint64_t, uint32_t*, uint32_t, int64_t, uint32_t, uint64_t)> kPayOut{0x11FC840, "payOut"};
constexpr uint32_t kPayOutInside = 0x11FC853;  // the rest of payOut behind a jump that differs
constexpr Fn<int64_t()> kCashNow{0x0B7C9E0, "cash"}, kBothNow{0x0B7C910, "account and savings"}, kStashNow{0x0B7C990, "stash"}, kTotalNow{0x0B7CA30, "total"};
constexpr Fn<void(uint64_t)> kLockTake{0x0004B40, "lockTake"}, kLockGive{0x4D9DAB0, "lockGive"};
constexpr Fn<uint64_t(uint64_t, uint32_t)> kInventoryById{0x0B44D50, "inventoryById"};
constexpr Fn<uint8_t(uint32_t)> kReasonKnown{0x3EA4B70, "reasonKnown"};
constexpr Fn<void(void*)> kNewRequest{0x5A76220, "newRequest"};
constexpr Fn<void(void*, void*)> kFillRequest{0x3EA46A0, "fillRequest"};
constexpr Fn<void()> kThisThread{0x55DB994, "thisThread"};
constexpr Fn<void(uint64_t, uint32_t*, void*, uint8_t)> kSubmit{0x583D700, "submit"};
constexpr uint32_t kSubmitInside = 0x1B111B0;  // where submit jumps to

// Data of the game.
constexpr uint32_t kYourBody = 0xAB56E38, kBodies = 0xABB6918, kNoTransaction = 0xAB3CD80, kEntryId = 0xABB6900, kRequestLock = 0xAAD44E0, kInventories = 0xA922BD8;
constexpr uint32_t kInventoryNumber = 0x9C;                       // in a body
constexpr uint32_t kQueryIn = 0x198, kPurseIn = 0x190;            // in an inventory
constexpr uint32_t kEntriesIn = 0x16C, kDeleteIn = 3 * 8;         // in a transaction, in its table of functions

// ---- What we remember -------------------------------------------------------------------------------------------------
struct Check {  // one booking of money whose new balance has not been read yet
    bool on = false, mod = false, seen = false;
    Kind kind = Kind::wallet;
    int who = -1;
    int64_t asked = 0;
    Watch watch;
    uint64_t began = 0, next = 0;
};
struct Batch {  // goods of one click
    int id = 0;
    std::string what;
    bool mod = false, out = false;
    int asked = 0, orders = 0;
    int64_t booked = 0, gained = 0, have = -1;
    std::string reason;  // why something did not go in
    bool waited = false;  // whoever asked was told that it comes in its turn
    bool unread = false;  // a count could not be read afterwards
    bool gone = false;    // a load or another character came before the count
};
struct Look {  // goods whose new count has not been read yet
    int batch;
    uint32_t goods;
    int before;
    int64_t change;
};
struct Waiting {  // what waits for its turn, of one person. Nobody stands in the way of the other one
    vhqueue::Queue wallet;     // of mods
    std::deque<uint32_t> walletTickets;  // one for each in the queue
    uint64_t walletNext = 0;
    BankLater account;         // one amount of a mod into the account
    uint32_t accountTicket = 0;
    int64_t accountBack = 0;   // of it: what had never left the account
    bool accountLoaded = false;  // a load came while it waited
    Past past;                   // of the account
    uint64_t accountSince = 0;   // since when its turn has come and it could not be booked; 0: not yet
    std::string accountSaid;     // the last reason in the log
    GoodsLine goods;
    bool any() const { return !wallet.list.empty() || account.amount || !goods.list.empty(); }
};
struct Faults {  // of a function that only reads
    int rounds = 0;  // in a row
    uint64_t at = 0;
    unsigned long code = 0;
    bool loading = false;  // the last one came during a load
};
struct Copy {  // of the saves
    bool done = false, early = false;  // early: made by the setup, before the game was played
    std::string name, why, told;  // told: the reason the player has read already
    fs::path from, to, left;      // left: part of a copy that failed
    fs::file_time_type at{};
    uint64_t again = 0, pause = 0;
};
constexpr uint64_t kPatience = GoodsLine::kPatience;
struct State {
    Finder finder = nullptr;
    Clock clock = nullptr;
    Gate gate;
    bool off[kKinds] = {};
    Copy copy;
    Check check;
    uint64_t pastNext = 0;  // when the account is read again for Waiting::past
    int who = -1;           // whom you played last: 0 Jason, 1 Lucia, -1 nobody yet
    Waiting waits[3];       // theirs; the third: of whoever you turn out to be
    std::vector<Batch> batches;
    std::vector<Look> looks;
    int looksWho = -1;
    uint64_t looksDue = 0;
    int nextBatch = 1;
    std::map<uint64_t, Faults> inRow;  // by jobOf()
    bool noAnswer = false;          // told in the log
};
State g;
Protection g_protection = nullptr;  // of the menu; it outlives startAnew
Settled g_settled = nullptr;        // as well
bool g_modsHeld = false;            // as well: holdMods
void settle(uint32_t ticket, int64_t came) {
    if (ticket && g_settled) g_settled(ticket, came);
}

enum Read { kReadCash, kReadAccount, kReadSavings, kReadStash, kReadBoth, kReads };
struct Kept {
    std::atomic<int64_t> value{-1};
    std::atomic<uint64_t> at{0}, wanted{0};
};
Kept g_kept[kReads];
constexpr uint64_t kFresh = 250;  // ms a value read is good for

uint64_t now() { return g.clock ? g.clock() : GetTickCount64(); }
bool onScriptThread() { return IsThreadAFiber() != FALSE; }  // the scripts run in fibers; which thread carries them may change
void forget() {
    for (Kept& k : g_kept) k.at = 0;
}
std::string dollars(int64_t n) { return "$" + std::to_string(n); }
template <class... A>
std::string put(const char* format, A... args) {
    char text[400];
    snprintf(text, sizeof text, format, args...);
    return text;
}
void log(const std::string& text) { host::logLine("VINCO: ledger: " + text); }
long long ll(int64_t n) { return static_cast<long long>(n); }

const char* headOf(Kind kind) {
    switch (kind) {
    case Kind::wallet: return "Wallet";
    case Kind::account: return "Bank";
    case Kind::wardrobe: return "Wardrobe";
    case Kind::garage: return "Garage";
    case Kind::parts: return "Weapon";
    default: return "Items";
    }
}
const char* wordOf(Booked what) {
    switch (what) {
    case Booked::done: return "taken";
    case Booked::notReady: return "not now";
    case Booked::noTransaction: return "no transaction";
    case Booked::noRoom: return "no room";
    case Booked::full: return "full";
    case Booked::refused: return "not taken";
    case Booked::fault: return "FAULT";
    default: return "other code";
    }
}

// ---- Calling the game -------------------------------------------------------------------------------------------------
uint64_t find(uint32_t id) { return g.finder ? g.finder(id) : image::atNow(id); }

// The functions of one booking, compared together right before the first of them is called.
class Code {
public:
    bool look(std::initializer_list<uint32_t> ids) {
        for (const uint32_t id : ids) {
            const uint64_t at = find(id);
            if (!at || used_ == kMost) return missing_ = id, false;
            id_[used_] = id, at_[used_++] = at;
        }
        return true;
    }
    uint64_t at(uint32_t id) const {
        for (int i = 0; i < used_; ++i)
            if (id_[i] == id) return at_[i];
        return 0;
    }
    uint32_t missing() const { return missing_; }
private:
    static constexpr int kMost = 24;
    uint32_t id_[kMost] = {}, missing_ = 0;
    uint64_t at_[kMost] = {};
    int used_ = 0;
};

struct Fault {
    const char* where = "";
    unsigned long code = 0;
};
Fault g_fault;  // the last one

template <class T>
struct SameAs {
    using type = T;
};
template <class T>
using Same = typename SameAs<T>::type;  // the caller's values take the function's types, not the other way round

// One call, guarded on its own: whatever has to be tidied up afterwards is done in ordinary code. False: it faulted.
template <class R, class... P>
bool call(const Code& code, const Fn<R(P...)>& f, Same<R>* answer, Same<P>... values) {
    const auto function = reinterpret_cast<R (*)(P...)>(code.at(f.id));
    g_fault = {f.name, 0};
    return function && image::guarded([&] { *answer = function(values...); }, &g_fault.code);
}
template <class... P>
bool call(const Code& code, const Fn<void(P...)>& f, Same<P>... values) {
    const auto function = reinterpret_cast<void (*)(P...)>(code.at(f.id));
    g_fault = {f.name, 0};
    return function && image::guarded([&] { function(values...); }, &g_fault.code);
}
// Functions that only read. One that faulted is not asked again in the same round of reading, and after three such rounds in a row it rests
// until the next load. A round is as long as a value is good for: several things are read in one tick, and one bad moment is one fault.
// `purse`: what a function that reads several of them is asked for, else 0. Each rests for itself: one that always faults does not stop the
// others, and is not asked for ever because they answer.
constexpr int kRoundsInRow = 3;
bool loading();
uint64_t jobOf(uint32_t id, uint32_t purse) { return static_cast<uint64_t>(purse) << 32 | id; }
bool rests(uint32_t id, uint32_t purse = 0) {
    const auto it = g.inRow.find(jobOf(id, purse));
    return it != g.inRow.end() && it->second.rounds >= kRoundsInRow;
}
bool badMoment(uint32_t id) { return g.inRow.count(id) && !rests(id); }  // it faulted just now, and may answer again in the next round
template <class R, class... P>
bool callToRead(const Code& code, const Fn<R(P...)>& f, uint32_t purse, Same<R>* answer, Same<P>... values) {
    const uint64_t job = jobOf(f.id, purse), t = now();
    for (const auto& [other, faults] : g.inRow)
        if ((other == job && rests(f.id, purse)) || (static_cast<uint32_t>(other) == f.id && t - faults.at < kFresh)) return g_fault = {f.name, faults.code}, false;
    if (call(code, f, answer, values...)) {
        if (!g.inRow.empty()) g.inRow.erase(job);
        return true;
    }
    Faults& all = g.inRow[job];
    ++all.rounds, all.at = t, all.code = g_fault.code, all.loading = loading();
    log(put("reading: FAULT 0x%08lX in %s", g_fault.code, f.name) + (purse ? put(" of 0x%08X", purse) : "") + (rests(f.id, purse) ? " - it rests until the next load" : ""));
    return false;
}
// What rests is asked again when a load begins, and once more when it is over: faults are most likely in between, and they say nothing about
// the game that was loaded.
void tickFaults() {
    if (g.inRow.empty()) return;
    const bool inLoad = loading();
    for (auto i = g.inRow.begin(); i != g.inRow.end();) i = i->second.loading != inLoad ? g.inRow.erase(i) : std::next(i);
}
bool noTransaction(uint32_t* none) { return image::read(image::place(kNoTransaction), *none); }

// ---- The copy of the saves --------------------------------------------------------------------------------------------
fs::path newestSaves() {  // <data folder>\<title>\saves, the one written last
    const std::vector<fs::path> roots = vhlayers::saveRoots();
    fs::path best;
    fs::file_time_type newest{};
    std::error_code e;
    for (const fs::path& root : roots)
        for (fs::directory_iterator title(root, e), end; !e && title != end; title.increment(e)) {
            std::error_code own;
            const fs::path saves = title->path() / L"saves";
            if (!fs::is_directory(saves, own)) continue;
            fs::file_time_type at = fs::last_write_time(saves, own);
            for (fs::directory_iterator file(saves, own), last; !own && file != last; file.increment(own)) {
                std::error_code one;
                const fs::file_time_type written = file->last_write_time(one);
                if (!one && written > at) at = written;
            }
            if (best.empty() || at > newest) best = saves, newest = at;
        }
    return best;
}
std::string inWords(const std::error_code& e) { return e.category() == std::system_category() ? fileTrouble(e.value()) : "error " + std::to_string(e.value()); }
// Everything in FROM goes into the folder TO, which is there. Not std::filesystem::copy: that one can also make links, and with it come Windows'
// functions for links and for talking to drivers (DeviceIoControl), which nothing of ours needs (tests/imports_test.py).
void copyInto(const fs::path& from, const fs::path& to, std::error_code& e) {
    for (fs::directory_iterator one(from, e), end; !e && one != end; one.increment(e)) {
        const fs::path there = to / one->path().filename();
        const bool folder = one->is_directory(e);
        if (e) return;
        if (!folder) fs::copy_file(one->path(), there, e);
        else if (fs::create_directory(there, e); !e) copyInto(one->path(), there, e);
        if (e) return;
    }
}
// "": every file is there with its size.
std::string compareFolders(const fs::path& from, const fs::path& to, int* files, uint64_t* bytes) {
    std::error_code e;
    fs::recursive_directory_iterator file(from, e), end;
    for (; !e && file != end; file.increment(e)) {
        std::error_code one;
        if (!file->is_regular_file(one)) continue;
        const uint64_t size = file->file_size(one);
        if (one) return "a file cannot be read";
        const uint64_t copied = fs::file_size(to / fs::relative(file->path(), from, one), one);
        if (one || copied != size) return "a file is not whole";
        ++*files, *bytes += size;
    }
    return e ? inWords(e) : std::string();
}
// What a failed copy left goes again: nobody can use it, and on a full disk it holds the space the game needs for its own save. Only a
// folder made by copyNow in this session ever comes here. False: something holds it. Then the next try begins with it, so there is never a
// second one.
bool removeLeft() {
    fs::path& left = g.copy.left;
    if (left.empty()) return true;
    try {
        std::error_code e;
        fs::remove_all(left, e);
        if (!fs::exists(left, e) && !e) return left.clear(), true;
    } catch (const std::exception&) {  // no memory: at the next try
    }
    return false;
}
fs::path savesCopies() {  // VINCO's own folder for them; made when it is not there
    const fs::path data = dataFolder();
    std::error_code e;
    if (data.empty()) return {};
    fs::create_directories(data / kCopiesFolder, e);
    return fs::is_directory(data / kCopiesFolder, e) ? data / kCopiesFolder : fs::path();
}
// A copy that is whole, but whose name something held at the time, still ends in "-incomplete"; the file beside it says so. It gets its name now. One
// that is still held is not among NAMES any more: nothing deletes it.
void nameWhole(const fs::path& home, std::vector<std::wstring>& names) {
    const std::wstring_view end = L"-incomplete";
    for (size_t i = 0; i < names.size();) {
        std::error_code e;
        const fs::path mark = home / (names[i] + vhsave::kWhole);
        if (names[i].size() <= end.size() || !fs::exists(mark, e)) { ++i; continue; }
        const std::wstring name = names[i].substr(0, names[i].size() - end.size());
        fs::rename(home / names[i], home / name, e);
        if (e) { names.erase(names.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
        fs::remove(mark, e);
        names[i++] = name;
    }
}
std::string copyNow(const wchar_t* what) {
    if (!removeLeft()) return "save backup failed (a part of an earlier try cannot be removed) - nothing changed";
    const fs::path saves = newestSaves();
    if (saves.empty()) return "no save folder found for this game layer (SETTINGS > About names it) - nothing changed";
    const fs::path home = savesCopies();
    if (home.empty()) return "save backup failed (VINCO's folder cannot be written) - nothing changed";
    const uint64_t began = now();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[32];
    swprintf(stamp, 32, L"%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::error_code e;
    fs::path copy = home / (std::wstring(vhsave::kCopyName) + (what ? what : L"booking") + L"-" + stamp);
    if (fs::exists(copy, e)) copy += L"-2";
    const fs::path part = copy.native() + L"-incomplete";  // until every file is there: a game that ends in the middle leaves nothing that looks like a good copy
    g.copy.at = fs::file_time_type::clock::now();
    if (!fs::create_directory(part, e)) return "save backup failed (" + (e ? inWords(e) : std::string("its folder is there already")) + ") - nothing changed";
    g.copy.left = part;  // ours, so it may go again
    int files = 0;
    uint64_t bytes = 0;
    copyInto(saves, part, e);
    const std::string wrong = e ? inWords(e) : compareFolders(saves, part, &files, &bytes);
    if (!wrong.empty()) return "save backup failed (" + wrong + ") - nothing changed";
    g.copy.left.clear();
    fs::rename(part, copy, e);
    for (int i = 0; e && i < 10; ++i) Sleep(20), fs::rename(part, copy, e);  // a virus scanner looks into new files for a moment
    if (e) {
        copy = part, log("the copy is whole, in spite of its name: " + inWords(e));
        std::ofstream(copy.native() + vhsave::kWhole, std::ios::binary) << "This copy is whole. It gets its name with the next one.\r\n";
    }
    g.copy.from = saves, g.copy.to = copy, g.copy.name = host::utf8Path(copy.filename());
    // Beside the first copy of a player it says once where such a folder belongs; and the oldest copies go, only those with names of ours.
    std::ofstream(home / "WHERE-THEY-BELONG.txt", std::ios::binary | std::ios::trunc) << "The folder of the game's saves, as it was found last:\r\n" << host::utf8Path(saves)
        << "\r\n\r\nTo go back: quit the game. Rename that folder, so that nothing is lost. Copy one of the folders here to its place and name it \"saves\".\r\nVINCO never does this by itself.\r\n";
    std::vector<std::wstring> names;
    for (fs::directory_iterator one(home, e), end; !e && one != end; one.increment(e))
        if (std::error_code own; one->path() != copy && one->is_directory(own)) names.push_back(one->path().filename().wstring());
    nameWhole(home, names);
    for (const std::wstring& name : vhsave::tooMany(std::move(names), copy.filename().wstring())) fs::remove_all(home / name, e);
    log("saves copied to " + g.copy.name + put(" (%d files, %llu KB, %llu ms)", files, static_cast<unsigned long long>(bytes / 1024), static_cast<unsigned long long>(now() - began)));
    return {};
}

// ---- May a booking begin ----------------------------------------------------------------------------------------------
// One question to the game. No answer counts as yes: a booking in the middle of a load would be worse than none.
bool yes(uint64_t native) {
    const bool answer = vh::invoke<bool>(native);
    if (vinco::lastCall == VINCO_CALL_DONE) return answer;
    if (!g.noAnswer) g.noAnswer = true, log(put("native 0x%016llX does not answer (%d): no booking until it does", static_cast<unsigned long long>(native), vinco::lastCall));
    return true;
}
bool loadScreen() { return yes(0x6F9A64F38E2B40A7ull); }  // GET_IS_LOADING_SCREEN_ACTIVE
bool switching() { return yes(0xAD6886E212DF34E0ull); }   // IS_PLAYER_SWITCH_IN_PROGRESS
bool loading() { return loadScreen() || switching(); }
bool numbersAreYours() { return host::bodyWho() >= 0 && host::me().valid() && !loading(); }  // else what can be read now may belong to another person or another save
bool steady() {  // no load and none about to come, the last one all over
    if (!host::me().valid() || loading()) return false;
    return !yes(0x20D007B80AB8D37Full) && !yes(0x184772FFFD0C6410ull) && !yes(0x005D10DBF313339Cull);  // IS_SCREEN_FADED_OUT, FADING_OUT, FADING_IN
}
bool quietMoment() { return !host::gameIsSaving() && steady(); }
constexpr const char *kInAMoment = "in a moment - the game saves, loads or changes the character right now", *kStillBusy = "the last booking is still being processed - try again in a few seconds",
                     *kOtherCode = "game code differs from build 1794606036 - nothing called", *kNoInventory = "player inventory not available (load a save first)",
                     *kNoSlot = "no slot for it", *kNoSpace = "nothing more fits in there", *kNotTaken = "the game did not take it - nothing changed",
                     *kNotInTime = "it could not be booked in time - try again";

// Outcome::done: go on. The text has no head. `series`: another one of the same kind may be under way.
Answer ask(Kind kind, bool series) {
    if (!onScriptThread()) return {Outcome::refused, 0, "only from a script of the game"};
    if (g.off[static_cast<int>(kind)]) return {Outcome::refused, 0, "switched off for this session after a fault (see the VINCOHook log)"};
    const bool nobody = host::bodyWho() < 0;  // also while a load or a switch has taken the body: that passes, a borrowed body does not
    if (nobody && quietMoment()) return {Outcome::refused, 0, "only as Jason or Lucia (not in a borrowed body)"};
    if (g.check.on || !g.gate.allows(kind, series, now())) return {Outcome::busy, 0, kStillBusy};
    if (nobody || !quietMoment()) return {Outcome::busy, 0, kInAMoment};
    return {Outcome::done, 0, {}};
}
// What waits for the person you are; while a load or a switch has no body for you, for the one you were. Null: a borrowed body, for which
// nothing waits.
Waiting* forYou() {
    if (!onScriptThread()) return nullptr;
    const int who = host::bodyWho();
    if (who < 0 && quietMoment()) return nullptr;
    if (who >= 0 && who != g.who) {
        if (g.who < 0) std::swap(g.waits[who], g.waits[2]);  // asked for before anybody was there: you are the one who was meant
        g.who = who;
    }
    return &g.waits[g.who < 0 ? 2 : g.who];
}
Answer headed(const char* who, Answer a) {
    if (!a.text.empty()) a.text = std::string(who) + ": " + a.text;
    return a;
}
Answer nobodyYet(Kind kind, const char* who) {  // for whoever finds forYou() null
    const Answer no = ask(kind, false);
    return headed(who, no.outcome == Outcome::done ? Answer{Outcome::busy, 0, kInAMoment} : no);
}
// Everything else is right and the game is about to be called: the saves are copied, if they were not yet. "": done.
std::string copyFor(Kind kind) {
    static constexpr const wchar_t* kNames[kKinds] = {L"wallet", L"bank", L"items", L"wardrobe", L"garage", L"parts"};
    return copySaves(nullptr, kNames[static_cast<int>(kind)]);
}
// Your inventory by the only way that is allowed; the text has no head.
Access seek() {
    Access a;
    const auto no = [&](const std::string& text, Outcome outcome = Outcome::unreadable) { return a.outcome = outcome, a.text = text, a; };
    if (!onScriptThread()) return no("only from a script of the game", Outcome::refused);
    if (!image::known()) return no("only for game build 1794606036 - nothing called", Outcome::notHere);
    a.base = image::base();
    if (!image::plausible(a.base)) return no("the game's code was not found in memory; a restart of the game may help");
    Code code;
    if (!code.look({kImageMark, kInventoryOf.id})) return no(kOtherCode, Outcome::notHere);
    uint64_t body = 0, list = 0, inventory = 0;
    BodyList bodies;
    if (!image::read(image::place(kYourBody), body) || !image::read(image::place(kBodies), list) || !image::plausible(list) || !image::read(list, bodies.first) ||
        !image::read(list + 0x08, bodies.size) || !image::read(list + 0x0C, bodies.count) || !image::read(list + 0x28, bodies.flags) || !image::read(list + 0x30, bodies.alive))
        return no("local player or ped pool not readable");
    const int64_t entry = entryOf(body, bodies);
    uint32_t flags = 0;
    if (entry < 0 || !image::plausible(bodies.flags) || !image::read(bodies.flags + static_cast<uint64_t>(entry) * 4, flags) || !isAlive(flags, bodies.alive))
        return no("local player is not a live ped-pool slot - nothing called");
    if (!image::read(body + kInventoryNumber, a.id)) return no("inventory id not readable");
    if (!a.id) return no(kNoInventory);  // no entry; the lookup would answer with somebody else's
    if (rests(kInventoryOf.id)) return no(kNoInventory);
    if (!callToRead(code, kInventoryOf, 0, &inventory, a.id)) return no(put("inventory lookup faulted (0x%08lX)", g_fault.code));
    if (!image::plausible(inventory) || !image::read(inventory + kQueryIn, a.query) || !image::plausible(a.query)) return no(kNoInventory);
    a.inv = inventory, a.ok = true, a.outcome = Outcome::done;
    return a;
}
void faulted(Kind kind, Result& r) {
    g.off[static_cast<int>(kind)] = true;
    g.gate.take(kind, now());  // it may have booked something all the same
    forget();
    r.what = Booked::fault, r.amount = 0;
    r.text = "the game's transaction faulted - switched off for this session; do not save, load your save";
    log(put("%s: FAULT 0x%08lX in %s - bookings of this kind are off for this session", headOf(kind), g_fault.code, g_fault.where));
}
void taken(Kind kind) {
    g.gate.take(kind, now());
    forget();
}

// ---- Rooms the game offers --------------------------------------------------------------------------------------------
struct alignas(16) RoomList {
    uint32_t space = 4, count = 0;
    uint64_t data = 0;
    Room own[4] = {};
};
static_assert(offsetof(RoomList, data) == 0x08 && offsetof(RoomList, own) == 0x10, "as the game wants it");
class Offer {  // the list lives as long as this: the entries point into it
public:
    std::vector<Room> rooms;
    Offer(const Code& code, bool* broken) : code_(code), broken_(broken) { list_.data = reinterpret_cast<uint64_t>(list_.own); }
    Offer(const Offer&) = delete;
    Offer& operator=(const Offer&) = delete;
    ~Offer() {  // a list that needed more than four places is the game's memory
        if (whole_ && list_.data != reinterpret_cast<uint64_t>(list_.own) && image::plausible(list_.data) && !call(code_, kHeapFree, list_.data)) *broken_ = true;
    }
    bool ask(uint64_t query, uint32_t goods, int64_t amount, uint64_t rules, int most) {  // false: a fault
        uint8_t found = 0;
        whole_ = call(code_, kFindRoom, &found, query, goods, amount, &list_, rules, 0);
        if (!whole_) return false;  // nobody knows what the list is now; losing some bytes is better than freeing a wrong place
        if (!found || !list_.count || list_.count > 0x10000) return true;
        rooms.resize(std::min(list_.count, static_cast<uint32_t>(most)));
        if (!image::copyOut(list_.data, rooms.data(), rooms.size() * sizeof(Room))) rooms.clear();
        return true;
    }
    uint64_t place(std::size_t room) const { return list_.data + room * sizeof(Room); }
private:
    const Code& code_;
    bool* broken_;  // set when giving the list back faulted
    RoomList list_;
    bool whole_ = false;
};

// ---- One transaction --------------------------------------------------------------------------------------------------
// No room although the place looks empty (2026-12-28: every finish on a gun of its own, 23 rooms). What the game answered, for the log.
void tellRooms(uint64_t inv, const In& one, const std::vector<Room>& rooms) {
    static int told = 0;
    if (told >= 12) return;
    ++told;
    int free = 0, same = 0;
    for (const Room& r : rooms) free += counts(r), same += r.slot == one.slot;
    log(put("rooms for 0x%08X: %d named by the game, %d with something free, %d of them this place 0x%08X, you have %d of it", one.goods, static_cast<int>(rooms.size()), free, same, one.slot, bag::count(one.goods)));
    // Whose room it is, and what lies in that place already: read out of memory, no function of the game is asked.
    const Bag things = Bag::read(inv);
    const auto whose = [&things, &one](const Guid& guid) {
        const Bag::Thing* const t = things.byName(guid);
        if (!t) return std::string("not in your inventory");
        const Bag::Thing* const in = things.ownerOf(*t);
        std::string text = put("0x%08X in place 0x%08X of 0x%08X, holds %d", t->goods, t->slot, in ? in->goods : 0, static_cast<int>(things.children(*t).size()));
        for (const Bag::Thing& c : things.children(*t)) if (c.slot == one.slot) text += put(", in this place 0x%08X x%lld", c.goods, ll(c.count));
        return text;
    };
    int shown = 0;
    for (const Room& r : rooms) {
        const bool own = one.owner && sameName(r.owner, *one.owner);
        if (!own && !counts(r)) continue;
        if (++shown > 8) break;
        uint64_t in[2] = {}, behind = 0;
        std::memcpy(in, r.unknown1, sizeof in), std::memcpy(&behind, r.unknown2, sizeof behind);
        log(put("room of %s, place 0x%08X: free %lld, also %llX %llX %llX %X", own ? "this gun" : "something else", r.slot, ll(r.free), static_cast<unsigned long long>(in[0]), static_cast<unsigned long long>(in[1]),
                static_cast<unsigned long long>(behind), r.unknown3));
        log("whose room: " + whose(r.owner));
    }
}
// Opened, filled, then given to the game or deleted, on every way out.
class Transaction {
public:
    Result r;
    bool broken = false;  // for Offer
    Transaction(Kind kind, uint64_t inv, uint64_t query) : kind_(kind), inv_(inv), query_(query) {}
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    ~Transaction() { discard(); }
    Result close() { return discard(), r; }  // the last word: what was opened and not given to the game is deleted now

    const Code& code() const { return code_; }
    uint64_t query() const { return query_; }
    // Everything of ledger.h's head, then the game is asked whether the inventory can be used. False: r says why.
    bool ready(std::initializer_list<uint32_t> needs) {
        const Answer may = ask(kind_, true);
        if (may.outcome != Outcome::done) return no(Booked::notReady, may.text);
        const Access yours = seek();  // a pointer the caller kept over a load would lead into an inventory that is gone
        if (!yours.ok) return no(yours.outcome == Outcome::notHere ? Booked::notHere : Booked::notReady, yours.text);
        if (inv_ != yours.inv || (query_ && query_ != yours.query)) return no(Booked::notReady, kNoInventory);
        query_ = yours.query;
        if (const std::string why = copyFor(kind_); !why.empty()) return no(Booked::notReady, why);
        if (!code_.look(needs)) return log(put("%s: the code at 0x%07X is not as expected", headOf(kind_), code_.missing())), no(Booked::notHere, kOtherCode);
        uint32_t first = 0, usable = 0;
        uint64_t second = 0;
        if (!noTransaction(&none_) || !image::copyOut(image::place(kEntryId), id_, sizeof id_) || !image::read(inv_ + 0x0C, first) || !image::read(inv_ + 0x10, second))
            return no(Booked::notReady, "game value not readable");
        if (!call(code_, kUsable, &usable, first, second)) return fault();
        return usable != 0 || no(Booked::notReady, "inventory not ready - nothing changed, try again in a moment");
    }
    bool rules(uint32_t bucket, uint64_t* out) {
        if (!call(code_, kBucketRules, out, bucket)) return fault();
        return image::plausible(*out) || no(Booked::notReady, "inventory not ready - nothing changed, try again in a moment");
    }
    bool open(uint32_t reason) {
        reason_ = reason;
        if (!call(code_, kOpen, &at_, query_, reason, static_cast<uint8_t>(0), 0ull)) return at_ = 0, fault();
        if (image::plausible(at_)) return true;
        at_ = 0;
        return no(Booked::noTransaction, "the game made no transaction - nothing changed");
    }
    // owner: the place of 16 bytes that name it. took: the game says that it accepted the entry, or counts it. False: a fault.
    bool in(uint32_t goods, int64_t amount, uint64_t owner, uint32_t slot, bool* took) {
        alignas(16) uint8_t entry[0x240] = {}, id[16];
        std::memcpy(id, id_, sizeof id);
        if (!call(code_, kMakeEntry, entry, goods, amount, owner, slot, static_cast<uint8_t>(0), reason_, id, 0ull, static_cast<uint8_t>(1))) return fault();
        uint32_t before = 0, after = 0;
        uint8_t said = 0;
        image::read(at_ + kEntriesIn, before);
        const bool added = call(code_, kAddEntry, &said, at_, entry, static_cast<uint8_t>(0));
        const Fault first = g_fault;
        image::read(at_ + kEntriesIn, after);
        *took = said != 0 || after > before;
        const bool dropped = call(code_, kDropEntry, entry);
        if (!added) g_fault = first;
        return (added && dropped) || fault();
    }
    bool out(const Out& o, bool* took) {
        alignas(16) uint8_t removal[0x40] = {};
        std::memcpy(removal + 0x10, &reason_, 4), std::memcpy(removal + 0x18, &o.guid, 16), std::memcpy(removal + 0x28, &o.amount, 8), std::memcpy(removal + 0x30, &o.goods, 4);
        uint8_t answer = 0;
        if (!call(code_, kAddRemoval, &answer, at_, removal, static_cast<uint8_t>(0))) return fault();
        return *took = answer != 0, true;
    }
    void commit(int64_t amount) {
        uint32_t entries = 0;
        r.whole = true;  // unless it is taken
        if (!image::read(at_ + kEntriesIn, entries) || !entries) return void(no(Booked::refused, kNotTaken));
        uint32_t number = none_;
        uint64_t mine = at_;
        at_ = 0;  // from here on it is the game's, also when the call faults: deleting it twice would be worse than losing it
        if (!call(code_, kCommit, query_, &number, &mine)) return void(fault());
        if (number == none_) return void(no(Booked::refused, kNotTaken));
        r.what = Booked::done, r.whole = false, r.amount = amount, r.number = number, r.text.clear();
        taken(kind_);
    }
    bool no(Booked what, const std::string& text) { return r.what = what, r.amount = 0, r.text = text, false; }
    bool fault() { return faulted(kind_, r), false; }

private:
    void discard() {  // the game's own way: the fourth function of its table, (this, 1)
        if (!at_) return;
        const uint64_t mine = at_, from = image::base(), end = from + (vinco::hook ? vinco::hook->gameSize : 0);
        at_ = 0;
        uint64_t table = 0, function = 0;
        const auto inside = [&](uint64_t p) { return p >= from && p < end; };
        if (!image::read(mine, table) || !inside(table) || !image::read(table + kDeleteIn, function) || !inside(function))
            return log(put("%s: a transaction without entries could not be deleted", headOf(kind_)));
        unsigned long code = 0;
        if (image::guarded([&] { reinterpret_cast<void (*)(uint64_t, uint32_t)>(function)(mine, 1); }, &code)) return;
        g_fault = {"delete", code};
        fault();
    }
    Kind kind_;
    uint64_t inv_, query_, at_ = 0;
    Code code_;
    uint32_t none_ = 0, reason_ = kReasonIn;
    uint8_t id_[16] = {};
};

// ---- Money and goods by the game's short ways ---------------------------------------------------------------------------
struct Paid {
    uint32_t number;
    uint8_t flag;
    uint8_t rest[3];
};
static_assert(sizeof(Paid) == 8, "as the game writes it");
Result payIn(const Access& a, uint32_t goods, int64_t amount, Kind kind, bool series, uint8_t* flag) {
    Result r;
    const Answer may = ask(kind, series);
    r.text = may.outcome == Outcome::done ? copyFor(kind) : may.text;
    if (!r.text.empty()) return r;
    Code code;
    if (!code.look({kPayIn.id})) return r.what = Booked::notHere, r.text = kOtherCode, r;
    uint32_t none = 0;
    if (!noTransaction(&none)) return r.text = "game value not readable", r;
    Paid paid{none, 0, {}};
    if (!call(code, kPayIn, a.query, &paid, goods, static_cast<uint64_t>(amount), kReasonIn, &paid.flag)) return faulted(kind, r), r;
    if (paid.number == none) return r.what = Booked::refused, r.text = "the game made no transaction - nothing added", r;
    *flag = paid.flag;
    r.what = Booked::done, r.amount = amount, r.number = paid.number;
    return taken(kind), r;
}
Result payOut(const Access& a, uint32_t goods, int64_t amount, Kind kind) {
    Result r;
    const Answer may = ask(kind, false);
    r.text = may.outcome == Outcome::done ? copyFor(kind) : may.text;
    if (!r.text.empty()) return r;
    Code code;
    if (!code.look({kPayOut.id, kPayOutInside})) return r.what = Booked::notHere, r.text = "game code differs from build 1794606036 - nothing taken", r;
    uint32_t none = 0;
    if (!noTransaction(&none)) return r.text = "game value not readable", r;
    uint32_t number = none;
    if (!call(code, kPayOut, a.inv + kPurseIn, &number, goods, amount, kReasonUsedUp, 0ull)) return faulted(kind, r), r;
    if (number == none) return r.what = Booked::refused, r.text = "the game made no transaction - nothing taken", r;
    r.what = Booked::done, r.amount = amount, r.number = number;
    return taken(kind), r;
}
Outcome outcomeOf(Booked what) {
    switch (what) {
    case Booked::done: return Outcome::done;
    case Booked::notReady: return Outcome::busy;
    case Booked::noRoom:
    case Booked::full: return Outcome::refused;
    case Booked::fault: return Outcome::fault;
    case Booked::notHere: return Outcome::notHere;
    default: return Outcome::failed;
    }
}

// ---- Reading ----------------------------------------------------------------------------------------------------------
// While your body is being removed its number is 0. The game's own functions for your money take that number themselves and do not stop at
// it: they would tell what somebody else has.
bool withoutNumber() {
    uint64_t body = 0;
    uint32_t id = 0;
    return image::read(image::place(kYourBody), body) && image::plausible(body) && image::read(body + kInventoryNumber, id) && !id;
}
int64_t getter(const Fn<int64_t()>& f) {
    Code code;
    int64_t value = -1;
    if (!onScriptThread() || withoutNumber() || !code.look({f.id}) || !callToRead(code, f, 0, &value)) return -1;
    return value < 0 ? -1 : value;
}
int64_t balanceOf(const Access& a, uint32_t goods, uint32_t bucket) {
    Code code;
    int64_t value = -1;
    if (!a.ok || !code.look({kBalance.id}) || !callToRead(code, kBalance, bucket, &value, a.inv, goods, bucket)) return -1;
    return value < 0 ? -1 : value;
}
int64_t readNow(Read which) {
    if (which == kReadBoth) return getter(kBothNow);
    static constexpr uint32_t kBuckets[] = {kWallet, kAccount, kSavings, kStash};
    return balanceOf(seek(), kMoney, kBuckets[which]);
}
int64_t kept(Read which) {
    Kept& k = g_kept[which];
    const uint64_t t = now(), at = k.at;
    k.wanted = t;
    if (!onScriptThread() || (at && t - at < kFresh)) return k.value;
    const int64_t value = readNow(which);
    k.value = value, k.at = t;
    return value;
}
void refresh(uint64_t t) {  // for those who ask from another thread
    for (int i = 0; i < kReads; ++i) {
        Kept& k = g_kept[i];
        if (!k.wanted || t - k.wanted > 1000 || (k.at && t - k.at < kFresh)) continue;
        k.value = readNow(static_cast<Read>(i)), k.at = t;
    }
}

// The walk of the game over all places of one purse. It keeps only 16 bytes of our visitor for sure, so all of ours stands behind the first one.
struct Scan {
    LookUp lookUp = nullptr;
    int count = 0;
    uint64_t at[kMostStacks] = {};
};
struct alignas(16) Visitor {
    void* own[10] = {};
    uint32_t (*step)(void* const* visitor, const uint8_t* element, uint32_t slot) = nullptr;
    uint64_t copy = 0, end = 0;
};
static_assert(offsetof(Visitor, step) == 0x50 && offsetof(Visitor, copy) == 0x58 && offsetof(Visitor, end) == 0x60, "as the game wants it");
uint32_t onPlace(void* const* visitor, const uint8_t* element, uint32_t slot) {  // called by the game, inside of the guarded walk
    Scan* const s = static_cast<Scan*>(visitor[0]);
    uint64_t things = 0;
    uint16_t count = 0;
    std::memcpy(&things, element + 0x08, 8), std::memcpy(&count, element + 0x10, 2);
    if (!s || !things || !count) return 1;
    const uint64_t at = s->lookUp(things, count, kMoney, slot);  // in this slot only: another one may hold money of another purse
    if (!at) return 1;
    for (int i = 0; i < s->count; ++i)
        if (s->at[i] == at) return 1;
    if (s->count < kMostStacks) s->at[s->count++] = at;
    return 1;
}
// False: something went wrong, `why` says what. The stacks are checked: money, more than one dollar, not more than the balance, with a name.
bool stacksIn(const Access& a, uint32_t bucket, int64_t balance, std::vector<Stack>& out, Result* why) {
    out.clear();
    Code code;
    if (!code.look({kUsable.id, kBucketRules.id, kWalk.id, kGoodsInSlot.id, kVisitorCopy.id, kVisitorEnd.id})) return why->what = Booked::notHere, why->text = kOtherCode, false;
    uint32_t first = 0, usable = 0;
    uint64_t second = 0, rules = 0;
    if (!image::read(a.inv + 0x0C, first) || !image::read(a.inv + 0x10, second)) return why->text = kNoInventory, false;
    if (!call(code, kUsable, &usable, first, second) || (usable && !call(code, kBucketRules, &rules, bucket))) return faulted(Kind::account, *why), false;
    if (!usable || !image::plausible(rules)) return why->text = "inventory not ready - nothing changed, try again in a moment", false;
    Scan scan;
    scan.lookUp = reinterpret_cast<LookUp>(code.at(kGoodsInSlot.id));
    Visitor visitor;
    visitor.own[0] = &scan, visitor.step = &onPlace, visitor.copy = code.at(kVisitorCopy.id), visitor.end = code.at(kVisitorEnd.id);
    if (!call(code, kWalk, a.inv, rules, &visitor)) return faulted(Kind::account, *why), false;
    for (int i = 0; i < scan.count; ++i) {
        uint8_t bytes[0x44];
        uint64_t definition = 0;
        uint32_t goods = 0;
        Stack s;
        if (!image::copyOut(scan.at[i], bytes, sizeof bytes)) continue;
        s.at = scan.at[i];
        std::memcpy(&s.count, bytes + 0x18, 8), std::memcpy(&s.guid, bytes + 0x20, 16), std::memcpy(&definition, bytes + 0x38, 8), std::memcpy(&s.slot, bytes + 0x40, 4);
        if (image::plausible(definition) && image::read(definition + 8, goods) && stackCounts(s, goods, balance)) out.push_back(s);
    }
    return true;
}

}  // namespace

// ---- Your inventory ---------------------------------------------------------------------------------------------------
Access open(const char* who) {
    Access a = seek();
    if (!a.ok) a.text = std::string(who) + ": " + a.text;
    return a;
}
bool mayBook(Kind kind, std::string* why) {
    const Answer a = headed(headOf(kind), ask(kind, true));
    if (why) *why = a.text;
    return a.outcome == Outcome::done;
}
void booked(Kind kind) {
    if (onScriptThread()) taken(kind);
}
std::string stopped(const char* who) { return std::string(who) + ": the game's transaction faulted - switched off for this session; do not save, load your save"; }
fs::path savesFolder() { return newestSaves(); }
bool anySaves() {
    const fs::path saves = newestSaves();
    std::error_code e;
    return !saves.empty() && !fs::is_empty(saves, e);  // cannot be looked into: then the copy says why
}
void setGuard(Protection guard) { g_protection = guard; }
void setSettled(Settled settled) { g_settled = settled; }
void holdMods(bool on) { g_modsHeld = on; }
std::string copySaves(std::string* where, const wchar_t* what) {
    if (std::string why; g_protection && !g_protection(what, &why)) return why;
    return backUp(where, what);
}
std::string backUp(std::string* where, const wchar_t* what) {
    static std::mutex one;  // the launch screen has a thread of its own
    const std::lock_guard<std::mutex> hold(one);
    Copy& c = g.copy;
    const bool setup = what && std::wstring_view(what) == vhsave::kSetupCopy;
    if (c.done && c.early && !setup) c.done = c.early = false;  // hours may have been played since: the first booking gets a copy of its own
    if (!c.done) {
        const uint64_t t = now();
        if (t < c.again && !setup) return c.why;  // whoever asks every tick does not copy every tick
        try {
            c.why = copyNow(what);
        } catch (const std::system_error& e) {  // what() of these is in the words of Windows
            c.why = "save backup failed (" + inWords(e.code()) + ") - nothing changed";
        } catch (const std::exception&) {
            c.why = "save backup failed (not enough memory) - nothing changed";
        }
        c.done = c.why.empty(), c.early = c.done && setup;
        if (!c.done) {
            c.pause = std::min<uint64_t>(c.pause ? c.pause * 2 : 10000, 120000), c.again = t + c.pause;
            log(c.why + put(". The next try in %llu s at the earliest", static_cast<unsigned long long>(c.pause / 1000)));
            if (!removeLeft()) log("the part that was copied cannot be removed yet: " + host::utf8Path(c.left.filename()));
        }
    }
    if (c.done && where) *where = c.name;
    return c.why;
}
SavesNow compareSaves() {
    SavesNow n;
    const Copy& c = g.copy;
    if (!c.done) return n;
    const auto content = [](const fs::path& file, std::string& out) {
        std::ifstream in(file, std::ios::binary);
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return in.is_open() && !in.bad();
    };
    std::error_code e;
    const auto wrong = [&n](const fs::path& name) {
        if (!n.wrong++) n.first = host::utf8Path(name);
    };
    std::string then, present;
    for (fs::recursive_directory_iterator file(c.to, e), end; !e && file != end; file.increment(e)) {
        std::error_code one;
        if (!file->is_regular_file(one)) continue;
        const fs::path name = file->path().lexically_relative(c.to), live = c.from / name;
        if (!fs::exists(live, one)) ++n.written;  // the game has taken it away since
        else if (!content(file->path(), then) || !content(live, present)) ++n.unread;
        else if (then == present) ++n.same;
        else if (fs::last_write_time(live, one) != fs::last_write_time(file->path(), one)) ++n.written;  // a copy keeps the time of its file
        else wrong(name);
    }
    if (e) ++n.unread;
    for (fs::recursive_directory_iterator file(c.from, e), end; !e && file != end; file.increment(e)) {
        std::error_code one;
        const fs::path name = file->path().lexically_relative(c.from);
        if (!file->is_regular_file(one) || fs::exists(c.to / name, one)) continue;
        if (file->last_write_time(one) >= c.at) ++n.written;
        else wrong(name);
    }
    if (e) ++n.unread;
    return n;
}

// ---- Bookings with a known place --------------------------------------------------------------------------------------
Result bookIn(uint64_t inv, uint64_t query, const std::vector<In>& list, uint32_t reason, Kind kind) {
    Transaction t(kind, inv, query);
    int64_t pieces = 0;
    bool wrong = list.empty();
    for (const In& i : list) wrong = wrong || i.amount < 1 || !i.goods, pieces += i.bucket ? 0 : i.amount;
    if (wrong || pieces > kPiecesInOne) return t.no(Booked::notReady, "nothing to book"), t.close();
    t.r.each.assign(list.size(), 0), t.r.said.assign(list.size(), Booked::noRoom);
    if (!t.ready({kUsable.id, kBucketRules.id, kOpen.id, kFindRoom.id, kMakeEntry.id, kAddEntry.id, kDropEntry.id, kCommit.id, kHeapFree.id})) return t.close();
    std::vector<uint64_t> rules(list.size(), 0);
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].bucket && !t.rules(list[i].bucket, &rules[i])) return t.close();
    if (!t.open(reason)) return t.close();
    int64_t sum = 0;
    bool full = false, refused = false;
    const auto add = [&](std::size_t i, int64_t amount, const Offer& offer, std::size_t room) {  // false: a fault
        bool took = false;
        if (!t.in(list[i].goods, amount, offer.place(room), offer.rooms[room].slot, &took)) return false;
        if (took) sum += amount, t.r.each[i] += amount;
        else refused = true;
        t.r.said[i] = took ? Booked::done : Booked::refused;
        return true;
    };
    for (std::size_t i = 0; i < list.size() && !t.broken; ++i) {  // broken: a list could not be given back. Nothing more is asked of the game then
        const In& one = list[i];
        if (one.owner || one.bucket) {
            Offer offer(t.code(), &t.broken);
            if (!offer.ask(t.query(), one.goods, one.amount, rules[i], one.bucket ? kMoneyRooms : kGoodsRooms)) return t.fault(), t.close();
            t.r.rooms += static_cast<int>(offer.rooms.size());
            std::vector<Share> shares;
            if (one.owner) {
                const Fitting f = roomOf(*one.owner, one.slot, offer.rooms);
                full = full || f.full;
                if (f.full) t.r.said[i] = Booked::full, tellRooms(inv, one, offer.rooms);
                if (f.room >= 0) shares.push_back({static_cast<std::size_t>(f.room), std::min(one.amount, offer.rooms[static_cast<std::size_t>(f.room)].free)});
            } else {
                shares = spread(one.amount, offer.rooms);
                full = full || shares.empty();
                if (shares.empty()) t.r.said[i] = Booked::full;
            }
            for (const Share& s : shares)
                if (!add(i, s.amount, offer, s.room)) return t.close();
            continue;
        }
        for (int64_t piece = 0; piece < one.amount && !t.broken; ++piece) {  // the game counts what is in this transaction only once it is in
            Offer offer(t.code(), &t.broken);
            if (!offer.ask(t.query(), one.goods, 1, 0, kGoodsRooms)) return t.fault(), t.close();
            if (piece == 0) t.r.rooms += static_cast<int>(offer.rooms.size());
            const std::vector<Share> shares = spread(1, offer.rooms);
            if (shares.empty()) {
                t.r.said[i] = Booked::noRoom;
                break;
            }
            if (!add(i, 1, offer, shares[0].room)) return t.close();
            if (t.r.said[i] == Booked::refused) break;  // this good; the others behind it have nothing to do with that
        }
    }
    if (t.broken) t.fault();
    else if (!sum && refused) t.no(Booked::refused, kNotTaken);
    else if (!sum) t.no(full ? Booked::full : Booked::noRoom, full ? kNoSpace : kNoSlot);
    else t.commit(sum);
    if (!t.r.ok()) t.r.each.assign(list.size(), 0);
    return t.close();
}
Result bookInto(uint64_t inv, uint64_t query, uint32_t goods, int64_t count, const Guid& owner, uint32_t slot, uint32_t reason, Kind kind) {
    Transaction t(kind, inv, query);
    if (count < 1 || count > kPiecesInOne || !goods || !slot || owner.none()) return t.no(Booked::notReady, "nothing to book"), t.close();
    if (!t.ready({kUsable.id, kOpen.id, kMakeEntry.id, kAddEntry.id, kDropEntry.id, kCommit.id}) || !t.open(reason)) return t.close();
    alignas(16) const Guid name = owner;
    bool took = false;
    if (!t.in(goods, count, reinterpret_cast<uint64_t>(&name), slot, &took)) return t.close();
    if (took) t.commit(count);
    else t.no(Booked::refused, kNotTaken);
    return t.close();
}
Result bookOut(uint64_t inv, uint64_t query, const std::vector<Out>& list, uint32_t reason, Kind kind) {
    Transaction t(kind, inv, query);
    bool wrong = list.empty() || list.size() > static_cast<std::size_t>(kPiecesInOne);
    for (const Out& o : list) wrong = wrong || o.amount < 1 || !o.goods || o.guid.none();
    if (wrong) return t.no(Booked::notReady, "nothing to book"), t.close();
    if (!t.ready({kUsable.id, kOpen.id, kAddRemoval.id, kCommit.id}) || !t.open(reason)) return t.close();
    int64_t sum = 0;
    for (const Out& o : list) {
        bool took = false;
        if (!t.out(o, &took)) return t.close();
        if (!took) return t.no(Booked::refused, kNotTaken), t.close();
        sum += o.amount;
    }
    t.commit(sum);
    return t.close();
}
Result requestInto(uint32_t goods, int count, const Guid& owner, uint32_t slot, Kind kind) {
    Result r;
    const auto no = [&r](Booked what, const std::string& text) { return r.what = what, r.text = text, r; };
    if (count < 1 || count > kPiecesInOne || !goods || !slot || owner.none()) return no(Booked::notReady, "nothing to book");
    const Answer may = ask(kind, true);
    if (may.outcome != Outcome::done) return no(Booked::notReady, may.text);
    const Access a = seek();
    if (!a.ok) return no(a.outcome == Outcome::notHere ? Booked::notHere : Booked::notReady, a.text);
    if (const std::string why = copyFor(kind); !why.empty()) return no(Booked::notReady, why);
    Code code;
    if (!code.look({kLockTake.id, kLockGive.id, kInventoryById.id, kReasonKnown.id, kNewRequest.id, kFillRequest.id, kThisThread.id, kSubmit.id, kSubmitInside, kDropEntry.id})) return no(Booked::notHere, kOtherCode);
    uint32_t none = 0;
    uint64_t inventories = 0;
    const uint64_t lock = image::place(kRequestLock);
    if (!lock || !noTransaction(&none) || !image::read(image::place(kInventories), inventories) || !image::plausible(inventories)) return no(Booked::notReady, "game value not readable");
    if (!call(code, kLockTake, lock)) return faulted(kind, r), r;
    // Nothing leaves this block early: the lock has to be given back.
    bool broken = false;
    uint32_t number = none;
    Fault what;
    const auto step = [&](bool went) {
        if (!went && !broken) broken = true, what = g_fault;  // the first one is the one to look for
        return went;
    };
    uint64_t inventory = 0;
    uint8_t known = 0;
    r.what = Booked::notReady, r.text = kNoInventory;
    if (step(call(code, kInventoryById, &inventory, inventories, a.id)) && image::plausible(inventory) && step(call(code, kReasonKnown, &known, kReasonDefault)) && known) {
        r.what = Booked::refused, r.text = kNotTaken;
        for (const Guid& name : {owner.turned(), owner}) {  // how the request spells a name is not known; a wrong one is refused
            alignas(16) uint8_t request[0x200] = {}, fields[0x80] = {};
            const int32_t pieces = count;
            std::memcpy(fields, &kReasonDefault, 4), std::memcpy(fields + 0x1C, &goods, 4), std::memcpy(fields + 0x20, &pieces, 4);
            std::memcpy(fields + 0x24, &name, 16), std::memcpy(fields + 0x34, &slot, 4);
            if (!step(call(code, kNewRequest, request))) break;
            if (step(call(code, kFillRequest, fields, request)) && step(call(code, kThisThread))) step(call(code, kSubmit, inventory, &number, request, static_cast<uint8_t>(0)));
            step(call(code, kDropEntry, request));
            if (broken || number != none) break;
        }
    }
    step(call(code, kLockGive, lock));
    if (broken) return g_fault = what, faulted(kind, r), r;
    if (r.what == Booked::notReady) log(put("%s: request not made: inventory %s, the reason 0x%08X %s", headOf(kind), image::plausible(inventory) ? "found" : "not found", kReasonDefault, known ? "known" : image::plausible(inventory) ? "not known to the game" : "not asked"));
    if (number != none) r.what = Booked::done, r.amount = count, r.number = number, r.text.clear(), taken(kind);
    log(put("%s: request 0x%08X x%d into slot 0x%08X: %s, transaction 0x%08X", headOf(kind), goods, count, slot, wordOf(r.what), number));
    return r;
}

// ---- Money, read only -------------------------------------------------------------------------------------------------
int64_t cash() { return kept(kReadCash); }
int64_t account() { return kept(kReadAccount); }
int64_t savings() { return kept(kReadSavings); }
int64_t stash() { return kept(kReadStash); }
int64_t accountAndSavings() { return kept(kReadBoth); }
std::vector<Stack> stacksOf(uint32_t bucket) {
    std::vector<Stack> stacks;
    const Access a = open("Balances");
    const int64_t balance = a.ok ? balanceOf(a, kMoney, bucket) : -1;
    Result why;
    if (balance > 0 && !stacksIn(a, bucket, balance, stacks, &why) && why.what == Booked::fault) ::vhfault::guard(::vhfault::Guard::bank), host::notify(stopped("Bank"));  // bookings are off now
    return stacks;
}
std::string balancesText() {
    const Access a = open("Balances");
    if (!a.ok) return a.text;
    std::string text = "Balances:";
    const struct { const char* name; const Fn<int64_t()>& f; } all[] = {{"Cash", kCashNow}, {"Bank", kBothNow}, {"Stash", kStashNow}, {"Total", kTotalNow}};
    for (const auto& one : all) {
        Code code;
        int64_t value = -1;
        if (text.back() != ':') text += ';';
        if (!code.look({one.f.id})) text += std::string(" ") + one.name + " code differs";
        else if (!call(code, one.f, &value)) text += put(" %s fault 0x%08lX", one.name, g_fault.code);
        else text += std::string(" ") + one.name + " " + dollars(value);
    }
    host::logForNotify(text);
    return text;
}
std::string walletText() {
    const Access a = open("Wallet");
    if (!a.ok) return a.text;
    const int64_t balance = balanceOf(a, kMoney, kWallet);
    if (balance < 0) return "Wallet: balance not readable (code differs or the call faulted)";
    const std::string text = "Wallet balance: " + dollars(balance);
    host::logForNotify(text);
    return text;
}

// ---- The wallet -------------------------------------------------------------------------------------------------------
namespace {

void watchFor(Kind kind, bool mod, int64_t asked, int64_t before, int64_t change, int64_t other) {
    const uint64_t t = now();
    g.check = {true, mod, false, kind, host::bodyWho(), asked, {before, change, other, before}, t, t + 200};
}
bool runs(Kind kind) { return g.check.on && g.check.kind == kind && g.check.who == g.who && !g.check.seen; }  // a booking of yours, not in the balance yet
int64_t walletSoon() {  // what it holds once the running booking is through
    return runs(Kind::wallet) ? g.check.watch.before + g.check.watch.amount : getter(kCashNow);
}
Answer walletNow(int64_t change, bool mod) {
    const Answer no = ask(Kind::wallet, false);
    if (no.outcome != Outcome::done) return headed("Wallet", no);
    const Access a = open("Wallet");
    if (!a.ok) return {a.outcome, 0, a.text};
    const int64_t before = balanceOf(a, kMoney, kWallet);
    const Allowed move = walletMove(change, before, getter(kCashNow));
    if (!move.ok()) return {move.outcome, 0, move.text};
    const int64_t other = getter(kBothNow);
    const bool in = change > 0;
    uint8_t flag = 0;
    const Result r = in ? payIn(a, kMoney, move.amount, Kind::wallet, false, &flag) : payOut(a, kMoney, move.amount, Kind::wallet);
    log(put("wallet %s%s: asked $%lld, before $%lld, booked $%lld, transaction 0x%08X: %s", in ? "in" : "out", mod ? " for a mod" : "", ll(in ? change : -change), ll(before), ll(r.amount), r.number, wordOf(r.what)));
    if (!r.ok()) return {outcomeOf(r.what), 0, "Wallet: " + r.text};
    watchFor(Kind::wallet, mod, in ? change : -change, before, in ? r.amount : -r.amount, other);
    if (in) return {Outcome::done, r.amount, put("Wallet: added $%lld cash via inventory (txn 0x%08X, flag %u; balance was $%lld, read back in 1.5 s)", ll(r.amount), r.number, static_cast<unsigned>(flag), ll(before))};
    return {Outcome::done, r.amount, put("Wallet: took $%lld (transaction 0x%08X; balance was $%lld, read back in 1.5 s)", ll(r.amount), r.number, ll(before))};
}
// What the player has to know although a mod asked: its answer may never reach the screen.
void tellPlayer(const Answer& a, const char* who) {
    if (a.outcome == Outcome::fault) return ::vhfault::guard(::vhfault::Guard::bank), host::notify(stopped(who));
    const std::string& why = g.copy.why;  // no copy of the saves, no bookings: once for each reason
    if (why.empty() || g.copy.told == why || a.text.size() < why.size() || a.text.compare(a.text.size() - why.size(), why.size(), why) != 0) return;
    g.copy.told = why;
    host::notify(a.text);
}
void tickWallet(Waiting& w, bool yours, uint64_t t) {
    if (w.wallet.list.empty() || (yours && t < w.walletNext)) return;
    std::string why = "it was not its turn in time";
    bool told = false;
    int64_t came = 0;
    const size_t before = w.wallet.list.size();
    const int64_t lost = w.wallet.tick(t, [&](int64_t change) {
        if (!yours) return why = "its person was not played", 0;
        const Answer a = walletNow(change, true);
        if (a.ok()) {
            came = change > 0 ? a.amount : -a.amount;
            if (change > a.amount) host::notify("Wallet: " + dollars(a.amount) + " of " + dollars(change) + " paid in - more does not fit into the wallet");  // the mod was told all of it
            return 1;
        }
        why = a.text, told = a.outcome == Outcome::fault;
        tellPlayer(a, "Wallet");
        if (a.outcome == Outcome::unreadable || a.outcome == Outcome::failed) return w.walletNext = now() + 1000, 0;
        return a.outcome == Outcome::busy ? 0 : -1;
    });
    if (w.wallet.list.size() < before) {
        const uint32_t ticket = w.walletTickets.front();
        w.walletTickets.pop_front();
        settle(ticket, came);
    }
    if (!lost) return;
    log(put("a mod's booking of $%lld was given up: ", ll(lost)) + why);
    if (lost > 0 && !told) host::notify("Wallet: " + dollars(lost) + " could not be paid in (see the VINCOHook log)");
}

}  // namespace

Answer wallet(int64_t change) {
    const Answer a = walletNow(change, false);
    if (a.ok()) host::logForNotify(a.text);
    return a;
}
int64_t cashWithWaiting() {
    if (!onScriptThread()) return kept(kReadCash);
    const Waiting* const w = forYou();
    const int64_t soon = runs(Kind::wallet) ? walletSoon() : kept(kReadCash);
    return soon < 0 ? -1 : w ? w->wallet.after(soon) : soon;
}
Answer walletForMod(int64_t change, int64_t mostIn, uint32_t ticket) {
    if (!change) return {Outcome::nothing, 0, "Wallet: amount must be above $0"};
    if (change > std::min(mostIn, kWalletLimit)) return {Outcome::refused, 0, "Wallet: a mod may pay in at most " + dollars(std::min(mostIn, kWalletLimit)) + " at a time"};
    if (change < -kWalletLimit) return {Outcome::refused, 0, "Wallet: an amount from $1 to $20,000"};
    const auto said = [change](Outcome outcome, int64_t amount) { return Answer{outcome, amount, "Wallet: " + dollars(amount) + (change > 0 ? " added" : " taken")}; };
    Waiting* const w = forYou();
    if (!w) return nobodyYet(Kind::wallet, "Wallet");
    if (w->wallet.list.empty()) {
        const Answer a = walletNow(change, true);
        if (a.ok()) return said(Outcome::done, a.amount);
        tellPlayer(a, "Wallet");
        if (a.outcome != Outcome::busy && a.outcome != Outcome::unreadable) return a;
    } else if (const Answer a = ask(Kind::wallet, false); a.outcome == Outcome::refused) return headed("Wallet", a);
    const bool crowded = w->wallet.list.size() >= vhqueue::kMost, yours = numbersAreYours() && !withoutNumber();
    const int64_t soon = yours ? walletSoon() : 0;
    // During a load nobody knows what the wallet will hold: money out waits, and whether it is there is asked when its turn comes.
    const bool known = yours && (soon >= 0 || !badMoment(kCashNow.id));
    const std::string why = !known && change < 0 ? w->wallet.wait(change, now()) : w->wallet.add(change, known ? soon : 0, now());
    if (!why.empty()) return {crowded ? Outcome::busy : Outcome::refused, 0, why};
    w->walletTickets.push_back(ticket);
    return said(Outcome::waiting, change < 0 ? -change : change);
}

// ---- The account ------------------------------------------------------------------------------------------------------
namespace {

Answer accountNow(int64_t change, bool mod) {
    const Answer no = ask(Kind::account, false);
    if (no.outcome != Outcome::done) return headed("Bank", no);
    const Access a = open("Bank");
    if (!a.ok) return {a.outcome, 0, a.text};
    const bool in = change > 0;
    const int64_t asked = in ? change : -change, alone = balanceOf(a, kMoney, kAccount), saved = balanceOf(a, kMoney, kSavings), both = getter(kBothNow), other = getter(kCashNow);
    const AccountRead read = accountHolds(alone, saved, both);
    if (read.holds >= 0 && !read.agree) log(put("the account reads differ: account $%lld, savings $%lld, both $%lld - the larger number counts", ll(alone), ll(saved), ll(both)));
    Result r;
    std::vector<Stack> stacks;
    std::vector<Take> takes;
    if (in) {
        const Allowed move = accountIn(asked, read.holds);
        if (!move.ok()) return {move.outcome, 0, move.text};
        r = bookIn(a.inv, a.query, {In{kMoney, move.amount, kAccount, nullptr, 0}}, kReasonIn, Kind::account);
    } else {
        if (read.holds < 0) return {Outcome::unreadable, 0, "Bank: account not readable right now - nothing changed"};
        if (stacksIn(a, kAccount, alone, stacks, &r)) {
            const Allowed move = accountOut(asked, alone, stacks);
            if (!move.ok()) return {move.outcome, 0, move.text};
            takes = takeFrom(stacks, move.amount);
            std::vector<Out> list;
            for (const Take& t : takes) list.push_back({stacks[t.stack].guid, kMoney, t.amount});
            r = bookOut(a.inv, a.query, list, kReasonOut, Kind::account);
        }
    }
    log(put("account %s%s: asked $%lld, before $%lld (account $%lld, savings $%lld), %d %s, booked $%lld, transaction 0x%08X: %s", in ? "in" : "out", mod ? " for a mod" : "", ll(asked), ll(both), ll(alone),
            ll(saved), in ? r.rooms : static_cast<int>(stacks.size()), in ? "rooms" : "stacks", ll(r.amount), r.number, wordOf(r.what)));
    if (!r.ok()) {
        const char* const text = r.what == Booked::full || r.what == Booked::noRoom ? "the account is full for now - its limit grows with the story; nothing changed"
                                 : r.what == Booked::refused ? in ? "the game did not take the deposit - nothing changed" : "the game did not take the booking - nothing changed" : r.text.c_str();
        return {outcomeOf(r.what), 0, std::string("Bank: ") + text};
    }
    watchFor(Kind::account, mod, asked, both, in ? r.amount : -r.amount, other);
    g.waits[g.check.who].past.booked(both, g.check.watch.amount, now());
    if (mod) return {Outcome::done, r.amount, "Bank: " + dollars(r.amount) + (in ? " paid in" : " taken out")};
    return {Outcome::done, r.amount, "Bank: deposit handed to the game - checking the balance..."};
}
// What a mod pays into the account while another booking runs. w: what waits for the person you are.
void tickAccount(Waiting& w, uint64_t t) {
    BankLater& later = w.account;
    if (!later.amount || t < later.next) return;
    if (ask(Kind::account, false).outcome == Outcome::busy) {
        if (!g.check.on && !g.gate.shut(t)) w.accountSince = 0;  // a load, a save: not its turn after all
        return;
    }
    const int64_t amount = later.amount, holds = getter(kBothNow);
    const auto tooLate = [&] {  // its turn has come and it cannot be booked. Not for ever: until it is gone no mod can use the account
        if (!w.accountSince) w.accountSince = t;
        return t - w.accountSince >= kPatience;
    };
    const auto giveUp = [&](int64_t lost) {
        later.paid();
        log(put("$%lld for the account of a mod: given up", ll(lost)));
        host::notify("Bank: " + dollars(lost) + " could not be paid in (see the VINCOHook log)");
        settle(w.accountTicket, w.accountBack);
    };
    w.past.read(holds, t);
    if (!w.past.openBefore()) later.below = 0;  // what was taken has left: money earned since says nothing about it
    const BankLater::Step step = later.step(t, later.who, w.past.forLater(holds));
    if (step != BankLater::PAY && step != BankLater::DROP) {
        if (holds < 0 && tooLate()) giveUp(amount);
        return;
    }
    later.paid();
    // It may be the money that was taken out a moment ago. What of that never left, or came back with a save, is not paid in on top.
    const int64_t still = step == BankLater::DROP || w.accountLoaded ? std::min(amount, w.past.stillThere()) : 0, rest = amount - still;
    // For whoever keeps a book: what never left the account is back with this. What came back with a save was never taken in that save.
    if (!w.accountLoaded) w.accountBack += still;
    w.accountLoaded = false;
    if (still) {
        w.past.settled(still);
        log(put("$%lld of $%lld for the account of a mod: money that was taken out never left the account, or came back with a save - nothing to give back", ll(still), ll(amount)));
        host::notify("Bank: " + dollars(still) + " of " + dollars(amount) + " not paid in - money that a mod had taken out is still in the account");  // the mod was told all of it
        if (!rest) return settle(w.accountTicket, w.accountBack);
    }
    const Answer a = accountNow(rest, true);
    if (a.ok()) {
        settle(w.accountTicket, w.accountBack + a.amount);
        if (a.amount < rest) host::notify("Bank: " + dollars(a.amount) + " of " + dollars(rest) + " paid in - more does not fit into the account for now");
        return;
    }
    tellPlayer(a, "Bank");
    if (w.accountSaid != a.text) w.accountSaid = a.text, log(put("$%lld for the account of a mod: ", ll(rest)) + a.text);
    if (a.outcome == Outcome::fault) return settle(w.accountTicket, w.accountBack);
    const bool again = a.outcome == Outcome::busy || a.outcome == Outcome::unreadable || a.outcome == Outcome::failed;
    if (!again || tooLate()) return giveUp(rest);
    later.amount = rest, later.below = 0;                      // the next second, then
    if (a.outcome == Outcome::failed) later.next = t + 10000;  // the game said no: not every second
}
// A load may bring a save in which the money that a mod took never left (see Past). A mere change of the character does not.
void lookForLoad() {
    if (std::none_of(std::begin(g.waits), std::end(g.waits), [](const Waiting& w) { return w.account.amount || w.past.any(); })) return;
    const bool screen = loadScreen();
    if (!screen && (host::me().valid() || switching())) return;
    for (Waiting& w : g.waits) {
        w.past.load(screen);
        if (w.account.amount) w.accountLoaded = true, w.accountSince = 0;
    }
}
void tickPast(Waiting& w, bool yours, uint64_t t) {
    if (!w.past.any()) return;
    if (!yours) w.past.away();
    else {
        if (t < g.pastNext && !w.past.leaves(t)) return;
        if (host::bodyWho() < 0 || !steady()) return w.past.away();  // during a load nothing is forgotten, however long it takes
        g.pastNext = t + kFresh;
        w.past.read(getter(kBothNow), t);
    }
    if (!w.account.amount) w.past.expire(t);  // nor while somebody waits to give something back
}

}  // namespace

Answer accountIn(int64_t amount) {
    if (amount < 1) return {Outcome::refused, 0, "Bank: an amount up to $2,000,000"};
    return accountNow(std::min(amount, kAccountLimit), false);
}
Answer accountForMod(int64_t change, uint32_t ticket) {
    if (!change || change > kAccountLimit || change < -kAccountLimit) return {Outcome::refused, 0, "Bank: an amount up to $2,000,000"};
    const Answer no = ask(Kind::account, false);
    if (no.outcome == Outcome::refused) return headed("Bank", no);
    Waiting* const w = forYou();
    if (!w) return nobodyYet(Kind::account, "Bank");
    if (w->account.amount) return {Outcome::busy, 0, "Bank: the last booking is still being processed"};
    const int64_t open = w->past.openBefore();  // money that was taken out and has not left yet, however long ago that was
    if (no.outcome == Outcome::busy || (change > 0 && open)) {
        if (change < 0) return headed("Bank", no);
        w->account.hold(change, open, g.who, now());  // and not before the way is free: tickAccount
        w->accountTicket = ticket, w->accountBack = 0;
        w->accountLoaded = false, w->accountSince = 0, w->accountSaid.clear();
        lookForLoad();
        log(put("$%lld for the account of a mod waits for its turn", ll(change)));
        return {Outcome::waiting, change, "Bank: " + dollars(change) + " paid in"};
    }
    const Answer a = accountNow(change, true);
    tellPlayer(a, "Bank");
    return a;
}

// ---- Goods ------------------------------------------------------------------------------------------------------------
namespace {

Batch* batchOf(int id) {
    for (Batch& b : g.batches)
        if (b.id == id) return &b;
    return nullptr;
}
void report(const Batch& b) {
    log(put("goods %s%s, %d asked, %lld booked, %lld seen: ", b.out ? "out" : "in", b.mod ? " for a mod" : "", b.asked, ll(b.booked), ll(b.gained)) + b.what + (b.reason.empty() ? "" : " (" + b.reason + ")"));
    const auto missing = [&b] {
        if (b.booked < b.asked && !g.off[static_cast<int>(Kind::goods)]) host::notify("Items: " + std::to_string(b.asked - b.booked) + " of " + std::to_string(b.asked) + " could not be given (see the VINCOHook log)");
    };
    if (b.mod || b.out) {  // the mod was told that it comes, and somebody may have paid for it
        if (b.waited && !b.out) missing();
        return;
    }
    if (b.gone) return missing();  // how many are there nobody can say, but those that never came are known
    if (!b.booked && !b.reason.empty() && b.reason != kNoSlot && b.reason != kNoSpace) {
        if (!g.off[static_cast<int>(Kind::goods)]) host::notify("Give items: " + b.reason);  // a fault was told already
        return;
    }
    if (!b.booked) return host::notify(b.what + ": the game has no place for it (" + (b.reason.empty() ? kNoSlot : b.reason) + ")");
    if (b.unread) return host::notify(b.what + ": " + std::to_string(b.booked) + " booked, but the count cannot be read right now - look into your bag in the game");
    if (b.orders > 1) return host::notify(b.what + ": " + std::to_string(b.gained) + " of " + std::to_string(b.asked) + " are yours now");
    if (b.gained > 0) return host::notify(b.what + ": you have " + std::to_string(b.have) + " now");
    host::notify(b.what + ": the count did not change (the game may keep only one, or refused it)");
}
void closeBatches() {  // those with nothing left to book and nothing left to read
    for (std::size_t i = 0; i < g.batches.size();) {
        const int id = g.batches[i].id;
        bool open = false;
        for (const Waiting& w : g.waits)
            for (const Order& o : w.goods.list) open = open || o.batch == id;
        for (const Look& l : g.looks) open = open || l.batch == id;
        if (open) { ++i; continue; }
        const Batch b = g.batches[i];
        g.batches.erase(g.batches.begin() + static_cast<std::ptrdiff_t>(i));
        report(b);
    }
}
void clearDone(GoodsLine& line, uint64_t t) {  // orders with nothing left
    auto& list = line.list;
    for (std::size_t i = list.size(); i-- > 1;)
        if (!list[i].left) list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
    if (!list.empty() && !list.front().left) line.drop(t);
}
// The first order ends, with all that was asked for in the same click. What others asked for has a turn of its own, also when it would
// have shared the transaction.
void endFirst(GoodsLine& line, const std::string& reason, uint64_t t) {
    const int id = line.list.front().batch;
    if (Batch* const b = batchOf(id)) b->reason = reason;
    for (Order& o : line.list)
        if (o.batch == id) o.left = 0;
    clearDone(line, t);
}
// The next transaction of the goods that wait. The answer is about this one only; Outcome::nothing: none waits.
// yours: they wait for the person you are; the others are only put off.
Answer goodsNow(GoodsLine& line, bool yours) {
    const uint64_t t = now();
    const std::vector<Piece> pieces = line.next();
    if (pieces.empty()) return {};
    const Order first = line.list.front();
    const bool out = first.wish.count < 0;
    const auto notYet = [&](const Answer& a) {  // put off, but not for ever
        if (line.impatient(t)) endFirst(line, a.text == kInAMoment || a.text == kStillBusy ? kNotInTime : a.text, t);
        return headed("Items", a);
    };
    const Answer no = yours ? ask(Kind::goods, false) : Answer{Outcome::busy, 0, kInAMoment};
    if (no.outcome == Outcome::busy) return notYet(no);
    if (no.outcome != Outcome::done) return endFirst(line, no.text, t), headed("Items", no);
    const Access a = open("Items");
    if (!a.ok && first.mod && a.outcome == Outcome::unreadable) return notYet({Outcome::busy, 0, kNoInventory});
    if (!a.ok) return endFirst(line, kNoInventory, t), Answer{a.outcome, 0, a.text};
    std::vector<int> before;
    for (const Piece& p : pieces) before.push_back(bag::count(line.list[p.order].wish.goods));
    Result r;
    if (out) {
        if (before[0] < 0 && first.mod) return notYet({Outcome::busy, 0, kNoInventory});
        if (before[0] < pieces[0].count) return endFirst(line, "not there", t), Answer{before[0] < 0 ? Outcome::unreadable : Outcome::refused, 0, "Items: not there"};
        if (line.leaving.left(first.wish.goods, before[0], t) < pieces[0].count) return notYet({Outcome::busy, 0, kStillBusy});  // some are on their way out: soon it shows whether enough stay
        r = payOut(a, first.wish.goods, pieces[0].count, Kind::goods);
        r.each.assign(1, r.amount), r.said.assign(1, r.what);
        if (r.ok()) line.leaving.booked(first.wish.goods, before[0], r.amount, t);
    } else {
        std::vector<In> list;
        for (const Piece& p : pieces) list.push_back({line.list[p.order].wish.goods, p.count, 0, nullptr, 0});
        r = bookIn(a.inv, a.query, list, kReasonIn, Kind::goods);
    }
    for (std::size_t i = 0; i < pieces.size(); ++i)
        log(put("goods %s: asked 0x%08X x%d, before %d, %d rooms, booked %lld, transaction 0x%08X: %s", out ? "out" : "in", line.list[pieces[i].order].wish.goods, pieces[i].count, before[i], r.rooms,
                r.ok() ? ll(r.each[i]) : 0ll, r.number, wordOf(r.ok() && !r.each[i] ? r.said[i] : r.what)));
    if (r.what == Booked::notReady) return notYet({Outcome::busy, 0, r.text});
    if (r.what == Booked::refused && r.whole && pieces.size() > 1) {  // which of them it was nobody knows: each for itself then, so the others still come
        for (const Piece& p : pieces) line.list[p.order].alone = true;
        return notYet({Outcome::busy, 0, r.text});
    }
    const bool each = !r.whole && r.said.size() == pieces.size() && (r.what == Booked::done || r.what == Booked::refused);  // the game answered for every good
    const auto whyNot = [&](std::size_t i) -> std::string { return !each ? r.text : r.said[i] == Booked::refused ? kNotTaken : kNoSlot; };
    if (!r.ok()) {
        for (std::size_t i = 0; i < pieces.size(); ++i)
            if (Batch* const b = batchOf(line.list[pieces[i].order].batch); b && b->reason != kNotTaken) b->reason = whyNot(i);
        for (const Piece& p : pieces) line.list[p.order].left = 0;
        return clearDone(line, t), Answer{outcomeOf(r.what), 0, "Items: " + r.text};
    }
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        Order& o = line.list[pieces[i].order];
        const int went = static_cast<int>(r.each[i]);
        if (Batch* const b = batchOf(o.batch)) {
            b->booked += went;
            if (went < pieces[i].count) b->reason = whyNot(i);
        }
        if (went) g.looks.push_back({o.batch, o.wish.goods, before[i], out ? -r.each[i] : r.each[i]});
        o.left = went < pieces[i].count ? 0 : o.left - went;  // what does not fit now does not fit in a second either
    }
    g.looksWho = g.who, g.looksDue = t + timesOf(Kind::goods).least;
    clearDone(line, t);
    return {Outcome::done, r.amount, {}};
}
void tickLooks(uint64_t t) {
    if (g.looks.empty() || t < g.looksDue) return;
    const bool gone = loading() || host::bodyWho() != g.looksWho;  // another bag: its numbers say nothing about this booking
    if (gone) log("goods: not counted, a load or another character came in between");
    for (const Look& l : g.looks) {
        Batch* const b = batchOf(l.batch);
        if (gone) {
            if (b) b->gone = true;
            continue;
        }
        const int have = bag::count(l.goods);
        log(put("goods: 0x%08X after 1.2 s: %d (before %d, booked %+lld)", l.goods, have, l.before, ll(l.change)));
        if (!b) continue;
        b->have = have;
        if (have < 0) b->unread = true;
        else if (l.before < 0) b->gained += std::min<int64_t>(have, std::max<int64_t>(0, l.change));  // no more can be said without the old count
        else b->gained += l.change < 0 ? std::max(0, l.before - have) : std::max(0, have - l.before);
    }
    g.looks.clear();
}
void tickLeaving(Leaving& leaving, bool yours, uint64_t t) {
    if (!leaving.any()) return;
    if (loadScreen()) leaving = {};  // another save: its count is right
    else if (yours && numbersAreYours()) leaving.look(&bag::count, t);
}
void tickGoods(GoodsLine& line, bool yours) {
    if (g.looks.empty() && !line.list.empty()) tellPlayer(goodsNow(line, yours), "Items");
}
int addOrders(GoodsLine& line, const std::vector<Wish>& list, const std::string& what, bool mod) {  // the number of the batch
    Batch b;
    b.id = g.nextBatch++, b.what = what, b.mod = mod, b.orders = static_cast<int>(list.size()), b.out = !list.empty() && list[0].count < 0;
    for (const Wish& w : list) {
        b.asked += w.count < 0 ? -w.count : w.count;
        line.add(w, b.id, mod, now());
    }
    g.batches.push_back(b);
    return b.id;
}
// Is there any place for one of these? Only looks. done: there is, or it cannot be asked now; refused: none; fault: as after every fault.
Answer placeFor(uint32_t goods) {
    const Answer yes{Outcome::done, 0, {}};
    if (!numbersAreYours() || !quietMoment()) return yes;
    const Access a = open("Items");
    Code code;
    uint32_t first = 0, usable = 0;
    uint64_t second = 0;
    if (!a.ok || !code.look({kUsable.id, kFindRoom.id, kHeapFree.id}) || !image::read(a.inv + 0x0C, first) || !image::read(a.inv + 0x10, second)) return yes;
    bool broken = !call(code, kUsable, &usable, first, second), any = false;
    if (!broken && !usable) return yes;
    if (!broken) {
        Offer offer(code, &broken);
        if (!offer.ask(a.query, goods, 1, 0, kGoodsRooms)) broken = true;
        any = !spread(1, offer.rooms).empty();
    }
    if (!broken) return any ? yes : Answer{Outcome::refused, 0, "Items: no slot for it"};
    Result r;
    faulted(Kind::goods, r);
    return {Outcome::fault, 0, "Items: " + r.text};
}
// One order of goods for a mod or for the menu's tests: now when it can be, else in its turn.
Answer move(uint32_t goods, int count, int most, bool mod) {
    const Answer no = ask(Kind::goods, false);
    if (no.outcome != Outcome::done && no.outcome != Outcome::busy) return headed("Items", no);
    Waiting* const w = forYou();
    if (!w) return nobodyYet(Kind::goods, "Items");
    GoodsLine& line = w->goods;
    const bool out = count < 0, known = numbersAreYours();
    const int have = !out ? 0 : known ? bag::count(goods) : kPiecesPerClick;  // during a load: asked when its turn comes
    const Allowed m = goodsMove(count, out && known && have >= 0 ? line.left(goods, have, now()) : have, most);
    if (!m.ok() || !goods) return {goods ? m.outcome : Outcome::refused, 0, goods ? m.text : "Items: not there"};
    const bool wait = no.outcome == Outcome::busy || !line.list.empty();
    if (wait && !line.room(mod, 1)) return {Outcome::busy, 0, "Items: too many bookings are waiting - try again in a few seconds"};
    if (wait && !out)
        if (const Answer place = placeFor(goods); place.outcome != Outcome::done) return tellPlayer(place, "Items"), place;
    const std::string name = put("0x%08X", goods);
    const int batch = addOrders(line, {{goods, count, name}}, name, mod);
    const Answer a = wait ? Answer{Outcome::busy, 0, {}} : goodsNow(line, true);
    tellPlayer(a, "Items");
    const int asked = out ? -count : count;
    if (a.ok()) return {Outcome::done, a.amount, "Items: ok - " + name + put(out ? " x%lld taken" : " x%lld given", ll(a.amount))};
    if (a.outcome != Outcome::busy) return a;
    if (Batch* const b = batchOf(batch)) b->waited = true;
    return {Outcome::waiting, asked, "Items: ok - " + name + put(" x%d waits for its turn", asked)};
}

}  // namespace

int count(uint32_t goods) { return bag::count(goods); }
Answer giveSoon(const std::vector<Wish>& list, const std::string& what) {
    for (const Wish& wish : list)
        if (!wish.goods || wish.count < 1 || wish.count > kPiecesPerClick) return {Outcome::refused, 0, "Give items: 1 to 100 at a time"};
    if (list.empty()) return {Outcome::nothing, 0, {}};
    if (const Answer no = ask(Kind::goods, false); no.outcome != Outcome::done && no.outcome != Outcome::busy) return headed("Give items", no);
    Waiting* const w = forYou();
    if (!w) return nobodyYet(Kind::goods, "Give items");
    GoodsLine& line = w->goods;
    if (!line.room(false, list.size())) return {Outcome::busy, 0, "Give items: too many bookings are waiting - try again in a few seconds"};
    const bool wait = !line.list.empty();
    int asked = 0;
    for (const Wish& wish : list) asked += wish.count;
    addOrders(line, list, what, false);
    const Answer a = wait ? Answer{Outcome::busy, 0, {}} : goodsNow(line, true);
    if (a.ok()) return {Outcome::done, a.amount, "Give items: " + what + " x" + std::to_string(a.amount) + " booked"};
    if (a.outcome == Outcome::busy) return {Outcome::waiting, asked, "Give items: " + what + " x" + std::to_string(asked) + " requested"};
    if (a.outcome == Outcome::fault) return ::vhfault::guard(::vhfault::Guard::bank), Answer{a.outcome, 0, stopped("Give items")};
    return {a.outcome, 0, {}};  // the next tick says why, with the name
}
Answer give(uint32_t goods, int count, const std::string& name) {
    if (const Answer no = ask(Kind::goods, false); no.outcome != Outcome::done) return headed("Give items", no);
    if (const Waiting* const w = forYou(); !w || !w->goods.list.empty()) return headed("Give items", {Outcome::busy, 0, kStillBusy});
    return giveSoon({{goods, count, name}}, name);
}
Answer takeGoods(uint32_t goods, int count) { return count < 1 ? Answer{Outcome::refused, 0, "Items: nothing to do"} : move(goods, -std::min(count, kPiecesPerClick + 1), kPiecesPerClick, false); }
Answer moveGoods(uint32_t goods, int count) { return move(goods, count, kPiecesForMod, true); }
Answer wardrobeIn(uint32_t goods) {
    if (!goods) return {};
    const Answer no = ask(Kind::wardrobe, true);
    if (no.outcome != Outcome::done) return headed("Wardrobe", no);
    const Access a = open("Wardrobe");
    if (!a.ok) return {a.outcome, 0, a.text};
    uint8_t flag = 0;
    const Result r = payIn(a, goods, 1, Kind::wardrobe, true, &flag);
    log(put("wardrobe in: 0x%08X, transaction 0x%08X: %s", goods, r.number, wordOf(r.what)));
    return {outcomeOf(r.what), r.amount, r.text.empty() ? std::string() : "Wardrobe: " + r.text};
}

// ---- Every tick -------------------------------------------------------------------------------------------------------
namespace {

void tickCheck(uint64_t t) {
    Check& c = g.check;
    if (!c.on || t < c.next) return;
    c.next = t + 200;
    const char* const word = c.kind == Kind::wallet ? "wallet" : "account";
    if (loading() || host::bodyWho() != c.who) {  // another save or another purse: the old number says nothing any more
        c.on = false;
        return log(put("%s: not read back, a load or another character came in between", word));
    }
    const bool isWallet = c.kind == Kind::wallet;
    const Access a = open(headOf(c.kind));
    const int64_t cash = a.ok ? getter(kCashNow) : -1, both = a.ok ? getter(kBothNow) : -1, purse = isWallet && a.ok ? balanceOf(a, kMoney, kWallet) : both;
    if (!c.seen && c.watch.look(purse, isWallet ? both : cash)) {
        c.seen = true;
        g.gate.seen();
        forget();  // from now on the purse itself says it, so no number from before may be given out any more
        if (!isWallet && c.watch.amount < 0) g.waits[c.who].past.seen();
    }
    const uint64_t took = t - c.began;
    const Times times = timesOf(c.kind);
    if (took < times.most && (!c.seen || (isWallet && (took < times.least || purse < 0 || cash < 0)))) return;
    c.on = false;
    forget();
    const int64_t change = c.watch.amount, before = c.watch.before;
    log(put("%s: after %.1f s the balance reads $%lld (before $%lld, booked %+lld): %s", word, static_cast<double>(took) / 1000.0, ll(purse), ll(before), ll(change), c.seen ? "seen" : "NOT SEEN"));
    if (isWallet) {
        if (purse < 0 || cash < 0) return host::notify("Wallet: balance not readable after the booking - check the wallet in game");
        return host::notify(put("Wallet: balance now $%lld (game getter $%lld; was $%lld, %s$%lld requested)%s", ll(purse), ll(cash), ll(before), change < 0 ? "-" : "+", ll(change < 0 ? -change : change),
                                c.seen ? " - booked" : " - check the wallet in game"));
    }
    if (c.mod && c.seen) return;
    if (purse < 0) return host::notify("Bank: balance not readable after the booking - check the bank app before you save");
    if (c.seen)
        return host::notify(put("Bank: $%lld -> $%lld - booked by the game%s. Save the game to keep it.", ll(before), ll(purse), change < c.asked ? " (only what still fitted into the account)" : ""));
    if (change < 0) return host::notify(put("Bank: the game took $%lld out, but the balance reads $%lld (was $%lld) - check the bank app before you save", ll(-change), ll(purse), ll(before)));
    host::notify(put("Bank: the game took $%lld, but the balance reads $%lld (was $%lld) - check the bank app before you save", ll(change), ll(purse), ll(before)));
}

}  // namespace

void tick() {
    if (!onScriptThread()) return;
    const uint64_t t = now();
    tickFaults();
    tickCheck(t);
    lookForLoad();
    Waiting* const you = forYou();
    for (Waiting& w : g.waits) {
        tickPast(w, &w == you, t);
        if (g_modsHeld) {  // held back by the menu: that is no time in which the game could not book it, so its patience begins afterwards
            if (!w.wallet.list.empty()) w.wallet.firstAt = t;
            w.accountSince = 0;
            continue;
        }
        if (&w == you) tickAccount(w, t);
        else w.accountSince = 0;
        tickWallet(w, &w == you, t);
    }
    tickLooks(t);
    for (Waiting& w : g.waits) tickLeaving(w.goods.leaving, &w == you, t), tickGoods(w.goods, &w == you);
    closeBatches();
    refresh(t);
}
bool busy() {  // what waits for the other character is in nobody's way
    const Waiting* const w = forYou();
    return g.check.on || g.gate.shut(now()) || !g.looks.empty() || (w && w->any());
}
void startAnew(Finder finder, Clock clock) {
    g = State{};
    g.finder = finder, g.clock = clock;
    for (Kept& k : g_kept) k.value = -1, k.at = 0, k.wanted = 0;
    bag::startAnew();
}

}  // namespace vinco::ledger
