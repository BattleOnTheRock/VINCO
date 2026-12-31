#include "catalog_logger.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <utility>

#include "file_core.h"
#include "text_core.h"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace vhcatalog {
namespace {

using textcore::splitTabs;
std::string trim(const std::string& value) { return textcore::trim(value); }  // a tab stays: it stands between the cells
std::string unescapeTsv(const std::string& value) { return textcore::unescapeCell(value); }
bool isResolvedName(const std::string& name, const std::string& source) {
    return !name.empty() && source != "fallback-hash" && name.rfind("Unresolved model ", 0) != 0;
}

bool validIdKind(const std::string& kind) { return kind == "native_hash32" || kind == "spawn_key64"; }

// A file of the player, read whole. False: it is there but cannot be read now, and nobody knows what is in it. A file that is not there
// is an empty one.
bool fileText(const std::filesystem::path& path, std::string& text) {
    const filecore::Read got = filecore::readWhole(path, text);
    return got == filecore::Read::done || got == filecore::Read::notThere;
}
// Each line of a text as std::getline gives the lines of a file.
template <class Take> void eachLine(const std::string& text, Take&& take) {
    std::string line;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        line.assign(text, at, end - at);
        take(line);
        at = end + 1;
    }
}

// Dictionary class tokens are free-form but short and plain: [a-z0-9-], at most 24 characters.
bool plainClassToken(const std::string& value) {
    if (value.empty() || value.size() > 24) return false;
    for (const unsigned char c : value)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}

std::string upperAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

std::string normalizeHash(std::string value) {
    value = trim(std::move(value));
    if (value.size() >= 2 && value[0] == '0' && (value[1] == 'x' || value[1] == 'X')) {
        return std::string("0x") + upperAscii(value.substr(2));
    }
    return upperAscii(std::move(value));
}

// The text of a key in a line of VINCO_Discoveries.jsonl, as AppendEvents writes it: no blanks round the colon. VALUE is only touched
// when the whole text could be read.
bool jsonStringField(const std::string& line, const std::string& key, std::string& value) {
    const std::string start = "\"" + key + "\":\"";
    size_t at = line.find(start);
    if (at == std::string::npos) return false;
    std::string out;
    for (at += start.size(); at < line.size(); ++at) {
        const char c = line[at];
        if (c == '"') return value = std::move(out), true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++at >= line.size()) return false;
        switch (line[at]) {
            case '"': case '\\': case '/': out += line[at]; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {  // the writer uses it for control characters only
                uint64_t code = 0;
                const std::string digits = line.substr(at + 1, 4);
                if (digits.size() != 4 || digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
                    !textcore::hexNumber(digits, code))
                    return false;
                out += code <= 0x7F ? static_cast<char>(code) : '?';
                at += 4;
                break;
            }
            default: return false;
        }
    }
    return false;  // no closing quote: half a line
}
bool jsonNumberField(const std::string& line, const std::string& key, uint64_t& value) {
    const std::string needle = "\"" + key + "\":";
    size_t start = line.find(needle);
    if (start == std::string::npos) return false;
    start += needle.size();
    while (start < line.size() && line[start] == ' ') ++start;
    size_t end = start;
    while (end < line.size() && line[end] >= '0' && line[end] <= '9') ++end;
    if (end == start) return false;
    try { value = std::stoull(line.substr(start, end - start)); }
    catch (...) { return false; }
    return true;
}

} // namespace

CatalogLogger::~CatalogLogger() { (void)Stop(); }

bool CatalogLogger::Start(const std::filesystem::path& directory) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (running_) return true;

    directory_ = directory;
    std::error_code ec;
    std::filesystem::create_directories(directory_, ec);
    if (ec) return false;
    const auto probePath = directory_ / ".vinco_logger_write_test";
    {
        std::ofstream probe(probePath, std::ios::binary | std::ios::trunc);
        if (!probe) return false;
        probe << "ok";
        if (!probe.good()) return false;
    }
    std::filesystem::remove(probePath, ec);

    stopRequested_ = false;
    flushRequested_ = false;
    lastStopFlushSucceeded_ = true;
    enabled_.store(false);
    LoadNameMap();
    LoadUserData();
    LoadCatalog();
    running_ = true;
    try {
        worker_ = std::thread(&CatalogLogger::WorkerMain, this);
    } catch (...) {
        running_ = false;
        return false;
    }
    return true;
}

bool CatalogLogger::Stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return true;
        enabled_.store(false);
        stopRequested_ = true;
        flushRequested_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) worker_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
    return lastStopFlushSucceeded_;
}

void CatalogLogger::SetEnabled(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return;
        const bool previous = enabled_.load();
        if (previous == enabled) return;
        enabled_.store(enabled);
        if (!enabled) flushRequested_ = true; // persist final counters before idling
    }
    wake_.notify_one();
}

void CatalogLogger::RequestFlush() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return;
        flushRequested_ = true;
    }
    wake_.notify_one();
}

bool CatalogLogger::IsEnabled() const { return enabled_.load(); }

// Asked for every model of every scan, on the game's thread: no stream is built for it.
std::string CatalogLogger::FormatHash(const std::string& idKind, uint64_t hash) {
    char text[24];
    if (idKind == "spawn_key64") std::snprintf(text, sizeof text, "0x%016llX", static_cast<unsigned long long>(hash));
    else std::snprintf(text, sizeof text, "0x%08X", static_cast<unsigned>(static_cast<uint32_t>(hash)));
    return text;
}

std::string CatalogLogger::TimestampUtc() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &raw);
#else
    gmtime_r(&raw, &tm);
#endif
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    char text[40];
    std::snprintf(text, sizeof text, "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min,
                  tm.tm_sec, static_cast<int>(millis < 0 ? 0 : millis));
    return text;
}

std::string CatalogLogger::EscapeJson(const std::string& value) { return textcore::escapeJson(value); }
std::string CatalogLogger::EscapeTsv(const std::string& value) { return textcore::escapeCell(value); }
std::string CatalogLogger::MakeKey(const std::string& entityType, const std::string& idKind,
                                   const std::string& modelHash) {
    return entityType + '\x1f' + idKind + '\x1f' + modelHash;
}

// VINCO_ModelNames.tsv: entity_type, model_id_kind, model_hash, model_name[, class].
// The class column is optional, so dictionaries written before it existed stay valid.
bool CatalogLogger::ParseNameFile(NameMap& names, NameMap& classes) const {
    std::ifstream in(directory_ / "VINCO_ModelNames.tsv", std::ios::binary);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto f = splitTabs(line);
        if (f.size() < 4) continue;
        const std::string type = trim(f[0]);
        const std::string kind = trim(f[1]);
        const std::string hash = normalizeHash(f[2]);
        const std::string name = trim(unescapeTsv(f[3]));
        if (!IsKnownEntityType(type) || !validIdKind(kind) || hash.empty() || name.empty()) continue;
        const std::string key = MakeKey(type, kind, hash);
        names[key] = name;
        if (f.size() >= 5) {
            const std::string cls = trim(f[4]);
            if (plainClassToken(cls)) classes[key] = cls;
        }
    }
    return in.eof() || !in.fail();
}

void CatalogLogger::LoadNameMap() {
    names_.clear();
    dictionaryClasses_.clear();
    (void)ParseNameFile(names_, dictionaryClasses_);
}

// VINCO_UserNames.tsv: entity_type, model_id_kind, model_hash, user_name, class.
// VINCO_ModelTraits.tsv: entity_type, model_id_kind, model_hash, traits.
void CatalogLogger::ParseUserNames(const std::string& text, UserMap& out) {
    eachLine(text, [&](const std::string& line) {
        if (line.empty() || line[0] == '#') return;
        const auto f = splitTabs(line);
        if (f.size() < 4) return;
        const std::string type = trim(f[0]), kind = trim(f[1]), hash = normalizeHash(f[2]);
        if (!IsKnownEntityType(type) || !validIdKind(kind) || hash.empty()) return;
        UserEntry entry;
        entry.name = SanitizeText(unescapeTsv(f[3]), kMaxNameBytes);
        if (f.size() >= 5) {
            const std::string cls = trim(f[4]);
            const auto& options = ClassOptions(type);
            if (std::find(options.begin(), options.end(), cls) != options.end()) entry.modelClass = cls;
        }
        if (!entry.name.empty() || !entry.modelClass.empty()) out[MakeKey(type, kind, hash)] = entry;
    });
}
void CatalogLogger::ParseTraits(const std::string& text, NameMap& out) {
    eachLine(text, [&](const std::string& line) {
        if (line.empty() || line[0] == '#') return;
        const auto f = splitTabs(line);
        if (f.size() < 4) return;
        const std::string type = trim(f[0]), kind = trim(f[1]), hash = normalizeHash(f[2]);
        const std::string traits = SanitizeText(unescapeTsv(f[3]), kMaxTraitBytes);
        if (!IsKnownEntityType(type) || !validIdKind(kind) || hash.empty() || traits.empty()) return;
        out[MakeKey(type, kind, hash)] = traits;
    });
}
void CatalogLogger::LoadUserData() {
    userNames_.clear();
    traits_.clear();
    namesCleared_.clear();
    userNamesDirty_ = traitsDirty_ = false;
    std::string text;
    userNamesUnread_ = !fileText(directory_ / "VINCO_UserNames.tsv", text);
    ParseUserNames(text, userNames_);
    traitsUnread_ = !fileText(directory_ / "VINCO_ModelTraits.tsv", text);
    ParseTraits(text, traits_);
}

namespace {
std::vector<std::string> splitKey(const std::string& key) { return textcore::splitTabs(key, '\x1f'); }  // the pieces of MakeKey
} // namespace

std::string CatalogLogger::UserNamesText() const {
    std::vector<std::string> lines;
    for (const auto& pair : userNames_) {
        const auto k = splitKey(pair.first);
        if (k.size() != 3) continue;
        lines.push_back(EscapeTsv(k[0]) + '\t' + EscapeTsv(k[1]) + '\t' + EscapeTsv(k[2]) + '\t' +
                        EscapeTsv(pair.second.name) + '\t' + EscapeTsv(pair.second.modelClass) + '\n');
    }
    std::sort(lines.begin(), lines.end());
    std::string out = "# entity_type\tmodel_id_kind\tmodel_hash\tuser_name\tclass\n";
    for (const auto& l : lines) out += l;
    return out;
}

std::string CatalogLogger::TraitsText() const {
    std::vector<std::string> lines;
    for (const auto& pair : traits_) {
        const auto k = splitKey(pair.first);
        if (k.size() != 3) continue;
        lines.push_back(EscapeTsv(k[0]) + '\t' + EscapeTsv(k[1]) + '\t' + EscapeTsv(k[2]) + '\t' +
                        EscapeTsv(pair.second) + '\n');
    }
    std::sort(lines.begin(), lines.end());
    std::string out = "# entity_type\tmodel_id_kind\tmodel_hash\ttraits\n";
    for (const auto& l : lines) out += l;
    return out;
}

const std::vector<std::string>& CatalogLogger::ClassOptions(const std::string& entityType) {
    static const std::vector<std::string> vehicle{"compact", "sedan", "coupe", "sports", "sportsclassic", "super", "muscle", "suv",
                                                  "offroad", "pickup", "van", "truck", "bus", "motorcycle", "bicycle",
                                                  "boat", "helicopter", "plane", "aircraft", "emergency", "service",
                                                  "utility", "commercial", "industrial", "military", "trailer", "train",
                                                  "other"};
    static const std::vector<std::string> ped{"civilian", "police", "emergency", "gang", "worker", "security", "story",
                                              "other"};
    static const std::vector<std::string> animal{"pet", "wild", "bird", "water", "farm", "other"};
    static const std::vector<std::string> object{"prop", "furniture", "barrier", "sign", "container", "vehicle-part",
                                                 "nature", "other"};
    static const std::vector<std::string> none;
    if (entityType == "vehicle") return vehicle;
    if (entityType == "ped") return ped;
    if (entityType == "animal") return animal;
    if (entityType == "object") return object;
    return none;
}

std::string CatalogLogger::SanitizeText(const std::string& text, size_t maxBytes) { return textcore::cleanText(text, maxBytes); }
void CatalogLogger::MergeRecord(ModelRecord record) {
    if (!IsKnownEntityType(record.entity_type)) return;
    if (record.model_id_kind != "native_hash32" && record.model_id_kind != "spawn_key64") return;
    if (record.model_hash.empty() || record.model_name.empty()) return;
    record.model_hash = normalizeHash(record.model_hash);
    const std::string key = MakeKey(record.entity_type, record.model_id_kind, record.model_hash);
    auto it = records_.find(key);
    if (it == records_.end()) {
        records_.emplace(key, std::move(record));
        return;
    }
    ModelRecord& old = it->second;
    old.observations = std::max(old.observations, record.observations);
    if (old.first_seen_utc.empty() || (!record.first_seen_utc.empty() && record.first_seen_utc < old.first_seen_utc))
        old.first_seen_utc = record.first_seen_utc;
    if (record.last_seen_utc > old.last_seen_utc) old.last_seen_utc = record.last_seen_utc;
    if (isResolvedName(record.model_name, record.name_source) && !isResolvedName(old.model_name, old.name_source)) {
        old.model_name = record.model_name;
        old.name_source = record.name_source;
    }
}
// VINCO_Catalog.tsv, the snapshot.
void CatalogLogger::ParseCatalog(const std::string& text, std::vector<ModelRecord>& out) {
    bool header = true;
    eachLine(text, [&](const std::string& line) {
        if (header) { header = false; return; }
        if (line.empty() || line[0] == '#') return;
        const auto f = splitTabs(line);
        if (f.size() < 8) return;
        ModelRecord r;
        r.entity_type = trim(unescapeTsv(f[0]));
        r.model_id_kind = trim(unescapeTsv(f[1]));
        r.model_hash = trim(unescapeTsv(f[2]));
        r.model_name = trim(unescapeTsv(f[3]));
        r.name_source = trim(unescapeTsv(f[4]));
        r.first_seen_utc = trim(unescapeTsv(f[5]));
        r.last_seen_utc = trim(unescapeTsv(f[6]));
        try { r.observations = std::stoull(trim(f[7])); } catch (...) { r.observations = 1; }
        out.push_back(std::move(r));
    });
}
// VINCO_Discoveries.jsonl, the journal.
void CatalogLogger::ParseJournal(const std::string& text, std::vector<ModelRecord>& out) {
    eachLine(text, [&](const std::string& line) {
        ModelRecord r;
        uint64_t observations = 1;
        if (!jsonStringField(line, "entity_type", r.entity_type) ||
            !jsonStringField(line, "model_id_kind", r.model_id_kind) ||
            !jsonStringField(line, "model_hash", r.model_hash) ||
            !jsonStringField(line, "model_name", r.model_name) ||
            !jsonStringField(line, "name_source", r.name_source)) return;
        jsonStringField(line, "first_seen_utc", r.first_seen_utc);
        jsonStringField(line, "last_seen_utc", r.last_seen_utc);
        jsonNumberField(line, "observations", observations);
        r.observations = observations;
        out.push_back(std::move(r));
    });
}
// Apply verified dictionary names to records that previously only had a hash fallback.
void CatalogLogger::ApplyDictionaryNames() {
    for (auto& pair : records_) {
        const auto name = names_.find(pair.first);
        if (name != names_.end() && !isResolvedName(pair.second.model_name, pair.second.name_source)) {
            pair.second.model_name = name->second;
            pair.second.name_source = "dictionary";
        }
    }
}
void CatalogLogger::LoadCatalog() {
    records_.clear();
    baseTraits_.clear();
    std::string text;

    // The library every download brings (2026-12-22): models seen in the game with their spawn keys, tools/make_base_catalog.py.
    // It is only read. A model of it that was not seen here has no time and no count, and is not written into the player's own file.
    fileText(directory_ / "VINCO_BaseCatalog.tsv", text);
    eachLine(text, [&](const std::string& line) {
        if (line.empty() || line[0] == '#') return;
        const auto f = splitTabs(line);
        if (f.size() < 4) return;
        ModelRecord r;
        r.entity_type = trim(f[0]);
        r.model_id_kind = trim(f[1]);
        r.model_hash = normalizeHash(f[2]);
        r.model_name = SanitizeText(unescapeTsv(f[3]), kMaxNameBytes);
        if (r.model_name.empty()) r.model_name = "Unresolved model " + r.model_hash;  // the table brings none: the names file has it, see below
        r.name_source = r.model_name.rfind("Unresolved model ", 0) == 0 ? "fallback-hash" : "dictionary";
        r.observations = 0;
        if (r.model_id_kind != "spawn_key64" || r.model_hash.empty()) return;
        if (f.size() >= 5 && IsKnownEntityType(r.entity_type)) {
            const std::string traits = SanitizeText(unescapeTsv(f[4]), kMaxTraitBytes);
            if (!traits.empty()) baseTraits_.emplace(MakeKey(r.entity_type, r.model_id_kind, r.model_hash), traits);
        }
        MergeRecord(std::move(r));
    });
    // Snapshot first, then replay JSONL discoveries so a crash between the
    // append-only event write and the next snapshot does not discard models.
    // Either of them unread: the snapshot is not written and the journal not put aside until both were read (ReadAgain).
    std::vector<ModelRecord> kept;
    catalogUnread_ = !fileText(directory_ / "VINCO_Catalog.tsv", text);
    ParseCatalog(text, kept);
    if (!fileText(directory_ / "VINCO_Discoveries.jsonl", text)) catalogUnread_ = true;
    ParseJournal(text, kept);
    for (ModelRecord& r : kept) MergeRecord(std::move(r));
    ApplyDictionaryNames();
}

// The worker, at the start of each of its rounds: a file that could not be read at the start may be free now. What it holds comes under
// what was done since: a name given or taken away meanwhile stays as the player left it, counts take the higher number.
void CatalogLogger::ReadAgain() {
    bool names = false, traits = false, catalog = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        names = userNamesUnread_, traits = traitsUnread_, catalog = catalogUnread_;
    }
    std::string text;
    if (names && fileText(directory_ / "VINCO_UserNames.tsv", text)) {
        UserMap kept;
        ParseUserNames(text, kept);
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : kept)
            if (!namesCleared_.count(pair.first)) userNames_.emplace(pair.first, std::move(pair.second));
        namesCleared_.clear();
        userNamesUnread_ = false;
    }
    if (traits && fileText(directory_ / "VINCO_ModelTraits.tsv", text)) {
        NameMap kept;
        ParseTraits(text, kept);
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : kept) traits_.emplace(pair.first, std::move(pair.second));
        traitsUnread_ = false;
    }
    if (std::string journal; catalog && fileText(directory_ / "VINCO_Catalog.tsv", text) && fileText(directory_ / "VINCO_Discoveries.jsonl", journal)) {
        std::vector<ModelRecord> kept;
        ParseCatalog(text, kept);
        ParseJournal(journal, kept);
        std::lock_guard<std::mutex> lock(mutex_);
        for (ModelRecord& r : kept) MergeRecord(std::move(r));
        ApplyDictionaryNames();
        catalogUnread_ = false;
        flushRequested_ = true;  // the snapshots that were left out meanwhile
    }
}

std::vector<std::pair<uint64_t, std::string>> CatalogLogger::DictionaryEntries(const std::string& entityType,
                                                                                const std::string& idKind) const {
    std::vector<std::pair<uint64_t, std::string>> out;
    const std::string prefix = entityType + '' + idKind + '';
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [key, name] : names_) {
        if (key.compare(0, prefix.size(), prefix) != 0) continue;
        try {
            size_t used = 0;
            const std::string hex = key.substr(prefix.size());
            const uint64_t value = std::stoull(hex, &used, 0);
            if (used == hex.size() && value) out.emplace_back(value, name);
        } catch (...) {
        }
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    return out;
}

std::string CatalogLogger::ResolveName(const std::string& entityType, const std::string& idKind,
                                       uint64_t hash) const {
    const std::string formatted = FormatHash(idKind, hash);
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = names_.find(MakeKey(entityType, idKind, formatted));
    if (it != names_.end()) return it->second;
    return "Unresolved model " + formatted;
}

ModelDisplay CatalogLogger::Describe(const std::string& entityType, const std::string& idKind, uint64_t hash) const {
    const std::string formatted = FormatHash(idKind, hash);
    const std::string key = MakeKey(entityType, idKind, formatted);
    ModelDisplay d;
    std::lock_guard<std::mutex> lock(mutex_);
    if (const auto u = userNames_.find(key); u != userNames_.end()) {
        d.userName = u->second.name;
        d.modelClass = u->second.modelClass;
    }
    if (const auto n = names_.find(key); n != names_.end()) d.dictionaryName = n->second;
    if (d.modelClass.empty())
        if (const auto c = dictionaryClasses_.find(key); c != dictionaryClasses_.end()) d.modelClass = c->second;
    if (const auto t = traits_.find(key); t != traits_.end()) d.traits = t->second;
    else if (const auto b = baseTraits_.find(key); b != baseTraits_.end()) d.traits = b->second;
    const auto r = records_.find(key);
    d.inLibrary = r != records_.end();
    if (!d.userName.empty()) {
        d.name = d.userName;
        d.source = "user";
    } else if (d.inLibrary && isResolvedName(r->second.model_name, r->second.name_source)) {
        d.name = r->second.model_name;
        d.source = r->second.name_source;
    } else if (!d.dictionaryName.empty()) {
        d.name = d.dictionaryName;
        d.source = "dictionary";
    } else {
        d.name = "Unresolved model " + formatted;
        d.source = "fallback-hash";
    }
    return d;
}

CatalogLogger::NameResult CatalogLogger::SetUserName(const std::string& entityType, const std::string& idKind,
                                                     uint64_t hash, const std::string& name,
                                                     const std::string& modelClass) {
    if (hash == 0 || !IsKnownEntityType(entityType) || !validIdKind(idKind)) return NameResult::Invalid;
    if (!modelClass.empty()) {
        const auto& options = ClassOptions(entityType);
        if (std::find(options.begin(), options.end(), modelClass) == options.end()) return NameResult::Invalid;
    }
    const std::string clean = SanitizeText(name, kMaxNameBytes);
    if (clean.rfind("Unresolved model ", 0) == 0) return NameResult::Invalid;  // reserved fallback text
    const std::string key = MakeKey(entityType, idKind, FormatHash(idKind, hash));
    NameResult result;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return NameResult::NotRunning;
        if (clean.empty() && modelClass.empty()) {
            userNames_.erase(key);
            if (userNamesUnread_) namesCleared_.insert(key);
            result = NameResult::Cleared;
        } else {
            userNames_[key] = UserEntry{clean, modelClass};
            result = NameResult::Saved;
        }
        userNamesDirty_ = true;
        flushRequested_ = true;  // a user action: persist promptly
    }
    wake_.notify_one();
    return result;
}

bool CatalogLogger::SetTraits(const std::string& entityType, const std::string& idKind, uint64_t hash,
                              const std::string& traits) {
    if (hash == 0 || !IsKnownEntityType(entityType) || !validIdKind(idKind)) return false;
    const std::string clean = SanitizeText(traits, kMaxTraitBytes);
    if (clean.empty()) return false;
    const std::string key = MakeKey(entityType, idKind, FormatHash(idKind, hash));
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_) return false;
    auto& stored = traits_[key];
    if (stored == clean) return false;
    stored = clean;
    traitsDirty_ = true;  // written with the next snapshot, never on the game fiber
    return true;
}

bool CatalogLogger::HasTraits(const std::string& entityType, const std::string& idKind, uint64_t hash) const {
    const std::string key = MakeKey(entityType, idKind, FormatHash(idKind, hash));
    std::lock_guard<std::mutex> lock(mutex_);
    return traits_.count(key) != 0;
}

bool CatalogLogger::ReloadNameMap() {
    NameMap loaded, classes;
    if (!ParseNameFile(loaded, classes)) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    names_.swap(loaded);
    dictionaryClasses_.swap(classes);
    for (auto& pair : records_) {
        const auto name = names_.find(pair.first);
        if (name != names_.end() && !isResolvedName(pair.second.model_name, pair.second.name_source)) {
            pair.second.model_name = name->second;
            pair.second.name_source = "dictionary";
            pending_.push_back(pair.second);
        }
    }
    flushRequested_ = true;
    wake_.notify_one();
    return true;
}

bool CatalogLogger::Observe(const std::string& entityType, const std::string& idKind, uint64_t hash,
                             const std::string& resolvedName, const std::string& nameSource) {
    if (!enabled_.load() || hash == 0) return false;
    if (!IsKnownEntityType(entityType) ||
        (idKind != "native_hash32" && idKind != "spawn_key64")) return false;

    const std::string modelHash = FormatHash(idKind, hash);
    std::string modelName = resolvedName;
    std::string source = nameSource;
    if (modelName.empty()) {
        modelName = ResolveName(entityType, idKind, hash);
        source = modelName.rfind("Unresolved model ", 0) == 0 ? "fallback-hash" : "dictionary";
    }
    if (source.empty()) source = "provided";

    const std::string key = MakeKey(entityType, idKind, modelHash);
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_.load()) return false;
    const std::string now = TimestampUtc();
    auto it = records_.find(key);
    if (it == records_.end()) {
        ModelRecord record;
        record.entity_type = entityType;
        record.model_id_kind = idKind;
        record.model_hash = modelHash;
        record.model_name = modelName;
        record.name_source = source;
        record.first_seen_utc = now;
        record.last_seen_utc = now;
        record.observations = 1;
        auto inserted = records_.emplace(key, record).first;
        pending_.push_back(inserted->second);
        wake_.notify_one();
        return true;
    }

    ModelRecord& record = it->second;
    ++record.observations;
    if (record.first_seen_utc.empty()) record.first_seen_utc = now;  // from the library that came with the menu
    record.last_seen_utc = now;
    if (!isResolvedName(record.model_name, record.name_source) && isResolvedName(modelName, source)) {
        record.model_name = modelName;
        record.name_source = source;
        pending_.push_back(record); // record the late name resolution as an event
        wake_.notify_one();
    }
    return true;
}

bool CatalogLogger::IsKnownEntityType(const std::string& entityType) {
    return entityType == "vehicle" || entityType == "ped" || entityType == "animal" || entityType == "object";
}

bool CatalogLogger::Contains(const std::string& entityType, const std::string& idKind, uint64_t hash) const {
    const std::string key = MakeKey(entityType, idKind, FormatHash(idKind, hash));
    std::lock_guard<std::mutex> lock(mutex_);
    return records_.count(key) != 0;
}

bool CatalogLogger::ObserveExisting(const std::string& entityType, const std::string& idKind, uint64_t hash) {
    if (!enabled_.load() || hash == 0) return false;
    const std::string key = MakeKey(entityType, idKind, FormatHash(idKind, hash));
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_.load()) return false;
    auto it = records_.find(key);
    if (it == records_.end()) return false;
    ++it->second.observations;
    it->second.last_seen_utc = TimestampUtc();
    if (it->second.first_seen_utc.empty()) it->second.first_seen_utc = it->second.last_seen_utc;
    return true;  // counters reach disk with the next periodic snapshot
}

CatalogLogger::ImportResult CatalogLogger::ImportRecord(const std::string& entityType, const std::string& idKind,
                                                        uint64_t hash, const std::string& name,
                                                        const std::string& nameSource, uint64_t observations,
                                                        const std::string& firstSeenUtc) {
    if (hash == 0 || !IsKnownEntityType(entityType) || (idKind != "native_hash32" && idKind != "spawn_key64"))
        return ImportResult::Invalid;
    const std::string modelHash = FormatHash(idKind, hash);
    const std::string key = MakeKey(entityType, idKind, modelHash);
    std::string modelName = name;
    std::string source = nameSource.empty() ? "candidate-import" : nameSource;
    // A candidate recorded before the dictionary knew its model carries the "Unresolved model 0x..."
    // fallback text: look the key up now instead of importing the stale fallback.
    if (!isResolvedName(modelName, source)) {
        modelName = ResolveName(entityType, idKind, hash);
        source = modelName.rfind("Unresolved model ", 0) == 0 ? "fallback-hash" : "dictionary";
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_) return ImportResult::NotRunning;
    if (auto existing = records_.find(key); existing != records_.end()) {
        // Never overwrite an existing entry; only a hash fallback may still gain its DICTIONARY name
        // (a caller-supplied name never replaces anything here).
        const auto dict = names_.find(key);
        if (dict != names_.end() && !isResolvedName(existing->second.model_name, existing->second.name_source)) {
            existing->second.model_name = dict->second;
            existing->second.name_source = "dictionary";
            pending_.push_back(existing->second);
            flushRequested_ = true;
            wake_.notify_one();
        }
        return ImportResult::AlreadyPresent;
    }
    ModelRecord record;
    record.entity_type = entityType;
    record.model_id_kind = idKind;
    record.model_hash = modelHash;
    record.model_name = modelName;
    record.name_source = source;
    const std::string now = TimestampUtc();
    record.first_seen_utc = firstSeenUtc.empty() ? now : firstSeenUtc;
    record.last_seen_utc = now;
    record.observations = observations ? observations : 1;
    pending_.push_back(records_.emplace(key, record).first->second);
    flushRequested_ = true;  // an import is a user action: persist it promptly
    wake_.notify_one();
    return ImportResult::Added;
}

void CatalogLogger::SetAuxFile(const std::string& fileName, std::function<void(const std::string&)> load,
                               std::function<std::string()> save) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (running_) return;  // must be registered before Start
    auxFileName_ = fileName;
    auxLoad_ = std::move(load);
    auxSave_ = std::move(save);
}

void CatalogLogger::QueueDiagnostic(const std::string& line) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return;
        if (diagnostics_.size() >= kMaxQueuedDiagnostics) {
            ++droppedDiagnostics_;
            return;
        }
        diagnostics_.push_back(TimestampUtc() + ' ' + line);
    }
    wake_.notify_one();
}

uint64_t CatalogLogger::DroppedDiagnostics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return droppedDiagnostics_;
}

std::vector<ModelRecord> CatalogLogger::Snapshot(const std::string& entityType) const {
    std::vector<ModelRecord> out;
    std::lock_guard<std::mutex> lock(mutex_);
    if (entityType.empty()) {
        out.reserve(records_.size());
    } else {
        const auto matching = std::count_if(records_.begin(), records_.end(), [&](const auto& pair) {
            return pair.second.entity_type == entityType;
        });
        out.reserve(static_cast<size_t>(matching));
    }
    for (const auto& pair : records_) {
        if (!entityType.empty() && pair.second.entity_type != entityType) continue;
        ModelRecord record = pair.second;
        if (const auto u = userNames_.find(pair.first); u != userNames_.end()) {
            record.user_name = u->second.name;
            record.model_class = u->second.modelClass;
        }
        if (record.model_class.empty())
            if (const auto c = dictionaryClasses_.find(pair.first); c != dictionaryClasses_.end()) record.model_class = c->second;
        if (const auto t = traits_.find(pair.first); t != traits_.end()) record.traits = t->second;
        out.push_back(std::move(record));
    }
    std::sort(out.begin(), out.end(), [](const ModelRecord& a, const ModelRecord& b) {
        if (a.entity_type != b.entity_type) return a.entity_type < b.entity_type;
        return a.model_name < b.model_name;
    });
    return out;
}

uint64_t CatalogLogger::Count(const std::string& entityType) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (entityType.empty()) return static_cast<uint64_t>(records_.size());
    return static_cast<uint64_t>(std::count_if(records_.begin(), records_.end(), [&](const auto& pair) {
        return pair.second.entity_type == entityType;
    }));
}

uint64_t CatalogLogger::ResolvedCount(const std::string& entityType) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<uint64_t>(std::count_if(records_.begin(), records_.end(), [&](const auto& pair) {
        const auto& record = pair.second;
        if (!entityType.empty() && record.entity_type != entityType) return false;
        const auto u = userNames_.find(pair.first);
        return (u != userNames_.end() && !u->second.name.empty()) ||
               isResolvedName(record.model_name, record.name_source);
    }));
}

std::filesystem::path CatalogLogger::Directory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return directory_;
}

bool CatalogLogger::AppendEvents(const std::vector<ModelRecord>& events) {
    if (events.empty()) return true;
    std::ofstream out(directory_ / "VINCO_Discoveries.jsonl", std::ios::binary | std::ios::app);
    if (!out) return false;
    for (const auto& r : events) {
        out << "{\"entity_type\":\"" << EscapeJson(r.entity_type)
            << "\",\"model_id_kind\":\"" << EscapeJson(r.model_id_kind)
            << "\",\"model_hash\":\"" << EscapeJson(r.model_hash)
            << "\",\"model_name\":\"" << EscapeJson(r.model_name)
            << "\",\"name_source\":\"" << EscapeJson(r.name_source)
            << "\",\"first_seen_utc\":\"" << EscapeJson(r.first_seen_utc)
            << "\",\"last_seen_utc\":\"" << EscapeJson(r.last_seen_utc)
            << "\",\"observations\":" << r.observations << "}\n";
    }
    out.flush();
    return out.good();
}

bool CatalogLogger::WriteFileAtomic(const std::filesystem::path& dest, const std::string& contents) {
    return filecore::writeWhole(dest, contents);
}
bool CatalogLogger::WriteCatalogSnapshot(const std::vector<ModelRecord>& records) {
    std::ostringstream out;
    out << "entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tname_source\tfirst_seen_utc\tlast_seen_utc\tobservations\n";
    for (const auto& r : records) {
        if (r.observations == 0 && r.first_seen_utc.empty()) continue;  // only in the library that came with the menu
        out << EscapeTsv(r.entity_type) << '\t' << EscapeTsv(r.model_id_kind) << '\t'
            << EscapeTsv(r.model_hash) << '\t' << EscapeTsv(r.model_name) << '\t'
            << EscapeTsv(r.name_source) << '\t' << EscapeTsv(r.first_seen_utc) << '\t'
            << EscapeTsv(r.last_seen_utc) << '\t' << r.observations << '\n';
    }
    return WriteFileAtomic(directory_ / "VINCO_Catalog.tsv", out.str());
}

namespace {
// Renames `file` to `rotated` (replacing an older generation) once it reaches `limit` bytes.
void rotateIfLarger(const std::filesystem::path& file, const std::filesystem::path& rotated, uint64_t limit) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec || size < limit) return;
    std::filesystem::remove(rotated, ec);
    std::filesystem::rename(file, rotated, ec);
}
} // namespace

bool CatalogLogger::WriteDiagnostics(const std::vector<std::string>& lines) {
    if (lines.empty()) return true;
    const auto path = diagnosticLog_.empty() ? directory_ / "VINCO_Discovery.log" : diagnosticLog_;
    auto rotated = path;
    rotated.replace_extension(".1.log");
    rotateIfLarger(path, rotated, kDiagnosticLogLimit);
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) return false;
    for (const auto& line : lines) out << line << '\n';
    out.flush();
    return out.good();
}

void CatalogLogger::RotateJournalIfLarge() {
    // Only called right after a successful snapshot: the TSV then holds every
    // record the journal could recover, so the journal can start over.
    rotateIfLarger(directory_ / "VINCO_Discoveries.jsonl", directory_ / "VINCO_Discoveries.1.jsonl",
                   kJournalLimit);
}

// Nothing that goes wrong in here may end the game: a thread that lets an exception out ends the whole program.
void CatalogLogger::WorkerMain() {
    try {
        WorkerRounds();
    } catch (...) {
        try {
            std::lock_guard<std::mutex> lock(mutex_);
            lastStopFlushSucceeded_ = false;
        } catch (...) {
        }
    }
}

void CatalogLogger::WorkerRounds() {
#if defined(_WIN32)
    // Keep file persistence below the game's script/render workload.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    using Clock = std::chrono::steady_clock;
    auto lastSnapshot = Clock::now();

    std::string auxFile;
    std::function<void(const std::string&)> auxLoad;
    std::function<std::string()> auxSave;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auxFile = auxFileName_;
        auxLoad = auxLoad_;
        auxSave = auxSave_;
    }
    // False: the file is there but cannot be read now. Then it is not written either, and the next round tries again; the reader merges
    // what it gets into what it has (CandidateStore::Deserialize), so what was decided meanwhile stays.
    const auto loadAux = [&] {
        std::string contents;
        const filecore::Read got = filecore::readWhole(directory_ / auxFile, contents);
        if (got == filecore::Read::notThere) return true;
        if (got != filecore::Read::done) return false;
        auxLoad(contents);
        return true;
    };
    bool auxUnread = !auxFile.empty() && auxLoad;
    try {
        if (auxUnread) auxUnread = !loadAux();
    } catch (...) {
    }
    {
        std::vector<std::string> held;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (userNamesUnread_) held.push_back("VINCO_UserNames.tsv");
            if (traitsUnread_) held.push_back("VINCO_ModelTraits.tsv");
            if (catalogUnread_) held.push_back("VINCO_Catalog.tsv or VINCO_Discoveries.jsonl");
        }
        if (auxUnread) held.push_back(auxFile);
        for (std::string& name : held) name = "catalogue: " + name + " is there but cannot be read now; it is left as it is until it was read";
        try { (void)WriteDiagnostics(held); } catch (...) {}
    }

    int faults = 0;  // rounds in a row that ended with an exception
    for (;;) {
        std::vector<ModelRecord> events;
        bool eventsOk = true;
        try {
            {
                std::unique_lock<std::mutex> lock(mutex_);
                const bool scanning = enabled_.load();
                const auto work = [&] {
                    return stopRequested_ || flushRequested_ || !pending_.empty() || !diagnostics_.empty() || enabled_.load() != scanning;
                };
                // With the scanner on a snapshot is due once a minute; a file that waits to be read is looked at again.
                if (scanning || auxUnread || userNamesUnread_ || traitsUnread_ || catalogUnread_) wake_.wait_for(lock, std::chrono::seconds(5), work);
                else wake_.wait(lock, work);
            }
            ReadAgain();
            if (auxUnread) auxUnread = !loadAux();

            std::vector<ModelRecord> snapshot;
            std::vector<std::string> diagnostics;
            std::string userNamesText, traitsText;
            bool doSnapshot = false, writeCatalog = false, shouldStop = false, unwritten = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                events.assign(pending_.begin(), pending_.end());
                pending_.clear();
                eventsOk = events.empty();
                diagnostics.assign(diagnostics_.begin(), diagnostics_.end());
                diagnostics_.clear();
                const auto now = Clock::now();
                const bool scanning = enabled_.load();
                // A line for the log alone writes the log: the catalogue and the candidates are written when something asked for it.
                doSnapshot = flushRequested_ || stopRequested_ || (scanning && now - lastSnapshot >= std::chrono::seconds(60));
                writeCatalog = doSnapshot && !catalogUnread_;
                if (writeCatalog) {
                    snapshot.reserve(records_.size());
                    for (const auto& pair : records_) snapshot.push_back(pair.second);
                    std::sort(snapshot.begin(), snapshot.end(), [](const ModelRecord& a, const ModelRecord& b) {
                        if (a.entity_type != b.entity_type) return a.entity_type < b.entity_type;
                        return a.model_name < b.model_name;
                    });
                }
                if (doSnapshot) lastSnapshot = now;
                if (doSnapshot || !scanning) {  // while a scan runs the traits change all the time: they wait for the snapshot
                    if (userNamesDirty_ && !userNamesUnread_) { userNamesText = UserNamesText(); userNamesDirty_ = false; }
                    if (traitsDirty_ && !traitsUnread_) { traitsText = TraitsText(); traitsDirty_ = false; }
                }
                unwritten = (userNamesDirty_ && userNamesUnread_) || (traitsDirty_ && traitsUnread_) || catalogUnread_ || auxUnread;
                flushRequested_ = false;
                shouldStop = stopRequested_;
            }

            // Diagnostics are best effort: a failed write drops them rather than blocking persistence.
            (void)WriteDiagnostics(diagnostics);
            // User names and traits: atomic rewrites; a failure marks them dirty again for the next snapshot.
            bool sideFilesOk = true;
            if (!userNamesText.empty() && !WriteFileAtomic(directory_ / "VINCO_UserNames.tsv", userNamesText)) {
                sideFilesOk = false;
                std::lock_guard<std::mutex> lock(mutex_);
                userNamesDirty_ = true;
            }
            if (!traitsText.empty() && !WriteFileAtomic(directory_ / "VINCO_ModelTraits.tsv", traitsText)) {
                sideFilesOk = false;
                std::lock_guard<std::mutex> lock(mutex_);
                traitsDirty_ = true;
            }
            std::string auxContents;
            const bool doAux = doSnapshot && !auxFile.empty() && auxSave && !auxUnread;
            if (doAux) auxContents = auxSave();

            bool snapshotOk = !writeCatalog;
            if (shouldStop) {
                // Shutdown gets a bounded number of retries. Avoid appending the same
                // JSONL batch twice when only the snapshot write failed.
                for (int attempt = 0; attempt < 3 && !(eventsOk && snapshotOk); ++attempt) {
                    if (!eventsOk) eventsOk = AppendEvents(events);
                    if (!snapshotOk) snapshotOk = WriteCatalogSnapshot(snapshot);
                    if (!(eventsOk && snapshotOk) && attempt < 2)
                        std::this_thread::sleep_for(std::chrono::seconds(1));
                }
                bool auxOk = !doAux;
                for (int attempt = 0; attempt < 3 && !auxOk; ++attempt) auxOk = WriteFileAtomic(directory_ / auxFile, auxContents);
                if (eventsOk && snapshotOk && writeCatalog) RotateJournalIfLarge();
                std::lock_guard<std::mutex> lock(mutex_);
                // UNWRITTEN: a file was held from the start to the end, so what this session added to it is not on the disk.
                lastStopFlushSucceeded_ = eventsOk && snapshotOk && auxOk && sideFilesOk && !unwritten;
                break;
            }

            if (!eventsOk) eventsOk = AppendEvents(events);
            if (!snapshotOk) snapshotOk = WriteCatalogSnapshot(snapshot);
            if (doAux && !WriteFileAtomic(directory_ / auxFile, auxContents)) snapshotOk = false;
            if (eventsOk && snapshotOk && writeCatalog) RotateJournalIfLarge();
            if (!sideFilesOk) snapshotOk = false;  // retry them after the backoff below
            faults = 0;
            if (!eventsOk || !snapshotOk) {
                // Avoid a tight retry loop on a locked/full disk. Preserve pending
                // events and retry after a five-second backoff while the worker is awake.
                std::this_thread::sleep_for(std::chrono::seconds(5));
                std::lock_guard<std::mutex> lock(mutex_);
                if (!eventsOk) pending_.insert(pending_.begin(), events.begin(), events.end());
                if (!snapshotOk) flushRequested_ = true;
            }
        } catch (...) {
            // No memory for a copy, a part of the menu that throws: what this round had in its hands goes back, and the next one writes it.
            bool stopping = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (!eventsOk) pending_.insert(pending_.begin(), events.begin(), events.end());
                userNamesDirty_ = traitsDirty_ = flushRequested_ = true;
                stopping = stopRequested_;
                if (stopping && ++faults >= 3) {
                    lastStopFlushSucceeded_ = false;
                    break;
                }
            }
            std::this_thread::sleep_for(stopping ? std::chrono::milliseconds(200) : std::chrono::milliseconds(1000));
        }
    }
}

} // namespace vhcatalog
