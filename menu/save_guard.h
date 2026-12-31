// Save protection: what stays in the save of the game, and whether it may be changed now. The game writes such a thing down when it saves
// next, and nothing takes it out again but an older save. No game, no window: tests/saveguardtest.cpp. The rows and the question are in
// save_pages.inc; the last lock is ledger::copySaves, which every booking passes right before the game is called.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vhsave {

// ---- What stays, honestly ------------------------------------------------------------------------------------------------
enum class Sure { seen, likely };  // seen: it was there again after a load (or the game's own data says so); likely: nobody has looked yet
struct Stays {
    const char* row;     // of the menu, without "[Lab]"; a star at the end: all rows that begin so
    const char* what;    // what the save keeps. English, one short sentence; the language files know it
    const char* back;    // the way back
    Sure sure;
};
inline constexpr const char* kOldSave = "Only an older save, or the copy of your saves.";
inline constexpr Stays kStays[] = {
    {"Add cash to wallet (game inventory)", "The money in your wallet.", "Spend it. Else only an older save.", Sure::seen},
    {"Deposit to bank", "The money in your account.", "Spend it. Else only an older save.", Sure::seen},
    {"Food and drinks: top up", "The things in your bag.", "Use them up. Else only an older save.", Sure::seen},
    {"Unlock the uniform pieces in your wardrobe", "The clothes you own.", kOldSave, Sure::seen},
    {"Set max (level 4)", "Your training: strength, cardio and focus, with health and stamina.", "Set this level, or Set low.", Sure::seen},
    {"Set low (level 1)", "Your training: strength, cardio and focus, with health and stamina.", "Set this level, or Set max.", Sure::seen},
    {"Set this level", "Your training: strength, cardio and focus, with health and stamina.", "The same row with the level of before.", Sure::seen},
    {"Freeze training (never drops)", "Your training: it no longer drops as the game wants it.", "Switch it off: from then on the game counts again.", Sure::seen},
    {"Give every weapon*", "The weapons you own.", kOldSave, Sure::likely},
    {"Give selected weapon set", "The weapons you own.", kOldSave, Sure::likely},
    {"Clear my crime record", "Your crime record.", kOldSave, Sure::likely},
    {"Garage: copy the car into a free spot", "The cars in your garage.", "Garage copy > REMOVE takes the copy out again.", Sure::seen},
    {"Garage: remove the copy", "The cars in your garage.", kOldSave, Sure::seen},
    {"All garages: 10 spots", "The cars you park beyond the game's own number of places.", "Drive them out, then switch it off.", Sure::seen},
    {"Clean this vehicle", "Of a car you keep: its owner, its stolen mark and its trackers.", "None. A car you do not keep is not in the save.", Sure::seen},
    {"Register as personal vehicle", "Which cars are yours.", kOldSave, Sure::likely},
    {"Prepare for the workshop (no tracker, registered)", "Which cars are yours.", kOldSave, Sure::likely},
    {"Police car to keep (the one you sit in)", "Which cars are yours.", kOldSave, Sure::likely},
    {"Make this police car mine (siren and look)", "Which cars are yours.", kOldSave, Sure::likely},
    {"Set relationship once", "The story: how Jason and Lucia stand to each other.", "The same row with the tier of before.", Sure::likely},
    {"Set Jason criminal status once", "The story: Jason's criminal status.", "The same row with the status of before.", Sure::likely},
    {"Set Lucia criminal status once", "The story: Lucia's criminal status.", "The same row with the status of before.", Sure::likely},
    {"Hold both criminal statuses at the targets", "The story: both criminal statuses.", "Switching it off writes the old ones back.", Sure::likely},
    {"Reveal the whole map", "The map: every place on it counts as discovered.", kOldSave, Sure::likely},
};
inline bool fits(std::string_view row, std::string_view caption) {
    if (!row.empty() && row.back() == '*') return caption.substr(0, row.size() - 1) == row.substr(0, row.size() - 1);
    return row == caption;
}
inline const Stays* staysFor(std::string_view caption) {
    for (const Stays& s : kStays) if (fits(s.row, caption)) return &s;
    return nullptr;
}
// What a copy of the saves is called for (ledger::copySaves), in words for the question.
struct Reason { const wchar_t* key; const char* what; };
inline constexpr Reason kReasons[] = {{L"wallet", "The money in your wallet."}, {L"bank", "The money in your account."}, {L"items", "The things in your bag."}, {L"wardrobe", "The clothes you own."},
                                      {L"garage", "The cars in your garage."}, {L"parts", "The parts of your weapons."}, {L"training", "Your training: strength, cardio and focus, with health and stamina."}};
inline const char* wordsFor(const wchar_t* key) {
    if (key) for (const Reason& r : kReasons) if (!std::wcscmp(r.key, key)) return r.what;
    return "Something the game writes down when it saves.";
}
// Natives with which a mod could change the save past the functions of vh. Only those whose work the menu's own rows have shown, or whose
// name says it. NAME and number as tools/natives.py finds them. YOURS: the first argument is a person, and only you count.
struct SaveNative { uint64_t id; const char* what; bool yours; };
inline constexpr SaveNative kSaveNatives[] = {
    {0xA99134918CCB7BFDull, "The map: every place on it counts as discovered.", false},    // HUD::SET_MINIMAP_FOW_REVEAL_COORDINATE
    {0x9388A28D14C34CC7ull, "The map: which places count as discovered.", false},          // MAP::RESET_MINIMAP_FOW
    {0x3F29BC097139E9E0ull, "The story: how Jason and Lucia stand to each other.", false},  // the row "Set relationship once"
    {0xB99BA0E3611EFFBBull, "The story: both criminal statuses.", false},                  // the rows of the criminal status
    {0x4FA3A918D3A62600ull, "The story: both criminal statuses.", false},
    {0xDE5E897C76041647ull, "Your crime record.", true},                                   // the row "Clear my crime record"
    {0x6A19A1115B220A20ull, "Your training: strength, cardio and focus, with health and stamina.", false},  // STAT_ID_SET_INT
    {0x338DA2FB7665FB50ull, "The weapons you own.", true},                                 // WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED
    {0x25B9A814D864F969ull, "The save itself: a mod wants the game to save.", false},      // MISC::_QUEUE_SAVEGAME_OPERATION
};
inline const SaveNative* saveNative(uint64_t id) {
    for (const SaveNative& n : kSaveNatives) if (n.id == id) return &n;
    return nullptr;
}

// ---- May it be changed now ------------------------------------------------------------------------------------------------
class Guard {
public:
    enum Level { OFF, ASK, LOCKED };
    enum Say { GO, ASKS, NO, SHUT };
    int level = ASK;     // the choice of the row
    bool tests = false;  // the release test runs: the player has asked for it
    Say say() const {
        if (tests) return GO;
        if (level == LOCKED) return SHUT;
        if (level == OFF || save_ || session_) return GO;
        return no_ ? NO : ASKS;
    }
    void yes(bool session) { (session ? session_ : save_) = true, no_ = false; }
    void no() { no_ = true, save_ = session_ = false; }
    void loaded() { save_ = no_ = false; }                     // another save: asked anew, unless "this session" was said
    void again() { save_ = session_ = no_ = false; }           // the row "Ask me again"
    bool answered() const { return save_ || session_ || no_; }
    bool forSession() const { return session_; }
    static const char* why(Say say) {
        switch (say) {
        case SHUT: return "Save protection is on Locked: nothing that stays in your save is changed (SETTINGS > System > Save protection)";
        case NO: return "You said no to changes that stay in your save (SETTINGS > System > Save protection > Saves > Ask me again)";
        case ASKS: return "This stays in your save. Answer the question first, then do it again";
        default: return "";
        }
    }
private:
    bool save_ = false, session_ = false, no_ = false;
};

// Money a mod pays in while the question is open: the mod was told that it comes. It comes with the yes, and the player hears of a no.
// One after the other and each by itself, so that every one keeps the limit it was asked with and the account book knows what became of it.
struct Held {
    enum Said { came, waits, busy, refused };  // of one booking: all is said now; its turn comes; not now, again; never
    struct One { uint32_t ticket; int64_t amount; bool account; uint64_t since; };
    static constexpr uint64_t kPatience = 60000;
    std::vector<One> list;
    bool any() const { return !list.empty(); }
    int64_t sum() const { int64_t all = 0; for (const One& o : list) all += o.amount; return all; }
    void add(uint32_t ticket, int64_t amount, bool account) { list.push_back({ticket, amount, account, 0}); }
    // book(one, &amount) -> Said; settle(ticket, amount). Returns what was given up, 0 otherwise.
    template <class Book, class Settle> int64_t pay(uint64_t now, Book book, Settle settle) {
        int64_t lost = 0;
        for (size_t i = 0; i < list.size();) {
            One& one = list[i];
            if (!one.since) one.since = now ? now : 1;
            int64_t amount = 0;
            const Said said = book(one, &amount);
            if (said == busy && now - one.since < kPatience) { ++i; continue; }
            if (said == came) settle(one.ticket, amount);
            else if (said != waits) lost += one.amount, settle(one.ticket, 0);
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
        }
        return lost;
    }
    template <class Settle> int64_t drop(Settle settle) {  // a no, or another save
        const int64_t all = sum();
        for (const One& one : std::exchange(list, {})) settle(one.ticket, 0);
        return all;
    }
};

// ---- The copies of the saves ------------------------------------------------------------------------------------------------
constexpr size_t kCopiesMost = 10;
inline constexpr const wchar_t* kCopyName = L"saves.before-vinco-";
inline constexpr const wchar_t* kWhole = L".whole";     // a file beside a copy that is whole and could not get its name yet
inline constexpr const wchar_t* kSetupCopy = L"setup";  // made by the setup: how the saves were before VINCO changed anything
// Of the names in our folder those that are too many, the oldest first; NEWEST, just made, always stays, and so does the first copy of the
// setup. Only names we give ourselves.
inline std::wstring timeIn(const std::wstring& name) {  // "20261224-170438", empty: that is none of ours
    if (name.rfind(kCopyName, 0) != 0) return {};
    for (size_t i = name.size(); i-- > std::wcslen(kCopyName);) {
        if (i + 15 > name.size() || name[i + 8] != L'-') continue;
        const std::wstring time = name.substr(i, 15);
        if ((time.substr(0, 8) + time.substr(9)).find_first_not_of(L"0123456789") == std::wstring::npos) {
            // Behind the time only what we put there: "-2", "-incomplete". A copy the player gave a name of their own is theirs.
            std::wstring rest = name.substr(i + 15);
            constexpr std::wstring_view part = L"-incomplete";
            if (rest.size() >= part.size() && rest.compare(rest.size() - part.size(), part.size(), part) == 0) rest.resize(rest.size() - part.size());
            return rest.empty() || (rest.size() > 1 && rest[0] == L'-' && rest.find_first_not_of(L"0123456789", 1) == std::wstring::npos) ? time : std::wstring();
        }
    }
    return {};
}
inline std::vector<std::wstring> tooMany(std::vector<std::wstring> names, const std::wstring& newest, size_t most = kCopiesMost) {
    std::vector<std::wstring> out, whole, part;
    const std::wstring_view end = L"-incomplete";
    const auto isPart = [&](const std::wstring& name) { return name.size() > end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0; };
    std::wstring latest = isPart(newest) ? std::wstring() : timeIn(newest);  // of the whole ones
    for (std::wstring& name : names) {
        if (name == newest || timeIn(name).empty()) continue;
        if (isPart(name)) part.push_back(std::move(name));
        else latest = std::max(latest, timeIn(name)), whole.push_back(std::move(name));
    }
    for (std::wstring& name : part) if (timeIn(name) < latest) out.push_back(std::move(name));  // of a game that ended in the middle: only when a whole one came after it
    const auto older = [](const std::wstring& a, const std::wstring& b) { const std::wstring x = timeIn(a), y = timeIn(b); return x != y ? x < y : a < b; };
    for (size_t i = 1; i < whole.size(); ++i) for (size_t k = i; k && older(whole[k], whole[k - 1]); --k) std::swap(whole[k], whole[k - 1]);
    const std::wstring first = std::wstring(kCopyName) + kSetupCopy + L"-";
    for (size_t i = 0; i < whole.size(); ++i) if (whole[i].rfind(first, 0) == 0) { whole.erase(whole.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    const size_t keep = most ? most - 1 : 0;
    for (size_t i = 0; i + keep < whole.size(); ++i) out.push_back(whole[i]);
    return out;
}

}  // namespace vhsave
