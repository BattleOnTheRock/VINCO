#pragma once
// Pictures for the release test (2026-12-22, see release_test.h). Copies the screen area of the game's window
// and writes it as JPEG. Two ways: the window manager's copy, and when that is all black (a game that draws past it) the
// desktop duplication of the graphics driver. Runs on its own thread; the caller has COM initialised there.
// On a screen in HDR the duplication comes first: the window manager's copy cuts off all that is brighter than its white, and until
// 2026-12-25 the little map, lit rooms and streets at noon were plain white in every picture while the screen showed them well.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace vhshot {
struct Picture { int w = 0, h = 0, stride = 0; std::vector<BYTE> px; };  // BGR, 24 bit

inline std::atomic<bool> taken{false};  // the moment is caught; working it out and writing the file go on

inline bool black(const Picture& p) {
    uint64_t sum = 0;
    for (size_t i = 0; i < p.px.size(); i += 97) sum += p.px[i];
    return p.px.empty() || sum < p.px.size() / 97;  // under 1 of 255 on average
}
inline Picture sized(RECT r, int wide) {
    Picture p;
    const int w = r.right - r.left, h = r.bottom - r.top;
    p.w = std::min(w, wide), p.h = MulDiv(h, p.w, w), p.stride = (p.w * 3 + 3) & ~3;
    p.px.assign(static_cast<size_t>(p.stride) * static_cast<size_t>(p.h), 0);
    return p;
}
inline bool viaScreen(RECT r, Picture& p) {
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), p.w, -p.h, 1, 24, BI_RGB, 0, 0, 0, 0, 0};
    HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (bmp && bits) {
        const HGDIOBJ old = SelectObject(mem, bmp);
        SetStretchBltMode(mem, HALFTONE);
        ok = StretchBlt(mem, 0, 0, p.w, p.h, screen, r.left, r.top, r.right - r.left, r.bottom - r.top, SRCCOPY) != FALSE;
        GdiFlush();
        if (ok) memcpy(p.px.data(), bits, p.px.size());
        if (ok) taken = true;
        SelectObject(mem, old);
    }
    if (bmp) DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok && !black(p);
}
template <class T> struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};
// ---- a screen in HDR: linear light, 1.0 is 80 nits. White is 140 nits here, a little less than what the game takes for paper; up to half of it nothing changes, above it bends towards 1.
inline float halfToFloat(uint16_t h) {
    const int exponent = h >> 10 & 31, part = h & 1023;
    const float size = exponent == 31 ? 65504.0f : exponent ? std::ldexp(1.0f + static_cast<float>(part) / 1024.0f, exponent - 15) : std::ldexp(static_cast<float>(part), -24);
    return h & 0x8000 ? -size : size;
}
inline const std::vector<float>& halves() {  // all 65,536 of them: a picture of a 4K screen has 25 million numbers
    static const std::vector<float> all = [] {
        std::vector<float> t(65536);
        for (size_t i = 0; i < t.size(); ++i) t[i] = halfToFloat(static_cast<uint16_t>(i));
        return t;
    }();
    return all;
}
inline void toneMap(const float light[3], BYTE out[3]) {  // light and out: red, green, blue
    static const std::array<BYTE, 4097> curve = [] {
        std::array<BYTE, 4097> t{};
        for (size_t i = 0; i < t.size(); ++i) {
            const double v = static_cast<double>(i) / 4096.0;
            t[i] = static_cast<BYTE>(std::lround(255.0 * (v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - 0.055)));
        }
        return t;
    }();
    constexpr float kWhite = 140.0f / 80.0f, kBend = 0.5f;
    float c[3], most = 0;
    for (int i = 0; i < 3; ++i) c[i] = std::max(0.0f, light[i] / kWhite), most = std::max(most, c[i]);
    if (most > kBend) {
        const float x = (most - kBend) / (1 - kBend), by = (kBend + (1 - kBend) * x / (x + 1)) / most;
        for (float& v : c) v *= by;  // all three alike: the colour stays
    }
    for (int i = 0; i < 3; ++i) out[i] = curve[static_cast<size_t>(std::min(1.0f, c[i]) * 4096.0f)];
}
inline bool inHdr(IDXGIOutput* out) {
    Com<IDXGIOutput6> six;
    DXGI_OUTPUT_DESC1 d{};
    return SUCCEEDED(out->QueryInterface(IID_PPV_ARGS(&six.p))) && SUCCEEDED(six->GetDesc1(&d)) && d.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
}
inline HRESULT duplicate(IDXGIOutput* out, ID3D11Device* dev, bool hdr, IDXGIOutputDuplication** dup) {
    if (hdr) {
        Com<IDXGIOutput5> five;
        const DXGI_FORMAT want[] = {DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_B8G8R8A8_UNORM};
        const DPI_AWARENESS_CONTEXT before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // it refuses any other
        const HRESULT hr = SUCCEEDED(out->QueryInterface(IID_PPV_ARGS(&five.p))) ? five->DuplicateOutput1(dev, 0, 2, want, dup) : E_NOINTERFACE;
        if (before) SetThreadDpiAwarenessContext(before);
        return hr;
    }
    Com<IDXGIOutput1> one;
    const HRESULT hr = out->QueryInterface(IID_PPV_ARGS(&one.p));
    return FAILED(hr) ? hr : one->DuplicateOutput(dev, dup);
}
inline bool viaDuplication(RECT r, Picture& p, bool onlyHdr = false) {
    const HMONITOR want = MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
    Com<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory.p)))) return false;
    for (UINT a = 0;; ++a) {
        Com<IDXGIAdapter1> adapter;
        if (FAILED(factory->EnumAdapters1(a, &adapter.p))) return false;
        for (UINT o = 0;; ++o) {
            Com<IDXGIOutput> out;
            if (FAILED(adapter->EnumOutputs(o, &out.p))) break;
            DXGI_OUTPUT_DESC od{};
            if (FAILED(out->GetDesc(&od)) || od.Monitor != want) continue;
            const bool hdr = inHdr(out.p);
            if (onlyHdr && !hdr) return false;
            Com<ID3D11Device> dev;
            Com<ID3D11DeviceContext> ctx;
            Com<IDXGIOutputDuplication> dup;
            if (FAILED(D3D11CreateDevice(adapter.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev.p, nullptr, &ctx.p)) ||
                (FAILED(duplicate(out.p, dev.p, hdr, &dup.p)) && (onlyHdr || !hdr || FAILED(duplicate(out.p, dev.p, false, &dup.p))))) return false;
            for (int tries = 0; tries < 12; ++tries) {  // the first frames can be empty
                DXGI_OUTDUPL_FRAME_INFO info{};
                Com<IDXGIResource> res;
                const HRESULT hr = dup->AcquireNextFrame(100, &info, &res.p);
                if (hr == DXGI_ERROR_WAIT_TIMEOUT) continue;
                if (FAILED(hr)) return false;
                Com<ID3D11Texture2D> tex, copy;
                D3D11_TEXTURE2D_DESC td{};
                bool got = false;
                if (info.LastPresentTime.QuadPart && SUCCEEDED(res->QueryInterface(IID_PPV_ARGS(&tex.p)))) {
                    tex->GetDesc(&td);
                    if (td.Format == DXGI_FORMAT_B8G8R8A8_UNORM || td.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
                        td.Usage = D3D11_USAGE_STAGING, td.BindFlags = 0, td.CPUAccessFlags = D3D11_CPU_ACCESS_READ, td.MiscFlags = 0;
                        if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &copy.p))) ctx->CopyResource(copy.p, tex.p), got = true;
                    }
                }
                D3D11_MAPPED_SUBRESOURCE m{};
                if (got && SUCCEEDED(ctx->Map(copy.p, 0, D3D11_MAP_READ, 0, &m))) {
                    taken = true;
                    const float* const number = halves().data();
                    const int left = r.left - od.DesktopCoordinates.left, top = r.top - od.DesktopCoordinates.top;
                    const int w = r.right - r.left, h = r.bottom - r.top, tw = static_cast<int>(td.Width), th = static_cast<int>(td.Height);
                    for (int y = 0; y < p.h; ++y)
                        for (int x = 0; x < p.w; ++x) {  // the mean of each block of source pixels
                            const int x0 = left + MulDiv(x, w, p.w), x1 = std::max(x0 + 1, left + MulDiv(x + 1, w, p.w));
                            const int y0 = top + MulDiv(y, h, p.h), y1 = std::max(y0 + 1, top + MulDiv(y + 1, h, p.h));
                            unsigned s[3] = {}, n = 0;
                            if (td.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
                                float sum[3] = {};
                                for (int yy = std::max(0, y0); yy < std::min(th, y1); ++yy)
                                    for (int xx = std::max(0, x0); xx < std::min(tw, x1); ++xx, ++n) {
                                        const auto* px = reinterpret_cast<const uint16_t*>(static_cast<const BYTE*>(m.pData) + static_cast<size_t>(yy) * m.RowPitch) + xx * 4;
                                        for (int c = 0; c < 3; ++c) sum[c] += number[px[c]];
                                    }
                                BYTE rgb[3] = {};
                                for (float& v : sum) v = n ? v / static_cast<float>(n) : 0;
                                toneMap(sum, rgb);
                                for (int c = 0; c < 3 && n; ++c) p.px[static_cast<size_t>(y) * p.stride + x * 3 + c] = rgb[2 - c];
                                continue;
                            }
                            for (int yy = std::max(0, y0); yy < std::min(th, y1); ++yy)
                                for (int xx = std::max(0, x0); xx < std::min(tw, x1); ++xx, ++n)
                                    for (int c = 0; c < 3; ++c) s[c] += (static_cast<const BYTE*>(m.pData) + static_cast<size_t>(yy) * m.RowPitch)[xx * 4 + c];
                            for (int c = 0; c < 3 && n; ++c) p.px[static_cast<size_t>(y) * p.stride + x * 3 + c] = static_cast<BYTE>(s[c] / n);
                        }
                    ctx->Unmap(copy.p, 0);
                }
                dup->ReleaseFrame();
                if (got && !black(p)) return true;
            }
            return false;
        }
    }
}
inline bool writeJpeg(const Picture& p, const std::filesystem::path& file) {
    Com<IWICImagingFactory> wic;
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> enc;
    Com<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic.p))) &&
           SUCCEEDED(wic->CreateStream(&stream.p)) && SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
           SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc.p)) && SUCCEEDED(enc->Initialize(stream.p, WICBitmapEncoderNoCache)) &&
           SUCCEEDED(enc->CreateNewFrame(&frame.p, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
           SUCCEEDED(frame->SetSize(static_cast<UINT>(p.w), static_cast<UINT>(p.h))) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
           format == GUID_WICPixelFormat24bppBGR &&
           SUCCEEDED(frame->WritePixels(static_cast<UINT>(p.h), static_cast<UINT>(p.stride), static_cast<UINT>(p.px.size()), const_cast<BYTE*>(p.px.data()))) &&
           SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
}
// 0 no picture, 1 the window manager's copy, 2 the graphics driver's
inline int grab(RECT r, int wide, Picture& p) {
    if (r.right - r.left < 320 || r.bottom - r.top < 200) return 0;
    p = sized(r, wide);
    static bool second = false;  // once the first way was black, the second is asked first
    int way = 0;
    if (viaDuplication(r, p, true)) way = 2;
    else if (!second && viaScreen(r, p)) way = 1;
    else if (viaDuplication(r, p)) way = 2, second = true;
    else if (second && viaScreen(r, p)) way = 1;
    return way;
}
inline int write(RECT r, const std::filesystem::path& file, int wide) {
    Picture p;
    const int way = grab(r, wide, p);
    return way && writeJpeg(p, file) ? way : 0;
}
}  // namespace vhshot
