// Small archives in the game's format, made on the spot: models with vertices, bones and discs, packed like the real ones. For tests without the game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "game_files.h"
#include "model.h"
#include "model_index.h"
#include "pieces.h"
#include "space.h"
#include "support/temp_folder.h"

namespace made {

using studio::Frame;
using studio::Vec3;
using Bytes = std::vector<uint8_t>;

constexpr uint64_t kSystem = 0x50000000, kGraphics = 0x60000000;

enum class Places { floats, packed0, packed1, packed2, unknownOrder, unknownForm };  // packedN: axis order N
enum class BoneNumbers { none, oneByte, oneWord, fourBytes, fourWords, fourLong };

struct Geometry {
    std::vector<Vec3> at, normal;  // normal empty: the slot is absent
    std::vector<uint8_t> part;     // empty: all 0
    std::vector<uint32_t> bone;    // empty: all 0
    std::vector<uint8_t> zone;     // of a finish; empty: all 0
    std::vector<uint32_t> index;
    uint32_t shader = 0x4AA38282;
    Places places = Places::packed2;
    BoneNumbers numbers = BoneNumbers::oneByte;
};
struct Model {
    std::string name;
    std::vector<Geometry> geometries;
    std::vector<studio::Bone> bones;
    std::vector<studio::Disc> discs;
    bool fragment = false;  // the drawable hangs on a pointer, and there is collision data
    Vec3 least, most;       // the stated box
};
struct Parts { Bytes system, graphics; };

inline Bytes& pad(Bytes& b, size_t to) {
    b.resize((b.size() + to - 1) / to * to);
    return b;
}
template <class T> void set(Bytes& b, uint64_t at, T value) {
    if (b.size() < at + sizeof value) b.resize(at + sizeof value);
    std::memcpy(b.data() + at, &value, sizeof value);
}
inline size_t room(Bytes& b, size_t bytes) {  // a new place of that size, its offset
    const size_t at = pad(b, 16).size();
    b.resize(at + bytes);
    return at;
}

inline uint32_t packNormal(Vec3 n) {
    const float sum = std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z);
    float x = n.x / sum, y = n.y / sum;
    if (n.z < 0) {
        const float was = x;
        x = std::copysign(1 - std::fabs(y), x);
        y = std::copysign(1 - std::fabs(was), y);
    }
    const auto ten = [](float v) { return static_cast<uint32_t>(std::lround((v + 1) * 511.5f)) & 1023; };
    return 1u << 31 | ten(y) << 10 | ten(x);
}

// Gives the offset of the drawable's geometry record in the system part. At most 65,536 vertices: the references have 16 bits.
inline uint64_t putGeometry(Parts& p, const Geometry& g) {
    Bytes &s = p.system, &d = p.graphics;
    const size_t count = g.at.size();
    if (count > 65536) throw std::length_error("a made geometry with too many vertices");
    const size_t declaration = room(s, 0x140), data = room(d, 0x80);
    const auto slot = [&](int i, uint32_t size, uint32_t format, const auto& write) {
        const size_t at = room(d, count * size);
        set<uint32_t>(s, declaration + 4 * static_cast<size_t>(i), static_cast<uint32_t>(at - data));
        set<uint8_t>(s, declaration + 0xD0 + i, static_cast<uint8_t>(size));
        set<uint8_t>(s, declaration + 0x104 + i, static_cast<uint8_t>(format));
        for (size_t v = 0; v < count; ++v) write(v, at + v * size);
    };
    set<uint32_t>(s, declaration + 0x138, static_cast<uint32_t>(count) << 10 | 5);

    if (g.places == Places::floats) {
        slot(0, 12, 0x06, [&](size_t v, size_t at) { set(d, at, g.at[v]); });
    } else {
        const int order = g.places == Places::packed0 ? 0 : g.places == Places::packed1 ? 1 : 2;
        const auto turned = [&](Vec3 a) { return order == 2 ? a : order == 1 ? Vec3{a.z, a.x, a.y} : Vec3{a.z, a.y, a.x}; };
        Vec3 low = turned(g.at[0]), high = low;
        for (const Vec3 a : g.at) {
            const Vec3 q = turned(a);
            low = lesser(low, q), high = greater(high, q);
        }
        const auto step = [](float a, float b, float steps) { return b > a ? (b - a) / steps : 1.0f; };
        const Vec3 scale{step(low.x, high.x, 16777215), step(low.y, high.y, 16777215), step(low.z, high.z, 65535)};
        set(d, data + 0x60, low);
        set<uint32_t>(d, data + 0x6C, g.places == Places::unknownOrder ? 7 : static_cast<uint32_t>(order));
        set(d, data + 0x70, scale);
        slot(0, 8, g.places == Places::unknownForm ? 0x33 : 0x10, [&](size_t v, size_t at) {
            const Vec3 q = turned(g.at[v]);
            const auto a = static_cast<uint32_t>(std::lround((q.x - low.x) / scale.x)), b = static_cast<uint32_t>(std::lround((q.y - low.y) / scale.y)), c = static_cast<uint32_t>(std::lround((q.z - low.z) / scale.z));
            set<uint8_t>(d, at, static_cast<uint8_t>(a)), set<uint8_t>(d, at + 1, static_cast<uint8_t>(b));
            set<uint16_t>(d, at + 2, static_cast<uint16_t>(a >> 8)), set<uint16_t>(d, at + 4, static_cast<uint16_t>(b >> 8)), set<uint16_t>(d, at + 6, static_cast<uint16_t>(c));
        });
    }
    if (!g.normal.empty()) slot(4, 4, 0x29, [&](size_t v, size_t at) { set(d, at, packNormal(g.normal[v])); });
    const auto bone = [&](size_t v) { return g.bone.empty() ? 0u : g.bone[v]; };
    // of four numbers the third is the right one, and it has the largest weight
    const uint32_t each = g.numbers == BoneNumbers::fourBytes ? 1 : g.numbers == BoneNumbers::fourWords ? 2 : g.numbers == BoneNumbers::fourLong ? 4 : 0;
    if (g.numbers == BoneNumbers::oneByte) slot(20, 1, 0x3E, [&](size_t v, size_t at) { set(d, at, static_cast<uint8_t>(bone(v))); });
    if (g.numbers == BoneNumbers::oneWord) slot(20, 2, 0x39, [&](size_t v, size_t at) { set(d, at, static_cast<uint16_t>(bone(v))); });
    if (each) {
        slot(16, 4, 0x1C, [&](size_t, size_t at) { set<uint32_t>(d, at, 0x10A02030); });  // weights 0x30, 0x20, 0xA0, 0x10
        slot(20, 4 * each, each == 1 ? 0x1E : each == 2 ? 0x0C : 0x03, [&](size_t v, size_t at) {
            for (uint32_t i = 0; i < 4; ++i) {
                const uint32_t number = i == 2 ? bone(v) : 0;
                std::memcpy(d.data() + at + i * each, &number, each);
            }
        });
    }
    slot(24, 4, 0x1C, [&](size_t v, size_t at) { set(d, at, 0x00112233u | static_cast<uint32_t>(g.part.empty() ? 0 : g.part[v]) << 24 | static_cast<uint32_t>(g.zone.empty() ? 0 : g.zone[v]) << 10); });

    // triangles: groups of 42, each with references of its own
    const size_t triangles = g.index.size() / 3, groups = (triangles + 41) / 42;
    const size_t list = room(d, 12 + groups * 16 + triangles * 4 + g.index.size() * 2);
    set<uint16_t>(d, list, static_cast<uint16_t>(groups));
    set<uint32_t>(d, list + 4, static_cast<uint32_t>(triangles));
    set<uint32_t>(d, list + 8, static_cast<uint32_t>(g.index.size()));
    for (size_t i = 0; i < groups; ++i) set<uint16_t>(d, list + 12 + i * 16 + 4, static_cast<uint16_t>(i * 126));  // runs over at 65,536 like the real ones
    for (size_t t = 0; t < triangles; ++t) {
        const uint32_t k = static_cast<uint32_t>(t % 42 * 3);
        set<uint32_t>(d, list + 12 + groups * 16 + t * 4, k | (k + 1) << 7 | (k + 2) << 14 | static_cast<uint32_t>(t / 42) << 21);
    }
    for (size_t i = 0; i < g.index.size(); ++i) set<uint16_t>(d, list + 12 + groups * 16 + triangles * 4 + i * 2, static_cast<uint16_t>(g.index[i]));

    const size_t vertexBuffer = room(s, 0x48), triangleBuffer = room(s, 0x20), pointer = room(s, 8), geometry = room(s, 0x48);
    set(s, vertexBuffer + 0x18, kGraphics + data);
    set(s, vertexBuffer + 0x40, kSystem + declaration);
    set(s, triangleBuffer + 0x18, kGraphics + list);
    set(s, pointer, kSystem + triangleBuffer);
    set(s, geometry + 8, kSystem + vertexBuffer);
    set(s, geometry + 0x40, kSystem + pointer);
    return geometry;
}

inline uint64_t putText(Bytes& s, const std::string& text) {
    const size_t at = room(s, text.size() + 1);
    std::memcpy(s.data() + at, text.c_str(), text.size());
    return kSystem + at;
}

// Lays a model out as the two parts of a resource. systemAtLeast: fills the structures up to that size.
inline Parts layOut(const Model& m, size_t systemAtLeast = 0) {
    Parts p;
    Bytes& s = p.system;
    s.resize(0x100);
    const size_t drawable = m.fragment ? room(s, 0x100) : 0;
    set(s, 0xA8, putText(s, m.name + (m.fragment ? ".#ft" : ".#dr")));

    std::vector<uint64_t> geometries;
    for (const Geometry& g : m.geometries) geometries.push_back(kSystem + putGeometry(p, g));
    const size_t n = geometries.size(), table = room(s, 8 * n), numbers = room(s, 2 * n), shaders = room(s, 8 * n), group = room(s, 0x20), model = room(s, 0x30), models = room(s, 8), list = room(s, 16);
    for (size_t i = 0; i < n; ++i) {
        const size_t shader = room(s, 16);
        set(s, table + 8 * i, geometries[i]);
        set(s, numbers + 2 * i, static_cast<uint16_t>(i));
        set(s, shaders + 8 * i, kSystem + shader);
        set(s, shader, m.geometries[i].shader);
    }
    set(s, group + 0x10, kSystem + shaders);
    set(s, group + 0x18, static_cast<uint16_t>(n));
    set(s, model + 0x08, kSystem + table);
    set(s, model + 0x10, static_cast<uint16_t>(n));
    set(s, model + 0x20, kSystem + numbers);
    set(s, models, kSystem + model);
    set(s, list, kSystem + models);
    set<uint16_t>(s, list + 8, 1);
    if (m.fragment) set(s, 0x18, kSystem + drawable);
    set(s, drawable + 0x10, kSystem + group);
    set(s, drawable + 0x2C, 2.5f);
    set(s, drawable + 0x30, m.least);
    set(s, drawable + 0x40, m.most);
    set(s, drawable + 0x50, kSystem + list);

    if (!m.bones.empty()) {
        const size_t skeleton = room(s, 0x70), bones = room(s, 0x50 * m.bones.size()), matrices = room(s, 0x40 * m.bones.size());
        set(s, drawable + 0x18, kSystem + skeleton);
        set(s, skeleton + 0x28, kSystem + bones);
        set(s, skeleton + 0x30, kSystem + matrices);
        set(s, skeleton + 0x6C, static_cast<uint16_t>(m.bones.size()));
        for (size_t i = 0; i < m.bones.size(); ++i) {
            const studio::Bone& b = m.bones[i];
            set(s, bones + 0x50 * i + 0x30, putText(s, b.name));
            set(s, bones + 0x50 * i + 0x46, static_cast<int16_t>(b.parent));
            // from the model to the bone: three rows of the turn, then the way back to the middle
            const float* t = b.place.turn;
            const Vec3 at = b.place.at, rows[3] = {{t[0], t[1], t[2]}, {t[3], t[4], t[5]}, {t[6], t[7], t[8]}};
            for (size_t r = 0; r < 3; ++r) set(s, matrices + 0x40 * i + 16 * r, rows[r]);
            set(s, matrices + 0x40 * i + 48, -(rows[0] * at.x + rows[1] * at.y + rows[2] * at.z));
        }
    }
    if (m.fragment) {
        const size_t record = room(s, 0x30), compound = room(s, 0xA0), children = room(s, 8 * (m.discs.size() + 1)), frames = room(s, 64 * (m.discs.size() + 1));
        set(s, 0x10, kSystem + record);
        set(s, record + 0x20, kSystem + compound);
        set<uint8_t>(s, compound + 0x10, 6);
        set(s, compound + 0x70, kSystem + children);
        set(s, compound + 0x78, kSystem + frames);
        set(s, compound + 0x98, static_cast<uint16_t>(m.discs.size() + 1));
        for (size_t i = 0; i <= m.discs.size(); ++i) {  // the last child is something else than a disc
            const size_t child = room(s, 0x30);
            set(s, children + 8 * i, kSystem + child);
            set<uint8_t>(s, child + 0x10, i < m.discs.size() ? 8 : 3);
            if (i == m.discs.size()) continue;
            set(s, child + 0x14, m.discs[i].radius);
            set(s, child + 0x2C, m.discs[i].half);
            set(s, frames + 64 * i + 48, m.discs[i].centre);
        }
    }
    if (s.size() < systemAtLeast) s.resize(systemAtLeast);
    return p;
}

// A zlib stream without packing: stored blocks and the checksum.
inline void putStream(Bytes& out, const uint8_t* data, size_t size) {
    out.push_back(0x78), out.push_back(0xDA);
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < size; ++i) a = (a + data[i]) % 65521, b = (b + a) % 65521;
    size_t at = 0;
    do {
        const size_t n = std::min<size_t>(65535, size - at);
        for (const size_t v : {size_t{at + n == size}, n & 255, n >> 8, ~n & 255, ~n >> 8 & 255}) out.push_back(static_cast<uint8_t>(v));
        out.insert(out.end(), data + at, data + at + n);
        at += n;
    } while (at < size);
    for (const uint32_t v : {b >> 8, b, a >> 8, a}) out.push_back(static_cast<uint8_t>(v));
}

// The packed resource. cuts: where new streams begin, counted over both parts; the graphics part always begins a new one.
inline Bytes pack(const Parts& p, std::vector<size_t> cuts = {}) {
    Bytes all = p.system, out(16);
    all.insert(all.end(), p.graphics.begin(), p.graphics.end());
    cuts.push_back(0);
    if (!p.graphics.empty()) cuts.push_back(p.system.size());
    cuts.push_back(all.size());
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
    for (size_t i = 0; i + 1 < cuts.size(); ++i) putStream(pad(out, 16), all.data() + cuts[i], cuts[i + 1] - cuts[i]);
    return out;
}

// Two archives in a folder of their own and the index that belongs to them.
class Game {
public:
    Game() : folder_("vinco-studio") {
        for (Bytes& f : files_) f = {0x39, 0x46, 0x50, 0x52}, pad(f, 4096);
    }

    int add(int archive, const std::string& name, const Bytes& packed, const Parts& parts) {
        names_.push_back(std::make_unique<std::string>(name));
        Bytes& f = files_[archive];
        rows_.push_back({names_.back()->c_str(), static_cast<uint8_t>(archive), static_cast<uint32_t>(f.size() / 4096), static_cast<uint32_t>(packed.size()), static_cast<uint32_t>(parts.system.size()),
                         static_cast<uint32_t>(parts.graphics.size())});
        f.insert(f.end(), packed.begin(), packed.end());
        pad(f, 4096);
        return static_cast<int>(rows_.size()) - 1;
    }
    int add(int archive, const Model& m) {
        const Parts parts = layOut(m);
        return add(archive, m.name, pack(parts), parts);
    }
    void vehicle(const char* name, int body, int bed, int rim, int tyre) {
        vehicles_.push_back({name, static_cast<int16_t>(body), static_cast<int16_t>(bed), static_cast<int16_t>(rim), static_cast<int16_t>(tyre)});
    }
    void item(uint32_t key, const std::vector<studio::PartRow>& parts) {
        items_.push_back({key, static_cast<uint16_t>(parts_.size()), static_cast<uint16_t>(parts.size())});
        parts_.insert(parts_.end(), parts.begin(), parts.end());
    }
    void write() const {
        for (int i = 0; i < 2; ++i) folder_.put(kNames[i], {reinterpret_cast<const char*>(files_[i].data()), files_[i].size()});
    }

    studio::FileRow& row(int file) { return rows_[static_cast<size_t>(file)]; }
    Bytes& file(int archive) { return files_[archive]; }
    const vtest::TempFolder& folder() const { return folder_; }
    studio::Index index() const {
        const auto n = [](const auto& v) { return static_cast<int>(v.size()); };
        return {rows_.data(), n(rows_), vehicles_.data(), n(vehicles_), items_.data(), n(items_), parts_.data(), n(parts_)};
    }

private:
    static constexpr const char* kNames[2] = {"levels.rpf", "data.rpf"};
    vtest::TempFolder folder_;
    Bytes files_[2];
    std::vector<std::unique_ptr<std::string>> names_;
    std::vector<studio::FileRow> rows_;
    std::vector<studio::VehicleRow> vehicles_;
    std::vector<studio::ItemRow> items_;
    std::vector<studio::PartRow> parts_;
};

// The way the menu names a model: by its place and the key of its name.
inline VsPiece piece(const studio::FileRow& row, uint8_t kind, uint32_t bone = 0) {
    VsPiece p{};
    p.key = studio::keyOf(row.name), p.page = row.page, p.packed = row.packed, p.system = row.system, p.graphics = row.graphics, p.archive = row.archive, p.kind = kind, p.bone = bone;
    return p;
}

// ---------------------------------------------------------------- shapes
// A box with four vertices and one normal per side. Added to the geometry.
inline void addBox(Geometry& g, Vec3 low, Vec3 high, uint8_t part = 0, uint32_t bone = 0) {
    for (int axis = 0; axis < 3; ++axis)
        for (int side = 0; side < 2; ++side) {
            const uint32_t first = static_cast<uint32_t>(g.at.size());
            for (int k = 0; k < 4; ++k) {
                float c[3];
                c[axis] = static_cast<float>(side);
                c[(axis + 1) % 3] = static_cast<float>(k & 1);
                c[(axis + 2) % 3] = static_cast<float>(k >> 1);
                g.at.push_back({low.x + c[0] * (high.x - low.x), low.y + c[1] * (high.y - low.y), low.z + c[2] * (high.z - low.z)});
                const float s = side ? 1.0f : -1.0f;
                g.normal.push_back({axis == 0 ? s : 0, axis == 1 ? s : 0, axis == 2 ? s : 0});
                g.part.push_back(part);
                g.bone.push_back(bone);
            }
            for (const uint32_t i : {0u, 1u, 2u, 1u, 3u, 2u}) g.index.push_back(first + i);
        }
}
inline Geometry box(Vec3 low, Vec3 high, uint8_t part = 0) {
    Geometry g;
    addBox(g, low, high, part);
    return g;
}

inline Frame turnZ(float degrees, Vec3 at) {
    const float a = degrees * 3.14159265f / 180, c = std::cos(a), s = std::sin(a);
    return {{c, -s, 0, s, c, 0, 0, 0, 1}, at};
}
inline Frame at(float x, float y, float z) { return {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {x, y, z}}; }

// A body of 2 x 4 x 1 m with four hubs; at each a wheel's disc and a smaller one of the brake. bones 1 to 4 are the hubs.
inline Model vehicleBody(const std::string& name = "cart_hi") {
    Model m;
    m.name = name;
    m.fragment = true;
    m.least = {-1, -2, -0.5f}, m.most = {1, 2, 0.5f};
    m.geometries.push_back(box(m.least, m.most));
    m.bones = {{"chassis", -1, at(0, 0, 0)}, {"Wheel_LF", 0, at(-1, 1.3f, -0.4f)}, {"wheel_rf", 0, at(1, 1.3f, -0.4f)}, {"wheel_lr", 0, at(-1, -1.3f, -0.4f)}, {"wheel_rr", 0, at(1, -1.3f, -0.4f)},
               {"wheel_lf_mesh", 1, at(-1, 1.3f, -0.4f)}, {"wheel_x", 0, at(-1, 1.3f, -0.4f)}};
    for (int i = 1; i <= 4; ++i) {
        const Vec3 hub = m.bones[static_cast<size_t>(i)].place.at;
        m.discs.push_back({hub, 0.15f, 0.02f});
        m.discs.push_back({{hub.x * 1.05f, hub.y, hub.z}, 0.35f, 0.12f});
    }
    return m;
}
// Made for the left side: the cap (part number 9) looks towards -x. The stated box says radius 0.7 and half width 0.24.
inline Model rim(const std::string& name = "rim_hi") {
    Model m;
    m.name = name;
    m.least = {-0.24f, -0.5f, -0.5f}, m.most = {0.24f, 0.5f, 0.5f};
    m.geometries.push_back(box({-0.1f, -0.5f, -0.5f}, {0.1f, 0.5f, 0.5f}));
    m.geometries.push_back(box({-0.24f, -0.1f, -0.1f}, {-0.1f, 0.1f, 0.1f}, 9));
    return m;
}
inline Model tyre(const std::string& name = "tyre_hi") {
    Model m;
    m.name = name;
    m.least = {-0.24f, -0.7f, -0.7f}, m.most = {0.24f, 0.7f, 0.7f};
    m.geometries.push_back(box({-0.2f, -0.7f, -0.7f}, {0.2f, 0.7f, 0.7f}));
    return m;
}

}  // namespace made
