// Test reports, the part that touches files and the network: the answer in its two places, and the faults of a session on their way. It knows
// nothing of the game: tests/reportsruntest.cpp runs it on folders of its own and against a server on this PC. The rules are in test_reports.h,
// what a report may say in fault_report.h.
//
// One connection at a time, on the thread that calls send(), never on the game's. It goes out only in ask() below, and send() looks at the
// answer before every report. A no closes the connection that is open at once.
// The request is made like the one of the update check (platform_pages.inc): no cookies, a general name, Windows' own proxy settings. It
// follows no redirection: a report goes to the one address or nowhere.
#pragma once
#include <windows.h>
#include <winhttp.h>

#include <atomic>
#include <ctime>
#include <filesystem>
#include <functional>
#include <mutex>
#include <random>

#include "fault_report.h"
#include "file_core.h"
#include "test_reports.h"
#pragma comment(lib, "winhttp.lib")

namespace vhreports {

inline constexpr wchar_t kFile[] = L"VINCO_TestReports.txt", kWaitingFile[] = L"VINCO_Faults.txt";

// ---- the connection --------------------------------------------------------------------------------------------------------------------------
// Whoever takes the request out closes it: a closed request ends a waiting call at once (see g_request in platform_pages.inc).
class Line {
public:
    void cut() {
        cut_ = true;
        if (void* const request = request_.exchange(nullptr)) WinHttpCloseHandle(request);
    }
    void mend() { cut_ = false; }
    std::function<bool()> may;  // asked before each piece of a report: false, and the rest does not go
    bool isCut() const { return cut_; }

private:
    friend struct Asked;
    friend struct Asked ask(Line&, const Address&, const wchar_t*, const std::string&, const std::string&, const std::string&);
    std::atomic<bool> cut_{false};
    std::atomic<void*> request_{nullptr};
};
struct Asked {
    int status = 0;  // 0: no answer
    std::string answer, why;
};
inline Asked ask(Line& line, const Address& to, const wchar_t* method, const std::string& way, const std::string& headers, const std::string& body) {
    struct Handle {
        HINTERNET h = nullptr;
        ~Handle() { if (h) WinHttpCloseHandle(h); }
    };
    struct Mine {
        Line& line;
        ~Mine() { if (void* const request = line.request_.exchange(nullptr)) WinHttpCloseHandle(request); }
    } mine{line};
    Asked a;
    const auto failed = [&a](const char* what) { return a.why = std::string(what) + " (error " + std::to_string(GetLastError()) + ")", a.status = 0, a; };
    if (!to.good || line.isCut()) return a.why = "not asked", a;
    const auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };  // address() lets plain letters through only
    Handle session{WinHttpOpen(L"VINCO-test-reports", to.secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) return failed("no internet library");
    WinHttpSetTimeouts(session.h, 5000, 5000, 15000, 15000);
    // TLS 1.2 or 1.3, nothing older: an older Windows 10 still offers 1.0 and 1.1, which a network in between can push a connection down to.
    // A Windows that does not know 1.3 keeps 1.2; one that refuses both keeps what it had, and the certificate is checked all the same.
    for (DWORD tls : {0x00000800ul | 0x00002000ul, 0x00000800ul})  // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | _TLS1_3, then 1.2 alone
        if (WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) break;
    Handle connection{WinHttpConnect(session.h, wide(to.host).c_str(), static_cast<INTERNET_PORT>(to.port), 0)};
    if (!connection.h) return failed("no connection");
    const HINTERNET request = WinHttpOpenRequest(connection.h, method, wide(to.folder + way).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, to.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) return failed("no request");
    line.request_ = request;
    if (line.isCut()) return a.why = "stopped", a;  // cut() came before the line above
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION;
    if (!WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off)) return failed("the request cannot be limited");
    const std::wstring h = wide(headers);
    if (!WinHttpSendRequest(request, h.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : h.c_str(), static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, static_cast<DWORD>(body.size()), 0))
        return failed("the server cannot be reached");
    const ULONGLONG from = GetTickCount64();
    for (size_t at = 0; at < body.size();) {
        DWORD put = 0;
        if (line.isCut() || (line.may && !line.may())) return a.why = "stopped", a;
        if (GetTickCount64() - from > 120000) return a.why = "the connection is too slow", a;
        if (!WinHttpWriteData(request, body.data() + at, static_cast<DWORD>(std::min<size_t>(body.size() - at, 64u << 10)), &put) || !put) return failed("sending broke off");
        at += put;
    }
    if (!WinHttpReceiveResponse(request, nullptr)) return failed("no answer");
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) return failed("no answer");
    char piece[2048];
    for (DWORD got = 0; a.answer.size() < 8192; a.answer.append(piece, got)) {
        if (!WinHttpReadData(request, piece, sizeof piece, &got)) return a.answer.clear(), failed("the answer broke off");
        if (!got) break;
    }
    return a.status = static_cast<int>(status), a;
}

// ---- the answer, and the faults that wait ----------------------------------------------------------------------------------------------------------
struct Setup {
    std::string address = kAddress;
    bool local = false;            // a test: http://127.0.0.1 may be the address
    Channel channel = Channel::preview;
    int text = kText;
    std::filesystem::path mod, temp;     // the two folders of the answer; the first one also has the faults that wait
    std::filesystem::path logs, copies;  // where the logs and the crash reports lie, and where what was sent is kept for the player
    std::filesystem::path shown;         // what "Show what would be sent" writes: nothing of it is sent by writing it
    int pause = 2000;                    // milliseconds between two reports
    std::string pc;                      // what this PC and account are known by, never sent; "": Windows does not say, then no yes can count
    std::string running;                 // the time of this session
    std::string version;                 // versionId()
    std::string released;                // kReleasedAt
    std::function<unsigned long long()> ticks;  // milliseconds that nobody can put back
    std::function<std::string()> now;       // the PC's time, as in the names of the logs
    std::function<long long()> seconds;     // since 1970
    std::function<bool()> goOn;             // false: begin no further report
    std::function<std::string(uint32_t)> label;  // the text of a row of the menu, for the explanation: never sent
    std::function<void(const std::string&)> log;
};
struct Seen {  // for the menu's page
    bool on = false;      // reports may be sent now
    bool agreed = false;  // there is a yes that counts, whether or not the seven days are over
    Lock lock = Lock::noTime;
    int sent = 0;          // reports the server has taken
    size_t waiting = 0;    // sessions with faults that go at a later start
    long long again = 0;   // the server is full, and from when on it is asked again; 0: at the next start
};

// "2026-12-26 01:00", by this PC's clock and in its own time, for the player.
inline std::string clockText(long long seconds) {
    const std::time_t t = seconds;
    std::tm when{};
    char s[24] = "";
    if (localtime_s(&when, &t) == 0) std::strftime(s, sizeof s, "%Y-%m-%d %H:%M", &when);
    return s;
}

class Reports {
public:
    // Reads the answer. Without an address nothing is looked at, and a version whose days are over connects to nothing any more.
    void begin(Setup setup) {
        std::lock_guard<std::mutex> lock(lock_);
        s_ = std::move(setup);
        to_ = address(s_.address, s_.local);
        begun_ = to_.good;
        if (begun_) load();
    }
    bool offered() const { return begun_; }
    bool asks() const { return ask_; }  // once: after an answer, or after the page was closed (asked()), not again in this start
    void asked() { ask_ = false; }
    bool on() {
        std::lock_guard<std::mutex> lock(lock_);
        return agreed_ && open();
    }
    Seen seen() {
        std::lock_guard<std::mutex> lock(lock_);
        const bool now = open();
        return {agreed_ && now, agreed_, lockNow_, now_.sent, waiting_, waits(now_, time()) ? now_.again : 0};
    }

    // The player's answer, from the question or from the menu. A no stops at once what is on its way, and deletes what waits.
    // False: it could not be written. A yes then does not count, a no counts for this start.
    bool answer(Answer a) {
        if (!begun_ || a == Answer::none) return false;
        ask_ = false;
        if (a != Answer::yes) agreed_ = false, line_.cut();
        std::lock_guard<std::mutex> lock(lock_);
        if (lockNow_ == Lock::held) load(), ask_ = false;
        if (lockNow_ == Lock::held) return tell("the answer cannot be changed now, another program holds its file"), agreed_ = false, false;
        if (a != Answer::yes) agreed_ = false, now_.again = 0;
        const Consent before = now_;
        now_.answer = a, now_.text = s_.text, now_.channel = s_.channel, now_.when = s_.now();
        // every session there is already stays out, also when the clock was put back in between (the end of summer time)
        if (a == Answer::yes) now_.from = std::max({now_.when, now_.from, s_.running, newest()});
        else if (!stampOk(now_.from)) now_.from = now_.when;
        const bool empty = a == Answer::yes || forget();
        now_.salt = salt(), now_.pc = pcMark(now_.salt, s_.pc);
        const bool inMod = !s_.pc.empty() && write(s_.mod), inTemp = !s_.pc.empty() && write(s_.temp);
        if (a == Answer::yes) {
            if (!inMod) {  // from there the next start reads it
                now_ = before;
                if (inTemp) remove(s_.temp);
                return tell("the yes could not be written, nothing will be sent"), false;
            }
            line_.mend(), agreed_ = true;
            return tell("yes, faults of sessions from now on"), true;
        }
        // where the no could not be written, the yes must not stay either
        const bool good = (inMod || remove(s_.mod)) && (inTemp || remove(s_.temp)) && empty;
        tell(std::string(wordOf(a)) + (good ? ", in both places" : ", but a file could not be changed"));
        return good;
    }

    // The faults of this session so far. Without a yes that counts for it they stay in memory, for "Show what would be sent" alone.
    // Not from the game's own thread: it writes a file.
    void keep(const std::vector<vhfault::Fault>& faults) {
        if (!begun_ || faults.empty()) return;
        vhfault::Session s;
        {
            std::lock_guard<std::mutex> lock(lock_);
            if (live_.once.empty()) live_.once = chance();
            live_.stamp = s_.running, live_.faults = vhfault::chosen(faults);
            if (!agreed_ || !open() || !counts(now_, s_.running, s_.running)) return;
            s = live_;
        }
        if (!vhfault::fits(s)) return tell("a fault does not fit the format, it is not kept");
        change([&](std::vector<vhfault::Session>& all) { put(all, std::move(s)); });
    }

    // Sends what waits, one session after the other. Comes back when all is done, the server is away or somebody said no.
    void send() {
        if (!begun_ || !on()) return;
        const std::lock_guard<std::mutex> one(busy_);
        gather();
        std::vector<vhfault::Session> all;
        change([&](std::vector<vhfault::Session>& there) {
            for (const vhfault::Session& s : there) if (s.stamp < s_.running) all.push_back(s);
        });
        if (all.empty()) return;
        long long again = 0;
        {
            std::lock_guard<std::mutex> lock(lock_);
            if (waits(now_, time())) return tell(std::to_string(all.size()) + " reports wait, next try at a start after " + clockText(now_.again));
        }
        if (!allowed(again)) return again ? wait(again) : void();
        line_.may = [this] { return on(); };
        size_t tried = 0, arrived = 0;
        for (const vhfault::Session& s : all) {
            if (!on() || line_.isCut() || tried >= kPerStart || (s_.goOn && !s_.goOn())) break;
            const std::string body = vhfault::json(s);
            if (body.empty()) {
                drop(s.stamp), tell("a report does not fit the format, it is not sent");
                continue;
            }
            if (tried++ && !rest()) break;
            if (!on()) break;
            const Asked a = ask(line_, to_, L"POST", "/v1/faults", "Content-Type: application/json\r\nX-Vinco-Version: " + s_.version + "\r\n", body);
            long long now = 0;
            if (taken(a.status, a.answer)) {
                ++arrived, drop(s.stamp), keepCopy(s.stamp, body);
                std::lock_guard<std::mutex> lock(lock_);
                ++now_.sent, writeBoth();
            } else if (const Says says = verdict(a.status, a.answer, s_.version, now, &again); says == Says::over) {
                over();
                break;
            } else if (says == Says::full) {
                wait(again - now);
                break;
            } else if (refusedIt(a.status, a.answer)) {
                drop(s.stamp), tell("the server does not take the report of " + s.stamp + " (" + std::to_string(a.status) + "), it does not go again");
            } else {
                tell("not sent, the next start tries again: " + (a.status ? "the server answered " + std::to_string(a.status) : a.why));
                break;
            }
        }
        tell(std::to_string(arrived) + " of " + std::to_string(all.size()) + " reports have arrived");
    }
    // The menu goes: nothing of ours waits for the network any longer.
    void end() { line_.cut(), ending_ = true; }

    // "Show what would be sent": writes into the folder s_.shown the very text the server would get, and beside it what it means, and says no word
    // to any server. With a yes: what goes at the next start. Else, or when nothing waits: the faults of this session, or the last crash
    // report, as an example of the player's own. What was shown before is deleted first. How many reports lie there now; -1: nothing could be
    // written. Not from the game's own thread.
    int show() {
        if (!begun_ || s_.shown.empty()) return -1;
        std::vector<vhfault::Session> all;
        bool example = false, agreed = false;
        {
            std::lock_guard<std::mutex> lock(lock_);
            agreed = agreed_ && open();
        }
        if (agreed) change([&](std::vector<vhfault::Session>& there) { all = there; });
        if (all.size() > kPerStart) all.resize(kPerStart);
        if (all.empty()) {
            example = true;
            std::lock_guard<std::mutex> lock(lock_);
            if (vhfault::fits(live_)) all.push_back(live_);
        }
        if (all.empty())
            if (vhfault::Session s; lastCrash(s)) all.push_back(std::move(s));
        std::error_code ec;
        std::filesystem::create_directories(s_.shown, ec);
        std::vector<std::filesystem::path> old;
        for (std::filesystem::directory_iterator it(s_.shown, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = plain(it->path().filename().native());
            if (!stampIn(name, "would-send-", ".json").empty() || !stampIn(name, "explained-", ".txt").empty()) old.push_back(it->path());
        }
        for (const auto& f : old) std::filesystem::remove(f, ec);
        int written = 0;
        bool failed = false;
        for (const vhfault::Session& s : all) {
            const std::string body = vhfault::json(s);
            if (body.empty() || ending_) continue;
            const std::string words = (example ? std::string("An example: nothing of this is waiting to be sent.\r\n") : std::string("This goes at the next start of the game.\r\n")) +
                                      vhfault::explained(s, [this](uint32_t hash) { return s_.label ? s_.label(hash) : std::string(); });
            if (filecore::writeWhole(s_.shown / ("would-send-" + s.stamp + ".json"), body) && filecore::writeWhole(s_.shown / ("explained-" + s.stamp + ".txt"), words)) ++written;
            else failed = true;
        }
        if (!written) RemoveDirectoryW(s_.shown.c_str());  // only when it is empty
        return failed && !written ? -1 : written;
    }

private:
    // ---- the faults that wait: the file is the truth, for a second game may run beside this one ----------------------------------------------
    // Who holds lock_ may take files_, never the other way round.
    template <class Change>
    bool change(Change&& how) {  // false: nothing was written
        std::lock_guard<std::mutex> lock(files_);
        if (!agreed_) return false;  // a no that came meanwhile has deleted the file
        std::vector<vhfault::Session> all;
        std::string was;
        const auto got = filecore::readWhole(s_.mod / kWaitingFile, was, 1u << 20);
        if (got == filecore::Read::held) return tell("the file with the faults is held by another program"), false;
        if (!was.empty() && !vhfault::read(was, all)) tell("the file with the faults is damaged, nothing of it counts");
        all.erase(std::remove_if(all.begin(), all.end(), [this](const vhfault::Session& s) { return s.faults[0].how.version != s_.version; }), all.end());  // an older version's never go
        how(all);
        waiting_ = all.size();
        const std::string text = all.empty() ? std::string() : vhfault::written(all);
        if (text == was || (text.empty() ? deleteWaiting() : filecore::writeWhole(s_.mod / kWaitingFile, text))) return true;
        return tell("the file with the faults could not be written"), false;
    }
    void put(std::vector<vhfault::Session>& all, vhfault::Session s) const {
        const auto it = std::find_if(all.begin(), all.end(), [&](const vhfault::Session& o) { return o.stamp == s.stamp; });
        if (it != all.end()) *it = std::move(s);
        else all.push_back(std::move(s));
        std::sort(all.begin(), all.end(), [](const vhfault::Session& a, const vhfault::Session& b) { return a.stamp < b.stamp; });
        if (all.size() > kWaitingMost) all.erase(all.begin(), all.end() - static_cast<std::ptrdiff_t>(kWaitingMost));
    }
    void drop(const std::string& stamp) {
        change([&](std::vector<vhfault::Session>& all) { all.erase(std::remove_if(all.begin(), all.end(), [&](const vhfault::Session& s) { return s.stamp == stamp; }), all.end()); });
    }
    bool deleteWaiting() const {
        std::error_code ec;
        std::filesystem::remove(s_.mod / kWaitingFile, ec);
        return !std::filesystem::exists(s_.mod / kWaitingFile, ec) && !ec;
    }
    bool forget() {  // all that waits, for good
        std::lock_guard<std::mutex> lock(files_);
        waiting_ = 0;
        return deleteWaiting();
    }
    static std::string crashStamp(const std::filesystem::path& file) { return stampIn(plain(file.filename().native()), "VINCO_crash_", ".log"); }
    bool readCrash(const std::string& stamp, vhfault::Fault& out) const {
        std::string text;
        return filecore::readWhole(s_.logs / ("VINCO_crash_" + stamp + ".log"), text, 256u << 10) == filecore::Read::done && vhfault::readCrash(text, out);
    }
    // The crash of a session that began after the yes, out of its crash report. Each one is looked at once.
    void gather() {
        Consent c;
        {
            std::lock_guard<std::mutex> lock(lock_);
            c = now_;
        }
        std::vector<std::string> stamps;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(s_.logs, ec), end; !ec && it != end; it.increment(ec))
            if (const std::string stamp = crashStamp(it->path()); counts(c, stamp, s_.running) && stamp != s_.running) stamps.push_back(stamp);
        if (stamps.empty()) return;
        std::sort(stamps.begin(), stamps.end());
        const bool good = change([&](std::vector<vhfault::Session>& all) {
            for (const std::string& stamp : stamps) {
                vhfault::Fault f;
                if (!readCrash(stamp, f) || f.how.version != s_.version) continue;  // of an older version, or cut off before its first words
                vhfault::Session s{stamp, chance(), {}};
                for (const vhfault::Session& o : all) if (o.stamp == stamp) s = o;
                vhfault::add(s.faults, f);
                s.faults = vhfault::chosen(std::move(s.faults));
                put(all, std::move(s));
            }
        });
        std::lock_guard<std::mutex> lock(lock_);
        if (good && agreed_) now_.from = std::max(now_.from, stamps.back()), writeBoth();
    }
    bool lastCrash(vhfault::Session& out) const {
        std::vector<std::string> stamps;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(s_.logs, ec), end; !ec && it != end; it.increment(ec))
            if (const std::string stamp = crashStamp(it->path()); !stamp.empty()) stamps.push_back(stamp);
        std::sort(stamps.rbegin(), stamps.rend());
        for (const std::string& stamp : stamps)
            if (vhfault::Fault f; readCrash(stamp, f)) return out = {stamp, chance(), {f}}, true;
        return false;
    }

    // ---- the seven days; the caller holds lock_
    void load() {
        const Decision d = decide(fileIn(s_.mod), fileIn(s_.temp), s_.pc, s_.channel, s_.text);
        const bool readable = fileIn(s_.mod).what != File::held && fileIn(s_.temp).what != File::held;
        now_ = d.consent, agreed_ = d.on;
        anchor_ = s_.seconds(), anchorTick_ = s_.ticks();
        lockNow_ = !readable ? Lock::held : isOver(now_, s_.version) ? Lock::over : lockAt(s_.released, anchor_, now_.seen);
        if (lockNow_ == Lock::open) anchor_ = std::max(anchor_, now_.seen);  // a clock that is a little slow goes on from the right time
        // What the version before has not sent never goes, nor what is left when the days are over.
        if (lockNow_ == Lock::over) setOver(now_, s_.version);
        if (lockNow_ == Lock::over || lockNow_ == Lock::noTime) now_.from = std::max({now_.from, s_.running, newest()});
        else if (now_.version != s_.version) now_.from = std::max(now_.from, newest(s_.running));  // this session is the first one of the new version
        now_.version = s_.version, now_.seen = std::max(now_.seen, anchor_);
        if (readable && (!d.on || lockNow_ == Lock::over || lockNow_ == Lock::noTime)) forget();
        ask_ = d.ask && !s_.pc.empty() && lockNow_ == Lock::open;
        if (readable && !s_.pc.empty()) writeBoth();
        if (lockNow_ != Lock::open) return tell(std::string("locked: ") + wordOf(lockNow_));
        tell(std::string(d.why) + (d.on ? ": on" : ask_ ? ": the question comes" : ": off"));
    }
    // The time by this PC's clock, but never going back while we run: from what was known at the start or from the server on, time only passes.
    long long time() {
        const unsigned long long tick = s_.ticks();
        const long long t = std::max(s_.seconds(), anchor_ + static_cast<long long>((tick - anchorTick_) / 1000));
        return anchorTick_ = tick - (tick - anchorTick_) % 1000, anchor_ = t;
    }
    bool open() {
        if (!begun_ || lockNow_ != Lock::open) return false;
        now_.seen = std::max(now_.seen, time());
        if (lockAt(s_.released, now_.seen, now_.seen) == Lock::open) return true;
        shut();
        return false;
    }
    void shut() {  // for this version, for good
        lockNow_ = Lock::over, setOver(now_, s_.version);
        now_.from = std::max({now_.from, s_.running, newest()});
        forget(), writeBoth(), tell("the seven days of this version are over, nothing is sent any more");
    }
    // ---- without it
    void over() {
        std::lock_guard<std::mutex> lock(lock_);
        if (lockNow_ == Lock::open) shut();
    }
    // The server has no room: what waits stays, and nothing more is asked of it for so many SECONDS, by its own word, a day at most. The clock of
    // this PC may be wrong: what counts is how long it is, not when.
    void wait(long long seconds) {
        std::lock_guard<std::mutex> lock(lock_);
        if (!agreed_ || lockNow_ != Lock::open) return;
        now_.again = time() + std::clamp<long long>(seconds, 60, kWaitMost);
        writeBoth(), tell("the server has reached its limit for today, next try at a start after " + clockText(now_.again));
    }
    // Between two reports. False: somebody has said no, or the menu goes.
    bool rest() {
        for (int waited = 0; waited < s_.pause; waited += 50) {
            if (line_.isCut()) return false;
            Sleep(50);
        }
        return on() && !line_.isCut() && (!s_.goOn || s_.goOn());
    }
    // The tiny question before the first report: is this version open? Nothing but its name goes with it. Only a clear yes counts.
    // AGAIN: 0, or the server has no room for so many seconds.
    bool allowed(long long& again) {
        const Asked a = ask(line_, to_, L"GET", "/v1/open/" + s_.version, "", "");
        long long now = 0, at = 0;
        const Says says = verdict(a.status, a.answer, s_.version, now, &at);
        if (says == Says::full) return again = at - now, false;
        if (says == Says::over) return over(), false;
        if (says == Says::nothing) return tell("nothing is sent: " + (a.status ? "the server does not say that it is open (" + std::to_string(a.status) + ")" : a.why)), false;
        std::lock_guard<std::mutex> lock(lock_);
        if (now < utcSeconds(s_.released)) return tell("nothing is sent: the server's clock does not fit"), false;
        time();
        if (now > anchor_) anchor_ = now, anchorTick_ = s_.ticks();  // a clock that is behind learns the right time
        const bool still = open();
        if (still) writeBoth();
        return still;
    }
    std::string newest(const std::string& but = {}) const {  // the latest session there is a log of, but for this one
        std::string s;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(s_.logs, ec), end; !ec && it != end; it.increment(ec))
            if (const std::string one = sessionOf(plain(it->path().filename().native())); one != but) s = std::max(s, one);
        return s;
    }
    static const char* wordOf(Lock l) { return l == Lock::over ? "the seven days of this version are over" : l == Lock::noTime ? "this build has no release time" : l == Lock::clock ? "the clock of this PC is behind" : l == Lock::held ? "another program holds the file with the answer" : "open"; }
    static const char* wordOf(Answer a) { return vhreports::wordOf(a); }
    void writeBoth() {
        if (!stampOk(now_.when)) now_.when = s_.now();
        if (!stampOk(now_.from)) now_.from = now_.when;
        if (now_.pc.empty()) now_.salt = salt(), now_.pc = pcMark(now_.salt, s_.pc);
        if (!write(s_.mod) || !write(s_.temp)) tell("a file with the answer could not be written");
    }
    static std::string plain(const std::wstring& name) {
        std::string s;
        for (const wchar_t c : name) s += c < 0x80 ? static_cast<char>(c) : '?';
        return s;
    }
    static std::string chance() {  // 16 hex letters
        std::random_device any;    // the random numbers of Windows
        char s[17];
        snprintf(s, sizeof s, "%08x%08x", any(), any());
        return s;
    }
    static std::string salt() { return chance() + chance(); }
    void tell(const std::string& what) const { if (s_.log) s_.log("test reports: " + what); }
    static File fileIn(const std::filesystem::path& folder) {
        File f;
        if (folder.empty()) return f;
        const auto got = filecore::readWhole(folder / kFile, f.text, 1u << 20);
        f.what = got == filecore::Read::notThere ? File::missing : got == filecore::Read::held ? File::held : File::there;  // too big: damaged
        return f;
    }
    bool write(const std::filesystem::path& folder) const { return !folder.empty() && filecore::writeWhole(folder / kFile, written(now_)); }
    static bool remove(const std::filesystem::path& folder) {
        std::error_code ec;
        if (folder.empty()) return true;
        std::filesystem::remove(folder / kFile, ec);
        return !std::filesystem::exists(folder / kFile, ec) && !ec;
    }
    void keepCopy(const std::string& stamp, const std::string& text) const {  // what the player can look at; the newest ten
        if (s_.copies.empty()) return;
        std::error_code ec;
        std::filesystem::create_directories(s_.copies, ec);
        if (!filecore::writeWhole(s_.copies / ("sent-" + stamp + ".json"), text)) tell("the copy of what was sent could not be written");
        std::vector<std::filesystem::path> all;
        for (std::filesystem::directory_iterator it(s_.copies, ec), end; !ec && it != end; it.increment(ec))
            if (!stampIn(plain(it->path().filename().native()), "sent-", ".json").empty()) all.push_back(it->path());
        std::sort(all.begin(), all.end());
        for (size_t i = 0; i + kSentKept < all.size(); ++i) std::filesystem::remove(all[i], ec);
    }

    mutable std::mutex lock_;  // now_, live_, the lock and its time
    std::mutex files_;         // the file with the faults that wait
    std::mutex busy_;          // one sending at a time
    Setup s_;
    Address to_;
    Consent now_;
    vhfault::Session live_;    // this session's, whatever the answer is: in memory only
    Line line_;
    std::atomic<size_t> waiting_{0};
    std::atomic<bool> begun_{false}, agreed_{false}, ask_{false}, ending_{false};
    Lock lockNow_ = Lock::noTime;  // these three with lock_
    long long anchor_ = 0;
    unsigned long long anchorTick_ = 0;
};

}  // namespace vhreports
