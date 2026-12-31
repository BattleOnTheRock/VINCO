// The painter's way without Direct2D and DirectWrite, for systems that lack them: some Wine set-ups on Linux and on the Mac have a dxgi.dll
// that cannot carry Direct2D. Windows is asked for one thing only, the outlines of the letters (GDI); all pixels are made here.
//
// What a pixel becomes depends on the item and the pixel alone, never on the areas of a pass. So the rule of painter.h holds by itself.
// Letters are a little different from DirectWrite's: no kerning, the baseline on whole pixels.
//
// Only painter.cpp includes this file.
#pragma once
#include <windows.h>
#include <emmintrin.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "damage.h"

namespace vinco::plain {

struct Point { float x = 0, y = 0; };
struct Edge { Point from, to; };

// How much of each pixel an outline covers, row by row: the signed areas right of all edges, added up from the left.
class Cover {
public:
    // Rows top..bottom of the columns left..right. `each(y, cover)` gets one value 0..1 for each column.
    template <class Each>
    void rows(const std::vector<Edge>& edges, int left, int right, int top, int bottom, Each&& each) {
        if (right <= left) return;
        const float lowest = static_cast<float>(left), highest = static_cast<float>(right);
        sum_.resize(static_cast<size_t>(right - left) + 2);
        out_.resize(static_cast<size_t>(right - left));
        for (int y = top; y < bottom; ++y) {
            std::fill(sum_.begin(), sum_.end(), 0.f);
            const float up = static_cast<float>(y), down = up + 1.f;
            bool any = false;
            for (const Edge& e : edges) {
                const bool falls = e.from.y < e.to.y;
                const Point& a = falls ? e.from : e.to;
                const Point& b = falls ? e.to : e.from;
                const float y0 = std::max(a.y, up), y1 = std::min(b.y, down);
                if (y1 <= y0) continue;
                const float slope = (b.x - a.x) / (b.y - a.y);
                const float x0 = std::clamp(a.x + (y0 - a.y) * slope, lowest, highest) - lowest, x1 = std::clamp(a.x + (y1 - a.y) * slope, lowest, highest) - lowest;
                put(std::min(x0, x1), std::max(x0, x1), falls ? y1 - y0 : y0 - y1);
                any = true;
            }
            if (!any) continue;
            float all = 0;
            for (size_t i = 0; i < out_.size(); ++i) {
                all += sum_[i];
                const float cover = std::fabs(all);
                out_[i] = cover < 0.002f ? 0.f : std::min(cover, 1.f);
            }
            each(y, out_.data());
        }
    }

private:
    void put(float x0, float x1, float d) {
        const float first = std::floor(x0), last = std::ceil(x1);
        const size_t i = static_cast<size_t>(first), end = static_cast<size_t>(last);
        if (end <= i + 1) {
            const float right = d * ((x0 + x1) / 2.f - first);
            sum_[i] += d - right, sum_[i + 1] += right;
            return;
        }
        // The edge crosses several columns: the area right of it, column by column, as differences.
        const float width = x1 - x0;
        float before = 0;
        for (size_t c = i; c < end; ++c) {
            const float l = std::max(x0, static_cast<float>(c)), r = std::min(x1, static_cast<float>(c + 1));
            const float share = (r - l) / width, area = d * (((l - x0) / width) + share * (static_cast<float>(c + 1) - (l + r) / 2.f));
            // of column c: what was crossed before counts in full, this column's share from its middle on
            sum_[c] += area - before;
            before = area;
        }
        sum_[end] += d - before;
    }
    std::vector<float> sum_, out_;
};

inline uint32_t part(uint32_t v, uint32_t of255) {  // v * of255 / 255, rounded
    const uint32_t t = v * of255 + 128;
    return (t + (t >> 8)) >> 8;
}
inline void over(uint32_t& to, uint32_t b, uint32_t g, uint32_t r, uint32_t a) {  // colours multiplied by their alpha already
    const uint32_t rest = 255 - a, was = to;
    to = std::min(255u, b + part(was & 0xFF, rest)) | std::min(255u, g + part(was >> 8 & 0xFF, rest)) << 8 | std::min(255u, r + part(was >> 16 & 0xFF, rest)) << 16 |
         std::min(255u, a + part(was >> 24, rest)) << 24;
}
inline void overPixel(uint32_t& to, uint32_t bgra, uint32_t opacity) {
    if (opacity == 255 && bgra >> 24 == 255) to = bgra;
    else if (bgra) over(to, part(bgra & 0xFF, opacity), part(bgra >> 8 & 0xFF, opacity), part(bgra >> 16 & 0xFF, opacity), part(bgra >> 24, opacity));
}
inline void ink(uint32_t& to, uint32_t rgba, float cover) {
    const uint32_t a = part(rgba & 0xFF, static_cast<uint32_t>(cover * 255.f + 0.5f));
    if (a) over(to, part(rgba >> 8 & 0xFF, a), part(rgba >> 16 & 0xFF, a), part(rgba >> 24, a), a);
}

// The same as over() for a row of pixels and one colour, four at a time.
inline void fill(uint32_t* to, size_t count, uint32_t bgra) {
    if (bgra >> 24 == 255) return static_cast<void>(std::fill_n(to, count, bgra));
    const __m128i zero = _mm_setzero_si128(), add = _mm_set1_epi32(static_cast<int>(bgra)), rest = _mm_set1_epi16(static_cast<short>(255 - (bgra >> 24))), half = _mm_set1_epi16(128);
    const auto less = [&](__m128i v) {
        const __m128i t = _mm_add_epi16(_mm_mullo_epi16(v, rest), half);
        return _mm_srli_epi16(_mm_add_epi16(t, _mm_srli_epi16(t, 8)), 8);
    };
    for (; count >= 4; to += 4, count -= 4) {
        const __m128i was = _mm_loadu_si128(reinterpret_cast<const __m128i*>(to));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(to), _mm_adds_epu8(add, _mm_packus_epi16(less(_mm_unpacklo_epi8(was, zero)), less(_mm_unpackhi_epi8(was, zero)))));
    }
    for (; count; ++to, --count) over(*to, bgra & 0xFF, bgra >> 8 & 0xFF, bgra >> 16 & 0xFF, bgra >> 24);
}

struct Picture {  // BGRA, colours multiplied by their alpha
    int w = 0, h = 0;
    std::vector<uint32_t> at;
    uint64_t state = 0;
};

// ---- Letters ------------------------------------------------------------------------------------------------------------
constexpr float kEm = 2048.f;  // outlines are asked for in this size, once

struct Letter {
    std::vector<Edge> edges;  // y downwards from the baseline
    float advance = 0;
};

class Font {
public:
    Font(HDC dc, const std::vector<const wchar_t*>& faces, int weight, bool italic) : dc_(dc) {
        for (const wchar_t* face : faces) {
            HFONT made = make(face, weight, italic);
            if (!made) continue;
            SelectObject(dc_, made);
            wchar_t got[LF_FACESIZE] = L"";
            GetTextFaceW(dc_, LF_FACESIZE, got);
            if (!_wcsicmp(got, face) && scalable()) {
                font_ = made;
                break;
            }
            SelectObject(dc_, GetStockObject(SYSTEM_FONT));
            DeleteObject(made);
        }
        // None of them is there: whatever the system takes for the first one.
        if (!font_ && !faces.empty()) font_ = make(faces.front(), weight, italic);
        if (!font_) return;
        SelectObject(dc_, font_);
        TEXTMETRICW m{};
        if (GetTextMetricsW(dc_, &m)) up = static_cast<float>(m.tmAscent), down = static_cast<float>(m.tmDescent), gap = static_cast<float>(m.tmExternalLeading);
    }
    ~Font() {
        if (!font_) return;
        SelectObject(dc_, GetStockObject(SYSTEM_FONT));
        DeleteObject(font_);
    }
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    bool has(wchar_t c) {
        if (!font_) return false;
        SelectObject(dc_, font_);
        WORD index = 0xFFFF;
        return GetGlyphIndicesW(dc_, &c, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == 1 && index != 0xFFFF;
    }
    const Letter& letter(wchar_t c) {
        const auto found = letters_.find(c);
        if (found != letters_.end()) return found->second;
        Letter& made = letters_[c];
        if (font_) read(c, made);
        return made;
    }
    float up = 1600, down = 450, gap = 0;  // of kEm

private:
    static HFONT make(const wchar_t* face, int weight, bool italic) {
        return CreateFontW(-static_cast<int>(kEm), 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    }
    bool scalable() const {
        TEXTMETRICW m{};
        return GetTextMetricsW(dc_, &m) && m.tmPitchAndFamily & (TMPF_TRUETYPE | TMPF_VECTOR);
    }
    static Point pointOf(const POINTFX& p) {
        const auto number = [](const FIXED& f) { return static_cast<float>(f.value) + static_cast<float>(f.fract) / 65536.f; };
        return {number(p.x), -number(p.y)};
    }
    void read(wchar_t c, Letter& to) {
        SelectObject(dc_, font_);
        const MAT2 same{{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        GLYPHMETRICS m{};
        const DWORD size = GetGlyphOutlineW(dc_, c, GGO_NATIVE | GGO_UNHINTED, &m, 0, nullptr, &same);
        if (size == GDI_ERROR) {
            INT width = 0;
            if (GetCharWidth32W(dc_, c, c, &width)) to.advance = static_cast<float>(width);
            return;
        }
        to.advance = static_cast<float>(m.gmCellIncX);
        if (!size) return;
        std::vector<uint32_t> room(size / 4 + 1);
        char* const data = reinterpret_cast<char*>(room.data());
        if (GetGlyphOutlineW(dc_, c, GGO_NATIVE | GGO_UNHINTED, &m, size, data, &same) == GDI_ERROR) return;
        for (DWORD at = 0; at + sizeof(TTPOLYGONHEADER) <= size;) {
            const auto* outline = reinterpret_cast<const TTPOLYGONHEADER*>(data + at);
            if (outline->cb < sizeof(TTPOLYGONHEADER) || outline->cb > size - at) return;
            const Point start = pointOf(outline->pfxStart);
            Point here = start;
            const auto line = [&](Point p) { to.edges.push_back({here, p}), here = p; };
            for (DWORD in = at + sizeof(TTPOLYGONHEADER); in + 2 * sizeof(WORD) <= at + outline->cb;) {
                const auto* curve = reinterpret_cast<const TTPOLYCURVE*>(data + in);
                const DWORD bytes = static_cast<DWORD>(2 * sizeof(WORD) + curve->cpfx * sizeof(POINTFX));
                if (in + bytes > at + outline->cb) break;
                const auto p = [&](int i) { return pointOf(curve->apfx[i]); };
                const int count = curve->cpfx;
                if (curve->wType == TT_PRIM_LINE)
                    for (int i = 0; i < count; ++i) line(p(i));
                else if (curve->wType == TT_PRIM_QSPLINE)
                    for (int i = 0; i + 1 < count; ++i) {
                        const Point a = here, b = p(i), next = p(i + 1), end = i + 2 == count ? next : Point{(b.x + next.x) / 2.f, (b.y + next.y) / 2.f};
                        for (int s = 1; s <= kSteps; ++s) {
                            const float t = static_cast<float>(s) / kSteps, u = 1.f - t;
                            line(s == kSteps ? end : Point{u * u * a.x + 2 * u * t * b.x + t * t * end.x, u * u * a.y + 2 * u * t * b.y + t * t * end.y});
                        }
                    }
                else if (curve->wType == TT_PRIM_CSPLINE)
                    for (int i = 0; i + 2 < count; i += 3) {
                        const Point a = here, b = p(i), d = p(i + 1), end = p(i + 2);
                        for (int s = 1; s <= kSteps; ++s) {
                            const float t = static_cast<float>(s) / kSteps, u = 1.f - t, q = u * u * u, v = 3 * u * u * t, z = 3 * u * t * t, k = t * t * t;
                            line(s == kSteps ? end : Point{q * a.x + v * b.x + z * d.x + k * end.x, q * a.y + v * b.y + z * d.y + k * end.y});
                        }
                    }
                in += bytes;
            }
            line(start);
            at += outline->cb;
        }
    }
    static constexpr int kSteps = 8;
    HDC dc_;
    HFONT font_ = nullptr;
    std::unordered_map<wchar_t, Letter> letters_;
};

struct TextBox { float left = 0, top = 0, right = 0, bottom = 0; };

class Painter {
public:
    Painter() : dc_(CreateCompatibleDC(nullptr)) {}
    ~Painter() {
        fonts_.clear();
        if (dc_) DeleteDC(dc_);
    }
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;
    bool works() const { return dc_ != nullptr; }

    void size(int w, int h, int row) {  // may throw for want of memory
        if (w == w_ && h == h_ && !bits_.empty()) return;
        w_ = w, h_ = h, row_ = row;
        bits_.assign(static_cast<size_t>(row) * static_cast<size_t>(h), 0);
        names_.clear();
    }
    void letGo() { bits_.clear(), bits_.shrink_to_fit(), names_.clear(), masks_.clear(), maskBytes_ = 0; }
    const uint32_t* pixels() const { return bits_.data(); }
    size_t names() const { return names_.size(); }

    // ---- what the texts measure, in pixels of the window
    TextBox textBox(const List& list, const Item& item, float px) {
        const float x = item.n[0] * static_cast<float>(w_), y = item.n[1] * static_cast<float>(h_), room = px * 0.3f + 4.f;
        float width = 0, height = 0;
        Face& face = faceOf(item.family, item.weight, false);
        eachLine({list.letters(item), item.count}, [&](std::wstring_view line) { width = std::max(width, widthOf(face, line, px)), height += lineOf(face, px); });
        const float left = item.align == 1 ? x - width / 2.f : item.align == 2 ? x - width : x;
        return {left - room, y - room, left + width + room, y + height + room};
    }
    void nameSize(std::wstring_view text, float px, int flags, int weight, float& width, float& height) {
        Face& face = faceOf(0, weight, flags & 1);
        width = widthOf(face, text, px), height = lineOf(face, px);
    }

    // ---- one item inside `clip`, which lies on the window
    void rect(const Item& item, const Area& at, const Area& clip) {
        const Area to = cut(at, clip);
        uint32_t colour = 0;
        ink(colour, item.colour, 1.f);  // multiplied by its alpha
        if (to.right > to.left && colour)
            for (int y = to.top; y < to.bottom; ++y) fill(&pixel(to.left, y), static_cast<size_t>(to.right - to.left), colour);
    }

    void text(const List& list, const Item& item, float px, const Area& clip) {
        Face& face = faceOf(item.family, item.weight, false);
        const float x = item.n[0] * static_cast<float>(w_);
        float y = item.n[1] * static_cast<float>(h_);
        eachLine({list.letters(item), item.count}, [&](std::wstring_view line) {
            const float width = item.align ? widthOf(face, line, px) : 0.f;
            const float from = item.align == 1 ? x - width / 2.f : item.align == 2 ? x - width : x;
            const int base = static_cast<int>(std::lround(y + face.font->up * px / kEm));
            letters(face, line, px, from, base, item.colour, bits_.data(), row_, clip);
            y += lineOf(face, px);
        });
    }

    void shape(const List& list, const Item& item, const Area& on, const Area& clip) {
        const float* xy = list.corners(item);
        const float W = static_cast<float>(w_), H = static_cast<float>(h_);
        edges_.clear();
        for (uint32_t i = 0; i < item.count; ++i) {
            const uint32_t j = (i + 1) % item.count;
            edges_.push_back({{xy[i * 2] * W, xy[i * 2 + 1] * H}, {xy[j * 2] * W, xy[j * 2 + 1] * H}});
        }
        const bool blend = item.flags & 1;
        const float x0 = item.n[0] * W, y0 = item.n[1] * H, dx = item.n[2] * W - x0, dy = item.n[3] * H - y0, long2 = dx * dx + dy * dy;
        const Area to = cut(on, clip);
        cover_.rows(edges_, on.left, on.right, to.top, to.bottom, [&](int y, const float* cover) {
            for (int x = to.left; x < to.right; ++x) {
                const float c = cover[x - on.left];
                if (c <= 0) continue;
                uint32_t colour = item.colour;
                if (blend) {
                    const float t = long2 > 0 ? std::clamp(((static_cast<float>(x) + 0.5f - x0) * dx + (static_cast<float>(y) + 0.5f - y0) * dy) / long2, 0.f, 1.f) : 1.f;
                    colour = between(item.colour, item.colour2, t);
                }
                ink(pixel(x, y), colour, c);
            }
        });
    }

    void picture(const Item& item, const Use& use, const Area& clip) {
        const Pixels& from = *use.copy->pixels;
        const uint32_t opacity = item.colour & 0xFF;
        const float w = use.right - use.left, h = use.bottom - use.top;
        if (!(w > 0) || !(h > 0) || use.w < 1 || use.h < 1) return;
        const Area at{static_cast<int>(std::lround(use.left)), static_cast<int>(std::lround(use.top)), static_cast<int>(std::lround(use.right)), static_cast<int>(std::lround(use.bottom))};
        const Area to = cut(at, clip);
        if (use.exact) {
            for (int y = to.top; y < to.bottom; ++y)
                for (int x = to.left; x < to.right; ++x) {
                    const int sx = use.x + x - at.left, sy = use.y + y - at.top;
                    if (sx >= 0 && sy >= 0 && sx < from.w && sy < from.h) overPixel(pixel(x, y), from.at[static_cast<size_t>(sy) * static_cast<size_t>(from.w) + static_cast<size_t>(sx)], opacity);
                }
            return;
        }
        const float stepX = static_cast<float>(use.w) / w, stepY = static_cast<float>(use.h) / h;
        for (int y = to.top; y < to.bottom; ++y)
            for (int x = to.left; x < to.right; ++x)
                overPixel(pixel(x, y), soft(from.at.get(), from.w, from.h, static_cast<float>(use.x) + (static_cast<float>(x) + 0.5f - use.left) * stepX - 0.5f,
                                            static_cast<float>(use.y) + (static_cast<float>(y) + 0.5f - use.top) * stepY - 0.5f, false), opacity);
    }

    // `width` and `height`: of the small picture that holds the name, made once
    void name(const List& list, const Item& item, float px, float width, float height, float rim, uint64_t state, size_t most, const Area& clip) {
        Picture& kept = names_[{std::wstring(list.letters(item), item.count), static_cast<int>(px * 4.f + 0.5f), item.flags, item.weight, item.colour | 0xFF, item.colour2}];
        if (!kept.w) paintName({list.letters(item), item.count}, item, px, static_cast<int>(width), static_cast<int>(height), rim, kept);
        kept.state = state;
        const float x = item.n[0] * static_cast<float>(w_), y = item.n[1] * static_cast<float>(h_), a = item.n[3] * 0.0174532925f, c = std::cos(a), s = std::sin(a);
        const uint32_t opacity = item.colour & 0xFF;
        const float halfW = static_cast<float>(kept.w) / 2.f, halfH = static_cast<float>(kept.h) / 2.f;
        if (std::fabs(item.n[3]) < 0.05f || std::fabs(item.n[3]) > 359.95f) {
            const int left = static_cast<int>(std::lround(x - halfW)), top = static_cast<int>(std::lround(y - halfH));
            const Area to = cut({left, top, left + kept.w, top + kept.h}, clip);
            for (int py = to.top; py < to.bottom; ++py)
                for (int px2 = to.left; px2 < to.right; ++px2) overPixel(pixel(px2, py), kept.at[static_cast<size_t>(py - top) * static_cast<size_t>(kept.w) + static_cast<size_t>(px2 - left)], opacity);
        } else {
            for (int py = clip.top; py < clip.bottom; ++py)
                for (int px2 = clip.left; px2 < clip.right; ++px2) {
                    const float dx = static_cast<float>(px2) + 0.5f - x, dy = static_cast<float>(py) + 0.5f - y;
                    const float u = dx * c + dy * s + halfW - 0.5f, v = -dx * s + dy * c + halfH - 0.5f;
                    if (u > -1.f && v > -1.f && u < static_cast<float>(kept.w) && v < static_cast<float>(kept.h)) overPixel(pixel(px2, py), soft(kept.at.data(), kept.w, kept.h, u, v, true), opacity);
                }
        }
        if (names_.size() > most) {  // the oldest goes, never the one just painted
            auto oldest = names_.begin();
            for (auto it = names_.begin(); it != names_.end(); ++it)
                if (it->second.state < oldest->second.state) oldest = it;
            if (oldest->second.state != state) names_.erase(oldest);
        }
    }

    void clear(const Area& at, const uint32_t* ground, size_t groundRow) {
        for (int y = at.top; y < at.bottom; ++y) {
            uint32_t* const to = &pixel(at.left, y);
            const size_t count = static_cast<size_t>(at.right - at.left);
            if (ground) std::memcpy(to, ground + static_cast<size_t>(y) * groundRow + at.left, count * 4);
            else std::memset(to, 0, count * 4);
        }
    }
    void tidy() {  // between two passes
        if (maskBytes_ > kMostMasks) masks_.clear(), maskBytes_ = 0;
    }
    static Area cut(const Area& a, const Area& b) { return {std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom)}; }

private:
    static constexpr size_t kMostMasks = size_t{24} << 20;
    static constexpr float kKeptMask = 100.f;  // letters above this size are painted straight

    struct Face {
        std::unique_ptr<Font> font;
        int weight = 0;
        bool italic = false;
        std::unordered_map<wchar_t, Font*> from;  // which font has the letter
    };
    struct Mask { int left = 0, top = 0, w = 0, h = 0; std::vector<uint8_t> at; };

    uint32_t& pixel(int x, int y) { return bits_[static_cast<size_t>(y) * static_cast<size_t>(row_) + static_cast<size_t>(x)]; }

    static uint32_t between(uint32_t a, uint32_t b, float t) {
        uint32_t out = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            const float from = static_cast<float>(a >> shift & 0xFF), to = static_cast<float>(b >> shift & 0xFF);
            out |= static_cast<uint32_t>(from + (to - from) * t + 0.5f) << shift;
        }
        return out;
    }
    // Between four pixels. Outside of the picture: its last row or column, or (`fades`) nothing.
    static uint32_t soft(const uint32_t* at, int w, int h, float x, float y, bool fades) {
        const float fx = std::floor(x), fy = std::floor(y), tx = x - fx, ty = y - fy;
        const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        const auto get = [&](int px, int py) -> uint32_t {
            if (fades && (px < 0 || py < 0 || px >= w || py >= h)) return 0;
            return at[static_cast<size_t>(std::clamp(py, 0, h - 1)) * static_cast<size_t>(w) + static_cast<size_t>(std::clamp(px, 0, w - 1))];
        };
        const uint32_t p[4] = {get(x0, y0), get(x0 + 1, y0), get(x0, y0 + 1), get(x0 + 1, y0 + 1)};
        const float share[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
        uint32_t out = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            float v = 0.5f;
            for (int i = 0; i < 4; ++i) v += static_cast<float>(p[i] >> shift & 0xFF) * share[i];
            out |= std::min(255u, static_cast<uint32_t>(v)) << shift;
        }
        return out;
    }

    // ---- fonts
    // GDI knows the weights and widths of a family as faces of their own. After Windows' own come those that Linux and the Mac have.
    Face& faceOf(int family, int weight, bool italic) {
        if (!weight) weight = FW_SEMIBOLD;
        Face& face = faces_[{family, weight, italic}];
        if (face.font) return face;
        std::vector<const wchar_t*> names;
        const bool half = weight > 550 && weight < 650, light = weight < 350;
        if (family == 2) {
            if (half) names.push_back(L"Bahnschrift SemiBold SemiConden");
            names.push_back(L"Bahnschrift SemiCondensed");
        }
        if (family) {
            if (half) names.push_back(L"Bahnschrift SemiBold");
            names.push_back(L"Bahnschrift");
        }
        if (half) names.push_back(L"Segoe UI Semibold");
        if (light) names.push_back(L"Segoe UI Light");
        for (const wchar_t* other : {L"Segoe UI", L"Noto Sans", L"Helvetica Neue", L"DejaVu Sans", L"Liberation Sans", L"Arial", L"Tahoma"}) names.push_back(other);
        face.font = std::make_unique<Font>(dc_, names, weight, italic);
        face.weight = weight, face.italic = italic;
        return face;
    }
    Font& fontOf(Face& face, wchar_t c) {
        const auto found = face.from.find(c);
        if (found != face.from.end()) return *found->second;
        Font* has = face.font.get();
        if (!has->has(c))
            for (const wchar_t* other : {L"Segoe UI Symbol", L"Microsoft YaHei UI", L"Malgun Gothic", L"Yu Gothic UI", L"Noto Sans Symbols", L"Noto Sans CJK SC", L"PingFang SC",
                                         L"Arial Unicode MS", L"DejaVu Sans"}) {
                std::unique_ptr<Font>& extra = fonts_[{other, face.weight}];
                if (!extra) extra = std::make_unique<Font>(dc_, std::vector<const wchar_t*>{other}, face.weight, false);
                if (extra->has(c)) {
                    has = extra.get();
                    break;
                }
            }
        face.from[c] = has;
        return *has;
    }
    static float lineOf(const Face& face, float px) { return (face.font->up + face.font->down + face.font->gap) * px / kEm; }
    float widthOf(Face& face, std::wstring_view line, float px) {
        float units = 0;
        for (const wchar_t c : line) units += fontOf(face, c).letter(c).advance;
        return units * px / kEm;
    }
    template <class Each>
    static void eachLine(std::wstring_view text, Each&& each) {
        for (;;) {
            const size_t end = text.find(L'\n');
            std::wstring_view line = text.substr(0, end);
            if (!line.empty() && line.back() == L'\r') line.remove_suffix(1);
            each(line);
            if (end == std::wstring_view::npos) return;
            text.remove_prefix(end + 1);
        }
    }

    // ---- letters into `to`, a picture of the window or of a name
    void letters(Face& face, std::wstring_view line, float px, float x, int base, uint32_t rgba, uint32_t* to, int row, const Area& clip) {
        float units = 0;
        for (const wchar_t c : line) {
            Font& font = fontOf(face, c);
            const Letter& letter = font.letter(c);
            const float at = x + units * px / kEm;
            units += letter.advance;
            if (letter.edges.empty()) continue;
            const int quarters = static_cast<int>(std::floor(at * 4.f + 0.5f)), whole = quarters >= 0 ? quarters / 4 : -((3 - quarters) / 4), step = quarters - whole * 4;
            if (px < kKeptMask) {
                uint32_t size;
                std::memcpy(&size, &px, 4);
                Mask& mask = masks_[{&letter, size, step}];
                if (!mask.w) make(letter, px, static_cast<float>(step) / 4.f, mask), maskBytes_ += mask.at.size() + 64;
                const Area on = cut({whole + mask.left, base + mask.top, whole + mask.left + mask.w, base + mask.top + mask.h}, clip);
                for (int py = on.top; py < on.bottom; ++py)
                    for (int p = on.left; p < on.right; ++p)
                        if (const uint8_t cover = mask.at[static_cast<size_t>(py - base - mask.top) * static_cast<size_t>(mask.w) + static_cast<size_t>(p - whole - mask.left)])
                            ink(to[static_cast<size_t>(py) * static_cast<size_t>(row) + static_cast<size_t>(p)], rgba, static_cast<float>(cover) / 255.f);
                continue;
            }
            const Area all = scaled(letter, px, static_cast<float>(whole) + static_cast<float>(step) / 4.f, static_cast<float>(base));
            const Area on = cut(all, clip);
            const int from = std::max(all.left, 0), end = std::min(all.right, row);  // of the letter, not of the area: each area gets the same pixels
            if (on.right <= on.left) continue;
            cover_.rows(edges_, from, end, on.top, on.bottom, [&](int py, const float* cover) {
                for (int p = on.left; p < on.right; ++p)
                    if (cover[p - from] > 0) ink(to[static_cast<size_t>(py) * static_cast<size_t>(row) + static_cast<size_t>(p)], rgba, cover[p - from]);
            });
        }
    }
    // The letter's edges in pixels, into edges_, and the pixels they touch.
    Area scaled(const Letter& letter, float px, float x, float y) {
        const float scale = px / kEm;
        edges_.clear();
        float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
        for (const Edge& e : letter.edges) {
            const Edge now{{e.from.x * scale + x, e.from.y * scale + y}, {e.to.x * scale + x, e.to.y * scale + y}};
            l = std::min(l, now.from.x), r = std::max(r, now.from.x), t = std::min(t, now.from.y), b = std::max(b, now.from.y);
            edges_.push_back(now);
        }
        return {static_cast<int>(std::floor(l)), static_cast<int>(std::floor(t)), static_cast<int>(std::ceil(r)) + 1, static_cast<int>(std::ceil(b)) + 1};
    }
    void make(const Letter& letter, float px, float shift, Mask& mask) {
        const Area on = scaled(letter, px, shift, 0.f);
        mask.left = on.left, mask.top = on.top, mask.w = on.right - on.left, mask.h = on.bottom - on.top;
        mask.at.assign(static_cast<size_t>(mask.w) * static_cast<size_t>(mask.h), 0);
        cover_.rows(edges_, on.left, on.right, on.top, on.bottom, [&](int y, const float* cover) {
            uint8_t* const row = mask.at.data() + static_cast<size_t>(y - on.top) * static_cast<size_t>(mask.w);
            for (int x = 0; x < mask.w; ++x) row[x] = static_cast<uint8_t>(cover[x] * 255.f + 0.5f);
        });
    }

    void paintName(std::wstring_view text, const Item& item, float px, int w, int h, float rim, Picture& to) {
        to.w = std::max(1, w), to.h = std::max(1, h);
        to.at.assign(static_cast<size_t>(to.w) * static_cast<size_t>(to.h), 0);
        const Area all{0, 0, to.w, to.h};
        Face& face = faceOf(0, item.weight, item.flags & 1);
        const float x = (static_cast<float>(to.w) - widthOf(face, text, px)) / 2.f, top = (static_cast<float>(to.h) - lineOf(face, px)) / 2.f;
        const float base = top + face.font->up * px / kEm;
        const auto put = [&](float dx, float dy, uint32_t rgba) { letters(face, text, px, x + dx, static_cast<int>(std::lround(base + dy)), rgba, to.at.data(), to.w, all); };
        if (item.flags & 2) {
            const float middle = static_cast<float>(to.h) / 2.f, line = std::max(1.f, px * 0.08f);
            plate(to, {1.f, middle - px * 0.68f}, {static_cast<float>(to.w) - 1.f, middle + px * 0.68f}, px * 0.28f, item.colour | 0xFF, item.colour2, line);
        } else if (item.colour2 & 0xFF) {
            for (int ring = 1; ring <= 2; ++ring)
                for (int i = 0; i < 12; ++i) {
                    const float a = static_cast<float>(i) * 0.5235988f, d = rim * static_cast<float>(ring) / 2.f;
                    put(std::cos(a) * d, std::sin(a) * d, item.colour2);
                }
        }
        put(0, 0, item.colour | 0xFF);
    }
    // A plate with round corners and a line around it: by the distance of each pixel's middle from the edge.
    static void plate(Picture& to, Point from, Point end, float round, uint32_t line, uint32_t ground, float thick) {
        const float mx = (from.x + end.x) / 2.f, my = (from.y + end.y) / 2.f, hx = (end.x - from.x) / 2.f - round, hy = (end.y - from.y) / 2.f - round;
        for (int y = 0; y < to.h; ++y)
            for (int x = 0; x < to.w; ++x) {
                const float qx = std::fabs(static_cast<float>(x) + 0.5f - mx) - hx, qy = std::fabs(static_cast<float>(y) + 0.5f - my) - hy;
                const float away = std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - round;
                uint32_t& p = to.at[static_cast<size_t>(y) * static_cast<size_t>(to.w) + static_cast<size_t>(x)];
                const float in = std::clamp(0.5f - away, 0.f, 1.f), on = std::clamp(0.5f + thick / 2.f - std::fabs(away), 0.f, 1.f);
                if (in > 0) ink(p, ground, in);
                if (on > 0) ink(p, line, on);
            }
    }

    struct MaskHash {
        size_t operator()(const std::tuple<const Letter*, uint32_t, int>& k) const {
            return (reinterpret_cast<size_t>(std::get<0>(k)) >> 4) * 0x9E3779B97F4A7C15ull ^ (static_cast<size_t>(std::get<1>(k)) * 31u + static_cast<size_t>(std::get<2>(k)));
        }
    };
    HDC dc_;
    int w_ = 0, h_ = 0, row_ = 0;
    std::vector<uint32_t> bits_;
    std::map<std::tuple<int, int, bool>, Face> faces_;
    std::map<std::pair<std::wstring, int>, std::unique_ptr<Font>> fonts_;  // for letters that a face lacks
    std::unordered_map<std::tuple<const Letter*, uint32_t, int>, Mask, MaskHash> masks_;
    size_t maskBytes_ = 0;
    std::map<std::tuple<std::wstring, int, int, int, uint32_t, uint32_t>, Picture> names_;
    std::vector<Edge> edges_;
    Cover cover_;
};

}  // namespace vinco::plain
