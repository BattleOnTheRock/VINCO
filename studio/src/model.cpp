#include "model.h"

#include <algorithm>
#include <cstring>

namespace studio {
namespace {

constexpr uint64_t kSystemBase = 0x50000000, kGraphicsBase = 0x60000000;
constexpr size_t kMostGeometries = 4096, kMostVertices = 1'000'000, kMostTriangles = 2'000'000, kMostBones = 4096, kMostDiscs = 256;
constexpr float kFarthest = 10'000;  // metres: nothing the game draws reaches that far from its own middle

struct Damage { const char* what; };  // thrown and caught in this file
struct Interrupted {};

// One of the two parts of a resource. Every access is checked; an offset that a pointer gave is always below the size, so sums stay small.
struct Part {
    const uint8_t* data;
    uint64_t size, base;

    const uint8_t* array(uint64_t offset, uint64_t bytes) const {
        if (offset > size || bytes > size - offset) throw Damage{"something points outside of the file"};
        return data + offset;
    }
    template <class T> T value(uint64_t offset) const {
        T out;
        std::memcpy(&out, array(offset, sizeof out), sizeof out);
        return out;
    }
    bool holds(uint64_t pointer) const { return pointer >= base && pointer - base < size; }
    uint64_t follow(uint64_t pointer) const {
        if (!holds(pointer)) throw Damage{"something points outside of the file"};
        return pointer - base;
    }
    uint64_t next(uint64_t offset) const { return follow(value<uint64_t>(offset)); }  // the pointer at `offset`
    Vec3 vec(uint64_t offset) const {
        const Vec3 v = value<Vec3>(offset);
        if (!isFinite(v) || std::max({std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}) > kFarthest) throw Damage{"a number that cannot be"};
        return v;
    }
    std::string text(uint64_t offset) const {  // in small letters
        std::string out;
        for (; offset < size && data[offset] && out.size() < 256; ++offset) {
            const char c = static_cast<char>(data[offset]);
            out += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        }
        return out;
    }
};

template <class T> T load(const uint8_t* p) {
    T out;
    std::memcpy(&out, p, sizeof out);
    return out;
}

// ---------------------------------------------------------------- the drawable and what hangs on it
bool isDrawable(const Part& s, uint64_t at) {
    if (at > s.size || s.size - at < 0x70) return false;
    int lists = 0;
    for (int i = 0; i < 4; ++i)
        if (const uint64_t p = s.value<uint64_t>(at + 0x50 + 8 * i)) {
            if (!s.holds(p)) return false;
            ++lists;
        }
    const float radius = s.value<float>(at + 0x2C);
    return lists > 0 && radius > 0 && radius < 500;
}

void readBones(const Part& s, uint64_t skeleton, std::vector<Bone>& out) {
    const uint32_t count = s.value<uint16_t>(skeleton + 0x6C);
    if (count > kMostBones) throw Damage{"too many bones"};
    if (count == 0) return;
    const uint64_t bones = s.next(skeleton + 0x28), matrices = s.next(skeleton + 0x30);
    s.array(bones, uint64_t{count} * 0x50);
    s.array(matrices, uint64_t{count} * 0x40);
    out.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t bone = bones + uint64_t{i} * 0x50, matrix = matrices + uint64_t{i} * 0x40;
        const uint64_t name = s.value<uint64_t>(bone + 0x30);
        out[i].name = name ? s.text(s.follow(name)) : std::string();
        out[i].parent = s.value<int16_t>(bone + 0x46);
        // The matrix leads from the model to the bone: its rows are the turn of the bone in the model, and the place comes back through them.
        const Vec3 row[4] = {s.vec(matrix), s.vec(matrix + 0x10), s.vec(matrix + 0x20), s.vec(matrix + 0x30)};
        Frame& f = out[i].place;
        for (int r = 0; r < 3; ++r) f.turn[3 * r] = row[r].x, f.turn[3 * r + 1] = row[r].y, f.turn[3 * r + 2] = row[r].z;
        f.at = {-dot(row[3], row[0]), -dot(row[3], row[1]), -dot(row[3], row[2])};
    }
}

// Wheels and brake discs stand in the collision data as discs.
void readDiscs(const Part& s, std::vector<Disc>& out) {
    const uint64_t record = s.value<uint64_t>(0x10);
    if (!record) return;
    const uint64_t bound = s.value<uint64_t>(s.follow(record) + 0x20);
    if (!bound) return;
    const uint64_t compound = s.follow(bound);
    if (s.value<uint8_t>(compound + 0x10) != 6) return;
    const uint32_t count = s.value<uint16_t>(compound + 0x98);
    if (count == 0) return;
    const uint64_t children = s.next(compound + 0x70), frames = s.next(compound + 0x78);
    s.array(children, uint64_t{count} * 8);
    s.array(frames, uint64_t{count} * 64);
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t child = s.value<uint64_t>(children + uint64_t{i} * 8);
        if (!child || s.value<uint8_t>(s.follow(child) + 0x10) != 8) continue;
        const Disc d{s.vec(frames + uint64_t{i} * 64 + 48), s.value<float>(s.follow(child) + 0x14), s.value<float>(s.follow(child) + 0x2C)};
        if (!(d.radius > 0 && d.radius < 100 && d.half > 0 && d.half < 100)) throw Damage{"a wheel that cannot be"};
        if (out.size() == kMostDiscs) throw Damage{"too many wheels"};
        out.push_back(d);
    }
}

// ---------------------------------------------------------------- vertices
struct Slot { const uint8_t* data; uint32_t size, format; };

// Where the values of slot i of this vertex buffer lie; data null when the slot is absent.
Slot slotOf(const Part& s, const Part& g, uint64_t declaration, uint64_t buffer, int i, uint32_t vertices) {
    const uint32_t size = s.value<uint8_t>(declaration + 0xD0 + i);
    if (!size) return {nullptr, 0, 0};
    return {g.array(buffer + s.value<uint32_t>(declaration + 4 * i), uint64_t{vertices} * size), size, s.value<uint8_t>(declaration + 0x104 + i)};
}

// False: a way of packing that is not known; the geometry is left out.
bool readPlaces(const Part& g, uint64_t buffer, const Slot& slot, uint32_t vertices, std::vector<Vec3>& out) {
    out.resize(vertices);
    float most = 0;
    if (slot.size == 12 && slot.format == 0x06) {
        for (uint32_t v = 0; v < vertices; ++v) {
            const Vec3 p = out[v] = load<Vec3>(slot.data + size_t{v} * 12);
            if (!isFinite(p)) throw Damage{"a number that cannot be"};
            most = std::max({most, std::fabs(p.x), std::fabs(p.y), std::fabs(p.z)});
        }
    } else if (slot.size == 8 && slot.format == 0x10) {
        const Vec3 offset = g.vec(buffer + 0x60), scale = g.vec(buffer + 0x70);
        const uint32_t order = g.value<uint32_t>(buffer + 0x6C);
        if (order > 2) return false;
        for (uint32_t v = 0; v < vertices; ++v) {
            const uint8_t* b = slot.data + size_t{v} * 8;
            const float q0 = offset.x + static_cast<float>((b[2] | b[3] << 8) * 256 + b[0]) * scale.x;
            const float q1 = offset.y + static_cast<float>((b[4] | b[5] << 8) * 256 + b[1]) * scale.y;
            const float q2 = offset.z + static_cast<float>(b[6] | b[7] << 8) * scale.z;
            out[v] = order == 2 ? Vec3{q0, q1, q2} : order == 1 ? Vec3{q1, q2, q0} : Vec3{q2, q1, q0};
            most = std::max({most, std::fabs(q0), std::fabs(q1), std::fabs(q2)});
        }
    } else {
        return false;
    }
    if (most > kFarthest) throw Damage{"a number that cannot be"};
    return true;
}

Vec3 unpackNormal(uint32_t w) {
    if (!(w >> 31)) return {};
    float x = static_cast<float>(w & 1023) / 511.5f - 1, y = static_cast<float>((w >> 10) & 1023) / 511.5f - 1;
    const float z = 1 - std::fabs(x) - std::fabs(y);
    if (z < 0) {  // the lower half is folded over the edges of the upper one
        const float was = x;
        x = std::copysign(1 - std::fabs(y), x);
        y = std::copysign(1 - std::fabs(was), y);
    }
    return unit({x, y, z});
}

void readBoneNumbers(const Slot& numbers, const Slot& weights, uint32_t vertices, std::vector<uint16_t>& out) {
    const uint32_t wide = numbers.size == 1 && numbers.format == 0x3E ? 1 : numbers.size == 2 && numbers.format == 0x39 ? 2 : 0;
    const uint32_t four = numbers.size == 4 && numbers.format == 0x1E ? 1 : numbers.size == 8 && numbers.format == 0x0C ? 2 : numbers.size == 16 && numbers.format == 0x03 ? 4 : 0;
    if (!numbers.data || (!wide && !four)) return;
    const uint32_t each = wide ? wide : four;
    for (uint32_t v = 0; v < vertices; ++v) {
        const uint8_t* n = numbers.data + size_t{v} * numbers.size;
        if (four && weights.size == 4) {
            const uint8_t* w = weights.data + size_t{v} * 4;
            n += each * (std::max_element(w, w + 4) - w);
        }
        const uint32_t bone = each == 1 ? *n : each == 2 ? load<uint16_t>(n) : load<uint32_t>(n);
        out[v] = bone < kNoBone ? static_cast<uint16_t>(bone) : kNoBone;
    }
}

// ---------------------------------------------------------------- triangles
// Groups of up to 128 references; a triangle names its group and three places in it.
void readTriangles(const Part& g, uint64_t at, size_t vertices, size_t most, std::vector<uint32_t>& out) {
    const uint32_t groups = g.value<uint16_t>(at), triangles = g.value<uint32_t>(at + 4), references = g.value<uint32_t>(at + 8);
    if (triangles > most) throw Damage{"too many triangles"};
    const uint8_t* record = g.array(at + 12, uint64_t{groups} * 16);
    const uint8_t* triangle = g.array(at + 12 + uint64_t{groups} * 16, uint64_t{triangles} * 4);
    const uint8_t* reference = g.array(at + 12 + uint64_t{groups} * 16 + uint64_t{triangles} * 4, uint64_t{references} * 2);
    std::vector<uint32_t> first(groups);
    uint32_t before = 0, more = 0;
    for (uint32_t i = 0; i < groups; ++i) {
        const uint32_t low = load<uint16_t>(record + size_t{i} * 16 + 4);
        if (low < before) more += 65536;  // the field has 16 bits and starts again
        before = low;
        first[i] = low + more;
    }
    out.resize(size_t{triangles} * 3);
    for (uint32_t t = 0; t < triangles; ++t) {
        const uint32_t w = load<uint32_t>(triangle + size_t{t} * 4), group = w >> 21;
        if (group >= groups) throw Damage{"a triangle without a group"};
        for (int k = 0; k < 3; ++k) {
            const uint32_t place = first[group] + ((w >> (7 * k)) & 127);
            if (place >= references) throw Damage{"a triangle outside of its group"};
            const uint32_t vertex = load<uint16_t>(reference + size_t{place} * 2);
            if (vertex >= vertices) throw Damage{"a triangle without its vertex"};
            out[size_t{t} * 3 + k] = vertex;
        }
    }
}

void readGeometries(const Part& s, const Part& g, uint64_t drawable, std::vector<Geometry>& out, const Stop& stop) {
    uint64_t list = 0;
    for (int i = 0; i < 4 && !list; ++i) list = s.value<uint64_t>(drawable + 0x50 + 8 * i);  // the first list is the finest
    list = s.follow(list);
    const uint32_t models = s.value<uint16_t>(list + 8);
    if (!models) return;
    const uint64_t modelTable = s.next(list);
    s.array(modelTable, uint64_t{models} * 8);

    uint64_t shaders = 0;
    uint32_t shaderCount = 0;
    if (const uint64_t group = s.value<uint64_t>(drawable + 0x10)) {
        shaderCount = s.value<uint16_t>(s.follow(group) + 0x18);
        if (shaderCount) shaders = s.next(s.follow(group) + 0x10), s.array(shaders, uint64_t{shaderCount} * 8);
    }
    size_t seen = 0, vertexSum = 0, triangleSum = 0;
    for (uint32_t m = 0; m < models; ++m) {
        const uint64_t model = s.next(modelTable + uint64_t{m} * 8);
        const uint32_t count = s.value<uint16_t>(model + 0x10);
        if (!count) continue;
        if ((seen += count) > kMostGeometries) throw Damage{"too many geometries"};
        const uint64_t table = s.next(model + 8), numbers = s.next(model + 0x20);
        s.array(table, uint64_t{count} * 8);
        s.array(numbers, uint64_t{count} * 2);
        for (uint32_t i = 0; i < count; ++i) {
            if (stop && stop()) throw Interrupted{};
            const uint64_t geometry = s.next(table + uint64_t{i} * 8);
            const uint64_t vertexBuffer = s.next(geometry + 8), triangleBuffer = s.next(s.next(geometry + 0x40));
            const uint64_t declaration = s.next(vertexBuffer + 0x40), data = g.follow(s.value<uint64_t>(vertexBuffer + 0x18));
            const uint32_t vertices = s.value<uint32_t>(declaration + 0x138) >> 10;
            if (vertices > kMostVertices - vertexSum) throw Damage{"too many vertices"};
            vertexSum += vertices;
            const auto slot = [&](int k) { return slotOf(s, g, declaration, data, k, vertices); };

            Geometry one;
            if (!vertices || !readPlaces(g, data, slot(0), vertices, one.at)) continue;
            readTriangles(g, g.follow(s.value<uint64_t>(triangleBuffer + 0x18)), vertices, kMostTriangles - triangleSum, one.index);
            triangleSum += one.index.size() / 3;
            if (one.index.empty()) continue;
            const uint32_t shader = s.value<uint16_t>(numbers + uint64_t{i} * 2);
            if (shader >= shaderCount) throw Damage{"a geometry without its shader"};
            one.shader = s.value<uint32_t>(s.next(shaders + uint64_t{shader} * 8));
            one.normal.resize(vertices);
            if (const Slot n = slot(4); n.size == 4 && n.format == 0x29)
                for (uint32_t v = 0; v < vertices; ++v) one.normal[v] = unpackNormal(load<uint32_t>(n.data + size_t{v} * 4));
            one.bone.assign(vertices, kNoBone);
            readBoneNumbers(slot(20), slot(16), vertices, one.bone);
            one.part.assign(vertices, 0);
            one.zone.assign(vertices, 0);
            if (const Slot c = slot(24); c.size == 4)
                for (uint32_t v = 0; v < vertices; ++v) one.part[v] = c.data[size_t{v} * 4 + 3], one.zone[v] = c.data[size_t{v} * 4 + 1] >> 2 & 7;
            out.push_back(std::move(one));
        }
    }
}

}  // namespace

bool readDrawable(const uint8_t* system, size_t systemBytes, const uint8_t* graphics, size_t graphicsBytes, bool withGeometry, Drawable& out, const Stop& stop, std::string& why) {
    out = {};
    why.clear();
    const Part s{system, systemBytes, kSystemBase}, g{graphics, graphicsBytes, kGraphicsBase};
    try {
        uint64_t drawable = 0;
        if (!isDrawable(s, 0)) {  // a fragment (vehicles, many weapon parts): the drawable hangs on it, and so do the discs
            const uint64_t behind = s.value<uint64_t>(0x18);
            if (!s.holds(behind) || !isDrawable(s, behind - kSystemBase)) throw Damage{"no model in it"};
            drawable = behind - kSystemBase;
            readDiscs(s, out.discs);
        }
        out.least = s.vec(drawable + 0x30);
        out.most = s.vec(drawable + 0x40);
        if (const uint64_t skeleton = s.value<uint64_t>(drawable + 0x18)) readBones(s, s.follow(skeleton), out.bones);
        if (withGeometry) readGeometries(s, g, drawable, out.geometries, stop);
        return true;
    } catch (const Damage& d) {
        why = d.what;
    } catch (const Interrupted&) {
    }
    out = {};
    return false;
}

}  // namespace studio
