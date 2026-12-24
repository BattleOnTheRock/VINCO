// PNG files and labelled sheets for the test programs (WIC and GDI). Points are 32-bit BGRA; in files the colour is not multiplied by the alpha.
#pragma once
#include <windows.h>
#include <wincodec.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct Picture {
    int width = 0, height = 0;
    std::vector<uint32_t> points;
};

template <class T> class Com {
public:
    ~Com() { if (p_) p_->Release(); }
    T** operator&() { return &p_; }
    T* operator->() const { return p_; }
    T* get() const { return p_; }

private:
    T* p_ = nullptr;
};

inline IWICImagingFactory* wic() {
    static IWICImagingFactory* factory = [] {
        IWICImagingFactory* f = nullptr;
        (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        (void)CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
        return f;
    }();
    return factory;
}

inline bool readPng(const std::wstring& path, Picture& out) {
    Com<IWICBitmapDecoder> file;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> plain;
    UINT w = 0, h = 0;
    if (!wic() || FAILED(wic()->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &file)) || FAILED(file->GetFrame(0, &frame)) ||
        FAILED(wic()->CreateFormatConverter(&plain)) ||
        FAILED(plain->Initialize(frame.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(plain->GetSize(&w, &h)))
        return false;
    out.width = static_cast<int>(w), out.height = static_cast<int>(h);
    out.points.resize(size_t{w} * h);
    return SUCCEEDED(plain->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(out.points.data())));
}

inline bool writePng(const std::wstring& path, const Picture& in) {
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> file;
    Com<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    const UINT w = static_cast<UINT>(in.width), h = static_cast<UINT>(in.height);
    return wic() && SUCCEEDED(wic()->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
           SUCCEEDED(wic()->CreateEncoder(GUID_ContainerFormatPng, nullptr, &file)) && SUCCEEDED(file->Initialize(stream.get(), WICBitmapEncoderNoCache)) &&
           SUCCEEDED(file->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->SetSize(w, h)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
           SUCCEEDED(frame->WritePixels(h, w * 4, w * h * 4, reinterpret_cast<BYTE*>(const_cast<uint32_t*>(in.points.data())))) && SUCCEEDED(frame->Commit()) && SUCCEEDED(file->Commit());
}

// The module's points have their colour multiplied by the alpha; files do not.
inline Picture straight(const Picture& in) {
    Picture out = in;
    for (uint32_t& p : out.points) {
        const uint32_t a = p >> 24;
        if (a == 0 || a == 255) continue;
        uint32_t q = a << 24;
        for (int s = 0; s < 24; s += 8) q |= std::min(255u, ((p >> s & 255) * 255 + a / 2) / a) << s;
        p = q;
    }
    return out;
}

// A point laid over a background, as the menu shows it. multiplied: the colour is multiplied by the alpha already.
inline float over(uint32_t p, uint32_t background, int shift, bool multiplied) {
    const float a = static_cast<float>(p >> 24) / 255, c = static_cast<float>(p >> shift & 255), b = static_cast<float>(background >> shift & 255);
    return (multiplied ? c : c * a) + b * (1 - a);
}

// Many small pictures with their names on one sheet.
class Sheet {
public:
    static constexpr int kColumns = 6, kWidth = 320, kHeight = 176;
    static constexpr uint32_t kBackground = 0x29292F;

    void add(const std::string& name, const Picture& in) { cells_.push_back({name, shrink(in)}); }
    // Files <name>-1.png, <name>-2.png ... with at most `most` pictures each.
    bool write(const std::wstring& name, size_t most) const {
        bool good = true;
        for (size_t first = 0, number = 1; first < cells_.size(); first += most, ++number) {
            const size_t count = std::min(most, cells_.size() - first);
            Picture sheet{kColumns * kWidth, static_cast<int>((count + kColumns - 1) / kColumns) * kHeight, {}};
            sheet.points.assign(static_cast<size_t>(sheet.width) * sheet.height, 0xFF000000 | kBackground);
            for (size_t i = 0; i < count; ++i)
                for (int y = 0; y < kHeight; ++y)
                    std::copy_n(cells_[first + i].picture.points.begin() + static_cast<ptrdiff_t>(y) * kWidth, kWidth,
                                sheet.points.begin() + (static_cast<ptrdiff_t>(i / kColumns) * kHeight + y) * sheet.width + static_cast<ptrdiff_t>(i % kColumns) * kWidth);
            label(sheet, first, count);
            good = writePng(name + L"-" + std::to_wstring(number) + L".png", sheet) && good;
        }
        return good;
    }

private:
    struct Cell { std::string name; Picture picture; };

    static Picture shrink(const Picture& in) {
        Picture out{kWidth, kHeight, std::vector<uint32_t>(static_cast<size_t>(kWidth) * kHeight)};
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x) {
                const int x0 = x * in.width / kWidth, x1 = std::max(x0 + 1, (x + 1) * in.width / kWidth), y0 = y * in.height / kHeight, y1 = std::max(y0 + 1, (y + 1) * in.height / kHeight);
                uint32_t p = 0xFF000000;
                for (int s = 0; s < 24; s += 8) {
                    float sum = 0;
                    for (int j = y0; j < y1; ++j)
                        for (int i = x0; i < x1; ++i) sum += over(in.points[static_cast<size_t>(j) * in.width + i], kBackground, s, true);
                    p |= static_cast<uint32_t>(sum / static_cast<float>((x1 - x0) * (y1 - y0)) + 0.5f) << s;
                }
                out.points[static_cast<size_t>(y) * kWidth + x] = p;
            }
        return out;
    }

    void label(Picture& sheet, size_t first, size_t count) const {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), sheet.width, -sheet.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits = nullptr;
        const HDC dc = CreateCompatibleDC(nullptr);
        const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (dc && bitmap && bits) {
            const size_t bytes = sheet.points.size() * 4;
            memcpy(bits, sheet.points.data(), bytes);
            const HGDIOBJ before = SelectObject(dc, bitmap);
            const HGDIOBJ font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            for (size_t i = 0; i < count; ++i) {
                const std::string& name = cells_[first + i].name;
                TextOutA(dc, static_cast<int>(i % kColumns) * kWidth + 8, static_cast<int>(i / kColumns) * kHeight + 6, name.c_str(), static_cast<int>(name.size()));
            }
            GdiFlush();
            memcpy(sheet.points.data(), bits, bytes);
            for (uint32_t& p : sheet.points) p |= 0xFF000000;
            SelectObject(dc, font);
            SelectObject(dc, before);
        }
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
    }

    std::vector<Cell> cells_;
};
