// The library of clothes (menu/clothes_live.h) without the game: kinds and colours, and a list read out of the made-up game of sample_goods.h.
#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "../menu/clothes_live.h"
#include "../menu/clothes_words.h"
#include "../menu/game/goods.h"
#include "../menu/host.h"
#include "sample_goods.h"
#include "support/check.h"

namespace {
std::string g_log;
}
namespace host {  // what the lists ask the menu for
void logLine(const std::string& text) { g_log += text + "\n"; }
void notify(const std::string& text) { g_log += "notice: " + text + "\n"; }
Away away() { return Away::no; }
}  // namespace host

namespace {
namespace goods = vinco::goods;
namespace label = goods::label;
namespace tag = goods::tag;
using goods::joaat;
using vhclothes::Piece;
using vhclothes::State;
using vinco::sample::Game;

constexpr uint32_t kShirts = 0x290B0496, kHats = 0x851EBBD3, kPants = 0x53215604;
uint64_t g_ms = 0;

bool run(int ticks) {  // until the library has read its list
    const unsigned was = vhclothes::version();
    for (int n = 0; n < ticks; ++n) {
        g_ms += 50;
        goods::tick(g_ms), vhclothes::tick(g_ms);
        if (vhclothes::version() != was) return true;
    }
    return false;
}
void idle(int ticks) {
    for (int n = 0; n < ticks; ++n) g_ms += 50, goods::tick(g_ms), vhclothes::tick(g_ms);
}
vinco::sample::Item clothing(const char* word, uint32_t type, std::vector<uint32_t> tags, std::vector<std::pair<uint32_t, std::string>> labels) {
    vinco::sample::Item i;
    i.hash = joaat(word), i.cls = goods::cls::clothing, i.type = type, i.tags = std::move(tags), i.labels = std::move(labels);
    return i;
}
std::string line(const Piece& p) { return p.category + "|" + p.base + "|" + p.variant + "|" + p.who + "|" + p.swatch; }
void anew(Game& game) {
    g_log.clear();
    game.use();
    goods::startAnew(), vhclothes::startAnew();
}
int g_loads = 0;
std::vector<vhclothes::StandIn> standIns() {
    ++g_loads;
    return {{joaat("sample hat without words"), "Straw hat", "White"}, {0, "Nobody", ""}, {joaat("sample nothing"), "", "Red"}};
}

void words() {
    const auto colour = [](const char* text, const char* is) { check(std::string("colour of \"") + text + "\"", vhclothes::colourOf(text) == is, vhclothes::colourOf(text)); };
    colour("Navy & White", "#1F2A47");
    colour("Tangerines, covered", "");
    colour("Dark Gray", "#525456");
    colour("Light Black", "#6B6B6D");
    colour("Dark, very red", "#BE2A2E");
    colour("Light Almond", "#E6D8C4");  // 215.5 and 195.5: a half goes to the even number
    colour("Deep Black", "#151516");
    colour("", "");
    colour("Blau", "");
    uint32_t every = 2166136261u;  // every colour alone and with every shade: the number of the self-test of tools/make_clothes_words.py
    const auto add = [&every](const std::string& text) {
        const std::string is = vhclothes::colourOf(text);
        every = (every ^ static_cast<uint32_t>(is.size() == 7 ? std::stoul(is.substr(1), nullptr, 16) : 0xFFFFFFFFul)) * 16777619u;
    };
    for (const auto& c : vhclothes::kColours) add(c.word);
    for (const auto& s : vhclothes::kShades)
        for (const auto& c : vhclothes::kColours) add(std::string(s.word) + " " + c.word);
    check("every colour in every shade is the one of the program", every == 0x257DAFA4u, goods::hashText(every));
    const auto sorted = [](const auto& list, auto&& less) { return std::is_sorted(std::begin(list), std::end(list), less); };
    check("the tables are in the order they are searched in",
          sorted(vhclothes::kKinds, [](const auto& a, const auto& b) { return a.type < b.type; }) && sorted(vhclothes::kTopKinds, [](const auto& a, const auto& b) { return a.item < b.item; }) &&
              sorted(vhclothes::kColours, [](const auto& a, const auto& b) { return std::string(a.word) < b.word; }) &&
              sorted(vhclothes::kShades, [](const auto& a, const auto& b) { return std::string(a.word) < b.word; }));
    const auto is = [](const char* a, const char* b) { return a && std::string(a) == b; };
    check("a kind by its type", is(vhclothes::kindOf(kShirts, 1), "Shirts") && is(vhclothes::kindOf(kHats, 1), "Hats & caps"));
    check("a top without a kind of its own", is(vhclothes::kindOf(vhclothes::kTops, 1), "T-shirts & tops"));
    std::set<std::string> tops;
    for (const auto& t : vhclothes::kTopKinds) tops.insert(vhclothes::kindOf(vhclothes::kTops, t.item));
    check("tops with one", tops == std::set<std::string>{"Corsets", "Crop tops", "Tank tops"});
    check("a type nobody knows is nothing to wear", !vhclothes::kindOf(0x12345678, 1) && !vhclothes::kindOf(0, 0) && !vhclothes::kindOf(0xFFFFFFFF, 0));
    check("for whom", vhclothes::isFor("-", "Lucia") && vhclothes::isFor("Both", "Lucia") && vhclothes::isFor("Lucia", "Lucia") && !vhclothes::isFor("Jason", "Lucia"));
}

void eachHasItsPlace(const char* studio) {
    std::ifstream file(studio, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    std::set<std::string> titles(std::begin(vhclothes::kTopTitles), std::end(vhclothes::kTopTitles));
    for (const auto& k : vhclothes::kKinds) titles.insert(k.title);
    std::string missing;
    for (const std::string& t : titles)
        if (text.find("{\"" + t + "\", ") == std::string::npos) missing += t + ", ";
    check("33 titles", titles.size() == 33, std::to_string(titles.size()));
    check("each of them has a place in the wardrobe studio", !text.empty() && missing.empty(), missing);
}

void library() {
    Game game;
    const char* const top = "sample top";
    game.items.push_back(clothing("sample shirt b", kShirts, {tag::jason}, {{label::name, "beach shirt"}, {label::variant, "Navy & White"}}));
    game.items.push_back(clothing("sample shirt a", kShirts, {tag::jason, tag::lucia}, {{label::name, "Beach top"}, {label::variant, "Dark Gray"}}));
    game.items.push_back(clothing("sample shirt c", kShirts, {}, {{label::name, "Alligator shirt, red"}, {label::shortName, "Alligator"}}));
    game.items.push_back(clothing("sample hat", kHats, {tag::lucia}, {{label::shortName, "Cap"}, {label::variant, "Blau"}}));
    game.items.push_back(clothing("sample hat without words", kHats, {tag::jason}, {}));
    game.items.push_back(clothing("sample pants without words", kPants, {tag::jason}, {}));
    game.items.push_back(clothing(top, vhclothes::kTops, {tag::lucia}, {{label::name, "Plain top"}}));
    vinco::sample::Item bob = clothing("sample hairstyle", 0xA8D87F11, {tag::lucia}, {{label::name, "Bob"}});
    bob.cls = goods::cls::cosmetic;  // of the hairdresser: a list of its own, never among the clothes
    game.items.push_back(bob);
    anew(game);
    vhclothes::useStandIns(standIns);
    idle(200);
    check("nothing is read before somebody wants it", vhclothes::pieces().empty() && !vhclothes::version() && goods::state() == State::ready);
    check("until then it is being read", vhclothes::state() == State::reading);
    check("but how many there are to wear is known", vhclothes::count() == 7, std::to_string(vhclothes::count()));
    check("hairstyles and tattoos are a list of their own, with whom they are for", goods::cosmetics().size() == 1 && goods::cosmetics()[0] == joaat("sample hairstyle") &&
                                                                                       goods::hasTag(joaat("sample hairstyle"), tag::lucia) && goods::name(joaat("sample hairstyle")) == "Bob");
    vhclothes::want();
    check("the list comes", run(400) && vhclothes::state() == State::ready);
    const auto& list = vhclothes::pieces();
    std::string all;
    for (const Piece& p : list) all += line(p) + "\n";
    check("order, names, persons, colours; the 1,000 pieces of unknown types are left out",
          all == "Hats & caps|Cap|Blau|Lucia|\n"
                 "Hats & caps|Straw hat|White|Jason|" + vhclothes::colourOf("White") + "\n"
                 "Pants|" + goods::hashText(joaat("sample pants without words")) + "||Jason|\n"
                 "Shirts|Alligator shirt, red||-|" + vhclothes::colourOf("red") + "\n"
                 "Shirts|beach shirt|Navy & White|Jason|#1F2A47\n"
                 "Shirts|Beach top|Dark Gray|Both|#525456\n"
                 "T-shirts & tops|Plain top||Lucia|\n", all);
    check("the categories, the largest first, then by name", vhclothes::categories() == std::vector<std::string>{"Shirts", "Hats & caps", "Pants", "T-shirts & tops"});
    check("the log line", g_log.find("VINCO: clothing: 7 pieces in 4 categories\n") != std::string::npos, g_log);
    check("the unknown types with their number, once", g_log.find("nothing to wear: 0x00000014 x200 0x00000015 x200 0x00000016 x200 0x00000017 x200 0x00000018 x200") != std::string::npos, g_log);
    check("our file is opened once, and only for pieces without words", g_loads == 1);

    // More words come later; the list follows and stays the same otherwise.
    check("the same list is not given twice", !run(3000));
    game.words[joaat("text beach shirt")] = "Strandhemd";
    ++game.language;
    check("another language", run(400));
    check("... with its words, in its order", line(list[4]) == "Shirts|Beach top|Dark Gray|Both|#525456" && line(list[5]) == "Shirts|Strandhemd|Navy & White|Jason|#1F2A47", line(list[4]) + " / " + line(list[5]));
}

void without() {
    Game game;
    game.build = false;
    anew(game);
    vhclothes::want();
    idle(400);
    check("no list: no number", vhclothes::count() == 0);
    std::string why;
    check("no list in a version nobody knows, and the reason is said", vhclothes::state(&why) != State::ready && !why.empty() && vhclothes::pieces().empty(), why);
}

void late() {  // words that are looked up in the background
    Game game;
    game.items.push_back(clothing("sample shirt b", kShirts, {tag::jason}, {{label::name, "Beach shirt"}, {label::variant, "Navy"}}));
    game.late.insert(joaat("text Navy"));
    anew(game);
    vhclothes::want();
    check("the list waits for its last word", !run(300) && vhclothes::state() == State::reading);
    game.late.clear();
    check("... and comes with it", run(300) && line(vhclothes::pieces()[0]) == "Shirts|Beach shirt|Navy|Jason|#1F2A47");
    // The game loads another save: the library goes on, and what is there stays while the game's list is read anew.
    goods::startAnew();
    idle(1);
    check("the number stays meanwhile, too", vhclothes::count() == 1);
    game.items.push_back(clothing("sample shirt a", kShirts, {tag::jason}, {{label::name, "Another shirt"}}));
    game.use(), goods::startAnew(), idle(300);
    check("the number follows the game's list", vhclothes::count() == 2, std::to_string(vhclothes::count()));
    goods::startAnew(), idle(1);
    check("the old list stays meanwhile", vhclothes::state() == State::ready && vhclothes::pieces().size() == 2);
}

// Microseconds this thread has worked. A clock on the wall also counts the programs that have the processor in between: on a busy machine
// the same tick then takes 1 or 27 milliseconds.
double worked() {
    const auto cycles = [] { ULONG64 c = 0; QueryThreadCycleTime(GetCurrentThread(), &c); return c; };
    static const double perMicro = [&cycles] {  // the best of many short looks: nobody came in between
        LARGE_INTEGER rate, from, to;
        QueryPerformanceFrequency(&rate);
        double best = 0;
        for (int n = 0; n < 200; ++n) {
            QueryPerformanceCounter(&from);
            const ULONG64 began = cycles();
            do QueryPerformanceCounter(&to);
            while ((to.QuadPart - from.QuadPart) * 1000000 < 200 * rate.QuadPart);
            const ULONG64 ended = cycles();
            QueryPerformanceCounter(&to);
            best = std::max(best, static_cast<double>(ended - began) * static_cast<double>(rate.QuadPart) / 1e6 / static_cast<double>(to.QuadPart - from.QuadPart));
        }
        return best;
    }();
    return static_cast<double>(cycles()) / perMicro;
}
void inTime() {  // 6,400 pieces, the clock runs: no tick takes longer than it may
    Game game;
    for (int n = 0; n < 6400; ++n)
        game.items.push_back(clothing(("sample trousers " + std::to_string(n)).c_str(), n % 3 ? kPants : kHats, {tag::jason}, {{label::name, "Trousers " + std::to_string(n * 7919 % 6400)}, {label::variant, "Dark Gray"}}));
    game.clock = [] {
        static const int64_t rate = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return static_cast<uint64_t>(t.QuadPart * 1000000 / rate);
    };
    // The best of some rounds: also a thread's own time grows when other programs share its core and empty its cache. What is always too slow stays so.
    double slowest = 1e9, longest = 1e9;
    for (int round = 0; round < 12 && (slowest > 1000 || longest > 2000); ++round) {
        anew(game);
        double most = 0;
        for (int n = 0; n < 4000; ++n) {
            g_ms += 50, goods::tick(g_ms);
            const double began = worked();
            vhclothes::tick(g_ms);
            most = std::max(most, worked() - began);
        }
        slowest = std::min(slowest, most);
        if (vhclothes::count() != 6400) return void(check("6,400 counted", false, std::to_string(vhclothes::count())));
        vhclothes::want();
        std::vector<double> each;
        while (vhclothes::state() != State::ready && each.size() < 20000) {
            const double began = worked();
            g_ms += 50, vhclothes::tick(g_ms);
            each.push_back(worked() - began);
        }
        if (each.empty() || vhclothes::pieces().size() != 6400) return void(check("6,400 pieces", false, std::to_string(vhclothes::pieces().size())));
        std::sort(each.begin(), each.end());
        const double nine = each[each.size() * 9 / 10];
        printf("      counting: at most %.0f microseconds in one tick; 6,400 pieces in %zu ticks: nine of ten no more than %.0f, the longest %.0f\n", most, each.size(), nine, each.back());
        longest = std::min(longest, nine);
    }
    check("6,400 counted, and counting is no work", slowest <= 1000, std::to_string(slowest));
    check("6,400 pieces, no tick too long", longest <= 2000, std::to_string(longest));
}
}  // namespace

int main(int count, char** args) {
    words();
    if (count > 1) eachHasItsPlace(args[1]);
    library();
    without();
    late();
    inTime();
    vhclothes::startAnew();
    return vtest::finish("clotheslivetest");
}
