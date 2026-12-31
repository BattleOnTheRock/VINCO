#include "pictures.h"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <new>
#include <system_error>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace vinco {

using Microsoft::WRL::ComPtr;

namespace {

constexpr int kMostSide = 16384;                       // of a file, and of a finished copy
constexpr uint64_t kMostPixels = uint64_t{64} << 20;   // of a file: 256 MB
constexpr int kMostFill = 2048;
constexpr int kGrid = 256;                             // a cut copy begins and ends at multiples of this, so it can move a little
constexpr uint64_t kCopyStates = 3, kCopyMs = 2000, kSourceMs = 30000;

double milliseconds() {
    static const double each = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1000.0 / static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * each;
}

// ---- A small scaler of our own, for systems whose scaler only repeats the nearest pixel --------------------------------
struct Tap { int first = 0, count = 0; std::vector<float> weight; };  // which old pixels make one new one

// Shrinking: the average of all pixels that are covered. Enlarging: a straight line between two neighbours.
// `count` new pixels from `first` on, of `to` in all.
std::vector<Tap> taps(int from, int to, int first, int count) {
    std::vector<Tap> out(static_cast<size_t>(count));
    const double step = static_cast<double>(from) / to;
    for (int i = first; i < first + count; ++i) {
        Tap& t = out[static_cast<size_t>(i - first)];
        if (step > 1.0) {
            const double a = i * step, b = (i + 1) * step;
            t.first = std::min(static_cast<int>(a), from - 1);
            const int last = std::clamp(static_cast<int>(std::ceil(b)), t.first + 1, from);
            for (int k = t.first; k < last; ++k) t.weight.push_back(static_cast<float>(std::max(0.0, std::min(b, k + 1.0) - std::max(a, static_cast<double>(k)))));
        } else {
            const double at = std::clamp((i + 0.5) * step - 0.5, 0.0, from - 1.0);
            t.first = std::min(static_cast<int>(at), std::max(0, from - 2));
            const float part = static_cast<float>(at - t.first);
            t.weight.push_back(1.f - part);
            if (from > 1) t.weight.push_back(part);
        }
        float sum = 0;
        for (const float v : t.weight) sum += v;
        for (float& v : t.weight) v /= sum;
        t.count = static_cast<int>(t.weight.size());
    }
    return out;
}

// What of the new picture is made: `to` holds its pixels from x, y on. All of it: 0, 0 and to.w x to.h.
struct Size { int w, h, x, y; };

void scaleOwn(const uint32_t* from, size_t row, int w, int h, const Size& all, Pixels& to) {
    const std::vector<Tap> across = taps(w, all.w, all.x, to.w), down = taps(h, all.h, all.y, to.h);
    std::vector<float> line(static_cast<size_t>(to.w) * 4), sum(line.size());
    const uint32_t* made = nullptr;  // the old row that stands in `line`
    for (int y = 0; y < to.h; ++y) {
        const Tap& rows = down[static_cast<size_t>(y)];
        std::fill(sum.begin(), sum.end(), 0.f);
        for (int k = 0; k < rows.count; ++k) {
            const uint32_t* src = from + static_cast<size_t>(rows.first + k) * row;
            if (src != made) {
                made = src;
                for (int x = 0; x < to.w; ++x) {
                    const Tap& t = across[static_cast<size_t>(x)];
                    float c[4] = {};
                    for (int i = 0; i < t.count; ++i) {
                        const uint32_t p = src[t.first + i];
                        for (int j = 0; j < 4; ++j) c[j] += t.weight[static_cast<size_t>(i)] * static_cast<float>(p >> (8 * j) & 0xFF);
                    }
                    std::memcpy(&line[static_cast<size_t>(x) * 4], c, sizeof c);
                }
            }
            const float weight = rows.weight[static_cast<size_t>(k)];
            for (size_t i = 0; i < sum.size(); ++i) sum[i] += weight * line[i];
        }
        uint32_t* out = to.at.get() + static_cast<size_t>(y) * static_cast<size_t>(to.w);
        for (int x = 0; x < to.w; ++x) {
            uint32_t p = 0;
            for (int j = 0; j < 4; ++j) p |= static_cast<uint32_t>(std::clamp(sum[static_cast<size_t>(x) * 4 + static_cast<size_t>(j)] + 0.5f, 0.f, 255.f)) << (8 * j);
            out[x] = p;
        }
    }
}

// ---- Windows' picture part ----------------------------------------------------------------------------------------------
struct Wic {
    ComPtr<IWICImagingFactory> factory;
    bool own = false;  // its scaler is no good here

    HRESULT open(bool ownScaler) {
        if (factory) return S_OK;
        const HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
        if (SUCCEEDED(hr)) own = ownScaler || !scalerWorks();
        return hr;
    }

    HRESULT read(const std::wstring& path, Pixels& out) {
        ComPtr<IWICBitmapDecoder> decoder;
        HRESULT hr = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
        ComPtr<IWICBitmapFrameDecode> frame;
        if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
        UINT w = 0, h = 0;
        if (SUCCEEDED(hr)) hr = frame->GetSize(&w, &h);
        if (SUCCEEDED(hr) && (!w || !h || w > kMostSide || h > kMostSide || uint64_t{w} * h > kMostPixels)) hr = WINCODEC_ERR_IMAGESIZEOUTOFRANGE;
        ComPtr<IWICFormatConverter> turn;
        if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&turn);
        if (SUCCEEDED(hr)) hr = turn->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
        if (SUCCEEDED(hr) && !out.fit(static_cast<int>(w), static_cast<int>(h))) hr = E_OUTOFMEMORY;
        if (SUCCEEDED(hr)) hr = turn->CopyPixels(nullptr, w * 4, static_cast<UINT>(out.bytes()), reinterpret_cast<BYTE*>(out.at.get()));
        return hr;
    }

    // `out` has its size already.
    HRESULT scaleWindows(const uint32_t* from, size_t row, int w, int h, const Size& all, Pixels& out) {
        const UINT stride = static_cast<UINT>(row * 4), bytes = stride * static_cast<UINT>(h - 1) + static_cast<UINT>(w) * 4;
        ComPtr<IWICBitmap> source;  // only the part: a neighbour in an atlas cannot bleed in
        HRESULT hr = factory->CreateBitmapFromMemory(static_cast<UINT>(w), static_cast<UINT>(h), GUID_WICPixelFormat32bppPBGRA, stride, bytes,
                                                     reinterpret_cast<BYTE*>(const_cast<uint32_t*>(from)), &source);
        ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(hr)) hr = factory->CreateBitmapScaler(&scaler);
        constexpr auto kGoodCubic = static_cast<WICBitmapInterpolationMode>(4);  // WICBitmapInterpolationModeHighQualityCubic
        if (SUCCEEDED(hr)) hr = scaler->Initialize(source.Get(), static_cast<UINT>(all.w), static_cast<UINT>(all.h), kGoodCubic);
        const WICRect piece{all.x, all.y, out.w, out.h};
        if (SUCCEEDED(hr)) hr = scaler->CopyPixels(&piece, static_cast<UINT>(out.w) * 4, static_cast<UINT>(out.bytes()), reinterpret_cast<BYTE*>(out.at.get()));
        return hr;
    }

    // A chequered picture made half as large has to come out grey.
    bool scalerWorks() {
        Pixels chequer, half;
        if (!chequer.fit(16, 16) || !half.fit(8, 8)) return false;
        for (int i = 0; i < 256; ++i) chequer.at[static_cast<size_t>(i)] = (i ^ i >> 4) & 1 ? 0xFFFFFFFFu : 0xFF000000u;
        if (FAILED(scaleWindows(chequer.at.get(), 16, 16, 16, {8, 8, 0, 0}, half))) return false;
        for (const int at : {27, 28, 35, 36}) {
            const uint32_t grey = half.at[static_cast<size_t>(at)] & 0xFF;
            if (grey < 64 || grey > 192) return false;
        }
        return true;
    }

    void scale(const uint32_t* from, size_t row, int w, int h, const Size& all, Pixels& out) {
        if (own || FAILED(scaleWindows(from, row, w, h, all, out))) scaleOwn(from, row, w, h, all, out);
    }
};

}  // namespace

bool Pixels::fit(int width, int height) {
    const size_t need = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (need > room) {
        at.reset();
        room = 0;
        at.reset(new (std::nothrow) uint32_t[need]);
        if (!at) {
            w = h = 0;
            return false;
        }
        room = need;
    }
    w = width, h = height;
    return true;
}

// Kept out of the header, so that nobody who includes it needs Windows.
struct Pictures::Tools { Wic wic; bool told = false; };

Pictures::Pictures(const PictureOptions& options) : options_(options), tools_(std::make_unique<Tools>()) {}

Pictures::~Pictures() {
    {
        std::lock_guard<std::mutex> hold(lock_);
        stop_ = true;
    }
    more_.notify_all();
    if (thread_.joinable()) thread_.join();
}

uint64_t Pictures::now() const { return options_.clock ? options_.clock() : GetTickCount64(); }

void Pictures::say(const char* format, ...) const {
    if (!options_.say) return;
    char line[1024];
    va_list rest;
    va_start(rest, format);
    vsnprintf(line, sizeof line, format, rest);
    va_end(rest);
    options_.say(line);
}

static std::string nameOf(const std::wstring& path) {
    const size_t cut = path.find_last_of(L"\\/");
    const std::wstring name = cut == std::wstring::npos ? path : path.substr(cut + 1);
    std::string out(name.size() * 3, '\0');
    out.resize(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_UTF8, 0, name.data(), static_cast<int>(name.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr))));
    return out;
}

int Pictures::fromFile(const std::wstring& path) {
    const DWORD kind = GetFileAttributesW(path.c_str());
    if (kind == INVALID_FILE_ATTRIBUTES || (kind & FILE_ATTRIBUTE_DIRECTORY)) {
        say("picture: there is no file '%s'", nameOf(path).c_str());
        return -1;
    }
    try {
        std::lock_guard<std::mutex> hold(lock_);
        pictures_.emplace_back();
        pictures_.back().path = path;
        return static_cast<int>(pictures_.size()) - 1;
    } catch (const std::bad_alloc&) {
        return -1;
    }
}

int Pictures::fromFile(const char* utf8Path, const std::wstring& home) {
    if (!utf8Path || !*utf8Path) return -1;
    try {
        std::wstring wide(std::strlen(utf8Path), L'\0');
        wide.resize(static_cast<size_t>(std::max(0, MultiByteToWideChar(CP_UTF8, 0, utf8Path, static_cast<int>(wide.size()), wide.data(), static_cast<int>(wide.size())))));
        std::filesystem::path path(wide);
        if (!path.is_absolute()) path = std::filesystem::path(home) / path;
        return fromFile(path.wstring());
    } catch (const std::exception&) {
        return -1;
    }
}

int Pictures::fromMemory() {
    try {
        std::lock_guard<std::mutex> hold(lock_);
        pictures_.emplace_back();
        pictures_.back().memory = true;
        return static_cast<int>(pictures_.size()) - 1;
    } catch (const std::bad_alloc&) {
        return -1;
    }
}

bool Pictures::fill(int id, const uint32_t* bgra, int w, int h) {
    if (!bgra || w < 1 || h < 1 || w > kMostFill || h > kMostFill) return false;
    const auto wrong = [&] { return id < 0 || static_cast<size_t>(id) >= pictures_.size() || !pictures_[static_cast<size_t>(id)].memory || pictures_[static_cast<size_t>(id)].state == State::gone; };
    std::shared_ptr<Pixels> to;
    try {
        {
            std::lock_guard<std::mutex> hold(lock_);
            if (wrong()) return false;
            for (std::shared_ptr<Pixels>& s : pictures_[static_cast<size_t>(id)].spare)
                if (s && s.use_count() == 1) {  // nobody paints with it any more
                    to = std::move(s);
                    break;
                }
        }
        if (!to) to = std::make_shared<Pixels>();
        if (!to->fit(w, h)) return false;
        std::memcpy(to->at.get(), bgra, to->bytes());  // outside of the lock that drawing needs
        bool wakes = false, works = false;
        {
            std::lock_guard<std::mutex> hold(lock_);
            if (wrong()) return false;
            Picture& p = pictures_[static_cast<size_t>(id)];
            if (p.source) {
                p.spare.erase(std::remove(p.spare.begin(), p.spare.end(), nullptr), p.spare.end());
                if (p.spare.size() >= 4) p.spare.erase(p.spare.begin());
                p.spare.push_back(std::move(p.source));
            }
            p.source = std::move(to);
            p.whole.reset();
            p.w = w, p.h = h, p.sized = true, p.state = State::ready, p.unload = false;
            ++p.version;
            if (round_ && p.round == round_)
                for (const Item& item : p.shown) {  // the lists on the screen hold it
                    Use use{};
                    bool missing = false;
                    this->use(p, item, use, missing);
                    if (!missing) wakes = true;
                    else if (thread_.joinable()) add(item, true), works = true;
                    else wakes = true;
                }
        }
        if (works) more_.notify_one();
        if (wakes && options_.wake) options_.wake(options_.with);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

void Pictures::giveBack(int id) {
    std::lock_guard<std::mutex> hold(lock_);
    if (id < 0 || static_cast<size_t>(id) >= pictures_.size()) return;
    Picture& p = pictures_[static_cast<size_t>(id)];
    if (p.round == round_ && round_) p.unload = true;  // a shown list holds it
    else drop(p);
}

bool Pictures::drawn(int id) {
    std::lock_guard<std::mutex> hold(lock_);
    if (id < 0 || static_cast<size_t>(id) >= pictures_.size()) return false;
    Picture& p = pictures_[static_cast<size_t>(id)];
    p.unload = false;
    return p.state != State::gone;
}

void Pictures::forgetAll() {
    std::lock_guard<std::mutex> hold(lock_);
    for (Picture& p : pictures_) drop(p), p.state = State::gone;
    wants_.clear();
    next_ = 0;
}

// What was painted with stays alive until the painting thread lets go of it.
void Pictures::drop(Picture& p) {
    p.unload = p.reading = false;
    p.source.reset();
    p.whole.reset();
    p.spare.clear();
    p.kept.clear();
    p.shown.clear();
    if (p.memory) p.sized = false, p.w = p.h = 0;
    if (p.state == State::ready) p.state = State::known;
}

Pictures::Place Pictures::placeOf(const Item& item, const Picture& p) const {
    Place at;
    float partW = item.n[6], partH = item.n[7];
    if (partW > 0) at.part = {static_cast<int>(item.n[4]), static_cast<int>(item.n[5]), static_cast<int>(partW), static_cast<int>(partH), false};
    if (p.sized) {
        if (at.part.whole) at.part = {0, 0, p.w, p.h, true};
        at.part.w = std::min(at.part.w, p.w - at.part.x), at.part.h = std::min(at.part.h, p.h - at.part.y);  // cut at the picture's edge
        at.known = true;
        if (at.part.w <= 0 || at.part.h <= 0) return at;  // nothing left
        at.part.whole = !at.part.x && !at.part.y && at.part.w == p.w && at.part.h == p.h;
        partW = static_cast<float>(at.part.w), partH = static_cast<float>(at.part.h);
    }
    const float W = static_cast<float>(w_), H = static_cast<float>(h_), x = item.n[0], y = item.n[1], w = item.n[2], h = item.n[3];
    at.known = h > 0 || partW > 0;
    if (!at.known) return at;
    const float high = h > 0 ? h * H : w * W * partH / partW;
    const auto limit = [](float v) { return std::clamp(v, -1.0e6f, 1.0e6f); };
    if (options_.plain) {
        at.left = limit(x * W), at.top = limit(y * H), at.right = limit(x * W + w * W), at.bottom = limit(y * H + high);  // in this order: one rounding more or less shows
    } else {
        at.left = static_cast<float>(edgeAt(x, w_)), at.right = static_cast<float>(edgeAt(x + w, w_)), at.top = static_cast<float>(edgeAt(y, h_));
        at.bottom = h > 0 ? static_cast<float>(edgeAt(y + h, h_)) : limit(std::round(y * H + high));
    }
    at.any = at.right > at.left && at.bottom > at.top;
    at.w = static_cast<int>(at.right - at.left), at.h = static_cast<int>(at.bottom - at.top);
    at.seen = at.cut = {0, 0, at.w, at.h};
    at.large = !options_.plain && (at.w > kMostSide || at.h > kMostSide || int64_t{at.w} * at.h > int64_t{2} * w_ * h_);
    if (!at.large) return at;
    const auto cut = [](float from, int size, int window, int& seenFrom, int& seenTo, int& cutFrom, int& cutTo) {
        seenFrom = std::clamp(-static_cast<int>(from), 0, size), seenTo = std::clamp(window - static_cast<int>(from), 0, size);
        cutFrom = seenFrom / kGrid * kGrid, cutTo = std::min(size, (seenTo + kGrid - 1) / kGrid * kGrid);
        if (cutTo - cutFrom > kMostSide) cutFrom = seenFrom, cutTo = seenTo;  // a window as wide as a copy may be
        return seenTo > seenFrom;
    };
    const bool across = cut(at.left, at.w, w_, at.seen.left, at.seen.right, at.cut.left, at.cut.right);
    const bool down = cut(at.top, at.h, h_, at.seen.top, at.seen.bottom, at.cut.top, at.cut.bottom);
    at.any = at.any && across && down;
    return at;
}

// The finished copy in the right size that holds all the window shows of it, the newest one.
Pictures::Kept* Pictures::find(Picture& p, const Place& at) {
    Kept* best = nullptr;
    for (Kept& k : p.kept)
        if (k.w == at.w && k.h == at.h && k.part.is(at.part) && k.cut.left <= at.seen.left && k.cut.top <= at.seen.top && k.cut.right >= at.seen.right && k.cut.bottom >= at.seen.bottom &&
            (!best || k.version > best->version))
            best = &k;
    return best;
}

// The source itself as the finished copy of a part in its own size. It is kept like any other: once it was shown it stands in
// until another size is ready, also when other pixels have taken its place.
Pictures::Kept* Pictures::straight(Picture& p, const Part& part) {
    Place own;
    own.part = part, own.w = part.w, own.h = part.h, own.seen = own.cut = {0, 0, part.w, part.h};
    auto copy = wholeOf(p);  // first: without the memory for it no entry without a copy is left behind (trim reads every copy)
    Kept* k = find(p, own);
    if (!k) k = &p.kept.emplace_back();
    k->part = part, k->w = part.w, k->h = part.h, k->x = part.x, k->y = part.y, k->cut = own.cut, k->version = p.version, k->copy = std::move(copy);
    return k;
}

std::shared_ptr<const Copy> Pictures::wholeOf(Picture& p) {
    if (!p.whole && p.source) p.whole = std::make_shared<Copy>(Copy{p.source, ++serial_});
    return p.whole;
}

// What the painter gets for this item now. `missing`: something better is still to be made.
void Pictures::use(Picture& p, const Item& item, Use& out, bool& missing) {
    missing = false;
    if (p.state == State::failed || p.state == State::gone || (p.memory && !p.sized)) {  // nothing to show, ever or yet
        out.known = true;
        return;
    }
    const Place at = placeOf(item, p);
    out.known = at.known;
    if (at.known && !at.any) return;
    out.left = at.left, out.top = at.top, out.right = at.right, out.bottom = at.bottom;
    if (!p.sized) {
        missing = item.n[2] > 0;
        return;
    }
    if (options_.plain) {  // all of the source, stretched
        out.copy = wholeOf(p);
        out.x = at.part.x, out.y = at.part.y, out.w = at.part.w, out.h = at.part.h;
        missing = !out.copy;
        return;
    }
    // In its own size a picture needs no copy. A large one is stretched from the source until its cut is ready: that covers everything.
    const bool itself = at.part.whole && at.w == p.w && at.h == p.h;
    Kept* best = find(p, at);
    if (p.source && (itself ? !best || best->version != p.version : at.large && !best)) straight(p, at.part), best = find(p, at);
    out.exact = best != nullptr;
    missing = !best || best->version != p.version;
    if (!best)  // any other size of the same part, the newest and then the largest
        for (Kept& k : p.kept)
            if (k.all() && k.part.is(at.part) && (!best || k.version > best->version || (k.version == best->version && k.w > best->w))) best = &k;
    if (!best) return;
    best->round = round_, best->when = now();
    out.copy = best->copy;
    out.x = best->x, out.y = best->y, out.w = best->cut.right - best->cut.left, out.h = best->cut.bottom - best->cut.top;
    if (!out.exact) return;
    out.left = at.left + static_cast<float>(best->cut.left), out.top = at.top + static_cast<float>(best->cut.top);
    out.right = out.left + static_cast<float>(out.w), out.bottom = out.top + static_cast<float>(out.h);
}

void Pictures::add(const Item& item, bool first) {
    for (size_t i = next_; i < wants_.size(); ++i)
        if (wants_[i].item.check == item.check) return;
    if (!first) wants_.push_back({item, 0});
    else if (next_) wants_[--next_] = {item, 0};
    else wants_.insert(wants_.begin(), {item, 0});
}

void Pictures::plan(Layer* layers, size_t count, int w, int h) {
    try {
        planAll(layers, count, w, h);
    } catch (const std::bad_alloc&) {  // what has no entry is not painted this time
    }
}

void Pictures::planAll(Layer* layers, size_t count, int w, int h) {
    std::unique_lock<std::mutex> hold(lock_);
    ++round_;
    w_ = w, h_ = h;
    const uint64_t t = now();
    wants_.clear();
    next_ = 0;
    for (size_t l = 0; l < count; ++l) {
        Layer& layer = layers[l];
        layer.uses.clear();
        if (!layer.list) continue;
        const std::vector<Item>& items = layer.list->items();
        for (size_t i = 0; i < items.size(); ++i) {
            const Item& item = items[i];
            if (item.kind != Kind::picture) continue;
            Use& use = layer.uses.emplace_back();
            use.item = static_cast<uint32_t>(i);
            use.known = true;
            if (item.picture < 0 || static_cast<size_t>(item.picture) >= pictures_.size()) continue;
            Picture& p = pictures_[static_cast<size_t>(item.picture)];
            if (p.round != round_) {
                if (p.round + 1 != round_) p.since = round_;  // it was not wanted a moment ago
                p.round = round_, p.when = t;
                p.shown.clear();
            }
            if (p.memory) p.shown.push_back(item);
            bool missing = false;
            this->use(p, item, use, missing);
            if (missing) wants_.push_back({item, p.since});
        }
    }
    // the page that is open now comes before the one that was scrolled past
    std::stable_sort(wants_.begin(), wants_.end(), [](const Want& a, const Want& b) { return a.since > b.since; });
    trim(w);
    if (wants_.empty()) return;
    if (!thread_.joinable() && !noThread_) try {
            thread_ = std::thread([this] { work(); });
        } catch (const std::system_error&) {
            noThread_ = true;
        }
    if (!noThread_) {
        hold.unlock();
        more_.notify_one();
        return;
    }
    if (!tools_->told) tools_->told = true, say("picture: no thread for pictures, they are read while painting");
    while (step(hold)) {}
}

// Memory: what was marked, then what is old and too much.
void Pictures::trim(int w) {
    const uint64_t t = now();
    const size_t most = w > 2560 ? options_.keepCopiesWide : options_.keepCopies;
    size_t copies = 0, sources = 0, resting = 0;
    for (Picture& p : pictures_) {
        if (p.unload && p.round != round_) drop(p);
        for (const Kept& k : p.kept) copies += k.copy == p.whole ? 0 : k.copy->pixels->bytes();
        if (!p.source) continue;
        sources += p.source->bytes();
        if (!p.memory && p.round != round_ && p.when + kSourceMs < t) resting += p.source->bytes();
    }
    while (resting > options_.keepSources) {
        Picture* oldest = nullptr;
        for (Picture& p : pictures_)
            if (p.source && !p.memory && p.round != round_ && p.when + kSourceMs < t && (!oldest || p.when < oldest->when)) oldest = &p;
        if (!oldest) break;
        resting -= oldest->source->bytes(), sources -= oldest->source->bytes();
        std::vector<Kept>& kept = oldest->kept;
        kept.erase(std::remove_if(kept.begin(), kept.end(), [&](const Kept& k) { return k.copy == oldest->whole; }), kept.end());
        oldest->source.reset();
        oldest->whole.reset();
    }
    if (copies > most) {
        struct Old { uint64_t when; Picture* p; std::shared_ptr<const Copy> copy; };
        std::vector<Old> old;
        for (Picture& p : pictures_)
            for (const Kept& k : p.kept)
                if (k.copy != p.whole && k.round + kCopyStates <= round_ && k.when + kCopyMs < t) old.push_back({k.when, &p, k.copy});
        std::stable_sort(old.begin(), old.end(), [](const Old& a, const Old& b) { return a.when < b.when; });
        for (const Old& o : old) {
            if (copies <= most) break;
            copies -= o.copy->pixels->bytes();
            o.p->kept.erase(std::find_if(o.p->kept.begin(), o.p->kept.end(), [&](const Kept& k) { return k.copy == o.copy; }));
        }
    }
    counts_.copyBytes = copies, counts_.sourceBytes = sources;
}

// Takes the next want and does what it needs: reads the file, or makes the copy. False: nothing to do.
bool Pictures::step(std::unique_lock<std::mutex>& hold) {
    while (next_ < wants_.size()) {
        const Want want = wants_[next_++];
        const size_t id = static_cast<size_t>(want.item.picture);
        if (id >= pictures_.size() || pictures_[id].round != round_) continue;  // no shown list wants it any more
        const auto ready = [&] {
            hold.unlock();
            if (options_.wake) options_.wake(options_.with);
            hold.lock();
            return true;
        };
        Picture& p = pictures_[id];
        if (p.state == State::failed || p.state == State::gone) continue;
        const double start = milliseconds();
        if (!p.source) {
            if (p.memory) continue;
            const std::wstring path = p.path;
            busy_ = p.reading = true;
            hold.unlock();
            auto pixels = std::make_shared<Pixels>();
            HRESULT hr = tools_->wic.open(options_.ownScaler);
            if (SUCCEEDED(hr)) hr = tools_->wic.read(path, *pixels);
            if (FAILED(hr)) say("picture '%s' cannot be read (0x%08X)", nameOf(path).c_str(), static_cast<unsigned>(hr));
            hold.lock();
            busy_ = false;
            Picture& q = pictures_[id];  // others may have come meanwhile
            if (!q.reading) continue;  // given back while it was read
            q.reading = false;
            if (FAILED(hr)) {
                q.state = State::failed;
                ++counts_.failed;
                return ready();
            }
            if (q.sized && (q.w != pixels->w || q.h != pixels->h)) q.kept.clear(), ++q.version;  // another file by now
            q.w = pixels->w, q.h = pixels->h, q.sized = true, q.state = State::ready;
            q.source = std::move(pixels);
            q.whole.reset();
            ++counts_.reads;
            counts_.readMs += milliseconds() - start;
            add(want.item, true);  // now its size is known: the copy comes at once
            return true;
        }
        Use use{};
        bool missing = false;
        this->use(p, want.item, use, missing);
        if (!missing) return ready();  // nothing to make: painted straight from the source
        const Place at = placeOf(want.item, p);
        const std::shared_ptr<const Pixels> source = p.source;
        const uint32_t version = p.version;
        busy_ = true;
        hold.unlock();
        auto to = std::make_shared<Pixels>();
        const int w = at.cut.right - at.cut.left, h = at.cut.bottom - at.cut.top;
        const bool made = to->fit(w, h);
        if (made) {
            const size_t row = static_cast<size_t>(source->w);
            const uint32_t* from = source->at.get() + static_cast<size_t>(at.part.y) * row + at.part.x;
            if (at.w == at.part.w && at.h == at.part.h)
                for (int y = 0; y < h; ++y) std::memcpy(to->at.get() + static_cast<size_t>(y) * static_cast<size_t>(w), from + static_cast<size_t>(at.cut.top + y) * row + at.cut.left, static_cast<size_t>(w) * 4);
            else {
                if (FAILED(tools_->wic.open(options_.ownScaler))) tools_->wic.own = true;
                tools_->wic.scale(from, row, at.part.w, at.part.h, {at.w, at.h, at.cut.left, at.cut.top}, *to);
            }
        }
        hold.lock();
        busy_ = false;
        Picture& q = pictures_[id];
        if (!made || q.state != State::ready || !q.sized) continue;
        if (at.large)  // cuts are as large as the window, and a zoom makes a new one each time: only the ones in use stay
            q.kept.erase(std::remove_if(q.kept.begin(), q.kept.end(), [&](const Kept& old) { return !old.all() && old.round + kCopyStates <= round_; }), q.kept.end());
        auto copy = std::make_shared<Copy>(Copy{std::move(to), ++serial_});  // first, as in straight()
        Kept* k = find(q, at);
        if (!k) k = &q.kept.emplace_back();
        k->part = at.part, k->w = at.w, k->h = at.h, k->x = k->y = 0, k->cut = at.cut, k->version = version, k->round = round_, k->when = now();
        k->copy = std::move(copy);
        ++counts_.scales;
        counts_.scaleMs += milliseconds() - start;
        return ready();
    }
    return false;
}

void Pictures::work() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::unique_lock<std::mutex> hold(lock_);
    while (!stop_) {
        bool did = false;
        try {
            did = step(hold);
        } catch (const std::exception&) {  // no memory: this want is lost, the next plan asks again
            if (!hold.owns_lock()) hold.lock();
            busy_ = false;
            did = true;
        }
        if (did) continue;
        idle_.notify_all();
        more_.wait(hold, [this] { return stop_ || next_ < wants_.size(); });
    }
    idle_.notify_all();
    tools_->wic.factory.Reset();
    hold.unlock();
    if (SUCCEEDED(com)) CoUninitialize();
}

void Pictures::settle() {
    std::unique_lock<std::mutex> hold(lock_);
    idle_.wait(hold, [this] { return noThread_ || stop_ || (next_ >= wants_.size() && !busy_); });
}

Pictures::Counts Pictures::counts() {
    std::lock_guard<std::mutex> hold(lock_);
    return counts_;
}

}  // namespace vinco
