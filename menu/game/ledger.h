// The one place that books money and goods into the game's inventory, for the menu, for mods, for weapon parts, clothes and the garage.
//
// Everything runs on the script thread. Every booking goes the same way, and each step can only stop it: build, your own body, no load
// or save under way, no other booking under way, a copy of the saves (once a session), the game's code compared byte by byte right before
// it is called, every call guarded. After a fault in the game's code that kind of booking stays off for the session.
// The number inside a stack is never written: the game would show the money and refuse to take it until the save is loaded again.
//
// What a mod asks for and cannot be done now waits: during another booking, while the game saves, loads or changes the character. It waits for
// the person it was asked for and is in nobody else's way. Wallet and goods: 20 seconds, counted from when it is the next one. An amount into
// the account: until its person is played, then 20 seconds from the first try; and less what mods took out a moment ago when that money never
// left, or came back with the save that was loaded meanwhile. What is given up, or fits only in part, is told to the player, because the mod
// was told that it comes. What was taken out of the bag is gone for everybody who asks, also while the game still counts it.
//
// Two layers. Menu and mods use wallet(), accountIn(), give() ...: they check amounts, wait for their turn and read back what happened.
// Code that knows where a thing belongs (parts, garage) uses open(), bookIn(), bookOut(), bookInto(): the rules of the module hold there as
// well, only the amounts are the caller's.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include "ledger_rules.h"

namespace vinco::ledger {

// ---- Money, read only -------------------------------------------------------------------------------------------------
// Dollars; -1 = cannot be read. Asked for at most four times a second, and at once after a booking; so they may be called every frame, and
// from another thread they answer what was read last.
int64_t cash();               // the wallet
int64_t account();
int64_t savings();
int64_t stash();
int64_t accountAndSavings();  // what the game's own bank app shows
int64_t cashWithWaiting();    // the wallet with what is on its way for the person you are, for mods: so nobody spends it twice
std::vector<Stack> stacksOf(uint32_t bucket);  // where the money of this purse lies, at most 16; read anew each time
std::string balancesText();   // "Balances: Cash $1; Bank $2; Stash $3; Total $6", also into the log
std::string walletText();     // "Wallet balance: $1"

// ---- For the menu -----------------------------------------------------------------------------------------------------
// The answer comes at once: taken by the game, or why not. What the balance says afterwards comes later as a notification.
Answer wallet(int64_t change);      // above 0 in, below 0 out
Answer accountIn(int64_t dollars);  // the question "really?" is the menu's
Answer give(uint32_t goods, int count, const std::string& name);     // 1 to 100; refused while another booking is under way
Answer giveSoon(const std::vector<Wish>& list, const std::string& what);  // several goods, or one that may wait for its turn
Answer takeGoods(uint32_t goods, int count);                         // 1 to 100 out of the bag; may wait
Answer wardrobeIn(uint32_t goods);  // one piece of clothing; a list may follow piece by piece

// ---- For mods: what cannot be done now waits for its turn --------------------------------------------------------------
// TICKET above 0: when the answer is "waiting", setSettled's function hears once what really came of it, with its sign; 0: it was given up.
Answer walletForMod(int64_t change, int64_t mostIn = kModCashIn, uint32_t ticket = 0);
Answer accountForMod(int64_t change, uint32_t ticket = 0);  // money in may wait, money out may not
Answer moveGoods(uint32_t goods, int count);    // -10 to 10

int count(uint32_t goods);  // how many of these the game counts now, -1: cannot be read. A booking of a moment ago may not show in it yet
bool busy();                // a booking is under way or waits
void tick();                // every tick: reads back, and books what waits

// ---- For code that knows the place ------------------------------------------------------------------------------------
struct Access {
    bool ok = false;
    Outcome outcome = Outcome::unreadable;  // done; notHere: never in this build; unreadable: perhaps later
    std::string text;         // why not, "<who>: ..."
    uint64_t base = 0, inv = 0, query = 0;
    uint32_t id = 0;          // the number of the inventory
};
Access open(const char* who);  // your inventory, by the only way that is allowed. Reads and calls, changes nothing

struct In {
    uint32_t goods = 0;
    int64_t amount = 0;
    uint32_t bucket = 0;          // for money: which purse
    const Guid* owner = nullptr;  // the thing it goes into, null: wherever the game finds room
    uint32_t slot = 0;            // the place in it, 0: any
};
struct Out {
    Guid guid;
    uint32_t goods = 0;
    int64_t amount = 0;
};
enum class Booked {
    done,
    notReady,       // not now: another booking, a load, no inventory. Nothing was called that changes something
    noTransaction,  // the game did not open one
    noRoom,         // it has no place for it
    full,           // it has a place, and nothing fits in there any more
    refused,        // it did not take the booking
    fault,          // its code faulted: bookings of this kind are off, the player has to be told not to save
    notHere         // another build, or the code was changed by somebody: nothing called
};
struct Result {
    Booked what = Booked::notReady;
    int64_t amount = 0;      // booked; never more than asked
    int rooms = 0;           // the game offered
    uint32_t number = 0;     // of the transaction
    std::string text;        // why not, in words, without a head
    std::vector<int64_t> each;  // bookIn: of each entry of the list
    std::vector<Booked> said;   // bookIn: of each entry what the game said last: done, noRoom, full, refused
    bool whole = false;         // not taken: the transaction as a whole, with all the entries it had accepted
    bool ok() const { return what == Booked::done; }
};
// inv: from open(), in the same tick; another one than yours is refused. query 0: read from it. All in one transaction; bookIn books what
// fits, bookOut all or nothing. `kind`: those of one kind may follow each other, all others wait (weapon parts: Kind::parts).
Result bookIn(uint64_t inv, uint64_t query, const std::vector<In>& list, uint32_t reason = kReasonIn, Kind kind = Kind::goods);
Result bookOut(uint64_t inv, uint64_t query, const std::vector<Out>& list, uint32_t reason = kReasonOut, Kind kind = Kind::goods);
// Straight into a place of an owner; the game is not asked whether there is room.
Result bookInto(uint64_t inv, uint64_t query, uint32_t goods, int64_t count, const Guid& owner, uint32_t slot, uint32_t reason = kReasonIn, Kind kind = Kind::goods);
// The second way for one part, only after the first one said full or refused: the game's own request, which names owner and place.
// Not seen working in the game yet.
Result requestInto(uint32_t goods, int count, const Guid& owner, uint32_t slot, Kind kind = Kind::parts);
bool mayBook(Kind kind, std::string* why);  // the same questions, before anything is prepared; why: with the head of its kind
void booked(Kind kind);                     // another function of the game has just booked something (a whole weapon): all others wait for it as for ours

// The folder of saves written last is copied once a session, before the first booking of any kind; later calls answer the same. "" = done.
// The copies lie in VINCO's own folder (kCopiesFolder), the newest ten (save_guard.h); nothing in the game's folder is ever touched.
// `what` stands in the name of the copy; where: the name. Whoever changes the save asks here right before: so the save protection of the
// player is asked here as well, and its "no" comes back as the reason.
// After a failure the next try comes 10 s later, then after 20 s, 40 s ..., at most two minutes.
std::string copySaves(std::string* where, const wchar_t* what);
// The same copy, asked for by the player or by the end of the setup: it only reads the game's folder, so no protection is asked. Any thread.
std::string backUp(std::string* where, const wchar_t* what);
bool anySaves();  // is there a folder of saves with anything in it
struct SavesNow {
    int same = 0, written = 0;  // files as they were; those the game has written, made or taken away since: that is no fault
    int wrong = 0, unread = 0;  // the copy is not what was there; held by somebody
    std::string first;          // the first wrong one
};
constexpr const wchar_t* kCopiesFolder = L"save-copies";
std::filesystem::path savesFolder();  // of the game, the one written last; empty: not found. To list, never to write
using Protection = bool (*)(const wchar_t* what, std::string* why);  // false: not now, and why
void setGuard(Protection guard);
using Settled = void (*)(uint32_t ticket, int64_t came);
void setSettled(Settled settled);
void holdMods(bool on);  // what waits for mods goes on waiting: a load is known by its money, and that must not change before it is
SavesNow compareSaves();  // this session's copy beside the folder it was made from, byte by byte; all 0: there is no copy yet
std::string stopped(const char* who);  // "<who>: ... do not save, load your save": for whoever gets Booked::fault

// ---- For tests --------------------------------------------------------------------------------------------------------
using Finder = uint64_t (*)(uint32_t id);
using Clock = uint64_t (*)();
// Forgets everything. finder: where the game's functions are, null: in the game, compared; clock: ms, null: that of Windows.
void startAnew(Finder finder = nullptr, Clock clock = nullptr);

}  // namespace vinco::ledger
