#include "draw_list.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "../sdk/vinco/hook.h"  // the limits a plugin is told

namespace vinco {
namespace {

constexpr float kFar = VINCO_LARGEST_PLACE, kNear = VINCO_LEAST_PLACE;  // corners and names outside of this come from a broken projection

uint64_t mix(uint64_t h, uint64_t v) {
    h = (h ^ v) * 0x9E3779B97F4A7C15ull;
    return h ^ (h >> 29);
}

uint64_t mixBytes(uint64_t h, const void* data, size_t bytes) {
    const char* p = static_cast<const char*>(data);
    uint64_t v = 0;
    for (; bytes >= 8; p += 8, bytes -= 8) {
        std::memcpy(&v, p, 8);
        h = mix(h, v);
    }
    if (bytes) {
        v = 0;
        std::memcpy(&v, p, bytes);
        h = mix(h, v);
    }
    return h;
}

template <typename... T>
bool finite(T... v) { return (std::isfinite(v) && ...); }

bool inReach(float v) { return std::isfinite(v) && v >= kNear && v <= kFar; }

Item blank(Kind kind) {
    Item item{};
    item.kind = kind;
    item.picture = -1;
    return item;
}

// The opacity as a colour's alpha; 0 when nothing would be seen.
uint32_t opacityByte(float opacity) {
    return std::isfinite(opacity) ? static_cast<uint32_t>(std::lround(std::clamp(opacity, 0.f, 1.f) * 255.f)) : 0u;
}

}  // namespace

void List::clear() {
    items_.clear();
    letters_.clear();
    corners_.clear();
    check_ = 0;
    dropped_ = 0;
}

bool List::add(Item& item) {
    if (items_.size() >= kMostItems) {
        ++dropped_;
        return false;
    }
    for (float& v : item.n) v += 0.f;  // -0 and 0 are the same place
    uint64_t h = 0xCBF29CE484222325ull;
    h = mixBytes(h, item.n, sizeof item.n);
    h = mix(h, static_cast<uint64_t>(item.colour) << 32 | item.colour2);
    h = mix(h, static_cast<uint64_t>(static_cast<uint32_t>(item.picture)) << 32 | item.count);
    h = mix(h, static_cast<uint64_t>(item.weight) << 32 | static_cast<uint64_t>(item.kind) << 24 | static_cast<uint64_t>(item.align) << 16 |
                   static_cast<uint64_t>(item.family) << 8 | item.flags);
    if (item.kind == Kind::text || item.kind == Kind::name) h = mixBytes(h, letters_.data() + item.at, item.count * sizeof(wchar_t));
    if (item.kind == Kind::shape) h = mixBytes(h, corners_.data() + size_t{item.at} * 2, size_t{item.count} * 2 * sizeof(float));
    item.check = h;
    try {
        items_.push_back(item);
    } catch (const std::bad_alloc&) {
        ++dropped_;
        return false;
    }
    check_ = mix(check_, h);
    return true;
}

bool List::rect(float x, float y, float w, float h, uint32_t rgba) {
    if (!(rgba & 0xFF) || !finite(x, y, w, h)) return false;
    Item item = blank(Kind::rect);
    item.n[0] = x, item.n[1] = y, item.n[2] = w, item.n[3] = h;
    item.colour = rgba;
    return add(item);
}

// Puts the letters behind those that are there. 0: nothing to see, or no room.
static uint32_t putLetters(std::vector<wchar_t>& letters, const char* utf8, size_t most, unsigned& dropped) {
    const size_t bytes = strnlen(utf8, most * 3 + 1), at = letters.size();
    if (!bytes) return 0;
    try {
        letters.resize(at + bytes);  // never more letters than bytes
    } catch (const std::bad_alloc&) {
        ++dropped;
        return 0;
    }
    // broken bytes become the replacement sign
    const int got = MultiByteToWideChar(CP_UTF8, 0, utf8, static_cast<int>(bytes), letters.data() + at, static_cast<int>(bytes));
    if (got <= 0 || at + static_cast<size_t>(got) > most) {
        if (got > 0) ++dropped;
        letters.resize(at);
        return 0;
    }
    letters.resize(at + static_cast<size_t>(got));
    return static_cast<uint32_t>(got);
}

bool List::text(const char* utf8, float x, float y, float size, uint32_t rgba, int align, int family, int weight) {
    if (!utf8 || !(rgba & 0xFF) || !finite(x, y, size)) return false;
    Item item = blank(Kind::text);
    item.at = static_cast<uint32_t>(letters_.size());
    item.count = putLetters(letters_, utf8, kMostLetters, dropped_);
    if (!item.count) return false;
    item.n[0] = x, item.n[1] = y, item.n[2] = size;
    item.colour = rgba;
    item.align = static_cast<uint8_t>(align == 1 || align == 2 ? align : 0);
    item.family = static_cast<uint8_t>(std::clamp(family, 0, 2));
    item.weight = static_cast<uint16_t>(weight <= 0 ? 0 : std::clamp(weight, 100, 900));
    if (add(item)) return true;
    letters_.resize(item.at);
    return false;
}

bool List::name(const char* utf8, float x, float y, float size, uint32_t rgba, uint32_t edge, float degrees, int weight, int flags) {
    if (!utf8 || !*utf8 || strnlen(utf8, VINCO_MOST_AROUND_BYTES + 1) > VINCO_MOST_AROUND_BYTES || !(rgba & 0xFF)) return false;
    if (!inReach(x) || !inReach(y) || !finite(size, degrees) || size <= 0.f) return false;
    Item item = blank(Kind::name);
    item.at = static_cast<uint32_t>(letters_.size());
    item.count = putLetters(letters_, utf8, kMostLetters, dropped_);
    if (!item.count) return false;
    item.n[0] = x, item.n[1] = y, item.n[2] = size, item.n[3] = std::fmod(degrees, 360.f);
    item.colour = rgba, item.colour2 = edge;
    item.weight = static_cast<uint16_t>(weight <= 0 ? 600 : std::clamp(weight, 100, 900));
    item.flags = static_cast<uint8_t>(flags & 3);
    if (add(item)) return true;
    letters_.resize(item.at);
    return false;
}

bool List::polygon(const float* xy, int corners, int most, Item& item) {
    if (!xy || corners < VINCO_FEWEST_CORNERS || corners > most) return false;
    for (int i = 0; i < corners * 2; ++i)
        if (!inReach(xy[i])) return false;
    item.at = static_cast<uint32_t>(corners_.size() / 2);
    item.count = static_cast<uint32_t>(corners);
    try {
        corners_.insert(corners_.end(), xy, xy + size_t{item.count} * 2);
    } catch (const std::bad_alloc&) {
        ++dropped_;
        return false;
    }
    if (add(item)) return true;
    corners_.resize(size_t{item.at} * 2);
    return false;
}

bool List::shape(const float* xy, int corners, uint32_t rgba) {
    if (!(rgba & 0xFF)) return false;
    Item item = blank(Kind::shape);
    item.colour = item.colour2 = rgba;
    return polygon(xy, corners, VINCO_MOST_CORNERS, item);
}

bool List::blend(const float* xy, int corners, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    if (!((from | to) & 0xFF) || !finite(x0, y0, x1, y1)) return false;
    Item item = blank(Kind::shape);
    item.colour = from, item.colour2 = to;
    item.n[0] = x0, item.n[1] = y0, item.n[2] = x1, item.n[3] = y1;
    item.flags = 1;
    return polygon(xy, corners, VINCO_MOST_BLEND_CORNERS, item);
}

bool List::picture(int id, float x, float y, float w, float h, float opacity) {
    const uint32_t seen = opacityByte(opacity);
    if (id < 0 || !seen || !finite(x, y, w, h)) return false;
    Item item = blank(Kind::picture);
    item.picture = id;
    item.colour = 0xFFFFFF00u | seen;
    item.n[0] = x, item.n[1] = y, item.n[2] = w, item.n[3] = std::max(h, 0.f);
    return add(item);
}

bool List::part(int id, float x, float y, float w, float h, int srcX, int srcY, int srcW, int srcH, float opacity) {
    const uint32_t seen = opacityByte(opacity);
    if (id < 0 || !seen || !finite(x, y, w, h) || srcX < 0 || srcY < 0 || srcW <= 0 || srcH <= 0) return false;
    Item item = blank(Kind::picture);
    item.picture = id;
    item.colour = 0xFFFFFF00u | seen;
    item.n[0] = x, item.n[1] = y, item.n[2] = w, item.n[3] = std::max(h, 0.f);
    const int src[4] = {srcX, srcY, srcW, srcH};
    for (int i = 0; i < 4; ++i) item.n[4 + i] = static_cast<float>(std::min(src[i], 1 << 24));  // no picture is that large
    return add(item);
}

bool List::operator==(const List& other) const {
    if (check_ != other.check_ || items_.size() != other.items_.size() || letters_.size() != other.letters_.size() ||
        corners_.size() != other.corners_.size())
        return false;
    const auto same = [](const auto& a, const auto& b) { return a.empty() || !std::memcmp(a.data(), b.data(), a.size() * sizeof a[0]); };
    return same(items_, other.items_) && same(letters_, other.letters_) && same(corners_, other.corners_);
}

bool sameItem(const List& a, const Item& x, const List& b, const Item& y) {
    if (x.check != y.check || x.count != y.count) return false;
    Item moved = y;
    moved.at = x.at;
    if (std::memcmp(&x, &moved, sizeof x)) return false;
    if (x.kind == Kind::text || x.kind == Kind::name) return !std::memcmp(a.letters(x), b.letters(y), x.count * sizeof(wchar_t));
    if (x.kind == Kind::shape) return !std::memcmp(a.corners(x), b.corners(y), size_t{x.count} * 2 * sizeof(float));
    return true;
}

List& Source::begin() {
    back_->clear();
    return *back_;
}

bool Source::hand() {
    const List* last;
    {
        std::lock_guard<std::mutex> hold(lock_);
        last = fresh_ ? wait_ : now_;
    }
    // The last list handed over stays as it is until this thread hands over another one, so it can be read without the lock.
    if (*back_ == *last) return false;
    std::lock_guard<std::mutex> hold(lock_);
    std::swap(back_, wait_);
    fresh_ = true;
    return true;
}

bool Source::take() {
    std::lock_guard<std::mutex> hold(lock_);
    if (!fresh_) return false;
    fresh_ = false;
    if (now_ == shown_) {  // what is shown stays readable beside the new one
        now_ = free_;
        free_ = nullptr;
    }
    std::swap(now_, wait_);
    return true;
}

void Source::painted() {
    if (now_ == shown_) return;
    free_ = shown_;
    shown_ = now_;
}

}  // namespace vinco
