// Thumbnail atlas index and page cache (menu/thumb_atlas.h). No images are read or written:
// the cache is driven with fake texture functions.
#include "../menu/thumb_atlas.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {
int g_failures = 0;
void expect(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        printf("FAIL: %s\n", what);
    }
}

std::vector<std::string> g_loaded;
std::vector<int> g_unloaded;
int fakeLoad(const char* path) {
    const std::string p = path;
    if (p.find("missing") != std::string::npos) return -1;
    g_loaded.push_back(p);
    return static_cast<int>(g_loaded.size()) - 1;
}
void fakeUnload(int id) { g_unloaded.push_back(id); }

void testGeometry() {
    using namespace vhthumbs;
    for (int t = 0; t < kTilesPerPage; ++t) {
        const SourceRect r = tileRect(t);
        expect(r.w == kTileW && r.h == kTileH, "tile size");
        expect(r.x >= 0 && r.y >= 0 && r.x + r.w <= kPageSize && r.y + r.h <= kPageSize, "tile inside page");
        for (int u = t + 1; u < kTilesPerPage; ++u) {
            const SourceRect o = tileRect(u);
            const bool apart = r.x + r.w + 4 <= o.x || o.x + o.w + 4 <= r.x || r.y + r.h + 4 <= o.y || o.y + o.h + 4 <= r.y;
            expect(apart, "tiles keep a 4 px gutter between them");
        }
    }
    expect(tileRect(0).x == 2 && tileRect(0).y == 2, "first tile after the 2 px gutter");
    for (const float from : {0.f, 0.2f, 0.5f, 0.99f, 1.f}) for (const float to : {0.f, 0.3f, 0.5f, 1.f, 2.f}) {  // half out of a page
        const SourceRect whole = tileRect(9), part = partOf(whole, from, to);
        expect(part.x == whole.x && part.w == whole.w && part.h >= 1 && part.y >= whole.y && part.y + part.h <= whole.y + whole.h, "a part of a tile stays in the tile");
    }
    expect(partOf(tileRect(0), 0.f, 1.f).h == kTileH && partOf(tileRect(0), 0.f, 0.f).h == 1, "the whole one, and never nothing");
    expect(partOf(tileRect(0), 0.f, 0.5f).h + partOf(tileRect(0), 0.5f, 1.f).h == kTileH, "two halves are the whole");
    expect(tileRect(5).x == 246 && tileRect(5).y == 141, "tile 5 = column 1, row 1");
    expect(tileRect(99).x == tileRect(27).x && tileRect(-3).x == tileRect(0).x, "tile index clamped");
    expect(AtlasIndex::PageFile("vehicle", 2) == "thumbs/vehicle_2.png", "page file name");
}

void testIndex() {
    using namespace vhthumbs;
    AtlasIndex index;
    const std::string text =
        "# entity_type\tmodel_id_kind\tmodel_hash\tpage\ttile\r\n"
        "vehicle\tspawn_key64\t0x3d45e1e69ec09232\t0\t5\r\n"   // lower case, CRLF
        "vehicle\tspawn_key64\t0x00000000000000FF\t0\t6\n"
        "ped\tspawn_key64\t0xFF\t0\t5\n"                       // short hash is zero-padded; other type may reuse tile 5
        "ped\tnative_hash32\t0x1234\t1\t0\n"
        "vehicle\tspawn_key64\t0x3D45E1E69EC09232\t3\t1\n"     // duplicate model: first wins
        "vehicle\tspawn_key64\t0x1111111111111111\t0\t5\n"     // tile taken by another vehicle
        "player\tspawn_key64\t0x1\t0\t0\n"                     // unknown type
        "vehicle\tspawn_key64\t0x1\t0\t28\n"                   // tile out of range
        "vehicle\tspawn_key64\t0x1\t1000\t0\n"                 // page out of range
        "vehicle\tspawn_key64\t3D45\t0\t0\n"                   // no 0x prefix
        "vehicle\tspawn_key64\t0x11111111111111111\t0\t0\n"    // 17 digits
        "vehicle\tnative_hash32\t0x123456789\t0\t0\n"          // 9 digits for a 32-bit hash
        "vehicle\tspawn_key64\t0x1\t0\n"                       // 4 columns
        "\n";
    const LoadReport report = index.Parse(text);
    TileRef ref0;
    expect(report.entries == 4, "four valid entries");
    expect(report.duplicates == 1 && report.conflicts == 1, "duplicate and tile conflict counted");
    expect(report.rejected == 7, "seven malformed lines rejected");
    expect(!report.problems.empty() && report.problems.size() <= 8, "problems reported (bounded)");
    expect(index.Size() == 4 && index.PageCount() == 3, "size and distinct pages");
    expect(report.problems.size() == 8 && report.problems[0].rfind("line 6: ", 0) == 0 && report.problems[1].rfind("line 7: ", 0) == 0,
           "a problem names its line, comments counted");
    expect(!index.Find("vehicle", "spawn_key64", "0x1111111111111111", ref0) && ref0.page == -1, "the model without its own tile is left out");
    AtlasIndex marked;  // the mark some editors put in front, no line end after the last line
    expect(marked.Parse("\xEF\xBB\xBFped\tspawn_key64\t0x1\t999\t27").entries == 1 && marked.PageCount() == 1, "mark in front, last line, highest page and tile");
    std::string many;
    for (int i = 0; i < 20; ++i) many += "ped\n";
    const LoadReport bad = marked.Parse(many);
    expect(bad.rejected == 20 && bad.problems.size() == 8 && marked.Size() == 0 && marked.PageCount() == 0, "only the first eight problems are kept");
    AtlasIndex clothes;  // variants of one garment share its picture
    const LoadReport shared = clothes.Parse("clothing\tnative_hash32\t0x03473C39\t3\t26\nclothing\tnative_hash32\t0xE244EEE5\t3\t26\n");
    expect(shared.entries == 2 && shared.conflicts == 0, "two clothing variants on one tile");
    AtlasIndex goods;  // so do goods of one kind; a weapon with the same number stays a thing of its own
    const LoadReport kinds = goods.Parse("goods\tnative_hash32\t0x9A004546\t0\t3\ngoods\tnative_hash32\t0xA3E67035\t0\t3\nweapon\tnative_hash32\t0x9A004546\t0\t3\n");
    TileRef good;
    expect(kinds.entries == 3 && kinds.conflicts == 0 && kinds.rejected == 0, "two goods on one tile");
    expect(goods.Find("goods", "native_hash32", "0x9a004546", good) && good.page == 0 && good.tile == 3 && !goods.Find("clothing", "native_hash32", "0x9A004546", good), "a good is found as a good only");
    expect(AtlasIndex::PageFile("goods", 1) == "thumbs/goods_1.png", "page file of the goods");
    TileRef ref;
    expect(index.Find("vehicle", "spawn_key64", "0x3D45E1E69EC09232", ref) && ref.page == 0 && ref.tile == 5,
           "find normalised key, first entry kept");
    expect(index.Find("ped", "spawn_key64", "0x00000000000000ff", ref) && ref.tile == 5, "padded key found");
    expect(index.Find("ped", "native_hash32", "0x00001234", ref) && ref.page == 1, "32-bit entry found");
    expect(!index.Find("ped", "spawn_key64", "0x0000000000001234", ref), "32-bit and 64-bit ids never coalesce");
    expect(!index.Find("animal", "spawn_key64", "0x3D45E1E69EC09232", ref), "entity type is part of the key");
    expect(!index.Find("vehicle", "spawn_key64", "garbage", ref), "bad lookup text");
    // Parse replaces the previous content.
    expect(index.Parse("").entries == 0 && index.Size() == 0, "empty index");
}

void testCache() {
    using namespace vhthumbs;
    g_loaded.clear();
    g_unloaded.clear();
    PageCache cache(fakeLoad, fakeUnload, 3);
    cache.BeginFrame();
    const int a = cache.Acquire("a.png");
    expect(a == 0 && cache.Acquire("a.png") == a && g_loaded.size() == 1, "a path is registered once");
    expect(cache.Acquire("missing.png") == -1 && cache.Acquire("missing.png") == -1, "missing file");
    expect(cache.Known() == 2, "missing file remembered (no probing every frame)");
    cache.BeginFrame();
    cache.Acquire("b.png");
    cache.BeginFrame();
    cache.Acquire("c.png");
    expect(cache.Resident() == 3 && g_unloaded.empty(), "three pages resident");
    cache.BeginFrame();
    cache.Acquire("d.png");
    expect(cache.Resident() == 4 && g_unloaded.empty(), "no eviction in the middle of a frame");
    cache.BeginFrame();  // a is least recently used and was not drawn in the last frame
    expect(cache.Resident() == 3 && g_unloaded.size() == 1 && g_unloaded[0] == a, "LRU page evicted at frame start");
    // Re-acquiring an evicted page reuses its id (the overlay decodes it again when drawn).
    expect(cache.Acquire("a.png") == a && g_loaded.size() == 4, "evicted page keeps its id");
    cache.BeginFrame();
    g_unloaded.clear();
    // More pages on screen in one frame than the capacity: nothing visible is evicted.
    for (const char* p : {"a.png", "b.png", "c.png", "d.png", "e.png"}) cache.Acquire(p);
    cache.BeginFrame();
    expect(g_unloaded.empty() && cache.Resident() == 5, "pages drawn in the last frame are never evicted");
    cache.Acquire("e.png");
    cache.BeginFrame();
    expect(cache.Resident() == 3 && g_unloaded.size() == 2 && cache.Evictions() == 4,
           "pages no longer drawn are evicted down to the capacity");
    cache.ReleaseAll();
    expect(cache.Resident() == 0 && g_unloaded.size() == 5, "release all unloads every resident page");
    cache.ForgetMissing();
    expect(cache.Known() == 5, "forget missing drops only failed paths");
    PageCache none(nullptr, nullptr);
    none.BeginFrame();
    expect(none.Acquire("a.png") == -1, "no loader: no texture");
}
}  // namespace

int main() {
    testGeometry();
    testIndex();
    testCache();
    if (g_failures) {
        printf("thumbtest FAIL (%d)\n", g_failures);
        return 1;
    }
    printf("thumbtest PASS: tile geometry and gutters, index parsing/validation/lookup, LRU page cache with unload\n");
    return 0;
}
