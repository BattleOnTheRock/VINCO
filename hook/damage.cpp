#include "damage.h"

#include <algorithm>
#include <cmath>

namespace vinco {
namespace {

double sizeOf(const Area& a) { return static_cast<double>(a.right - a.left) * (a.bottom - a.top); }

Area around(const Area& a, const Area& b) {
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
}

// Closer than eight pixels, or so placed that one area costs less than a tenth more than the two.
bool belong(const Area& a, const Area& b) {
    constexpr int n = Damage::kNear;
    if (a.left < b.right + n && b.left < a.right + n && a.top < b.bottom + n && b.top < a.bottom + n) return true;
    return sizeOf(around(a, b)) < 1.1 * (sizeOf(a) + sizeOf(b));
}

// A picture item is another one when its copy is, or the place it goes to (a height that is known by now).
uint64_t with(uint64_t key, const Use& use) {
    const auto two = [](float a, float b) { return static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int>(a))) << 32 | static_cast<uint32_t>(static_cast<int>(b)); };
    for (const uint64_t v : {use.copy ? use.copy->serial : 0, two(use.left, use.top), two(use.right, use.bottom)}) {
        key = (key ^ (v + 0x632BE59BD9B4E019ull)) * 0x9E3779B97F4A7C15ull;
        key ^= key >> 31;
    }
    return key;
}

}  // namespace

bool onWindow(const float box[4], int w, int h, Area& out) {
    const auto low = [](float v, int most) { return static_cast<int>(std::floor(std::clamp(v, 0.f, static_cast<float>(most)))); };
    const auto high = [](float v, int most) { return static_cast<int>(std::ceil(std::clamp(v, 0.f, static_cast<float>(most)))); };
    out = {low(box[0], w), low(box[1], h), high(box[2], w), high(box[3], h)};
    return out.right > out.left && out.bottom > out.top;
}

// What is painted for each item: its check value and, for a picture, which copy it uses.
void Damage::keysOf(const Layer& layer, std::vector<uint64_t>& keys, std::vector<const Use*>& uses) {
    const std::vector<Item>& items = layer.list->items();
    keys.resize(items.size());
    uses.clear();
    size_t next = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        keys[i] = items[i].check;
        if (items[i].kind != Kind::picture) continue;
        if (uses.empty()) uses.assign(items.size(), nullptr);
        if (next < layer.uses.size() && layer.uses[next].item == i) uses[i] = &layer.uses[next++], keys[i] = with(keys[i], *uses[i]);
    }
}

Damage::Slot& Damage::slot(uint64_t key) {
    const size_t mask = table_.size() - 1;
    if (!key) key = 1;  // 0 marks a free place
    for (size_t at = static_cast<size_t>(key ^ key >> 32) & mask;; at = (at + 1) & mask) {
        if (!table_[at].key) table_[at].key = key;
        if (table_[at].key == key) return table_[at];
    }
}

void Damage::put(Area area) {
    for (size_t i = 0; i < areas_.size();)  // takes in every area it belongs to; it may have grown to others meanwhile
        if (belong(areas_[i], area)) area = around(areas_[i], area), areas_[i] = areas_.back(), areas_.pop_back(), i = 0;
        else ++i;
    areas_.push_back(area);
    if (areas_.size() <= kMostAreas) return;
    size_t a = 0, b = 1;
    double least = 1e300;
    for (size_t i = 0; i < areas_.size(); ++i)
        for (size_t k = i + 1; k < areas_.size(); ++k) {
            const double more = sizeOf(around(areas_[i], areas_[k])) - sizeOf(areas_[i]) - sizeOf(areas_[k]);
            if (more < least) least = more, a = i, b = k;
        }
    const Area both = around(areas_[a], areas_[b]);
    areas_[b] = areas_.back(), areas_.pop_back();  // a stands before b
    areas_[a] = areas_.back(), areas_.pop_back();
    put(both);  // two fewer and one more: this ends
}

bool Damage::mark(const Layer& layer, size_t item, const std::vector<const Use*>& uses) {
    float box[4];
    Area area;
    if (++changed_ > kMostItems) return false;
    if (!boxes_->box(*layer.list, layer.list->items()[item], uses.empty() ? nullptr : uses[item], box)) return false;
    if (onWindow(box, w_, h_, area)) put(area);
    return true;
}

// One source, before and now (null: it was or is not there). False: paint everything.
bool Damage::layer(const Layer* old, const Layer* now) {
    static const List kNone;
    const Layer none{0, &kNone, {}};
    const Layer &x = old && old->list ? *old : none, &y = now && now->list ? *now : none;
    keysOf(x, oldKeys_, oldUses_);
    keysOf(y, nowKeys_, nowUses_);
    const std::vector<Item>&a = x.list->items(), &b = y.list->items();
    const auto same = [&](size_t i, size_t k) {
        if (oldKeys_[i] != nowKeys_[k] || !sameItem(*x.list, a[i], *y.list, b[k])) return false;
        if (a[i].kind != Kind::picture) return true;
        const Use *p = oldUses_[i], *q = nowUses_[k];
        return p && q ? sameUse(*p, *q) : p == q;
    };
    size_t from = 0, oldEnd = a.size(), nowEnd = b.size();
    while (from < oldEnd && from < nowEnd && same(from, from)) ++from;
    while (oldEnd > from && nowEnd > from && same(oldEnd - 1, nowEnd - 1)) --oldEnd, --nowEnd;
    if (from == oldEnd && from == nowEnd) return true;

    // In between: what is in both lists equally often has not changed, as long as these items keep their order. So a row that comes
    // or goes does not mark all rows after it.
    size_t room = 64;
    while (room < (oldEnd - from + nowEnd - from) * 2) room *= 2;
    table_.assign(room, Slot{0, 0, 0});
    for (size_t i = from; i < oldEnd; ++i) ++slot(oldKeys_[i]).old;
    for (size_t k = from; k < nowEnd; ++k) ++slot(nowKeys_[k]).now;
    size_t i = from, k = from;
    for (;;) {
        for (; i < oldEnd; ++i) {
            const Slot& s = slot(oldKeys_[i]);
            if (s.old == s.now) break;
            if (!mark(x, i, oldUses_)) return false;
        }
        for (; k < nowEnd; ++k) {
            const Slot& s = slot(nowKeys_[k]);
            if (s.old == s.now) break;
            if (!mark(y, k, nowUses_)) return false;
        }
        if (i >= oldEnd || k >= nowEnd) break;
        if (!same(i, k)) return false;  // another order
        ++i, ++k;
    }
    return i >= oldEnd && k >= nowEnd;
}

void Damage::join() {
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < areas_.size() && !again; ++i)
            for (size_t k = i + 1; k < areas_.size() && !again; ++k)
                if (belong(areas_[i], areas_[k])) areas_[i] = around(areas_[i], areas_[k]), areas_[k] = areas_.back(), areas_.pop_back(), again = true;
    }
}

Change Damage::find(const Layer* old, size_t oldCount, const Layer* now, size_t nowCount, int w, int h, Boxes& boxes) {
    boxes_ = &boxes, w_ = w, h_ = h, changed_ = 0;
    areas_.clear();
    const auto at = [](const Layer* layers, size_t count, int source) {
        for (size_t i = 0; i < count; ++i)
            if (layers[i].source == source) return i;
        return count;
    };
    size_t last = 0;
    for (size_t k = 0; k < nowCount; ++k) {
        const size_t i = at(old, oldCount, now[k].source);
        if (i < oldCount) {
            if (i < last) return Change::everything;  // the sources lie over each other in another order
            last = i;
        }
        if (!layer(i < oldCount ? &old[i] : nullptr, &now[k])) return Change::everything;
    }
    for (size_t i = 0; i < oldCount; ++i)
        if (at(now, nowCount, old[i].source) == nowCount && !layer(&old[i], nullptr)) return Change::everything;
    join();
    if (areas_.empty()) return Change::nothing;
    double all = 0;
    for (const Area& a : areas_) all += sizeOf(a);
    return all > 0.7 * w * h ? Change::everything : Change::areas;
}

}  // namespace vinco
