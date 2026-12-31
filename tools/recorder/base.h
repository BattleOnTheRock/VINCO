// What all parts of the recorder share: errors, the clock, the graphics device. Only what Windows brings along; no network anywhere.
#pragma once
#include <share.h>
#include <windows.h>
#include <d3d11_4.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace rec {
using Microsoft::WRL::ComPtr;
using std::filesystem::path;

struct Trouble : std::runtime_error { using std::runtime_error::runtime_error; };
inline void must(HRESULT hr, const char* what) {
    if (SUCCEEDED(hr)) return;
    char text[256];
    std::snprintf(text, sizeof text, "%s (error 0x%08lX)", what, static_cast<unsigned long>(hr));
    throw Trouble(text);
}
inline FILE*& sayAlso() { static FILE* f = nullptr; return f; }  // the panel's log: the last start only
inline void logTo(const wchar_t* file) { sayAlso() = _wfsopen(file, L"w", _SH_DENYWR); }
inline void say(const char* form, ...) {
    va_list rest, again;
    va_start(rest, form);
    va_copy(again, rest);
    std::vprintf(form, rest);
    if (FILE* const f = sayAlso(); f && std::ftell(f) < 2'000'000) std::vfprintf(f, form, again), std::fputc('\n', f), std::fflush(f);
    va_end(again), va_end(rest);
    std::printf("\n"), std::fflush(stdout);
}
inline std::string utf8(const std::wstring& w) {
    std::string s(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), static_cast<int>(s.size()), nullptr, nullptr);
    return s;
}
inline std::wstring wide(const std::string& s) {
    std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size()));
    return w;
}
constexpr int64_t kSecond = 10'000'000;  // Media Foundation counts in 100 ns
inline int64_t fromQpc(int64_t ticks) {
    static const int64_t rate = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    return ticks / rate * kSecond + ticks % rate * kSecond / rate;
}
inline int64_t now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return fromQpc(t.QuadPart); }

// The device, and the passes every picture goes through: into RGB of the size of the film, then into the two planes of NV12 (BT.709, 16 to 235).
struct Device {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IMFDXGIDeviceManager> manager;
    explicit Device(IDXGIAdapter* adapter = nullptr) {
        const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_1;
        must(D3D11CreateDevice(adapter, adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, &level, 1,
                               D3D11_SDK_VERSION, &dev, nullptr, &ctx), "the graphics device cannot be opened");
        ComPtr<ID3D11Multithread> threads;
        if (SUCCEEDED(ctx.As(&threads))) threads->SetMultithreadProtected(TRUE);
        UINT token = 0;
        must(MFCreateDXGIDeviceManager(&token, &manager), "no device manager");
        must(manager->ResetDevice(dev.Get(), token), "the device manager does not take the device");
    }
};

struct Constants {
    float crop[4] = {0, 0, 1, 1};     // left, top, width, height of the part of the source, 0 to 1
    float taps[4] = {1, 1, 0, 0};     // how many samples across and down a pixel; the size of an output pixel, 0 to 1
    float tone[4] = {0, 1.75f, 14.f, 0};  // 1: linear light in HDR; what counts as white and as brightest, 1.0 is 80 nits; a number for the noise
    float mix[4] = {1, 0, 0, 0};      // strength of the picture (0: black); strength of what lies over it
};

class Painter {
public:
    static constexpr int kSlots = 10;
    // CLEAN: how many clean pictures wait at the same time (the recorder); with more than one they have 10 bits a colour, not 16.
    Painter(Device& d, int w, int h, int clean = 1) : d_(d), w_(w), h_(h), top_(std::clamp(clean, 1, kSlots)) {
        static const char code[] = R"(
cbuffer C : register(b0) { float4 crop, taps, tone, mix_; }
Texture2D<float4> a : register(t0); Texture2D<float4> b : register(t1); SamplerState s : register(s0);
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V whole(uint i : SV_VertexID) { V v; v.uv = float2((i << 1) & 2, i & 2); v.p = float4(v.uv * float2(2, -2) + float2(-1, 1), 0, 1); return v; }
float3 toScreen(float3 c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * pow(abs(c), 1 / 2.4) - 0.055; }
float3 tonemap(float3 light) {   // as the pictures of the release test: up to half of white nothing changes, above it bends; all three alike, so the colour stays
    float3 c = max(0, light / tone.y);
    float most = max(c.r, max(c.g, c.b)), bend = 0.5;
    if (most > bend) {
        float x = (most - bend) / (1 - bend), top = (tone.z / tone.y - bend) / (1 - bend);
        c *= (bend + (1 - bend) * min(1, x / (x + 1) * (top + 1) / top)) / most;
    }
    return toScreen(saturate(c));
}
float4 picture(V v) : SV_Target {
    float3 sum = 0;
    for (int y = 0; y < (int)taps.y; ++y) for (int x = 0; x < (int)taps.x; ++x)
        sum += a.SampleLevel(s, crop.xy + (v.uv + ((float2(x, y) + 0.5) / taps.xy - 0.5) * taps.zw) * crop.zw, 0).rgb;
    sum /= taps.x * taps.y;
    return float4(tone.x > 0.5 ? tonemap(sum) : saturate(sum), 1);
}
float4 film(V v) : SV_Target {   // back from NV12 of a file; colour stands on every second column
    float2 at = crop.xy + v.uv * crop.zw;
    float y = (a.SampleLevel(s, at, 0).r * 255 - 16) / 219;
    float2 c = (b.SampleLevel(s, at + float2(taps.z, 0), 0).rg * 255 - 128) / 224;
    float r = y + 1.5748 * c.y, bl = y + 1.8556 * c.x;
    return float4(saturate(float3(r, (y - 0.2126 * r - 0.0722 * bl) / 0.7152, bl)) * mix_.x, 1);
}
float4 over(V v) : SV_Target { return a.SampleLevel(s, v.uv, 0) * mix_.y; }          // premultiplied
float noise(float2 p) { return frac(52.9829189 * frac(dot(p + tone.w * 5.588238, float2(0.06711056, 0.00583715)))) - 0.5; }
float luma(V v) : SV_Target {
    float3 c = a.Load(int3(v.p.xy, 0)).rgb;
    return (16 + 219 * dot(c, float3(0.2126, 0.7152, 0.0722)) + noise(v.p.xy) * 0.98) / 255;
}
float2 chroma(V v) : SV_Target {
    float2 at = floor(v.p.xy) * 2 + float2(0, 1);
    float3 c = (a.SampleLevel(s, at * taps.zw, 0).rgb + a.SampleLevel(s, (at + float2(1, 0)) * taps.zw, 0).rgb) / 2;
    float y = dot(c, float3(0.2126, 0.7152, 0.0722));
    return (128 + 224 * float2((c.b - y) / 1.8556, (c.r - y) / 1.5748) + float2(noise(v.p.xy + 7), noise(v.p.xy + 31)) * 0.98) / 255;
})";
        const auto build = [&](const char* name, const char* model) {
            ComPtr<ID3DBlob> out, errors;
            if (FAILED(D3DCompile(code, sizeof code - 1, name, nullptr, nullptr, name, model, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &errors)))
                throw Trouble(std::string("shader ") + name + ": " + (errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?"));
            return out;
        };
        const auto vertex = build("whole", "vs_5_0");
        must(d.dev->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr, &whole_), "vertex shader");
        const auto pixel = [&](const char* name, ComPtr<ID3D11PixelShader>& to) {
            const auto p = build(name, "ps_5_0");
            must(d.dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &to), name);
        };
        pixel("picture", picture_), pixel("film", film_), pixel("over", over_), pixel("luma", luma_), pixel("chroma", chroma_);
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP, sd.MaxLOD = D3D11_FLOAT32_MAX;
        must(d.dev->CreateSamplerState(&sd, &smooth_), "sampler");
        const D3D11_BUFFER_DESC bd{sizeof(Constants), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
        must(d.dev->CreateBuffer(&bd, nullptr, &constants_), "constants");
        D3D11_BLEND_DESC blend{};
        blend.RenderTarget[0] = {TRUE, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, 7};
        must(d.dev->CreateBlendState(&blend, &blend_), "blend");
        for (int i = 0; i <= top_; ++i) {
            const D3D11_TEXTURE2D_DESC td{static_cast<UINT>(w), static_cast<UINT>(h), 1, 1, top_ > 1 ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R16G16B16A16_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
            must(d.dev->CreateTexture2D(&td, nullptr, &rgb_[i]), "no memory for the picture");
            must(d.dev->CreateRenderTargetView(rgb_[i].Get(), nullptr, &rgbTo_[i]), "picture");
            must(d.dev->CreateShaderResourceView(rgb_[i].Get(), nullptr, &rgbFrom_[i]), "picture");
        }
    }
    int width() const { return w_; }
    int height() const { return h_; }
    // This part of a screen's picture into the clean one, in points of it; it may begin between two points. hdr: linear light.
    void take(ID3D11Texture2D* from, float left, float top, float rw, float rh, bool hdr, float white, float peak, int slot = 0) {
        D3D11_TEXTURE2D_DESC td{};
        from->GetDesc(&td);
        ComPtr<ID3D11ShaderResourceView> view;
        must(d_.dev->CreateShaderResourceView(from, nullptr, &view), "the screen's picture cannot be read");
        Constants c;
        const float w = static_cast<float>(td.Width), h = static_cast<float>(td.Height);
        c.crop[0] = left / w, c.crop[1] = top / h, c.crop[2] = rw / w, c.crop[3] = rh / h;
        c.taps[0] = std::clamp(std::ceil(rw / w_ / 2), 1.f, 8.f), c.taps[1] = std::clamp(std::ceil(rh / h_ / 2), 1.f, 8.f);  // each sample is the mean of four when it lies between them
        if (rw / w_ > 1.01f && c.taps[0] < 2 && std::fabs(rw / w_ - 2) > 0.01f) c.taps[0] = c.taps[1] = 2;
        c.taps[2] = 1.f / w_, c.taps[3] = 1.f / h_;
        c.tone[0] = hdr ? 1.f : 0.f, c.tone[1] = white / 80.f, c.tone[2] = std::max(peak, white * 1.2f) / 80.f;
        run(picture_, rgbTo_[slot].Get(), w_, h_, c, view.Get());
    }
    void film(ID3D11ShaderResourceView* y, ID3D11ShaderResourceView* uv, float shareX, float shareY, float codedWidth, float strength, float left = 0, float top = 0, float part = 1) {  // PART of the picture from LEFT, TOP on
        Constants c;
        c.crop[0] = left * shareX, c.crop[1] = top * shareY, c.crop[2] = part * shareX, c.crop[3] = part * shareY, c.taps[2] = 0.5f / codedWidth, c.mix[0] = strength;
        run(film_, rgbTo_[0].Get(), w_, h_, c, y, uv);
    }
    void grey(ID3D11ShaderResourceView* y, float shareX, float shareY) {  // the brightness of a film as it is, small: each point the mean of sixteen places
        Constants c;
        c.crop[2] = shareX, c.crop[3] = shareY, c.taps[0] = c.taps[1] = 4, c.taps[2] = 1.f / w_, c.taps[3] = 1.f / h_;
        run(picture_, rgbTo_[0].Get(), w_, h_, c, y);
    }
    void clear(float r, float g, float b) { const float c[4] = {r, g, b, 1}; d_.ctx->ClearRenderTargetView(rgbTo_[0].Get(), c); }
    // The clean picture as 8 bits blue, green, red. Only with one clean picture (16 bits a colour), for small ones.
    std::vector<BYTE> read() {
        D3D11_TEXTURE2D_DESC td{};
        rgb_[0]->GetDesc(&td);
        td.Usage = D3D11_USAGE_STAGING, td.BindFlags = 0, td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        auto& t = look_;
        if (!t) must(d_.dev->CreateTexture2D(&td, nullptr, &t), "picture");
        d_.ctx->CopyResource(t.Get(), rgb_[0].Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        must(d_.ctx->Map(t.Get(), 0, D3D11_MAP_READ, 0, &m), "picture");
        std::vector<BYTE> out(size_t(w_) * h_ * 3);
        for (int y = 0; y < h_; ++y) {
            const auto* line = reinterpret_cast<const uint16_t*>(static_cast<const BYTE*>(m.pData) + size_t(y) * m.RowPitch);
            for (int x = 0; x < w_; ++x) for (int k = 0; k < 3; ++k) out[(size_t(y) * w_ + x) * 3 + k] = static_cast<BYTE>(line[x * 4 + 2 - k] >> 8);
        }
        d_.ctx->Unmap(t.Get(), 0);
        return out;
    }
    void begin(int slot = 0) { now_ = slot; }  // this one is finished next. Only when something comes over it is it copied: the clean picture stays
    void over(ID3D11ShaderResourceView* what, float x, float y, float w, float h, float strength = 1) {
        if (now_ != top_) d_.ctx->CopyResource(rgb_[top_].Get(), rgb_[now_].Get()), now_ = top_;
        Constants c;
        c.mix[1] = strength;
        d_.ctx->OMSetBlendState(blend_.Get(), nullptr, 0xFFFFFFFF);
        run(over_, rgbTo_[top_].Get(), w, h, c, what, nullptr, x, y);
        d_.ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    }
    void finish(ID3D11Texture2D* nv12, UINT slice, uint32_t number) {
        Constants c;
        c.taps[2] = 1.f / w_, c.taps[3] = 1.f / h_, c.tone[3] = static_cast<float>(number % 64);
        const Planes& to = planes(nv12, slice);
        run(luma_, to.y.Get(), w_, h_, c, rgbFrom_[now_].Get()), run(chroma_, to.uv.Get(), w_ / 2, h_ / 2, c, rgbFrom_[now_].Get());
    }

private:
    struct Planes { ComPtr<ID3D11Texture2D> of; UINT slice = 0; ComPtr<ID3D11RenderTargetView> y, uv; };
    // The encoder's pictures come round again and again: the way into each is made once.
    const Planes& planes(ID3D11Texture2D* nv12, UINT slice) {
        for (const Planes& p : planes_) if (p.of.Get() == nv12 && p.slice == slice) return p;
        D3D11_TEXTURE2D_DESC td{};
        nv12->GetDesc(&td);
        Planes made;
        made.of = nv12, made.slice = slice;
        for (const bool colour : {false, true}) {
            D3D11_RENDER_TARGET_VIEW_DESC rd{};
            rd.Format = colour ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
            if (td.ArraySize > 1) rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY, rd.Texture2DArray = {0, slice, 1};
            else rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            must(d_.dev->CreateRenderTargetView(nv12, &rd, colour ? &made.uv : &made.y), "this graphics card does not draw into NV12");
        }
        if (planes_.size() >= 64) planes_.clear();
        return planes_.emplace_back(std::move(made));
    }
    template <class N> void run(const ComPtr<ID3D11PixelShader>& ps, ID3D11RenderTargetView* to, N w, N h, const Constants& c, ID3D11ShaderResourceView* a, ID3D11ShaderResourceView* b = nullptr, float x = 0, float y = 0) {
        auto* ctx = d_.ctx.Get();
        ID3D11ShaderResourceView* views[2] = {nullptr, nullptr};
        ctx->PSSetShaderResources(0, 2, views);
        ctx->UpdateSubresource(constants_.Get(), 0, nullptr, &c, 0, 0);
        const D3D11_VIEWPORT port{x, y, static_cast<float>(w), static_cast<float>(h), 0, 1};
        ctx->RSSetViewports(1, &port);
        ctx->OMSetRenderTargets(1, &to, nullptr);
        ctx->IASetInputLayout(nullptr), ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(whole_.Get(), nullptr, 0), ctx->PSSetShader(ps.Get(), nullptr, 0);
        ctx->PSSetConstantBuffers(0, 1, constants_.GetAddressOf()), ctx->PSSetSamplers(0, 1, smooth_.GetAddressOf());
        views[0] = a, views[1] = b;
        ctx->PSSetShaderResources(0, 2, views);
        ctx->Draw(3, 0);
        views[0] = views[1] = nullptr;
        ctx->PSSetShaderResources(0, 2, views);
        ID3D11RenderTargetView* none = nullptr;
        ctx->OMSetRenderTargets(1, &none, nullptr);
    }
    Device& d_;
    int w_, h_, top_, now_ = 0;
    std::vector<Planes> planes_;
    ComPtr<ID3D11VertexShader> whole_;
    ComPtr<ID3D11PixelShader> picture_, film_, over_, luma_, chroma_;
    ComPtr<ID3D11SamplerState> smooth_;
    ComPtr<ID3D11Buffer> constants_;
    ComPtr<ID3D11BlendState> blend_;
    ComPtr<ID3D11Texture2D> look_, rgb_[kSlots + 1];  // the clean ones, then the one with what lies over it
    ComPtr<ID3D11RenderTargetView> rgbTo_[kSlots + 1];
    ComPtr<ID3D11ShaderResourceView> rgbFrom_[kSlots + 1];
};
}  // namespace rec
