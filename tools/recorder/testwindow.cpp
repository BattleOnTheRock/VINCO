// The window with which the recorder is checked, instead of the game: a moving picture with the number of each picture in it, a second window
// over it that is built as VINCO's own (hook/overlay.cpp: layered, clicks go through, never activated), and once a second a white flash with a tone.
//   recorder-testwindow SECONDS [width height] [cover | heaps]   cover: from the 4th to the 6th second a window of another process lies over it.
//   heaps: as a game with frame generation, three pictures within a few ms and then nothing for 37 ms, 70 a second
#include <windows.h>
#include <audioclient.h>
#include <d3d11_1.h>
#include <dxgi1_5.h>
#include <mmdeviceapi.h>
#include <mmsystem.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <thread>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;
namespace {
std::atomic<int64_t> g_flash{0};  // the clock at which the white came onto the screen
std::atomic<bool> g_end{false};
int64_t now() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return t.QuadPart / f.QuadPart * 10'000'000 + t.QuadPart % f.QuadPart * 10'000'000 / f.QuadPart;
}

// A tone of 0.1 s with each flash, by the clock of the sound card: silence else.
void tones(int64_t begin) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> out;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioRenderClient> to;
    ComPtr<IAudioClock> clock;
    WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
    UINT32 room = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) || FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, &out)) ||
        FAILED(out->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client)) ||
        FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 1'000'000, 0, &f, nullptr)) ||
        FAILED(client->GetService(IID_PPV_ARGS(&to))) || FAILED(client->GetService(IID_PPV_ARGS(&clock))) || FAILED(client->GetBufferSize(&room))) return void(std::puts("no sound here"));
    client->Start();
    int64_t written = 0;
    UINT64 rate = 0;
    clock->GetFrequency(&rate);
    while (!g_end) {
        UINT32 full = 0;
        client->GetCurrentPadding(&full);
        const UINT32 n = room - full;
        BYTE* data = nullptr;
        if (n && SUCCEEDED(to->GetBuffer(n, &data))) {
            UINT64 played = 0, when = 0;
            clock->GetPosition(&played, &when);
            const double heard = static_cast<double>(when) + (static_cast<double>(written) / 48000 - static_cast<double>(played) / static_cast<double>(rate)) * 1e7;  // when the next sample is heard
            for (UINT32 i = 0; i < n; ++i) {
                const double t = (heard - static_cast<double>(begin)) / 1e7 + i / 48000.;
                const double s = t - std::floor(t);
                const int16_t v = t > 0 && s < 0.1 ? static_cast<int16_t>(3000 * std::sin(6.2831853 * 1000 * s)) : int16_t{0};
                reinterpret_cast<int16_t*>(data)[i * 2] = reinterpret_cast<int16_t*>(data)[i * 2 + 1] = v;
            }
            to->ReleaseBuffer(n, 0), written += n;
        }
        Sleep(10);
    }
    client->Stop();
}

void overlay(HWND w, POINT at, SIZE size, int number) {  // our own displays: half clear, with soft edges, new thirty times a second
    static HDC dc = CreateCompatibleDC(nullptr);
    static uint32_t* px = nullptr;
    if (!px) {
        BITMAPINFO b{};
        b.bmiHeader = {sizeof(BITMAPINFOHEADER), size.cx, -size.cy, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        SelectObject(dc, CreateDIBSection(dc, &b, DIB_RGB_COLORS, reinterpret_cast<void**>(&px), nullptr, 0));
    }
    std::memset(px, 0, static_cast<size_t>(size.cx) * static_cast<size_t>(size.cy) * 4);
    const auto box = [&](int x, int y, int bw, int bh, uint32_t rgb, int a) {
        const uint32_t c = static_cast<uint32_t>(a) << 24 | (rgb >> 16 & 255) * a / 255 << 16 | (rgb >> 8 & 255) * a / 255 << 8 | (rgb & 255) * a / 255;
        for (int j = std::max(0, y); j < std::min<int>(size.cy, y + bh); ++j) for (int i = std::max(0, x); i < std::min<int>(size.cx, x + bw); ++i) px[j * size.cx + i] = c;
    };
    box(size.cx / 20, size.cy * 3 / 4, size.cx / 4, size.cy / 6, 0x1C2227, 200);                       // a panel, 78 per cent
    box(size.cx / 20 + 16, size.cy * 3 / 4 + 16, (size.cx / 4 - 32) * (number % 100) / 100, 14, 0x8BD3C5, 255);  // its bar
    SIZE s = size;
    POINT from{0, 0};
    BLENDFUNCTION f{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    // As the hook does it: only what changed is handed over.
    const RECT part{size.cx / 20, size.cy * 3 / 4, size.cx / 20 + size.cx / 4, size.cy * 3 / 4 + size.cy / 6};
    UPDATELAYEREDWINDOWINFO how{sizeof how, nullptr, &at, &s, dc, &from, 0, &f, ULW_ALPHA, number ? &part : nullptr};
    UpdateLayeredWindowIndirect(w, &how);
}
}  // namespace

int patch() {  // the other process: a plain window for two seconds
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // else its place is counted in larger points and it lies beside the window
    const HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"STATIC", L"", WS_POPUP | WS_VISIBLE, 200 + 640, 120 + 180, 200, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    for (const ULONGLONG end = GetTickCount64() + 2000; GetTickCount64() < end; Sleep(10)) for (MSG m; PeekMessageW(&m, w, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    return 0;
}

int main(int count, char** words) {
    if (count > 1 && !std::strcmp(words[1], "patch")) return patch();
    const double seconds = count > 1 ? std::atof(words[1]) : 12;
    const int w = count > 3 ? std::atoi(words[2]) : 1280, h = count > 3 ? std::atoi(words[3]) : 720;
    const bool cover = count > 4 && !std::strcmp(words[4], "cover"), heaps = count > 4 && !std::strcmp(words[4], "heaps");
    if (heaps) timeBeginPeriod(1);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW c{};
    c.lpfnWndProc = [](HWND window, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) g_end = true;
        if (m == WM_CLOSE) return 0;
        return DefWindowProcW(window, m, a, b);
    };
    c.hInstance = GetModuleHandleW(nullptr), c.lpszClassName = L"VincoRecorderTest", c.hbrBackground = static_cast<HBRUSH>(GetStockObject(DKGRAY_BRUSH)), c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&c);
    const HWND window = CreateWindowExW(0, c.lpszClassName, L"Recorder test", WS_POPUP, 200, 120, w, h, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(window, SW_SHOW), SetForegroundWindow(window);
    const HWND over = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_TRANSPARENT, c.lpszClassName, L"Recorder test display", WS_POPUP, 200, 120, w, h, window, nullptr, c.hInstance, nullptr);
    ShowWindow(over, SW_SHOWNOACTIVATE);
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIFactory2> factory;
    ComPtr<IDXGISwapChain1> chain;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx)) || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return 2;
    DXGI_SWAP_CHAIN_DESC1 d{};
    // Linear light, as a game in HDR: 1.0 is 80 nits. On a screen in SDR all above 1 is white.
    d.Width = static_cast<UINT>(w), d.Height = static_cast<UINT>(h), d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT, d.SampleDesc.Count = 1, d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, d.BufferCount = 2, d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (heaps) d.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    if (FAILED(factory->CreateSwapChainForHwnd(dev.Get(), window, &d, nullptr, nullptr, &chain))) return 2;
    ComPtr<IDXGISwapChain3> three;
    if (SUCCEEDED(chain.As(&three))) three->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
    ComPtr<ID3D11DeviceContext1> one;
    ctx.As(&one);
    const int64_t begin = now() + 5'000'000;
    std::thread sound(tones, begin);
    bool covered = false;
    int n = 0;
    std::vector<int64_t> drawn(64);  // when picture n was begun: how long it takes to the screen is measured, so that flash and tone are meant for the same moment
    double lag = 0;
    for (; !g_end; ++n) {
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) TranslateMessage(&m), DispatchMessageW(&m);
        const double t = static_cast<double>(now() - begin) / 1e7;
        if (t > seconds) break;
        if (cover && t > 4 && !std::exchange(covered, true)) {
            wchar_t self[MAX_PATH], line[MAX_PATH + 16];
            GetModuleFileNameW(nullptr, self, MAX_PATH), swprintf_s(line, L"\"%s\" patch", self);
            STARTUPINFOW how{sizeof how};
            PROCESS_INFORMATION is{};
            if (CreateProcessW(self, line, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &is)) CloseHandle(is.hThread), CloseHandle(is.hProcess);
        }
        DXGI_FRAME_STATISTICS stat{};
        UINT sent = 0;
        if (SUCCEEDED(chain->GetFrameStatistics(&stat)) && SUCCEEDED(chain->GetLastPresentCount(&sent)) && stat.PresentCount && sent >= stat.PresentCount && sent - stat.PresentCount < 60 && n > 64) {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            const int which = n - 1 - static_cast<int>(sent - stat.PresentCount);
            const double seen = static_cast<double>(stat.SyncQPCTime.QuadPart) / static_cast<double>(f.QuadPart), is = seen - static_cast<double>(drawn[which % 64]) / 1e7;
            if (is > 0 && is < 0.2) lag += (is - lag) * (lag > 0 ? 0.1 : 1.0);
        }
        drawn[n % 64] = now();
        ComPtr<ID3D11Texture2D> back;
        ComPtr<ID3D11RenderTargetView> to;
        chain->GetBuffer(0, IID_PPV_ARGS(&back)), dev->CreateRenderTargetView(back.Get(), nullptr, &to);
        const auto box = [&](int x, int y, int bw, int bh, float r, float g, float b) {
            const float col[4] = {r, g, b, 1};
            const D3D11_RECT area{x, y, x + bw, y + bh};
            one->ClearView(to.Get(), col, &area, 1);
        };
        const double seen = t + lag, s = seen - std::floor(seen + 0.008);  // the picture that is seen about when the second is full
        const bool white = t > 0 && s < 0.1;
        box(0, 0, w, h, white ? 1.75f : 0.05f, white ? 1.75f : 0.12f, white ? 1.75f : 0.20f);
        for (int i = 0; i < 12; ++i) { const float v = 0.03f * std::pow(2.f, i * 0.75f); box(w * (i + 1) / 14, h / 8, w / 14, h / 10, v, v, v); }        // grey steps up to 9 x 80 nits
        for (int i = 0; i < 6; ++i) { const float v = 0.3f * std::pow(2.f, static_cast<float>(i)); box(w * (i + 1) / 8, h / 4, w / 8, h / 10, v, v * 0.25f, 0.02f); }  // an orange that gets brighter: it has to stay orange
        box((n * 8) % w, h / 2 - 30, 40, 60, 1.4f, 0.9f, 0.2f);
        for (int i = 0; i < 16; ++i) { const float v = n >> i & 1 ? 1.4f : 0.f; box(w - (i + 1) * 32 - 32, h - 64, 32, 32, v, v, v); }                 // the number, the lowest bit at the right
        if (n % 2 == 0) overlay(over, {200, 120}, {w, h}, n / 2);
        chain->Present(heaps ? 0 : 1, heaps ? DXGI_PRESENT_ALLOW_TEARING : 0);
        if (heaps) Sleep(n % 3 == 2 ? 36 : 3);
    }
    g_end = true;
    sound.join();
    std::printf("%d pictures, %.0f ms from the program to the screen\n", n, lag * 1000);
    return 0;
}
