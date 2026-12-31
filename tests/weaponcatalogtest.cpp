// The weapon library: each weapon of our list (menu/weaponlist.h) with the type its picture goes by (menu/forward/MD.weapons.h), and what
// the sets and the rows for many weapons hand out (menu/forward/R6.weapons.h).
// And the places of a gun that have no known kind: the game's word for the place gives them their name and their tab in the workshop.
#include "../menu/forward/MD.weapons.h"
#include "../menu/forward/R6.weapons.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <vector>
#include "../menu/game/goods.h"
#include "../menu/host.h"
#include "../menu/part_slots.h"
#include "../menu/slot_tabs.h"
#include "../menu/text_core.h"
#include "sample_goods.h"
#include "support/check.h"

namespace host {  // what the lists ask the menu for
void logLine(const std::string&) {}
void notify(const std::string&) {}
Away away() { return Away::no; }
}  // namespace host

namespace {
using namespace vinco::arms;

void handedOut() {
    std::set<std::uint32_t> once;
    std::size_t shelved = 0;
    for (int i = 0; i < kShelfCount; ++i)
        for (const Weapon* w : onShelf(static_cast<Shelf>(i))) ++shelved, once.insert(w->item);
    check("each weapon stands under exactly one heading", shelved == std::size(kWeapons) && once.size() == std::size(kWeapons));

    // What a set gave before the headings were made anew. The numbers are the promise: 8 pistols + 8 + 12, and so on.
    const std::size_t wanted[] = {28, 13, 18, 51};
    bool marked = false, twice = false;
    for (int set = 0; set < 4; ++set) {
        const Weapons list = ofSet(set);
        check("set " + std::to_string(set) + " gives as many weapons as before", list.size() == wanted[set], std::to_string(list.size()));
        std::set<std::uint32_t> items;
        for (const Weapon* w : list) marked |= w->handout != Handout::always, twice |= !items.insert(w->item).second;
    }
    check("no marked thing in a set, none twice", !marked && !twice);
    check("no such set: nothing", ofSet(-1).empty() && ofSet(4).empty());
    const Weapons all = everyWeapon();
    check("\"Give every weapon\": 96, none of them marked", all.size() == 96 && std::none_of(all.begin(), all.end(), [](const Weapon* w) { return w->handout != Handout::always; }));

    const auto given = [](Shelf shelf) { return handedOut(shelf).size(); };
    check("\"Give all ...\" gives what it gave before", given(Shelf::pistols) == 8 && given(Shelf::melee) == 33 && given(Shelf::tools) == 6 && given(Shelf::sports) == 10);
    std::string single;
    for (const Weapon& w : kWeapons)
        if (w.handout == Handout::single) single += std::string(w.label) + ", ";
    check("single pieces: only their own rows give them", std::count(single.begin(), single.end(), ',') == 5, single);
    for (const std::uint32_t item : {0xB46F4EFEu, 0xB77A8708u, 0x535741A4u, 0x9BFBEA47u, 0x74FBF8D2u})
        check("  one of the five", find(item) && find(item)->handout == Handout::single);
    check("one weapon by its number", find(0x63701876) && std::string(find(0x63701876)->label) == "Duke 1922" && !find(0) && !find(0x5595784F));
}

void placesWithoutKind() {
    namespace goods = vinco::goods;
    vinco::sample::Game game;
    const std::uint32_t frame = goods::joaat("slotid_weaponmod_autorifle_assault_frame");
    game.words[frame] = "Handguard";
    game.late.insert(frame);
    game.use(), goods::startAnew();
    for (std::uint64_t ms = 0; ms < 20000 && goods::state() != goods::State::ready; ms += 50) goods::tick(ms);
    bool there = false;
    for (const auto& p : goods::placesOf(vinco::sample::kRifle)) there |= p.slot == frame && p.kind == goods::Kind::more;
    check("a place of no known kind", there);
    check("its words come in a moment", goods::placeName(frame).empty() && goods::memory().waiting(frame));
    game.late.clear();
    const std::string words = goods::placeName(frame);
    check("then it has the game's words, although it is no good", words == "Handguard" && !goods::find(frame) && goods::wordsFor(frame).empty(), words);
    check("... and its tab by them", vhslots::tabOfSlot(textcore::lower(words)) == vhslots::HANDGUARD);
    check("on the page of any weapon it is called by them, too; without them by its tab",
          vhslots::titleOfPlace(goods::placeWords(frame), words) == "Handguard" && vhslots::titleOfPlace(goods::placeWords(frame), "") == "More" &&
              vhslots::titleOfPlace(goods::placeWords(goods::joaat("slotid_weaponmod_autorifle_assault_hguard")), "") == "Handguard");
    check("no words: nothing, not a number", goods::placeName(goods::joaat("slotid_weaponmod_autorifle_assault_mag")).empty() && goods::placeName(0).empty());
}
void slotRow() {  // the row "Slot" of the page Weapon Workshop
    struct Part { std::uint32_t weapon, place; std::string slot; };
    std::vector<Part> parts = {{1, 10, "Magazine"}, {1, 11, "More"}, {1, 12, "More"}, {2, 20, "Muzzle"}, {2, 12, "More"}};
    std::uint32_t weapon = 1;
    const auto shown = [&weapon](const Part& p) { return !weapon || p.weapon == weapon; };
    using namespace partslots;
    check("each name once, of the shown parts", choices(parts, shown) == std::vector<std::string>{"All slots", "Magazine", "More"});
    check("a choice and its place", !placeAt(parts, shown, 0) && placeAt(parts, shown, 1) == 10 && placeAt(parts, shown, 2) == 11 && !placeAt(parts, shown, 3) && !placeAt(parts, shown, -1));
    check("a place and its choice", choiceOf(parts, shown, 10) == 1 && choiceOf(parts, shown, 12) == 2 && !choiceOf(parts, shown, 20) && !choiceOf(parts, shown, 0) && !choiceOf(parts, shown, 99));
    const std::uint32_t chosen = placeAt(parts, shown, 2);
    parts[0].slot = "Magazin", parts[1].slot = "Schlitten", parts[2].slot = parts[4].slot = "Rahmen";  // the names have come
    std::swap(parts[0], parts[2]);
    check("the chosen place stays the chosen one with its new name", choiceOf(parts, shown, chosen) == 2 && choices(parts, shown)[2] == "Schlitten");
    weapon = 0;
    check("the parts of every weapon", choices(parts, shown).size() == 5 && placeAt(parts, shown, 4) == 20);
    check("no parts", choices(std::vector<Part>{}, shown).size() == 1 && !placeAt(std::vector<Part>{}, shown, 1) && !choiceOf(std::vector<Part>{}, shown, 10));
}
}  // namespace

int main(int count, char** args) {
    handedOut();
    placesWithoutKind();
    slotRow();
    std::set<std::uint32_t> items, types;
    int all = 0;
    std::string without;
    bool named = true;
    for (const Weapon& w : kWeapons) {
        ++all, items.insert(w.item), named &= w.label && *w.label && *titleOf(w.shelf);
        if (const std::uint32_t t = vhweapons::typeOf(w.item)) types.insert(t);
        else without += std::string(w.label) + ", ";
    }
    check("117 weapons, each once, with a name and a heading", all == 117 && items.size() == 117 && named, std::to_string(all));
    check("only tools without a picture of their own have no type",
          without == "Claw Hammer 1, Cleaver, Club Hammer, Mallet, Pipe, Pipe Wrench 1, Pipe Wrench 2, Shovel 1, Shovel 2, Shovel 3, Spade, Torque Wrench, Wrench, Wrench 2, ", without);
    std::set<std::uint32_t> listed;
    bool once = true;
    for (const auto& e : vhweapons::kExceptions) once &= listed.insert(e.item).second && items.count(e.item) != 0;
    check("each exception once, and only for weapons of the list", once);
    check("a type by the words of the item", std::string(vhweapons::typeWords(vinco::goods::joaat("weaponspec_pistol_service_default"))) == "pistol_service" &&
                                                 vhweapons::typeOf(vinco::goods::joaat("weaponspec_pistol_service_default")) == vinco::goods::joaat("weapon_pistol_service"));
    check("nothing for a number nobody knows", !vhweapons::typeOf(0x12345678) && !vhweapons::typeOf(0));
    if (count > 1) {
        std::ifstream file(args[1], std::ios::binary);
        std::string nobody;
        std::set<std::uint32_t> pictured;
        int pictures = 0;
        for (std::string line; std::getline(file, line);) {
            const std::string start = "weapon\tnative_hash32\t";
            if (line.rfind(start, 0) != 0) continue;
            ++pictures;
            const auto type = static_cast<std::uint32_t>(std::strtoul(line.c_str() + start.size(), nullptr, 16));
            pictured.insert(type);
            if (!types.count(type)) nobody += line + " ";
        }
        check("every picture of a weapon belongs to a weapon of the list", pictures >= 70 && nobody.empty(), std::to_string(pictures) + " " + nobody);
        if (count > 2) {  // the gun shop sells by the number of the item (menu/library_pictures.inc goes from it to the type)
            std::ifstream shop(args[2], std::ios::binary);
            std::string bare;
            int guns = 0;
            for (std::string line; std::getline(shop, line);) {
                if (line.rfind("0x", 0) != 0 || line.rfind("0xACBF3E81", 0) == 0 || line.rfind("0x1CDD313E", 0) == 0) continue;  // Hillinger M306 and Heathen
                ++guns;
                if (!pictured.count(vhweapons::typeOf(static_cast<std::uint32_t>(std::strtoul(line.c_str(), nullptr, 16))))) bare += line + " ";
            }
            check("every gun of the shop has a picture, but for the two nobody has one of", guns >= 30 && bare.empty(), std::to_string(guns) + " " + bare);
        }
    }
    return vtest::finish("weaponcatalogtest");
}
