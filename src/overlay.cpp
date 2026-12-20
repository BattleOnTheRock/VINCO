// The 2D overlay plugins draw with (drawRect / drawText / drawImage) and the
// notifications (showNotification).
//
// GTA VI's scripts have no drawing natives (its UI is data-bound), so ViceHook
// draws on its own: a click-through, layered, topmost window owned by the
// game window, painted with Direct2D/DirectWrite into a premultiplied DIB and
// shown with UpdateLayeredWindow. VIctory runs borderless (never exclusive
// full screen), so the window shows above the game. It is hidden whenever the
// draw list is empty, so it costs nothing while no menu is open.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "core.h"
#include "../sdk/inc/main.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace {

enum Kind { RECT_, TEXT_, IMAGE_, POLY_ };
struct Item {
    Kind kind;
    float x, y, w, h;  // text: x, y, -, size
    uint32_t rgba;     // image: opacity in the low byte
    int align;         // image: texture id
    std::wstring str;
    // image only: source rectangle in texture pixels; sw <= 0 draws the whole texture.
    float sx = 0, sy = 0, sw = 0, sh = 0;
    std::vector<float> pts;  // polygon only: x0, y0, x1, y1, ... (0..1 of the window)
    bool operator==(const Item& o) const {
        return kind == o.kind && x == o.x && y == o.y && w == o.w && h == o.h && rgba == o.rgba && align == o.align &&
               str == o.str && sx == o.sx && sy == o.sy && sw == o.sw && sh == o.sh && pts == o.pts;
    }
};

std::mutex g_lock;
std::vector<Item> g_building;   // script thread
std::vector<Item> g_published;  // read by the overlay thread
bool g_dirty;
HANDLE g_wake;
std::atomic<bool> g_mouseModeRequested{false};
std::atomic<bool> g_mouseModeApplied{false};
std::atomic<HWND> g_ownerWindow{nullptr};
std::atomic<int> g_mouseWheelDelta{0};

bool cursorIsVisible() {
    CURSORINFO ci{sizeof(ci)};
    return GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) != 0;
}

// Shows the cursor for the menu and returns how many ShowCursor(TRUE) calls that took, so closing undoes exactly
// those calls. (Before: closing called ShowCursor(FALSE) until the cursor looked hidden. The display counter belongs
// to the calling thread, the cursor over the game belongs to the game's thread, so up to 64 calls drove this thread's
// counter down without hiding anything; the cursor stayed on the game image until an Alt+Tab.)
int showCursorForMenu() {
    int added = 0;
    for (int i = 0; i < 64 && !cursorIsVisible(); ++i, ++added) showCursorRaw(TRUE);
    return added;
}
void undoCursorShow(int& added) {
    for (; added > 0; --added) showCursorRaw(FALSE);
}

// After closing: the overlay window is click-through again, so the window under the cursor is the game's. A 1 px
// move makes Windows ask that window for its cursor (WM_SETCURSOR), and the game sets its own (hidden) cursor.
void nudgeCursor() {
    POINT p;
    if (!cursorPositionRaw(&p)) return;
    setCursorPosRaw(p.x + 1, p.y);
    setCursorPosRaw(p.x, p.y);
}

}  // namespace
// The game counts as in front when the foreground window is any window of this process: the game's own or the menu's
// overlay. Under Wine / Proton on Linux the compositor may hand the focus to the overlay once it takes the mouse (Sway
// focuses the window under the cursor), or Wine reports no foreground window at all; both closed the menu at once
// (issue #5, 2026-12-20). Here, not in core.cpp, so the test programs that link only the
// overlay find them too. On Windows a window of another program still counts as "not in front".
bool runningUnderWine() {
    static const bool wine = [] {
        const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        return nt && GetProcAddress(nt, "wine_get_version") != nullptr;
    }();
    return wine;
}
bool gameHasFocus() {
    HWND fg = GetForegroundWindow();
    if (!fg) return runningUnderWine();
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}
namespace {

// While settling (1.5 s after closing): if the game wants no cursor but one is still drawn over the game's client
// area, the cursor shape is cleared on the game's input queue (AttachThreadInput + SetCursor(nullptr)). No display
// counter is touched, so a game screen that wants a cursor (pause map) gets it back with its next WM_SETCURSOR.
bool hideLeftoverCursor(HWND owner, bool cursorWasVisible) {
    const int wish = gameCursorWish();
    if (wish == 1 || (wish < 0 && cursorWasVisible)) return false;
    if (!owner || GetForegroundWindow() != owner || !cursorIsVisible()) return false;
    POINT p;
    RECT client;
    if (!cursorPositionRaw(&p) || !GetClientRect(owner, &client)) return false;
    POINT inClient = p;
    if (!ScreenToClient(owner, &inClient) || !PtInRect(&client, inClient)) return false;
    const DWORD gameThread = GetWindowThreadProcessId(owner, nullptr), me = GetCurrentThreadId();
    if (!gameThread || gameThread == me) {
        SetCursor(nullptr);
        return true;
    }
    if (!AttachThreadInput(me, gameThread, TRUE)) return false;
    SetCursor(nullptr);
    AttachThreadInput(me, gameThread, FALSE);
    return true;
}

// VODKA (2026-12-19) hides the game's cursor by its shape: its window answers WM_SETCURSOR with SetCursor(nullptr),
// and the display counter stays "shown". The overlay window has no class cursor, so over the open menu the cursor
// kept that empty shape and could not be seen. While the menu has the mouse, the overlay sets an arrow itself.
HCURSOR menuArrow() {
    static const HCURSOR arrow = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    return arrow;
}
bool cursorShapeEmpty() {
    CURSORINFO ci{sizeof(ci)};
    return GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) != 0 && !ci.hCursor;
}

LRESULT CALLBACK overlayWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (message == WM_SETCURSOR && g_mouseModeApplied.load(std::memory_order_relaxed) && LOWORD(lParam) == HTCLIENT) {
        SetCursor(menuArrow());
        return TRUE;
    }
    if (g_mouseModeApplied.load(std::memory_order_relaxed)) {
        switch (message) {
            case WM_LBUTTONDOWN: case WM_LBUTTONUP:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP:
            case WM_XBUTTONDOWN: case WM_XBUTTONUP:
                return 0; // the menu polls the original mouse state on its script fiber
            case WM_MOUSEWHEEL:
                g_mouseWheelDelta.fetch_add(GET_WHEEL_DELTA_WPARAM(wParam), std::memory_order_relaxed);
                return 0;
        }
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// Textures: paths from createTexture (any thread), decoded on the overlay thread.
struct Texture {
    std::wstring path;
    ID2D1Bitmap* bitmap = nullptr;
    bool failed = false;
    bool unload = false;  // set by unloadTexture; released on the overlay thread
};
std::mutex g_texLock;
std::vector<Texture> g_textures;

struct Toast {
    std::wstring text;
    ULONGLONG until;
};
std::mutex g_toastLock;
std::vector<Toast> g_toasts;
constexpr ULONGLONG kToastMs = 4500, kFadeMs = 400;
// Full-window repaint cap. 16 ms (~60 per second) while a repaint (render + upload) is cheap, 33 ms (~30) when the
// recent repaints took longer than 10 ms on average, so a slow machine is not flooded (adaptive, see overlayThread).
constexpr ULONGLONG kFastRepaintMs = 16, kSlowRepaintMs = 33;
ULONGLONG g_minRepaintMs = kFastRepaintMs;

// Repaint statistics, logged every 10 s while the overlay is painting (render, upload and texture decode times),
// so a choppy menu can be traced to the overlay or to the game's script ticks.
struct PaintStats {
    ULONGLONG since = 0;
    unsigned repaints = 0, decodes = 0;
    double renderMs = 0, renderMax = 0, uploadMs = 0, decodeMs = 0;
    double recent = 0;  // smoothed render + upload time, drives g_minRepaintMs
} g_paintStats;
double msSince(LARGE_INTEGER start) {
    static LARGE_INTEGER freq{};
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
}

std::wstring wide(const char* utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring s(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, s.data(), n);
    return s;
}

HWND findGameWindow() {
    struct Best { HWND hwnd; long area; } best{nullptr, 0};
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(h)) return TRUE;
        wchar_t cls[64];
        GetClassNameW(h, cls, 64);
        if (wcscmp(cls, L"ConsoleWindowClass") == 0 || wcscmp(cls, L"ViceHookOverlay") == 0) return TRUE;
        RECT r;
        GetClientRect(h, &r);
        long area = (r.right - r.left) * (r.bottom - r.top);
        auto b = reinterpret_cast<Best*>(p);
        if (area > b->area) *b = {h, area};
        return TRUE;
    }, reinterpret_cast<LPARAM>(&best));
    return best.hwnd;
}

D2D1_COLOR_F colour(uint32_t rgba) {
    return D2D1::ColorF(((rgba >> 24) & 0xFF) / 255.f, ((rgba >> 16) & 0xFF) / 255.f, ((rgba >> 8) & 0xFF) / 255.f,
                        (rgba & 0xFF) / 255.f);
}

ID2D1Bitmap* decode(ID2D1RenderTarget* rt, IWICImagingFactory* wic, const std::wstring& path) {
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    ID2D1Bitmap* bmp = nullptr;
    if (wic && SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                        WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
        SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeMedianCut)))
        rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    return bmp;
}

ID2D1Bitmap* texture(ID2D1RenderTarget* rt, IWICImagingFactory* wic, int id) {
    std::wstring path;
    {
        std::lock_guard<std::mutex> lock(g_texLock);
        if (id < 0 || id >= static_cast<int>(g_textures.size())) return nullptr;
        auto& t = g_textures[id];
        if (t.bitmap || t.failed) return t.bitmap;
        path = t.path;
    }
    LARGE_INTEGER started;
    QueryPerformanceCounter(&started);
    ID2D1Bitmap* bmp = decode(rt, wic, path);
    g_paintStats.decodeMs += msSince(started);
    ++g_paintStats.decodes;
    if (!bmp) vhLog("overlay: could not decode texture %d", id);
    std::lock_guard<std::mutex> lock(g_texLock);
    g_textures[id].bitmap = bmp;
    g_textures[id].failed = !bmp;
    return bmp;
}

// Text formats, kept between repaints (one per pixel size and alignment) instead of one new
// IDWriteTextFormat per text item and repaint. Owned by the painting thread; dropped when the
// DirectWrite factory changes. Bounded: the menu uses a handful of sizes.
struct TextFormatCache {
    IDWriteFactory* owner = nullptr;
    std::map<std::pair<int, int>, IDWriteTextFormat*> formats;
    void reset(IDWriteFactory* dw) {
        for (auto& f : formats) f.second->Release();
        formats.clear();
        owner = dw;
    }
    IDWriteTextFormat* get(IDWriteFactory* dw, float px, int align) {
        if (dw != owner || formats.size() > 64) reset(dw);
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
};
TextFormatCache g_textFormats;

// Paints a draw list on a w x h target (between BeginDraw and EndDraw).
void paint(ID2D1RenderTarget* rt, IDWriteFactory* dw, IWICImagingFactory* wic, const std::vector<Item>& items, int w,
           int h) {
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    {
        // Release textures (e.g. thumbnail atlas pages) that unloadTexture marked and
        // nothing in this frame draws; device resources belong to this thread.
        std::lock_guard<std::mutex> lock(g_texLock);
        for (size_t id = 0; id < g_textures.size(); ++id) {
            Texture& t = g_textures[id];
            if (!t.unload || !t.bitmap) continue;
            bool used = false;
            for (auto& it : items) used = used || (it.kind == IMAGE_ && it.align == static_cast<int>(id));
            if (used) continue;
            t.bitmap->Release();
            t.bitmap = nullptr;
            t.unload = false;
        }
    }
    ID2D1SolidColorBrush* brush = nullptr;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
    if (!brush) return;
    for (auto& it : items) {
        if (it.kind == IMAGE_) {
            ID2D1Bitmap* bmp = texture(rt, wic, it.align);
            if (!bmp) continue;
            D2D1_SIZE_F sz = bmp->GetSize();
            float x = it.x * w, y = it.y * h, bw = it.w * w;
            if (it.sw > 0 && it.sh > 0) {
                // Atlas tile: clamp the source rectangle to the texture.
                const float sx = std::clamp(it.sx, 0.f, sz.width), sy = std::clamp(it.sy, 0.f, sz.height);
                const float sr = std::min(sx + it.sw, sz.width), sb = std::min(sy + it.sh, sz.height);
                if (sr <= sx || sb <= sy) continue;
                const float bh = it.h > 0 ? it.h * h : bw * (sb - sy) / (sr - sx);
                const D2D1_RECT_F src = D2D1::RectF(sx, sy, sr, sb);
                rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                               D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
                continue;
            }
            float bh = it.h > 0 ? it.h * h : sz.width > 0 ? bw * sz.height / sz.width : 0;
            rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                           D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            continue;
        }
        brush->SetColor(colour(it.rgba));
        if (it.kind == POLY_) {  // a filled polygon, anti-aliased (2026-12-20: 3D route arrows)
            ID2D1Factory* factory = nullptr;
            rt->GetFactory(&factory);
            ID2D1PathGeometry* geo = nullptr;
            if (factory && SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(geo->Open(&sink)) && sink) {
                    sink->SetFillMode(D2D1_FILL_MODE_WINDING);
                    sink->BeginFigure(D2D1::Point2F(it.pts[0] * w, it.pts[1] * h), D2D1_FIGURE_BEGIN_FILLED);
                    for (size_t i = 2; i + 1 < it.pts.size(); i += 2) sink->AddLine(D2D1::Point2F(it.pts[i] * w, it.pts[i + 1] * h));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    if (SUCCEEDED(sink->Close())) rt->FillGeometry(geo, brush);
                    sink->Release();
                }
                geo->Release();
            }
            if (factory) factory->Release();
            continue;
        }
        if (it.kind == RECT_) {
            // Normalized layout coordinates often land between physical pixels
            // (especially at the panel's bottom edge). Snap fills to the pixel
            // grid so translucent antialiased edge rows cannot shimmer over the game.
            const float left = std::round(it.x * static_cast<float>(w));
            const float top = std::round(it.y * static_cast<float>(h));
            const float right = std::round((it.x + it.w) * static_cast<float>(w));
            const float bottom = std::round((it.y + it.h) * static_cast<float>(h));
            if (right > left && bottom > top)
                rt->FillRectangle(D2D1::RectF(left, top, right, bottom), brush);
            continue;
        }
        float px = std::max(6.f, it.h * h);
        IDWriteTextFormat* fmt = g_textFormats.get(dw, px, it.align);
        if (!fmt) continue;
        float x = it.x * w, y = it.y * h, span = static_cast<float>(w);
        D2D1_RECT_F box = it.align == 1   ? D2D1::RectF(x - span, y, x + span, y + px * 2)
                          : it.align == 2 ? D2D1::RectF(x - span, y, x, y + px * 2)
                                          : D2D1::RectF(x, y, x + span, y + px * 2);
        rt->DrawText(it.str.c_str(), static_cast<UINT32>(it.str.size()), fmt, box, brush);
    }
    brush->Release();
}

DWORD WINAPI overlayThread(void*) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = overlayWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ViceHookOverlay";
    RegisterClassW(&wc);

    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dw)))) {
        vhLog("overlay: Direct2D unavailable, drawing is off");
        return 0;
    }
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))))
        vhLog("overlay: no Windows Imaging Component, images are off");
    auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ID2D1DCRenderTarget* rt = nullptr;
    if (FAILED(d2d->CreateDCRenderTarget(&props, &rt))) {
        vhLog("overlay: no Direct2D DC target, drawing is off");
        return 0;
    }
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HWND overlay = nullptr, owner = nullptr;
    HDC mem = CreateCompatibleDC(nullptr);
    HBITMAP dib = nullptr;
    HGDIOBJ originalBitmap = nullptr;
    int dibW = 0, dibH = 0;
    bool shown = false;
    bool mouseMode = false;
    bool cursorWasVisible = false;
    int cursorShows = 0;            // ShowCursor(TRUE) calls made for the menu, undone on close
    ULONGLONG settleUntil = 0;      // after closing: watch for a cursor left on the game image
    bool settleLogged = false;
    RECT previousClip{};
    bool hadClipRect = false;
    std::vector<Item> items;
    bool pending = false;          // a new list arrived but the repaint slot was not free yet
    ULONGLONG lastPaint = 0;

    for (;;) {
        DWORD wait = 250;
        if (settleUntil) wait = 50;
        if (pending) {
            const ULONGLONG since = GetTickCount64() - lastPaint;
            wait = since >= g_minRepaintMs ? 0 : static_cast<DWORD>(g_minRepaintMs - since);
        }
        WaitForSingleObject(g_wake, wait);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);

        // The script fiber requests this only while the menu is open. The
        // overlay never activates the game overlay window, so the game keeps
        // keyboard/controller focus while the cursor is temporarily released.
        bool wantedMouseMode = g_mouseModeRequested.load(std::memory_order_relaxed);
        if (wantedMouseMode && !mouseMode) {
            cursorWasVisible = cursorIsVisible();
            hadClipRect = GetClipCursor(&previousClip) != FALSE;
            clipCursorRaw(nullptr);
            cursorShows = showCursorForMenu();
            const bool shapeWasEmpty = cursorShapeEmpty();
            settleUntil = 0;
            mouseMode = true;
            g_mouseModeApplied.store(true, std::memory_order_relaxed);
            if (overlay) {
                LONG_PTR ex = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
                SetWindowLongPtrW(overlay, GWL_EXSTYLE, ex & ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT));
                SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                // The window under the cursor is the overlay now: a 1 px move makes Windows ask it for its cursor
                // (WM_SETCURSOR above), so the arrow shows at once, not only after the first mouse move.
                SetCursor(menuArrow());
                nudgeCursor();
            }
            static bool loggedEmptyShape = false;
            if (shapeWasEmpty && !loggedEmptyShape) {
                loggedEmptyShape = true;
                vhLog("overlay: the layer hides the cursor by an empty shape (VODKA): the menu sets an arrow while open");
            }
        } else if (!wantedMouseMode && mouseMode) {
            // Under Wine / Proton the compositor may have given the overlay the focus: hand it back to the game, or the
            // game would get no keys after the menu closes (issue #5).
            if (overlay && GetForegroundWindow() == overlay) SetForegroundWindow(owner);
            if (overlay) {
                LONG_PTR ex = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
                SetWindowLongPtrW(overlay, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT);
                SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }
            if (hadClipRect) clipCursorRaw(&previousClip); else clipCursorRaw(nullptr);
            undoCursorShow(cursorShows);
            mouseMode = false;
            g_mouseModeApplied.store(false, std::memory_order_relaxed);
            g_mouseWheelDelta.store(0, std::memory_order_relaxed);
            nudgeCursor();
            settleUntil = GetTickCount64() + 1500;
            settleLogged = false;
        }
        if (settleUntil) {
            if (GetTickCount64() >= settleUntil || mouseMode) {
                settleUntil = 0;
            } else if (hideLeftoverCursor(owner, cursorWasVisible) && !settleLogged) {
                settleLogged = true;
                vhLog("overlay: cursor still drawn over the game after closing the menu (game wants it hidden): cleared");
            }
        }

        bool dirty;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            dirty = g_dirty;
            g_dirty = false;
            if (dirty) items = g_published;
        }
        dirty = dirty || pending;
        pending = false;
        if (!owner || !IsWindow(owner)) {
            if (mouseMode) {
                if (hadClipRect) clipCursorRaw(&previousClip); else clipCursorRaw(nullptr);
                undoCursorShow(cursorShows);
                mouseMode = false;
                g_mouseModeApplied.store(false, std::memory_order_relaxed);
            }
            owner = findGameWindow();
            g_ownerWindow.store(owner, std::memory_order_relaxed);
            if (overlay) DestroyWindow(overlay);
            overlay = nullptr;
            if (!owner) continue;
            overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW |
                                          WS_EX_TOPMOST,
                                      L"ViceHookOverlay", L"ViceHook", WS_POPUP, 0, 0, 1, 1, owner, nullptr,
                                      wc.hInstance, nullptr);
            if (overlay && mouseMode) {
                LONG_PTR ex = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
                SetWindowLongPtrW(overlay, GWL_EXSTYLE, ex & ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT));
                SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }
            shown = false;
            vhLog("overlay: on window %p", owner);
        }
        if (IsIconic(owner) || !gameHasFocus()) {
            if (mouseMode) {
                if (overlay) {
                    LONG_PTR ex = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
                    SetWindowLongPtrW(overlay, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT);
                }
                if (hadClipRect) clipCursorRaw(&previousClip); else clipCursorRaw(nullptr);
                undoCursorShow(cursorShows);
                mouseMode = false;
                g_mouseModeRequested.store(false, std::memory_order_relaxed);
                g_mouseModeApplied.store(false, std::memory_order_relaxed);
            }
            if (shown) ShowWindow(overlay, SW_HIDE);
            shown = false;
            continue;
        }
        if (items.empty()) {
            if (shown) ShowWindow(overlay, SW_HIDE);
            shown = false;
            continue;
        }
        RECT cr;
        GetClientRect(owner, &cr);
        POINT org{0, 0};
        ClientToScreen(owner, &org);
        int w = cr.right, h = cr.bottom;
        if (w <= 0 || h <= 0) continue;
        // Repaint on a new list, on coming back into view, or when the window moved or resized.
        static POINT lastOrg;
        bool moved = org.x != lastOrg.x || org.y != lastOrg.y || w != dibW || h != dibH;
        lastOrg = org;
        if (!dirty && shown && !moved) continue;
        // Each repaint renders and uploads the whole window, so changes are coalesced to at most
        // ~30 repaints a second (the latest list wins); the first frame after showing is immediate.
        if (shown && !moved && GetTickCount64() - lastPaint < g_minRepaintMs) {
            pending = true;
            continue;
        }
        if (w != dibW || h != dibH) {
            // A bitmap must be deselected from the memory DC before DeleteObject.
            if (dib) {
                if (originalBitmap) SelectObject(mem, originalBitmap);
                DeleteObject(dib);
                dib = nullptr;
            }
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
            void* bits = nullptr;
            HBITMAP nextDib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!nextDib || !bits) {
                if (nextDib) DeleteObject(nextDib);
                dibW = dibH = 0;
                static DWORD lastDibError = ERROR_SUCCESS;
                const DWORD error = GetLastError();
                if (error != lastDibError) vhLog("overlay: CreateDIBSection failed (%lu)", error);
                lastDibError = error;
                continue;
            }
            HGDIOBJ previous = SelectObject(mem, nextDib);
            if (!previous || previous == HGDI_ERROR) {
                DeleteObject(nextDib);
                dibW = dibH = 0;
                vhLog("overlay: SelectObject failed while installing the DIB");
                continue;
            }
            if (!originalBitmap) originalBitmap = previous;
            dib = nextDib;
            dibW = w;
            dibH = h;
        }
        LARGE_INTEGER paintStart;
        QueryPerformanceCounter(&paintStart);
        RECT all{0, 0, w, h};
        const HRESULT bindResult = rt->BindDC(mem, &all);
        if (FAILED(bindResult)) {
            static HRESULT lastBindError = S_OK;
            if (bindResult != lastBindError) vhLog("overlay: BindDC failed (0x%08lX)", static_cast<unsigned long>(bindResult));
            lastBindError = bindResult;
            shown = false; // retry the full frame on the next overlay pass
            continue;
        }
        rt->BeginDraw();
        paint(rt, dw, wic, items, w, h);
        const HRESULT drawResult = rt->EndDraw();
        if (FAILED(drawResult)) {
            static HRESULT lastDrawError = S_OK;
            if (drawResult != lastDrawError) vhLog("overlay: EndDraw failed (0x%08lX)", static_cast<unsigned long>(drawResult));
            lastDrawError = drawResult;
            shown = false; // retry the full frame on the next overlay pass
            continue;
        }

        const double renderMs = msSince(paintStart);
        LARGE_INTEGER uploadStart;
        QueryPerformanceCounter(&uploadStart);
        POINT src{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(overlay, nullptr, &org, &size, mem, &src, 0, &blend, ULW_ALPHA)) {
            static DWORD lastLayeredError = ERROR_SUCCESS;
            const DWORD error = GetLastError();
            if (error != lastLayeredError) vhLog("overlay: UpdateLayeredWindow failed (%lu)", error);
            lastLayeredError = error;
            shown = false; // retry presentation instead of silently keeping a stale surface
            continue;
        }
        if (!shown) {
            ShowWindow(overlay, SW_SHOWNOACTIVATE);
            if (mouseMode) {  // the menu opened before its first picture: ask the overlay for its arrow now
                SetCursor(menuArrow());
                nudgeCursor();
            }
        }
        shown = true;
        lastPaint = GetTickCount64();
        {
            PaintStats& st = g_paintStats;
            const double uploadMs = msSince(uploadStart);
            st.recent = st.repaints || st.recent > 0 ? st.recent * 0.8 + (renderMs + uploadMs) * 0.2 : renderMs + uploadMs;
            g_minRepaintMs = st.recent > 10.0 ? kSlowRepaintMs : kFastRepaintMs;
            if (!st.since) st.since = lastPaint;
            ++st.repaints;
            st.renderMs += renderMs;
            st.renderMax = std::max(st.renderMax, renderMs);
            st.uploadMs += uploadMs;
            if (lastPaint - st.since >= 10000) {
                const double n = st.repaints;
                vhLog("overlay: %u repaints in %.1f s, render avg %.1f ms (max %.1f), upload avg %.1f ms, %u texture "
                      "decodes (%.1f ms avg), %ux%u, cap %llu ms",
                      st.repaints, (lastPaint - st.since) / 1000.0, st.renderMs / n, st.renderMax, st.uploadMs / n,
                      st.decodes, st.decodes ? st.decodeMs / st.decodes : 0.0, w, h,
                      static_cast<unsigned long long>(g_minRepaintMs));
                const double keep = st.recent;
                st = PaintStats{};
                st.recent = keep;
            }
        }
    }
}

}  // namespace

void overlaySetMouseMode(bool enabled) {
    g_mouseModeRequested.store(enabled, std::memory_order_relaxed);
    if (g_wake) SetEvent(g_wake);
}

bool overlayMousePosition(float* normalizedX, float* normalizedY) {
    if (!normalizedX || !normalizedY || !g_mouseModeApplied.load(std::memory_order_relaxed)) return false;
    HWND owner = g_ownerWindow.load(std::memory_order_relaxed);
    if (!owner || !IsWindow(owner)) return false;
    POINT point{};
    RECT client{};
    if (!cursorPositionRaw(&point) || !ScreenToClient(owner, &point) || !GetClientRect(owner, &client)) return false;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return false;
    *normalizedX = static_cast<float>(point.x) / static_cast<float>(width);
    *normalizedY = static_cast<float>(point.y) / static_cast<float>(height);
    return true;
}

int overlayTakeMouseWheel() {
    return g_mouseWheelDelta.exchange(0, std::memory_order_relaxed);
}

void overlayStart() {
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE t = CreateThread(nullptr, 0, overlayThread, nullptr, 0, nullptr)) CloseHandle(t);
}

void overlayBeginFrame() { g_building.clear(); }

// Bottom left, newest at the bottom; each fades out at the end.
void overlayToasts() {
    std::lock_guard<std::mutex> lock(g_toastLock);
    ULONGLONG now = GetTickCount64();
    g_toasts.erase(std::remove_if(g_toasts.begin(), g_toasts.end(), [&](const Toast& t) { return now >= t.until; }),
                   g_toasts.end());
    float y = 0.86f;
    for (auto it = g_toasts.rbegin(); it != g_toasts.rend(); ++it, y -= 0.046f) {
        ULONGLONG left = it->until - now;
        float fade = left < kFadeMs ? static_cast<float>(left) / kFadeMs : 1.f;
        auto alpha = [&](uint32_t rgba) { return (rgba & 0xFFFFFF00) | static_cast<uint32_t>((rgba & 0xFF) * fade); };
        g_building.push_back({RECT_, 0.015f, y, 0.30f, 0.040f, alpha(0x0E1118E8), 0, {}});
        g_building.push_back({RECT_, 0.015f, y, 0.004f, 0.040f, alpha(0xFF3E9AFF), 0, {}});
        g_building.push_back({TEXT_, 0.026f, y + 0.009f, 0, 0.019f, alpha(0xF2F2F7FF), 0, it->text});
    }
}

void overlayEndFrame() {
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_building == g_published) return;  // nothing changed: no repaint
    g_published.swap(g_building);
    g_dirty = true;
    SetEvent(g_wake);
}

VH_API void drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if ((rgba & 0xFF) == 0) return;
    g_building.push_back({RECT_, x, y, w, h, rgba, 0, {}});
}

VH_API void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    g_building.push_back({TEXT_, x, y, 0, size, rgba, align, wide(utf8)});
}

VH_API void drawPolygon(const float* xy, int count, uint32_t rgba) {
    if (!xy || count < 3 || count > 32 || (rgba & 0xFF) == 0) return;
    Item item{POLY_, 0, 0, 0, 0, rgba, 0, {}};
    item.pts.assign(xy, xy + count * 2);
    for (float v : item.pts)
        if (!std::isfinite(v) || v < -4.f || v > 5.f) return;  // far off the window: a broken projection, not drawn
    g_building.push_back(std::move(item));
}

VH_API int createTexture(const char* utf8Path) {
    if (!utf8Path) return -1;
    std::wstring p = wide(utf8Path);
    bool relative = p.size() < 2 || (p[1] != L':' && p[0] != L'\\' && p[0] != L'/');
    if (relative) p = vhDir() + L"\\" + p;
    if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
        vhLog("createTexture: no file %s", utf8Path);
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_texLock);
    g_textures.push_back({p});
    return static_cast<int>(g_textures.size() - 1);
}

VH_API void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0) return;
    g_building.push_back({IMAGE_, x, y, w, h, a, texture, {}});
}

VH_API void drawImageRegion(int texture, float x, float y, float w, float h, int srcX, int srcY, int srcW, int srcH,
                            float opacity) {
    auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0 || srcW <= 0 || srcH <= 0 || srcX < 0 || srcY < 0) return;
    Item item{IMAGE_, x, y, w, h, a, texture, {}};
    item.sx = static_cast<float>(srcX);
    item.sy = static_cast<float>(srcY);
    item.sw = static_cast<float>(srcW);
    item.sh = static_cast<float>(srcH);
    g_building.push_back(item);
}

VH_API void unloadTexture(int texture) {
    std::lock_guard<std::mutex> lock(g_texLock);
    if (texture >= 0 && texture < static_cast<int>(g_textures.size())) g_textures[texture].unload = true;
}

VH_API void showNotification(const char* utf8) {
    if (!utf8 || !*utf8) return;
    std::lock_guard<std::mutex> lock(g_toastLock);
    if (g_toasts.size() >= 5) g_toasts.erase(g_toasts.begin());
    g_toasts.push_back({wide(utf8), GetTickCount64() + kToastMs});
}
