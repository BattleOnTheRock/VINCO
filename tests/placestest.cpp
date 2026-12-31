// The list of places (menu/places_core.h) in made-up memory: what the story says, places that moved, another build.
#include "../menu/blip_kinds.h"
#include "../menu/places_core.h"

#include <cstring>
#include <map>
#include <memory>
#include <string>

#include "support/check.h"

namespace {
using namespace vhplaces;
struct Memory {
    std::map<uint64_t, std::unique_ptr<uint8_t[]>> pages;
    template <class T>
    void put(uint64_t at, T v) {
        uint8_t b[sizeof(T)];
        std::memcpy(b, &v, sizeof b);
        for (std::size_t i = 0; i < sizeof b; ++i) {
            auto& page = pages[(at + i) / 4096];
            if (!page) page = std::make_unique<uint8_t[]>(4096);
            page[(at + i) % 4096] = b[i];
        }
    }
};
struct Read {
    const Memory* m;
    int* asked = nullptr;
    template <class T>
    bool operator()(uint64_t at, T& out) const {
        if (asked) ++*asked;
        uint8_t b[sizeof(T)];
        for (std::size_t i = 0; i < sizeof b; ++i) {
            const auto page = m->pages.find((at + i) / 4096);
            if (page == m->pages.end()) return false;
            b[i] = page->second[(at + i) % 4096];
        }
        std::memcpy(&out, b, sizeof b);
        return true;
    }
};
constexpr uint64_t kImage = 0x140000000, kGroups = 0x200000000, kAbout = 0x210000000, kPoints = 0x220000000;
uint64_t slotOf(int n) { return kGroups + static_cast<uint64_t>(n / 16) * 0xD10 + 16 + static_cast<uint64_t>(n % 16) * 0xD0; }
void place(Memory& m, int n, uint32_t id, float x, float y, float z, uint32_t flags, uint32_t points = 1) {
    const uint64_t about = kAbout + static_cast<uint64_t>(n) * 0x100, at = kPoints + static_cast<uint64_t>(n) * 0x100;
    m.put<uint8_t>(kGroups + static_cast<uint64_t>(n / 16) * 0xD10 + static_cast<uint64_t>(n % 16), static_cast<uint8_t>(id & 0x7F));
    m.put(slotOf(n), id), m.put(slotOf(n) + 8, about), m.put(slotOf(n) + 0x18, flags), m.put(slotOf(n) + 0x54, points);
    m.put(about, id), m.put(about + 0x30, at);
    const uint64_t last = at + (points ? points - 1 : 0) * 0x20ull;  // the ones before it are empty
    for (uint64_t p = at; p <= last; p += 0x20) m.put(p, 0ull), m.put(p + 8, 0ull);
    m.put(last, x), m.put(last + 4, y), m.put(last + 8, z);
}
Memory world() {
    Memory m;
    m.put<uint32_t>(kImage + kTable, 2), m.put<uint64_t>(kImage + kTable + 8, kGroups);
    for (uint32_t g = 0; g < 2; ++g) {
        for (uint32_t i = 0; i < 0xD10; i += 8) m.put(kGroups + g * 0xD10ull + i, 0ull);
        for (uint32_t s = 0; s < 16; ++s) m.put<uint8_t>(kGroups + g * 0xD10ull + s, 0x80);
    }
    place(m, 0, 0xA1, 10.f, 0.f, 2.f, kShut | kKnown);
    place(m, 5, 0xA2, 4.f, 0.f, 2.f, 0x20);
    place(m, 17, 0xA3, 200.f, 0.f, 2.f, kHidden);
    place(m, 18, 0xA4, 5.f, 0.f, 2.f, kShut, 3);
    place(m, 19, 0xA5, 5.f, 0.f, 2.f, kShut, 0);
    return m;
}
std::vector<Place> near(Book& b, const Memory& m, float r = 60.f) {
    std::vector<Place> p;
    b.around(kImage, Read{&m}, 0.f, 0.f, 2.f, r, &p);
    return p;
}
void places() {
    Memory m = world();
    Book b;
    check("the table is the game's", b.learn(kImage, Read{&m}) && b.ready() && b.size() == 4, std::to_string(b.size()));
    auto p = near(b, m);
    if (!check("the near ones, the nearest first", p.size() == 3 && p[0].id == 0xA2 && p[1].id == 0xA4 && p[2].id == 0xA1, std::to_string(p.size()))) return;
    check("what the story says", !p[0].shut() && !p[0].known() && p[1].shut() && !p[1].known() && p[2].shut() && p[2].known() && !p[2].hidden() && p[2].away == 10.f);
    check("further away", near(b, m, 300.f).size() == 4 && near(b, m, 300.f)[3].hidden());
    m.put<uint32_t>(slotOf(0) + 0x18, kKnown);
    check("opened: the next look sees it", !near(b, m)[2].shut() && !b.stale());
    int asked = 0;
    std::vector<Place> few;
    b.around(kImage, Read{&m, &asked}, 0.f, 0.f, 2.f, 60.f, &few);
    check("a look reads only what is near", asked == 4, std::to_string(asked));
    m.put<uint32_t>(slotOf(5), 0xB7);
    check("another place in this slot: learn again", near(b, m).size() == 2 && b.stale() && near(b, m).empty());
    m = world();
    check("learnt again", b.learn(kImage, Read{&m}) && !b.stale() && near(b, m).size() == 3);
    m.put<uint64_t>(kImage + kTable + 8, kGroups + 0x10000);
    check("the table moved", near(b, m).empty() && b.stale());
}
void otherBuild() {
    Memory m;
    Book b;
    check("nothing there", !b.learn(kImage, Read{&m}) && !b.ready());
    m = world(), m.put<uint32_t>(kImage + kTable, 3);
    check("no power of two", !b.learn(kImage, Read{&m}));
    m = world(), m.put<uint32_t>(kImage + kTable, 0);
    check("empty", !b.learn(kImage, Read{&m}));
    m = world();
    for (int n : {0, 5, 17, 18, 19}) m.put<uint32_t>(kAbout + static_cast<uint64_t>(n) * 0x100, 1);
    check("the numbers do not agree: not the table", !b.learn(kImage, Read{&m}) && b.size() == 0);
}
void mapKinds() {
    using namespace vhblipkinds;
    const uint64_t table = 0x700000, groups = 0x710000, bits = 0x720000;
    Memory m;
    check("no table of kinds", kinds(kImage, Read{&m}).empty());
    m.put<uint64_t>(kImage + kPointer, table);
    for (int i = 0; i < 16; ++i) m.put<uint32_t>(table + 4 * i, 0);
    m.put<uint32_t>(table + 0x10, 1), m.put<uint64_t>(table + 0x18, groups), m.put<uint64_t>(table + 0x20, bits), m.put<uint16_t>(table + 0x28, 2);
    for (int s = 0; s < 16; ++s) m.put<uint8_t>(groups + s, 0x80), m.put<uint64_t>(groups + 16 + 8 * s, 0);
    const auto one = [&](int s, uint32_t name, uint16_t bit) { m.put<uint8_t>(groups + s, name & 0x7F), m.put<uint32_t>(groups + 16 + 8 * s, name), m.put<uint16_t>(groups + 20 + 8 * s, bit); };
    one(2, 0xABCDEF01, 33), one(9, 0x12345678, 4), m.put<uint32_t>(bits, 0), m.put<uint32_t>(bits + 4, 2);
    const auto k = kinds(kImage, Read{&m});
    check("two kinds, by their bits", k.size() == 2 && k[0].name == 0x12345678 && !k[0].set && k[1].bit == 33 && k[1].set);
    m.put<uint8_t>(groups + 2, 5);
    check("a mark that does not fit its name: not the table", kinds(kImage, Read{&m}).empty());
}
}  // namespace
int main() {
    places(), otherBuild(), mapKinds();
    return vtest::finish("placestest");
}
