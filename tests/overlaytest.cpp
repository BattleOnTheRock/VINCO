// Renders a sample draw list through the overlay's own paint code into a PNG,
// without the game: rects, text, an image (both sizes), and notifications.
//   overlaytest.exe <image file> <out.png>
#include "../src/overlay.cpp"

#include <cstdarg>

// The standalone renderer does not start the overlay/input hooks. Provide the
// three raw Win32 cursor primitives that overlay.cpp references so this test
// remains isolated from MinHook and from the game's input lifecycle.
bool cursorPositionRaw(POINT* point) {
    return point && GetCursorPos(point) != FALSE;
}

BOOL clipCursorRaw(const RECT* rect) {
    return ClipCursor(rect);
}

BOOL setCursorPosRaw(int x, int y) { return SetCursorPos(x, y); }
int gameCursorWish() { return -1; }
int showCursorRaw(BOOL show) {
    return ShowCursor(show);
}

void vhLog(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

const std::wstring& vhDir() {
    static std::wstring d = L".";
    return d;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) { fprintf(stderr, "usage: overlaytest <image> <out.png>\n"); return 2; }
    const int w = 1280, h = 720;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw))) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
        FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(
            target, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                 D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &rt))) {
        fprintf(stderr, "no Direct2D/WIC\n");
        return 2;
    }

    char path[MAX_PATH * 3];
    WideCharToMultiByte(CP_UTF8, 0, argv[1], -1, path, sizeof(path), nullptr, nullptr);
    if (argc >= 4) {  // preview: overlaytest <background> <out.png> <polygons.txt> - lines "rgba n x0 y0 ... ", hex rgba
        overlayBeginFrame();
        auto* background = &drawImage;  // (the sample below checks drawImage on its own)
        background(createTexture(path), 0, 0, 1, 1, 1.f);
        FILE* in = _wfopen(argv[3], L"r");
        if (!in) return 2;
        unsigned rgbaIn;
        int n;
        while (fscanf(in, "%x %d", &rgbaIn, &n) == 2 && n > 0 && n <= 32) {
            float xy[64];
            for (int i = 0; i < n * 2; ++i) fscanf(in, "%f", &xy[i]);
            drawPolygon(xy, n, rgbaIn);
        }
        fclose(in);
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        rt->EndDraw();
        IWICStream* s = nullptr;
        IWICBitmapEncoder* e = nullptr;
        IWICBitmapFrameEncode* f = nullptr;
        const bool saved = SUCCEEDED(wic->CreateStream(&s)) && SUCCEEDED(s->InitializeFromFilename(argv[2], GENERIC_WRITE)) &&
                           SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) &&
                           SUCCEEDED(e->CreateNewFrame(&f, nullptr)) && SUCCEEDED(f->Initialize(nullptr)) && SUCCEEDED(f->WriteSource(target, nullptr)) &&
                           SUCCEEDED(f->Commit()) && SUCCEEDED(e->Commit());
        printf("preview %s: %zu primitives\n", saved ? "saved" : "FAILED", g_building.size());
        return saved ? 0 : 1;
    }
    overlayBeginFrame();
    // New three-column menu layout preview. These are representative sample
    // values; the live overlay uses the same panels but reads real game data.
    drawRect(0, 0, 1, 1, 0x30405080); // stands in for the game scene
    drawRect(0.025f, 0.040f, 0.950f, 0.920f, 0x080D16F5);
    drawRect(0.025f, 0.040f, 0.950f, 0.070f, 0x101B29FA);
    drawRect(0.025f, 0.107f, 0.950f, 0.003f, 0x00E3DCFF);
    drawText("VICEHOOK", 0.045f, 0.052f, 0.025f, 0x00E3DCFF, 0);
    drawText("UNIFIED CONTROL", 0.151f, 0.064f, 0.011f, 0x8394AAFF, 0);
    drawText("GTA VI  /  STORY MODE", 0.950f, 0.064f, 0.011f, 0x8394AAFF, 2);

    // Left category navigation.
    drawRect(0.025f, 0.110f, 0.170f, 0.802f, 0x0B121DFA);
    drawText("OVERVIEW", 0.043f, 0.130f, 0.0105f, 0x8394AAFF, 0);
    drawText("Dashboard", 0.043f, 0.155f, 0.014f, 0xEAF1F8FF, 0);
    drawText("PLAYER", 0.043f, 0.194f, 0.0105f, 0x8394AAFF, 0);
    drawText("Player", 0.043f, 0.219f, 0.014f, 0x8394AAFF, 0);
    drawText("Weapons / Loadouts", 0.043f, 0.253f, 0.014f, 0x8394AAFF, 0);
    drawText("Weapon Library", 0.043f, 0.287f, 0.014f, 0x8394AAFF, 0);
    drawText("GARAGE", 0.043f, 0.332f, 0.0105f, 0x8394AAFF, 0);
    drawRect(0.033f, 0.354f, 0.154f, 0.031f, 0x0C6D75C8);
    drawText("Vehicle Hangar", 0.052f, 0.362f, 0.014f, 0x00E3DCFF, 0);
    drawText("DISCOVERY", 0.043f, 0.402f, 0.0105f, 0x8394AAFF, 0);
    drawText("NPC Library", 0.043f, 0.427f, 0.014f, 0x8394AAFF, 0);
    drawText("Prop Library", 0.043f, 0.461f, 0.014f, 0x8394AAFF, 0);
    drawText("Discovery Logger", 0.043f, 0.495f, 0.014f, 0x8394AAFF, 0);
    drawText("WORLD", 0.043f, 0.540f, 0.0105f, 0x8394AAFF, 0);
    drawText("Teleport", 0.043f, 0.565f, 0.014f, 0x8394AAFF, 0);
    drawText("Time", 0.043f, 0.599f, 0.014f, 0x8394AAFF, 0);
    drawText("Weather", 0.043f, 0.633f, 0.014f, 0x8394AAFF, 0);
    drawText("World", 0.043f, 0.667f, 0.014f, 0x8394AAFF, 0);
    drawText("Misc", 0.043f, 0.701f, 0.014f, 0x8394AAFF, 0);
    drawText("SYSTEM", 0.043f, 0.746f, 0.0105f, 0x8394AAFF, 0);
    drawText("Cash / Account", 0.043f, 0.771f, 0.014f, 0x8394AAFF, 0);
    drawText("Settings", 0.043f, 0.805f, 0.014f, 0x8394AAFF, 0);

    // Center: the selected page, not another Dashboard.
    drawRect(0.207f, 0.122f, 0.551f, 0.786f, 0x101925F4);
    drawText("Vehicle Hangar", 0.225f, 0.136f, 0.023f, 0xEAF1F8FF, 0);
    drawText("DISCOVERED MODELS  /  SAMPLE DATA", 0.742f, 0.148f, 0.010f, 0x8394AAFF, 2);
    drawRect(0.221f, 0.196f, 0.401f, 0.045f, 0x182437F4);
    drawText("Click to search model name or ID", 0.237f, 0.208f, 0.012f, 0x8394AAFF, 0);
    drawRect(0.627f, 0.196f, 0.121f, 0.045f, 0x1C3342F4);
    drawText("REFRESH", 0.6875f, 0.209f, 0.0105f, 0x00E3DCFF, 1);
    drawRect(0.221f, 0.252f, 0.075f, 0.032f, 0x0C6D75C8);
    drawText("ALL", 0.2585f, 0.260f, 0.0095f, 0x00E3DCFF, 1);
    drawText("NAMED", 0.330f, 0.260f, 0.0095f, 0x8394AAFF, 0);
    drawText("UNRESOLVED", 0.419f, 0.260f, 0.0095f, 0x8394AAFF, 0);
    const float cardX[] = {0.221f, 0.399f, 0.577f};
    const char* names[] = {"Comet S2 (sample)", "Coquette D10 (sample)", "Buffalo STX (sample)",
                           "Baller ST (sample)", "Nightblade (sample)", "Caracara 4x4 (sample)"};
    const char* ids[] = {"0x0123456789ABCDEF", "0x1123456789ABCDEF", "0x2123456789ABCDEF",
                         "0x3123456789ABCDEF", "0x4123456789ABCDEF", "0x5123456789ABCDEF"};
    for (int i = 0; i < 6; ++i) {
        const int col = i % 3, row = i / 3;
        const float cx = cardX[col], cy = 0.298f + row * 0.145f;
        drawRect(cx, cy, 0.168f, 0.132f, i == 0 ? 0x153448F4 : 0x142132F0);
        if (i == 0) drawRect(cx, cy, 0.168f, 0.003f, 0x00E3DCFF);
        drawText("VEHICLE", cx + 0.010f, cy + 0.010f, 0.0085f, 0x8394AAFF, 0);
        drawText(names[i], cx + 0.010f, cy + 0.038f, 0.0105f, 0xEAF1F8FF, 0);
        drawText(ids[i], cx + 0.010f, cy + 0.078f, 0.0090f, 0x00E3DCFF, 0);
        drawText("NAME UNRESOLVED", cx + 0.010f, cy + 0.105f, 0.008f, 0xF2C56BFF, 0);
    }
    drawRect(0.221f, 0.745f, 0.527f, 0.098f, 0x142232F2);
    drawText("SELECTED MODEL", 0.235f, 0.755f, 0.009f, 0x00E3DCFF, 0);
    drawText("Comet S2 (sample)", 0.235f, 0.778f, 0.014f, 0xEAF1F8FF, 0);
    drawText("Model key 0x0123456789ABCDEF  |  12 observations  |  name unresolved", 0.235f, 0.810f, 0.0085f, 0x8394AAFF, 0);
    drawRect(0.610f, 0.766f, 0.125f, 0.030f, 0x344052FF);
    drawText("SPAWN LOCKED", 0.6725f, 0.775f, 0.0085f, 0xF2C56BFF, 1);

    // Right: global status only.
    drawRect(0.770f, 0.122f, 0.199f, 0.786f, 0x142232F2);
    drawText("LIVE STATUS", 0.786f, 0.140f, 0.016f, 0x00E3DCFF, 0);
    drawText("GAME BUILD", 0.786f, 0.193f, 0.0105f, 0x8394AAFF, 0);
    drawText("1794606036", 0.786f, 0.216f, 0.014f, 0xEAF1F8FF, 0);
    drawText("DISCOVERY LOGGER", 0.786f, 0.258f, 0.0105f, 0x8394AAFF, 0);
    drawRect(0.889f, 0.286f, 0.058f, 0.027f, 0x344256FF);
    drawText("OFF", 0.918f, 0.291f, 0.011f, 0xEAF1F8FF, 1);
    drawText("Idle / no scan natives", 0.786f, 0.321f, 0.0105f, 0x8394AAFF, 0);
    drawText("SESSION CATALOG", 0.786f, 0.377f, 0.011f, 0x00E3DCFF, 0);
    drawText("Vehicles   128", 0.786f, 0.406f, 0.012f, 0xEAF1F8FF, 0);
    drawText("NPC models  64", 0.786f, 0.433f, 0.012f, 0xEAF1F8FF, 0);
    drawText("Props      312", 0.786f, 0.460f, 0.012f, 0xEAF1F8FF, 0);
    drawText("Named        0", 0.786f, 0.487f, 0.012f, 0x57E2A5FF, 0);
    drawText("LAST SCAN", 0.786f, 0.549f, 0.0105f, 0x8394AAFF, 0);
    drawText("NPC 0/0 VEH 0/0", 0.786f, 0.574f, 0.0095f, 0xEAF1F8FF, 0);
    drawText("Props 0 / 0ms", 0.786f, 0.599f, 0.0105f, 0xEAF1F8FF, 0);
    drawText("Interval: 5s", 0.786f, 0.624f, 0.0105f, 0x8394AAFF, 0);
    drawText("ACTIVE VEHICLE", 0.786f, 0.685f, 0.0105f, 0x8394AAFF, 0);
    drawText("On foot", 0.786f, 0.710f, 0.012f, 0x8394AAFF, 0);
    drawText("PERFORMANCE", 0.786f, 0.797f, 0.0105f, 0x8394AAFF, 0);
    drawText("Scan: idle", 0.786f, 0.822f, 0.012f, 0x8394AAFF, 0);
    drawText("48 peds + 48 vehicles / pass", 0.786f, 0.849f, 0.009f, 0x8394AAFF, 0);
    drawText("Props: aimed target only", 0.786f, 0.872f, 0.009f, 0xF2C56BFF, 0);

    // Exercise texture creation, missing-texture handling and notifications.
    const int tex = createTexture(path);
    const int missing = createTexture("no-such-file.png");
    drawImage(tex, 0.93f, 0.93f, 0.01f, 0.01f, 0.f); // alpha zero is intentionally a no-op
    drawImage(missing, 0.93f, 0.93f, 0.01f, 0.01f, 1.f); // invalid texture is intentionally a no-op
    // Atlas tiles: a valid source rectangle is queued, invalid ones are no-ops.
    const size_t beforeRegions = g_building.size();
    drawImageRegion(tex, 0.90f, 0.02f, 0.04f, 0.f, 0, 0, 8, 8, 1.f);
    drawImageRegion(tex, 0.90f, 0.02f, 0.04f, 0.f, 0, 0, 0, 8, 1.f);   // empty width
    drawImageRegion(tex, 0.90f, 0.02f, 0.04f, 0.f, -1, 0, 8, 8, 1.f);  // negative origin
    drawImageRegion(missing, 0.90f, 0.02f, 0.04f, 0.f, 0, 0, 8, 8, 1.f);
    const bool regionsOk = g_building.size() == beforeRegions + 1 && g_building.back().sw == 8.f;
    const size_t beforePolys = g_building.size();
    {  // 2026-12-20: a filled polygon (a route arrow), and ones that must be dropped
        const float arrow[] = {0.80f, 0.30f, 0.86f, 0.36f, 0.82f, 0.36f, 0.82f, 0.42f, 0.78f, 0.42f, 0.78f, 0.36f, 0.74f, 0.36f};
        drawPolygon(arrow, 7, 0x5FE3C0E0);
        drawPolygon(arrow, 2, 0x5FE3C0E0);            // too few points
        drawPolygon(nullptr, 7, 0x5FE3C0E0);          // no points
        const float wild[] = {0.5f, 0.5f, 1e9f, 0.5f, 0.5f, 0.6f};
        drawPolygon(wild, 3, 0x5FE3C0E0);             // a broken projection
    }
    const bool polysOk = g_building.size() == beforePolys + 1 && g_building.back().kind == POLY_ && g_building.back().pts.size() == 14;
    showNotification("New UI: selected category owns the center panel");
    showNotification("Discovery Logger is OFF by default");
    showNotification("Model names require exact 64-bit mapping data");
    overlayToasts();
    rt->BeginDraw();
    paint(rt, dw, wic, g_building, w, h);
    HRESULT hr = rt->EndDraw();
    const bool decoded = tex == 0 && g_textures[0].bitmap != nullptr;

    // unloadTexture: kept while still drawn, released once a frame no longer uses it.
    unloadTexture(tex);
    rt->BeginDraw();
    paint(rt, dw, wic, g_building, w, h);
    rt->EndDraw();
    const bool keptWhileDrawn = g_textures[0].bitmap != nullptr;
    std::vector<Item> withoutImage;
    for (const Item& it : g_building)
        if (it.kind != IMAGE_) withoutImage.push_back(it);
    rt->BeginDraw();
    paint(rt, dw, wic, withoutImage, w, h);
    rt->EndDraw();
    const bool released = g_textures[0].bitmap == nullptr;
    rt->BeginDraw();
    paint(rt, dw, wic, g_building, w, h);  // drawn again: decoded again
    hr = rt->EndDraw();
    const bool reloaded = g_textures[0].bitmap != nullptr;
    printf("polygon %s\n", polysOk ? "ok" : "FAIL");
    printf("atlas region %s, unload: decoded %d kept %d released %d reloaded %d\n", regionsOk ? "ok" : "FAIL", decoded,
           keptWhileDrawn, released, reloaded);

    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    bool ok = SUCCEEDED(hr) && regionsOk && polysOk && decoded && keptWhileDrawn && released && reloaded && g_building.size() >= 40 && tex == 0 && missing < 0 && SUCCEEDED(wic->CreateStream(&stream)) &&
              SUCCEEDED(stream->InitializeFromFilename(argv[2], GENERIC_WRITE)) &&
              SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
              SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
              SUCCEEDED(frame->WriteSource(target, nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
    printf("%s: %zu UI primitives, texture %d, missing texture %d\n", ok ? "PASS" : "FAIL", g_building.size(), tex, missing);
    return ok ? 0 : 1;
}
