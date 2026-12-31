// The one end at which a run of the release test cannot put anything back: the game closes or crashes in the middle. Two headers
// without the game: menu/release_owes.h (money a run still owes the player) and menu/release_close.h (the player's files beside the
// menu). The folder to work in is the first argument.
#include <fstream>

#include "../menu/release_close.h"
#include "../menu/release_owes.h"
#include "support/check.h"

namespace fs = std::filesystem;
using vhowes::Book;
using vhowes::Debt;

namespace {
// ---- the game's money, as a start of the game finds it. A look a second, as release_owes.inc does it; the clock of the game goes on
// a minute every two seconds.
struct World {
    int who = 0, load = 1;
    int64_t minute = 1000, cash = 500, bank = 9000;
    uint64_t ms = 0;
    int refuse = 0, asked = 0, booked = 0;
    bool busy = false;
};
struct Start {  // one start of the game: what it read from the file, and its own look
    Book book;
    vhowes::Settle settle;
    std::set<int> mine;
    explicit Start(const std::string& file) { book.read(file); }
    // SECONDS of play. What happened, in words: "found bank paid".
    std::string play(World& w, int seconds) {
        std::string said;
        for (int i = 0; i < seconds; ++i) {
            w.ms += 1000, w.minute += i % 2;
            vhowes::Now n;
            n.ms = w.ms, n.load = w.load, n.who = w.who, n.minute = w.minute, n.cash = w.cash, n.bank = w.bank, n.busy = w.busy;
            const vhowes::Act act = settle.look(book, mine, n);
            using Act = vhowes::Act;
            if (act.what == Act::BANK || act.what == Act::WALLET) {
                ++w.asked;
                if (w.refuse > 0) { --w.refuse, settle.refused(w.ms); continue; }
                ++w.booked, (act.what == Act::BANK ? w.bank : w.cash) += act.amount;
                said += act.what == Act::BANK ? "bank " : "wallet ";
            } else if (act.what != Act::NONE)
                said += act.what == Act::FOUND ? "found " : act.what == Act::PAID ? "paid " : act.what == Act::NOT_PAID ? "not-paid " : "moved ";
        }
        return said;
    }
};
std::string account() {  // the part "money": a hundred dollars out of the account, written down before the booking. The file.
    Book b;
    b.add(vhowes::booking("money", 0, 1000, 500, 9000, true, -100, 20000));
    return b.text();
}

void owes() {
    {
        World w;  // the game closed before the booking came: the save is as before
        Start s(account());
        check("closed before the booking: nothing is booked", s.play(w, 40).empty() && !w.asked && w.bank == 9000 && s.book.debts.size() == 1);
    }
    {
        World w;
        w.bank = 8900, w.minute = 1004;  // the save was written with the booking in it
        Start s(account());
        const std::string said = s.play(w, 40);
        check("closed with the booking in the save: it goes back, once", said == "found bank paid " && w.bank == 9000 && w.cash == 500 && w.booked == 1 && s.book.debts.empty(), said);
        Start next(s.book.text());
        check("the start after that: nothing", next.play(w, 40).empty() && w.booked == 1);
    }
    {
        World w;
        w.bank = 8900;
        Start s(account());
        s.play(w, 40);  // paid; and the game closes before the file without the debt is on the disk
        Start again(account());
        ++w.load;
        check("paid, closed before the line was struck, started again: nothing a second time", w.bank == 9000 && again.play(w, 60).empty() && w.booked == 1 && w.bank == 9000 && again.book.debts.size() == 1);
    }
    {
        World w;  // the test booked it back itself and the game closed before the strike
        Start s(account());
        check("closed between the booking back and the strike: nothing is booked", s.play(w, 40).empty() && !w.asked);
    }
    {
        World w;
        w.bank = 8900, w.refuse = 2;
        Start s(account());
        const std::string said = s.play(w, 40);
        check("a booking the game refuses is asked for again, and booked once", said == "found bank paid " && w.asked == 3 && w.booked == 1 && w.bank == 9000, said);
    }
    {
        World w;
        w.bank = 8900, w.refuse = 1000000;
        Start s(account());
        std::string said = s.play(w, 70);
        check("refused for a minute: said once, the debt stays", said == "found not-paid " && w.booked == 0 && s.book.debts.size() == 1 && w.bank == 8900, said);
        said = s.play(w, 200);
        check("... and it is tried again, without a second word", said.empty() && w.asked > 100 && w.booked == 0, said + std::to_string(w.asked));
        w.refuse = 0;
        said = s.play(w, 100);
        check("... until the game takes it: booked once", said == "bank paid " && w.booked == 1 && w.bank == 9000 && s.book.debts.empty(), said);
    }
    {
        World w;
        w.bank = 8900, w.refuse = 1000000;
        Start s(account());
        s.play(w, 400);  // never taken; the game saves by itself meanwhile, hours later on its clock, and closes in the middle of a try
        World later = w;
        later.refuse = 0, ++later.load, later.asked = 0;
        Start next(s.book.text());
        const std::string said = next.play(later, 40);
        check("a save written while it was still owed is known at the next start", said == "found bank paid " && later.bank == 9000 && later.booked == 1, said);
    }
    {
        World w;
        w.bank = 8900, w.refuse = 1000000;
        Start s(account());
        s.play(w, 70);
        w.cash -= 50, w.refuse = 0;  // you buy something meanwhile
        const std::string said = s.play(w, 100);
        check("the money moved otherwise between two tries: nothing more is booked, the debt stays", said == "moved " && w.booked == 0 && w.bank == 8900 && s.book.debts.size() == 1, said);
    }
    {
        World older, other, richer, late;
        older.bank = 8900, older.minute = 400;  // a save from before the test that happens to hold a hundred less
        other.bank = 8900, other.who = 1;
        richer.bank = 8900, richer.cash = 700;
        late.bank = 8900, late.minute = 1000 + vhowes::kMinutesAfter + 1;
        Start s(account());
        std::string said;
        for (World* w : {&older, &other, &richer, &late}) ++w->load, said += s.play(*w, 40);
        check("another save is none of the debt's", said.empty() && s.book.debts.size() == 1, said);
        World spent;  // the right save, as before the test; half a minute later you pay a hundred dollars yourself
        Start t(account());
        t.play(spent, 30);
        spent.bank = 8900, spent.minute = 1003;
        check("money that looks like the debt later in the game is your own", t.play(spent, 40).empty() && spent.bank == 8900);
        World near;
        near.bank = 8900, near.minute = 1000 + vhowes::kMinutesAfter - 1;
        Start u(account());
        check("the save is written a moment after the booking", u.play(near, 40) == "found bank paid ");
        World busy;
        busy.bank = 8900, busy.busy = true;
        Start v(account());
        check("while another booking is under way nothing is asked", v.play(busy, 30) == "found " && !busy.asked);
        World mine;
        mine.bank = 8900;
        Start m(account());
        m.mine.insert(1);
        check("a debt of this start is its part's to pay, not the look's", m.play(mine, 40).empty() && !mine.asked);
    }
    {
        Book b;  // the wallet: a dollar in, to be taken out again
        b.add(vhowes::booking("money", 0, 1000, 500, 9000, false, 1, 20000));
        World w, more;
        w.cash = 501, more.cash = 530;
        Start s(b.text()), t(b.text());
        check("a dollar the test gave is taken back, and no more", t.play(more, 40).empty() && s.play(w, 40) == "found wallet paid " && w.cash == 500 && w.booked == 1);
        Book full;  // a full wallet: a dollar out first
        full.add(vhowes::booking("money", 0, 1000, 500, 9000, false, -1, 20000));
        World less;
        less.cash = 499;
        Start f(full.text());
        check("a dollar the test took comes back", f.play(less, 40) == "found wallet paid " && less.cash == 500);
        check("money into the account is nothing these rules could take back", Book().add(vhowes::booking("money", 0, 1000, 500, 9000, true, 100, 20000)) == 0);
        Book two;  // the dollar is in the wallet, the hundred are out of the account, and the game closes
        two.add(vhowes::booking("money", 0, 1000, 500, 9000, false, 1, 20000));
        two.add(vhowes::booking("money", 0, 1001, 501, 9000, true, -100, 20000));
        World both;
        both.cash = 501, both.bank = 8900, both.minute = 1002;
        Start d(two.text());
        const std::string said = d.play(both, 60);
        check("two debts in one save: both go back", said == "found bank paid found wallet paid " && both.cash == 500 && both.bank == 9000 && d.book.debts.empty(), said);
    }
    {
        Book b;  // a home for $4,800, half of it back when sold
        const int id = b.add(vhowes::purchase("homes", 0, 1000, 6000, 9000, 4800, 2400, 20000));
        check("a purchase has two ways a save may look", id == 1 && b.find(id)->seen.size() == 2);
        World bank, wallet;
        bank.cash = 6000, bank.bank = 4200, wallet.cash = 1200, wallet.bank = 9000;
        Start s(b.text()), t(b.text());
        check("paid by the account: back", s.play(bank, 40) == "found bank paid " && bank.bank == 9000 && bank.cash == 6000);
        check("paid by the wallet: back", t.play(wallet, 40) == "found wallet paid " && wallet.cash == 6000 && wallet.bank == 9000);
        World sold;  // the game closed after the sale: nobody had written that down before
        sold.cash = 8400, sold.bank = 4200, sold.minute = 1003;
        Start u(b.text());
        check("a way a save looks that nobody saw is not booked", u.play(sold, 40).empty());
        Book c = b;
        check("the money moved while the debt was open: that is written down", c.find(id)->saw(1002, 8400, 4200) && !c.find(id)->saw(1003, 8400, 4200) && c.find(id)->seen.size() == 3);
        World sold2;
        sold2.cash = 8400, sold2.bank = 4200, sold2.minute = 1003;
        Start v(c.text());
        const std::string said = v.play(sold2, 60);
        check("... and such a save gets the price back and the sale taken out", said == "found bank wallet paid " && sold2.cash == 6000 && sold2.bank == 9000 && sold2.booked == 2, said);
        check("the money as before the test is never a way a save of the debt looks", !b.find(id)->saw(1002, 6000, 9000) && !b.find(id)->holds(0, 1002, 6000, 9000));
        World poor;  // more is gone than the price: somebody else took money too
        poor.cash = 6000, poor.bank = 4000, poor.minute = 1003;
        c = b;
        c.find(id)->saw(1002, 6000, 4000);
        Start x(c.text());
        check("more is gone than the price: nothing is given, the debt stays", x.play(poor, 40) == "found not-paid " && poor.bank == 4000 && !poor.asked && x.book.debts.size() == 1);
    }
    {
        Book b;
        check("a bail nobody can pay is no debt", b.add(vhowes::purchase("bail", 0, 1000, 300, 2000, 5000, 0, 20000)) == 0 && b.debts.empty());
        const int id = b.add(vhowes::purchase("bail", 1, 77000, 300, 90000, 5000, 0, 20000));
        check("a bail out of the account", id == 1 && b.find(id)->seen.size() == 1 && b.find(id)->seen[0].bank == 85000);
        World w;
        w.who = 1, w.minute = 77002, w.cash = 300, w.bank = 85000;
        Start s(b.text());
        check("... comes back in the save that holds it", s.play(w, 40) == "found bank paid " && w.bank == 90000);
    }
    {  // the game's own arrest takes its fee out of the account and empties the wallet (2026-12-28: $15,000 and $50)
        Book b;
        b.add(vhowes::arrested(0, 1000, 50, 90000, 15000, 15050, 20000));
        World w;
        w.minute = 1003, w.cash = 0, w.bank = 75000;
        Start s(b.text());
        const std::string said = s.play(w, 60);
        check("an arrest: the fee and what was in the wallet", said == "found bank wallet paid " && w.bank == 90000 && w.cash == 50 && s.book.debts.empty(), said);
    }
    {
        Book b;
        b.read(account());
        Debt* d = b.find(1);
        for (int i = 0; i < 40; ++i) d->saw(1000 + i, 500, 8000 + i);
        check("the ways it began with stay when many more are seen", d->seen.size() == vhowes::kMostSeen && d->seen[0].bank == 8900);
        b.add(vhowes::purchase("homes", 1, 5, 6000, 9000, 4800, 2400, 20010));
        Book again;
        again.read(b.text());
        check("written and read: the same", again.text() == b.text() && again.debts.size() == 2 && again.debts[1].part == "homes" && again.debts[1].who == 1 && again.debts[1].sale == 2400);
        Book broken;
        broken.read("# a comment\ndebt 1 money 0 500 9000 100 0 20000 1000 500\ndebt 2 money 0 -5 9000 100 0 20000 1000 500 8900\ndebt x\nhello\ndebt 3 money 0 500 9000 100 0 20000 1000 500 8900\n");
        check("a line that cannot be read is no debt", broken.debts.size() == 1 && broken.debts[0].id == 3);
        check("after thirty days it is not looked for any more", b.tooOld(20000 + vhowes::kDaysKept) == 0 && b.tooOld(20001 + vhowes::kDaysKept) == 1 && b.debts.size() == 1 && b.debts[0].part == "homes");
        check("a new debt gets a number of its own", b.add(vhowes::booking("money", 0, 1, 1, 1000, true, -100, 20040)) == 3);
        check("a struck one is gone, an unknown one is not struck", b.strike(3) && !b.strike(3) && b.debts.size() == 1);
    }
}

// ---- the files beside the menu
void put(const fs::path& file, const std::string& text) {
    std::error_code e;
    fs::create_directories(file.parent_path(), e);
    std::ofstream(file, std::ios::binary) << text;
}
std::string get(const fs::path& file) {
    std::string text;
    return filecore::readWhole(file, text) == filecore::Read::done ? text : std::string("<none>");
}
bool is(const fs::path& file) { std::error_code e; return fs::exists(file, e); }

fs::path fresh(const fs::path& work, const char* name) {  // the menu's folder as the player has it
    std::error_code e;
    const fs::path home = work / name / "VINCO";
    fs::remove_all(work / name, e);
    put(home / "VINCO_Launch.ini", "lang=en\r\nshow=1\r\n");
    put(home / "VINCO_LuaMods.ini", "# which mods run\nbetter-life=on\npartner=off\n");
    put(home / "VINCO_Positions.ini", "# places\nHome\t1\t2\t3\t0\n");
    put(home / "VINCO_Stats.ini", "play_seconds=10\n");
    put(home / "VINCO_Backups" / "Settings_20261201-100000_before-load.ini", "old\n");
    put(home / "notes.txt", "mine\n");
    put(work / name / "outside.txt", "mine\n");
    return home;
}
void run(const fs::path& home) {  // what a run of the release test does to them
    put(home / "VINCO_Launch.ini", "lang=de\nshow=1\n");
    put(home / "VINCO_LuaMods.ini", "# which mods run\nbetter-life=off\npartner=off\narena=off\n");
    put(home / "VINCO_Positions.ini", "# places\nHome\t1\t2\t3\t0\nVINCO release test\t4\t5\t6\t0\n");
    put(home / "VINCO_Profile_1.ini", "toggle\tView\tMinimap\t1\n");
    put(home / "VINCO_Stats.ini", "play_seconds=99\n");
    put(home / "lang" / "qaa.txt", "# language: Release test\n");
    put(home / "props" / "VINCO release test.txt", "a prop\n");
    put(home / "radio-test" / "tone.wav", "RIFF");
    put(home / "VINCO_RadioFile-test.txt", "x\n");
    put(home / "VINCO_Backups" / "Settings_20261226-030829_before-profile.ini", "with a switch of the test\n");
    put(home / "notes.txt", "mine, changed\n");
}

void files(const fs::path& work) {
    using vhclose::Kept;
    using vhclose::Kind;
    int newer = 0;
    check("values: the same with other line ends is the same", vhclose::differs(Kind::values, "lang=en\r\nshow=1\r\n", "# x\nshow=1\nlang=en\n", &newer).empty() && !newer);
    auto d = vhclose::differs(Kind::values, "lang=en\nshow=1\nold=3\n", "lang=de\nshow=1\nfresh=0\n", &newer);
    check("values: a key that stands otherwise or is gone is said, a new key is only counted", d.size() == 2 && d[0] == "\"lang=en\" is now \"lang=de\"" && d[1] == "\"old=3\" is gone" && newer == 1,
          d.empty() ? "nothing" : d[0]);
    d = vhclose::differs(Kind::list, "a\nb\n", "a\nb\nb\nc\n", nullptr);
    check("a list: every new line counts, also a second one of the same", d.size() == 2 && d[0] == "\"b\" is new" && d[1] == "\"c\" is new", std::to_string(d.size()));
    check("a file that is only put back is not judged", vhclose::differs(Kind::kept, "a\n", "b\n", nullptr).empty());

    std::string why, said;
    {
        const fs::path home = fresh(work, "closed");
        const Kept k{home};
        check("nothing kept, nothing to put back", !k.there() && k.back(&said));
        check("at START the files are copied", k.take(&why) && k.there() && get(k.to() / "files" / "VINCO_Launch.ini") == "lang=en\r\nshow=1\r\n", why);
        int count = 0;
        check("right after START nothing differs", k.changed(&count, &newer).empty() && count >= 3);
        run(home);
        newer = 0;
        const auto changed = k.changed(nullptr, &newer);
        std::string all;
        for (const auto& c : changed) all += c + " | ";
        const auto has = [&all](const char* what) { return all.find(what) != std::string::npos; };
        check("after the run every change is named", has("VINCO_Launch.ini: \"lang=en\" is now \"lang=de\"") && has("VINCO_LuaMods.ini: \"better-life=on\" is now \"better-life=off\"") &&
              has("VINCO_Positions.ini: \"VINCO release test") && has("VINCO_Profile_1.ini: ") && has("lang/qaa.txt is still there") && has("radio-test is still there") && changed.size() == 8, all);
        check("a mod that got a line of its own is counted, not judged", newer == 1 && !has("arena"));
        // the game closes here. The next start:
        check("the next start puts everything back", k.back(&said) && said == "3 files put back, 5 removed, 1 settings snapshots set aside", said);
        check("the language, the mods and the list are as at START, byte for byte", get(home / "VINCO_Launch.ini") == "lang=en\r\nshow=1\r\n" && get(home / "VINCO_LuaMods.ini") == "# which mods run\nbetter-life=on\npartner=off\n" &&
              get(home / "VINCO_Positions.ini") == "# places\nHome\t1\t2\t3\t0\n");
        check("what was not there at START is gone", !is(home / "VINCO_Profile_1.ini") && !is(home / "lang" / "qaa.txt") && !is(home / "props" / "VINCO release test.txt") && !is(home / "radio-test") && !is(home / "VINCO_RadioFile-test.txt"));
        check("the test's settings snapshot is set aside, the player's stays", is(home / "VINCO_Backups" / "Settings_20261226-030829_before-profile.ini.undone") && !is(home / "VINCO_Backups" / "Settings_20261226-030829_before-profile.ini") &&
              is(home / "VINCO_Backups" / "Settings_20261201-100000_before-load.ini"));
        check("a file that is not in the list is never touched", get(home / "VINCO_Stats.ini") == "play_seconds=99\n" && get(home / "notes.txt") == "mine, changed\n" && get(home.parent_path() / "outside.txt") == "mine\n");
        check("the copies are gone, and a second start does nothing", !is(k.to()) && !k.there() && k.back(&said));
    }
    {
        const fs::path home = fresh(work, "ended");
        const Kept k{home};
        k.take(&why), run(home), k.ended();
        check("a run that ended by itself leaves no copies", !is(k.to()) && !k.there());
        check("... and the next start changes nothing", k.back(&said) && get(home / "VINCO_Launch.ini") == "lang=de\nshow=1\n" && is(home / "VINCO_Profile_1.ini"));
        k.take(&why);
        put(k.to() / "ended", "x");  // the folder could not be removed at once
        run(home);
        check("copies that say \"ended\" are never put back", !k.there() && k.back(&said) && get(home / "VINCO_Launch.ini") == "lang=de\nshow=1\n" && !is(k.to()));
    }
    {
        const fs::path home = fresh(work, "own");
        put(home / "lang" / "qaa.txt", "the player's own\n");  // somebody has a file of that name
        const Kept k{home};
        k.take(&why), run(home);
        put(home / "lang" / "qaa.txt", "the player's own\n");
        check("what was the player's before START is not removed", k.back(&said) && get(home / "lang" / "qaa.txt") == "the player's own\n");
    }
    {
        const fs::path home = fresh(work, "list");
        const Kept k{home};
        k.take(&why);
        put(home.parent_path() / "outside.txt", "mine\n");
        std::string list = get(k.to() / "whole.txt");
        list += "file\t../outside.txt\t0\nown\t../outside.txt\t0\nfile\tnotes.txt\t0\nown\tVINCO_Stats.ini\t0\nsnapshot\t../x\n";
        put(k.to() / "whole.txt", list);
        check("a line of the list that leads elsewhere is not followed", k.back(&said) && get(home.parent_path() / "outside.txt") == "mine\n" && get(home / "notes.txt") == "mine\n" && is(home / "VINCO_Stats.ini"), said);
    }
    {
        const fs::path home = fresh(work, "twice");
        const Kept k{home};
        k.take(&why), run(home);
        check("a new START does not write over the copy of a closed game", !k.take(&why) && k.there() && get(k.to() / "files" / "VINCO_Launch.ini") == "lang=en\r\nshow=1\r\n", why);
        put(k.to() / "files" / "VINCO_LuaMods.ini.part", "half");  // rubbish of a write that broke off does not stand in the way
        std::error_code e;
        fs::remove(k.to() / "files" / "VINCO_Positions.ini", e);  // a copy is gone: that file cannot be put back, and the copies stay
        check("a copy that is gone is said, and the rest stays to be tried again", !k.back(&said) && said.find("NOT in their place: VINCO_Positions.ini") != std::string::npos && k.there() &&
              get(home / "VINCO_Launch.ini") == "lang=en\r\nshow=1\r\n", said);
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("releaseclosetest <folder to work in>"), 2;
    owes();
    files(fs::u8path(argv[1]));
    return vtest::finish("releaseclosetest");
}
