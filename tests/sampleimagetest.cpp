// The made-up game that the page renderer gives to the whole menu (sample_goods.h in the memory of sample_image.h), read the way the menu
// reads the real one: through its hook table, by the menu's own reader of the image. Then the lists that the walk through the vehicle
// workshop needs must be there: each of its seven groups has a place, what a card says is a text of the game, and no file has a part in it.
#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "../menu/features/carcare.h"
#include "../menu/game/carparts.h"
#include "../menu/game/goods.h"
#include "../menu/game/image.h"
#include "../menu/game/texts.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "sample_image.h"
#include "sample_lists.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace {
std::string g_log;
}  // namespace
namespace host {  // what the lists ask the menu for
void logLine(const std::string& text) { g_log += text + "\n"; }
void notify(const std::string& text) { g_log += "notice: " + text + "\n"; }
Away away() { return Away::no; }
Ped me() { return {1, 1}; }
Vehicle myVehicle() { return {2, 5}; }
bool flying() { return false; }
}  // namespace host

namespace {

namespace goods = vinco::goods;
namespace carparts = vinco::carparts;
namespace sample = vinco::sample;
using goods::State;

using vinco::lists::Goes;

void lists(const std::vector<vinco::lists::CarPart>& shop) {
    uint64_t ms = 0;
    for (int n = 0; n < 1500 && (goods::state() != State::ready || carparts::state() != State::ready); ++n)
        ms += 16, vinco::texts::tick(ms), goods::tick(ms), carparts::tick(ms);
    if (!check("the menu reads both lists out of the made-up image", goods::state() == State::ready && carparts::state() == State::ready, g_log)) return;

    bool all = carparts::all().size() == shop.size();
    for (const auto& p : shop) {
        const carparts::Part* const part = carparts::find(p.id);
        all &= part && part->place == p.place;
    }
    // The menu gives the texts a millisecond of real time in each tick. On a busy computer that is few of them: more ticks, then.
    std::string wrong;
    for (int n = 0; n < 1500; ++n) {
        wrong.clear();
        for (const auto& p : shop)
            if (carparts::name(p.id) != p.name) wrong += carparts::name(p.id) + " in place of " + p.name + "; ";
        if (wrong.empty()) break;
        ms += 16, vinco::texts::tick(ms);
    }
    check("every part of the workshop is there, in its place", all, std::to_string(carparts::all().size()));
    check("the game's own words are their names", wrong.empty(), wrong);

    using G = carparts::Group;
    std::set<G> groups;
    for (const uint32_t place : carparts::places()) groups.insert(carparts::groupOf(place));
    const struct { const char* name; std::set<G> any; } workshop[] = {{"paint and wraps", {G::paint, G::designs}}, {"wheels", {G::wheels, G::stance}}, {"body", {G::body}},
                                                                      {"lights and glass", {G::lights, G::tints}}, {"interior", {G::interior}}, {"performance", {G::performance}}, {"extras", {G::plate, G::more}}};
    for (const auto& w : workshop)
        check(std::string("the workshop has something under ") + w.name, std::any_of(w.any.begin(), w.any.end(), [&](G g) { return groups.count(g) != 0; }));

    for (int n = 0; n < 200 && !carparts::offerOf(sample::kCar).read; ++n) carparts::tick(ms += 16);
    std::vector<uint32_t> own = carparts::fitting(sample::kCar), want;
    for (const auto& p : shop) want.push_back(p.id);
    std::sort(own.begin(), own.end()), std::sort(want.begin(), want.end());
    check("the car offers them all", own == want, std::to_string(own.size()));

    std::set<uint32_t> worn;
    bool once = true, refused = false, versions = false;
    for (const auto& p : shop) {
        if (p.goes == Goes::on) once &= worn.insert(p.place).second;
        refused |= p.goes == Goes::refused;
        for (const auto& o : shop) versions |= &o != &p && o.place == p.place && o.name == p.name && (o.goes == Goes::refused) != (p.goes == Goes::refused);
    }
    check("one part at most is in a place at the start", once && !worn.empty());
    check("some parts are refused, one of them has a version that goes on", refused && versions);
    check("two guns", goods::ownSlot(sample::kRifleInHand) == sample::kRifleSlot && goods::ownSlot(sample::kPistolInHand) == sample::kPistolSlot);
}

// From the car to its own list, the way the workshop and the release test go: the number out of the component, and what stands under it.
void fromTheCar(sample::Image& image, std::size_t parts) {
    const auto of = [&](uint32_t number) { return image.vehicle(number) ? carparts::offerOf(vinco::carcare::goodsOf(host::myVehicle()).number) : carparts::Offer{}; };
    const carparts::Offer own = of(sample::kCar);
    check("the two functions of the game are known", vinco::image::at(0x0D35050) && vinco::image::at(0x4E68150), g_log);
    check("a car with a number that is one: its list", own.known && own.whole && own.parts == parts && own.places > 0, std::to_string(own.parts) + " parts, " + std::to_string(own.places) + " places");
    g_log.clear();
    const carparts::Offer wrong = of(0x845C01E8);  // what the native gave in the real game on 2026-12-24
    check("a number that is none: no list, and the log says so", !wrong.known && !wrong.parts && g_log.find("0x845C01E8: the game's list of vehicle goods") != std::string::npos, g_log);
    g_log.clear();
    check("0: no list", !of(0).parts && vinco::carcare::goodsOf(host::myVehicle()).why == "the vehicle has none (0 in its component)" && g_log.empty(), g_log);
}

// The page renderer has its parts from there and from no file: VINCO_Workshop.tsv holds names only.
void renderer(const std::string& file) {
    std::ifstream in(file, std::ios::binary);
    const std::string source((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    check("the page renderer takes its vehicle from the made-up game", source.find("sample::madeUpLists()") != std::string::npos && source.find("VINCO_Workshop") == std::string::npos,
          source.empty() ? "cannot be read" : "");
}

}  // namespace

int main(int argc, char** argv) {
    static VincoHook table = vtest::makeHook();
    static sample::Game game;
    static sample::Image image;
    const vinco::lists::Lists made = sample::madeUpLists();
    sample::put(game, made);
    if (!check("there is memory for the image", image.put(game))) return vtest::finish("sampleimagetest");
    table.gameBase = image.base, table.gameSize = sample::Image::size;
    vinco::hook = &table;
    goods::useMemory(nullptr);  // the menu's own reader, not the short way of the other tests
    vinco::image::startAnew(), vinco::texts::startAnew(), goods::startAnew(), carparts::startAnew();
    table.callNative = [](uint64_t id, const uint64_t*, int, uint64_t* r, uint32_t*) -> int { return r[0] = id == 0xD1F0E9882BD42914ull, VINCO_CALL_DONE; };  // there is such a vehicle
    lists(made.carParts);
    fromTheCar(image, made.carParts.size());
    if (argc > 1) renderer(argv[1]);
    return vtest::finish("sampleimagetest");
}
