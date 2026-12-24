// You and your things in the made-up game (sample_goods.h in the memory of sample_image.h): a body that wears clothes, the models of the
// uniforms with their looks, and an inventory. For a whole menu that reads them the way it reads the real ones:
//     vinco::sample::People people;  people.put(image, lists);                    // after image.put(game)
//     people.setThings({...});                                                    // the inventory
//     people.answer(native, args, cells);                                         // from the stand-in of the natives
// Where the game's own functions lie the first bytes of the menu's table lie as well, and a call ends in a function in here with everything
// as the caller gave it (support/stand_in.h). Nothing in here says how the game behaves.
#pragma once
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "sample_image.h"
#include "sample_lists.h"

namespace vinco::sample {

class People {
public:
    struct Worn {
        uint32_t goods = 0, variant = 0;
    };
    struct Thing {
        uint32_t goods = 0, slot = 0;
        int in = -1;  // the number of the thing it is in, -1: none
    };
    static constexpr uint64_t kYou = 2, kHidden = 0x60;  // the first cell of the two there can be: you, and a person the menu makes
    static constexpr uint64_t kNames = 0x5EED;           // the second number of the name of each thing; the first is its place in the list and one
    std::vector<Worn> you, hidden;
    bool hiddenThere = false;
    bool woman = false;  // your body

    bool put(Image& image, const lists::Lists& lists) {  // once; false: no memory
        now() = this;
        for (const lists::Cloth& c : lists.clothes) category_[c.goods] = categoryOfType(c.type);
        category_[kFace] = joaat("heads"), category_[kHair] = joaat("hair");
        models_.clear();
        models_.push_back(std::make_unique<Model>());
        models_[0]->key = kYourModel;
        for (const lists::Uniform& u : lists.uniforms) {
            auto m = std::make_unique<Model>();
            m->key = u.model, m->woman = u.woman, m->looks.resize(static_cast<std::size_t>(std::max(u.looks, 1)));
            for (const lists::UniformPiece& p : lists.uniformPieces) {
                if (p.model != u.model || static_cast<std::size_t>(p.look) >= m->looks.size()) continue;
                m->looks[static_cast<std::size_t>(p.look)].push_back({p.goods, p.variant});
                category_[p.goods] = p.category;
            }
            models_.push_back(std::move(m));
        }
        for (std::size_t n = 0; n < models_.size(); ++n) set(models_[n]->record.data(), 0x21C, kFiled + static_cast<uint32_t>(n)), set(models_[n]->record.data(), 0x264, models_[n]->woman ? 1u : 0u);
        wearFirst(lists);
        // The list of bodies: you and the hidden person.
        for (int i = 0; i < 2; ++i) set(bodies_.data() + i * kBodyBytes, 0x9C, kBodyId + static_cast<uint32_t>(i));
        set(bodies_.data(), 0x20, address(models_[0]->record.data()));
        set(list_.data(), 0, address(bodies_.data())), set(list_.data(), 8, static_cast<uint32_t>(kBodyBytes)), set(list_.data(), 0xC, 2u);
        set(list_.data(), 0x28, address(flags_)), set(list_.data(), 0x30, 0x100u);
        flags_[0] = flags_[1] = 0x100;
        const uint64_t body = address(bodies_.data()), list = address(list_.data());
        set(lookRecord_.data(), 0x3D8, kStamp);
        return image.data(0xAB56E38, &body, 8) && image.data(0xABB6918, &list, 8) && standIn(image);
    }
    void setThings(const std::vector<Thing>& things) {
        static constexpr std::size_t kThing = 0x90;
        inventory_ = {};
        inventory_.things.resize(things.size() * kThing), inventory_.definitions.resize(things.size() * 16);
        inventory_.groups.assign((things.size() + 15) / 16 * 400, 0xFF);
        inventory_.map.resize(0x80), inventory_.head.resize(0x200), inventory_.query.resize(0x40);
        for (std::size_t i = 0; i < things.size(); ++i) {
            uint8_t *const t = inventory_.things.data() + i * kThing, *const definition = inventory_.definitions.data() + i * 16, *const group = inventory_.groups.data() + i / 16 * 400;
            set(definition, 8, things[i].goods);
            set(t, 0x18, int64_t{1}), set(t, 0x20, static_cast<uint64_t>(i) + 1), set(t, 0x28, kNames);
            set(t, 0x30, things[i].in < 0 ? uint64_t{0} : address(inventory_.things.data() + static_cast<std::size_t>(things[i].in) * kThing));
            set(t, 0x38, address(definition)), set(t, 0x40, things[i].slot);
            group[i % 16] = static_cast<uint8_t>(i % 16), set(group, 16 + i % 16 * 24 + 16, address(t));
        }
        set(inventory_.map.data(), 0x60, static_cast<uint32_t>(inventory_.groups.size() / 400)), set(inventory_.map.data(), 0x68, address(inventory_.groups.data()));
        set(inventory_.head.data(), 0x10, address(inventory_.map.data())), set(inventory_.head.data(), 0x198, address(inventory_.query.data()));
    }
    // The natives about these two. True: answered.
    bool answer(uint64_t native, const std::vector<uint64_t>& args, uint64_t* cells) {
        const uint64_t who = args.empty() ? 0 : args[0];
        std::vector<Worn>* const worn = who == kYou ? &you : who == kHidden && hiddenThere ? &hidden : nullptr;
        switch (native) {
        case 0x33E80177B03DA5B6ull:  // put a piece on: goods and variant, then the rest of its key
            if (!worn || args.size() < 3) return false;
            eraseIf(*worn, [&](const Worn& w) { return category_[w.goods] == category_[static_cast<uint32_t>(args[2])]; });  // one piece in each place
            worn->push_back({static_cast<uint32_t>(args[2]), static_cast<uint32_t>(args[2] >> 32)});
            return cells[0] = 1, true;
        case 0xD91AA37E72B91618ull:  // take it off
            if (!worn || args.size() < 3) return false;
            return eraseIf(*worn, [&](const Worn& w) { return w.goods == static_cast<uint32_t>(args[2]); }), true;
        case 0x8B7745B99260A055ull:  // IS_PED_MALE
            if (!worn) return false;
            return cells[0] = who == kYou ? !woman : !hiddenWoman_, true;
        case 0xD1F0E9882BD42914ull:  // DOES_ENTITY_EXIST
            if (who != kYou && who != kHidden) return false;
            return cells[0] = worn != nullptr, true;
        case 0xD225B15A307E896Eull:  // IS_ENTITY_A_PED
            if (!worn) return false;
            return cells[0] = 1, true;
        case 0x158C3F087DC97878ull:  // GET_ENTITY_HEALTH, GET_ENTITY_MAX_HEALTH: well
        case 0x92E8F3C3EA28A89Full:
            if (!worn) return false;
            return cells[0] = 200, true;
        case 0x42E65B68B32C7387ull:  // DELETE_ENTITY and DELETE_PED: the address of a reference
        case 0x066C9A3A33F10EBFull:
            if (!who || *reinterpret_cast<const uint64_t*>(who) != kHidden) return false;
            return hiddenThere = false, true;
        case 0x6DEF2C9A2589560Cull:  // its model
            if (!worn) return false;
            return cells[0] = who == kYou ? kYourModel : hiddenModel_, true;
        default: return false;
        }
    }
    bool knows(uint64_t model) const { return modelOf(model) != nullptr; }
    void makeHidden(uint64_t model) {  // a person of this model comes into the world, in its first look
        const Model* const m = modelOf(model);
        hiddenThere = m != nullptr;
        if (!m) return;
        hiddenModel_ = model, hiddenWoman_ = m->woman, hidden = m->looks.empty() ? std::vector<Worn>() : m->looks[0];
        hidden.insert(hidden.begin(), {kFace, 0});
        set(bodies_.data() + kBodyBytes, 0x20, address(m->record.data()));
    }

private:
    using Bytes = std::vector<uint8_t>;
    static constexpr std::size_t kBodyBytes = 0x2000;
    static constexpr uint32_t kBodyId = 0x40000, kFiled = 0xF11E0000u, kLook = 0x77000000u;
    static constexpr uint64_t kStamp = 0xABCDEF0123456789ull;
    struct Model {
        uint64_t key = 0;
        bool woman = false;
        std::vector<std::vector<Worn>> looks;
        Bytes record = Bytes(0x300);
    };
    struct Key {
        uint32_t id, second, third, free;
    };
    struct Inventory {
        Bytes things, definitions, groups, map, head, query;
    } inventory_;
    std::vector<std::unique_ptr<Model>> models_;  // the first one is yours
    std::map<uint32_t, uint32_t> category_;       // goods -> the game's word for its place, as a hash
    Bytes bodies_ = Bytes(2 * kBodyBytes), list_ = Bytes(0x40), lookRecord_ = Bytes(0x400);  // never made longer: the menu knows where they are
    uint32_t flags_[2] = {};
    uint64_t hiddenModel_ = 0;
    bool hiddenWoman_ = false;
    // The list of what somebody wears, made anew for each question
    Bytes shown_;

    static People*& now() {
        static People* p = nullptr;
        return p;
    }
    static uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }
    template <class T>
    static void set(uint8_t* at, std::size_t offset, const T& value) { std::memcpy(at + offset, &value, sizeof value); }
    template <class F>
    static void eraseIf(std::vector<Worn>& worn, F&& gone) { worn.erase(std::remove_if(worn.begin(), worn.end(), gone), worn.end()); }
    const Model* modelOf(uint64_t key) const {
        for (const auto& m : models_)
            if (m->key == key) return m.get();
        return nullptr;
    }
    void wearFirst(const lists::Lists& lists) {  // the first piece of yours for each of these places, one that has a name
        you = {{kFace, 0}, {kHair, 0}};
        for (const char* const place : {"tshirts", "pants", "shoes", "watches"})
            for (const lists::Cloth& c : lists.clothes)
                if (category_[c.goods] == joaat(place) && c.who != (woman ? "Jason" : "Lucia") && !c.name.empty() && c.name.rfind("0x", 0) != 0) {
                    you.push_back({c.goods, 0});
                    break;
                }
    }

    // ---- The game's functions, as the menu calls them ------------------------------------------------------------------
    static uint64_t bodyOf(const uint64_t* entity) {
        return entity[0] == kYou ? address(now()->bodies_.data()) : entity[0] == kHidden && now()->hiddenThere ? address(now()->bodies_.data() + kBodyBytes) : 0;
    }
    static void pieceKey(Key* key, uint32_t goods, uint32_t, uint32_t variant) { *key = {goods, variant, 0x00030000u, 0}; }
    static uint8_t pieceHere(uint64_t, const Key*) { return 1; }  // all files are in memory
    static void fetchPiece(Key* taken, const Key* key, uint32_t, const void*, const void*, const void*) { *taken = *key; }
    static uint64_t modelByKey(uint64_t key, uint32_t* number, uint8_t) {
        for (std::size_t n = 0; n < now()->models_.size(); ++n)
            if (now()->models_[n]->key == key) return *number = static_cast<uint32_t>(n) + 1, address(now()->models_[n]->record.data());
        return *number = 0xFFFFFFFFu, 0;
    }
    static void lookKey(Key* key, uint32_t number, uint32_t look) {
        *key = {};
        if (!number || number > now()->models_.size()) return;
        const std::size_t looks = std::max<std::size_t>(now()->models_[number - 1]->looks.size(), 1);
        *key = {kLook | number << 8 | static_cast<uint32_t>(look % looks), kFiled + number - 1, 0xFF030000u, 0};
    }
    static uint64_t lookRecord(const Key*) { return address(now()->lookRecord_.data()); }
    static uint8_t dress(uint64_t body, const Key* key, uint8_t, uint64_t, const void*, const void*) {
        const std::size_t number = key->id >> 8 & 0xFFFF, look = key->id & 0xFF;
        if (!number || number > now()->models_.size() || look >= now()->models_[number - 1]->looks.size()) return 0;
        std::vector<Worn>& worn = body == address(now()->bodies_.data()) ? now()->you : now()->hidden;
        worn = now()->models_[number - 1]->looks[look];
        worn.insert(worn.begin(), {kFace, 0});
        return 1;
    }
    static uint64_t partsOf(uint32_t id) { return id - kBodyId < 2 ? now()->show(id == kBodyId ? now()->you : now()->hidden) : 0; }
    static uint64_t inventoryOf(uint32_t) { return now()->inventory_.head.empty() ? 0 : address(now()->inventory_.head.data()); }
    uint64_t show(const std::vector<Worn>& worn) {
        constexpr std::size_t kBlocks = 0x168, kBlock = 0x78, kEntry = 0x28, kDefinition = 0x60, kRecord = 0x40;
        const std::size_t blocks = (worn.size() + 2) / 3, head = (kBlocks + blocks * 8 + 15) / 16 * 16, pieces = head + blocks * kBlock;
        shown_.assign(pieces + worn.size() * (kDefinition + kRecord), 0);
        for (std::size_t b = 0; b < blocks; ++b) set(shown_.data(), kBlocks + b * 8, address(shown_.data() + head + b * kBlock));  // the pointers stand in the record itself
        for (std::size_t i = 0; i < worn.size(); ++i) {
            uint8_t *const entry = shown_.data() + head + i / 3 * kBlock + i % 3 * kEntry, *const definition = shown_.data() + pieces + i * (kDefinition + kRecord), *const record = definition + kDefinition;
            const auto known = category_.find(worn[i].goods);
            set(definition, 0x50, worn[i].goods), set(definition, 0x54, known == category_.end() ? joaat("costume") : known->second);
            set(record, 0, worn[i].goods), set(record, 4, worn[i].variant), record[11] = 0xFF;
            set(entry, 0, address(definition)), set(entry, 8, address(record));
        }
        set(shown_.data(), 0x160, static_cast<uint32_t>(worn.size()));
        return address(shown_.data());
    }

    static bool standIn(Image& image) {
        return image.standIn(0x526E340, &bodyOf) && image.standIn(0x1A67930, &pieceKey) && image.standIn(0x19E4DD0, &pieceHere) && image.standIn(0x07A0E80, &fetchPiece) &&
               image.standIn(0x00BF810, &modelByKey) && image.standIn(0x5B56080, &lookKey) && image.standIn(0x2778940, &lookRecord) && image.standIn(0x19E4E60, &dress) &&
               image.standIn(0x0FE83B0, &partsOf) && image.standIn(0x50AB0D0, &inventoryOf) && image.firstBytes(0x1BAE8BD);
    }
};

}  // namespace vinco::sample
