#pragma once
// Pictures for the release test (2026-12-22, see release_test.h). Copies the screen area of the game's window
// and writes it as JPEG. Two ways: the window manager's copy, and when that is all black (a game that draws past it) the
// desktop duplication of the graphics driver. Runs on its own thread; the caller has COM initialised there.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace vhshot {
struct Picture { int w = 0, h = 0, stride = 0; std::vector<BYTE> px; };  // BGR, 24 bit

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
inline bool viaDuplication(RECT r, Picture& p) {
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
            Com<IDXGIOutput1> out1;
            Com<ID3D11Device> dev;
            Com<ID3D11DeviceContext> ctx;
            Com<IDXGIOutputDuplication> dup;
            if (FAILED(out->QueryInterface(IID_PPV_ARGS(&out1.p))) ||
                FAILED(D3D11CreateDevice(adapter.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev.p, nullptr, &ctx.p)) ||
                FAILED(out1->DuplicateOutput(dev.p, &dup.p))) return false;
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
                    if (td.Format == DXGI_FORMAT_B8G8R8A8_UNORM) {
                        td.Usage = D3D11_USAGE_STAGING, td.BindFlags = 0, td.CPUAccessFlags = D3D11_CPU_ACCESS_READ, td.MiscFlags = 0;
                        if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &copy.p))) ctx->CopyResource(copy.p, tex.p), got = true;
                    }
                }
                D3D11_MAPPED_SUBRESOURCE m{};
                if (got && SUCCEEDED(ctx->Map(copy.p, 0, D3D11_MAP_READ, 0, &m))) {
                    const int left = r.left - od.DesktopCoordinates.left, top = r.top - od.DesktopCoordinates.top;
                    const int w = r.right - r.left, h = r.bottom - r.top, tw = static_cast<int>(td.Width), th = static_cast<int>(td.Height);
                    for (int y = 0; y < p.h; ++y)
                        for (int x = 0; x < p.w; ++x) {  // the mean of each block of source pixels
                            const int x0 = left + MulDiv(x, w, p.w), x1 = std::max(x0 + 1, left + MulDiv(x + 1, w, p.w));
                            const int y0 = top + MulDiv(y, h, p.h), y1 = std::max(y0 + 1, top + MulDiv(y + 1, h, p.h));
                            unsigned s[3] = {}, n = 0;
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
    if (!second && viaScreen(r, p)) way = 1;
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
