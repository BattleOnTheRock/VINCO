#include "painter.h"

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <new>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>

#include "plain_painter.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace vinco {

using Microsoft::WRL::ComPtr;

namespace {

constexpr uint64_t kStates = 3;  // what the last three painted states used is kept
constexpr size_t kMostLayouts = 3000, kMostBlends = 256, kMostNames = 600, kMostNameSizes = 2000;
constexpr uint64_t kPauseMs = 1000;
// From this size on Direct2D paints letters as outlines. That is slow, and their curves come out a little differently in each area.
constexpr float kOutlines = 100.f;
constexpr size_t kMostOutlines = size_t{128} << 20;  // bytes of the pictures that one pass makes of such texts

D2D1_COLOR_F colourOf(uint32_t rgba) {
    return {static_cast<float>(rgba >> 24) / 255.f, static_cast<float>(rgba >> 16 & 0xFF) / 255.f, static_cast<float>(rgba >> 8 & 0xFF) / 255.f,
            static_cast<float>(rgba & 0xFF) / 255.f};
}

uint64_t mix(uint64_t h, uint64_t v) {
    h = (h ^ v) * 0x9E3779B97F4A7C15ull;
    return h ^ h >> 29;
}

uint32_t bitsOf(float v) {
    uint32_t b;
    memcpy(&b, &v, 4);
    return b;
}

// A text and how it looks, without its place: what a kept layout is found by.
struct Look {
    std::wstring_view letters;
    float size;
    int family, weight, align;
    uint64_t key() const {
        uint64_t h = mix(static_cast<uint64_t>(bitsOf(size)) << 32 | static_cast<uint32_t>(weight), static_cast<uint64_t>(family) << 8 | static_cast<uint64_t>(align));
        for (const wchar_t c : letters) h = mix(h, c);
        return h;
    }
};

struct Layout {
    std::wstring letters;
    float size = 0;
    int family = 0, weight = 0, align = 0;
    ComPtr<IDWriteTextLayout> layout;
    float left = 0, top = 0, right = 0, bottom = 0;  // reach of its ink, measured from the point the text hangs on
    uint64_t state = 0;
    bool is(const Look& l) const { return letters == l.letters && size == l.size && family == l.family && weight == l.weight && align == l.align; }
};

struct Blend { ComPtr<ID2D1LinearGradientBrush> brush; uint64_t state = 0; };
using BlendKey = std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t>;  // both colours, the line in pixels

struct NameSize { float w = 0, h = 0; uint64_t state = 0; };
using NameLook = std::tuple<std::wstring, int, int, int>;  // text, size in quarter pixels, flags, weight
struct Name { ComPtr<ID2D1Bitmap> bitmap; float w = 0, h = 0; uint64_t state = 0; };
using NameKey = std::tuple<NameLook, uint32_t, uint32_t>;  // colour without alpha, rim

struct Shown { ComPtr<ID2D1Bitmap> bitmap; uint64_t state = 0; };

// Where the items of a list can leave marks, kept from one pass to the next: when a row changes only its items are asked for again.
struct Reach {
    int source = 0;
    uint64_t check = 0, state = 0;    // of the whole list
    std::vector<uint64_t> checks;     // of each item
    std::vector<Area> at;             // empty: nowhere on the window. For pictures always: what they use says it
    bool names = false;               // the list holds some
};

// Drops what no recent state used, then the oldest until `most` are left.
template <typename Map>
void trim(Map& map, uint64_t state, size_t most) {
    for (auto it = map.begin(); it != map.end();) it = it->second.state + kStates <= state ? map.erase(it) : std::next(it);
    if (map.size() <= most) return;
    std::vector<uint64_t> ages;
    ages.reserve(map.size());
    for (const auto& e : map) ages.push_back(e.second.state);
    std::nth_element(ages.begin(), ages.begin() + static_cast<std::ptrdiff_t>(map.size() - most), ages.end());
    const uint64_t limit = ages[map.size() - most];
    for (auto it = map.begin(); it != map.end() && map.size() > most;) it = it->second.state <= limit ? map.erase(it) : std::next(it);
}

}  // namespace

struct Painter::Parts {
    PainterOptions options;
    bool com = false, isOpen = false;
    ComPtr<ID2D1Factory> d2d;
    ComPtr<IDWriteFactory> write;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IDWriteRenderingParams> asBitmaps;  // letters of every size as bitmaps, not as outlines

    // ---- the target and what is made with it
    int kind = 0;                  // 1 picture of WIC, 2 DIB, 3 without Direct2D
    std::unique_ptr<plain::Painter> plain;  // kind 3 only
    bool ready = false;            // the target of this kind is made
    bool good[4] = {};             // this kind finished a pass
    bool off = false, whole = false;  // no kind works; the picture is complete
    int failures = 0;
    uint64_t notBefore = 0;
    std::set<long> told;
    ComPtr<ID2D1RenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<IWICBitmap> picture;
    HDC dc = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ before = nullptr;
    uint32_t* bits = nullptr;
    std::map<BlendKey, Blend> blends;
    std::map<NameKey, Name> names;
    std::unordered_map<uint64_t, Shown> shown;  // by the number of the copy
    std::unordered_map<uint64_t, Shown> large;  // texts of kOutlines pixels and more, by the check value of their item
    size_t largeBytes = 0;                      // made in this pass
    ComPtr<ID2D1Bitmap> groundBitmap;

    // ---- what only depends on the size
    int w = 0, h = 0, row = 0;
    uint64_t state = 0;            // counts painted states
    std::map<std::tuple<uint32_t, int, int, int>, ComPtr<IDWriteTextFormat>> formats;
    std::unordered_map<uint64_t, Layout> layouts;
    std::map<NameLook, NameSize> nameSizes;
    std::vector<Reach> reaches;    // one for each source
    std::map<std::tuple<int, int, int, int>, float> firstSizes;  // option sharedTextSizes
    const uint32_t* groundPixels = nullptr;
    size_t groundRow = 0;
    struct Spot { const Layer* layer; const Item* item; const Use* use; Area box; };
    std::vector<Spot> spots;       // of one pass; keeps its memory

    ~Parts() {
        letGo();
        asBitmaps.Reset(), wic.Reset(), write.Reset(), d2d.Reset();
        if (com) CoUninitialize();
    }

    uint64_t now() const { return options.clock ? options.clock() : GetTickCount64(); }
    void say(const char* format, ...) const {
        if (!options.say) return;
        char line[512];
        va_list rest;
        va_start(rest, format);
        vsnprintf(line, sizeof line, format, rest);
        va_end(rest);
        options.say(line);
    }

    // ---- target ---------------------------------------------------------------------------------------------------------
    void letGo() {
        whole = ready = false;
        if (plain) plain->letGo();
        blends.clear(), names.clear(), shown.clear(), large.clear();
        groundBitmap.Reset(), brush.Reset(), target.Reset(), picture.Reset();
        if (dc) SelectObject(dc, before), DeleteDC(dc);
        if (dib) DeleteObject(dib);
        dc = nullptr, dib = nullptr, before = nullptr, bits = nullptr;
    }

    // From here on without Direct2D. Everything that was measured with DirectWrite is measured again.
    bool goPlain() {
        auto made = std::make_unique<plain::Painter>();
        if (!made->works()) return false;
        letGo();
        plain = std::move(made);
        kind = 3, failures = 0, notBefore = 0;
        layouts.clear(), formats.clear(), nameSizes.clear(), reaches.clear();
        return true;
    }

    HRESULT make() {
        if (kind == 3) {
            plain->size(w, h, row);
            return ready = true, S_OK;
        }
        const D2D1_RENDER_TARGET_PROPERTIES how{D2D1_RENDER_TARGET_TYPE_SOFTWARE, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96.f, 96.f,
                                                D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT};
        HRESULT hr = S_OK;
        if (kind == 1) {
            hr = wic->CreateBitmap(static_cast<UINT>(row), static_cast<UINT>(h), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &picture);
            if (SUCCEEDED(hr)) hr = d2d->CreateWicBitmapRenderTarget(picture.Get(), &how, &target);
        } else {
            BITMAPINFO info{};
            info.bmiHeader = {sizeof info.bmiHeader, row, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
            void* memory = nullptr;
            dc = CreateCompatibleDC(nullptr);
            if (dc) dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &memory, nullptr, 0);
            if (!dib) return E_OUTOFMEMORY;
            bits = static_cast<uint32_t*>(memory);
            before = SelectObject(dc, dib);
            ComPtr<ID2D1DCRenderTarget> own;
            hr = d2d->CreateDCRenderTarget(&how, &own);
            const RECT all{0, 0, row, h};
            if (SUCCEEDED(hr)) hr = own->BindDC(dc, &all);
            if (SUCCEEDED(hr)) hr = own.As(&target);
        }
        if (SUCCEEDED(hr)) hr = target->CreateSolidColorBrush(colourOf(0xFF), &brush);
        if (FAILED(hr)) return hr;
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // the ground is see-through: coloured edges would show
        target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        return ready = true, S_OK;
    }

    // Something failed: everything made with the target goes, the next paint starts anew.
    void lost(HRESULT hr) {
        letGo();
        ++failures;
        if (told.insert(hr).second) say("painter: Direct2D reports 0x%08X; its target is made anew and everything is painted again", static_cast<unsigned>(hr));
        const bool memory = hr == E_OUTOFMEMORY;
        if (failures >= 3 || memory) notBefore = now() + kPauseMs;
        if (memory || good[kind]) return;
        if (kind == 1 && options.target == 0) {
            kind = 2, failures = 0, notBefore = 0;
            say("painter: the picture of WIC cannot be painted on here, a device context is used in its place (0x%08X)", static_cast<unsigned>(hr));
        } else if (kind == 2 && failures >= 3 && options.target == 0 && goPlain()) {
            say("painter: Direct2D does not paint here (0x%08X), the plain painter takes over", static_cast<unsigned>(hr));
        } else if (failures >= 3) {
            off = true;
            say("painter: nothing paints here (0x%08X): nothing will be drawn", static_cast<unsigned>(hr));
        }
    }

    // ---- texts ----------------------------------------------------------------------------------------------------------
    float pixelsOf(float size) const { return std::max(6.f, std::clamp(size * static_cast<float>(h), 0.f, 1.0e5f)); }
    float sizeFor(float px, int align, int family, int weight) {
        if (!options.sharedTextSizes) return px;
        return firstSizes.emplace(std::make_tuple(static_cast<int>(std::lround(px * 4.f)), align, family, weight), px).first->second;
    }

    IDWriteTextFormat* formatOf(const Look& look) {
        ComPtr<IDWriteTextFormat>& format = formats[{bitsOf(look.size), look.family, look.weight, look.align}];
        if (format) return format.Get();
        const auto weight = static_cast<DWRITE_FONT_WEIGHT>(look.weight ? look.weight : DWRITE_FONT_WEIGHT_SEMI_BOLD);
        const auto stretch = look.family == 2 ? DWRITE_FONT_STRETCH_SEMI_CONDENSED : DWRITE_FONT_STRETCH_NORMAL;
        if (FAILED(write->CreateTextFormat(look.family ? L"Bahnschrift" : L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, stretch, look.size, L"en-us", &format)))
            return nullptr;
        format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        format->SetTextAlignment(look.align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : look.align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
        return format.Get();
    }

    // The text's layout, made once for each text and look. Its place is not in it, so a text that moves keeps it. Null: it cannot be made.
    Layout* layoutOf(const List& list, const Item& item) {
        const int weight = item.weight, family = item.family, align = item.align;
        const Look look{{list.letters(item), item.count}, sizeFor(pixelsOf(item.n[2]), align, family, weight), family, weight, align};
        Layout& kept = layouts[look.key()];
        kept.state = state;
        if (kept.layout && kept.is(look)) return &kept;
        kept.layout.Reset();
        IDWriteTextFormat* format = formatOf(look);
        const float width = static_cast<float>(align == 1 ? w * 2 : w), hang = align ? static_cast<float>(w) : 0.f, height = look.size * 2.f;
        if (!format || FAILED(write->CreateTextLayout(look.letters.data(), static_cast<UINT32>(look.letters.size()), format, width, height, &kept.layout)))
            return nullptr;
        DWRITE_TEXT_METRICS m{};
        DWRITE_OVERHANG_METRICS over{};
        if (FAILED(kept.layout->GetMetrics(&m)) || FAILED(kept.layout->GetOverhangMetrics(&over))) {
            kept.layout.Reset();
            return nullptr;
        }
        kept.letters.assign(look.letters), kept.size = look.size, kept.family = family, kept.weight = weight, kept.align = align;
        const float room = look.size * 0.3f + 4.f;  // letters that hang over their place
        kept.left = std::min(m.left - room, -over.left - 2.f) - hang;
        kept.top = std::min(m.top - room, -over.top - 2.f);
        kept.right = std::max(m.left + m.widthIncludingTrailingWhitespace + room, width + over.right + 2.f) - hang;
        kept.bottom = std::max(m.top + m.height + room, height + over.bottom + 2.f);
        return &kept;
    }

    // A text whose letters Direct2D paints as outlines is painted once, always as far as the window shows it, and then copied: so each
    // area gets the same pixels. False: it has to be painted straight.
    bool placeLarge(const Item& item, const Layout& text, const Area& at, D2D1_POINT_2F origin) {
        const D2D1_SIZE_F size{static_cast<float>(at.right - at.left), static_cast<float>(at.bottom - at.top)};
        Shown& kept = large[item.check];
        kept.state = state;
        if (!kept.bitmap) {
            const size_t bytes = static_cast<size_t>(at.right - at.left) * static_cast<size_t>(at.bottom - at.top) * 4;
            if (largeBytes + bytes > kMostOutlines) return false;
            largeBytes += bytes;
            ComPtr<ID2D1BitmapRenderTarget> own;
            ComPtr<ID2D1SolidColorBrush> ink;
            if (FAILED(target->CreateCompatibleRenderTarget(size, &own)) || FAILED(own->CreateSolidColorBrush(colourOf(item.colour), &ink))) return false;
            own->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            own->BeginDraw();
            own->Clear(D2D1_COLOR_F{0, 0, 0, 0});
            own->DrawTextLayout({origin.x - static_cast<float>(at.left), origin.y - static_cast<float>(at.top)}, text.layout.Get(), ink.Get());
            if (FAILED(own->EndDraw()) || FAILED(own->GetBitmap(&kept.bitmap))) {
                kept.bitmap.Reset();
                return false;
            }
        }
        const D2D1_RECT_F to{static_cast<float>(at.left), static_cast<float>(at.top), static_cast<float>(at.right), static_cast<float>(at.bottom)};
        target->DrawBitmap(kept.bitmap.Get(), &to, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr);
        return true;
    }

    // ---- names ----------------------------------------------------------------------------------------------------------
    static int quartersOf(const Item& item, int h) { return static_cast<int>(std::lround(std::clamp(item.n[2] * static_cast<float>(h), 6.f, 200.f) * 4.f)); }
    static float rimOf(float px) { return std::max(1.f, px * 0.11f); }

    ComPtr<IDWriteTextLayout> nameLayout(const NameLook& look) {
        const float px = static_cast<float>(std::get<1>(look)) / 4.f;
        ComPtr<IDWriteTextFormat> format;
        ComPtr<IDWriteTextLayout> layout;
        if (SUCCEEDED(write->CreateTextFormat(L"Segoe UI", nullptr, static_cast<DWRITE_FONT_WEIGHT>(std::get<3>(look)), std::get<2>(look) & 1 ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &format))) {
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            const std::wstring& text = std::get<0>(look);
            if (FAILED(write->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format.Get(), 8000.f, px * 2.f, &layout))) layout.Reset();
        }
        return layout;
    }

    // The small picture's size: the text with room for its rim or plate, but never more than the window can show of a name whose middle
    // it shows, however the name is turned. Null: it cannot be measured.
    const NameSize* nameSize(const NameLook& look) {
        const auto found = nameSizes.find(look);
        if (found != nameSizes.end()) {
            found->second.state = state;
            return &found->second;
        }
        DWRITE_TEXT_METRICS m{};
        if (plain) plain->nameSize(std::get<0>(look), static_cast<float>(std::get<1>(look)) / 4.f, std::get<2>(look), std::get<3>(look), m.widthIncludingTrailingWhitespace, m.height);
        else if (const ComPtr<IDWriteTextLayout> layout = nameLayout(look); !layout || FAILED(layout->GetMetrics(&m))) return nullptr;
        const float px = static_cast<float>(std::get<1>(look)) / 4.f, rim = rimOf(px), side = std::ceil(px * 0.5f + rim);
        NameSize& made = nameSizes[look];
        made = {std::min(std::ceil(m.widthIncludingTrailingWhitespace + side * 2.f), std::ceil(std::hypot(static_cast<float>(w), static_cast<float>(h))) * 2.f), std::ceil(m.height + rim * 2.f), state};
        return &made;
    }

    IDWriteRenderingParams* bitmapLetters() {
        ComPtr<IDWriteRenderingParams> usual;
        if (!asBitmaps && SUCCEEDED(write->CreateRenderingParams(&usual)) &&
            FAILED(write->CreateCustomRenderingParams(usual->GetGamma(), usual->GetEnhancedContrast(), usual->GetClearTypeLevel(), usual->GetPixelGeometry(), DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC, &asBitmaps)))
            asBitmaps.Reset();
        return asBitmaps.Get();  // null: as usual
    }

    // Each name is painted once and then only placed: more than a hundred of them stay cheap while the map moves.
    const Name* nameOf(const List& list, const Item& item) {
        NameKey key{{std::wstring(list.letters(item), item.count), quartersOf(item, h), item.flags, item.weight}, item.colour >> 8, item.colour2};
        const auto found = names.find(key);
        if (found != names.end()) {
            found->second.state = state;
            return &found->second;
        }
        const NameLook& look = std::get<0>(key);
        const NameSize* size = nameSize(look);
        const ComPtr<IDWriteTextLayout> layout = nameLayout(look);
        ComPtr<ID2D1BitmapRenderTarget> own;
        ComPtr<ID2D1SolidColorBrush> b;
        DWRITE_TEXT_METRICS m{};
        if (!size || !layout || FAILED(layout->GetMetrics(&m)) || FAILED(target->CreateCompatibleRenderTarget(D2D1::SizeF(size->w, size->h), &own)) ||
            FAILED(own->CreateSolidColorBrush(colourOf(item.colour2), &b)))
            return nullptr;
        const float px = static_cast<float>(std::get<1>(look)) / 4.f, rim = rimOf(px);
        const D2D1_COLOR_F ink = colourOf(item.colour | 0xFF);  // the opacity comes when it is placed, so a fading name is made once
        const D2D1_POINT_2F at{(size->w - m.widthIncludingTrailingWhitespace) / 2.f, (size->h - m.height) / 2.f};
        own->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        own->BeginDraw();
        own->Clear(D2D1_COLOR_F{0, 0, 0, 0});
        if (item.flags & 2) {
            const D2D1_ROUNDED_RECT plate{{1.f, size->h / 2.f - px * 0.68f, size->w - 1.f, size->h / 2.f + px * 0.68f}, px * 0.28f, px * 0.28f};
            own->FillRoundedRectangle(plate, b.Get());
            b->SetColor(ink);
            own->DrawRoundedRectangle(plate, b.Get(), std::max(1.f, px * 0.08f));
        } else if (item.colour2 & 0xFF) {
            if (px >= kOutlines) own->SetTextRenderingParams(bitmapLetters());  // 24 times the outlines would hold the thread for long
            for (int ring = 1; ring <= 2; ++ring)
                for (int i = 0; i < 12; ++i) {
                    const float a = static_cast<float>(i) * 0.5235988f, d = rim * static_cast<float>(ring) / 2.f;
                    own->DrawTextLayout({at.x + std::cos(a) * d, at.y + std::sin(a) * d}, layout.Get(), b.Get());
                }
        }
        b->SetColor(ink);
        own->SetTextRenderingParams(nullptr);
        own->DrawTextLayout(at, layout.Get(), b.Get());
        Name made{nullptr, size->w, size->h, state};
        if (FAILED(own->EndDraw()) || FAILED(own->GetBitmap(&made.bitmap))) return nullptr;
        if (names.size() >= kMostNames) {  // the oldest goes; what this pass has placed already stays alive until its end
            auto oldest = names.begin();
            for (auto it = names.begin(); it != names.end(); ++it)
                if (it->second.state < oldest->second.state) oldest = it;
            names.erase(oldest);
        }
        return &(names[std::move(key)] = std::move(made));
    }

    void placeName(const List& list, const Item& item) {
        const Name* name = nameOf(list, item);
        if (!name) return;
        const float x = item.n[0] * static_cast<float>(w), y = item.n[1] * static_cast<float>(h), turn = item.n[3];
        const float opacity = static_cast<float>(item.colour & 0xFF) / 255.f;
        D2D1_RECT_F to{x - name->w / 2.f, y - name->h / 2.f, x + name->w / 2.f, y + name->h / 2.f};
        if (std::fabs(turn) < 0.05f || std::fabs(turn) > 359.95f) {
            const float left = std::round(to.left), top = std::round(to.top);
            to = {left, top, left + name->w, top + name->h};
            target->DrawBitmap(name->bitmap.Get(), &to, opacity, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr);
            return;
        }
        const float a = turn * 0.0174532925f, c = std::cos(a), s = std::sin(a);
        const D2D1_MATRIX_3X2_F turned{{{c, s, -s, c, x - x * c + y * s, y - x * s - y * c}}}, straight{{{1.f, 0, 0, 1.f, 0, 0}}};
        target->SetTransform(turned);
        target->DrawBitmap(name->bitmap.Get(), &to, opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, nullptr);
        target->SetTransform(straight);
    }

    // ---- shapes ---------------------------------------------------------------------------------------------------------
    ID2D1Brush* blendOf(const Item& item) {
        const float line[4] = {item.n[0] * static_cast<float>(w), item.n[1] * static_cast<float>(h), item.n[2] * static_cast<float>(w), item.n[3] * static_cast<float>(h)};
        Blend& kept = blends[{item.colour, item.colour2, bitsOf(line[0]), bitsOf(line[1]), bitsOf(line[2]), bitsOf(line[3])}];
        kept.state = state;
        if (kept.brush) return kept.brush.Get();
        const D2D1_GRADIENT_STOP stops[2] = {{0.f, colourOf(item.colour)}, {1.f, colourOf(item.colour2)}};
        const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES from{{line[0], line[1]}, {line[2], line[3]}};
        ComPtr<ID2D1GradientStopCollection> set;
        if (SUCCEEDED(target->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &set)))
            if (FAILED(target->CreateLinearGradientBrush(&from, nullptr, set.Get(), &kept.brush))) kept.brush.Reset();
        return kept.brush.Get();
    }

    void fillShape(const List& list, const Item& item) {
        ComPtr<ID2D1PathGeometry> outline;
        ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(d2d->CreatePathGeometry(&outline)) || FAILED(outline->Open(&sink))) return;
        const float* xy = list.corners(item);
        const auto corner = [&](uint32_t i) { return D2D1_POINT_2F{xy[i * 2] * static_cast<float>(w), xy[i * 2 + 1] * static_cast<float>(h)}; };
        // An outline that is a plain rectangle is painted in a way of its own, and there a blend is a level off in some areas. With one corner
        // more, in the middle of its longest edge, it is painted like all other shapes.
        uint32_t split = item.count;
        float longest = 0;
        for (uint32_t i = 0; i < item.count && item.flags & 1 && !options.sharedTextSizes; ++i) {
            const D2D1_POINT_2F a = corner(i), b = corner((i + 1) % item.count);
            if (a.x != b.x && a.y != b.y) {
                split = item.count;
                break;
            }
            if (const float length = std::fabs(a.x - b.x) + std::fabs(a.y - b.y); length > longest) longest = length, split = i;
        }
        sink->SetFillMode(D2D1_FILL_MODE_WINDING);
        sink->BeginFigure(corner(0), D2D1_FIGURE_BEGIN_FILLED);
        for (uint32_t i = 0; i < item.count; ++i) {
            const D2D1_POINT_2F a = corner(i), b = corner((i + 1) % item.count);
            if (i) sink->AddLine(a);
            if (i == split) sink->AddLine({(a.x + b.x) / 2.f, (a.y + b.y) / 2.f});
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (FAILED(sink->Close())) return;
        ID2D1Brush* with = item.flags & 1 ? blendOf(item) : nullptr;
        if (!with) brush->SetColor(colourOf(item.colour)), with = brush.Get();
        target->FillGeometry(outline.Get(), with, nullptr);
    }

    // ---- pictures -------------------------------------------------------------------------------------------------------
    void placePicture(const Item& item, const Use& use) {
        const Pixels& p = *use.copy->pixels;
        Shown& kept = shown[use.copy->serial];
        kept.state = state;
        if (!kept.bitmap) {
            const D2D1_BITMAP_PROPERTIES how{{DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96.f, 96.f};
            if (FAILED(target->CreateBitmap({static_cast<UINT32>(p.w), static_cast<UINT32>(p.h)}, p.at.get(), static_cast<UINT32>(p.w) * 4, &how, &kept.bitmap))) kept.bitmap.Reset();
        }
        if (!kept.bitmap) return;
        const D2D1_RECT_F to{use.left, use.top, use.right, use.bottom};
        const D2D1_RECT_F from{static_cast<float>(use.x), static_cast<float>(use.y), static_cast<float>(use.x + use.w), static_cast<float>(use.y + use.h)};
        target->DrawBitmap(kept.bitmap.Get(), &to, static_cast<float>(item.colour & 0xFF) / 255.f,
                           use.exact ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &from);
    }

    // ---- one pass -------------------------------------------------------------------------------------------------------
    void paintItem(const Spot& s) {
        const Item& item = *s.item;
        const List& list = *s.layer->list;
        switch (item.kind) {
            case Kind::rect: {
                const D2D1_RECT_F r{static_cast<float>(edgeAt(item.n[0], w)), static_cast<float>(edgeAt(item.n[1], h)), static_cast<float>(edgeAt(item.n[0] + item.n[2], w)),
                                    static_cast<float>(edgeAt(item.n[1] + item.n[3], h))};
                if (r.right <= r.left || r.bottom <= r.top) return;
                brush->SetColor(colourOf(item.colour));
                target->FillRectangle(&r, brush.Get());
                return;
            }
            case Kind::text:
                if (Layout* text = layoutOf(list, item)) {
                    const float hang = item.align ? static_cast<float>(w) : 0.f;
                    const D2D1_POINT_2F origin{item.n[0] * static_cast<float>(w) - hang, item.n[1] * static_cast<float>(h)};
                    if (text->size >= kOutlines && !options.sharedTextSizes && placeLarge(item, *text, s.box, origin)) return;
                    brush->SetColor(colourOf(item.colour));
                    target->DrawTextLayout(origin, text->layout.Get(), brush.Get());
                }
                return;
            case Kind::picture:
                if (s.use && s.use->copy) placePicture(item, *s.use);
                return;
            case Kind::shape: fillShape(list, item); return;
            case Kind::name: placeName(list, item); return;
        }
    }

    HRESULT passPlain(const std::vector<Area>& areas) {
        plain->tidy();
        for (const Area& a : areas) {
            plain->clear(a, groundPixels, groundRow);
            for (const Spot& s : spots) {
                const Area on = plain::Painter::cut(s.box, a);
                if (on.right <= on.left || on.bottom <= on.top) continue;
                const Item& item = *s.item;
                const List& list = *s.layer->list;
                switch (item.kind) {
                    case Kind::rect: plain->rect(item, s.box, on); break;
                    case Kind::text: plain->text(list, item, pixelsOf(item.n[2]), on); break;
                    case Kind::picture:
                        if (s.use && s.use->copy) plain->picture(item, *s.use, on);
                        break;
                    case Kind::shape: plain->shape(list, item, s.box, on); break;
                    case Kind::name: {
                        const int quarters = quartersOf(item, h);
                        const float px = static_cast<float>(quarters) / 4.f;
                        if (const NameSize* size = nameSize({std::wstring(list.letters(item), item.count), quarters, item.flags, item.weight}))
                            plain->name(list, item, px, size->w, size->h, rimOf(px), state, kMostNames, on);
                        break;
                    }
                }
            }
        }
        return S_OK;
    }

    HRESULT pass(const std::vector<Area>& areas) {
        if (kind == 3) return passPlain(areas);
        largeBytes = 0;
        target->BeginDraw();
        for (const Area& a : areas) {
            const D2D1_RECT_F clip{static_cast<float>(a.left), static_cast<float>(a.top), static_cast<float>(a.right), static_cast<float>(a.bottom)};
            target->PushAxisAlignedClip(&clip, D2D1_ANTIALIAS_MODE_ALIASED);
            target->Clear(D2D1_COLOR_F{0, 0, 0, 0});
            if (groundBitmap) {
                const D2D1_RECT_F all{0, 0, static_cast<float>(w), static_cast<float>(h)};
                target->DrawBitmap(groundBitmap.Get(), &all, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &all);
            }
            for (const Spot& s : spots)
                if (s.box.left < a.right && a.left < s.box.right && s.box.top < a.bottom && a.top < s.box.bottom) paintItem(s);
            target->PopAxisAlignedClip();
        }
        return target->EndDraw();
    }
};

Painter::Painter() : parts_(std::make_unique<Parts>()) {}
Painter::~Painter() = default;

bool Painter::open(const PainterOptions& options) {
    Parts& p = *parts_;
    p.options = options;
    if (p.isOpen) return true;
    if (options.target == 3) {
        if (p.goPlain()) return p.isOpen = true;
        p.say("painter: no device context: nothing will be drawn");
        return false;
    }
    // Loaded by hand and only from the system's folder: without them the hook still runs, and a file of that name beside the game is not taken.
    const HMODULE d2d = LoadLibraryExW(L"d2d1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), write = LoadLibraryExW(L"dwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using MakeD2d = HRESULT(WINAPI*)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
    using MakeWrite = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
    const auto makeD2d = d2d ? reinterpret_cast<MakeD2d>(reinterpret_cast<void*>(GetProcAddress(d2d, "D2D1CreateFactory"))) : nullptr;
    const auto makeWrite = write ? reinterpret_cast<MakeWrite>(reinterpret_cast<void*>(GetProcAddress(write, "DWriteCreateFactory"))) : nullptr;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    p.com = SUCCEEDED(com);
    HRESULT hr = makeD2d && makeWrite ? S_OK : HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    if (SUCCEEDED(hr)) hr = makeD2d(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, reinterpret_cast<void**>(p.d2d.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = makeWrite(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(p.write.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&p.wic));
    if (FAILED(hr)) {
        const bool other = options.target == 0 && p.goPlain();
        p.say("painter: Direct2D, DirectWrite or WIC is missing (0x%08X): %s", static_cast<unsigned>(hr), other ? "the plain painter takes over" : "nothing will be drawn");
        return p.isOpen = other;
    }
    p.kind = options.target == 2 ? 2 : 1;
    return p.isOpen = true;
}

bool Painter::size(int w, int h) {
    Parts& p = *parts_;
    if (w < 1 || h < 1 || w > kMostSide || h > kMostSide) return false;
    if (w == p.w && h == p.h) return true;
    p.letGo();
    p.layouts.clear(), p.formats.clear(), p.nameSizes.clear(), p.reaches.clear();
    p.w = w, p.h = h, p.row = (w + kRowStep - 1) / kRowStep * kRowStep;
    p.groundPixels = nullptr;
    p.notBefore = 0;  // a new size comes at once
    return true;
}

bool Painter::box(const List& list, const Item& item, const Use* use, float out[4]) {
    Parts& p = *parts_;
    const float W = static_cast<float>(p.w), H = static_cast<float>(p.h);
    const auto set = [out](float l, float t, float r, float b) { out[0] = l, out[1] = t, out[2] = r, out[3] = b; return true; };
    switch (item.kind) {
        case Kind::rect:
            return set(static_cast<float>(edgeAt(item.n[0], p.w)), static_cast<float>(edgeAt(item.n[1], p.h)), static_cast<float>(edgeAt(item.n[0] + item.n[2], p.w)),
                       static_cast<float>(edgeAt(item.n[1] + item.n[3], p.h)));
        case Kind::picture:
            if (!use) return set(0, 0, 0, 0);
            return use->known && set(use->left, use->top, use->right, use->bottom);
        case Kind::text: {
            if (p.plain) {
                const plain::TextBox b = p.plain->textBox(list, item, p.pixelsOf(item.n[2]));
                return set(b.left, b.top, b.right, b.bottom);
            }
            const Layout* text = p.write ? p.layoutOf(list, item) : nullptr;
            const float x = item.n[0] * W, y = item.n[1] * H;
            return text && set(x + text->left, y + text->top, x + text->right, y + text->bottom);
        }
        case Kind::shape: {
            const float* xy = list.corners(item);
            float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
            for (uint32_t i = 0; i < item.count; ++i) {
                l = std::min(l, xy[i * 2]), r = std::max(r, xy[i * 2]);
                t = std::min(t, xy[i * 2 + 1]), b = std::max(b, xy[i * 2 + 1]);
            }
            return set(l * W - 2.f, t * H - 2.f, r * W + 2.f, b * H + 2.f);
        }
        case Kind::name: {
            const NameSize* size = p.write || p.plain ? p.nameSize({std::wstring(list.letters(item), item.count), Parts::quartersOf(item, p.h), item.flags, item.weight}) : nullptr;
            if (!size) return false;
            const float a = item.n[3] * 0.0174532925f, c = std::fabs(std::cos(a)), s = std::fabs(std::sin(a));
            const float halfW = (size->w * c + size->h * s) / 2.f + 3.f, halfH = (size->w * s + size->h * c) / 2.f + 3.f, x = item.n[0] * W, y = item.n[1] * H;
            return set(x - halfW, y - halfH, x + halfW, y + halfH);
        }
    }
    return false;
}

// The kept boxes of this list. Items that were there before, at the front or at the back, keep theirs.
const std::vector<Area>& Painter::reachOf(const Layer& layer) {
    Parts& p = *parts_;
    auto kept = std::find_if(p.reaches.begin(), p.reaches.end(), [&](const Reach& r) { return r.source == layer.source; });
    if (kept == p.reaches.end()) kept = p.reaches.insert(kept, Reach{}), kept->source = layer.source;
    kept->state = p.state;
    const std::vector<Item>& items = layer.list->items();
    std::vector<uint64_t>& checks = kept->checks;
    const size_t now = items.size(), old = checks.size(), most = std::min(now, old);
    if (now == old && kept->check == layer.list->check()) return kept->at;
    kept->check = 0;
    size_t front = 0, back = 0;
    while (front < most && checks[front] == items[front].check) ++front;
    while (back < most - front && checks[old - 1 - back] == items[now - 1 - back].check) ++back;
    const auto from = static_cast<std::ptrdiff_t>(front);
    if (now > old) checks.insert(checks.begin() + from, now - old, 0), kept->at.insert(kept->at.begin() + from, now - old, Area{});
    if (now < old) checks.erase(checks.begin() + from, checks.begin() + from + static_cast<std::ptrdiff_t>(old - now)), kept->at.erase(kept->at.begin() + from, kept->at.begin() + from + static_cast<std::ptrdiff_t>(old - now));
    for (size_t i = front; i < now - back; ++i) {
        if (now == old && checks[i] == items[i].check) continue;
        checks[i] = items[i].check, kept->at[i] = {};
        float box[4];
        if (items[i].kind == Kind::picture) continue;
        if (!box4(layer, items[i], nullptr, box)) kept->at[i] = {0, 0, p.w, p.h};  // nobody knows
        else if (!onWindow(box, p.w, p.h, kept->at[i])) kept->at[i] = {};
    }
    kept->names = std::any_of(items.begin(), items.end(), [](const Item& i) { return i.kind == Kind::name; });
    kept->check = layer.list->check();
    return kept->at;
}

bool Painter::paint(const Layer* layers, size_t count, const Area* areas, size_t areaCount) {
    Parts& p = *parts_;
    painted_.clear();
    if (!p.isOpen || p.off || !p.w || pause()) return false;
    try {
        if (!p.ready) {
            const HRESULT hr = p.make();
            if (FAILED(hr)) {
                p.lost(hr);
                return false;
            }
        }
        if (!areas || !areaCount || !p.whole) painted_.push_back({0, 0, p.w, p.h});
        else
            for (size_t i = 0; i < areaCount; ++i) {
                const Area a{std::max(0, areas[i].left), std::max(0, areas[i].top), std::min(p.w, areas[i].right), std::min(p.h, areas[i].bottom)};
                if (a.right > a.left && a.bottom > a.top) painted_.push_back(a);
            }
        if (painted_.empty()) return true;
        Area reach = painted_[0];
        for (const Area& a : painted_) reach = {std::min(reach.left, a.left), std::min(reach.top, a.top), std::max(reach.right, a.right), std::max(reach.bottom, a.bottom)};
        const auto touched = [&](const Area& at) { return at.left < reach.right && reach.left < at.right && at.top < reach.bottom && reach.top < at.bottom; };

        ++p.state;
        p.spots.clear();
        for (size_t l = 0; l < count; ++l) {
            const Layer& layer = layers[l];
            if (!layer.list) continue;
            const std::vector<Item>& items = layer.list->items();
            const std::vector<Area>& at = reachOf(layer);
            size_t from = 0;
            const auto until = [&](size_t end) {
                for (; from < end; ++from)
                    if (touched(at[from])) p.spots.push_back({&layer, &items[from], nullptr, at[from]});
            };
            for (const Use& use : layer.uses) {
                if (use.item >= items.size() || items[use.item].kind != Kind::picture || !use.copy) continue;
                until(use.item);
                if (const auto kept = p.shown.find(use.copy->serial); kept != p.shown.end()) kept->second.state = p.state;
                float box[4];
                Area on{0, 0, p.w, p.h};
                if ((!box4(layer, items[use.item], &use, box) || onWindow(box, p.w, p.h, on)) && touched(on)) p.spots.push_back({&layer, &items[use.item], &use, on});
            }
            until(items.size());
        }
        if (p.groundPixels && !p.groundBitmap && p.kind != 3) {
            const D2D1_BITMAP_PROPERTIES how{{DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96.f, 96.f};
            p.target->CreateBitmap({static_cast<UINT32>(p.w), static_cast<UINT32>(p.h)}, p.groundPixels, static_cast<UINT32>(p.groundRow * 4), &how, &p.groundBitmap);
        }
        HRESULT hr = p.pass(painted_);
        if (p.options.endOfPass) hr = p.options.endOfPass(p.options.with, hr);
        if (FAILED(hr)) {
            painted_.clear();
            p.lost(hr);
            return false;
        }
        p.whole = p.good[p.kind] = true;
        p.failures = 0;
        tidy(layers, count);
        return true;
    } catch (const std::bad_alloc&) {
        painted_.clear();
        p.reaches.clear();
        p.lost(E_OUTOFMEMORY);
        return false;
    }
}

// After a pass: what nobody uses any more goes. What the lists hold outside of the painted areas counts as used.
void Painter::tidy(const Layer* layers, size_t count) {
    Parts& p = *parts_;
    p.reaches.erase(std::remove_if(p.reaches.begin(), p.reaches.end(), [&](const Reach& r) { return r.state != p.state; }), p.reaches.end());
    for (auto* pictures : {&p.shown, &p.large})
        for (auto it = pictures->begin(); it != pictures->end();) it = it->second.state + 1 < p.state ? pictures->erase(it) : std::next(it);
    if (p.formats.size() > 512) p.formats.clear();
    if (p.blends.size() > kMostBlends) trim(p.blends, p.state, kMostBlends);
    if (std::none_of(p.reaches.begin(), p.reaches.end(), [](const Reach& r) { return r.names; })) p.names.clear();
    const bool texts = p.layouts.size() > kMostLayouts || p.state % 8 == 0, names = p.nameSizes.size() > kMostNameSizes;
    if (!texts && !names) return;
    for (size_t l = 0; l < count; ++l)
        for (size_t i = 0; layers[l].list && i < layers[l].list->items().size(); ++i) {
            const Item& item = layers[l].list->items()[i];
            float box[4];
            if ((item.kind == Kind::text && texts) || (item.kind == Kind::name && names)) box4(layers[l], item, nullptr, box);  // asking makes it young again
        }
    if (texts) trim(p.layouts, p.state, kMostLayouts);
    if (names) trim(p.nameSizes, p.state, kMostNameSizes);
}

bool Painter::box4(const Layer& layer, const Item& item, const Use* use, float out[4]) { return box(*layer.list, item, use, out); }

float Painter::textSize(float px, int align, int family, int weight) { return parts_->sizeFor(px, align, family, weight); }

uint64_t Painter::pause() const {
    const uint64_t now = parts_->now();
    return parts_->notBefore > now ? parts_->notBefore - now : 0;
}
bool Painter::dead() const { return !parts_->isOpen || parts_->off; }
int Painter::target() const { return parts_->ready ? parts_->kind : 0; }
void Painter::startAgain() { parts_->letGo(); }

void Painter::ground(const uint32_t* bgra, size_t row) {
    parts_->groundPixels = bgra, parts_->groundRow = row;
    parts_->groundBitmap.Reset();
    parts_->whole = false;
}

Painter::Counts Painter::counts() const { return {parts_->layouts.size(), parts_->blends.size(), parts_->plain ? parts_->plain->names() : parts_->names.size(), parts_->shown.size()}; }

Painter::View Painter::view() {
    Parts& p = *parts_;
    View out;
    if (!p.whole) return out;
    if (p.kind == 3) {
        out.pixels_ = p.plain->pixels(), out.row_ = static_cast<size_t>(p.row);
        return out;
    }
    if (p.kind == 2) {
        GdiFlush();
        out.pixels_ = p.bits, out.row_ = static_cast<size_t>(p.row);
        return out;
    }
    const WICRect all{0, 0, p.row, p.h};
    ComPtr<IWICBitmapLock> lock;
    UINT stride = 0, bytes = 0;
    BYTE* data = nullptr;
    if (FAILED(p.picture->Lock(&all, WICBitmapLockRead, &lock)) || FAILED(lock->GetStride(&stride)) || FAILED(lock->GetDataPointer(&bytes, &data))) return out;
    out.pixels_ = reinterpret_cast<const uint32_t*>(data), out.row_ = stride / 4;
    out.lock_ = lock.Detach();
    return out;
}

Painter::View::View(View&& other) noexcept : pixels_(other.pixels_), row_(other.row_), lock_(other.lock_) { other.pixels_ = nullptr, other.lock_ = nullptr; }
Painter::View::~View() {
    if (lock_) static_cast<IWICBitmapLock*>(lock_)->Release();
}

}  // namespace vinco
