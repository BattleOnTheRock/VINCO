#include "goods.h"
#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "../host.h"
#include "../text_core.h"

namespace vinco::goods {
namespace {

using textcore::hashDone, textcore::hashOn;

// ---- Where things stand in the game's memory (build 1.0.2.1) ----------------------------------------------------------
constexpr uint32_t kDatabase = 0xABB75A0;  // a pointer; 0 while the game has not loaded its goods
struct TableAt {
    uint32_t pointer, count, bytes;  // in the database; the count has 16 bits
};
constexpr TableAt kGoods{0x58, 0x60, 0x68}, kEffects{0x30, 0x38, 28}, kLabels{0x110, 0x118, 0x30};
constexpr uint32_t kLabelBytes = 0x18, kOfferBytes = 12, kTypeBytes = 0x38;
constexpr uint32_t kFewest = 1000;           // goods; less is not the game's list
constexpr int kMayLose = 100;                // entries that cannot be read: in the last round they are left out, before that they cost the round
constexpr std::size_t kMostNumbers = 4u << 20;  // tags and slots together
constexpr uint64_t kNamesWithin = 10000000;  // microseconds we wait for the words before the list comes out without them
constexpr uint64_t kMissingAgain = 60000;    // ms: texts come with files the game loads later
constexpr uint64_t kWordsWithin = 30000;     // ms the words of the weapons may take before their parts are put in order without them
constexpr uint64_t kBeside = 300;            // microseconds of a tick for these words and this order: the vehicle parts are read meanwhile
constexpr uint64_t kTellAgain = 2000;        // ms between two times that version() goes up because of words that came late

struct Range {
    uint32_t at = 0, count = 0;
};
struct TypeOf {  // what a kind of good offers and where it fits; many goods share one
    Range offers, fits;
};
struct Detail {  // of weapons, their parts, finishes, clothes, cosmetics and collectibles
    uint32_t good, type;
    Range tags;
    Change change;
};
struct Label {
    uint32_t good, kind, text;
};
struct Pair {
    uint32_t first, second;
};
struct ByGood {
    bool operator()(const Label& a, const Label& b) const { return a.good < b.good; }
};
struct ByFirst {
    bool operator()(const Pair& a, const Pair& b) const { return a.first < b.first; }
    bool operator()(const Pair& a, uint32_t b) const { return a.first < b; }
    bool operator()(uint32_t a, const Pair& b) const { return a < b.first; }
};
constexpr uint32_t kNone = 0xFFFFFFFF;

bool isPart(const Good& g) { return g.cls == cls::weaponPart || (g.cls == cls::weaponDecoration && familyOf(g.type) == Family::none); }
bool isFinishGood(const Good& g) { return g.cls == cls::weaponDecoration && familyOf(g.type) != Family::none; }
bool ofGuns(const Good& g) { return g.cls == cls::weapon || g.cls == cls::weaponPart || g.cls == cls::weaponDecoration; }

}  // namespace

struct Catalogue::Facts {
    std::vector<Good> goods;         // by hash
    std::vector<Detail> details;     // by good
    std::vector<uint32_t> numbers;   // tags and slots, see Range
    std::vector<TypeOf> types;
    std::vector<Label> labels;       // by good
    std::vector<uint32_t> labelsOf;  // where those of each good begin, and the end
    std::vector<Pair> slotTypes;     // slot -> type that fits into it
    std::vector<Pair> typeParts;     // type -> weapon part or finish
    std::vector<Pair> linked;        // vehicle part or preset -> good
    std::vector<uint32_t> clothes, cosmetics, weapons, standouts, tyres;

    uint32_t indexOf(uint32_t hash) const {
        const auto i = std::lower_bound(goods.begin(), goods.end(), hash, [](const Good& g, uint32_t h) { return g.hash < h; });
        return i != goods.end() && i->hash == hash ? static_cast<uint32_t>(i - goods.begin()) : kNone;
    }
    const Detail* detail(uint32_t good) const {
        const auto i = std::lower_bound(details.begin(), details.end(), good, [](const Detail& d, uint32_t g) { return d.good < g; });
        return i != details.end() && i->good == good ? &*i : nullptr;
    }
    const TypeOf* typeOf(uint32_t hash) const {
        const uint32_t i = indexOf(hash);
        const Detail* const d = i == kNone ? nullptr : detail(i);
        return d && d->type != kNone ? &types[d->type] : nullptr;
    }
    uint32_t text(uint32_t good, uint32_t kind) const {
        for (uint32_t i = labelsOf[good]; i < labelsOf[good + 1]; ++i)
            if (labels[i].kind == kind) return labels[i].text;
        return 0;
    }
    View<uint32_t> part(const Range& r) const { return {numbers.data() + r.at, r.count}; }
    static View<Pair> with(const std::vector<Pair>& list, uint32_t first) {
        const auto r = std::equal_range(list.begin(), list.end(), first, ByFirst{});
        return {list.data() + (r.first - list.begin()), static_cast<std::size_t>(r.second - r.first)};
    }
};
namespace {
using Facts = Catalogue::Facts;

// ---- Names ------------------------------------------------------------------------------------------------------------
// A tick has only some hundred words to give. Who asks for more gets "" for the rest, and a page asks once and keeps what it got. So the
// texts that are still being looked up are kept in mind here, and when words have come for some of them version() goes up. A text
// does that once: its words stay. One the game has no words for never does.
class Owed {
public:
    void add(uint32_t text) {
        if (known_.insert(text).second) texts_.push_back(text);
    }
    bool paid(uint64_t now) {  // some of them in each tick; true: words have come
        const Memory& m = memory();
        for (int n = 0; n < 256 && at_ < texts_.size(); ++n) {
            const uint32_t text = texts_[at_];
            const bool came = !m.waiting(text) && !m.words(text).empty();
            if (!came && m.waiting(text)) {
                ++at_;
                continue;
            }
            came_ |= came;
            known_.erase(text), texts_[at_] = texts_.back(), texts_.pop_back();
        }
        if (at_ < texts_.size()) return false;
        at_ = 0;
        if (!came_ || (!texts_.empty() && now - told_ < kTellAgain)) return false;
        came_ = false, told_ = now;
        return true;
    }
    void clear() { texts_.clear(), known_.clear(), at_ = 0, came_ = false, told_ = 0; }

private:
    std::vector<uint32_t> texts_;
    std::unordered_set<uint32_t> known_;
    std::size_t at_ = 0;
    bool came_ = false;
    uint64_t told_ = 0;
};
Owed g_owed;
std::string ask(uint32_t text) {
    std::string words = memory().words(text);
    if (words.empty() && memory().waiting(text)) g_owed.add(text);
    return words;
}
// The labels that may name a good, the best first.
template <class F>
bool nameLabels(const Good& g, F&& f) {
    return f(label::name) || f(label::shortName) || (ofGuns(g) && f(label::variant)) || f(label::title);
}
std::string wordsOf(const Facts& f, uint32_t good) {
    std::string words;
    nameLabels(f.goods[good], [&](uint32_t kind) {
        const uint32_t text = f.text(good, kind);
        return text && !(words = ask(text)).empty();
    });
    return words;
}
void namesOf(const Facts& f, uint32_t good, std::vector<uint32_t>& texts) {
    nameLabels(f.goods[good], [&](uint32_t kind) {
        if (const uint32_t text = f.text(good, kind)) texts.push_back(text);
        return false;
    });
}
void textsOf(const Facts& f, uint32_t good, std::vector<uint32_t>& texts) {  // whatever a page shows of a good besides its subject
    namesOf(f, good, texts);
    if (const uint32_t about = f.text(good, label::description)) texts.push_back(about);
    if (f.goods[good].cls != cls::weapon) return;
    for (const uint32_t kind : {label::cls, label::calibre, label::fireMode})
        if (const uint32_t text = f.text(good, kind)) texts.push_back(text);
}
struct Row {  // a good and what it is put in order by; equal ones go by their hash
    std::string key;
    uint32_t good;
    const char* words = "";
};
struct ByKey {
    bool operator()(const Row& a, const Row& b) const { return a.key != b.key ? a.key < b.key : a.good < b.good; }
};

// ---- Our order of the goods to give: by group, subject, name. It needs the words, so it takes some ticks --------------
class Order {
public:
    void start(std::shared_ptr<const Facts> facts) {
        facts_ = std::move(facts), rows_.clear(), asked_.clear(), lacking_.clear(), at_ = 0, do_ = kAsk, began_ = memory().micros();
        language_ = memory().changes();
    }
    bool running() const { return facts_ != nullptr; }
    unsigned language() const { return language_; }  // as changes() of the memory, when it began: another one now means other words
    void stop() { facts_ = nullptr; }
    const std::vector<uint32_t>& lacking() const { return lacking_; }  // goods with a name whose words the game did not have
    int percent() const { return do_ == kAsk ? 0 : do_ == kWait ? static_cast<int>(at_ * 90 / std::max<std::size_t>(asked_.size(), 1)) : 90; }

    LiveList::Go step() {  // done: made() is ready
        const Facts& f = *facts_;
        if (do_ == kAsk) {
            std::vector<uint32_t> texts;
            for (const std::size_t end = std::min(at_ + 512, f.goods.size()); at_ < end; ++at_) {
                const Good& g = f.goods[at_];
                if (g.group == Group::none) continue;
                const uint32_t i = static_cast<uint32_t>(at_);
                rows_.push_back({{}, i, ""});
                namesOf(f, i, texts);
                if (const uint32_t subject = f.text(i, label::group)) texts.push_back(subject);
            }
            memory().want(texts);
            asked_.insert(asked_.end(), texts.begin(), texts.end());
            if (at_ == f.goods.size()) at_ = 0, do_ = kWait;
        } else if (do_ == kWait) {
            for (int n = 0; at_ < asked_.size() && n < 256; ++at_, ++n)
                if (memory().waiting(asked_[at_])) {
                    if (memory().micros() - began_ < kNamesWithin) return LiveList::Go::rest;
                    at_ = asked_.size();  // nobody looks the names up, or it takes too long: it goes on without them
                    break;
                }
            if (at_ == asked_.size()) at_ = 0, do_ = kKeys;
        } else if (do_ == kKeys) {
            for (const std::size_t end = std::min(at_ + 32, rows_.size()); at_ < end; ++at_) {
                Row& r = rows_[at_];
                const std::string words = wordsOf(f, r.good);
                if (words.empty() && f.goods[r.good].named) lacking_.push_back(f.goods[r.good].hash);
                r.key = static_cast<char>('A' + static_cast<int>(f.goods[r.good].group));
                r.key += words.empty() ? '2' : '1';
                if (const uint32_t subject = f.text(r.good, label::group)) r.key += sortKey(ask(subject));
                r.key += '\x01', r.key += sortKey(words);
            }
            if (at_ == rows_.size()) sort_.start(rows_), do_ = kSort;
        } else if (sort_.step()) {
            std::vector<uint32_t> order;
            uint32_t ends[kGroupCount] = {};
            order.reserve(rows_.size());
            for (const Row& r : rows_) order.push_back(f.goods[r.good].hash), ++ends[static_cast<int>(f.goods[r.good].group)];
            for (int g = 1; g < kGroupCount; ++g) ends[g] += ends[g - 1];
            made_ = std::make_shared<const Catalogue>(facts_, std::move(order), ends);
            facts_ = nullptr, rows_ = {};
            return LiveList::Go::done;
        }
        return LiveList::Go::on;
    }
    std::shared_ptr<const Catalogue> made() { return std::move(made_); }

private:
    enum { kAsk, kWait, kKeys, kSort } do_ = kAsk;
    std::shared_ptr<const Facts> facts_;
    std::shared_ptr<const Catalogue> made_;
    std::vector<Row> rows_;
    std::vector<uint32_t> asked_;
    SlowSort<Row, ByKey> sort_;
    std::size_t at_ = 0;
    uint64_t began_ = 0;
    unsigned language_ = 0;
    std::vector<uint32_t> lacking_;
};

// ---- The parts and finishes of weapons by name -------------------------------------------------------------------------
// Put in order once, a little in each tick: some places take more than a thousand finishes, and a gun has several of them.
class ByName {
public:
    std::vector<uint32_t> place;     // of each good in that order; kNone: not one of them
    std::vector<const char*> names;  // in that order; none after the language has changed
    std::shared_ptr<const Facts> of;

    void start(std::shared_ptr<const Facts> facts) { facts_ = std::move(facts), rows_.clear(), sorting_ = false; }
    bool step() {  // true: `place` is ready
        const Facts& f = *facts_;
        if (!sorting_) {
            for (int n = 0; n < 32 && rows_.size() < f.typeParts.size(); ++n) {
                const uint32_t good = f.typeParts[rows_.size()].second;
                const std::string words = wordsOf(f, good);
                rows_.push_back({(words.empty() ? "2" : "1") + sortKey(words), good, kept(words)});
            }
            if (rows_.size() == f.typeParts.size()) sort_.start(rows_), sorting_ = true;
            return false;
        }
        if (!sort_.step()) return false;
        place.assign(f.goods.size(), kNone);
        for (std::size_t n = 0; n < rows_.size(); ++n) place[rows_[n].good] = static_cast<uint32_t>(n);
        names.clear();
        for (const Row& r : rows_) names.push_back(r.words);
        of = std::move(facts_), facts_ = nullptr, rows_ = {};
        return true;
    }
    const char* name(const Facts& f, uint32_t good) const {  // "": not known here
        return of.get() == &f && place[good] < names.size() ? names[place[good]] : "";
    }
    void clear() { place = {}, names = {}, of = facts_ = nullptr, rows_ = {}; }

private:
    std::shared_ptr<const Facts> facts_;
    std::vector<Row> rows_;
    SlowSort<Row, ByKey> sort_;
    bool sorting_ = false;
};
ByName g_byName;

// ---- The list everybody asks ------------------------------------------------------------------------------------------
std::mutex g_mutex;  // only round g_now: list() may be asked by any thread
std::shared_ptr<const Catalogue> g_now, g_before;
unsigned g_version = 0;

struct Sorted {  // what goes into a place, whichever gun it is on
    Kind kind = Kind::more;
    bool finish = false;
    std::vector<uint32_t> parts;  // by name
};
std::unordered_map<uint32_t, Sorted> g_places;
unsigned g_placesFor = 0;

void show(std::shared_ptr<const Catalogue> fresh) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_before = std::move(g_now);  // whoever still looks at something of it in this tick may do so
    g_now = std::move(fresh);
    ++g_version;
}
const Facts* facts() { return g_now ? &g_now->facts() : nullptr; }

// ---- Reading ----------------------------------------------------------------------------------------------------------
class Reader final : public LiveList {
public:
    Reader() : LiveList("the game's list of goods") {}
    bool wordsAreThere() const { return g_now && shownIn_ == memory().changes(); }

private:
    enum Do { kRoom, kCopy, kCheck, kEffectList, kWalk, kLabelList, kLabelWalk, kLabelSort, kSlotSort, kPartSort, kLinkSort, kGroupsOf, kOrder };
    struct Table {
        uint64_t pointer = 0;
        uint32_t count = 0;
        bool read = true;
    };
    struct Heads {
        uint64_t database = 0;
        Table goods, effects, labels;
    };

    void begin() override {
        facts_ = std::make_shared<Facts>(), do_ = kRoom, at_ = 0, lost_ = lostLabels_ = 0;
        block_ = {}, effects_ = {}, labels_ = {}, typeAt_.clear();
        if (order_.running()) order_.stop(), --language_;  // should this round be lost, the old list is put in order after it
    }
    void showOrder() { show(order_.made()), shownIn_ = order_.language(); }
    void forget() override { begin(), facts_ = nullptr, language_ = 0, followAnew(), missing_.clear(), nextMissing_ = 0; }
    void followAnew() { follow_ = kGuns, texts_.clear(), followAt_ = 0; }

    static Table table(uint64_t db, const TableAt& where) {
        Table t;
        uint16_t count = 0;
        t.read = memory().copy(db + where.pointer, &t.pointer, sizeof t.pointer) && memory().copy(db + where.count, &count, sizeof count);
        if (t.read) t.count = count;
        else t.pointer = 0;
        return t;
    }
    // Where the tables are. A head that cannot be read is not the head of an empty table: that would bring goods without names.
    Go heads(Heads& h) {
        const uint64_t place = memory().place(kDatabase);
        if (place && !memory().copy(place, &h.database, sizeof h.database)) return fail("the pointer to the lists cannot be read");
        if (!plausible(h.database)) return Go::later;
        h.goods = table(h.database, kGoods), h.effects = table(h.database, kEffects), h.labels = table(h.database, kLabels);
        if (!h.goods.read || !h.labels.read || (!h.effects.read && !lastRound())) return fail("where the lists are cannot be read");
        return h.goods.pointer ? Go::on : Go::later;
    }
    Go mark(uint64_t& sum) override {
        Heads h;
        const Go there = heads(h);
        if (there != Go::on) return there;
        sum = h.database;
        for (const Table* const t : {&h.goods, &h.effects, &h.labels}) sum = (sum ^ t->pointer) * 0x100000001B3ull, sum = (sum ^ t->count) * 0x100000001B3ull;
        if (!sum) sum = 1;
        return Go::on;
    }

    Go step() override {
        Facts& f = *facts_;
        switch (do_) {
        case kRoom: {
            Heads h;
            if (const Go there = heads(h); there != Go::on) return there;
            goods_ = h.goods, effectTable_ = h.effects, labelTable_ = h.labels;
            if (goods_.count < kFewest) return fail("the list has " + std::to_string(goods_.count) + " goods, that cannot be right");
            if (!plausible(goods_.pointer)) return fail("the list is not where it should be");
            block_.resize(goods_.count * std::size_t{kGoods.bytes});  // the memory in this tick, the copy in the next
            return next(kCopy, 1), Go::rest;
        }
        case kCopy: {
            if (!memory().copy(goods_.pointer, block_.data(), block_.size())) return fail("the list cannot be read");
            Heads after;
            if (heads(after) == Go::bad) return Go::bad;
            if (after.goods.pointer != goods_.pointer || after.goods.count != goods_.count) return fail("the game changed the list while it was copied");
            return next(kCheck, 3), Go::rest;
        }
        case kCheck: {
            uint32_t last = 0;
            for (std::size_t i = 0; i < goods_.count; ++i) {  // rising from entry to entry: a torn or foreign block is not
                const uint32_t hash = at<uint32_t>(block_.data(), i * kGoods.bytes);
                if (i && hash <= last) return fail("the list is not in order at entry " + std::to_string(i));
                last = hash;
            }
            f.goods.reserve(goods_.count);
            return next(kEffectList, 4), Go::on;
        }
        case kEffectList:
            if (!effectTable_.read || !copyList(effectTable_.pointer, effectTable_.count, kEffects.bytes, effects_, 65535) || !effectsInOrder()) {
                if (!lastRound()) return fail("the list of effects cannot be read");
                effects_.clear(), partial_ = true;  // a part shows no changes then, and everything else works
                host::logLine("VINCO: the game's list of effects cannot be read: weapon parts show no changes");
            }
            return next(kWalk, 5), Go::rest;
        case kWalk:
            for (const std::size_t end = std::min<std::size_t>(at_ + 48, goods_.count); at_ < end; ++at_)
                if (!take(block_.data() + at_ * kGoods.bytes) && ++lost_ > kMayLose) return fail("more than " + std::to_string(kMayLose) + " goods cannot be read");
            if (f.numbers.size() > kMostNumbers || f.slotTypes.size() > kMostNumbers) return fail("the lists of places are longer than they can be");
            percent_ = 5 + static_cast<int>(at_ * 40 / goods_.count);
            if (at_ < goods_.count) return Go::on;
            if (lost_ && !lastRound()) return fail(std::to_string(lost_) + " goods cannot be read");
            return block_ = {}, next(kLabelList, 45), Go::on;
        case kLabelList:
            if (!copyList(labelTable_.pointer, labelTable_.count, kLabels.bytes, labels_, 65535)) return fail("the list of names cannot be read");
            return next(kLabelWalk, 46), Go::rest;
        case kLabelWalk:
            for (const std::size_t end = std::min<std::size_t>(at_ + 48, labelTable_.count); at_ < end; ++at_)
                if (!takeLabels(labels_.data() + at_ * kLabels.bytes) && ++lostLabels_ > kMayLose) return fail("more than " + std::to_string(kMayLose) + " names cannot be read");
            percent_ = 46 + static_cast<int>(at_ * 24 / std::max(labelTable_.count, 1u));
            if (at_ < labelTable_.count) return Go::on;
            if (lostLabels_ && !lastRound()) return fail(std::to_string(lostLabels_) + " names cannot be read");
            return labels_ = {}, labelSort_.start(f.labels), next(kLabelSort, 70), Go::on;
        case kLabelSort:
            if (labelSort_.step()) pairSort_.start(f.slotTypes), next(kSlotSort, 72);
            return Go::on;
        case kSlotSort:
            if (pairSort_.step()) pairSort_.start(f.typeParts), next(kPartSort, 73);
            return Go::on;
        case kPartSort:
            if (pairSort_.step()) pairSort_.start(f.linked), next(kLinkSort, 74);
            return Go::on;
        case kLinkSort:
            if (pairSort_.step()) next(kGroupsOf, 75), label_ = 0, f.labelsOf.reserve(f.goods.size() + 1);
            return Go::on;
        case kGroupsOf:
            for (const std::size_t end = std::min(at_ + 256, f.goods.size()); at_ < end; ++at_) sortIn(static_cast<uint32_t>(at_));
            if (at_ == f.goods.size()) f.labelsOf.push_back(static_cast<uint32_t>(f.labels.size())), order_.start(facts_), next(kOrder, 78);
            return Go::on;
        case kOrder: {
            const Go go = order_.step();
            percent_ = 78 + order_.percent() * 21 / 100;
            return go;
        }
        }
        return Go::on;
    }
    void next(Do what, int percent) { do_ = what, at_ = 0, percent_ = percent; }

    // One entry of the list. false: something in it cannot be read, so it is left out.
    bool take(const uint8_t* entry) {
        Facts& f = *facts_;
        const uint8_t* const info = entry + 8;
        const Good g{at<uint32_t>(entry, 0), at<uint32_t>(info, 0x10), at<uint32_t>(info, 0x0C), at<uint32_t>(info, 0x18), at<uint32_t>(info, 0x28), Group::none, false};
        const uint32_t index = static_cast<uint32_t>(f.goods.size());
        const bool gun = ofGuns(g), part = gun && g.cls != cls::weapon;
        if (gun || g.cls == cls::clothing || g.cls == cls::cosmetic || g.type == type::collectible) {
            Detail d{index, kNone, {}, {}};
            if (!copyNumbers(at<uint64_t>(info, 0x30), at<uint16_t>(info, 0x38), 8, d.tags)) return false;
            if (gun && !typeRecord(at<uint64_t>(info, 0), d.type)) return false;
            if (part) {
                if (!copyList(at<uint64_t>(info, 0x50), at<uint16_t>(info, 0x58), 4, some_)) return false;
                for (std::size_t n = 0; n < some_.size(); n += 4) add(d.change, at<uint32_t>(some_.data(), n));
                if (d.type != kNone) f.typeParts.push_back({d.type, index});
            }
            f.details.push_back(d);
        }
        if (g.cls == cls::clothing) f.clothes.push_back(g.hash);
        if (g.cls == cls::cosmetic) f.cosmetics.push_back(g.hash);
        if (g.cls == cls::weapon) f.weapons.push_back(g.hash);
        if (g.cls == cls::vehiclePart && g.linked) {
            f.linked.push_back({g.linked, index});
            if (g.type == type::standout) f.standouts.push_back(g.hash);
            if (g.type == type::tyres) f.tyres.push_back(g.hash);
        }
        f.goods.push_back(g);
        return true;
    }
    // The first four bytes of each entry of a list, into the big list of numbers.
    bool copyNumbers(uint64_t pointer, uint32_t count, std::size_t bytesEach, Range& out) {
        if (!copyList(pointer, count, bytesEach, some_)) return false;
        std::vector<uint32_t>& numbers = facts_->numbers;
        out = {static_cast<uint32_t>(numbers.size()), count};
        for (uint32_t n = 0; n < count; ++n) numbers.push_back(at<uint32_t>(some_.data(), n * bytesEach));
        return true;
    }
    bool typeRecord(uint64_t address, uint32_t& index) {
        if (!address) return index = kNone, true;
        const auto [known, isNew] = typeAt_.try_emplace(address, kNone);  // should it fail, the others that share it stay, without a place
        if (!isNew) return index = known->second, true;
        uint8_t record[kTypeBytes];
        TypeOf t;
        if (!plausible(address) || !memory().copy(address, record, sizeof record) || !copyNumbers(at<uint64_t>(record, 0x18), at<uint16_t>(record, 0x20), kOfferBytes, t.offers) ||
            !copyNumbers(at<uint64_t>(record, 0x28), at<uint16_t>(record, 0x30), 4, t.fits))
            return false;
        index = static_cast<uint32_t>(facts_->types.size());
        facts_->types.push_back(t);
        for (const uint32_t slot : facts_->part(t.fits)) facts_->slotTypes.push_back({slot, index});
        typeAt_[address] = index;
        return true;
    }
    bool effectsInOrder() const {
        for (std::size_t n = kEffects.bytes; n < effects_.size(); n += kEffects.bytes)
            if (at<uint32_t>(effects_.data(), n) <= at<uint32_t>(effects_.data(), n - kEffects.bytes)) return false;
        return true;
    }
    void add(Change& c, uint32_t id) const {
        std::size_t low = 0, high = effects_.size() / kEffects.bytes;
        while (low < high) {
            const std::size_t middle = (low + high) / 2;
            if (at<uint32_t>(effects_.data(), middle * kEffects.bytes) < id) low = middle + 1;
            else high = middle;
        }
        const std::size_t row = low * kEffects.bytes;
        if (row >= effects_.size() || at<uint32_t>(effects_.data(), row) != id) return;
        const int value = at<int32_t>(effects_.data(), row + 8);
        switch (at<uint32_t>(effects_.data(), row + 4)) {
        case effect::handling: c.handling += value; break;
        case effect::accuracy: c.accuracy += value; break;
        case effect::range: c.range += value; break;
        case effect::damage: c.damage += value; break;
        default: break;
        }
    }
    bool takeLabels(const uint8_t* row) {
        Facts& f = *facts_;
        const uint32_t good = f.indexOf(at<uint32_t>(row, 0));
        if (good == kNone) return true;  // it was left out
        if (!copyList(at<uint64_t>(row, 0x10), at<uint16_t>(row, 0x18), kLabelBytes, some_)) return false;
        for (std::size_t n = 0; n < some_.size(); n += kLabelBytes) {
            const uint32_t kind = at<uint32_t>(some_.data(), n);
            uint32_t text = 0;
            if (std::find(std::begin(label::kept), std::end(label::kept), kind) == std::end(label::kept) || !at<uint16_t>(some_.data(), n + 0x10)) continue;
            const uint64_t texts = at<uint64_t>(some_.data(), n + 8);
            if (!plausible(texts) || !memory().copy(texts, &text, sizeof text)) return false;
            if (text) f.labels.push_back({good, kind, text});
        }
        return true;
    }
    void sortIn(uint32_t index) {  // called for one good after the other: the labels lie in the same order
        Facts& f = *facts_;
        Good& g = f.goods[index];
        bool animal = false;
        f.labelsOf.push_back(static_cast<uint32_t>(label_));
        for (; label_ < f.labels.size() && f.labels[label_].good <= index; ++label_) {
            const uint32_t kind = f.labels[label_].kind;
            animal |= kind == label::group;
            g.named |= kind == label::name || kind == label::shortName || kind == label::title || (kind == label::variant && ofGuns(g));
        }
        bool card = false;
        if (g.type == type::collectible)
            if (const Detail* const d = f.detail(index))
                for (const uint32_t t : f.part(d->tags)) card |= t == tag::card;
        g.group = groupOf({g.hash, g.cls, g.type, card, g.named, animal});
    }

    void publish() override {
        partial_ |= lost_ || lostLabels_;
        showOrder();
        facts_ = nullptr, typeAt_ = {}, some_ = {}, effects_ = {};
        language_ = shownIn_, followAnew();  // did the language change meanwhile, keep() begins the order anew
    }
    std::string result() const override {
        int parts = 0, finishes = 0;
        const Facts& f = g_now->facts();
        for (const Pair& p : f.typeParts) ++(isFinishGood(f.goods[p.second]) ? finishes : parts);
        return std::to_string(f.goods.size()) + " goods (" + std::to_string(lost_) + " left out), " + std::to_string(g_now->inGroup(-1).size()) + " to give, " +
               std::to_string(order_.lacking().size()) + " of them without words now, " + std::to_string(f.weapons.size()) + " weapons, " + std::to_string(parts) + " parts, " +
               std::to_string(finishes) + " finishes, " + std::to_string(f.clothes.size()) + " clothes";
    }

    // Afterwards: the other words the pages show, the order of the weapon parts, and all of it anew when the language changed or a file
    // with names has come.
    void keep(uint64_t now, uint64_t end) override {
        const Memory& m = memory();
        if (order_.running()) {
            Go go;
            do go = order_.step();
            while (go == Go::on && m.micros() < end);
            if (go == Go::done) showOrder();
            return;
        }
        if (m.changes() != language_) {
            language_ = m.changes(), followAnew(), g_byName.names.clear();
            ++g_version;
            order_.start(g_now->shared());
            return;
        }
        if (g_owed.paid(now)) ++g_version;
        if (follow_ != kFollowed) {
            const uint64_t until = std::min(end, m.micros() + kBeside);
            while (follow(now) && m.micros() < until) {}
            return;
        }
        // Words the game did not have: asked for once more now and then. With one of them the others have come as well.
        if (missing_.empty() || now < nextMissing_) return;
        for (int n = 0; followAt_ < missing_.size() && n < 64; ++n, ++followAt_)
            if (!m.words(missing_[followAt_]).empty()) {
                followAnew();
                order_.start(g_now->shared());
                return;
            }
        if (followAt_ >= missing_.size()) followAt_ = 0, nextMissing_ = now + kMissingAgain;
    }
    bool follow(uint64_t now) {  // one step; false: nothing more to do in this tick
        const Memory& m = memory();
        const Facts& f = g_now->facts();
        const View<uint32_t> gives = g_now->inGroup(-1);
        std::vector<uint32_t> texts;
        switch (follow_) {
        case kGuns:
            for (int n = 0; n < 200 && followAt_ < f.details.size(); ++n, ++followAt_)
                if (const uint32_t good = f.details[followAt_].good; ofGuns(f.goods[good])) textsOf(f, good, texts);
            if (followAt_ >= f.details.size()) {
                follow_ = kGives, followAt_ = 0;
                for (const auto* list : {&f.standouts, &f.tyres})
                    for (const uint32_t hash : *list) namesOf(f, f.indexOf(hash), texts);
            }
            break;
        case kGives:
            for (int n = 0; n < 200 && followAt_ < gives.size(); ++n, ++followAt_) textsOf(f, f.indexOf(gives[followAt_]), texts);
            if (followAt_ >= gives.size()) follow_ = kWords, followAt_ = 0, since_ = now, missing_.clear();
            break;
        case kWords:
            for (int n = 0; n < 200 && followAt_ < texts_.size(); ++n, ++followAt_) {
                if (m.waiting(texts_[followAt_]) && now - since_ < kWordsWithin) return false;
                if (m.words(texts_[followAt_]).empty()) missing_.push_back(texts_[followAt_]);
            }
            if (followAt_ >= texts_.size()) follow_ = kLate, followAt_ = 0, texts_ = {};
            return true;
        case kLate:  // words that came after the order was made and before this look: they are not missing any more, but the order lacks them
            for (int n = 0; n < 64 && followAt_ < order_.lacking().size(); ++n, ++followAt_)
                if (!wordsFor(order_.lacking()[followAt_]).empty()) {
                    followAnew(), order_.start(g_now->shared());
                    return false;
                }
            if (followAt_ >= order_.lacking().size()) follow_ = kNames, g_byName.start(g_now->shared());
            return true;
        case kNames:
            if (!g_byName.step()) return true;
            follow_ = kFollowed, followAt_ = 0, nextMissing_ = now + kMissingAgain;
            ++g_version;
            return false;
        case kFollowed: return false;
        }
        m.want(texts);
        texts_.insert(texts_.end(), texts.begin(), texts.end());
        return true;
    }

    std::shared_ptr<Facts> facts_;
    Do do_ = kRoom;
    std::size_t at_ = 0, label_ = 0;
    int lost_ = 0, lostLabels_ = 0;
    Table goods_, effectTable_, labelTable_;
    std::vector<uint8_t> block_, effects_, labels_, some_;
    std::unordered_map<uint64_t, uint32_t> typeAt_;  // many goods share a record: read once
    SlowSort<Label, ByGood> labelSort_;
    SlowSort<Pair, ByFirst> pairSort_;
    Order order_;
    enum { kGuns, kGives, kWords, kLate, kNames, kFollowed } follow_ = kGuns;
    std::size_t followAt_ = 0;               // how far that is
    std::vector<uint32_t> texts_, missing_;  // asked for; those without words
    unsigned language_ = 0;                  // the one the order was last begun for
    unsigned shownIn_ = 0;                   // the one the list everybody asks was put in order with
    uint64_t since_ = 0, nextMissing_ = 0;
};
Reader g_reader;

// ---- Weapons ----------------------------------------------------------------------------------------------------------
// The numbers of the normal parts, computed from the game's words: base parts with the gun they belong to, and parts of other places.
const std::unordered_map<uint32_t, const char*>& normalBases() {
    static const auto all = [] {
        std::unordered_map<uint32_t, const char*> m;
        for (const char* gun : kGuns) m[hashDone(hashOn(hashOn(hashOn(0, "weaponkit_"), gun), "_001"))] = gun;
        return m;
    }();
    return all;
}
bool isNormalPart(uint32_t hash) {
    static const auto all = [] {
        std::vector<uint32_t> v;
        for (const char* gun : kGuns)
            for (const char* place : kPlaceWords) v.push_back(hashDone(hashOn(hashOn(hashOn(hashOn(hashOn(0, "weaponmod_"), gun), "_"), place), "_regular_01")));
        std::sort(v.begin(), v.end());
        return v;
    }();
    return std::binary_search(all.begin(), all.end(), hash);
}

const std::unordered_map<uint32_t, const char*>& gunIndex() {
    static const auto all = [] {
        std::unordered_map<uint32_t, const char*> m;
        for (const char* gun : kGuns) {
            const uint32_t begun = hashOn(hashOn(0, "weaponspec_"), gun);
            m.emplace(hashDone(begun), gun), m.emplace(hashDone(hashOn(begun, "_default")), gun);
        }
        return m;
    }();
    return all;
}
// A place is "slotid_weaponmod_<gun>_<place>". A gun with a short or a special version names some of its places for one of them only.
const std::unordered_map<uint32_t, const char*>& placeIndex() {
    static const auto all = [] {
        std::unordered_map<uint32_t, const char*> m;
        for (const char* gun : kGuns)
            for (const char* place : kPlaceWords) {
                const uint32_t begun = hashOn(hashOn(hashOn(hashOn(0, "slotid_weaponmod_"), gun), "_"), place);
                m.emplace(hashDone(begun), place);
                for (const char* only : {"_short", "_default", "_adv"}) m.emplace(hashDone(hashOn(begun, only)), place);
            }
        return m;
    }();
    return all;
}
bool ofAnotherGun(uint32_t version, uint32_t weapon) {
    for (const SharedVersion& v : kSharedVersions)
        if (hashDone(hashOn(hashOn(hashOn(hashOn(0, "weaponkit_"), v.gun), "_"), v.whose)) == version) return std::strcmp(gunWords(weapon), v.gun) != 0;
    return false;
}

// f(good) for each part and finish that fits into the slot. A good is in it once: it has one type, and a type names a slot once.
template <class F>
void eachIn(const Facts& f, uint32_t slot, F&& take) {
    uint32_t last = kNone;
    for (const Pair& st : Facts::with(f.slotTypes, slot)) {
        if (st.second == last) continue;
        last = st.second;
        for (const Pair& tp : Facts::with(f.typeParts, st.second)) take(tp.second, f.types[st.second]);
    }
}
uint32_t ownSlotOf(const Facts& f, uint32_t weapon) {
    const TypeOf* const t = f.typeOf(weapon);
    if (!t) return 0;
    // The own slot is the one whose parts offer places themselves. A knife's or a ball's do not: then it is the only one that takes parts
    // at all, or the one with a normal base part in it.
    uint32_t best = 0, most = 0, withParts = 0, slots = 0, withBase = 0;
    for (const uint32_t slot : f.part(t->offers)) {
        uint32_t offers = 0;
        bool parts = false, base = false;
        eachIn(f, slot, [&](uint32_t good, const TypeOf& type) {
            if (!isPart(f.goods[good])) return;
            parts = true, offers = std::max(offers, type.offers.count);
            base = base || normalBases().count(f.goods[good].hash) != 0;
        });
        if (offers > most) best = slot, most = offers;
        if (parts && slot != withParts) withParts = slot, ++slots;
        if (base && !withBase) withBase = slot;
    }
    return best ? best : withBase ? withBase : slots == 1 ? withParts : 0;
}
const Sorted& sortedPlace(const Facts& f, uint32_t slot) {
    if (g_placesFor != g_version) g_places.clear(), g_placesFor = g_version;
    const auto [at, fresh] = g_places.try_emplace(slot);
    Sorted& p = at->second;
    if (!fresh) return p;
    const bool byName = g_byName.of.get() == &f;
    std::vector<Pair> rows;  // its place in the order, its hash
    int kinds[kKindCount] = {}, finishes = 0;
    eachIn(f, slot, [&](uint32_t good, const TypeOf&) {
        const Good& g = f.goods[good];
        rows.push_back({byName ? g_byName.place[good] : good, g.hash});
        if (isFinishGood(g)) ++finishes;
        else ++kinds[static_cast<int>(kindOf(g.hash))];
    });
    std::sort(rows.begin(), rows.end(), ByFirst{});
    for (const Pair& r : rows) p.parts.push_back(r.second);
    p.kind = kindOfPlace(slot);
    if (p.kind == Kind::more && finishes * 2 > static_cast<int>(rows.size())) p.kind = Kind::finish;
    if (p.kind == Kind::more)
        for (int k = 0, most = 0; k < kKindCount; ++k)
            if (kinds[k] > most) most = kinds[k], p.kind = static_cast<Kind>(k);
    p.finish = isFinish(p.kind);
    return p;
}
uint32_t standardBase(const Facts& f, uint32_t weapon, uint32_t slot) {
    uint32_t only = 0, nameless = 0;
    int without = 0, bases = 0;
    bool sure = false;
    eachIn(f, slot, [&](uint32_t good, const TypeOf&) {
        const Good& g = f.goods[good];
        if (!isPart(g) || sure) return;
        const auto base = normalBases().find(g.hash);
        if (base != normalBases().end()) {
            only = g.hash, ++bases;
            if (!std::strcmp(gunWords(weapon), base->second)) sure = true;  // bats, balls and rackets share one slot
            return;
        }
        if (!g.named) nameless = g.hash, ++without;
    });
    if (sure || bases == 1) return only;
    return !bases && without == 1 ? nameless : 0;
}
uint32_t standardIn(const Facts& f, const Sorted& place) {
    if (place.finish) return 0;
    uint32_t only = 0, normal = 0;
    int plain = 0;
    for (const uint32_t hash : place.parts) {  // the standard part is the one that changes nothing
        const Detail* const d = f.detail(f.indexOf(hash));
        if (d && d->change.any()) continue;
        only = hash, ++plain;
        if (isNormalPart(hash) && !normal) normal = hash;
    }
    if (normal) return normal;
    const bool extra = place.kind == Kind::muzzle || place.kind == Kind::optic || place.kind == Kind::light || place.kind == Kind::foregrip;
    return plain == 1 && !extra ? only : 0;  // what is only put on a gun is never what it is sold with
}

}  // namespace

// ---- The list ---------------------------------------------------------------------------------------------------------
Catalogue::Catalogue(std::shared_ptr<const Facts> facts, std::vector<uint32_t> order, const uint32_t (&ends)[kGroupCount])
    : facts_(std::move(facts)), order_(std::move(order)) {
    std::copy(std::begin(ends), std::end(ends), ends_);
}
View<Good> Catalogue::all() const { return facts_->goods; }
const Good* Catalogue::find(uint32_t hash) const {
    const uint32_t i = facts_->indexOf(hash);
    return i == kNone ? nullptr : &facts_->goods[i];
}
View<uint32_t> Catalogue::inGroup(int group) const {
    if (group == -1) return order_;
    if (group < 0 || group >= kGroupCount) return {};
    const uint32_t from = group ? ends_[group - 1] : 0;
    return {order_.data() + from, ends_[group] - from};
}
View<uint32_t> Catalogue::clothes() const { return facts_->clothes; }
View<uint32_t> Catalogue::cosmetics() const { return facts_->cosmetics; }
View<uint32_t> Catalogue::weapons() const { return facts_->weapons; }
View<uint32_t> Catalogue::standouts() const { return facts_->standouts; }
View<uint32_t> Catalogue::tyres() const { return facts_->tyres; }
uint32_t Catalogue::label(uint32_t hash, uint32_t kind) const {
    const uint32_t i = facts_->indexOf(hash);
    return i == kNone ? 0 : facts_->text(i, kind);
}
bool Catalogue::hasTag(uint32_t hash, uint32_t tag) const {
    const uint32_t i = facts_->indexOf(hash);
    const Detail* const d = i == kNone ? nullptr : facts_->detail(i);
    if (!d) return false;
    const View<uint32_t> tags = facts_->part(d->tags);
    return std::find(tags.begin(), tags.end(), tag) != tags.end();
}
const Good* Catalogue::standsFor(uint32_t linked) const {
    const View<Pair> goods = Facts::with(facts_->linked, linked);
    return goods.empty() ? nullptr : &facts_->goods[goods[0].second];
}

State state(int* percent, std::string* why) { return g_reader.state(percent, why); }
void tick(uint64_t ms) { g_reader.tick(ms, host::away() == host::Away::no); }  // also while one of our studios films
std::shared_ptr<const Catalogue> list() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_now;
}
unsigned version() { return g_version; }
bool wordsAreThere() { return g_reader.wordsAreThere(); }
const Good* find(uint32_t hash) { return g_now ? g_now->find(hash) : nullptr; }
View<uint32_t> inGroup(int group) { return g_now ? g_now->inGroup(group) : View<uint32_t>(); }
View<uint32_t> clothes() { return g_now ? g_now->clothes() : View<uint32_t>(); }
View<uint32_t> cosmetics() { return g_now ? g_now->cosmetics() : View<uint32_t>(); }
View<uint32_t> weapons() { return g_now ? g_now->weapons() : View<uint32_t>(); }
View<uint32_t> standouts() { return g_now ? g_now->standouts() : View<uint32_t>(); }
View<uint32_t> tyres() { return g_now ? g_now->tyres() : View<uint32_t>(); }
bool hasTag(uint32_t hash, uint32_t tag) { return g_now && g_now->hasTag(hash, tag); }
const Good* standsFor(uint32_t linked) { return g_now && linked ? g_now->standsFor(linked) : nullptr; }

std::string hashText(uint32_t hash) {
    char text[16];
    snprintf(text, sizeof text, "0x%08X", hash);
    return text;
}
std::string wordsFor(uint32_t hash) {
    const Facts* const f = facts();
    const uint32_t i = f ? f->indexOf(hash) : kNone;
    return i == kNone ? std::string() : wordsOf(*f, i);
}
std::string name(uint32_t hash) {
    const std::string words = wordsFor(hash);
    return words.empty() ? hashText(hash) : words;
}
std::string said(uint32_t hash, uint32_t label) {
    const uint32_t text = g_now ? g_now->label(hash, label) : 0;
    return text ? ask(text) : std::string();
}
std::string wordsOfText(uint32_t text) { return ask(text); }
const char* kept(const std::string& words) {
    static std::unordered_set<std::string> all;
    return all.insert(words).first->c_str();
}
const char* keptWords(uint32_t hash) {
    const Facts* const f = facts();
    const uint32_t i = f ? f->indexOf(hash) : kNone;
    if (i == kNone) return "";
    const char* const ready = g_byName.name(*f, i);
    return *ready ? ready : kept(wordsOf(*f, i));
}
std::string about(uint32_t hash) { return said(hash, label::description); }

// ---- Order for a player -----------------------------------------------------------------------------------------------
namespace {
// Letters beyond a to z as the dictionaries of our three languages have them. German puts its marked vowels with the plain ones and
// writes ss for the sharp s. The n with a tilde is a letter of its own in Spanish, between n and o: '~' stands behind z. The special
// letters of Danish and Icelandic are strange to all three, so they stand where their usual spelling does. In rising order.
struct Letters {
    uint32_t from, to;
    const char* plain;
};
constexpr Letters kPlainLetters[] = {
    {0xC0, 0xC5, "a"}, {0xC6, 0xC6, "ae"}, {0xC7, 0xC7, "c"}, {0xC8, 0xCB, "e"}, {0xCC, 0xCF, "i"}, {0xD0, 0xD0, "d"}, {0xD1, 0xD1, "n~"},
    {0xD2, 0xD6, "o"}, {0xD8, 0xD8, "o"}, {0xD9, 0xDC, "u"}, {0xDD, 0xDD, "y"}, {0xDE, 0xDE, "th"}, {0xDF, 0xDF, "ss"},
    {0xE0, 0xE5, "a"}, {0xE6, 0xE6, "ae"}, {0xE7, 0xE7, "c"}, {0xE8, 0xEB, "e"}, {0xEC, 0xEF, "i"}, {0xF0, 0xF0, "d"}, {0xF1, 0xF1, "n~"},
    {0xF2, 0xF6, "o"}, {0xF8, 0xF8, "o"}, {0xF9, 0xFC, "u"}, {0xFD, 0xFD, "y"}, {0xFE, 0xFE, "th"}, {0xFF, 0xFF, "y"},
    {0x100, 0x105, "a"}, {0x106, 0x10D, "c"}, {0x10E, 0x111, "d"}, {0x112, 0x11B, "e"}, {0x11C, 0x123, "g"}, {0x124, 0x127, "h"},
    {0x128, 0x131, "i"}, {0x132, 0x133, "ij"}, {0x134, 0x135, "j"}, {0x136, 0x138, "k"}, {0x139, 0x142, "l"}, {0x143, 0x14B, "n"},
    {0x14C, 0x151, "o"}, {0x152, 0x153, "oe"}, {0x154, 0x159, "r"}, {0x15A, 0x161, "s"}, {0x162, 0x167, "t"}, {0x168, 0x173, "u"},
    {0x174, 0x175, "w"}, {0x176, 0x178, "y"}, {0x179, 0x17E, "z"}, {0x17F, 0x17F, "s"},
    {0x1E9E, 0x1E9E, "ss"},
};
std::string withPlainLetters(std::string_view words) {
    std::string out;
    out.reserve(words.size());
    bool bareN = false;  // the last letter is an n without a tilde; one that comes as a sign of its own makes it the Spanish letter
    for (std::size_t at = 0; at < words.size();) {
        const uint32_t c = textcore::nextLetter(words, at);
        if (c >= 0x300 && c <= 0x36F) {  // a mark behind its letter: all others count for nothing
            if (c == 0x303 && bareN) out += '~', bareN = false;
            continue;
        }
        bareN = c == 'n' || c == 'N' || (c >= 0x143 && c <= 0x148);
        if (c < 0x80) {
            out += static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
            continue;
        }
        const Letters* const row = std::lower_bound(std::begin(kPlainLetters), std::end(kPlainLetters), c, [](const Letters& l, uint32_t wanted) { return l.to < wanted; });
        if (row != std::end(kPlainLetters) && row->from <= c) out += row->plain;
        else textcore::appendLetter(out, c);
    }
    return out;
}
// Every number becomes the count of its digits, as one sign, and the digits: 9 comes before 10. Zeros in front are left out.
std::string withNumbersByValue(std::string_view text) {
    constexpr std::size_t kMost = 40;  // '0' + 40 is still before the small letters, where digits belong
    std::string out;
    out.reserve(text.size() + 8);
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t end = std::min(text.find_first_not_of("0123456789", at), text.size());
        if (end == at) {
            out += text[at++];
            continue;
        }
        const std::string_view number = text.substr(at, end - at), digits = number.substr(std::min(number.find_first_not_of('0'), number.size()));
        std::size_t count = digits.size();
        for (; count >= kMost; count -= kMost) out += static_cast<char>('0' + kMost);
        out += static_cast<char>('0' + count);
        out += digits;
        at = end;
    }
    return out;
}
}  // namespace
std::string sortKey(const std::string& words) { return withNumbersByValue(withPlainLetters(words)); }

std::vector<WeaponPlace> placesOf(uint32_t weapon, uint32_t base) {
    std::vector<WeaponPlace> places;
    const Facts* const f = facts();
    const Good* const gun = find(weapon);
    if (!f || !gun || gun->cls != cls::weapon) return places;
    const uint32_t own = ownSlotOf(*f, weapon), standard = own ? standardBase(*f, weapon, own) : 0;
    const auto add = [&](uint32_t slot) {
        if (!slot || std::any_of(places.begin(), places.end(), [&](const WeaponPlace& p) { return p.slot == slot; })) return;
        const Sorted& s = sortedPlace(*f, slot);
        if (s.parts.empty()) return;
        WeaponPlace p;
        p.slot = slot, p.kind = s.kind, p.ownSlot = slot == own, p.finish = s.finish && !p.ownSlot, p.parts = s.parts;
        if (p.ownSlot) p.kind = Kind::more;
        p.standard = p.ownSlot ? standard : standardIn(*f, s);
        const auto first = std::find(p.parts.begin(), p.parts.end(), p.standard);
        if (first != p.parts.end()) std::rotate(p.parts.begin(), first, first + 1);
        places.push_back(std::move(p));
    };
    add(own);
    if (const TypeOf* const t = f->typeOf(weapon))
        for (const uint32_t slot : f->part(t->offers)) add(slot);
    // The base part offers the rest. Without a known one: the one that offers most.
    const TypeOf* on = f->typeOf(base ? base : standard);
    if (!on && own)
        eachIn(*f, own, [&](uint32_t good, const TypeOf& t) {
            if (isPart(f->goods[good]) && (!on || t.offers.count > on->offers.count)) on = &t;
        });
    if (on)
        for (const uint32_t slot : f->part(on->offers)) add(slot);
    std::stable_sort(places.begin(), places.end(), [](const WeaponPlace& a, const WeaponPlace& b) { return a.ownSlot != b.ownSlot ? a.ownSlot : a.kind < b.kind; });
    return places;
}
uint32_t ownSlot(uint32_t weapon) {
    const Facts* const f = facts();
    const Good* const gun = find(weapon);
    return f && gun && gun->cls == cls::weapon ? ownSlotOf(*f, weapon) : 0;
}
uint32_t standardPart(uint32_t weapon) {
    const uint32_t slot = ownSlot(weapon);
    return slot ? standardBase(*facts(), weapon, slot) : 0;
}
std::vector<uint32_t> namedVersions(uint32_t weapon) {
    std::vector<uint32_t> named;
    const uint32_t slot = ownSlot(weapon);
    if (!slot) return named;
    const Facts& f = *facts();
    const uint32_t standard = standardBase(f, weapon, slot);
    for (const uint32_t hash : sortedPlace(f, slot).parts) {
        const uint32_t i = f.indexOf(hash);
        if (hash != standard && isPart(f.goods[i]) && (f.text(i, label::name) || f.text(i, label::title)) && !ofAnotherGun(hash, weapon)) named.push_back(hash);
    }
    return named;
}
bool fits(uint32_t part, uint32_t slot) {
    const Facts* const f = facts();
    const TypeOf* const t = f ? f->typeOf(part) : nullptr;
    if (!t) return false;
    const View<uint32_t> into = f->part(t->fits);
    return std::find(into.begin(), into.end(), slot) != into.end();
}
Kind kindOf(uint32_t part) {
    const Facts* const f = facts();
    const uint32_t i = f ? f->indexOf(part) : kNone;
    const Detail* const d = i == kNone ? nullptr : f->detail(i);
    if (!d) return Kind::more;
    if (isFinishGood(f->goods[i])) return Kind::finish;
    for (const uint32_t t : f->part(d->tags))
        if (const Kind k = kindOfTag(t); k != Kind::more) return k;
    return Kind::more;
}
const char* gunWords(uint32_t weapon) {
    const auto gun = gunIndex().find(weapon);
    return gun == gunIndex().end() ? "" : gun->second;
}
const char* placeWords(uint32_t slot) {
    const auto place = placeIndex().find(slot);
    return place == placeIndex().end() ? "" : place->second;
}
std::string placeName(uint32_t slot) {  // the number of a place is the number of its text as well
    const std::string words = wordsFor(slot);
    return words.empty() && slot && g_now ? memory().words(slot) : words;
}
Change changes(uint32_t part) {
    const Facts* const f = facts();
    const uint32_t i = f ? f->indexOf(part) : kNone;
    const Detail* const d = i == kNone ? nullptr : f->detail(i);
    return d ? d->change : Change{};
}

void startAnew() {
    g_reader.startAnew();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_now = g_before = nullptr;
    g_places.clear(), g_byName.clear(), g_owed.clear(), ++g_version;
}

}  // namespace vinco::goods
