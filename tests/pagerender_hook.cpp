// Offline page renderer: a stand-in ViceHook.dll that loads the real ViceMenu.asi without the game, walks through
// every menu page with the menu's own keys and saves each frame as a PNG (the gallery on the README).
//
// The menu is the unchanged plugin binary. This DLL only provides ViceHook's exports:
//   - drawing (drawRect, drawText, drawImage, drawImageRegion) is recorded per frame and painted with Direct2D and
//     DirectWrite exactly as src/overlay.cpp paints it (normalized coordinates, Segoe UI semibold, same alignment);
//   - scriptRegister / scriptWait run the menu's script on a fiber, one frame per scriptWait;
//   - every native call returns zero cells and nothing is called in a game (getGameBase is null, so rows that need
//     game code find no matching code bytes and stay idle);
//   - keys reach the menu through its registered keyboard handler.
// Two Windows functions are redirected in the menu's import table only: GetForegroundWindow (the menu closes when the
// game window loses focus; here a hidden window of this process stands in) and GetAsyncKeyState (so the keyboard of
// the person running the renderer cannot reach the menu).
//
// Usage (tools/render_gallery.py does all of it): pagerender.exe <folder with ViceMenu.asi and its data> <out folder>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#define PR_API extern "C" __declspec(dllexport)

namespace {

enum Kind { RECT_, TEXT_, IMAGE_ };
struct Item {
    Kind kind;
    float x, y, w, h;
    uint32_t rgba;
    int align;  // text alignment, or texture id for images
    std::wstring str;
    float sx = 0, sy = 0, sw = 0, sh = 0;
};

std::vector<Item> g_building, g_frame;
std::vector<std::wstring> g_textures;
std::wstring g_dir;  // folder of ViceMenu.asi (and of this DLL's stand-in role)
FILE* g_log = nullptr;

void (*g_scriptMain)() = nullptr;
void (*g_unload)() = nullptr;
std::vector<void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL)> g_keyHandlers;
void* g_mainFiber = nullptr;
void* g_scriptFiber = nullptr;
HWND g_window = nullptr;
uint64_t g_cells[32] = {};

std::wstring wide(const char* s) {
    if (!s) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

void logf(const char* fmt, ...) {
    if (!g_log) return;
    va_list a;
    va_start(a, fmt);
    vfprintf(g_log, fmt, a);
    va_end(a);
    fputc('\n', g_log);
    fflush(g_log);
}

// ---- Redirected imports of the menu (its import address table only) ----------------------------------------------
HWND WINAPI fakeForegroundWindow() { return g_window; }
SHORT WINAPI fakeAsyncKeyState(int) { return 0; }
bool g_leftDown = false, g_mouseMode = false;  // the simulated mouse of the style test
float g_mouseX = 0.f, g_mouseY = 0.f;

void patchImport(HMODULE module, const char* dll, const char* name, void* replacement) {
    auto* base = reinterpret_cast<uint8_t*>(module);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp(reinterpret_cast<const char*>(base + imp->Name), dll) != 0) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* byName = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (strcmp(reinterpret_cast<const char*>(byName->Name), name) != 0) continue;
            DWORD old = 0;
            VirtualProtect(&slots->u1.Function, sizeof(void*), PAGE_READWRITE, &old);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
            VirtualProtect(&slots->u1.Function, sizeof(void*), old, &old);
            logf("redirected %s!%s", dll, name);
        }
    }
}

// ---- Painting (same rules as src/overlay.cpp paint) ---------------------------------------------------------------
D2D1_COLOR_F colour(uint32_t rgba) {
    return D2D1::ColorF(((rgba >> 24) & 0xFF) / 255.f, ((rgba >> 16) & 0xFF) / 255.f, ((rgba >> 8) & 0xFF) / 255.f,
                        (rgba & 0xFF) / 255.f);
}

struct Painter {
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    std::map<int, ID2D1Bitmap*> bitmaps;
    std::map<std::pair<int, int>, IDWriteTextFormat*> formats;
    int w = 1920, h = 1080;

    bool init() {
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return false;
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d))) return false;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown**>(&dw))))
            return false;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))))
            return false;
        if (FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)))
            return false;
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                                  D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                                    D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (FAILED(d2d->CreateWicBitmapRenderTarget(target, &props, &rt))) return false;
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }

    ID2D1Bitmap* bitmap(int id) {
        auto found = bitmaps.find(id);
        if (found != bitmaps.end()) return found->second;
        ID2D1Bitmap* bmp = nullptr;
        if (id >= 0 && id < static_cast<int>(g_textures.size())) {
            IWICBitmapDecoder* dec = nullptr;
            IWICBitmapFrameDecode* frame = nullptr;
            IWICFormatConverter* conv = nullptr;
            if (SUCCEEDED(wic->CreateDecoderFromFilename(g_textures[id].c_str(), nullptr, GENERIC_READ,
                                                         WICDecodeMetadataCacheOnDemand, &dec)) &&
                SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
                SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                           WICBitmapPaletteTypeMedianCut)))
                rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
            if (conv) conv->Release();
            if (frame) frame->Release();
            if (dec) dec->Release();
        }
        if (!bmp) logf("texture %d could not be decoded", id);
        bitmaps[id] = bmp;
        return bmp;
    }

    IDWriteTextFormat* format(float px, int align) {
        const std::pair<int, int> key{static_cast<int>(std::lround(px * 4.f)), align};
        auto found = formats.find(key);
        if (found != formats.end()) return found->second;
        IDWriteTextFormat* fmt = nullptr;
        if (FAILED(dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                        DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &fmt)))
            return nullptr;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        fmt->SetTextAlignment(align == 1   ? DWRITE_TEXT_ALIGNMENT_CENTER
                              : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                           : DWRITE_TEXT_ALIGNMENT_LEADING);
        formats.emplace(key, fmt);
        return fmt;
    }

    // Backdrop instead of the game image: a dark, slightly blue gradient.
    void backdrop(ID2D1SolidColorBrush* brush) {
        for (int band = 0; band < 54; ++band) {
            const float t = band / 53.f;
            brush->SetColor(D2D1::ColorF(0.05f + 0.03f * t, 0.06f + 0.03f * t, 0.09f + 0.05f * t, 1.f));
            rt->FillRectangle(D2D1::RectF(0, h * band / 54.f, static_cast<float>(w), h * (band + 1) / 54.f + 1), brush);
        }
    }

    bool paint(const std::vector<Item>& items, const std::wstring& file) {
        rt->BeginDraw();
        ID2D1SolidColorBrush* brush = nullptr;
        rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
        if (!brush) return false;
        backdrop(brush);
        for (auto& it : items) {
            if (it.kind == IMAGE_) {
                ID2D1Bitmap* bmp = bitmap(it.align);
                if (!bmp) continue;
                const D2D1_SIZE_F sz = bmp->GetSize();
                const float x = it.x * w, y = it.y * h, bw = it.w * w;
                if (it.sw > 0 && it.sh > 0) {
                    const float sx = std::clamp(it.sx, 0.f, sz.width), sy = std::clamp(it.sy, 0.f, sz.height);
                    const float sr = std::min(sx + it.sw, sz.width), sb = std::min(sy + it.sh, sz.height);
                    if (sr <= sx || sb <= sy) continue;
                    const float bh = it.h > 0 ? it.h * h : bw * (sb - sy) / (sr - sx);
                    const D2D1_RECT_F src = D2D1::RectF(sx, sy, sr, sb);
                    rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                                   D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
                    continue;
                }
                const float bh = it.h > 0 ? it.h * h : sz.width > 0 ? bw * sz.height / sz.width : 0;
                rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                               D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                continue;
            }
            brush->SetColor(colour(it.rgba));
            if (it.kind == RECT_) {
                const float left = std::round(it.x * w), top = std::round(it.y * h);
                const float right = std::round((it.x + it.w) * w), bottom = std::round((it.y + it.h) * h);
                if (right > left && bottom > top) rt->FillRectangle(D2D1::RectF(left, top, right, bottom), brush);
                continue;
            }
            const float px = std::max(6.f, it.h * h);
            IDWriteTextFormat* fmt = format(px, it.align);
            if (!fmt) continue;
            const float x = it.x * w, y = it.y * h, span = static_cast<float>(w);
            const D2D1_RECT_F box = it.align == 1   ? D2D1::RectF(x - span, y, x + span, y + px * 2)
                                    : it.align == 2 ? D2D1::RectF(x - span, y, x, y + px * 2)
                                                    : D2D1::RectF(x, y, x + span, y + px * 2);
            rt->DrawText(it.str.c_str(), static_cast<UINT32>(it.str.size()), fmt, box, brush);
        }
        brush->Release();
        if (FAILED(rt->EndDraw())) return false;
        return save(file);
    }

    bool save(const std::wstring& file) {
        IWICStream* stream = nullptr;
        IWICBitmapEncoder* enc = nullptr;
        IWICBitmapFrameEncode* frame = nullptr;
        bool ok = SUCCEEDED(wic->CreateStream(&stream)) &&
                  SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
                  SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                  SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
                  SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
                  SUCCEEDED(frame->SetSize(w, h));
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        ok = ok && SUCCEEDED(frame->SetPixelFormat(&fmt)) && SUCCEEDED(frame->WriteSource(target, nullptr)) &&
             SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
        if (frame) frame->Release();
        if (enc) enc->Release();
        if (stream) stream->Release();
        return ok;
    }
};

// ---- Script fiber --------------------------------------------------------------------------------------------------
void CALLBACK scriptFiber(void*) {
    if (g_scriptMain) g_scriptMain();
    for (;;) SwitchToFiber(g_mainFiber);  // the menu's loop never ends; this only guards a return
}

// One script frame: the menu runs until its next scriptWait; what it drew is this frame.
void runFrame() {
    g_building.clear();
    SwitchToFiber(g_scriptFiber);
    g_frame = g_building;
}

void press(DWORD vk) {
    const BYTE scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    const BOOL extended = vk == VK_NEXT || vk == VK_PRIOR || vk == VK_DIVIDE;
    for (auto h : g_keyHandlers) h(vk, 1, scan, extended, FALSE, FALSE, FALSE);
    runFrame();
    for (auto h : g_keyHandlers) h(vk, 1, scan, extended, FALSE, TRUE, TRUE);
}

// Lets animations and lazy loads settle: a number of frames at about 60 per second.
void settle(int frames) {
    for (int i = 0; i < frames; ++i) {
        runFrame();
        Sleep(16);
    }
}

// Clicks the middle of the first text of the frame that reads `text` (a button caption). False: no such text.
bool clickText(const wchar_t* text) {
    for (auto& it : g_frame)
        if (it.kind == TEXT_ && it.str == text) {
            g_mouseX = it.x;
            g_mouseY = it.y + 0.004f;
            g_leftDown = true;
            runFrame();
            g_leftDown = false;
            settle(10);
            return true;
        }
    return false;
}
bool frameHas(const wchar_t* text) {
    for (auto& it : g_frame)
        if (it.kind == TEXT_ && it.str == text) return true;
    return false;
}

// Texts of the frame without digits (clocks and counters change from frame to frame).
std::wstring signature(const std::vector<Item>& items) {
    std::wstring s;
    for (auto& it : items)
        if (it.kind == TEXT_)
            for (wchar_t c : it.str)
                if (!iswdigit(c)) s += c;
    return s;
}

}  // namespace

// ---- ViceHook exports the menu imports ----------------------------------------------------------------------------
PR_API void scriptRegister(HMODULE, void (*main)()) { g_scriptMain = main; }
PR_API void scriptUnregister(HMODULE) {}
PR_API void scriptSetUnloadCallback(HMODULE, void (*callback)()) { g_unload = callback; }
PR_API void scriptWait(DWORD) { SwitchToFiber(g_mainFiber); }
PR_API void nativeInit(uint64_t) { std::fill(std::begin(g_cells), std::end(g_cells), 0); }
PR_API void nativePush64(uint64_t) {}
PR_API uint64_t* nativeCall() {
    std::fill(std::begin(g_cells), std::end(g_cells), 0);
    return g_cells;
}
PR_API BOOL nativeExists(uint64_t) { return TRUE; }
PR_API int nativeLastFault() { return 0; }
PR_API void keyboardHandlerRegister(void (*h)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL)) { g_keyHandlers.push_back(h); }
PR_API void keyboardHandlerUnregister(void (*h)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL)) {
    g_keyHandlers.erase(std::remove(g_keyHandlers.begin(), g_keyHandlers.end(), h), g_keyHandlers.end());
}
PR_API bool keyDownRaw(int vk) { return vk == VK_LBUTTON && g_leftDown; }
PR_API void blockGameInput(uint32_t) {}
PR_API void blockGameKey(int) {}
PR_API BOOL setScriptClockFrozen(BOOL) { return TRUE; }
PR_API void drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if ((rgba & 0xFF) == 0) return;
    g_building.push_back({RECT_, x, y, w, h, rgba, 0, {}});
}
PR_API void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    g_building.push_back({TEXT_, x, y, 0, size, rgba, align, wide(utf8)});
}
PR_API int createTexture(const char* utf8Path) {
    if (!utf8Path) return -1;
    std::wstring p = wide(utf8Path);
    const bool relative = p.size() < 2 || (p[1] != L':' && p[0] != L'\\' && p[0] != L'/');
    if (relative) p = g_dir + L"\\" + p;
    if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) return -1;
    g_textures.push_back(p);
    return static_cast<int>(g_textures.size() - 1);
}
PR_API void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    const auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0) return;
    g_building.push_back({IMAGE_, x, y, w, h, a, texture, {}});
}
PR_API void drawImageRegion(int texture, float x, float y, float w, float h, int srcX, int srcY, int srcW, int srcH,
                            float opacity) {
    const auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0 || srcW <= 0 || srcH <= 0 || srcX < 0 || srcY < 0) return;
    Item item{IMAGE_, x, y, w, h, a, texture, {}};
    item.sx = static_cast<float>(srcX);
    item.sy = static_cast<float>(srcY);
    item.sw = static_cast<float>(srcW);
    item.sh = static_cast<float>(srcH);
    g_building.push_back(item);
}
PR_API void unloadTexture(int) {}
PR_API void showNotification(const char* utf8) { logf("notification: %s", utf8 ? utf8 : ""); }
PR_API void overlaySetMouseMode(bool on) { g_mouseMode = on; }
PR_API bool overlayMousePosition(float* x, float* y) {
    if (!g_leftDown || !x || !y) return false;
    *x = g_mouseX;
    *y = g_mouseY;
    return true;
}
PR_API int overlayTakeMouseWheel() { return 0; }
PR_API BOOL spawnObject(uint64_t, float, float, float, int*) { return FALSE; }
PR_API BOOL spawnVehicle(uint64_t, float, float, float, float, int*) { return FALSE; }
PR_API BOOL spawnPed(uint64_t, float, float, float, float, int*) { return FALSE; }
PR_API BOOL giveWeapon(int, uint32_t) { return FALSE; }
PR_API int getVehicleParts(int, uint32_t*, int) { return -1; }
PR_API BOOL addVehiclePart(int, uint32_t) { return FALSE; }
PR_API BOOL removeVehiclePart(int, uint32_t) { return FALSE; }
PR_API uint32_t getGameVersion() { return 1794606036u; }  // Xbox Series 1.0.2.1, the build the menu is made for
PR_API uint32_t getHookVersion() { return 0x000304; }
PR_API void logLine(const char* utf8) { logf("%s", utf8 ? utf8 : ""); }
PR_API uint32_t getRunLogPath(const char* baseName, char* out, uint32_t size) {
    const std::filesystem::path dir = std::filesystem::path(g_dir) / L"ViceLogs";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::string path = narrow((dir / (wide(baseName) + L"_render.log")).wstring());
    const auto need = static_cast<uint32_t>(path.size() + 1);
    if (out && size >= need) memcpy(out, path.c_str(), need);
    return need;
}
PR_API void* getGameBase() { return nullptr; }
PR_API void vhTraceNatives(const char*, char* out, int size) { if (out && size > 0) out[0] = 0; }
PR_API void vhTraceCount(int, char* out, int size) { if (out && size > 0) out[0] = 0; }
PR_API void vhTraceStop(char* out, int size) { if (out && size > 0) out[0] = 0; }
PR_API void vhTraceStatus(char* out, int size) { if (out && size > 0) out[0] = 0; }
PR_API int vhTraceActive() { return 0; }
PR_API uint64_t vhTraceNext(uint64_t, char* out, int size) {
    if (out && size > 0) out[0] = 0;
    return 0;
}

// ---- Driver ---------------------------------------------------------------------------------------------------------
// Opens the menu, then for every group (Page Down) every page (Num 9) until a page repeats. Writes
// <out>\page_GG_PP.png and <out>\pages.tsv (file, then the frame's texts, tab separated) for tools/render_gallery.py.
PR_API int vhRenderPages(const wchar_t* asiPath, const wchar_t* outDir) {
    g_dir = std::filesystem::path(asiPath).parent_path().wstring();
    std::filesystem::create_directories(outDir);
    g_log = _wfopen((std::wstring(outDir) + L"\\render.log").c_str(), L"w");
    Painter painter;
    if (!painter.init()) {
        logf("Direct2D/WIC unavailable");
        return 2;
    }
    g_window = CreateWindowExW(0, L"STATIC", L"VINCO page renderer", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr,
                               nullptr);
    g_mainFiber = ConvertThreadToFiber(nullptr);
    HMODULE menu = LoadLibraryW(asiPath);
    if (!menu || !g_scriptMain) {
        logf("could not load the menu (error %lu)", GetLastError());
        return 3;
    }
    patchImport(menu, "USER32.dll", "GetForegroundWindow", reinterpret_cast<void*>(&fakeForegroundWindow));
    patchImport(menu, "USER32.dll", "GetAsyncKeyState", reinterpret_cast<void*>(&fakeAsyncKeyState));
    g_scriptFiber = CreateFiber(1 << 20, scriptFiber, nullptr);
    settle(30);  // start-up: build pages, load lists and the picture index
    press(VK_F4);
    settle(40);

    FILE* index = _wfopen((std::wstring(outDir) + L"\\pages.tsv").c_str(), L"w, ccs=UTF-8");
    std::set<std::wstring> all;
    int written = 0;
    auto shot = [&](const wchar_t* name) {
        const bool ok = painter.paint(g_frame, std::wstring(outDir) + L"\\" + name);
        logf("%s %s (%zu items)", narrow(name).c_str(), ok ? "written" : "FAILED", g_frame.size());
        if (index) {
            fwprintf(index, L"%ls", name);
            for (auto& it : g_frame)
                if (it.kind == TEXT_) {
                    std::wstring t = it.str;
                    std::replace(t.begin(), t.end(), L'\t', L' ');
                    std::replace(t.begin(), t.end(), L'\n', L' ');
                    fwprintf(index, L"\t%ls", t.c_str());
                }
            fwprintf(index, L"\n");
        }
        return ok;
    };
    // VH_RENDER_STYLES=1: only the two designs, switched with the menu open (round 31): start on the mini bar, NUM * to
    // the full screen, the MINI BAR button back, FULL SCREEN on the bar to the full screen. Exit 5 when one did not show.
    if (GetEnvironmentVariableW(L"VH_RENDER_STYLES", nullptr, 0)) {
        auto isBar = [] { return frameHas(L"FULL SCREEN") && !frameHas(L"MAIN NAVIGATION"); };
        auto isFull = [] { return frameHas(L"MINI BAR") && !frameHas(L"FULL SCREEN"); };
        bool ok = isBar();
        logf("style test: bar at start %d", isBar());
        shot(L"style_1_bar.png");
        press(VK_MULTIPLY);
        settle(10);
        logf("style test: NUM * -> full %d", isFull());
        ok = ok && isFull();
        shot(L"style_2_full.png");
        ok = clickText(L"MINI BAR") && isBar() && ok;
        logf("style test: MINI BAR -> bar %d", isBar());
        shot(L"style_3_bar.png");
        ok = clickText(L"FULL SCREEN") && isFull() && ok;
        logf("style test: FULL SCREEN -> full %d, mouse %d", isFull(), g_mouseMode);
        press(VK_F4);
        settle(10);
        logf("style test: F4 closes %d", !isFull() && !isBar());
        press(VK_F4);
        settle(10);
        logf("style test: F4 opens the last design %d", isFull());
        ok = ok && isFull();
        if (index) fclose(index);
        logf("style test: %s", ok ? "PASS" : "FAIL");
        if (g_unload) g_unload();
        if (g_log) fclose(g_log);
        return ok ? 0 : 5;
    }
    for (int group = 0; group < 14; ++group) {
        std::set<std::wstring> inGroup;
        for (int page = 0; page < 10; ++page) {
            const std::wstring sig = signature(g_frame);
            if (inGroup.count(sig)) break;
            if (group > 0 && page == 0 && all.count(sig)) {  // Page Down came round to a group already rendered
                group = 99;
                break;
            }
            inGroup.insert(sig);
            all.insert(sig);
            wchar_t name[64];
            swprintf(name, 64, L"page_%02d_%02d.png", group + 1, page + 1);
            if (shot(name)) ++written;
            // A workspace page (libraries, workshops) shows a launcher card: open it (Num 5), render the workspace
            // as well, then go back (Num 0).
            if (sig.find(L"OPEN WORKSPACE") != std::wstring::npos) {
                press(VK_NUMPAD5);
                settle(40);
                swprintf(name, 64, L"page_%02d_%02d_ws.png", group + 1, page + 1);
                if (shot(name)) ++written;
                press(VK_NUMPAD0);
                settle(25);
            }
            press(VK_NUMPAD9);
            settle(25);
        }
        if (group >= 99) break;
        press(VK_NEXT);
        settle(25);
    }
    if (index) fclose(index);
    logf("%d pages written", written);
    if (g_unload) g_unload();  // stops the menu's worker threads before the process ends
    if (g_log) fclose(g_log);
    return written > 0 ? 0 : 4;
}
