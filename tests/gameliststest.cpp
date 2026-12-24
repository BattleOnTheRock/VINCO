// menu/game_lists.h: the lists of the studios as a file, there and back; what a broken line does; and the way from such lists through the
// made-up game into the menu's own readers (sample_lists.h), which the page renderer goes with VH_RENDER_GAME_LISTS.
#include <algorithm>
#include <set>
#include <string>

#include "../menu/clothes_live.h"
#include "../menu/game/carparts.h"
#include "../menu/game/goods.h"
#include "../menu/game_lists.h"
#include "../menu/host.h"
#include "sample_lists.h"
#include "support/check.h"

namespace host {  // what the readers ask the menu for
void logLine(const std::string&) {}
void notify(const std::string&) {}
Away away() { return Away::no; }
}  // namespace host

namespace {

namespace lists = vinco::lists;
namespace goods = vinco::goods;
namespace carparts = vinco::carparts;
namespace sample = vinco::sample;

int count(const std::string& text, char c) { return static_cast<int>(std::count(text.begin(), text.end(), c)); }

void thereAndBack() {
    const lists::Lists all = sample::madeUpLists();
    const std::string text = lists::write(all);
    lists::Left left;
    const lists::Lists again = lists::read(text, &left);
    check("the made-up lists: nothing is left out", left.lines == 0, left.why + " in line " + std::to_string(left.first));
    check("and all of it is back", again.size() == all.size() && lists::write(again) == text, std::to_string(again.size()));
    bool same = again.clothes.size() == all.clothes.size() && again.carParts.size() == all.carParts.size() && again.gunParts.size() == all.gunParts.size() &&
                again.uniformPieces.size() == all.uniformPieces.size();
    for (std::size_t i = 0; same && i < all.clothes.size(); ++i) {
        const auto &a = all.clothes[i], &b = again.clothes[i];
        same = a.goods == b.goods && a.type == b.type && a.who == b.who && a.name == b.name && a.variant == b.variant;
    }
    check("each piece of clothing with every field", same);
    for (std::size_t i = 0; same && i < all.uniformPieces.size(); ++i) {
        const auto &a = all.uniformPieces[i], &b = again.uniformPieces[i];
        same = a.model == b.model && a.look == b.look && a.goods == b.goods && a.variant == b.variant && a.category == b.category && a.name == b.name;
    }
    check("each piece of a uniform", same);
    for (std::size_t i = 0; same && i < all.gunParts.size(); ++i) {
        const auto &a = all.gunParts[i], &b = again.gunParts[i];
        same = a.gun == b.gun && a.place == b.place && a.goods == b.goods && a.type == b.type && a.mark == b.mark && a.name == b.name && a.handling == b.handling && a.accuracy == b.accuracy &&
               a.range == b.range && a.damage == b.damage && a.lies == b.lies;
    }
    check("each part of the weapon with what it changes", same);
    for (std::size_t i = 0; same && i < all.carParts.size(); ++i) {
        const auto &a = all.carParts[i], &b = again.carParts[i];
        same = a.id == b.id && a.place == b.place && a.placeName == b.placeName && a.name == b.name && a.colour == b.colour && a.goes == b.goes;
    }
    check("each part of the vehicle with its colour", same);

    int heads = 0;
    for (std::size_t at = 0; at < text.size(); at = text.find('\n', at) == std::string::npos ? text.size() : text.find('\n', at) + 1) heads += text[at] == '#';
    check("a head line for each kind", heads == lists::detail::kKinds, std::to_string(heads));
    check("one line for each thing", count(text, '\n') == heads + (heads - 1) + static_cast<int>(all.size()));  // and an empty one between the kinds
    check("empty lists are read as empty lists", lists::read(lists::write({})).size() == 0 && lists::read("").size() == 0);
}

void names() {
    lists::Lists all;
    all.clothes.push_back({1, 2, "Both", "Caf\xC3\xA9 \xE2\x80\x93 \xC3\x91u", "Red\tand\nblue "});
    const lists::Lists again = lists::read("\xEF\xBB\xBF" + lists::write(all));
    check("letters of all languages stay", again.clothes.size() == 1 && again.clothes[0].name == all.clothes[0].name);
    check("a tab or a new line in a name breaks no line", again.clothes.size() == 1 && again.clothes[0].variant == "Red and blue");
    std::string windows = lists::write(all);
    for (std::size_t at = 0; (at = windows.find('\n', at)) != std::string::npos; at += 2) windows.insert(at, "\r");
    check("a file saved with Windows line ends is the same", lists::read(windows).clothes.size() == 1);
}

void broken() {
    const std::string good = "clothes\t0x00000001\t0x290B0496\tJason\tA\tRed\n";
    const auto left = [](const std::string& text, std::size_t stays) {
        lists::Left out;
        const lists::Lists all = lists::read(text, &out);
        return all.size() == stays ? out.lines : -1;
    };
    check("a good line", left(good, 1) == 0);
    for (const char* line : {"clothes\t0x00000001\t0x290B0496\tJason\tA", "clothes\t0x00000001\t0x290B0496\tJason\tA\tRed\tmore", "clothes\t1\t0x290B0496\tJason\tA\tRed",
                             "clothes\t0xZZ\t0x290B0496\tJason\tA\tRed", "clothes\t0x0\t0x290B0496\tJason\tA\tRed", "clothes\t0x1234567890\t0x290B0496\tJason\tA\tRed",
                             "clothes\t0x1\t0x290B0496\tMark\tA\tRed", "clothes\t0x1\t0x290B0496\tJason\t\xFF\xFE\tRed", "shoes\t0x1", "clothes", "uniform\t0x1\tA\tman\t99", "uniform\t0x1\tA\tdog\t1",
                             "uniform-piece\t0x1\t0\t0x1\t0x0\t0x1\tA", "weapon-place\t0x1\t0x2\tA\tyes\t0x0", "weapon-part\t0x1\t0x2\t0x3\t0x0\t0x0\tA\t0\t0\t0\t0\ton", "vehicle-part\t0x1\t0x2\tA\tB\t-\town"})
        check(std::string("left out: ") + line, left(good + line + "\n" + good, 2) == 1);
    const std::string gun = "weapon\t0x1\tGun\t\t\t\nweapon-place\t0x1\t0x2\tA\t-\t0x0\n", part = "weapon-part\t0x1\t0x2\t0x3\t0x0\t0x0\tA\t0\t0\t0\t0\t";
    check("a part for its place", left(gun + part + "with\n", 3) == 0);
    check("one that lies nowhere we know", left(gun + part + "beside\n", 2) == 1);
    check("a number that is none", left(gun + "weapon-part\t0x1\t0x2\t0x3\t0x0\t0x0\tA\t1.5\t0\t0\t0\ton\n", 2) == 1);
    const std::string car = "vehicle\t0x1\tCar\n";
    check("a colour", left(car + "vehicle-part\t0x1\t0x2\tPaint\tRed\t0xFF0000\town\n", 2) == 0);
    check("a colour that is none", left(car + "vehicle-part\t0x1\t0x2\tPaint\tRed\tred\town\n", 1) == 1 && left(car + "vehicle-part\t0x1\t0x2\tPaint\tRed\t0x1FFFFFF\town\n", 1) == 1);
    lists::Left out;
    lists::read(good + "nonsense\n" + good + "clothes\n", &out);
    check("the first one is named", out.lines == 2 && out.first == 2 && !out.why.empty(), std::to_string(out.first) + " " + out.why);
}

// Through the made-up game into the menu's readers, as the page renderer does it.
void read() {
    const lists::Lists all = lists::read(lists::write(sample::madeUpLists()));
    sample::Game game;
    sample::put(game, all);
    game.use();
    vhclothes::want();
    for (uint64_t ms = 0; ms < 40000; ms += 100) goods::tick(ms), carparts::tick(ms), vhclothes::tick(ms);
    if (!check("the menu reads them", goods::state() == goods::State::ready && carparts::state() == goods::State::ready && vhclothes::state() == goods::State::ready)) return;

    const auto& pieces = vhclothes::pieces();
    check("about sixty pieces of clothing and no other", pieces.size() == all.clothes.size() && pieces.size() >= 55 && pieces.size() <= 80, std::to_string(pieces.size()));
    std::set<std::string> kinds, whose;
    std::size_t colours = 0, longest = 0;
    for (const auto& p : pieces) kinds.insert(p.category), whose.insert(p.who), colours += !p.swatch.empty(), longest = std::max(longest, p.base.size());
    check("of many kinds, for both", kinds.size() >= 25 && whose == std::set<std::string>{"Jason", "Lucia", "Both"}, std::to_string(kinds.size()));
    check("with a colour nearly all, and long names among them", colours * 10 >= pieces.size() * 9 && longest >= 40, std::to_string(colours));

    const uint32_t gun = sample::kRifleInHand;
    const auto places = goods::placesOf(gun, 0);
    std::size_t parts = 0, wanted = 0;
    std::string wrong;
    for (const auto& p : places) parts += p.parts.size();
    for (const auto& p : all.gunParts) wanted += p.gun == gun;
    for (const auto& p : all.gunPlaces) {
        const auto at = std::find_if(places.begin(), places.end(), [&p](const auto& is) { return is.slot == p.place; });
        if (at == places.end() || (p.standard && at->standard != p.standard)) wrong += p.name + "; ";
    }
    check("the weapon has all its places with their normal parts", places.size() == all.gunPlaces.size() && places.size() >= 12 && wrong.empty(), wrong + std::to_string(places.size()));
    wrong.clear();
    check("and all its parts", parts == wanted, std::to_string(parts) + " of " + std::to_string(wanted));
    for (const auto& p : all.gunParts) {
        const goods::Change is = goods::changes(p.goods);
        if (is.handling != p.handling || is.accuracy != p.accuracy || is.range != p.range || is.damage != p.damage || goods::wordsFor(p.goods) != p.name) wrong += p.name + "; ";
    }
    check("with their names and what they change", wrong.empty(), wrong);
    wrong.clear();
    check("the other gun is still one", !goods::placesOf(sample::kPistolInHand, 0).empty());

    int tiles[static_cast<int>(carparts::Tile::extras) + 1] = {};
    std::size_t most = 0;
    for (const uint32_t place : carparts::places()) {
        if (const auto tile = carparts::tileOf(place); tile != carparts::Tile::none) ++tiles[static_cast<int>(tile)];
        most = std::max(most, carparts::inPlace(place).size());
    }
    check("the vehicle has something in all seven groups", std::all_of(std::begin(tiles), std::end(tiles), [](int n) { return n > 0; }));
    check("and lists that have to be scrolled", most >= 12, std::to_string(most));
    for (uint64_t ms = 40100; ms < 60000 && !carparts::offerOf(sample::kCar).read; ms += 100) carparts::tick(ms);
    check("its own list offers them", carparts::fitting(sample::kCar).size() == all.carParts.size());
    for (const auto& p : all.carParts)
        if (carparts::name(p.id) != p.name) wrong += p.name + "; ";
    check("under their names", wrong.empty(), wrong);
}

// The walk through the row "Uniform look" goes to pieces that are there. The release test writes those of one look.
void uniformsWithPieces() {
    lists::Lists all = sample::madeUpLists();
    const sample::UniformRow full = sample::uniformRow(all);
    check("the row has every made-up uniform, in the menu's order", full.uniforms.size() == all.uniforms.size() && full.uniforms.front().name == "Police officer (man)" && full.uniforms.back().name == "Airline pilot (man)");
    check("under the title the lists have", std::all_of(full.uniforms.begin(), full.uniforms.end(), [&](const auto& u) {
        return std::any_of(all.uniforms.begin(), all.uniforms.end(), [&u](const lists::Uniform& l) { return l.model == u.key && l.name == u.name; });
    }));
    check("with pieces everywhere the first with the most names is taken", full.at == 0 && full.look == 0 && full.pieces.size() == 6);
    const uint64_t navy = vinco::dresser::modelKey("s_m_x_aa_navycombat_00");
    all.uniformPieces.erase(std::remove_if(all.uniformPieces.begin(), all.uniformPieces.end(), [navy](const auto& p) { return p.model != navy || p.look != 1; }), all.uniformPieces.end());
    std::reverse(all.uniforms.begin(), all.uniforms.end());  // the order of the lines does not count
    const sample::UniformRow one = sample::uniformRow(lists::read(lists::write(all)));
    check("with those of one look that one", one.uniforms.size() == full.uniforms.size() && one.uniforms[one.at].key == navy && one.look == 1 && one.pieces.size() == 4);
    all.uniformPieces.clear();
    check("without any there is none", sample::uniformRow(all).pieces.empty());
    all.uniforms.resize(1), all.uniforms[0].model = 1;
    check("a model the menu does not look for has no place", sample::uniformRow(all).uniforms.empty());
}

}  // namespace

int main() {
    uniformsWithPieces();
    thereAndBack();
    names();
    broken();
    read();
    return vtest::finish("gameliststest");
}
