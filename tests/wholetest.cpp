// VINCOHook.dll and VINCO.asi as they are shipped, in a program that stands for the game: a window with a Direct3D 12 picture, a loop for its
// messages, a thread for its scripts, and a made-up image where the real one is asked for. What only the pieces together can show.
//   wholetest <VINCOHook.dll> <VINCO.asi> <the game's image> <the plugin> <testplugin> <folder of the source>
// "-" in place of VINCO.asi: only the hook and small plugins are looked at. Each start of the game is a process of its own on a desktop of its own,
// so nobody sees a window and nobody's keys or pointer are touched. With a folder in WHOLETEST_LOOK it writes there what is on the screen as .bmp files,
// the logs of the starts, and its notes.
// This file is all of them. What it becomes says a definition (tests/cmake/HX.cmake):
//   WHOLE_GAME    the image: some natives, the function that draws a phase, and room in which the menu reads the state of the game
//   WHOLE_PLUGIN  a plugin that hands the test the table and runs what it is given in its script
//   none          the test, and with --game the process that stands for the game
#include <windows.h>

#include <cstdint>
#include <cstring>

struct WholeOrder {  // for the script of the plugin
    void (*work)(void* with);
    void* with;
    HANDLE done;
};
struct WholeKeys {  // what its key handler was told
    static constexpr int kMost = 4096;
    struct One { int key, scan, arrowBlock, alt, wasDown, isUp; } all[kMost];
    volatile int count;
};

#if defined(WHOLE_GAME)
// ======== the game's image ========================================================================================================================
static volatile char g_room[0xAC00000];  // as large as the real one: every address the menu asks for lies in it, and is 0
static int32_t g_frame = 1000, g_thread = 7, g_ped = 77, g_timer = 0;
#pragma section(".text")
__declspec(allocate(".text")) extern const uint8_t g_code[4 * 0x50] = {0xCC};  // filled when the image is loaded
extern "C" __declspec(dllexport) RUNTIME_FUNCTION g_functions[4] = {};         // the file's header names this as the list of functions: imageFile()

constexpr uint32_t kPhaseCall = 0x43C3890;  // what the hook detours to leave a phase out
static volatile int g_drawn[64];
static void* phase(void* drawn, int) { return ++*static_cast<volatile int*>(drawn), nullptr; }

static uint8_t* g_base = nullptr;
static void write() {  // four natives of the shape that the hook looks for; the first bytes of each are those of the known build
    constexpr struct { uint64_t id; int32_t* number; } kNatives[] = {
        {0x6471F11FF69D8A77ull, &g_ped}, {0x030EFF3E882056A7ull, &g_frame}, {0x9410969FAAADA3CBull, &g_thread}, {0x582C0998B0981713ull, &g_timer}};
    constexpr uint8_t kWideHead[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30}, kWideTail[] = {0x48, 0x83, 0xC4, 0x30, 0x5B, 0x5F, 0x5E, 0xC3};  // push rsi, rdi, rbx; sub rsp, 30h
    constexpr uint8_t kHead[] = {0x56, 0x48, 0x83, 0xEC, 0x20}, kTail[] = {0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3};                                  // push rsi; sub rsp, 20h
    constexpr uint8_t kPhase[] = {0x8B, 0x51, 0x18, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0x49, 0x10, 0x48, 0xFF, 0xE0};
    auto* const code = const_cast<uint8_t*>(g_code);
    DWORD before;
    VirtualProtect(code, sizeof g_code, PAGE_EXECUTE_READWRITE, &before);
    for (int i = 0; i < 4; ++i) {
        uint8_t *const native = code + i * 0x40, *const function = code + 4 * 0x40 + i * 0x10, *at = native;
        const auto put = [&at](const void* bytes, size_t count) { std::memcpy(at, bytes, count), at += count; };
        const auto tail = [&] { i ? put(kTail, sizeof kTail) : put(kWideTail, sizeof kWideTail); };
        i ? put(kHead, sizeof kHead) : put(kWideHead, sizeof kWideHead);
        put("\x83\x79\x10\x00\x78\x00\x48\x89\xCE\xE8", 10);  // cmp dword ptr [rcx+10h], 0; js to the side path; mov rsi, rcx; call the function below
        uint8_t* const jump = at - 4;
        const int32_t toFunction = static_cast<int32_t>(function - (at + 4));
        put(&toFunction, 4), put("\x48\x63\xC0\x48\x8B\x4E\x08\x48\x89\x01", 10), tail();  // movsxd rax, eax; mov rcx, [rsi+8]; mov [rcx], rax
        jump[-1] = static_cast<uint8_t>(at - jump);
        put("\x48\xB8", 2), put(&kNatives[i].id, 8), put("\x48\x8B\x09\x48\x89\x01", 6), tail();  // the side path: mov rax, id; mov rcx, [rcx]; mov [rcx], rax
        const int32_t toNumber = static_cast<int32_t>(reinterpret_cast<uint8_t*>(kNatives[i].number) - (function + 6));
        at = function, put("\x8B\x05", 2), put(&toNumber, 4), put("\xC3", 1);  // mov eax, [number]; ret
        g_functions[i] = {static_cast<DWORD>(native - g_base), static_cast<DWORD>(native - g_base) + 0x40, {0}};
    }
    VirtualProtect(code, sizeof g_code, before, &before);
    std::memcpy(g_base + kPhaseCall, kPhase, sizeof kPhase);
    VirtualProtect(g_base + kPhaseCall, sizeof kPhase, PAGE_EXECUTE_READWRITE, &before);
}
extern "C" __declspec(dllexport) int askNative(int which) {  // 0 PLAYER_PED_ID, 3 GET_GAME_TIMER, as a script of the game does it
    uint64_t cells[4] = {}, results[4] = {};
    struct { uint64_t *cells, *results; int32_t count, resultCount; } call = {cells, results, 0, 4};
    g_room[which] = 1;
    reinterpret_cast<void (*)(void*)>(reinterpret_cast<uintptr_t>(g_code) + static_cast<uintptr_t>(which) * 0x40)(&call);
    return static_cast<int>(results[0]);
}
extern "C" __declspec(dllexport) int playFrame() {
    ++g_frame, g_timer += 16;
    return askNative(0);
}
extern "C" __declspec(dllexport) int drawPhase(uint32_t id) {  // how often it was drawn so far
    struct { uint64_t first; void* function; volatile int* object; uint32_t more, id; } record = {0, reinterpret_cast<void*>(&phase), &g_drawn[id & 63], 0, id};
    reinterpret_cast<void* (*)(void*)>(g_base + kPhaseCall)(&record);
    return g_drawn[id & 63];
}
BOOL APIENTRY DllMain(HMODULE self, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) g_base = reinterpret_cast<uint8_t*>(self), write();
    return TRUE;
}

#elif defined(WHOLE_PLUGIN)
// ======== a plugin ================================================================================================================================
#include <atomic>

#include "vinco/hook.h"

static const VincoHook* g_hook = nullptr;
static std::atomic<WholeOrder*> g_order{nullptr};
static WholeKeys g_keys;

static void script() {
    for (;; g_hook->wait(0))
        if (WholeOrder* const order = g_order.exchange(nullptr)) {
            order->work(order->with);
            SetEvent(order->done);
        }
}
static void onKey(unsigned long key, unsigned short, unsigned char scan, int arrowBlock, int alt, int wasDown, int isUp) {
    const int n = g_keys.count;
    if (n < WholeKeys::kMost) g_keys.all[n] = {static_cast<int>(key), scan, arrowBlock, alt, wasDown, isUp}, g_keys.count = n + 1;
}
extern "C" __declspec(dllexport) const VincoHook* wholeTable() { return g_hook; }
extern "C" __declspec(dllexport) void wholeOrder(WholeOrder* order) { g_order = order; }
extern "C" __declspec(dllexport) WholeKeys* wholeKeys() { return &g_keys; }
extern "C" __declspec(dllexport) int vincoStart(const VincoHook* hook) {
    g_hook = hook;
    hook->addKeys(onKey);
    return hook->addScript(script);
}
extern "C" __declspec(dllexport) void vincoStop(void) {}

#else
// ======== the test ================================================================================================================================
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "../hook/detour.h"
#include "../hook/image.h"
#include "../hook/overlay.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "vinco_version.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

static void fill(const VincoHook& h, float x, float y, float w, float height, uint32_t rgba) {
    const VincoArea area = {x, y, w, height};
    h.fill(&area, rgba);
}
static void line(const VincoHook& h, const char* utf8) {
    const VincoTextLook look = VINCO_TEXT_LOOK(0.05f, 0xFFFFFFFF);
    h.text(utf8, 0.6f, 0.45f, &look);
}

namespace vinco {  // what hook/detour.cpp needs, which the test uses for its own detours
void say(const char* format, ...) {
    va_list values;
    va_start(values, format);
    std::printf("      the test's own ");
    std::vprintf(format, values);
    std::puts("");
    va_end(values);
}
}  // namespace vinco

static std::string bytesOf(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
static int countOf(const std::string& text, const std::string& part) {
    int n = 0;
    for (size_t at = 0; (at = text.find(part, at)) != std::string::npos; at += part.size()) ++n;
    return n;
}
static int g_patience = 15'000;  // more where every file waits for the disk: a reload writes four of them one after the other
static bool until(const std::function<bool()>& holds, int ms = g_patience) {
    for (const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(ms); !holds(); Sleep(5))
        if (GetTickCount64() > end) return false;
    return true;
}

constexpr uint32_t kOtherBuild = 1234567890;
constexpr uint64_t kFrameCount = 0x030EFF3E882056A7ull;

// ---- the player and his screen: detours that were there before the hook, as those of an overlay of somebody else ---------------------------------
static std::atomic<bool> g_down[256];
static std::atomic<HWND> g_front{nullptr};
static std::atomic<long> g_x{300}, g_y{200};
static std::atomic<int> g_counter{0};
static std::mutex g_screenLock;
static bool g_clipped = false;
static RECT g_clip{};
struct Picture {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
};
static Picture g_picture;  // what Windows holds of our window
static std::atomic<int> g_handed{0};

static HWND WINAPI front() { return g_front; }
static SHORT WINAPI asyncKey(int vk) { return vk > 0 && vk < 256 && g_down[vk] ? static_cast<SHORT>(0x8000) : SHORT{0}; }
static SHORT WINAPI keyState(int vk) { return asyncKey(vk); }
static BOOL WINAPI where(POINT* p) { return p ? (*p = {g_x, g_y}, TRUE) : FALSE; }
static BOOL WINAPI moveTo(int x, int y) { return g_x = x, g_y = y, TRUE; }
static BOOL WINAPI clip(const RECT* r) {
    const std::lock_guard<std::mutex> hold(g_screenLock);
    if (g_clipped = r != nullptr; r) g_clip = *r;
    return TRUE;
}
static BOOL WINAPI clipArea(RECT* r) {
    const std::lock_guard<std::mutex> hold(g_screenLock);
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    *r = g_clipped ? g_clip : RECT{x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    return TRUE;
}
static int WINAPI showPointer(BOOL on) { return on ? ++g_counter : --g_counter; }
static BOOL WINAPI cursorInfo(CURSORINFO* c) {
    static const HCURSOR arrow = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c->flags = g_counter >= 0 ? CURSOR_SHOWING : 0, c->hCursor = arrow, c->ptScreenPos = {g_x, g_y};
    return TRUE;
}
static UINT WINAPI sendInput(UINT count, INPUT*, int) { return count; }  // nothing gets out to the real one
static decltype(&::UpdateLayeredWindowIndirect) realHandOver;
static BOOL WINAPI handOver(HWND window, const UPDATELAYEREDWINDOWINFO* u) {
    if (!realHandOver(window, u)) return FALSE;
    DIBSECTION dib{};
    GetObjectW(GetCurrentObject(u->hdcSrc, OBJ_BITMAP), sizeof dib, &dib);
    const std::lock_guard<std::mutex> hold(g_screenLock);
    const int w = u->psize->cx, h = u->psize->cy;
    const bool whole = !u->prcDirty || g_picture.w != w || g_picture.h != h;
    if (whole) g_picture.w = w, g_picture.h = h, g_picture.px.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    const RECT part = whole ? RECT{0, 0, w, h} : *u->prcDirty;
    for (int y = part.top; y < part.bottom; ++y)
        std::memcpy(&g_picture.px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(part.left)],
                    static_cast<const uint32_t*>(dib.dsBm.bmBits) + static_cast<size_t>(y) * static_cast<size_t>(dib.dsBm.bmWidth) + part.left, static_cast<size_t>(part.right - part.left) * 4);
    ++g_handed;
    return TRUE;
}
static decltype(&::FlushFileBuffers) realFlush;
constexpr DWORD kSlowFlush = 2500;
static std::atomic<int> g_flushes{0};
static BOOL WINAPI slowFlush(HANDLE file) { return ++g_flushes, Sleep(kSlowFlush), realFlush(file); }  // a disk that somebody else keeps busy
template <class F> static bool lead(const char* name, F* from, F* to, F** before = nullptr) {
    static std::vector<std::unique_ptr<void*>> kept;
    kept.push_back(std::make_unique<void*>());
    vinco::Place p{};
    p.name = name, p.target = reinterpret_cast<void*>(from), p.replacement = reinterpret_cast<void*>(to), p.original = kept.back().get();
    if (!vinco::detours().prepare(p)) return false;
    if (before) *before = reinterpret_cast<F*>(*p.original);
    vinco::detours().wish(p.target, true);
    return true;
}
static bool pretend(bool slowDisk) {
    const bool all = lead("GetForegroundWindow", &::GetForegroundWindow, &front) & lead("GetAsyncKeyState", &::GetAsyncKeyState, &asyncKey) & lead("GetKeyState", &::GetKeyState, &keyState) &
                     lead("GetCursorPos", &::GetCursorPos, &where) & lead("SetCursorPos", &::SetCursorPos, &moveTo) & lead("ClipCursor", &::ClipCursor, &clip) &
                     lead("GetClipCursor", &::GetClipCursor, &clipArea) & lead("ShowCursor", &::ShowCursor, &showPointer) & lead("GetCursorInfo", &::GetCursorInfo, &cursorInfo) &
                     lead("SendInput", &::SendInput, &sendInput) & lead("UpdateLayeredWindowIndirect", &::UpdateLayeredWindowIndirect, &handOver, &realHandOver);
    const bool slow = !slowDisk || lead("FlushFileBuffers", &::FlushFileBuffers, &slowFlush, &realFlush);
    return vinco::detours().commit() == 0 && all && slow;
}

// ---- the game ------------------------------------------------------------------------------------------------------------------------------------
class Game {
public:
    bool open() {
        WNDCLASSW c{};
        c.lpfnWndProc = proc, c.hInstance = GetModuleHandleW(nullptr), c.lpszClassName = L"wholetest game";
        RegisterClassW(&c);
        RECT r{0, 0, 1280, 720};
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        window = CreateWindowExW(0, c.lpszClassName, L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, r.right - r.left, r.bottom - r.top, nullptr, nullptr, c.hInstance, nullptr);
        ComPtr<IDXGIFactory4> factory;
        ComPtr<IDXGIAdapter> adapter;
        if (!window || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || FAILED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))) ||
            FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_))))
            return false;
        const D3D12_COMMAND_QUEUE_DESC direct{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
        DXGI_SWAP_CHAIN_DESC1 how{};
        how.Width = 1280, how.Height = 720, how.Format = DXGI_FORMAT_R8G8B8A8_UNORM, how.SampleDesc.Count = 1, how.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, how.BufferCount = kBuffers,
        how.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> chain;
        const D3D12_DESCRIPTOR_HEAP_DESC views{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kBuffers, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
        if (FAILED(device_->CreateCommandQueue(&direct, IID_PPV_ARGS(&queue_))) || FAILED(factory->CreateSwapChainForHwnd(queue_.Get(), window, &how, nullptr, nullptr, &chain)) ||
            FAILED(chain.As(&chain_)) || FAILED(device_->CreateDescriptorHeap(&views, IID_PPV_ARGS(&heap_))) ||
            FAILED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&memory_))) ||
            FAILED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, memory_.Get(), nullptr, IID_PPV_ARGS(&list_))) || FAILED(list_->Close()) ||
            FAILED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_))))
            return false;
        for (UINT i = 0; i < kBuffers; ++i) {
            if (FAILED(chain_->GetBuffer(i, IID_PPV_ARGS(&buffer_[i])))) return false;
            device_->CreateRenderTargetView(buffer_[i].Get(), nullptr, view(i));
        }
        return true;
    }
    RECT area() const {  // its picture on the screen
        RECT r{};
        GetClientRect(window, &r), MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
        return r;
    }
    void loop(const std::atomic<bool>& ends) {  // messages and pictures, as the game's first thread does it
        for (;;) {
            for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) {
                if (m.message == WM_QUIT) return;
                TranslateMessage(&m), DispatchMessageW(&m);
            }
            for (int vk = 1; vk < 256; ++vk) saw[vk] += (GetAsyncKeyState(vk) & 0x8000) != 0;  // so does the layer ask for the keys
            if (ends) DestroyWindow(window);
            else if (draw()) ++pictures;
            Sleep(5);
        }
    }

    HWND window = nullptr;
    std::atomic<int> pictures{0};
    static inline std::atomic<int> keysHeard{0}, clicksHeard{0};  // messages that came as far as the game
    static inline std::atomic<int> saw[256];                      // in how many rounds the game found a key down
    static std::string sawAny() {  // key and number of rounds, for each key seen so far
        std::string text;
        for (int vk = 1; vk < 256; ++vk)
            if (saw[vk]) text += (text.empty() ? "" : ", ") + std::to_string(vk) + ": " + std::to_string(saw[vk]);
        return text;
    }

private:
    static constexpr UINT kBuffers = 2;
    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM w, LPARAM l) {
        keysHeard += message == WM_KEYDOWN, clicksHeard += message == WM_LBUTTONDOWN;
        if (message == WM_DESTROY) PostQuitMessage(0);
        return DefWindowProcW(window, message, w, l);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE view(UINT i) {
        D3D12_CPU_DESCRIPTOR_HANDLE at = heap_->GetCPUDescriptorHandleForHeapStart();
        at.ptr += static_cast<SIZE_T>(i) * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        return at;
    }
    bool draw() {  // a colour, and wait until it is there
        const UINT i = chain_->GetCurrentBackBufferIndex();
        const float sky[4] = {0.2f, 0.4f, 0.6f, 1.f};
        D3D12_RESOURCE_BARRIER change{};
        change.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, change.Transition = {buffer_[i].Get(), 0, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET};
        memory_->Reset(), list_->Reset(memory_.Get(), nullptr);
        list_->ResourceBarrier(1, &change);
        list_->ClearRenderTargetView(view(i), sky, 0, nullptr);
        std::swap(change.Transition.StateBefore, change.Transition.StateAfter);
        list_->ResourceBarrier(1, &change);
        list_->Close();
        ID3D12CommandList* const lists[] = {list_.Get()};
        queue_->ExecuteCommandLists(1, lists);
        const bool shown = SUCCEEDED(chain_->Present(0, 0));
        queue_->Signal(fence_.Get(), ++drawn_);
        while (fence_->GetCompletedValue() < drawn_) Sleep(0);
        return shown;
    }
    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> queue_;
    ComPtr<IDXGISwapChain3> chain_;
    ComPtr<ID3D12DescriptorHeap> heap_;
    ComPtr<ID3D12CommandAllocator> memory_;
    ComPtr<ID3D12GraphicsCommandList> list_;
    ComPtr<ID3D12Fence> fence_;
    ComPtr<ID3D12Resource> buffer_[kBuffers];
    UINT64 drawn_ = 0;
};

// ---- one start ------------------------------------------------------------------------------------------------------------------------------------
struct Start {
    fs::path mods, image, look;  // look: where the pictures go, empty: none
    std::wstring scene;
    bool menu = false;           // the real one is there
    std::set<fs::path> before;   // the logs of earlier starts
    Game game;
    std::atomic<bool> loads{false}, plays{false}, ends{false}, crash{false};
    std::atomic<int> frames{0};  // of its scripts
    std::atomic<ULONGLONG> stood{0};  // the longest time between two of them, in ms
    std::atomic<HMODULE> module{nullptr};

    fs::path home() const { return mods / "VINCO"; }
    std::set<fs::path> logs() const {
        std::set<fs::path> all;
        std::error_code e;
        for (fs::directory_iterator it(home() / "logs", e), end; !e && it != end; it.increment(e))
            if (it->path().filename().wstring().rfind(L"VINCOHook_", 0) == 0) all.insert(it->path());
        return all;
    }
    std::string log() const {
        for (const fs::path& file : logs())
            if (!before.count(file)) return bytesOf(file);
        return {};
    }
    int said(const std::string& part) const { return countOf(log(), part); }
    bool says(const std::string& part, int times = 1) const { return until([&] { return said(part) >= times; }); }
};
static Start* g_run = nullptr;

static void note(const std::string& text) {  // worth to be read, but no fault of the hook
    std::printf("note  %s\n", text.c_str());
    if (!g_run->look.empty()) std::ofstream(g_run->look / "notes.txt", std::ios::app) << fs::path(g_run->scene).string() << ": " << text << "\n";
}

static HMODULE plugin() { return GetModuleHandleW(L"whole.asi"); }  // another copy after each reload
template <class F> static F from(HMODULE module, const char* name) { return module ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(module, name))) : nullptr; }
static const VincoHook* table() {
    const auto give = from<const VincoHook* (*)()>(plugin(), "wholeTable");
    return give ? give() : nullptr;
}
static WholeKeys& keys() { return *from<WholeKeys* (*)()>(plugin(), "wholeKeys")(); }
// Runs the work in the script of the plugin, as the menu does everything. False: that script did not come to an end with it.
static bool inScript(std::function<void()> work, DWORD atMost = static_cast<DWORD>(std::max(10'000, g_patience))) {  // a tick that waits for a busy disk may take longer than ten seconds
    static std::vector<std::unique_ptr<std::function<void()>>> kept;  // a script that faulted may still have its order
    kept.push_back(std::make_unique<std::function<void()>>(std::move(work)));
    WholeOrder order{[](void* with) { (*static_cast<std::function<void()>*>(with))(); }, kept.back().get(), CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    from<void (*)(WholeOrder*)>(plugin(), "wholeOrder")(&order);
    const bool done = WaitForSingleObject(order.done, atMost) == WAIT_OBJECT_0;
    from<void (*)(WholeOrder*)>(plugin(), "wholeOrder")(nullptr);
    if (done) CloseHandle(order.done);
    return done;
}

class EachTick {  // the same work in every tick, as long as this is there
public:
    explicit EachTick(std::function<void()> work) : thread_([this, work = std::move(work)] {
        inScript([&] {
            for (; !ends_; table()->wait(0)) work();
        });
    }) {}
    ~EachTick() { ends_ = true, thread_.join(); }

private:
    std::atomic<bool> ends_{false};
    std::thread thread_;
};

// ---- hands and eyes
static void send(UINT message, int vk) {
    const LPARAM scan = static_cast<LPARAM>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC)) << 16;
    PostMessageW(g_run->game.window, message, static_cast<WPARAM>(vk), message == WM_KEYUP ? scan | 0xC0000001 : scan | 1);
}
static void rounds(int n = 6) {  // so long that the game's scripts and its window have been round some times, however busy the machine is
    const int frames = g_run->frames, pictures = g_run->game.pictures;
    Sleep(60);
    until([&] { return (!g_run->plays || g_run->frames >= frames + n) && g_run->game.pictures >= pictures + n; });
}
using Seen = std::function<bool()>;
// Down until what is expected of it has happened, and for a moment more. False: it has not.
static bool hold(int vk, const std::function<void(bool)>& tell, const Seen& seen) {
    g_down[vk] = true, tell(true), rounds();
    const bool good = !seen || until(seen);
    if (seen) rounds();
    g_down[vk] = false, tell(false), rounds();
    return good;
}
static bool press(int vk, const Seen& seen = {}) {
    return hold(vk, [vk](bool down) { send(down ? WM_KEYDOWN : WM_KEYUP, vk); }, seen);
}
static void pointAt(float x, float y) {  // shares of the game's picture
    const RECT game = g_run->game.area();
    g_x = game.left + std::lround(x * static_cast<float>(game.right - game.left)), g_y = game.top + std::lround(y * static_cast<float>(game.bottom - game.top));
}
static bool click(const Seen& seen) {
    const LPARAM at = MAKELPARAM(g_x.load() - g_run->game.area().left, g_y.load() - g_run->game.area().top);
    return hold(VK_LBUTTON, [at](bool down) { PostMessageW(g_run->game.window, down ? WM_LBUTTONDOWN : WM_LBUTTONUP, down ? MK_LBUTTON : 0, at); }, seen);
}
static Picture onScreen() {  // of our window: nothing while it is hidden
    const HWND ours = FindWindowW(vinco::overlay::kWindowClass, nullptr);
    if (!ours || !IsWindowVisible(ours)) return {};
    const std::lock_guard<std::mutex> hold(g_screenLock);
    return g_picture;
}
static uint32_t pixel(const Picture& p, float x, float y) {  // 0xAARRGGBB, multiplied by its alpha
    const int px = static_cast<int>(x * static_cast<float>(p.w)), py = static_cast<int>(y * static_cast<float>(p.h));
    return px < 0 || py < 0 || px >= p.w || py >= p.h ? 0 : p.px[static_cast<size_t>(py) * static_cast<size_t>(p.w) + static_cast<size_t>(px)];
}
static int painted(const Picture& p, float x0 = 0, float y0 = 0, float x1 = 1, float y1 = 1) {  // pixels that are not empty
    int n = 0;
    for (int y = static_cast<int>(y0 * static_cast<float>(p.h)); y < static_cast<int>(y1 * static_cast<float>(p.h)); ++y)
        for (int x = static_cast<int>(x0 * static_cast<float>(p.w)); x < static_cast<int>(x1 * static_cast<float>(p.w)); ++x) n += p.px[static_cast<size_t>(y) * static_cast<size_t>(p.w) + static_cast<size_t>(x)] != 0;
    return n;
}
static std::vector<uint32_t> part(const Picture& p, float x0, float y0, float x1, float y1) {
    const auto at = [](float share, int size) { return static_cast<size_t>(share * static_cast<float>(size)); };
    std::vector<uint32_t> px;
    for (size_t y = at(y0, p.h); y < at(y1, p.h); ++y) px.insert(px.end(), p.px.begin() + static_cast<std::ptrdiff_t>(y * static_cast<size_t>(p.w) + at(x0, p.w)), p.px.begin() + static_cast<std::ptrdiff_t>(y * static_cast<size_t>(p.w) + at(x1, p.w)));
    return px;
}
static Seen changed() {  // the picture is another one than now: more than a clock that goes on or a mark that blinks
    return [before = onScreen()] {
        const Picture now = onScreen();
        if (now.px.size() != before.px.size()) return true;
        int n = 0;
        for (size_t i = 0; i < now.px.size(); ++i) n += now.px[i] != before.px[i];
        return n > 1500;
    };
}
static void look(const std::string& name) {  // as the player sees it, over a grey game
    if (g_run->look.empty()) return;
    Picture p = onScreen();
    for (uint32_t& px : p.px) {
        const uint32_t rest = (255 - (px >> 24)) * 0x50 / 255;
        px = 0xFF000000 | (px & 0xFFFFFF) + rest * 0x010101;
    }
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER head{sizeof head, p.w, -p.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    file.bfType = 0x4D42, file.bfOffBits = sizeof file + sizeof head, file.bfSize = file.bfOffBits + static_cast<DWORD>(p.px.size() * 4);
    std::ofstream out(g_run->look / (name + ".bmp"), std::ios::binary);
    out.write(reinterpret_cast<const char*>(&file), sizeof file).write(reinterpret_cast<const char*>(&head), sizeof head);
    out.write(reinterpret_cast<const char*>(p.px.data()), static_cast<std::streamsize>(p.px.size() * 4));
}

// ---- what is looked at -----------------------------------------------------------------------------------------------------------------------------
static std::string began(HANDLE thread) {  // the module in which a thread began
    static const auto ask = from<LONG(WINAPI*)(HANDLE, int, void*, ULONG, ULONG*)>(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
    constexpr int kStartAddress = 9;
    void* start = nullptr;
    if (ask(thread, kStartAddress, &start, sizeof start, nullptr) < 0 || !start) return "nobody knows";
    HMODULE module = nullptr;
    wchar_t path[MAX_PATH] = L"";
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(start), &module)) return "code that is gone";
    GetModuleFileNameW(module, path, MAX_PATH);
    return fs::path(path).filename().string();
}
static std::string threads() {  // those of the hook and of plugins; those of Windows itself come and go as they like
    std::map<std::string, int> all;
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 t{};
    t.dwSize = sizeof t;
    for (BOOL more = Thread32First(list, &t); more; more = Thread32Next(list, &t)) {
        if (t.th32OwnerProcessID != GetCurrentProcessId()) continue;
        const HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, t.th32ThreadID);
        if (!h) continue;
        const std::string name = began(h);
        CloseHandle(h);
        if (name == "code that is gone" || name == "VINCOHook.dll" || fs::path(name).extension() == ".asi") ++all[name];
    }
    CloseHandle(list);
    std::string text;
    for (const auto& [name, count] : all) text += (text.empty() ? "" : ", ") + name + " " + std::to_string(count);
    return text;
}
static std::map<std::string, int> handles() {  // of this process, by kind
    static const auto ask = from<LONG(WINAPI*)(HANDLE, int, void*, ULONG, ULONG*)>(GetModuleHandleW(L"ntdll.dll"), "NtQueryObject");
    constexpr int kKind = 2;
    std::map<std::string, int> all;
    DWORD left = 0;
    GetProcessHandleCount(GetCurrentProcess(), &left);
    for (uintptr_t h = 4; left && h < 0x40000; h += 4) {
        struct { USHORT bytes, most; const wchar_t* text; uint64_t room[128]; } kind{};
        if (ask(reinterpret_cast<HANDLE>(h), kKind, &kind, sizeof kind, nullptr) < 0) continue;
        std::string name = fs::path(std::wstring(kind.text, kind.bytes / 2)).string();
        if (name == "Thread") name += " of " + began(reinterpret_cast<HANDLE>(h));
        ++all[name], --left;
    }
    return all;
}
static std::string more(const std::map<std::string, int>& now, const std::map<std::string, int>& before) {  // what has become more
    std::string text;
    for (const auto& [kind, n] : now)
        if (const auto it = before.find(kind); n > (it == before.end() ? 0 : it->second)) text += (text.empty() ? "" : ", ") + kind + " +" + std::to_string(n - (it == before.end() ? 0 : it->second));
    return text;
}
static std::string detourList() {
    std::string text(table()->hookList(nullptr, 0), 0);
    table()->hookList(text.data(), static_cast<uint32_t>(text.size()));
    text.pop_back();
    return text;
}
static std::set<std::wstring> copies() {  // of plugins, in the folder for the data of programs, which is one of this test
    std::set<std::wstring> all;
    std::error_code e;
    for (fs::directory_iterator it(fs::path(_wgetenv(L"LOCALAPPDATA")) / "VINCO", e), end; !e && it != end; it.increment(e)) all.insert(it->path().filename().wstring());
    return all;
}
static bool onlyOurCopies() {
    const std::wstring own = std::to_wstring(GetCurrentProcessId()) + L"-";
    const std::set<std::wstring> all = copies();
    return !all.empty() && std::all_of(all.begin(), all.end(), [&](const std::wstring& name) { return name.rfind(own, 0) == 0; });
}
static std::string hex(uint32_t number) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%08X", number);
    return text;
}
static bool shows(float x, float y, uint32_t colour) {
    return until([&] { return pixel(onScreen(), x, y) == colour; });
}

static bool startUp() {
    Start& run = *g_run;
    const HMODULE hook = LoadLibraryW((run.mods / "VINCOHook.dll").c_str());
    check("the hook loads", hook != nullptr);
    check("it writes its log and touches nothing until the game is there", run.says("when the hook was loaded") && (Sleep(200), run.said("detours:") + run.said("image:") == 0));
    run.loads = true;
    if (!check("it finds the game and is ready", run.says("] ready "), run.log())) return false;
    check("the image is the one the layer loaded", run.said("image: victory-image-") == 1 && until([&] { return run.module != nullptr; }));
    check("the plugin runs", plugin() && table(), run.log());
    return plugin() && table();
}

static void tableCases(bool known) {
    Start& run = *g_run;
    const VincoHook& h = *table();
    check("every field of the table is filled", vtest::missingFunction(h) == 0, "nothing at byte " + std::to_string(vtest::missingFunction(h)));
    check("its size, its version and the hook's own", h.size == sizeof(VincoHook) && h.version == VINCO_VERSION && h.oldest == 1 && h.hookVersion == VINCO_RELEASE_NUMBER, hex(h.hookVersion));
    check("the game in it is the image", h.gameBase == reinterpret_cast<uint8_t*>(run.module.load()) && h.gameSize > (64u << 20) && h.gameBuild == (known ? vinco::kKnownBuild : kOtherBuild));
    check("it says whether the build is the known one", ((h.facts & VINCO_KNOWN_BUILD) != 0) == known);
    check("its folders are those beside the hook", run.home() == h.folder && run.home() / "logs" == h.logFolder && fs::is_directory(h.logFolder));
    const std::string list = detourList();
    check("every detour is on, in front of those that were there", countOf(list, "\n") >= 14 && countOf(list, "\toff\t") == 0 && countOf(list, "\ton\t") == countOf(list, "\n"), list);
}

// The licence at the very first start stands there before a script of the game has run; then the first screen. Both draw from a thread of the menu.
static void firstScreens() {
    Start& run = *g_run;
    check("menu: the licence is on the screen before the first tick", until([] { return painted(onScreen()) > 500'000; }), std::to_string(painted(onScreen())));
    check("menu: the pointer is free for it", until([] { return g_counter == 0 && !g_clipped; }), "counter " + std::to_string(g_counter) + ", clipped " + std::to_string(g_clipped));
    look("licence");
    const fs::path answer = run.home() / "VINCO_Licence.ini";
    check("menu: nothing is accepted by itself", !fs::exists(answer));
    Sleep(1000);  // it takes no key in the first moment
    check("menu: Right and Enter accept it", press(VK_RIGHT, changed()) && press(VK_RETURN, [&] { return run.said(" accepted at ") > 0; }));
    // The key is up by then: the window keeps it from the game for two seconds, and a busy disk may take longer than that for the file.
    check("menu: the answer is written", until([&] { return bytesOf(answer).find("answer=accepted") != std::string::npos; }));
    check("menu: the first screen follows", run.says("launch screen: shown"));
}
static bool escape() {  // out of the first screen; the key is still down when it has gone
    const int gone = g_run->said("launch screen: screen gone"), asked = g_run->said("launch screen: page 17 -> 1 at");
    const auto shut = [&] { return g_run->said("launch screen: screen gone") > gone; };
    const int trouble = g_run->said("launch screen: page 21 -> 1 at");
    if (g_run->said("page the last start"))
        press(VK_ESCAPE, [&] { return shut() || g_run->said("launch screen: page 21 -> 1 at") > trouble; });  // after a crash it asks how to start: Esc is "as usual"
    if (g_run->said("launch screen: page 21 -> 1 at") > trouble) Sleep(600);
    const auto left = [&] { return g_run->said("launch screen: page 17 -> 1 at") > asked; };  // a released version asks about the test reports: no answer, on to the first page
    const int read = g_run->said("launch screen: what is new: it came by itself and was closed");
    bool done = press(VK_ESCAPE, [&] { return shut() || left() || g_run->said("launch screen: what is new: it came by itself and was closed") > read; });
    if (done && !shut() && !left()) Sleep(600), done = press(VK_ESCAPE, [&] { return shut() || left(); });  // the window "What's new" came by itself: the first Esc closed that one
    return left() ? press(VK_ESCAPE, shut) : done;
}
static void closeFirstScreen(bool language) {
    Start& run = *g_run;
    check("menu: the first screen is there", run.says("launch screen: shown") && until([] { return painted(onScreen()) > 500'000; }));
    Sleep(500);
    look(language ? "language" : "start screen");
    if (language) check("menu: Enter takes the language", press(VK_RETURN, [&] { return run.said("launch screen: page 0 -> 1 at") + run.said("launch screen: page 0 -> 17 at") == 1; }));
    escape();
    check("menu: Esc closes the first screen, and the pointer is the game's again", until([] { return painted(onScreen()) < 500'000 && g_counter == -1 && g_clipped; }),
          "counter " + std::to_string(g_counter) + ", clipped " + std::to_string(g_clipped));
    check("menu: the game saw none of the keys that were meant for its first screens", Game::sawAny().empty(), "key: rounds " + Game::sawAny());
}

static void nativeCases() {
    const VincoHook& h = *table();
    uint64_t result[16] = {}, none[16] = {};
    uint32_t fault = 0;
    int answer[4] = {-1, -1, -1, -1};
    const bool done = inScript([&] {
        answer[0] = h.callNative(kFrameCount, nullptr, 0, result, &fault);
        answer[1] = h.callNative(0x1234567812345678ull, nullptr, 0, none, nullptr);
        answer[2] = h.callNative(kFrameCount, nullptr, 33, none, nullptr);
        answer[3] = h.hasNative(kFrameCount) * 2 + h.hasNative(0x1234567812345678ull);
    });
    check("a script calls a native of the game", done && answer[0] == VINCO_CALL_DONE && result[0] > 1000 && fault == 0, std::to_string(result[0]));
    check("one that this game has not, and a wrong count", answer[1] == VINCO_CALL_UNKNOWN && answer[2] == VINCO_CALL_BAD_COUNT && answer[3] == 2);
    check("outside of a script no native is called", h.callNative(kFrameCount, nullptr, 0, none, nullptr) == VINCO_CALL_NOT_HERE);
}

static void drawingCases() {
    const VincoHook& h = *table();
    int texture = -1;
    std::vector<uint32_t> green(16, 0xFF00FF00);
    {
        const EachTick draws([&] {
            if (texture < 0) texture = h.textureBitmap(), h.textureUpdate(texture, green.data(), 4, 4);
            const VincoArea beside = {0.7f, 0.3f, 0.05f, 0.1f};
            fill(h, 0.6f, 0.3f, 0.05f, 0.1f, 0xFF0000FF);
            h.image(texture, &beside, nullptr, 1.f);
            line(h, "VINC\xC3\x98");
        });
        check("a script draws: a rectangle", shows(0.625f, 0.35f, 0xFFFF0000), hex(pixel(onScreen(), 0.625f, 0.35f)));
        check("a picture of its own", shows(0.725f, 0.35f, 0xFF00FF00), hex(pixel(onScreen(), 0.725f, 0.35f)));
        check("a text", painted(onScreen(), 0.6f, 0.45f, 0.75f, 0.5f) > 200);
        look("drawn by a script");
    }
    check("without the script it is gone", shows(0.625f, 0.35f, 0) && shows(0.725f, 0.35f, 0));
    h.textureFree(texture);
    const auto renewed = [&] { return h.directBegin(), fill(h, 0.6f, 0.3f, 0.05f, 0.1f, 0x0000FFFF), h.directEnd(), pixel(onScreen(), 0.625f, 0.35f) == 0xFF0000FF; };
    check("a thread of a plugin draws without a tick, and what it does not renew goes", until(renewed) && shows(0.625f, 0.35f, 0));

    const int before = painted(onScreen(), 0.f, 0.5f, 0.4f, 1.f);
    h.notify("A line from a plugin");
    check("a notice stands at the bottom left", until([&] { return painted(onScreen(), 0.f, 0.5f, 0.4f, 1.f) > before + 2000; }));
    look("notice");
}

static void inputCases() {
    Start& run = *g_run;
    const VincoHook& h = *table();
    int from = keys().count, heard = Game::keysHeard;
    press('J');
    const auto told = [&](int key, int up) {
        return std::any_of(keys().all + from, keys().all + keys().count, [&](const WholeKeys::One& k) { return k.key == key && k.isUp == up && k.scan == static_cast<int>(MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC)); });
    };
    check("a key comes to the plugin, with its place on the keyboard, and to the game", until([&] { return told('J', 0) && told('J', 1); }) && Game::saw['J'] > 0 && until([&] { return Game::keysHeard == heard + 1; }));
    {
        const EachTick blocks([&] { h.blockInput(VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_MOUSE); });
        rounds();
        from = keys().count;
        g_down['K'] = true, send(WM_KEYDOWN, 'K');
        const bool plugins = until([&] { return told('K', 0); }), real = h.keyDown('K') != 0;
        rounds();
        g_down['K'] = false, send(WM_KEYUP, 'K');
        check("while a plugin keeps the keys, it gets them", plugins && real && until([&] { return told('K', 1); }));
        check("and the game does not", Game::saw['K'] == 0, std::to_string(Game::saw['K']));
        POINT was{}, now{};
        GetCursorPos(&was);
        g_x += 50;
        GetCursorPos(&now);
        g_x -= 50;
        check("the pointer stands still for the game", was.x == now.x && was.y == now.y);
    }
    h.blockInputFor(VINCO_BLOCK_KEYBOARD, 2000);  // the way for threads without a tick: this one keeps the messages, too
    heard = Game::keysHeard;
    press('K');
    check("nor does it hear their messages while a thread of a plugin keeps them", Game::keysHeard == heard && Game::saw['K'] == 0, std::to_string(Game::keysHeard - heard));
    h.blockInputFor(0, 0);
    rounds();
    from = keys().count;
    press('M');
    check("after that the game has its keys again", Game::saw['M'] > 0 && until([&] { return Game::keysHeard == heard + 1; }) && told('M', 0));

    const RECT game = run.game.area();
    pointAt(0.25f, 0.25f);
    float x = 0, y = 0;
    {
        const EachTick draws([&] { fill(h, 0.5f, 0.5f, 0.1f, 0.1f, 0x404040FF); });  // a page with a pointer on it
        h.mouseMode(1);
        check("mouse mode: the pointer is free, and its place is known", until([&] { return !g_clipped && h.mousePosition(&x, &y) && x > 0.24f && x < 0.26f && y > 0.24f && y < 0.26f; }),
              std::to_string(x) + ", " + std::to_string(y));
        check("Windows shows it", until([] { return g_counter == 0; }), "counter " + std::to_string(g_counter));
        PostMessageW(run.game.window, WM_MOUSEWHEEL, static_cast<WPARAM>(120) << 16, MAKELPARAM(g_x.load(), g_y.load()));
        int turned = 0;
        check("the wheel is the plugin's", until([&] { return (turned += h.mouseWheel()) == 120; }), std::to_string(turned));
        h.mouseMode(0);
    }
    check("afterwards the game has its pointer as it was", until([&] { return g_clipped && g_counter == -1 && EqualRect(&g_clip, &game) && !h.mousePosition(&x, &y); }), "counter " + std::to_string(g_counter));
}

static void gameCases(bool known) {
    Start& run = *g_run;
    const VincoHook& h = *table();
    const auto ask = from<int (*)(int)>(run.module, "askNative");
    const auto draw = from<int (*)(uint32_t)>(run.module, "drawPhase");
    int was = 0, froze = 0, later = 0, after = 0;
    inScript([&] { was = ask(3), froze = h.freezeClock(1), h.wait(100), was = ask(3), h.wait(100), later = ask(3), h.freezeClock(0), ask(3), h.wait(100), after = ask(3); });
    check("the clock of the game's scripts stands still for a while", froze && later == was && after > later, std::to_string(was) + ", " + std::to_string(later) + ", " + std::to_string(after));

    int hidden = -1;
    inScript([&] { hidden = h.hidePhase(30, 1); });
    const int hud = draw(30), radar = draw(2);
    const bool left = draw(30) == hud, other = draw(2) == radar + 1;
    inScript([&] { h.hidePhase(30, 0); });
    const int again = draw(30);
    if (known) check("a phase of the picture is left out, the others are not, and it comes back", hidden == 1 && left && other && again == draw(30) - 1);
    else check("in another build of the game no phase can be left out", hidden == 0 && !left && other);

    // A game that has nothing of what they need: all of them have to say no, and nothing may happen.
    int state = 0, parts = 0, watched = -1, glass = 0;
    char text[4096] = "";
    const bool alive = inScript([&] {
        const float at[12] = {1, 2, 3};
        const VincoRef thing = {1, 2};
        uint32_t counts[64] = {};
        VincoRef made{};
        const uint32_t tickets[] = {h.startPed(1, at, 0), h.startVehicle(1, at, 0), h.startObject(1, at), h.startGive(&thing, 1)};
        for (int i = 0; i < 20; ++i) h.wait(0);
        for (const uint32_t t : tickets) state += h.taskState(t, &made) == 3;
        parts = h.vehicleParts(&thing, counts, 8) + h.addVehiclePart(&thing, 1) + h.dropVehiclePart(&thing, 1);
        glass = h.mirrorGlass(&thing, at, counts), h.mirrorView(&thing, at, counts), h.wait(0), h.mirrorOff();
        h.watchNames("PLAYER", text, sizeof text), h.watchCount(1, text, sizeof text), h.wait(0), h.watchStop(text, sizeof text);
        watched = h.watchState(text, sizeof text), h.watchNext(0, text, sizeof text);
        h.showPhase(2, 1, nullptr), h.setDoing("wholetest"), h.sharp(0), h.notifyPlace(0), h.textFilter(nullptr), h.blockKey('M'), h.blockInputFor(0, 0);
        VincoTextLook styled = VINCO_TEXT_LOOK(0.03f, 0xFFFFFFFF), turned = styled;
        styled.side = VINCO_TEXT_CENTRED, styled.weight = 600;
        turned.side = VINCO_TEXT_AROUND, turned.edge = 0xFF, turned.degrees = 45, turned.weight = 600;
        const VincoArea corner = {0, 0, 0.1f, 0.1f};
        const VincoPixels first = {0, 0, 1, 1};
        h.text("a", 0.5f, 0.1f, &styled), h.text("b", 0.5f, 0.1f, &turned);
        const float triangle[6] = {0.5f, 0.1f, 0.6f, 0.1f, 0.5f, 0.2f};
        h.polygon(triangle, 3, 0xFFFFFFFF), h.polygonBlend(triangle, 3, 0xFFFFFFFF, 0xFF, 0, 0, 1, 1), h.image(h.textureFile("nothing.png"), &corner, &first, 1);
        h.log("a line of the plugin\nand a second one"), h.lastCrash(nullptr, 0), h.setDoing(nullptr);
    });
    check("what this game does not have says no: people, vehicles, things, weapons, parts", alive && state == 4 && parts == -1, std::to_string(state) + ", " + std::to_string(parts));
    check("the watcher has stopped, and the log has the plugin's lines", watched == 0 && glass <= 0 && run.said("] a line of the plugin") == 1 && run.said("] and a second one") == 1, std::to_string(glass));
    char path[600] = "";
    const uint32_t need = h.logPath("VINCO_Whole", path, sizeof path);
    check("a log of its own for a plugin", need == std::strlen(path) + 1 && fs::u8path(path).parent_path() == run.home() / "logs", path);
    check("every detour is as it was", countOf(detourList(), "\toff\t") == 0, detourList());
}

static void menuCases() {
    Start& run = *g_run;
    Sleep(500);
    const int without = painted(onScreen());
    check("menu: F4 opens it", press(VK_F4, [&] { return painted(onScreen()) > without + 100'000; }), std::to_string(painted(onScreen()) - without));
    Sleep(500);
    look("menu");
    const std::string saw = Game::sawAny();
    const int clicks = Game::clicksHeard;
    check("menu: the arrow keys move in it", press(VK_DOWN, changed()));
    look("menu down");
    pointAt(0.045f, 0.289f);  // VEHICLE, in the column at the left
    check("menu: a click opens another page", (Sleep(300), click(changed())));
    Sleep(500);
    look("menu clicked");
    check("menu: the game heard no click", Game::clicksHeard == clicks, std::to_string(Game::clicksHeard - clicks));
    check("menu: Num / opens the search", press(VK_DIVIDE, changed()));
    look("search");
    const Seen typed = changed();
    for (const char letter : {'M', 'O', 'N', 'E', 'Y'}) press(letter);
    check("menu: a word is typed there", until(typed));
    Sleep(500);
    look("search money");
    press(VK_INSERT);
    check("menu: Insert loads nothing while the menu has the keys", (Sleep(300), run.said("plugins: reload") == 0));
    for (int i = 0; i < 4 && painted(onScreen()) > without + 100'000; ++i) press(VK_ESCAPE), Sleep(400);
    check("menu: Esc closes it", until([&] { return painted(onScreen()) < without + 100'000; }));
    look("menu closed");
    check("menu: the game saw none of the keys", Game::sawAny() == saw, saw + " | " + Game::sawAny());
}

static void onlyOnceCases() {
    Start& run = *g_run;
    const HMODULE hook = GetModuleHandleW((run.mods / "VINCOHook.dll").c_str());
    const auto* const base = reinterpret_cast<const uint8_t*>(hook);
    const auto* const headers = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    check("VINCOHook.dll exports nothing", headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].Size == 0);
    const std::string list = detourList();
    const fs::path rival = run.mods.parent_path() / "rival";
    check("a second VINCOHook.dll in the game does nothing",
          LoadLibraryW((rival / "VINCOHook.dll").c_str()) && until([&] {
              std::error_code e;  // that folder is made by the other hook, soon
              for (fs::directory_iterator it(rival / "VINCO" / "logs", e), end; !e && it != end; it.increment(e))
                  if (bytesOf(it->path()).find("this one does nothing") != std::string::npos) return true;
              return false;
          }) && detourList() == list);
    for (int i = 0; i < 5; ++i) FreeLibrary(hook);
    bool ticks = false;
    check("whoever unloads the hook does not get rid of it", GetModuleHandleW((run.mods / "VINCOHook.dll").c_str()) == hook && inScript([&] { ticks = true; }) && ticks);
}

// Some layers load every .asi they find: a copy of the menu that no hook has started has to be idle memory.
static void idleCase() {
    Start& run = *g_run;
    const std::string before = threads(), list = detourList();
    const int said = run.said("licence:") + run.said("started");
    const HMODULE copy = LoadLibraryW((run.home() / "VINCO.asi").c_str());
    Sleep(500);
    check("a plugin's file that somebody else loads does nothing", copy && threads() == before && detourList() == list && run.said("licence:") + run.said("started") == said, before + " | " + threads());
    const auto* const base = reinterpret_cast<const uint8_t*>(copy);
    const auto* const headers = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* const exports = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
    check("it exports vincoStart and vincoStop, nothing else", exports->NumberOfFunctions == 2 && GetProcAddress(copy, "vincoStart") && GetProcAddress(copy, "vincoStop"));
    FreeLibrary(copy);
}

static bool reload(int comes = 3) {  // comes: so many plugins run again afterwards, the slower ones a few ticks later
    Start& run = *g_run;
    const int before = run.said("] plugins: reload"), shown = run.said("launch screen: shown"), runs = run.said(" runs, copy ");
    g_down[VK_INSERT] = true;
    const bool asked = until([&] { return run.said("] plugins: reload") > before; });
    g_down[VK_INSERT] = false;
    if (!asked || !run.says(" runs, copy ", runs + comes) || !until([] { return plugin() && table(); }) || !inScript([] {})) return false;
    if (!run.menu) return true;
    // Without a player in the world the menu shows its first screen again, and that one has the keys.
    return run.says("launch screen: shown", shown + 1) && until([] { return painted(onScreen()) > 500'000; }) && (Sleep(200), escape());
}
// A plugin that ends without clearing up: the hook takes all of it back, each part its own.
static std::atomic<int> g_filtered{0};
static const char* filter(const char* text) { return ++g_filtered, text; }
static void leftBehind() {
    Start& run = *g_run;
    const auto ask = from<int (*)(int)>(run.module, "askNative");
    const auto draw = from<int (*)(uint32_t)>(run.module, "drawPhase");
    const VincoHook& h = *table();
    int hidden = 0, froze = 0;
    const bool left = inScript([&] {
        hidden = h.hidePhase(30, 1), froze = h.freezeClock(1), h.textFilter(filter), h.mouseMode(1);
        char out[256];
        h.watchNames("GET_GAME_TIMER", out, sizeof out);
        h.blockInputFor(VINCO_BLOCK_MOUSE, 2000), h.setDoing("wholetest: left behind");
        for (int i = 0; i < 5; ++i, h.wait(0)) line(h, "left");
    });
    check("a plugin leaves everything as it is and ends", left && hidden == 1 && froze == 1 && g_filtered >= 5 && until([] { return !g_clipped; }) && reload());
    const int drawn = draw(30), filtered = g_filtered;
    int was = 0, later = 0, watched = -1;
    const VincoHook& now = *table();
    inScript([&] {
        ask(3), was = ask(3), now.wait(100), later = ask(3);
        watched = now.watchState(nullptr, 0);
        for (int i = 0; i < 5; ++i, now.wait(0)) line(now, "later");
    });
    check("the phase is drawn again", draw(30) == drawn + 1);
    check("the clock of the game's scripts runs again", later > was, std::to_string(was) + ", " + std::to_string(later));
    check("no text goes into the plugin that is gone", g_filtered == filtered);
    check("the watcher has stopped", watched == 0, std::to_string(watched));
    check("the pointer is the game's again", until([] { return g_clipped && g_counter == -1; }), "counter " + std::to_string(g_counter));
}
static void reloadCases() {
    Start& run = *g_run;
    check("a script that faults ends alone", !inScript([] { *reinterpret_cast<volatile int*>(8) = 1; }, 300) && run.says("script: one of whole.asi has ended") && run.said("0xC0000005 (access violation)") == 1);
    const int ticks = run.said("tick: the first one");
    const int before = run.game.pictures;
    check("the game goes on, and the keys still come", until([&] { return run.game.pictures > before + 5; }) && ticks == 1 && (press('J'), until([] { return keys().count > 0 && keys().all[keys().count - 1].isUp; })));
    check("Insert starts all plugins again, that one too", reload(), run.log());
    leftBehind();
    const std::string list = detourList(), ours = threads();
    const size_t copiesThen = copies().size();
    // Windows opens and closes handles of its own meanwhile. What is left behind makes one kind more every time.
    std::vector<std::map<std::string, int>> open = {handles()};
    const auto grows = [&] { return open.size() < 3 ? "too early to say" : more(open.back(), open[open.size() - 3]); };
    while (open.size() < 9 && !grows().empty() && reload()) Sleep(200), open.push_back(handles());
    check("reloads leave no handle behind", grows().empty(), "after " + std::to_string(open.size() - 1) + ": " + more(open.back(), open.front()));
    if (!run.look.empty()) note(std::to_string(open.size() - 1) + " reloads, more handles than before: " + more(open.back(), open.front()));
    check("no copy and no detour", copies().size() == copiesThen && detourList() == list, std::to_string(copiesThen) + " and " + std::to_string(copies().size()));
    check("no thread", until([&] { return threads() == ours; }, 5000), ours + " | " + threads());
    check("no plugin had a fault in its end", run.said("a fault in its vincoStop") + run.said("a fault while") == 0 && run.said("stays in memory") == 0);
}

static void letGo() {  // the plugin that hangs
    const HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, (L"Local\\VINCO-testplugin-" + std::to_wstring(GetCurrentProcessId())).c_str());
    if (event) SetEvent(event), CloseHandle(event);
}
// A plugin does not come back from its vincoStart, or not even from Windows' loading it: the menu is there all the same.
static void hangCases(bool isLoading) {
    Start& run = *g_run;
    LoadLibraryW((run.mods / "VINCOHook.dll").c_str());
    run.says("when the hook was loaded"), run.loads = true;
    check("the hook is ready without the plugin that hangs", run.says(isLoading ? "plugin: Windows has not finished loading bad.asi" : "plugin: bad.asi has not come back from its vincoStart") &&
                                                                 run.says(isLoading ? "; plugins: 1; " : "; plugins: 2; "), run.log());
    run.plays = true;
    check("the first tick", run.says("tick: the first one"), run.log());
    if (run.menu) {
        closeFirstScreen(false);
        check("menu: its script runs", run.says("VINCO ready on game build"));
        const int without = painted(onScreen());
        check("menu: F4 opens it", press(VK_F4, [&] { return painted(onScreen()) > without + 100'000; }), std::to_string(painted(onScreen()) - without));
        look(isLoading ? "menu while a plugin is being loaded" : "menu while a plugin starts");
        check("menu: Esc closes it", press(VK_ESCAPE, [&] { return painted(onScreen()) < without + 100'000; }));
    }
    else check("the notice about it is on the screen", until([] { return painted(onScreen()) > 1000; }), std::to_string(painted(onScreen())));
    if (isLoading) {
        const int frames = run.frames;
        press(VK_INSERT);
        check("Insert is heard, and the game does not wait for Windows", run.says("plugins: the reload waits") && until([&] { return run.frames > frames + 60; }), run.log());
        letGo();
        check("it is loaded: the reload comes, the one behind it starts, and then this one runs, too", run.says("plugins: 1 stopped, ") && run.says("plugin: whole.asi runs") && run.says("plugin: bad.asi runs"), run.log());
    } else {
        check("Insert loads the others again", reload(2) && run.said("plugins: 2 stopped, ") == 1, run.log());
        letGo();
        check("it comes back and runs", run.says("plugin: bad.asi runs"), run.log());
    }
    check("... it has its turns now", run.says("testplugin bad.asi: turn 1") && plugin() && table() && inScript([] {}), run.log());
    check("nothing was switched off, and nothing has faulted", countOf(detourList(), "\toff\t") == 0 && run.said("a fault") == 0, run.log());
}

// Two that had to wait behind a slow one, and the second does not want to run: it has given a text filter before it said no, and takes it back when it
// is stopped. The menu has given its own once, when its script had its first turn, so without that one it would speak English from here on.
static void behindCases() {
    Start& run = *g_run;
    LoadLibraryW((run.mods / "VINCOHook.dll").c_str());
    run.says("when the hook was loaded"), run.loads = true;
    check("the hook is ready without the plugin that is slow and the two behind it", run.says("plugin: zz_no.asi waits until bad.asi is loaded") && run.says("; plugins: 1; "), run.log());
    run.plays = true;
    check("the first tick", run.says("tick: the first one"), run.log());
    if (run.menu) {
        closeFirstScreen(false);
        check("menu: its script runs, in German", run.says("VINCO ready on game build") && run.says("launch screen: language Deutsch"), run.log());
    }
    letGo();
    check("the slow one is loaded, the first behind it runs, the second says no", run.says("plugin: zz_no.asi does not want to run") && run.said("plugin: bad.asi runs") == 1 && run.said("plugin: whole.asi runs") == 1, run.log());
    if (!check("... and scripts have their turns as before", plugin() && table() && inScript([] {}), run.log())) return;
    if (run.menu) {
        const VincoHook& h = *table();
        const auto here = [] { return part(onScreen(), 0.6f, 0.44f, 0.98f, 0.52f); };
        const std::vector<uint32_t> empty = here();
        std::vector<uint32_t> german;
        check("(a thread of a plugin writes German, past the menu's filter)", until([&] { return h.directBegin(), line(h, "SCHLIESSEN"), h.directEnd(), Sleep(20), (german = here()) != empty; }) && until([&] { return here() == empty; }));
        const EachTick draws([&] { line(h, "CLOSE MENU"); });
        check("menu: a script's English text still becomes German", until([&] { return here() == german; }));
        look("a text through the menu's filter");
    }
    check("nothing was switched off, and nothing has faulted", countOf(detourList(), "\toff\t") == 0 && run.said("a fault") == 0, run.log());
}

static void updateCases() {
    Start& run = *g_run;  // old names on purpose
    const std::string log = run.log();
    check("the settings of the old version are there before any plugin starts",
          log.find("taken over: ViceMenu_Launch.ini is now VINCO_Launch.ini") < log.find("] plugin") && bytesOf(run.home() / "VINCO_Launch.ini").find("lang=es") != std::string::npos, log);
    check("and the old file stays where it was", bytesOf(run.mods / "ViceMenu_Launch.ini") == bytesOf(run.home() / "VINCO_Launch.ini"));
    if (!run.menu) return;
    firstScreens();
    check("menu: it speaks the language of the old version, and asks for none", until([&] { return run.said("page home") + run.said("page test reports") > 0; }) && run.said("launch screen: language Espa") > 0);
    Sleep(500);
    look("after an update");
}

// Each file that is written waits for the disk for two and a half seconds. Whoever plays must not notice it: not in his keys, not in the game's scripts.
static void slowDiskCases() {
    Start& run = *g_run;
    const auto kept = [&] { return std::atoi(bytesOf(run.mods / "scripts" / "keeper" / "store.json").substr(0, 40).c_str() + 5); };  // {"n":12}
    g_patience = 60'000;
    firstScreens();
    run.plays = true;
    check("the first tick", run.says("tick: the first one"));
    closeFirstScreen(true);
    check("menu: the mod runs", run.says("keeper: it begins with 0"), run.log());
    run.stood = 0;
    const int flushes = g_flushes;
    check("a mod that keeps something every second gets it on the disk", until([&] { return kept() > 0 && g_flushes >= flushes + 3; }), bytesOf(run.mods / "scripts" / "keeper" / "store.json"));
    check("... and the game's scripts do not stand still meanwhile", run.stood < kSlowFlush * 4 / 5, std::to_string(run.stood) + " ms");
    const int before = kept();
    const bool again = reload();  // first, so that the log tells what came of it
    check("Insert loads everything again", again, run.log());
    int after = 0;
    until([&] {
        const std::string log = run.log(), words = "keeper: it begins with ";
        const size_t at = log.rfind(words);
        return after = std::atoi(log.c_str() + at + words.size()), after > 0;
    });
    check("... and nothing is lost that was still on its way to the disk", after >= before && after > 0, std::to_string(before) + ", " + std::to_string(after));
    std::error_code e;
    check("the answer and the language are kept", until([&] { return bytesOf(run.home() / "VINCO_Licence.ini").find("answer=accepted") != std::string::npos && bytesOf(run.home() / "VINCO_Launch.ini").find("lang=") != std::string::npos; }));
    check("the game saw no key but Insert", Game::sawAny().find("13:") == std::string::npos && Game::sawAny().find("27:") == std::string::npos, Game::sawAny());
}

static void leave() {  // what the first program reads: when this start came to its end, and how many checks have failed in it
    std::ofstream(g_run->mods.parent_path() / "left.txt") << GetTickCount64() << ' ' << vtest::failed;
}
static void scene() {
    Start& run = *g_run;
    const bool first = run.scene == L"first", known = run.scene != L"other-build";
    g_front = run.game.window;
    const RECT game = run.game.area();
    ShowCursor(FALSE), ClipCursor(&game);  // as the game has them while it is played
    if (run.scene.rfind(L"hang", 0) == 0) return hangCases(run.scene == L"hang-load");
    if (run.scene == L"behind") return behindCases();
    if (!startUp()) return;
    tableCases(known);
    check("copies of plugins of earlier starts are gone", onlyOurCopies());
    if (run.scene == L"update") return updateCases();
    if (run.scene == L"slow-disk") return slowDiskCases();
    if (run.menu && first) firstScreens();
    run.plays = true;
    check("the first tick", run.says("tick: the first one"));
    if (run.menu && known) closeFirstScreen(first);  // in another build the menu leaves its first screens out
    if (run.menu) check("menu: its script runs", run.says("VINCO ready on game build"));
    if (first) {
        nativeCases();
        drawingCases();
        inputCases();
        gameCases(true);
        if (run.menu) menuCases();
        onlyOnceCases();
        idleCase();
        reloadCases();
    } else if (known) {
        check("a plugin that faults in its start stays away, the others run",
              run.said("plugin: bad.asi was not started, a fault in its vincoStart: 0xC0000005") == 1 && run.said("; plugins: 2; ") == 1 && !GetModuleHandleW(L"bad.asi"), run.log());
        nativeCases();
        drawingCases();
        if (run.menu) {  // the first start offers the language of Windows, so it is another one on another computer
            const std::string kept = bytesOf(run.home() / "VINCO_Launch.ini");
            const char* const name = kept.find("lang=de") != std::string::npos ? "Deutsch" : kept.find("lang=es") != std::string::npos ? "Espa" : "English";
            check("menu: the licence is not asked for again, and the language is the one of the first start", kept.find("lang=") != std::string::npos && run.said("the window is up") == 0 && run.said(std::string("launch screen: language ") + name) > 0, kept);
        }
        std::puts("      now the game crashes");
        std::fflush(stdout);
        inScript([] { table()->setDoing("wholetest: before the crash"); });
        leave();
        g_run->crash = true;
        Sleep(20'000);
    } else {
        check("it is in the log that this build is not known", run.said("not known: what needs fixed addresses switches itself off") == 1);
        nativeCases();
        drawingCases();
        gameCases(false);
        static char report[17000] = "";
        const uint32_t need = table()->lastCrash(report, sizeof report);
        check("the report of the crash before is there to be shown", need > 100 && std::strstr(report, "wholetest: before the crash") && std::strstr(report, "0xC0000005"), report);
        leave();
        std::puts("      now somebody ends the game from outside");
        std::fflush(stdout);
        wchar_t name[64] = L"";
        GetEnvironmentVariableW(L"WHOLETEST_END", name, 64);
        SetEvent(OpenEventW(EVENT_MODIFY_STATE, FALSE, name));
        Sleep(20'000);
    }
}

static int gameProcess(wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // this process may end at any moment
    const ULONGLONG began = GetTickCount64();
    static Start run;
    g_run = &run;
    run.scene = argv[2], run.mods = argv[3], run.image = argv[4], run.menu = !wcscmp(argv[5], L"menu");
    wchar_t folder[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"WHOLETEST_LOOK", folder, MAX_PATH);
    run.look = folder;
    run.before = run.logs();
    if (!check("(the made-up player and his screen)", pretend(run.scene == L"slow-disk")) || !check("(the game's window with a Direct3D 12 picture)", run.game.open())) return vtest::finish("wholetest");
    std::thread test([] {
        scene();
        g_run->ends = true;
    });
    std::thread([] {  // the thread of the game's scripts, which loads the image as a layer does it
        while (!g_run->loads) Sleep(5);
        g_run->module = LoadLibraryW(g_run->image.c_str());
        if (!g_run->module) std::printf("note  Windows does not load the made-up image (error %lu)\n", GetLastError());
        const auto playFrame = from<int (*)()>(g_run->module, "playFrame");
        for (ULONGLONG last = 0;; Sleep(5)) {
            if (g_run->plays && playFrame) {
                playFrame(), ++g_run->frames;
                const ULONGLONG now = GetTickCount64();
                if (last && now - last > g_run->stood) g_run->stood = now - last;
                last = now;
            }
            if (g_run->crash) *reinterpret_cast<volatile int*>(16) = 1;
        }
    }).detach();
    run.game.loop(run.ends);
    test.join();
    if (!run.look.empty()) std::ofstream(run.look / (fs::path(run.scene).string() + ".log"), std::ios::binary) << run.log();
    if (!run.look.empty()) note(std::to_string((GetTickCount64() - began) / 1000) + " s");
    const int code = vtest::finish("wholetest, " + fs::path(run.scene).string());
    leave();
    return code;
}

// The game's file under the name that the layer gives it, with the time stamp of the build. Its header names the made-up list of functions from
// the start: the hook may look at the image while Windows is still loading it.
static bool imageFile(const fs::path& from, const fs::path& to, uint32_t build) {
    std::string bytes = bytesOf(from);
    const HMODULE module = LoadLibraryW(from.c_str());
    const auto* const list = module ? reinterpret_cast<const uint8_t*>(GetProcAddress(module, "g_functions")) : nullptr;
    if (!list) return false;
    const IMAGE_DATA_DIRECTORY place = {static_cast<DWORD>(list - reinterpret_cast<const uint8_t*>(module)), 4 * sizeof(RUNTIME_FUNCTION)};
    FreeLibrary(module);
    const size_t header = static_cast<size_t>(*reinterpret_cast<const int32_t*>(bytes.data() + 0x3C));
    std::memcpy(bytes.data() + header + offsetof(IMAGE_NT_HEADERS64, FileHeader.TimeDateStamp), &build, sizeof build);
    std::memcpy(bytes.data() + header + offsetof(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION]), &place, sizeof place);
    std::ofstream(to, std::ios::binary) << bytes;
    return true;
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc > 5 && !wcscmp(argv[1], L"--game")) return gameProcess(argv);
    if (argc < 7) return std::puts("wholetest <VINCOHook.dll> <VINCO.asi or -> <the game's image> <the plugin> <testplugin> <folder of the source>"), 2;
    const bool menu = wcscmp(argv[2], L"-") != 0;
    const fs::path source = argv[6];
    vtest::TempFolder own("wholetest");
    const fs::path mods = own.path() / "mods", update = own.path() / "update", slow = own.path() / "slow", temp = own.path() / "temp";
    const fs::path image = own.path() / "victory-image-0123456789.dll", other = own.path() / "victory-image-9876543210.dll";
    fs::create_directories(own.path() / "rival"), fs::create_directories(temp);
    fs::copy_file(argv[1], own.path() / "rival" / "VINCOHook.dll");
    for (const fs::path& to : {mods, update, slow}) {  // as a player has it after the installation
        fs::create_directories(to / "VINCO" / "plugins");
        fs::copy_file(argv[1], to / "VINCOHook.dll");
        fs::copy_file(menu ? argv[2] : argv[5], to / "VINCO" / "VINCO.asi");  // without the menu, the harmless plugin stands in its place
        fs::copy_file(argv[4], to / "VINCO" / "plugins" / "whole.asi"), fs::copy_file(argv[5], to / "VINCO" / "plugins" / "bad.asi");
        for (const char* folder : {"lang", "mapnames"}) fs::copy(source / folder, to / "VINCO" / folder, fs::copy_options::recursive);
        for (const auto& file : fs::directory_iterator(source))
            if (file.path().filename().string().rfind("VINCO_", 0) == 0 && file.path().extension() == ".tsv") fs::copy_file(file.path(), to / "VINCO" / file.path().filename());
    }
    // old names on purpose: what a player of an older version has
    own.put("update/VINCO-VERSION.txt", "0.10.0\r\n"), own.put("update/ViceMenu_Launch.ini", "lang=es\r\nshow=1\r\n");
    own.put("slow/scripts/keeper/manifest.ini", "name = Keeper\r\nversion = 1.0.0\r\npermissions = none\r\n");
    own.put("slow/scripts/keeper/main.lua", "vh.log('keeper: it begins with ' .. vh.store.get('n', 0))\nvh.every(200, function() vh.store.set('n', vh.store.get('n', 0) + 1) end)\n");
    SetEnvironmentVariableW(L"TMP", temp.c_str()), SetEnvironmentVariableW(L"TEMP", temp.c_str()), SetEnvironmentVariableW(L"LOCALAPPDATA", temp.c_str());
    // The made-up game bears the name of a layer under which the start screen may come before the game (hook/layers_known.h). Under a name nobody
    // knows it waits. Not VODKA's: its data folder may really be on this PC.
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const fs::path program = own.path() / "jaxe.exe";
    fs::copy_file(self, program);
    check("(the made-up game can be made)", imageFile(argv[3], image, vinco::kKnownBuild) && imageFile(argv[3], other, kOtherBuild));
    if (!menu) std::puts("note  VINCO.asi is not built here: only the hook and small plugins are looked at");

    const std::wstring name = L"wholetest-" + std::to_wstring(GetCurrentProcessId());
    const HDESK desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop) return vtest::skip("wholetest", "Windows gives no second desktop");
    const auto start = [&](const std::wstring& scene, const fs::path& mods, const fs::path& game, const wchar_t* orders, HANDLE ends) -> DWORD {
        std::printf("---- %ls\n", scene.c_str());
        fs::remove(own.path() / "left.txt");
        std::fflush(stdout);
        std::wstring line = L"\"" + program.wstring() + L"\" --game " + scene + L" \"" + mods.wstring() + L"\" \"" + game.wstring() + L"\" " + (menu ? L"menu" : L"-"), there = name;
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", orders);
        STARTUPINFOW s{};
        s.cb = sizeof s, s.lpDesktop = there.data(), s.dwFlags = STARTF_USESTDHANDLES;
        const HANDLE me = GetCurrentProcess();
        DuplicateHandle(me, GetStdHandle(STD_OUTPUT_HANDLE), me, &s.hStdOutput, 0, TRUE, DUPLICATE_SAME_ACCESS);
        s.hStdError = s.hStdOutput;
        PROCESS_INFORMATION p{};
        DWORD code = 98;
        // The game gets its turn before a build beside it: keys and blocks run against time.
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | ABOVE_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &s, &p)) {
            const HANDLE first[] = {p.hProcess, ends};
            const DWORD what = WaitForMultipleObjects(ends ? 2 : 1, first, FALSE, 120'000);
            if (what != WAIT_OBJECT_0) TerminateProcess(p.hProcess, what == WAIT_OBJECT_0 + 1 ? 77 : 99);
            WaitForSingleObject(p.hProcess, INFINITE);
            GetExitCodeProcess(p.hProcess, &code);
            CloseHandle(p.hProcess), CloseHandle(p.hThread);
        }
        CloseHandle(s.hStdOutput);
        return code;
    };
    const HANDLE end = CreateEventW(nullptr, FALSE, FALSE, (L"Local\\" + name).c_str());
    SetEnvironmentVariableW(L"WHOLETEST_END", (L"Local\\" + name).c_str());
    std::string more;  // the newest of the files that logs() has counted
    const auto logs = [&](const char* start) {
        int n = 0;
        std::error_code e;
        for (fs::directory_iterator it(mods / "VINCO" / "logs", e), last; !e && it != last; it.increment(e))
            if (it->path().filename().string().rfind(start, 0) == 0) ++n, more = bytesOf(it->path());
        return n;
    };
    uint64_t left = 0;
    const auto endsWith = [&](const char* what, DWORD code, DWORD wanted) {
        int failed = -1;
        std::ifstream(own.path() / "left.txt") >> left >> failed;
        if (check(what, code == wanted && failed == 0, "exit code " + hex(code) + ", failed checks: " + std::to_string(failed))) return;
        logs("VINCOHook");
        std::puts(more.c_str());
    };
    endsWith("the first start of all is as it should be, and the game ends by itself", start(L"first", mods, image, nullptr, nullptr), 0);
    const uint64_t took = GetTickCount64() - left;
    check("it is gone at once", took < 5000, std::to_string(took) + " ms");
    check("a game that ends well leaves no crash report", logs("VINCO_crash") == 0);
    endsWith("the second start, which ends in a crash", start(L"again", mods, image, L";bad.asi:fault;", nullptr), 0xC0000005);
    check("its report says what was going on", logs("VINCO_crash") == 1 && more.find("wholetest: before the crash") != std::string::npos, more);
    endsWith("the third start, in another build of the game, ended from outside", start(L"other-build", mods, other, nullptr, end), 77);
    endsWith("the first start after an update", start(L"update", update, image, nullptr, nullptr), 0);
    // The licence is accepted and the first screens are over by now, as in most starts.
    endsWith("a start with a plugin that hangs in its vincoStart", start(L"hang", mods, image, L";bad.asi:hang;", nullptr), 0);
    endsWith("a start with one that hangs while it is loaded", start(L"hang-load", mods, image, L";bad.asi:hang-load;", nullptr), 0);
    if (menu) endsWith("the first start, with a disk that somebody else keeps busy", start(L"slow-disk", slow, image, nullptr, nullptr), 0);
    fs::copy_file(argv[5], mods / "VINCO" / "plugins" / "zz_no.asi");
    if (menu) {
        const fs::path settings = mods / "VINCO" / "VINCO_Launch.ini";
        const std::string text = std::regex_replace(bytesOf(settings), std::regex("lang=[a-z]+"), "lang=de");
        std::ofstream(settings, std::ios::binary) << text;
    }
    endsWith("a start with one that does not want to run, behind one that is slow", start(L"behind", mods, image, L";bad.asi:hang-load;zz_no.asi:refuse;zz_no.asi:give-back;", nullptr), 0);
    CloseDesktop(desktop);
    return vtest::finish("wholetest");
}
#endif
