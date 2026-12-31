// See radio_play.h.
#include "radio_play.h"

#include "../radio_files.h"

#include <audioclient.h>
#include <audiopolicy.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <wrl/client.h>
#undef small  // rpcndr.h makes it "char"

#include <atomic>
#include <exception>
#include <mutex>
#include <optional>

#include "../fault_guard.h"
#include "../file_core.h"
#include "../text_core.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "mfuuid.lib")  // names of things only; mfplat.dll and mfreadwrite.dll are loaded when the radio starts

namespace vinco::radio {
namespace {
using Microsoft::WRL::ComPtr;

// Our sound session: the same in every run, so that Windows keeps its volume.
constexpr GUID kSession = {0x6b0d1f5e, 0x2a47, 0x4c1b, {0x9d, 0x33, 0x51, 0x7e, 0xc2, 0x08, 0xa4, 0x96}};
constexpr PROPERTYKEY kTitle = {{0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}}, 2};    // System.Title
constexpr PROPERTYKEY kArtist = {{0x56A3372E, 0xCE9C, 0x11D2, {0x9F, 0x0E, 0x00, 0x60, 0x97, 0xC6, 0x86, 0xF6}}, 2};   // System.Music.Artist

struct Library {
    HMODULE at = nullptr;
    explicit Library(const wchar_t* name) : at(LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {}
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    ~Library() { if (at) FreeLibrary(at); }
    template <class F> bool take(F& f, const char* name) const { return at && (f = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(at, name)))) != nullptr; }
};
// Media Foundation, without its part for the network: a file can never make it fetch anything.
class Media {
public:
    Media() : plat_(L"mfplat.dll"), read_(L"mfreadwrite.dll") {
        ok_ = plat_.take(startup_, "MFStartup") && plat_.take(shutdown_, "MFShutdown") && plat_.take(file_, "MFCreateFile") && plat_.take(attributes_, "MFCreateAttributes") &&
              plat_.take(type_, "MFCreateMediaType") && read_.take(reader_, "MFCreateSourceReaderFromByteStream") && SUCCEEDED(startup_(MF_VERSION, MFSTARTUP_NOSOCKET));
    }
    Media(const Media&) = delete;
    Media& operator=(const Media&) = delete;
    ~Media() { if (ok_) shutdown_(); }
    bool ok() const { return ok_; }
    HRESULT open(const wchar_t* file, ComPtr<IMFSourceReader>& out) const {
        ComPtr<IMFByteStream> bytes;
        ComPtr<IMFAttributes> how;
        HRESULT hr = file_(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, file, &bytes);
        if (SUCCEEDED(hr)) hr = attributes_(&how, 1);
        if (SUCCEEDED(hr)) hr = how->SetUINT32(MF_SOURCE_READER_DISCONNECT_MEDIASOURCE_ON_SHUTDOWN, FALSE);
        return SUCCEEDED(hr) ? reader_(bytes.Get(), how.Get(), &out) : hr;
    }
    HRESULT type(ComPtr<IMFMediaType>& out) const { return type_(&out); }

private:
    Library plat_, read_;
    decltype(&::MFStartup) startup_ = nullptr;
    decltype(&::MFShutdown) shutdown_ = nullptr;
    decltype(&::MFCreateFile) file_ = nullptr;
    decltype(&::MFCreateAttributes) attributes_ = nullptr;
    decltype(&::MFCreateMediaType) type_ = nullptr;
    decltype(&::MFCreateSourceReaderFromByteStream) reader_ = nullptr;
    bool ok_ = false;
};
std::string number(HRESULT hr) {
    char b[24];
    snprintf(b, sizeof b, "0x%08lX", static_cast<unsigned long>(hr));
    return b;
}
// A text out of a file: never more than a line of it, whatever it says about its own length.
std::string textOf(IPropertyStore* store, const PROPERTYKEY& key) {
    PROPVARIANT v;
    PropVariantInit(&v);
    std::string out;
    if (SUCCEEDED(store->GetValue(key, &v))) {
        const auto add = [&out](const wchar_t* s) {
            if (!s) return;
            const std::string one = cleanName(textcore::fromWide({s, wcsnlen(s, 400)}));
            if (!one.empty() && out.size() < 200) out += (out.empty() ? "" : ", ") + one;
        };
        if (v.vt == VT_LPWSTR) add(v.pwszVal);
        else if (v.vt == VT_BSTR) add(v.bstrVal);
        else if (v.vt == (VT_VECTOR | VT_LPWSTR)) for (ULONG i = 0; i < (std::min)(v.calpwstr.cElems, 4ul); ++i) add(v.calpwstr.pElems[i]);
    }
    PropVariantClear(&v);
    return cleanName(out);
}

// One file on its way into a deck.
struct Reading {
    ComPtr<IMFSourceReader> reader;
    Resampler fit;
    std::vector<Frame> kept;  // read, but there was no room yet
    std::size_t from = 0;
    int channels = 2;
    bool spoken = false, proved = false, over = false;  // over: the file is read to its end and closed
    bool fault = false;       // the decoder crashed, and it was caught
    std::wstring file;
    Named named;
    double length = 0.0;
};

// Files that were being opened when the game ended. Twice: left out, until you have the folder read again.
class Suspects {
public:
    void begin(std::filesystem::path file) {
        path_ = std::move(file);
        textcore::Lines lines(path_);
        for (std::string_view l; all_.size() < 40 && lines.next(l);)
            if (l.size() > 2 && l[1] == '\t') all_.push_back({l[0] - '0', std::string(l.substr(2))});
    }
    bool bad(const std::string& f) const { return std::any_of(all_.begin(), all_.end(), [&](const One& o) { return o.times >= 2 && o.file == f; }); }
    void opening(const std::string& f) {
        const auto it = std::find_if(all_.begin(), all_.end(), [&](const One& o) { return o.file == f; });
        if (it == all_.end()) all_.push_back({1, f});
        else it->times = (std::min)(9, it->times + 1);
        write();
    }
    void fine(const std::string& f) {
        const std::size_t before = all_.size();
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const One& o) { return o.file == f; }), all_.end());
        if (all_.size() != before) write();
    }
    void forget() {
        if (!all_.empty()) all_.clear(), write();
    }

private:
    void write() const {
        if (path_.empty()) return;
        std::error_code ec;
        if (all_.empty()) return void(std::filesystem::remove(path_, ec));
        std::string text = "# VINCO radio: the songs that were just being opened. One that is still here twice after the game has ended is left out.\n";
        for (const One& o : all_) text += std::to_string(o.times) + "\t" + o.file + "\n";
        (void)filecore::writeWhole(path_, text);
    }
    struct One { int times; std::string file; };
    std::vector<One> all_;
    std::filesystem::path path_;
};
}  // namespace

struct Player::Inside {
    Host host;
    Mixer mixer;
    mutable std::mutex lock;  // for the six below
    Wish wish;
    bool wishNew = false, again = false;
    int steps = 0;
    Now now;
    std::vector<std::string> stations;
    std::atomic<bool> stop{false};
    std::atomic<int> threads{0};
    std::atomic<bool> noDevice{false}, wants{false};
    std::atomic<ULONGLONG> said{GetTickCount64()};  // the last aim()
    const FileHandle wakeReader{CreateEventW(nullptr, FALSE, FALSE, nullptr)}, wakeSound{CreateEventW(nullptr, FALSE, FALSE, nullptr)};

    void log(const std::string& s) const { if (host.log) host.log("radio: " + s); }
    void wake() const { SetEvent(wakeReader.get()), SetEvent(wakeSound.get()); }

    // ---- the thread that reads
    Media* media = nullptr;
    Reading reading[2];
    bool open[2] = {};
    Wish does;              // the wish that is being followed
    Found found;
    std::size_t station = 0;
    Order order, spokenOrder;
    int sinceSpoken = 0, broken = 0;
    double goOn = 0.0;          // the song that is opened next begins at this second, once
    bool moved = true;          // the order stands at the song that comes, not at the one that is heard
    std::optional<bool> ahead;  // a deck was made READY: whether it is an announcement
    Suspects suspects;

    void readerLoop();
    void follow(const Wish& w, bool anew);
    void beginStation(const std::string& song, double from = 0.0);
    bool load(int d, bool spoken, const Song& song, double from = 0.0);
    double heardAt() const {    // seconds of the song that plays, or that waits for the end of a break
        const int d = deckIn(Mixer::PLAYING), r = d >= 0 ? d : deckIn(Mixer::READY);
        return r < 0 ? 0.0 : static_cast<double>(mixer.deck[r].played.load()) / kRate;
    }
    bool pour(int d, std::size_t most);
    void close(int d, bool leak = false);
    bool prepare();
    void skip(int by);
    void say(Doing doing, const std::string& trouble = {});
    void read(const std::string& ownName, const std::filesystem::path& folder);
    void begun();
    int deckIn(int state) const { return mixer.deck[0].state == state ? 0 : mixer.deck[1].state == state ? 1 : -1; }
    const Station* here() const { return station < found.stations.size() ? &found.stations[station] : nullptr; }

    // ---- the thread of the sound card
    void mind() {  // nobody says a word any more: the song waits until somebody does
        if (host.patience && wants && GetTickCount64() - said > host.patience) mixer.aim(0.f, 0.f, false, 250), wants = false;
    }
    void soundLoop();
    void quietLoop();

    template <void (Inside::*Loop)()> static DWORD WINAPI thread(LPVOID p);
    template <void (Inside::*Loop)()> static bool run(const std::shared_ptr<Inside>& in);
};

// ---- reading ------------------------------------------------------------------------------------------------------------------------------
void Player::Inside::close(int d, bool leak) {
    Reading& r = reading[d];
    if (leak) (void)r.reader.Detach();  // it has crashed: nobody touches it any more
    else if (open[d] && !r.proved && !r.fault) suspects.fine(textcore::fromWide(r.file));  // you went on, or the radio went off
    r = Reading{};
    open[d] = false;
}
bool Player::Inside::load(int d, bool spoken, const Song& song, double from) {
    close(d);
    Reading& r = reading[d];
    const std::string name = textcore::fromWide(song.file);
    const auto no = [&](const std::string& why) {
        log("left out: " + cleanName(name, 160) + " (" + why + ")");
        return false;
    };
    if (suspects.bad(name)) return no("the game ended twice while it was being opened; read the folder again to try it once more");
    if (const char* why = refused(does.folder, song.file)) return no(why);
    suspects.opening(name);
    HRESULT hr = E_FAIL;
    try {
        hr = media->open((does.folder / song.file).c_str(), r.reader);
        if (SUCCEEDED(hr)) hr = r.reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        if (SUCCEEDED(hr)) hr = r.reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE);
        ComPtr<IMFMediaType> want, has;
        if (SUCCEEDED(hr)) hr = media->type(want);
        if (SUCCEEDED(hr)) hr = want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        if (SUCCEEDED(hr)) hr = want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        if (SUCCEEDED(hr)) hr = r.reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, want.Get());
        if (SUCCEEDED(hr)) hr = r.reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &has);
        UINT32 rate = 0, channels = 0;
        if (SUCCEEDED(hr)) hr = has->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
        if (SUCCEEDED(hr)) hr = has->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);
        if (SUCCEEDED(hr) && (rate < 4000 || rate > 384000 || !channels || channels > 32)) hr = MF_E_INVALIDMEDIATYPE;
        if (SUCCEEDED(hr)) {
            r.channels = static_cast<int>(channels);
            r.fit.begin(static_cast<int>(rate), r.channels);
            r.named = namedBy(song.name);
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(r.reader->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &v)) && v.vt == VT_UI8) r.length = static_cast<double>(v.uhVal.QuadPart) / 1e7;
            PropVariantClear(&v);
            ComPtr<IPropertyStore> tags;
            if (SUCCEEDED(r.reader->GetServiceForStream(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PROPERTY_HANDLER_SERVICE, IID_PPV_ARGS(&tags)))) {
                const std::string title = textOf(tags.Get(), kTitle), artist = textOf(tags.Get(), kArtist);
                if (!title.empty()) r.named = {artist, title};
            }
            from = goOnAt(from, r.length);
            if (from > 0.0) {
                PROPVARIANT to;
                PropVariantInit(&to);
                to.vt = VT_I8, to.hVal.QuadPart = static_cast<LONGLONG>(from * 1e7);
                if (FAILED(r.reader->SetCurrentPosition(GUID_NULL, to))) from = 0.0;  // a file one cannot jump in: from its beginning
            }
        }
    } catch (...) {  // compiled with /EHa: also a fault inside a decoder
        close(d, true);
        return no("the decoder of Windows failed");
    }
    if (FAILED(hr)) {
        close(d);
        suspects.fine(name);
        return no(hr == MF_E_UNSUPPORTED_BYTESTREAM_TYPE || hr == MF_E_TOPO_CODEC_NOT_FOUND || hr == MF_E_INVALIDMEDIATYPE ? "Windows cannot play it" : "Windows says " + number(hr));
    }
    r.spoken = spoken, r.file = song.file;
    open[d] = true;
    mixer.fill(d, spoken);
    mixer.deck[d].played = static_cast<uint64_t>(from * kRate);
    if (!pour(d, kRate / 2) || (mixer.deck[d].ended && !mixer.deck[d].ring.ready())) {
        close(d);
        suspects.fine(name);
        return no("nothing in it could be played");
    }
    return true;
}
// Reads on until MOST more frames are in the deck, it is full or the song is over. False: it broke off.
bool Player::Inside::pour(int d, std::size_t most) {
    Reading& r = reading[d];
    Mixer::Deck& deck = mixer.deck[d];
    std::size_t done = 0;
    const auto put = [&] {
        const std::size_t n = deck.ring.write(r.kept.data() + r.from, r.kept.size() - r.from);
        r.from += n, done += n;
        if (r.from == r.kept.size()) r.kept.clear(), r.from = 0;
        return r.kept.empty();
    };
    const std::string name = textcore::fromWide(r.file);
    try {
        while (done < most && !deck.ended && !stop) {
            if (!put()) return true;  // full
            if (r.over) { deck.ended = true; break; }
            DWORD flags = 0;
            ComPtr<IMFSample> sample;
            const HRESULT hr = r.reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr, &flags, nullptr, &sample);
            if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR)) {
                log("breaks off: " + cleanName(name, 160) + " (Windows says " + number(hr) + ")");
                deck.ended = true;
                return r.proved;
            }
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
                ComPtr<IMFMediaType> has;
                UINT32 rate = 0, channels = 0;
                if (SUCCEEDED(r.reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &has)) && SUCCEEDED(has->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)) &&
                    SUCCEEDED(has->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels)) && rate >= 4000 && channels && channels <= 32)
                    r.channels = static_cast<int>(channels), r.fit.begin(static_cast<int>(rate), r.channels);
            }
            if (sample) {
                ComPtr<IMFMediaBuffer> buffer;
                BYTE* data = nullptr;
                DWORD bytes = 0;
                if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buffer)) && SUCCEEDED(buffer->Lock(&data, nullptr, &bytes))) {
                    r.fit.push(reinterpret_cast<const float*>(data), bytes / sizeof(float) / static_cast<std::size_t>(r.channels), r.kept);
                    buffer->Unlock();
                }
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                r.fit.finish(r.kept);
                r.reader.Reset();  // the file is closed as soon as everything of it was read
                r.over = true;
            }
        }
    } catch (...) {
        log("breaks off: " + cleanName(name, 160) + " (the decoder of Windows failed)");
        (void)r.reader.Detach();
        deck.ended = r.fault = true;
        return r.proved;
    }
    if (!r.proved && (deck.ended || deck.ring.ready() >= kRate / 2)) r.proved = true, suspects.fine(name);
    return true;
}
// The next piece into the deck that is free: an announcement when it is time for one, else the song the order is at.
bool Player::Inside::prepare() {
    const Station* const s = here();
    const int d = deckIn(Mixer::EMPTY);
    if (!s || d < 0) return false;
    close(d);
    if (does.announce > 0 && sinceSpoken >= does.announce && !s->spoken.empty() && spokenOrder.good()) {
        const std::size_t i = spokenOrder.next();
        sinceSpoken = 0;
        if (i != Order::kNone && load(d, true, s->spoken[i])) return ahead = true, mixer.ready(d), true;
        if (i != Order::kNone) spokenOrder.leaveOut(i), ++broken;
    }
    for (int tries = 0; tries < 5 && !stop; ++tries) {
        const std::size_t i = order.now() == Order::kNone ? order.next() : order.now();
        if (i == Order::kNone) return false;
        if (load(d, false, s->songs[i], std::exchange(goOn, 0.0))) return ++sinceSpoken, ahead = false, mixer.ready(d), true;
        order.leaveOut(i), ++broken;
    }
    return false;  // there is more to try in the next round
}
void Player::Inside::beginStation(const std::string& song, double from) {
    mixer.drop(), SetEvent(wakeSound.get());
    for (int i = 0; i < 100 && !mixer.dropped() && !stop; ++i) Sleep(5);
    close(0), close(1), ahead.reset(), moved = true;
    const Station* const s = here();
    if (!s) return;
    std::size_t first = Order::kNone;
    for (std::size_t i = 0; i < s->songs.size(); ++i) if (!song.empty() && textcore::fromWide(s->songs[i].file) == song) first = i;
    goOn = first == Order::kNone ? 0.0 : from;
    const uint64_t seed = host.seed ? host.seed : GetTickCount64() * 0x9E3779B97F4A7C15ull ^ GetCurrentProcessId();
    order.begin(s->songs.size(), does.shuffle, seed, first);
    spokenOrder.begin(s->spoken.size(), true, seed + 1);
    sinceSpoken = 0, broken = 0;
    log("a station of " + std::to_string(s->songs.size()) + " songs, " + std::to_string(s->spoken.size()) + " announcements");
}
void Player::Inside::read(const std::string& ownName, const std::filesystem::path& folder) {
    found = Scan(folder, stop).run(ownName);
    log(found.trouble.empty() ? std::to_string(found.songs) + " songs in " + std::to_string(found.stations.size()) + " stations, " + std::to_string(found.leftOut) + " left out" : "no station: " + found.trouble);
    const std::lock_guard<std::mutex> hold(lock);
    stations.clear();
    for (const Station& s : found.stations) stations.push_back(s.name);
    ++now.folders;
}
void Player::Inside::follow(const Wish& w, bool anew) {
    const Wish old = std::exchange(does, w);
    mixer.blend(w.blend), mixer.volume(w.volume);
    const bool folder = anew || w.folder != old.folder || w.ownName != old.ownName;
    std::string to = w.station, song = w.song;
    double from = w.from;
    if (folder) {
        if (here() && w.station == old.station) {  // it goes on where it was, if that is still there
            to = here()->name;
            const std::lock_guard<std::mutex> hold(lock);
            if (!now.song.empty() && !now.spoken) song = now.song, from = heardAt();
        }
        say(Doing::reading);
        read(w.ownName, w.folder);
    }
    if (folder || w.station != old.station) {
        std::size_t at = 0;
        for (std::size_t i = 0; i < found.stations.size(); ++i) if (found.stations[i].name == to) at = i;
        if (folder || at != station) station = at, beginStation(song, from);
    } else if (w.shuffle != old.shuffle) {
        const int r = deckIn(Mixer::READY);
        if (r >= 0 && deckIn(Mixer::PLAYING) >= 0 && ahead && mixer.takeBack(r)) {
            if (!*ahead) --sinceSpoken;
            ahead.reset(), close(r);
        }
        if (!ahead && moved && deckIn(Mixer::PLAYING) >= 0) order.back(), moved = false;  // back to the one that is heard
        order.shuffled(w.shuffle);
    }
}
// Was the deck that waited begun?
void Player::Inside::begun() {
    if (!ahead || deckIn(Mixer::READY) >= 0) return;
    if (!*ahead) moved = false;
    ahead.reset();
}
// BY songs on or back from the one that is heard; back after more than a few seconds is its beginning again.
void Player::Inside::skip(int by) {
    begun();
    goOn = 0.0;
    int r = deckIn(Mixer::READY);
    const int plays = deckIn(Mixer::PLAYING);
    if (by == 1 && r >= 0 && plays >= 0 && ahead && !*ahead) return mixer.hurry();
    if (r >= 0) {
        if (mixer.takeBack(r)) {
            if (ahead && !*ahead) --sinceSpoken;
            ahead.reset(), close(r);
        } else begun();
    }
    if (plays >= 0 && by == -1 && !reading[plays].spoken && mixer.deck[plays].played > 4 * static_cast<uint64_t>(kRate)) by = 0;
    if (plays >= 0 && moved) {  // first to the one that is heard; from an announcement that is one step already
        if (by > 0) --by;
        else order.back(), by += by < 0 && reading[plays].spoken;
    }
    for (int i = 0; i < std::abs(by); ++i) by > 0 ? order.next() : order.back();
    moved = true;
    if (mixer.still()) {  // a break: nothing to blend with, it begins when the break is over
        mixer.drop(), SetEvent(wakeSound.get());
        for (int i = 0; i < 100 && !mixer.dropped() && !stop; ++i) Sleep(5);
        close(0), close(1);
    }
    const int since = std::exchange(sinceSpoken, 0);  // you want a song now, no announcement
    const bool good = prepare();
    sinceSpoken += since;
    if (good && deckIn(Mixer::PLAYING) >= 0) mixer.hurry();
}
void Player::Inside::say(Doing doing, const std::string& trouble) {
    const std::lock_guard<std::mutex> hold(lock);
    now.doing = doing, now.trouble = trouble;
    now.leftOut = found.leftOut, now.broken = broken;
    const Station* const s = here();
    now.station = s ? s->name : std::string(), now.songs = s ? s->songs.size() : 0;
}
void Player::Inside::readerLoop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        std::optional<Media> windows;
        windows.emplace();
        media = &*windows;
        suspects.begin(host.marker);
        if (!media->ok()) log("this Windows has no Media Foundation: songs cannot be read (a Windows N without the Media Feature Pack)"), say(Doing::noDecoder);
        bool first = true;
        int shown = -1, owed = 0;
        uint32_t line = 0;
        ULONGLONG lookAgain = 0;
        while (!stop && media->ok()) {
            Wish w;
            bool fresh, anew;
            {
                const std::lock_guard<std::mutex> hold(lock);
                w = wish, fresh = std::exchange(wishNew, false), anew = std::exchange(again, false), owed += std::exchange(steps, 0);
            }
            if (anew) suspects.forget();
            if (fresh || anew || first) follow(w, anew || first), first = false;
            if (!here()) {  // an empty folder is looked at again every ten seconds: somebody is putting songs into it
                const ULONGLONG t = GetTickCount64();
                if (!lookAgain) lookAgain = t + 10000;
                else if (t >= lookAgain) {
                    lookAgain = 0;
                    if (!Scan(does.folder, stop).run(does.ownName).stations.empty()) read(does.ownName, does.folder), station = 0, beginStation({});
                }
                owed = 0;
            }
            begun();
            for (int d = 0; d < 2; ++d) if (open[d] && mixer.deck[d].state == Mixer::EMPTY) close(d);
            if (owed && here() && deckIn(Mixer::LEAVING) < 0 && order.good()) skip(std::clamp(std::exchange(owed, 0), -20, 20));
            const int plays = deckIn(Mixer::PLAYING);
            if (here() && order.good() && deckIn(Mixer::READY) < 0 && deckIn(Mixer::LEAVING) < 0 && !owed && (plays < 0 || mixer.deck[plays].ended)) {
                begun();
                if (!moved) order.next(), moved = true;  // the one after it
                prepare();
            }
            // what is heard, or will be when the break is over
            const int playing = deckIn(Mixer::PLAYING), d = playing >= 0 ? playing : deckIn(Mixer::READY);
            say(!here() || !order.good() ? Doing::empty : d < 0 ? Doing::reading : noDevice ? Doing::noSound : Doing::playing,
                !here() ? found.trouble : order.good() ? std::string() : std::string(kNoneWorks));
            {
                const std::lock_guard<std::mutex> hold(lock);
                if (d < 0) {
                    now.song.clear(), now.artist.clear(), now.title.clear(), now.line.clear(), now.length = 0, shown = -1;
                } else if (const std::string song = textcore::fromWide(reading[d].file); song != now.song || shown != d) {
                    const Reading& r = reading[d];
                    const Station* const s = here();
                    ++now.number, shown = d;
                    now.song = song, now.spoken = r.spoken, now.artist = r.named.artist, now.title = r.named.title, now.length = r.length, now.line.clear();
                    if (const auto every = static_cast<uint32_t>(does.announce); every && s && !s->written.empty() && !r.spoken && line++ % every == 0) now.line = s->written[(line / every) % s->written.size()];
                }
            }
            // after the title: on a busy PC this takes long enough to hear the song without it
            for (int i = 0; i < 2; ++i) {
                const int state = mixer.deck[i].state;
                if (open[i] && !mixer.deck[i].ended && (state == Mixer::PLAYING || state == Mixer::READY) && mixer.deck[i].ring.room() > 2 * kRate) pour(i, 2 * kRate);
            }
            const bool busy = playing >= 0 && !mixer.still();
            WaitForSingleObject(wakeReader.get(), owed || deckIn(Mixer::LEAVING) >= 0 ? 30 : busy ? 100 : 250);
        }
        close(0), close(1);
        media = nullptr;
    }
    if (SUCCEEDED(co)) CoUninitialize();
}

// ---- the sound card -----------------------------------------------------------------------------------------------------------------------
void Player::Inside::quietLoop() {
    std::vector<Frame> part(480);
    const ULONGLONG from = GetTickCount64();
    uint64_t done = 0;
    while (!stop) {
        mind();
        const auto due = static_cast<uint64_t>(static_cast<double>(GetTickCount64() - from) * host.pace * kRate / 1000.0);
        while (done < due && !stop) {
            mixer.render(part.data(), part.size());
            if (host.tap) host.tap(part.data(), part.size());
            done += part.size();
        }
        Sleep(5);
    }
}
void Player::Inside::soundLoop() {
    if (host.output == Output::nobody) return quietLoop();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        ComPtr<IMMDeviceEnumerator> all;
        (void)CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all));
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> out;
        std::wstring on;  // the output it plays on
        UINT32 size = 0;
        bool runs = false, told = false;
        ULONGLONG looked = 0, quietSince = 0;
        const auto standard = [&] {
            ComPtr<IMMDevice> d;
            LPWSTR id = nullptr;
            std::wstring name;
            if (all && SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eMultimedia, &d)) && SUCCEEDED(d->GetId(&id)) && id) name = id;
            CoTaskMemFree(id);
            return std::pair(d, name);
        };
        const auto end = [&] {
            if (client && runs) client->Stop();
            runs = false, out.Reset(), client.Reset(), on.clear();
        };
        const auto begin = [&] {
            const auto [device, name] = standard();
            if (!device) return false;
            if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf())))) return false;
            ComPtr<IAudioClient2> more;
            if (SUCCEEDED(client.As(&more))) {
                AudioClientProperties p{};
                p.cbSize = sizeof p, p.eCategory = AudioCategory_GameMedia;
                (void)more->SetClientProperties(&p);
            }
            WAVEFORMATEX f{};
            f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT, f.nChannels = 2, f.nSamplesPerSec = kRate, f.wBitsPerSample = 32, f.nBlockAlign = sizeof(Frame), f.nAvgBytesPerSec = kRate * sizeof(Frame);
            const HRESULT hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 2000000, 0, &f, &kSession);  // 200 ms
            if (FAILED(hr) || FAILED(client->GetBufferSize(&size)) || FAILED(client->GetService(IID_PPV_ARGS(&out)))) return end(), false;
            ComPtr<IAudioSessionControl> control;
            if (SUCCEEDED(client->GetService(IID_PPV_ARGS(&control)))) (void)control->SetDisplayName(L"VINC\x00D8 Radio", nullptr);
            on = name;
            return true;
        };
        ULONGLONG over = 0;
        while (!stop || !mixer.dropped()) {
            over = GetTickCount64();
            mind();
            if (stop && !client) break;
            const ULONGLONG t = GetTickCount64();
            if (!client) {
                if (!wants && !stop && mixer.dropped()) { WaitForSingleObject(wakeSound.get(), 500); continue; }  // no session before there is something to hear
                Frame gone[48];
                if (!mixer.dropped() && !wants) { mixer.render(gone, 48); continue; }
                if (!begin()) {
                    if (!std::exchange(told, true)) log("no output for sound; it is looked for every two seconds");
                    noDevice = true;
                    if (!mixer.dropped()) mixer.render(gone, 48);
                    WaitForSingleObject(wakeSound.get(), 2000);
                    continue;
                }
                if (std::exchange(told, false)) log("an output for sound is there again");
                noDevice = false, looked = t;
            }
            if (t - looked > 2000) {  // you plugged headphones in
                looked = t;
                if (const auto [device, name] = standard(); !device || name != on) { end(); continue; }
            }
            UINT32 waiting = 0;
            if (FAILED(client->GetCurrentPadding(&waiting))) { end(); continue; }
            bool heard = false;
            if (const UINT32 room = size - (std::min)(waiting, size)) {
                BYTE* to = nullptr;
                if (FAILED(out->GetBuffer(room, &to))) { end(); continue; }
                heard = mixer.render(reinterpret_cast<Frame*>(to), room);
                if (heard && host.tap) host.tap(reinterpret_cast<const Frame*>(to), room);
                if (FAILED(out->ReleaseBuffer(room, heard ? 0 : AUDCLNT_BUFFERFLAGS_SILENT))) { end(); continue; }
            }
            if (!runs) {
                if (FAILED(client->Start())) { end(); continue; }
                runs = true;
            }
            if (heard) quietSince = 0;
            else if (!quietSince) quietSince = t;
            if (quietSince && t - quietSince > 400 && !stop) {  // everything was heard: the output rests until there is more
                client->Stop(), client->Reset(), runs = false;
                while (!stop && mixer.dropped() && !wants) WaitForSingleObject(wakeSound.get(), 500);
                quietSince = 0;
                continue;
            }
            Sleep(40);
        }
        for (UINT32 waiting = 0; client && runs && SUCCEEDED(client->GetCurrentPadding(&waiting)) && waiting && waiting <= size && GetTickCount64() - over < 300;) Sleep(10);  // the soft end is heard, too
        end();
    }
    if (SUCCEEDED(co)) CoUninitialize();
}

// ---- from outside -------------------------------------------------------------------------------------------------------------------------
template <void (Player::Inside::*Loop)()> DWORD WINAPI Player::Inside::thread(LPVOID p) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&kSession), &self);
    {
        const std::unique_ptr<std::shared_ptr<Inside>> in(static_cast<std::shared_ptr<Inside>*>(p));
        try {
            ((**in).*Loop)();
        } catch (const std::exception& e) {
            (*in)->log(std::string("stopped: ") + e.what()), ::vhfault::guard(::vhfault::Guard::ownRadio);
            (*in)->stop = true, (*in)->wake();
        } catch (...) {
            (*in)->log("stopped by a fault"), ::vhfault::guard(::vhfault::Guard::ownRadio);
            (*in)->stop = true, (*in)->wake();
        }
        if (--(*in)->threads == 0) {
            const std::lock_guard<std::mutex> hold((*in)->lock);
            (*in)->now.doing = Doing::off;
        }
    }
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
template <void (Player::Inside::*Loop)()> bool Player::Inside::run(const std::shared_ptr<Inside>& in) {
    auto own = std::make_unique<std::shared_ptr<Inside>>(in);
    ++in->threads;
    const HANDLE t = CreateThread(nullptr, 0, &Inside::thread<Loop>, own.get(), 0, nullptr);
    if (!t) return --in->threads, false;
    (void)own.release();
    CloseHandle(t);
    return true;
}
Player::Player(Host host) : host_(std::move(host)) {}
Player::~Player() { stop(0); }
void Player::start(const Wish& w) {
    if (runs()) return wish(w);
    in_ = std::make_shared<Inside>();
    in_->host = host_;
    in_->now.doing = Doing::reading, in_->wish = w;
    if (!Inside::run<&Inside::readerLoop>(in_) || !Inside::run<&Inside::soundLoop>(in_)) in_->stop = true, in_->wake();
}
bool Player::stop(unsigned most) {
    if (!in_) return true;
    in_->mixer.drop();
    in_->stop = true, in_->wake();
    for (const ULONGLONG until = GetTickCount64() + most; in_->threads && GetTickCount64() < until;) Sleep(5);
    const bool over = !in_->threads;
    in_.reset();
    return over;
}
bool Player::runs() const { return in_ && !in_->stop; }
void Player::wish(const Wish& w) {
    if (!in_) return;
    { const std::lock_guard<std::mutex> hold(in_->lock); in_->wish = w, in_->wishNew = true; }
    SetEvent(in_->wakeReader.get());
}
void Player::aim(const Mix& m) {
    if (!in_) return;
    in_->said = GetTickCount64();
    in_->mixer.aim(m.level, m.muffle, m.run, m.fadeMs);
    if (in_->wants.exchange(m.run) != m.run) in_->wake();
}
void Player::step(int songs) {
    if (!in_ || !songs) return;
    { const std::lock_guard<std::mutex> hold(in_->lock); in_->steps += songs; }
    SetEvent(in_->wakeReader.get());
}
void Player::readAgain() {
    if (!in_) return;
    { const std::lock_guard<std::mutex> hold(in_->lock); in_->again = true; }
    SetEvent(in_->wakeReader.get());
}
std::vector<std::string> Player::stations() const {
    if (!in_) return {};
    const std::lock_guard<std::mutex> hold(in_->lock);
    return in_->stations;
}
void Player::bars(float (&out)[4]) const {
    for (int i = 0; i < 4; ++i) out[i] = in_ ? in_->mixer.bar(i) : 0.f;
}
Now Player::now() const {
    if (!in_) return {};
    Now n;
    { const std::lock_guard<std::mutex> hold(in_->lock); n = in_->now; }
    n.at = in_->heardAt();
    const Mixer& m = in_->mixer;
    n.still = m.still(), n.peak = m.peak();
    for (int i = 0; i < 4; ++i) n.bars[i] = m.bar(i);
    return n;
}

}  // namespace vinco::radio
