// Hair, beards, make-up and tattoos: every rule that needs no game. In the game's goods they are a class of their own ("cosmetic"), and on a
// body they are parts like clothes, each in a place with a name. dresser.rules.h calls all of these places "the person" and never touches
// them; here are the ones a hairdresser or a tattooist would change. Everything else of the person (head, skin, teeth, eyes, body hair)
// is still left alone. salon.cpp asks the game and carries out what is decided here; tests/salontest.cpp tries it.
//
// The types were read out of a list of the game's goods (1,316 of this class), the words of the places are ours: they give the numbers that
// the game has. What a type looks like on you and which place it takes has not been seen in the game yet: the word "hair" of the release
// test measures it (release_hair.inc).
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>
#include "../game/goods_groups.h"
#include "dresser.rules.h"

namespace vinco::salon {
using dresser::Piece;

enum class Page : uint8_t { hair, tattoos };

// ---- Goods: the lists of the two pages --------------------------------------------------------------------------------
struct List {
    uint32_t type;
    const char* title;
    Page page;
};
inline constexpr List kLists[] = {
    {0xA8D87F11, "Hairstyles", Page::hair},      {0xA666BB3D, "Hair colours", Page::hair}, {0x7C51462A, "Beards", Page::hair}, {0x46495AE7, "More colours", Page::hair},
    {0x33F2E126, "Brows & lashes", Page::hair},  {0x4BDD4939, "Make-up", Page::hair},      {0x2610E645, "Nails", Page::hair},  {0x81DA4472, "Tattoos", Page::tattoos},
};
inline constexpr int kListCount = static_cast<int>(std::size(kLists));
constexpr int listOf(uint32_t type) {  // -1: not offered (piercings, grills and chest hair are of this class as well)
    for (int i = 0; i < kListCount; ++i)
        if (kLists[i].type == type) return i;
    return -1;
}
// Whom a good is for: without a tag of a person it is for both.
constexpr bool isFor(bool taggedJason, bool taggedLucia, bool woman) { return taggedJason == taggedLucia || (woman ? taggedLucia : taggedJason); }

// ---- Places on the body -----------------------------------------------------------------------------------------------
struct Place {
    const char* word;
    const char* title;
    Page page;
};
inline constexpr Place kPlaces[] = {
    {"hair", "Hair", Page::hair},
    {"haircolor", "Hair colour", Page::hair},
    {"beard", "Beard", Page::hair},
    {"beardcolor", "Beard colour", Page::hair},
    {"mustachecolor", "Moustache colour", Page::hair},
    {"brows", "Brows", Page::hair},
    {"browscolor", "Brow colour", Page::hair},
    {"lashes", "Lashes", Page::hair},
    {"lashescolor", "Lash colour", Page::hair},
    {"fingernails", "Finger nails", Page::hair},
    {"toenails", "Toe nails", Page::hair},
    {"makeupblush", "Blush", Page::hair},
    {"makeupbrows", "Brow make-up", Page::hair},
    {"makeupeyeliner", "Eyeliner", Page::hair},
    {"makeupeyeshadow", "Eye shadow", Page::hair},
    {"makeuplashes", "Lash make-up", Page::hair},
    {"makeuplipstick", "Lipstick", Page::hair},
    {"makeupfacefull", "Face make-up", Page::hair},
    {"tattoobackfull", "Whole back", Page::tattoos},
    {"tattoobacklt", "Back, left", Page::tattoos},
    {"tattoobackrt", "Back, right", Page::tattoos},
    {"tattoobackupr", "Upper back", Page::tattoos},
    {"tattoobodyfull", "Whole body", Page::tattoos},
    {"tattoobodyrt", "Body, right", Page::tattoos},
    {"tattoobodyupr", "Upper body", Page::tattoos},
    {"tattoochestfull", "Whole chest", Page::tattoos},
    {"tattoochestlt", "Chest, left", Page::tattoos},
    {"tattoochestrt", "Chest, right", Page::tattoos},
    {"tattooface", "Face", Page::tattoos},
    {"tattoofacechin", "Chin", Page::tattoos},
    {"tattoofaceforehead", "Forehead", Page::tattoos},
    {"tattoofacefull", "Whole face", Page::tattoos},
    {"tattoofacert", "Face, right", Page::tattoos},
    {"tattoofeetrt", "Right foot", Page::tattoos},
    {"tattoohandlt", "Left hand", Page::tattoos},
    {"tattoohandrt", "Right hand", Page::tattoos},
    {"tattooheadfull", "Whole head", Page::tattoos},
    {"tattoohiplt", "Left hip", Page::tattoos},
    {"tattooneckfull", "Whole neck", Page::tattoos},
    {"tattoonecklt", "Neck, left", Page::tattoos},
    {"tattooneckrt", "Neck, right", Page::tattoos},
    {"tattooribslt", "Ribs, left", Page::tattoos},
    {"tattooribsrt", "Ribs, right", Page::tattoos},
    {"tattoostomach", "Stomach", Page::tattoos},
    {"tattoostomachlt", "Stomach, left", Page::tattoos},
    {"tattoostomachrt", "Stomach, right", Page::tattoos},
    {"tattootorsolt", "Torso, left", Page::tattoos},
    {"tattootorsort", "Torso, right", Page::tattoos},
    {"tattoowristlt", "Left wrist", Page::tattoos},
    {"tattoowristrt", "Right wrist", Page::tattoos},
};
constexpr const Place* placeOf(uint32_t category) {  // null: nothing of ours
    for (const Place& p : kPlaces)
        if (goods::joaat(p.word) == category) return &p;
    return nullptr;
}

// ---- What is on somebody ----------------------------------------------------------------------------------------------
using dresser::isIn;
// Hair, make-up and tattoos of somebody, each once. TOO: goods of these pages whose place has no word of ours yet.
inline std::vector<Piece> partsOf(const std::vector<Piece>& all, const std::vector<uint32_t>& too = {}) {
    std::vector<Piece> out;
    for (const Piece& p : all)
        if (!p.cover && !isIn(out, p.goods) && (placeOf(p.category) || std::find(too.begin(), too.end(), p.goods) != too.end())) out.push_back(p);
    return out;
}
// What is in HAVE and not in WANT: to take off. The other way round: to put on. The same good in another variant counts as another one.
inline std::vector<Piece> without(const std::vector<Piece>& have, const std::vector<Piece>& want) {
    std::vector<Piece> out;
    for (const Piece& p : have)
        if (std::none_of(want.begin(), want.end(), [&p](const Piece& w) { return w.goods == p.goods && w.variant == p.variant; })) out.push_back(p);
    return out;
}
// Hair goes on, and the old hair is still there: that one goes. Two tattoos in one place are the player's own business.
inline std::vector<uint32_t> leftOver(const std::vector<Piece>& now, uint32_t fresh) {
    std::vector<uint32_t> off;
    const auto on = std::find_if(now.begin(), now.end(), [fresh](const Piece& p) { return p.goods == fresh; });
    if (on == now.end()) return off;
    const Place* const place = placeOf(on->category);
    if (!place || place->page != Page::hair) return off;
    for (const Piece& p : now)
        if (p.goods != fresh && p.category == on->category) off.push_back(p.goods);
    return off;
}

}  // namespace vinco::salon
