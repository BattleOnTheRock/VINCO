#include "studio_parts.h"

#include <algorithm>
#include <iterator>

namespace vinco::studioparts {
namespace {

constexpr uint16_t kNone = 0xFFFF;
constexpr uint32_t kDarkest = 36;
struct ModelRow { uint64_t key; uint32_t page, packed, system, graphics; };
struct ComponentRow { uint16_t model, finish; uint32_t bone; };
struct OptionRow { uint16_t component, rule; };
struct SlotRow { uint32_t slot; uint16_t first, count; };
struct WeaponRow { uint32_t item; uint16_t first, count, firstSold, sold; };
struct FinishRow { uint32_t item, slot; uint16_t finish; };
struct CarComponentRow { uint16_t model; uint32_t bone; uint16_t firstHidden; uint8_t hidden; };
struct ChoiceRow { uint32_t with, andWith; uint16_t component; };
struct CarPartRow { uint32_t item; uint8_t kind; uint16_t first, count, firstHidden, hidden, firstMark, marks, firstChoice, choices; };
struct BodyRow { uint32_t vehicle, part; };
#include "../../studio/data/studio_parts.inc"

template <class Row, size_t N> const Row* rowOf(const Row (&rows)[N], uint32_t key, uint32_t Row::*by) {
    const Row* r = std::lower_bound(std::begin(rows), std::end(rows), key, [by](const Row& row, uint32_t k) { return row.*by < k; });
    return r != std::end(rows) && r->*by == key ? r : nullptr;
}
bool holds(const std::vector<uint32_t>& list, uint32_t value) { return std::find(list.begin(), list.end(), value) != list.end(); }

// A condition: see words() of the tool. `at` ends behind it.
bool isTrue(const uint32_t*& at, const std::vector<uint32_t>& items) {
    switch (*at++) {
        case 1: case 2: {
            const bool all = at[-1] == 1;
            bool any = false, every = true;
            for (uint32_t n = *at++; n; --n) {  // to the end in any case: `at` has to pass all of them
                const bool one = isTrue(at, items);
                any |= one, every &= one;
            }
            return all ? every : any;
        }
        case 3: return !isTrue(at, items);
        case 4: return holds(items, *at++);
        default: return false;
    }
}
bool isTrue(uint16_t rule, const std::vector<uint32_t>& items) {
    const uint32_t* at = kRules + rule;
    return rule == 0 || isTrue(at, items);
}
// Calls each(item) for every item the condition asks about, until one call says true.
template <class Each> bool anyAsked(uint16_t rule, const Each& each) {
    if (!rule) return false;
    const uint32_t* at = kRules + rule;
    for (uint32_t open = 1; open; --open) switch (*at++) {
        case 1: case 2: open += *at++; break;
        case 3: ++open; break;
        case 4: if (each(*at++)) return true; break;
        default: break;
    }
    return false;
}
bool mentions(uint16_t rule, uint32_t item) { return anyAsked(rule, [item](uint32_t asked) { return asked == item; }); }

VsPiece pieceOf(uint16_t model, uint8_t kind) {
    const ModelRow& m = kModels[model];
    VsPiece p{};
    p.key = m.key, p.page = m.page & 0x7FFFFFFF, p.packed = m.packed, p.system = m.system, p.graphics = m.graphics;
    p.kind = kind, p.archive = static_cast<uint8_t>(m.page >> 31);
    return p;
}

// Most guns are black, and so is the stage: the dark end is lifted a little, or nobody sees the edges. White stays white.
uint32_t lifted(uint32_t tint) {
    if (!tint) return 0;
    uint32_t out = tint & 0xFF000000;
    for (int shift = 0; shift < 24; shift += 8) out |= (kDarkest + (tint >> shift & 255) * (255 - kDarkest) / 255) << shift;
    return out;
}

struct Worn { uint32_t slot; uint16_t component; };
const FinishRow* finishesOf(uint32_t item, const FinishRow*& end) {
    const FinishRow* first = std::lower_bound(std::begin(kFinishes), std::end(kFinishes), item, [](const FinishRow& row, uint32_t k) { return row.item < k; });
    for (end = first; end != std::end(kFinishes) && end->item == item;) ++end;
    return first;
}
// What an item is on a weapon whose own table does not know it ("Parts from any weapon"): the first table that says "this item alone: this model",
// else the first one that asks for it at all.
bool elsewhere(uint32_t item, Worn& out) {
    for (const bool alone : {true, false})
        for (const SlotRow& s : kSlots)
            for (int i = s.first; i < s.first + s.count; ++i) {
                const uint32_t* rule = kRules + kOptions[i].rule;
                if (kOptions[i].rule && kOptions[i].component != kNone && (alone ? rule[0] == 4 && rule[1] == item : mentions(kOptions[i].rule, item)))
                    return out = {s.slot, kOptions[i].component}, true;
            }
    return false;
}
bool known(const WeaponRow& w, uint32_t item) {
    for (int s = w.first; s < w.first + w.count; ++s)
        for (int i = kSlots[s].first; i < kSlots[s].first + kSlots[s].count; ++i)
            if (mentions(kOptions[i].rule, item)) return true;
    return false;
}

}  // namespace

bool hasWeapon(uint32_t weapon) { return rowOf(kWeapons, weapon, &WeaponRow::item) != nullptr; }
bool hasVehicle(uint32_t model) { return rowOf(kBodies, model, &BodyRow::vehicle) != nullptr; }

Built weapon(uint32_t weapon, const std::vector<uint32_t>& items) {
    Built out;
    const WeaponRow* w = rowOf(kWeapons, weapon, &WeaponRow::item);
    if (!w) return out;
    std::vector<Worn> worn;
    for (int s = w->first; s < w->first + w->count; ++s)
        for (int i = kSlots[s].first; i < kSlots[s].first + kSlots[s].count; ++i)
            if (isTrue(kOptions[i].rule, items)) {  // the first that fits, as in the game
                if (kOptions[i].component != kNone) worn.push_back({kSlots[s].slot, kOptions[i].component});
                break;
            }
    for (const uint32_t item : items) {
        const FinishRow* end = nullptr;
        if (known(*w, item) || finishesOf(item, end) != end) continue;
        Worn other{};
        if (!elsewhere(item, other)) { ++out.unknown; continue; }
        const auto same = std::find_if(worn.begin(), worn.end(), [&](const Worn& x) { return x.slot == other.slot; });
        if (same != worn.end()) *same = other;
        else worn.push_back(other);
    }
    for (const Worn& x : worn) {
        if (out.pieces.size() == static_cast<size_t>(kVsMostPieces)) break;
        VsPiece p = pieceOf(kComponents[x.component].model, out.pieces.empty() ? kVsRoot : kVsPart);
        p.bone = kComponents[x.component].bone;
        uint16_t finish = kComponents[x.component].finish;
        for (const uint32_t item : items) {
            const FinishRow* end = nullptr;
            for (const FinishRow* f = finishesOf(item, end); f != end; ++f) if (f->slot == x.slot) finish = f->finish;
        }
        if (finish != kNone) std::transform(kTints + size_t{finish} * 8, kTints + size_t{finish} * 8 + 8, p.zone, lifted);
        out.pieces.push_back(p);
    }
    return out;
}

std::vector<uint32_t> soldWith(uint32_t weapon) {
    const WeaponRow* w = rowOf(kWeapons, weapon, &WeaponRow::item);
    return w ? std::vector<uint32_t>(kHashes + w->firstSold, kHashes + w->firstSold + w->sold) : std::vector<uint32_t>();
}

std::vector<uint32_t> partsOf(uint32_t weapon) {
    std::vector<uint32_t> out;
    if (const WeaponRow* w = rowOf(kWeapons, weapon, &WeaponRow::item))
        for (int s = w->first; s < w->first + w->count; ++s)
            for (int i = kSlots[s].first; i < kSlots[s].first + kSlots[s].count; ++i)
                anyAsked(kOptions[i].rule, [&](uint32_t item) { if (!holds(out, item)) out.push_back(item); return false; });
    return out;
}

bool changesWeapon(uint32_t weapon, uint32_t item) {
    const WeaponRow* w = rowOf(kWeapons, weapon, &WeaponRow::item);
    const FinishRow* end = nullptr;
    Worn other{};
    return w && (known(*w, item) || finishesOf(item, end) != end || elsewhere(item, other));
}

std::vector<uint32_t> coloursOf(uint32_t item) {
    std::vector<uint32_t> out;
    const FinishRow* end = nullptr;
    for (const FinishRow* f = finishesOf(item, end); f != end; ++f)
        for (int z = 0; z < 8 && out.size() < 8; ++z)
            if (const uint32_t c = kTints[size_t{f->finish} * 8 + z] & 0xFFFFFF; !holds(out, c)) out.push_back(c);
    return out;
}

Built vehicle(uint32_t model, const std::vector<uint32_t>& items) {
    Built out;
    const BodyRow* body = rowOf(kBodies, model, &BodyRow::vehicle);
    if (!body) return out;
    std::vector<const CarPartRow*> parts;
    bool ownBody = false;
    for (const uint32_t item : items) {
        if (const CarPartRow* p = rowOf(kCarParts, item, &CarPartRow::item)) parts.push_back(p);
        ownBody |= std::any_of(std::begin(kBodies), std::end(kBodies), [item](const BodyRow& b) { return b.part == item; });
    }
    if (!ownBody)
        if (const CarPartRow* p = rowOf(kCarParts, body->part, &CarPartRow::item)) parts.insert(parts.begin(), p);
    std::vector<uint32_t> marks, hidden;
    std::vector<uint16_t> seen;
    for (const CarPartRow* p : parts) marks.insert(marks.end(), kHashes + p->firstMark, kHashes + p->firstMark + p->marks);
    const auto hide = [&](const uint32_t* first, int count) {
        for (int i = 0; i < count; ++i) if (!holds(hidden, first[i])) hidden.push_back(first[i]);
    };
    const auto add = [&](const CarPartRow& p, uint16_t component) {
        if (component == kNone || std::find(seen.begin(), seen.end(), component) != seen.end() || out.pieces.size() >= static_cast<size_t>(kVsMostPieces)) return;
        if (p.kind == 0) seen.push_back(component);
        const CarComponentRow& c = kCarComponents[component];
        VsPiece piece = pieceOf(c.model, static_cast<uint8_t>(p.kind ? kVsRim + p.kind - 1 : static_cast<int>(kVsBody)));
        piece.bone = c.bone;
        out.pieces.push_back(piece);
        hide(kHashes + c.firstHidden, c.hidden);
    };
    for (const CarPartRow* p : parts) {
        hide(kHashes + p->firstHidden, p->hidden);
        for (int i = 0; i < p->count; ++i) add(*p, kCarRuns[p->first + i]);
        for (int at = p->firstChoice; at < p->firstChoice + p->choices;) {  // of each choice the row with the most marks that are there; the first one asks for none
            const ChoiceRow* row = kChoices + at + 1;
            const int count = static_cast<int>(kChoices[at].with);
            const ChoiceRow* best = row;
            int most = 0;
            for (int i = 1; i < count; ++i) {
                const ChoiceRow& r = row[i];
                if ((r.with && !holds(marks, r.with)) || (r.andWith && !holds(marks, r.andWith))) continue;
                const int asks = (r.with != 0) + (r.andWith != 0);
                if (asks > most) most = asks, best = &r;
            }
            add(*p, best->component);
            at += count + 1;
        }
    }
    for (const uint32_t bone : hidden) {
        if (out.pieces.size() >= static_cast<size_t>(kVsMostPieces)) break;
        VsPiece p{};
        p.kind = kVsHide, p.bone = bone;
        out.pieces.push_back(p);
    }
    return out;
}

bool changesVehicle(uint32_t item) { return rowOf(kCarParts, item, &CarPartRow::item) != nullptr; }

Counts counts() {
    std::vector<uint32_t> asked;
    for (const OptionRow& o : kOptions) anyAsked(o.rule, [&](uint32_t item) { return asked.push_back(item), false; });
    std::sort(asked.begin(), asked.end());
    int finishes = 0;
    for (size_t i = 0; i < std::size(kFinishes); ++i) finishes += i == 0 || kFinishes[i].item != kFinishes[i - 1].item;
    return {static_cast<int>(std::size(kModels)), static_cast<int>(std::size(kWeapons)), static_cast<int>(std::unique(asked.begin(), asked.end()) - asked.begin()), finishes,
            static_cast<int>(std::size(kCarParts)), static_cast<int>(std::size(kBodies))};
}

}  // namespace vinco::studioparts
