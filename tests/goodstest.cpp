// The live lists without the game: made-up memory (sample_goods.h) is read as the game's is. What must hold: groups, order, names, the
// places of a gun, versions, effects, clothes, vehicle parts; a torn or foreign list is refused; nothing is asked for that is not there;
// no tick takes longer than it may.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../menu/game/carparts.h"
#include "../menu/game/goods.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "sample_goods.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace {
std::string g_log;
bool g_playing = true, g_studio = false;  // g_studio: the camera of one of our studios films, playing() is no then
}  // namespace
namespace host {  // what the lists ask the menu for
void logLine(const std::string& text) { g_log += text + "\n"; }
void notify(const std::string& text) { g_log += "notice: " + text + "\n"; }
bool playing() { return g_playing && !g_studio; }
Away away() { return g_playing ? Away::no : Away::loading; }
}  // namespace host

namespace {
namespace goods = vinco::goods;
namespace carparts = vinco::carparts;
namespace sample = vinco::sample;
using goods::joaat;
using goods::State;
using vinco::sample::Game;

uint64_t g_ms = 0;
int run(int ticks, uint64_t step = 50) {  // how many ticks were needed until both lists are there, or all of them
    for (int n = 1; n <= ticks; ++n) {
        g_ms += step;
        goods::tick(g_ms), carparts::tick(g_ms);
        if (goods::state() != State::ready || carparts::state() != State::ready) continue;
        for (int more = 0; more < 20; ++more) goods::tick(g_ms += step), carparts::tick(g_ms);  // the parts of weapons are put in order
        return n;
    }
    return -1;
}
void anew(Game& game) {
    g_log.clear(), g_playing = true, g_studio = false;
    game.use();
    goods::startAnew(), carparts::startAnew();
}
std::string why() {
    std::string text;
    goods::state(nullptr, &text);
    return text;
}
std::string names(goods::View<uint32_t> list) {
    std::string all;
    for (const uint32_t hash : list) all += (all.empty() ? "" : ", ") + goods::name(hash);
    return all;
}
// What older code inside menu.cpp still reads. The files go one day, and with them this part.
#if __has_include("../menu/forward/K3.items.inc")
#define VINCO_OLD_NAMES
#include "../menu/forward/K3.items.inc"
#include "../menu/forward/K3.parts.inc"
#include "../menu/forward/K3.named.inc"
#include "../menu/forward/K3.guns.inc"
#endif

int groupIndex(goods::Group g) { return static_cast<int>(g); }
const goods::WeaponPlace* placeOf(const std::vector<goods::WeaponPlace>& all, goods::Kind kind, bool own = false) {
    for (const auto& p : all)
        if (p.kind == kind && p.ownSlot == own) return &p;
    return nullptr;
}

// ---- Rules without any memory -----------------------------------------------------------------------------------------
void testRules() {
    using goods::Group;
    check("hash of a word", joaat("weapon") == 0xE68A4A98 && joaat("COLLECTIBLE") == 0xA6D43A68 && joaat("vehiclemod") == 0x7A5E4819);
    check("class of the finishes", goods::cls::weaponDecoration == 0x2740FCEB && goods::cls::discoverable == 0x06031D29);
    check("a word in pieces", textcore::hashDone(textcore::hashOn(textcore::hashOn(0, "wea"), "pon")) == joaat("weapon"));
    const auto group = [](uint32_t cls, uint32_t type, bool card = false, bool named = true, bool animal = false) { return goods::groupOf({1, cls, type, card, named, animal}); };
    using namespace goods;
    check("food and health by type", group(cls::consumable, type::food) == Group::food && group(cls::consumable, type::health) == Group::health);
    check("cards and finds", group(cls::collectible, type::collectible, true) == Group::cards && group(cls::collectible, type::collectible) == Group::finds);
    check("films: with the type, or with a name", group(cls::discoverable, type::collectible, false, false) == Group::films && group(cls::discoverable, 5) == Group::films);
    check("a hiding place is not a film", group(cls::discoverable, 5, false, false) == Group::none);
    check("memberships before things to read", group(cls::document, type::passB) == Group::passes && group(cls::document, 1) == Group::reading);
    check("hunting before goods to sell", group(cls::commodity, 1, false, true, true) == Group::hunting && group(cls::commodity, 1) == Group::loot);
    check("carried things before both", group(cls::commodity, type::carry, false, true, true) == Group::carry);
    check("valuables by class and by type", group(cls::valuable, 1) == Group::valuables && group(cls::collectible, type::valuable) == Group::valuables);
    check("weapons and vehicles have pages of their own", group(cls::weapon, type::food) == Group::none && group(cls::vehicle, type::food) == Group::none);
    check("weapon parts and clothes are in no group", group(cls::weaponPart, 1) == Group::none && group(cls::clothing, 1) == Group::none);
    bool never = true;
    for (const uint32_t hash : kNeverOffered) never &= groupOf({hash, cls::consumable, type::food, false, true, false}) == Group::none;
    check("never offered", never && std::size(kNeverOffered) == 8);
    check("every kind stands at its number", [] {
        for (int k = 0; k < kKindCount; ++k)
            if (static_cast<int>(kKinds[k].kind) != k) return false;
        return kKindCount == static_cast<int>(Kind::finish) + 1;
    }());
    check("kinds by tag and by place", kindOfTag(0xBF529E34) == Kind::trigger && kindOfTag(5) == Kind::more && kindOfPlace(0xEE5C0DB9) == Kind::patternB && kindOfPlace(0) == Kind::more);
    check("16 types of finishes", std::size(kFinishTypes) == 16 && familyOf(0xA4BCBFB3) == Family::wood && familyOf(1) == Family::none);
}

void testOrderOfNames() {
    const auto before = [](const char* a, const char* b) { return goods::sortKey(a) < goods::sortKey(b); };
    check("numbers by value", before("Card 9", "Card 10") && before("Card 2b", "Card 10a") && !before("Card 010", "Card 9"));
    check("letters without case", before("apple", "Banana") && before("Apple", "banana"));
    check("letters without marks", before("\xC3\x89" "clair", "Egg") && before("Zebra", "\xC3\x9C" "zzz") == false);
    check("a number is one thing: what follows it counts after it", before("7 up", "70") && before("0", "1") && before("Card", "Card 1") && before("Card 1", "Cards"));
    check("numbers of any length", before(std::string(39, '9').c_str(), ("1" + std::string(39, '0')).c_str()) && before(std::string(79, '9').c_str(), ("1" + std::string(79, '0')).c_str()) &&
                                       before(std::string(200, '8').c_str(), std::string(200, '9').c_str()) && before(std::string(200, '9').c_str(), "a"));
    const auto same = [](const char* a, const char* b) { return goods::sortKey(a) == goods::sortKey(b); };
    check("capitals with marks as well", same("\xC3\x84RGER", "arger") && same("\xC3\xA9\xC3\x89\xC3\xA8\xC3\xAA\xC3\xAB", "eeeee") && same("\xC3\xBF\xC5\xB8", "yy"));
    check("German: marked vowels with the plain ones, ss", same("\xC3\xB6\xC3\x96\xC3\xBC\xC3\x9C\xC3\xA4", "oouua") && same("Stra\xC3\x9F" "e", "STRASSE") && same("\xE1\xBA\x9E", "ss"));
    check("Danish: ae, o, a", same("\xC3\x86" "ble", "aeble") && same("\xC3\xB8l", "ol") && same("\xC3\x85rhus", "arhus"));
    check("Icelandic: th, d", same("\xC3\x9E\xC3\xB3r", "thor") && same("\xC3\xB0\xC3\x90", "dd"));
    check("Spanish: n with a tilde is a letter behind n", before("Nuez", "\xC3\x91" "ame") && before("nz", "\xC3\xB1" "a") && before("\xC3\xB1u", "Oca") && same("\xC3\x91", "\xC3\xB1") && same("Caf\xC3\xA9 Le\xC3\xB3n", "cafe leon"));
    check("a mark of its own behind the letter", same("e\xCC\x81" "clair", "eclair"));
    check("the tilde of the n as a sign of its own, also among other marks", same("n\xCC\x83u", "\xC3\xB1u") && same("N\xCC\x83", "\xC3\xB1") && before("nz", "n\xCC\x83" "a") && before("n\xCC\x83u", "Oca") &&
                                                                                 same("n\xCC\xA3\xCC\x83", "\xC3\xB1\xCC\xA3") && same("n\xCC\x81\xCC\x83", "\xC5\x84\xCC\x83") && same("\xC3\xB1\xCC\x83", "\xC3\xB1"));
    check("a tilde behind anything else and other marks on the n do not count", same("a\xCC\x83", "a") && same("na\xCC\x83", "na") && same("n\xCC\x81", "n") && same("n \xCC\x83", "n ") && same("\xCC\x83n", "n"));
    int split = 0, unlike = 0;
    for (wchar_t whole = 0xC0; whole < 0x180; ++whole) {
        wchar_t parts[8] = {};
        const int count = FoldStringW(MAP_COMPOSITE, &whole, 1, parts, 8);
        if (count < 2) continue;
        std::string one, several;
        textcore::appendLetter(one, whole);
        for (int i = 0; i < count; ++i) textcore::appendLetter(several, parts[i]);
        ++split, unlike += !same(one.c_str(), several.c_str());
    }
    check("every marked letter: whole or in parts is the same", split > 100 && unlike == 0);
    check("the signs between the letters stay", !same("3 \xC3\x97 4", "3 x 4") && !same("\xC3\xB7", "") && goods::sortKey("\xE2\x82\xAC!") == "\xE2\x82\xAC!");
    check("other languages stay", goods::sortKey("\xE3\x81\x82 \xF0\x9F\x98\x80") == "\xE3\x81\x82 \xF0\x9F\x98\x80");
    check("leading zeros do not count", goods::sortKey("No. 007") == goods::sortKey("No. 7") && goods::sortKey("0") == goods::sortKey("00"));
    check("half a letter at the end", goods::sortKey("a\xC3").compare(0, 1, "a") == 0 && before("a\xE2\x82", "b") && goods::sortKey("").empty());
}

void testSlowSort() {
    struct Less {
        bool operator()(const std::pair<int, int>& a, const std::pair<int, int>& b) const { return a.first < b.first; }
    };
    std::mt19937 random(7);
    bool right = true, small = true;
    for (const std::size_t count : {0u, 1u, 2u, 255u, 256u, 257u, 511u, 513u, 5000u, 70001u}) {
        std::vector<std::pair<int, int>> v(count), want;
        for (std::size_t i = 0; i < count; ++i) v[i] = {static_cast<int>(random() % 500), static_cast<int>(i)};
        want = v;
        std::stable_sort(want.begin(), want.end(), Less{});
        goods::SlowSort<std::pair<int, int>, Less> sort;
        sort.start(v);
        std::size_t steps = 0;
        while (!sort.step()) small &= ++steps < 2000;
        right &= v == want;
    }
    check("sorted in steps, equal ones keep their order", right);
    check("it comes to an end", small);
}

// ---- The list of goods ------------------------------------------------------------------------------------------------
void testGoods() {
    Game game;
    anew(game);
    check("before the first tick it waits", goods::state() == State::waiting && !goods::list() && !goods::find(sample::kApple) && goods::inGroup(0).empty());
    goods::tick(1000);
    goods::tick(3900);
    check("nothing is read in the first three seconds", game.copies == 0 && goods::state() == State::waiting);
    g_ms = 3950;
    const unsigned before = goods::version();
    const int ticks = run(400);
    check("both lists are there", ticks > 0, why() + g_log);
    check("nothing was read that is not there", game.strays.empty());
    int percent = 0;
    check("ready is 100 percent", goods::state(&percent) == State::ready && percent == 100 && goods::version() > before);
    check("the log says what was read", g_log.find("the game's list of goods read from the game: ") != std::string::npos && g_log.find("(0 left out)") != std::string::npos, g_log);
    check("every good is there", goods::list()->all().size() == game.items.size());
    const goods::Good* const apple = goods::find(sample::kApple);
    check("one good", apple && apple->cls == goods::cls::consumable && apple->type == goods::type::food && apple->group == goods::Group::food && apple->named);
    check("its words", goods::name(sample::kApple) == "Apple" && goods::about(sample::kApple) == "Red and sweet.");
    check("no such good", !goods::find(1) && goods::name(1) == "0x00000001" && goods::about(1).empty() && goods::wordsFor(1).empty());

    const auto in = [](goods::Group g) { return names(goods::inGroup(groupIndex(g))); };
    const uint32_t nameless = joaat("sample_nameless_drink");
    check("food by name, without a name last", in(goods::Group::food) == "Apple, \xC3\x89" "clair, Water, " + goods::hashText(nameless), in(goods::Group::food));
    check("cards by subject, then by number", in(goods::Group::cards) == "Card 9, Card 10, Card 11", in(goods::Group::cards));
    check("films without hiding places", in(goods::Group::films) == "The long day", in(goods::Group::films));
    check("hunting and goods to sell", in(goods::Group::hunting) == "Gull, good" && in(goods::Group::loot) == "Car radio");
    int offered = 0;
    bool each = true;
    for (int g = 0; g < goods::kGroupCount; ++g) offered += static_cast<int>(goods::inGroup(g).size()), each &= !goods::inGroup(g).empty();
    check("each of the 15 groups has something", each && goods::kGroupCount == 15);
    check("all groups together", offered == 20 && goods::inGroup(-1).size() == 20, std::to_string(offered));
    check("no such group", goods::inGroup(15).empty() && goods::inGroup(-2).empty() && goods::inGroup(255).empty());
    check("the subject of a card", goods::said(joaat("sample_card_gull"), goods::label::group) == "Birds");

    check("all clothes", goods::clothes().size() == 1000 && std::is_sorted(goods::clothes().begin(), goods::clothes().end()));
    const uint32_t shirt = joaat("sample shirt 7");
    check("a shirt: its type, who wears it, its words", goods::find(shirt)->type == 22 && goods::hasTag(shirt, goods::tag::jason) && !goods::hasTag(shirt, goods::tag::lucia) &&
                                                            goods::name(shirt) == "Shirt 7" && goods::said(shirt, goods::label::variant) == "Colour 7");
    const auto list = goods::list();
    check("the same for another thread", list && list->find(shirt) == goods::find(shirt) && list->label(shirt, goods::label::shortName) != 0 && list->label(shirt, 1) == 0);
    check("three weapons", goods::weapons().size() == 3);
    check("a version and a tyre set", names(goods::standouts()) == "Harbour edition" && names(goods::tyres()) == "Rain tyres");
}

void testWeapons() {
    using goods::Kind;
    Game game;
    anew(game);
    check("read again", run(400) > 0, g_log);
    const auto pistol = goods::placesOf(sample::kPistol);
    check("the pistol: own slot and four places", pistol.size() == 5 && pistol[0].ownSlot && pistol[0].slot == sample::kPistolSlot && goods::ownSlot(sample::kPistol) == sample::kPistolSlot,
          std::to_string(pistol.size()));
    if (pistol.size() != 5) return;
    check("in our order", pistol[1].kind == Kind::magazine && pistol[2].kind == Kind::muzzle && pistol[3].kind == Kind::optic && pistol[4].kind == Kind::frameColour);
    check("the slot for ammunition is no place", std::none_of(pistol.begin(), pistol.end(), [](const auto& p) { return p.slot == joaat("sample ammunition"); }));
    check("the normal base part", goods::standardPart(sample::kPistol) == sample::kPistolBase && pistol[0].standard == sample::kPistolBase && pistol[0].parts[0] == sample::kPistolBase);
    check("magazines: the standard one first", names(pistol[1].parts) == "Standard, Extended" && pistol[1].standard == pistol[1].parts[0], names(pistol[1].parts));
    check("a suppressor is never what a gun is sold with", pistol[2].standard == 0 && names(pistol[2].parts) == "Suppressor");
    check("sights: standard first, then by name", names(pistol[3].parts) == "Standard, Bright dot, Red dot", names(pistol[3].parts));
    check("finishes by name, without a name last", pistol[4].finish && pistol[4].standard == 0 && names(pistol[4].parts).rfind("Blue, Red, 0x", 0) == 0, names(pistol[4].parts));
    const auto rifle = goods::placesOf(sample::kRifle);
    const auto* const frame = placeOf(rifle, Kind::more);
    check("a part without a name in the other class", rifle.size() == 6 && frame && !frame->finish && frame->parts.size() == 1 && !goods::find(frame->parts[0])->named);
    check("it is the standard one", frame && frame->standard == joaat("weaponmod_autorifle_assault_frame_regular_01"));
    check("the rifle's magazines", placeOf(rifle, Kind::magazine) && names(placeOf(rifle, Kind::magazine)->parts) == "Standard, Extended, Short");
    check("versions with a name", names(goods::namedVersions(sample::kPistol)) == "Harbour pistol" && names(goods::namedVersions(sample::kBat)) == "Painted bat");
    check("a bat has one slot", goods::placesOf(sample::kBat).size() == 1 && goods::ownSlot(sample::kBat) == joaat("sample bat slot") &&
                                    goods::standardPart(sample::kBat) == joaat("weaponkit_melee_bat_001"));
    check("places on another base part", goods::placesOf(sample::kPistol, joaat("weaponkit_pistol_service_shop_sample")).size() == 5);

    const uint32_t dot = joaat("weaponmod_pistol_service_sight_dot_02"), silencer = joaat("weaponmod_pistol_service_muzzle_suppressor_01");
    check("what a part changes", goods::changes(dot).accuracy == 1 && goods::changes(dot).damage == 4 && !goods::changes(dot).range);
    check("less is less", goods::changes(silencer).range == -1 && goods::changes(silencer).accuracy == 3 && goods::changes(joaat("weaponmod_pistol_service_mag_long_01")).handling == -2);
    check("no changes", !goods::changes(sample::kPistolBase).any() && !goods::changes(1).any());
    check("fits", goods::fits(dot, pistol[3].slot) && !goods::fits(dot, pistol[2].slot) && !goods::fits(1, pistol[3].slot));
    check("kind of a part", goods::kindOf(dot) == Kind::optic && goods::kindOf(joaat("sample_finish_red")) == Kind::finish && goods::kindOf(1) == Kind::more);
    check("facts for the widget", goods::said(sample::kRifle, goods::label::calibre) == "7.62 mm" && goods::said(sample::kRifle, goods::label::fireMode) == "Automatic" &&
                                      goods::said(sample::kRifle, goods::label::cls) == "Assault rifle");
    check("not a weapon", goods::placesOf(sample::kApple).empty() && goods::namedVersions(1).empty() && goods::ownSlot(sample::kApple) == 0);
}

void testSharedSlot() {  // bats, balls and rackets have one own slot together
    Game game;
    const uint32_t slot = joaat("sample bat slot"), metal = joaat("weaponspec_melee_bat_metal_default"), ball = joaat("weaponspec_sports_basketball_default");
    const auto add = [&](uint32_t hash, uint32_t cls, const char* name, bool gun) {
        sample::Item i;
        i.hash = hash, i.cls = cls, i.type = 11;
        (gun ? i.offers : i.fits) = {slot};
        if (name) i.labels = {{goods::label::name, name}};
        game.items.push_back(std::move(i));
    };
    add(metal, goods::cls::weapon, "Metal bat", true), add(ball, goods::cls::weapon, "Ball", true);
    add(joaat("weaponkit_melee_bat_metal_001"), goods::cls::weaponPart, nullptr, false), add(joaat("weaponkit_sports_basketball_001"), goods::cls::weaponPart, nullptr, false);
    add(joaat("weaponkit_melee_bat_character_baelux_01"), goods::cls::weaponPart, "Wooden one", false);
    add(joaat("weaponkit_melee_bat_metal_excon_discodw_01"), goods::cls::weaponPart, "Metal one", false);
    anew(game);
    check("read with a shared slot", run(400) > 0, g_log);
    check("each has its own normal part in it", goods::standardPart(sample::kBat) == joaat("weaponkit_melee_bat_001") && goods::standardPart(metal) == joaat("weaponkit_melee_bat_metal_001") &&
                                                    goods::standardPart(ball) == joaat("weaponkit_sports_basketball_001"));
    check("a version goes with its own gun", names(goods::namedVersions(sample::kBat)) == "Painted bat, Wooden one" && names(goods::namedVersions(metal)) == "Metal one, Painted bat" &&
                                                 names(goods::namedVersions(ball)) == "Painted bat", names(goods::namedVersions(metal)));
    check("the game's word for a gun", std::string(goods::gunWords(sample::kPistol)) == "pistol_service" && std::string(goods::gunWords(metal)) == "melee_bat_metal" &&
                                           std::string(goods::gunWords(joaat("weaponspec_autorifle_assault_short"))) == "autorifle_assault_short" && !*goods::gunWords(5));
}

void testOldNames() {
#ifdef VINCO_OLD_NAMES
    goods::startAnew(), carparts::startAnew();
    check("old names: empty lists before the game's are there", !kItems.size() && !kUniqueWeapons.size() && !wmWeapon(sample::kPistol) &&
                                                                    kGunInfo.size() == 1 && std::string(kGunInfo[0].calibre) == "9 mm");
    Game game;
    anew(game);
    check("read for the old names", run(400) > 0);
    int cards = 0;
    bool same = kItems.size() == goods::inGroup(-1).size();
    for (std::size_t n = 0; same && n < kItems.size(); ++n) {
        const CatItem& i = kItems[n];
        same &= i.hash == goods::inGroup(-1)[n] && goods::wordsFor(i.hash) == i.name && i.cat == static_cast<int>(goods::find(i.hash)->group);
        if (!std::strcmp(kItemCats[static_cast<std::size_t>(i.cat)], "Trading cards")) ++cards;
        if (i.hash == sample::kApple) same &= !std::strcmp(i.desc, "Red and sweet.");
    }
    check("old names: things to give", same && cards == 3 && std::size(kItemCats) == 15);
    const WmWeapon* const w = wmWeapon(sample::kPistol);
    check("old names: a weapon", w && w->baseSlot == sample::kPistolSlot && w->basePart == sample::kPistolBase && w->count == 4 && !wmWeapon(sample::kApple));
    for (int n = 0; w && n < w->count; ++n) {
        const WmSlot& s = kWmSlots[static_cast<std::size_t>(w->first + n)];
        const auto place = goods::placesOf(sample::kPistol)[static_cast<std::size_t>(n) + 1];
        bool fits = s.slot == place.slot && s.kind == static_cast<uint8_t>(place.kind) && (s.palette >= 0) == place.finish;
        if (s.palette >= 0) {
            const WmPalette& p = kWmPalettes[static_cast<std::size_t>(s.palette)];
            fits &= p.count == static_cast<int>(place.parts.size()) && kWmFinishes[static_cast<std::size_t>(p.first)].hash == place.parts[0] && !std::strcmp(kWmFinishes[static_cast<std::size_t>(p.first)].name, "Blue");
        } else {
            fits &= s.count == static_cast<int>(place.parts.size());
            for (int k = 0; fits && k < s.count; ++k) {
                const WmPart& p = kWmParts[static_cast<std::size_t>(s.first + k)];
                fits &= p.hash == place.parts[static_cast<std::size_t>(k)] && p.accuracy == goods::changes(p.hash).accuracy && (p.flags == 1) == (p.hash == place.standard);
            }
        }
        check("old names: a place of it", fits, std::string(goods::kKinds[s.kind].title));
    }
    const uint32_t version = joaat("weaponkit_pistol_service_shop_sample");
    const WmWeapon* const other = wmWeapon(sample::kPistol, version);
    check("old names: the same weapon with a version on", other && other != wmWeapon(sample::kPistol) && other->weapon == sample::kPistol && other->basePart == sample::kPistolBase &&
                                                              other->count + 1 == static_cast<int>(goods::placesOf(sample::kPistol, version).size()));
    check("old names: with the usual part on it is the usual row", wmWeapon(sample::kPistol, sample::kPistolBase) == wmWeapon(sample::kPistol));
    check("old names: versions", kUniqueWeapons.size() == 3 && std::any_of(kUniqueWeapons.begin(), kUniqueWeapons.end(), [](const UniqueWeapon& u) {
        return u.weapon == sample::kPistol && u.slot == sample::kPistolSlot && !std::strcmp(u.name, "Harbour pistol");
    }));
    const GunInfo* const rifle = std::find_if(kGunInfo.begin(), kGunInfo.end(), [](const GunInfo& g) { return g.key == sample::kRifle; });
    check("old names: facts of a gun", kGunInfo.size() == 3 && rifle != kGunInfo.end() && !std::strcmp(rifle->calibre, "7.62 mm") && !std::strcmp(rifle->cls, "Assault rifle"));
    if (rifle == kGunInfo.end()) return;
    game.language = 1;  // new lists; a pointer somebody kept is still good
    for (int n = 0; n < 40; ++n) goods::tick(g_ms += 50);
    check("old names: a kept fact stays", &kGunInfo[0] != rifle && rifle->key == sample::kRifle && !std::strcmp(rifle->mode, "Automatic"));
#endif
}

void testNames() {
    Game game;
    const uint32_t apple = joaat("text Apple"), water = joaat("text Water"), base = joaat("weaponkit_pistol_service_001");
    for (sample::Item& i : game.items)
        if (i.hash == base) i.labels = {{goods::label::variant, "Factory"}};
    anew(game);
    game.late = {apple};
    check("it waits for the words of its goods", run(100) == -1 && goods::state() == State::reading);
    int percent = 0;
    goods::state(&percent);
    check("and says how far it is", percent >= 78 && percent < 100 && why() == "The game's list is being read: " + std::to_string(percent) + "%", why());
    game.late.clear();
    check("then it comes", run(60) > 0);
    check("a weapon part is called by its variant", goods::name(base) == "Factory");
    check("a card by nothing but a name", goods::name(joaat("sample_nameless_drink")) == goods::hashText(joaat("sample_nameless_drink")));

    game.words[apple] = "Zucchini", game.words[water] = "Agua", game.language = 1;
    const unsigned before = goods::version();
    for (int n = 0; n < 20; ++n) goods::tick(g_ms += 50);
    check("another language: put in order anew", names(goods::inGroup(0)).rfind("Agua, \xC3\x89" "clair, Zucchini", 0) == 0 && goods::version() > before, names(goods::inGroup(0)));

    // Nobody looks the names up: the list comes all the same.
    anew(game);
    game.late = {apple}, game.tickMicros = 1000;
    check("after ten seconds it comes without them", run(20000, 20) > 0, g_log);
    check("the good is there, at the end of its group", goods::inGroup(0)[2] == sample::kApple && goods::name(sample::kApple) == goods::hashText(sample::kApple), names(goods::inGroup(0)));
    game.late.clear(), game.tickMicros = 0;
    for (int n = 0; n < 200; ++n) goods::tick(g_ms += 1000);
    check("a name that comes later puts it in its place", goods::inGroup(0)[0] == sample::kApple && goods::name(sample::kApple) == "Apple", names(goods::inGroup(0)));
}

void later(int ticks, uint64_t step = 50) {
    for (int n = 0; n < ticks; ++n) goods::tick(g_ms += step), carparts::tick(g_ms);
}

carparts::Offer offered(uint32_t kit) {  // it is read in the ticks after the first question
    for (int n = 0; n < 200 && !carparts::offerOf(kit).read; ++n) later(1);
    return carparts::offerOf(kit);
}
std::vector<uint32_t> fitting(uint32_t kit) { return offered(kit), carparts::fitting(kit); }

// The game gives only some words in a tick, and a page asks for its texts once per version of the list.
void testWordsThatComeLate() {
    Game game;
    game.slow = true;
    anew(game);
    int ticks = 0;
    for (; ticks < 2000 && goods::state() != State::ready; ++ticks) game.lookUp(20, 2), goods::tick(g_ms += 50), carparts::tick(g_ms);
    check("slow words: the list comes", goods::state() == State::ready, g_log);
    for (const sample::Item& i : game.items)  // the names are there, the other words are not
        for (const auto& [kind, words] : i.labels)
            if (kind == goods::label::name || kind == goods::label::title) game.known.insert(joaat(("text " + words).c_str()));
    for (uint32_t other = 1; other <= 30000; ++other) game.noted.insert(other);  // more than a minute of other texts goes first
    const auto textsOfPage = [] {  // as a page does it: everything at once
        std::string all;
        for (const uint32_t hash : goods::inGroup(-1)) all += goods::name(hash) + ": " + goods::about(hash) + "\n";
        for (const uint32_t weapon : goods::weapons()) {
            for (const uint32_t kind : {goods::label::cls, goods::label::calibre, goods::label::fireMode}) all += goods::said(weapon, kind) + ", ";
            for (const uint32_t version : goods::namedVersions(weapon)) all += goods::name(version) + ": " + goods::about(version) + ", ";
        }
        return all + "\n";
    };
    unsigned from = goods::version(), rebuilt = 0;
    std::string page = textsOfPage();
#ifdef VINCO_OLD_NAMES
    const auto guns = [] {
        std::string all;
        for (const GunInfo& g : kGunInfo) all += std::string(g.cls) + ", " + g.calibre + ", " + g.mode + "\n";
        for (const UniqueWeapon& u : kUniqueWeapons) all += std::string(u.name) + ": " + u.shop + "\n";
        return all;
    };
    std::string widget = guns();
    check("a gun is in the list before its words are", kGunInfo.size() == 3);
#endif
    const auto live = [&](int most) {
        for (int n = 0; n < most; ++n) {
            game.lookUp(20, 2), goods::tick(g_ms += 50), carparts::tick(g_ms);
            if (goods::version() == from) continue;
            from = goods::version(), ++rebuilt, page = textsOfPage();
#ifdef VINCO_OLD_NAMES
            widget = guns();
#endif
        }
    };
    live(3000);
    game.slow = false;
    check("slow words: a page gets all of them in the end", page == textsOfPage() && page.find("Red and sweet.") != std::string::npos && page.find("7.62 mm") != std::string::npos, page);
#ifdef VINCO_OLD_NAMES
    check("slow words: the facts of the guns as well", widget == guns() && widget.find("7.62 mm") != std::string::npos, widget);
#endif
    check("the page is not built for every word", rebuilt < 15, std::to_string(rebuilt));

    // What nobody asks for in advance: the page that shows it is told when it has come.
    game.slow = true, game.room = 0;
    const uint32_t shirt = joaat("sample shirt 7"), hood2 = joaat("sample_hood_02");
    game.words[hood2] = "Slatted hood";
    check("no room in this tick: no words", goods::said(shirt, goods::label::variant).empty() && carparts::name(hood2) == "Hood 2");
    live(10);
    check("they have come and the version says so", goods::said(shirt, goods::label::variant) == "Colour 7" && carparts::name(hood2) == "Slatted hood");
    unsigned before = goods::version();
    game.room = 0;
    check("asked at a bad moment", goods::said(joaat("sample shirt 8"), goods::label::variant).empty());
    live(10);
    check("the version goes up", goods::version() == before + 1);
    game.room = 0;
    check("a vehicle part without words", carparts::name(joaat("sample_odd")) == "0x12345678 1");
    before = goods::version();
    live(1000);
    check("what the game has no words for changes nothing", goods::version() == before);
}
void testWordsThatNeverCome() {  // a gun is a gun, its rounds are counted
#ifdef VINCO_OLD_NAMES
    Game game;
    anew(game);
    game.words.erase(joaat("text 7.62 mm")), game.words.erase(joaat("text Automatic"));
    check("read without the word for a calibre", run(400) > 0);
    const GunInfo* const rifle = std::find_if(kGunInfo.begin(), kGunInfo.end(), [](const GunInfo& g) { return g.key == sample::kRifle; });
    check("a gun without the word for its calibre", rifle != kGunInfo.end() && !*rifle->calibre && !*rifle->mode && !std::strcmp(rifle->cls, "Assault rifle"));
    game.words[joaat("text 7.62 mm")] = "7.62 mm";
    later(1400, 100);
    const GunInfo* const again = std::find_if(kGunInfo.begin(), kGunInfo.end(), [](const GunInfo& g) { return g.key == sample::kRifle; });
    check("a word that comes with a later file is taken", again != kGunInfo.end() && !std::strcmp(again->calibre, "7.62 mm"));
#endif
}

// ---- What can be wrong with the memory --------------------------------------------------------------------------------
// One read that fails: the round is lost, the next one is whole. Nothing may come out thinner because of it.
std::string whatIsMissing(const Game& game) {
    std::string missing;
    const auto want = [&](bool there, const char* what) { missing += there ? "" : std::string(what) + ", "; };
    want(goods::state() == State::ready && carparts::state() == State::ready, "a list");
    want(goods::list() && goods::list()->all().size() == game.items.size(), "goods");
    want(goods::name(sample::kApple) == "Apple" && goods::name(joaat("sample shirt 999")) == "Shirt 999", "names");
    want(goods::changes(joaat("weaponmod_pistol_service_sight_dot_02")).any(), "changes");
    want(goods::placesOf(sample::kPistol).size() == 5, "places");
    want(carparts::all().size() == 7, "parts");
    want(carparts::presets().size() == 3, "versions");
    want(fitting(sample::kCar).size() == 3, "the vehicle's own list");
    return missing;
}
void testOneFault() {
    for (const auto& [what, where] : std::vector<std::pair<const char*, int>>{{"the pointer to the lists", 0}, {"where the effects are", 1}, {"how many effects", 2}, {"where the goods are", 3}, {"how many goods", 4},
             {"where the names are", 5}, {"how many names", 6}, {"the goods", 7}, {"the effects", 8}, {"the names", 9}, {"the base of the records", 10}, {"the table of parts", 11}, {"the table of versions", 12},
             {"the table of vehicles", 13}, {"the head of the parts", 14}}) {
        std::string missing;
        int hit = 0;
        for (int skip = 0; skip < 8; ++skip) {  // each of them is read several times in a round
            Game game;
            anew(game);
            const uint64_t db = game.database, places[] = {Game::kImage + 0xABB75A0, db + 0x30, db + 0x38, db + 0x58, db + 0x60, db + 0x110, db + 0x118, game.goodsAt + 0x5000, game.effectsAt + 8, game.labelsAt + 0x300,
                                                           Game::kImage + 0xAB83EC0, Game::kImage + 0xAB83EB8, Game::kImage + 0xA922F18, Game::kImage + 0xA922F20, game.partTable + 0x14};
            game.broken = places[where], game.brokenAfter = skip, game.brokenTimes = 1;
            run(1000);
            hit += !game.brokenTimes, game.broken = 0;
            if (const std::string gone = whatIsMissing(game); !gone.empty()) missing += std::to_string(skip) + ": " + gone;
        }
        check((std::string("one fault: ") + what).c_str(), hit > 0 && missing.empty(), missing + std::to_string(hit) + " hit");
    }
}
void testBrokenEntry() {  // a single entry: a moment later it is there. When it never is, the list comes without it
    const uint32_t red = joaat("sample_finish_red");
    for (const bool lasting : {false, true})
        for (const char* const what : {"places many goods share", "the name of a good", "a part", "a version", "a vehicle"}) {
            Game game;
            anew(game);
            const std::string which = what;
            const std::size_t vehicle = which == "a part" ? 0 : which == "a version" ? 8 : 11;  // in the order they were laid
            game.broken = which == "places many goods share" ? game.pointerAt(game.entryOf(red) + 8)
                          : which == "the name of a good"    ? game.labelsOf(sample::kApple)
                                                             : game.records + 0x100 + vehicle * 0x70 + 0x20;
            game.brokenTimes = lasting ? -1 : 1;
            const bool read = run(1000) > 0;
            const std::string missing = whatIsMissing(game);
            if (lasting) check(("never there: " + which).c_str(), read && !missing.empty() && g_log.find("round 2 of 3") != std::string::npos && g_log.find("round 3 of 3") == std::string::npos, missing + g_log);
            else check(("there a moment later: " + which).c_str(), read && !game.brokenTimes && missing.empty() && g_log.find("round 1 of 3") != std::string::npos, missing + g_log);
            if (lasting && which == "places many goods share")
                check("only one of them is left out", goods::list()->all().size() == game.items.size() - 1 && goods::placesOf(sample::kPistol).size() == 4, g_log);
            game.broken = 0;
            g_playing = false, later(1), g_playing = true, later(400);
            check("after a load it is", whatIsMissing(game).empty(), whatIsMissing(game) + g_log);
        }
}
// A table beside the main one that cannot be read at all: three rounds, then the list comes without it, and the next load asks again.
void testLastingFault() {
    const uint32_t dot = joaat("weaponmod_pistol_service_sight_dot_02");
    const auto load = [] { g_playing = false, later(1), g_playing = true, later(600); };
    for (const uint64_t at : {uint64_t{0x30}, uint64_t{0}}) {  // the head of the effects, their list
        Game game;
        anew(game);
        game.broken = at ? game.database + at : game.effectsAt + 8;
        check("effects that cannot be read: the goods come without them", run(1000) > 0 && !goods::changes(dot).any() && goods::name(dot) == "Bright dot" && g_log.find("round 2 of 3") != std::string::npos &&
                                                                              g_log.find("round 3 of 3") == std::string::npos, g_log);
        game.broken = 0;
        load();
        check("the next load brings them", goods::changes(dot).any(), g_log);
    }
    for (const uint32_t rva : {0xA922F18u, 0xA922F20u}) {
        Game game;
        anew(game);
        game.broken = Game::kImage + rva;
        const bool versions = rva == 0xA922F18u;
        check("a table of the vehicles that cannot be read: the parts come without it",
              run(1000) > 0 && carparts::all().size() == 7 && carparts::presets().size() == (versions ? 0u : 3u) && fitting(sample::kCar).empty() != versions && g_log.find("without them") != std::string::npos, g_log);
        game.broken = 0;
        load();
        check("the next load brings it", carparts::presets().size() == 3 && fitting(sample::kCar).size() == 3, g_log);
    }
    Game game;
    anew(game);
    game.broken = game.database + 0x110;
    check("where the names are cannot be read: no list without names", run(1000) == -1 && goods::state() == State::off && !goods::list() && g_log.find("round 3 of 3") != std::string::npos, g_log);
    game.broken = 0;
    load();
    check("the next load has them", whatIsMissing(game).empty(), whatIsMissing(game) + g_log);
}
void testBadMemory() {
    const auto spoilt = [](const char* what, auto&& spoil, const char* reason) {
        Game game;
        anew(game);
        spoil(game);
        const int ticks = run(400);
        check(what, ticks == -1 && goods::state() == State::off && !goods::list() && g_log.find(reason) != std::string::npos && g_log.find("round 3 of 3") != std::string::npos, why() + " | " + g_log);
        check("  the page has a sentence", why().find("could not be read") != std::string::npos);
        check("  vehicle parts do not mind", carparts::state() == State::ready);
        const int copies = game.copies;
        for (int n = 0; n < 100; ++n) goods::tick(g_ms += 50);
        check("  and it rests", game.copies - copies < 40, std::to_string(game.copies - copies));
    };
    spoilt("hashes out of order", [](Game& g) { g.set(g.entryOf(sample::kApple), uint32_t{5}); }, "not in order");
    spoilt("a count that is too large for the block", [](Game& g) { g.set(g.database + 0x60, uint16_t{0xFFFF}); }, "cannot be read");
    spoilt("a count that is too small", [](Game& g) { g.set(g.database + 0x60, uint16_t{12}); }, "12 goods");
    spoilt("a wild pointer to the table", [](Game& g) { g.set(g.database + 0x58, uint64_t{0x1234}); }, "not where it should be");
    spoilt("a fault in the middle of the table", [](Game& g) { g.broken = g.goodsAt + 0x5000; }, "cannot be read");
    spoilt("labels that cannot be read", [](Game& g) { g.set(g.database + 0x118, uint16_t{0xFFF0}); }, "list of names");
    spoilt("more than a hundred goods with wild lists",
           [](Game& g) {
               for (int n = 0; n < 101; ++n) g.set(g.entryOf(joaat(("sample shirt " + std::to_string(n)).c_str())) + 8 + 0x30, uint64_t{0xFFFFFFFFFFFFFFF0ull});
           },
           "more than 100 goods");
    {
        Game game;
        anew(game);
        for (int n = 0; n < 100; ++n) game.set(game.entryOf(joaat(("sample shirt " + std::to_string(n)).c_str())) + 8 + 0x30, uint64_t{0xFFFFFFFFFFFFFFF0ull});
        check("a hundred of them are left out", run(400) > 0 && goods::clothes().size() == 900 && !goods::find(joaat("sample shirt 3")) && g_log.find("(100 left out)") != std::string::npos, g_log);
        check("a wild pointer is not even asked for", game.strays.empty());
    }
    {
        Game game;
        for (sample::Item& i : game.items)
            if (i.hash == sample::kApple || i.hash == joaat("sample_card_gull")) i.tags.assign(i.hash == sample::kApple ? 0 : 4095, 7u), i.tags.push_back(goods::tag::card);
        anew(game);
        check("a list of 4,096 entries is read", run(400) > 0 && goods::hasTag(joaat("sample_card_gull"), goods::tag::card) && goods::find(joaat("sample_card_gull"))->group == goods::Group::cards);
        for (sample::Item& i : game.items)
            if (i.hash == joaat("sample_card_gull")) i.tags.push_back(8);
        anew(game);
        check("one of 4,097 is not", run(400) > 0 && !goods::find(joaat("sample_card_gull")) && goods::find(sample::kApple));
    }
    {
        Game game;
        anew(game);
        game.set(game.effectsAt + 28, uint32_t{0});
        check("effects out of order: no changes, all else is there", run(400) > 0 && !goods::changes(joaat("weaponmod_pistol_service_sight_dot_02")).any() &&
                                                                          goods::placesOf(sample::kPistol).size() == 5 && g_log.find("effects cannot be read") != std::string::npos);
    }
    {
        Game game;
        game.build = false;
        anew(game);
        run(100);
        check("another version of the game: off at once, nothing is read", goods::state() == State::off && carparts::state() == State::off && !game.copies && why().find("version") != std::string::npos, why());
    }
    {
        Game game;
        anew(game);
        const uint64_t db = game.database;
        game.set(Game::kImage + 0xABB75A0, uint64_t{0});
        run(100, 100);
        check("not loaded yet: it waits", goods::state() == State::waiting && why().find("not loaded") != std::string::npos && g_log.find("round") == std::string::npos, why() + g_log);
        game.set(Game::kImage + 0xABB75A0, db);
        check("and reads when it is", run(400) > 0);
    }
}

void testChance() {  // whatever stands in the memory: it comes to an end, and every question has an answer
    std::mt19937 random(20261223);
    int ready = 0, off = 0, rounds = 0;
    for (; rounds < 150; ++rounds) {
        Game game;
        anew(game);
        for (int n = 0; n < 12; ++n) game.spoil(random);
        for (int n = 0; n < 400; ++n) goods::tick(g_ms += 50), carparts::tick(g_ms);
        for (const State s : {goods::state(), carparts::state()}) ready += s == State::ready, off += s == State::off || s == State::waiting;
        std::size_t seen = 0;
        for (const uint32_t weapon : goods::weapons()) {
            for (const auto& p : goods::placesOf(weapon)) seen += p.parts.size() + static_cast<std::size_t>(goods::changes(p.standard).any());
            seen += goods::namedVersions(weapon).size();
        }
        for (const uint32_t hash : goods::inGroup(-1)) seen += goods::name(hash).size() + goods::about(hash).size();
        for (const uint32_t place : carparts::places()) seen += carparts::inPlace(place).size() + carparts::placeName(place).size();
        for (const carparts::Part& p : carparts::all()) seen += carparts::name(p.id).size() + static_cast<std::size_t>(carparts::record(p.id) & 1);
        seen += carparts::fitting(sample::kCar).size() + carparts::presetsOf(sample::kCarModel).size();
        if (goods::state() == State::ready && !seen) break;
    }
    check("spoilt memory: it always comes to an end", ready + off == 300 && ready > 100 && rounds == 150, std::to_string(ready) + " ready, " + std::to_string(off) + " off");
}

void testLife() {
    Game game;
    anew(game);
    g_playing = false;
    run(100, 100);
    check("no player, no reading", !game.copies && goods::state() == State::waiting);
    g_playing = true;
    check("the player is there", run(400) > 0);
    {  // the player is in a studio of ours from the first moment on
        Game other;
        anew(other), g_studio = true;
        check("a studio films: the lists are read all the same", run(400) > 0 && !host::playing());
        g_studio = false;
    }
    anew(game);
    check("and once more", run(400) > 0);
    const uint32_t* const old = goods::clothes().begin();
    const auto held = goods::list();
    // A load that changes nothing, then one after which the game has made its list anew.
    g_playing = false, goods::tick(g_ms += 50), g_playing = true;
    int copies = game.copies;
    for (int n = 0; n < 400; ++n) goods::tick(g_ms += 50);
    check("after a load it only looks whether it is the same", goods::clothes().begin() == old && game.copies - copies < 40, std::to_string(game.copies - copies));
    game.items.erase(std::find_if(game.items.begin(), game.items.end(), [](const sample::Item& i) { return i.hash == sample::kApple; }));
    game.use();
    for (int n = 0; n < 600; ++n) goods::tick(g_ms += 50), carparts::tick(g_ms);
    check("a new list of the game is read", !goods::find(sample::kApple) && goods::state() == State::ready && goods::list() != held);
    check("who holds the old one still has it", held->find(sample::kApple) != nullptr);
    // A new list that cannot be read at first: the old one stays, and the new one is read when it can be.
    g_log.clear();
    game.items.erase(std::find_if(game.items.begin(), game.items.end(), [](const sample::Item& i) { return i.hash == sample::kBat; }));
    game.use();
    game.broken = game.goodsAt + 0x5000;
    for (int n = 0; n < 300; ++n) goods::tick(g_ms += 50);
    check("a new list that cannot be read: the old one stays", goods::state() == State::ready && goods::find(sample::kBat) && g_log.find("round 1 of 3") != std::string::npos, g_log);
    game.broken = 0;
    for (int n = 0; n < 600; ++n) goods::tick(g_ms += 50);
    check("and it is read when it can be", !goods::find(sample::kBat) && goods::find(sample::kPistol), g_log);
    game.items.pop_back();
    game.use();
    game.broken = game.goodsAt + 0x5000, g_log.clear();
    for (int n = 0; n < 1200; ++n) goods::tick(g_ms += 50);
    copies = game.copies;
    for (int n = 0; n < 1200; ++n) goods::tick(g_ms += 50);
    check("three bad rounds, then it rests", g_log.find("round 3 of 3") != std::string::npos && g_log.find("round 1 of 3") == g_log.rfind("round 1 of 3") && game.copies - copies < 100,
          std::to_string(game.copies - copies) + g_log);
    g_playing = false, goods::tick(g_ms += 50), g_playing = true, game.broken = 0, g_log.clear();
    for (int n = 0; n < 600; ++n) goods::tick(g_ms += 50);
    check("the next load tries again", g_log.find("read from the game") != std::string::npos, g_log);
    // A round that is lost at its very end, with names still missing in the list that stays.
    game.late = {joaat("text Water")}, game.tickMicros = 1000;
    anew(game);
    check("without one name", run(20000, 20) > 0, g_log);
    for (int n = 0; n < 900; ++n) game.items.push_back({joaat(("sample soup " + std::to_string(n)).c_str()), goods::cls::consumable, goods::type::food, 0, 0, {}, {}, {}, {}, {{goods::label::name, "Soup"}}});
    game.late.insert(joaat("text Soup"));
    game.use();
    g_log.clear();
    for (int n = 0; n < 3000; ++n) goods::tick(g_ms += 20);
    check("it waits for the new names, the old list is shown", g_log.empty() && !goods::find(joaat("sample soup 1")) && goods::find(joaat("sample_water")), g_log);
    game.set(game.database + 0x38, static_cast<uint16_t>(game.effects.size() - 1));
    for (int n = 0; n < 30000 && g_log.empty(); ++n) goods::tick(g_ms += 20);
    check("the round is lost", g_log.find("changed it while it was read") != std::string::npos, g_log);
    goods::tick(g_ms += 20);
    check("the list that stays is as it was", goods::find(joaat("sample_water")) && goods::inGroup(0).size() == 3 && !goods::find(joaat("sample soup 1")));
    game.late.clear(), game.tickMicros = 0;
    for (int n = 0; n < 600; ++n) goods::tick(g_ms += 50);
    check("the next round brings the new one", goods::find(joaat("sample soup 1")) && goods::inGroup(0).size() == 903, g_log);
    // The game changes its list in the middle of a round.
    anew(game);
    for (int n = 0; n < 200 && goods::state() != State::reading; ++n) goods::tick(g_ms += 50);
    game.tickMicros = 700;  // a slow machine: few steps in a tick
    for (int n = 0; n < 8; ++n) goods::tick(g_ms += 50);
    const uint16_t less = static_cast<uint16_t>(game.items.size() - 1);
    game.set(game.database + 0x60, less);
    game.tickMicros = 0;
    check("a list that changes while it is read is read once more", run(400) > 0 && g_log.find("round 1 of 3") != std::string::npos && goods::list()->all().size() == less, g_log);
    check("nothing was read that is not there", game.strays.empty());
}

double cycles() {
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return static_cast<double>(c);
}
double ownMs() {  // the time of this thread alone, whatever else the machine does
    static const double perMs = [] {
        double best = 0;
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        for (int n = 0; n < 40; ++n) {  // the machine takes something away from most of them
            const double from = cycles();
            QueryPerformanceCounter(&a);
            do QueryPerformanceCounter(&b);
            while (b.QuadPart - a.QuadPart < f.QuadPart / 1000);
            best = std::max(best, (cycles() - from) * static_cast<double>(f.QuadPart) / static_cast<double>(b.QuadPart - a.QuadPart) / 1000.0);
        }
        return best;
    }();
    return cycles() / perMs;
}
void testTime() {
    // As large as the game's: 27,000 goods of all classes, 52,000 vehicle parts.
    Game game;
    for (int n = 0; n < 24000; ++n) {
        sample::Item i;
        i.hash = joaat(("sample part goods " + std::to_string(n)).c_str()), i.cls = goods::cls::vehiclePart, i.type = 30, i.linked = joaat(("sample part " + std::to_string(n)).c_str());
        i.labels = {{goods::label::name, "Part " + std::to_string(n)}, {goods::label::shortName, "Short " + std::to_string(n)}, {goods::label::description, "About it"}};
        if (n % 8 == 0) i.cls = goods::cls::commodity, i.linked = 0;
        if (n % 8 == 1) i.cls = goods::cls::weaponDecoration, i.type = 0x9C86F6B6, i.linked = 0, i.fits = {sample::kFrameColour, static_cast<uint32_t>(n % 40)};
        game.items.push_back(std::move(i));
    }
    for (int n = 0; n < 52000; ++n) game.parts.push_back({joaat(("sample part " + std::to_string(n)).c_str()), n % 3 ? joaat("livery") : 1000u + static_cast<uint32_t>(n % 200)});
    game.parts.push_back(game.parts[20000]);  // one of them twice
    game.kits = {{sample::kCar, 1, {}, {}, std::vector<std::vector<uint32_t>>(192), {std::vector<std::vector<uint32_t>>(204)}}};
    for (std::size_t n = 0; n < 19000; ++n) game.kits[0].groups[n % 192].push_back(game.parts[n].id), game.kits[0].collections[0][n % 204].push_back(game.parts[n].id);
    goods::useMemory(nullptr);
    game.clock = goods::memory().micros;  // the real one
    anew(game);
    (void)ownMs();
    double best = 1000, gun = 1000, again = 1000;
    int rounds = 0;
    for (; rounds < 12 && (best >= 2 || gun >= 2 || again >= 2); ++rounds) {  // the best of some: a busy machine makes all of it slower
        goods::startAnew(), carparts::startAnew();
        double longest = 0;
        for (int n = 0, more = 0; n < 5000 && more < 200; ++n, more += carparts::state() == State::ready) {
            const double from = ownMs();
            goods::tick(g_ms += 50), carparts::tick(g_ms);
            longest = std::max(longest, ownMs() - from);
            if (carparts::state() == State::ready) (void)carparts::offerOf(sample::kCar);  // its own list is read in the ticks that follow
        }
        check("the 19,000 parts of one vehicle", carparts::offerOf(sample::kCar).read && carparts::offerOf(sample::kCar).parts >= 18900, g_log);
        best = std::min(best, longest);
        double from = ownMs();
        const std::size_t places = goods::placesOf(sample::kPistol).size() + goods::placesOf(sample::kRifle).size();
        gun = std::min(gun, ownMs() - from);
        check("the places of two guns", places == 11);
#ifdef VINCO_OLD_NAMES
        from = ownMs();
        const WmWeapon* const w = wmWeapon(sample::kPistol);
        again = std::min(again, ownMs() - from);
        check("the rows of a gun", w && w->count == 4);
#else
        again = 0;
#endif
    }
    std::printf("      %d rounds, the best: %.2f ms the longest tick, %.2f ms the places of two guns, %.2f ms the rows of the first gun\n", rounds, best, gun, again);
    check("no tick takes more than two milliseconds, also with a part that is there twice", best < 2, std::to_string(best));
    check("the first question about a gun takes less than two milliseconds", gun < 2 && again < 2, std::to_string(gun) + ", " + std::to_string(again));
    check("the part that is there twice counts once", carparts::all().size() == game.parts.size() - 2, std::to_string(carparts::all().size()));
}

// ---- Vehicle parts ----------------------------------------------------------------------------------------------------
// The seven tiles of the workshop studio: every place we know stands on the tile of its group.
void tiles() {
    using carparts::Group;
    using carparts::Tile;
    std::string lost, hidden;
    std::array<int, carparts::kTileCount> on{};
    for (const auto& p : carparts::knownPlaces()) {
        const Tile tile = carparts::tileOf(p.place);
        if (tile == Tile::none) hidden += std::string(p.title) + ", ";
        else ++on[static_cast<std::size_t>(tile)];
        if ((tile == Tile::extras) != (p.group == Group::sirens || p.group == Group::plate) || tile != carparts::textOf(p.group).tile) lost += std::string(p.title) + ", ";
    }
    check("no place we know lands in Extras but plates and sirens", lost.empty(), lost);
    check("only the tracker is on no tile", hidden == "Tracker, ", hidden);
    check("every tile has places", std::none_of(on.begin(), on.end(), [](int n) { return !n; }));
    check("a place nobody knows goes to Extras", carparts::tileOf(5) == Tile::extras && carparts::tileOf(0) == Tile::extras);
    const std::pair<const char*, Tile> some[] = {{"paint1_colour", Tile::paint}, {"livery", Tile::paint},          {"stickers_headlight", Tile::paint}, {"wheels", Tile::wheels},
                                                 {"wheel_camber", Tile::wheels}, {"suspension_front", Tile::wheels}, {"rims", Tile::wheels}, {"rims_rear", Tile::wheels}, {"tyres", Tile::wheels}, {"seat_lf", Tile::interior}, {"bonnet", Tile::body},            {"exhaust", Tile::body},
                                                 {"windows", Tile::body},        {"lights_front", Tile::lights},     {"window_tint_f_windscreen", Tile::lights}, {"seats", Tile::interior},
                                                 {"brakes", Tile::performance},  {"boost", Tile::performance},       {"plate_text", Tile::extras},      {"sirens_roof", Tile::extras}};
    for (const auto& [word, tile] : some) check(std::string("  the tile of ") + word, carparts::tileOf(joaat(word)) == tile);
}

void testOwnList() {
    const uint32_t hood = joaat("sample_hood_01");
    const uint32_t hood2 = joaat("sample_hood_02"), rims = joaat("sample_rims");
    const auto listed = [&](Game& game, sample::CarKit kit) {
        game.kits = {std::move(kit)};
        anew(game);
        run(400);
        return offered(sample::kCar);
    };
    const auto text = [](const carparts::Offer& o) { return std::to_string(o.parts) + " parts, " + std::to_string(o.own) + " own, " + std::to_string(o.shared) + " shared, " + std::to_string(o.places) + " places, " + std::to_string(o.groups) + " groups, " + std::to_string(o.collections) + " collections; " + g_log; };
    {  // most of the list is not in use: what is in use counts
        Game game;
        game.parts.push_back({joaat("sample_gone_too"), joaat("bonnet"), false});
        const auto o = listed(game, {sample::kCar, 1, {}, {hood, joaat("sample_gone"), joaat("sample_gone_too")}, {}, {}});
        check("a list with one part of three in use", fitting(sample::kCar) == std::vector<uint32_t>{hood} && o.whole, text(o));
    }
    // Where the parts of a vehicle are: in its info block, in its groups, in the groups of its collections. On 2026-12-24 the reader took the
    // groups for parts, and a car had none.
    {
        Game game;
        auto o = listed(game, {sample::kCar, 1, {}, {hood}, {}, {}});
        check("only parts of its own", o.whole && o.parts == 1 && o.own == 1 && !o.shared && o.places == 1, text(o));
        o = listed(game, {sample::kCar, 1, {}, {}, {{hood, hood2}, {rims}}, {}});
        check("only groups", o.whole && o.parts == 3 && !o.own && o.shared == 3 && o.places == 2 && o.groups == 2 && !o.collections, text(o));
        o = listed(game, {sample::kCar, 1, {}, {}, {}, {{{hood}, {rims}}, {{hood}}}});
        check("only collections, one part in two of them", o.whole && o.parts == 2 && !o.own && o.shared == 2 && o.groups == 3 && o.collections == 2, text(o));
        o = listed(game, {sample::kCar, 1, {}, {}, {}, {}});
        check("a vehicle that offers nothing", o.known && o.whole && !o.parts, text(o));
        o = listed(game, {sample::kCar, 1, {}, {hood}, {{}, {rims}}, {{}}});
        check("an empty group and an empty collection", o.whole && o.parts == 2, text(o));
    }
    {  // as large as in the game: 192 groups, 19,000 parts, each in two groups
        Game game;
        game.parts.clear(), game.presets.clear();
        sample::CarKit kit{sample::kCar, 1, {}, {}, std::vector<std::vector<uint32_t>>(192), {std::vector<std::vector<uint32_t>>(204)}};
        for (uint32_t n = 0; n < 19000; ++n) game.parts.push_back({0x1000u + n * 7, joaat("bonnet")}), kit.groups[n % 192].push_back(0x1000u + n * 7), kit.collections[0][n % 204].push_back(0x1000u + n * 7);
        const auto o = listed(game, kit);
        check("19,000 parts in 396 groups", o.whole && o.parts == 19000 && o.shared == 19000 && o.groups == 396 && o.collections == 1, text(o));
        const std::vector<uint32_t> list = fitting(sample::kCar);
        check("... each once and by number", list.size() == 19000 && std::is_sorted(list.begin(), list.end()));
        carparts::startAnew(), game.tickMicros = 100, g_log.clear();
        check("... on a slower machine", run(3000) > 0 && !carparts::offerOf(sample::kCar).read && carparts::fitting(sample::kCar).empty(), g_log);
        int ticks = 0;
        for (; ticks < 500 && !carparts::offerOf(sample::kCar).read; ++ticks) later(1);
        check("... over many ticks, and nothing before the end", ticks > 20 && ticks < 200 && carparts::fitting(sample::kCar) == list, std::to_string(ticks) + g_log);
        // A load in the middle: from the beginning. A new list of parts in the middle: too.
        carparts::startAnew(), run(3000), (void)carparts::offerOf(sample::kCar), later(5);
        carparts::startAnew(), run(3000), (void)carparts::offerOf(sample::kCar), later(5), g_studio = true;
        for (ticks = 0; ticks < 500 && !carparts::offerOf(sample::kCar).read; ++ticks) later(1);
        check("... the vehicle studio opens in the middle: it goes on", ticks < 200 && carparts::fitting(sample::kCar) == list, std::to_string(ticks) + g_log);
        carparts::startAnew(), g_studio = false, run(3000), (void)carparts::offerOf(sample::kCar), later(5);
        g_playing = false, later(2), g_playing = true;
        check("... a load in the middle", !carparts::offerOf(sample::kCar).read && fitting(sample::kCar) == list, g_log);
        carparts::startAnew(), run(3000), (void)carparts::offerOf(sample::kCar), later(5), carparts::startAnew(), run(3000);
        check("... the list of parts is read anew in the middle", fitting(sample::kCar) == list, g_log);
    }
    {  // more than there can be: said and left out, the rest counts
        Game game;
        const auto o = listed(game, {sample::kCar, 1, {}, {hood}, std::vector<std::vector<uint32_t>>(513), {}});
        check("513 groups are no list of the game", o.known && !o.whole && o.parts == 1 && g_log.find("left out: 513 groups, more than there can be") != std::string::npos, text(o));
        const auto many = listed(game, {sample::kCar, 1, {}, std::vector<uint32_t>(4097, hood), {{rims}}, {}});
        check("4,097 parts of its own neither", many.known && !many.whole && many.parts == 1 && many.shared == 1 && g_log.find("left out: 4097 parts of its own") != std::string::npos, text(many));
    }
    Game game;
    anew(game);
    check("read for the vehicle's list", run(400) > 0);
    game.broken = Game::kImage + 0xAB83EC0, game.brokenTimes = 1;
    (void)carparts::offerOf(sample::kCar), later(3);
    check("a bad moment: nothing yet", carparts::fitting(sample::kCar).empty() && !carparts::offerOf(sample::kCar).read, g_log);
    later(30);
    check("a second later it is there", carparts::fitting(sample::kCar).size() == 3, g_log);
    // Something in it that can never be read: three times, then what there is, until the next load.
    game.use();
    goods::startAnew(), carparts::startAnew();
    check("read once more", run(400) > 0);
    game.broken = Game::kImage + 0xAB83EC0, game.brokenTimes = -1, g_log.clear();
    for (int n = 0; n < 40; ++n) (void)carparts::fitting(sample::kCar), later(10);
    int asked = 0;
    for (std::size_t at = 0; (at = g_log.find("parts of the vehicle", at)) != std::string::npos; ++at) ++asked;
    const int copies = game.copies;
    check("it is not asked for ever", carparts::fitting(sample::kCar).empty() && carparts::offerOf(sample::kCar).read && game.copies == copies && asked == 3, std::to_string(asked) + g_log);
    game.broken = 0;
    g_playing = false, later(1), g_playing = true, later(1);
    check("the next load tries again: the list", fitting(sample::kCar).size() == 3, g_log);
}
// More vehicles that cannot be read than are kept otherwise: three tries each all the same, and the sound ones beside them are read.
void testManyBrokenVehicles() {
    const auto tries = [] {
        int n = 0;
        for (std::size_t at = 0; (at = g_log.find("cannot be read, try", at)) != std::string::npos; ++at) ++n;
        return n;
    };
    const uint32_t bad = 0x9000, good = 0x9100;
    Game game;
    game.kits.clear();
    for (uint32_t k = 0; k < 24; ++k) game.kits.push_back({(k < 12 ? bad : good) + k % 12, 1, {}, {joaat("sample_hood_01")}, {{joaat("sample_rims")}}, {}});
    anew(game);
    check("many vehicles: the lists", run(400) > 0, g_log);
    const auto askAll = [&](uint32_t first, int rounds) {
        for (int n = 0; n < rounds; ++n, later(4))
            for (uint32_t k = 0; k < 12; ++k) (void)carparts::offerOf(first + k);
    };
    game.broken = Game::kImage + 0xAB83EC0, game.brokenTimes = -1, g_log.clear();
    askAll(bad, 200);
    check("twelve that cannot be read, asked in turn: three tries each", tries() == 36, std::to_string(tries()));
    game.broken = 0;
    bool sound = true;
    for (int round = 0; round < 2; ++round)
        for (uint32_t k = 0; k < 12; ++k) sound = sound && fitting(good + k).size() == 2;
    check("twelve sound ones beside them are read", sound, g_log);
    askAll(bad, 5);
    check("and the others still rest", tries() == 36 && carparts::offerOf(bad).read && carparts::fitting(bad).empty(), std::to_string(tries()));
    g_playing = false, later(1), g_playing = true, later(1);
    check("the next load tries them again", fitting(bad).size() == 2 && fitting(bad + 11).size() == 2, g_log);
}
void testCarparts() {
    using carparts::Group;
    check("220 places of ours, 13 groups", carparts::knownPlaces().size() == 220 && std::string(carparts::textOf(Group::more).key) == "more");
    check("a place by its word", carparts::aboutPlace(joaat("bumper_f")) && std::string(carparts::aboutPlace(joaat("bumper_f"))->title) == "Bumper, front");
    check("what fits every vehicle", carparts::fitsAll(joaat("wheels")) && !carparts::fitsAll(joaat("livery")) && !carparts::fitsAll(5) && carparts::groupOf(5) == Group::more);
    check("of rims and tyres only what the vehicle's own list has", !carparts::fitsAll(joaat("rims")) && !carparts::fitsAll(joaat("tyres")) && !carparts::fitsAll(joaat("plate_front_rear")) &&
          carparts::fitsAll(joaat("tyre_presets")) && carparts::fitsAll(joaat("plate_text")));
    tiles();
    goods::startAnew(), carparts::startAnew();
    check("nothing is there before it is read", !carparts::find(1) && carparts::fitting(1).empty() && carparts::presetsOf(1).empty() && carparts::places().empty());

    {
        Game game;
        anew(game);
        check("read", run(400) > 0 && game.strays.empty(), g_log);
        const uint32_t hood = joaat("sample_hood_01"), hood2 = joaat("sample_hood_02"), rims = joaat("sample_rims");
        const carparts::Part* const p = carparts::find(hood);
        check("a part, its place and group", p && p->place == joaat("bonnet") && p->group == Group::body && carparts::all().size() == 7);
        check("a part that is not in use", !carparts::find(joaat("sample_gone")));
        check("the record right now", p && carparts::record(hood) == game.records + p->offset && carparts::record(1) == 0);
        check("what a place takes", carparts::inPlace(joaat("bonnet")).size() == 2 && carparts::inPlace(joaat("bonnet"))[0].id == hood && carparts::inPlace(1).empty());
        const auto places = carparts::places();
        check("places: ours first, unknown ones last", places.size() == 6 && places.front() == joaat("wheels") && places.back() == 0x12345678, std::to_string(places.size()));
        std::vector<uint32_t> want = {hood, hood2, rims};
        std::sort(want.begin(), want.end());
        check("the vehicle's own list", fitting(sample::kCar) == want, g_log);
        const int copies = game.copies;
        check("it is asked for once", carparts::fitting(sample::kCar) == want && game.copies == copies);
        check("no such vehicle", carparts::fitting(12).empty());
        const carparts::Offer offer = carparts::offerOf(sample::kCar);
        check("the list in numbers", offer.known && offer.whole && offer.parts == 3 && offer.own == 1 && offer.shared == 3 && offer.places == 2,
              std::to_string(offer.parts) + " " + std::to_string(offer.own) + " " + std::to_string(offer.shared) + " " + std::to_string(offer.places));
        const auto times = [](const std::string& words) {
            int n = 0;
            for (std::size_t at = 0; (at = g_log.find(words, at)) != std::string::npos; ++at) ++n;
            return n;
        };
        check("a number that is no vehicle's says so", times("vehicle 0x0000000C: the game's list of vehicle goods (1) does not have this number; it is nothing we know") == 1, g_log);
        for (int n = 0; n < 3; ++n) (void)carparts::fitting(12), (void)carparts::fitting(13), (void)carparts::fitting(hood), (void)carparts::fitting(joaat("sample_banshee")), later(3);
        check("each such number once", times("does not have this number") == 4 && !carparts::offerOf(12).known, g_log);
        check("and what it is instead", times(goods::hashText(hood) + ": the game's list of vehicle goods (1) does not have this number; it is a part for the place " + goods::hashText(joaat("bonnet"))) == 1 &&
              times("it is the model of the vehicle goods " + goods::hashText(sample::kCar)) == 1, g_log);
        check("0 is no number and says nothing", carparts::fitting(0).empty() && times("does not have this number") == 4);
        const auto versions = carparts::presetsOf(sample::kCarModel);
        check("versions of a model", versions.size() == 2 && carparts::presets().size() == 3 && carparts::presetsOf(5).empty());
        const carparts::Preset* const named = carparts::preset(joaat("sample_version"));
        check("one version and its parts", named && named->model == sample::kCarModel && named->parts == std::vector<uint32_t>{hood2, rims} && !carparts::preset(1));
        check("the good that stands for it", goods::standsFor(joaat("sample_version")) && goods::name(goods::standsFor(joaat("sample_version"))->hash) == "Harbour edition");
        check("a name from the goods", carparts::name(hood) == "Vented hood");
        check("without a name: its place and number", carparts::name(hood2) == "Hood 2" && carparts::name(joaat("sample_odd")) == "0x12345678 1" && carparts::name(5) == "0x00000005", carparts::name(hood2));
        carparts::useNames({{hood2, "Hood from the list"}, {hood, "Never seen"}, {5, ""}});
        check("names handed in fill the gaps only", carparts::name(hood2) == "Hood from the list" && carparts::name(hood) == "Vented hood");
        game.words[hood2] = "Haube 2";
        check("the game's words go first", carparts::name(hood2) == "Haube 2");
        check("the 330 numbers of the stance come from words", carparts::find(0x541D7C35) && carparts::find(0x541D7C35)->group == Group::stance);
    }
    {   // on 2026-12-24 the 532 rims of a car stood under a number in Extras, and the list "Rims" held what the game calls wheels
        Game game;
        const uint32_t rims = joaat("rims"), wheels = joaat("wheels");
        game.parts.push_back({joaat("sample_rim_a"), rims}), game.parts.push_back({joaat("sample_rim_b"), rims}), game.parts.push_back({joaat("sample_wheel_b"), wheels});
        anew(game);
        check("rims: read", run(400) > 0 && carparts::inPlace(rims).size() == 2 && carparts::inPlace(wheels).size() == 2, g_log);
        const auto places = carparts::places();
        check("rims: their list comes first and is called so", places.size() == 7 && places[0] == rims && places[1] == wheels && carparts::placeName(rims) == "Rims" && carparts::placeName(wheels) == "Complete wheels",
              carparts::placeName(rims) + ", " + carparts::placeName(wheels));
        const auto called = [](uint32_t place, std::size_t n) { return carparts::name(carparts::inPlace(place)[n].id); };
        check("rims: a part without words never takes the name of one in the other list", called(rims, 0) == "Rim 1" && called(rims, 1) == "Rim 2" && carparts::name(joaat("sample_wheel_b")).rfind("Rims ", 0) == 0,
              called(rims, 0) + ", " + called(rims, 1) + ", " + carparts::name(joaat("sample_wheel_b")));
    }
    {
        Game game;
        anew(game);
        game.set(Game::kImage + 0xAB83EB8, uint64_t{0});
        run(200);
        std::string text;
        check("not loaded yet", carparts::state(nullptr, &text) == State::waiting && goods::state() == State::ready && !text.empty());
        game.use();
        check("and then", run(400) > 0);
    }
    {
        Game game;
        for (int n = 0; n < 300; ++n) game.parts.push_back({static_cast<uint32_t>(5000 + n), 7});
        anew(game);
        std::vector<uint8_t>& heap = game.block(game.records);
        int spoilt = 0;
        for (std::size_t at = 0x100; at + 0x70 <= heap.size() && spoilt < 102; at += 0x70, ++spoilt) std::memset(heap.data() + at + 0x10, 0x11, 8);
        run(400);
        std::string text;
        check("records that lead nowhere: off with a reason", carparts::state(nullptr, &text) == State::off && !text.empty() && g_log.find("records cannot be read") != std::string::npos, text + g_log);
        check("the goods do not mind", goods::state() == State::ready);
    }
    {
        Game game;
        game.parts.push_back(game.parts[0]);
        anew(game);
        check("a part that is there twice counts once", run(400) > 0 && carparts::all().size() == 7 && carparts::inPlace(joaat("bonnet")).size() == 2);
    }
}

}  // namespace

int main() {
    VincoHook table = vtest::makeHook();
    vinco::hook = &table;
    testRules();
    testOrderOfNames();
    testSlowSort();
    testGoods();
    testWeapons();
    testSharedSlot();
    testOldNames();
    testNames();
    testWordsThatComeLate();
    testWordsThatNeverCome();
    testOneFault();
    testBrokenEntry();
    testLastingFault();
    testBadMemory();
    testChance();
    testLife();
    testCarparts();
    testOwnList();
    testManyBrokenVehicles();
    testTime();
    return vtest::finish("goodstest");
}
