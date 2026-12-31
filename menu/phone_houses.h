// The fifteen apps with tabs of the phone (2026-12-30): which page of which app of the mods stands in which app and tab of the new home
// screen. The apps of the mods know nothing of it: they register as before, and their functions, keys and paths stay valid.
//
//   House  an app of the home screen. It is there as soon as one of its tabs is
//   Tab    a page of its own, made of one or more SOURCES. It is there as soon as one of its sources is
//   From   a page of an app: its items stand in the tab. With LINK it is one row that leads there
//
// Rules: an app gives its items at most once to a tab (the host keeps one table of it, a press runs against that); what no house names has a
// tile of its own; a path that begins with a word of OWNS opens under that tab, and else under the first tab with that app.
#pragma once
#include <string>
#include <vector>

namespace vhphone {
struct From {
    const char* app;             // "economy.bank": <part>.<app> of Better Life or of the same part as a mod of its own; "my-plane:hangar" as it is
    const char* path = "";
    const char* link = nullptr;  // not the page but a row with these words
    const char* sub = "";
    const char* owns = "";       // words the paths under this tab begin with, with blanks between them
    bool badge = false;          // the number of that app stands on this tab
};
struct Tab { const char* name; std::vector<From> from; bool rest = false; };  // REST: without the rows that have a tab somewhere
struct House {
    const char *id, *name, *icon;
    uint32_t colour;
    std::vector<Tab> tabs;
    std::vector<const char*> locked;  // apps that stand here for one that is not open yet: one sentence and one way, no tabs
};

inline const std::vector<House>& houses() {
    static const std::vector<House> all = {
        {"phone", "Telephone", "call", 0x2FD08F, {
            {"Contacts", {{"phone.contacts", "", nullptr, "", "c:"}}, true},
            {"Missed", {{"phone.contacts", "missed:", nullptr, "", "missed:", true}}},
            {"Mailbox", {{"phone.contacts", "box:", nullptr, "", "box:"}}}}, {}},
        {"post", "Mail", "mail", 0xF07F82, {
            {"Inbox", {{"phone.mail", "", nullptr, "", "letter:", true}}},
            {"To answer", {{"phone.mail", "answer"}}},
            {"Registered mail", {{"city-services.city", "office:post", nullptr, "", "office:post"}, {"home.estate", "mine", "Letterboxes of your homes", "On the page of each home"}}}}, {}},
        {"papers", "IDs and papers", "card", 0x58B0F0, {
            {"IDs", {{"licence.wallet", "", nullptr, "", "id passport fishing hunting lic class: slot: theft points file", true}, {"economy.papers", "", "Vehicle papers and licences", "What the motor vehicle office has"},
                     {"phone.web", "site:gun-law|permits", "Gun permits", "Applications, courses, your guns"}}},
            {"Vehicles", {{"economy.papers", "cars", nullptr, "", "cars licence:"}, {"licence.wallet", "car", "Papers of this car", "Sit in it"}}},
            {"Files", {{"phone.docs", "", nullptr, "", "d:"}}},
            {"Driving school", {{"licence.wallet", "school", nullptr, "", "school quiz: practice* sheet* book*"}}}}, {"first-week.wallet"}},
        {"money", "Money", "bank", 0xF0CC78, {
            {"Account", {{"economy.bank", "", nullptr, "", "book ledger* gap tied wash glance house frozen"}}},
            {"Bills", {{"economy.bank", "bills", nullptr, "", "bills bill:", true}}},
            {"Credit and cover", {{"economy.bank", "loan", nullptr, "", "loan insurance purpose: score debts plan"}, {"economy.bank", "insurance", "Insurance", "Health, car and what else is covered"}}},
            {"Invest", {{"economy.invest", ""}, {"market.conch", "", "Conch", "The made-up coin: buy and sell"}}},
            {"Taxes", {{"economy.taxes", ""}}}}, {"first-week.bank"}},
        {"home", "Home", "home", 0x6FDCA8, {
            {"Mine", {{"home.estate", "mine", nullptr, "", "mine my: m: up: furn: decor guests: post: who: dates", true}}},
            {"Find", {{"home.estate", "", nullptr, "", "h: list land fav cmp motels hammer agents goals sold f: v: o: x: loan:"}, {"phone.web", "site:home|homes", "Homes for sale", "The site in the browser"}}},
            {"Market", {{"home.estate", "market", nullptr, "", "market area*"}}}}, {"first-week.estate"}},
        {"cars", "Cars", "car", 0x9CC0F0, {
            {"Mine", {{"market.forecourt", "mine", nullptr, "", "mine m:"}, {"phone.web", "garage:", "Garage", "Where you left your car, and its papers"}, {"market.locator", "", "Locator", "Your cars with a transmitter"}}},
            {"Buy", {{"market.forecourt", "", nullptr, "", "new used c: n: u:"}, {"car-dealer.showroom", "", "Showrooms", "Dealers, contracts, guarantees"}, {"phone.web", "site:car-trade|cars", "Used cars", "Buy, do up and sell"}}},
            {"Sell", {{"market.gavel", "sell", nullptr, "", "sell"}}},
            {"Auction", {{"market.gavel", "", nullptr, "", "l: b:", true}}}}, {}},
        {"ways", "On the move", "route", 0x34D27A, {
            {"Taxi", {{"rides.app", "", nullptr, "", "", true}}},
            {"Bus and rail", {{"city-services.city", "rail", nullptr, "", "rail"}}}}, {}},
        {"city", "City", "shield", 0x7FAAD8, {
            {"Emergency call", {{"city-services.city", "emergency", nullptr, "", "emergency"}, {"phone.web", "site:hospital|hospitals", "Hospitals of Leonida", ""}, {"phone.web", "site:injuries|clinic", "Clinics of Leonida", ""}}},
            {"Offices", {{"city-services.city", "offices", nullptr, "", "office* meeting lost"}, {"phone.web", "site:economy|mvo", "Motor vehicle office", "Its page in the browser"}, {"phone.web", "site:licence|school", "Driving school", "Its page in the browser"}}},
            {"Report", {{"city-services.city", "report", nullptr, "", "report*"}}}}, {}},
        {"shop", "Shopping", "cart", 0xF7AE48, {
            {"Groceries", {{"market.larder", "", nullptr, "", "", true}}},
            {"Small ads", {{"phone.web", "ads:", nullptr, "", "ads*"}}}}, {}},
        {"today", "Today", "calendar", 0xA79CF7, {
            {"Today", {{"first-week.steps", "today", nullptr, "", "today"}, {"phone.web", "news", nullptr, "", "news"}, {"city-services.city", "notices", nullptr, "", "notices"},
                       {"vinco:notes", "", "Past notes", "What was said while you did something else"}}},
            {"Calendar", {{"phone.web", "calendar:", nullptr, "", "calendar:"}, {"phone.web", "site:planner|planner", "Planner", "Dates with people and offices"}}},
            {"Places", {{"phone.web", "notes:", nullptr, "", "notes:"}}},
            {"Wait", {{"home.wait", ""}}}}, {}},
        {"work", "Work", "work", 0xF0A048, {
            {"Offers", {{"phone.web", "site:work|jobs", nullptr, "", "site:work|jobs*"}, {"phone.web", "jobs:", "Jobs", "Who needs somebody today", "jobs:"}}},
            {"My name", {{"phone.web", "site:work|jobs#record", nullptr, "", "site:work|jobs#record"}}}}, {}},
        {"web", "Browser", "globe", 0x4FABF7, {
            {"News", {{"phone.web", "news:", nullptr, "", "news:"}, {"phone.web", "site:news|news", "City news", "The paper of the city", "site:news|news*"}}},
            {"Sites", {{"phone.web", "", nullptr, "", "site:"}}, true}}, {}},
        {"backroom", "Backroom", "mask", 0xC47CE6, {
            {"Offers", {{"backroom.market", "", nullptr, "", "offer: haggle: order job loot: fence"}}},
            {"People", {{"backroom.market", "people", nullptr, "", "people who: debt"}}},
            {"Messages", {{"backroom.market", "messages", nullptr, "", "messages", true}}}}, {}},
        {"outside", "Outdoors", "leaf", 0x6CCF68, {
            {"On the trail", {{"outdoors.trails", ""}}},
            {"Hunting", {{"outdoors.trails", "h", nullptr, "", "h s b"}}},
            {"Fishing", {{"outdoors.trails", "f", nullptr, "", "f"}}},
            {"Outdoor journal", {{"outdoors.trails", "p", nullptr, "", "p"}, {"phone.docs", "d:Stamp book|stamps", "Stamp book", "The sights of Leonida"}}}}, {}},
        {"hangar", "Hangar", "plane", 0x6AA4F7, {
            {"Mine", {{"my-plane:hangar", "", nullptr, "", "p: s: school exam"}}},
            {"Planes", {{"my-plane:hangar", "buy:plane", nullptr, "", "buy:plane k:"}}},
            {"Helicopters", {{"my-plane:hangar", "buy:heli", nullptr, "", "buy:heli"}}},
            {"Pass", {{"my-plane:hangar", "pass", nullptr, "", "pass"}}}}, {}},
    };
    return all;
}
// "better-life:economy.bank" and "economy:bank" are "economy.bank"; an app of a mod of its own keeps its key.
inline std::string plainKey(const std::string& key) {
    constexpr const char* kPart = "better-life:";
    return key.rfind(kPart, 0) == 0 ? key.substr(12) : key;
}
inline bool sameApp(const std::string& key, const char* name) {
    const std::string plain = plainKey(key), want = name;
    if (plain == want) return true;
    const size_t dot = want.find('.');
    return dot != std::string::npos && plain.size() == want.size() && plain[dot] == ':' && plain.compare(0, dot, want, 0, dot) == 0 && plain.compare(dot + 1, std::string::npos, want, dot + 1, std::string::npos) == 0;
}
// How long the word of OWNS is that fits PATH; 0: none does. A word that ends on : or * is the beginning of a path, any other one the whole of it.
inline size_t ownsPath(const char* owns, const std::string& path) {
    size_t best = 0;
    std::string word;
    const auto take = [&] {
        if (!word.empty()) {
            const bool open = word.back() == '*';
            if (open) word.pop_back();
            if (word.size() > best && (open || word.back() == ':' ? path.rfind(word, 0) == 0 : path == word)) best = word.size();
        }
        word.clear();
    };
    for (const char* c = owns; *c; ++c) if (*c == ' ') take(); else word += *c;
    return take(), best;
}
}  // namespace vhphone
