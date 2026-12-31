#include "mod_split.h"
#include "save_states.h"

#include <system_error>

#include "file_core.h"

namespace vhsave {
namespace fs = std::filesystem;
namespace {

constexpr uint64_t kCalm = 1500;       // ms in which clock, money and body stay as a running game has them, before a load counts as over
constexpr uint64_t kStartMost = 25000;  // ms the mods wait at most for the first look, from the end of the loading screen on
constexpr uint64_t kFilesMost = 15000;  // ms after a save in which its files are looked for
const char* const kFolder = "save-states";

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += static_cast<unsigned char>(c) < 0x20 ? ' ' : c;
    }
    return out + "\"";
}
std::string dollars(int64_t v) {
    if (v < 0) return "$?";
    std::string text = std::to_string(v);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) text.insert(static_cast<size_t>(i), ",");
    return "$" + text;
}
// A file of ours that another program holds for a moment (a virus scanner when the game starts): asked again for a second.
filecore::Read readPatiently(const fs::path& path, std::string& text) {
    filecore::Read got = filecore::readWhole(path, text);
    for (int again = 0; got == filecore::Read::held && again < 20; ++again) std::this_thread::sleep_for(std::chrono::milliseconds(50)), got = filecore::readWhole(path, text);
    return got;
}
// Taken away the same way: one that stayed would bring old stores back at the next start.
bool removePatiently(const fs::path& path) {
    std::error_code e;
    filecore::forget(path);
    for (int again = 0; fs::remove(path, e), e && again < 20; ++again) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return !e;
}
std::string money(const World& w) { return w.cash < 0 || w.bank < 0 ? dollars(-1) : dollars(w.cash + w.bank); }
std::string worldWords(const World& w) {
    return "clock " + std::to_string(w.minute) + " (" + clockWords(w.minute) + "), cash " + std::to_string(w.cash) + ", bank " + std::to_string(w.bank) + ", person " + std::to_string(w.who);
}

}  // namespace

bool listSaves(const fs::path& saves, Slots& out) {
    out.clear();
    std::error_code e;
    if (saves.empty() || !fs::is_directory(saves, e)) return false;
    std::map<std::string, std::vector<std::string>> files;
    fs::recursive_directory_iterator it(saves, fs::directory_options::skip_permission_denied, e), end;
    for (; !e && it != end; it.increment(e)) {
        std::error_code one;
        if (!it->is_regular_file(one)) continue;
        const std::string path = it->path().lexically_relative(saves).generic_u8string();
        const size_t at = path.find("SARC");
        if (at == std::string::npos || (at && path[at - 1] != '/') || path.size() < at + 8 || path.find_first_not_of("0123456789", at + 4) < at + 8) continue;
        const auto size = it->file_size(one);
        if (one) continue;
        const auto time = it->last_write_time(one).time_since_epoch().count();
        if (one) continue;
        files[path.substr(0, at + 8)].push_back(path.substr(at + 8) + "|" + std::to_string(size) + "|" + std::to_string(time));
    }
    if (e) return false;
    for (auto& [slot, list] : files) {
        std::sort(list.begin(), list.end());
        std::string all;
        for (const std::string& one : list) all += one + "\n";
        out[slot] = blobName(all);
    }
    return true;
}

// ---- The folder -------------------------------------------------------------------------------------------------------------
void Keeper::begin(Side& side, const fs::path& folder, const fs::path& scripts) {
    side_ = &side, scripts_ = scripts, dir_ = folder / kFolder;
    book_ = {}, have_.clear(), slots_.clear(), step_ = CALM;
    open_ = saved_ = false;  // a save that was being looked for belongs to the list that was just let go
    held_ = false;
    std::error_code e;
    fs::create_directories(dir_, e);
    ready_ = !folder.empty() && fs::is_directory(dir_, e);
    if (!ready_) return side.log("save states: their folder cannot be made, the mods' data does not follow a load");
    for (fs::directory_iterator it(dir_, e), end; !e && it != end; it.increment(e)) {
        const std::string name = it->path().filename().u8string();
        std::error_code one;
        if (isBlobName(name) && it->file_size(one) == blobSize(name) && !one) have_.insert(name);
    }
    // A way back that was broken off: done to the end before any mod reads its store. All texts lay on the disk before this file did.
    std::string text;
    const fs::path going = dir_ / "going-back.txt";
    const auto wayRead = readPatiently(going, text);
    bool owed = false;  // a store of it could not be written now: the next start tries again
    if (wayRead == filecore::Read::done) {
        Book way;
        int done = 0;
        if (readBook(text, way) && way.states.size() == 1)
            for (const auto& [mod, blob] : way.states[0].stores) {
                std::string store;
                const fs::path home = side.fileOf(mod, scripts_);
                if (home.empty()) continue;  // the mod is not there any more
                const auto kept = readPatiently(dir_ / blob, store);
                if (kept == filecore::Read::held) owed = true;
                else if (kept == filecore::Read::done && blobName(store) == blob) filecore::writeWhole(home, store) ? void(++done) : void(owed = true);
            }
        side.log("save states: the way back that was broken off is " + std::string(owed ? "not done to its end, " : "done now, ") + std::to_string(done) + " stores");
        if (!owed && !removePatiently(going)) side.log("save states: going-back.txt could not be taken away");
    }
    const auto got = readPatiently(dir_ / "states.txt", text);
    // Nobody knows the states that are kept, or a way back was not done to its end. To go on would lose them: the next save takes every
    // text for one that no list names, removes it, and writes a list without the states of before. So nothing is kept and nothing is
    // written until the next start.
    if (got == filecore::Read::held || got == filecore::Read::tooBig || owed || wayRead == filecore::Read::held || wayRead == filecore::Read::tooBig) {
        ready_ = false, held_ = true;
        return side.log("save states: another program holds states.txt, going-back.txt or a mod's store, so they stay as they are. In this session the mods' data does not follow a load");
    }
    if (got == filecore::Read::done && !readBook(text, book_)) {
        fs::rename(dir_ / "states.txt", dir_ / "states.txt.bad", e);
        side.log("save states: states.txt is damaged and was put aside. The mods' data follows saves again from the next one on");
    }
    // A state counts with all its texts, or not at all.
    const auto broken = [&](const State& s) { return std::any_of(s.stores.begin(), s.stores.end(), [&](const auto& one) { return !have_.count(one.second); }); };
    const size_t before = book_.states.size();
    book_.states.erase(std::remove_if(book_.states.begin(), book_.states.end(), broken), book_.states.end());
    if (before != book_.states.size()) side.log("save states: " + std::to_string(before - book_.states.size()) + " are not whole and are left out");
    sweep();
    known_ = side.files(slots_);
    if (const State* const here = book_.find(book_.here)) last_ = here->at;
    side.log("save states: " + std::to_string(book_.states.size()) + " kept, " + (known_ ? std::to_string(slots_.size()) + " saves of the game" : std::string("the game's save folder was not found")));
    step_ = on_ && !book_.states.empty() ? START : CALM;  // nothing kept yet: nothing to wait for
}
void Keeper::sweep() {
    std::set<std::string> used = blobsOf(book_);
    if (open_) for (const auto& [mod, blob] : fresh_.stores) used.insert(blob);  // a save whose files are still looked for is in no list yet
    for (auto it = have_.begin(); it != have_.end();) {
        std::error_code e;
        if (used.count(*it)) { ++it; continue; }
        filecore::forget(dir_ / *it);
        fs::remove(dir_ / *it, e);
        it = have_.erase(it);
    }
}
std::map<std::string, std::string> Keeper::store(const Texts& texts, bool now) {
    std::map<std::string, std::string> out;
    for (const auto& [mod, text] : texts) {
        const std::string name = blobName(text);
        if (!have_.count(name)) {
            if (!(now ? filecore::writeWhole(dir_ / name, text) : filecore::writeSoon(dir_ / name, text))) return {};
            have_.insert(name);
        } else if (now) {
            filecore::settle(dir_ / name);
        }
        out[mod] = name;
    }
    return out;
}
// The texts first, this one last: a power cut in between leaves the old list, and it fits.
void Keeper::writeIndex(bool now) {
    const std::string text = writeBook(book_);
    if (!(now ? filecore::writeWhole(dir_ / "states.txt", text) : filecore::writeSoon(dir_ / "states.txt", text))) side_->log("save states: states.txt could not be written");
}
bool Keeper::readTexts(const State& s, Texts& out) {
    out.clear();
    for (const auto& [mod, blob] : s.stores)
        if (filecore::readWhole(dir_ / blob, out[mod]) != filecore::Read::done || blobName(out[mod]) != blob) return false;
    return true;
}

// ---- The game saves -----------------------------------------------------------------------------------------------------------
void Keeper::keep(const Look& look) {
    State fresh;  // built beside: a save that could not be kept must not take away the one before it, whose files are still looked for
    fresh.at = look.now;
    if (!fresh.at.whole()) {  // in the middle of a save something may not answer: what was read a moment ago
        if (fresh.at.who < 0) fresh.at.who = last_.who;
        if (fresh.at.minute < 0) fresh.at.minute = last_.minute;
        if (fresh.at.cash < 0 || fresh.at.bank < 0) fresh.at.cash = last_.cash, fresh.at.bank = last_.bank;
    }
    std::string text;
    filecore::Behind* const behind = filecore::g_behind;
    if (!behind || !behind->waits(dir_ / "states.txt", text)) sweep();  // the list on the disk is the one we have: what it does not name may go
    const Texts texts = side_->stores();
    fresh.stores = store(texts, false);
    if (fresh.stores.size() != texts.size()) return side_->log("save states: the stores could not be written, this save has none");
    fresh.no = ++book_.no;
    fresh_ = std::move(fresh);
    before_ = slots_, twice_.clear();
    open_ = true, saved_ = false;
}
void Keeper::files(const Look& look) {  // which save was it? Its files are looked for once the game has finished
    if (!open_ || look.ms < lookAt_) return;
    lookAt_ = look.ms + 1000;
    Slots now;
    known_ = side_->files(now);
    std::vector<std::pair<std::string, std::string>> changed;
    for (const auto& [slot, stamp] : now)
        if (const auto old = before_.find(slot); old == before_.end() || old->second != stamp) changed.emplace_back(slot, stamp);
    const bool twice = now == twice_;  // twice the same: nobody writes there any more
    twice_ = now;
    const bool late = look.ms >= lookEnd_ || !known_;
    if (!late && (changed.empty() || !twice)) return;
    open_ = false;
    if (known_) slots_ = now;
    if (changed.empty()) changed.emplace_back("", "");
    for (const auto& [slot, stamp] : changed) {
        State s = fresh_;
        s.slot = slot, s.stamp = stamp;
        if (&slot != &changed.front().first) s.no = ++book_.no;
        book_.states.push_back(std::move(s));
    }
    // A booking of the account makes the game save at once, 0.1 s later (seen on 2026-12-25), while the balance still reads as before and the mod
    // still waits for its money. Which of the two the save holds is seen only after a load. So both are kept: before it, and as it is now.
    if (const World& n = look.now; n.whole() && fresh_.at.whole() && n.who == fresh_.at.who && !fresh_.at.sameMoney(n)) {
        const Texts texts = side_->stores();
        State s = fresh_;
        s.at.cash = n.cash, s.at.bank = n.bank, s.stores = store(texts, false);
        if (s.stores.size() == texts.size()) {
            for (const auto& [slot, stamp] : changed) s.no = ++book_.no, s.slot = slot, s.stamp = stamp, book_.states.push_back(s);
            side_->log("save states: money moved while the game saved, now " + worldWords(s.at) + ": kept as well");
        }
    }
    book_.here = book_.no;
    const std::string where = changed.front().first.empty() ? "a save whose files were not seen" : slotWords(changed.front().first);
    side_->log("save states: kept for " + where + ", number " + std::to_string(book_.no) + ", " + std::to_string(fresh_.stores.size()) + " stores, " + worldWords(fresh_.at));
    thin();
    writeIndex(false);
}
void Keeper::thin() {
    Slots slots = slots_;
    if (!known_) for (const State& s : book_.states) if (!s.stamp.empty()) slots[s.slot] = s.stamp;  // the last one of each save may still be there
    prune(book_, slots);
}

// ---- A load --------------------------------------------------------------------------------------------------------------------
void Keeper::tick(const Look& look) {
    if (!side_ || !ready_ || !on_ || step_ == NONE) return;
    if (look.screen) screenAt_ = look.ms;
    if (step_ == CALM) {
        // Without a loading screen: another body and an earlier clock, in whatever order they come. The clock alone was set by somebody.
        if (!body_.empty() && !look.body.empty() && look.body != body_) otherAt_ = look.ms;
        if (look.now.minute >= 0 && last_.minute >= 0 && look.now.minute < last_.minute - 1) fellAt_ = look.ms, fellFrom_ = last_;
        const bool both = otherAt_ && fellAt_ && look.ms - std::min(otherAt_, fellAt_) < 5000;
        if (look.screen || both) {
            if (fellAt_ && look.ms - fellAt_ < 5000) last_ = fellFrom_;
            otherAt_ = fellAt_ = 0;
            bodyThen_ = body_;
            step_ = LOOK, began_ = look.ms, calm_ = 0, first_ = {}, seen_ = {};
            open_ = false;  // a save that was not over: its files will not come
            side_->log("save states: a load may be under way, last seen " + worldWords(last_));
        }
    }
    if (holds()) {
        if (!began_) began_ = look.ms;
        if (look.loading || look.screen) { calm_ = 0, first_ = {}, seen_ = {}; if (look.screen) began_ = look.ms; return; }
        const World& n = look.now;
        const bool same = n.whole() && seen_.whole() && n.who == seen_.who && n.sameMoney(seen_) && n.minute >= seen_.minute && n.minute <= seen_.minute + 3;
        if (!same) calm_ = 0, first_ = n;  // the clock or the money came after the picture
        else if (!calm_) calm_ = look.ms;
        seen_ = n, body_ = look.body;
        const bool late = look.ms - began_ >= kStartMost;
        if (!late && (!calm_ || look.ms - calm_ < kCalm)) return;
        const bool atStart = step_ == START;
        World now = n;
        if (first_.whole()) now.minute = first_.minute;
        const World last = last_;
        step_ = CALM, last_ = n, saving_ = false;
        if (!atStart && goesOn(last, now) && !laterSave(now, last)) {
            // A journey keeps the body you have. A new one in the very minute of the last save, with its money: that save was loaded.
            const State* const here = book_.find(book_.here);
            const bool again = here && !bodyThen_.empty() && !body_.empty() && body_ != bodyThen_ && here->at.whole() && here->at.who == now.who && here->at.sameMoney(now) &&
                               here->at.minute >= last.minute - 1 && now.minute <= here->at.minute + kLands;
            side_->log(std::string("save states: ") + (again ? "the save of a moment ago was loaded again: " : "the game goes on, nothing was loaded: ") + worldWords(now));
            if (again) side_->again();
            return;
        }
        return decide(now, last);
    }
    if (!look.loading) {
        if (look.now.whole()) last_ = look.now;
        if (!look.body.empty()) body_ = look.body;
    }
    if (!told_.any && !wantsAsk_ && last_.whole()) over(false, false, false, "unknown", last_);  // nothing was kept yet: once a session all the same
    if (look.saving && !saving_) keep(look);
    if (!look.saving && saving_ && open_) saved_ = true, lookAt_ = look.ms + 1000, lookEnd_ = look.ms + kFilesMost;
    saving_ = look.saving;
    if (saved_) files(look);
    if (wantsAsk_ && !asking_ && look.ms >= askAt_) askAt_ = look.ms + 3000, question(found_, foundOlder_);
}
bool Keeper::laterSave(const World& now, const World& last) {
    Slots files;
    if (side_->files(files)) slots_ = files, known_ = true;
    const Found found = findSave(book_, now, slots_, known_);
    if (found.what != Found::sure || found.states[0] == book_.here) return false;
    const State* const s = book_.find(found.states[0]);
    return s && jumpedTo(s->at, last, now);
}
void Keeper::decide(const World& now, const World& last) {
    ++loads_;
    wantsAsk_ = asking_ = false, askNo_ = 0;
    Slots files;
    known_ = side_->files(files);
    if (known_) slots_ = files;
    const State* const here = book_.find(book_.here);
    const int64_t was = std::max(here ? here->at.minute : -1, last.minute);
    const Found found = findSave(book_, now, slots_, known_);
    std::string list;
    for (const uint32_t no : found.states) list += " " + std::to_string(no);
    side_->log("save states: a save was loaded: " + worldWords(now) + ": " + kFoundWords[found.what] + list);
    const bool older = was >= 0 && now.minute >= 0 && now.minute < was - kBefore;
    told_ = {};
    last_ = now;
    if (found.what == Found::none) return over(false, older, false, "unknown", now);
    if (found.what == Found::sure) return bring(*book_.find(found.states[0]), true, found.states[0] < book_.here, "found");
    found_ = found, foundOlder_ = older, wantsAsk_ = true, tries_ = 0, askAt_ = 0, askNo_ = book_.no;
}
void Keeper::over(bool matched, bool older, bool asked, const std::string& from, const World& now) {
    wantsAsk_ = asking_ = false;
    told_ = {true, matched, older, asked, now.minute >= 0 ? now.minute / 1440 : 0, from};
    side_->event(answer());
}
std::string Keeper::answer() const {
    if (holds() || wantsAsk_) return {};
    const auto word = [](bool b) { return b ? "true" : "false"; };
    return std::string("{\"matched\":") + word(told_.matched) + ",\"older\":" + word(told_.older) + ",\"asked\":" + word(told_.asked) + ",\"day\":" + std::to_string(told_.day) + ",\"from\":" + quoted(told_.from) +
           ",\"on\":" + word(on_ && ready_) + "}";
}
// Puts other texts in the place of the stores. THEN: what a mod had, by its folder; the settings of now stay. False: nothing was changed.
bool Keeper::replace(const std::function<std::string(const std::string&)>& then, int* changed, const char* why) {
    const Texts now = side_->stores();
    Texts texts;
    for (const auto& [mod, text] : now) {
        std::string back = backTo(then(mod), text);
        if (!alike(back, text)) texts[mod] = std::move(back);
    }
    *changed = static_cast<int>(std::count_if(texts.begin(), texts.end(), [this](const auto& one) { return !side_->silent(one.first); }));
    if (!*changed) {
        if (!texts.empty()) side_->putStoresFor(texts, why);
        return true;
    }
    State before;
    before.left = true, before.at = last_, before.stores = store(now, true);
    Book way;
    way.states.resize(1);
    way.states[0].stores = store(texts, true);
    const fs::path going = dir_ / "going-back.txt";
    if (before.stores.size() != now.size() || way.states[0].stores.size() != texts.size() || !filecore::writeWhole(going, writeBook(way))) {
        side_->log("save states: not enough room or no access in VINCO's folder, the stores stay as they are");
        return false;
    }
    before.no = ++book_.no;
    book_.states.push_back(std::move(before));
    side_->putStoresFor(texts, why);
    filecore::settle();
    if (!removePatiently(going)) side_->log("save states: going-back.txt could not be taken away");
    return true;
}
// What a mod had then. One the save says nothing of was not there or could not be read: it keeps what it has, that is no reason to empty it.
static std::function<std::string(const std::string&)> thenOr(const Texts& then, Texts now) {
    return [&then, now = std::move(now)](const std::string& mod) {
        const auto it = then.find(mod);
        return it != then.end() ? it->second : now.count(mod) ? now.at(mod) : std::string();
    };
}
void Keeper::bring(const State& state, bool matched, bool older, const char* how) {
    const State s = state;  // the list grows meanwhile
    Texts texts;
    int changed = 0;
    if (!readTexts(s, texts) || !vhsplit::intoOlder(texts) || !replace(thenOr(texts, side_->stores()), &changed, "load")) {
        side_->tell("The mods' data could not be brought back to this save. Nothing was changed");
        return over(false, older, false, slotWords(s.slot), last_);
    }
    // What was kept while the question was open belongs to this save already.
    if (askNo_) {
        const auto stores = store(side_->stores(), true);
        for (State& one : book_.states) if (!one.left && one.no > askNo_ && one.no > s.no) one.stores = stores;
        if (open_) fresh_.stores = stores;
    }
    const bool asked = askNo_ != 0;
    askNo_ = 0, book_.here = s.no;
    thin();
    writeIndex(true);
    side_->log("save states: " + std::string(how) + ", number " + std::to_string(s.no) + " (" + slotWords(s.slot) + "), " + std::to_string(changed) + " stores went back");
    if (changed) side_->tell("Your mods are back as they were at this save");
    over(matched, older, asked, slotWords(s.slot), last_);
}
void Keeper::fresh(bool older) {
    int changed = 0;
    const bool good = replace([](const std::string&) { return std::string(); }, &changed, "fresh");
    askNo_ = 0;
    if (good) writeIndex(true), side_->log("save states: a fresh start, " + std::to_string(changed) + " stores were emptied"), side_->tell("Your mods start afresh. Their settings stay");
    else side_->tell("The mods' data could not be put aside. Nothing was changed");
    over(good, older, true, "new game", last_);
}
void Keeper::question(const Found& found, bool older) {
    Question q;
    if (found.what == Found::fresh) {
        q.title = "A game from before your mods' data";
        q.text = "This save is older than everything your mods have written down: homes, jobs, licences and the like. Should they start afresh with it?";
        q.options = {{"fresh", "Start afresh", ""}, {"stay", "Keep what they have", ""}};
    } else {
        q.title = "Which save is this?";
        q.text = "Your mods keep their own data for each save. It is not certain which one you loaded. To which one should they go back?";
        for (const uint32_t no : found.states)
            if (const State* const s = book_.find(no); s && q.options.size() < 3) q.options.push_back({std::to_string(no), "To " + slotWords(s->slot) + ", " + clockWords(s->at.minute), money(s->at)});
        q.options.push_back({"stay", "Keep what they have", ""});
    }
    if (last_.minute >= 0) q.facts.push_back({"The clock of this game", clockWords(last_.minute)});
    if (last_.cash >= 0 && last_.bank >= 0) q.facts.push_back({"Money in this game", money(last_)});
    q.note = "Their data of now is kept as well: SETTINGS > System > Saves takes it back.";
    asking_ = side_->ask(q, [this, older, number = ++asks_](const std::string& option, bool seen) {
        if (!asking_ || number != asks_) return;
        asking_ = false;
        if (!seen && ++tries_ < 5) { askAt_ = 0; return; }  // it never came up: again in a moment
        const State* const s = option.empty() ? nullptr : book_.find(static_cast<uint32_t>(std::strtoul(option.c_str(), nullptr, 10)));
        if (option == "fresh") return fresh(older);
        if (s) return bring(*s, true, older || s->no < book_.here, "chosen");
        askNo_ = 0;
        side_->log("save states: the mods keep what they have");
        over(false, older, true, "unknown", last_);
    });
}

// ---- The player ---------------------------------------------------------------------------------------------------------------
void Keeper::turn(bool on) {
    if (on_ == on) return;
    on_ = on, open_ = saving_ = wantsAsk_ = asking_ = false, askNo_ = 0;
    if (step_ != NONE) step_ = CALM;
    last_ = {}, body_.clear();
}
bool Keeper::canUndo() const {
    return !holds() && std::any_of(book_.states.begin(), book_.states.end(), [](const State& s) { return s.left; });
}
bool Keeper::undo() {
    if (!canUndo()) return false;
    State s;
    for (const State& one : book_.states) if (one.left) s = one;
    Texts texts;
    int changed = 0;
    if (!readTexts(s, texts) || !vhsplit::intoOlder(texts) || !replace(thenOr(texts, side_->stores()), &changed, "undo")) return false;
    book_.states.erase(std::remove_if(book_.states.begin(), book_.states.end(), [&](const State& one) { return one.no == s.no; }), book_.states.end());
    askNo_ = 0, wantsAsk_ = asking_ = false;
    writeIndex(true);
    side_->log("save states: back to before the load, " + std::to_string(changed) + " stores");
    return true;
}
std::string Keeper::words() const {
    if (held_) return "Not in this session: another program holds the list of the states";
    if (!ready_) return "Not possible: VINCO's folder cannot be written";
    if (!on_) return "Off";
    if (holds()) return "Looking which save this is";
    const auto count = std::count_if(book_.states.begin(), book_.states.end(), [](const State& s) { return !s.left; });
    std::string text = std::to_string(count) + (count == 1 ? " state kept" : " states kept");
    if (wantsAsk_) return text + ", a question is open";
    if (told_.any) text += told_.matched ? "; this save: " + told_.from : std::string("; this save was not known");
    return text;
}

}  // namespace vhsave
