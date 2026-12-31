// The list of real doors (menu/doors_core.h) in made-up memory: positions, locks, doors that are not there, another build.
#include "../menu/doors_core.h"

#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <string>

#include "support/check.h"

namespace {

using namespace vhdoors;

struct Memory {  // pages of 4,096 bytes that exist as soon as something is written into them, as in the game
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
constexpr uint64_t kImage = 0x140000000, kGroups = 0x200000000, kRecords = 0x210000000, kPool = 0x220000000, kItems = 0x230000000, kWords = 0x240000000, kPlaces = 0x250000000;
constexpr uint32_t kInUse = 0x80000000u, kLife = 0x40000;  // of a handle: how often its place was used before

uint64_t slotOf(int n) { return kGroups + static_cast<uint64_t>(n / 16) * 0x110 + 16 + static_cast<uint64_t>(n % 16) * 16; }
void entry(Memory& m, int n, uint64_t id, uint64_t record) {
    m.put<uint8_t>(kGroups + static_cast<uint64_t>(n / 16) * 0x110 + static_cast<uint64_t>(n % 16), 0x11);
    m.put(slotOf(n), id), m.put(slotOf(n) + 8, record);
}
void door(Memory& m, int n, uint64_t id, float x, float y, float z, uint32_t flags, uint16_t open, bool there = true) {
    const uint64_t record = kRecords + static_cast<uint64_t>(n) * 0x200, place = kPlaces + static_cast<uint64_t>(n) * 0x100;
    entry(m, n, id, record);
    m.put(record + 0x10, id), m.put<uint32_t>(record + 0x2C, there ? static_cast<uint32_t>(n) | kLife : kNotThere), m.put(record + 0x34, flags), m.put(record + 0xEA, open);
    m.put<uint32_t>(kWords + static_cast<uint64_t>(n) * 4, kLife | kInUse), m.put<uint64_t>(kItems + static_cast<uint64_t>(n) * 0x100 + 0x38, place);
    m.put(place + 0x90, x), m.put(place + 0x94, y), m.put(place + 0x98, z);
}
Memory world(uint32_t groups = 2) {
    Memory m;
    m.put<uint32_t>(kImage + kTable, groups), m.put<uint64_t>(kImage + kTable + 8, kGroups);
    for (uint32_t g = 0; g < groups; ++g)
        for (uint32_t s = 0; s < 16; ++s) m.put<uint8_t>(kGroups + g * 0x110ull + s, 0x80);
    m.put<uint64_t>(kImage + kObjects, kPool), m.put<uint64_t>(kPool, kItems), m.put<uint32_t>(kPool + 8, 0x100), m.put<uint32_t>(kPool + 12, 64);
    m.put<uint64_t>(kPool + 40, kWords), m.put<uint32_t>(kPool + 48, kInUse);
    door(m, 0, 0xAAA1, 10.f, 0.f, 2.f, 0x01000005, 0);
    door(m, 3, 0xAAA2, 4.f, 0.f, 2.f, 0x01000004, 0x3C00);
    door(m, 17, 0xAAA3, 6.f, 0.f, 2.f, 0x01000001, 0);
    door(m, 18, 0xAAA4, 5.f, 0.f, 2.f, 0x01000005, 0, false);
    door(m, 20, 0xAAA5, 90.f, 0.f, 2.f, 0x01000005, 0);
    return m;
}
std::vector<Door> found(const Memory& m, bool* is = nullptr, float r = 45.f) {
    std::vector<Door> d;
    const bool yes = around(kImage, Read{&m}, 0.f, 0.f, 2.f, r, &d);
    if (is) *is = yes;
    return d;
}
bool isTable(const Memory& m) { bool is = false; const auto d = found(m, &is); return is || !d.empty(); }  // a no that adds doors is wrong, too

void doors() {
    Memory m = world();
    bool is = false;
    auto d = found(m, &is);
    if (!check("the loaded doors in reach", is && d.size() == 3, std::to_string(d.size()))) return;
    check("the nearest first", d[0].id == 0xAAA2 && d[1].id == 0xAAA3 && d[2].id == 0xAAA1 && d[0].away == 4.f && d[2].away == 10.f && d[2].x == 10.f && d[2].z == 2.f);
    check("open and locked", !d[0].locked() && d[0].open == 1.f && d[2].locked() && d[2].lockable() && d[2].open == 0.f);
    check("one that never opens is no lock to open", !d[1].lockable() && d[1].fixed() && !d[0].fixed() && !d[2].fixed());
    check("a smaller circle", found(m, nullptr, 5.f).size() == 1);
    check("the edge belongs to it", found(m, nullptr, 4.f).size() == 1);
    {
        std::vector<Door> more(1);
        more[0].away = 99.f, more[0].id = 7;
        check("added behind what is there", around(kImage, Read{&m}, 0.f, 0.f, 2.f, 45.f, &more) && more.size() == 4 && more[0].id == 7 && more[1].id == 0xAAA2);
    }
    int asked = 0;
    std::vector<Door> again;
    around(kImage, Read{&m, &asked}, 0.f, 0.f, 2.f, 45.f, &again);
    check("few questions: head, pool, 2 groups, 5 records, 3 for each object", asked == 3 + 2 + 5 + 4 * 3, std::to_string(asked));

    m.put<uint32_t>(kWords, 0x60000 | kInUse);
    check("an object that is somebody else's now is left out", found(m, &is).size() == 2 && is);
    m = world(), m.put<uint32_t>(kWords + 3 * 4, kLife);
    check("an object that is not in use is left out", found(m, &is).size() == 2 && is);
    m = world(), m.put(kPlaces + 0x90, std::numeric_limits<float>::quiet_NaN()), m.put(kPlaces + 3 * 0x100 + 0x98, std::numeric_limits<float>::infinity());
    check("a place that is no number is left out", found(m, &is).size() == 1 && is);
    m = world(), m.put<uint64_t>(kItems + 0x38, 0x999000000000);
    check("an object without a body is left out", found(m, &is).size() == 2 && is);
    m = world(), m.put<uint32_t>(kPool + 12, 3);
    check("a handle behind the end of the pool is left out", found(m, &is).size() == 1 && is);
    for (const uint32_t size : {0x3Fu, 0x2001u}) m = world(), m.put(kPool + 8, size), check("a pool that cannot be one: no doors", found(m, &is).empty() && is);
    m = world(), m.put<uint32_t>(kPool + 12, 131073);
    check("a pool that is too large: no doors", found(m, &is).empty() && is);
}
void otherBuilds() {
    for (const uint32_t groups : {0u, 3u, 8192u, 0xFFFFFFFFu}) {
        Memory m = world();
        m.put(kImage + kTable, groups);
        check("not the table: " + std::to_string(groups) + " groups", !isTable(m));
    }
    Memory m = world();
    for (int n = 0; n < 32; ++n) entry(m, n, static_cast<uint64_t>(n), 0x1000);
    check("not the table: records that are none", !isTable(m));
    m = world();
    m.put<uint64_t>(kImage + kTable + 8, 0x999000000000);
    check("not the table: no groups where they should be", !isTable(m));
    Memory empty = world();
    for (uint64_t n : {0, 3, 17, 18, 20}) empty.put<uint8_t>(kGroups + n / 16 * 0x110 + n % 16, 0x80);
    check("not the table: nothing in it to prove it", !isTable(empty));
    // five right ones: eight wrong are forgiven, nine are too many
    for (const int wrong : {8, 9}) {
        m = world();
        for (int n = 21; n < 21 + wrong; ++n) entry(m, n, static_cast<uint64_t>(n), kRecords);
        check(std::to_string(wrong) + " wrong records beside 5 right ones", isTable(m) == (wrong == 8));
    }
    // more right than wrong: still the table
    m = world();
    for (int n = 4; n < 16; ++n) door(m, n, 0xBBB0ull + static_cast<uint64_t>(n), 1.f, 1.f, 1.f, 0, 0);
    for (int n = 21; n < 32; ++n) entry(m, n, static_cast<uint64_t>(n), kRecords);
    check("11 wrong records beside 17 right ones", isTable(m));
    int asked = 0;
    m = world(4096);
    for (int n = 0; n < 4096 * 16; ++n) entry(m, n, 5, 0x1000);
    std::vector<Door> d;
    check("a large table of nothing ends early", !around(kImage, Read{&m, &asked}, 0.f, 0.f, 0.f, 45.f, &d) && asked < 200, std::to_string(asked));
    check("nothing readable", !isTable(Memory{}));
}
void halves() {
    check("half: 1/2, 0, -1, 1, 65504", half(0x3800) == .5f && half(0) == 0.f && half(0xBC00) == -1.f && half(0x3C00) == 1.f && half(0x7BFF) == 65504.f);
    check("half: the smallest one", half(1) == std::ldexp(1.f, -24) && half(0x03FF) == std::ldexp(1023.f, -24) && half(0x0400) == std::ldexp(1.f, -14));
    check("half: infinity and no number are 0", half(0x7C00) == 0.f && half(0xFC00) == 0.f && half(0x7E00) == 0.f && half(0xFFFF) == 0.f);
}

}  // namespace

int main() {
    doors();
    otherBuilds();
    halves();
    return vtest::finish("doorstest");
}
