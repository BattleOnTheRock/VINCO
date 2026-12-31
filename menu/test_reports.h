// Test reports, the pure part: what counts as consent, how long a version may send, and what the server has to answer. No game, no window, no
// file and no network in here: tests/reportstest.cpp includes this file alone. What is sent is in fault_report.h and nowhere else, the files
// and the connection are in test_reports_run.h, the menu's side in test_reports.inc, the page with the question in launch_reports.h.
//
// What is sent (since text 2): when a fault happened, a short report of fixed codes about it. No log. The format is server/test-reports/FORMAT.md.
//
// The rules, decided by the author on 2026-12-25 and 2026-12-26:
//   - Nothing is sent without a yes. A yes counts only on the PC and for the Windows account it was given on, for the text it was given to
//     (kText), and in a finished release only when it was given there.
//   - "No" is asked again at the next start. "Don't ask again" is a no that is never asked again: not after an update either, nor after a
//     changed text.
//   - The answer lies in the mod folder and once more in %temp%. The mod folder comes first. A no counts from either of the two when it is
//     the newer one, so that a yes cannot come back through a copy.
//   - Every version has 7 days from its release on in which it may send (kOpenFor). There are two locks, both closed by themselves: the one in
//     here, by the release time in release_time.h (tools/release_time.py), and the server's own, which decides. A clock that is wrong can only close this one too early.
//     What was not sent in that time never goes, not with a newer version either.
//   - A session's faults are kept for sending only when it began after the yes, and they go at a later start. Without a yes nothing is kept.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "update_check.h"  // field(): one value out of a short JSON answer

namespace vhreports {

// Where the reports go. EMPTY: nothing is ever sent, nobody is asked, no file is made and the menu has no row about it.
// It is the only place. "https://name" or "https://name/folder"; nothing but https is taken.
inline constexpr char kAddress[] = "https://vinco-test-reports.vinco-modding.workers.dev";
// The text people agree to (launch_reports.h). One up whenever it says something else about what is sent, to whom or for how long:
// then a yes to the older one no longer counts, and a preview asks anew.
inline constexpr int kText = 2;

inline constexpr size_t kBodyMost = 32u << 10;                     // more than that is never sent, and the server takes no more
inline constexpr size_t kPerStart = 5;                             // requests in one start, the rest at the next one
inline constexpr long long kOpenFor = 7 * 24 * 3600;               // seconds from the release on. The server has the same number in its own code
inline constexpr long long kWaitMost = 24 * 3600;                  // seconds: no answer of the server and no wrong clock makes a report wait longer without asking again
inline constexpr size_t kWaitingMost = 20;                         // sessions with faults that wait; the oldest goes when there are more
inline constexpr size_t kSentKept = 10;                            // requests that are kept for the player to look at

// ---- SHA-256 (FIPS 180-4) ------------------------------------------------------------------------------------------------------
inline std::string sha256(std::string_view text) {
    static constexpr uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74,
        0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
        0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e,
        0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
        0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    std::array<uint32_t, 8> h{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    const auto block = [&](const unsigned char* p) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = uint32_t{p[4 * i]} << 24 | uint32_t{p[4 * i + 1]} << 16 | uint32_t{p[4 * i + 2]} << 8 | p[4 * i + 3];
        for (int i = 16; i < 64; ++i)
            w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::array<uint32_t, 8> v = h;
        for (int i = 0; i < 64; ++i) {
            const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
            const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            v = {a + b, v[0], v[1], v[2], v[3] + a, v[4], v[5], v[6]};
        }
        for (size_t i = 0; i < 8; ++i) h[i] += v[i];
    };
    const auto* const bytes = reinterpret_cast<const unsigned char*>(text.data());
    const size_t whole = text.size() / 64 * 64, rest = text.size() - whole;
    for (size_t at = 0; at < whole; at += 64) block(bytes + at);
    unsigned char last[128] = {};
    std::copy_n(bytes + whole, rest, last);
    last[rest] = 0x80;
    const size_t end = rest < 56 ? 64 : 128;
    const uint64_t bits = uint64_t{text.size()} * 8;
    for (size_t i = 0; i < 8; ++i) last[end - 1 - i] = static_cast<unsigned char>(bits >> (8 * i));
    for (size_t at = 0; at < end; at += 64) block(last + at);
    std::string out;
    for (const uint32_t n : h) {
        char part[9];
        snprintf(part, sizeof part, "%08x", n);
        out += part;
    }
    return out;
}
inline bool hexText(std::string_view s, size_t length) {
    return s.size() == length && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// ---- the time in the name of a session's files: 2026-12-25_03-20-11, the PC's own time ---------------------------------------------
// As text the later one is the greater one. A clock that was put back makes a session look older: then its crash is not sent.
inline bool stampOk(std::string_view s) {
    if (s.size() != 19) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char want = i == 4 || i == 7 || i == 13 || i == 16 ? '-' : i == 10 ? '_' : '0';
        if (want == '0' ? s[i] < '0' || s[i] > '9' : s[i] != want) return false;
    }
    return true;
}
// "VINCOHook_2026-12-25_03-20-11.log" -> its time; "" for every other file.
inline std::string sessionOf(std::string_view file) {
    constexpr std::string_view kFront = "VINCOHook_", kEnd = ".log";
    if (file.size() != kFront.size() + 19 + kEnd.size() || file.substr(0, kFront.size()) != kFront || file.substr(file.size() - kEnd.size()) != kEnd) return {};
    const std::string_view stamp = file.substr(kFront.size(), 19);
    return stampOk(stamp) ? std::string(stamp) : std::string();
}

// ---- the seven days ----------------------------------------------------------------------------------------------------------------------
// "2026-12-25T18:00:00Z" -> seconds since 1970, or -1: written in any other way, or no such day. Always UTC, so no time zone and no summer time
// has a say in it.
inline long long utcSeconds(std::string_view s) {
    if (s.size() != 20) return -1;
    for (size_t i = 0; i < s.size(); ++i) {
        const char want = "0000-00-00T00:00:00Z"[i];
        if (want == '0' ? s[i] < '0' || s[i] > '9' : s[i] != want) return -1;
    }
    const auto two = [&s](size_t at) { return (s[at] - '0') * 10 + s[at + 1] - '0'; };
    const int year = two(0) * 100 + two(2), month = two(5), day = two(8), hour = two(11), minute = two(14), second = two(17);
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    static constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 2026 || month < 1 || month > 12 || day < 1 || day > kDays[month - 1] + (leap && month == 2) || hour > 23 || minute > 59 || second > 59) return -1;
    long long days = day - 1;
    for (int y = 1970; y < year; ++y) days += y % 4 == 0 && (y % 100 != 0 || y % 400 == 0) ? 366 : 365;
    for (int m = 1; m < month; ++m) days += kDays[m - 1] + (leap && m == 2);
    return ((days * 24 + hour) * 60 + minute) * 60 + second;
}
// What the server knows a version by: "1.0.0-preview-alpha", a finished release "1.0.0".
inline std::string versionId(const std::string& number, const std::string& stage) {
    std::string s = number + (stage.empty() ? "" : "-" + stage);
    for (char& c : s) c = c == ' ' ? '-' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    return s;
}
enum class Lock { open, noTime, clock, over, held };  // held: the file that knows about it cannot be read now. noTime: the build has no release time. clock: before the release, or before what was seen already
// NOW is this PC's clock, SEEN the latest time anybody has shown us, by this clock or the server's. A clock may be behind that by kSlack: many
// are a little slow, and a game that is started again at once after a crash must not find itself locked. The end counts from the later of the two,
// so the days do not grow by it.
inline constexpr long long kSlack = 3600;
inline Lock lockAt(const std::string& released, long long now, long long seen) {
    const long long from = utcSeconds(released), latest = std::max(now, seen);
    if (from < 0) return Lock::noTime;
    if (latest >= from + kOpenFor) return Lock::over;
    return now < from || now + kSlack < seen ? Lock::clock : Lock::open;
}

// ---- the answer and its file -------------------------------------------------------------------------------------------------------
enum class Answer { none, yes, no, never };  // never: "Don't ask again"
enum class Channel { preview, finished };
struct Consent {
    Answer answer = Answer::none;
    int text = 0;
    Channel channel = Channel::preview;
    std::string when;  // the answer
    std::string from;  // only sessions that began after this
    std::string salt, pc;
    long long seen = 0;             // the latest time that was ever seen, seconds since 1970
    long long again = 0;            // before this time the server is not asked: it has said that it is full. 0: no such word
    std::string version;            // the one that ran last
    std::vector<std::string> over;  // versions whose days are over, for good
    int sent = 0;                   // requests the server has taken
};
inline constexpr size_t kOverMost = 50;
inline bool isOver(const Consent& c, const std::string& version) { return std::find(c.over.begin(), c.over.end(), version) != c.over.end(); }
inline void setOver(Consent& c, const std::string& version) {
    if (!isOver(c, version)) c.over.push_back(version);
    if (c.over.size() > kOverMost) c.over.erase(c.over.begin());
}
// Which PC and which Windows account: a hash with a salt that is made anew for every answer. LOCAL is put together by test_reports.inc from
// what Windows knows; neither it nor this hash is ever part of a report.
inline std::string pcMark(const std::string& salt, const std::string& local) { return local.empty() ? std::string() : sha256("VINCO test reports|" + salt + "|" + local); }

inline const char* wordOf(Answer a) { return a == Answer::yes ? "yes" : a == Answer::no ? "no" : a == Answer::never ? "never" : "none"; }

inline std::string written(const Consent& c) {
    std::string t =
        "# VINCO: your answer about the test reports. This file is never sent.\n"
        "# Change it in the menu: SETTINGS > System > Test reports. Changed by hand it no longer counts, and nothing is sent.\n";
    const auto line = [&t](const char* key, const std::string& value) { t += std::string(key) + "=" + value + "\n"; };
    line("answer", wordOf(c.answer)), line("text", std::to_string(c.text)), line("channel", c.channel == Channel::finished ? "finished" : "preview");
    line("when", c.when), line("from", c.from), line("salt", c.salt), line("pc", c.pc), line("seen", std::to_string(c.seen)), line("again", std::to_string(c.again)), line("version", c.version);
    for (const std::string& v : c.over) line("over", v);
    line("sent", std::to_string(c.sent));
    return t + "check=" + sha256(t) + "\n";
}
// ANSWER none is a file that only knows about the seven days. False: cut off, changed by hand or not such a file at all. Then nothing in it counts.
inline bool read(const std::string& text, Consent& out) {
    out = {};
    constexpr size_t kLast = 6 + 64 + 1;  // check=<64>\n
    if (text.size() < kLast) return false;
    const std::string body = text.substr(0, text.size() - kLast);
    if (text.substr(body.size()) != "check=" + sha256(body) + "\n") return false;
    Consent c;
    for (size_t at = 0; at < body.size();) {
        const size_t end = std::min(body.find('\n', at), body.size());
        const std::string l = body.substr(at, end - at);
        at = end + 1;
        const size_t eq = l.find('=');
        if (l.empty() || l[0] == '#' || eq == std::string::npos) continue;
        const std::string key = l.substr(0, eq), v = l.substr(eq + 1);
        if (key == "answer") c.answer = v == "yes" ? Answer::yes : v == "no" ? Answer::no : v == "never" ? Answer::never : Answer::none;
        else if (key == "text") c.text = std::atoi(v.c_str());
        else if (key == "channel") c.channel = v == "finished" ? Channel::finished : Channel::preview;
        else if (key == "when") c.when = v;
        else if (key == "from") c.from = v;
        else if (key == "salt") c.salt = v;
        else if (key == "pc") c.pc = v;
        else if (key == "seen") c.seen = std::atoll(v.c_str());
        else if (key == "again") c.again = std::atoll(v.c_str());
        else if (key == "version") c.version = v;
        else if (key == "over") setOver(c, v);
        else if (key == "sent") c.sent = std::max(0, std::atoi(v.c_str()));
        // Anything else is left out. A file from text 1 has a list of logs in it: it is read as before, and its yes is to an older text.
    }
    if (!stampOk(c.when) || !stampOk(c.from) || c.salt.empty()) return false;
    out = std::move(c);
    return true;
}

// ---- what the two files say together ---------------------------------------------------------------------------------------------------
struct File {
    enum What { missing, held, there } what = missing;  // held: it is there, but another program keeps it from being read
    std::string text;
};
struct Decision {
    bool on = false;       // reports may be sent
    bool ask = false;      // the page with the question comes
    bool copyBack = false; // the mod folder has none, the one from %temp% goes there
    Consent consent;       // what is known goes on; answer none: there is nothing usable
    const char* why = "";
};
inline Decision decide(const File& mod, const File& temp, const std::string& local, Channel channel, int text = kText) {
    Decision d;
    const bool asksHere = channel == Channel::preview;
    if (mod.what == File::held || temp.what == File::held) return d.why = "an answer is there but cannot be read now", d;  // neither asked nor sent
    enum { NOTHING, DAMAGED, ELSEWHERE, OURS };
    const auto look = [&](const File& f, Consent& c) {
        if (f.what == File::missing) return NOTHING;
        if (!read(f.text, c)) return DAMAGED;
        return !local.empty() && c.pc == pcMark(c.salt, local) ? OURS : ELSEWHERE;
    };
    Consent m, t;
    auto inMod = look(mod, m), inTemp = look(temp, t);
    // what they know about the time counts from both of them, whatever the answer is
    Consent time;
    for (const Consent* c : {inMod == OURS ? &m : nullptr, inTemp == OURS ? &t : nullptr}) {
        if (!c) continue;
        if (time.version.empty() || c->seen > time.seen) time.version = c->version;
        time.seen = std::max(time.seen, c->seen);
        for (const std::string& v : c->over) setOver(time, v);
    }
    if (inMod == OURS && m.answer == Answer::none) inMod = NOTHING;
    if (inTemp == OURS && t.answer == Answer::none) inTemp = NOTHING;
    const bool noInTemp = inTemp == OURS && t.answer != Answer::yes;
    if (inMod == OURS && !(noInTemp && t.when > m.when)) {
        d.consent = m, d.why = "the answer in the mod folder";
    } else if (inTemp == OURS && (noInTemp || inMod == NOTHING || inMod == ELSEWHERE)) {  // beside a damaged file a yes does not count
        d.consent = t, d.why = "the answer in %temp%", d.copyBack = true;
    } else {
        d.why = inMod == DAMAGED || inTemp == DAMAGED ? "the answer is damaged" : inMod == ELSEWHERE || inTemp == ELSEWHERE ? "the answer is from another PC" : "not asked yet";
        d.ask = asksHere, d.consent = time;
        return d;
    }
    d.consent.seen = time.seen, d.consent.version = time.version, d.consent.over = time.over;
    d.consent.sent = std::max(inMod == OURS ? m.sent : 0, inTemp == OURS ? t.sent : 0);
    if (d.consent.answer == Answer::never) return d;
    if (d.consent.answer == Answer::no) return d.ask = asksHere, d;
    if (channel == Channel::finished && d.consent.channel != Channel::finished) return d.why = "the yes is from a preview", d;
    if (d.consent.text != text) return d.why = "the yes is to an older text", d.ask = asksHere, d;
    d.on = true;
    return d;
}

// ---- which sessions go -------------------------------------------------------------------------------------------------------------------
// The session that ran at STAMP counts for this yes: it began after it. RUNNING: this one, "" when the hook cannot say it: then nothing counts.
inline bool counts(const Consent& c, const std::string& stamp, const std::string& running) { return stampOk(stamp) && stampOk(running) && stampOk(c.from) && stamp > c.from && stamp <= running; }
// The server is full and is not asked yet. A clock that was put back far does not keep us from asking: it is a day at most.
inline bool waits(const Consent& c, long long now) { return c.again > now && c.again - now <= kWaitMost; }
// The session in the name of a file for the player, "" for every other file. FRONT: "sent-", "would-send-", "explained-"; END: ".json", ".txt".
inline std::string stampIn(std::string_view file, std::string_view front, std::string_view end) {
    if (file.size() != front.size() + 19 + end.size() || file.substr(0, front.size()) != front || file.substr(file.size() - end.size()) != end) return {};
    const std::string stamp(file.substr(front.size(), 19));
    return stampOk(stamp) ? stamp : std::string();
}

// ---- the server's address and answers ----------------------------------------------------------------------------------------------------------
struct Address {
    bool good = false, secure = true;
    std::string host, folder;  // "/reports" or ""
    int port = 443;
};
inline bool plainDigit(char c) { return c >= '0' && c <= '9'; }
inline bool plainLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
// LOCAL: a test may name http://127.0.0.1:<port>. The menu never says so.
inline Address address(const std::string& text, bool local = false) {
    Address a;
    constexpr std::string_view kSafe = "https://", kHere = "http://127.0.0.1:";
    size_t at = 0;
    if (text.compare(0, kSafe.size(), kSafe) == 0) at = kSafe.size();
    else if (local && text.compare(0, kHere.size(), kHere) == 0) at = kHere.size() - 10, a.secure = false;
    else return a;
    const size_t end = std::min(text.find('/', at), text.size());
    std::string host = text.substr(at, end - at);
    a.folder = text.substr(end);
    while (!a.folder.empty() && a.folder.back() == '/') a.folder.pop_back();
    if (const size_t colon = host.find(':'); colon != std::string::npos) {
        const std::string port = host.substr(colon + 1);
        host.resize(colon);
        a.port = port.empty() || port.size() > 5 || !std::all_of(port.begin(), port.end(), plainDigit) ? 0 : std::atoi(port.c_str());
    }
    const auto fine = [](const std::string& s, const char* more) { return std::all_of(s.begin(), s.end(), [more](char c) { return (plainDigit(c) || plainLetter(c) || (c && std::string_view(more).find(c) != std::string_view::npos)); }); };
    a.host = host;
    a.good = host.size() >= 4 && host.find('.') != std::string::npos && fine(host, "-.") && fine(a.folder, "-_/") && a.port > 0 && a.port < 65536;
    return a;
}
// Taken, now or at an earlier try. A page of somebody in between says no such thing.
inline bool taken(int status, const std::string& answer) { return (status == 200 || status == 201) && vhupdate::field(answer, 0, answer.size(), "ok") == "true"; }
// What the server says about VERSION. Only a clear yes lets a report go. OVER is for good: its days are gone, or somebody has closed it.
// FULL: it has no room before AGAIN, by its own clock NOW.
enum class Says { nothing, open, over, full };
inline Says verdict(int status, const std::string& answer, const std::string& version, long long& now, long long* again = nullptr) {
    const auto of = [&](const char* key) { return vhupdate::field(answer, 0, answer.size(), key); };
    if ((status != 200 && status != 403 && status != 507) || of("version") != version) return Says::nothing;
    if (status != 507 && of("open") == "false" && of("why") == "over") return Says::over;
    now = std::atoll(of("now").c_str());
    if (const std::string why = of("why"); status != 403 && of("open") == "false" && (why == "full_today" || why == "full")) {
        const long long at = std::atoll(of("again_at").c_str());
        if (now <= 0 || at <= now) return Says::nothing;
        if (again) *again = at;
        return Says::full;
    }
    return status == 200 && of("ok") == "true" && of("open") == "true" && now > 0 ? Says::open : Says::nothing;
}
// The server does not want this one, and would not want it tomorrow. Everything else is for the next start, above all a page of the provider
// itself, which comes with any status when a quota of the day is used up.
inline bool refusedIt(int status, const std::string& answer) {
    return status == 400 || ((status == 413 || status == 415 || status == 422) && vhupdate::field(answer, 0, answer.size(), "ok") == "false" && !vhupdate::field(answer, 0, answer.size(), "why").empty());
}

}  // namespace vhreports
