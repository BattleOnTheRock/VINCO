// Tries what the recorder counts and what it reads, without a window and without the game.
//   recorder-tests                 the way the picture follows, the words of the panel, the pieces of a film that somebody made up
//   recorder-tests films FOLDER    makes real films there with this PC's encoder, breaks one off, mends it, and counts what is in each
#include "desk.h"
#include "follow.h"
#include "movie.h"
#include "shelf.h"

#include <fstream>

namespace rec {
int cut(const std::vector<std::string>& words);
namespace {
int g_bad = 0;
void check(const char* what, bool ok, const std::string& more = {}) {
    std::printf("%s  %s%s%s\n", ok ? "ok  " : "FAIL", what, more.empty() ? "" : ": ", more.c_str());
    g_bad += !ok;
}
std::string text(double v) { char b[32]; std::snprintf(b, sizeof b, "%.4f", v); return b; }

void follows() {
    constexpr double kPart = 0.316;  // 9:16 out of 16:9
    constexpr int64_t kFrame = kSecond / 60;
    const auto walk = [&](Follow& f, int from, int to, auto where, double* fast = nullptr, double* jerk = nullptr) {
        double was = -1, step = 0, at = 0;
        for (int i = from; i < to; ++i) {
            const int64_t t = kSecond + i * kFrame;
            if (i % 8 == 0) { const double x = where(i / 60.), v = (where(i / 60. + 0.01) - x) / 0.01; f.sees(x, v, 1, t); }
            at = f.at(t, kPart);
            if (was >= 0) {
                if (fast) *fast = std::max(*fast, std::fabs(at - was) * 60);
                if (jerk && i > from + 1) *jerk = std::max(*jerk, std::fabs(at - was - step));
                step = at - was;
            }
            was = at;
        }
        return at;
    };
    Follow none;
    check("without a word it is the middle", none.at(kSecond, kPart) == 0.5);
    Follow f;
    check("near the middle nothing moves", walk(f, 0, 240, [](double s) { return 0.5 + 0.03 * std::sin(s * 2); }) == 0.5);
    double fast = 0, jerk = 0;
    const double at = walk(f, 240, 600, [](double) { return 0.8; }, &fast, &jerk);
    check("it goes after it and has it inside", std::fabs(at - 0.8) <= Follow::kZone * kPart + 0.001, text(at));
    check("not faster than allowed", fast <= Follow::kFast * 1.05, text(fast));
    check("softly", jerk < 0.004, text(jerk));
    double worst = 0;
    for (int i = 600; i < 1200; ++i) {
        const double x = 0.5 + 0.3 * std::cos((i - 600) / 60. * 1.2);
        const int64_t t = kSecond + i * kFrame;
        if (i % 8 == 0) f.sees(x, -0.36 * std::sin((i - 600) / 60. * 1.2), 1, t);
        worst = std::max(worst, std::fabs(f.at(t, kPart) - x));
    }
    check("what walks to and fro stays in the picture", worst < kPart / 2, text(worst));
    f.sees(0.2, 0, 2, kSecond + 1200 * kFrame);
    check("another camera: it is there at once", std::fabs(f.at(kSecond + 1200 * kFrame, kPart) - 0.2) < 1e-6);
    f.sees(-0.4, -9, 2, kSecond + 1201 * kFrame);
    double low = 1;
    for (int i = 1201; i < 1300; ++i) low = std::min(low, f.at(kSecond + i * kFrame, kPart));
    check("never over the edge", low >= kPart / 2 - 1e-9, text(low));
    double end = 0;
    for (int i = 1300; i < 1900; ++i) end = f.at(kSecond + i * kFrame, kPart);
    check("no word for some seconds: back to the middle", std::fabs(end - 0.5) < 0.001, text(end));
    double ways[2];
    for (const int fps : {30, 120}) {
        Follow g;
        g.sees(0.5, 0, 1, kSecond), g.at(kSecond, kPart), g.sees(0.75, 0, 1, kSecond);
        double x = 0;
        for (int i = 1; i <= fps * 2 / 5; ++i) x = g.at(kSecond + i * kSecond / fps, kPart);
        ways[fps == 120] = x;
    }
    check("the same way at 30 and at 120 pictures a second", std::fabs(ways[0] - ways[1]) < 0.012, text(ways[0]) + " " + text(ways[1]));
    check("a part as wide as the picture stays", Follow().at(kSecond, 1.0) == 0.5);
}

void reads(const path& folder) {
    const auto word = Word::read("VINCO take 1\nstate on\nnumber 7\nwhole 1\nheight 1440\nfps 9999999999999\nmbit -3\nname ../../con\\x:y\n");
    check("the word of the panel", word && word->state == "on" && word->number == 7 && word->in<int>("height", 240, 4320) == 1440);
    check("a number that is none counts for nothing", word && !word->in<int>("fps", 10, 120) && !word->in<int>("mbit", 0, 400) && !word->in<int>("white", 0, 9));
    check("a name leads nowhere", word && word->name == "conxy", word ? word->name : "");
    check("names Windows keeps", plainName("NUL") == "take-NUL" && plainName("com1") == "take-com1" && plainName("comet") == "comet" && plainName("..").empty());
    check("half a file is none", !Word::read("VINCO take 1\nstate on\nnumb") && !Word::read("") && !Word::read("VINCO take 1\nstate dance\n") && !Word::read(std::string(3000, 'x')));
    const auto aim = Aim::read("VINCO aim 1\non 1\nx 0.431\nv -0.10\ncut 4\n");
    check("a place", aim && aim->on && std::fabs(aim->x - 0.431) < 1e-9 && aim->v == -0.1 && aim->cut == 4);
    check("no place", !Aim::read("VINCO aim 1\non 1\nx nan\nv 0\ncut 4\n") && !Aim::read("VINCO aim 1\non 1\nx 77\nv 0\ncut 4\n") && !Aim::read("VINCO aim 1\non 1\nx 0.4") && Aim::read("VINCO aim 1\non 0\ncut 4\n"));
    const path file = folder / "small.txt";
    check("a file is written whole", put(file, "one\n") && put(file, "two\n") && textOf(file, 100) == "two\n" && !std::filesystem::exists(folder / "small.new"));
    check("one that is too large is not read", textOf(file, 3).empty() && textOf(folder / "none.txt", 9).empty() && !put(folder / "no-folder" / "a.txt", "x"));
    check("the sign of a film", Shelf::idOf(L"take-20261228-221656.mp4") == "t20261228-221656" && Shelf::idOf(L"take-1.mp4.part").empty() && Shelf::idOf(L"take-..\\a.mp4").empty());
    {
        Desk desk({file}, folder / "aim.txt");
        desk.follow(true);
        put(file, "VINCO take 1\nstate ready\nnumber 1\nwhole 1\n"), Sleep(80);
        put(file, "VINCO take 1\nstate on\nnumber 1\nwhole 1\n"), put(folder / "aim.txt", "VINCO aim 1\non 1\nx 0.2\nv 0\ncut 1\n"), Sleep(80);
        const auto said = desk.said();
        const auto place = desk.aim();
        check("the desk hears both words, in order", said.size() == 2 && said[0].word.state == "ready" && said[1].word.state == "on", std::to_string(said.size()));
        check("and the place, once", place && place->first.x == 0.2 && !desk.aim());
        desk.answer(folder / "back.txt", "here\n"), Sleep(80);
        check("and answers", textOf(folder / "back.txt", 99) == "here\n");
    }
    // Made-up pieces: each must be turned away, none may bring the program down.
    const auto tries = [&](const std::string& bytes) { std::ofstream(file, std::ios::binary | std::ios::trunc) << bytes; return whole::make(file).is; };
    const std::string moov("\0\0\0\x18moov\0\0\0\x10mvex\0\0\0\x08trex", 24);
    check("no film at all", tries("") == whole::Is::empty && tries("hello, this is no film") != whole::Is::made && tries(std::string(64, '\0')) == whole::Is::empty);
    check("a head without pictures", tries(moov) != whole::Is::made);
    check("a box larger than the file", tries(std::string("\xFF\xFF\xFF\xFFmoov\0\0\0\x08", 12)) == whole::Is::empty);
}

struct Counted { int64_t pictures = 0, sounds = 0, first = -1, last = 0; bool even = true; double length = 0; };
Counted count(const path& file) {
    Counted c;
    ComPtr<IMFSourceReader> from;
    must(MFCreateSourceReaderFromURL(file.c_str(), nullptr, &from), "cannot be opened");
    PROPVARIANT v{};
    if (SUCCEEDED(from->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &v))) c.length = static_cast<double>(v.uhVal.QuadPart) / kSecond;
    for (const bool sound : {false, true}) {
        const DWORD which = static_cast<DWORD>(sound ? MF_SOURCE_READER_FIRST_AUDIO_STREAM : MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        from->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        if (FAILED(from->SetStreamSelection(which, TRUE))) continue;
        PROPVARIANT begin{};
        begin.vt = VT_I8, from->SetCurrentPosition(GUID_NULL, begin);
        if (!sound) {  // decoded, so that each picture really is one
            ComPtr<IMFMediaType> t;
            MFCreateMediaType(&t), t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
            must(from->SetCurrentMediaType(which, nullptr, t.Get()), "cannot be decoded");
        }
        for (;;) {
            DWORD flags = 0;
            LONGLONG when = 0;
            ComPtr<IMFSample> s;
            must(from->ReadSample(which, 0, nullptr, &flags, &when, &s), "is broken");
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
            if (!s) continue;
            if (sound) { ++c.sounds; continue; }
            if (c.first < 0) c.first = when;
            else if (std::llabs(when - c.last - kSecond / 60) > 2000) c.even = false;
            c.last = when, ++c.pictures;
        }
    }
    return c;
}
std::string said(const Counted& c) { return std::to_string(c.pictures) + " pictures, " + std::to_string(c.sounds) + " pieces of sound, " + text(c.length) + " s, first at " + std::to_string(c.first); }

void draw(Device& d, Painter& p, Movie& m, int64_t n) {
    (void)d;
    p.clear(0.2f + 0.6f * static_cast<float>(n % 60) / 60, 0.3f, 0.5f), p.begin();
    const auto s = m.room(5000);
    if (!s) throw Trouble("the encoder does not go on");
    Movie::draw(p, s.Get(), static_cast<uint32_t>(n)), m.video(s.Get(), n);
    std::vector<int16_t> tone(1600);
    for (size_t i = 0; i < 800; ++i) tone[i * 2] = tone[i * 2 + 1] = static_cast<int16_t>(3000 * std::sin((n * 800 + static_cast<int64_t>(i)) * 0.0576));
    m.sound(tone.data(), 800);
}
void films(const path& folder) {
    std::filesystem::create_directories(folder);
    for (const bool hevc : {false, true}) {
        const std::string kind = hevc ? "HEVC" : "H.264";
        Device d;
        Form f;
        f.w = 1280, f.h = 720, f.hevc = hevc;
        Painter p(d, f.w, f.h);
        const path file = folder / (hevc ? "take-2.mp4" : "take-1.mp4"), part = path(file) += L".part", broken = folder / (hevc ? "take-4.mp4.part" : "take-3.mp4.part");
        for (const path& old : {file, part, broken, path(broken).replace_extension()}) std::filesystem::remove(old);
        path is;
        {
            Movie m(d, file, f);
            check((kind + ": the kind asked for").c_str(), m.form.hevc == hevc, m.hardware() ? "by the graphics card" : "by the processor");
            for (int64_t n = 0; n < 605; ++n) {
                draw(d, p, m, n);
                if (n % 60 == 59) Sleep(30);
            }
            Sleep(300);
            // As if the program died here: what is on the disk by now, and not a byte more.
            const HANDLE from = CreateFileW(part.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            check((kind + ": it can be read while it grows").c_str(), from != INVALID_HANDLE_VALUE);
            std::ofstream to(broken, std::ios::binary);
            std::vector<char> b(1 << 20);
            for (DWORD got = 0; ReadFile(from, b.data(), static_cast<DWORD>(b.size()), &got, nullptr) && got;) to.write(b.data(), got);
            CloseHandle(from);
            check((kind + ": nobody mends it while it grows").c_str(), whole::make(part).is == whole::Is::held);
            m.close(), is = m.file();
        }
        const Counted c = count(is);
        check((kind + ": has its name").c_str(), is == file && !std::filesystem::exists(part));
        check((kind + ": is an ordinary film").c_str(), whole::make(is).is == whole::Is::already);
        check((kind + ": all pictures, evenly").c_str(), c.pictures == 605 && c.even && c.first < 2000 && std::fabs(c.length - 605 / 60.) < 0.08, said(c));
        check((kind + ": and the sound").c_str(), std::llabs(c.sounds - 605 * 800 / 1024) < 5);
        std::vector<char> half;
        { std::ifstream in(broken, std::ios::binary); half.assign(std::istreambuf_iterator<char>(in), {}); }
        const whole::Found w = whole::make(broken);
        if (hevc) {
            check((kind + ": what broke off is lost, and is said to be").c_str(), w.is == whole::Is::empty);
            continue;
        }
        check((kind + ": what broke off is mended").c_str(), w.is == whole::Is::made && w.pictures > 300, std::to_string(w.pictures) + " of 605 pictures");
        const Counted m = count(broken);
        check((kind + ": and can be read").c_str(), m.pictures == static_cast<int64_t>(w.pictures) && m.even, said(m));
        // Cut anywhere, it never brings the program down, and what is mended can be read.
        int bad = 0;
        std::string saved;
        for (int i = 1; i < 12; ++i) {
            const path one = folder / "piece.mp4.part";
            { std::ofstream to(one, std::ios::binary | std::ios::trunc); to.write(half.data(), static_cast<std::streamsize>(half.size() * i / 12)); }
            const whole::Found x = whole::make(one);
            saved += " " + std::to_string(x.pictures);
            if (x.is == whole::Is::made) bad += count(one).pictures != static_cast<int64_t>(x.pictures); else bad += x.is != whole::Is::empty;
            std::filesystem::remove(one);
        }
        check((kind + ": cut short at eleven places").c_str(), !bad, "saved" + saved);
    }
    // Wider than many H.264 encoders go: then it has to be the other kind, or the processor, but a film.
    Device d;
    Form f;
    f.w = 5120, f.h = 1440;
    Painter p(d, f.w, f.h);
    const path file = folder / "take-5.mp4";
    std::filesystem::remove(file);
    Movie m(d, file, f);
    for (int64_t n = 0; n < 30; ++n) draw(d, p, m, n);
    m.close();
    check("5120 across: a film", count(m.file()).pictures == 30, std::string(m.form.hevc ? "HEVC" : "H.264") + (m.hardware() ? " by the graphics card" : " by the processor"));
}
}  // namespace
}  // namespace rec

int wmain(int count, wchar_t** words) {
    using namespace rec;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        if (count > 2 && !wcscmp(words[1], L"films")) must(MFStartup(MF_VERSION), "Media Foundation"), films(words[2]);
        else {
            const path folder = std::filesystem::temp_directory_path() / L"vinco-recorder-tests";
            std::filesystem::create_directories(folder);
            follows(), reads(folder);
            std::error_code e;
            std::filesystem::remove_all(folder, e);
        }
    } catch (const std::exception& e) { check(e.what(), false); }
    std::printf("recorder tests: %s\n", g_bad ? "FAIL" : "PASS");
    return g_bad != 0;
}
