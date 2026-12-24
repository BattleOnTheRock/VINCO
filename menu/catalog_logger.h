#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <unordered_map>
#include <vector>

namespace vhcatalog {

struct ModelRecord {
    std::string entity_type;
    std::string model_id_kind;
    std::string model_hash;
    std::string model_name;
    std::string name_source;
    std::string first_seen_utc;
    std::string last_seen_utc;
    uint64_t observations = 0;
    // Display-only fields filled by Snapshot(); never written to VINCO_Catalog.tsv.
    std::string user_name;    // VINCO_UserNames.tsv: wins in the display, never replaces model_name
    std::string model_class;  // user class, else the dictionary's optional 5th column
    std::string traits;       // facts read from a live entity during a scan (VINCO_ModelTraits.tsv)
};

// What the menu shows for one model key: the best name, where it comes from, class and traits.
struct ModelDisplay {
    std::string name;
    std::string source;  // user, dictionary, provided/candidate-import (record), fallback-hash
    std::string userName, dictionaryName, modelClass, traits;
    bool inLibrary = false;
};

// The logger has deliberately no dependency on game natives. All discovery
// calls must be made by the plugin's game-script fiber; this class only queues,
// deduplicates and persists records on its own low-priority worker thread.
class CatalogLogger {
public:
    CatalogLogger() = default;
    ~CatalogLogger();
    CatalogLogger(const CatalogLogger&) = delete;
    CatalogLogger& operator=(const CatalogLogger&) = delete;

    bool Start(const std::filesystem::path& directory);
    bool Stop(); // false when the final event/snapshot persistence could not complete
    void SetEnabled(bool enabled);
    void RequestFlush();
    bool IsEnabled() const;

    // hash is a numeric value. native_hash32 is rendered as 8 hex digits;
    // spawn_key64 is rendered as 16. The two identifier kinds never coalesce.
    // Entity types: vehicle, ped (NPC library), animal, object (prop library).
    bool Observe(const std::string& entityType, const std::string& idKind, uint64_t hash,
                 const std::string& resolvedName = {}, const std::string& nameSource = {});
    // Updates the counters of a model that is already in a library; never adds one.
    // This is how scans touch libraries since 0.3.5: new models go to candidates.
    bool ObserveExisting(const std::string& entityType, const std::string& idKind, uint64_t hash);

    enum class ImportResult { Added, AlreadyPresent, Invalid, NotRunning };
    // Explicit, user-confirmed library import of an accepted candidate. Works while
    // the scanner is OFF. An existing record is never modified or overwritten.
    ImportResult ImportRecord(const std::string& entityType, const std::string& idKind, uint64_t hash,
                              const std::string& name, const std::string& nameSource, uint64_t observations,
                              const std::string& firstSeenUtc);
    bool Contains(const std::string& entityType, const std::string& idKind, uint64_t hash) const;
    // Dictionary entries (VINCO_ModelNames.tsv) of one entity type and id kind: key and name. Read only; used by the
    // explicit "add the dictionary's props" action, never by scans.
    std::vector<std::pair<uint64_t, std::string>> DictionaryEntries(const std::string& entityType,
                                                                     const std::string& idKind) const;

    // Dictionary name only (VINCO_ModelNames.tsv) or "Unresolved model 0x...". User names are
    // deliberately not returned here: this is what scans store, and a user name is display-only.
    std::string ResolveName(const std::string& entityType, const std::string& idKind, uint64_t hash) const;
    // Best display name: user name > library record name > dictionary > fallback; plus class and traits.
    ModelDisplay Describe(const std::string& entityType, const std::string& idKind, uint64_t hash) const;

    // User naming, persisted to VINCO_UserNames.tsv by the worker. The dictionary file and the
    // catalog's own names are never modified. An empty name and class removes the user entry.
    // A class must be one of ClassOptions(entityType). Works for models that are not in a library yet.
    enum class NameResult { Saved, Cleared, Invalid, NotRunning };
    NameResult SetUserName(const std::string& entityType, const std::string& idKind, uint64_t hash,
                           const std::string& name, const std::string& modelClass);
    // Automatic traits (short text such as "Human, male"), persisted to VINCO_ModelTraits.tsv.
    // Returns true when the stored text changed.
    bool SetTraits(const std::string& entityType, const std::string& idKind, uint64_t hash, const std::string& traits);
    bool HasTraits(const std::string& entityType, const std::string& idKind, uint64_t hash) const;
    static const std::vector<std::string>& ClassOptions(const std::string& entityType);
    // Control characters become spaces, runs of spaces collapse, trimmed, at most kMaxNameBytes
    // bytes without splitting a UTF-8 sequence.
    static std::string SanitizeText(const std::string& text, size_t maxBytes);
    static constexpr size_t kMaxNameBytes = 64;
    static constexpr size_t kMaxTraitBytes = 96;
    bool ReloadNameMap(); // reload exact mappings and upgrade existing fallback records
    std::vector<ModelRecord> Snapshot(const std::string& entityType = {}) const;
    uint64_t Count(const std::string& entityType = {}) const;
    uint64_t ResolvedCount(const std::string& entityType = {}) const;
    std::filesystem::path Directory() const;

    // Extra state persisted by the worker beside the catalog (the candidate list).
    // Register before Start. `load` runs once on the worker thread with the file's
    // contents; `save` is called on the worker for every snapshot and its text is
    // written atomically. Neither runs on the game fiber.
    void SetAuxFile(const std::string& fileName, std::function<void(const std::string&)> load,
                    std::function<std::string()> save);

    // A line for VINCO_Discovery.log. Written by the worker (never on the game
    // fiber); the file is rotated at kDiagnosticLogLimit bytes, one old generation
    // is kept. Lines beyond a bounded queue are dropped and counted.
    void QueueDiagnostic(const std::string& line);
    uint64_t DroppedDiagnostics() const;

    static constexpr uint64_t kDiagnosticLogLimit = 16 * 1024 * 1024;
    // Where VINCO_Discovery.log goes; empty = <catalog folder>/VINCO_Discovery.log. Set before Start.
    void SetDiagnosticLogFile(const std::filesystem::path& file) { diagnosticLog_ = file; }
    static constexpr uint64_t kJournalLimit = 2 * 1024 * 1024;
    static constexpr size_t kMaxQueuedDiagnostics = 512;

    static bool IsKnownEntityType(const std::string& entityType);

    static std::string FormatHash(const std::string& idKind, uint64_t hash);

private:
    static std::string TimestampUtc();
    static std::string EscapeJson(const std::string& value);
    static std::string EscapeTsv(const std::string& value);
    static std::string MakeKey(const std::string& entityType, const std::string& idKind,
                               const std::string& modelHash);

    struct UserEntry { std::string name, modelClass; };
    using NameMap = std::unordered_map<std::string, std::string>;
    bool ParseNameFile(NameMap& names, NameMap& classes) const;  // false when the file cannot be read
    void LoadNameMap();
    void LoadUserData();  // user names and traits
    void LoadCatalog();
    std::string UserNamesText() const;  // callers hold mutex_
    std::string TraitsText() const;     // callers hold mutex_
    void WorkerMain();
    bool AppendEvents(const std::vector<ModelRecord>& events);
    bool WriteCatalogSnapshot(const std::vector<ModelRecord>& records);
    bool WriteDiagnostics(const std::vector<std::string>& lines);
    void RotateJournalIfLarge();
    static bool WriteFileAtomic(const std::filesystem::path& dest, const std::string& contents);

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::unordered_map<std::string, ModelRecord> records_;
    std::unordered_map<std::string, std::string> names_;
    std::unordered_map<std::string, std::string> dictionaryClasses_;
    std::unordered_map<std::string, UserEntry> userNames_;
    std::unordered_map<std::string, std::string> traits_;
    std::unordered_map<std::string, std::string> baseTraits_;  // of VINCO_BaseCatalog.tsv: shown when no scan here knows better, never saved
    bool userNamesDirty_ = false;
    bool traitsDirty_ = false;
    std::deque<ModelRecord> pending_;
    std::deque<std::string> diagnostics_;
    uint64_t droppedDiagnostics_ = 0;
    std::string auxFileName_;
    std::function<void(const std::string&)> auxLoad_;
    std::function<std::string()> auxSave_;
    std::filesystem::path directory_;
    std::filesystem::path diagnosticLog_;
    std::thread worker_;
    std::atomic<bool> enabled_{false};
    bool running_ = false;
    bool stopRequested_ = false;
    bool flushRequested_ = false;
    bool lastStopFlushSucceeded_ = true;
};

} // namespace vhcatalog
