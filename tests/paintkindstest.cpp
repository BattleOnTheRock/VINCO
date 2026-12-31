// Which kinds of paint may hide a colour, what the workshop suggests then and that it costs nothing (menu/paint_kinds.h). No game.
#include <set>
#include "../menu/paint_kinds.h"
#include "support/check.h"
using namespace paintkinds;
using vtest::check;

int main() {
    std::set<uint32_t> once;
    for (const Kind& k : kMeasured) once.insert(k.part);
    check("each kind stands there once", once.size() == std::size(kMeasured));
    check("the kind of the saloon of question 551 may hide its colour", of(0x11682522) == Colour::sometimes && hiderAmong(std::vector<uint32_t>{0x31CF6D0F, 0x11682522, 0x642A68CA}) == 0x11682522);
    check("a kind nobody looked at says nothing", of(0xFB76CEB1) == Colour::unknown && !hiderAmong(std::vector<uint32_t>{0x31CF6D0F, 0xFB76CEB1}));
    check("nor one that shows it, nor no part at all", !hiderAmong(std::vector<uint32_t>{kClear}) && !hiderAmong(std::vector<uint32_t>{}));
    check("seven kinds take the colour off, and none of them is suggested or counts as hiding", std::count_if(std::begin(kMeasured), std::end(kMeasured), [](const Kind& k) {
              return k.colour == Colour::falls && !hiderAmong(std::vector<uint32_t>{k.part}) && !toSuggest([&](uint32_t p) { return p == k.part; });
          }) == 7);
    check("suggested: the first one the car offers", toSuggest([](uint32_t) { return true; }) == kClear && toSuggest([](uint32_t k) { return k == 0x05CD2593; }) == 0x05CD2593);
    check("suggested: never one that hides it", !toSuggest([](uint32_t k) { return of(k) != Colour::seen; }));
    check("free: a new colour, and its hider goes", free(kClear, 0x11682522, true));
    check("not free: no new colour, or nothing was hidden, or it hides as well", !free(kClear, 0x11682522, false) && !free(kClear, 0xFB76CEB1, true) && !free(0x15850FEA, 0x11682522, true) && !free(kClear, 0, true));
    return vtest::finish("paintkindstest");
}
