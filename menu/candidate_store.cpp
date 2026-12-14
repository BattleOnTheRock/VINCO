#include "candidate_store.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace vhcandidates {
namespace {

std::uint8_t bit(Category c) { return static_cast<std::uint8_t>(1u << static_cast<unsigned>(c)); }

int popcount8(std::uint8_t v) {
    int n = 0;
    for (; v; v &= static_cast<std::uint8_t>(v - 1)) ++n;
    return n;
}

std::string escapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out.push_back(c);
        }
    }
    return out;
}

std::string unescapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 >= value.size()) { out.push_back(value[i]); continue; }
        const char c = value[++i];
        out.push_back(c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c);
    }
    return out;
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    for (;;) {
        const std::size_t tab = line.find('\t', start);
        if (tab == std::string::npos) { fields.push_back(line.substr(start)); break; }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

bool parseU64(const std::string& text, std::uint64_t& out, int base) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        out = std::stoull(text, &used, base);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

int statusOrder(Status s) {
    switch (s) {
        case Status::Validated: return 0;
        case Status::Repeated: return 1;
        case Status::Observed: return 2;
        case Status::New: return 3;
        case Status::Accepted: return 4;
        default: return 5;
    }
}

constexpr const char* kPlayerModelNote = "player model";

}  // namespace

const char* categoryName(Category c) {
    switch (c) {
        case Category::Npc: return "npc";
        case Category::Animal: return "animal";
        case Category::Vehicle: return "vehicle";
        default: return "prop";
    }
}

const char* categoryLibraryType(Category c) {
    switch (c) {
        case Category::Npc: return "ped";
        case Category::Animal: return "animal";
        case Category::Vehicle: return "vehicle";
        default: return "object";
    }
}

const char* statusName(Status s) {
    switch (s) {
        case Status::New: return "New";
        case Status::Observed: return "Observed";
        case Status::Repeated: return "Repeated";
        case Status::Validated: return "Validated";
        case Status::Accepted: return "Accepted";
        default: return "Rejected";
    }
}

bool parseCategory(const std::string& text, Category& out) {
    for (int i = 0; i < kCategoryCount; ++i) {
        if (text == categoryName(static_cast<Category>(i))) { out = static_cast<Category>(i); return true; }
    }
    return false;
}

bool parseStatus(const std::string& text, Status& out) {
    for (int i = 0; i < kStatusCount; ++i) {
        if (text == statusName(static_cast<Status>(i))) { out = static_cast<Status>(i); return true; }
    }
    return false;
}

std::string formatKey(std::uint64_t key) {
    char buffer[24];
    std::snprintf(buffer, sizeof(buffer), "0x%016llX", static_cast<unsigned long long>(key));
    return buffer;
}

int Candidate::confidence(const Thresholds& t) const {
    if (status == Status::Rejected) return 0;
    const std::uint64_t need = std::max<std::uint64_t>(1, t.validatedPasses);
    const std::uint64_t p = std::min<std::uint64_t>(passes, need);
    int score = static_cast<int>(p * 70 / need);
    score += static_cast<int>(std::min<std::uint32_t>(distinctEntities, 3)) * 10;
    score -= static_cast<int>(conflicts) * 40;
    return std::clamp(score, 0, 100);
}

void CandidateStore::SetThresholds(const Thresholds& t) {
    std::lock_guard<std::mutex> lock(mutex_);
    thresholds_ = t;
    // Keep the ladder monotonic whatever the menu chose.
    thresholds_.observedPasses = std::max<std::uint32_t>(1, thresholds_.observedPasses);
    thresholds_.repeatedPasses = std::max(thresholds_.repeatedPasses, thresholds_.observedPasses);
    thresholds_.validatedPasses = std::max(thresholds_.validatedPasses, thresholds_.repeatedPasses);
    for (auto& map : byCategory_)
        for (auto& pair : map) Recompute(pair.second);
}

Thresholds CandidateStore::GetThresholds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return thresholds_;
}

Candidate* CandidateStore::Find(Category c, std::uint64_t modelKey) {
    auto& map = byCategory_[static_cast<std::size_t>(c)];
    auto it = map.find(modelKey);
    return it == map.end() ? nullptr : &it->second;
}

const Candidate* CandidateStore::Find(Category c, std::uint64_t modelKey) const {
    const auto& map = byCategory_[static_cast<std::size_t>(c)];
    auto it = map.find(modelKey);
    return it == map.end() ? nullptr : &it->second;
}

std::size_t CandidateStore::SizeLocked() const {
    std::size_t n = 0;
    for (const auto& map : byCategory_) n += map.size();
    return n;
}

void CandidateStore::Recompute(Candidate& c) const {
    const bool pedLike = c.category == Category::Npc || c.category == Category::Animal;
    if (pedLike && playerModels_.count(c.modelKey) && c.status != Status::Rejected) {
        c.status = Status::Rejected;
        c.note = kPlayerModelNote;
        return;
    }
    if (c.manual()) return;
    const Thresholds& t = thresholds_;
    if (c.passes >= t.validatedPasses && c.distinctEntities >= t.validatedDistinctEntities && c.conflicts == 0)
        c.status = Status::Validated;
    else if (c.passes >= t.repeatedPasses)
        c.status = Status::Repeated;
    else if (c.passes >= t.observedPasses)
        c.status = Status::Observed;
    else
        c.status = Status::New;
}

RecordResult CandidateStore::Record(Category category, std::uint64_t modelKey, std::uint64_t refA, std::uint64_t refB,
                                    std::uint64_t pass, const std::string& source, const std::string& name,
                                    const std::string& nowUtc) {
    RecordResult result;
    if (modelKey == 0) { result.ignored = true; return result; }
    std::lock_guard<std::mutex> lock(mutex_);
    Candidate* c = Find(category, modelKey);
    if (!c) {
        if (SizeLocked() >= kMaxCandidates) {
            ++dropped_;
            result.ignored = true;
            return result;
        }
        Candidate fresh;
        fresh.category = category;
        fresh.modelKey = modelKey;
        fresh.name = name;
        fresh.source = source;
        fresh.firstSeenUtc = nowUtc;
        c = &byCategory_[static_cast<std::size_t>(category)].emplace(modelKey, std::move(fresh)).first->second;
        result.created = true;
    }
    const Status before = c->status;

    ++c->sightings;
    c->lastSeenUtc = nowUtc;
    if (c->lastPass != pass) {
        c->lastPass = pass;
        ++c->passes;
        result.newPass = true;
    }
    if (!name.empty() && (c->name.empty() || (c->name.rfind("Unresolved model ", 0) == 0 &&
                                              name.rfind("Unresolved model ", 0) != 0)))
        c->name = name;
    if (refA || refB) {
        bool known = false;
        for (std::size_t i = 0; i < c->recentRefs.size(); i += 2) {
            if (c->recentRefs[i] == refA && c->recentRefs[i + 1] == refB) { known = true; break; }
        }
        if (!known) {
            ++c->distinctEntities;
            const std::size_t slot = (c->recentNext % (c->recentRefs.size() / 2)) * 2;
            c->recentRefs[slot] = refA;
            c->recentRefs[slot + 1] = refB;
            ++c->recentNext;
        }
    }

    // The same model key classified as two categories is a red flag for both.
    std::uint8_t& mask = keyCategories_[modelKey];
    const std::uint8_t previousMask = mask;
    mask = static_cast<std::uint8_t>(mask | bit(category));
    if (mask != previousMask && popcount8(mask) > 1) {
        const std::uint32_t conflicts = static_cast<std::uint32_t>(popcount8(mask) - 1);
        for (int i = 0; i < kCategoryCount; ++i) {
            if (!(mask & bit(static_cast<Category>(i)))) continue;
            if (Candidate* other = Find(static_cast<Category>(i), modelKey)) {
                other->conflicts = conflicts;
                if (other != c) Recompute(*other);
            }
        }
    }

    Recompute(*c);
    result.statusChanged = before != c->status || result.created;
    dirty_ = true;
    return result;
}

void CandidateStore::MarkPlayerModel(std::uint64_t modelKey) {
    if (!modelKey) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (playerModels_.count(modelKey)) return;
    playerModels_[modelKey] = true;
    for (Category c : {Category::Npc, Category::Animal}) {
        if (Candidate* candidate = Find(c, modelKey)) {
            Recompute(*candidate);
            dirty_ = true;
        }
    }
}

bool CandidateStore::IsPlayerModel(std::uint64_t modelKey) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return playerModels_.count(modelKey) != 0;
}

bool CandidateStore::Accept(Category category, std::uint64_t modelKey, const std::string& note) {
    std::lock_guard<std::mutex> lock(mutex_);
    Candidate* c = Find(category, modelKey);
    if (!c) return false;
    const bool pedLike = category == Category::Npc || category == Category::Animal;
    if (pedLike && playerModels_.count(modelKey)) return false;  // never a player model as NPC
    c->status = Status::Accepted;
    c->note = note;
    dirty_ = true;
    return true;
}

bool CandidateStore::Reject(Category category, std::uint64_t modelKey, const std::string& reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    Candidate* c = Find(category, modelKey);
    if (!c) return false;
    c->status = Status::Rejected;
    c->note = reason;
    dirty_ = true;
    return true;
}

bool CandidateStore::Reopen(Category category, std::uint64_t modelKey) {
    std::lock_guard<std::mutex> lock(mutex_);
    Candidate* c = Find(category, modelKey);
    if (!c) return false;
    c->status = Status::New;
    c->note.clear();
    Recompute(*c);
    dirty_ = true;
    return true;
}

bool CandidateStore::SetName(Category category, std::uint64_t modelKey, const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    Candidate* c = Find(category, modelKey);
    if (!c || name.empty()) return false;
    c->name = name;
    dirty_ = true;
    return true;
}

bool CandidateStore::Get(Category category, std::uint64_t modelKey, Candidate& out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Candidate* c = Find(category, modelKey);
    if (!c) return false;
    out = *c;
    return true;
}

std::vector<Candidate> CandidateStore::Snapshot(int categoryFilter) const {
    std::vector<Candidate> out;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (int i = 0; i < kCategoryCount; ++i) {
            if (categoryFilter >= 0 && categoryFilter != i) continue;
            for (const auto& pair : byCategory_[static_cast<std::size_t>(i)]) out.push_back(pair.second);
        }
    }
    std::sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) {
        if (statusOrder(a.status) != statusOrder(b.status)) return statusOrder(a.status) < statusOrder(b.status);
        if (a.passes != b.passes) return a.passes > b.passes;
        if (a.category != b.category) return a.category < b.category;
        return a.modelKey < b.modelKey;
    });
    return out;
}

std::array<std::uint64_t, kStatusCount> CandidateStore::StatusCounts(int categoryFilter) const {
    std::array<std::uint64_t, kStatusCount> counts{};
    std::lock_guard<std::mutex> lock(mutex_);
    for (int i = 0; i < kCategoryCount; ++i) {
        if (categoryFilter >= 0 && categoryFilter != i) continue;
        for (const auto& pair : byCategory_[static_cast<std::size_t>(i)])
            ++counts[static_cast<std::size_t>(pair.second.status)];
    }
    return counts;
}

std::size_t CandidateStore::Size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return SizeLocked();
}

std::uint64_t CandidateStore::DroppedForCapacity() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
}

std::string CandidateStore::Serialize() const {
    std::ostringstream out;
    out << "category\tmodel_key\tstatus\tmodel_name\tsightings\tpasses\tdistinct_entities\tconflicts\tsource\t"
           "first_seen_utc\tlast_seen_utc\tnote\n";
    for (const Candidate& c : Snapshot()) {
        out << categoryName(c.category) << '\t' << formatKey(c.modelKey) << '\t' << statusName(c.status) << '\t'
            << escapeField(c.name) << '\t' << c.sightings << '\t' << c.passes << '\t' << c.distinctEntities << '\t'
            << c.conflicts << '\t' << escapeField(c.source) << '\t' << escapeField(c.firstSeenUtc) << '\t'
            << escapeField(c.lastSeenUtc) << '\t' << escapeField(c.note) << '\n';
    }
    return out.str();
}

std::size_t CandidateStore::Deserialize(const std::string& text) {
    std::istringstream in(text);
    std::string line;
    std::size_t loaded = 0;
    bool header = true;
    std::lock_guard<std::mutex> lock(mutex_);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (header) { header = false; continue; }
        if (line.empty() || line[0] == '#') continue;
        const auto f = splitTabs(line);
        if (f.size() < 12) continue;
        Candidate c;
        std::uint64_t key = 0, sightings = 0, passes = 0, distinct = 0, conflicts = 0;
        if (!parseCategory(f[0], c.category) || f[1].size() != 18 || f[1].rfind("0x", 0) != 0 ||
            !parseU64(f[1].substr(2), key, 16) || key == 0 || !parseStatus(f[2], c.status) ||
            !parseU64(f[4], sightings, 10) || !parseU64(f[5], passes, 10) || !parseU64(f[6], distinct, 10) ||
            !parseU64(f[7], conflicts, 10))
            continue;  // exact 64-bit keys only: an 8-digit (32-bit) value is never widened
        c.modelKey = key;
        c.name = unescapeField(f[3]);
        c.sightings = sightings;
        c.passes = passes;
        c.distinctEntities = static_cast<std::uint32_t>(std::min<std::uint64_t>(distinct, UINT32_MAX));
        c.conflicts = static_cast<std::uint32_t>(std::min<std::uint64_t>(conflicts, UINT32_MAX));
        c.source = unescapeField(f[8]);
        c.firstSeenUtc = unescapeField(f[9]);
        c.lastSeenUtc = unescapeField(f[10]);
        c.note = unescapeField(f[11]);

        Candidate* existing = Find(c.category, key);
        if (!existing) {
            if (SizeLocked() >= kMaxCandidates) { ++dropped_; continue; }
            existing = &byCategory_[static_cast<std::size_t>(c.category)].emplace(key, c).first->second;
        } else {
            existing->sightings = std::max(existing->sightings, c.sightings);
            existing->passes = std::max(existing->passes, c.passes);
            existing->distinctEntities = std::max(existing->distinctEntities, c.distinctEntities);
            existing->conflicts = std::max(existing->conflicts, c.conflicts);
            if (c.manual()) { existing->status = c.status; existing->note = c.note; }
        }
        keyCategories_[key] = static_cast<std::uint8_t>(keyCategories_[key] | bit(c.category));
        Recompute(*existing);
        ++loaded;
    }
    return loaded;
}

bool CandidateStore::Dirty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dirty_;
}

void CandidateStore::ClearDirty() {
    std::lock_guard<std::mutex> lock(mutex_);
    dirty_ = false;
}

}  // namespace vhcandidates
