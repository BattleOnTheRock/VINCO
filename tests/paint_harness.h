// For every program that paints without the game: fill a list, paint it with the hook's own painter, save, read and compare
// pictures, write a list to a file and paint it again later. Link hook/draw_list.cpp, painter.cpp, pictures.cpp and damage.cpp.
//   vtest::Stage stage;  stage.open();  stage.size(1920, 1080);  stage.list.rect(...);  vtest::Image seen;  stage.paint(seen);
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "../hook/damage.h"
#include "../hook/draw_list.h"
#include "../hook/painter.h"
#include "../hook/pictures.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace vtest {

using Microsoft::WRL::ComPtr;

// ---- pictures in memory and as PNG --------------------------------------------------------------------------------------
struct Image {  // BGRA, colours multiplied by their alpha
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    void size(int width, int height) { w = width, h = height, px.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0); }
    uint32_t& at(int x, int y) { return px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
    const uint32_t& at(int x, int y) const { return px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
};

inline IWICImagingFactory* wicFactory() {
    static ComPtr<IWICImagingFactory>* const factory = [] {
        (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        auto* f = new ComPtr<IWICImagingFactory>;  // lives as long as the program: COM may be gone when statics end
        (void)CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f->GetAddressOf()));
        return f;
    }();
    return factory->Get();
}

inline bool savePng(const std::filesystem::path& path, const Image& image) {
    IWICImagingFactory* wic = wicFactory();
    ComPtr<IWICBitmap> bitmap;
    ComPtr<IWICFormatConverter> plain;  // a PNG holds colours that are not multiplied
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    const UINT w = static_cast<UINT>(image.w), h = static_cast<UINT>(image.h);
    return wic && SUCCEEDED(wic->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, w * 4, w * h * 4, reinterpret_cast<BYTE*>(const_cast<uint32_t*>(image.px.data())), &bitmap)) &&
           SUCCEEDED(wic->CreateFormatConverter(&plain)) && SUCCEEDED(plain->Initialize(bitmap.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
           SUCCEEDED(wic->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
           SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) && SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
           SUCCEEDED(frame->SetSize(w, h)) && SUCCEEDED(frame->SetPixelFormat(&format)) && SUCCEEDED(frame->WriteSource(plain.Get(), nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
}

inline bool loadImage(const std::filesystem::path& path, Image& out) {
    IWICImagingFactory* wic = wicFactory();
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> turned;
    UINT w = 0, h = 0;
    if (!wic || FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) || FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) ||
        FAILED(wic->CreateFormatConverter(&turned)) || FAILED(turned->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return false;
    out.size(static_cast<int>(w), static_cast<int>(h));
    return SUCCEEDED(turned->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(out.px.data())));
}

// ---- comparing ----------------------------------------------------------------------------------------------------------
inline int levels(uint32_t a, uint32_t b) {  // the largest difference of one channel
    int most = 0;
    for (int s = 0; a != b && s < 32; s += 8) most = std::max(most, std::abs(static_cast<int>(a >> s & 0xFF) - static_cast<int>(b >> s & 0xFF)));
    return most;
}

struct Difference {
    size_t pixels = 0;
    int largest = 0;
    vinco::Area box;
    void add(int x, int y, int level) {
        box = pixels ? vinco::Area{std::min(box.left, x), std::min(box.top, y), std::max(box.right, x + 1), std::max(box.bottom, y + 1)} : vinco::Area{x, y, x + 1, y + 1};
        ++pixels, largest = std::max(largest, level);
    }
    std::string text() const {
        char line[120];
        std::snprintf(line, sizeof line, "%zu px, largest %d, box (%d, %d, %d, %d)", pixels, largest, box.left, box.top, box.right, box.bottom);
        return line;
    }
};

inline Difference compare(const Image& a, const Image& b) {
    Difference d;
    if (a.w != b.w || a.h != b.h) d.pixels = std::max(a.px.size(), b.px.size()), d.largest = 255, d.box = {0, 0, a.w, a.h};
    else if (a.px != b.px)
        for (int y = 0; y < a.h; ++y)
            for (int x = 0; x < a.w; ++x)
                if (const int level = levels(a.at(x, y), b.at(x, y))) d.add(x, y, level);
    return d;
}

inline const char* nameOf(vinco::Kind kind) {
    static const char* const names[] = {"rectangles", "texts", "pictures", "shapes", "names"};
    return names[static_cast<int>(kind)];
}

// ---- the ground of the page renderer ------------------------------------------------------------------------------------
// 54 bands, or a picture stretched over the whole page. The colours lie between two of the steps a pixel has, so Direct2D rounds them.
inline bool paintGround(Image& out, int w, int h, const Image* picture = nullptr) {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IWICBitmap> bitmap;
    ComPtr<ID2D1RenderTarget> target;
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (!wicFactory() || FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf())) ||
        FAILED(wicFactory()->CreateBitmap(static_cast<UINT>(w), static_cast<UINT>(h), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap)) ||
        FAILED(factory->CreateWicBitmapRenderTarget(bitmap.Get(), props, &target)))
        return false;
    const float W = static_cast<float>(w), H = static_cast<float>(h);
    target->BeginDraw();
    target->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 1.f));
    if (picture) {
        ComPtr<ID2D1Bitmap> stretched;
        if (SUCCEEDED(target->CreateBitmap(D2D1::SizeU(static_cast<UINT>(picture->w), static_cast<UINT>(picture->h)), picture->px.data(), static_cast<UINT>(picture->w) * 4,
                                           D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f), &stretched)))
            target->DrawBitmap(stretched.Get(), D2D1::RectF(0, 0, W, H), 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    } else {
        for (int i = 0; i < 54; ++i) {
            const float t = static_cast<float>(i) / 53.f;
            ComPtr<ID2D1SolidColorBrush> brush;
            if (SUCCEEDED(target->CreateSolidColorBrush(D2D1::ColorF(0.05f + 0.03f * t, 0.06f + 0.03f * t, 0.09f + 0.05f * t), &brush)))
                target->FillRectangle(D2D1::RectF(0, H * static_cast<float>(i) / 54.f, W, H * static_cast<float>(i + 1) / 54.f), brush.Get());
        }
    }
    if (FAILED(target->EndDraw())) return false;
    out.size(w, h);
    return SUCCEEDED(bitmap->CopyPixels(nullptr, static_cast<UINT>(w) * 4, static_cast<UINT>(out.px.size() * 4), reinterpret_cast<BYTE*>(out.px.data())));
}

// ---- a painter with its pictures ----------------------------------------------------------------------------------------
class Stage {
public:
    vinco::List list;  // for programs with one list; any other can be painted, too
    vinco::Painter painter;
    std::unique_ptr<vinco::Pictures> pictures;
    int w = 0, h = 0;

    bool open(const vinco::PainterOptions& options = {}, const vinco::PictureOptions& pictureOptions = {}) {
        pictures = std::make_unique<vinco::Pictures>(pictureOptions);
        return painter.open(options);
    }
    bool size(int width, int height) { return w = width, h = height, painter.size(width, height); }

    // What lies under the lists: nothing, as in the game (null), or the ground of the page renderer: its bands (empty) or this picture.
    // False: no such picture.
    bool ground(const std::filesystem::path* picture) {
        painter.ground(nullptr, 0);
        ground_ = {}, groundPicture_ = {}, grounded_ = picture != nullptr;
        groundPath_ = picture ? picture->wstring() : std::wstring();
        return groundPath_.empty() || loadImage(groundPath_, groundPicture_);
    }

    // Pictures whose origin a written list can name. Those below `home` are named from there on, so that the folder may move.
    std::filesystem::path home;
    int file(const std::filesystem::path& path) {
        const auto known = files_.find(path.wstring());
        if (known != files_.end()) return known->second;
        const int id = pictures->fromFile(path.wstring());
        if (id >= 0) files_[path.wstring()] = id, origins_[id].path = path.wstring();
        return id;
    }
    int memory() {
        const int id = pictures->fromMemory();
        origins_[id] = {};
        return id;
    }
    bool fill(int id, const Image& image) {
        if (!pictures->fill(id, image.px.data(), image.w, image.h)) return false;
        origins_[id].pixels = image;
        return true;
    }

    // Waits for all pictures and paints everything, or only `areas`.
    bool paint(const vinco::List& what, Image& out, const std::vector<vinco::Area>& areas = {}) {
        plan(what);
        return prepareGround() && painter.paint(&layer, 1, areas.data(), areas.size()) && read(out);
    }
    bool paint(Image& out) { return paint(list, out); }
    void plan(const vinco::List& what) {
        layer.list = &what;
        plan(&layer, 1);
    }
    // Several lists, one on top of the other.
    bool paint(vinco::Layer* layers, size_t count, Image& out) {
        plan(layers, count);
        return prepareGround() && painter.paint(layers, count) && read(out);
    }
    void plan(vinco::Layer* layers, size_t count) {
        for (int again = 0; again < 2; ++again) pictures->plan(layers, count, w, h), pictures->settle();
        pictures->plan(layers, count, w, h);
    }
    bool read(Image& out) {
        const vinco::Painter::View view = painter.view();
        if (!view.pixels()) return false;
        out.size(w, h);
        for (int y = 0; y < h; ++y) std::memcpy(&out.at(0, y), view.pixels() + static_cast<size_t>(y) * view.row(), static_cast<size_t>(w) * 4);
        return true;
    }
    vinco::Layer layer;  // the last list with what its pictures used

    // Where two pictures of the layer differ, for each kind of item: a pixel counts for the topmost item over it.
    std::map<vinco::Kind, Difference> explain(const Image& a, const Image& b) {
        std::map<vinco::Kind, Difference> out;
        if (a.w != b.w || a.h != b.h || !layer.list) return out;
        const std::vector<vinco::Item>& items = layer.list->items();
        std::vector<vinco::Area> boxes(items.size());
        for (size_t i = 0, next = 0; i < items.size(); ++i) {
            const vinco::Use* use = items[i].kind == vinco::Kind::picture && next < layer.uses.size() ? &layer.uses[next++] : nullptr;
            float box[4];
            if (painter.box(*layer.list, items[i], use, box) && !vinco::onWindow(box, w, h, boxes[i])) boxes[i] = {};
        }
        for (int y = 0; y < a.h; ++y)
            for (int x = 0; x < a.w; ++x) {
                const int level = levels(a.at(x, y), b.at(x, y));
                if (!level) continue;
                for (size_t i = items.size(); i-- > 0;)
                    if (x >= boxes[i].left && x < boxes[i].right && y >= boxes[i].top && y < boxes[i].bottom) {
                        out[items[i].kind].add(x, y, level);
                        break;
                    }
            }
        return out;
    }

    // ---- a list as a file: header, name of the ground, sizes of texts, items, letters, corners, then where each picture comes from.
    // The sizes of texts matter only to a painter with sharedTextSizes: who was asked first does.
    bool write(const std::filesystem::path& path, const vinco::List& what) {
        File f(path, L"wb");
        if (!f.file) return false;
        const std::vector<vinco::Item>& items = what.items();
        std::vector<Size> sizes;
        std::vector<int> ids;
        for (const vinco::Item& i : items) {
            if (i.kind == vinco::Kind::text) sizes.push_back({painter.textSize(std::max(6.f, i.n[2] * static_cast<float>(h)), i.align, i.family, i.weight), i.align, i.family, i.weight});
            if (i.kind == vinco::Kind::picture && std::find(ids.begin(), ids.end(), i.picture) == ids.end()) ids.push_back(i.picture);
        }
        const Header head{kMagic, sizeof(vinco::Item), w, h, static_cast<uint32_t>(sizes.size()), static_cast<uint32_t>(items.size()), static_cast<uint32_t>(ids.size()),
                          grounded_ ? static_cast<uint32_t>(groundPath_.size()) + 1 : 0, what.check()};
        f.put(&head, sizeof head), f.put(groundPath_.data(), groundPath_.size() * sizeof(wchar_t)), f.put(sizes.data(), sizes.size() * sizeof(Size));
        for (const vinco::Item& i : items) {
            f.put(&i, sizeof i);
            if (i.kind == vinco::Kind::text || i.kind == vinco::Kind::name) f.put(what.letters(i), i.count * sizeof(wchar_t));
            if (i.kind == vinco::Kind::shape) f.put(what.corners(i), size_t{i.count} * 2 * sizeof(float));
        }
        for (const int id : ids) {
            const Origin& o = origins_[id];
            const std::wstring name = named(o.path);
            const int32_t kind[4] = {id, static_cast<int32_t>(name.size()), o.pixels.w, o.pixels.h};
            f.put(kind, sizeof kind), f.put(name.data(), name.size() * sizeof(wchar_t)), f.put(o.pixels.px.data(), o.pixels.px.size() * 4);
        }
        return f.good;
    }

    // Fills `out` through the same calls as a plugin would, makes the pictures on this stage and puts the ground of then under it.
    // False: no such file, or the list is not the same one.
    bool readList(const std::filesystem::path& path, vinco::List& out) {
        File f(path, L"rb");
        Header head{};
        if (!f.file || !f.get(&head, sizeof head) || head.magic != kMagic || head.itemSize != sizeof(vinco::Item) || head.items > vinco::List::kMostItems || head.sizes > head.items || head.ground > 32767)
            return false;
        size(head.w, head.h);
        std::wstring under(head.ground ? head.ground - 1 : 0, L'\0');
        if (!f.get(under.data(), under.size() * sizeof(wchar_t))) return false;
        const std::filesystem::path underFile(under);
        if (!ground(head.ground ? &underFile : nullptr)) return false;
        for (uint32_t k = 0; k < head.sizes; ++k) {
            Size s{};
            if (!f.get(&s, sizeof s)) return false;
            painter.textSize(s.px, s.align, s.family, s.weight);
        }
        struct Raw { vinco::Item item; std::string text; std::vector<float> corners; };
        std::vector<Raw> raw(head.items);
        for (Raw& r : raw) {
            if (!f.get(&r.item, sizeof r.item) || r.item.count > vinco::List::kMostLetters) return false;
            if (r.item.kind == vinco::Kind::text || r.item.kind == vinco::Kind::name) {
                std::wstring wide(r.item.count, L'\0');
                if (!f.get(wide.data(), wide.size() * sizeof(wchar_t))) return false;
                r.text.resize(wide.size() * 3);
                r.text.resize(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), r.text.data(), static_cast<int>(r.text.size()), nullptr, nullptr))));
            }
            if (r.item.kind == vinco::Kind::shape && (r.corners.resize(size_t{r.item.count} * 2), !f.get(r.corners.data(), r.corners.size() * sizeof(float)))) return false;
        }
        std::map<int, int> numbers;
        for (uint32_t k = 0; k < head.pictures; ++k) {
            int32_t kind[4];
            if (!f.get(kind, sizeof kind) || kind[1] < 0 || kind[1] > 32767 || kind[2] < 0 || kind[3] < 0 || kind[2] > 16384 || kind[3] > 16384) return false;
            std::wstring name(static_cast<size_t>(kind[1]), L'\0');
            Image image;
            image.size(kind[2], kind[3]);
            if (!f.get(name.data(), name.size() * sizeof(wchar_t)) || !f.get(image.px.data(), image.px.size() * 4)) return false;
            numbers[kind[0]] = name.empty() ? memory() : file(home / name);
            if (image.w && !fill(numbers[kind[0]], image)) return false;
        }
        vinco::List same;  // with the numbers of then: has to give the check value of then
        for (vinco::List* l : {&same, &out}) {
            l->clear();
            for (const Raw& r : raw) {
                const vinco::Item& i = r.item;
                const float* n = i.n;
                const float opacity = static_cast<float>(i.colour & 0xFF) / 255.f;
                const int id = l == &out && i.kind == vinco::Kind::picture ? numbers[i.picture] : i.picture;
                switch (i.kind) {
                    case vinco::Kind::rect: l->rect(n[0], n[1], n[2], n[3], i.colour); break;
                    case vinco::Kind::text: l->text(r.text.c_str(), n[0], n[1], n[2], i.colour, i.align, i.family, i.weight); break;
                    case vinco::Kind::name: l->name(r.text.c_str(), n[0], n[1], n[2], i.colour, i.colour2, n[3], i.weight, i.flags); break;
                    case vinco::Kind::shape:
                        if (i.flags & 1) l->blend(r.corners.data(), static_cast<int>(i.count), i.colour, i.colour2, n[0], n[1], n[2], n[3]);
                        else l->shape(r.corners.data(), static_cast<int>(i.count), i.colour);
                        break;
                    case vinco::Kind::picture:
                        if (n[6] > 0) l->part(id, n[0], n[1], n[2], n[3], static_cast<int>(n[4]), static_cast<int>(n[5]), static_cast<int>(n[6]), static_cast<int>(n[7]), opacity);
                        else l->picture(id, n[0], n[1], n[2], n[3], opacity);
                        break;
                }
            }
        }
        return same.check() == head.check && same.items().size() == head.items;
    }

private:
    static constexpr uint32_t kMagic = 0x324C4B56;  // "VKL2"
    struct Header { uint32_t magic, itemSize; int32_t w, h; uint32_t sizes, items, pictures, ground; uint64_t check; };
    struct Size { float px; int32_t align, family, weight; };
    struct Origin { std::wstring path; Image pixels; };
    struct File {
        FILE* file = nullptr;
        bool good = true;
        File(const std::filesystem::path& path, const wchar_t* how) { if (_wfopen_s(&file, path.c_str(), how)) file = nullptr; }
        ~File() { if (file) std::fclose(file); }
        File(const File&) = delete;
        File& operator=(const File&) = delete;
        void put(const void* p, size_t bytes) { good &= !bytes || std::fwrite(p, 1, bytes, file) == bytes; }
        bool get(void* p, size_t bytes) { return !bytes || std::fread(p, 1, bytes, file) == bytes; }
    };
    bool prepareGround() {
        if (!grounded_ || (ground_.w == w && ground_.h == h)) return true;
        if (!paintGround(ground_, w, h, groundPicture_.w ? &groundPicture_ : nullptr)) return false;
        painter.ground(ground_.px.data(), static_cast<size_t>(w));
        return true;
    }
    std::wstring named(const std::wstring& path) const {
        const std::wstring in = home.empty() ? std::wstring() : (home / L"").wstring();
        return !in.empty() && path.compare(0, in.size(), in) == 0 ? path.substr(in.size()) : path;
    }
    bool grounded_ = false;
    std::wstring groundPath_;
    Image ground_, groundPicture_;
    std::map<std::wstring, int> files_;
    std::map<int, Origin> origins_;
};

}  // namespace vtest
