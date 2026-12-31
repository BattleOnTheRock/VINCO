// Clothes and armour: the rules, then both against a made-up game: its routines as functions of ours, its natives, a list of bodies and an
// inventory in our own memory, a clock that is set. In one part every single call faults once; the hidden person has to be gone each time.
#include <windows.h>
#pragma warning(disable : 4324)  // what the game reads has to stand at a multiple of 16
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "../menu/features/armour.h"
#include "../menu/features/dresser.h"
#include "../menu/features/salon.h"
#include "../menu/features/street.h"
#include "../menu/game/bag.h"
#include "../menu/game/goods.h"
#include "../menu/game/image.h"
#include "../menu/game/ledger.h"
#include "../menu/host.h"
#include "../menu/look_before.h"
#include "../menu/saved_sets.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/temp_folder.h"
#include "vinco/calls.h"

namespace armour = vinco::armour;
namespace dresser = vinco::dresser;
namespace game = vinco::dresser::game;
namespace salon = vinco::salon;
namespace street = vinco::street;
using dresser::Job;
using dresser::Ours;
using dresser::Piece;
using vinco::Answer;
using vinco::Bag;
using vinco::Guid;
using vinco::Outcome;

namespace {

VincoHook g_table;
uint64_t g_ms = 1000000;
std::string g_notes, g_log;
std::string num(int64_t n) { return std::to_string(n); }
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
int times(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

// ---- The made-up game: goods, models, bodies ----------------------------------------------------------------------------
constexpr uint32_t cat(const char* word) { return vinco::goods::joaat(word); }
constexpr uint32_t kHead = cat("heads"), kHair = cat("hair");  // parts of the person
struct Goods {
    uint32_t category;
    int kinds;            // 1 for a man, 2 for a woman, 3 both
    uint64_t kit = 0;     // known to the game only while this model's look was asked for a moment ago
    const char* name = "";
};
constexpr uint64_t kPolice = vinco::people::modelKey("s_m_x_ca_policeambient_00"), kPoliceWoman = vinco::people::modelKey("s_f_x_ca_policeambient_00"),
                   kSwat = vinco::people::modelKey("s_m_x_aa_armoredswat_00"), kNavy = vinco::people::modelKey("s_m_x_lx_navycombat_00"),
                   kPilot = vinco::people::modelKey("s_m_x_aa_airplanepilot_00"),
                   kGolfer = vinco::people::modelKey("a_m_m_aa_golfer_sport_mixed_mid_00"), kBiker = vinco::people::modelKey("a_m_m_aa_motorcycleclassic_casual_mixed_mid_00"), kJason = 0x1111, kLucia = 0x2222;
enum : uint32_t {
    kFaceA = 1, kFaceB, kHairA, kShirt, kTrousers, kTrainers, kCap, kWatch, kJacket, kOveralls,  // yours
    kUniShirt = 100, kUniTrousers, kUniBoots, kUniBelt, kUniBadge, kUniHat, kWomanOnly, kKitVest, kSwatVest, kSwatHelmet, kNavyJacket, kNavyTrousers,
    kGlove = 150, kRing, kSwim, kHerGlove, kGloveInShop,  // of people in the street
    kHairB = 200, kHairC, kBeard, kChestA, kChestB, kNoWord,  // of the hairdresser and the tattooist
};
const std::map<uint32_t, Goods> kGoods = {
    {kFaceA, {kHead, 3}}, {kFaceB, {kHead, 3}}, {kHairA, {kHair, 3}}, {kShirt, {cat("tshirts"), 3}}, {kTrousers, {cat("pants"), 3}}, {kTrainers, {cat("shoes"), 3}},
    {kCap, {cat("hats"), 3}}, {kWatch, {cat("watches"), 3}}, {kJacket, {cat("altjackets"), 3}}, {kOveralls, {cat("cycling"), 3}},
    {kUniShirt, {cat("shirts"), 3, 0, "Uniform Shirt"}}, {kUniTrousers, {cat("pants"), 3}}, {kUniBoots, {cat("boots"), 3}}, {kUniBelt, {cat("beltbuckles"), 3}},
    {kUniBadge, {cat("badges"), 3}}, {kUniHat, {cat("proxyhats"), 1}}, {kWomanOnly, {cat("skirts"), 2}}, {kKitVest, {cat("vests"), 3, kPolice}},
    {kSwatVest, {cat("armortorso"), 3}}, {kSwatHelmet, {cat("helmets"), 3}}, {kNavyJacket, {cat("jackets"), 3}}, {kNavyTrousers, {cat("pants"), 3}},
    {kGlove, {cat("gloves"), 3, kGolfer}}, {kRing, {cat("rings"), 3, kBiker}}, {kSwim, {cat("swimsuit"), 3}}, {kHerGlove, {cat("gloves"), 2}}, {kGloveInShop, {cat("gloves"), 3}},
    {kHairB, {kHair, 3}}, {kHairC, {kHair, 3}}, {kBeard, {cat("beard"), 1}}, {kChestA, {cat("tattoochestlt"), 3}}, {kChestB, {cat("tattoochestlt"), 3}},
    {kNoWord, {cat("a place nobody has named"), 3}},
    {armour::kVest[0], {cat("vests"), 1}}, {armour::kVest[1], {cat("vests"), 2}},
};
struct Model {
    uint64_t key;
    uint32_t number;
    int kind;  // 0 a man, 1 a woman
    std::vector<std::vector<std::pair<uint32_t, uint32_t>>> looks;  // goods, variant
    alignas(16) uint8_t record[0x300] = {};
};
template <class T>
void put(uint8_t* at, std::size_t offset, const T& value) { std::memcpy(at + offset, &value, sizeof value); }
uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }

constexpr int kBodies = 32, kBodySize = 0x100;
struct Person {
    bool there = false, dead = false, unseen = false, solid = true, still = false, unhurt = false, deaf = false, ours = false;
    uint64_t model = 0;
    std::vector<std::pair<uint32_t, uint32_t>> worn;
    Vector3 at{};
    float heading = 0, armour = 0;
};
struct Shown {  // the game's list of what somebody wears, made anew for each question
    std::vector<std::unique_ptr<uint8_t[]>> memory;
    std::vector<uint64_t> blocks;
    alignas(16) uint8_t head[0x168 + 171 * 8] = {};  // the pointers to the blocks stand in it, room for those of 512 pieces
    uint8_t* take(std::size_t bytes) {
        memory.push_back(std::make_unique<uint8_t[]>(bytes));
        std::memset(memory.back().get(), 0, bytes);
        return memory.back().get();
    }
    uint64_t show(const std::vector<std::pair<uint32_t, uint32_t>>& worn) {
        memory.clear(), blocks.clear();
        std::memset(head, 0xEE, sizeof head);  // what stands behind them is anything
        for (std::size_t i = 0; i < worn.size(); ++i) {
            if (i % 3 == 0) blocks.push_back(address(take(0x78)));
            uint8_t *const entry = reinterpret_cast<uint8_t*>(blocks.back()) + i % 3 * 0x28, *const definition = take(0x60), *const record = take(0x40);
            const auto known = kGoods.find(worn[i].first);
            put(definition, 0x50, worn[i].first), put(definition, 0x54, known == kGoods.end() ? kHead : known->second.category);
            const std::size_t key = i % 9 * 4;  // it stands in different places
            put(record, key, worn[i].first), put(record, key + 4, worn[i].second), record[key + 11] = 0xFF;
            put(entry, 0, address(definition)), put(entry, 8, address(record));
        }
        put(head, 0x160, static_cast<uint32_t>(worn.size())), lay();
        return address(head);
    }
    void lay() { for (std::size_t i = 0; i < blocks.size() && i < 171; ++i) put(head, 0x168 + i * 8, blocks[i]); }
};
struct World {
    std::vector<std::unique_ptr<Model>> models;
    alignas(16) uint8_t bodies[kBodies * kBodySize] = {};
    uint32_t flags[kBodies] = {};
    Person people[kBodies];
    alignas(16) uint8_t list[0x40] = {};
    uint64_t listCell = 0;
    Shown shown;
    int you = 1;
    int who = 0;
    bool playing = true, loading = false, saving = false;
    bool studio = false;  // its camera films you
    // files
    std::map<uint64_t, uint64_t> files;  // key as one number: there from
    std::map<uint64_t, uint64_t> kits, kitsFrom;  // model: known until, and from
    uint64_t kitsTake = 0;                        // so long after a look was asked for the game knows its pieces
    std::vector<uint64_t> looksAsked;             // models, each time
    std::map<uint64_t, uint64_t> lookTakes;       // model: its look needs so long, and the game does not know its pieces before that
    std::map<uint32_t, std::set<uint64_t>> kitOf;  // goods: known with each of these looks, instead of what kGoods says
    std::map<uint32_t, uint64_t> passer;           // goods: somebody who wears it is about from then on
    uint64_t filesTake = 300;
    std::set<uint32_t> noFiles, notTaken;  // goods
    bool lookFiles = true, lookTaken = true;
    int fetches = 0, lookFetches = 0;
    bool hooksEmpty = true, floatsZero = true, aligned = true, rightBody = true, keysWhole = true;
    // the hidden person
    int spawn = 2;  // 0 refused, 1 never comes, 2 comes, 3 fails
    uint64_t spawnTakes = 300;
    std::map<uint32_t, std::pair<uint64_t, uint64_t>> tickets;  // there from, model
    std::map<uint32_t, int> made;
    Vector3 madeAt{};
    int spawned = 0, deleted = 0, keepAlive = 0;
    std::size_t grows = 0;       // so many pieces of the hidden person show later
    uint64_t dressedAt = 0;
    // building
    int numbers = 0, given = 0, builds = 0, comesBack = 0;
    uint32_t backGoods = 0;
    uint32_t number = 0x20005;
    bool buildFaults = false;
    uint32_t buildFault = 0;
    bool fills = true, binds = true, starts = true, hookRight = true;
    // armour
    bool vestCounts = true, profileCounts = false;
    bool profileSet = false;
    std::vector<uint32_t> order;  // goods in the order they were put on
    bool spoilt = false;          // the first piece of everybody cannot be read
    int readings = 0, blindFrom = 0, blindTo = 0;  // how often your clothes were read; these readings fail
    int zeroAsked = 0;                             // how often the list of clothes was asked for with the number 0
};
std::unique_ptr<World> w;

// Every call into the game counts; one of them can be made to fault.
int g_calls = 0, g_faultAt = 0;
bool trips() { return ++g_calls == g_faultAt; }
void maybeFault() {
    if (trips()) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
}

Model* modelOf(uint64_t key) {
    for (const auto& m : w->models)
        if (m->key == key) return m.get();
    return nullptr;
}
int indexOf(uint64_t body) { return static_cast<int>((body - address(w->bodies)) / kBodySize); }
Entity entity(int i) { return {static_cast<uint64_t>(i) + 0x100, 0x5000000 + static_cast<uint64_t>(i)}; }
int indexOf(uint64_t a, uint64_t b) {
    const int i = static_cast<int>(a) - 0x100;
    return i >= 0 && i < kBodies && entity(i).b == b && w->people[i].there ? i : -1;
}
int make(uint64_t model, int at = -1) {
    int i = at < 0 ? 8 : at;
    while (w->people[i].there) ++i;
    const Model* const m = modelOf(model);
    Person& p = w->people[i];
    p = Person{}, p.there = true, p.model = model;
    if (m && !m->looks.empty()) p.worn = m->looks[0];
    uint8_t* const body = w->bodies + i * kBodySize;
    put(body, 0x20, m ? address(m->record) : 0), put(body, 0x9C, static_cast<uint32_t>(0x40000 + i));
    w->flags[i] = 0x7F000100u + (static_cast<uint32_t>(i) << 17);
    return i;
}
Person& you() { return w->people[w->you]; }
bool wears(const Person& p, uint32_t goods) {
    return std::any_of(p.worn.begin(), p.worn.end(), [goods](const auto& one) { return one.first == goods; });
}
std::set<uint32_t> clothes(const Person& p) {
    std::set<uint32_t> out;
    for (const auto& one : p.worn)
        if (kGoods.at(one.first).category != kHead && kGoods.at(one.first).category != kHair) out.insert(one.first);
    return out;
}
int hidden() {  // people that are there and are not a character of yours
    int n = 0;
    for (int i = 8; i < kBodies; ++i) n += w->people[i].there;
    return n;
}

// ---- Its routines -------------------------------------------------------------------------------------------------------
struct Hook {
    const void* context;
    uint64_t call, copy, end;
};
uint64_t fileKey(const game::Key& k) { return static_cast<uint64_t>(k.third) << 48 ^ static_cast<uint64_t>(k.second) << 32 ^ k.id; }
bool isLook(const game::Key& k) { return (k.id & 0xFF000000u) == 0x77000000u; }
bool alignedTo16(const void* p) { return (address(p) & 15) == 0; }

uint64_t fBodyOf(const Entity* e) {
    maybeFault();
    w->aligned = w->aligned && alignedTo16(e);
    const int i = indexOf(e->a, e->b);
    return i < 0 ? 0 : address(w->bodies + i * kBodySize);
}
void fPieceKey(game::Key* key, uint32_t goods, uint32_t kind, uint32_t variant) {
    maybeFault();
    w->aligned = w->aligned && alignedTo16(key), w->keysWhole = w->keysWhole && !key->id && !key->second && !key->third && !key->free;
    const auto known = kGoods.find(goods);
    if (known == kGoods.end() || !(known->second.kinds >> kind & 1)) return void(key->id = 0);
    const auto of = w->kitOf.find(goods);
    const std::set<uint64_t> looks = of != w->kitOf.end() ? of->second : known->second.kit ? std::set<uint64_t>{known->second.kit} : std::set<uint64_t>{};
    const auto passer = w->passer.find(goods);
    const bool about = passer != w->passer.end() && passer->second <= g_ms;
    if (!looks.empty() && !about && std::none_of(looks.begin(), looks.end(), [](uint64_t m) { return w->kits[m] >= g_ms && w->kitsFrom[m] <= g_ms; })) return void(key->id = 0xE0E0E0E0);  // some other piece: not this one
    key->id = goods, key->second = variant, key->third = 0x00030000u;
}
uint8_t fPieceHere(const game::Key* key) {
    maybeFault();
    const auto at = w->files.find(fileKey(*key));
    return at != w->files.end() && at->second <= g_ms;
}
void fFetchPiece(game::Key* taken, const game::Key* key, uint32_t zero, const float* floats, const Hook* a, const Hook* b) {
    maybeFault();
    ++w->fetches;
    uint64_t takes = w->filesTake;
    for (const Hook* h : {a, b}) w->hooksEmpty = w->hooksEmpty && alignedTo16(h) && !h->context && !h->call && !h->copy && !h->end;
    w->floatsZero = w->floatsZero && alignedTo16(floats) && !zero && !floats[0] && !floats[1] && !floats[2] && !floats[3];
    *taken = *key;
    if (isLook(*key)) {
        ++w->lookFetches;
        for (const auto& m : w->models)
            if (m->number == (key->id >> 8 & 0xFFFF)) {
                const auto slow = w->lookTakes.find(m->key);
                if (slow != w->lookTakes.end() && w->lookFiles) takes = slow->second;
                const auto file = w->files.find(fileKey(*key));
                const uint64_t there = slow == w->lookTakes.end() ? 0 : file == w->files.end() ? g_ms + takes : file->second;
                if (w->kits[m->key] < g_ms) w->kitsFrom[m->key] = std::max(g_ms + w->kitsTake, there);
                w->kits[m->key] = g_ms + 5000, w->looksAsked.push_back(m->key);
            }
        if (!w->lookFiles) return;
    } else {
        w->keysWhole = w->keysWhole && (key->third & 0xFFFF0000u) == 0xFF0F0000u;
        if (w->noFiles.count(key->id)) return;
    }
    w->files.emplace(fileKey(*key), g_ms + takes);
}
uint64_t fModelByKey(uint64_t key, uint32_t* number, uint8_t one) {
    maybeFault();
    const Model* const m = modelOf(key);
    *number = m && one ? 0xFFC00000u | m->number : 0xFFFFFFFFu;  // the upper bits mean something else
    return m ? address(m->record) : 0;
}
void fLookKey(game::Key* key, uint32_t number, uint32_t look) {
    maybeFault();
    w->aligned = w->aligned && alignedTo16(key);
    for (const auto& m : w->models)
        if (m->number == number && !m->looks.empty()) key->id = 0x77000000u | number << 8 | static_cast<uint32_t>(look % m->looks.size()), key->second = 0xF11E0000u + number, key->third = 0xFF030000u;
}
alignas(16) uint8_t g_lookRecord[0x400];
uint64_t fLookRecord(const game::Key* key) {
    maybeFault();
    const auto at = w->files.find(fileKey(*key));
    if (at == w->files.end() || at->second > g_ms) return 0;
    put(g_lookRecord, 0x3D8, uint64_t{0xABCDEF0123456789});
    return address(g_lookRecord);
}
uint8_t fDress(uint64_t body, const game::Key* key, uint8_t two, uint64_t stamp, const Hook* a, const Hook* b) {
    maybeFault();
    for (const Hook* h : {a, b}) w->hooksEmpty = w->hooksEmpty && alignedTo16(h) && !h->context && !h->call && !h->copy && !h->end;
    if (!w->lookTaken || two != 2 || stamp != 0xABCDEF0123456789) return 0;
    Person& p = w->people[indexOf(body)];
    for (const auto& m : w->models)
        if (m->number == (key->id >> 8 & 0xFFFF)) {
            w->rightBody = w->rightBody && m->kind == modelOf(p.model)->kind;
            p.worn = m->looks[key->id & 0xFF];
            if (indexOf(body) >= 8) w->dressedAt = g_ms;
        }
    return 1;
}
uint64_t fPartsOf(uint32_t id) {
    maybeFault();
    if (!id) return ++w->zeroAsked, w->shown.show({{kShirt, 1}});  // a place in the game's table like any other: somebody's list stands there
    const int i = static_cast<int>(id) - 0x40000;
    if (i < 0 || i >= kBodies || !w->people[i].there) return 0;
    if (i == w->you && ++w->readings >= w->blindFrom && w->readings <= w->blindTo) return 0;
    auto worn = w->people[i].worn;
    if (i >= 8 && w->grows && g_ms < w->dressedAt + 900) worn.resize(worn.size() - std::min(w->grows, worn.size()));
    const uint64_t list = w->shown.show(worn);
    if (w->spoilt && !w->shown.blocks.empty()) put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 0, uint64_t{0x700000000000});
    return list;
}
void buildFault(uint32_t at) {
    if (w->buildFaults && w->buildFault == at) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
}
uint8_t fBindBuild(uint64_t body, uint32_t number) {
    maybeFault(), buildFault(0x1AD8A60);
    return w->binds && number == w->number && w->people[indexOf(body)].there;
}
void fWhenBuilt() {}
void fWhenFailed() {}
void fCopy20() {}
void fCopy4() {}
void fNothing() {}
template <class F>
uint64_t code(F f) {
    return reinterpret_cast<uint64_t>(f);
}
uint8_t fStartBuild(uint32_t number, uint8_t one, const Hook* built, const Hook* failed) {
    maybeFault(), buildFault(0x27993D0);
    uint32_t done[5], lost;
    std::memcpy(done, built->context, sizeof done), std::memcpy(&lost, failed->context, sizeof lost);
    const uint32_t name = (w->flags[w->you] & 0xFFFE0000u) | static_cast<uint32_t>(w->you);
    w->hookRight = w->hookRight && one == 1 && done[0] == name && done[1] == number && !done[2] && !done[3] && !done[4] && lost == number && built->call == code(fWhenBuilt) && built->copy == code(fCopy20) &&
                   built->end == code(fNothing) && failed->call == code(fWhenFailed) && failed->copy == code(fCopy4) && failed->end == code(fNothing) && alignedTo16(built) && alignedTo16(failed);
    if (!w->starts) return 0;
    ++w->builds;
    if (w->comesBack && w->backGoods && !wears(you(), w->backGoods)) --w->comesBack, you().worn.push_back({w->backGoods, w->backGoods == kShirt ? 5u : 0u});
    return 1;
}
bool g_noClothes = false, g_noBuild = false;
uint64_t finder(uint32_t id) {
    switch (id) {
    case 0x526E340: return g_noClothes ? 0 : code(fBodyOf);
    case 0x1A67930: return code(fPieceKey);
    case 0x19E4DD0: return code(fPieceHere);
    case 0x07A0E80: return code(fFetchPiece);
    case 0x00BF810: return code(fModelByKey);
    case 0x5B56080: return code(fLookKey);
    case 0x2778940: return code(fLookRecord);
    case 0x19E4E60: return code(fDress);
    case 0x0FE83B0: return code(fPartsOf);
    case 0x1AD8A60: return g_noBuild ? 0 : code(fBindBuild);
    case 0x27993D0: return code(fStartBuild);
    case 0x384FD20: return code(fWhenBuilt);
    case 0x2799220: return code(fWhenFailed);
    case 0x2FA9450: return code(fCopy20);
    case 0x13B41F0: return code(fCopy4);
    case 0x0004380: return code(fNothing);
    case 0xABB6918: return address(&w->listCell);
    default: return 0;
    }
}

// ---- The wardrobe, for armour -------------------------------------------------------------------------------------------
struct Wardrobe {
    bool opens = true, takes = true, marks = true, arrives = true;
    bool copies = true, faults = false;  // the copy of the saves works; the call that marks a vest as worn faults
    int busyFor = 0, inBusyFor = 0, booked = 0, worn = 0, asked = 0, copied = 0, shut = 0;
    bool wrongTime = false;          // something was changed while the game saves, or before the saves were copied
    bool his = false, hers = false;   // a vest lies there
    bool already = false;             // and is marked as worn: marking it again books nothing, the game says 0
    std::vector<std::unique_ptr<uint8_t[]>> memory;
    uint8_t* take(std::size_t bytes) {
        memory.push_back(std::make_unique<uint8_t[]>(bytes));
        std::memset(memory.back().get(), 0, bytes);
        return memory.back().get();
    }
    uint8_t* thing(uint32_t goods, uint32_t slot, const uint8_t* owner, uint64_t name) {
        uint8_t *const t = take(0x90), *const definition = take(0x10);
        put(definition, 8, goods), put(t, 0x18, int64_t{1}), put(t, 0x20, Guid{name, name + 0x1000}), put(t, 0x30, address(owner)), put(t, 0x38, address(definition)), put(t, 0x40, slot);
        return t;
    }
    uint64_t inventory() {  // both characters in one, as the game has them
        memory.clear();
        std::vector<uint8_t*> all;
        uint8_t* const root = thing(0xAAAA, 1, nullptr, 1);
        all.push_back(root);
        for (const int who : {0, 1}) {
            uint8_t *const person = thing(Bag::kCharacter, 7, root, 10u + who), *const wardrobe = thing(Bag::kWardrobe, Bag::kWardrobeSlot, person, 20u + who);
            all.insert(all.end(), {person, wardrobe, thing(who ? Bag::kBodyWoman : Bag::kBodyMan, 3, wardrobe, 30u + who)});
            if (who ? hers : his) all.push_back(thing(armour::kVest[w->who == 1 ? 1 : 0], 4, wardrobe, 40u + who)), put(all.back(), 0x44, static_cast<uint8_t>(already));
        }
        uint8_t *const inv = take(0x200), *const map = take(0x80), *const group = take(400);
        for (std::size_t i = 0; i < 16; ++i) group[i] = i < all.size() ? static_cast<uint8_t>(i) : 0xFF, put(group, 16 + i * 24 + 16, i < all.size() ? address(all[i]) : 0);
        put(map, 0x60, uint32_t{1}), put(map, 0x68, address(group)), put(inv, 0x10, address(map));
        return address(inv);
    }
};
std::unique_ptr<Wardrobe> d;

// ---- Its natives ----------------------------------------------------------------------------------------------------------
float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, sizeof f);
    return f;
}
bool g_counting = true;
constexpr int kByNatives = 12, kInMemory = 77;  // the number of your inventory: what natives know it by, and what stands in memory
int native(uint64_t id, const uint64_t* c, int count, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    if (g_counting && trips()) return *fault = 0xC0000005u, VINCO_CALL_FAULT;
    const int i = count >= 2 ? indexOf(c[0], c[1]) : -1;
    Person none, &p = i < 0 ? none : w->people[i];
    const auto answer = [result](float v) { std::memcpy(result, &v, sizeof v); };
    switch (id) {
    case 0x6C660BB25792A0F9ull: std::memcpy(result, &p.at, 16); break;
    case 0xD1F0E9882BD42914ull: result[0] = i >= 0; break;
    case 0x18AFB44582A4E077ull: result[0] = p.dead; break;
    case 0x6DEF2C9A2589560Cull: result[0] = p.model; break;
    case 0x91D0AAF83DCF226Aull: answer(p.heading); break;
    case 0x6F9A64F38E2B40A7ull: result[0] = w->loading; break;
    case 0xF7D1A79123E63D77ull: p.ours = c[2] && c[3]; break;
    case 0x37B27ED0E86B4B03ull: p.unseen = !c[2]; break;
    case 0xF6BAC47309907DF6ull: p.solid = c[2] != 0; break;
    case 0x294E68AB82610485ull: p.still = c[2] != 0; break;
    case 0x3BD903475A3C78C9ull: p.unhurt = c[2] != 0; break;
    case 0x9268240B607556B2ull: p.deaf = c[2] != 0; break;
    case 0x33E80177B03DA5B6ull: {  // put a loaded piece on
        const uint32_t goods = static_cast<uint32_t>(c[2]), variant = static_cast<uint32_t>(c[2] >> 32);
        const auto known = kGoods.find(goods);
        w->keysWhole = w->keysWhole && count == 5 && c[3] >> 16 == 0xFF0F && c[4] == 1;
        if (i < 0 || w->notTaken.count(goods) || known == kGoods.end()) break;
        w->rightBody = w->rightBody && (known->second.kinds >> modelOf(p.model)->kind & 1);
        for (auto it = p.worn.begin(); it != p.worn.end();) it = it->first == goods ? p.worn.erase(it) : it + 1;
        p.worn.push_back({goods, variant}), w->order.push_back(goods);
        result[0] = 0xFF01;  // the game fills only the lowest byte
        break;
    }
    case 0xD91AA37E72B91618ull:
        for (auto it = p.worn.begin(); it != p.worn.end();) it = it->first == c[2] ? p.worn.erase(it) : it + 1;
        break;
    case 0xF3C87E2F9F2FF6B1ull: ++w->numbers, result[0] = w->number; break;
    case 0x01905CE10F8F2159ull:
        if (w->buildFaults && !w->buildFault) return *fault = 0xC0000005u, VINCO_CALL_FAULT;
        result[0] = w->fills && c[2] == w->number; break;
    case 0x8D7FC24751107432ull: w->given += c[0] == w->number; break;
    // armour
    case 0x3A50383585BB93AAull: w->profileSet = c[2] == cat("standard_player_armour"); break;
    case 0x8A0D044446E8FB87ull: answer(c[2] == 1 ? p.armour : 200.f); break;
    case 0x9B2B5774602469A3ull: {
        const bool vest = (w->vestCounts && (wears(p, armour::kVest[0]) || wears(p, armour::kVest[1]))) || (d && d->marks && d->worn && w->vestCounts) || w->profileCounts;
        answer(c[2] == 1 ? vest ? 150.f : 0.f : 200.f);
        break;
    }
    case 0xC3357AF4A6E5DEC9ull:
        if (c[3] == 1) p.armour = number(c[2]);
        break;
    case 0x5C09919CEC2DCB5Dull: result[0] = kByNatives; break;
    case 0x3B546F7668FF1710ull: {  // one thing of the inventory
        if (static_cast<int>(c[0]) != kByNatives) break;
        vinco::bag::Record r{};
        std::memcpy(&r.guid, reinterpret_cast<const void*>(c[1]), sizeof r.guid);
        r.goods = 1;
        std::memcpy(reinterpret_cast<void*>(c[2]), &r, sizeof r), result[0] = 1;
        break;
    }
    case 0x7AD89F2F8CBCEE1Dull:
        ++d->asked, d->wrongTime = d->wrongTime || w->saving || w->loading || !d->copied;
        if (d->faults) return *fault = 0xC0000005u, VINCO_CALL_FAULT;
        if (d->marks) ++d->worn, result[0] = !d->already;
        break;
    default: break;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

// ---- The menu's side, the goods and the ledger ----------------------------------------------------------------------------
namespace host {
void notify(const std::string& text) { g_notes += text + "\n"; }
void logLine(const std::string& text) { g_log += text + "\n"; }
void logForNotify(const std::string& text) { g_log += text + "\n"; }
void tell(const Answer& answer) { if (!answer.text.empty()) notify(answer.text); }
Ped me() { return w->people[w->you].there ? entity(w->you) : Ped{}; }
int bodyWho() { return w->who; }
bool playing() { return w->playing && !w->studio; }
Away away() { return awayIn({w->loading, false, playing(), w->studio, true}); }
bool gameIsSaving() { return w->saving; }
bool nativeExists(uint64_t) { return true; }
bool deletePerson(Ped ped) {
    const int i = indexOf(ped.a, ped.b);
    if (i < 0) return true;
    if (w->keepAlive > 0) return --w->keepAlive, false;
    w->people[i] = Person{};
    ++w->deleted;
    return true;
}
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float) {
    if (!w->spawn) return 0;
    const uint32_t ticket = static_cast<uint32_t>(++w->spawned);
    w->tickets[ticket] = {g_ms + w->spawnTakes, model}, w->madeAt = at;
    return ticket;
}
int spawnPersonState(uint32_t ticket, Entity* out) {
    const auto t = w->tickets.find(ticket);
    if (t == w->tickets.end() || w->spawn == 3) return 3;
    if (w->spawn == 1 || t->second.first > g_ms) return 1;
    if (!w->made.count(ticket)) w->made[ticket] = make(t->second.second);
    *out = entity(w->made[ticket]);
    return 2;
}
}  // namespace host
namespace vinco::goods {
std::map<uint32_t, Good> g_good;
const Good* find(uint32_t hash) {
    const auto it = g_good.find(hash);
    return it == g_good.end() ? nullptr : &it->second;
}
std::string wordsFor(uint32_t hash) {
    const auto it = kGoods.find(hash);
    return it == kGoods.end() ? "" : it->second.name;
}
}  // namespace vinco::goods
namespace vinco::ledger {
Access open(const char* who) {
    Access a;
    a.ok = d && d->opens;
    if (a.ok) a.inv = d->inventory(), a.id = kInMemory;
    else a.text = std::string(who) + ": the inventory is not there";
    return a;
}
bool mayBook(Kind, std::string* why) {
    if (d->busyFor > 0) return --d->busyFor, *why = "Wardrobe: another booking is under way", false;
    if (w->saving || w->loading) return *why = "Wardrobe: in a moment - the game saves", false;
    return true;
}
void booked(Kind kind) { d->shut += kind == Kind::wardrobe; }
std::string copySaves(std::string*, const wchar_t*) { return d->copies ? ++d->copied, "" : "save backup failed (disk full) - nothing changed"; }
std::string stopped(const char* who) { return std::string(who) + ": the game's transaction faulted - do not save"; }
Answer wardrobeIn(uint32_t) {
    if (d->inBusyFor > 0) return --d->inBusyFor, Answer{Outcome::busy, 0, "Wardrobe: another booking is under way"};
    if (d->faults) return {Outcome::fault, 0, "Wardrobe: the game's transaction faulted - do not save"};
    if (!d->takes) return {Outcome::refused, 0, "Wardrobe: the game did not take it"};
    ++d->booked;
    if (d->arrives) (w->who ? d->hers : d->his) = true;
    return {Outcome::done, 1, {}};
}
}  // namespace vinco::ledger

namespace {

// ---- A new game -----------------------------------------------------------------------------------------------------------
void model(uint64_t key, uint32_t number, int kind, std::vector<std::vector<std::pair<uint32_t, uint32_t>>> looks) {
    auto m = std::make_unique<Model>();
    m->key = key, m->number = number, m->kind = kind, m->looks = std::move(looks);
    put(m->record, 0x21C, 0xF11E0000u + number), put(m->record, 0x264, kind ? 0x12345678u : 0xF6A70676u);
    w->models.push_back(std::move(m));
}
bool g_keep = false;
void anew(bool scan = true) {
    g_faultAt = 0, g_noClothes = g_noBuild = false, g_keep = false;
    w = std::make_unique<World>(), d = std::make_unique<Wardrobe>();
    model(kJason, 1, 0, {{{kFaceA, 0}, {kHairA, 0}, {kShirt, 0}, {kTrousers, 0}, {kTrainers, 0}}});
    model(kLucia, 2, 1, {{{kFaceA, 0}, {kHairA, 0}, {kShirt, 0}, {kTrousers, 0}, {kTrainers, 0}}});
    model(kPolice, 11, 0, {{{kFaceB, 0}, {kUniShirt, 3}, {kUniTrousers, 0}, {kUniBoots, 0}, {kUniBelt, 0}, {kUniBadge, 7}, {kUniHat, 0}, {kKitVest, 0}}, {{kFaceB, 0}, {kUniShirt, 4}, {kUniTrousers, 0}}});
    model(kPoliceWoman, 12, 1, {{{kFaceB, 0}, {kUniShirt, 3}, {kWomanOnly, 0}, {kUniBoots, 0}}});
    model(kSwat, 13, 0, {{{kFaceB, 0}, {kSwatVest, 0}, {kSwatHelmet, 0}, {kUniTrousers, 0}}});
    model(kNavy, 14, 0, {{{kFaceB, 0}, {kNavyJacket, 0}, {kNavyTrousers, 0}}});
    model(kPilot, 15, 0, {{{kFaceB, 0}}});
    model(kGolfer, 16, 0, {{{kFaceB, 0}, {kGlove, 2}, {kUniBelt, 0}, {kSwim, 0}, {kHerGlove, 0}}});
    model(kBiker, 17, 0, {{{kFaceB, 0}, {kGlove, 2}, {kGloveInShop, 0}, {kRing, 0}, {kUniTrousers, 0}}});
    make(kJason, 1), make(kLucia, 2);
    you().worn = {{kFaceA, 0}, {kHairA, 0}, {kShirt, 5}, {kTrousers, 0}, {kTrainers, 2}, {kWatch, 0}, {kCap, 0}};
    you().at = {100, 200, 30, 0};
    put(w->list, 0, address(w->bodies)), put(w->list, 8, uint32_t{kBodySize}), put(w->list, 0xC, uint32_t{kBodies}), put(w->list, 0x28, address(w->flags)), put(w->list, 0x30, uint32_t{0x100});
    w->listCell = address(w->list);
    g_notes.clear(), g_log.clear(), g_ms += 1000000, g_calls = 0;
    salon::startAnew([] { return g_ms; }), street::startAnew([] { return g_ms; });
    dresser::startAnew(finder, [] { return g_ms; }, scan), armour::startAnew([] { return g_ms; });
}
void run(uint64_t ms, const std::function<bool()>& until = {}) {
    for (const uint64_t end = g_ms + ms; g_ms < end && !(until && until());) {
        g_ms += 50;
        dresser::tick(g_keep), salon::tick(g_keep), street::tick(), armour::tick();
    }
}
void whole(uint64_t most = 60000) { run(most, [] { return !dresser::busy(); }); }
void ready() { anew(), run(10000); }  // the list of uniforms is complete
Ours one(uint32_t goods, uint64_t kit = 0) { return {goods, 0, {kit, 0}, "piece " + num(goods)}; }
std::string shownSet(const std::set<uint32_t>& all) {
    std::string text;
    for (const uint32_t g : all) text += num(g) + " ";
    return text;
}
const std::set<uint32_t> kOwnClothes = {kShirt, kTrousers, kTrainers, kWatch, kCap};
std::vector<Piece> evening() {
    std::vector<Piece> set;
    for (const uint32_t goods : {uint32_t{kNavyJacket}, uint32_t{kNavyTrousers}}) set.push_back(dresser::pieceOf(goods, 0, kGoods.at(goods).category));
    return set;
}

// ---- The rules --------------------------------------------------------------------------------------------------------------
void rules() {
    std::set<uint32_t> numbers;
    for (const auto& row : dresser::kCategoryNumbers) numbers.insert(row.begin(), row.end());
    check("categories: 168 different numbers", numbers.size() == 168, num(static_cast<int64_t>(numbers.size())));
    check("categories: as the game counts them", cat("coats") == 0xE06D30CE && dresser::cover(0xE06D30CE) == 1 && dresser::cover(0xECE2D351) == 1 && dresser::cover(0x9DEBFCC2) == 1);
    check("categories: head, hair and the unknown are the person", !dresser::cover(kHead) && !dresser::cover(kHair) && !dresser::cover(0) && !*dresser::title(kHead));
    check("categories: a dress covers the legs as well", dresser::cover(cat("dress")) == 3 && dresser::cover(cat("altcostume")) == 3 && dresser::cover(cat("proxypants")) == 2 &&
                                                              dresser::cover(cat("socks")) == 4 && dresser::cover(cat("masks")) == 8 && dresser::cover(cat("altbadges")) == 16);
    check("body: a man's", dresser::bodyKind(0) == 0 && dresser::bodyKind(0xF6A70676) == 0);
    check("body: all others are a woman's", dresser::bodyKind(1) == 1 && dresser::bodyKind(0xF6A70677) == 1);

    const auto p = [](uint32_t goods, const char* word) { return dresser::pieceOf(goods, 0, cat(word)); };
    const std::vector<Piece> worn = {p(1, "tshirts"), p(2, "pants"), p(3, "shoes"), p(4, "hats"), p(5, "watches"), dresser::pieceOf(6, 0, kHead), p(7, "altjackets")};
    using List = std::vector<uint32_t>;
    check("off: overalls replace shirt, jacket and trousers", dresser::replacedBy({p(50, "cycling")}, worn) == List{1, 2, 7});
    check("off: a shirt does not replace overalls", dresser::replacedBy({p(1, "shirts")}, {p(50, "cycling"), p(4, "hats")}).empty());
    check("off: shirt and trousers do", dresser::replacedBy({p(1, "shirts"), p(2, "pants")}, {p(50, "costume"), p(4, "hats")}) == List{50});
    check("off: never a new piece itself", dresser::replacedBy({p(1, "tshirts"), p(9, "coats")}, worn) == List{7});
    check("off: never a part of the person", dresser::replacedBy({p(50, "cycling"), p(51, "shoes"), p(52, "hats"), p(53, "pins")}, worn) == List{1, 2, 3, 4, 5, 7});
    check("off: nothing new, nothing off", dresser::replacedBy({}, worn).empty() && dresser::replacedBy({dresser::pieceOf(9, 0, kHead)}, worn).empty());
    const std::vector<Piece> two = {p(1, "tshirts"), p(2, "pants")};
    dresser::Leaving old = dresser::allOthers(two, two, worn);
    check("own: everything else with a cover", old.off == List{3, 4, 5, 7} && old.stays.empty());
    old = dresser::allOthers(two, {two[1]}, worn);
    check("own: in the place of a missing piece the old one stays", old.off == List{3, 4, 5} && old.stays == List{7});
    old = dresser::allOthers({dresser::pieceOf(1, 6, cat("tshirts")), two[1]}, {two[1]}, worn);
    check("own: so does the same one in another colour", old.off == List{3, 4, 5} && old.stays == List{1, 7});
    check("own: which is no matter once yours is on", dresser::allOthers({dresser::pieceOf(1, 6, cat("tshirts"))}, {dresser::pieceOf(1, 6, cat("tshirts"))}, {worn[0]}).stays.empty());
    check("clothes: each once, without the person", dresser::clothesOf({p(1, "tshirts"), p(1, "tshirts"), dresser::pieceOf(6, 0, kHead)}).size() == 1);
}
void names() {
    std::set<std::string> areas;
    for (const auto& a : dresser::kAreaOrder) areas.insert(std::string(a.data(), 2));
    check("names: every pair of letters once", areas.size() == 676 && areas.count("lx") && areas.count("aa") && areas.count("zz"));
    check("names: the known areas come first", dresser::kFirstAreas == 20 && dresser::kFirstCandidates == 1640 && dresser::modelName(dresser::candidate(0)) == "s_m_x_aa_policeambient_00" &&
                                                   dresser::modelName(dresser::candidate(1)) == "s_f_x_aa_policeambient_00" && dresser::modelName(dresser::candidate(1639)) == "s_f_x_yh_industrialcleaner_00");
    std::set<std::string> all;
    for (std::size_t i = 0; i < dresser::kCandidates; ++i) all.insert(dresser::modelName(dresser::candidate(i)));
    check("names: no name twice", all.size() == dresser::kCandidates && all.size() == 676 * 82);
    check("names: the game's numbers for them", dresser::modelKey("s_m_x_aa_coastguard_00") == 0x7C1609848CA49D85ull && dresser::modelKey("s_f_x_aa_coastguard_00") == 0x12CD96FF8452592Aull &&
                                                    dresser::modelKey("s_m_x_ca_policeambient_00") == 0x2E713F3A837DDE71ull && dresser::modelKey("s_m_x_aa_armoredswat_00") == 0xE30935864A8FDB5Aull);
    std::set<std::string> titles;
    bool ordered = true;
    for (std::size_t i = 0; i < std::size(dresser::kWork); ++i) {
        titles.insert(dresser::kWork[i].title);
        ordered = ordered && (!i || dresser::kWork[i - 1].job <= dresser::kWork[i].job);
    }
    check("names: 41 jobs, each with its own title, group by group", titles.size() == 41 && ordered);
    const std::vector<dresser::Uniform> list = dresser::uniformsOf({{{3, 30, false}, 1}, {{5, 0, false}, 2}, {{2, 0, false}, 3}, {{2, 0, true}, 4}});
    check("names: by job, men first, numbers where there are several", list.size() == 4 && list[0].name == "Police officer (man) 1" && list[0].key == 3 && list[1].name == "Police officer (man) 2" &&
                                                                            list[2].name == "Police officer (woman)" && list[2].woman && list[3].name == "Airline pilot (man)" && list[3].job == Job::other);
    const auto said = [](Job job) { return std::string(dresser::jobForMods(job)); };
    check("jobs: the words for mods", said(Job::police) == "police" && said(Job::tactical) == "tactical" && said(Job::military) == "military" && said(Job::fire) == "fire" && said(Job::park) == "ranger" &&
                                          said(Job::guards) == "guard" && said(Job::prison) == "guard" && said(Job::rescue).empty() && said(Job::other).empty());

    dresser::Learned known;
    const auto p = [](uint32_t goods, const char* word) { return dresser::pieceOf(goods, 0, cat(word)); };
    known.learn({p(1, "shirts"), p(2, "pants"), p(3, "shoes"), p(4, "shades"), p(5, "gloves"), dresser::pieceOf(6, 0, kHead)}, Job::police);
    known.learn({p(1, "shirts"), p(7, "armortorso"), p(8, "helmets")}, Job::tactical);
    known.learn({p(20, "shirts"), p(21, "pants")}, Job::other);
    check("learned: shoes, glasses, gloves and the person do not count", known.size() == 4, num(static_cast<int64_t>(known.size())));
    check("learned: one piece is no uniform", !*known.jobOf({p(1, "shirts")}) && !*known.jobOf({p(1, "shirts"), p(1, "shirts"), p(3, "shoes")}) && !*known.jobOf({}));
    check("learned: two pieces are", std::string(known.jobOf({p(2, "pants"), p(1, "shirts")})) == "police" && std::string(known.jobOf({p(1, "shirts"), p(8, "helmets")})) == "tactical");
    check("learned: other work is not learned", !*known.jobOf({p(20, "shirts"), p(21, "pants")}));
}

// ---- Reading what is worn ---------------------------------------------------------------------------------------------------
void lists() {
    ready();
    for (const std::size_t n : {0, 1, 3, 4, 512}) {
        std::vector<std::pair<uint32_t, uint32_t>> worn;
        for (std::size_t i = 0; i < n; ++i) worn.push_back({static_cast<uint32_t>(0x10000 + i), static_cast<uint32_t>(i * 3)});
        const auto got = game::wornIn(w->shown.show(worn));
        bool same = got && got->size() == n;
        for (std::size_t i = 0; same && i < n; ++i) same = (*got)[i].goods == worn[i].first && (*got)[i].variant == worn[i].second && !(*got)[i].cover;
        check("list: " + num(static_cast<int64_t>(n)) + " pieces", same);
    }
    std::vector<std::pair<uint32_t, uint32_t>> four = {{kShirt, 1}, {kTrousers, 2}, {kCap, 3}, {kFaceA, 0}};
    uint64_t at = w->shown.show(four);
    const auto got = game::wornIn(at);
    check("list: category and cover", got && (*got)[0].category == cat("tshirts") && (*got)[0].cover == 1 && (*got)[1].cover == 2 && (*got)[2].cover == 8 && !(*got)[3].cover);
    put(w->shown.head, 0x160, uint32_t{513});
    check("list: more than there can be", !game::wornIn(at));
    std::string why;
    check("list: and says how many", !game::wornIn(at, &why) && has(why, "513 pieces, more than there can be"), why);
    put(w->shown.head, 0x160, uint32_t{4}), w->shown.blocks[1] = 0x700000000000ull, w->shown.lay();
    check("list: a wild block, and which", !game::wornIn(at, &why) && has(why, "4 pieces: block 2 of 2 (0x700000000000) cannot be read"), why);
    at = w->shown.show(four), put(w->shown.head, 0x168, uint64_t{0});
    check("list: no first block", !game::wornIn(at, &why) && has(why, "block 1 of 2 (0x0) cannot be read"), why);
    check("list: no record", !game::wornIn(0, &why) && has(why, "no record of it (0x0)") && !game::wornIn(0x700000000000ull, &why) && has(why, "0x700000000000: the number of pieces cannot be read"), why);
    // The pointers stand in the record. A pointer to a list of them there, as we once thought, is no block.
    at = w->shown.show(four);
    put(w->shown.head, 0x168, address(w->shown.blocks.data())), put(w->shown.head, 0x170, uint64_t{0});
    check("list: the address of a list is not taken for one", !game::wornIn(at));
    {   // No more is read than the count needs: right behind it the memory ends.
        SYSTEM_INFO system;
        GetSystemInfo(&system);
        uint8_t* const two = static_cast<uint8_t*>(VirtualAlloc(nullptr, 2 * system.dwPageSize, MEM_RESERVE, PAGE_NOACCESS));
        const bool there = two && VirtualAlloc(two, system.dwPageSize, MEM_COMMIT, PAGE_READWRITE);
        for (const uint32_t n : {0u, 1u, 3u, 4u, 6u}) {
            std::vector<std::pair<uint32_t, uint32_t>> some;
            for (uint32_t i = 0; i < n; ++i) some.push_back({kShirt + i, i});
            w->shown.show(some);
            const std::size_t bytes = 0x168 + (n + 2) / 3 * 8;
            uint8_t* const end = two + system.dwPageSize - bytes;
            if (there) std::memcpy(end, w->shown.head, bytes);
            const auto atEnd = there ? game::wornIn(address(end), &why) : std::nullopt;
            check("list: " + num(n) + " pieces at the very end of the memory", atEnd && atEnd->size() == n && (!n || atEnd->back().variant == n - 1), why);
        }
        if (two) VirtualFree(two, 0, MEM_RELEASE);
    }
    at = w->shown.show(four), put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 0x28, uint64_t{0});
    check("list: an empty entry is left out", game::wornIn(at) && game::wornIn(at)->size() == 3);
    at = w->shown.show(four), put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 0x28, uint64_t{0x700000000000});
    check("list: a wild definition is left out, and which", game::wornIn(at, &why) && game::wornIn(at)->size() == 3 && has(why, "1 left out: ") && has(why, "block 1 of 2") && has(why, "entry 2: its definition 0x700000000000 cannot be read"), why);
    at = w->shown.show(four), put(reinterpret_cast<uint8_t*>(w->shown.blocks[1]), 8, uint64_t{0x700000000000});
    check("list: a wild record of a piece is left out, and which", game::wornIn(at, &why) && game::wornIn(at)->size() == 3 && (*game::wornIn(at))[2].goods == kCap && has(why, "1 left out: ") && has(why, "block 2 of 2") && has(why, "entry 1: its record 0x700000000000 cannot be read"), why);
    at = w->shown.show(four), put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 8, uint64_t{0});
    at = w->shown.show({{kShirt, 1}}), put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 0, uint64_t{0x700000000000});
    check("list: when none can be read there is no list", !game::wornIn(at, &why) && has(why, "entry 1: its definition"), why);
    at = w->shown.show(four), put(reinterpret_cast<uint8_t*>(w->shown.blocks[0]), 8, uint64_t{0});
    check("list: without a record it is the default one", game::wornIn(at) && (*game::wornIn(at))[0].goods == kShirt && !(*game::wornIn(at))[0].variant);

    const auto yours = dresser::worn(host::me());
    check("worn: you", yours && yours->size() == 7 && dresser::clothesOf(*yours).size() == 5);
    check("worn: somebody else", dresser::worn(entity(2)) && dresser::worn(entity(2))->size() == 5 && !dresser::worn(entity(5)) && !dresser::worn({}));
    put(w->list, 0, address(w->bodies));
    const uint64_t record = address(modelOf(kJason)->record);
    put(w->bodies + kBodySize, 0x20, uint64_t{0x700000000000});
    check("worn: a body that cannot be read counts for nothing", !dresser::worn(host::me()) && !game::resting());
    check("worn: once it is nothing to speak of", !has(g_log, "no body of yours"), g_log);
    (void)dresser::worn(host::me()), (void)dresser::worn(host::me()), (void)dresser::worn(host::me());
    (void)dresser::worn(host::me()), (void)dresser::worn(host::me()), (void)dresser::worn(host::me());
    check("worn: no body three times is said, once", times(g_log, "no body of yours was found three times in a row") == 1 && !game::resting(), g_log);
    put(w->bodies + kBodySize, 0x20, record);
    w->people[2].worn.resize(700, {kShirt, 0});
    for (int i = 0; i < 7; ++i) (void)dresser::worn(entity(2));
    check("worn: somebody else is said once, with the number", times(g_log, "what somebody else wears could not be read") == 1 && has(g_log, "700 pieces, more than there can be; at +0x160: 0x"), g_log);
    w->people[2].worn.resize(5, {kShirt, 0});
    w->people[1].worn.resize(600, {kShirt, 0});
    check("worn: twice not readable", !dresser::worn(host::me()) && !dresser::worn(host::me()) && dresser::readable());
    check("worn: three times, then it rests", !dresser::worn(host::me()) && !dresser::readable() && dresser::ready());
    w->people[1].worn = {{kShirt, 0}};
    check("worn: the log says where it stopped", times(g_log, "three times in a row - not asked again until the next load: the record 0x") == 1 && has(g_log, "600 pieces, more than there can be; at +0x160: 0x"), g_log);
    check("worn: until the next load", !dresser::worn(host::me()) && dresser::worn(entity(2)));
    w->loading = true, run(100), w->loading = false, run(100);
    check("worn: then again", dresser::worn(host::me()) && dresser::readable());
    for (const int i : {1, 2}) {  // you, somebody else
        put(w->bodies + i * kBodySize, 0x9C, 0u);
        check("worn: a body that is being removed has no number, and 0 is not looked up", !dresser::worn(entity(i)) && !w->zeroAsked && dresser::ready(), std::to_string(w->zeroAsked));
        put(w->bodies + i * kBodySize, 0x9C, static_cast<uint32_t>(0x40000 + i));
        check("worn: with its number it is read again", dresser::worn(entity(i)).has_value());
    }

    for (const bool othersFirst : {false, true}) {  // the line about you is not spent on somebody else, nor the other way round
        ready(), w->spoilt = true;
        for (int i = 0; i < 4; ++i) {
            const auto one = dresser::worn(othersFirst == (i % 2 == 0) ? entity(2) : host::me());
            check("left out: the others are read", one && one->size() == (othersFirst == (i % 2 == 0) ? 4u : 6u));
        }
        check(std::string("left out: said once for you and once for somebody else, ") + (othersFirst ? "they first" : "you first"),
              times(g_log, "what you wear was read without some of it: 1 left out: ") == 1 && times(g_log, "what somebody else wears was read without some of it: 1 left out: ") == 1, g_log);
    }
    ready();

    const auto body = game::bodyOf(host::me());
    const auto key = game::keyOf(*body, kUniShirt, 3);
    check("key: goods, variant, all levels of detail", key && key->id == kUniShirt && key->second == 3 && key->third == 0xFF0F0000u);
    check("key: not for this body", !game::keyOf(*body, kWomanOnly, 0) && !game::keyOf(*body, 0x9999, 0) && !game::keyOf(*body, 0, 0) && game::keyOf(*game::bodyOf(entity(2)), kWomanOnly, 0));
    check("key: a kit is only known while somebody wears it", !game::keyOf(*body, kKitVest, 0));
    const auto look = game::keyOfLook(kPolice, 1);
    check("look: its key", look && look->id == 0x77000B01u && !game::keyOfLook(0x1234, 0) && !game::keyOfLook(0, 0));
    check("look: counted until the first one comes again", dresser::looks(kPolice) == 2 && dresser::looks(kPilot) == 1 && dresser::looks(0x1234) == 0);
    put(modelOf(kPolice)->record, 0x21C, uint32_t{0});
    check("look: not without the model's own number", !game::keyOfLook(kPolice, 0));
    put(modelOf(kPolice)->record, 0x21C, uint32_t{0xF11E0099});
    check("look: and not with another one", !game::keyOfLook(kPolice, 0));
}

// ---- Uniforms ---------------------------------------------------------------------------------------------------------------
bool clean() { return w->hooksEmpty && w->floatsZero && w->aligned && w->rightBody && w->keysWhole && w->hookRight; }

void scan() {
    anew();
    const unsigned before = dresser::version();
    run(50);
    check("scan: nothing yet", dresser::uniforms().empty());
    run(400);
    check("scan: the known areas in nine ticks", dresser::uniforms().size() == 4 && dresser::version() != before, num(static_cast<int64_t>(dresser::uniforms().size())));
    const unsigned first = dresser::version();
    run(15000);
    check("scan: then all others", dresser::uniforms().size() == 5 && dresser::version() != first && has(g_log, "5 uniforms in this game, 1 of them in areas we did not know"), g_log);
    const int calls = g_calls;
    g_counting = false, run(500), g_counting = true;
    check("scan: and never again", g_calls == calls, num(g_calls - calls));
    check("scan: by name", dresser::uniforms()[0].name == "Police officer (man)" && dresser::uniforms()[1].name == "Police officer (woman)" && dresser::uniforms()[2].name == "SWAT, armoured (man)" &&
                               dresser::uniformOf(kNavy) && dresser::uniformOf(kNavy)->job == Job::military && !dresser::uniformOf(kJason));
}
void clothesOnly() {
    ready();
    you().heading = 0;
    Answer a = dresser::wearClothes(kPolice, 0, "Police officer");
    check("clothes: it says what comes", a.outcome == Outcome::waiting && a.text == "Uniforms: Police officer - loading...", a.text);
    check("clothes: the hidden person three metres behind you", std::fabs(w->madeAt.y - 197.f) < .01f && std::fabs(w->madeAt.x - 100.f) < .01f);
    a = dresser::wearClothes(kSwat, 0, "SWAT");
    check("clothes: one thing at a time", a.outcome == Outcome::busy && a.text == "Uniforms: still busy - a moment" && dresser::takeOff(kShirt).outcome == Outcome::busy);
    run(400);
    check("clothes: nobody sees him, nothing touches him", hidden() == 1 && w->people[8].unseen && !w->people[8].solid && w->people[8].still && w->people[8].unhurt && w->people[8].deaf && w->people[8].ours);
    check("clothes: a reload would know him", dresser::helpers().size() == 1 && dresser::helpers()[0].valid());
    whole();
    check("clothes: on, and only them", clothes(you()) == std::set<uint32_t>{kUniShirt, kUniTrousers, kUniBoots, kUniBelt, kUniBadge, kUniHat, kKitVest}, shownSet(clothes(you())));
    check("clothes: your face stays", wears(you(), kFaceA) && !wears(you(), kFaceB) && wears(you(), kHairA));
    check("clothes: with their variants", std::count(you().worn.begin(), you().worn.end(), std::make_pair(uint32_t{kUniShirt}, 3u)) == 1 && std::count(you().worn.begin(), you().worn.end(), std::make_pair(uint32_t{kUniBadge}, 7u)) == 1);
    check("clothes: said once", g_notes == "Uniforms: Police officer on\n", g_notes);
    check("clothes: nobody is left", !hidden() && w->deleted == 1 && w->spawned == 1);
    check("clothes: the look was built anew, with the right names", w->builds == 1 && !w->given && clean());
    check("clothes: the log has the numbers", has(g_log, "8 parts, 7 pieces, of them for your body 7") && has(g_log, "7 of 7 pieces on, old ones off 5"), g_log);
    const auto on = dresser::uniformOn();
    check("clothes: known afterwards", on && on->key == kPolice && !on->whole && on->job == Job::police && on->name == "Police officer");
    check("clothes: your own ones are remembered", dresser::ownClothes(kJason) && dresser::ownClothes(kJason)->size() == 5);
    w->lookFetches = 0, run(9000);
    check("clothes: the kit's look is asked for every 3 s", w->lookFetches >= 3 && w->lookFetches <= 4, num(w->lookFetches));

    check("clothes: and for mods", dresser::jobOf(host::me(), {}) == "police");

    // Another uniform over it: your own clothes stay the remembered ones.
    g_notes.clear();
    dresser::wearClothes(kSwat, 9, "SWAT"), whole();
    check("clothes: a second uniform", clothes(you()).count(kSwatVest) && clothes(you()).count(kSwatHelmet) && !clothes(you()).count(kUniHat) && clothes(you()).count(kUniTrousers), shownSet(clothes(you())));
    check("clothes: what it does not cover stays", clothes(you()).count(kUniShirt) && clothes(you()).count(kUniBoots) && !clothes(you()).count(kUniBadge));
    check("clothes: a look that does not exist is the last one", dresser::uniformOn() && dresser::uniformOn()->look == 0);
    a = dresser::ownLook();
    check("own: it says so", a.outcome == Outcome::waiting && has(a.text, "back to your own look"), a.text);
    whole();
    check("own: exactly what you wore before", clothes(you()) == kOwnClothes, shownSet(clothes(you())));
    check("own: with the variants", std::count(you().worn.begin(), you().worn.end(), std::make_pair(uint32_t{kShirt}, 5u)) == 1);
    check("own: no uniform any more", !dresser::uniformOn() && dresser::ours().empty() && dresser::jobOf(host::me(), {}).empty() && clean() && !hidden());

    // The other look of the same model, and a uniform for women only partly for you.
    dresser::wearClothes(kPolice, 1, "Police officer"), whole();
    check("clothes: the second look", std::count(you().worn.begin(), you().worn.end(), std::make_pair(uint32_t{kUniShirt}, 4u)) == 1 && dresser::uniformOn()->look == 1 && wears(you(), kCap));
    dresser::ownLook(), whole(), g_notes.clear();
    dresser::wearClothes(kPoliceWoman, 0, "Police officer (woman)"), whole();
    check("clothes: some pieces are not for you", has(g_notes, "Police officer (woman) on, 1 piece(s) have no version for you") && !wears(you(), kWomanOnly), g_notes);
}
void wholeLook() {
    ready();
    const Answer a = dresser::wearLook(kSwat, 0, "SWAT");
    check("look: on its way", a.outcome == Outcome::waiting && !w->spawned);
    run(700);
    check("look: as soon as its files are there", !dresser::busy() && you().worn == modelOf(kSwat)->looks[0]);
    check("look: known afterwards, with your old clothes", dresser::uniformOn() && dresser::uniformOn()->whole && dresser::ownClothes(kJason)->size() == 5 && g_notes == "Uniforms: SWAT on\n", g_notes);
    dresser::ownLook(), whole();
    check("look: your own face and clothes are back", wears(you(), kFaceA) && !wears(you(), kFaceB) && clothes(you()) == kOwnClothes && !dresser::uniformOn(), shownSet(clothes(you())));
    const Answer woman = dresser::wearLook(kPoliceWoman, 0, "Police officer (woman)");
    check("look: only for a body of its kind", woman.outcome == Outcome::refused && has(woman.text, "try one marked (man)") && !dresser::busy(), woman.text);
    check("look: a model the game does not have", dresser::wearLook(0x999, 0, "Nobody").outcome == Outcome::unreadable);
    you().worn.push_back({kSwatHelmet, 0}), dresser::takeOff(kSwatHelmet), dresser::wearLook(kSwat, 0, "SWAT", true), whole(), run(3000);
    check("look: a piece that came off just before stays with the look", wears(you(), kSwatHelmet));
    dresser::ownLook(), whole();
    w->lookFiles = false, w->files.clear(), g_notes.clear();
    dresser::wearLook(kPolice, 0, "Police");
    run(9900);
    check("look: ten seconds for its files", dresser::busy());
    run(300);
    check("look: then it says why", !dresser::busy() && g_notes == "Uniforms: the look did not go on (its files did not load)\n", g_notes);
    w->lookFiles = true, w->lookTaken = false, g_notes.clear();
    dresser::wearLook(kPolice, 0, "Police"), whole();
    check("look: the game did not take it", g_notes == "Uniforms: the look did not go on (the game did not take it)\n" && !dresser::uniformOn(), g_notes);
    check("look: everything as the game wants it", clean());

    // Skin is hidden while the game builds a look, so it is built anew when a piece of it comes off, as with any other clothes.
    ready(), dresser::wearLook(kSwat, 0, "SWAT"), whole();
    int builds = w->builds;
    dresser::takeOff(kSwatVest), run(4000);
    check("look: a piece of it comes off, the look is built anew", w->builds == builds + 1 && !wears(you(), kSwatVest) && wears(you(), kFaceB) && dresser::uniformOn(), num(w->builds - builds));
    dresser::wearPiece(one(kUniShirt)), whole(), builds = w->builds, dresser::takeOffOurs(), run(4000);
    check("look: the same for one that was put on over it", w->builds == builds + 1 && !wears(you(), kUniShirt) && wears(you(), kSwatHelmet), num(w->builds - builds));
}
void singlePieces() {
    ready();
    Answer a = dresser::wearPiece(one(kJacket));
    check("piece: on its way", a.outcome == Outcome::waiting && a.text == "Uniforms: piece 9 - loading...", a.text);
    whole();
    check("piece: on, over what you wear", wears(you(), kJacket) && clothes(you()).size() == 6 && dresser::ours().size() == 1 && g_notes == "Uniforms: piece 9 on\n", g_notes);
    g_notes.clear();
    dresser::wearPiece(one(kKitVest, kPolice)), whole();
    check("piece: one of a kit, its model's look first", wears(you(), kKitVest) && dresser::ours().size() == 2 && !w->spawned, g_notes);
    w->lookFetches = 0, run(6100);
    check("piece: its kit is held", w->lookFetches >= 2);
    a = dresser::takeOffOurs();
    check("piece: all of them off", a.outcome == Outcome::done && a.amount == 2 && a.text == "Uniforms: 2 piece(s) taken off" && clothes(you()) == kOwnClothes && dresser::ours().empty(), a.text);
    run(400);
    check("piece: one build for both", w->builds == 1, num(w->builds));
    check("piece: none left to take off", dresser::takeOffOurs().outcome == Outcome::nothing);

    g_notes.clear(), dresser::wearPiece(one(kWomanOnly)), whole();
    check("piece: not for this body", g_notes == "Uniforms: piece 106 - the game has no such piece for this body\n", g_notes);
    run(6000), g_notes.clear(), dresser::wearPiece(one(kKitVest, 0x999));
    uint64_t t = g_ms;
    whole();
    check("piece: its kit does not load", has(g_notes, "its NPC kit did not load") && g_ms - t >= 6000 && g_ms - t <= 6200, g_notes + num(static_cast<int64_t>(g_ms - t)));
    w->noFiles = {kNavyJacket}, w->notTaken = {kSwatVest}, g_notes.clear();
    dresser::wearPiece(one(kNavyJacket)), t = g_ms, whole();
    check("piece: six seconds for its files", has(g_notes, "did not load within 6 s") && g_ms - t >= 6000 && g_ms - t <= 6200, g_notes);
    dresser::wearPiece(one(kSwatVest)), whole();
    check("piece: refused", has(g_notes, "the game refused piece 108") && dresser::ours().empty(), g_notes);
    w->noFiles.clear(), w->notTaken.clear(), w->order.clear();
    check("piece: a list", dresser::wearPieces({one(kJacket), one(kSwatHelmet)}, true).ok() && dresser::wearPieces({}).outcome == Outcome::nothing);
    whole();
    check("piece: one after the other", w->order == std::vector<uint32_t>{kJacket, kSwatHelmet} && dresser::ours().size() == 2);

    // Over a uniform: they go on again after it.
    dresser::takeOffOurs(), run(2000), w->order.clear();
    dresser::wearPiece(one(kSwatHelmet), true), whole();
    dresser::wearClothes(kPolice, 0, "Police", true), whole();
    check("piece: again after a uniform", !w->order.empty() && w->order.back() == kSwatHelmet && wears(you(), kSwatHelmet) && dresser::ours().size() == 1 && dresser::uniformOn(), shownSet(clothes(you())));
    dresser::takeOff(kUniShirt);
    run(2000);
    check("off: one piece", !wears(you(), kUniShirt) && dresser::uniformOn());

    // One of them does not: it is not on, so it is not in the list, its kit is not held and no load brings it back.
    const auto lost = [](const std::function<Answer()>& over) {
        ready(), g_keep = true, dresser::wearPieces({one(kKitVest, kPolice), one(kSwatHelmet)}, true), whole();
        w->noFiles = {kKitVest}, w->files.clear();
        over(), whole(), run(4000);
    };
    lost([] { return dresser::wearClothes(kNavy, 0, "Navy"); });
    check("again: a piece that does not come is not in the list", !wears(you(), kKitVest) && dresser::ours().size() == 1 && dresser::ours()[0].goods == kSwatHelmet && dresser::uniformOn(), shownSet(clothes(you())));
    const uint64_t known = w->kits[kPolice];
    run(10000);
    check("again: its kit is not held", w->kits[kPolice] == known);
    w->noFiles.clear(), w->order.clear();
    w->loading = true, w->playing = false, run(1000), you().worn = {{kFaceA, 0}, {kShirt, 5}, {kTrousers, 0}}, w->loading = false, w->playing = true, run(6000), whole(), run(100), whole();
    check("again: a load does not bring it", wears(you(), kSwatHelmet) && wears(you(), kNavyJacket) && !std::count(w->order.begin(), w->order.end(), uint32_t{kKitVest}), shownSet(clothes(you())));
    lost([] { return dresser::wearLook(kSwat, 0, "SWAT"); });
    check("again: the same after a whole look", !wears(you(), kKitVest) && dresser::ours().size() == 1 && dresser::uniformOn(), shownSet(clothes(you())));
    a = dresser::takeOffOurs();
    check("again: so it is not counted when all come off", a.amount == 1, a.text);
    ready(), dresser::wearPieces({one(kSwatHelmet), one(kWatch)}, true), whole(), w->noFiles = {kSwatHelmet, kWatch}, w->files.clear();
    dresser::wearClothes(kNavy, 0, "Navy"), whole();
    check("again: one that was on all the time stays in the list", wears(you(), kSwatHelmet) && dresser::ours().size() == 2);
    const auto waiting = [] {  // the vest is off, and on its way back
        ready(), g_keep = true, dresser::wearPiece(one(kKitVest, kPolice), true), whole(), w->noFiles = {kKitVest}, w->files.clear();
        dresser::wearClothes(kNavy, 0, "Navy"), run(60000, [] { return dresser::uniformOn().has_value(); }), run(500);
    };
    waiting();
    check("again: until it is on it is not in the list either", dresser::busy() && dresser::ours().empty());
    w->loading = true, w->playing = false, run(1000), you().worn = {{kFaceA, 0}, {kShirt, 5}, {kTrousers, 0}}, w->loading = false, w->playing = true, w->noFiles.clear(), run(6000), whole(), run(100), whole();
    check("again: a load meanwhile brings both", wears(you(), kNavyJacket) && wears(you(), kKitVest) && dresser::ours().size() == 1, shownSet(clothes(you())));
    waiting(), w->noFiles.clear(), w->you = 2, w->who = 1, run(7000), whole(), run(100), whole();
    check("again: somebody else gets both", wears(you(), kNavyJacket) && wears(you(), kKitVest) && dresser::ours().size() == 1, shownSet(clothes(you())));
    w->you = 1, w->who = 0, run(100);
    check("again: the one who was left has no vest, and none in the list", !wears(you(), kKitVest) && dresser::ours().empty() && dresser::uniformOn());
    ready(), dresser::wearPiece(one(kSwatHelmet), true), whole(), dresser::wearSet(evening(), "Evening"), run(60000, [] { return !wears(you(), kSwatHelmet); });
    check("again: a set took it off", dresser::busy() && dresser::ours().empty());
    ready();
    check("piece: everything as the game wants it", clean());
}
void sets() {
    ready();
    dresser::wearClothes(kPolice, 0, "Police", true), whole();
    dresser::wearPiece(one(kSwatHelmet), true), whole();
    std::vector<Piece> set;
    for (const uint32_t goods : {uint32_t{kSwatHelmet}, uint32_t{kNavyJacket}, uint32_t{kNavyTrousers}}) set.push_back(dresser::pieceOf(goods, 0, kGoods.at(goods).category));
    const Answer a = dresser::wearSet(set, "Evening");
    check("set: on its way", a.outcome == Outcome::waiting);
    check("set: a second one waits", dresser::wearSet(set, "Evening").text == "Sets: still busy with clothes - a moment");
    whole();
    check("set: exactly these", clothes(you()) == std::set<uint32_t>{kSwatHelmet, kNavyJacket, kNavyTrousers}, shownSet(clothes(you())));
    check("set: the uniform is forgotten, a piece that is in it stays yours", !dresser::uniformOn() && dresser::ours().size() == 1);
    dresser::wearClothes(kPolice, 0, "Police", true), whole(), dresser::ownLook(), whole();
    check("set: your own clothes are still those from before it", clothes(you()) == kOwnClothes, shownSet(clothes(you())));
    check("set: nothing in it", dresser::wearSet({dresser::pieceOf(kFaceB, 0, kHead)}, "Empty").outcome == Outcome::nothing);

    // One piece does not load: what covers its place stays on.
    dresser::ownLook(), whole();
    w->noFiles = {kNavyTrousers}, w->files.clear();
    const uint64_t t = g_ms;
    dresser::wearSet(set, "Evening"), whole();
    check("set: nine seconds, then with what is there", g_ms - t >= 9000 && g_ms - t < 12500 && wears(you(), kNavyJacket) && wears(you(), kTrousers) && !wears(you(), kShirt) && !wears(you(), kCap), shownSet(clothes(you())));
    w->noFiles = {kSwatHelmet, kNavyJacket, kNavyTrousers}, w->files.clear(), g_log.clear();
    const auto before = clothes(you());
    dresser::ownLook(), whole();
    w->files.clear(), dresser::wearSet(set, "Evening"), whole();
    check("set: nothing loads, nothing comes off", has(g_notes, "no piece of Evening went on") && clothes(you()) == kOwnClothes && !before.empty(), shownSet(clothes(you())));
}
void comesBack() {
    ready();
    w->comesBack = 3, w->backGoods = kShirt;  // the build brings the T-shirt back
    dresser::wearClothes(kPolice, 0, "Police"), whole();
    check("back: taken off again", !wears(you(), kShirt) && has(g_log, "still on after the look was built, taken off again: 0x00000004"), g_log);
    ready();
    w->comesBack = 1000, w->backGoods = kShirt;
    const auto stubborn = [] { if (!wears(you(), kShirt)) you().worn.push_back({kShirt, 0}); };
    dresser::wearClothes(kPolice, 0, "Police");
    for (int i = 0; i < 400 && dresser::busy(); ++i) {
        run(50);
        if (w->builds) stubborn();
    }
    check("back: five times, then the log says so", times(g_log, "taken off again") == 5 && has(g_log, "the game keeps these pieces on: 0x00000004") && !dresser::busy(), num(times(g_log, "taken off again")));
    check("back: the uniform is on all the same", dresser::uniformOn() && g_notes == "Uniforms: Police on\n", g_notes);
}
using Outfit = std::set<std::pair<uint32_t, uint32_t>>;  // goods and variant, the person as well
Outfit all() { return {you().worn.begin(), you().worn.end()}; }
std::string written(const Outfit& worn) {
    std::string t;
    for (const auto& [goods, variant] : worn) t += num(goods) + (variant ? ":" + num(variant) : "") + " ";
    return t;
}
void back() { dresser::ownLook(), whole(), run(4000); }
void comesBackLate() {  // the game brings a piece back some time after the build, also when the job has said "on" already
    for (const uint64_t late : {300, 800, 1100, 1600, 2100}) {
        ready(), dresser::wearClothes(kPolice, 0, "Police");
        run(60000, [] { return w->builds == 1; }), run(late), you().worn.push_back({kShirt, 5});
        whole(), run(4000);
        check("back: " + num(static_cast<int64_t>(late)) + " ms after the build", !wears(you(), kShirt) && dresser::uniformOn(), g_log);
    }
    ready(), dresser::wearClothes(kPolice, 0, "Police"), whole(), run(4000), you().worn.push_back({kShirt, 5}), run(4000);
    check("back: later it is you who puts it on", wears(you(), kShirt));
    ready(), dresser::wearClothes(kPolice, 0, "Police");
    run(60000, [] { return w->builds == 1; }), you().worn.push_back({kShirt, 5}), w->blindFrom = w->blindTo = w->readings + 1;
    whole(), run(4000);
    check("back: one look at it that fails is no clean one", !wears(you(), kShirt) && w->readings > w->blindTo, g_log);

    // The game does not let go of the uniform's shirt: that is not yours now.
    ready();
    const Outfit own = all();
    dresser::wearClothes(kPolice, 0, "Police"), whole(), run(4000), dresser::ownLook();
    const int builds = w->builds;
    for (int i = 0; i < 400; ++i) {
        run(50);
        if (w->builds > builds && !wears(you(), kUniShirt)) you().worn.push_back({kUniShirt, 3});
    }
    check("back: the game keeps a piece of the uniform", wears(you(), kUniShirt) && has(g_log, "the game keeps these pieces on: 0x00000064") && !dresser::busy());
    dresser::wearClothes(kSwat, 0, "SWAT"), whole(), back();
    check("back: it never counts as yours", all() == own, written(all()));
}
void face() {  // a whole look brings another head, and whatever goes over it leaves that where it is
    ready();
    const Outfit own = all();
    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearClothes(kPolice, 0, "Police"), whole();
    check("face: clothes over a whole look leave the head", wears(you(), kFaceB) && !wears(you(), kFaceA) && dresser::uniformOn() && !dresser::uniformOn()->whole);
    back();
    check("face: whole look, clothes, back", all() == own && !dresser::uniformOn(), written(all()));
    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearSet(evening(), "Evening"), whole(), back();
    check("face: whole look, set, back", all() == own, written(all()));

    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearClothes(kPolice, 0, "Police"), whole();
    w->you = 2, w->who = 1, run(1000), w->you = 1, w->who = 0, run(1000), back();
    check("face: also when you were somebody else in between", all() == own, written(all()));

    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearClothes(kPolice, 0, "Police"), whole();
    w->lookFiles = false, w->files.clear(), g_notes.clear(), back();
    check("face: its files do not come", wears(you(), kFaceB) && has(g_notes, "its files did not load") && dresser::uniformOn(), g_notes);
    w->lookFiles = true, back();
    check("face: and the next time they do", all() == own, written(all()));

    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearClothes(kPolice, 0, "Police"), whole();
    put(modelOf(kJason)->record, 0x21C, uint32_t{0}), back();
    check("face: it cannot be read, the clothes come all the same", wears(you(), kFaceB) && clothes(you()) == kOwnClothes, written(all()));
    put(modelOf(kJason)->record, 0x21C, 0xF11E0001u), back();
    check("face: and is not forgotten", all() == own, written(all()));

    // Your own look is on, your own clothes do not load: what you wear then is not yours either.
    dresser::wearLook(kSwat, 0, "SWAT"), whole(), w->noFiles = {kShirt, kTrousers, kTrainers, kWatch, kCap}, w->files.clear(), dresser::ownLook(), whole();
    w->noFiles.clear(), you().worn.push_back({kJacket, 0}), dresser::wearClothes(kPolice, 0, "Police"), whole(), back();
    check("face: your clothes do not load, and are not forgotten", all() == own, written(all()));
}
void wardrobeOff(std::initializer_list<uint32_t> goods) {  // you take these off at a wardrobe of the game
    for (const uint32_t one : goods) you().worn.erase(std::remove_if(you().worn.begin(), you().worn.end(), [one](const auto& p) { return p.first == one; }), you().worn.end());
}
void ownNote() {  // what "your own look" is: what you wore last without anything from here
    const auto navy = [] { dresser::wearClothes(kNavy, 0, "Navy"), whole(); };
    const auto without = [](Outfit all, std::initializer_list<uint32_t> goods) {
        for (auto it = all.begin(); it != all.end();) it = std::count(goods.begin(), goods.end(), it->first) ? all.erase(it) : std::next(it);
        return all;
    };
    for (const uint64_t later : {50, 1000, 4000}) {
        ready();
        const Outfit own = all();
        navy(), dresser::ownLook(), whole(), run(later), wardrobeOff({kCap}), run(1000), navy(), back();
        check("note: a cap you took off yourself " + num(static_cast<int64_t>(later)) + " ms later stays off", all() == without(own, {kCap}), written(all()));
        wardrobeOff({kShirt, kTrousers, kTrainers, kWatch}), navy(), back();
        check("note: also when it was all you had on", all() == Outfit{{kFaceA, 0}, {kHairA, 0}}, written(all()));
    }
    ready();
    const Outfit own = all();
    dresser::takeOff(kCap), run(4000), navy(), back();
    check("note: one taken off from here comes back", all() == own, written(all()));
    dresser::takeOff(kCap), run(4000), wardrobeOff({kTrainers}), navy(), back();
    check("note: one from here, one by you", all() == without(own, {kTrainers}), written(all()));

    // The game takes your shirt away for the one you try on.
    ready(), dresser::wearPiece(one(kUniShirt), true), run(100), whole(), wardrobeOff({kShirt}), dresser::takeOffOurs(), run(4000);
    check("note: the shirt is gone", clothes(you()) == std::set<uint32_t>{kTrousers, kTrainers, kCap, kWatch}, shownSet(clothes(you())));
    dresser::noteOwn(), run(1000), navy(), back();
    check("note: it is yours all the same", all() == own, written(all()));

    ready(), navy(), w->noFiles = {kTrousers}, w->files.clear(), dresser::ownLook(), whole(), run(4000), w->noFiles.clear();
    check("note: your trousers did not come", !wears(you(), kTrousers));
    wardrobeOff({kCap}), navy(), back();
    check("note: they are still yours, the cap is not", all() == without(own, {kCap}), written(all()));
    you().worn = {{kFaceA, 0}, {kHairA, 0}, {kJacket, 0}, {kTrousers, 2}}, navy(), back();
    check("note: other clothes from a wardrobe are yours", all() == Outfit{{kFaceA, 0}, {kHairA, 0}, {kJacket, 0}, {kTrousers, 2}}, written(all()));

    // A look at what is missing that fails is made again, and until then nothing gets lost.
    ready(), dresser::takeOff(kCap), w->blindFrom = w->readings + 1, w->blindTo = w->readings + 2, run(100), navy(), back();
    check("note: not looked at yet, so nothing is lost", all() == own, written(all()));

    // You wear no clothes.
    const std::vector<std::pair<uint32_t, uint32_t>> bare = {{kFaceA, 0}, {kHairA, 0}};
    const Outfit nothing = {bare.begin(), bare.end()};
    ready(), you().worn = bare, navy(), back();
    check("bare: one uniform and back", all() == nothing && !dresser::uniformOn(), written(all()));
    ready(), you().worn = bare, dresser::wearClothes(kPolice, 0, "Police"), whole(), dresser::wearClothes(kSwat, 0, "SWAT"), whole();
    check("bare: the first of two uniforms is not taken for yours", dresser::ownClothes(kJason) && dresser::ownClothes(kJason)->empty());
    back();
    check("bare: two uniforms and back", all() == nothing && !dresser::uniformOn(), written(all()));
    dresser::wearLook(kSwat, 0, "SWAT"), whole(), dresser::wearPiece(one(kJacket), true), whole(), back();
    check("bare: a whole look, a piece and back", all() == nothing, written(all()));
    ready(), you().worn.clear(), dresser::wearClothes(kPolice, 0, "Police"), whole(), dresser::wearClothes(kSwat, 0, "SWAT"), whole();
    check("bare: without even a head nothing is known", !dresser::ownClothes(kJason));
    back();
    check("bare: that gives your character's own look", all() == Outfit(modelOf(kJason)->looks[0].begin(), modelOf(kJason)->looks[0].end()) && !dresser::uniformOn(), written(all()));
}
// Pieces of a set that the game does not know, because nobody of their model has been about: their look is asked for first.
void setsLater() {
    const std::set<uint32_t> uniform = {kUniShirt, kUniTrousers, kUniBoots, kUniBelt, kUniBadge, kUniHat, kKitVest};
    const auto inUniform = [] {
        dresser::wearClothes(kPolice, 0, "Police", true), whole(), run(4000);
        return dresser::clothesOf(*dresser::worn(host::me()));
    };
    const auto asked = [](uint64_t model) { return static_cast<int>(std::count(w->looksAsked.begin(), w->looksAsked.end(), model)); };
    const auto put = [](const std::vector<Piece>& set) {
        w->looksAsked.clear(), g_notes.clear(), g_log.clear();
        const uint64_t from = g_ms;
        dresser::wearSet(set, "set 1"), whole(200000);
        return g_ms - from;
    };
    for (const uint64_t later : {6000, 20000}) {
        ready();
        const std::vector<Piece> set = inUniform();
        dresser::ownLook(), whole(), run(later);
        const uint64_t took = put(set);
        check("later: all of it " + num(static_cast<int64_t>(later)) + " ms after your own look", set.size() == 7 && clothes(you()) == uniform && g_notes.empty(), shownSet(clothes(you())) + g_notes);
        check("later: only the look it came from was asked for", asked(kPolice) && !asked(kSwat) && !asked(kNavy) && !asked(kPoliceWoman) && took < 4000, num(static_cast<int64_t>(took)));
    }
    ready();
    const std::vector<Piece> set = inUniform();
    check("later: a file can keep whose look it was", dresser::modelWith(kKitVest) == kPolice && !dresser::modelWith(kJacket));

    // The next session, with what the file kept.
    ready(), run(20000), dresser::noteModelWith(kKitVest, kPolice), dresser::noteModelWith(kKitVest, kSwat), dresser::noteModelWith(0, kSwat), dresser::noteModelWith(kJacket, 0);
    check("next: what was noted first stays, and nothing counts for nothing", dresser::modelWith(kKitVest) == kPolice && !dresser::modelWith(0) && !dresser::modelWith(kJacket));
    w->kitsTake = 2000;
    uint64_t took = put(set);
    check("next: all of it, from the noted look", clothes(you()) == uniform && g_notes.empty() && !asked(kSwat) && took < 6000, shownSet(clothes(you())) + g_notes);
    w->kits[kPolice] = 0, w->looksAsked.clear(), run(7000);
    check("next: and its look is held", asked(kPolice) >= 2);

    // A set of an older version: nobody knows whose the vest is.
    for (const uint64_t takes : {0, 300, 450}) {  // the game knows its pieces at once, with the files, a little after them
        ready(), run(20000), w->kitsTake = takes, took = put(set);
        check("old set: all of it, " + num(static_cast<int64_t>(takes)) + " ms", clothes(you()) == uniform && took < 5000, shownSet(clothes(you())) + num(static_cast<int64_t>(took)));
        check("old set: it is told, and how it ended", g_notes == "Sets: set 1 - looking for 1 piece(s) of a uniform, this can take up to a minute\nSets: set 1 on\n", g_notes);
        check("old set: whose it is is known now", dresser::modelWith(kKitVest) == kPolice && clean());
    }
    w->looksAsked.clear(), run(10000);
    check("old set: and held", asked(kPolice) >= 3 && !asked(kSwat));
    dresser::ownLook(), whole(), run(20000), took = put(set);
    check("old set: the second time without a search", clothes(you()) == uniform && g_notes.empty() && !asked(kSwat) && took < 5000, g_notes);
    ready(), run(20000), w->kitsTake = 300, dresser::noteModelWith(kKitVest, kNavy), took = put(set);
    check("old set: the file names a wrong look: the right one is found", clothes(you()) == uniform && dresser::modelWith(kKitVest) == kPolice && took > 6000 && took < 12000, shownSet(clothes(you())) + num(static_cast<int64_t>(took)));
    w->you = 2, w->who = 1, run(20000), w->looksAsked.clear(), took = put(set);
    check("old set: a woman's body, its own uniforms first", !dresser::busy() && wears(you(), kKitVest) && w->looksAsked.front() == kPolice, shownSet(clothes(you())));
    ready(), w->you = 2, w->who = 1, run(20000), w->kitsTake = 300, took = put(set);
    check("old set: all the others after them", wears(you(), kKitVest) && w->looksAsked.front() == kPoliceWoman && dresser::modelWith(kKitVest) == kPolice, shownSet(clothes(you())));
    ready(), dresser::startAnew(finder, [] { return g_ms; }), run(100), took = put(set);
    check("old set: in the first second of a session it waits for the list", clothes(you()) == uniform && dresser::modelWith(kKitVest) == kPolice, shownSet(clothes(you())));

    // Nobody has it, or nothing loads: it ends, says so, and does not search again and again.
    std::vector<Piece> strange = evening();
    strange.push_back(dresser::pieceOf(0xBAD, 0, cat("tshirts")));
    ready(), took = put(strange);
    check("nowhere: the rest goes on, your own stays in its place", wears(you(), kNavyTrousers) && wears(you(), kNavyJacket) && wears(you(), kShirt) && !wears(you(), kTrousers) && !wears(you(), kCap), shownSet(clothes(you())));
    check("nowhere: it is told", g_notes == "Sets: set 1 - looking for 1 piece(s) of a uniform, this can take up to a minute\nSets: set 1 on, 1 piece(s) could not be put on (try near a town)\n", g_notes);
    check("nowhere: every uniform was asked once", w->looksAsked.size() == 5 && std::set<uint64_t>(w->looksAsked.begin(), w->looksAsked.end()).size() == 5 && took < 8000 && times(g_log, "not found on 5 uniforms") == 1, g_log);
    took = put(strange);
    check("nowhere: not searched a second time, but told", w->looksAsked.empty() && took < 3000 && g_notes == "Sets: set 1 on, 1 piece(s) could not be put on (try near a town)\n", g_notes);
    w->loading = true, run(1000), w->loading = false, run(1000), put(strange);
    check("nowhere: after a load it is", w->looksAsked.size() == 5);
    ready(), w->lookFiles = false, w->kitsTake = 1000000, took = put(set);
    check("nowhere: looks that do not load have 1.5 s each", took >= 7500 && took < 11000 && !wears(you(), kKitVest) && wears(you(), kShirt) && has(g_notes, "set 1 on, 1 piece(s) could not be put on"), num(static_cast<int64_t>(took)) + g_notes);
    ready();
    for (uint32_t i = 0; i < 60; ++i) model(dresser::modelKey(dresser::modelName(dresser::candidate(10 * dresser::kPerArea + i))), 100 + i, i % 2, {{{kFaceB, 0}}});
    dresser::startAnew(finder, [] { return g_ms; });
    run(10000), w->lookFiles = false, w->kitsTake = 1000000, took = put(set);
    check("nowhere: 45 seconds at most", dresser::uniforms().size() == 65 && took >= 45000 && took < 50000 && times(g_log, "not found on") == 1, num(static_cast<int64_t>(dresser::uniforms().size())) + " " + num(static_cast<int64_t>(took)));
    w->lookFiles = true, w->files.clear(), w->kits.clear(), w->kitsTake = 300, put(set);
    check("nowhere: that was no answer, so the next time it is searched again", wears(you(), kKitVest) && g_notes.size(), g_notes);

    // Its files take longer than the game knows the piece by itself.
    ready(), run(20000), w->filesTake = 7500, dresser::noteModelWith(kKitVest, kPolice), took = put(set);
    check("slow: the look is held until the piece is on", wears(you(), kKitVest) && clothes(you()) == uniform && took < 12000, shownSet(clothes(you())) + num(static_cast<int64_t>(took)));

    // Your own clothes the same way, and a piece that is on you already is not looked for.
    ready(), you().worn.push_back({kKitVest, 0}), dresser::noteModelWith(kKitVest, kPolice);
    Outfit own = all();
    dresser::wearClothes(kNavy, 0, "Navy", true), whole(), run(20000), wardrobeOff({kKitVest}), g_notes.clear(), back();
    check("own: a piece of a uniform comes back with them", all() == own && g_notes.empty(), written(all()) + g_notes);
    ready(), you().worn.push_back({kKitVest, 0}), own = all(), dresser::wearClothes(kNavy, 0, "Navy", true), whole(), run(20000), wardrobeOff({kKitVest}), g_notes.clear(), back();
    check("own: also when nobody knows whose it is", all() == own && times(g_notes, "\n") == 2 && has(g_notes, "Uniforms: your own clothes on\n"), written(all()) + g_notes);
    ready(), you().worn = {{kFaceA, 0}, {kKitVest, 0}, {kTrousers, 0}}, own = all(), dresser::wearPiece(one(kSwatHelmet), true), whole(), run(20000), w->looksAsked.clear(), g_notes.clear(), back();
    check("own: what is still on is not looked for", all() == own && w->looksAsked.empty() && g_notes.empty(), written(all()) + g_notes);

    // Saved while a whole look is on: its pieces are its model's.
    ready(), dresser::wearLook(kPolice, 0, "Police", true), whole(), dresser::worn(host::me());
    check("whole: whose piece it is", dresser::modelWith(kKitVest) == kPolice && !dresser::modelWith(kJacket) && !dresser::modelWith(kShirt));
    dresser::ownLook(), whole(), run(20000), put(set);
    check("whole: and the set goes on later", clothes(you()) == uniform && g_notes.empty(), shownSet(clothes(you())));

    // A uniform: files that do not come are told as well.
    ready(), w->noFiles = {kUniBoots}, dresser::wearClothes(kPolice, 0, "Police"), whole();
    check("uniform: a piece whose files do not come is told", g_notes == "Uniforms: Police on, 1 piece(s) could not be put on (try near a town)\n" && dresser::uniformOn(), g_notes);
}
// Whose look a piece is, when looks load slowly, and what the file of the sets keeps of it. Each session is a new game with the same file.
void setsOrigins() {
    const vtest::TempFolder folder("vinco-sets");
    const std::filesystem::path file = folder.path() / "VINCO_Sets.ini";
    const std::vector<Piece> set = {dresser::pieceOf(kKitVest, 0, cat("vests")), dresser::pieceOf(kNavyTrousers, 0, cat("pants"))};
    const auto text = [&file] {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const auto keep = [&](uint64_t vestFrom) {  // a file of an earlier session
        vhgear::Set line;
        line.number = 1, line.model = kJason, line.weapons = {5};
        for (const Piece& p : set) line.clothes.push_back({p.goods, p.variant, p.category, p.goods == kKitVest ? vestFrom : 0});
        std::ofstream(file, std::ios::binary) << "# a note\n" << vhgear::writeSet(line) << "\n";
    };
    const auto inFile = [&file] {  // the vest's look, as the next session will read it
        vhgear::Set line;
        std::ifstream in(file, std::ios::binary);
        for (std::string one; std::getline(in, one);)
            if (vhgear::readSet(one, 5, line)) return line.clothes[0].from;
        return uint64_t{1};
    };
    int written = 0;
    const auto session = [&](const std::function<void()>& prepare = {}) {  // as extra_rows.inc: read, put on, and write when something was learned
        ready(), run(20000), w->kitsTake = 300, written = 0;
        if (prepare) prepare();
        vhgear::SavedSets sets(5);
        sets.read(file);
        w->looksAsked.clear(), g_notes.clear(), g_log.clear();
        const uint64_t from = g_ms;
        dresser::wearSet(sets[0].clothes, "set 1"), whole(200000);
        const uint64_t took = g_ms - from;
        if (sets.learned(0)) written = sets.write(file) ? 1 : -1;
        check("origins: once written there is nothing new", written < 0 || !sets.learned(0));
        return took;
    };
    const auto searched = [] { return has(g_notes, "looking for"); };

    // The file names a wrong look. The right one is found, and the file is told, although it knows no more origins than before.
    keep(kNavy);
    uint64_t took = session();
    check("origins: a wrong one in the file is found out", wears(you(), kKitVest) && searched() && took > 6000 && dresser::modelWith(kKitVest) == kPolice, num(static_cast<int64_t>(took)) + g_notes);
    check("origins: and the file has the right one from then on", written == 1 && inFile() == kPolice, text());
    const std::string right = text();
    took = session();
    check("origins: the next session is quick, without a search", wears(you(), kKitVest) && !searched() && took < 5000, num(static_cast<int64_t>(took)) + g_notes);
    check("origins: and has nothing to write", !written && text() == right && has(right, "|00000005 |"), right);

    // Another program holds the file: it stays as it is, and the next time the set goes on it is written.
    keep(kNavy), ready(), run(20000), w->kitsTake = 300;
    {
        vhgear::SavedSets sets(5);
        sets.read(file), dresser::wearSet(sets[0].clothes, "set 1"), whole(200000);
        const HANDLE held = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        check("origins: a file that is held is not lost", held != INVALID_HANDLE_VALUE && sets.learned(0) && !sets.write(file) && inFile() == kNavy);
        CloseHandle(held);
        check("origins: and is still to be written", sets.learned(0) && sets.write(file) && !sets.learned(0) && inFile() == kPolice);
        sets[1] = sets[0], sets[1].model = kLucia, sets[1].inFile.clear();
        check("origins: an empty place teaches nothing, one that was never written does", !sets.learned(2) && sets.learned(1));
        sets[0] = {};
        check("origins: a place that was emptied is not in the file", sets.write(file) && !has(text(), "\n1|") && has(text(), "\n2|") && !sets.learned(0), text());
    }

    // A line the reader refuses (damaged by hand, a place this version does not have) is not a line to throw away: the file is written whole,
    // and it stays in it as it is, until a set is saved at its place.
    {
        keep(kPolice);
        const std::string good = text();
        std::ofstream(file, std::ios::binary) << good << "3|not a model|x|\n9|0000000000000002|||\n";
        vhgear::SavedSets sets(5);
        sets.read(file);
        sets[1] = sets[0], sets[1].model = kLucia;
        check("refused lines: they stay when the file is written", sets[0].model == kJason && !sets[2].model && sets.write(file) && has(text(), "\n2|") &&
              has(text(), "\n3|not a model|x|\n") && has(text(), "\n9|0000000000000002|||\n"), text());
        vhgear::SavedSets next(5);
        next.read(file);
        next[2] = next[0];
        check("refused lines: a set saved at the place takes the line's place", next[1].model == kLucia && next.write(file) && !has(text(), "not a model") &&
              has(text(), "\n3|") && has(text(), "\n9|0000000000000002|||\n"), text());
    }

    // The right look loads slowly: it comes while another one has its turn, and is still the one that is noted.
    std::string wrong;
    for (uint64_t takes = 1550; takes <= 4000; takes += 50) {
        keep(0), session([takes] { w->lookTakes[kPolice] = takes; });
        if (wears(you(), kKitVest) && inFile() != kPolice) wrong += num(static_cast<int64_t>(takes)) + " ";
    }
    check("origins: a slow look is noted, not the one whose turn it is", wrong.empty(), wrong);
    keep(0), session([] { w->lookTakes[kPolice] = 1700; });
    check("origins: the vest is on then", wears(you(), kKitVest) && inFile() == kPolice, text());
    wrong.clear();
    for (uint64_t takes = 6500; takes <= 9500; takes += 50) {
        keep(kPolice), session([takes] { w->lookTakes[kPolice] = takes; });
        if (written || inFile() != kPolice) wrong += num(static_cast<int64_t>(takes)) + " ";
    }
    check("origins: a right one in the file is never overwritten because it was slow once", wrong.empty(), wrong);
    // The same when others have their turn before it: a woman's body, so the policewoman is the first one. She comes at once or not at all.
    for (const uint64_t first : {300, 1000000}) {
        wrong.clear();
        for (uint64_t takes = 5000; takes <= 12000; takes += 50) {
            keep(kPolice), session([=] { w->you = 2, w->who = 1, w->lookTakes[kPolice] = takes, w->lookTakes[kPoliceWoman] = first; });
            if (written || inFile() != kPolice || (takes <= 10000 && !wears(you(), kKitVest))) wrong += num(static_cast<int64_t>(takes)) + " ";
        }
        check("origins: nor when it has not had its turn yet, " + num(static_cast<int64_t>(first)) + " ms", wrong.empty(), wrong);
    }
    keep(kPolice), session([] { w->you = 2, w->who = 1, w->kitsTake = 6300, w->lookFiles = false; });
    check("origins: nor when nobody's files have come", wears(you(), kKitVest) && searched() && !written && inFile() == kPolice, text());
    keep(kNavy), session([] { w->kitsTake = 0; });
    check("origins: a wrong one whose look was in memory does not stay", wears(you(), kKitVest) && written == 1 && inFile() == kPolice, text());
    keep(0), session([] { w->you = 2, w->who = 1, w->lookTakes[kPoliceWoman] = 1550; });
    check("origins: a slow look that does not have the piece is not noted for it", wears(you(), kKitVest) && inFile() == kPolice, text());

    // A look that did not load, or could not be read, has not said that it does not have the piece.
    const auto again = [&set] {
        run(60000), w->looksAsked.clear(), g_notes.clear(), g_log.clear();
        dresser::wearSet(set, "set 1"), whole(200000);
    };
    ready(), run(20000), w->kitsTake = 300, w->lookTakes[kPolice] = 10000, again();
    check("silent: the first time the vest is missing, and that is told", !wears(you(), kKitVest) && has(g_notes, "1 piece(s) could not be put on") && has(g_log, "not found on 4 uniforms, 1 more did not load"), g_notes + g_log);
    again();
    check("silent: a minute later it goes on", wears(you(), kKitVest) && has(g_notes, "Sets: set 1 on\n") && dresser::modelWith(kKitVest) == kPolice, g_notes + g_log);
    check("silent: only the one that said nothing is asked again", std::set<uint64_t>(w->looksAsked.begin(), w->looksAsked.end()) == std::set<uint64_t>{kPolice}, num(static_cast<int64_t>(w->looksAsked.size())));
    ready(), run(20000), w->kitsTake = 450, w->lookTakes[kPolice] = 10000, again(), again();
    check("silent: also when the game knows the piece a moment after the files", wears(you(), kKitVest), g_notes + g_log);
    ready(), run(20000), w->kitsTake = 300, put(modelOf(kPolice)->record, 0x21C, uint32_t{0}), again();
    check("silent: a look that cannot be read says nothing either", !wears(you(), kKitVest) && has(g_log, "not found on 4 uniforms, 1 more did not load"), g_log);
    again();
    check("silent: as long as it cannot, nothing is searched for, but it is told", w->looksAsked.empty() && g_notes == "Sets: set 1 on, 1 piece(s) could not be put on (try near a town)\n", g_notes);
    put(modelOf(kPolice)->record, 0x21C, uint32_t{0xF11E0000u + 11}), again();
    check("silent: and once it can the vest goes on", wears(you(), kKitVest), g_notes + g_log);
}
// Two pieces of uniforms in a set, when the look noted for one of them is slow: what does the file say of both afterwards?
void originsOfTwo() {
    const vtest::TempFolder folder("vinco-sets");
    const std::filesystem::path file = folder.path() / "VINCO_Sets.ini";
    struct From {
        uint64_t vest, helmet;
        bool operator==(const From& o) const { return vest == o.vest && helmet == o.helmet; }
    };
    const auto keep = [&file](const From& from) {
        vhgear::Set line;
        line.number = 1, line.model = kJason, line.weapons = {5};
        line.clothes = {{kKitVest, 0, cat("vests"), from.vest}, {kSwatHelmet, 0, cat("helmets"), from.helmet}, {kNavyTrousers, 0, cat("pants"), 0}};
        std::ofstream(file, std::ios::binary) << vhgear::writeSet(line) << "\n";
    };
    const auto inFile = [&file] {
        vhgear::Set line;
        std::ifstream in(file, std::ios::binary);
        for (std::string one; std::getline(in, one);)
            if (vhgear::readSet(one, 5, line)) return From{line.clothes[0].from, line.clothes[1].from};
        return From{1, 1};
    };
    const auto session = [&file](const std::function<void()>& prepare) {
        ready(), run(20000), w->kitsTake = 300, prepare();
        vhgear::SavedSets sets(5);
        sets.read(file);
        w->looksAsked.clear(), g_notes.clear(), g_log.clear();
        dresser::wearSet(sets[0].clothes, "set 1"), whole(200000);
        if (sets.learned(0)) sets.write(file);
    };
    const auto both = [] { return wears(you(), kKitVest) && wears(you(), kSwatHelmet); };
    const auto asked = [](uint64_t model) { return static_cast<int>(std::count(w->looksAsked.begin(), w->looksAsked.end(), model)); };
    const auto ms = [](uint64_t v) { return num(static_cast<int64_t>(v)) + " "; };

    // The helmet belongs to two uniforms, the vest to one of them. Both looks are slow, that one a little less.
    std::string wrong;
    for (uint64_t first = 6000; first <= 7600; first += 400)
        for (const uint64_t later : {250, 400, 1000, 2500}) {
            keep({kNavy, kSwat}), session([=] {
                w->kitOf = {{kKitVest, {kNavy}}, {kSwatHelmet, {kSwat, kNavy}}};
                w->lookTakes = {{kNavy, first}, {kSwat, first + later}};
            });
            if (!both() || inFile().vest != kNavy || (inFile().helmet != kNavy && inFile().helmet != kSwat)) wrong += ms(first) + "+" + ms(later);
        }
    check("two: a piece of two uniforms keeps a right one", wrong.empty(), wrong);

    // Both belong to one uniform, and only the vest's is known, or the helmet's is wrong: its slow look brings both.
    for (const uint64_t helmet : {uint64_t{0}, uint64_t{kPilot}}) {
        wrong.clear();
        for (uint64_t takes = 6100; takes <= 9000; takes += 200) {
            keep({kNavy, helmet}), session([takes] { w->kitOf = {{kKitVest, {kNavy}}, {kSwatHelmet, {kNavy}}}, w->lookTakes[kNavy] = takes; });
            if (!both() || !(inFile() == From{kNavy, kNavy})) wrong += ms(takes);
        }
        check(std::string("two: the slow look of another piece is noted for one with ") + (helmet ? "a wrong one" : "none"), wrong.empty(), wrong);
    }

    // Nobody knows either. The first one found is held from then on, but that does not count as if its look had come once more.
    wrong.clear();
    for (const uint64_t whose : {kSwat, kNavy, kPilot})
        for (uint64_t files = 100; files <= 900; files += 100)
            for (const uint64_t after : {0, 100, 150}) {  // the game knows the pieces so long after the files are there
                keep({0, 0}), session([=] { w->kitOf = {{kSwatHelmet, {whose}}}, w->filesTake = files, w->kitsTake = files + after; });
                if (!both() || !(inFile() == From{kPolice, whose})) wrong += ms(files) + "+" + ms(after);
            }
    check("two: one that is held is not noted for the next piece", wrong.empty(), wrong);

    // The game knows the vest a moment after its noted look has come, and just then another look comes, too.
    wrong.clear();
    for (uint64_t takes = 6100; takes <= 8000; takes += 50) {
        keep({kNavy, 0}), session([takes] {
            w->kitOf = {{kKitVest, {kNavy}}, {kSwatHelmet, {}}}, w->lookTakes[kNavy] = takes, w->passer[kKitVest] = g_ms + takes + 200;
            w->kitsTake = 1000000;
        });
        if (!both() || inFile().vest != kNavy) wrong += ms(takes);
    }
    check("two: the noted one goes before one that comes at the same time", wrong.empty(), wrong);

    // Somebody who wears the vest walks by while others have their turn. The noted look has not come, so nothing speaks against it.
    wrong.clear();
    for (uint64_t at = 6100; at <= 9000; at += 100) {
        keep({kNavy, 0}), session([at] { w->kitOf = {{kKitVest, {kNavy}}, {kSwatHelmet, {}}}, w->lookTakes[kNavy] = 1000000, w->passer[kKitVest] = g_ms + at; });
        if (!both() || inFile().vest != kNavy) wrong += ms(at);
    }
    check("two: a right one stays when the piece is known because of a passer-by", wrong.empty(), wrong);

    // The other side of it: a wrong one stays as long as its look does not come. The piece goes on all the same, also with slow files, and
    // the look that brought it is held. Once the wrong look comes, the file has the right one.
    keep({kNavy, 0}), session([] { w->lookTakes[kNavy] = 1000000, w->filesTake = 7500, w->lookTakes[kPolice] = 300; });
    check("two: the vest goes on with the look that brought it", both() && inFile().vest == kNavy, g_notes + g_log);
    w->looksAsked.clear(), run(10000);
    check("two: which is held then, and the noted one as well", asked(kPolice) >= 3 && asked(kNavy) >= 3 && !asked(kSwat), num(asked(kPolice)) + " " + num(asked(kNavy)));
    keep({kNavy, 0}), session([] {});
    check("two: a wrong one goes when its look comes", both() && inFile().vest == kPolice, g_log);

    // A look that cannot be read may be of a model the game does not have: it does not stay, whether the right one's files are there or not.
    for (const bool files : {true, false}) {
        keep({kNavy, 0}), session([files] { put(modelOf(kNavy)->record, 0x21C, uint32_t{0}), w->lookFiles = files; });
        check(std::string("two: one whose look cannot be read does not stay, files ") + (files ? "in" : "not in"), both() && inFile().vest == kPolice, g_notes + g_log);
    }
}
// All ways of three things one after the other: "back to your own look" brings back exactly what was there before the first.
void sequences() {
    const std::vector<std::pair<const char*, std::function<void()>>> things = {
        {"look", [] { dresser::wearLook(kSwat, 0, "SWAT", true); }},   {"clothes", [] { dresser::wearClothes(kPolice, 0, "Police", true); }},
        {"set", [] { dresser::wearSet(evening(), "Evening"); }},       {"piece", [] { dresser::wearPiece(one(kJacket), true); }},
        {"off", [] { dresser::takeOff(kShirt); }},                     {"back", [] { dresser::ownLook(); }},
    };
    const std::size_t n = things.size();
    int wrong = 0, noted = 0;
    std::string first;
    for (std::size_t i = 0; i < n * n * n; ++i) {
        anew(false);
        Outfit own = all();
        std::string how;
        for (const std::size_t k : {i / n / n, i / n % n, i % n}) {
            things[k].second(), whole(), run(600), how += std::string(things[k].first) + " ";
            if (how == "back ") own = all();  // with nothing noted before it, that is your character's standard look
        }
        back();
        if (all() != own && !wrong++) first = how + "-> " + written(all());
        noted += dresser::uniformOn() || !dresser::ours().empty();
    }
    check("sequences: always your own look again", !wrong, num(wrong) + ", first " + first);
    check("sequences: and nothing from here is noted", !noted, num(noted));
}
// Each single reading of what you wear fails once: what you asked for happens or is refused, and your own look comes back all the same.
void everyReading(const std::string& what, const std::function<void()>& prepare, const std::function<Answer()>& start) {
    const auto begin = [&] { anew(false), prepare(), run(4000), w->readings = 0; };
    anew(false);
    const Outfit own = all();
    begin(), start(), whole(), run(4000);
    const int readings = w->readings;
    const Outfit wanted = all();
    int wrong = 0, lost = 0;
    std::string first;
    for (int n = 1; n <= readings; ++n) {
        begin(), w->blindFrom = w->blindTo = n;
        const Outfit before = all();
        const Answer a = start();
        whole(), run(4000);
        if (!(all() == wanted || (a.outcome == Outcome::unreadable && all() == before)) && !wrong++) first = num(n) + ": " + written(all());
        w->blindTo = 0;
        if (dresser::ownClothes(kJason)) back();  // not refused before anything was noted
        lost += all() != own;
    }
    check("reading: " + what + ", " + num(readings) + " readings, one that fails changes nothing", readings && !wrong, num(wrong) + ", first " + first);
    check("reading: " + what + ", your own look comes back", !lost, num(lost));
}
void readings() {
    const auto none = [] {};
    const auto police = [] { dresser::wearClothes(kPolice, 0, "Police"), whole(); };
    everyReading("only the clothes", none, [] { return dresser::wearClothes(kPolice, 0, "Police"); });
    everyReading("a second uniform", police, [] { return dresser::wearClothes(kSwat, 0, "SWAT"); });
    everyReading("a whole look", none, [] { return dresser::wearLook(kSwat, 0, "SWAT"); });
    everyReading("a set", none, [] { return dresser::wearSet(evening(), "Evening"); });
    everyReading("a set with a uniform's piece", none, [] {
        std::vector<Piece> set = evening();
        set.push_back(dresser::pieceOf(kKitVest, 0, cat("vests"))), dresser::noteModelWith(kKitVest, kPolice);
        return dresser::wearSet(set, "Evening");
    });
    everyReading("a piece", none, [] { return dresser::wearPiece(one(kJacket)); });
    everyReading("a piece off", none, [] { return dresser::takeOff(kShirt); });
    everyReading("back again", police, [] { return dresser::ownLook(); });
    everyReading("back from a whole look", [] { dresser::wearLook(kSwat, 0, "SWAT"), whole(); }, [] { return dresser::ownLook(); });

    // Three in a row, in the middle of it: it rests, and says so.
    ready();
    dresser::wearClothes(kPolice, 0, "Police"), run(60000, [] { return clothes(you()).size() == 12; }), w->blindFrom = w->readings + 1, w->blindTo = 1000000;
    whole(), run(3000);
    check("reading: not at all: it says so, and the uniform is known", g_notes == "Uniforms: what you wear could not be read right now\n" && !dresser::readable() && dresser::uniformOn() && w->readings == w->blindFrom + 2, g_notes);
    w->blindTo = 0;
    check("reading: nothing that needs it goes on until the next load", dresser::wearClothes(kSwat, 0, "SWAT").outcome == Outcome::unreadable && dresser::wearSet(evening(), "Evening").outcome == Outcome::unreadable);
    back();
    check("reading: your character's own look still does", all() == Outfit(modelOf(kJason)->looks[0].begin(), modelOf(kJason)->looks[0].end()) && !dresser::uniformOn(), written(all()));

    // After a load what was on goes on again, also when the first look at you fails.
    ready(), g_keep = true, dresser::wearClothes(kPolice, 0, "Police", true), whole(), dresser::wearPiece(one(kSwatHelmet), true), whole();
    w->loading = true, w->playing = false, run(1000), you().worn = {{kFaceA, 0}, {kShirt, 5}, {kTrousers, 0}}, w->loading = false, w->playing = true;
    w->blindFrom = w->readings + 1, w->blindTo = w->readings + 2, run(7000), whole(), run(100), whole();
    check("reading: a load, then two that fail", w->readings > w->blindTo && wears(you(), kUniShirt) && wears(you(), kSwatHelmet) && dresser::uniformOn(), shownSet(clothes(you())));
    ready(), g_keep = true, dresser::wearPiece(one(kSwatHelmet), true), whole();
    w->loading = true, w->playing = false, run(1000), you().worn = {{kFaceA, 0}, {kShirt, 5}, {kTrousers, 0}}, w->loading = false, w->playing = true;
    w->blindFrom = w->blindTo = w->readings + 1, run(7000), whole();
    check("reading: the same for a single piece", w->readings > w->blindTo && wears(you(), kSwatHelmet), shownSet(clothes(you())));
}
void halfWay() {  // what a job that did not end leaves on you is not yours
    ready();
    const Outfit own = all();
    w->noFiles = {kUniBoots}, dresser::wearClothes(kPolice, 0, "Police"), run(60000, [] { return wears(you(), kUniShirt); });
    w->you = 2, w->who = 1, run(500);
    check("half: stopped, you are somebody else", !dresser::busy() && wears(w->people[1], kUniShirt) && wears(w->people[1], kShirt));
    check("half: and it is said, with what to do", has(g_notes, "Uniforms: Police not finished: you changed character - choose it again\n") && has(g_log, "Police: stopped, you are somebody else now"), g_notes);
    w->you = 1, w->who = 0, w->noFiles.clear(), run(500), dresser::wearClothes(kSwat, 0, "SWAT"), whole(), back();
    check("half: your own clothes are still those from before", all() == own, written(all()));

    dresser::wearClothes(kPolice, 0, "Police"), whole(), run(4000);
    w->noFiles = {kTrousers}, w->files.clear(), dresser::ownLook(), whole(), run(4000);
    check("half: your trousers do not load, the uniform's stay", wears(you(), kUniTrousers) && !wears(you(), kUniShirt) && !dresser::uniformOn(), written(all()));
    w->noFiles.clear(), dresser::wearClothes(kSwat, 0, "SWAT"), whole(), back();
    check("half: but not as yours", all() == own, written(all()));

    dresser::wearLook(kSwat, 0, "SWAT"), whole(), w->noFiles = {kShirt}, w->files.clear(), dresser::ownLook(), whole(), run(4000);
    check("half: your shirt does not load, the one of the standard look stays", wears(you(), kShirt) && all() != own, written(all()));
    w->noFiles.clear(), dresser::wearPiece(one(kSwatHelmet), true), whole(), back();
    check("half: nor is that yours", all() == own, written(all()));
}
void building() {
    ready(), g_noBuild = true;
    dresser::wearClothes(kPolice, 0, "Police"), whole();
    check("build: without it clothes go on all the same", clothes(you()).count(kUniShirt) && !w->numbers && dresser::ready() && !game::buildReady());
    for (const int step : {0, 1, 2, 3}) {
        ready();
        if (step == 0) w->number = 0x2FFFF;
        if (step == 1) w->fills = false;
        if (step == 2) w->binds = false;
        if (step == 3) w->starts = false;
        check("build: a no is a no", !game::build(host::me()) && !w->builds);
        check("build: and the number goes back", w->given == (step ? 1 : 0), num(step));
    }
    ready();
    put(w->list, 0x30, uint32_t{0x200});
    check("build: not for a body that is not in the list", !game::build(host::me()) && !w->numbers);
    for (const uint32_t at : {uint32_t{0}, uint32_t{0x1AD8A60}, uint32_t{0x27993D0}}) {  // the native that fills it, the binding, the start
        ready(), w->buildFault = at, w->buildFaults = true;
        dresser::wearClothes(kPolice, 0, "Police"), whole();
        check("build: a fault in it ends only the building", clothes(you()).count(kUniShirt) && dresser::uniformOn() && dresser::ready() && !game::buildReady() && !hidden() && has(g_notes, "Uniforms: Police on\n") && times(g_log, "FAULT") == 1, g_notes + g_log);
        dresser::takeOff(kUniShirt), run(3000), dresser::ownLook(), whole();
        check("build: it is said, once", times(g_notes, "Uniforms: after a fault the skin under clothes that come off is not renewed any more in this session (see the VINCOHook log)\n") == 1 && times(g_notes, "\n") == 2, g_notes);
        check("build: the number goes back unless the game has it", w->given == (at == 0x27993D0 ? 0 : 1), num(w->given));
    }
    ready();
    check("build: begun, the number is the game's", game::build(host::me()) && w->builds == 1 && !w->given && w->hookRight);
}
void endings() {
    const auto start = [] { return dresser::wearClothes(kPolice, 0, "Police"); };
    ready(), w->spawn = 0;
    check("end: nobody is made", start().text == "Uniforms: the game did not create Police - try again" && !dresser::busy());
    ready(), w->spawn = 3, start(), whole();
    check("end: making him failed", has(g_notes, "did not create Police") && !hidden(), g_notes);
    ready(), w->spawn = 1, start();
    uint64_t t = g_ms;
    whole();
    check("end: ten seconds for him", g_ms - t >= 10000 && g_ms - t < 10300 && has(g_notes, "did not create Police"), g_notes);
    w->spawn = 2, run(1000);
    check("end: he comes too late and is sent away", w->deleted == 1 && !hidden());
    ready(), w->lookFiles = false, start(), t = g_ms, whole();
    check("end: his look does not load", g_ms - t >= 10000 && g_ms - t < 11000 && g_notes == "Uniforms: the look's files did not load - try again\n" && !hidden(), g_notes);
    ready(), w->lookTaken = false, start(), whole();
    check("end: he does not take it", g_notes == "Uniforms: the look could not be read - try again\n" && !hidden(), g_notes);
    ready(), start(), run(400), w->people[8] = Person{}, whole();
    check("end: he is gone", g_notes == "Uniforms: the stand-in is gone - try again\n" && clothes(you()) == kOwnClothes, g_notes);
    ready(), dresser::wearClothes(kPilot, 0, "Pilot"), whole();
    check("end: nothing but a person", g_notes == "Uniforms: Pilot has no separate clothes - use 'Whole look'\n" && !hidden(), g_notes);
    ready(), w->grows = 3, start(), whole();
    check("read: until the number stays the same", dresser::uniformOn() && clothes(you()).size() == 7 && !hidden(), shownSet(clothes(you())));
    ready(), start(), run(1500), w->people[1].dead = true;
    whole(), w->people[1].dead = false;
    check("end: a death does not leave anybody", !hidden() && w->deleted == 1);
    ready(), start(), run(1500), w->you = 2, w->who = 1, run(100);
    check("end: you are somebody else", !dresser::busy() && !hidden() && clothes(w->people[1]) == kOwnClothes, g_notes);
    check("end: said once, with what to do", g_notes == "Uniforms: Police not finished: you changed character - choose it again\n", g_notes);
    ready(), start(), run(1500), put(w->bodies + kBodySize, 0x20, address(modelOf(kSwat)->record)), run(100);
    check("end: your body is another one", !dresser::busy() && !hidden());
    check("end: said as well", g_notes == "Uniforms: Police not finished: your body changed - choose it again\n", g_notes);
    ready(), start(), run(1500), w->keepAlive = 3, w->you = 2, run(100);
    check("end: he does not go at once", hidden() == 1);
    run(2500);
    check("end: then he does", !hidden());
    ready(), g_noClothes = true, dresser::startAnew(finder, [] { return g_ms; });
    check("other build: refused", start().outcome == Outcome::notHere && !dresser::ready() && has(g_log, "game+0x526E340") && !dresser::worn(host::me()));
    check("other build: said once in the log", times(g_log, "this differs") == 1);
}
void hiddenAndLoads() {  // the person was asked for, then a load comes
    for (const uint64_t takes : {300, 3000, 6000}) {
        ready(), w->spawnTakes = takes, dresser::wearClothes(kPolice, 0, "Police"), run(200);
        w->loading = true, w->playing = false, run(2000), w->loading = false, w->playing = true, run(6000);
        check("load: he is there after " + num(static_cast<int64_t>(takes)) + " ms and goes", w->made.size() == 1 && w->deleted == 1 && !hidden(), num(static_cast<int64_t>(w->made.size())) + " " + num(w->deleted));
    }
    ready(), dresser::wearClothes(kPolice, 0, "Police"), run(1500), w->keepAlive = 6;
    w->loading = true, run(1000), w->loading = false, run(200);
    check("load: he does not go at once", hidden() == 1);
    run(4000);
    check("load: then he does", !hidden());
    ready(), dresser::wearClothes(kPolice, 0, "Police"), run(1500), w->keepAlive = 6, w->loading = true, run(300), w->people[8] = Person{}, w->loading = false, run(4000);
    check("load: he went with the old world", !hidden() && !w->deleted);
    // the game never takes him: he stays out of sight, and the order does not come twice a second for the rest of the session
    ready(), dresser::wearClothes(kPolice, 0, "Police"), run(1500), w->keepAlive = 100000, run(20000);
    const int first = w->keepAlive;
    run(60000);
    check("hidden: one the game never takes is asked for more seldom after five seconds", hidden() == 1 && first - w->keepAlive >= 10 && first - w->keepAlive <= 14, num(first - w->keepAlive));
    w->keepAlive = 0, run(6000);
    check("hidden: he still goes when the game takes him at last", !hidden() && w->deleted == 1, num(w->deleted));
}
void kits() {  // the game must keep knowing the pieces of a kit you wear, whatever else goes on
    const auto longest = [](uint64_t most) {
        uint64_t last = g_ms, gap = 0;
        for (int seen = w->lookFetches; dresser::busy() && most > 0; most -= 50) {
            run(50);
            if (w->lookFetches != seen) gap = std::max(gap, g_ms - last), last = g_ms, seen = w->lookFetches;
        }
        return std::max(gap, g_ms - last);
    };
    ready(), dresser::wearClothes(kPolice, 0, "Police"), whole(), run(4000), w->noFiles = {kNavyJacket}, w->files.clear();
    dresser::wearPieces({one(kNavyJacket), one(kNavyJacket), one(kNavyJacket)}, true);
    uint64_t gap = longest(60000);
    check("kits: held while single pieces load", gap <= 3200 && w->kits[kPolice] > g_ms, num(static_cast<int64_t>(gap)));
    ready(), w->noFiles = {kUniBoots}, dresser::wearClothes(kPolice, 0, "Police"), run(60000, [] { return wears(you(), kKitVest); });
    gap = longest(60000);
    check("kits: and from the first piece that is on", dresser::uniformOn() && gap <= 3200 && w->kits[kPolice] > g_ms, num(static_cast<int64_t>(gap)));
    dresser::ownLook(), whole(), run(100), w->lookFetches = 0, run(10000);
    check("kits: no longer than that", !w->lookFetches, num(w->lookFetches));

    // Wherever the vest came from: a minute long the game knows it at every moment, and still wears it.
    const auto held = [](const std::string& how) {
        bool known = true;
        for (int i = 0; i < 1200; ++i) run(50), known = known && w->kits[kPolice] >= g_ms;
        check("kits: " + how, known && wears(you(), kKitVest), shownSet(clothes(you())));
    };
    const auto police = [] { dresser::wearClothes(kPolice, 0, "Police", true), whole(); };
    const auto swat = [] { dresser::wearClothes(kSwat, 0, "SWAT", true), whole(); };
    const auto now = [] { return dresser::clothesOf(*dresser::worn(host::me())); };
    ready(), police(), swat(), held("of the first uniform, under a second one");
    dresser::wearSet(evening(), "Evening"), whole(), run(4000);
    uint64_t known = w->kits[kPolice];
    run(20000);
    check("kits: and not when nothing of it is on any more", w->kits[kPolice] == known && !wears(you(), kKitVest));
    ready(), police(), dresser::wearSet(now(), "Mine"), whole(), held("in a set of what is on");
    ready(), police();
    const std::vector<Piece> set = now();
    dresser::ownLook(), whole(), run(20000);
    dresser::wearSet(set, "Mine"), whole(), held("in a set that goes on later");
    ready(), dresser::wearLook(kPolice, 0, "Police", true), whole(), held("of a whole look");
    swat(), held("of a whole look, under a uniform");
    dresser::wearSet(now(), "Mine"), whole(), held("of a whole look, under a uniform, in a set");
    ready(), dresser::wearLook(kPolice, 0, "Police", true), whole(), dresser::ownLook(), whole(), run(20000);
    dresser::wearSet(set, "Mine"), whole(), held("of a whole look, in a set that goes on later");
    ready(), dresser::wearPiece(one(kKitVest, kPolice), true), whole(), dresser::wearSet(now(), "Mine"), whole(), held("a single one, in a set");
    ready(), police(), dresser::takeOff(kUniShirt), run(4000), held("of a uniform that lost a piece");
    w->you = 2, w->who = 1, run(20000), w->you = 1, w->who = 0, run(100), held("when you come back to the one who wears it");
    ready(), w->noFiles = {kUniBoots}, dresser::wearClothes(kPolice, 0, "Police", true), run(60000, [] { return wears(you(), kKitVest); });
    w->you = 2, w->who = 1, run(500), w->you = 1, w->who = 0, run(100), held("when the job stopped half way");
    ready(), police(), dresser::ownLook(), whole(), w->noFiles = {kUniBoots}, w->files.clear();
    dresser::wearClothes(kPolice, 0, "Police", true), run(60000, [] { return wears(you(), kKitVest); });
    held("when it goes on again just after it came off");
    ready(), police(), dresser::ownLook(), whole(), w->noFiles = {kUniBoots}, w->files.clear();
    dresser::wearClothes(kPolice, 0, "Police", true), run(60000, [] { return wears(you(), kKitVest); });
    w->you = 2, w->who = 1, run(500), w->you = 1, w->who = 0, run(100), held("and that job stopped half way");
    ready(), police(), run(4000), dresser::ownLook();
    const int builds = w->builds;
    for (int i = 0; i < 400; ++i) {
        run(50);
        if (w->builds > builds && !wears(you(), kKitVest)) you().worn.push_back({kKitVest, 0});
    }
    held("when the game does not let go of it");
}
// Every call faults once: nobody is left, nothing hangs, one message.
void everyFault(const std::string& what, const std::function<void()>& prepare, const std::function<void()>& start) {
    anew(false), prepare(), g_calls = 0, start(), whole(), run(3000);
    const int calls = g_calls;
    int left = 0, hung = 0, loud = 0, at = 0;
    for (int n = 1; n <= calls; ++n) {
        anew(false), prepare(), g_notes.clear(), g_calls = 0, g_faultAt = n;
        start(), whole(), run(3000), g_faultAt = 0;
        const bool bad = hidden() != 0;
        left += bad, hung += dresser::busy() || armour::busy(), loud += times(g_notes, "after a fault") > 1;
        if (bad && !at) at = n;
    }
    check("fault: " + what + ", " + num(calls) + " calls, nobody is left", !left, num(left) + ", first at " + num(at));
    check("fault: " + what + ", nothing hangs", !hung, num(hung));
    check("fault: " + what + ", said at most once", !loud);
}
void faults() {
    everyFault("only the clothes", [] {}, [] { dresser::wearClothes(kPolice, 0, "Police"); });
    everyFault("a whole look", [] {}, [] { dresser::wearLook(kPolice, 0, "Police"); });
    everyFault("back again", [] { dresser::wearClothes(kPolice, 0, "Police"), whole(); }, [] { dresser::ownLook(); });
    const auto vest = [] { dresser::wearSet({dresser::pieceOf(kKitVest, 0, cat("vests")), dresser::pieceOf(kNavyTrousers, 0, cat("pants"))}, "set 1"); };
    everyFault("a set, whose uniform is known", [] { dresser::noteModelWith(kKitVest, kPolice); }, vest);
    everyFault("a set, whose uniform is looked for", [] { dresser::startAnew(finder, [] { return g_ms; }), run(300); }, vest);
    everyFault("a piece of a kit", [] {}, [] { dresser::wearPiece(one(kKitVest, kPolice)); });
    ready();
    const int before = g_calls;
    g_faultAt = before + 1;
    check("fault: off for the session", !dresser::worn(host::me()) && !dresser::ready() && has(g_notes, "Uniforms: switched off for this session after a fault") && times(g_log, "FAULT 0xC0000005") == 1, g_log);
    check("fault: and stays off", dresser::wearClothes(kPolice, 0, "Police").outcome == Outcome::notHere && times(g_notes, "\n") == 1);
}
void afterLoads() {
    ready(), g_keep = true;
    dresser::wearClothes(kPolice, 0, "Police", true), whole();
    dresser::wearPiece(one(kSwatHelmet), true), whole();
    g_notes.clear();
    const auto load = [] {
        w->loading = true, w->playing = false, run(3000);
        you().worn = {{kFaceA, 0}, {kShirt, 5}, {kTrousers, 0}};  // the game dresses you itself
        w->loading = false, w->playing = true;
    };
    load(), run(4500);
    check("load: five seconds of rest", !dresser::busy() && !wears(you(), kUniShirt));
    run(1000), whole(), run(100), whole();
    check("load: uniform and piece on again, quietly", wears(you(), kUniShirt) && wears(you(), kSwatHelmet) && dresser::uniformOn() && g_notes.empty(), g_notes + shownSet(clothes(you())));
    g_keep = false, load(), run(8000);
    check("load: without the wish nothing goes on", !wears(you(), kUniShirt) && !dresser::uniformOn() && dresser::ours().empty() && dresser::jobOf(host::me(), {}).empty());

    // Your own choice in the five seconds comes before what waits.
    g_keep = true, dresser::wearClothes(kPolice, 0, "Police", true), whole(), dresser::wearPiece(one(kSwatHelmet), true), whole();
    load(), run(1000), dresser::wearClothes(kNavy, 0, "Navy"), whole(), run(8000), whole();
    check("load: another uniform chosen meanwhile stays", dresser::uniformOn() && dresser::uniformOn()->key == kNavy && wears(you(), kSwatHelmet), shownSet(clothes(you())));
    load(), run(1000), dresser::ownLook(), whole(), run(8000);
    check("load: and your own look as well", !dresser::uniformOn() && dresser::ours().empty() && !wears(you(), kSwatHelmet), shownSet(clothes(you())));
    dresser::wearClothes(kPolice, 0, "Police", true), whole(), dresser::wearPiece(one(kSwatHelmet), true), whole(), g_notes.clear();
    load(), w->spawn = 0, run(7000), whole();
    check("load: the uniform does not go on, the pieces do", !dresser::uniformOn() && wears(you(), kSwatHelmet) && dresser::ours().size() == 1 && g_notes.empty(), g_notes + shownSet(clothes(you())));
    w->spawn = 2, g_keep = false, dresser::wearClothes(kPolice, 0, "Police", true), run(600), w->loading = true, run(200);
    check("load: it stops what goes on", !dresser::busy() && !hidden());
    w->loading = false, run(200), dresser::ownLook(), whole();

    // Another body without a load: what was on stays with the body that wears it.
    dresser::wearClothes(kPolice, 0, "Police", true), whole();
    w->you = 2, w->who = 1, run(200);
    check("switch: the other one wears no uniform", !dresser::uniformOn() && !dresser::ownClothes(kLucia));
    w->you = 1, w->who = 0, run(200);
    check("switch: back, and it is still yours", dresser::uniformOn() && dresser::uniformOn()->key == kPolice);
    g_keep = true, w->you = 2, w->who = 1, run(4000);
    check("switch: with the wish the other one gets it as well", !dresser::busy());
    run(2000), whole();
    check("switch: after five seconds", wears(you(), kUniShirt) && dresser::uniformOn());
}
void forMods() {
    ready();
    const auto worn = [](int i) { return *dresser::worn(entity(i)); };
    const int police = make(kPolice, 5);
    check("mods: somebody of the police", dresser::jobOf(entity(police), worn(police)) == "police" && dresser::jobOf(entity(2), worn(2)).empty());
    run(30000);
    check("mods: one uniform of each kind was looked at", w->spawned == 3 && !hidden() && g_notes.empty() && !dresser::busy(), num(w->spawned));
    you().worn = {{kFaceA, 0}, {kSwatVest, 0}, {kSwatHelmet, 0}};
    check("mods: its pieces are known then", dresser::jobOf(host::me(), worn(1)) == "tactical");
    you().worn = {{kFaceA, 0}, {kUniShirt, 0}, {kUniBadge, 0}, {kUniBoots, 0}};
    check("mods: also bought ones", dresser::jobOf(host::me(), worn(1)) == "police");
    you().worn = {{kFaceA, 0}, {kUniShirt, 0}, {kUniBoots, 0}};
    check("mods: a shirt and boots are no uniform", dresser::jobOf(host::me(), worn(1)).empty());

    you().worn = modelOf(kJason)->looks[0];
    dresser::wearClothes(kPolice, 0, "Police"), whole();
    check("mods: a uniform you wear", dresser::jobOf(host::me(), worn(1)) == "police");
    you().worn = modelOf(kJason)->looks[0];
    check("mods: changed at a wardrobe of the game", dresser::jobOf(host::me(), worn(1)).empty());

    // It gives way to you.
    ready();
    dresser::jobOf(host::me(), {}), run(800);
    check("mods: in the background", w->spawned == 1 && !dresser::busy());
    check("mods: you come first", dresser::wearClothes(kNavy, 0, "Navy").ok());
    whole();
    check("mods: and nobody is left", dresser::uniformOn() && dresser::uniformOn()->key == kNavy);
    run(40000);
    check("mods: it goes on afterwards", !hidden() && w->spawned >= 4, num(w->spawned));
}
void piecesOfALook() {
    ready();
    check("pieces: not read yet", !dresser::piecesOf(kPolice, 0));
    check("pieces: asked for", dresser::readPieces(kPolice, 0, "Police").ok() && dresser::busy());
    const unsigned before = dresser::version();
    whole();
    const std::vector<Piece>* const p = dresser::piecesOf(kPolice, 0);
    check("pieces: those for you", p && p->size() == 7 && dresser::version() != before && clothes(you()) == kOwnClothes && !hidden() && g_notes.empty(), g_notes);
    check("pieces: not of the other look", !dresser::piecesOf(kPolice, 1) && !dresser::piecesOf(kSwat, 0));
    if (p) {
        std::vector<std::string> names;
        for (std::size_t i = 0; i < p->size(); ++i) names.push_back(dresser::nameOf(*p, i));
        check("pieces: the game's name, else a word and a number", names[0] == "Uniform Shirt" && names[1] == "Pants (piece 1)" && names[4] == "Badges (piece 1)" && dresser::nameOf(*p, 99).empty(), names[0] + ", " + names[1] + ", " + names[4]);
    }
    using vinco::goods::Good;
    vinco::goods::g_good = {{kUniShirt, Good{kUniShirt, vinco::goods::cls::clothing, 0, 0, 0, {}, true}}, {kUniTrousers, Good{kUniTrousers, vinco::goods::cls::clothing, 0, 0, 0, {}, false}}, {kUniBelt, Good{kUniBelt, 5, 0, 0, 0, {}, true}}};
    check("pieces: for the wardrobe only clothes with a name", p && dresser::forWardrobe(*p) == std::vector<uint32_t>{kUniShirt});
    vinco::goods::g_good.clear();
}
void nobody() {
    ready(), you().dead = true;
    check("no: dead", dresser::wearClothes(kPolice, 0, "Police").text == "Uniforms: no player character right now" && dresser::ownLook().outcome == Outcome::refused);
    ready(), you().worn.resize(600, {kShirt, 0});
    check("no: what you wear cannot be read", dresser::wearClothes(kPolice, 0, "Police").text == "Uniforms: what you wear could not be read right now" && !w->spawned);
    ready();
    check("no: a model the game does not have", has(dresser::wearClothes(0x999, 0, "Nobody").text, "Nobody has no look the game can read right now"));
    you().heading = NAN;
    check("no: a place that is no number", dresser::wearClothes(kPolice, 0, "Police").outcome == Outcome::failed && !w->spawned);
}

// ---- Armour -----------------------------------------------------------------------------------------------------------------
void vest() {
    ready();
    w->profileCounts = true;
    Answer a = armour::fill(false);
    check("armour: filled", a.outcome == Outcome::done && a.text == "Armour filled: 150 / 150" && you().armour == 150 && !armour::busy(), a.text);
    check("armour: full already", armour::fill(false).outcome == Outcome::nothing && armour::full());

    ready();
    a = armour::fill(false);
    check("armour: no vest on", a.outcome == Outcome::waiting && a.text == "Armour: no vest on - putting one on..." && w->profileSet);
    check("armour: one at a time", armour::fill(false).outcome == Outcome::busy);
    const uint64_t t = g_ms;
    run(700);
    check("armour: the profile alone gets 750 ms", !w->fetches && armour::busy());
    run(30000, [] { return !armour::busy(); });
    check("armour: the vest for a man", wears(you(), armour::kVest[0]) && you().armour == 150 && g_notes == "Armour on: 150 / 150\n" && g_ms - t < 2500, g_notes);
    check("armour: the wardrobe was not needed", !d->booked && !d->worn && clean());

    ready(), w->you = 2, w->who = 1, run(100), armour::fill(true), run(30000, [] { return !armour::busy(); });
    check("armour: and for a woman, quietly", wears(you(), armour::kVest[1]) && g_notes.empty() && has(g_log, "Armour on: 150 / 150"), g_notes);

    // Somebody presses the row while a quiet try is under way: now it is told how that ends.
    ready(), armour::fill(true), run(300), a = armour::fill(false);
    check("armour: the quiet one goes on", a.outcome == Outcome::busy && armour::busy() && g_notes.empty(), a.text);
    armour::fill(true), run(30000, [] { return !armour::busy(); });
    check("armour: but its end is told", g_notes == "Armour on: 150 / 150\n", g_notes);
    armour::startAnew([] { return g_ms; }), ready(), w->noFiles = {armour::kVest[0]}, d->marks = false, armour::fill(true), run(300), armour::fill(false), run(30000, [] { return !armour::busy(); });
    check("armour: also a bad one", times(g_notes, "the vest is not reachable in your wardrobe") == 1 && times(g_notes, "\n") == 1, g_notes);

    // Another body: only the first two ways.
    ready(), w->who = -1, w->vestCounts = false, armour::fill(false);
    uint64_t began = g_ms;
    run(30000, [] { return !armour::busy(); });
    check("armour: another body", has(g_notes, "the game gives this body none") && !d->booked && g_ms - began >= 5000 && g_ms - began < 6500, g_notes + num(static_cast<int64_t>(g_ms - began)));

    // The wardrobe: booked, found in your own one, marked as worn.
    ready(), w->noFiles = {armour::kVest[0]}, d->hers = true, armour::fill(false), began = g_ms;
    run(30000, [] { return !armour::busy(); });
    check("armour: from the wardrobe, booked because only hers has one", d->booked == 1 && d->worn == 1 && you().armour == 150 && g_notes == "Armour on: 150 / 150\n" && g_ms - began >= 6750, g_notes);
    ready(), w->noFiles = {armour::kVest[0]}, d->his = true, armour::fill(false), run(30000, [] { return !armour::busy(); });
    check("armour: one that is there is not booked again", !d->booked && d->worn == 1 && you().armour == 150);

    const auto ends = [](const char* text) {
        g_notes.clear(), w->noFiles = {armour::kVest[0]}, armour::fill(false);
        const uint64_t start = g_ms;
        run(60000, [] { return !armour::busy(); });
        check(std::string("armour: ") + text, has(g_notes, text) && times(g_notes, "\n") == 1, g_notes);
        return g_ms - start;
    };
    ready(), d->takes = false, ends("the vest could not be added - the game did not take it");
    ready(), d->opens = false, ends("Armour: the inventory is not there");
    ready(), d->arrives = false;
    uint64_t took = ends("did not add the vest to your wardrobe");
    check("armour: three seconds for it to arrive", took >= 9750 && took < 11000, num(static_cast<int64_t>(took)));
    ready(), d->marks = false, ends("the vest is not reachable in your wardrobe");
    ready(), w->vestCounts = false, took = ends("still none after the vest. It is in your wardrobe");
    check("armour: eight seconds after it", took >= 14750 && took < 16500, num(static_cast<int64_t>(took)));
    ready(), d->busyFor = 5, d->inBusyFor = 3, g_notes.clear(), w->noFiles = {armour::kVest[0]}, armour::fill(false), run(30000, [] { return !armour::busy(); });
    check("armour: another booking is waited for", d->booked == 1 && you().armour == 150, g_notes);
    ready(), d->busyFor = 1000, took = ends("another booking is under way");
    check("armour: but not for ever", took >= 16700 && took < 18500, num(static_cast<int64_t>(took)));

    // To wear a vest that lies there already is a booking as well.
    const auto lies = [] { ready(), d->his = true, w->noFiles = {armour::kVest[0]}; };
    lies(), armour::fill(false), run(30000, [] { return !armour::busy(); });
    check("armour: worn after the saves were copied, and all others wait for it", d->asked == 1 && d->copied == 1 && d->shut == 1 && !d->wrongTime && you().armour == 150);
    // It is marked already, and the armour is gone all the same (after a load): 0 is the answer then, and no reason to stop.
    lies(), d->already = true, armour::fill(false), run(30000, [] { return !armour::busy(); });
    check("armour: a vest that is marked as worn already", d->asked == 1 && you().armour == 150 && g_notes == "Armour on: 150 / 150\n" && has(g_log, "was marked as worn already"), g_notes + g_log);
    lies(), d->marks = false, ends("the vest is not reachable in your wardrobe");
    check("armour: 0 and no mark: it is not there", d->asked == 1 && !has(g_log, "marked as worn already"), g_log);
    lies(), w->saving = true, took = ends("Armour: in a moment - the game saves");
    check("armour: never while the game saves", !d->asked && !d->booked && took >= 16700 && took < 18500, num(static_cast<int64_t>(took)));
    lies(), w->saving = true, armour::fill(false), run(9000), w->saving = false, run(30000, [] { return !armour::busy(); });
    check("armour: but when it has saved", d->asked == 1 && !d->wrongTime && you().armour == 150 && g_notes == "Armour on: 150 / 150\n", g_notes);
    lies(), d->copies = false, ends("Armour: save backup failed (disk full) - nothing changed");
    check("armour: never without a copy of the saves", !d->asked);
    for (const bool there : {true, false}) {  // marked as worn, booked
        lies(), d->his = there, d->faults = true, armour::fill(true), run(30000, [] { return !armour::busy(); });
        check("armour: a fault there is told, also when nobody asked", g_notes == "Armour: the game's transaction faulted - do not save\n" && d->asked == int{there}, g_notes);
        d->his = true, ends("Armour: switched off for this session after a fault");
        check("armour: and it is not called again", d->asked == int{there} && !d->booked);
        w->noFiles.clear(), w->files.clear(), armour::fill(false), run(30000, [] { return !armour::busy(); });
        check("armour: on the body alone a vest still goes", you().armour == 150);
    }

    ready(), you().worn.push_back({armour::kVest[0], 0}), armour::fill(false);
    check("armour: with a vest on the profile is set as well", w->profileSet && you().armour == 150 && !armour::busy());

    ready(), armour::fill(false), run(300), w->you = 2, w->who = 1, run(200);
    check("armour: you are somebody else", !armour::busy() && g_notes.empty());
    ready(), armour::fill(false), run(300), you().dead = true, run(200);
    check("armour: dead", !armour::busy() && g_notes.empty());
    check("armour: nobody to give it to", armour::fill(false).text == "Armour: no player character right now");

    // While clothes go on the vest waits, and its time with it.
    ready(), armour::fill(false), run(300), w->fetches = 0;
    dresser::wearLook(kSwat, 0, "SWAT"), run(300);
    check("armour: clothes first", armour::busy());
    run(30000, [] { return !armour::busy(); });
    check("armour: then the vest", you().armour == 150 && wears(you(), armour::kVest[0]) && dresser::uniformOn());
}
void neverOut() {
    const auto keep = [](uint64_t ms) {
        for (const uint64_t end = g_ms + ms; g_ms < end;) armour::keepFull(), run(50);
    };
    ready();
    keep(3000);
    check("keep: a vest goes on, said once", you().armour == 150 && times(g_notes, "no vest on") == 1 && times(g_notes, "Armour on") == 1, g_notes);
    you().armour = 20, w->profileSet = false, keep(600);
    check("keep: filled twice a second, with the profile", you().armour == 150 && w->profileSet);
    ready(), w->vestCounts = false, w->who = -1;
    keep(300000);
    check("keep: three times, a minute apart", times(g_log, "now 0 / 0") == 3 && times(g_notes, "no vest on") == 1, num(times(g_log, "now 0 / 0")));
    armour::forget(), g_log.clear(), keep(1000);
    check("keep: again when the row is switched", times(g_log, "now 0 / 0") == 1);
    keep(200000), g_log.clear(), w->loading = true, keep(1000), w->loading = false, keep(1000);
    check("keep: and after a load", times(g_log, "now 0 / 0") == 1);
}

}  // namespace

// ---- Hair, beards, tattoos (features/salon.h) ----------------------------------------------------------------------------
std::vector<uint32_t> hairs() {  // what is on you, without clothes and head
    std::vector<uint32_t> out;
    for (const auto& one : you().worn)
        if (const uint32_t c = kGoods.at(one.first).category; c != kHead && !dresser::cover(c)) out.push_back(one.first);
    std::sort(out.begin(), out.end());
    return out;
}
using Parts = std::vector<uint32_t>;
void salonWhole() { run(70000, [] { return !salon::busy() && !dresser::busy(); }); }
void salonRules() {
    std::set<uint32_t> numbers;
    for (const auto& p : salon::kPlaces) numbers.insert(cat(p.word));
    check("salon: every place is one of its own", numbers.size() == std::size(salon::kPlaces));
    check("salon: none of them is clothing", std::none_of(numbers.begin(), numbers.end(), [](uint32_t n) { return dresser::categoryOf(n) != nullptr; }));
    check("salon: numbers of the game", cat("hair") == 0x864B03AE && cat("beard") == 0x44D2709F && cat("tattoochestlt") == 0x16AF092E && vinco::goods::cls::cosmetic == 0xB9B40A57);
    check("salon: head, skin and teeth are no places", !salon::placeOf(kHead) && !salon::placeOf(cat("teeth")) && !salon::placeOf(cat("skin")) && !salon::placeOf(0));
    check("salon: the lists", salon::listOf(0xA8D87F11) == 0 && salon::listOf(0x2282608F) == -1 && salon::listOf(0) == -1);
    check("salon: for whom", salon::isFor(false, false, true) && salon::isFor(true, true, false) && salon::isFor(true, false, false) && !salon::isFor(true, false, true) && salon::isFor(false, true, true));
    const std::vector<Piece> two = {dresser::pieceOf(kHairA, 0, kHair), dresser::pieceOf(kHairB, 0, kHair)}, ink = {dresser::pieceOf(kChestA, 0, cat("tattoochestlt")), dresser::pieceOf(kChestB, 0, cat("tattoochestlt"))};
    check("salon: old hair goes, a second tattoo stays", salon::leftOver(two, kHairB) == Parts{kHairA} && salon::leftOver(ink, kChestB).empty() && salon::leftOver(two, kChestA).empty());
    check("salon: another colour is another part", salon::without({dresser::pieceOf(1, 2, kHair)}, {dresser::pieceOf(1, 3, kHair)}).size() == 1);
}
void hairAndTattoos() {
    ready();
    check("salon: closed, nothing begins", salon::wear(kHairB, "Bob").outcome == Outcome::refused && !salon::busy() && hairs() == Parts{kHairA});
    salon::allow(true);
    check("salon: your own hair is known", salon::ownKnown() && !salon::changed() && salon::now()->size() == 1);
    check("salon: on its way", salon::wear(kHairB, "Bob").outcome == Outcome::waiting && salon::busy());
    check("salon: one at a time", salon::wear(kHairC, "Crop").outcome == Outcome::busy);
    salonWhole();
    check("salon: new hair, the old one is off, clothes as they were", hairs() == Parts{kHairB} && clothes(you()).size() == kOwnClothes.size() && salon::changed() && salon::last() == "Salon: Bob: on", salon::last());
    salon::wear(kChestA, "Anchor"), salonWhole(), salon::wear(kChestB, "Rose"), salonWhole();
    check("salon: two tattoos in one place", hairs() == Parts({kHairB, kChestA, kChestB}));
    salon::wear(kNoWord, "Star"), salonWhole();
    check("salon: one in a place without a word of ours counts too", hairs() == Parts({kHairB, kChestA, kChestB, kNoWord}) && salon::isIn(*salon::now(), kNoWord) && salon::steps() == 4);
    salon::undo(), salonWhole();
    check("salon: one step back", hairs() == Parts({kHairB, kChestA, kChestB}) && salon::steps() == 3, salon::last());
    salon::takeOff(kHairB, "Bob"), salonWhole();
    check("salon: hair off, your own is there again", hairs() == Parts({kHairA, kChestA, kChestB}), salon::last());
    check("salon: what is not on does not come off", salon::takeOff(kHairC, "Crop").outcome == Outcome::nothing);
    const std::vector<Piece> set = *salon::now();
    salon::ownAgain(), salonWhole();
    check("salon: all of it back", hairs() == Parts{kHairA} && !salon::changed() && !salon::steps() && salon::ownAgain().outcome == Outcome::nothing, salon::last());
    salon::wearAll(set, "set 1"), salonWhole();
    check("salon: a saved set", hairs() == Parts({kHairA, kChestA, kChestB}));
    salon::allow(false), run(20000);
    check("salon: closed, everything goes back by itself", hairs() == Parts{kHairA} && !salon::changed());
}
void hairThatFails() {
    ready(), salon::allow(true);
    w->noFiles.insert(kHairB), salon::wear(kHairB, "Bob"), salonWhole();
    check("salon: no files, nothing was changed", hairs() == Parts{kHairA} && !salon::changed() && has(salon::last(), "its files did not come"), salon::last());
    w->notTaken.insert(kHairC), salon::wear(kHairC, "Crop"), salonWhole();
    check("salon: not taken, nothing was changed", hairs() == Parts{kHairA} && !salon::changed(), salon::last());
    salon::wear(4711, "Nothing"), salonWhole();
    check("salon: not known to the game", hairs() == Parts{kHairA} && has(salon::last(), "no such part"), salon::last());
    w->blindFrom = w->readings + 1, w->blindTo = w->readings + 1;
    check("salon: not readable, so nothing begins", salon::wear(kChestA, "Anchor").outcome == Outcome::unreadable);
    you().dead = true;
    check("salon: not while you are dead", salon::wear(kChestA, "Anchor").outcome == Outcome::refused);
}
void hairAndLoads() {
    for (const bool keep : {false, true}) {
        ready(), g_keep = keep, salon::allow(true);
        salon::wear(kHairB, "Bob"), salonWhole();
        w->loading = true, run(2000);
        you().worn = {{kFaceA, 0}, {kHairA, 0}, {kShirt, 5}, {kTrousers, 0}};
        w->loading = false, run(500);
        check("salon: after a load it is the game's look", hairs() == Parts{kHairA} && !salon::changed());
        run(30000);
        check(keep ? "salon: kept after a load" : "salon: not kept after a load", hairs() == (keep ? Parts{kHairB} : Parts{kHairA}), salon::last());
        w->loading = true, salon::wear(kChestA, "Anchor"), run(500), w->loading = false, run(100);
        check("salon: a load ends what is under way", !salon::busy());
    }
}
void hairAndClothes() {
    ready(), salon::allow(true);
    salon::wear(kChestA, "Anchor"), dresser::wearPiece(one(kJacket), true), salonWhole();
    check("salon: it waits for the clothes, both are on", hairs() == Parts({kHairA, kChestA}) && wears(you(), kJacket), salon::last());
    dresser::ownLook(), whole(), run(3000);
    std::set<uint32_t> worn = clothes(you());
    worn.erase(kChestA);  // the tattoo is no piece of clothing
    check("salon: your own clothes back leave the tattoo", hairs() == Parts({kHairA, kChestA}) && worn == kOwnClothes, shownSet(worn) + " " + salon::last());
}
void hairFaults() {  // every call into the game faults once: it always comes to an end
    for (int at = 1; at < 400; ++at) {
        ready(), salon::allow(true);
        g_calls = 0, g_faultAt = at;
        salon::wear(kHairB, "Bob"), salonWhole();
        const bool reached = g_calls >= at;
        g_faultAt = 0;
        if (salon::busy()) return void(check("salon: a fault leaves nothing hanging", false, "call " + num(at)));
        if (!reached) return void(check("salon: a fault leaves nothing hanging", at > 5, num(at) + " calls"));
    }
}

// ---- Clothes of people in the street ----------------------------------------------------------------------------------------
std::vector<street::Known> library() {
    return {{kBiker, "Biker (a_m_m_aa_motorcycleclassic_casual_mixed_mid_00)"}, {kGolfer, "a_m_m_aa_golfer_sport_mixed_mid_00"}, {0x77, "a_f_m_aa_golfer_sport_mixed_mid_00"}, {0x78, "a_m_m_aa_nudist_nude_mixed_mid_00"}};
}
void streetKnows() {
    street::know(library(), [](uint32_t goods) { return goods == kGloveInShop; }, [](uint32_t goods) { return std::string(goods == kGlove ? "Leather, Black & Tan" : ""); });
}
void streetRead(int people) { street::more(people), run(60000, [] { return !street::reading(); }); }
void streetRules() {
    bool woman = false;
    check("street: who", street::crowdOf("a_f_m_aa_golfer_sport_mixed_mid_00", &woman) == 2 && woman && street::crowdOf("a_m_y_aa_genpop_casual_mixed_mid_00", &woman) >= 0 && !woman);
    check("street: who not", street::crowdOf("a_m_m_aa_nudist_nude_mixed_mid_00") < 0 && street::crowdOf("a_m_m_aa_tourist_swim_mixed_mid_00") < 0 && street::crowdOf("a_m_m_aa_genpop_swim_mixed_mid_00") < 0 &&
                                    street::crowdOf("cs_dj_pretzel") < 0 && street::crowdOf("g_m_m_cashcity_00") < 0 && street::crowdOf("a_m") < 0 && street::crowdOf("") < 0);
    std::set<std::string> words;
    for (const auto& c : street::kCrowds) words.insert(c.word);
    check("street: each group once", words.size() == std::size(street::kCrowds));
    check("street: the name in the brackets", street::modelNameIn("Biker (a_b)") == "a_b" && street::modelNameIn("a_b") == "a_b" && street::modelNameIn("").empty());
    check("street: which kinds", street::offered(cat("gloves")) && street::offered(cat("armortorso")) && street::offered(cat("altjackets")) && !street::offered(cat("swimsuit")) && !street::offered(cat("piercings")) &&
                                     !street::offered(kHead) && !street::offered(0));
    for (const char* const kind : street::kFirstKinds)
        check("street: a title of the dresser", std::any_of(std::begin(dresser::kCategories), std::end(dresser::kCategories), [&](const auto& c) { return std::string(c.title) == kind; }), kind);
    check("street: colours", std::string(street::colourIn("Leather, Black & Tan")) == "black" && std::string(street::colourIn("Gray")) == "grey" && !*street::colourIn("Titanium Shredder") && !*street::colourIn(""));
    const auto people = street::sourcesOf({{1, "a_m_m_aa_golfer_sport_mixed_mid_00"}, {2, "a_m_o_aa_golfer_sport_mixed_mid_00"}, {3, "a_m_m_aa_hiker_casual_mixed_mid_00"}, {1, "a_m_m_aa_golfer_sport_mixed_mid_00"}},
                                          {{"Police officer (man) 2", 10, Job::police, false}, {"Police officer (man) 3", 11, Job::police, false}, {"Bank guard (man)", 12, Job::guards, false}, {"Paramedic (woman)", 13, Job::rescue, true}}, false);
    std::string order;
    for (const auto& p : people) order += num(static_cast<int64_t>(p.model)) + " ";
    check("street: everybody once, the groups in turns", order == "1 3 10 2 12 11 " && people[2].origin == "Police officer", order);
}
void streetClothes() {
    ready();
    streetKnows();
    street::more(3), run(5000);
    check("street: closed, nobody is read", !street::reading() && !w->spawned && street::wear({}).outcome == Outcome::refused);
    street::allow(true), run(5000);
    check("street: open, still nobody is read", !w->spawned && street::people() == 6 && !street::readSoFar(), num(street::people()));
    streetRead(2);
    const auto& found = street::found();
    std::string names;
    for (const auto& i : found.items()) names += street::nameOf(i) + " (" + i.origin + "); ";
    check("street: two were read, one after the other", street::readSoFar() == 2 && w->spawned == 2 && !hidden() && clothes(you()) == kOwnClothes);
    check("street: their pieces, without those of the shop, for women, and swimwear", names == "Gloves 1, black (Golfer); Belts 1 (Golfer); Rings 1 (Biker); Pants 1 (Biker); ", names);
    check("street: the kinds in their order", found.kinds().size() == 4 && std::string(found.kinds()[0].title) == "Gloves" && std::string(found.kinds()[1].title) == "Rings" && std::string(found.kinds()[3].title) == "Pants");
    check("street: nobody was told", g_notes.empty(), g_notes);
    const street::Item glove = *found.find(kGlove), ring = *found.find(kRing);
    check("street: on its way", street::wear(glove).outcome == Outcome::waiting), whole();
    street::wear(ring), whole();
    check("street: both on, with the look they came from", wears(you(), kGlove) && wears(you(), kRing) && street::isOurs(kGlove) && dresser::modelWith(kGlove) == kGolfer && dresser::modelWith(kRing) == kBiker);
    run(20000);
    check("street: they stay", wears(you(), kGlove) && wears(you(), kRing));
    street::allow(false), run(20000);
    check("street: closed, your own clothes are back", clothes(you()) == kOwnClothes && dresser::ours().empty() && !hidden());
}
void streetInTheStudio() {  // 2026-12-27, question 556: the page stands in a studio, and its camera kept everybody but the first from being read
    ready(), streetKnows(), street::allow(true), w->studio = true;
    streetRead(3);
    check("street: read while the studio films", street::readSoFar() == 3 && !street::reading() && !hidden(), num(street::readSoFar()));
    if (const auto* glove = street::found().find(kGlove)) street::wear(*glove), whole();
    check("street: put on while the studio films", wears(you(), kGlove));
    street::allow(false), run(20000);
    check("street: closed, off again though the studio films", clothes(you()) == kOwnClothes && dresser::ours().empty());
    check("street: nothing was in the way, the log says nothing of waiting", g_log.find("waits, ") == std::string::npos, g_log);

    ready(), streetKnows(), street::allow(true), w->playing = false, street::more(1), run(4000);
    check("street: a scene, not told at once", !w->spawned && g_log.find("waits, ") == std::string::npos, g_log);
    run(30000);
    const std::string told = "street clothes: waits, a scene of the game has the picture";
    check("street: after some seconds the log says why it waits, once", !w->spawned && g_log.find(told) != std::string::npos && g_log.find(told) == g_log.rfind(told), g_log);
    w->playing = true, run(60000, [] { return !street::reading(); });
    check("street: then it goes on and says so", street::readSoFar() == 1 && g_log.find("street clothes: goes on after ") != std::string::npos, g_log);

    ready(), streetKnows(), street::allow(true), w->keepAlive = 100000, street::more(2), run(30000);
    check("street: a person the game does not delete is the reason in the log", w->spawned == 1 && g_log.find("waits, the person before is not deleted yet") != std::string::npos, g_log);
}
void streetStops() {
    ready(), streetKnows(), street::allow(true);
    streetRead(99);
    check("street: everybody once, then it ends", street::readSoFar() >= 4 && !street::reading() && !hidden(), num(street::readSoFar()));
    const int spawned = w->spawned;
    streetRead(3);
    check("street: nobody a second time", w->spawned == spawned);
    ready(), streetKnows(), street::allow(true), w->spawn = 3;
    streetRead(2);
    check("street: nobody came, the next one is tried", !street::readSoFar() && !street::reading() && !hidden() && clothes(you()) == kOwnClothes);
    ready(), streetKnows(), street::allow(true), street::more(5), run(400), street::allow(false), run(30000);
    check("street: closed in the middle", !street::reading() && !hidden() && w->spawned <= 1);
    ready(), streetKnows(), street::allow(true), streetRead(1);
    dresser::wearPiece(one(kJacket), true), whole(), street::wear(*street::found().find(kGlove)), whole();
    street::allow(false), run(20000);
    check("street: closed, a jacket from elsewhere stays", wears(you(), kJacket) && !wears(you(), kGlove));
    for (int at = 1; at < 300; ++at) {
        ready(), streetKnows(), street::allow(true);
        g_calls = 0, g_faultAt = at;
        streetRead(2);
        const bool reached = g_calls >= at;
        g_faultAt = 0, run(20000);
        if (street::reading() || hidden()) return void(check("street: a fault leaves nobody behind", false, "call " + num(at)));
        if (!reached) break;
    }
    check("street: a fault leaves nobody behind", true);
}

// ---- The look from before, in its file --------------------------------------------------------------------------------------
void lookBefore() {
    using lookbefore::Do, lookbefore::todo;
    const lookbefore::Now studio{false, true, false, true, false, false};
    check("before: kept while a studio films", todo(studio) == Do::keep && todo({false, false, false, true, true, true}) == Do::keep);
    check("before: not in a load, a scene or while something is put on", todo({true, true, false, true}) == Do::wait && todo({false, true, true, true}) == Do::wait);
    check("before: offered and cleared away only while you play", todo({false, false, false, false, true, true}) == Do::compare && todo({false, true, false, false, true, true}) == Do::wait &&
                                                                       todo({false, false, false, false, false, true}) == Do::tidy && todo({false, true, false, false, false, true}) == Do::wait && todo({}) == Do::wait);
    lookbefore::Kept kept, back;
    kept.model = kJason;
    kept.own.clothes = {{kShirt, 5, cat("tshirts"), 0}, {kTrousers, 0, cat("pants"), kPolice}};
    kept.ours.clothes = {{kGlove, 2, cat("gloves"), 0}};
    const std::string text = lookbefore::textOf(kept);
    check("before: written and read", lookbefore::read(text, back) && back.model == kJason && back.own.clothes.size() == 2 && back.own.clothes[0].pack == 5 && back.own.clothes[1].from == kPolice && back.ours.clothes[0].item == kGlove);
    check("before: half a file is none", !lookbefore::read(text.substr(0, text.size() / 2), back) && !lookbefore::read("", back) && back.model == kJason);
    const auto wearing = [](std::vector<uint32_t> goods) {
        lookbefore::Pieces all;
        for (const uint32_t g : goods) all.push_back(dresser::pieceOf(g, 0, kGoods.at(g).category));
        return all;
    };
    check("before: your own look, nothing to offer", !lookbefore::worthOffering(back, wearing({kFaceA, kHairA, kShirt, kTrousers})) && !lookbefore::worthOffering(back, wearing({kFaceA, kJacket})));
    check("before: still in something of the menu", lookbefore::worthOffering(back, wearing({kFaceA, kHairA, kShirt, kGlove})));
    kept.own.looks = {{kHairA, 0, kHair, 0}}, kept.ours.looks = {{kHairB, 0, kHair, 0}};
    lookbefore::read(lookbefore::textOf(kept), back);
    check("before: hair counts too", back.own.looks.size() == 1 && lookbefore::worthOffering(back, wearing({kHairB, kShirt})) && lookbefore::worthOffering(back, wearing({kFaceA, kShirt})) && !lookbefore::worthOffering(back, wearing({kHairA, kShirt})));

    ready();  // a new start: the game shows you in the menu's hair and gloves
    you().worn = {{kFaceA, 0}, {kHairB, 0}, {kShirt, 5}, {kGlove, 2}};
    dresser::rememberOwn(kJason, lookbefore::fromKept(back.own.clothes));
    check("before: the way back begins", dresser::ownLook().ok());
    salon::giveBack(kJason, lookbefore::fromKept(back.own.looks));
    run(60000);
    check("before: the old look is on again", clothes(you()) == std::set<uint32_t>{kShirt, kTrousers} && hairs() == Parts{kHairA} && !salon::changed(), shownSet(clothes(you())) + salon::last());
}

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    rules();
    names();
    lists();
    scan();
    clothesOnly();
    wholeLook();
    singlePieces();
    sets();
    comesBack();
    comesBackLate();
    face();
    ownNote();
    setsLater();
    setsOrigins();
    originsOfTwo();
    sequences();
    readings();
    halfWay();
    building();
    endings();
    hiddenAndLoads();
    kits();
    faults();
    afterLoads();
    forMods();
    piecesOfALook();
    nobody();
    vest();
    neverOut();
    salonRules();
    hairAndTattoos();
    hairThatFails();
    hairAndLoads();
    hairAndClothes();
    hairFaults();
    streetRules();
    streetClothes();
    streetInTheStudio();
    streetStops();
    lookBefore();
    return vtest::finish("dressertest");
}
