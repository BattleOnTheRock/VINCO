#include "catalog_logger.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <utility>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace vhcatalog {
namespace {

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \r\n");
    return value.substr(first, last - first + 1);
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> fields;
    size_t start = 0;
    for (;;) {
        const size_t tab = line.find('\t', start);
        if (tab == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

std::string unescapeTsv(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            const char c = value[++i];
            switch (c) {
                case 't': out.push_back('\t'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case '\\': out.push_back('\\'); break;
                default: out.push_back(c); break;
            }
        } else {
            out.push_back(value[i]);
        }
    }
    return out;
}

bool isResolvedName(const std::string& name, const std::string& source) {
    return !name.empty() && source != "fallback-hash" && name.rfind("Unresolved model ", 0) != 0;
}

bool validIdKind(const std::string& kind) { return kind == "native_hash32" || kind == "spawn_key64"; }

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

bool jsonStringField(const std::string& line, const std::string& key, std::string& value) {
    const std::string needle = "\"" + key + "\":\"";
    const size_t start = line.find(needle);
    if (start == std::string::npos) return false;
    size_t i = start + needle.size();
    value.clear();
    while (i < line.size()) {
        const char c = line[i++];
        if (c == '"') return true;
        if (c != '\\') { value.push_back(c); continue; }
        if (i >= line.size()) return false;
        const char escaped = line[i++];
        switch (escaped) {
            case '"': value.push_back('"'); break;
            case '\\': value.push_back('\\'); break;
            case '/': value.push_back('/'); break;
            case 'b': value.push_back('\b'); break;
            case 'f': value.push_back('\f'); break;
            case 'n': value.push_back('\n'); break;
            case 'r': value.push_back('\r'); break;
            case 't': value.push_back('\t'); break;
            case 'u': {
                if (i + 4 > line.size()) return false;
                unsigned int code = 0;
                for (int n = 0; n < 4; ++n) {
                    const char h = line[i++];
                    code <<= 4;
                    if (h >= '0' && h <= '9') code |= static_cast<unsigned int>(h - '0');
                    else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned int>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned int>(h - 'A' + 10);
                    else return false;
                }
                if (code <= 0x7F) value.push_back(static_cast<char>(code));
                else value.push_back('?'); // event log names are UTF-8 otherwise written unescaped
                break;
            }
            default: return false;
        }
    }
    return false;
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
    const auto probePath = directory_ / ".vicehook_logger_write_test";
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

std::string CatalogLogger::FormatHash(const std::string& idKind, uint64_t hash) {
    std::ostringstream out;
    out << "0x" << std::uppercase << std::hex << std::setfill('0');
    if (idKind == "spawn_key64") out << std::setw(16) << hash;
    else out << std::setw(8) << static_cast<uint32_t>(hash);
    return out.str();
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
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.' << std::setw(3) << std::setfill('0') << millis << 'Z';
    return out.str();
}

std::string CatalogLogger::EscapeJson(const std::string& value) {
    std::ostringstream out;
    for (unsigned char c : value) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    const char* hex = "0123456789abcdef";
                    out << "\\u00" << hex[(c >> 4) & 0x0F] << hex[c & 0x0F];
                } else out << static_cast<char>(c);
        }
    }
    return out.str();
}

std::string CatalogLogger::EscapeTsv(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string CatalogLogger::MakeKey(const std::string& entityType, const std::string& idKind,
                                   const std::string& modelHash) {
    return entityType + '\x1f' + idKind + '\x1f' + modelHash;
}

// ViceHook_ModelNames.tsv: entity_type, model_id_kind, model_hash, model_name[, class].
// The class column is optional, so dictionaries written before it existed stay valid.
bool CatalogLogger::ParseNameFile(NameMap& names, NameMap& classes) const {
    std::ifstream in(directory_ / "ViceHook_ModelNames.tsv", std::ios::binary);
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

// ViceHook_UserNames.tsv: entity_type, model_id_kind, model_hash, user_name, class.
// ViceHook_ModelTraits.tsv: entity_type, model_id_kind, model_hash, traits.
void CatalogLogger::LoadUserData() {
    userNames_.clear();
    traits_.clear();
    userNamesDirty_ = traitsDirty_ = false;
    std::string line;
    {
        std::ifstream in(directory_ / "ViceHook_UserNames.tsv", std::ios::binary);
        while (in && std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            const auto f = splitTabs(line);
            if (f.size() < 4) continue;
            const std::string type = trim(f[0]), kind = trim(f[1]), hash = normalizeHash(f[2]);
            if (!IsKnownEntityType(type) || !validIdKind(kind) || hash.empty()) continue;
            UserEntry entry;
            entry.name = SanitizeText(unescapeTsv(f[3]), kMaxNameBytes);
            if (f.size() >= 5) {
                const std::string cls = trim(f[4]);
                const auto& options = ClassOptions(type);
                if (std::find(options.begin(), options.end(), cls) != options.end()) entry.modelClass = cls;
            }
            if (!entry.name.empty() || !entry.modelClass.empty()) userNames_[MakeKey(type, kind, hash)] = entry;
        }
    }
    {
        std::ifstream in(directory_ / "ViceHook_ModelTraits.tsv", std::ios::binary);
        while (in && std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            const auto f = splitTabs(line);
            if (f.size() < 4) continue;
            const std::string type = trim(f[0]), kind = trim(f[1]), hash = normalizeHash(f[2]);
            const std::string text = SanitizeText(unescapeTsv(f[3]), kMaxTraitBytes);
            if (!IsKnownEntityType(type) || !validIdKind(kind) || hash.empty() || text.empty()) continue;
            traits_[MakeKey(type, kind, hash)] = text;
        }
    }
}

namespace {
std::vector<std::string> splitKey(const std::string& key) {
    std::vector<std::string> parts;
    size_t start = 0;
    for (;;) {
        const size_t sep = key.find('\x1f', start);
        parts.push_back(key.substr(start, sep == std::string::npos ? std::string::npos : sep - start));
        if (sep == std::string::npos) break;
        start = sep + 1;
    }
    return parts;
}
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

std::string CatalogLogger::SanitizeText(const std::string& text, size_t maxBytes) {
    std::string out;
    out.reserve(std::min(text.size(), maxBytes));
    for (const unsigned char c : text) {
        const bool space = c < 0x20 || c == 0x7F || c == ' ';
        if (space) {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > maxBytes) {
        size_t cut = maxBytes;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;  // keep UTF-8 whole
        out.resize(cut);
        while (!out.empty() && out.back() == ' ') out.pop_back();
    }
    return out;
}

void CatalogLogger::LoadCatalog() {
    records_.clear();
    auto merge = [&](ModelRecord record) {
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
    };

    // Snapshot first, then replay JSONL discoveries so a crash between the
    // append-only event write and the next snapshot does not discard models.
    {
        std::ifstream in(directory_ / "ViceHook_Catalog.tsv", std::ios::binary);
        std::string line;
        bool header = true;
        while (std::getline(in, line)) {
            if (header) { header = false; continue; }
            if (line.empty() || line[0] == '#') continue;
            const auto f = splitTabs(line);
            if (f.size() < 8) continue;
            ModelRecord r;
            r.entity_type = trim(unescapeTsv(f[0]));
            r.model_id_kind = trim(unescapeTsv(f[1]));
            r.model_hash = trim(unescapeTsv(f[2]));
            r.model_name = trim(unescapeTsv(f[3]));
            r.name_source = trim(unescapeTsv(f[4]));
            r.first_seen_utc = trim(unescapeTsv(f[5]));
            r.last_seen_utc = trim(unescapeTsv(f[6]));
            try { r.observations = std::stoull(trim(f[7])); } catch (...) { r.observations = 1; }
            merge(std::move(r));
        }
    }
    {
        std::ifstream in(directory_ / "ViceHook_Discoveries.jsonl", std::ios::binary);
        std::string line;
        while (std::getline(in, line)) {
            ModelRecord r;
            uint64_t observations = 1;
            if (!jsonStringField(line, "entity_type", r.entity_type) ||
                !jsonStringField(line, "model_id_kind", r.model_id_kind) ||
                !jsonStringField(line, "model_hash", r.model_hash) ||
                !jsonStringField(line, "model_name", r.model_name) ||
                !jsonStringField(line, "name_source", r.name_source)) continue;
            jsonStringField(line, "first_seen_utc", r.first_seen_utc);
            jsonStringField(line, "last_seen_utc", r.last_seen_utc);
            jsonNumberField(line, "observations", observations);
            r.observations = observations;
            merge(std::move(r));
        }
    }

    // Apply verified dictionary names to records that previously only had a hash fallback.
    for (auto& pair : records_) {
        const auto name = names_.find(pair.first);
        if (name != names_.end() && !isResolvedName(pair.second.model_name, pair.second.name_source)) {
            pair.second.model_name = name->second;
            pair.second.name_source = "dictionary";
        }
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
    std::ofstream out(directory_ / "ViceHook_Discoveries.jsonl", std::ios::binary | std::ios::app);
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
    auto temp = dest;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << contents;
        out.flush();
        if (!out.good()) return false;
    }
#if defined(_WIN32)
    if (!MoveFileExW(temp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::error_code ignored;
        std::filesystem::remove(temp, ignored);
        return false;
    }
#else
    std::error_code ec;
    std::filesystem::rename(temp, dest, ec); // POSIX rename atomically replaces an existing file.
    if (ec) {
        std::filesystem::remove(temp, ec);
        return false;
    }
#endif
    return true;
}

bool CatalogLogger::WriteCatalogSnapshot(const std::vector<ModelRecord>& records) {
    std::ostringstream out;
    out << "entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tname_source\tfirst_seen_utc\tlast_seen_utc\tobservations\n";
    for (const auto& r : records) {
        out << EscapeTsv(r.entity_type) << '\t' << EscapeTsv(r.model_id_kind) << '\t'
            << EscapeTsv(r.model_hash) << '\t' << EscapeTsv(r.model_name) << '\t'
            << EscapeTsv(r.name_source) << '\t' << EscapeTsv(r.first_seen_utc) << '\t'
            << EscapeTsv(r.last_seen_utc) << '\t' << r.observations << '\n';
    }
    return WriteFileAtomic(directory_ / "ViceHook_Catalog.tsv", out.str());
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
    const auto path = diagnosticLog_.empty() ? directory_ / "ViceHook_Discovery.log" : diagnosticLog_;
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
    rotateIfLarger(directory_ / "ViceHook_Discoveries.jsonl", directory_ / "ViceHook_Discoveries.1.jsonl",
                   kJournalLimit);
}

void CatalogLogger::WorkerMain() {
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
    if (!auxFile.empty() && auxLoad) {
        std::ifstream in(directory_ / auxFile, std::ios::binary);
        if (in) {
            std::string contents((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auxLoad(contents);
        }
    }

    for (;;) {
        std::vector<ModelRecord> events;
        std::vector<ModelRecord> snapshot;
        std::vector<std::string> diagnostics;
        std::string userNamesText, traitsText;
        bool doSnapshot = false;
        bool shouldStop = false;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (!enabled_.load() && !stopRequested_ && !flushRequested_ && pending_.empty() && diagnostics_.empty()) {
                wake_.wait(lock, [&] {
                    return stopRequested_ || flushRequested_ || enabled_.load() || !pending_.empty() || !diagnostics_.empty();
                });
            } else if (enabled_.load() && !stopRequested_ && !flushRequested_ && pending_.empty() && diagnostics_.empty()) {
                wake_.wait_for(lock, std::chrono::seconds(5), [&] {
                    return stopRequested_ || flushRequested_ || !pending_.empty() || !diagnostics_.empty() || !enabled_.load();
                });
            }

            events.assign(pending_.begin(), pending_.end());
            pending_.clear();
            diagnostics.assign(diagnostics_.begin(), diagnostics_.end());
            diagnostics_.clear();
            const auto now = Clock::now();
            doSnapshot = flushRequested_ || stopRequested_ || !enabled_.load() ||
                         (enabled_.load() && now - lastSnapshot >= std::chrono::seconds(60));
            if (doSnapshot) {
                snapshot.reserve(records_.size());
                for (const auto& pair : records_) snapshot.push_back(pair.second);
                std::sort(snapshot.begin(), snapshot.end(), [](const ModelRecord& a, const ModelRecord& b) {
                    if (a.entity_type != b.entity_type) return a.entity_type < b.entity_type;
                    return a.model_name < b.model_name;
                });
                lastSnapshot = now;
                if (userNamesDirty_) { userNamesText = UserNamesText(); userNamesDirty_ = false; }
                if (traitsDirty_) { traitsText = TraitsText(); traitsDirty_ = false; }
            }
            flushRequested_ = false;
            shouldStop = stopRequested_;
        }

        // Diagnostics are best effort: a failed write drops them rather than blocking persistence.
        (void)WriteDiagnostics(diagnostics);
        // User names and traits: atomic rewrites; a failure marks them dirty again for the next snapshot.
        bool sideFilesOk = true;
        if (!userNamesText.empty() && !WriteFileAtomic(directory_ / "ViceHook_UserNames.tsv", userNamesText)) {
            sideFilesOk = false;
            std::lock_guard<std::mutex> lock(mutex_);
            userNamesDirty_ = true;
        }
        if (!traitsText.empty() && !WriteFileAtomic(directory_ / "ViceHook_ModelTraits.tsv", traitsText)) {
            sideFilesOk = false;
            std::lock_guard<std::mutex> lock(mutex_);
            traitsDirty_ = true;
        }
        std::string auxContents;
        const bool doAux = doSnapshot && !auxFile.empty() && auxSave;
        if (doAux) auxContents = auxSave();

        bool eventsOk = events.empty();
        bool snapshotOk = !doSnapshot;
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
            if (eventsOk && snapshotOk && doSnapshot) RotateJournalIfLarge();
            std::lock_guard<std::mutex> lock(mutex_);
            lastStopFlushSucceeded_ = eventsOk && snapshotOk && auxOk && sideFilesOk;
            break;
        }

        if (!eventsOk) eventsOk = AppendEvents(events);
        if (!snapshotOk && doSnapshot) snapshotOk = WriteCatalogSnapshot(snapshot);
        if (doAux && !WriteFileAtomic(directory_ / auxFile, auxContents)) snapshotOk = false;
        if (eventsOk && snapshotOk && doSnapshot) RotateJournalIfLarge();
        if (!sideFilesOk) snapshotOk = false;  // retry them after the backoff below
        if (!eventsOk || !snapshotOk) {
            // Avoid a tight retry loop on a locked/full disk. Preserve pending
            // events and retry after a five-second backoff while the worker is awake.
            std::this_thread::sleep_for(std::chrono::seconds(5));
            std::lock_guard<std::mutex> lock(mutex_);
            if (!eventsOk) pending_.insert(pending_.begin(), events.begin(), events.end());
            if (!snapshotOk) flushRequested_ = true;
        }
    }
}

} // namespace vhcatalog
