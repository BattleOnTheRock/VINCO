// The save builder without a game (menu/save_builder.h): the parts and their limits, templates as files from anybody, and the steps one
// after the other: stopped, late, refused, a fault, a game that stands still. No save is read or written here, not even a made-up one.
#include <functional>
#include <set>
#include "support/check.h"
#include "../menu/save_builder.h"

using namespace vhbuild;
using vtest::check;

namespace {
Plan with(std::initializer_list<std::pair<int, int>> values) {
    Plan p{};
    for (const auto& [part, value] : values) p[static_cast<std::size_t>(part)] = value;
    return p;
}
std::string file(const std::string& lines) { return std::string(kFirstLine) + "\n" + lines; }

// A game in which every part takes two looks, unless the test says something else.
struct Pretend : Game {
    std::string end, copyFails, said;  // said: what was asked of it, in order
    bool still = false;
    int copies = 0;
    std::function<Step(int part, int value, int look)> answer = [](int, int, int look) { return look < 2 ? Step{What::going, look, "on it"} : Step{What::done, 0, "there"}; };
    int look = 0;
    std::string mustEnd() override { return end; }
    bool rests() override { return still; }
    std::string copySaves() override { return ++copies, said += "copy ", copyFails; }
    Step begin(int part, int value) override {
        said += std::string(info(part).key) + "=" + std::to_string(value) + " ";
        return answer(part, value, look = 0);
    }
    Step goOn(int part, int value) override { return answer(part, value, ++look); }
    Step leave(int part, bool late) override {
        said += std::string(late ? "late:" : "stop:") + info(part).key + " ";
        return {What::going, 0, "half of it"};
    }
};
uint64_t g_now = 1000;
void ticks(Run& run, Game& game, uint64_t ms) {
    for (const uint64_t end = g_now + ms; g_now < end;) run.tick(game, g_now += 100);
}
const Line& of(const Run& run, int part) { return run.lines()[static_cast<std::size_t>(part)]; }

void parts_() {
    std::set<std::string> keys;
    bool rising = true, limits = true;
    for (int i = 0; i < kParts; ++i) {
        const Info& p = info(i);
        keys.insert(p.key);
        rising = rising && p.values.size() >= 2 && p.values[0] == 0;
        for (std::size_t k = 1; k < p.values.size(); ++k) rising = rising && p.values[k] > p.values[k - 1];
        for (const int v : p.values) limits = limits && within(i, v);
        limits = limits && !within(i, p.values.back() + 1) && !within(i, -1);
    }
    check("every part has a name of its own", keys.size() == kParts);
    check("the choices begin with off and rise", rising);
    check("every choice is within its limits, one more is not", limits);
    check("training 1 is no choice", !within(TRAINING, 1));
    check("the wallet stays below what the game books at once", info(WALLET).values.back() == 20000 && info(ACCOUNT).values.back() == 2000000);
    check("so many clothes were never tried: a trial", info(CLOTHES).sure == Sure::trial);
    bool good = true;
    for (const Template& t : ours()) {
        good = good && chosen(t.plan) > 0;
        for (int i = 0; i < kParts; ++i) good = good && within(i, t.plan[static_cast<std::size_t>(i)]);
    }
    check("our own templates keep to the limits", good);
    check("the last one has every part it can have alone", chosen(ours()[3].plan) == kParts - 1 && !ours()[3].plan[COPIES]);
}

void files() {
    bool same = true, small = true;
    for (const Template& t : ours()) {
        const std::string text = textOf(t.plan);
        const Read r = planOf(text);
        same = same && r.ok && !r.left && r.plan == t.plan;
        small = small && text.size() < kTextMost;
    }
    check("written and read again: the same", same);
    check("a file of ours fits", small);
    check("nothing chosen is a template as well", planOf(textOf({})).ok && !chosen(planOf(textOf({})).plan));

    check("not ours: not used", !planOf("wallet=5000\n").ok && !planOf("").ok && !planOf("{\"wallet\":5000}").ok);
    check("a later form: not used", !planOf("VINCO save template 2\nwallet=5000\n").ok && !planOf("VINCO save template 10\n").ok);
    check("too large: not used", !planOf(file(std::string(kTextMost, '#'))).ok);
    check("a zero byte: not used", !planOf(file(std::string("wallet=50\0""00\n", 13))).ok);
    const Read win = planOf("\xEF\xBB\xBFVINCO save template 1\r\n\r\n# mine\r\nwallet=5000\r\nmap=1");
    check("as Windows writes it, without a last line end", win.ok && !win.left && win.plan == with({{WALLET, 5000}, {WHOLE_MAP, 1}}));

    const auto out = [](const char* line) {
        const Read r = planOf(file(std::string(line) + "\nmap=1\n"));
        return r.ok && r.left == 1 && r.plan == with({{WHOLE_MAP, 1}});
    };
    check("an unknown name is left out", out("missions=100") && out("Wallet=5000") && out("wallet =5000") && out("../map=1"));
    check("above the most: left out, not cut down", out("wallet=20001") && out("account=9999999") && out("garages=2"));
    check("below the least: left out", out("training=1") && out("wallet=1") && out("wallet=-5000"));
    check("no number: left out", out("wallet=") && out("wallet") && out("wallet=5e3") && out("wallet=0x10") && out("wallet=5000$") && out("wallet= 5000") && out("=5000"));
    check("a number that would run over: left out", out("wallet=4294972296") && out("wallet=99999999999999999999999999"));
    const Read twice = planOf(file("wallet=5000\nwallet=20000\n"));
    check("twice: the first one counts", twice.left == 1 && twice.plan == with({{WALLET, 5000}}));
    const Read wrong = planOf(file("wallet=999999\nwallet=5000\n"));
    check("a wrong one does not take the place of a right one", wrong.left == 1 && wrong.plan == with({{WALLET, 5000}}));
    const Read between = planOf(file("wallet=1234\n"));
    check("a number between two choices is kept", between.ok && between.plan == with({{WALLET, 1234}}));
    check("off, said in words", planOf(file("wallet=0\n")).left == 0);
}

void spreads() {
    check("spread: over the whole list", spread(100, 5) == std::vector<std::size_t>{0, 20, 40, 60, 80});
    check("spread: no more than there are", spread(3, 5) == std::vector<std::size_t>{0, 1, 2} && spread(0, 5).empty());
    check("spread: every one", spread(4, 1000000).size() == 4);
}

void steps() {
    const Plan plan = with({{WALLET, 5000}, {TRAINING, 4}, {WHOLE_MAP, 1}});
    {
        Pretend game;
        Run run;
        check("nothing chosen: does not begin", !run.begin({}, g_now) && !run.ran());
        check("begins", run.begin(plan, g_now) && run.running() && !run.begin(plan, g_now));
        ticks(run, game, 5000);
        check("the copy first, then in order", game.said == "copy wallet=5000 training=4 map=1 " && game.copies == 1, game.said);
        check("to its end", !run.running() && run.ran() && run.why().empty() && run.count(What::done) == 3 && run.count(What::off) == kParts - 3);
        check("its words are kept", of(run, TRAINING).words == "there");
        check("again: from the beginning, with the copy", run.begin(plan, g_now) && of(run, WALLET).what == What::waiting && (ticks(run, game, 5000), game.copies == 2));
    }
    {
        Pretend game;
        game.copyFails = "the disk is full";
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        check("no copy: nothing is changed", game.said == "copy " && !run.running() && run.why() == "the disk is full" && run.count(What::waiting) == 3);
    }
    {
        Pretend game;
        game.answer = [](int part, int, int) { return part == TRAINING ? Step{What::refused, 0, "not now"} : Step{What::done, 0, "there"}; };
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        check("one that is refused does not stop the others", run.why().empty() && of(run, TRAINING).what == What::refused && of(run, TRAINING).words == "not now" && of(run, WHOLE_MAP).what == What::done);
    }
    {
        Pretend game;
        game.answer = [](int part, int, int) { return part == TRAINING ? Step{What::fault, 0, "do not save"} : Step{What::done, 0, "there"}; };
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        check("a fault ends everything", !run.running() && run.faulted() && run.why() == "do not save" && of(run, WALLET).what == What::done && of(run, WHOLE_MAP).what == What::waiting);
        check("and is forgotten with the next beginning", run.begin(plan, g_now) && !run.faulted());
    }
}

void ends() {
    const Plan plan = with({{WALLET, 5000}, {TRAINING, 4}, {WHOLE_MAP, 1}});
    const auto stuck = [](int part, int, int look) { return part == TRAINING ? Step{What::going, look == 0 ? 0 : 3, "3 of 6"} : Step{What::done, 0, "there"}; };
    {
        Pretend game;
        game.answer = stuck;
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        check("under way", of(run, TRAINING).what == What::going && of(run, TRAINING).words == "3 of 6");
        run.stop(game, "you stopped it");
        check("stopped in the middle: what has changed is said", of(run, TRAINING).what == What::stopped && of(run, TRAINING).words == "half of it" && of(run, WHOLE_MAP).what == What::waiting);
        check("and why", !run.running() && run.why() == "you stopped it" && game.said.find("stop:training") != std::string::npos);
        const std::string before = game.said;
        ticks(run, game, 5000), run.stop(game, "again");
        check("after that nothing is asked of the game", game.said == before && run.why() == "you stopped it");
    }
    {
        Pretend game;
        game.answer = stuck;
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        game.end = "a mission began", ticks(run, game, 100);
        check("a mission ends it", !run.running() && run.why() == "a mission began" && of(run, WALLET).what == What::done && of(run, WHOLE_MAP).what == What::waiting);
    }
    {
        Pretend game;
        game.end = "a mission began";
        Run run;
        run.begin(plan, g_now), ticks(run, game, 1000);
        check("a mission at the beginning: not even the copy", game.said.empty() && !run.running());
    }
    {
        Pretend game;
        game.answer = stuck;
        Run run;
        run.begin(plan, g_now), ticks(run, game, Run::kPatience - 2000);
        check("it has time", of(run, TRAINING).what == What::going);
        ticks(run, game, 5000);
        check("no step further for too long: left, and the next one comes", of(run, TRAINING).what == What::partly && of(run, WHOLE_MAP).what == What::done && !run.running() && run.why().empty() &&
                                                                              game.said.find("late:training") != std::string::npos);
    }
    {
        Pretend game;
        game.answer = [](int part, int, int look) { return part == TRAINING && look < 1500 ? Step{What::going, look, "on it"} : Step{What::done, 0, "there"}; };
        Run run;
        run.begin(plan, g_now), ticks(run, game, 160000);
        check("a long part that gets on is left alone", of(run, TRAINING).what == What::done);
    }
    {
        Pretend game;
        game.answer = stuck;
        Run run;
        run.begin(plan, g_now), ticks(run, game, 5000);
        game.still = true;
        const std::string before = game.said;
        ticks(run, game, 10 * Run::kPatience);
        check("while the game stands still nothing is asked and no time passes", run.running() && of(run, TRAINING).what == What::going && game.said == before);
        game.still = false, ticks(run, game, 1000);
        check("then it goes on", run.running() && of(run, TRAINING).what == What::going);
        game.still = true, run.stop(game, "you stopped it");
        check("it can be stopped meanwhile", !run.running() && of(run, TRAINING).what == What::stopped);
    }
}
}  // namespace

int main() {
    parts_(), files(), spreads(), steps(), ends();
    return vtest::finish("savebuildertest");
}
