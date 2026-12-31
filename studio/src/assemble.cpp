#include "assemble.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <new>

#include "../../menu/text_core.h"
#include "looks.h"

namespace studio {

uint32_t boneHash(const std::string& name) { return textcore::nameHash(name); }

namespace {

// Tyres without a model of their own (rails) have these measures: radius and half width that rims are made for.
constexpr float kRimRadius = 0.5f, kRimHalfWidth = 0.25f;

bool enough(const Stop& stop) { return stop && stop(); }

// Adds the geometries and gives the number of the first.
int take(Assembled& out, const Drawable& from) {
    const int first = static_cast<int>(out.geometries.size());
    for (const Geometry& g : from.geometries) out.geometries.add(g);
    return first;
}
const Drawable& own(Assembled& out, Drawable& d) {
    if (!out.owned) out.owned = std::make_shared<Kept>();
    return out.owned->put(out.owned->count(), std::move(d));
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
        const std::vector<uint8_t>& look = out.look[p.geometry];
        for (size_t i = 0; i < g.index.size(); ++i) used[g.index[i]] |= look[i / 3] != kGone;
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

struct Socket { uint32_t name; Frame frame; };

void openSockets(std::vector<Socket>& sockets, const std::vector<Bone>& bones, const Frame& frame) {
    for (const Bone& b : bones) sockets.push_back({boneHash(b.name), chain(frame, b.place)});
}

bool read(const Archives& archives, const FileRow& row, uint64_t key, Drawable& out, const Stop& stop, std::string& why) {
    Bytes bytes;
    return readResource(archives, row, bytes, stop, why, key) && readDrawable(bytes.structures(), bytes.system, bytes.buffers(), bytes.graphics, true, out, stop, why);
}
bool read(const Archives& archives, const Index& index, int file, Drawable& out, const Stop& stop, std::string& why) {
    if (file < 0 || file >= index.fileCount) { why = "nothing in the index"; return false; }
    return read(archives, index.files[file], 0, out, stop, why);
}

// The looks of the eight zones; colours that are there already are used again. False: this part has no colours of its own.
bool zoneLooks(Assembled& out, const uint32_t* zone, uint8_t (&looks)[8]) {
    if (!zone || std::all_of(zone, zone + 8, [](uint32_t c) { return c == 0; })) return false;
    for (int z = 0; z < 8; ++z) {
        const Surface s{zone[z] & 0xFFFFFF, static_cast<float>(zone[z] >> 28) / 15, static_cast<float>(zone[z] >> 24 & 15) / 15, 1};
        size_t at = 0;
        while (at < out.own.size() && (out.own[at].colour != s.colour || out.own[at].gloss != s.gloss || out.own[at].metal != s.metal)) ++at;
        looks[z] = at < static_cast<size_t>(kMostOwn) ? static_cast<uint8_t>(kLookCount + at) : static_cast<uint8_t>(kItemDark);
        if (at == out.own.size() && at < static_cast<size_t>(kMostOwn)) out.own.push_back(s);
    }
    return true;
}

bool among(const std::vector<uint32_t>& hashes, uint32_t h) { return std::find(hashes.begin(), hashes.end(), h) != hashes.end(); }

size_t bytesOf(const Drawable& d) {
    size_t n = sizeof d + d.bones.size() * 96;
    for (const Geometry& g : d.geometries) n += g.at.size() * (2 * sizeof(Vec3) + 5) + g.index.size() * 4;
    return n;
}

void vehicleOf(Assembled& out, const Drawable& body, const Drawable* bed, const Drawable* rim, const Drawable* tyre, const Stop& stop, const Changes* changes) {
    const bool guards = lensesAreGuards(body);
    for (const Geometry& g : body.geometries) {
        if (enough(stop)) return;
        out.look.push_back(bodyLooks(g, body.bones, guards));
    }
    take(out, body);
    std::vector<uint32_t> names;
    if (changes) {
        for (const Bone& b : body.bones) {
            const uint32_t h = boneHash(b.name);
            names.push_back(h);
        }
        for (size_t k = 0; k < body.geometries.size() && !changes->hidden.empty(); ++k) {
            if (enough(stop)) return;
            const Geometry& g = body.geometries[k];
            for (size_t t = 0; t < out.look[k].size(); ++t)
                if (const uint16_t bone = g.bone[g.index[3 * t]]; bone < names.size() && among(changes->hidden, names[bone])) out.look[k][t] = kGone;
        }
    }
    const auto part = [&out](const Drawable& d, const Frame& frame) {
        for (const Geometry& g : d.geometries) out.look.push_back(bodyLooks(g, d.bones, false));
        const int first = take(out, d);
        place(out, first, static_cast<int>(out.geometries.size()), frame);
    };
    place(out, 0, static_cast<int>(out.geometries.size()), {});
    if (bed) {
        Frame frame;
        for (const Bone& b : body.bones)
            if (b.name == "mod_bed_attach") { frame = b.place; break; }
        part(*bed, frame);
    }
    if (changes)
        for (const Lent& p : changes->parts) {
            if (enough(stop)) return;
            const size_t at = static_cast<size_t>(std::find(names.begin(), names.end(), p.bone) - names.begin());
            if (p.bone && at == names.size()) continue;
            part(*p.drawable, p.bone ? body.bones[at].place : Frame{});
            ++out.parts;
        }

    // Wheels are modelled for the left side and in one size; the hub's disc says how large this one is.
    struct Wheel { int first, end; float radius, half; };
    uint8_t rimLook[8] = {kRim};
    if (changes) {
        const uint32_t c = changes->rimColour, all[8] = {c, c, c, c, c, c, c, c};
        zoneLooks(out, all, rimLook);
    }
    const auto wheelOf = [&](const Drawable* rims, const Drawable* tyres) {
        Wheel w{static_cast<int>(out.geometries.size()), 0, kRimRadius, kRimHalfWidth};
        if (tyres && tyres->most.y > 0.01f) w.radius = tyres->most.y;
        if (tyres && tyres->most.x > 0.01f) w.half = tyres->most.x;
        for (const Drawable* d : {rims, tyres})
            if (d) {
                for (const Geometry& g : d->geometries) out.look.push_back(evenLook(g, d == rims ? rimLook[0] : static_cast<uint8_t>(kTyre)));
                take(out, *d);
            }
        w.end = static_cast<int>(out.geometries.size());
        return w;
    };
    const Wheel front = wheelOf(rim, tyre), rear = changes && changes->rimRear && changes->tyreRear ? wheelOf(changes->rimRear, changes->tyreRear) : front;
    for (const Bone& hub : body.bones) {
        if (!isHub(hub.name) || (changes && among(changes->hidden, boneHash(hub.name)))) continue;
        const Wheel& w = hub.name[7] != 'f' ? rear : front;
        const Disc* disc = discAt(body.discs, hub.place.at);
        if (!disc || w.end == w.first) continue;
        const float across = disc->radius / w.radius, along = disc->half / w.half;
        const float side = hub.name[6] == 'r' && std::fabs(hub.place.at.x) >= 0.05f ? -1.0f : 1.0f;  // half round about the upright axis; not on a motorbike
        place(out, w.first, w.end, {{along * side, 0, 0, 0, across * side, 0, 0, 0, across}, disc->centre});
        ++out.wheels;
    }
    measure(out, stop);
}

void itemOf(Assembled& out, const std::vector<Lent>& parts, const Stop& stop) {
    if (parts.empty()) return;
    std::vector<Socket> sockets;
    openSockets(sockets, parts[0].drawable->bones, {});
    const auto add = [&](const Lent& p, const Frame& frame) {
        const uint8_t look = static_cast<uint8_t>(kItemPlain + std::min<int>(p.tone, 3));
        uint8_t looks[8];
        const bool zones = zoneLooks(out, p.zone, looks);
        for (const Geometry& g : p.drawable->geometries) out.look.push_back(zones ? zoneLook(g, looks) : evenLook(g, look));
        const int first = take(out, *p.drawable);
        place(out, first, static_cast<int>(out.geometries.size()), frame);
    };
    const auto goesOn = [&](const Lent& p, const Bone* plug, uint32_t bone) {
        for (const Socket& s : sockets) {
            if (s.name != bone) continue;
            const Frame frame = plug ? chain(s.frame, back(plug->place)) : s.frame;
            openSockets(sockets, p.drawable->bones, frame);
            add(p, frame);
            ++out.parts;
            return true;
        }
        return false;
    };
    std::string name;
    const auto fits = [&](const Lent& p, bool byName) {  // puts it on when its socket is there
        const Bone* first = nullptr;
        for (const Bone& plug : p.drawable->bones) {
            if (plug.name.compare(0, 4, "aap_") != 0) continue;
            if (!first) first = &plug;
            name = plug.name, name[0] = 'w';
            if ((byName || !p.bone) && goesOn(p, &plug, boneHash(name))) return true;
        }
        return p.bone && !byName && goesOn(p, first, p.bone);
    };
    std::vector<uint8_t> done(parts.size());
    for (int quiet = 0; quiet < 2 && !enough(stop);) {  // until a round places nothing more; then those whose bone is nowhere may go by the name of their plug
        const int before = out.parts;
        for (size_t i = 1; i < parts.size(); ++i)
            if (!done[i] && fits(parts[i], quiet == 1)) done[i] = 1;
        quiet = out.parts != before ? 0 : quiet + 1;
    }
    for (size_t i = 1; i < parts.size(); ++i) {
        if (done[i]) continue;
        out.loose |= parts[i].bone != 0;
        for (const Bone& b : parts[i].drawable->bones) out.loose |= b.name.compare(0, 4, "aap_") == 0;
    }
    const bool alone = out.parts == 0;
    if (alone) add(parts[0], {});  // else the root's own geometry is a crude copy of the whole thing
    ++out.parts;
    measure(out, stop);
    layDown(out, alone, stop);
}

}  // namespace

Assembled assembleVehicle(Drawable body, Drawable* bed, Drawable* rim, Drawable* tyre, const Stop& stop, const Changes* changes) {
    Assembled out;
    const auto mine = [&out](Drawable* d) { return d ? &own(out, *d) : nullptr; };
    const Drawable *const b = mine(bed), *const r = mine(rim), *const t = mine(tyre);
    vehicleOf(out, own(out, body), b, r, t, stop, changes);
    return out;
}

Assembled assembleItem(std::vector<ItemPart> parts, const Stop& stop) {
    Assembled out;
    std::vector<Lent> lent;
    for (ItemPart& p : parts) lent.push_back({&own(out, p.drawable), p.bone, p.zone, p.tone});
    itemOf(out, lent, stop);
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

const Drawable* Kept::find(uint64_t key) {
    for (Row& r : rows_)
        if (r.key == key) return r.used = now_, r.drawable.get();
    return nullptr;
}
const Drawable& Kept::put(uint64_t key, Drawable&& drawable) {
    const size_t n = bytesOf(drawable);
    rows_.push_back({key, n, now_, std::make_unique<Drawable>(std::move(drawable))});
    bytes_ += n;
    return *rows_.back().drawable;
}
void Kept::tidy() { ++now_; }
void Kept::trim() {
    while (bytes_ > kMostKept) {
        const auto old = std::min_element(rows_.begin(), rows_.end(), [](const Row& a, const Row& b) { return a.used < b.used; });
        if (old == rows_.end() || old->used == now_) return;
        bytes_ -= old->bytes;
        rows_.erase(old);
    }
}

bool loadPieces(const Archives& archives, const Index& index, int model, const std::vector<VsPiece>& pieces, Kept& kept, Helpers& crew, Assembled& out, const Stop& stop, std::string& why) {
    why.clear();
    Cut cut(stop);
    const Stop cutOff = std::ref(cut);
    const bool vehicle = model >= 0 && model < index.vehicleCount;
    if (model >= modelCount(index) || (model < 0 && pieces.empty())) { why = "not in the index"; return false; }
    // every model once: the body, bed, rim and tyre of the index, then the pieces
    struct Job { FileRow row; uint64_t key; bool good; std::string why; Drawable read; };
    const std::unique_ptr<Job[]> jobs(new Job[pieces.size() + 4]);
    int count = 0;
    const auto want = [&](const FileRow& row, uint64_t key) {
        if (kept.find(key)) return;
        for (int i = 0; i < count; ++i)
            if (jobs[i].key == key) return;
        jobs[count].row = row, jobs[count++].key = key;
    };
    uint64_t use[6] = {}, hold = 0;  // body, bed, rim, tyre, and rim and tyre behind; hold: without this one there is nothing to show
    Changes changes;
    kept.tidy();
    if (vehicle) {
        const VehicleRow& v = index.vehicles[model];
        const int files[4] = {v.body, v.bed, v.rim, v.tyre};
        const uint32_t bedBone = boneHash("mod_bed_attach");
        bool swapped[4] = {};
        for (const VsPiece& p : pieces) swapped[1] |= p.kind == kVsBody && p.bone == bedBone, swapped[2] |= p.kind == kVsRim, swapped[3] |= p.kind == kVsTyre;
        for (int i = 0; i < 4; ++i)
            if (!swapped[i] && files[i] >= 0 && files[i] < index.fileCount) want(index.files[files[i]], use[i] = keyOf(index.files[files[i]].name));
        if (!use[0]) { why = "nothing in the index"; return false; }
        hold = use[0];
    } else {
        hold = pieces[0].key;
    }
    for (const VsPiece& p : pieces)
        if (p.kind != kVsHide) want({nullptr, p.archive, p.page, p.packed, p.system, p.graphics}, p.key);
    crew.share(count, [&](int i, int) { jobs[i].good = !cut() && read(archives, jobs[i].row, jobs[i].key, jobs[i].read, cutOff, jobs[i].why); });
    // what is whole stays, also when the rest was cut off: it is the same for the next request. What cannot be read is kept as nothing, else it would be tried again every time
    for (int i = 0; i < count; ++i) {
        Job& j = jobs[i];
        if (!j.good && j.why.empty()) continue;
        if (!j.good && j.key == hold) { why = std::move(j.why); return false; }
        if (!j.good) j.read = {};
        kept.put(j.key, std::move(j.read));
    }
    if (cut()) return false;
    kept.trim();

    out = {};
    const auto lent = [&](uint64_t key) { return key ? kept.find(key) : nullptr; };
    if (vehicle) {
        for (const VsPiece& p : pieces) {
            if (p.kind == kVsHide) changes.hidden.push_back(p.bone);
            else if (p.kind == kVsBody) changes.parts.push_back({lent(p.key), p.bone});
            else if (p.kind >= kVsRim && p.kind <= kVsTyreRear) use[p.kind - kVsRim + 2] = p.key;
            if (p.kind == kVsRim) changes.rimColour = p.zone[0];
        }
        if (use[4] || use[5]) {  // only one of the two may differ behind
            changes.rimRear = lent(use[4] ? use[4] : use[2]);
            changes.tyreRear = lent(use[5] ? use[5] : use[3]);
        }
        vehicleOf(out, *lent(use[0]), lent(use[1]), lent(use[2]), lent(use[3]), cutOff, &changes);
    } else {
        std::vector<Lent> parts;
        for (const uint8_t kind : {kVsRoot, kVsPart})
            for (const VsPiece& p : pieces)
                if (p.kind == kind) parts.push_back({lent(p.key), p.bone, p.zone, 3});
        itemOf(out, parts, cutOff);
    }
    if (cut()) return false;
    if (out.placed.empty()) { why = "it has no triangles"; return false; }
    return true;
}

}  // namespace studio
