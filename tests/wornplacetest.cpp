// Where a piece of a uniform stands in the wardrobe studio, and which tried-on pieces go out of the list when a new one is on
// (menu/worn_place.h). No game.
#include "../menu/file_core.h"
#include "../menu/worn_place.h"

#include <filesystem>
#include <set>

#include "support/check.h"

using namespace wornplace;

namespace {
struct Worn { uint32_t item; };
std::string numbers(const std::vector<Worn>& list) {
    std::string text;
    for (const Worn& w : list) text += std::to_string(w.item) + " ";
    return text;
}
}  // namespace

int main(int argc, char** argv) {
    struct { const char* title; int place; } const kinds[] = {
        {"Pants", LEGS}, {"Shorts", LEGS}, {"Skirts", LEGS}, {"Shirts", TOP}, {"Hoodies", TOP}, {"Sweaters", TOP}, {"Tank tops", TOP}, {"T-shirts & tops", TOP},
        {"Dresses", TOP}, {"Outfits", TOP}, {"Unitards & suits", TOP}, {"Shoes", FEET}, {"Socks", FEET}, {"Hats & caps", HEAD}, {"Helmets", HEAD},
        {"Masks & bandanas", HEAD}, {"Headphones", HEAD}, {"Glasses", GLASSES}, {"Jackets", JACKET}, {"Coats", JACKET}, {"Vests", JACKET}, {"Body armor", JACKET},
        {"Belts", EXTRAS}, {"Badges", EXTRAS}, {"Gloves", EXTRAS}, {"Watches", EXTRAS}, {"", EXTRAS}, {"no such kind", EXTRAS}};
    for (const auto& k : kinds) check(std::string("the place of ") + (*k.title ? k.title : "nothing"), placeOfPieceCat(k.title) == k.place, std::to_string(placeOfPieceCat(k.title)));

    // Every kind of the game: what covers the head, legs or feet stands there, whoever asks. Only glasses and what is worn over it do not.
    std::string wrong;
    for (const auto& c : vinco::dresser::kCategories) {
        const int place = placeOfPieceCat(c.title);
        if (place != ofCover(c.cover) && place != GLASSES && place != JACKET) wrong += std::string(" ") + c.word;
    }
    check("no kind of the game falls to the accessories by mistake", wrong.empty(), wrong);

    Seen seen;
    const uint32_t trousers = textcore::nameHash("pants"), alt = textcore::nameHash("altshoes");
    check("never seen: no kind", !*seen.title(7));
    seen.note(7, trousers), seen.note(8, alt), seen.note(9, 0x12345678);
    check("a piece that was seen keeps its kind", std::string(seen.title(7)) == "Pants" && std::string(seen.title(8)) == "Shoes" && !*seen.title(9));

    // Trousers of the catalogue (20) over those of a uniform (10), a shirt (11), a belt (12), and trousers from before the last load (13).
    const auto placeOf = [](uint32_t item) { return placeOfPieceCat(item == 11 ? "Shirts" : item == 12 || item == 21 ? "Belts" : "Pants"); };
    const auto here = [](uint32_t item) { return item != 13; };
    const std::vector<Worn> before = {{10}, {11}, {12}, {13}, {20}, {21}};
    std::set<uint32_t> on = {11, 12, 20};
    const auto isOn = [&on](uint32_t item) { return on.count(item) != 0; };
    auto list = before;
    check("new trousers: the old ones go, the rest stays", dropReplaced(list, 20, true, placeOf, here, isOn) == 1 && numbers(list) == "11 12 13 20 21 ", numbers(list));
    on.insert(10), list = before;
    check("the game says that both are on: both stay", dropReplaced(list, 20, true, placeOf, here, isOn) == 0 && numbers(list) == numbers(before));
    on.clear(), list = before;
    check("the game cannot be read: the place decides", dropReplaced(list, 20, false, placeOf, here, isOn) == 1 && numbers(list) == "11 12 13 20 21 ", numbers(list));
    list = before;
    check("the game cannot be read: accessories stay", dropReplaced(list, 21, false, placeOf, here, isOn) == 0 && numbers(list) == numbers(before), numbers(list));
    if (argc > 1) {
        std::string source;
        const bool there = filecore::readWhole(std::filesystem::path(argv[1]) / "wardrobe_studio.inc", source) == filecore::Read::done;
        check("the studio asks here", there && source.find("wornplace::placeOfPieceCat(") != std::string::npos && source.find("wornplace::dropReplaced(") != std::string::npos &&
                                          source.find("g_seen.note(") != std::string::npos);
    }
    return vtest::finish("wornplacetest");
}
