// menu/save_guard.h: what stays in a save, when it is asked, and which copies of the saves may go.
#include "../menu/save_guard.h"

#include <set>

#include "support/check.h"

using namespace vhsave;

int main() {
    Guard g;
    check("asked as it comes", g.level == Guard::ASK && g.say() == Guard::ASKS && !g.answered());
    g.yes(false);
    check("yes holds until the next load", g.say() == Guard::GO);
    g.loaded();
    check("then it is asked anew", g.say() == Guard::ASKS);
    g.yes(true), g.loaded(), g.loaded();
    check("yes for this session holds over loads", g.say() == Guard::GO && g.forSession());
    g.again();
    check("ask me again", g.say() == Guard::ASKS);
    g.no();
    check("no holds, without another question", g.say() == Guard::NO && g.say() == Guard::NO);
    g.loaded();
    check("until the next load", g.say() == Guard::ASKS);
    g.yes(true), g.no();
    check("the last word counts", g.say() == Guard::NO);
    g.yes(true), g.level = Guard::LOCKED;
    check("locked is locked, whatever was said", g.say() == Guard::SHUT);
    g.tests = true;
    check("the release test was asked for by the player", g.say() == Guard::GO);
    g.tests = false, g.level = Guard::OFF, g.no();
    check("off: as before there was a protection", g.say() == Guard::GO);
    for (const auto say : {Guard::ASKS, Guard::NO, Guard::SHUT}) check("every no has its reason and what to do", std::string(Guard::why(say)).size() > 40);

    std::set<std::string> rows;
    bool whole = true;
    for (const Stays& s : kStays) whole = whole && rows.insert(s.row).second && s.what[0] && s.back[0] && std::string(s.what).back() == '.' && std::string(s.back).back() == '.';
    check("every row once, with what stays and the way back", whole);
    check("rows by their name", staysFor("Deposit to bank") && staysFor("Give every weapon (117)") && !staysFor("Deposit") && !staysFor("") && !staysFor("Repair"));
    check("words for a booking", std::string(wordsFor(L"bank")).find("account") != std::string::npos && wordsFor(L"nothing")[0] && wordsFor(nullptr)[0]);
    std::set<uint64_t> ids;
    for (const SaveNative& n : kSaveNatives) ids.insert(n.id);
    check("natives, each once", ids.size() == std::size(kSaveNatives) && saveNative(0xA99134918CCB7BFDull) && !saveNative(1));

    const std::wstring a = L"saves.before-vinco-wallet-20261224-170438", b = L"saves.before-vinco-bank-20261225-000000", c = L"saves.before-vinco-garage-20261223-235959";
    check("the time in a name", timeIn(a) == L"20261224-170438" && timeIn(a + L"-2") == L"20261224-170438" && timeIn(L"saves.before-vinco-x").empty() && timeIn(L"saves").empty() && timeIn(L"my saves 20261224-170438").empty());
    check("a copy the player gave another name is theirs", timeIn(a + L" keep this").empty() && timeIn(a + L"-").empty() && timeIn(a + L"-2-incomplete") == L"20261224-170438" && tooMany({a + L" keep", b}, b, 1).empty());
    check("few enough", tooMany({a, b, c}, b, 3).empty());
    check("the oldest goes", tooMany({a, b, c}, b, 2) == std::vector<std::wstring>{c});
    check("the one just made stays, also with a clock set back", tooMany({a, b, c}, c, 1) == (std::vector<std::wstring>{a, b}));
    {
        const std::wstring s1 = std::wstring(kCopyName) + L"setup-20200101-000000", s2 = std::wstring(kCopyName) + L"setup-20200102-000000";
        check("the first copy of the setup stays, however old", tooMany({s1, a, b, c}, b, 1) == (tooMany({a, b, c}, b, 1)));
        check("a second one of the setup goes like any other", tooMany({s1, s2}, a, 1) == std::vector<std::wstring>{s2});
    }
    check("what a game that ended left there goes, what is not ours stays", tooMany({a, L"mine", L"saves", c + L"-incomplete"}, a, 5) == std::vector<std::wstring>{c + L"-incomplete"});
    check("what is left there stays as long as no whole one is younger", tooMany({b + L"-incomplete", a}, a, 5).empty() && tooMany({b + L"-incomplete", a, c}, c, 5).empty() && tooMany({a + L"-incomplete"}, b + L"-incomplete", 5).empty() &&
          tooMany({a + L"-incomplete", b}, c, 5) == std::vector<std::wstring>{a + L"-incomplete"});
    return vtest::finish("saveguardtest");
}
