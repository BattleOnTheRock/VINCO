// Your own radio station, everything that needs no Windows: menu/radio_core.h and menu/radio_mix.h. No sound is played.
#include <set>
#include <string>
#include <vector>

#include "../menu/radio_apps_core.h"
#include "../menu/radio_core.h"
#include "../menu/radio_mix.h"
#include "support/check.h"

using namespace vinco::radio;

static void names() {
    check("a tidy line", cleanName("  Night \t\r\n Drive  ") == "Night Drive");
    check("nothing that turns the writing round", cleanName("a\xE2\x80\xAE" "b\xE2\x80\x8F" "c\xEF\xBB\xBF") == "abc");
    check("control characters of the second kind", cleanName("a\xC2\x85" "b") == "a b");
    check("half a letter goes", cleanName("Stra\xC3") == "Stra");
    check("other alphabets stay", cleanName("\xE5\xA4\x9C \xC3\x9C") == "\xE5\xA4\x9C \xC3\x9C");
    const std::string all = cleanName(std::string(5000, 'x'));
    check("never longer than its letters", all.size() == kNameLetters);
    std::string wide;
    for (int i = 0; i < 300; ++i) wide += "\xC3\xBC";
    check("cut between letters", cleanName(wide).size() == 2 * kNameLetters);
    check("a pattern stays a word", cleanName("%s%n%d {}") == "%s%n%d {}");

    const auto is = [](const char* stem, const char* artist, const char* title) { const Named n = namedBy(stem); return n.artist == artist && n.title == title; };
    check("artist and title from the name of the file", is("Artist - A Song", "Artist", "A Song"));
    check("the number in front goes", is("03 - Artist - A Song", "Artist", "A Song") && is("03. A Song", "", "A Song") && is("12) A Song", "", "A Song"));
    check("a number that is the title stays", is("99", "", "99") && is("7 Seconds", "", "7 Seconds") && is("1984", "", "1984"));
    check("underlines are blanks", is("A_Song_live", "", "A Song live"));
    check("a file without a name", is("", "", "?") && is("\x01\x02", "", "?"));
}
static void kinds() {
    const auto of = [](std::string b) { b.resize(16, '\0'); return kindByBytes(b); };
    check("WAV", of("RIFF____WAVE") == Kind::wav);
    check("FLAC", of("fLaC") == Kind::flac);
    check("M4A", of(std::string("\0\0\0\x20", 4) + "ftypM4A ") == Kind::m4a);
    check("WMA", of("\x30\x26\xB2\x75\x8E\x66\xCF\x11") == Kind::wma);
    check("MP3 with and without a tag", of("ID3\x04") == Kind::mp3 && of("\xFF\xFB\x90\x64") == Kind::mp3);
    check("plain AAC", of("\xFF\xF1\x50\x80") == Kind::m4a);
    check("a list of web addresses is no song", of("#EXTM3U\nhttp://x") == Kind::none);
    check("nor a program, a page, an empty file", of("MZ\x90") == Kind::none && of("<html><body>") == Kind::none && kindByBytes("") == Kind::none);
    check("by name", kindByName(".MP3") == Kind::mp3 && kindByName(".m4a") == Kind::m4a && kindByName(".m3u8") == Kind::none && kindByName("") == Kind::none);
    check("name and bytes belong together", goodPair(Kind::mp3, Kind::mp3) && goodPair(Kind::m4a, Kind::mp3) && !goodPair(Kind::mp3, Kind::wma) && !goodPair(Kind::none, Kind::none));
    check("2 before 10", byName("2 b", "10 a") < 0 && byName("a10", "a9") > 0 && byName("Abc", "abd") < 0 && byName("a", "a") == 0 && byName("a", "ab") < 0 && byName("007", "7") != 0);
}
static void order() {
    Order o;
    bool once = true, twice = false;
    for (uint64_t seed = 1; seed < 40; ++seed) {
        o.begin(7, true, seed);
        std::size_t last = o.now();
        std::set<std::size_t> seen{last};
        for (int round = 0; round < 6; ++round) {
            while (seen.size() < 7) {
                const std::size_t n = o.next();
                once = once && seen.insert(n).second;
                twice = twice || n == last;
                last = n;
                if (!once) break;
            }
            seen.clear();
            if (round < 5) { const std::size_t n = o.next(); twice = twice || n == last; seen.insert(last = n); }
        }
    }
    check("shuffled: every song once in every round", once);
    check("shuffled: never the same one twice in a row", !twice);

    o.begin(5, false, 1, 3);
    check("by name: from the one it stopped at", o.now() == 3 && o.next() == 4 && o.next() == 0 && o.back() == 4 && o.back() == 3);
    o.begin(6, true, 5, 2);
    check("shuffled: also from there", o.now() == 2);
    std::vector<std::size_t> way{o.now()};
    for (int i = 0; i < 8; ++i) way.push_back(o.next());
    bool same = true;
    for (int i = 7; i >= 0; --i) same = same && o.back() == way[static_cast<std::size_t>(i)];
    check("back goes the way you came, also over the end of a round", same);
    check("at the beginning back stays", o.back() == way[0]);
    o.begin(4, true, 9);
    o.next();
    const std::size_t here = o.now();
    o.shuffled(false);
    check("another order keeps the song that runs", o.now() == here && o.next() == (here + 1) % 4);
    o.begin(3, false, 1);
    o.leaveOut(1);
    check("a broken song is passed over", o.next() == 2 && o.next() == 0 && o.good() == 2);
    o.leaveOut(0), o.leaveOut(2);
    check("nothing left", o.next() == Order::kNone && o.back() == Order::kNone && o.now() == Order::kNone);
    o.begin(0, true, 1);
    check("an empty station", o.now() == Order::kNone && o.next() == Order::kNone && o.back() == Order::kNone);
    o.begin(1, true, 1);
    check("one song comes again", o.next() == 0 && o.back() == 0);
}
static void situations() {
    Choice c;
    Moment m;
    m.where = Where::inVehicle;
    check("in a vehicle: open and whole", mixFor(m, c).run && mixFor(m, c).level == 1.f && mixFor(m, c).muffle == 0.f);
    m.talk = true;
    check("somebody talks: down", mixFor(m, c).run && mixFor(m, c).level == kTalkLevel);
    c.talk = Talk::pause;
    check("... or it waits", !mixFor(m, c).run && mixFor(m, c).level == 0.f);
    c.talk = Talk::leave;
    check("... or nothing", mixFor(m, c).level == 1.f);
    c = {}, m = {};
    for (const Where w : {Where::gone, Where::loading, Where::paused, Where::scene, Where::dead, Where::arrested}) {
        m.where = w;
        c.onFoot = true;
        check("nothing plays while the world is not yours", !mixFor(m, c).run && mixFor(m, c).level == 0.f, std::to_string(static_cast<int>(w)));
    }
    check("death takes its time", (m.where = Where::dead, mixFor(m, c).fadeMs) >= 2000);
    m.where = Where::inVehicle, m.front = false;
    check("behind another window it waits", !mixFor(m, c).run);
    c = {}, m = {};
    m.where = Where::onFoot;
    check("on foot without a vehicle: nothing", !mixFor(m, c).run);
    m.toCar = 2.f;
    const Mix close = mixFor(m, c);
    m.toCar = 10.f;
    const Mix far_ = mixFor(m, c);
    m.toCar = kEarshot;
    check("beside the vehicle: muffled, further off less, then gone", close.run && close.muffle == 1.f && close.level > far_.level && far_.level > 0.f && !mixFor(m, c).run);
    m.toCar = 2.f, c.outside = false;
    check("not outside, if you do not want it", !mixFor(m, c).run);
    c.onFoot = true;
    check("headphones: whole on foot", mixFor(m, c).level == 1.f && mixFor(m, c).muffle == 0.f);

    c = {}, m = {};
    m.where = Where::inVehicle;
    check("another program: all of its volume in a vehicle", shareFor(m, c, Follow::volume).part == 1.f && !shareFor(m, c, Follow::pause).pause);
    m.where = Where::onFoot;
    check("... none on foot", shareFor(m, c, Follow::volume).part == 0.f && !shareFor(m, c, Follow::volume).pause && shareFor(m, c, Follow::pause).pause);
    m.where = Where::paused;
    check("... little in the pause menu", shareFor(m, c, Follow::volume).part == kBreakShare);
    m.front = false;
    check("... all of it behind another window", shareFor(m, c, Follow::volume).part == 1.f && !shareFor(m, c, Follow::pause).pause);
    m.front = true;
    check("... never touched if you do not want it", shareFor(m, c, Follow::leave).part == 1.f && !shareFor(m, c, Follow::leave).pause);
}
static void borrowed() {
    std::vector<Slider> s{{"i1", "00000000000000AA", 0.73f}, {"i2", "00000000000000BB", 1.f}};
    const auto play = [&](Borrowed& b, float part, int rounds, float most = 0.1f) {
        for (int i = 0; i < rounds; ++i)
            for (const Borrowed::Set& x : b.step(s, part, most)) s[x.at].level = x.level;
    };
    Borrowed b;
    check("nothing to note while nothing is turned down", !b.prepare(s, 1.f) && !b.pending());
    check("noted before it is changed", b.prepare(s, 0.2f) && b.lines().size() == 2 && s[0].level == 0.73f);
    b.noted();
    check("noted once", !b.prepare(s, 0.2f));
    play(b, 0.2f, 1);
    check("in small steps", s[0].level < 0.73f && s[0].level > 0.6f);
    play(b, 0.2f, 20);
    check("a fifth of its own", std::fabs(s[0].level - 0.146f) < 0.005f && std::fabs(s[1].level - 0.2f) < 0.005f);
    const std::vector<std::string> file = b.lines();
    play(b, 1.f, 20);
    check("given back exactly", s[0].level == 0.73f && s[1].level == 1.f && !b.pending());

    b.prepare(s, 0.2f), b.noted(), play(b, 0.2f, 20);
    s[0].level = 0.5f;
    play(b, 0.2f, 3);
    check("what you set meanwhile stays", s[0].level == 0.5f && b.lines().size() == 1);
    play(b, 1.f, 20);
    check("... and is not put back", s[0].level == 0.5f && s[1].level == 1.f && !b.pending());

    s[0].level = 0.146f, s[1].level = 0.2f;
    Borrowed next;
    next.left(file);
    s[0].id = "new1", s[1].id = "new2";
    check("after a crash it is still known", next.pending());
    play(next, 1.f, 20);
    check("... and given back at the next start", s[0].level == 0.73f && s[1].level == 1.f && !next.pending());
    next.left(file);
    s[0].level = 0.9f, s[1].level = 1.f;
    play(next, 1.f, 20);
    check("... unless somebody has set it", s[0].level == 0.9f && !next.pending());
    next.left({"", "xx", "00000000000000AA 5 1", "00000000000000AA 0.5 0.9", "00000000000000AA nan 0"});
    check("a damaged note does nothing", !next.pending());

    s = {{"i1", "00000000000000AA", 0.6f}};
    Borrowed c;
    c.prepare(s, 0.5f), c.noted(), play(c, 0.5f, 20);
    const std::vector<Slider> before = s;
    s.clear();
    play(c, 1.f, 5);
    check("a program that has gone is waited for", c.pending() && c.lines().size() == 1);
    s = {{"i9", "00000000000000AA", before[0].level}};
    play(c, 1.f, 10);
    check("... and gets its volume when it comes again", s[0].level == 0.6f && !c.pending());
    c.prepare(s, 0.5f), c.notNoted();
    play(c, 0.5f, 5);
    check("without the note nothing is turned down", s[0].level == 0.6f && !c.pending());
}

// ---- the mixer
constexpr double kPi = 3.14159265358979323846;
static std::vector<Frame> tone(double hz, std::size_t frames, float level) {
    std::vector<Frame> t(frames);
    for (std::size_t i = 0; i < frames; ++i) t[i].l = t[i].r = level * static_cast<float>(std::sin(2 * kPi * hz * static_cast<double>(i) / kRate));
    return t;
}
static double power(const std::vector<Frame>& v, std::size_t from, std::size_t to) {
    double p = 0;
    for (std::size_t i = from; i < to; ++i) p += static_cast<double>(v[i].l) * v[i].l;
    return std::sqrt(p / static_cast<double>(to - from));
}
static double jump(const std::vector<Frame>& v) {  // the largest step from one value to the next: a click is a large one
    double most = 0;
    for (std::size_t i = 1; i < v.size(); ++i) most = std::max(most, static_cast<double>(std::fabs(v[i].l - v[i - 1].l)));
    return most;
}
static void load(Mixer& m, int d, const std::vector<Frame>& t, bool alone = false) {
    m.fill(d, alone);
    m.deck[d].ring.write(t.data(), t.size());
    m.deck[d].ended = true;
    m.ready(d);
}
static std::vector<Frame> hear(Mixer& m, std::size_t frames) {
    std::vector<Frame> out(frames);
    for (std::size_t i = 0; i < frames; i += 480) m.render(out.data() + i, std::min<std::size_t>(480, frames - i));
    return out;
}
static void mixer() {
    constexpr std::size_t kSecond = kRate;
    {
        Mixer m(6);
        m.volume(1.f), m.blend(1.f), m.aim(1.f, 0.f, true, 20);
        load(m, 0, tone(400, 3 * kSecond, 0.4f));
        load(m, 1, tone(500, 3 * kSecond, 0.4f));
        const auto out = hear(m, 6 * kSecond);
        check("the first song plays", power(out, kSecond, 2 * kSecond - 100) > 0.27);
        check("the blend is as loud as the songs", power(out, 2 * kSecond, 3 * kSecond) > 0.24 && power(out, 2 * kSecond, 3 * kSecond) < 0.33);
        check("the second one follows", power(out, 3 * kSecond + 100, 5 * kSecond - 100) > 0.27);
        check("then silence", power(out, 5 * kSecond + 10, 6 * kSecond) < 1e-6);
        check("no click anywhere", jump(out) < 0.045, std::to_string(jump(out)));
        check("both decks are free again", m.deck[0].state == Mixer::EMPTY && m.deck[1].state == Mixer::EMPTY && m.gaps() == 0);
    }
    {
        Mixer m(6);
        m.volume(1.f), m.blend(0.f), m.aim(1.f, 0.f, true, 20);
        load(m, 0, std::vector<Frame>(kSecond, Frame{0.3f, 0.3f}));
        load(m, 1, std::vector<Frame>(kSecond, Frame{0.3f, 0.3f}));
        const auto out = hear(m, 2 * kSecond);
        check("without a blend the next song follows at once", power(out, kSecond + 2000, 2 * kSecond) > 0.29);
    }
    {
        Mixer m(14);
        m.volume(1.f), m.blend(4.f), m.aim(1.f, 0.f, true, 20);
        load(m, 0, tone(400, 12 * kSecond, 0.4f));
        hear(m, kSecond);
        load(m, 1, tone(500, 12 * kSecond, 0.4f));
        hear(m, kSecond / 2);
        check("it waits for the end", m.deck[1].state == Mixer::READY && m.deck[1].played == 0);
        m.hurry();
        const auto out = hear(m, kSecond);
        check("next: over in less than a second", m.deck[0].state == Mixer::EMPTY && m.deck[1].state == Mixer::PLAYING && jump(out) < 0.05);
        load(m, 0, tone(300, kSecond, 0.4f));
        check("a song that waits can be taken back", m.takeBack(0) && m.deck[0].state == Mixer::EMPTY && !m.takeBack(1));
        m.aim(0.f, 0.f, false, 200);
        const auto end = hear(m, kSecond);
        const uint64_t at = m.deck[1].played;
        hear(m, kSecond);
        check("a break: soft, and the song stands", m.still() && jump(end) < 0.05 && power(end, kSecond / 2, kSecond) == 0.0 && m.deck[1].played == at);
        m.aim(1.f, 0.f, true, 200);
        hear(m, kSecond);
        check("... and goes on there", m.deck[1].played > at + kSecond / 2);
        m.drop();
        hear(m, kSecond / 5);
        check("everything goes", m.dropped() && m.deck[0].state == Mixer::EMPTY && m.deck[1].state == Mixer::EMPTY);
    }
    {
        Mixer m(6);
        m.volume(1.f), m.blend(0.f), m.aim(1.f, 0.f, true, 20);
        load(m, 0, tone(4000, 2 * kSecond, 0.4f));
        const double open = power(hear(m, kSecond), kSecond / 2, kSecond);
        m.aim(1.f, 1.f, true, 20);
        const double shut = power(hear(m, kSecond), kSecond / 2, kSecond - 100);
        load(m, 1, tone(120, 2 * kSecond, 0.4f));
        const double bass = power(hear(m, kSecond), kSecond / 2, kSecond);
        check("through the door: the high notes go, the bass stays", shut < open * 0.05 && bass > open * 0.8, std::to_string(shut / open) + " " + std::to_string(bass / open));
    }
    {
        Mixer m(6);
        m.volume(1.f), m.blend(2.f), m.aim(1.f, 0.f, true, 20);
        load(m, 0, std::vector<Frame>(2 * kSecond, Frame{1.f, 1.f}));
        load(m, 1, std::vector<Frame>(2 * kSecond, Frame{1.f, 1.f}));
        float most = 0;
        for (const Frame& f : hear(m, 3 * kSecond)) most = std::max(most, f.l);
        check("two loud songs at once stay in the range", most <= 1.f && most > 0.8f);
        Mixer late(6);
        late.volume(1.f), late.aim(1.f, 0.f, true, 20);
        late.fill(0, false);
        const auto t = tone(400, kSecond, 0.4f);
        late.deck[0].ring.write(t.data(), t.size()), late.ready(0);
        hear(late, 2 * kSecond);
        check("a file that comes too late leaves one gap", late.gaps() == 1 && late.deck[0].state == Mixer::PLAYING);
        late.deck[0].ring.write(t.data(), t.size());
        check("... and goes on", power(hear(late, kSecond), 0, kSecond) > 0.25);
    }
    check("volume by ear", earVolume(0) == 0.f && earVolume(100) == 1.f && earVolume(50) == 0.25f && earVolume(900) == 1.f);
}
static void resampler() {
    for (const int rate : {8000, 22050, 44100, 48000, 96000, 192000}) {
        Resampler r;
        r.begin(rate, 2);
        std::vector<float> in;
        for (int i = 0; i < rate; ++i) { const float v = 0.5f * static_cast<float>(std::sin(2 * kPi * 1000.0 * i / rate)); in.push_back(v), in.push_back(-v); }
        std::vector<Frame> out;
        for (std::size_t i = 0; i < static_cast<std::size_t>(rate); i += 777) r.push(in.data() + 2 * i, std::min<std::size_t>(777, static_cast<std::size_t>(rate) - i), out);
        r.finish(out);
        double wrong = 0, right = 0;
        for (std::size_t i = 4000; i + 4000 < out.size(); ++i) {
            const double want = 0.5 * std::sin(2 * kPi * 1000.0 * static_cast<double>(i) / kRate);
            wrong += (out[i].l - want) * (out[i].l - want), right += want * want;
            if (out[i].r != -out[i].l) wrong += 1;
        }
        const double db = 10 * std::log10(right / std::max(1e-30, wrong));
        check("the rate " + std::to_string(rate) + " stays a clean tone", db > 70 && std::llabs(static_cast<long long>(out.size()) - kRate) < 40, std::to_string(db) + " dB, " + std::to_string(out.size()));
    }
    Resampler r;
    r.begin(96000, 1);
    std::vector<float> high;
    for (int i = 0; i < 96000; ++i) high.push_back(0.5f * static_cast<float>(std::sin(2 * kPi * 35000.0 * i / 96000)));
    std::vector<Frame> out;
    r.push(high.data(), high.size(), out);
    check("what is too high to be heard does not come back as another tone", power(out, 2000, out.size() - 2000) < 0.001);
    r.begin(48000, 6);
    const float six[] = {0.1f, 0.2f, 0.3f, 1.f, 0.1f, 0.1f};
    out.clear(), r.push(six, 1, out);
    check("six channels become two", out.size() == 1 && out[0].l > 0.1f && out[0].l < 0.4f && out[0].r > out[0].l);
    const float odd[] = {NAN, INFINITY};
    r.begin(48000, 2), out.clear(), r.push(odd, 1, out);
    check("a number that is none is silence", out[0].l == 0.f && out[0].r == 0.f);
}
static void card() {
    Card c;
    c.look("", 1000);
    check("no card without a song", !c.up(1000));
    c.look("a", 2000);
    check("it comes with the song and goes", c.up(2001) && c.up(2000 + kCardMs - 1) && !c.up(2000 + kCardMs));
    c.look("a", 60000);
    check("the same song brings nothing", !c.up(60000));
    c.again(61000);
    check("asked for", c.up(61001));
    check("the clock", clockText(0) == "0:00" && clockText(61.9) == "1:01" && clockText(3661) == "1:01:01" && clockText(-1).empty() && clockText(NAN).empty());
}
// ---- a stand-in for Windows with its programs and its volume mixer
struct Pc : System {
    std::vector<App> all;
    std::vector<Slider> mixer;
    std::vector<std::string> file;  // the note on the disk
    std::vector<std::string> did;
    bool there = true, disk = true, unsafe = false;
    int asked = 0;
    bool apps(std::vector<App>& out) override { return ++asked, out = all, there; }
    void song(const std::string& id, std::string& artist, std::string& title) override { artist = "Artist\x01\n", title = "Song of " + id; }
    bool press(const std::string& id, Press what) override {
        did.push_back(id + (what == Press::play ? " play" : what == Press::pause ? " pause" : what == Press::next ? " next" : " back"));
        for (App& a : all) if (a.id == id && (what == Press::play || what == Press::pause)) a.plays = what == Press::play;
        return true;
    }
    std::vector<Slider> sliders(const std::string& id) override {
        std::vector<Slider> out = mixer;
        for (Slider& s : out) s.mine = !id.empty() && s.name == id;
        return out;
    }
    void set(std::size_t i, float level) override {
        bool noted = false;
        for (const std::string& l : file) noted = noted || l.rfind(mixer[i].name + " ", 0) == 0;
        if (!noted) unsafe = true;  // turned down without a note: a crash now would leave it so
        mixer[i].level = level;
    }
    bool note(const std::vector<std::string>& lines) override { return disk && (file = lines, true); }
    float of(const char* name) const { for (const Slider& s : mixer) if (s.name == name) return s.level; return -1.f; }
};
static void watcher() {
    const App music{"music", "Music", true, true, true, true, false}, web{"web", "Browser", true, true, false, true, true};
    const auto pc = [&](Pc& p) { p.all = {music, web}, p.mixer = {{"1", "music", 0.73f, true}, {"2", "web", 1.f, true}, {"3", "other", 0.5f, true}}; };
    uint64_t t = 1000;
    const auto run = [&t](Watcher& w, const AppsWish& a, int ms) { for (const uint64_t end = t + ms; t < end;) t += w.round(a, t); };
    {
        Pc p;
        pc(p);
        Watcher w(p);
        AppsWish a;
        run(w, a, 3000);
        check("without a choice: the one Windows takes for the current one", w.now.answers && w.now.id == "web" && w.now.apps.size() == 2);
        a.id = "music";
        run(w, a, 1500);
        check("the chosen one, its title cleaned", w.now.name == "Music" && w.now.title == "Song of music" && w.now.artist == "Artist" && w.now.plays);
        check("as long as nothing is turned down nothing is noted or pressed", p.file.empty() && p.did.empty() && p.of("music") == 0.73f);
        a.share.part = 0.2f;
        run(w, a, 3000);
        check("turned down to its share, the others untouched", std::fabs(p.of("music") - 0.146f) < 0.005f && p.of("web") == 1.f && p.of("other") == 0.5f);
        check("noted before the first change", !p.unsafe && p.file.size() == 1);
        a.share.part = 1.f;
        run(w, a, 3000);
        check("given back exactly, and the note goes", p.of("music") == 0.73f && p.file.empty() && w.done());
        a.share.part = 0.f;
        run(w, a, 3000);
        check("down to nothing", p.of("music") == 0.f);
        a.id = "web";
        run(w, a, 3000);
        check("another program: the first one is itself again", p.of("music") == 0.73f && p.of("web") == 0.f);
        a.on = false;
        run(w, a, 3000);
        check("switched off: everything as it was", p.of("music") == 0.73f && p.of("web") == 1.f && p.of("other") == 0.5f && p.file.empty() && w.done());
    }
    {
        Pc p;
        pc(p);
        Watcher w(p);
        AppsWish a;
        a.id = "music", a.share.part = 0.2f;
        run(w, a, 3000);
        p.mixer[0].level = 0.6f;  // you move it yourself
        run(w, a, 2500);
        check("your own hand wins", p.of("music") == 0.6f);
        a.on = false;
        run(w, a, 2500);
        check("and it is not put back over yours", p.of("music") == 0.6f && w.done());
    }
    {
        Pc p;
        pc(p), p.disk = false;
        Watcher w(p);
        AppsWish a;
        a.id = "music", a.share.part = 0.f;
        run(w, a, 3000);
        check("no note on the disk: nothing is turned down", p.of("music") == 0.73f);
    }
    std::vector<std::string> left;
    {
        Pc p;
        pc(p);
        Watcher w(p);
        AppsWish a;
        a.id = "music", a.share.part = 0.2f;
        run(w, a, 3000);
        left = p.file;  // the game ends here, the program goes on
        Watcher next(p, left);
        a = {}, a.on = false;
        check("after a crash there is something to give back", !next.done());
        run(next, a, 3000);
        check("the next start gives it back exactly", p.of("music") == 0.73f && p.file.empty() && next.done());
    }
    {
        Pc p;
        pc(p), p.mixer.erase(p.mixer.begin()), p.file = left;
        Watcher w(p, left);
        AppsWish a;
        a.on = false;
        run(w, a, 3000);
        check("the program is not there: the note stays", !w.done() && p.file == left);
        p.mixer.push_back({"9", "music", 0.146f, true});
        run(w, a, 3000);
        check("it comes back: its volume too", p.of("music") == 0.73f && w.done());
    }
    {
        Pc p;
        pc(p);
        Watcher w(p);
        AppsWish a;
        a.id = "music";
        run(w, a, 1500);
        w.press(Press::next), w.press(Press::back), w.toggle();
        run(w, a, 500);
        check("the keys reach the chosen program only", p.did == std::vector<std::string>{"music pause", "music next", "music back"} && !w.now.plays, p.did.empty() ? "nothing" : p.did.back());
        p.did.clear(), w.toggle();
        run(w, a, 1500);
        a.share.pause = true;
        run(w, a, 2500);
        check("a break pauses it once", p.did == std::vector<std::string>{"music play", "music pause"} && w.now.waits);
        a.share.pause = false;
        run(w, a, 1500);
        check("and it goes on afterwards", p.did.size() == 3 && p.did.back() == "music play" && !w.now.waits);
        w.toggle();
        run(w, a, 1500);
        p.did.clear(), a.share.pause = true;
        run(w, a, 2000);
        a.share.pause = false;
        run(w, a, 2000);
        check("what you paused stays paused after a break", p.did.empty() && !w.now.plays);
        p.all[0].plays = true, a.share.pause = true;
        run(w, a, 2000);
        p.all[0].plays = true, p.did.clear();  // you start it again in the middle of the break
        run(w, a, 6000);
        a.share.pause = false;
        run(w, a, 2000);
        check("who starts it again in a break keeps it", p.did.empty() && w.now.plays);
        a.share.pause = true;
        run(w, a, 2000);
        a.on = false;
        run(w, a, 2000);
        check("switched off in a break: it plays again", w.now.plays && w.done());
    }
    {
        Pc p;
        p.there = false;
        Watcher w(p);
        AppsWish a;
        a.share.part = 0.f;
        run(w, a, 2000);
        check("Windows does not answer: nothing happens", !w.now.answers && w.now.apps.empty() && p.did.empty() && !p.unsafe);
        const int before = p.asked;
        run(w, a, 10000);
        check("and it is asked once a second at most", p.asked - before <= 11, std::to_string(p.asked - before));
        p.there = true;
        for (int i = 0; i < 60; ++i) p.all.push_back({"p" + std::to_string(i), "P", false, false, false, false, false});
        run(w, a, 2000);
        check("a list without end is cut", w.now.apps.size() == 20);
    }
}
static void places() {
    Places p;
    check("nothing yet", !p.of("Night") && p.text().empty());
    check("a new song is worth writing, a later second of it is not", p.put("Night", "Night\\a.wav", 3.0) && !p.put("Night", "Night\\a.wav", 93.7) && p.put("Day", "Day\\x y=1.mp3", 12.0) && p.put("Night", "Night\\b.wav", 0.4));
    check("each station its own", p.of("Night") && p.of("Night")->song == "Night\\b.wav" && p.of("Day") && p.of("Day")->at == 12.0 && p.size() == 2);
    Places q;
    std::string text = p.text();
    for (std::size_t from = 0, end; (end = text.find('\n', from)) != std::string::npos; from = end + 1) check("written and read back", text.compare(from, 6, "place=") == 0 && q.read(std::string_view(text).substr(from + 6, end - from - 6)));
    check("the same afterwards", q.text() == text && q.of("Day")->song == "Day\\x y=1.mp3", q.text());
    for (const char* bad : {"", "|", "||", "5|a.wav", "x|a|b", "-3|a|b", "5||b", "5|a|", "1234567|a|b", "1e3|a|b"}) check(std::string("not taken: ") + bad, !q.read(bad) && q.size() == 2);
    check("never what cannot be written", !q.put("", "a", 1) && !q.put("s", "", 1) && !q.put("a|b", "c", 1) && !q.put("a", "b|c", 1) && !q.put("a", std::string(601, 'x'), 1));
    check("nonsense of a clock is the beginning", q.put("N", "n", std::nan("")) && q.of("N")->at == 0.0);
    for (int i = 0; i < 100; ++i) q.put("s" + std::to_string(i), "a", 1);
    check("a list with an end: the newest stay", q.size() == Places::kMost && q.of("s99") && !q.of("Day"));
    check("where it goes on", goOnAt(93, 200) == 93 && goOnAt(1, 200) == 0 && goOnAt(191, 200) == 0 && goOnAt(500, 200) == 0 && goOnAt(93, 0) == 0);
}
int main() {
    places(), names(), kinds(), order(), situations(), borrowed(), mixer(), resampler(), card(), watcher();
    return vtest::finish("radiotest");
}
