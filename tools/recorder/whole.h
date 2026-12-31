#pragma once
// A film that is being made is written in pieces (a "fragmented" MP4): each second stands for itself, so a film whose program died is there up to its last
// second. Many programs like the ordinary kind better, with one table for all of it. This makes the ordinary kind out of the pieces, in place: the table is
// put behind them, then sixteen bytes turn all that was before it into one block of data. Nothing is copied and nothing is encoded again. A film that broke
// off is mended the same way. What the file says about itself is believed nowhere: each number is held against the size of the file.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace rec::whole {
using Bytes = std::vector<uint8_t>;
struct Broken {};  // thrown inside of here only
enum class Is { made, already, empty, broken, held };  // empty: not one whole piece in it; held: somebody has it open, or the disk does not take it

struct Part {  // some bytes of the file, read with care; numbers are written with the high byte first
    const uint8_t* at = nullptr;
    size_t left = 0;
    const uint8_t* take(size_t n) { if (n > left) throw Broken{}; const uint8_t* const p = at; at += n, left -= n; return p; }
    uint32_t u32() { const uint8_t* p = take(4); return uint32_t{p[0]} << 24 | uint32_t{p[1]} << 16 | uint32_t{p[2]} << 8 | p[3]; }
    uint64_t u64() { const uint64_t high = u32(); return high << 32 | u32(); }
    uint64_t either(bool wide) { return wide ? u64() : u32(); }
};
constexpr uint32_t name(const char (&s)[5]) { return uint32_t(uint8_t(s[0])) << 24 | uint32_t(uint8_t(s[1])) << 16 | uint32_t(uint8_t(s[2])) << 8 | uint8_t(s[3]); }
struct Box { uint32_t kind = 0; Part all, in; };
inline bool nextBox(Part& p, Box* b) {
    if (p.left < 8) return false;
    Part look = p;
    uint64_t size = look.u32();
    size_t head = 8;
    b->kind = look.u32();
    if (size == 1) size = look.u64(), head = 16;
    if (size == 0) size = p.left;
    if (size < head || size > p.left) throw Broken{};
    b->all = {p.at, size_t(size)}, b->in = {p.at + head, size_t(size) - head};
    p.take(size_t(size));
    return true;
}
inline Part child(Part p, uint32_t kind) { for (Box b; nextBox(p, &b);) if (b.kind == kind) return b.in; throw Broken{}; }

struct Out {
    Bytes b;
    void u32(uint64_t v) { for (int k = 24; k >= 0; k -= 8) b.push_back(uint8_t(v >> k)); }
    void u64(uint64_t v) { u32(v >> 32), u32(v & 0xFFFFFFFF); }
    void raw(Part p) { b.insert(b.end(), p.at, p.at + p.left); }
    size_t open(uint32_t kind) { u32(0), u32(kind); return b.size() - 8; }
    void close(size_t at) { const uint64_t n = b.size() - at; for (int k = 0; k < 4; ++k) b[at + k] = uint8_t(n >> (24 - 8 * k)); }
    void set(size_t at, uint64_t v, bool wide) { for (int k = 0, n = wide ? 8 : 4; k < n; ++k) b[at + k] = uint8_t(v >> 8 * (n - 1 - k)); }
};

struct Sample { uint32_t size, lasts; int32_t shift; bool key; };
struct Chunk { uint64_t at; uint32_t count; };
struct Track {
    uint32_t id = 0, lasts = 0, size = 0, flags = 0;  // what counts when a piece says nothing
    Part trak;
    bool video = false;
    std::vector<Sample> samples;
    std::vector<Chunk> chunks;
    uint64_t length = 0;
};

class File {
public:
    explicit File(const std::filesystem::path& p) : h_(CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {
        LARGE_INTEGER n{};
        if (good() && GetFileSizeEx(h_, &n)) size = uint64_t(n.QuadPart);
    }
    ~File() { if (good()) CloseHandle(h_); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    bool good() const { return h_ != INVALID_HANDLE_VALUE; }
    Bytes read(uint64_t at, uint64_t n) {
        if (at > size || n > size - at || n > 256u << 20) throw Broken{};
        Bytes out(static_cast<size_t>(n));
        DWORD got = 0;
        if (!go(at) || !ReadFile(h_, out.data(), DWORD(n), &got, nullptr) || got != n) throw Broken{};
        return out;
    }
    bool write(uint64_t at, const uint8_t* b, size_t n) {
        DWORD put = 0;
        return n < 1u << 30 && go(at) && WriteFile(h_, b, DWORD(n), &put, nullptr) && put == n && FlushFileBuffers(h_);
    }
    void cutAt(uint64_t at) { if (go(at)) SetEndOfFile(h_); }
    uint64_t size = 0;

private:
    bool go(uint64_t at) { LARGE_INTEGER to; to.QuadPart = LONGLONG(at); return SetFilePointerEx(h_, to, nullptr, FILE_BEGIN) != FALSE; }
    HANDLE h_;
};

// One piece: "moof" at AT, the samples of it lie before END. All or nothing: a piece that does not fit leaves the tracks as they were.
inline void piece(Part moof, uint64_t at, uint64_t end, std::vector<Track>& tracks) {
    std::vector<Track> more(tracks.size());
    std::vector<uint64_t> begins(tracks.size(), UINT64_MAX);
    uint64_t after = at;
    for (Box b; nextBox(moof, &b);) {
        if (b.kind != name("traf")) continue;
        Part head = child(b.in, name("tfhd"));
        const uint32_t says = head.u32() & 0xFFFFFF, id = head.u32();
        const auto which = std::find_if(tracks.begin(), tracks.end(), [&](const Track& t) { return t.id == id; });
        if (which == tracks.end()) throw Broken{};
        Track& to = more[size_t(which - tracks.begin())];
        const uint64_t base = says & 1 ? head.u64() : says & 0x20000 ? at : after;
        if (says & 2) head.u32();
        const uint32_t lasts = says & 8 ? head.u32() : which->lasts, size = says & 16 ? head.u32() : which->size, flags = says & 32 ? head.u32() : which->flags;
        uint64_t place = base;
        for (Box r; nextBox(b.in, &r);) {
            if (r.kind == name("tfdt")) { const bool wide = r.in.u32() >> 24 == 1; begins[size_t(which - tracks.begin())] = r.in.either(wide); }
            if (r.kind != name("trun")) continue;
            const uint32_t has = r.in.u32() & 0xFFFFFF, count = r.in.u32();
            if (has & 1) place = base + uint64_t(int64_t(int32_t(r.in.u32())));
            const uint32_t first = has & 4 ? r.in.u32() : 0;
            const size_t each = 4 * (size_t(!!(has & 0x100)) + !!(has & 0x200) + !!(has & 0x400) + !!(has & 0x800));
            if (count > 1'000'000 || each * count > r.in.left) throw Broken{};
            if (count) to.chunks.push_back({place, count});
            for (uint32_t i = 0; i < count; ++i) {
                Sample s{};
                s.lasts = has & 0x100 ? r.in.u32() : lasts, s.size = has & 0x200 ? r.in.u32() : size;
                const uint32_t f = has & 0x400 ? r.in.u32() : !i && has & 4 ? first : flags;
                s.shift = has & 0x800 ? int32_t(r.in.u32()) : 0, s.key = !(f & 0x10000);
                if (place > end || s.size > end - place) throw Broken{};
                place += s.size, to.samples.push_back(s);
            }
        }
        after = place;
    }
    for (size_t i = 0; i < tracks.size(); ++i) {
        Track& t = tracks[i];
        if (begins[i] != UINT64_MAX && !t.samples.empty() && begins[i] > t.length && begins[i] - t.length < 0x7FFFFFFF) t.samples.back().lasts += uint32_t(begins[i] - t.length), t.length = begins[i];
        for (const Sample& s : more[i].samples) t.length += s.lasts;
        t.samples.insert(t.samples.end(), more[i].samples.begin(), more[i].samples.end());
        t.chunks.insert(t.chunks.end(), more[i].chunks.begin(), more[i].chunks.end());
    }
}

inline void tables(Out& o, const Track& t, Part stsd) {
    const size_t stbl = o.open(name("stbl"));
    o.raw(stsd);
    // Runs of the same value, as "how many, which": the lengths, and how far a picture is shown from where it is decoded.
    const auto runs = [&](uint32_t kind, uint32_t version, const auto& value) {
        const size_t box = o.open(kind);
        o.u32(version << 24);
        const size_t count = o.b.size();
        uint32_t n = 0;
        o.u32(0);
        for (size_t i = 0; i < t.samples.size(); ++n) {
            size_t k = i;
            while (k < t.samples.size() && value(t.samples[k]) == value(t.samples[i])) ++k;
            o.u32(k - i), o.u32(uint32_t(value(t.samples[i]))), i = k;
        }
        o.set(count, n, false), o.close(box);
    };
    runs(name("stts"), 0, [](const Sample& s) { return s.lasts; });
    const auto [low, high] = std::minmax_element(t.samples.begin(), t.samples.end(), [](const Sample& a, const Sample& b) { return a.shift < b.shift; });
    if (low->shift || high->shift) runs(name("ctts"), low->shift < 0, [](const Sample& s) { return s.shift; });
    if (!std::all_of(t.samples.begin(), t.samples.end(), [](const Sample& s) { return s.key; })) {
        const size_t box = o.open(name("stss"));
        o.u32(0), o.u32(uint64_t(std::count_if(t.samples.begin(), t.samples.end(), [](const Sample& s) { return s.key; })));
        for (size_t i = 0; i < t.samples.size(); ++i) if (t.samples[i].key) o.u32(i + 1);
        o.close(box);
    }
    size_t box = o.open(name("stsc"));
    o.u32(0);
    const size_t count = o.b.size();
    uint32_t n = 0;
    o.u32(0);
    for (size_t i = 0; i < t.chunks.size(); ++i) if (!i || t.chunks[i].count != t.chunks[i - 1].count) o.u32(i + 1), o.u32(t.chunks[i].count), o.u32(1), ++n;
    o.set(count, n, false), o.close(box);
    box = o.open(name("stsz"));
    o.u32(0), o.u32(0), o.u32(t.samples.size());
    for (const Sample& s : t.samples) o.u32(s.size);
    o.close(box);
    const bool wide = std::any_of(t.chunks.begin(), t.chunks.end(), [](const Chunk& c) { return c.at > UINT32_MAX; });
    box = o.open(wide ? name("co64") : name("stco"));
    o.u32(0), o.u32(t.chunks.size());
    for (const Chunk& c : t.chunks) if (wide) o.u64(c.at); else o.u32(c.at);
    o.close(box), o.close(stbl);
}
// The head of a movie, a track or its media with its length set. TO: how many bytes stand before the length, in the short and in the long form.
inline void timed(Out& o, Part all, uint64_t length, size_t shortTo, size_t longTo) {
    const size_t at = o.b.size();
    if (all.left < 9) throw Broken{};
    const bool wide = all.at[8] == 1;
    if (all.left < 12 + (wide ? longTo + 8 : shortTo + 4)) throw Broken{};
    o.raw(all);
    o.set(at + 12 + (wide ? longTo : shortTo), wide ? length : std::min<uint64_t>(length, 0xFFFFFFFE), wide);
}
inline Bytes table(Part moov, const std::vector<Track>& tracks) {
    Out o;
    const size_t all = o.open(name("moov"));
    Part mvhd = child(moov, name("mvhd"));
    const bool longer = mvhd.u32() >> 24 == 1;
    mvhd.take(longer ? 16 : 8);
    const uint64_t scale = mvhd.u32();
    const auto scaleOf = [](const Track& t) {
        Part head = child(child(t.trak, name("mdia")), name("mdhd"));
        head.take(head.u32() >> 24 == 1 ? 16 : 8);
        return uint64_t{head.u32()};
    };
    if (!scale) throw Broken{};
    uint64_t whole = 0;
    std::vector<uint64_t> lasts;
    for (const Track& t : tracks) {
        const uint64_t own = scaleOf(t);
        if (!own || t.length > UINT64_MAX / scale) throw Broken{};
        lasts.push_back(t.length * scale / own), whole = std::max(whole, lasts.back());
    }
    for (Box b; nextBox(moov, &b);) if (b.kind == name("mvhd")) timed(o, b.all, whole, 12, 20);
    for (size_t i = 0; i < tracks.size(); ++i) {
        const Track& t = tracks[i];
        if (t.samples.empty()) continue;
        const size_t trak = o.open(name("trak"));
        Part in = t.trak;
        for (Box b; nextBox(in, &b);) {
            if (b.kind == name("tkhd")) {
                timed(o, b.all, lasts[i], 16, 24);
                int32_t first = t.samples.front().shift;  // pictures that are decoded before they are shown: the film begins with the first that is shown
                for (size_t k = 0; k < std::min<size_t>(t.samples.size(), 32); ++k) if (t.samples[k].key) { first = t.samples[k].shift; break; }
                if (first > 0) {
                    const size_t edts = o.open(name("edts")), elst = o.open(name("elst"));
                    o.u32(0), o.u32(1), o.u32(std::min<uint64_t>(lasts[i], UINT32_MAX)), o.u32(uint32_t(first)), o.u32(0x10000);
                    o.close(elst), o.close(edts);
                }
            } else if (b.kind == name("mdia")) {
                const size_t mdia = o.open(b.kind);
                for (Box m; nextBox(b.in, &m);) {
                    if (m.kind == name("mdhd")) timed(o, m.all, t.length, 12, 20);
                    else if (m.kind == name("minf")) {
                        const size_t minf = o.open(m.kind);
                        for (Box s; nextBox(m.in, &s);) {
                            if (s.kind != name("stbl")) { o.raw(s.all); continue; }
                            Part inside = s.in;
                            Box d;
                            while (nextBox(inside, &d)) if (d.kind == name("stsd")) break;
                            if (d.kind != name("stsd")) throw Broken{};
                            tables(o, t, d.all);
                        }
                        o.close(minf);
                    } else o.raw(m.all);
                }
                o.close(mdia);
            } else if (b.kind != name("edts")) o.raw(b.all);
        }
        o.close(trak);
    }
    o.close(all);
    return std::move(o.b);
}

struct Found { Is is = Is::broken; size_t pictures = 0; double seconds = 0; };
// Makes the ordinary film out of the pieces of FILE. It may break off at any moment: until the last sixteen bytes the pieces are as they were.
inline Found make(const std::filesystem::path& path) {
    File f(path);
    if (!f.good()) return {Is::held};
    Found found;
    try {
        Bytes moov;
        uint64_t moovAt = 0, end = 0;
        std::vector<Track> tracks;
        for (uint64_t at = 0; f.size - at >= 8;) {
            const Bytes head = f.read(at, std::min<uint64_t>(16, f.size - at));
            Part p{head.data(), head.size()};
            uint64_t size = p.u32();
            const uint32_t kind = p.u32();
            if (size == 1) size = p.u64();
            if (size < 8) break;                      // zeros: the disk never got the rest
            if (kind == name("moov") && moov.empty()) {
                if (size > f.size - at) break;
                moov = f.read(at, size), moovAt = at;
                Part in{moov.data(), moov.size()};
                Box all;
                nextBox(in, &all);
                bool pieces = false;
                for (Box b; nextBox(all.in, &b);) {
                    if (b.kind == name("mvex")) pieces = true;
                    if (b.kind != name("trak")) continue;
                    Track t;
                    t.trak = b.in;
                    Part tkhd = child(b.in, name("tkhd"));
                    tkhd.take(tkhd.u32() >> 24 == 1 ? 16 : 8), t.id = tkhd.u32();
                    Part hdlr = child(child(b.in, name("mdia")), name("hdlr"));
                    hdlr.take(8), t.video = hdlr.u32() == name("vide");
                    tracks.push_back(std::move(t));
                }
                if (!pieces) return {Is::already};
                in = {moov.data(), moov.size()}, nextBox(in, &all);
                for (Part mvex = child(all.in, name("mvex")); nextBox(mvex, &all);) {
                    if (all.kind != name("trex")) continue;
                    all.in.u32();
                    const uint32_t id = all.in.u32();
                    all.in.u32();
                    for (Track& t : tracks) if (t.id == id) { Part rest = all.in; t.lasts = rest.u32(), t.size = rest.u32(), t.flags = rest.u32(); }
                }
            } else if (kind == name("moof") && !moov.empty()) {
                if (size > f.size - at) break;
                const Bytes one = f.read(at, size);
                Part in{one.data(), one.size()};
                Box all;
                nextBox(in, &all);
                try { piece(all.in, at, f.size, tracks); } catch (const Broken&) { break; }  // it broke off in here: what was before stays
            }
            if (size > f.size - at) break;
            at += size, end = at;
        }
        if (moov.empty()) return {Is::empty};
        size_t pictures = 0;
        for (const Track& t : tracks) if (t.video) pictures += t.samples.size();
        if (!pictures) return {Is::empty};
        Part in{moov.data(), moov.size()};
        Box all;
        nextBox(in, &all);
        const Bytes says = table(all.in, tracks);
        (void)end;
        const uint64_t behind = f.size;
        if (!f.write(behind, says.data(), says.size())) return f.cutAt(behind), Found{Is::held};
        Out head;
        head.u32(1), head.u32(name("mdat")), head.u64(behind - moovAt);
        if (!f.write(moovAt, head.b.data(), head.b.size())) return {Is::held};
        found.is = Is::made, found.pictures = pictures;
        for (const Track& t : tracks) if (t.video) {
            Part mdhd = child(child(t.trak, name("mdia")), name("mdhd"));
            mdhd.take(mdhd.u32() >> 24 == 1 ? 16 : 8);
            found.seconds = double(t.length) / std::max(1u, mdhd.u32());
        }
        return found;
    } catch (const Broken&) { return {Is::broken}; } catch (const std::bad_alloc&) { return {Is::broken}; }
}
}  // namespace rec::whole
