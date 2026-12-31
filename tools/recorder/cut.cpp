// Puts films of the recorder and cards of text together. No other program is needed, and nothing in it comes from elsewhere: the cards are drawn
// here, in the colours of the setup (menu/slate_tokens.h).
#include "movie.h"
#include "shelf.h"
#include "steady.h"

#include <d2d1_1.h>
#include <dwrite_1.h>
#include <wincodec.h>

#include <fstream>
#include <optional>
#include <sstream>

namespace rec {
namespace {

struct Shot {
    enum Kind { title, card, clip } kind = clip;
    int line = 0;
    path file;
    double from = -1, length = 0, loud = 1, fade = 0, steady = 0;  // steady: how much of the picture may go for it. from -1: after the black at its beginning; length 0: to its end
    std::string big, second;                            // a clip: the caption and the line under it
};

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
[[noreturn]] void wrong(int line, const std::string& what) { throw Trouble("line " + std::to_string(line) + ": " + what); }
double number(int line, const std::string& s, double low, double high) {
    char* e = nullptr;
    const double v = std::strtod(s.c_str(), &e);
    if (s.empty() || *e || !(v >= low && v <= high)) wrong(line, "\"" + s + "\" is no number that fits here");
    return v;
}

struct List {
    int w = 1920, h = 1080, fps = 60, mbit = 0;
    bool hevc = false;
    std::vector<Shot> shots;
    explicit List(const path& file) {
        std::istringstream in(textOf(file, 1 << 20));
        if (in.str().empty()) throw Trouble("the list cannot be read: " + utf8(file.wstring()));
        int n = 0;
        for (std::string text; std::getline(in, text);) {
            ++n;
            if (n == 1 && text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
            text = trimmed(text);
            if (text.empty() || text[0] == '#') continue;
            std::vector<std::string> parts;
            for (size_t at = 0;;) {
                const size_t bar = text.find('|', at);
                parts.push_back(trimmed(text.substr(at, bar - at)));
                if (bar == std::string::npos) break;
                at = bar + 1;
            }
            std::istringstream words(parts[0]);
            std::string what, a, b;
            words >> what;
            if (what == "size") { words >> a >> b, w = static_cast<int>(number(n, a, 320, 7680)) & ~1, h = static_cast<int>(number(n, b, 240, 4320)) & ~1; continue; }
            if (what == "fps") { words >> a, fps = static_cast<int>(number(n, a, 10, 120)); continue; }
            if (what == "mbit") { words >> a, mbit = static_cast<int>(number(n, a, 1, 400)); continue; }
            if (what == "hevc") { hevc = true; continue; }
            Shot s;
            s.line = n;
            if (what == "title" || what == "card") {
                words >> a;
                s.kind = what == "title" ? Shot::title : Shot::card, s.length = number(n, a, 0.5, 60);
                if (parts.size() < 2) wrong(n, "a card needs a text after |");
            } else if (what == "clip") {
                std::string name;
                words >> std::ws;
                if (words.peek() == '"') words.get(), std::getline(words, name, '"');
                else words >> name;
                if (name.empty()) wrong(n, "clip needs a file");
                s.file = file.parent_path() / wide(name);
                while (words >> a) {
                    if (!(words >> b)) wrong(n, a + " needs a number");
                    if (a == "from") s.from = number(n, b, 0, 36000);
                    else if (a == "for") s.length = number(n, b, 0.2, 36000);
                    else if (a == "sound") s.loud = number(n, b, 0, 2);
                    else if (a == "steady") s.steady = number(n, b, 0, 0.15);
                    else if (a == "fade") s.fade = number(n, b, 0, 5);
                    else wrong(n, "I do not know \"" + a + "\"");
                }
            } else wrong(n, "I do not know \"" + what + "\"");
            if (parts.size() > 1) s.big = parts[1];
            if (parts.size() > 2) s.second = parts[2];
            shots.push_back(s);
        }
        if (shots.empty()) throw Trouble("the list is empty");
        if (shots.size() > 500) throw Trouble("the list has more than 500 lines");
    }
};

// ---- text, drawn once a card or caption ---------------------------------------------------------------------------------------------------------
constexpr D2D1_COLOR_F tint(uint32_t rgb, float a = 1) { return {(rgb >> 16 & 255) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f, a}; }
constexpr uint32_t kText = 0xF2F5F4, kQuiet = 0x9BA7A3, kMint = 0x8BD3C5, kTop = 0x242B31, kLow = 0x1C2227;

class Writer {
public:
    Writer(Device& d, int w, int h) : d_(d), w_(w), h_(h) {
        must(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&draw_)), "Direct2D");
        must(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write_.GetAddressOf())), "DirectWrite");
        must(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_)), "pictures");
    }
    // What does not move of a card, and its words: apart, so that the words can come and go.
    ComPtr<ID3D11ShaderResourceView> ground() {
        return page([&](ID2D1RenderTarget* t) {
            const D2D1_GRADIENT_STOP stops[] = {{0, tint(kTop)}, {1, tint(kLow)}};
            ComPtr<ID2D1GradientStopCollection> all;
            ComPtr<ID2D1LinearGradientBrush> down;
            t->CreateGradientStopCollection(stops, 2, &all), t->CreateLinearGradientBrush({{0, 0}, {0, float(h_)}}, all.Get(), &down);
            t->FillRectangle({0, 0, float(w_), float(h_)}, down.Get());
            const D2D1_GRADIENT_STOP breath[] = {{0, tint(kMint, 0.075f)}, {1, tint(kMint, 0)}};
            ComPtr<ID2D1GradientStopCollection> round;
            ComPtr<ID2D1RadialGradientBrush> glow;
            t->CreateGradientStopCollection(breath, 2, &round);
            t->CreateRadialGradientBrush({{w_ * 0.5f, h_ * 0.42f}, {0, 0}, w_ * 0.45f, h_ * 0.5f}, round.Get(), &glow);
            t->FillRectangle({0, 0, float(w_), float(h_)}, glow.Get());
        });
    }
    ComPtr<ID3D11ShaderResourceView> words(const Shot& s) {
        return page([&](ID2D1RenderTarget* t) {
            const bool name = s.kind == Shot::title;
            const float room = w_ * 0.80f;
            const auto big = text(s.big, h_ * (name ? 0.115f : 0.062f), room, true, name ? h_ * 0.030f : 0);
            const auto second = s.second.empty() ? nullptr : text(s.second, h_ * 0.030f, room, true, 0);
            DWRITE_TEXT_METRICS a{}, b{};
            big->GetMetrics(&a);
            if (second) second->GetMetrics(&b);
            const float line = h_ * 0.004f, gap = h_ * 0.030f, y = (h_ - a.height - (second ? 2 * gap + line + b.height : 0)) / 2;
            put(t, big.Get(), w_ * 0.10f, y, kText);
            if (!second) return;
            ComPtr<ID2D1SolidColorBrush> mint;
            t->CreateSolidColorBrush(tint(kMint), &mint);
            const float half = h_ * 0.045f, top = y + a.height + gap;
            t->FillRoundedRectangle({{w_ / 2.f - half, top, w_ / 2.f + half, top + line}, line / 2, line / 2}, mint.Get());
            put(t, second.Get(), w_ * 0.10f, top + line + gap, kQuiet);
        });
    }
    ComPtr<ID3D11ShaderResourceView> caption(const Shot& s) {  // low in the middle: the status stands on the left, the speedometer on the right
        return page([&](ID2D1RenderTarget* t) {
            const auto big = text(s.big, h_ * 0.034f, w_ * 0.55f, false, 0);
            const auto second = s.second.empty() ? nullptr : text(s.second, h_ * 0.022f, w_ * 0.55f, false, 0);
            DWRITE_TEXT_METRICS a{}, b{};
            big->GetMetrics(&a);
            if (second) second->GetMetrics(&b);
            const float pad = h_ * 0.018f, bar = h_ * 0.005f, wide = std::max(a.width, b.width) + 2.6f * pad + bar, x = (w_ - wide) / 2, high = a.height + b.height + 1.4f * pad, y = h_ * 0.91f - high, r = h_ * 0.010f;
            ComPtr<ID2D1SolidColorBrush> under, mint;
            t->CreateSolidColorBrush(tint(kLow, 0.86f), &under), t->CreateSolidColorBrush(tint(kMint), &mint);
            t->FillRoundedRectangle({{x, y, x + wide, y + high}, r, r}, under.Get());
            t->FillRoundedRectangle({{x + pad * 0.8f, y + pad * 0.9f, x + pad * 0.8f + bar, y + high - pad * 0.9f}, bar / 2, bar / 2}, mint.Get());
            put(t, big.Get(), x + 1.6f * pad + bar, y + 0.7f * pad, kText);
            if (second) put(t, second.Get(), x + 1.6f * pad + bar, y + 0.7f * pad + a.height, kQuiet);
        });
    }

private:
    ComPtr<IDWriteTextLayout> text(const std::string& s, float size, float room, bool centre, float apart) {
        ComPtr<IDWriteTextFormat> f;
        ComPtr<IDWriteTextLayout> l;
        must(write_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-gb", &f), "font");
        const std::wstring w = wide(s);
        must(write_->CreateTextLayout(w.c_str(), static_cast<UINT32>(w.size()), f.Get(), room, h_ * 1.f, &l), "text");
        if (centre) l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        ComPtr<IDWriteTextLayout1> more;
        if (apart > 0 && w.size() > 1 && SUCCEEDED(l.As(&more))) more->SetCharacterSpacing(0, apart, 0, {0, static_cast<UINT32>(w.size() - 1)});  // not after the last: it stays in the middle
        return l;
    }
    static void put(ID2D1RenderTarget* t, IDWriteTextLayout* l, float x, float y, uint32_t rgb) {
        ComPtr<ID2D1SolidColorBrush> b;
        t->CreateSolidColorBrush(tint(rgb), &b), t->DrawTextLayout({x, y}, l, b.Get());
    }
    template <class F> ComPtr<ID3D11ShaderResourceView> page(const F& draw) {
        ComPtr<IWICBitmap> bits;
        ComPtr<ID2D1RenderTarget> t;
        must(wic_->CreateBitmap(static_cast<UINT>(w_), static_cast<UINT>(h_), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bits), "picture");
        must(draw_->CreateWicBitmapRenderTarget(bits.Get(), D2D1_RENDER_TARGET_PROPERTIES{}, &t), "picture");
        t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        t->BeginDraw(), t->Clear(tint(0, 0)), draw(t.Get()), must(t->EndDraw(), "text cannot be drawn");
        std::vector<BYTE> px(size_t(w_) * h_ * 4);
        must(bits->CopyPixels(nullptr, static_cast<UINT>(w_ * 4), static_cast<UINT>(px.size()), px.data()), "picture");
        const D3D11_TEXTURE2D_DESC td{static_cast<UINT>(w_), static_cast<UINT>(h_), 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
        const D3D11_SUBRESOURCE_DATA data{px.data(), static_cast<UINT>(w_ * 4), 0};
        ComPtr<ID3D11Texture2D> tex;
        ComPtr<ID3D11ShaderResourceView> view;
        must(d_.dev->CreateTexture2D(&td, &data, &tex), "picture"), must(d_.dev->CreateShaderResourceView(tex.Get(), nullptr, &view), "picture");
        return view;
    }
    Device& d_;
    int w_, h_;
    ComPtr<ID2D1Factory> draw_;
    ComPtr<IDWriteFactory> write_;
    ComPtr<IWICImagingFactory> wic_;
};

// ---- reading a film -----------------------------------------------------------------------------------------------------------------------------
constexpr DWORD kVideo = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), kAudio = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

class Pictures {
public:
    Pictures(Device& d, const path& file) : d_(d) {
        ComPtr<IMFAttributes> how;
        MFCreateAttributes(&how, 2);
        how->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, d.manager.Get()), how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        must(MFCreateSourceReaderFromURL(file.c_str(), how.Get(), &from_), ("cannot be opened: " + utf8(file.wstring())).c_str());
        from_->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE), from_->SetStreamSelection(kVideo, TRUE);
        ComPtr<IMFMediaType> t;
        MFCreateMediaType(&t), t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        must(from_->SetCurrentMediaType(kVideo, nullptr, t.Get()), "the film cannot be decoded");
        size();
        PROPVARIANT v{};
        if (SUCCEEDED(from_->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &v))) length = static_cast<double>(v.uhVal.QuadPart) / kSecond;
    }
    // Goes on to the picture that stands at this time. False: the film is over, the last one stays.
    bool to(int64_t time) {
        while (!over_ && !(has_ && time < ends_)) if (!read()) over_ = true;
        return !over_;
    }
    int64_t at() const { return at_; }
    int64_t ends() const { return ends_; }
    // Mean brightness, 0 to 255, of a grid of points; only for the black at the beginning.
    double light() {
        const D3D11_MAPPED_SUBRESOURCE m = open();
        double sum = 0;
        for (int y = 0; y < 60; ++y) for (int x = 0; x < 100; ++x) sum += static_cast<const BYTE*>(m.pData)[(size_t(h_) * y / 60) * m.RowPitch + size_t(w_) * x / 100];
        d_.ctx->Unmap(look_.Get(), 0);
        return sum / 6000;
    }
    void draw(Painter& p, float strength, float left = 0, float top = 0, float part = 1) const { p.film(y_.Get(), uv_.Get(), float(w_) / coded_.Width, float(h_) / coded_.Height, float(coded_.Width), strength, left, top, part); }
    steady::Grey tiny() {  // the picture small and grey. The card makes it small: only a few KB come back from it, not the whole picture
        if (!small_) small_.emplace(d_, steady::kW, steady::kH);
        small_->grey(y_.Get(), float(w_) / coded_.Width, float(h_) / coded_.Height);
        const std::vector<BYTE> px = small_->read();
        steady::Grey out(size_t(steady::kW) * steady::kH);
        for (size_t i = 0; i < out.size(); ++i) out[i] = px[i * 3 + 2];
        return out;
    }
    void jump(double seconds) {
        PROPVARIANT v{};
        v.vt = VT_I8, v.hVal.QuadPart = static_cast<int64_t>(seconds * kSecond);
        if (SUCCEEDED(from_->SetCurrentPosition(GUID_NULL, v))) has_ = over_ = false;
    }
    int width() const { return w_; }
    int height() const { return h_; }
    double length = 0;

private:
    D3D11_MAPPED_SUBRESOURCE open() {
        D3D11_TEXTURE2D_DESC td{};
        mine_->GetDesc(&td);
        td.Usage = D3D11_USAGE_STAGING, td.BindFlags = 0, td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (!look_) must(d_.dev->CreateTexture2D(&td, nullptr, &look_), "picture");
        d_.ctx->CopyResource(look_.Get(), mine_.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        must(d_.ctx->Map(look_.Get(), 0, D3D11_MAP_READ, 0, &m), "picture");
        return m;
    }
    void size() {
        ComPtr<IMFMediaType> t;
        UINT32 w = 0, h = 0;
        must(from_->GetCurrentMediaType(kVideo, &t), "film"), MFGetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, &w, &h);
        MFVideoArea area{};
        if (SUCCEEDED(t->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, reinterpret_cast<UINT8*>(&area), sizeof area, nullptr)) && area.Area.cx) w = static_cast<UINT32>(area.Area.cx), h = static_cast<UINT32>(area.Area.cy);
        w_ = static_cast<int>(w), h_ = static_cast<int>(h);
    }
    bool read() {
        for (;;) {
            DWORD flags = 0;
            LONGLONG when = 0, lasts = 0;
            ComPtr<IMFSample> s;
            must(from_->ReadSample(kVideo, 0, nullptr, &flags, &when, &s), "the film is broken");
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) size();
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) return false;
            if (!s) continue;
            ComPtr<IMFMediaBuffer> b;
            ComPtr<IMFDXGIBuffer> on;
            ComPtr<ID3D11Texture2D> t;
            UINT slice = 0;
            must(s->GetBufferByIndex(0, &b), "picture"), must(b.As(&on), "the graphics card does not decode this film"), must(on->GetResource(IID_PPV_ARGS(&t)), "picture"), on->GetSubresourceIndex(&slice);
            D3D11_TEXTURE2D_DESC td{};
            t->GetDesc(&td);
            if (!mine_ || td.Width != coded_.Width || td.Height != coded_.Height) {
                coded_ = td, look_.Reset(), mine_.Reset();
                td.ArraySize = td.MipLevels = 1, td.BindFlags = D3D11_BIND_SHADER_RESOURCE, td.MiscFlags = 0, td.Usage = D3D11_USAGE_DEFAULT, td.CPUAccessFlags = 0;
                must(d_.dev->CreateTexture2D(&td, nullptr, &mine_), "picture");
                D3D11_SHADER_RESOURCE_VIEW_DESC v{};
                v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D, v.Texture2D.MipLevels = 1;
                v.Format = DXGI_FORMAT_R8_UNORM, must(d_.dev->CreateShaderResourceView(mine_.Get(), &v, &y_), "picture");
                v.Format = DXGI_FORMAT_R8G8_UNORM, must(d_.dev->CreateShaderResourceView(mine_.Get(), &v, &uv_), "picture");
            }
            d_.ctx->CopySubresourceRegion(mine_.Get(), 0, 0, 0, 0, t.Get(), slice, nullptr);
            if (FAILED(s->GetSampleDuration(&lasts)) || lasts <= 0) lasts = kSecond / 60;
            at_ = when, ends_ = when + lasts, has_ = true;
            return true;
        }
    }
    Device& d_;
    std::optional<Painter> small_;
    ComPtr<IMFSourceReader> from_;
    ComPtr<ID3D11Texture2D> mine_, look_;
    ComPtr<ID3D11ShaderResourceView> y_, uv_;
    D3D11_TEXTURE2D_DESC coded_{};
    int w_ = 0, h_ = 0;
    int64_t at_ = 0, ends_ = 0;
    bool has_ = false, over_ = false;
};

class Tones {
public:
    explicit Tones(const path& file) {
        must(MFCreateSourceReaderFromURL(file.c_str(), nullptr, &from_), "the film cannot be opened");
        from_->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        if (FAILED(from_->SetStreamSelection(kAudio, TRUE)) || FAILED(from_->SetCurrentMediaType(kAudio, nullptr, soundType(MFAudioFormat_PCM).Get()))) from_.Reset();  // without sound
    }
    void get(int64_t first, size_t count, std::vector<int16_t>& to) {  // pairs from this one on, only forwards; silence where there are none
        to.assign(count * 2, 0);
        while (from_ && start_ + static_cast<int64_t>(have_.size() / 2) < first + static_cast<int64_t>(count)) {
            DWORD flags = 0;
            LONGLONG when = 0;
            ComPtr<IMFSample> s;
            must(from_->ReadSample(kAudio, 0, nullptr, &flags, &when, &s), "the sound is broken");
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) { from_.Reset(); break; }
            if (!s) continue;
            ComPtr<IMFMediaBuffer> b;
            BYTE* px = nullptr;
            DWORD len = 0;
            must(s->ConvertToContiguousBuffer(&b), "sound"), must(b->Lock(&px, nullptr, &len), "sound");
            if (have_.empty()) start_ = when * 48 / 10000;
            have_.insert(have_.end(), reinterpret_cast<const int16_t*>(px), reinterpret_cast<const int16_t*>(px) + len / 2);
            b->Unlock();
            if (const int64_t old = std::min<int64_t>(first - start_, static_cast<int64_t>(have_.size() / 2)); old > 0) have_.erase(have_.begin(), have_.begin() + old * 2), start_ += old;
        }
        for (size_t i = 0; i < count; ++i) {
            const int64_t k = first + static_cast<int64_t>(i) - start_;
            if (k >= 0 && k * 2 + 1 < static_cast<int64_t>(have_.size())) to[i * 2] = have_[static_cast<size_t>(k * 2)], to[i * 2 + 1] = have_[static_cast<size_t>(k * 2 + 1)];
        }
    }

private:
    ComPtr<IMFSourceReader> from_;
    std::vector<int16_t> have_;
    int64_t start_ = 0;
};

float ramp(double t, double over) { return over <= 0 ? 1.f : static_cast<float>(std::clamp(t / over, 0., 1.)); }
float soft(double t, double over) { const float x = ramp(t, over); return x * x * (3 - 2 * x); }
}  // namespace

void savePng(const path& to, int w, int h, const std::vector<BYTE>& bgr) {
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICStream> file;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> f;
    WICPixelFormatGUID kind = GUID_WICPixelFormat24bppBGR;
    must(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)), "pictures");
    must(wic->CreateStream(&file), "picture"), must(file->InitializeFromFilename(to.c_str(), GENERIC_WRITE), "the picture cannot be written");
    must(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc), "picture"), must(enc->Initialize(file.Get(), WICBitmapEncoderNoCache), "picture");
    must(enc->CreateNewFrame(&f, nullptr), "picture"), must(f->Initialize(nullptr), "picture"), f->SetSize(static_cast<UINT>(w), static_cast<UINT>(h)), f->SetPixelFormat(&kind);
    must(f->WritePixels(static_cast<UINT>(h), static_cast<UINT>(w * 3), static_cast<UINT>(bgr.size()), const_cast<BYTE*>(bgr.data())), "picture"), must(f->Commit(), "picture"), must(enc->Commit(), "picture");
}
Seen strip(const path& film, const path& folder, const std::string& id) {
    Device device;
    Pictures from(device, film);
    Seen s{from.width(), from.height(), from.length};
    if (s.w < 2 || s.h < 2 || s.length <= 0) throw Trouble("an empty film");
    std::error_code e;
    if (std::filesystem::exists(folder / (id + "-" + std::to_string(kStrip) + ".png"), e)) return s;  // from an earlier start
    const int w = std::clamp(static_cast<int>(std::lround(double(kSmallH) * s.w / s.h)), 16, kSmallW), h = std::clamp(static_cast<int>(std::lround(double(w) * s.h / s.w)), 16, kSmallH);
    Painter painter(device, w, h);
    for (int k = 0; k < kStrip; ++k) {
        const double at = s.length * (k + 0.5) / kStrip;
        from.jump(at), from.to(static_cast<int64_t>(at * kSecond));
        from.draw(painter, 1);
        const std::vector<BYTE> in = painter.read();
        std::vector<BYTE> out(size_t{kSmallW} * kSmallH * 3, BYTE{0x14});  // an upright film stands between dark sides
        for (int y = 0; y < h; ++y) std::memcpy(&out[(size_t((kSmallH - h) / 2 + y) * kSmallW + (kSmallW - w) / 2) * 3], &in[size_t(y) * w * 3], size_t(w) * 3);
        savePng(folder / (id + "-" + std::to_string(k + 1) + ".png"), kSmallW, kSmallH, out);
    }
    return s;
}

int cut(const std::vector<std::string>& words) {
    if (words.empty() || words.size() > 2) throw Trouble("cut LIST [FILE.mp4]   (without a file: only checks the list and says how long the film gets)");
    const List list(wide(words[0]));
    int missing = 0;
    for (const Shot& s : list.shots) if (s.kind == Shot::clip && !std::filesystem::exists(s.file)) ++missing, say("line %d: not there: %s", s.line, utf8(s.file.wstring()).c_str());
    if (words.size() == 1) {
        double sum = 0;
        bool open = false;
        for (const Shot& s : list.shots) {
            say("%6.1f s  %-6s %5.1f s  %s%s%s", sum, s.kind == Shot::clip ? "clip" : s.kind == Shot::card ? "card" : "title", s.length, s.big.c_str(), s.second.empty() ? "" : "  /  ", s.second.c_str());
            sum += s.length, open = open || s.length <= 0;
        }
        say("%.1f s%s, %d missing", sum, open ? " and the films whose length is not given" : "", missing);
        return missing ? 1 : 0;
    }
    if (missing) throw Trouble("nothing was made");
    const path out = wide(words[1]);
    if (std::filesystem::exists(out)) throw Trouble("there is a file of this name already: " + words[1]);
    Device device;
    Painter painter(device, list.w, list.h);
    Writer writer(device, list.w, list.h);
    Form form;
    form.w = list.w, form.h = list.h, form.fps = list.fps, form.mbit = list.mbit, form.hevc = list.hevc;
    Movie movie(device, out, form);
    struct Half { Movie& m; bool whole = false; ~Half() { if (!whole) m.drop(); } } half{movie};  // whatever comes in between: no half film stays
    int64_t diskAt = 0;
    const auto ground = writer.ground();
    const float w = static_cast<float>(list.w), h = static_cast<float>(list.h);
    std::vector<int16_t> tone;
    int64_t n = 0;
    for (const Shot& s : list.shots) {
        std::optional<Pictures> film;
        std::optional<Tones> sound;
        double length = s.length;
        int64_t from = 0;
        if (s.kind == Shot::clip) {
            film.emplace(device, s.file), sound.emplace(s.file);
            if (s.from >= 0) from = static_cast<int64_t>(s.from * kSecond);
            else if (film->to(0)) {
                // The black with which every take of Film begins, at most three seconds; one more tenth, for the way out of the black.
                bool dark = film->light() < 17.5;
                if (dark) while (film->at() < 3 * kSecond && film->light() < 17.5 && film->to(film->ends())) {}
                if (dark && film->at() < 3 * kSecond) from = film->at() + kSecond / 10;
            }
            const double left = film->length - static_cast<double>(from) / kSecond;
            if (length <= 0) length = left;
            if (length > left + 0.05) say("line %d: only %.1f of %.1f s are there; the last picture stands", s.line, left, length);
            if (left <= 0) throw Trouble("line " + std::to_string(s.line) + ": nothing is left of this film");
        }
        const auto text = s.kind != Shot::clip ? writer.words(s) : s.big.empty() ? nullptr : writer.caption(s);
        const int64_t count = std::max<int64_t>(1, std::llround(length * list.fps));
        say("%6.1f s  %.1f s  %s", static_cast<double>(n) / list.fps, length, s.kind == Shot::clip ? utf8(s.file.filename().wstring()).c_str() : s.big.c_str());
        std::vector<steady::Move> back;
        if (film && s.steady > 0) {  // the film is looked through once before, on its own
            Pictures ahead(device, s.file);
            if (from > 0) ahead.jump(static_cast<double>(from) / kSecond);
            steady::Slip slip;
            std::vector<steady::Move> slips;
            for (int64_t i = 0; i < count && !g_leave; ++i) ahead.to(from + movie.timeOf(i) + kSecond / list.fps / 2), slips.push_back(slip.next(ahead.tiny()));
            back = steady::smooth(slips, list.fps, s.steady);
        }
        for (int64_t i = 0; i < count; ++i, ++n) {
            if (g_leave) throw Trouble("broken off");
            if (now() > diskAt) { diskAt = now() + 2 * kSecond; if (diskFull(out.parent_path())) throw Trouble("the disk is nearly full"); }
            const double t = static_cast<double>(i) / list.fps, rest = length - t;
            float words_ = 0;
            if (film) {
                film->to(from + movie.timeOf(i) + kSecond / list.fps / 2);  // the middle of the picture: no rounding falls on an edge
                const float room = static_cast<float>(back.empty() ? 0 : s.steady);
                const steady::Move by = back.empty() ? steady::Move{} : back[static_cast<size_t>(i)];
                film->draw(painter, soft(t, s.fade) * soft(rest, s.fade), room - static_cast<float>(by.x), room - static_cast<float>(by.y), 1 - 2 * room);
                painter.begin();
                words_ = soft(t - 0.4, 0.3) * soft(rest - 0.2, 0.3);
            } else {
                painter.clear(0, 0, 0), painter.begin();
                painter.over(ground.Get(), 0, 0, w, h);
                words_ = soft(t - 0.1, 0.45) * soft(rest, 0.35);
            }
            if (text && words_ > 0) painter.over(text.Get(), 0, s.kind == Shot::clip ? 0 : (1 - soft(t - 0.1, 0.45)) * h * 0.012f, w, h, words_);
            const auto sample = movie.room(10000);
            if (!sample) throw Trouble("the encoder does not go on");
            Movie::draw(painter, sample.Get(), static_cast<uint32_t>(n)), movie.video(sample.Get(), n);
            const int64_t to = movie.timeOf(n + 1) * 48 / 10000;
            const size_t pairs = static_cast<size_t>(to - movie.heard);
            if (sound && s.loud > 0) {
                const int64_t begins = movie.timeOf(n - i) * 48 / 10000;
                sound->get(from * 48 / 10000 + movie.heard - begins, pairs, tone);
                for (size_t k = 0; k < pairs; ++k) {
                    const double at = static_cast<double>(movie.heard - begins + static_cast<int64_t>(k)) / 48000;
                    const double loud = s.loud * ramp(at, std::max(0.03, s.fade)) * ramp(length - at, std::max(0.03, s.fade));  // no crack where two films meet
                    for (int c = 0; c < 2; ++c) tone[k * 2 + c] = static_cast<int16_t>(std::clamp(tone[k * 2 + c] * loud, -32768., 32767.));
                }
                movie.sound(tone.data(), pairs);
            } else movie.sound(nullptr, pairs);
        }
    }
    half.whole = true;
    movie.close();
    say("%.1f s, %lld pictures: %s", static_cast<double>(n) / list.fps, n, words[1].c_str());
    return 0;
}
}  // namespace rec
