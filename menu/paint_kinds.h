// Which kinds of paint may leave a new colour unseen. Every car has one kind of paint in the place "paint1_type", and the colour is another part
// ("paint1_colour"). On 2026-12-28 (question 551) red, blue, green and black were put on two saloons that kept the kind they came with, 0x11682522,
// and both stayed silver. But it is not the kind alone: six kinds hid green at one time and let it be seen at another (07:42, 11:07, 12:57), and at
// 07:41 to 07:42 one saloon with the very same parts on it was green in some looks and silver in others. What decides it is not known. So those six
// only MAY hide a colour. The known one, 0x05AAD0D5, showed it in every look of that day, and seven kinds took the colour off the car both times they
// were tried (read from its parts). Every colour that stayed hidden had a second colour under it that was not dark, and the doors looked like a mix of
// both; but at 12:57 0x11682522 showed green over a light one as well. No kind of the six was ever looked at over a dark one. No byte of theirs tells the groups apart. Question 754 looked at all 78, on one saloon in green. "paintorder"
// tries out what brings the colour out. No game in here: tests/paintkindstest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

namespace paintkinds {

constexpr uint32_t kColourPlace = 0xFDB508CB, kKindPlace = 0xC22B0BD3;  // the numbers of "paint1_colour" and "paint1_type"
enum class Colour : uint8_t { unknown, seen, sometimes, falls };  // sometimes: hid it at one time and not at another. falls: the colour comes off the car
struct Kind { uint32_t part; Colour colour; };
constexpr Kind kMeasured[] = {
    {0x05AAD0D5, Colour::seen},   {0x05CD2593, Colour::seen},  // the first one is what we suggest
    {0x00D9668B, Colour::sometimes}, {0x04DAADF9, Colour::sometimes}, {0x0506EE46, Colour::sometimes}, {0x11682522, Colour::sometimes}, {0x15850FEA, Colour::sometimes}, {0x1F6B21EE, Colour::sometimes},
    {0x06A10A40, Colour::falls},  {0x2C9B95F4, Colour::falls},  {0x2DEF39FA, Colour::falls},  {0x2E356CC9, Colour::falls},  {0x7A3F9757, Colour::falls},  {0x9615891C, Colour::falls},
    {0xA5EEEDC1, Colour::falls}};
constexpr uint32_t kClear = kMeasured[0].part;

inline Colour of(uint32_t kind) {
    const auto it = std::find_if(std::begin(kMeasured), std::end(kMeasured), [&](const Kind& k) { return k.part == kind; });
    return it == std::end(kMeasured) ? Colour::unknown : it->colour;
}
// The kind among a car's parts that may hide its colour; 0: none, as far as we know.
template <class Parts>
uint32_t hiderAmong(const Parts& parts) {
    for (const uint32_t part : parts) if (of(part) == Colour::sometimes) return part;
    return 0;
}
// The kind to suggest, of those this car's own list offers; 0: none of them is known to show it.
template <class Offered>
uint32_t toSuggest(Offered&& offered) {
    for (const Kind& k : kMeasured) if (k.colour == Colour::seen && offered(k.part)) return k.part;
    return 0;
}
// A colour bought in this visit is to be seen: whoever changes the kind that may hide it for one that shows it pays nothing more for that.
inline bool free(uint32_t kind, uint32_t before, bool newColour) { return newColour && of(kind) == Colour::seen && of(before) == Colour::sometimes; }

}  // namespace paintkinds
