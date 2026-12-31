// The account book in Lua: what vh.cash_add and the others write into it, vh.ledger, vh.ledger_note and the event ledger_new.
// menu/account_book.h is the book itself.
#include "inside.h"
#include "../money_queue.h"

#include "../mod_profiles.h"  // jsonQuoted

#include <algorithm>
#include <cstring>

namespace lh {
namespace {

vhbook::Book& bookFor(lua_State* L) {  // under test a book of the test
    Tap* const tap = pretended(L);
    return tap ? tap->book : stateOf(L).host.inside().book;
}

// The value on top of the stack is the run of a part, {part = {id = "needs"}}, as vh.bundle and Better Life pass it on: its id. Takes it off.
std::string idOfRun(lua_State* L) {
    std::string id;
    const int top = lua_gettop(L);
    if (lua_istable(L, top)) {
        lua_pushliteral(L, "part");
        if (lua_rawget(L, top) == LUA_TTABLE) {
            lua_pushliteral(L, "id");
            if (lua_rawget(L, -2) == LUA_TSTRING) id = lua_tostring(L, -1);
        }
    }
    lua_settop(L, top - 1);
    return id;
}
// Who books: the folder of the mod, or the part of a bundle. A part may consist of several files ("=more"), so the run it is called with
// says it best; while a part starts there is none yet, and then its own name says it ("=economy", "=economy/test.lua").
std::string bookerOf(lua_State* L) {
    luaL_checkstack(L, 8, "who books");
    std::string name;
    lua_Debug at;
    for (int level = 0; lua_getstack(L, level, &at) && lua_getinfo(L, "Sf", &at); ++level) {
        const int fn = lua_gettop(L);
        std::string id;
        if (std::strcmp(at.what, "C") != 0) {
            for (int i = 1; const char* const field = lua_getlocal(L, &at, i); ++i) {
                if (!std::strcmp(field, "run")) id = idOfRun(L);
                else lua_pop(L, 1);
                if (!id.empty()) break;
            }
            for (int i = 1; id.empty(); ++i) {
                const char* const field = lua_getupvalue(L, fn, i);
                if (!field) break;
                if (!std::strcmp(field, "run")) id = idOfRun(L);
                else lua_pop(L, 1);
            }
            const std::string source = at.source[0] == '=' ? at.source + 1 : "";
            if (!source.empty() && source != "vh" && source != "test") name = source.substr(0, source.find('/'));  // the outermost one counts
        }
        lua_settop(L, fn - 1);
        if (!id.empty()) return id;
    }
    return name.empty() ? stateOf(L).mod.folder : name;
}
std::string reasonArg(lua_State* L, int i) {  // "Rent"; or a table with the field why. Anything else is no reason, as it was before there was one
    if (lua_type(L, i) == LUA_TSTRING) return textArg(L, i);
    return lua_istable(L, i) ? textField(L, i, "why", vhbook::kWhyMost) : std::string();
}
vhbook::Entry entryOf(lua_State* L, int pot, int64_t sum, std::string why) {
    Game& game = gameFor(L);
    vhbook::Entry e;
    e.minute = game.minute(), e.who = game.who(), e.pot = pot, e.sum = sum, e.mod = bookerOf(L), e.why = std::move(why);
    return e;
}

}  // namespace

void tellBooked(Host::Inside& in, const vhbook::Book& book, uint32_t id) {
    const vhbook::Entry* const e = book.find(id);
    if (!e || in.events.size() >= kEventsMost) return;
    in.events.emplace_back("ledger_new", "{\"id\":" + std::to_string(e->id) + ",\"mod\":" + vhmods::jsonQuoted(e->mod) + ",\"pot\":\"" + vhbook::kPotWords[e->pot] + "\",\"sum\":" +
                                             std::to_string(e->sum) + ",\"why\":" + vhmods::jsonQuoted(e->why) + "}");
}

int bookMoney(lua_State* L, bool bank, int64_t change) {  // the whole of vh.cash_add and the three others; the reason is argument 2
    Game& game = gameFor(L);
    vhbook::Entry e = entryOf(L, bank ? vhbook::BANK : vhbook::CASH, change, reasonArg(L, 2));
    Host::Inside& in = stateOf(L).host.inside();
    std::string why;
    bool ok = false;
    if (Tap* const tap = pretended(L)) {
        ok = tap->move(bank ? tap->bank : tap->wallet, change, bank ? "bank" : "wallet", &why);
        if (ok) tellBooked(in, tap->book, tap->book.add(std::move(e)));
    } else {
        const auto one = [&](bool account, vhbook::Entry entry, std::string* no, int64_t* booked = nullptr) {
            static uint32_t number = 0;  // for ever: a booking may outlive the host
            if (!++number) ++number;
            const uint32_t ticket = number;
            const int64_t sum = entry.sum;
            in.booking = {ticket, true, false, 0};
            const bool tells = game.ticket(ticket);
            const bool good = account ? game.bankMove(sum, no) : sum > 0 ? game.cashAdd(sum, no) : game.cashTake(-sum, no);
            const auto call = std::exchange(in.booking, {});
            if (good && call.told) entry.sum = call.came;
            if (good && booked) *booked = entry.sum;
            if (good && entry.sum) tellBooked(in, in.book, in.book.add(std::move(entry), tells && !call.told ? ticket : 0));
            return good;
        };
        // The wallet holds $20,000. What no longer fits goes into the account, so that "ok" means all of it (2026-12-25). The wallet is asked
        // first: when it refuses, nothing is booked at all, and a mod that hears "no" may try again. Money that went into the account could not
        // be taken back. When the account refuses the rest, the part the wallet took is taken out of it again (2026-12-26): before, the
        // answer stayed "ok" and only the message said that a part was missing, so a mod believed all of it was paid. Now "no" means that
        // nothing came, here too. Only when the wallet does not give it back does the old answer stay: ok, and the message says what is missing.
        vhbook::Entry rest = e, back = e;
        const int64_t now = !bank && change > 0 ? game.cash() : -1, room = vhqueue::kWallet - now;
        const bool split = now >= 0 && room > 0 && room < change;
        if (split) e.sum = room, rest.pot = vhbook::BANK, rest.sum = change - room;
        int64_t took = room;
        ok = one(bank, std::move(e), &why, &took);
        if (std::string no; ok && split && !one(true, std::move(rest), &no)) {
            const std::string missing = "$" + std::to_string(change - room) + " did not fit into the wallet, and the account did not take it: " + no;
            std::string kept;
            back.sum = -took;
            if (took <= 0 || one(false, std::move(back), &kept)) ok = false, why = missing + (took > 0 ? ". The $" + std::to_string(took) + " the wallet took are taken out again: nothing is booked" : "");
            else why += ", but " + missing;
        }
    }
    return giveValue(L, ok), giveValue(L, why), 2;
}

int vhLedger(lua_State* L) {  // vh.ledger{since, to, from, pot, who, max} -> list, sums
    vhbook::Wish wish;
    size_t most = 50;
    if (!lua_isnoneornil(L, 1)) {
        tableArg(L, 1);
        const auto day = [L](const char* key, int64_t* minute, double plus) {
            if (lua_getfield(L, 1, key) != LUA_TNIL) {
                if (lua_type(L, -1) != LUA_TNUMBER) refuse(L, "%s is a day, as in the entries", key);
                const double d = std::clamp(lua_tonumber(L, -1), -1e9, 1e9);
                *minute = static_cast<int64_t>(d * 1440.0 + plus);
            }
            lua_pop(L, 1);
        };
        const auto word = [L](const char* key) {
            std::string text;
            if (const int kind = lua_getfield(L, 1, key); kind == LUA_TSTRING) text = lua_tostring(L, -1);
            else if (kind != LUA_TNIL) refuse(L, "%s is a text", key);
            return lua_pop(L, 1), text;
        };
        day("since", &wish.since, 0), day("to", &wish.until, 1439);
        wish.mod = word("from");
        if (const std::string pot = word("pot"); !pot.empty() && (wish.pot = vhbook::potOf(pot)) < 0) refuse(L, "pot is \"cash\", \"bank\", \"tied\" or \"unexplained\", not \"%s\"", cutText(pot, 24).c_str());
        if (const std::string who = word("who"); !who.empty()) {
            if (who != "jason" && who != "lucia") refuse(L, "who is \"jason\" or \"lucia\", not \"%s\"", cutText(who, 24).c_str());
            wish.who = who == "lucia";
        }
        most = static_cast<size_t>(std::clamp(numberField(L, 1, "max", 50.f), 0.f, static_cast<float>(vhbook::kMost)));
    }
    vhbook::Sums sums;
    // Copies: making the tables may run a __gc of the mod, which may book and so push the oldest entries out of the book.
    std::vector<vhbook::Entry> list;
    for (const vhbook::Entry* e : bookFor(L).look(wish, most, &sums)) list.push_back(*e);
    giveList(L, list, [](lua_State* to, const vhbook::Entry& entry) {
        const vhbook::Entry* const e = &entry;
        lua_createtable(to, 0, 8);
        giveField(to, "id", e->id);
        if (e->minute >= 0) giveField(to, "day", e->minute / 1440), giveField(to, "minute", e->minute % 1440);
        giveField(to, "mod", e->mod), giveField(to, "pot", vhbook::kPotWords[e->pot]), giveField(to, "sum", e->sum), giveField(to, "why", e->why);
        if (e->who >= 0) giveField(to, "who", vhbook::kWhoWords[e->who + 1]);
        if (e->ticket) giveField(to, "waits", true);
    });
    lua_createtable(L, 0, 6);
    for (int p = 0; p < vhbook::kPots; ++p) giveField(L, vhbook::kPotWords[p], sums.pot[p]);
    giveField(L, "count", sums.count), giveField(L, "waits", sums.waits);
    return 2;
}

int vhLedgerNote(lua_State* L) {  // vh.ledger_note(pot, sum, [why]) -> id. No money moves
    const std::string pot = textArg(L, 1);
    const int number = vhbook::potOf(pot);
    if (number != vhbook::TIED && number != vhbook::UNEXPLAINED) refuse(L, "pot is \"tied\" or \"unexplained\", not \"%s\"", cutText(pot, 24).c_str());
    const int64_t sum = intArg(L, 2, -100000000, 100000000);
    if (!sum) return giveNil(L);
    vhbook::Book& book = bookFor(L);
    const uint32_t id = book.add(entryOf(L, number, sum, reasonArg(L, 3)));
    tellBooked(stateOf(L).host.inside(), book, id);
    return giveValue(L, id), 1;
}

}  // namespace lh
