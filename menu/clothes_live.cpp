#include "clothes_live.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <unordered_map>
#include "clothes_words.h"
#include "game/goods.h"
#include "host.h"
#include "text_core.h"

namespace vhclothes {
namespace {
namespace goods = vinco::goods;
namespace label = goods::label;

constexpr uint64_t kSlice = 1000;       // microseconds of one tick
constexpr uint64_t kLookAgain = 60000;  // the file with the words may be loaded later
constexpr int kLooks = 10;

struct Row {
    Piece piece;
    uint32_t name = 0, shortName = 0, variant = 0;  // texts
    std::string key;
};
struct InOrder {
    bool operator()(const Row& a, const Row& b) const { return a.key != b.key ? a.key < b.key : a.piece.hash < b.piece.hash; }
};

const char* whoOf(const goods::Catalogue& list, uint32_t hash) {
    const bool jason = list.hasTag(hash, goods::tag::jason), lucia = list.hasTag(hash, goods::tag::lucia);
    return jason && lucia ? "Both" : jason ? "Jason" : lucia ? "Lucia" : "-";
}

class Reader {
public:
    bool wanted = false;
    std::vector<StandIn> (*load)() = nullptr;
    std::vector<Piece> pieces;
    std::vector<std::string> categories;
    unsigned version = 0;

    void tick(uint64_t now) {
        countOn();
        if (!wanted) return;
        if (goods::state() != State::ready || !goods::list()) {
            if (do_ != Do::nothing) stop();
            return;
        }
        const unsigned made = goods::version();
        if (do_ == Do::nothing ? !read_ || made != madeFrom_ || (lacking_ && looks_ < kLooks && now >= again_) : made != madeFrom_) {
            if (read_ && made == madeFrom_) ++looks_;
            else looks_ = 0;
            begin(made);
        }
        if (do_ == Do::nothing) return;
        const uint64_t end = goods::memory().micros() + kSlice;
        do {
            if (!step(now)) return;
        } while (do_ != Do::nothing && goods::memory().micros() < end);
    }
    State state(std::string* why) const {
        if (why) why->clear();
        if (read_) return State::ready;
        const State is = goods::state(nullptr, why);
        return is == State::ready ? State::reading : is;
    }

    std::size_t count() const { return counted_; }

private:
    // Without their words: the menu says how many there are before anybody opens the library. A part of the list in each tick.
    void countOn() {
        const auto list = goods::state() == State::ready ? goods::list() : nullptr;
        if (!list || (countFrom_ == goods::version() && countAt_ == kAll)) return;
        if (countFrom_ != goods::version()) countFrom_ = goods::version(), countAt_ = 0, counting_ = 0;
        const goods::View<uint32_t> all = list->clothes();
        for (int n = 0; n < 512 && countAt_ < all.size(); ++n, ++countAt_) {
            const goods::Good* const g = list->find(all[countAt_]);
            counting_ += g && kindOf(g->type, g->hash);
        }
        if (countAt_ >= all.size()) counted_ = counting_, countAt_ = kAll;
    }
    enum class Do { nothing, gather, ask, words, sort, publish };

    void stop() { do_ = Do::nothing, rows_.clear(), texts_.clear(), list_ = nullptr, madeFrom_ = ~0u; }
    void begin(unsigned made) {
        stop();
        list_ = goods::list(), madeFrom_ = made, do_ = Do::gather, at_ = 0;
        odd_.clear(), lacking_ = 0, named_ = 0;
    }
    bool step(uint64_t now) {  // false: enough for this tick
        switch (do_) {
        case Do::gather: gather(); return true;
        case Do::ask: return askedAll();
        case Do::words: return giveWords();
        case Do::sort:
            if (sort_.step()) do_ = Do::publish;
            return true;
        case Do::publish: publish(now); return false;
        case Do::nothing: break;
        }
        return false;
    }
    void gather() {
        const goods::View<uint32_t> all = list_->clothes();
        for (int n = 0; n < 64 && at_ < all.size(); ++n, ++at_) {
            const goods::Good* const g = list_->find(all[at_]);
            if (!g) continue;
            const char* const kind = kindOf(g->type, g->hash);
            if (!kind) {
                ++odd_[g->type];
                continue;
            }
            Row r;
            r.piece.hash = g->hash, r.piece.category = kind, r.piece.who = whoOf(*list_, g->hash);
            r.name = list_->label(g->hash, label::name), r.shortName = list_->label(g->hash, label::shortName), r.variant = list_->label(g->hash, label::variant);
            for (const uint32_t text : {r.name, r.shortName, r.variant})
                if (text) texts_.push_back(text);
            rows_.push_back(std::move(r));
        }
        if (at_ < all.size()) return;
        goods::memory().want(texts_);
        do_ = Do::ask, at_ = 0;
    }
    bool askedAll() {  // they are looked up in the background, a few hundred each tick
        while (at_ < texts_.size() && !goods::memory().waiting(texts_[at_])) ++at_;
        if (at_ < texts_.size()) return false;
        do_ = Do::words, at_ = 0;
        return true;
    }
    static bool words(uint32_t text, std::string& out) {  // false: they come in a moment
        out = text ? goods::memory().words(text) : std::string();
        return !out.empty() || !text || !goods::memory().waiting(text);
    }
    bool giveWords() {
        for (int n = 0; n < 32 && at_ < rows_.size(); ++n, ++at_) {
            Row& r = rows_[at_];
            Piece& p = r.piece;
            if (!words(r.name, p.base) || (p.base.empty() && !words(r.shortName, p.base)) || !words(r.variant, p.variant)) return false;
            if (p.base.empty()) {
                ++lacking_;
                if (const StandIn* const s = standIn(p.hash)) p.base = s->base, p.variant = p.variant.empty() ? s->variant : p.variant, ++named_;
                else p.base = goods::hashText(p.hash);
            }
            p.swatch = colourOf(p.variant);
            if (p.swatch.empty()) p.swatch = colourOf(p.base);
            r.key = textcore::lower(p.category) + '\1' + textcore::lower(p.base) + '\1' + textcore::lower(p.variant);
        }
        if (at_ < rows_.size()) return true;
        sort_.start(rows_);
        do_ = Do::sort;
        return true;
    }
    const StandIn* standIn(uint32_t hash) {
        if (!loaded_) {
            loaded_ = true;
            for (StandIn& s : load ? load() : std::vector<StandIn>())
                if (s.hash && !s.base.empty()) standIns_.emplace(s.hash, std::move(s));
        }
        const auto s = standIns_.find(hash);
        return s == standIns_.end() ? nullptr : &s->second;
    }
    void publish(uint64_t now) {
        std::vector<Piece> fresh;
        fresh.reserve(rows_.size());
        for (Row& r : rows_) fresh.push_back(std::move(r.piece));
        const bool changed = !read_ || fresh != pieces;
        const unsigned made = madeFrom_;
        stop();
        madeFrom_ = made, read_ = true, again_ = now + kLookAgain;
        if (!changed) return;
        pieces = std::move(fresh), categories.clear(), ++version;
        std::map<std::string, std::size_t> count;
        for (const Piece& p : pieces) ++count[p.category];
        for (const auto& c : count) categories.push_back(c.first);
        std::stable_sort(categories.begin(), categories.end(), [&count](const std::string& a, const std::string& b) { return count[a] > count[b]; });
        host::logLine("VINCO: clothing: " + std::to_string(pieces.size()) + " pieces in " + std::to_string(categories.size()) + " categories");
        if (lacking_)
            host::logLine("VINCO: clothing: the game has no words for " + std::to_string(lacking_) + " of them now, " + std::to_string(named_) + " have a name from our file");
        if (saidOdd_ || odd_.empty()) return;
        saidOdd_ = true;
        std::string line = "VINCO: clothing: left out as nothing to wear:";
        for (const auto& [type, many] : odd_) line += " " + goods::hashText(type) + " x" + std::to_string(many);
        host::logLine(line);
    }

    Do do_ = Do::nothing;
    std::shared_ptr<const goods::Catalogue> list_;
    std::vector<Row> rows_;
    std::vector<uint32_t> texts_;
    goods::SlowSort<Row, InOrder> sort_;
    std::size_t at_ = 0;
    std::map<uint32_t, int> odd_;  // types that are nothing to wear
    std::unordered_map<uint32_t, StandIn> standIns_;
    unsigned madeFrom_ = ~0u;
    uint64_t again_ = 0;
    int lacking_ = 0, named_ = 0, looks_ = 0;
    static constexpr std::size_t kAll = ~std::size_t{0};
    unsigned countFrom_ = ~0u;
    std::size_t countAt_ = kAll, counting_ = 0, counted_ = 0;
    bool read_ = false, loaded_ = false, saidOdd_ = false;
};
Reader g_reader;

template <class List>
auto findWord(const List& list, std::string_view word) {
    const auto i = std::lower_bound(std::begin(list), std::end(list), word, [](const auto& e, std::string_view w) { return e.word < w; });
    return i != std::end(list) && word == i->word ? &*i : nullptr;
}
// As colour_of() in tools/make_clothes_words.py counts it: a half goes to the even number.
int shaded(int c, double share) {
    const double to = share <= 1. ? c * share : c + (255 - c) * (share - 1.), below = std::floor(to);
    const int n = static_cast<int>(below);
    return std::clamp(n + (to - below > .5 || (to - below == .5 && n % 2)), 0, 255);
}

}  // namespace

const char* kindOf(uint32_t type, uint32_t item) {
    const auto kind = std::lower_bound(std::begin(kKinds), std::end(kKinds), type, [](const Kind& k, uint32_t t) { return k.type < t; });
    if (kind == std::end(kKinds) || kind->type != type) return nullptr;
    if (type != kTops) return kind->title;
    const auto top = std::lower_bound(std::begin(kTopKinds), std::end(kTopKinds), item, [](const Top& t, uint32_t i) { return t.item < i; });
    return top != std::end(kTopKinds) && top->item == item && top->title < std::size(kTopTitles) ? kTopTitles[top->title] : kind->title;
}
std::string colourOf(std::string_view text) {
    const std::string low = textcore::lower(text);
    const auto letter = [&low](std::size_t i) { return low[i] >= 'a' && low[i] <= 'z'; };
    std::string_view before;
    for (std::size_t i = 0; i < low.size();) {
        if (!letter(i)) {
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < low.size() && letter(end)) ++end;
        const std::string_view word = std::string_view(low).substr(i, end - i);
        if (const Colour* const c = findWord(kColours, word)) {
            const Shade* const s = findWord(kShades, before);
            const double share = s ? s->share : 1.;
            char b[8];
            snprintf(b, sizeof b, "#%02X%02X%02X", shaded(c->rgb >> 16 & 0xFF, share), shaded(c->rgb >> 8 & 0xFF, share), shaded(c->rgb & 0xFF, share));
            return b;
        }
        before = word, i = end;
    }
    return {};
}

void useStandIns(std::vector<StandIn> (*load)()) { g_reader.load = load; }
void want() { g_reader.wanted = true; }
void tick(uint64_t ms) { g_reader.tick(ms); }
State state(std::string* why) { return g_reader.state(why); }
unsigned version() { return g_reader.version; }
std::size_t count() { return g_reader.count(); }
const std::vector<Piece>& pieces() { return g_reader.pieces; }
const std::vector<std::string>& categories() { return g_reader.categories; }
void startAnew() { g_reader = Reader(); }

}  // namespace vhclothes
