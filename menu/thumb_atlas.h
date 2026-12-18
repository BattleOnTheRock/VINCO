// Thumbnail atlas: index file, tile geometry and a small page cache. Native-free and
// overlay-agnostic (texture functions are passed in), so thumbtest checks it offline.
//
// Index  ViceHook_Thumbs.tsv  (beside the catalog files; '#' lines are comments)
//   entity_type  model_id_kind  model_hash  page  tile
//   vehicle      spawn_key64    0x3D45E1E69EC09232  0  5
// Pages  thumbs/<entity_type>_<page>.png, 1024 x 1024, 4 x 7 tiles of 240 x 135 on a
//        244 x 139 grid (2 px gutter against bilinear bleeding), 28 tiles per page.
// No images are produced here: a model without an index entry (or whose page file is
// missing) simply shows an empty preview slot.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iterator>
#include <list>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vhthumbs {

constexpr int kPageSize = 1024;
constexpr int kTileW = 240, kTileH = 135, kCellW = 244, kCellH = 139;
constexpr int kCols = 4, kRows = 7, kTilesPerPage = kCols * kRows;
constexpr int kMaxPage = 999;
constexpr size_t kDefaultResidentPages = 12;  // ~4 MB each once decoded (12: scrolling back and forth through a
                                               // library no longer decodes the same pages again and again)
static_assert(kCols * kCellW <= kPageSize && kRows * kCellH <= kPageSize, "grid fits the page");

struct SourceRect { int x, y, w, h; };
// Pixel rectangle of a tile inside its page (the gutter stays outside the rectangle).
inline SourceRect tileRect(int tile) {
    const int t = std::clamp(tile, 0, kTilesPerPage - 1);
    return {(t % kCols) * kCellW + (kCellW - kTileW) / 2, (t / kCols) * kCellH + (kCellH - kTileH) / 2, kTileW, kTileH};
}

// "weapon": Weapon Library cards, keyed by the 32-bit weapon hash (native_hash32, JOAAT of the weapon id).
inline bool knownEntityType(const std::string& t) {
    // "clothing": Clothing Library cards, keyed by the 32-bit item id (native_hash32) from ViceHook_Clothing.tsv.
    return t == "vehicle" || t == "ped" || t == "animal" || t == "object" || t == "weapon" || t == "clothing";
}
inline bool knownIdKind(const std::string& k) { return k == "native_hash32" || k == "spawn_key64"; }

// Same canonical form as the catalog: "0x" + upper-case hex digits, width of the id kind.
inline bool normalizeHash(const std::string& kind, std::string text, std::string& out) {
    auto trimmed = [](std::string v) {
        const auto a = v.find_first_not_of(" \r\n"), b = v.find_last_not_of(" \r\n");
        return a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
    };
    text = trimmed(text);
    if (text.size() < 3 || text[0] != '0' || (text[1] != 'x' && text[1] != 'X')) return false;
    std::string digits = text.substr(2);
    const size_t width = kind == "spawn_key64" ? 16 : 8;
    if (digits.empty() || digits.size() > width) return false;
    for (char& c : digits) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    out = "0x" + std::string(width - digits.size(), '0') + digits;
    return true;
}

struct TileRef { int page = -1, tile = -1; };

struct LoadReport {
    size_t entries = 0, rejected = 0, duplicates = 0, conflicts = 0;
    std::vector<std::string> problems;  // first few, "line N: reason"
};

class AtlasIndex {
public:
    // Replaces the index with `text`. Bad lines are skipped and reported; the first entry
    // for a model wins; a second model on an occupied (type, page, tile) is rejected.
    LoadReport Parse(const std::string& text) {
        entries_.clear();
        pages_.clear();
        LoadReport report;
        std::unordered_set<std::string> occupied;
        std::istringstream in(text);
        std::string line;
        size_t number = 0;
        auto problem = [&](const std::string& why) {
            if (report.problems.size() < 8) report.problems.push_back("line " + std::to_string(number) + ": " + why);
        };
        while (std::getline(in, line)) {
            ++number;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            std::vector<std::string> f;
            for (size_t start = 0;;) {
                const size_t tab = line.find('\t', start);
                f.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
                if (tab == std::string::npos) break;
                start = tab + 1;
            }
            std::string hash;
            int page = -1, tile = -1;
            if (f.size() < 5) { ++report.rejected; problem("expected 5 tab-separated columns"); continue; }
            if (!knownEntityType(f[0]) || !knownIdKind(f[1])) { ++report.rejected; problem("unknown entity type or id kind"); continue; }
            if (!normalizeHash(f[1], f[2], hash)) { ++report.rejected; problem("bad model hash"); continue; }
            if (!parseInt(f[3], kMaxPage, page) || !parseInt(f[4], kTilesPerPage - 1, tile)) {
                ++report.rejected;
                problem("page must be 0-999, tile 0-27");
                continue;
            }
            const std::string key = f[0] + '\x1f' + f[1] + '\x1f' + hash;
            if (entries_.count(key)) { ++report.duplicates; problem("model listed twice, first entry kept"); continue; }
            const std::string slot = f[0] + '\x1f' + std::to_string(page) + '\x1f' + std::to_string(tile);
            // Clothing: variants of one base garment share a picture on purpose (build_thumb_atlas.py); everything else
            // has its own tile. Up to 2026-12-16 the second variant was refused, so 366 pieces had no picture.
            if (!occupied.insert(slot).second && f[0] != "clothing") { ++report.conflicts; problem("tile already used by another model"); continue; }
            entries_[key] = TileRef{page, tile};
            pages_.insert(f[0] + '_' + std::to_string(page));
            ++report.entries;
        }
        return report;
    }

    bool Find(const std::string& entityType, const std::string& idKind, const std::string& modelHash, TileRef& out) const {
        std::string hash;
        if (!normalizeHash(idKind, modelHash, hash)) return false;
        const auto it = entries_.find(entityType + '\x1f' + idKind + '\x1f' + hash);
        if (it == entries_.end()) return false;
        out = it->second;
        return true;
    }
    size_t Size() const { return entries_.size(); }
    size_t PageCount() const { return pages_.size(); }

    // Relative to the catalog directory.
    static std::string PageFile(const std::string& entityType, int page) {
        return "thumbs/" + entityType + "_" + std::to_string(page) + ".png";
    }

private:
    static bool parseInt(const std::string& text, int maxValue, int& out) {
        if (text.empty() || text.size() > 4) return false;
        int value = 0;
        for (char c : text) {
            if (c < '0' || c > '9') return false;
            value = value * 10 + (c - '0');
        }
        if (value > maxValue) return false;
        out = value;
        return true;
    }
    std::unordered_map<std::string, TileRef> entries_;
    std::unordered_set<std::string> pages_;
};

// Pages currently decoded. createTexture registers a path once (ids are never reused, so a
// path keeps its id for the session); eviction calls unloadTexture, which frees the decoded
// bitmap once no frame draws it. A missing file is remembered so it is not probed every frame.
class PageCache {
public:
    using LoadFn = int (*)(const char* utf8Path);
    using UnloadFn = void (*)(int texture);
    PageCache(LoadFn load, UnloadFn unload, size_t residentPages = kDefaultResidentPages)
        : load_(load), unload_(unload), capacity_(std::max<size_t>(1, residentPages)) {}

    // Call once per drawn frame, before the first Acquire. Pages beyond the capacity that the
    // previous frame did not draw are unloaded here, never in the middle of a frame (a page
    // acquired later in the same frame must not be marked for release).
    void BeginFrame() {
        while (resident_.size() > capacity_) {
            const int victim = resident_.back();
            if (lastUsed_[victim] >= frame_) break;  // drawn in the last frame: keep (over capacity)
            resident_.pop_back();
            if (unload_) unload_(victim);
            ++evictions_;
        }
        ++frame_;
    }

    // Texture id for a page drawn this frame, or -1 (missing file / no loader).
    int Acquire(const std::string& utf8Path) {
        auto it = ids_.find(utf8Path);
        if (it == ids_.end()) it = ids_.emplace(utf8Path, load_ ? load_(utf8Path.c_str()) : -1).first;
        const int id = it->second;
        if (id < 0) return -1;
        resident_.remove(id);
        resident_.push_front(id);
        lastUsed_[id] = frame_;
        return id;
    }
    // Menu closed or no library on screen: free every decoded page.
    void ReleaseAll() {
        for (int id : resident_)
            if (unload_) unload_(id);
        resident_.clear();
    }
    // Index reloaded: forget missing files so new pages are found (ids of existing files stay).
    void ForgetMissing() {
        for (auto it = ids_.begin(); it != ids_.end();) it = it->second < 0 ? ids_.erase(it) : std::next(it);
    }
    size_t Resident() const { return resident_.size(); }
    size_t Known() const { return ids_.size(); }
    uint64_t Evictions() const { return evictions_; }

private:
    LoadFn load_;
    UnloadFn unload_;
    size_t capacity_;
    uint64_t frame_ = 0, evictions_ = 0;
    std::unordered_map<std::string, int> ids_;
    std::list<int> resident_;  // most recent first
    std::unordered_map<int, uint64_t> lastUsed_;
};

}  // namespace vhthumbs
