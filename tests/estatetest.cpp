// menu/estate_core.h without the game: the way out of a door, and money that goes back exactly and never twice.
#include "../menu/estate_core.h"
#include "../menu/estate_probe.h"
#include <vector>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
using vhestate::GiveBack;
int g_all = 0, g_bad = 0;
void check(bool ok, const std::string& what) { ++g_all; if (!ok) ++g_bad, std::printf("FAIL %s\n", what.c_str()); }
struct Bank {  // the game: the account shows a booking three looks later
    int64_t wallet, account, due = 0;
    int in = 0, refuse = 0, asked = 0;
};
std::string run(GiveBack& g, Bank& b, int looks = 40) {
    for (int i = 0; i < looks; ++i) {
        if (b.in && --b.in == 0) b.account += b.due, b.due = 0;
        const auto s = g.next(b.wallet, b.account);
        if (s.what == GiveBack::Step::DONE) return s.amount ? "more" : "done";
        if (s.what == GiveBack::Step::GIVE_UP) return "gave up";
        if (s.what == GiveBack::Step::WAIT) continue;
        ++b.asked;
        if (b.refuse > 0) { --b.refuse; g.refused(s); continue; }
        if (s.what == GiveBack::Step::BANK) b.due = s.amount, b.in = 3; else b.wallet += s.amount;
    }
    return "time";
}
std::map<std::string, std::vector<std::string>> rows(const std::string& path) {  // a list of the mod, by the id in its first column
    std::map<std::string, std::vector<std::string>> all;
    std::ifstream file(path);
    for (std::string line, cell; std::getline(file, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> cells;
        for (std::istringstream in(line); std::getline(in, cell, '|');) cells.push_back(cell);
        if (!cells.empty()) all[cells[0]] = cells;
    }
    return all;
}
int main(int argc, char** argv) {
    // the places of the release test against the lists of the mod: on 2026-12-27 the test still stood where four homes had been days before
    const std::string root = argc > 1 ? std::string(argv[1]) + "/mods-builtin/scripts/better-life/parts/home/" : "";
    const auto homes = rows(root + "homes.txt"), rooms = rows(root + "rooms.txt");
    check(homes.size() > 40 && rooms.size() > 20, "homes.txt and rooms.txt are read: " + std::to_string(homes.size()) + ", " + std::to_string(rooms.size()));
    const auto spot = [](const std::vector<std::string>& r, std::size_t at, float x, float y) { return r.size() > at + 1 && std::hypot(std::stof(r[at]) - x, std::stof(r[at + 1]) - y) < 0.5f; };
    for (const auto& p : vhestate::kDoorPlaces) {
        const auto& list = p.home ? homes : rooms;
        const auto r = list.find(p.id);
        check(r != list.end() && spot(r->second, 3, p.x, p.y) && (p.home || spot(r->second, 11, p.ix, p.iy)), std::string("a door stands where the mod has it: ") + p.id);
        const float deep = std::hypot(p.x - p.ix, p.y - p.iy);
        check(deep > 1.f && deep < 4.f, std::string("a step before the door and one behind it: ") + p.id);
    }
    for (const auto& p : vhestate::kBuyPlaces) {
        const auto r = homes.find(p.id);
        check(r != homes.end() && spot(r->second, 3, p.x, p.y) && r->second.size() > 8 && std::stoll(r->second[8]) <= vhestate::kBuyMost, std::string("a cheap home of the agency: ") + p.id);
    }
    check(std::fabs(vhestate::wayOut({"", "", 5.f, 0.f, 0.f, 2.f, 0.f, false})) < 0.01f && std::fabs(vhestate::wayOut({"", "", 0.f, -3.f, 0.f, 0.f, 0.f, false}) + 1.5708f) < 0.01f, "the way out: from behind the door to before it");
    check(vhestate::dollars("$4,800") == 4800 && vhestate::dollars("yours") == -1 && vhestate::dollars("$0") == 0, "a price as the page writes it");
    { GiveBack g{12000, 90000, 4800, 2400}; Bank b{9600, 90000}; check(run(g, b) == "done" && b.wallet == 12000 && b.account == 90000, "paid from the wallet, sold for half: the rest comes back"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{7200, 90000}; b.refuse = 3; check(run(g, b) == "done" && b.wallet == 12000 && g.given == 4800, "not sold, and the wallet was busy three times"); }
    { GiveBack g{100, 90000, 4800, 2400}; Bank b{2500, 85200}; check(run(g, b) == "done" && b.wallet == 100 && b.account == 90000 && b.asked == 2, "paid from the account: asked once although it shows late, and the sale's money leaves the wallet"); }
    { GiveBack g{12000, 90000, 4800, 2400}; Bank b{100, 90000}; check(run(g, b) == "gave up" && b.wallet == 100, "more is gone than was paid: nothing is given"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{12300, 90000}; check(run(g, b) == "more" && b.wallet == 12300, "a rent that came meanwhile stays"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{12000, 90000}; check(run(g, b) == "done" && !b.asked, "nothing bought, nothing booked"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{-1, 90000}; check(run(g, b) == "time" && !b.asked, "not readable: nothing booked"); }
    { GiveBack g{19000, 90000, 4800, 2400}; Bank b{16600, 90000}; int64_t given = 0; for (int i = 0; i < 9; ++i) { const auto s = g.next(b.wallet, b.account); if (s.what == GiveBack::Step::WALLET) given += s.amount; }
      check(given <= 4800, "a wallet that never shows it: not more than the price, " + std::to_string(given)); }
    // the bail of the release test's part "custody" (menu/custody_probe.inc, bailBack): out of the account, nothing sold
    { GiveBack g{300, 90000, 5000, 0}; Bank b{300, 85000}; check(run(g, b) == "done" && b.wallet == 300 && b.account == 90000 && b.asked == 1, "a bail out of the account: back, asked once"); }
    { GiveBack g{300, 90000, 5000, 0}; Bank b{300, 80000}; check(run(g, b) == "gave up" && b.account == 80000 && !b.asked, "more left the account than the bail: nothing is given"); }
    { GiveBack g{300, 90000, 0, 0}; Bank b{300, 85000}; check(run(g, b) == "gave up" && !b.asked, "a price that could not be read (0): nothing is given"); }
    { GiveBack g{300, 90000, 5000, 0}; Bank b{300, 90000}; check(run(g, b) == "done" && !b.asked, "the bail was never paid: nothing booked"); }
    std::printf("%s: %d checks, %d failed\n", g_bad ? "FAIL" : "PASS", g_all, g_bad);
    return g_bad ? 1 : 0;
}
