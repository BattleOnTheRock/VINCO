// Your own radio station on this Windows: menu/features/radio_play.cpp reads and mixes real files, and what plays on this PC is looked at.
// The songs are tones the test makes itself, WAV by hand and the others only if Windows can write them. Nothing is to be heard: the tones
// go to nobody, except for one short run through the real output with tones 80 dB below full. No player on this PC is touched, and no name
// or title of one is written anywhere.
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#undef small

#include <atomic>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <vector>

#include "../menu/features/radio_apps.h"
#include "../menu/features/radio_play.h"
#include "../menu/radio_files.h"
#include "../menu/radio_mix.h"
#include "support/check.h"
#include "support/temp_folder.h"

#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

using namespace vinco::radio;
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
using vtest::TempFolder;
constexpr double kPi = 3.14159265358979323846;

static std::string wav(double hertz, double seconds, int rate = 48000, int channels = 1, double level = 0.25) {
    std::string b;
    const auto put = [&b](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) b += static_cast<char>(v >> (8 * i)); };
    const auto n = static_cast<uint32_t>(seconds * rate), size = n * static_cast<uint32_t>(channels) * 2;
    b += "RIFF", put(36 + size, 4), b += "WAVEfmt ", put(16, 4), put(1, 2), put(static_cast<uint32_t>(channels), 2), put(static_cast<uint32_t>(rate), 4), put(static_cast<uint32_t>(rate * channels * 2), 4);
    put(static_cast<uint32_t>(channels * 2), 2), put(16, 2), b += "data", put(size, 4);
    for (uint32_t i = 0; i < n; ++i)
        for (int c = 0; c < channels; ++c) put(static_cast<uint32_t>(static_cast<int>(std::lround(32767 * level * std::sin(2 * kPi * hertz * i / rate)))) & 0xFFFF, 2);
    return b;
}
static void put(const fs::path& p, const std::string& bytes) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}
// Written by Windows itself, where it has the encoder. False: it has none.
static bool encode(const fs::path& to, const GUID& kind, const GUID& container, double hertz, double seconds) {
    constexpr int rate = 44100;
    ComPtr<IMFAttributes> a;
    ComPtr<IMFSinkWriter> w;
    ComPtr<IMFMediaType> out, in;
    ComPtr<IMFCollection> kinds;
    if (FAILED(MFTranscodeGetAudioOutputAvailableTypes(kind, MFT_ENUM_FLAG_ALL, nullptr, &kinds))) return false;
    DWORD count = 0;
    kinds->GetElementCount(&count);
    for (DWORD i = 0; i < count && !out; ++i) {
        ComPtr<IUnknown> u;
        ComPtr<IMFMediaType> t;
        UINT32 r = 0, c = 0;
        if (SUCCEEDED(kinds->GetElement(i, &u)) && SUCCEEDED(u.As(&t)) && SUCCEEDED(t->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &r)) && SUCCEEDED(t->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &c)) && r == rate && c == 2) out = t;
    }
    if (!out) return false;
    MFCreateAttributes(&a, 1);
    a->SetGUID(MF_TRANSCODE_CONTAINERTYPE, container);
    if (FAILED(MFCreateSinkWriterFromURL(to.c_str(), nullptr, a.Get(), &w))) return false;
    DWORD stream = 0;
    MFCreateMediaType(&in);
    in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16), in->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate), in->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
    in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4), in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * 4), in->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
    if (FAILED(w->AddStream(out.Get(), &stream)) || FAILED(w->SetInputMediaType(stream, in.Get(), nullptr)) || FAILED(w->BeginWriting())) return false;
    const std::string pcm = wav(hertz, seconds, rate, 2).substr(44);
    for (std::size_t at = 0; at < pcm.size(); at += rate * 4) {
        const auto n = static_cast<DWORD>(std::min<std::size_t>(rate * 4, pcm.size() - at));
        ComPtr<IMFMediaBuffer> b;
        ComPtr<IMFSample> s;
        BYTE* p = nullptr;
        if (FAILED(MFCreateMemoryBuffer(n, &b)) || FAILED(b->Lock(&p, nullptr, nullptr))) return false;
        std::memcpy(p, pcm.data() + at, n);
        b->Unlock(), b->SetCurrentLength(n);
        MFCreateSample(&s), s->AddBuffer(b.Get());
        s->SetSampleTime(static_cast<LONGLONG>(at / 4) * 10000000 / rate), s->SetSampleDuration(static_cast<LONGLONG>(n / 4) * 10000000 / rate);
        if (FAILED(w->WriteSample(stream, s.Get()))) return false;
    }
    return SUCCEEDED(w->Finalize());
}

// What goes out, second by second: how loud, and which tone.
static std::mutex g_lock;
static std::vector<Frame> g_out;
static std::vector<std::string> g_log;
static void tap(const Frame* f, std::size_t n) { const std::lock_guard<std::mutex> l(g_lock); if (g_out.size() < 48000 * 600) g_out.insert(g_out.end(), f, f + n); }
static void toLog(const std::string& s) { const std::lock_guard<std::mutex> l(g_lock); g_log.push_back(s); }
static bool logged(const char* what) { const std::lock_guard<std::mutex> l(g_lock); for (const auto& s : g_log) if (s.find(what) != std::string::npos) return true; return false; }
static std::string allLogged() { const std::lock_guard<std::mutex> l(g_lock); std::string all; for (const auto& x : g_log) all += x + " | "; return all; }
static void fresh() { const std::lock_guard<std::mutex> l(g_lock); g_out.clear(), g_log.clear(); }
static bool heard(double hertz, double least = 0.02) {  // in the last tenth of a second
    const std::lock_guard<std::mutex> l(g_lock);
    if (g_out.size() < 4800) return false;
    double s = 0, c = 0;
    for (std::size_t i = g_out.size() - 4800; i < g_out.size(); ++i) s += g_out[i].l * std::sin(2 * kPi * hertz * static_cast<double>(i) / kRate), c += g_out[i].l * std::cos(2 * kPi * hertz * static_cast<double>(i) / kRate);
    return std::sqrt(s * s + c * c) / 2400 > least;
}
static bool until(const std::function<bool()>& f, unsigned ms = 6000) {
    for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(5)) if (f()) return true;
    return f();
}
static Mix loud(bool run = true) { Mix m; m.level = run ? 1.f : 0.f, m.run = run, m.fadeMs = 20; return m; }
static Player::Host host(const fs::path& marker, float pace = 1.f) {
    Player::Host h;
    h.log = toLog, h.tap = tap, h.output = Player::Output::nobody, h.marker = marker, h.pace = pace, h.seed = 7;
    return h;
}
static Wish wish(const fs::path& folder) { Wish w; w.folder = folder, w.ownName = "Mine", w.shuffle = false, w.blend = 0.f, w.volume = 1.f; return w; }
static bool deletable(const fs::path& p) { std::error_code ec; const fs::path to = p.parent_path() / L"moved.tmp"; fs::rename(p, to, ec); if (ec) return false; fs::rename(to, p, ec); return !ec; }

static void folders() {
    const TempFolder t("radio-folders");
    const fs::path r = t.path() / "radio";
    std::atomic<bool> stop{false};
    check("no folder", Scan(r, stop).run("Mine").trouble == kNoFolder && Scan({}, stop).run("Mine").trouble == kNoFolder);
    fs::create_directories(r);
    check("an empty one", Scan(r, stop).run("Mine").trouble == kNoSongs);
    check("a drive in the network is none of this computer", !onThisComputer(LR"(\\server\music)") && !onThisComputer(L"music") && onThisComputer(r));
    const std::string s = wav(440, 0.1);
    put(r / "10 b.wav", s), put(r / "2 a.wav", s), put(r / "note.txt", "x"), put(r / "Night" / "one.wav", s), put(r / "Night" / "deep" / "er" / "two.mp3", s), put(r / "Empty" / "x.txt", "x");
    put(r / "announcements" / "hello.wav", s), put(r / "announcements.txt", "Good morning\n\n# a note\nStay tuned %s\n"), put(r / "Night" / "ansagen" / "gute nacht.wav", s);
    const Found f = Scan(r, stop).run("Mine");
    check("a station for the songs beside, one for each folder", f.stations.size() == 2 && f.stations[0].name == "Mine" && f.stations[1].name == "Night" && f.songs == 4, std::to_string(f.stations.size()));
    check("by name as a person sorts", f.stations[0].songs.size() == 2 && f.stations[0].songs[0].file == L"2 a.wav");
    check("folders below belong to it", f.stations[1].songs.size() == 2);
    check("announcements: its own, else those for all", f.stations[0].spoken.size() == 1 && f.stations[1].spoken.size() == 1 && f.stations[1].spoken[0].file.find(L"gute nacht") != std::wstring::npos && f.stations[1].written.size() >= 2);
    check("a WAV that calls itself MP3 is refused", refused(r, L"Night\\deep\\er\\two.mp3") != nullptr && refused(r, L"2 a.wav") == nullptr);
    put(t.path() / "outside.wav", s);
    check("nothing outside the folder", refused(r, L"..\\outside.wav") != nullptr && refused(r, (t.path() / "outside.wav").native()) != nullptr);
    if (CreateSymbolicLinkW((r / "link.wav").c_str(), (t.path() / "outside.wav").c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        check("a link to a file outside is left out", Scan(r, stop).run("Mine").songs == 4 && refused(r, L"link.wav") != nullptr);
    } else std::puts("not run: a link to a file outside (this PC makes no links without rights)");  // no check: what was not tried has not passed
}
static void plays() {
    const TempFolder t("radio-plays");
    const fs::path r = t.path() / "radio", marker = t.path() / "marker.txt";
    put(r / "1 - The Tones - Low.wav", wav(300, 3)), put(r / "2 - The Tones - Middle.wav", wav(600, 3, 44100, 2)), put(r / "3 - The Tones - High.wav", wav(1200, 3, 22050));
    put(r / "4 broken.wav", std::string("RIFF\xff\xff\xff\x7fWAVEfmt \x10\0\0\0\xff\xff\xff\xff", 28) + std::string(300, '\x7f')), put(r / "5 no sound.mp3", "#EXTM3U\nhttp://example.invalid/x.mp3\n"), put(r / "6 empty.flac", "");
    fresh();
    Player p(host(marker));
    check("not started: nothing", !p.runs() && p.now().doing == Doing::off && p.stations().empty() && p.stop(0));
    p.start(wish(r)), p.aim(loud());
    check("the first tone is heard", until([] { return heard(300); }));
    Now n = p.now();
    check("what plays is told", n.doing == Doing::playing && n.station == "Mine" && n.artist == "The Tones" && n.title == "Low" && n.songs == 6 && std::fabs(n.length - 3) < 0.1 && !n.still, n.artist + "/" + n.title + " " + std::to_string(n.length));
    p.step(1);
    check("next", until([&] { return heard(600) && !heard(300) && p.now().title == "Middle"; }), [&] { return p.now().title; });
    p.step(1);
    check("next again", until([] { return heard(1200); }));
    p.step(-1);
    check("back in its first seconds: the one before", until([&] { return heard(600) && p.now().title == "Middle"; }), [&] { return p.now().title; });  // the title is up to 0.1 s behind the sound
    p.aim(loud(false));
    check("a pause is silent", until([&] { return p.now().still && !heard(600, 0.001); }));
    const double at = p.now().at;
    Sleep(300);
    check("and holds the place", p.now().at == at && at > 0, std::to_string(at));
    p.aim(loud());
    check("and goes on there", until([] { return heard(600); }) && p.now().at >= at && p.now().at < at + 2);
    p.step(1);
    until([] { return heard(1200); });
    check("the songs that cannot be played are skipped, then it begins anew", until([] { return heard(300); }, 9000), p.now().title);
    check("they are named in the log with the reason", logged("left out: 4 broken") && logged("left out: 5 no sound") && logged("left out: 6 empty"));
    check("nobody asked the network", !logged("example.invalid"));
    Wish w = wish(r);
    w.volume = 0.1f;
    p.wish(w);
    check("quieter at once", until([] { return heard(300, 0.005) && !heard(300, 0.1); }));
    check("off is quick", p.stop(1500) && !p.runs());
    check("every file is closed", deletable(r / "1 - The Tones - Low.wav") && deletable(r / "2 - The Tones - Middle.wav") && deletable(r / "4 broken.wav"));
    check("nothing suspicious stays noted", !fs::exists(marker), [&] { std::string all; textcore::Lines l(marker); for (std::string_view x; l.next(x);) all += std::string(x) + " / "; return all; });
}
static void stations() {
    const TempFolder t("radio-stations");
    const fs::path r = t.path() / "radio", marker = t.path() / "marker.txt";
    put(r / "Day" / "a.wav", wav(300, 30)), put(r / "Night" / "b.wav", wav(700, 1.2)), put(r / "Night" / "c.wav", wav(1100, 1.2)), put(r / "Night" / "announcements" / "Hello there.wav", wav(2000, 0.8));
    fresh();
    Player p(host(marker));
    Wish w = wish(r);
    w.station = "Night", w.song = "Night\\c.wav", w.announce = 1;
    p.start(w), p.aim(loud());
    check("the station and the song of the last time", until([&] { return heard(1100) && p.now().station == "Night"; }));
    check("the stations", p.stations() == std::vector<std::string>{"Day", "Night"});
    check("an announcement after the song", until([&] { return heard(2000) && p.now().spoken && p.now().title == "Hello there"; }), [&] { return p.now().title; });
    check("then the next song", until([&] { return heard(700) && !p.now().spoken; }));
    w.station = "Day";
    p.wish(w);
    check("another station", until([&] { return heard(300) && !heard(700) && p.now().station == "Day"; }));
    put(r / "Third" / "d.wav", wav(1700, 3));
    p.readAgain();
    check("read again: the new folder is there, the station stays", until([&] { return p.stations().size() == 3; }) && until([&] { return p.now().station == "Day" && heard(300); }));
    w.station = "Third", w.blend = 0.5f;
    p.wish(w);
    check("and can be chosen", until([] { return heard(1700); }));
    p.stop(1500);
    fresh();
    put(t.path() / "gone" / "x.txt", "x");
    w = wish(t.path() / "gone");
    p.start(w), p.aim(loud());
    check("a folder without songs says so", until([&] { return p.now().doing == Doing::empty; }) && p.now().trouble == kNoSongs);
    w.folder = r, w.station = "Night";
    p.wish(w);
    check("a better folder and it plays", until([] { return heard(700) || heard(1100); }));
    p.stop(1500);
}
static void goesOn() {  // where a station was left
    const TempFolder t("radio-goes-on");
    const fs::path r = t.path() / "radio";
    // each second of the long one has a tone of its own: what is heard says where it is
    std::string all = wav(0, 60);
    for (int s = 0; s < 60; ++s) {
        const std::string part = wav(300 + 50 * s, 1).substr(44);
        std::copy(part.begin(), part.end(), all.begin() + 44 + static_cast<std::ptrdiff_t>(s) * static_cast<std::ptrdiff_t>(part.size()));
    }
    put(r / "Day" / "a.wav", wav(200, 60)), put(r / "Day" / "b.wav", all), put(r / "Night" / "c.wav", wav(250, 60));
    const auto hz = [](int second) { return 300.0 + 50.0 * second; };
    fresh();
    Player p(host({}));
    Wish w = wish(r);
    w.station = "Day", w.song = "Day\\b.wav", w.from = 30;
    p.start(w), p.aim(loud(false));
    check("before a sound it says where it will go on", until([&] { return p.now().song == "Day\\b.wav" && std::fabs(p.now().at - 30) < 0.01; }), [&] { return std::to_string(p.now().at); });
    p.aim(loud());
    check("the song goes on at its second", until([&] { return heard(hz(30)) || heard(hz(31)); }, 1900) && p.now().at >= 30 && p.now().at < 32.5, [&] { return std::to_string(p.now().at); });
    p.readAgain();
    Sleep(300);
    check("the folder read again: it goes on, too", until([&] { return p.now().doing == Doing::playing && !p.now().still && p.now().at > 30.2 && p.now().song == "Day\\b.wav"; }) && p.now().at < 40, [&] { return std::to_string(p.now().at); });
    w.station = "Night", w.song.clear(), w.from = 0;
    p.wish(w);
    check("another station begins at the front", until([&] { return heard(250) && p.now().station == "Night"; }) && p.now().at < 3);
    w.station = "Day", w.song = "Day\\b.wav", w.from = 45;
    p.wish(w);
    check("and back: at the second it was left", until([&] { return heard(hz(45)) || heard(hz(46)); }) && p.now().at >= 45 && p.now().at < 48, [&] { return std::to_string(p.now().at); });
    p.step(-1);
    check("back: the beginning of the song", until([&] { return heard(hz(0)) || heard(hz(1)); }) && p.now().at < 3, [&] { return std::to_string(p.now().at); });
    p.step(1);
    check("the next one begins at the front", until([&] { return heard(200); }) && p.now().at < 3, [&] { return std::to_string(p.now().at); });
    p.stop(1500);
    fresh();
    w.from = 55;
    p.start(w), p.aim(loud());
    check("next to nothing left: from the beginning", until([&] { return heard(hz(0)) || heard(hz(1)); }));
    p.stop(1500);
    fresh();
    w.song = "Day\\gone.wav", w.from = 30;
    p.start(w), p.aim(loud());
    check("the song is not there any more: another one, from its beginning", until([&] { return heard(200) || heard(hz(0)) || heard(hz(1)); }) && p.now().at < 3);
    p.stop(1500);
}
static void suspects() {  // a song that ended the game while it was opened
    const TempFolder t("radio-suspects");
    const fs::path r = t.path() / "radio", marker = t.path() / "marker.txt";
    put(r / "a.wav", wav(300, 5)), put(r / "b.wav", wav(700, 5));
    std::ofstream(marker, std::ios::binary) << "# x\n2\ta.wav\n";
    fresh();
    Player p(host(marker));
    p.start(wish(r)), p.aim(loud());
    check("a song that ended the game twice is left out", until([] { return heard(700); }) && logged("left out: a.wav"));
    p.readAgain();
    check("reading the folder again gives it another chance", until([&] { p.step(1); Sleep(200); return heard(300); }, 5000));
    p.stop(1500);
}
static void patience() {
    const TempFolder t("radio-patience");
    put(t.path() / "r" / "a.wav", wav(300, 20));
    fresh();
    Player::Host h = host({});
    h.patience = 400;
    Player p(h);
    p.start(wish(t.path() / "r"));
    check("it plays while the game talks to it", until([&] { p.aim(loud()); return heard(300); }));
    check("the game hangs: it waits", until([&] { return p.now().still; }, 2000));
    check("the game goes on: so does it", until([&] { p.aim(loud()); return heard(300) && !p.now().still; }, 2000));
    p.stop(1500);
}
static void codecs() {
    const TempFolder t("radio-codecs");
    const fs::path r = t.path() / "radio";
    fs::create_directories(r);
    struct { const wchar_t* file; const char* name; GUID kind, container; double hertz; } all[] = {
        {L"1.mp3", "MP3", MFAudioFormat_MP3, MFTranscodeContainerType_MP3, 500}, {L"2.m4a", "AAC in M4A", MFAudioFormat_AAC, MFTranscodeContainerType_MPEG4, 800},
        {L"3.wma", "WMA", MFAudioFormat_WMAudioV8, MFTranscodeContainerType_ASF, 1100}, {L"4.flac", "FLAC", MFAudioFormat_FLAC, MFTranscodeContainerType_FLAC, 1400}, {L"5.aac", "plain AAC", MFAudioFormat_AAC, MFTranscodeContainerType_ADTS, 1700}};
    for (const auto& c : all) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(r)) fs::remove(e.path(), ec);
        if (!encode(r / c.file, c.kind, c.container, c.hertz, 3)) {
            check(std::string("(Windows cannot write ") + c.name + " here: not tried)", true);
            continue;
        }
        fresh();
        Player p(host({}));
        p.start(wish(r)), p.aim(loud());
        check(std::string(c.name) + " written by Windows is played", until([&] { return heard(c.hertz) && std::fabs(p.now().length - 3) < 0.4; }), [&] { return std::to_string(p.now().length) + " s; " + allLogged(); });
        const bool over = p.stop(1500);
        check(std::string(c.name) + ": closed", over && until([&] { return deletable(r / c.file); }, 2000), over ? "still open" : "not over in time");  // a virus scanner may look at a new file for a moment
        if (!encode(r / c.file, c.kind, c.container, c.hertz, 30)) continue;
        fresh();
        Wish later = wish(r);
        later.song = fs::path(c.file).string(), later.from = 12;
        p.start(later), p.aim(loud());
        check(std::string(c.name) + ": goes on in the middle, and to its end", until([&] { return heard(c.hertz) && p.now().at > 12; }) && p.now().at < 16, [&] { return std::to_string(p.now().at) + " s; " + allLogged(); });
        p.stop(1500);
    }
}
static void realOutput() {  // 80 dB below full: nobody hears it
    const TempFolder t("radio-output");
    put(t.path() / "r" / "a.wav", wav(300, 10, 48000, 1, 0.0002)), put(t.path() / "r" / "b.wav", wav(500, 10, 48000, 1, 0.0002));
    fresh();
    Player::Host h = host({});
    h.output = Player::Output::windows;
    Player p(h);
    p.start(wish(t.path() / "r"));
    Sleep(400);
    check("before there is something to hear no output is opened", !logged("no output"));
    p.aim(loud());
    const bool plays = until([&] { return p.now().at > 0.6; }, 5000);
    if (!plays && logged("no output")) return void(std::puts("not run: playing through the real output (this PC has no output for sound just now)"));
    check("the real output takes it", plays && p.now().doing == Doing::playing, std::to_string(p.now().at));
    const double at = p.now().at;
    const ULONGLONG from = GetTickCount64();
    Sleep(1000);
    const double went = p.now().at - at, clock = static_cast<double>(GetTickCount64() - from) / 1000;
    check("at the speed of a clock", std::fabs(went - clock) < 0.25, std::to_string(went) + " in " + std::to_string(clock) + " s");
    p.aim(loud(false));
    Sleep(900);
    check("a break lets the output rest", p.now().still);
    p.aim(loud());
    check("and it comes back", until([&] { return !p.now().still && p.now().at > at + went; }, 3000));
    check("off is quick and complete", p.stop(1500));
}
static void onThisPc() {  // only looked at
    const AppsLook l = lookOnce();
    std::printf("what plays on this PC: Windows %s, %d programs, %d sliders\n", l.answers ? "answers" : "does not answer", l.apps, l.sliders);
    check("the look comes back, whatever is there", l.apps >= 0 && l.sliders >= 0);
}
int main() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
    folders(), plays(), stations(), goesOn(), suspects(), patience(), codecs(), realOutput(), onThisPc();
    MFShutdown();
    CoUninitialize();
    return vtest::finish("radioplaytest");
}
