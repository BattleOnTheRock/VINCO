// A borrowed body and the save (menu/body_save.h): when the game's page is closed, when it has to stay, the way back, the replacer, the note.
#include "../menu/body_save.h"

#include "support/check.h"

using namespace vhbodysave;
namespace {
constexpr Signs kOwn{true, false}, kForeign{true, true}, kAway{false, true}, kGone{true, true, false};
}  // namespace

int main() {
    {
        Guard g;
        bool still = true;
        for (int i = 0; i < 50; ++i) still = still && g.step(kOwn) == Act::nothing && g.step({false, false}) == Act::nothing;
        check("as Jason or Lucia nothing happens, however often the page opens", still);
    }
    {
        Guard g;
        check("somebody else's body: no page, nothing", g.step(kAway) == Act::nothing);
        check("the page opens: closed", g.step(kForeign) == Act::close);
        check("one answer for each opening", g.step(kForeign) == Act::nothing && g.step(kForeign) == Act::nothing);
        check("opened again, still not back: closed once more", g.step(kAway) == Act::nothing && g.step(kForeign) == Act::close);
        check("a third time it stays, with a word", g.step(kAway) == Act::nothing && g.step(kForeign) == Act::warn && g.step(kForeign) == Act::nothing);
        check("back in your own body: it stays, and nothing is said", g.step({false, false}) == Act::nothing && g.step(kOwn) == Act::nothing);
        check("the next borrowed body begins anew", g.step(kAway) == Act::nothing && g.step(kForeign) == Act::close);
    }
    {
        Guard g;
        check("nobody to go back to: it stays, with a word", g.step(kGone) == Act::warn && g.step(kGone) == Act::nothing);
    }
    {
        Guard g;
        Signs asks = kForeign, behind = kForeign;
        asks.question = true, behind.front = false;
        check("no key into a question of the game nor into another window", g.step(asks) == Act::nothing && g.step(behind) == Act::nothing);
        check("... and closed as soon as it can be", g.step(kForeign) == Act::close);
    }
    {
        Guard g;
        check("the body changes while the page is open", g.step(kOwn) == Act::nothing && g.step(kForeign) == Act::close);
    }
    {
        Wish w;
        check("no wish, nothing", !w.runs() && w.step(5, true, true, true) == Wish::Now::nothing);
        w.begin(1000);
        check("waits until you stand in the world", w.step(1100, true, false, false) == Wish::Now::nothing);
        check("goes then, once", w.step(1200, true, true, false) == Wish::Now::go && w.step(1300, true, true, false) == Wish::Now::nothing);
        check("there: said once", w.step(3000, false, true, false) == Wish::Now::there && w.step(3100, false, true, false) == Wish::Now::nothing && !w.runs());
        w.begin(0);
        check("never calm: it goes after 8 s", w.step(7999, true, false, false) == Wish::Now::nothing && w.step(8001, true, false, false) == Wish::Now::go);
        check("a failure ends it", w.step(9000, true, true, true) == Wish::Now::failed && !w.runs());
        w.begin(1000);
        check("a failure from before it does not count", w.step(1100, true, true, true) == Wish::Now::go);
        check("no answer: over after 25 s", w.step(26000, true, true, false) == Wish::Now::nothing && w.step(26001, true, true, false) == Wish::Now::failed);
        w.begin(1000);
        check("the game gave you your own body back meanwhile", w.step(1100, false, false, false) == Wish::Now::there);
    }
    {
        Pause p;
        check("the replacer works while nothing is up", !p.rests(10, false, false, false));
        check("it rests under a page and while the game saves", p.rests(20, true, true, false) && p.rests(30, false, true, false) && p.rests(40, false, false, true) && !p.rests(50, false, false, false));
        p.closed(1000);
        check("after a closed page it waits for you", p.rests(1100, false, false, false) && p.rests(60000, false, true, false) && p.rests(61000, false, false, false));
        check("you were there again: it waits for the end of the saving", p.rests(62000, true, true, false) && p.rests(63000, false, false, true) && !p.rests(64000, false, false, false));
        p.closed(100000);
        check("you do not go there: two minutes", p.rests(219999, false, false, false) && !p.rests(220000, false, false, false));
    }
    {
        Saves s;
        check("your own body: nothing to say", !s.tell(1000, true, false, false) && !s.tell(2000, false, false, false));
        check("the first save by itself is told", s.tell(3000, true, true, false) && !s.tell(3500, true, true, false) && !s.tell(4000, false, true, false));
        check("the next ones are not", !s.tell(63000, true, true, false) && !s.tell(64000, false, true, false));
        check("one by hand always is", !s.tell(70000, false, true, true) && s.tell(74000, true, true, false) && !s.tell(75000, false, true, false));
        check("ten minutes later again", !s.tell(673000, true, true, false) && !s.tell(673500, false, true, false) && s.tell(674000, true, true, false));
    }
    return vtest::finish("bodysavetest");
}
