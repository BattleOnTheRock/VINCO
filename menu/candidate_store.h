#pragma once

// Candidate Collector (pipeline stages 4 and 5). Scans feed validated model
// sightings in; nothing here ever touches a model library. Libraries receive a
// model only through an explicit Accept (menu.cpp -> CatalogLogger::ImportRecord).
//
// Game-independent and thread-safe: the scanner records on the game fiber, the
// catalog worker serializes on its own thread, the UI snapshots on the fiber.

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace vhcandidates {

enum class Category : std::uint8_t { Npc, Animal, Vehicle, Prop };
constexpr int kCategoryCount = 4;

enum class Status : std::uint8_t { New, Observed, Repeated, Validated, Accepted, Rejected };
constexpr int kStatusCount = 6;

const char* categoryName(Category c);      // "npc", "animal", "vehicle", "prop"
const char* categoryLibraryType(Category c);  // catalog entity_type: "ped", "animal", "vehicle", "object"
const char* statusName(Status s);          // "New", ... "Rejected"
bool parseCategory(const std::string& text, Category& out);
bool parseStatus(const std::string& text, Status& out);

// A model must be seen in this many *distinct scan passes* to reach a status.
struct Thresholds {
    std::uint32_t observedPasses = 2;
    std::uint32_t repeatedPasses = 3;
    std::uint32_t validatedPasses = 5;
    std::uint32_t validatedDistinctEntities = 1;  // set to 2+ to require several individuals
};

struct Candidate {
    Category category = Category::Npc;
    std::uint64_t modelKey = 0;           // 64-bit GET_ENTITY_MODEL key, exactly as returned
    std::string name;                     // dictionary name or "Unresolved model 0x..."
    Status status = Status::New;
    std::uint64_t sightings = 0;          // validated entity sightings (all passes)
    std::uint64_t passes = 0;             // distinct scan passes with a sighting
    std::uint64_t lastPass = 0;
    std::uint32_t distinctEntities = 0;   // distinct references seen (approximate past 8)
    std::uint32_t conflicts = 0;          // same key seen classified as another category
    std::string source;                   // first source: nearby-peds, nearby-vehicles, aimed, current-vehicle
    std::string firstSeenUtc, lastSeenUtc;
    std::string note;                     // reject reason / import result
    // Recently seen references, only to count distinct individuals. They are never
    // passed back to the game, so a stale reference can do no harm.
    std::array<std::uint64_t, 16> recentRefs{};  // 8 references x 2 cells
    std::uint32_t recentNext = 0;

    bool manual() const { return status == Status::Accepted || status == Status::Rejected; }
    int confidence(const Thresholds& t) const;  // 0..100
};

struct RecordResult {
    bool created = false;       // a new candidate (new model key in this category)
    bool newPass = false;       // first sighting of this candidate in this pass
    bool statusChanged = false;
    bool ignored = false;       // full store, invalid key
};

class CandidateStore {
public:
    static constexpr std::size_t kMaxCandidates = 4096;

    void SetThresholds(const Thresholds& t);
    Thresholds GetThresholds() const;

    // One validated sighting of an entity reference (refA, refB) in scan pass `pass`.
    RecordResult Record(Category category, std::uint64_t modelKey, std::uint64_t refA, std::uint64_t refB,
                        std::uint64_t pass, const std::string& source, const std::string& name,
                        const std::string& nowUtc);

    // A model key used by a player character: rejected for NPC/animal, now and later.
    void MarkPlayerModel(std::uint64_t modelKey);
    bool IsPlayerModel(std::uint64_t modelKey) const;

    bool Accept(Category category, std::uint64_t modelKey, const std::string& note = {});
    bool Reject(Category category, std::uint64_t modelKey, const std::string& reason);
    bool Reopen(Category category, std::uint64_t modelKey);  // back to automatic status
    bool SetName(Category category, std::uint64_t modelKey, const std::string& name);
    bool Get(Category category, std::uint64_t modelKey, Candidate& out) const;

    // Sorted: status (Validated first), then passes desc, then key.
    std::vector<Candidate> Snapshot(int categoryFilter = -1) const;  // -1 = all
    std::array<std::uint64_t, kStatusCount> StatusCounts(int categoryFilter = -1) const;
    std::size_t Size() const;
    std::uint64_t DroppedForCapacity() const;
    // True once, when the first model did not get a place any more: for the one notice the player gets about it.
    bool FullNews();

    std::string Serialize() const;                // TSV with header
    std::size_t Deserialize(const std::string&);  // merges; returns rows loaded
    bool Dirty() const;
    void ClearDirty();

private:
    void Recompute(Candidate& c) const;  // automatic status from counters; lock held
    Candidate* Find(Category c, std::uint64_t modelKey);
    const Candidate* Find(Category c, std::uint64_t modelKey) const;
    std::size_t SizeLocked() const;

    mutable std::mutex mutex_;
    std::array<std::unordered_map<std::uint64_t, Candidate>, kCategoryCount> byCategory_;
    std::unordered_map<std::uint64_t, std::uint8_t> keyCategories_;  // modelKey -> bitmask of categories seen
    std::unordered_map<std::uint64_t, bool> playerModels_;
    Thresholds thresholds_;
    std::uint64_t dropped_ = 0;
    bool fullTold_ = false;
    bool dirty_ = false;
};

std::string formatKey(std::uint64_t key);  // "0x" + 16 upper-case hex digits

} // namespace vhcandidates
