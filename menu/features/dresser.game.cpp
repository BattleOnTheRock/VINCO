#include "dresser.game.h"
#include <cstdio>
#include <cstring>
#include "../../sdk/vinco/invoke.h"
#include "../fault_guard.h"
#include "../game/image.h"
#include "../game/ledger_rules.h"  // the list of bodies
#include "../host.h"

namespace vinco::dresser::game {
namespace {

// ---- The game's routines: first_bytes.h has their first bytes ---------------------------------------------------------------
struct alignas(16) Hook {  // "tell me when it is done": context, call, copy of the context, end. All zero tells nobody
    const void* context = nullptr;
    uint64_t call = 0, copy = 0, end = 0;
};
struct alignas(16) Floats {
    float value[4] = {};
};
static_assert(sizeof(Key) == 16 && sizeof(Hook) == 32 && sizeof(Floats) == 16, "as the game reads them");

constexpr uint32_t kBodyOf = 0x526E340, kPieceKey = 0x1A67930, kPieceHere = 0x19E4DD0, kFetchPiece = 0x07A0E80, kModelByKey = 0x00BF810, kLookKey = 0x5B56080,
                   kLookRecord = 0x2778940, kDress = 0x19E4E60, kPartsOf = 0x0FE83B0;
constexpr uint32_t kBindBuild = 0x1AD8A60, kStartBuild = 0x27993D0, kWhenBuilt = 0x384FD20, kWhenFailed = 0x2799220, kCopy20 = 0x2FA9450, kCopy4 = 0x13B41F0,
                   kNothing = 0x0004380;
constexpr uint32_t kClothes[] = {kBodyOf, kPieceKey, kPieceHere, kFetchPiece, kModelByKey, kLookKey, kLookRecord, kDress, kPartsOf};
constexpr uint32_t kBuild[] = {kBindBuild, kStartBuild, kWhenBuilt, kWhenFailed, kCopy20, kCopy4, kNothing};
constexpr uint32_t kBodies = 0xABB6918;  // data: the list of bodies

using BodyOf = uint64_t (*)(const Entity*);
using PieceKey = void (*)(Key*, uint32_t goods, uint32_t kind, uint32_t variant);
using PieceHere = uint8_t (*)(const Key*);
using FetchPiece = void (*)(Key* taken, const Key*, uint32_t, const Floats*, const Hook*, const Hook*);
using ModelByKey = uint64_t (*)(uint64_t key, uint32_t* number, uint8_t);
using LookKey = void (*)(Key*, uint32_t model, uint32_t look);
using LookRecord = uint64_t (*)(const Key*);
using DressIn = uint8_t (*)(uint64_t body, const Key*, uint8_t, uint64_t stamp, const Hook*, const Hook*);
using PartsOf = uint64_t (*)(uint32_t id);
using BindBuild = uint8_t (*)(uint64_t body, uint32_t number);
using StartBuild = uint8_t (*)(uint32_t number, uint8_t, const Hook* built, const Hook* failed);

// Places in the game's memory.
constexpr uint32_t kModelIn = 0x20, kIdIn = 0x9C;           // in a body
constexpr uint32_t kFiledIn = 0x21C, kKindIn = 0x264;       // in the record of a model
constexpr uint32_t kStampIn = 0x3D8;                        // in the record of a look
constexpr uint32_t kCountIn = 0x160, kBlocksIn = 0x168;     // in the record of what is worn: how many, and right there the pointers to blocks of three
constexpr uint32_t kGoodsIn = 0x50;                         // in a definition; the category follows
constexpr uint32_t kNoModel = 0x3FFFFF;                     // these bits of a model's number say which one, all set: none
constexpr uint32_t kFaultsInRow = 3;

struct State {
    Finder finder = nullptr;
    int clothes = -1, build = -1;  // compared: 1 as we know it, 0 not, -1 not looked yet
    bool off = false, buildOff = false;
    uint32_t unread = 0;  // times in a row that your clothes could not be read
    uint32_t bodyless = 0, others = 0;                             // the same for a body of yours that was not found, and for other people
    bool saidUnread = false, saidBodyless = false, saidOthers = false;  // each said once a session
    bool saidLeftOut[2] = {};  // the same, once for you and once for other people
} g;

void log(const std::string& text) { host::logLine("VINCO: clothes: " + text); }
std::string hex(uint64_t v) {
    char b[24];
    snprintf(b, sizeof b, "0x%llX", static_cast<unsigned long long>(v));
    return b;
}
uint64_t find(uint32_t id) { return g.finder ? g.finder(id) : image::at(id); }
uint64_t data(uint32_t rva) { return g.finder ? g.finder(rva) : image::place(rva); }
template <class F>
F function(uint32_t id) {
    return reinterpret_cast<F>(find(id));
}
template <std::size_t N>
bool same(int& compared, const uint32_t (&ids)[N], const char* what) {
    if (compared >= 0) return compared == 1;
    if (!g.finder && !image::known()) return false;  // another build stays another one, but say so only when somebody asks for it
    std::string other;
    for (const uint32_t id : ids)
        if (!find(id)) other += " game+" + hex(id);
    if (!other.empty()) log(std::string(what) + " needs the code of build 1.0.2.1, and this differs:" + other);
    return (compared = other.empty()) == 1;
}

// ---- Faults -----------------------------------------------------------------------------------------------------------
void fault(const char* where, unsigned long code) {
    if (g.off) return;
    g.off = true;
    ::vhfault::guard(::vhfault::Guard::uniforms);
    log(std::string("FAULT ") + hex(code) + " in " + where + " - switched off for this session");
    host::notify("Uniforms: switched off for this session after a fault (see the VINCOHook log)");
}
template <class F>
bool call(const char* where, F&& f) {
    unsigned long code = 0;
    if (g.off) return false;
    if (image::guarded(f, &code)) return true;
    fault(where, code);
    return false;
}
void nativeWent(const char* where) {
    if (vinco::lastCall == VINCO_CALL_FAULT) fault(where, vinco::lastFault);
}
bool buildFault(const char* where, unsigned long code) {
    g.buildOff = true;
    log(std::string("FAULT ") + hex(code) + " in " + where + " - looks are not built anew any more in this session");
    host::notify("Uniforms: after a fault the skin under clothes that come off is not renewed any more in this session (see the VINCOHook log)");
    return false;
}

// ---- What somebody wears ----------------------------------------------------------------------------------------------
struct Entry {
    uint64_t definition, record, rest[3];
};
struct Block {
    Entry entry[3];
};
static_assert(sizeof(Block) == 0x78, "three entries of 0x28 bytes");
bool variantOf(uint64_t record, uint32_t goods, uint32_t& variant) {  // somewhere in the record stands the piece's key
    variant = 0;
    if (!record) return true;
    uint8_t bytes[0x20 + 12];
    if (!image::copyOut(record, bytes, sizeof bytes)) return false;
    for (std::size_t at = 0; at <= 0x20; at += 4) {
        uint32_t id;
        std::memcpy(&id, bytes + at, sizeof id);
        if (id != goods || bytes[at + 11] != 0xFF) continue;
        std::memcpy(&variant, bytes + at + 4, sizeof variant);
        break;
    }
    return true;
}

// ---- Building a look anew ---------------------------------------------------------------------------------------------
struct Built {  // what the game's own function gets when the look is there
    uint32_t person, number;
    uint8_t zero, pad[3];
    uint32_t none[2];
};
static_assert(sizeof(Built) == 0x14, "as many bytes as the game copies");
// The number by which the game's own functions know a body: its flags and its place in the list.
uint32_t personNumber(const Body& body) {
    uint64_t list = 0;
    ledger::BodyList bodies;
    if (!image::read(data(kBodies), list) || !image::read(list, bodies.first) || !image::read(list + 0x08, bodies.size) || !image::read(list + 0x0C, bodies.count) ||
        !image::read(list + 0x28, bodies.flags) || !image::read(list + 0x30, bodies.alive))
        return 0;
    const int64_t entry = ledger::entryOf(body.at, bodies);
    uint32_t flags = 0;
    if (entry < 0 || !image::read(bodies.flags + static_cast<uint64_t>(entry) * 4, flags) || !ledger::isAlive(flags, bodies.alive)) return 0;
    return (flags & 0xFFFE0000u) | static_cast<uint32_t>(entry);
}
// What stands at the count and behind it: with it the log alone shows whether the record is another one than we think.
std::string around(uint64_t list) {
    uint64_t raw[6] = {};
    if (!image::copyOut(list + kCountIn, raw, sizeof raw)) return "nothing can be read there";
    std::string text = "at +0x160:";
    for (const uint64_t v : raw) text += " " + hex(v);
    return text;
}
void giveBack(uint32_t number) { vh::invoke<void>(0x8D7FC24751107432ull, number); }  // _RELEASE_OUTFIT_COLLECTION

}  // namespace

bool ready() { return !g.off && same(g.clothes, kClothes, "putting clothes on"); }
bool buildReady() { return !g.off && !g.buildOff && same(g.build, kBuild, "building a look anew"); }
bool resting() { return g.unread >= kFaultsInRow; }
void wake() { g.unread = 0; }

std::optional<Body> bodyOf(const Ped& person) {
    if (!person.valid() || !ready()) return {};
    alignas(16) const Entity who = person;
    Body body;
    if (!call("the ped lookup", [&] { body.at = function<BodyOf>(kBodyOf)(&who); }) || !image::plausible(body.at)) return {};
    uint32_t word = 0;
    if (!image::read(body.at + kModelIn, body.model) || !image::plausible(body.model) || !image::read(body.model + kKindIn, word)) return {};
    body.kind = bodyKind(word);
    return body;
}
std::optional<Key> keyOf(const Body& body, uint32_t goods, uint32_t variant) {
    Key key;
    if (!goods || !ready() || !call("the key of a piece", [&] { function<PieceKey>(kPieceKey)(&key, goods, body.kind, variant); }) || key.id != goods) return {};
    key.third = (key.third & 0xFFFFu) | 0xFF0F0000u;  // byte 10: all levels of detail, byte 11: always 0xFF
    return key;
}
namespace {
bool model(uint64_t key, uint64_t& record, uint32_t& number) {
    record = 0, number = kNoModel;
    if (!key || !ready() || !call("the model lookup", [&] { record = function<ModelByKey>(kModelByKey)(key, &number, 1); })) return false;
    number &= kNoModel;
    return image::plausible(record) && number != kNoModel;
}
}  // namespace
bool knows(uint64_t key) {
    uint64_t record;
    uint32_t number;
    return model(key, record, number);
}
std::optional<uint32_t> kindOfModel(uint64_t key) {
    uint64_t record;
    uint32_t number, word = 0;
    if (!model(key, record, number) || !image::read(record + kKindIn, word)) return {};
    return bodyKind(word);
}
std::optional<Key> keyOfLook(uint64_t modelKey, uint32_t look) {
    uint64_t record;
    uint32_t number, filed = 0;
    if (!model(modelKey, record, number) || !image::read(record + kFiledIn, filed) || !filed) return {};
    Key key;
    if (!call("the key of a look", [&] { function<LookKey>(kLookKey)(&key, number, look); }) || !key.id || key.second != filed) return {};
    return key;
}
int looksOf(uint64_t modelKey) {  // past the last one the game begins with the first one again
    const std::optional<Key> first = keyOfLook(modelKey, 0);
    if (!first) return 0;
    int n = 1;
    for (; n < kMostLooks; ++n) {
        const std::optional<Key> next = keyOfLook(modelKey, static_cast<uint32_t>(n));
        if (!next || next->id == first->id) break;
    }
    return n;
}
bool here(const Key& key) {
    uint8_t yes = 0;
    return ready() && call("the look for files", [&] { yes = function<PieceHere>(kPieceHere)(&key); }) && yes != 0;
}
bool fetch(const Key& key) {
    if (!ready()) return false;
    Key taken;
    const Floats zero;
    const Hook nobody[2];  // nothing of ours may stay inside the game
    return call("the request for files", [&] { function<FetchPiece>(kFetchPiece)(&taken, &key, 0, &zero, &nobody[0], &nobody[1]); }) && taken == key;
}
bool wear(const Ped& person, const Key& key) {
    if (!ready()) return false;
    const bool taken = vh::invoke<bool>(0x33E80177B03DA5B6ull, person, static_cast<uint64_t>(key.second) << 32 | key.id, key.third, TRUE);
    nativeWent("putting a piece on");
    return taken;
}
void takeOff(const Ped& person, uint32_t goods) {
    if (!person.valid() || !goods) return;
    vh::invoke<void>(0xD91AA37E72B91618ull, person, goods);
    nativeWent("taking a piece off");
}

Dressed dress(const Body& body, const Key& look) {
    if (!ready()) return Dressed::refused;
    uint64_t record = 0, stamp = 0;
    if (!call("the record of a look", [&] { record = function<LookRecord>(kLookRecord)(&look); })) return Dressed::refused;
    if (!image::plausible(record) || !image::read(record + kStampIn, stamp)) return Dressed::notYet;
    uint8_t taken = 0;
    const Hook nobody[2];
    if (!call("the dressing", [&] { taken = function<DressIn>(kDress)(body.at, &look, 2, stamp, &nobody[0], &nobody[1]); })) return Dressed::refused;
    return taken ? Dressed::done : Dressed::refused;
}

std::optional<std::vector<Piece>> wornIn(uint64_t list, std::string* why) {
    const auto stop = [&](const std::string& text) {
        if (why) *why = text;
        return std::nullopt;
    };
    uint32_t count = 0;
    if (!image::plausible(list)) return stop("no record of it (" + hex(list) + ")");
    const std::string record = "the record " + hex(list);
    if (!image::read(list + kCountIn, count)) return stop(record + ": the number of pieces cannot be read");
    if (count > kMostPieces) return stop(record + ": " + std::to_string(count) + " pieces, more than there can be");
    const std::string pieces = record + ", " + std::to_string(count) + " pieces: ";
    uint64_t blocks[(kMostPieces + 2) / 3];  // the pointers stand in the record itself, one after the other
    const uint32_t some = (count + 2) / 3;
    if (some && !image::copyOut(list + kBlocksIn, blocks, some * sizeof blocks[0])) return stop(pieces + "the pointers to its " + std::to_string(some) + " blocks cannot be read");
    std::vector<Piece> all;
    all.reserve(count);
    uint32_t lost = 0;
    std::string first;  // the first piece that could not be read: the others count
    for (uint32_t i = 0; i < count;) {
        const uint32_t b = i / 3;
        const auto in = [&] { return pieces + "block " + std::to_string(b + 1) + " of " + std::to_string(some) + " (" + hex(blocks[b]) + ")"; };
        Block block;
        if (!image::plausible(blocks[b]) || !image::copyOut(blocks[b], &block, sizeof block)) return stop(in() + " cannot be read");
        for (uint32_t k = 0; k < 3 && i < count; ++k, ++i) {
            const Entry& entry = block.entry[k];
            uint32_t word[2] = {}, variant = 0;  // goods, category
            if (!entry.definition) continue;
            const bool named = image::copyOut(entry.definition + kGoodsIn, word, sizeof word);
            if (!named || !variantOf(entry.record, word[0], variant)) {
                if (!lost++) first = in() + ", entry " + std::to_string(k + 1) + ": its " + (named ? "record " + hex(entry.record) : "definition " + hex(entry.definition)) + " cannot be read";
                continue;
            }
            if (word[0]) all.push_back(pieceOf(word[0], variant, word[1]));
        }
    }
    if (lost && all.empty()) return stop(first);
    if (why) *why = lost ? std::to_string(lost) + " left out: " + first : "";
    return all;
}
std::optional<std::vector<Piece>> worn(const Ped& person) {
    const bool you = person == host::me();
    if (you && resting()) return {};
    const std::optional<Body> body = bodyOf(person);
    if (!body) {  // nobody there, or not ready; between two scenes that is nothing to speak of
        if (you && person.valid() && ready() && host::playing() && ++g.bodyless == kFaultsInRow && !g.saidBodyless)
            g.saidBodyless = true, log("what you wear is not known: no body of yours was found three times in a row");
        return {};
    }
    if (you) g.bodyless = 0;
    std::optional<std::vector<Piece>> all;
    std::string why = "the number of the body at " + hex(body->at) + " cannot be read";
    uint32_t id = 0;
    uint64_t list = 0;
    if (image::read(body->at + kIdIn, id)) {
        why = "the game gives no record for the number " + hex(id);
        // 0: no entry, a body that is being removed; the lookup would answer with somebody else's list.
        if (id && !call("the list of clothes", [&] { list = function<PartsOf>(kPartsOf)(id); })) return {};  // said, and off
        if (list) all = wornIn(list, &why);
        if (bool& said = g.saidLeftOut[you ? 0 : 1]; all && !why.empty() && !said) said = true, log(std::string("what ") + (you ? "you wear" : "somebody else wears") + " was read without some of it: " + why);
        if (!all && image::plausible(list)) why += "; " + around(list);
    }
    if (!you) {  // somebody else may just go
        if (all) g.others = 0;
        else if (++g.others == kFaultsInRow && !g.saidOthers) g.saidOthers = true, log("what somebody else wears could not be read three times in a row: " + why);
        return all;
    }
    if (all) return g.unread = 0, all;
    if (++g.unread == kFaultsInRow) {
        log(std::string("what you wear could not be read three times in a row - not asked again until the next load") + (g.saidUnread ? "" : ": " + why));
        g.saidUnread = true;
    }
    return all;
}

bool build(const Ped& person) {
    const std::optional<Body> body = bodyOf(person);
    if (!body || !buildReady()) return false;
    const auto no = [](const char* why) { return log(std::string("the look is not built anew: ") + why), false; };
    const uint32_t name = personNumber(*body);
    if (!name) return no("you are not in the list of bodies");
    const uint32_t number = vh::invoke<uint32_t>(0xF3C87E2F9F2FF6B1ull);  // _REQUEST_OUTFIT_COLLECTION
    if (vinco::lastCall == VINCO_CALL_FAULT) return buildFault("a new number", vinco::lastFault);
    if (!number || (number & 0xFFFF) == 0xFFFF) return no("no number for it");
    const bool filled = vh::invoke<bool>(0x01905CE10F8F2159ull, person, number);
    if (vinco::lastCall == VINCO_CALL_FAULT) return giveBack(number), buildFault("filling it", vinco::lastFault);
    if (!filled) return giveBack(number), no("it could not be filled");
    unsigned long code = 0;
    uint8_t yes = 0;
    if (!image::guarded([&] { yes = function<BindBuild>(kBindBuild)(body->at, number); }, &code)) return giveBack(number), buildFault("binding it", code);
    if (!yes) return giveBack(number), no("the game did not bind it");

    // The game copies what the first two point to before it returns.
    const Built done{name, number, 0, {}, {}};
    const Hook built{&done, find(kWhenBuilt), find(kCopy20), find(kNothing)}, failed{&number, find(kWhenFailed), find(kCopy4), find(kNothing)};
    yes = 0;
    if (!image::guarded([&] { yes = function<StartBuild>(kStartBuild)(number, 1, &built, &failed); }, &code)) return buildFault("the start", code);  // whose it is now nobody knows
    if (!yes) return giveBack(number), no("the game did not start");
    log("your look is built again");
    return true;
}

// ---- On its way -------------------------------------------------------------------------------------------------------
void Load::begin(uint32_t goods, uint32_t variant, const uint64_t (&models)[2], uint64_t now) {
    goods_ = goods, variant_ = variant, models_[0] = models[0], models_[1] = models[1];
    known_ = taken_ = false, since_ = now, ask_ = now;
}
Load::Step Load::step(const Ped& person, uint64_t now) {
    const bool late = now - since_ >= kPieceMs, ask = now >= ask_;
    if (ask) ask_ = now + kFetchAgain;
    const std::optional<Body> body = bodyOf(person);
    const std::optional<Key> key = body ? keyOf(*body, goods_, variant_) : std::nullopt;
    if (!key) {
        if (body && !models_[0] && !models_[1]) return Step::noKey;
        if (late) return Step::noKit;
        for (const uint64_t model : models_)
            if (ask && model)
                if (const std::optional<Key> look = keyOfLook(model, 0)) fetch(*look);
        return Step::waiting;
    }
    if (!known_) {  // from here on it has the whole time for its files
        known_ = true;
        if (now != since_) return since_ = now, ask_ = now, step(person, now);
    }
    if (here(*key)) return wear(person, *key) ? Step::on : Step::refused;
    if (late) {
        if (!taken_) log("the game never took the request for the files of " + hex(goods_));
        return Step::late;
    }
    if (ask) taken_ = fetch(*key) || taken_;
    return Step::waiting;
}

void Dress::begin(const Key& look, uint64_t now) { look_ = look, refused_ = false, since_ = next_ = ask_ = now; }
Dress::Step Dress::step(const Body& body, uint64_t now) {
    if (now < next_) return Step::waiting;
    next_ = now + kLookStep;
    if (now >= ask_) ask_ = now + kFetchAgain, fetch(look_);
    if (here(look_) || now - since_ >= kLookFirst) {
        const Dressed went = dress(body, look_);
        if (went == Dressed::done) return Step::on;
        refused_ = went == Dressed::refused;
    }
    return now - since_ < kLookMs ? Step::waiting : refused_ ? Step::refused : Step::noFiles;
}

void startAnew(Finder finder) { g = State{}, g.finder = finder; }

}  // namespace vinco::dresser::game
