// menu/mod_links.h: what stops without what, what is missing, and what a question switches.
//   modlinkstest <links.txt>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>

#include "../menu/mod_links.h"

static int bad = 0, good = 0;
static void check(bool ok, const std::string& what, const std::string& detail = {}) {
    (ok ? good : bad)++;
    if (!ok) printf("FAIL  %s  -> %s\n", what.c_str(), detail.c_str());
}
static std::string ids(const std::vector<vhlinks::Row>& rows) {
    std::string out;
    for (const auto& r : rows) out += r.id + " ";
    return out;
}
int main(int argc, char** argv) {
    using namespace vhlinks;
    std::map<std::string, State> now{{"a", ON}, {"b", ON}, {"c", ON}, {"d", OFF}, {"e", ON}};
    const Ask ask = [&](const std::string& id) { const auto it = now.find(id); return Is{"The " + id, it == now.end() ? MISSING : it->second}; };
    Book book{parse("# a note\nb | needs | a | No b.\r\nc | needs | b | No c.\nd|needs|a|No d.\ne | better | a | More of e.\ne | better | d | Even more.\n"
                    "c | better | a | A little.\na | small | b e\nx | needs | x | itself\nbroken | line\n | needs | a | nobody\nz | needs | a | Not here.\n")};
    check(book.all.size() == 7, "seven lines count", std::to_string(book.all.size()));
    check(ids(book.stops("a", ask)) == "b c ", "a off: b stops, and c, which needs b", ids(book.stops("a", ask)));
    check(ids(book.loses("a", ask)) == "e ", "a off: e gets less; c stops anyway", ids(book.loses("a", ask)));
    check(book.stops("c", ask).empty() && book.loses("c", ask).empty(), "nobody needs c");
    auto q = before(book, "a", false, ask);
    check(q.asks(false) && q.asks(true) && q.canAll() && q.name == "The a", "it is asked");
    auto s = q.after(WITH_THEM);
    check(s.size() == 3 && s[0].first == "c" && s[1].first == "b" && s[2].first == "a" && !s[0].second, "the last of the chain goes first");
    check(q.after(ONLY_THIS).size() == 1 && q.after(KEEP).empty(), "only this one, or nothing");
    now["b"] = OFF, now["c"] = OFF;
    q = before(book, "a", false, ask);
    check(q.hard.empty() && q.asks(false) && !q.asks(true) && !q.canAll(), "only e loses something: asked unless the player said no");
    now["a"] = OFF;
    q = before(book, "c", true, ask);
    check(ids(q.hard) == "a b " && q.asks(true) && q.canAll(), "c on: a first, then b", ids(q.hard));
    s = q.after(WITH_THEM);
    check(s.size() == 3 && s[0].first == "a" && s[2].first == "c" && s[2].second, "in this order");
    check(ids(book.couldHave("e", ask)) == "a d ", "what e could have");
    check(!before(book, "e", true, ask).asks(false), "nothing is missing: no question");
    now.erase("a");
    q = before(book, "b", true, ask);
    check(q.asks(false) && !q.canAll() && q.after(WITH_THEM).size() == 1, "what is not there cannot be switched on");
    now = {{"a", ON}, {"b", ON}, {"c", ON}};
    Book ring{parse("a | needs | b | x\nb | needs | c | x\nc | needs | a | x")};
    check(ids(ring.stops("a", ask)) == "c b " && ring.lacks("a", ask).empty(), "a circle ends");
    check(names(book.neededBy("a", true, ask), 2) == "The b, The d +1", "the names, cut", names(book.neededBy("a", true, ask), 2));
    check(parse("").empty() && parse(std::string("\0|\xFF|\n|||\n", 9)).empty(), "rubbish is nothing");
    if (argc > 1) {
        std::ifstream in(argv[1], std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        const Book real{parse(text)};
        check(real.all.size() > 150, "the file of Better Life", std::to_string(real.all.size()));
        const Ask on = [](const std::string& id) { return Is{id, ON}; };
        check(ids(real.stops("market", on)) == "car-dealer ", "Market apps carry the dealers", ids(real.stops("market", on)));
    }
    printf("modlinkstest: %s, %d passed, %d failed\n", bad ? "FAIL" : "PASS", good, bad);
    return bad != 0;
}
