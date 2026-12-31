// The picture of the screen on which the game's window lies, and only of the part it covers (desktop duplication). Our own displays are a window
// of their own over the game (hook/overlay.cpp): a program that takes the game's window alone does not have them, the screen does.
#pragma once
#include "base.h"

#include <tlhelp32.h>

namespace rec {

inline DWORD processOf(HWND w) { DWORD p = 0; if (w) GetWindowThreadProcessId(w, &p); return p; }

// The game's window: the largest of its visible ones that is no tool window (ours is one).
struct Game {
    DWORD process = 0;
    HWND window = nullptr;
    static Game find(const std::wstring& name, DWORD id) {
        Game g;
        std::vector<DWORD> all;
        if (id) all.push_back(id);
        else if (const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); list != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W e{};
            e.dwSize = sizeof e;
            for (BOOL more = Process32FirstW(list, &e); more; more = Process32NextW(list, &e)) if (!_wcsicmp(e.szExeFile, name.c_str())) all.push_back(e.th32ProcessID);
            CloseHandle(list);
        }
        struct Look { const std::vector<DWORD>& all; HWND best = nullptr; int64_t size = 0; } look{all};
        EnumWindows([](HWND w, LPARAM to) -> BOOL {
            auto& l = *reinterpret_cast<Look*>(to);
            RECT r{};
            if (!IsWindowVisible(w) || GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW || std::find(l.all.begin(), l.all.end(), processOf(w)) == l.all.end()) return TRUE;
            if (IsIconic(w)) { if (!l.best) l.best = w; return TRUE; }
            GetClientRect(w, &r);
            if (const int64_t size = int64_t{r.right} * r.bottom; size > l.size) l.best = w, l.size = size;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&look));
        g.window = look.best, g.process = processOf(look.best);
        return g;
    }
    bool alive() const { return window && IsWindow(window) && processOf(window) == process; }
    RECT place() const {
        RECT r{};
        POINT at{0, 0};
        GetClientRect(window, &r), ClientToScreen(window, &at);
        OffsetRect(&r, at.x, at.y);
        return r;
    }
    // Empty: nothing else of the player's screen can be in the picture. Else why not. What clicks go through is no window somebody works in: ours, and
    // the frame counters of graphics drivers.
    std::string covered() const {
        if (IsIconic(window)) return "the game is minimised";
        if (processOf(GetForegroundWindow()) != process) return "another window is in front";
        const RECT mine = place();
        RECT both{};
        int left = 4000;  // the windows may change their order while they are gone through: that must end
        for (HWND w = GetWindow(window, GW_HWNDPREV); w && left; w = GetWindow(w, GW_HWNDPREV), --left) {
            RECT r{};
            if (!IsWindowVisible(w) || processOf(w) == process || processOf(w) == GetCurrentProcessId() || GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TRANSPARENT) continue;
            DWORD cloaked = 0;
            if (cloak() && SUCCEEDED(cloak()(w, 14 /* DWMWA_CLOAKED */, &cloaked, sizeof cloaked)) && cloaked) continue;
            if (!GetWindowRect(w, &r) || !IntersectRect(&both, &r, &mine)) continue;
            wchar_t kind[64] = L"";
            GetClassNameW(w, kind, 64);
            return "a window of another program lies over the game (" + utf8(kind) + ")";
        }
        return {};
    }

private:
    using Asks = HRESULT(WINAPI*)(HWND, DWORD, void*, DWORD);
    static Asks cloak() {
        static const Asks ask = [] {
            const HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            return dwm ? reinterpret_cast<Asks>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmGetWindowAttribute"))) : nullptr;
        }();
        return ask;
    }
};

struct Pointer {  // the mouse pointer is no part of the picture that Windows gives
    bool there = false;
    POINT at{};       // on the output
    SIZE size{};
    ComPtr<ID3D11ShaderResourceView> look;
};

class Screen {
public:
    explicit Screen(HWND window) : window_(window) {
        if (!find()) throw Trouble("the screen of the game was not found");
    }
    // The game's window was taken to another screen.
    bool elsewhere() const { return MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST) != monitor_; }
    IDXGIAdapter1* adapter() const { return adapter_.Get(); }
    const RECT& area() const { return area_; }
    bool hdr() const { return hdr_; }
    // False: not now (a change of the mode, the secure desktop). Try again.
    bool open(ID3D11Device* dev) {
        close();
        if (!find()) return false;  // asked anew each time: what Windows said before does not change with the size of the screen or with HDR
        ComPtr<IDXGIOutput6> six;
        DXGI_OUTPUT_DESC1 d{};
        hdr_ = SUCCEEDED(out_.As(&six)) && SUCCEEDED(six->GetDesc1(&d)) && d.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
        ComPtr<IDXGIOutput5> five;
        const DXGI_FORMAT kinds[] = {DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_B8G8R8A8_UNORM};
        if (FAILED(out_.As(&five))) throw Trouble("this Windows is too old");
        return SUCCEEDED(five->DuplicateOutput1(dev, 0, hdr_ ? 2 : 1, hdr_ ? kinds : kinds + 1, &dup_));
    }
    void close() { release(), dup_.Reset(); }
    bool isOpen() const { return dup_ != nullptr; }
    enum class Got { picture, pointer, nothing, lost };
    // The picture stays until release().
    Got next(ID3D11Device* dev, UINT ms, ComPtr<ID3D11Texture2D>* picture, int64_t* when, int* missed) {
        release();
        DXGI_OUTDUPL_FRAME_INFO info{};
        ComPtr<IDXGIResource> res;
        const HRESULT hr = dup_->AcquireNextFrame(ms, &info, &res);
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) return Got::nothing;
        if (FAILED(hr)) return close(), Got::lost;
        held_ = true;
        if (info.LastMouseUpdateTime.QuadPart) {
            pointer.there = info.PointerPosition.Visible != FALSE;
            if (pointer.there) pointer.at = info.PointerPosition.Position;
            if (info.PointerShapeBufferSize) shape(dev, info.PointerShapeBufferSize);
        }
        if (!info.LastPresentTime.QuadPart) return Got::pointer;
        *when = fromQpc(info.LastPresentTime.QuadPart), *missed = std::max(0, static_cast<int>(info.AccumulatedFrames) - 1);
        must(res.As(picture), "the screen's picture");
        return Got::picture;
    }
    // How much of R changed with the picture that next() gave, 0 to 1. One when Windows does not say.
    float changed(const RECT& r) {
        if (!dup_ || !held_) return 1;
        UINT need = 0;
        const HRESULT hr = dup_->GetFrameDirtyRects(static_cast<UINT>(dirty_.size() * sizeof(RECT)), dirty_.data(), &need);
        if (hr == DXGI_ERROR_MORE_DATA) {
            dirty_.resize(need / sizeof(RECT) + 1);
            if (FAILED(dup_->GetFrameDirtyRects(static_cast<UINT>(dirty_.size() * sizeof(RECT)), dirty_.data(), &need))) return 1;
        } else if (FAILED(hr)) return 1;
        double sum = 0;
        for (size_t i = 0; i < need / sizeof(RECT); ++i) {
            RECT both{};
            if (IntersectRect(&both, &dirty_[i], &r)) sum += double(both.right - both.left) * (both.bottom - both.top);
        }
        const double all = std::max(1., double(r.right - r.left) * (r.bottom - r.top));
        return need ? static_cast<float>(std::min(1., sum / all)) : 1;
    }
    void release() { if (std::exchange(held_, false) && dup_) dup_->ReleaseFrame(); }
    Pointer pointer;

private:
    void shape(ID3D11Device* dev, UINT bytes) {
        std::vector<BYTE> raw(bytes);
        DXGI_OUTDUPL_POINTER_SHAPE_INFO s{};
        UINT used = 0;
        if (FAILED(dup_->GetFramePointerShape(bytes, raw.data(), &used, &s))) return;
        const bool mono = s.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME;
        const UINT w = s.Width, h = mono ? s.Height / 2 : s.Height;
        if (!w || !h || w > 1024 || h > 1024 || uint64_t{s.Pitch} * s.Height > bytes || s.Pitch < (mono ? (w + 7) / 8 : w * 4)) return;
        std::vector<uint32_t> px(size_t{w} * h);
        for (UINT y = 0; y < h; ++y)
            for (UINT x = 0; x < w; ++x) {
                uint32_t c = 0;
                if (mono) {
                    const bool keep = raw[y * s.Pitch + x / 8] >> (7 - x % 8) & 1, turn = raw[(y + h) * s.Pitch + x / 8] >> (7 - x % 8) & 1;
                    c = keep ? turn ? 0xFF808080u : 0u : turn ? 0xFFFFFFFFu : 0xFF000000u;  // a bit that turns what is below: grey
                } else {
                    std::memcpy(&c, &raw[y * s.Pitch + x * 4], 4);
                    if (s.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR) c = c >> 24 ? (c & 0xFFFFFF ? 0xFF808080u : 0u) : c | 0xFF000000u;
                    const uint32_t a = c >> 24;
                    c = a << 24 | ((c >> 16 & 255) * a / 255) << 16 | ((c >> 8 & 255) * a / 255) << 8 | (c & 255) * a / 255;
                }
                px[size_t{y} * w + x] = c;
            }
        const D3D11_TEXTURE2D_DESC td{w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
        const D3D11_SUBRESOURCE_DATA data{px.data(), w * 4, 0};
        ComPtr<ID3D11Texture2D> t;
        pointer.look.Reset();
        if (SUCCEEDED(dev->CreateTexture2D(&td, &data, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &pointer.look);
        pointer.size = {static_cast<LONG>(w), static_cast<LONG>(h)};
    }
    bool find() {
        const HMONITOR want = MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST);
        ComPtr<IDXGIFactory1> factory;
        must(CreateDXGIFactory1(IID_PPV_ARGS(&factory)), "no graphics card");
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT a = 0; SUCCEEDED(factory->EnumAdapters1(a, &adapter)); ++a) {
            ComPtr<IDXGIOutput> out;
            for (UINT o = 0; SUCCEEDED(adapter->EnumOutputs(o, &out)); ++o) {
                DXGI_OUTPUT_DESC about{};
                if (FAILED(out->GetDesc(&about)) || about.Monitor != want) continue;
                DXGI_ADAPTER_DESC1 is{};
                adapter->GetDesc1(&is);
                if (!adapter_) adapter_ = adapter, card_ = is.AdapterLuid;
                else if (is.AdapterLuid.LowPart != card_.LowPart || is.AdapterLuid.HighPart != card_.HighPart) throw Trouble("the game is on the screen of another graphics card now");
                out_ = out, area_ = about.DesktopCoordinates, monitor_ = want;
                return true;
            }
        }
        return false;
    }
    HWND window_;
    HMONITOR monitor_ = nullptr;
    LUID card_{};
    ComPtr<IDXGIAdapter1> adapter_;
    ComPtr<IDXGIOutput> out_;
    ComPtr<IDXGIOutputDuplication> dup_;
    RECT area_{};
    std::vector<RECT> dirty_ = std::vector<RECT>(16);
    bool hdr_ = false, held_ = false;
};
}  // namespace rec
