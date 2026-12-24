#include "assemble.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <new>

#include "looks.h"

namespace studio {
namespace {

// Tyres without a model of their own (rails) have these measures: radius and half width that rims are made for.
constexpr float kRimRadius = 0.5f, kRimHalfWidth = 0.25f;

bool enough(const Stop& stop) { return stop && stop(); }

// Takes the geometries over and gives the number of the first.
int take(Assembled& out, Drawable& from) {
    const int first = static_cast<int>(out.geometries.size());
    for (Geometry& g : from.geometries) out.geometries.push_back(std::move(g));
    return first;
}

void place(Assembled& out, int first, int end, const Frame& frame) {
    for (int g = first; g < end; ++g) out.placed.push_back({g, frame});
}

// Only vertices that triangles use count: the box that a file states can be stale.
void measure(Assembled& out, const Stop& stop) {
    constexpr float kFar = std::numeric_limits<float>::infinity();
    Vec3 least{kFar, kFar, kFar}, most = -least;
    std::vector<uint8_t> used;
    for (const Placed& p : out.placed) {
        if (enough(stop)) return;
        const Geometry& g = out.geometries[p.geometry];
        used.assign(g.at.size(), 0);
        for (const uint32_t i : g.index) used[i] = 1;
        for (size_t v = 0; v < used.size(); ++v)
            if (used[v]) {
                const Vec3 point = apply(p.frame, g.at[v]);
                least = lesser(least, point), most = greater(most, point);
            }
    }
    if (least.x > most.x) least = most = {};  // nothing at all: no size, at the origin
    out.least = least, out.most = most;
}

// wheel_ + l or r + f, r or m and one digit. The game has more bones that begin like that.
bool isHub(const std::string& name) {
    if (name.compare(0, 6, "wheel_") != 0 || name.size() < 8 || (name[6] != 'l' && name[6] != 'r')) return false;
    if (name[7] == 'm') return name.size() == 9 && name[8] >= '0' && name[8] <= '9';
    return (name[7] == 'f' || name[7] == 'r') && name.size() == 8;
}

// The largest disc round the hub; the smaller one there is the brake.
const Disc* discAt(const std::vector<Disc>& discs, Vec3 hub) {
    const Disc* best = nullptr;
    for (const Disc& d : discs) {
        const Vec3 off = d.centre - hub;
        if (std::fabs(off.x) < 0.35f && off.y * off.y + off.z * off.z < 0.02f && (!best || d.radius > best->radius)) best = &d;
    }
    return best;
}

// The turn that brings the axis `longest` to the right (+x) and `thin` into the depth (y). Never a mirror: a mirrored weapon has its bolt on the wrong side.
Frame lyingFrame(int longest, int thin) {
    const int third = 3 - longest - thin;
    const auto axis = [](int a, float s) { return Vec3{a == 0 ? s : 0, a == 1 ? s : 0, a == 2 ? s : 0}; };
    const Vec3 right = axis(longest, 1), up = axis(third, longest == 2 && third == 0 ? -1.0f : 1.0f), depth = cross(up, right);
    return {{right.x, right.y, right.z, depth.x, depth.y, depth.z, up.x, up.y, up.z}, {}};
}

void layDown(Assembled& out, bool single, const Stop& stop) {
    const Vec3 e = out.most - out.least;
    const float size[3] = {e.x, e.y, e.z};
    int longest = 0, thin = 1;
    if (single) {
        if (size[1] > 1.15f * size[longest]) longest = 1;
        if (size[2] > 1.15f * size[longest]) longest = 2;
        thin = longest == 1 ? 0 : 1;
        const int third = 3 - longest - thin;
        if (size[third] < 0.6f * size[thin]) thin = third;
    } else {
        if (!(size[2] > 1.5f * std::max(size[0], size[1]))) return;
        longest = 2;
        thin = size[0] < size[1] ? 0 : 1;
    }
    const Frame turn = lyingFrame(longest, thin);
    for (Placed& p : out.placed) p.frame = chain(turn, p.frame);
    measure(out, stop);
}

struct Socket { std::string name; Frame frame; };

void openSockets(std::vector<Socket>& sockets, const std::vector<Bone>& bones, const Frame& frame) {
    for (const Bone& b : bones) {
        if (b.name.compare(0, 4, "wap_") != 0) continue;
        std::string name = b.name.substr(4);
        if (std::none_of(sockets.begin(), sockets.end(), [&](const Socket& s) { return s.name == name; })) sockets.push_back({std::move(name), chain(frame, b.place)});
    }
}

bool read(const Archives& archives, const Index& index, int file, Drawable& out, const Stop& stop, std::string& why) {
    if (file < 0 || file >= index.fileCount) { why = "nothing in the index"; return false; }
    Bytes bytes;
    return readResource(archives, index.files[file], bytes, stop, why) && readDrawable(bytes.structures(), bytes.system, bytes.buffers(), bytes.graphics, true, out, stop, why);
}

}  // namespace

Assembled assembleVehicle(Drawable body, Drawable* bed, Drawable* rim, Drawable* tyre, const Stop& stop) {
    Assembled out;
    const bool guards = lensesAreGuards(body);
    for (const Geometry& g : body.geometries) {
        if (enough(stop)) return out;
        out.look.push_back(bodyLooks(g, body.bones, guards));
    }
    take(out, body);
    place(out, 0, static_cast<int>(out.geometries.size()), {});
    if (bed) {
        Frame frame;
        for (const Bone& b : body.bones)
            if (b.name == "mod_bed_attach") { frame = b.place; break; }
        for (const Geometry& g : bed->geometries) out.look.push_back(bodyLooks(g, bed->bones, false));
        const int first = take(out, *bed);
        place(out, first, static_cast<int>(out.geometries.size()), frame);
    }

    const int wheelFirst = static_cast<int>(out.geometries.size());
    for (Drawable* part : {rim, tyre})
        if (part) {
            for (const Geometry& g : part->geometries) out.look.push_back(evenLook(g, part == rim ? kRim : kTyre));
            take(out, *part);
        }
    const int wheelEnd = static_cast<int>(out.geometries.size());
    // Wheels are modelled for the left side and in one size; the hub's disc says how large this one is.
    const float radius = tyre && tyre->most.y > 0.01f ? tyre->most.y : kRimRadius, half = tyre && tyre->most.x > 0.01f ? tyre->most.x : kRimHalfWidth;
    for (const Bone& hub : body.bones) {
        if (wheelEnd == wheelFirst || !isHub(hub.name)) continue;
        const Disc* disc = discAt(body.discs, hub.place.at);
        if (!disc) continue;
        const float across = disc->radius / radius, along = disc->half / half;
        const float side = hub.name[6] == 'r' && std::fabs(hub.place.at.x) >= 0.05f ? -1.0f : 1.0f;  // half round about the upright axis; not on a motorbike
        place(out, wheelFirst, wheelEnd, {{along * side, 0, 0, 0, across * side, 0, 0, 0, across}, disc->centre});
        ++out.wheels;
    }
    measure(out, stop);
    return out;
}

Assembled assembleItem(std::vector<ItemPart> parts, const Stop& stop) {
    Assembled out;
    if (parts.empty()) return out;
    std::vector<Socket> sockets;
    openSockets(sockets, parts[0].drawable.bones, {});
    const auto add = [&](ItemPart& p, const Frame& frame) {
        const uint8_t look = static_cast<uint8_t>(kItemPlain + std::min<int>(p.tone, 3));
        for (const Geometry& g : p.drawable.geometries) out.look.push_back(evenLook(g, look));
        const int first = take(out, p.drawable);
        place(out, first, static_cast<int>(out.geometries.size()), frame);
    };
    for (size_t i = 1; i < parts.size(); ++i) {
        const std::vector<Bone>& bones = parts[i].drawable.bones;
        const Socket* socket = nullptr;
        const auto plug = std::find_if(bones.begin(), bones.end(), [&](const Bone& b) {
            if (b.name.compare(0, 4, "aap_") != 0) return false;
            const auto fits = std::find_if(sockets.begin(), sockets.end(), [&](const Socket& s) { return b.name.compare(4, std::string::npos, s.name) == 0; });
            if (fits != sockets.end()) socket = &*fits;
            return socket != nullptr;
        });
        if (plug == bones.end()) continue;
        const Frame frame = chain(socket->frame, back(plug->place));
        openSockets(sockets, bones, frame);
        add(parts[i], frame);
        ++out.parts;
    }
    const bool alone = out.parts == 0;
    if (alone) add(parts[0], {});  // else the root's own geometry is a crude copy of the whole thing
    ++out.parts;
    measure(out, stop);
    layDown(out, alone, stop);
    return out;
}

bool loadModel(const Archives& archives, const Index& index, int model, Helpers& crew, Assembled& out, const Stop& stop, std::string& why) {
    why.clear();
    Cut cut(stop);
    const Stop cutOff = std::ref(cut);
    if (model < 0 || model >= modelCount(index)) { why = "not in the index"; return false; }
    if (model >= index.vehicleCount) {
        const ItemRow& item = index.items[model - index.vehicleCount];
        std::vector<ItemPart> parts;
        for (int i = 0; i < item.count; ++i) {
            const PartRow& row = index.parts[item.first + i];
            ItemPart part{{}, row.tone};
            std::string what;
            if (read(archives, index, row.file, part.drawable, cutOff, what)) parts.push_back(std::move(part));
            else if (cut()) return false;  // else the part would be missing for good
            else if (i == 0) { why = std::move(what); return false; }  // without the root nothing has its place; any other part can be missing
        }
        out = assembleItem(std::move(parts), cutOff);
    } else {
        const VehicleRow& v = index.vehicles[model];
        const int files[4] = {v.body, v.bed, v.rim, v.tyre};
        Drawable part[4];
        bool good[4] = {};
        std::string what[4];
        crew.share(4, [&](int i, int) { good[i] = files[i] >= 0 && read(archives, index, files[i], part[i], cutOff, what[i]); });
        if (cut()) return false;  // as above
        if (files[0] < 0) what[0] = "nothing in the index";
        if (!good[0]) { why = what[0]; return false; }  // a bed or a wheel that cannot be read is left out
        out = assembleVehicle(std::move(part[0]), good[1] ? &part[1] : nullptr, good[2] ? &part[2] : nullptr, good[3] ? &part[3] : nullptr, cutOff);
    }
    if (cut()) return false;
    if (out.placed.empty()) { why = "it has no triangles"; return false; }
    return true;
}

}  // namespace studio
