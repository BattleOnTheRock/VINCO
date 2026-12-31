// Thumbnail atlas: index file, tile geometry and a small page cache. Native-free and
// overlay-agnostic (texture functions are passed in), so thumbtest checks it offline.
//
// Index  VINCO_Thumbs.tsv  (beside the catalog files; '#' lines are comments)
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

#include "text_core.h"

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

// The rows of a tile that are to be seen when it is half scrolled out of a page: FROM and TO are parts of its height, 0 to 1.
inline SourceRect partOf(const SourceRect& tile, float from, float to) {
    const float a = std::clamp(from, 0.f, 1.f), b = std::clamp(to, a, 1.f);
    const int top = std::min(tile.h - 1, static_cast<int>(a * static_cast<float>(tile.h) + 0.5f)), end = std::max(top + 1, static_cast<int>(b * static_cast<float>(tile.h) + 0.5f));
    return {tile.x, tile.y + top, tile.w, end - top};
}

// "weapon": Weapon Library cards, keyed by the 32-bit weapon hash (native_hash32, JOAAT of the weapon id).
inline bool knownEntityType(const std::string& t) {
    // "clothing": Clothing Library cards, keyed by the 32-bit item id (native_hash32).
    // "goods": what can be carried, keyed by the hash of the good, or by the JOAAT of "good_..." for a thing of our own mods (tools/goods_pictures.tsv).
    return t == "vehicle" || t == "ped" || t == "animal" || t == "object" || t == "weapon" || t == "clothing" || t == "goods";
}
inline bool knownIdKind(const std::string& k) { return k == "native_hash32" || k == "spawn_key64"; }

// Same canonical form as the catalog: "0x" + upper-case hex digits, width of the id kind.
inline bool normalizeHash(const std::string& kind, std::string text, std::string& out) {
    text = textcore::trim(text);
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
    // Reads the whole index anew. A line that cannot be used is counted and left out; the first eight say why (for the log).
    LoadReport Parse(const std::string& text) {
        entries_.clear();
        pages_.clear();
        LoadReport report;
        std::vector<std::string> types;             // types met so far; the place in here is the type's number
        std::unordered_set<uint32_t> occupied;      // tiles that have their model: type number, page, tile
        textcore::Lines lines = textcore::Lines::of(text);
        const auto problem = [&](const std::string& why) {
            if (report.problems.size() < 8) report.problems.push_back("line " + std::to_string(lines.number()) + ": " + why);
        };
        const auto reject = [&](const std::string& why) { ++report.rejected, problem(why); };
        for (std::string_view line; lines.next(line);) {
            const auto cell = textcore::cells(line, '\t');
            if (cell.size() < 5) { reject("fewer than five cells"); continue; }
            const std::string type(cell[0]), kind(cell[1]);
            if (!knownEntityType(type)) { reject("unknown type " + type); continue; }
            if (!knownIdKind(kind)) { reject("unknown kind of id " + kind); continue; }
            std::string hash;
            if (!normalizeHash(kind, std::string(cell[2]), hash)) { reject("no hash for " + kind); continue; }
            TileRef ref;
            if (!parseInt(textcore::trim(cell[3]), kMaxPage, ref.page)) { reject("page not 0 to " + std::to_string(kMaxPage)); continue; }
            if (!parseInt(textcore::trim(cell[4]), kTilesPerPage - 1, ref.tile)) { reject("tile not 0 to " + std::to_string(kTilesPerPage - 1)); continue; }
            const std::string key = type + '\x1f' + kind + '\x1f' + hash;
            if (entries_.count(key)) { ++report.duplicates, problem("a second picture for " + hash); continue; }
            if (type != "clothing" && type != "goods") {  // variants of one garment, and goods of one kind, share a picture on purpose
                const size_t number = static_cast<size_t>(std::find(types.begin(), types.end(), type) - types.begin());
                if (number == types.size()) types.push_back(type);
                const uint32_t tile = static_cast<uint32_t>((static_cast<int>(number) * (kMaxPage + 1) + ref.page) * kTilesPerPage + ref.tile);
                if (!occupied.insert(tile).second) { ++report.conflicts, problem("the picture belongs to another model"); continue; }
            }
            entries_.emplace(key, ref);
            pages_.insert(type + '_' + std::to_string(ref.page));
        }
        report.entries = entries_.size();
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
