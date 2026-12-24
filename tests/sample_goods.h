// A made-up game with a small list of goods and of vehicle parts, for programs that need the live lists without the game:
//     vinco::sample::Game game;                        // the memory, filled; change it before the next line if you like
//     game.use();                                      // goods.cpp and carparts.cpp read from it
//     for (uint64_t ms = 0; ms < 9000; ms += 100) vinco::goods::tick(ms), vinco::carparts::tick(ms);
// host::playing() has to say true. Two guns with 6 kinds of places and 20 parts, some goods of each group, two vehicles. All names are
// ours; the numbers are the game's where our rules know them (classes, types, tags, places) and hashes of made-up words elsewhere.
// sample_lists.h adds what the studios need: clothes, a gun with all places, a car with a full workshop.
// Who reads an address that is not there gets nothing, and it is noted in `strays`: the lists must never guess.
#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../menu/game/goods_groups.h"
#include "../menu/game/goods_memory.h"

namespace vinco::sample {
using goods::joaat;

struct Item {
    uint32_t hash = 0, cls = 0, type = 0, bits = 0, linked = 0;
    std::vector<uint32_t> tags, fits, offers, effects;
    std::vector<std::pair<uint32_t, std::string>> labels;  // kind and words
};
struct CarPart {
    uint32_t id = 0, place = 0;
    bool usable = true;
};
struct CarPreset {
    uint32_t id = 0;
    uint64_t model = 0;
    std::vector<uint32_t> parts;
};
struct CarKit {  // the goods of a vehicle
    uint32_t id = 0, model = 0;
    std::vector<uint32_t> presets, own;                              // own: their numbers stand in the info block
    std::vector<std::vector<uint32_t>> groups;                       // parts that several vehicles share
    std::vector<std::vector<std::vector<uint32_t>>> collections;     // groups by way of a collection
};

inline constexpr uint32_t kPistol = joaat("weaponspec_pistol_service_default"), kRifle = joaat("weaponspec_autorifle_assault_default"),
                          kBat = joaat("weaponspec_melee_bat_default"), kPistolSlot = joaat("slotid_weaponkit_pistol_service"),
                          kPistolBase = joaat("weaponkit_pistol_service_001"), kRifleSlot = joaat("slotid_weaponkit_autorifle_assault"),
                          kRifleBase = joaat("weaponkit_autorifle_assault_001"), kApple = joaat("sample_apple"), kCar = joaat("sample_kit_banshee"),
                          kFrameColour = 0xCB1BAF9F;
inline constexpr uint64_t kCarModel = 0x1122334455667788ull;

class Game {
public:
    std::vector<Item> items;
    std::map<uint32_t, std::pair<uint32_t, int>> effects;  // id -> type and value
    std::vector<CarPart> parts;
    std::vector<CarPreset> presets;
    std::vector<CarKit> kits;
    std::unordered_map<uint32_t, std::string> words;  // the game's texts
    bool build = true;                      // a version we know
    uint64_t micros = 1, tickMicros = 0;    // the clock goes on by tickMicros with each look at it; it stands still with 0
    uint64_t (*clock)() = nullptr;          // a real one instead
    std::vector<uint64_t> strays;           // addresses somebody asked for that are not there
    std::set<uint32_t> late;                // texts the game says it will have in a moment
    unsigned language = 0;
    int copies = 0;
    uint64_t image = kImage, heapAt = kHeap;  // where everything lies: for sample_image.h, which has real memory for it
    uint64_t broken = 0;                    // an address inside a block that cannot be read (a fault), 0: none
    int brokenAfter = 0, brokenTimes = -1;  // the first so many times it can be read; so often it cannot, -1: always
    // The game gives only some words in a tick: what is asked for beyond that is noted, "" is the answer, and lookUp() is the next tick.
    bool slow = false;
    int room = 0;
    std::set<uint32_t> known, noted;
    void lookUp(int background, int forPages) {
        for (; background > 0 && !noted.empty(); --background) known.insert(*noted.begin()), noted.erase(noted.begin());
        room = forPages;
    }

    Game() { fill(); }
    ~Game() {
        if (now() == this) now() = nullptr, goods::useMemory(nullptr);
    }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void use() {  // lays everything out in memory. Call it again after a change: the old memory is gone then, as after a load
        now() = this;
        static const goods::Memory mine = {
            [] { return now()->build; },
            [](uint32_t rva) -> uint64_t { return now()->build ? now()->image + rva : 0; },
            [](uint64_t address, void* out, std::size_t bytes) { return now()->copy(address, out, bytes); },
            [] { return now()->clock ? now()->clock() : now()->micros += now()->tickMicros; },
            [](uint32_t text) {
                const auto t = now()->words.find(text);
                return t == now()->words.end() || now()->late.count(text) || !now()->lookedUp(text) ? std::string() : t->second;
            },
            [](uint32_t text) { return now()->late.count(text) || now()->noted.count(text); },
            [](const std::vector<uint32_t>& texts) {
                if (!now()->slow) return;
                for (const uint32_t text : texts)
                    if (text && !now()->known.count(text)) now()->noted.insert(text);
            },
            [] { return now()->language; },
        };
        goods::useMemory(&mine);
        blocks_.clear(), next_ = heapAt;
        layGoods();
        layCars();
    }
    const std::map<uint64_t, std::vector<uint8_t>>& blocks() const { return blocks_; }
    // ---- for tests that spoil something
    std::vector<uint8_t>& block(uint64_t address) { return blocks_.at(address); }
    void write(uint64_t address, const void* bytes, std::size_t count) {
        auto b = blocks_.upper_bound(address);
        --b;
        std::memcpy(b->second.data() + (address - b->first), bytes, count);
    }
    template <class T>
    void set(uint64_t address, T value) { write(address, &value, sizeof value); }
    void drop(uint64_t address) { blocks_.erase(address); }
    uint64_t pointerAt(uint64_t address) {
        const auto b = --blocks_.upper_bound(address);
        return goods::at<uint64_t>(b->second.data(), address - b->first);
    }
    template <class Random>
    void spoil(Random& random) {  // eight bytes somewhere
        auto b = blocks_.begin();
        std::advance(b, static_cast<std::ptrdiff_t>(random() % blocks_.size()));
        const std::size_t size = b->second.size(), at = size > 8 ? random() % (size - 7) : 0;
        for (std::size_t n = 0; n < 8 && at + n < size; ++n) b->second[at + n] = static_cast<uint8_t>(random() % 3 ? random() : 0);
    }
    uint64_t goodsAt = 0, labelsAt = 0, effectsAt = 0, database = 0, partTable = 0, records = 0;
    uint64_t entryOf(uint32_t hash) const {  // the entry of a good
        for (std::size_t i = 0; i < laid_.size(); ++i)
            if (laid_[i] == hash) return goodsAt + i * 0x68;
        return 0;
    }
    uint64_t labelsOf(uint32_t hash) {  // the list of its labels
        for (uint64_t row = labelsAt; row < labelsAt + block(labelsAt).size(); row += 0x30)
            if (goods::at<uint32_t>(block(labelsAt).data(), row - labelsAt) == hash) return pointerAt(row + 0x10);
        return 0;
    }
    static constexpr uint64_t kImage = 0x140000000ull, kHeap = 0x20000000000ull;

private:
    static Game*& now() {
        static Game* g = nullptr;
        return g;
    }
    bool copy(uint64_t address, void* out, std::size_t bytes) {
        ++copies;
        auto b = blocks_.upper_bound(address);
        if (b != blocks_.begin()) {
            --b;
            if (address >= b->first && address + bytes <= b->first + b->second.size()) {
                if (broken >= address && broken < address + bytes && --brokenAfter < 0 && brokenTimes) return --brokenTimes, false;
                std::memcpy(out, b->second.data() + (address - b->first), bytes);
                return true;
            }
        }
        strays.push_back(address);
        return false;
    }
    bool lookedUp(uint32_t text) {
        if (!slow || known.count(text)) return true;
        if (room > 0) return --room, noted.erase(text), known.insert(text), true;
        return noted.insert(text), false;
    }
    uint64_t lay(std::vector<uint8_t> bytes) {  // blocks do not touch each other
        const uint64_t at = next_;
        next_ += (bytes.size() + 0xFFF) & ~uint64_t{0xF};
        blocks_[at] = std::move(bytes);
        return at;
    }
    template <class T>
    static void put(std::vector<uint8_t>& block, std::size_t offset, T value) { std::memcpy(block.data() + offset, &value, sizeof value); }
    uint64_t layList(const std::vector<uint32_t>& list, std::size_t each) {
        if (list.empty()) return 0;
        std::vector<uint8_t> b(list.size() * each);
        for (std::size_t i = 0; i < list.size(); ++i) put(b, i * each, list[i]);
        return lay(std::move(b));
    }
    uint32_t text(const std::string& s) {
        const uint32_t hash = joaat(("text " + s).c_str());
        words[hash] = s;
        return hash;
    }
    void layGoods();
    void layCars();
    void fill();

    std::map<uint64_t, std::vector<uint8_t>> blocks_;
    std::vector<uint32_t> laid_;
    uint64_t next_ = kHeap;
    uint32_t groups_ = 0;
};

inline void Game::layGoods() {
    std::map<uint32_t, const Item*> sorted;
    for (const Item& i : items) sorted[i.hash] = &i;
    std::vector<uint8_t> table(sorted.size() * 0x68), labels(sorted.size() * 0x30);
    laid_.clear();
    std::map<std::pair<std::vector<uint32_t>, std::vector<uint32_t>>, uint64_t> types;  // goods with the same places share a type record
    std::size_t row = 0, labelRows = 0;
    for (const auto& [hash, item] : sorted) {
        const std::size_t info = row * 0x68 + 8;
        uint64_t& record = types[{item->offers, item->fits}];
        if (!record) {
            std::vector<uint8_t> r(0x40);
            put(r, 0x18, layList(item->offers, 12)), put(r, 0x20, static_cast<uint16_t>(item->offers.size()));
            put(r, 0x28, layList(item->fits, 4)), put(r, 0x30, static_cast<uint16_t>(item->fits.size()));
            record = lay(std::move(r));
        }
        put(table, row * 0x68, hash), put(table, info, record), put(table, info + 0x0C, item->type), put(table, info + 0x10, item->cls);
        put(table, info + 0x18, item->bits), put(table, info + 0x28, item->linked);
        put(table, info + 0x30, layList(item->tags, 8)), put(table, info + 0x38, static_cast<uint16_t>(item->tags.size()));
        put(table, info + 0x50, layList(item->effects, 4)), put(table, info + 0x58, static_cast<uint16_t>(item->effects.size()));
        if (!item->labels.empty()) {
            std::vector<uint8_t> kinds(item->labels.size() * 0x18);
            for (std::size_t n = 0; n < item->labels.size(); ++n) {
                put(kinds, n * 0x18, item->labels[n].first);
                put(kinds, n * 0x18 + 8, layList({text(item->labels[n].second)}, 4)), put(kinds, n * 0x18 + 0x10, uint16_t{1});
            }
            const std::size_t at = labelRows++ * 0x30;
            put(labels, at, hash), put(labels, at + 0x18, static_cast<uint16_t>(item->labels.size()));
            put(labels, at + 0x10, lay(std::move(kinds)));
        }
        laid_.push_back(hash), ++row;
    }
    labels.resize(labelRows * 0x30);
    std::vector<uint8_t> values(effects.size() * 28);
    std::size_t n = 0;
    for (const auto& [id, e] : effects) put(values, n, id), put(values, n + 4, e.first), put(values, n + 8, e.second), n += 28;
    std::vector<uint8_t> db(0x200);
    goodsAt = lay(std::move(table)), labelsAt = lay(std::move(labels)), effectsAt = lay(std::move(values));
    put(db, 0x58, goodsAt), put(db, 0x60, static_cast<uint16_t>(row));
    put(db, 0x30, effectsAt), put(db, 0x38, static_cast<uint16_t>(effects.size()));
    put(db, 0x110, labelsAt), put(db, 0x118, static_cast<uint16_t>(labelRows));
    database = lay(std::move(db));
    std::vector<uint8_t> pointer(8);
    put(pointer, 0, database);
    blocks_[image + 0xABB75A0] = std::move(pointer);
}

inline void Game::layCars() {
    // All records lie in one heap; the tables hold their offsets. Offset 0 is an empty place.
    std::vector<uint8_t> heap(0x100);
    const uint64_t base = next_;
    next_ += 0x1000000;
    const auto record = [&](uint32_t id, uint64_t info) {
        const std::size_t at = heap.size();
        heap.resize(at + 0x70);
        put(heap, at + 0x10, info), put(heap, at + 0x19, uint8_t{1}), put(heap, at + 0x20, id);
        return static_cast<uint32_t>(at);
    };
    const auto table = [&](std::vector<uint32_t> offsets, uint32_t rva) {
        offsets.insert(offsets.begin() + static_cast<std::ptrdiff_t>(offsets.size() / 2), 0u);  // an empty one in the middle
        std::vector<uint8_t> object(0x28), pointer(8);
        put(object, 0x14, static_cast<uint32_t>(offsets.size())), put(object, 0x18, layList(offsets, 4)), put(object, 0x20, uint8_t{1});
        const uint64_t at = lay(std::move(object));
        put(pointer, 0, at);
        blocks_[image + rva] = std::move(pointer);
        return at;
    };
    std::vector<uint32_t> offsets;
    std::map<uint32_t, uint64_t> presetAt;
    for (const CarPart& p : parts) {
        std::vector<uint8_t> info(0x60);
        put(info, 0x0C, p.place);
        const uint32_t at = record(p.id, lay(std::move(info)));
        put(heap, at + 0x19, static_cast<uint8_t>(p.usable));
        offsets.push_back(at);
    }
    partTable = table(offsets, 0xAB83EB8);
    offsets.clear();
    for (const CarPreset& p : presets) {
        std::vector<uint8_t> info(0x60);
        put(info, 0x24, static_cast<uint32_t>(p.parts.size())), put(info, 0x28, layList(p.parts, 4));
        const uint32_t at = record(p.id, lay(std::move(info)));
        put(heap, at + 0x28, p.model);
        offsets.push_back(at), presetAt[p.id] = base + at;
    }
    table(offsets, 0xA922F18);
    offsets.clear();
    const auto pointersTo = [&](const std::vector<uint64_t>& things) {
        std::vector<uint8_t> b(things.size() * 8);
        for (std::size_t i = 0; i < things.size(); ++i) put(b, i * 8, things[i]);
        return things.empty() ? uint64_t{0} : lay(std::move(b));
    };
    const auto groupOf = [&](const std::vector<uint32_t>& ids) {  // a record of its own: number and info block, and the parts in that one
        std::vector<uint8_t> inside(0x60), group(0x70);
        put(inside, 0x24, static_cast<uint32_t>(ids.size())), put(inside, 0x28, layList(ids, 4));
        put(group, 0x10, lay(std::move(inside))), put(group, 0x19, uint8_t{1}), put(group, 0x20, 0x6A000000u + ++groups_);
        return lay(std::move(group));
    };
    for (const CarKit& k : kits) {
        std::vector<uint8_t> info(0x60);
        put(info, 0x18, k.model), put(info, 0x2C, static_cast<uint32_t>(k.own.size())), put(info, 0x30, layList(k.own, 4));
        std::vector<uint64_t> versions, groups, sets;
        for (const uint32_t id : k.presets)
            if (const auto at = presetAt.find(id); at != presetAt.end()) versions.push_back(at->second);
        for (const auto& g : k.groups) groups.push_back(groupOf(g));
        for (const auto& set : k.collections) {
            std::vector<uint64_t> its;
            for (const auto& g : set) its.push_back(groupOf(g));
            std::vector<uint8_t> collection(0x70);
            put(collection, 0x2C, static_cast<uint32_t>(its.size())), put(collection, 0x30, pointersTo(its));
            sets.push_back(lay(std::move(collection)));
        }
        const uint32_t at = record(k.id, lay(std::move(info)));
        put(heap, at + 0x2C, static_cast<uint32_t>(versions.size())), put(heap, at + 0x30, pointersTo(versions));
        put(heap, at + 0x4C, static_cast<uint32_t>(sets.size())), put(heap, at + 0x50, pointersTo(sets));
        put(heap, at + 0x5C, static_cast<uint32_t>(groups.size())), put(heap, at + 0x60, pointersTo(groups));
        offsets.push_back(at);
    }
    table(offsets, 0xA922F20);
    blocks_[records = base] = std::move(heap);
    std::vector<uint8_t> pointer(8);
    put(pointer, 0, base);
    blocks_[image + 0xAB83EC0] = std::move(pointer);
}

inline void Game::fill() {
    using namespace goods;
    const auto good = [&](const char* word, uint32_t c, uint32_t t, const char* name) -> Item& {
        Item i;
        i.hash = joaat(word), i.cls = c, i.type = t;
        if (name) i.labels.push_back({label::name, name});
        items.push_back(i);
        return items.back();
    };
    // ---- Things to give, some of each group
    good("sample_apple", cls::consumable, type::food, "Apple").labels.push_back({label::description, "Red and sweet."});
    good("sample_water", cls::consumable, type::food, "Water");
    good("sample_eclair", cls::consumable, type::food, "\xC3\x89" "clair");  // sorts as "eclair"
    good("sample_nameless_drink", cls::consumable, type::food, nullptr);
    good("sample_bandage", cls::consumable, type::health, "Bandage");
    good("sample_lure", cls::tool, 1, "Lure");
    good("sample_card_heron", cls::collectible, type::collectible, "Card 10").tags = {tag::card};
    items.back().labels.push_back({label::group, "Birds"});
    good("sample_card_gull", cls::collectible, type::collectible, "Card 9").tags = {tag::card};
    items.back().labels.push_back({label::group, "Birds"});
    good("sample_card_boat", cls::collectible, type::collectible, "Card 11").tags = {tag::card};
    items.back().labels.push_back({label::group, "Boats"});
    good("sample_doubloon", cls::collectible, type::collectible, "Old coin");
    good("sample_pass", cls::document, type::passA, "Gym pass");
    good("sample_magazine", cls::document, 2, "Fishing monthly");
    good("sample_film", cls::discoverable, type::collectible, "The long day");
    good("sample_plant", cls::discoverable, 3, nullptr);  // a hiding place: nothing to give
    good("sample_watch", cls::valuable, 4, "Watch");
    good("sample_letter", cls::mission, 5, "Letter");
    good("sample_crate", cls::commodity, type::carry, "Crate");
    good("sample_gull", cls::commodity, 6, "Gull, good").labels.push_back({label::group, "Gull"});
    good("sample_radio", cls::commodity, 6, "Car radio");
    good("sample_voucher", cls::voucher, 7, "Free coffee");
    good("sample_figure", cls::collectible, 8, "Figure");
    items.push_back({0x7C407083, cls::commodity, 6, 0, 0, {}, {}, {}, {}, {{label::name, "Money"}}});  // never offered
    // ---- Two guns: their places and parts. An effect's number is made of its type and value
    const auto change = [&](uint32_t t, int value) {
        const uint32_t id = joaat(("sample effect " + std::to_string(t) + " " + std::to_string(value)).c_str());
        effects[id] = {t, value};
        return id;
    };
    const auto place = [](const char* gun, const char* what) { return joaat((std::string("slotid_weaponmod_") + gun + "_" + what).c_str()); };
    const auto part = [&](const char* gun, const char* what, const char* which, uint32_t t, const char* name, std::vector<uint32_t> changes = {}) {
        Item& i = good((std::string("weaponmod_") + gun + "_" + what + "_" + which).c_str(), cls::weaponPart, 100 + t % 97, name);
        if (t) i.tags = {t};
        i.fits = {place(gun, what)}, i.effects = std::move(changes);
    };
    for (const char* gun : {"pistol_service", "autorifle_assault"}) {
        const bool pistol = gun[0] == 'p';
        const uint32_t slot = pistol ? kPistolSlot : kRifleSlot;
        Item& g = good((std::string("weaponspec_") + gun + "_default").c_str(), cls::weapon, 9, pistol ? "Sample pistol" : "Sample rifle");
        g.offers = {joaat("sample ammunition"), slot};
        g.labels.push_back({label::cls, pistol ? "Pistol" : "Assault rifle"});
        g.labels.push_back({label::calibre, pistol ? "9 mm" : "7.62 mm"});
        g.labels.push_back({label::fireMode, pistol ? "Single" : "Automatic"});
        std::vector<uint32_t> offers = {place(gun, "sight"), place(gun, "mag"), place(gun, "muzzle"), kFrameColour};
        if (!pistol) offers.push_back(place(gun, "frame"));
        Item& base = good((std::string("weaponkit_") + gun + "_001").c_str(), cls::weaponPart, 10, nullptr);
        base.fits = {slot}, base.offers = offers;
        Item& own = good((std::string("weaponkit_") + gun + "_shop_sample").c_str(), cls::weaponPart, 10, pistol ? "Harbour pistol" : "Harbour rifle");
        own.fits = {slot}, own.offers = offers;
        part(gun, "mag", "regular_01", 0x79FF1C54, "Standard");
        part(gun, "mag", "long_01", 0x79FF1C54, "Extended", {change(effect::handling, -2)});
        part(gun, "muzzle", "suppressor_01", 0x862FEA23, "Suppressor", {change(effect::range, -1), change(effect::accuracy, 3)});
        part(gun, "sight", "regular_01", 0x526DB5AA, "Standard");
        part(gun, "sight", "dot_01", 0xD8FB41AB, "Red dot", {change(effect::accuracy, 2)});
        part(gun, "sight", "dot_02", 0xD8FB41AB, "Bright dot", {change(effect::accuracy, 1), change(effect::damage, 4)});
    }
    part("autorifle_assault", "frame", "regular_01", 0, "Standard");
    items.back().cls = cls::weaponDecoration;  // as 246 parts of the game: another class, no name
    items.back().labels.clear();
    part("autorifle_assault", "mag", "short_01", 0x79FF1C54, "Short", {change(effect::handling, 1)});
    good("weaponspec_melee_bat_default", cls::weapon, 9, "Sample bat").offers = {joaat("sample bat slot")};
    good("weaponkit_melee_bat_001", cls::weaponPart, 11, nullptr).fits = {joaat("sample bat slot")};
    good("weaponkit_melee_bat_sample", cls::weaponPart, 11, "Painted bat").fits = {joaat("sample bat slot")};
    good("sample_finish_red", cls::weaponDecoration, 0x9C86F6B6, "Red").fits = {kFrameColour};
    good("sample_finish_blue", cls::weaponDecoration, 0x9C86F6B6, "Blue").fits = {kFrameColour};
    good("sample_finish_nameless", cls::weaponDecoration, 0x641BF9A2, nullptr).fits = {kFrameColour};
    // ---- Clothes: many, so that the list is as long as a list of the game has to be
    for (int n = 0; n < 1000; ++n) {
        Item i;
        i.hash = joaat(("sample shirt " + std::to_string(n)).c_str()), i.cls = cls::clothing, i.type = 20 + n % 5, i.tags = {n % 2 ? tag::jason : tag::lucia};
        i.labels.push_back({label::shortName, "Shirt " + std::to_string(n)}), i.labels.push_back({label::variant, "Colour " + std::to_string(n % 9)});
        items.push_back(std::move(i));
    }
    // ---- Vehicles
    const uint32_t hood = joaat("sample_hood_01"), hood2 = joaat("sample_hood_02"), siren = joaat("sample_siren"), rims = joaat("sample_rims"), named = joaat("sample_version");
    parts = {{hood, joaat("bonnet")}, {hood2, joaat("bonnet")}, {rims, joaat("wheels")}, {siren, joaat("sirens_roof")}, {joaat("sample_gone"), joaat("bonnet"), false},
             {joaat("cmn_statmod_suspension_front_raise_01"), joaat("suspension_front")}, {joaat("sample_odd"), 0x12345678}, {joaat("sample_tyre_set"), joaat("tyre_presets")}};
    presets = {{named, kCarModel, {hood2, rims}}, {joaat("sample_patrol"), kCarModel, {siren}}, {joaat("sample_other"), 0x99, {rims}}};
    kits = {{kCar, joaat("sample_banshee"), {named}, {hood}, {{hood, hood2}}, {{{rims}, {hood}}}}};
    good("vehiclemod_sample_hood_01", cls::vehiclePart, 30, "Vented hood").linked = hood;
    good("sample_version_goods", cls::vehiclePart, type::standout, "Harbour edition").linked = named;
    good("sample_tyre_goods", cls::vehiclePart, type::tyres, "Rain tyres").linked = joaat("sample_tyre_set");
    good("sample_kit_banshee", cls::vehicle, 31, "Sample car");
}

}  // namespace vinco::sample
