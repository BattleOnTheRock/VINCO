// The menu's names for the goods of the page "Give items". The goods are the running game's: menu/game/goods.h.
// First of the K3 files inside menu.cpp, so the headers for all of them are opened here: outside of the unnamed namespace.
}  // namespace
#include "../game/carparts.h"
#include "../game/goods.h"
#include "../game/texts.h"
namespace {
// The lists that were compiled in before, in their old shape, made from the live ones each time those have changed. Names are pointers
// into a store that only grows; the rows before the last change stay, so a pointer to one is good until the change after the next.
namespace vhlive {
using vinco::goods::kept;
const char* nameOf(uint32_t hash) { return vinco::goods::keptWords(hash); }  // "" where the game has none
template <class Lists>
Lists& current() {
    static Lists now, before;
    static unsigned made = 0;
    if (const unsigned is = vinco::goods::version() + vinco::carparts::version() * 65536u; is != made) {
        made = is;
        before = std::move(now), now = Lists();
        now.fill();
    }
    return now;
}
template <class Row>
struct Rows {  // looks like an array
    const std::vector<Row>& (*list)();
    const Row* begin() const { return list().data(); }
    const Row* end() const { return list().data() + list().size(); }
    size_t size() const { return list().size(); }
    const Row& operator[](size_t n) const { return list()[n]; }
};
}  // namespace vhlive

// The words about a good are asked for when a row shows them: all of them at once would be too much for one tick.
struct LateWords {
    uint32_t good;
    operator const char*() const { return vhlive::kept(vinco::goods::about(good)); }
};
struct CatItem { uint32_t hash; int cat; const char* name; LateWords desc; };  // cat: goods::Group
struct ItemLists {
    std::vector<CatItem> items;
    void fill() {
        namespace goods = vinco::goods;
        for (const uint32_t hash : goods::inGroup(-1)) items.push_back({hash, static_cast<int>(goods::find(hash)->group), vhlive::nameOf(hash), {hash}});
    }
};
const vhlive::Rows<CatItem> kItems{[]() -> const std::vector<CatItem>& { return vhlive::current<ItemLists>().items; }};
const auto kItemCats = [] {
    std::array<const char*, vinco::goods::kGroupCount> titles{};
    for (size_t n = 0; n < titles.size(); ++n) titles[n] = vinco::goods::kGroups[n].title;
    return titles;
}();
