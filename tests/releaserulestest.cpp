// The rules of the release test that need no game: the picture of two people, a car in a mirror that never rests, a star to measure with,
// the words of VINCO_ReleaseTest.txt, and the rounds: what is asked next, what is kept over a crash, the lines a script reads.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "../menu/release_rounds.h"
#include "../menu/release_rules.h"
#include "support/check.h"

using namespace vhrules;

namespace {
void people() {
    for (int turn = 0; turn < 16; ++turn) {
        const float h = 0.3926991f * static_cast<float>(turn);
        const Point you = {100.f, -50.f, 12.f};
        for (const int side : {1, -1}) {
            const Pair p = sideBySide(you, h, side);
            const std::string name = " (" + std::to_string(turn) + ", " + std::to_string(side) + ")";
            check("both side by side, whole" + name, pictureFault(p.view, you, p.other).empty(), pictureFault(p.view, you, p.other));
            const Box b = boxOf(p.view, p.other);
            check("large enough to be measured by eye" + name, b.y1 - b.y0 > 0.5f, std::to_string(b.y1 - b.y0));
            check("above the dark strip" + name, b.y1 < 0.857f, std::to_string(b.y1));
            const float ex = p.view.eye.x - p.other.x, ey = p.view.eye.y - p.other.y;
            check("from the front" + name, (ex * -std::sin(p.heading) + ey * std::cos(p.heading)) / std::hypot(ex, ey) > 0.9f);
        }
        // how it was: the camera behind your back, the other one 3.2 m ahead of you
        const View behind = {stepFrom(you, h, -3.f, 0.f, 0.6f), stepFrom(you, h, 1.f, 0.f, 0.4f), 45.f};
        check("behind your back is found out", pictureFault(behind, you, stepFrom(you, h, 3.2f, 0.f)) == "you stand in front of the other person", pictureFault(behind, you, stepFrom(you, h, 3.2f, 0.f)));
    }
    const Pair p = sideBySide({}, 0.f, 1);
    check("a step to the side stays in the picture", pictureFault(p.view, {-0.15f, 0.1f, 0.f}, {p.other.x + 0.15f, p.other.y, 0.05f}).empty());
    check("one who walked away does not", pictureFault(p.view, {}, {p.other.x + 6.f, p.other.y, 0.f}) == "the other person is not whole in the picture");
    check("nor you", pictureFault(p.view, {-6.f, 0.f, 0.f}, p.other) == "you are not whole in the picture");
    check("one behind the camera", !boxOf(p.view, {0.f, 30.f, 0.f}).whole);
}

constexpr int kWide = 80, kHigh = 80;
using Picture = std::vector<uint8_t>;
struct Scene {
    std::array<Picture, kLooks> looks;
    unsigned seed = 7;
    unsigned next() { return seed = seed * 1103515245u + 12345u, seed >> 16 & 0x7FFF; }
    Scene() { for (Picture& p : looks) p.assign(static_cast<std::size_t>(kWide * kHigh * 3), 90); }
    void paint(int look, int x, int y, int w, int h, uint8_t shade) {
        for (int j = std::max(0, y); j < std::min(kHigh, y + h); ++j)
            for (int i = std::max(0, x); i < std::min(kWide, x + w); ++i)
                for (int k = 0; k < 3; ++k) looks[static_cast<std::size_t>(look)][static_cast<std::size_t>((j * kWide + i) * 3 + k)] = shade;
    }
    void car() { for (const int look : {1, 3, 5}) paint(look, 36, 40, 10, 6, 200); }      // about one percent of the glass
    void traffic() {                                                                  // each time somewhere else, and more of it than the car
        for (int look = 0; look < static_cast<int>(kLooks); ++look)
            for (int n = 0; n < 5; ++n) paint(look, static_cast<int>(next() % 70), 48 + static_cast<int>(next() % 24), 12, 7, static_cast<uint8_t>(130 + next() % 110));
    }
    Reflection result() const {
        std::array<Glass, kLooks> g;
        for (std::size_t i = 0; i < kLooks; ++i) g[i] = {looks[i].data(), looks[i].size(), kWide};
        return reflected(g);
    }
};
std::string text(const Reflection& r) { return std::to_string(r.follows) + " follow, " + std::to_string(r.chance) + " by chance, " + std::to_string(r.moved) + " moved"; }
void mirror() {
    {
        Scene s;
        s.car();
        check("a quiet road and the car", s.result().seen == Seen::yes, text(s.result()));
    }
    int right = 0, wrong = 0;
    for (unsigned seed = 1; seed <= 200; ++seed) {
        Scene s;
        s.seed = seed;
        s.traffic(), s.car();
        right += s.result().seen == Seen::yes;
        check("traffic never makes a car that shows a fault", s.result().seen != Seen::no, text(s.result()));
        Scene none;
        none.seed = seed;
        none.traffic();
        wrong += none.result().seen == Seen::yes;
        check("no car in heavy traffic is not decided against it", none.result().seen != Seen::no, text(none.result()));
    }
    check("the car shows in spite of the traffic", right >= 160, std::to_string(right) + " of 200");
    check("traffic is hardly ever taken for the car", wrong <= 2, std::to_string(wrong) + " of 200");
    check("a glass at rest that shows no car", Scene().result().seen == Seen::no);
    Scene darker;  // the light goes in the middle of it
    for (int look = 3; look < static_cast<int>(kLooks); ++look) darker.paint(look, 0, 0, kWide, kHigh, 40);
    check("another light is no car, and no verdict against one", darker.result().seen == Seen::unknown, text(darker.result()));
    Scene once;
    once.paint(1, 36, 40, 10, 6, 200);
    check("something that is there only the first time is no car", once.result().seen != Seen::yes, text(once.result()));
    std::array<Glass, kLooks> none{};
    check("no pictures, no verdict", reflected(none).seen == Seen::unknown);
    Scene s;
    s.looks[3].resize(600);
    check("a picture of another size, no verdict", s.result().seen == Seen::unknown);
}

struct Run { Star end = Star::wait; int asked = 0, reads = 0; uint64_t ms = 0, firstRead = 0; };
template <class Stars>
Run star(Stars stars) {  // stars(ms, asked, ms of the last time one was asked for)
    StarWatch w;
    Run r;
    uint64_t at = 0;
    for (; r.ms < 120000; r.ms += 20) {
        const Star s = w.tick(r.ms, stars(r.ms, r.asked, at));
        if (s == Star::ask) ++r.asked, at = r.ms;
        if (s == Star::read && !r.reads++) r.firstRead = r.ms;
        if (s == Star::done || s == Star::none) return r.end = s, r;
    }
    return r;
}
void stars() {
    Run r = star([](uint64_t ms, int asked, uint64_t at) { return asked && ms > at + 300 ? 1 : 0; });
    check("one is asked for after a quiet moment, and it is measured", r.end == Star::done && r.asked == 1 && r.reads == 8 && r.firstRead >= 2500 + 300 + 4000, std::to_string(r.reads) + " reads, first " + std::to_string(r.firstRead));
    r = star([](uint64_t ms, int asked, uint64_t at) { return ms < 1000 ? 2 : asked && ms > at + 100 ? 1 : 0; });
    check("stars from before go first", r.end == Star::done && r.firstRead >= 1000 + 2500 + 4000);
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked >= 2 && ms > at + 100 ? 1 : 0; });
    check("the first one was lost: asked again", r.end == Star::done && r.asked == 2);
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked == 1 ? (ms > at + 100 && ms < at + 5000 ? 1 : 0) : asked == 2 && ms > at + 100; });
    check("it went while it was measured: from the beginning", r.end == Star::done && r.asked == 2 && r.ms > 13000);
    r = star([](uint64_t, int, uint64_t) { return 0; });
    check("none ever comes: three times, then it is said", r.end == Star::none && r.asked == 3 && !r.reads && r.ms < StarWatch::kMost);
    r = star([](uint64_t, int, uint64_t) { return 1; });
    check("one that cannot be taken away is measured too", r.end == Star::done && r.ms < StarWatch::kMost, std::to_string(r.ms));
    r = star([](uint64_t ms, int asked, uint64_t at) { return asked && ms > at + 2400 && ms < at + 10300 ? 1 : 0; });
    check("the longest way ends in time", r.end == Star::none && r.asked == 3 && r.ms <= StarWatch::kMost, std::to_string(r.ms));
}

void words() {
    const auto is = [](const Newest& n, bool all, bool clothes, bool cars, bool mirror, bool wide) { return n.all == all && n.clothes == clothes && n.cars == cars && n.mirror == mirror && n.wideOnly == wide; };
    check("newest is all of it", is(newestOf({"newest"}), true, false, false, false, false) && is(newestOf({"newest", "clothes", "cars", "mirror"}), true, false, false, false, false));
    check("clothes alone", is(newestOf({"clothes"}), false, true, false, false, false));
    check("cars alone", is(newestOf({"cars"}), false, false, true, false, false));
    check("both, with something else", is(newestOf({"cars", "clothes", "rows"}), false, true, true, false, false));
    check("the mirrors as before", is(newestOf({"mirror"}), false, false, false, true, false) && is(newestOf({"mirrorwide"}), false, false, false, true, true) && is(newestOf({"mirror", "mirrorwide"}), false, false, false, true, false));
    check("none of them", is(newestOf({"rows", "studios"}), false, false, false, false, false));
}
void card() {
    check("the card says what it has just read", cardSays(100000, 99500, 2) == "says 2 see you" && cardSays(100000, 98000, 0) == "says 0 see you");
    check("a card that never looked says no number", cardSays(100000, 0, 0).find("does not look") == 0 && cardSays(500, 0, 0).find("does not look") == 0);
    check("an old number is none either", cardSays(100000, 97999, 3).find("does not look") == 0 && cardSays(100000, 97999, 3).find('3') == std::string::npos);
}

std::string numbers(const std::vector<vhround::Asked>& list) {
    std::string out;
    for (const auto& q : list) out += (out.empty() ? "" : " ") + std::to_string(q.nr);
    return out;
}
const char* const kList = "# a comment\n1|a|600|probe|One\r\n2|a|600|probe|Two\n3|a|600|probe|Three\n4|b|1000|widgets|Four\n5|b|100|mod:pet/the ball ; the dog|Five|pet\n1|b|5|probe|Twice\n6|c|5|probe|Yours\n7|b|0|probe|No time\n8|b|9\n";
void rounds() {
    using namespace vhround;
    const auto list = readList(kList);
    check("the list: whole lines, no number twice, nothing of round c", numbers(list) == "1 2 3 4 5", numbers(list));
    check("who waits", list[4].waits == "pet" && list[0].waits.empty() && list[4].title == "Five");
    Book b;
    check("a: its own", numbers(b.todo(list, 'a')) == "1 2 3" && b.left(list, 'a') == 3);
    check("b takes over what a left open, and begins with it", numbers(b.todo(list, 'b')) == "1 2 3 4 5" && b.left(list, 'b') == 5);
    check("only what fits into 25 minutes, a shorter one instead", numbers(fits(b.todo(list, 'b'), {}, 0)) == "1 2 5", numbers(fits(b.todo(list, 'b'), {}, 0)));
    check("nothing twice in one block, and the time that is gone counts", numbers(fits(b.todo(list, 'b'), {1, 5}, 700)) == "2", numbers(fits(b.todo(list, 'b'), {1, 5}, 700)));

    b.begin(1), b.done(1, "answered"), b.begin(2), b.done(2, "unclear"), b.begin(3);
    Book after;  // the game went away during 3: the file is all that is left
    after.read(b.text());
    check("what was begun is named once", after.broken() == std::vector<int>{3} && after.broken().empty());
    check("a crash is asked once more", after.open(3) && !after.leftOut(3) && !after.open(1) && after.open(2));
    check("what was never asked comes before what was asked once", numbers(after.todo(list, 'b')) == "4 5 2 3", numbers(after.todo(list, 'b')));
    after.begin(3);
    Book third;
    third.read(after.text());
    third.broken();
    check("the second time it is left out, and is no longer open", third.leftOut(3) && !third.open(3) && third.left(list, 'a') == 1);
    third.begin(2), third.done(2, "unclear");
    check("unclear twice: enough", !third.open(2) && !third.leftOut(2) && third.left(list, 'a') == 0);
    Book again;
    again.read(third.text());
    again.again(list, 'a');
    check("from the start: only that round", again.left(list, 'a') == 3);
    b.neverMind(3);
    check("stopped by you is no try", b.tries(3) == 0 && b.open(3));
    Book torn;
    torn.read("x|1|answered|-\n9|\n|||\n4|1|answered|-\n5|-3|answered|-");
    check("a torn file: the whole lines count", !torn.open(4) && torn.open(5) && torn.open(9));

    check("the lines, word for word", begun('a', 12, 1310) == "ROUND a begun: 12 questions, about 22 min" && asks('b', 42) == "ROUND b question 42 begun" &&
          answers('a', 42, "unclear", 63) == "ROUND a question 42 done: unclear 63 s" && vhround::over('b', 3, 1, 2, 0) == "ROUND b over: 3 answered, 1 unclear, 2 skipped, 0 left");
    {   // the camera of the game, turned by the mouse one way or the other
        const auto turns = [](float pitch, float perStep) {
            vhround::LevelCamera c;
            int n = 0;
            for (; n < 900; ++n) {
                const int by = c.step(pitch);
                if (!by && !c.on) break;
                pitch = std::clamp(pitch + perStep * static_cast<float>(by), -1.45f, 1.45f);
            }
            return std::pair{pitch, n};
        };
        check("camera straight down: level again", std::abs(turns(-1.4f, .002f).first) < .25f && turns(-1.4f, .002f).second < 100);
        check("the other way round, too", std::abs(turns(-1.4f, -.002f).first) < .25f && turns(1.4f, .002f).second < 200 && std::abs(turns(1.4f, .002f).first) < .25f);
        check("level enough: left alone", turns(-.4f, .002f).second == 0);
        check("held by something: it gives up", [] { vhround::LevelCamera c; int moved = 0; for (int i = 0; i < 2000; ++i) moved += c.step(-1.4f) != 0; return moved <= 601; }());
    }
    check("the mouse looks", heard("look 12 -7").what == Said::look && heard("look 12 -7").dx == 12 && heard("look 12 -7").dy == -7 && heard("look 900 -900").dx == 80 && heard("look 900 -900").dy == -80 && heard("look 3").what == Said::nothing);
    check("the real mouse", heard("hand aim fire").what == Said::hand && heard("hand aim fire").nr == 3 && heard("hand aim").nr == 2 && heard("hand run").nr == 4 && heard("hand fire").nr == 1 && heard("hand ").what == Said::hand && heard("hand ").nr == 0);
    check("what the probe says", heard("begun 38").nr == 38 && heard("done 38 skipped").text == "skipped" && heard("waits a mission runs").text == "a mission runs" &&
          heard("done 38 maybe").what == Said::nothing && heard("begun x").what == Said::nothing && heard("").what == Said::nothing);
    // On 2026-12-25 the last question of a block was measured and answered, its last word was lost, and it counted as skipped.
    check("nobody said what became of the last question: it was asked, so it is not skipped", untold(false) == "unclear" && untold(true) == "skipped");
    Book last;
    last.begin(4), last.done(4, untold(false));
    check("and it is asked once more", last.open(4) && last.tries(4) == 1);

    // The book of that run, and a list whose measuring was changed: only the changed ones are asked, the others stay answered.
    const auto changed = readList("stand|2|1 3 4\n1|a|60|probe|One\n2|a|60|probe|Two\n3|a|60|probe|Three\n4|b|60|probe|Four\n5|b|60|probe|Five\nstand|x|5\n");
    check("the stands of the list", changed.size() == 5 && changed[0].stand == 2 && changed[1].stand == 1 && changed[3].stand == 2 && changed[4].stand == 1);
    Book ran;
    ran.read("1|1|answered|-\n2|1|answered|-\n3|2|unclear|-\n4|1|skipped|crashed");
    check("before it nothing more is open in round a", ran.left(changed, 'a') == 0);
    check("measured in another way: asked anew", ran.changed(changed) == std::vector<int>{1, 3, 4} && numbers(ran.todo(changed, 'a')) == "1 3" && ran.tries(3) == 0 && !ran.leftOut(4), numbers(ran.todo(changed, 'a')));
    ran.begin(1), ran.done(1, "answered"), ran.begin(3), ran.done(3, "unclear"), ran.begin(3), ran.done(3, "unclear");
    Book kept;
    kept.read(ran.text());
    check("that holds over a restart", kept.changed(changed).empty() && !kept.open(1) && !kept.open(3) && kept.text() == ran.text() && ran.text().find("\n1|1|answered|-|2\n") != std::string::npos && ran.text().find("\n2|1|answered|-\n") != std::string::npos, ran.text());

    check("the words", word("round-a").round == 'a' && !word("round-a").again && word("round-b:again").again && !word("round-c").round && !word("round-ab").round && !word("rounds").round);
}
void mirrorAsk() {
    using namespace vhround;
    MirrorTold good;
    good.verdict = good.turned = true, good.ran = 9, good.showed = 6, good.beside = 0.004, good.jump = 0.003;
    check("the mirror: good", mirrorSays(good).how == "answered" && mirrorSays(good).answer == "yes");
    MirrorTold m = good;
    m.jump = 0.0081;
    check("it shakes: no", mirrorSays(m).how == "answered" && mirrorSays(m).answer == "no");
    m = good, m.faults = true;
    check("FAULTS: no", mirrorSays(m).answer == "no");
    m = good, m.fails = 1;
    check("a FAIL: no", mirrorSays(m).answer == "no");
    m = good, m.verdict = false;
    check("no verdict: unclear", mirrorSays(m).how == "unclear" && mirrorSays(m).answer == "open");
    m = good, m.showed = 0, m.fails = 6, m.faults = true;
    check("no glass shows anything: ray tracing may be off, that is no no", mirrorSays(m).how == "unclear" && mirrorSays(m).text.find("ray tracing") != std::string::npos);
    m = good, m.turned = false, m.skipped = "x (no road near)";
    check("no road: unclear, with the reason", mirrorSays(m).how == "unclear" && mirrorSays(m).text.find("no road near") != std::string::npos);
    m = {}, m.skipped = "all (you sit in no car)";
    check("nothing ran: skipped", mirrorSays(m).how == "skipped");
}
void modTests() {
    using namespace vhround;
    const ModAsk whole = modAsk("mod:pet"), two = modAsk("mod:pet/the ball: here ; the \"dog\""), rest = modAsk("mod:pet/!the ball");
    check("a mod, some cases of it, all but some", whole.id == "pet" && whole.cases.empty() && two.id == "pet" && two.cases == std::vector<std::string>{"the ball: here", "the \"dog\""} && !two.without && rest.without && rest.cases.size() == 1);
    const ModAsk there = modAsk("mod:my-plane/which planes stand@-816.0,4358.4,19"), mail = modAsk("mod:pet/a@b");
    check("a place behind it", there.placed && there.cases.size() == 1 && there.cases[0] == "which planes stand" && there.at[0] == -816.f && there.at[2] == 19.f && !mail.placed && mail.cases[0] == "a@b");
    check("no mod", modAsk("probe").id.empty() && modAsk("widgets").id.empty());
    const ModAsk town = modAsk("snowcity@-746.6,2883.5,17.0"), bare = modAsk("snowfield");
    check("a part of the release test is taken to its place too", town.id.empty() && town.word == "snowcity" && town.placed && town.at[1] == 2883.5f && bare.word == "snowfield" && !bare.placed);
    const std::string test = "T.case(\"the ball: here and there\", f)\nT.case(\"another\", f)";
    check("why it cannot be asked", notThere(whole, false, test) == "pet is not installed" && notThere(whole, true, "") == "pet brings no test" && notThere(whole, true, test).empty() &&
          notThere(modAsk("mod:pet/the ball"), true, test).empty() && notThere(modAsk("mod:pet/the cat"), true, test) == "case not there: pet, \"the cat\"" && notThere(modAsk("mod:pet/!the cat"), true, test).empty());
    check("a case made through a function of the test is found, a word in a text is not", notThere(modAsk("mod:pet/a room"), true, "panelCase(\"a room, for real\", function()").empty() &&
          !notThere(modAsk("mod:pet/a room"), true, "T.ok(\"a room\")").empty());
    check("the filter stands on the first line", only(whole).empty() && only(two).find('\n') == std::string::npos && only(two).find("\"the \\\"dog\\\"\"") != std::string::npos && only(two).find("noSweep") != std::string::npos && only(rest).find("noSweep") == std::string::npos);
    const auto list = readList(kList);
    Book b;
    b.begin(5), b.done(5, "skipped"), b.absent(5);
    Book next;
    next.read(b.text());
    check("not there: not asked again and again, and no try", next.isAbsent(5) && !next.open(5) && next.tries(5) == 0 && next.left(list, 'b') == 4 && !next.leftOut(5));
    next.ready(5);
    check("a package brings it: open again", next.open(5) && next.left(list, 'b') == 5);
}
void run() {  // a mission is left alone, and the end of a run says which part each step was
    check("a mission: no run begins, and a running one ends", missionStops(1, 0, false) && missionStops(1, -1, false));
    check("an activity is no mission", !missionStops(1, 1, false));
    check("free play, or not known: the run goes on", !missionStops(0, 0, false) && !missionStops(-1, -1, false) && !missionStops(0, 1, false));
    check("without the game there is no mission to disturb", !missionStops(1, 0, true));
    check("a step's part is the word before its colon", partOf("custody: to the police station", "talk") == "custody");
    check("a picture belongs to the part before it", partOf("picture: custody-yard", "custody") == "custody" && partOf("a moment", "talk") == "talk");
    check("a row is one of the rows", partOf("View \xE2\x80\xBA Minimap: zoom by speed", "minimap") == "rows");
    check("the first steps belong to the run itself", partOf("a moment", "") == "the run itself" && partOf("picture: before", "") == "the run itself");
    const std::string head = "# VINCO saved settings\n", was = head + "toggle\tView\tMinimap\t1\nchoice\tView\tLook\t2\ntoggle\tView\tTwice\t0\ntoggle\tView\tTwice\t1\ntoggle\tGarage\tGone\t1\n";
    check("the same rows: nothing was left changed", rowsLeftChanged(was, was).empty() && rowsLeftChanged("", "").empty());
    const auto left = rowsLeftChanged(was, head + "toggle\tView\tMinimap\t0\nchoice\tView\tLook\t2\ntoggle\tView\tTwice\t0\ntoggle\tView\tTwice\t0\ntoggle\tCity\tNew\t1\n");
    check("a switch the run left otherwise is named with both values", left.size() == 2 && left[0] == "View \xE2\x80\xBA Minimap: was 1, is 0", left.empty() ? "none" : left[0]);
    check("of two rows of one name the changed one is found", left.size() == 2 && left[1] == "View \xE2\x80\xBA Twice: was 1, is 0");
    check("a row that came or went is no change", rowsLeftChanged(head + "toggle\tA\tb\t1\n", head + "toggle\tC\td\t0\n").empty());
    check("a sentence with a colon far in is no part", partOf("world map hands off it opens by itself and then: this", "map") == "map" && partOf(": odd", "map") == "map");
}
}  // namespace

void held() {  // what a part keeps of the menu's values is given back, all of it, and can be asked
    bool flag = false;
    int choice = 3, other = 7;
    std::string wish = "as it was";
    vhrules::Held h;
    check("nothing kept: everything is as before", h.same() && h.count() == 0);
    h.keep(flag), h.keep(wish), h.set(choice, 5);
    check("a value that is kept and not changed is as before", !h.same() && h.count() == 3 && choice == 5);
    flag = true, wish = "changed";
    h.keep(choice), h.set(choice, 9);  // kept twice: the first value counts
    check("kept twice is kept once, with the first value", h.count() == 3 && choice == 9);
    other = 8;  // never kept: not this one's business
    h.back();
    check("back: every kept value as it was, also the one kept twice", !flag && choice == 3 && wish == "as it was" && other == 8);
    check("after back it can still be asked, and a second back does nothing more", h.count() == 3 && h.same() && (h.back(), choice == 3));
    choice = 4;
    check("changed again after back: not as before", !h.same());
    h.clear();
    check("cleared: nothing is held", h.count() == 0 && h.same() && (h.back(), choice == 4));
    h.set(choice, 6), choice = 4;
    check("a value that stands as before by itself counts as before", h.same());
}

int main() {
    people(), mirror(), stars(), words(), card(), rounds(), mirrorAsk(), modTests(), run(), held();
    return vtest::finish("releaserulestest");
}
