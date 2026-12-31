// Test reports with files and connections (menu/test_reports_run.h): folders of the test's own for the mod folder, %temp% and the crash reports, a
// small server in here that counts who knocks and answers as it is told, and at the end the real one (server/test-reports) when Node is there.
// Each request that arrives is held against FORMAT.md (support/fault_format.h). Everything stays on this PC: 127.0.0.1. Arguments: the source
// folder, a work folder.
#include <winsock2.h>
#include <windows.h>

#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>

#include "../menu/test_reports_run.h"
#include "support/fault_format.h"

using namespace vhreports;
namespace fs = std::filesystem;
static int g_pass = 0, g_fail = 0;
static void check(const std::string& what, bool ok, const std::string& note = "") {
    ok ? ++g_pass : ++g_fail;
    if (!ok) printf("FAIL: %s%s%s\n", what.c_str(), note.empty() ? "" : ": ", note.c_str());
}

// ---- the small server
enum Way { TAKES, LOSES_THE_ANSWER, REDIRECTS, WAITS, FAULT, REFUSES, LIES, QUOTA, FULL, ONE_SENDER, KNOWS_IT };
class Server {
public:
    Server() {
        WSADATA d;
        WSAStartup(MAKEWORD(2, 2), &d);
        ear_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in a{};
        a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int size = sizeof a;
        bind(ear_, reinterpret_cast<sockaddr*>(&a), size), listen(ear_, 16), getsockname(ear_, reinterpret_cast<sockaddr*>(&a), &size);
        port = ntohs(a.sin_port);
        thread_ = std::thread([this] {
            for (SOCKET s; (s = accept(ear_, nullptr, nullptr)) != INVALID_SOCKET; closesocket(s)) ++calls, serve(s);
        });
    }
    ~Server() { closesocket(ear_), thread_.join(); }
    std::string address() const { return "http://127.0.0.1:" + std::to_string(port); }
    int port = 0;
    std::atomic<int> calls{0}, asked{0}, knocks{0}, whole{0};  // connections; questions whether the version is open; all others; those read to the end
    std::atomic<int> says{0};                                  // to the question: 0 open, 1 over, 2 closed, 3 nothing clear, 4 full for today, 5 its storage is full
    std::atomic<long long> again{3600};                        // ... for so many seconds
    std::atomic<bool> refuses{false};                          // a report: the seven days are over
    std::atomic<long long> now{0};
    std::atomic<Way> way{TAKES};
    std::atomic<bool> waiting{false};
    std::string question, body, version = "1.0.0-preview-alpha";
    std::atomic<int> room{0};  // ONE_SENDER: so many reports are taken from this address, then it is told to come later
    int quota = 503;   // the status of the provider's page when a quota is used up
    std::string last;  // the last request, read only while nobody sends
    std::vector<std::string> bodies;  // of all whole requests
    std::string wrong;                // the first that does not keep to the format

private:
    void serve(SOCKET s) {
        std::string in;
        size_t need = std::string::npos;
        bool counted = false;
        char piece[65536];
        while (in.size() < need) {
            const int n = recv(s, piece, sizeof piece, 0);
            if (n <= 0) return;
            in.append(piece, static_cast<size_t>(n));
            const size_t head = in.find("\r\n\r\n");
            if (head == std::string::npos) continue;
            if (in.compare(0, 4, "GET ") == 0) return answersOpen(s, in);
            if (!counted) counted = true, ++knocks;
            if (way == WAITS) {  // never reads on, until the other side has gone
                waiting = true;
                while (recv(s, piece, 1, MSG_PEEK) > 0) recv(s, piece, sizeof piece, 0), Sleep(5);
                return;
            }
            const size_t length = in.find("Content-Length: ");
            need = head + 4 + (length < head ? std::strtoul(in.c_str() + length + 16, nullptr, 10) : 0);
        }
        ++whole, body = in.substr(in.find("\r\n\r\n") + 4), last = in, bodies.push_back(body);
        if (const std::string w = format::wrongIn(body, version); !w.empty() && wrong.empty()) wrong = w + "\n" + last;
        if (in.compare(0, 24, "POST /v1/faults HTTP/1.1") != 0 || in.find("X-Vinco-Version: " + version + "\r\n") == std::string::npos || in.find("Content-Type: application/json\r\n") == std::string::npos) wrong += "the head of a request: " + last;
        if (way == LOSES_THE_ANSWER) return;
        if (way == QUOTA) return reply(s, std::to_string(quota).c_str(), "<!DOCTYPE html><title>Error 1027</title>");
        if (way == FULL && in.compare(0, 5, "POST ") == 0) return reply(s, "507", fullText(version, "full_today"));
        if (way == ONE_SENDER && --room < 0) return reply(s, "429", "{\"ok\":false,\"why\":\"too often, try again later\"}\n");
        if (way == REFUSES) return reply(s, "400", "{\"ok\":false,\"why\":\"not the format\"}");
        const std::string yes = way == LIES ? "<html>ok</html>" : "{\"ok\":true}\n";
        if (refuses) return reply(s, "403", "{\"ok\":true,\"version\":\"1.0.0-preview-alpha\",\"open\":false,\"why\":\"over\",\"now\":5}");
        const std::string out = way == REDIRECTS ? "HTTP/1.1 307 x\r\nLocation: " + address() + "/other\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
                              : std::string("HTTP/1.1 ") + (way == FAULT ? "500" : way == KNOWS_IT ? "200" : "201") + " x\r\nContent-Length: " + std::to_string(yes.size()) + "\r\nConnection: close\r\n\r\n" + yes;
        ::send(s, out.data(), static_cast<int>(out.size()), 0);
        shutdown(s, SD_SEND);
        while (recv(s, piece, sizeof piece, 0) > 0) {}
    }
    std::string fullText(const std::string& of, const char* why) const {
        return "{\"ok\":true,\"version\":\"" + of + "\",\"open\":false,\"why\":\"" + why + "\",\"now\":" + std::to_string(now) + ",\"again_at\":" + std::to_string(now + again) + "}";
    }
    void answersOpen(SOCKET s, const std::string& in) {
        ++asked, question = in;
        const std::string of = in.substr(13, in.find(' ', 13) - 13), front = "{\"ok\":true,\"version\":\"" + of + "\",\"open\":", end = ",\"now\":" + std::to_string(now) + "}";
        if (says >= 4) return reply(s, "200", fullText(of, says == 4 ? "full_today" : "full"));
        reply(s, "200", says == 0 ? front + "true" + end : says == 1 ? front + "false,\"why\":\"over\"" + end : says == 2 ? front + "false,\"why\":\"closed\"" + end : "<html>welcome</html>");
    }
    static void reply(SOCKET s, const char* status, const std::string& text) {
        const std::string out = std::string("HTTP/1.1 ") + status + " x\r\nContent-Length: " + std::to_string(text.size()) + "\r\nConnection: close\r\n\r\n" + text;
        ::send(s, out.data(), static_cast<int>(out.size()), 0);
        shutdown(s, SD_SEND);
        char piece[256];
        while (recv(s, piece, sizeof piece, 0) > 0) {}
    }
    SOCKET ear_ = INVALID_SOCKET;
    std::thread thread_;
};

// ---- a PC of the test's own
static void put(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary | std::ios::trunc) << text; }
static std::string get(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
// A crash report as hook/crash.cpp writes it. HOUR is in the code of the fault, so that a request shows which session it is of.
static std::string crashReport(const std::string& hour, const std::string& version, const std::string& steps = "  12.345 s  mod-on:taxi\r\n  3.000 s  row:1f3a90bc  (Repair)\r\n") {
    return "VINCO crash report\r\nTime: 2026-12-25 " + hour + ":30:00\r\nFolder: C:\\Users\\Annika\\Desktop\r\nLast action: Saved as Annika's car\r\nFault: c00000" + hour + " menu+1a2b30 3fef770d40960d5a menu\r\n" +
           "Situation: version=" + version + " game=1.0.2.1 layer=vodka on=car mission=no screen=play day=night weather=rain stars=0 fps=30-60 memory=ok menu=open played=30-120 foreign=1-3 mods=pet,taxi\r\n" +
           "Steps before it, the newest last:\r\n" + steps + "\r\nStack (newest first):\r\n  VINCO.asi+1a2b30\r\nPlaces: menu+9f10 game+88a1c4 other\r\nPlease attach this file.\r\n";
}
static vhfault::Fault fault(vhfault::Kind kind, const char* code, const char* at, const std::string& version = "1.0.0-preview-alpha") {
    vhfault::Fault f, c;
    vhfault::readCrash(crashReport("00", version), c);
    f.kind = kind, f.code = code, f.at = at, f.how = c.how, f.trail = c.trail;
    return f;
}
struct Pc {
    fs::path root;
    std::string address, now = "2026-12-25_10-00-00", running = "2026-12-25_09-59-00", local = "guid|c:\\users\\annika", told;
    static constexpr const char* kOut = "2027-01-15T07:00:00Z";  // an hour before the clock of the test
    long long seconds = 1800000000;
    unsigned long long ticks = 1000;
    std::string released = kOut, version = "1.0.0-preview-alpha";
    Channel channel = Channel::preview;
    int text = kText;
    bool going = true;
    int pause = 0;
    Pc(const fs::path& work, const std::string& to) : root(work), address(to) {
        fs::remove_all(root);
        for (const char* d : {"mod", "temp", "logs"}) fs::create_directories(root / d);
    }
    Setup setup() {
        Setup s;
        s.address = address, s.local = true, s.channel = channel, s.text = text, s.mod = root / "mod", s.temp = root / "temp", s.logs = root / "logs", s.copies = root / "mod" / "sent-reports", s.shown = root / "mod" / "reports-preview", s.pause = pause;
        s.pc = local, s.running = running, s.version = version, s.released = released, s.ticks = [this] { return ticks; };
        s.now = [this] { return now; }, s.seconds = [this] { return seconds; }, s.goOn = [this] { return going; }, s.log = [this](const std::string& t) { told += t + "\n"; };
        s.label = [](uint32_t hash) { return hash == 0x1f3a90bcu ? std::string("Repair") : std::string(); };
        return s;
    }
    void session(const std::string& hour, bool crashed = true) {  // one that is over
        const std::string stamp = "2026-12-25_" + hour + "-00-00.log";
        put(root / "logs" / ("VINCOHook_" + stamp), "a line about Annika in C:\\Users\\Annika\\x\\hook.dll\r\n");
        if (crashed) put(root / "logs" / ("VINCO_crash_" + stamp), crashReport(hour, version));
    }
    fs::path mod() const { return root / "mod" / kFile; }
    fs::path temp() const { return root / "temp" / kFile; }
    fs::path queue() const { return root / "mod" / kWaitingFile; }
    std::string waiting() const {  // the hours of the sessions that wait
        std::vector<vhfault::Session> all;
        std::string s;
        if (fs::exists(queue()) && !vhfault::read(get(queue()), all)) return "damaged";
        for (const auto& one : all) s += one.stamp.substr(11, 2) + " ";
        return s;
    }
    std::string sent() const { return files("sent-reports", 16, 2); }
    std::string files(const char* folder, size_t from = 0, size_t count = std::string::npos) const {
        std::string s;
        std::error_code ec;
        for (const auto& f : fs::directory_iterator(root / "mod" / folder, ec)) s += f.path().filename().string().substr(from, count) + " ";
        return s;
    }
    int count() const { Consent c; read(get(mod()), c); return c.sent; }
};
struct Start : Reports {  // one start of the game
    explicit Start(Pc& pc) { begin(pc.setup()); }
};

static void consent(const fs::path& work, Server& server) {
    Pc pc(work / "pc", server.address());
    for (const char* hour : {"08", "11", "12"}) pc.session(hour);
    pc.running = "2026-12-25_13-00-00";
    server.knocks = 0;
    {
        Start s(pc);
        check("first start: the question comes, and the file knows only the time", s.asks() && !s.on() && get(pc.mod()).find("answer=none\n") != std::string::npos && get(pc.mod()) == get(pc.temp()));
        s.keep({fault(vhfault::Kind::guard, "bank", "bank")}), s.send();
        check("no answer: no connection, and nothing of a fault is stored", server.calls == 0 && !fs::exists(pc.queue()));
        s.asked(), check("closed without an answer: not asked twice in one start", !s.asks() && get(pc.mod()).find("answer=none\n") != std::string::npos);
    }
    {
        Start s(pc);
        check("closed: asked at the next start", s.asks());
        check("no: kept in both places, not asked again in this start", s.answer(Answer::no) && !s.asks() && get(pc.mod()) == get(pc.temp()) && get(pc.mod()).find("answer=no\n") != std::string::npos);
        s.send();
    }
    check("no: asked at the next start", Start(pc).asks());
    {
        Start s(pc);
        check("don't ask again: kept in both places", s.answer(Answer::never) && get(pc.mod()) == get(pc.temp()) && get(pc.mod()).find("answer=never\n") != std::string::npos);
        s.send();
    }
    check("don't ask again: no later start asks", !Start(pc).asks() && !Start(pc).on());
    ++pc.text;
    check("... nor after a changed text", !Start(pc).asks() && !Start(pc).on());
    --pc.text;
    fs::remove(pc.mod());  // an update that emptied the mod folder
    check("... nor after an update that took the file away: it is put back", !Start(pc).asks() && get(pc.mod()) == get(pc.temp()));
    fs::remove(pc.temp());
    check("... nor with the file in the mod folder alone", !Start(pc).asks());
    {
        Pc other(work / "other", server.address());
        other.local = "another guid|c:\\users\\ben";
        fs::copy_file(pc.mod(), other.mod());
        check("... but on another PC the player is asked", Start(other).asks() && !Start(other).on());
        fs::rename(other.mod(), other.temp());
        check("... also when it lies in %temp% there", Start(other).asks());
    }
    check("without a yes nobody has knocked at the server", server.calls == 0);
    {
        Start s(pc);
        check("switched on in the settings: replaces it", s.answer(Answer::yes) && s.on() && get(pc.mod()).find("answer=yes\n") != std::string::npos && get(pc.mod()) == get(pc.temp()));
    }
    {
        Start s(pc);
        check("yes: not asked any more, on", !s.asks() && s.on());
        const std::string yes = get(pc.mod());
        fs::remove(pc.mod());
        check("yes: the mod folder's file is brought back from %temp%", Start(pc).on() && get(pc.mod()) == yes);
        put(pc.mod(), yes.substr(0, yes.size() / 2));
        check("yes: half a file is no consent", !Start(pc).on() && Start(pc).asks());
        put(pc.mod(), yes);
        ++pc.text;
        check("yes: another text asks anew", !Start(pc).on() && Start(pc).asks());
        --pc.text, pc.channel = Channel::finished;
        check("a finished release: off and silent with the yes of a preview", !Start(pc).on() && !Start(pc).asks());
        Start f(pc);
        check("... on when it is switched on there, and at its next start", f.answer(Answer::yes) && f.on() && Start(pc).on());
        pc.channel = Channel::preview;
        pc.local.clear();
        check("a PC that Windows does not name: no yes, and no question that leads to nothing", !Start(pc).on() && !Start(pc).asks() && !Start(pc).answer(Answer::yes));
    }
    pc.local = "guid|c:\\users\\annika";
    {
        const std::string before = get(pc.mod());
        const HANDLE held = CreateFileW(pc.mod().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        Start s(pc);
        check("the file is held by another program: off and silent, no yes is taken", !s.on() && !s.asks() && !s.answer(Answer::yes) && s.seen().lock == Lock::held);
        CloseHandle(held);
        check("... and what it knows is not lost", get(pc.mod()) == before && s.answer(Answer::yes) && s.on());
    }
    {
        Start s(pc);
        const HANDLE held = CreateFileW(pc.temp().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const bool said = s.answer(Answer::no);
        CloseHandle(held);
        check("a no while %temp% cannot be written: the player hears of it, and the no holds", !said && !s.on() && !Start(pc).on());
    }
    pc.address.clear();
    {
        Start s(pc);
        s.send();
        check("no address: no question, nothing on, no answer taken", !s.offered() && !s.asks() && !s.on() && !s.answer(Answer::yes) && s.show() == -1);
        s.keep({fault(vhfault::Kind::guard, "bank", "bank")});
        check("... and nothing kept, no folder made", !fs::exists(pc.queue()) && !fs::exists(pc.root / "mod" / "reports-preview"));
    }
    check("nobody has knocked in all of this", server.calls == 0);
    // the file of text 1, with its list of logs
    Pc old(work / "old", server.address());
    Consent c;
    c.answer = Answer::yes, c.text = 1, c.when = c.from = "2026-12-25_07-00-00", c.salt = "5a17", c.pc = pcMark(c.salt, old.local);
    std::string text = written(c);
    text = text.substr(0, text.size() - 71 - 7) + "log=2026-12-25_08-00-00 sent 1800000000 " + std::string(64, 'a') + " " + std::string(32, 'b') + " 0\n";
    text += "check=" + sha256(text) + "\n";
    put(old.mod(), text), put(old.temp(), text);
    Start s(old);
    check("the file of text 1 is read, and its yes no longer counts: asked anew", s.asks() && !s.on() && old.told.find("the yes is to an older text") != std::string::npos && get(old.mod()).find("log=") == std::string::npos, old.told);
}

static void sending(const fs::path& work, Server& server) {
    using vhfault::Kind;
    Pc pc(work / "pc", server.address());
    Start(pc).answer(Answer::yes);  // at 10-00-00
    pc.session("08"), pc.session("09"), pc.session("11"), pc.session("12", false);
    pc.running = "2026-12-25_13-00-00", pc.session("13");
    server.now = pc.seconds, server.knocks = server.whole = 0, server.bodies.clear(), server.wrong.clear(), server.way = LOSES_THE_ANSWER;
    Start(pc).send();
    check("only a session with a fault goes, begun after the yes and over; a lost confirmation does not count", server.whole == 1 && pc.waiting() == "11 " && pc.count() == 0 && server.last.find("c0000011") != std::string::npos, pc.told);
    server.way = FAULT, Start(pc).send(), server.way = LIES, Start(pc).send(), server.way = REDIRECTS, Start(pc).send();
    check("a fault, a wrong confirmation, a redirection: one request each and nothing counts", server.knocks == 4 && pc.waiting() == "11 " && pc.count() == 0, std::to_string(server.knocks));
    pc.going = false, Start(pc).send(), pc.going = true;
    check("you play already: none is begun", server.knocks == 4);
    server.way = KNOWS_IT;
    Start(pc).send();
    check("the server had it already: it has arrived", server.knocks == 5 && pc.waiting().empty() && !fs::exists(pc.queue()) && pc.count() == 1 && pc.sent() == "11 ", pc.told);
    check("each try was the same text, letter for letter, with the same number", server.bodies.size() == 5 && std::all_of(server.bodies.begin(), server.bodies.end(), [&](const std::string& b) { return b == server.bodies[0]; }));
    check("the player finds what was sent, word for word", get(pc.root / "mod" / "sent-reports" / "sent-2026-12-25_11-00-00.json") == server.body);
    for (const std::string& r : {server.last, server.question})
        check("nothing of the PC, its owner or the time is in a request", r.find("nnika") == std::string::npos && r.find("guid") == std::string::npos && r.find("Users") == std::string::npos && r.find("Cookie") == std::string::npos && r.find("2026") == std::string::npos && r.find("Repair") == std::string::npos, r);
    Consent c;
    read(get(pc.mod()), c);
    check("neither the mark of the PC nor its salt is", server.last.find(c.pc) == std::string::npos && server.last.find(c.salt) == std::string::npos);
    server.way = TAKES, server.knocks = 0;
    Start(pc).send(), fs::remove(pc.mod()), Start(pc).send();
    check("nothing goes twice, also when the mod folder was emptied", server.knocks == 0);

    // the faults of a session that did not crash, and one that did as well
    {
        Start s(pc);  // this is 13-00-00
        std::vector<vhfault::Fault> all;
        vhfault::add(all, fault(Kind::script, "nil", "taxi/main:212")), s.keep(all);
        check("a fault is kept while you play, of the running session", pc.waiting() == "13 " && s.seen().waiting == 1);
        const std::string first = get(pc.queue());
        s.keep(all);
        check("... the same again changes nothing", get(pc.queue()) == first);
        for (int i = 0; i < 4; ++i) vhfault::add(all, fault(Kind::script, "nil", "taxi/main:212"));
        for (const char* g : {"bank", "garage", "weather", "training", "uniforms"}) vhfault::add(all, fault(Kind::guard, g, g));
        s.keep(all), s.send();
        check("... and it does not go while it runs", server.knocks == 0 && pc.waiting() == "13 ");
    }
    pc.running = "2026-12-25_14-00-00";
    Start(pc).send();
    format::Value v;
    const std::string wrong = format::wrongIn(server.body, pc.version, &v);
    check("the next start sends it with its crash: five faults, the crash first, then the most frequent", server.knocks == 1 && wrong.empty() && v.at("faults")->items.size() == 5 && v.at("faults")->items[0].at("code")->s == "c0000013" && v.at("faults")->items[1].at("count")->n == 5, wrong + server.body);

    server.way = REFUSES, server.knocks = 0, pc.session("14"), pc.running = "2026-12-25_15-00-00";
    for (int i = 0; i < 3; ++i) Start(pc).send();
    check("one the server refuses is not sent again", server.knocks == 1 && pc.waiting().empty() && pc.count() == 2, pc.told);
    server.way = TAKES, server.knocks = 0;

    // broken files
    put(pc.root / "logs" / "VINCO_crash_2026-12-25_15-00-00.log", "VINCO crash report\r\nLast action: Annika\r\n");  // cut off, or of an older hook
    put(pc.root / "logs" / "VINCO_crash_2026-12-25_15-10-00.log", std::string("\0\xff\xfe", 3));
    put(pc.root / "logs" / "VINCO_crash_2026-12-25_15-20-00.log", crashReport("15", "1.0.0-preview-alpha", "  1.000 s  Annikas-car\r\n  1.000 s  garage:Annika\r\n  0.500 s  mod-on:somebodys-mod\r\n  0.100 s  row-own  (Annika's red car)\r\n"));
    put(pc.root / "logs" / "VINCO_crash_2026-12-25_15-30-00.log", crashReport("15", "0.9.0"));
    pc.running = "2026-12-25_16-00-00";
    Start(pc).send();
    check("broken crash reports and one of another version are left out; words that are none of ours do not go", server.knocks == 1 && server.body.find("nnika") == std::string::npos && server.body.find("somebodys") == std::string::npos && server.body.find("[\"row-own\", \"5s\"]") != std::string::npos, server.last);
    {
        Start s(pc);
        s.keep({fault(Kind::guard, "bank", "bank")});
    }
    const std::string good = get(pc.queue());
    pc.running = "2026-12-25_17-00-00", server.knocks = 0;
    std::string bad = good;
    bad.replace(bad.find("guard bank bank"), 15, "guard anna anna");
    put(pc.queue(), bad);
    Start(pc).send();
    check("a file changed by hand counts for nothing and goes", server.knocks == 0 && !fs::exists(pc.queue()) && pc.told.find("damaged") != std::string::npos);
    put(pc.queue(), good);
    const HANDLE held = CreateFileW(pc.queue().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    pc.session("16"), pc.running = "2026-12-25_18-00-00";
    Start(pc).send();
    CloseHandle(held);
    check("the file is held by another program: nothing goes, nothing is lost", server.knocks == 0 && get(pc.queue()) == good);
    Start(pc).send();
    check("... and at the next start it goes, with the crash of that session", server.knocks == 1 && server.body.find("c0000016") != std::string::npos && server.body.find("\"bank\"") != std::string::npos, server.body);

    pc.address = "http://127.0.0.1:1", pc.session("18"), pc.running = "2026-12-25_19-00-00";
    const ULONGLONG from = GetTickCount64();
    Start(pc).send();
    check("no server there: it ends by itself, the report waits", GetTickCount64() - from < 20000 && pc.waiting() == "18 " && pc.told.find("the next start tries again") != std::string::npos);
    check("every request kept to the format", server.wrong.empty(), server.wrong);
}

static void withdrawal(const fs::path& work, Server& server) {
    Pc pc(work / "pc", server.address());
    Start(pc).answer(Answer::yes);
    pc.session("11"), pc.session("12");
    pc.running = "2026-12-25_13-00-00", server.now = pc.seconds;
    const std::string yes = get(pc.mod());
    for (const bool ends : {false, true}) {  // a no, then the end of the menu
        server.way = WAITS, server.knocks = 0, server.waiting = false;
        put(pc.mod(), yes), put(pc.temp(), yes);
        Start s(pc);
        std::thread sends([&s] { s.send(); });
        for (int i = 0; i < 500 && !server.waiting; ++i) Sleep(10);
        const ULONGLONG from = GetTickCount64();
        if (ends) s.end();
        else check("withdrawn while a report is on its way: both files say no at once", s.answer(Answer::no) && get(pc.mod()) == get(pc.temp()) && get(pc.mod()).find("answer=no\n") != std::string::npos);
        sends.join();
        check(ends ? "the menu goes: the sending ends at once" : "withdrawn: the sending ends at once and no other report is begun", server.waiting && server.knocks == 1 && GetTickCount64() - from < 3000);
        check(ends ? "... what waits stays" : "... and what waited is deleted", pc.waiting() == (ends ? "11 12 " : "") && pc.count() == 0, pc.waiting());
        if (!ends) {
            s.keep({fault(vhfault::Kind::guard, "bank", "bank")});
            check("... nothing is kept after a no", !fs::exists(pc.queue()));
        }
    }
    server.way = TAKES;
}

// The seven days: this PC's lock and the server's, and that neither opens again.
static void sevenDays(const fs::path& work, Server& server) {
    constexpr long long kOut = 1800000000 - 3600, kEnd = kOut + kOpenFor;
    const auto at = [&](long long time) {  // a PC with a yes and one report that is due, at this time
        auto pc = std::make_unique<Pc>(work / "pc", server.address());
        Start(*pc).answer(Answer::yes);
        pc->session("11"), pc->running = "2026-12-25_12-00-00";
        pc->seconds = time, server.now = time, server.says = 0, server.refuses = false, server.way = TAKES;
        server.calls = server.asked = server.knocks = 0;
        return pc;
    };
    {
        auto pc = at(kEnd - 1);
        Start(*pc).send();
        check("a second before the end: asked, and the report goes", server.asked == 1 && server.knocks == 1 && pc->count() == 1, pc->told);
        const std::string& q = server.question;
        check("the question holds the version and nothing else", q.find("GET /v1/open/1.0.0-preview-alpha HTTP/1.1\r\n") == 0);
        server.calls = 0;
        Start(*pc).send();
        check("nothing is due: nobody is asked", server.calls == 0);
    }
    {
        auto pc = at(kEnd);
        put(pc->queue(), vhfault::written({{"2026-12-25_11-00-00", "0123456789abcdef", {fault(vhfault::Kind::guard, "bank", "bank")}}}));
        Start s(*pc);
        s.send(), s.keep({fault(vhfault::Kind::guard, "bank", "bank")});
        check("at the end: no connection, locked, the answer is kept, what waited is deleted", server.calls == 0 && !s.on() && s.seen().lock == Lock::over && s.seen().agreed && !fs::exists(pc->queue()));
        pc->seconds = kOut + 10;
        Start back(*pc);
        back.send();
        check("the clock is put back: it stays over", server.calls == 0 && back.seen().lock == Lock::over && !back.on());
        // the next version: the yes counts, the old fault does not go
        pc->version = server.version = "1.1.0", pc->released = "2027-02-15T07:00:00Z", pc->seconds = 1800000000 + 31 * 86400 + 5, server.now = pc->seconds;
        pc->running = "2026-12-25_12-30-00";
        Start next(*pc);
        next.send();
        check("the next version: the yes still counts and nobody is asked, but what was left never goes", next.on() && !next.asks() && server.calls == 0);
        put(pc->root / "logs" / "VINCO_crash_2026-12-25_12-30-00.log", crashReport("12", "1.1.0")), pc->running = "2026-12-25_13-00-00";
        Start(*pc).send();
        check("... only what began with it", server.knocks == 1 && pc->count() == 1, pc->told);
        pc->version = server.version = "1.0.0-preview-alpha", pc->released = Pc::kOut, pc->seconds = kOut + 10;
        check("... and going back to the old version opens nothing", !Start(*pc).on());
    }
    {
        auto pc = at(kOut + 86400);  // an update while something waits
        server.way = FAULT;
        Start(*pc).send();
        const bool waited = pc->waiting() == "11 ";
        pc->version = "1.0.1-preview-alpha", server.way = TAKES, server.knocks = 0;
        Start(*pc).send();
        check("a fault of an older version never goes with a newer one", waited && server.knocks == 0 && pc->waiting().empty());
    }
    {
        Pc pc(work / "new", server.address());
        pc.seconds = kEnd;
        check("over: a new player is not asked", !Start(pc).asks());
        pc.seconds = kOut + 10;
        check("... nor with the clock put back", !Start(pc).asks() && !Start(pc).on());
        for (const char* t : {"", "soon", "2027-01-15T07:00:00+01:00"}) {
            Pc p(work / "new", server.address());
            p.released = t;
            check(std::string("no usable release time: locked, not asked: ") + t, !Start(p).asks() && Start(p).seen().lock == Lock::noTime);
        }
        Pc early(work / "new", server.address());
        early.seconds = kOut - 1;
        check("before the release: locked", !Start(early).asks() && Start(early).seen().lock == Lock::clock);
        early.seconds = kOut;
        check("... and open from it on", Start(early).asks());
    }
    {
        auto pc = at(kOut + 3 * 86400);
        Start{*pc};
        pc->seconds = kOut + 86400;
        Start s(*pc);
        s.send();
        check("the clock was put back within the seven days: locked until it is right again", server.calls == 0 && s.seen().lock == Lock::clock);
        pc->seconds = kOut + 3 * 86400 + 1;
        Start(*pc).send();
        check("... then it goes on", pc->count() == 1);
    }
    {
        auto pc = at(kEnd - 100);
        Start s(*pc);
        pc->ticks += 99000, pc->seconds = kOut + 5;
        check("the clock is put back while the game runs: time goes on", s.on());
        pc->ticks += 1000;
        check("... and ends on time, for good", !s.on() && !Start(*pc).on() && s.seen().lock == Lock::over);
    }
    {
        auto pc = at(kOut + 86400);
        server.now = kEnd;  // the server knows that this PC is days behind
        Start(*pc).send();
        check("this PC's clock is behind, the server's yes says so: nothing goes, and it is over", pc->count() == 0 && !Start(*pc).on() && server.knocks == 0);
    }
    for (const int says : {2, 3}) {
        auto pc = at(kOut + 86400);
        server.says = says;
        Start(*pc).send();
        check(says == 2 ? "the server says closed: nothing goes, the next start asks again" : "an answer that is none: nothing goes, the next start asks again", server.asked == 1 && server.knocks == 0 && pc->waiting() == "11 " && Start(*pc).on());
        server.says = 0;
        Start(*pc).send();
        check("... and then it goes", pc->count() == 1);
    }
    for (const int status : {200, 403, 413, 429, 503}) {
        auto pc = at(kOut + 86400);
        server.way = QUOTA, server.quota = status;
        Start(*pc).send();
        server.way = TAKES;
        check("a quota is used up, a page of the provider with " + std::to_string(status) + ": not sent, not refused, not over", server.knocks == 1 && pc->waiting() == "11 " && Start(*pc).on(), pc->told);
        Start(*pc).send();
        check("... the next start sends it", pc->count() == 1);
    }
    for (const bool atReport : {false, true}) {
        auto pc = at(kOut + 86400);
        atReport ? void(server.refuses = true) : void(server.says = 1);
        Start(*pc).send();
        check(atReport ? "the report is refused as over" : "the server says over", server.knocks == (atReport ? 1 : 0) && pc->count() == 0 && !fs::exists(pc->queue()));
        server.calls = 0, server.says = 0, server.refuses = false;
        Start s(*pc);
        s.send();
        check("... it is remembered: no further connection", server.calls == 0 && s.seen().lock == Lock::over && !s.asks());
    }
    {
        auto pc = at(kEnd);
        Start{*pc};
        std::string text = get(pc->mod());
        text.replace(text.find("over="), 5, "ovre=");
        put(pc->mod(), text), put(pc->temp(), text);
        pc->seconds = kOut + 10;
        Start s(*pc);
        s.send();
        check("both files changed by hand: the yes is gone with them, nothing goes", !s.on() && server.calls == 0);
        auto one = at(kEnd);
        Start{*one};
        put(one->mod(), text), one->seconds = kOut + 10;
        check("one of them changed: the other still knows that it is over", !Start(*one).asks() && Start(*one).seen().lock == Lock::over);
    }
    {
        auto pc = at(kEnd + 5);
        Start s(*pc);
        check("over: a yes is taken for the next version, nothing goes", s.answer(Answer::no) && s.answer(Answer::yes) && !s.on() && s.seen().agreed);
        s.send();
        check("... no connection", server.calls == 0);
    }
}

// The server has no room: the reports wait, and on another day they go by themselves.
static void noRoom(const fs::path& work, Server& server) {
    constexpr long long kOut = 1800000000 - 3600, kEnd = kOut + kOpenFor, kDay = 86400;
    const auto fresh = [&](long long time) {  // a yes and two reports that are due
        auto pc = std::make_unique<Pc>(work / "pc", server.address());
        pc->seconds = time;
        Start(*pc).answer(Answer::yes);
        pc->session("11"), pc->session("12"), pc->running = "2026-12-25_13-00-00", pc->told.clear();
        server.now = time, server.says = 4, server.again = 7200, server.refuses = false, server.way = TAKES, server.calls = server.asked = server.knocks = 0;
        return pc;
    };
    {
        auto pc = fresh(kOut + kDay);
        Start s(*pc);
        s.send();
        const Seen seen = s.seen();
        check("full: asked once, nothing goes, both wait", server.asked == 1 && server.knocks == 0 && pc->waiting() == "11 12 " && seen.waiting == 2 && seen.again == pc->seconds + 7200 && seen.on, pc->told);
        pc->session("13"), pc->running = "2026-12-25_14-00-00", pc->seconds += 7199, server.calls = server.asked = 0;
        Start(*pc).send();
        check("a start before that time: nobody is asked, the new one waits as well", server.calls == 0 && pc->waiting() == "11 12 13 ", pc->told);
        pc->seconds += 1, server.now = pc->seconds, server.again = kDay;
        Start(*pc).send();
        check("... at that time: asked again; full for a second day", server.asked == 1 && server.knocks == 0 && pc->waiting() == "11 12 13 ");
        pc->seconds += kDay, server.now = pc->seconds, server.says = 0;
        Start u(*pc);
        u.send();
        check("... then all go by themselves, the oldest first", server.knocks == 3 && pc->sent() == "11 12 13 " && u.seen().waiting == 0 && server.last.find("c0000013") != std::string::npos, pc->told);
        server.calls = 0;
        Start(*pc).send();
        check("... and none twice", server.calls == 0);
    }
    for (const bool storage : {false, true}) {  // it is full only when the first report knocks; or the storage is
        auto pc = fresh(kOut + kDay);
        storage ? void(server.says = 5) : void((server.says = 0, server.way = FULL));
        Start(*pc).send();
        check(storage ? "the storage is full: the same" : "full when the first one comes: the same, the second does not even try", server.knocks == (storage ? 0 : 1) && pc->waiting() == "11 12 ", pc->told);
    }
    {
        auto pc = fresh(kEnd - 3600);
        Start(*pc).send();
        pc->seconds = kEnd, server.says = 0, server.calls = 0;
        Start s(*pc);
        s.send();
        check("the seven days end while they wait: they never go and are deleted", server.calls == 0 && !fs::exists(pc->queue()) && s.seen().waiting == 0);
        auto now = fresh(kEnd - 1);
        Start t(*now);
        t.send(), now->ticks += 1000;
        check("... also when that happens while the game runs", !t.on() && !fs::exists(now->queue()));
    }
    {
        auto pc = fresh(kOut + kDay);
        Start s(*pc);
        s.send();
        check("a no while they wait deletes them, and nothing else", s.answer(Answer::no) && !fs::exists(pc->queue()) && fs::exists(pc->root / "logs" / "VINCO_crash_2026-12-25_11-00-00.log"));
        server.says = 0, server.calls = 0;
        s.answer(Answer::yes), s.send();
        check("... and a new yes does not bring them back", server.calls == 0);
        auto gone = fresh(kOut + kDay);
        Start(*gone).send();
        fs::remove(gone->mod()), fs::remove(gone->temp());
        check("the files with the yes are gone: what waits goes, too", !Start(*gone).on() && !fs::exists(gone->queue()));
    }
    {
        auto pc = fresh(kOut + kDay);
        server.again = 40 * kDay;
        Start s(*pc);
        s.send();
        check("a day is the longest that a word of the server counts", s.seen().again == pc->seconds + kDay);
        // this PC's clock is two days ahead of the server: what counts is how long, not when
        auto ahead = fresh(kOut + 3 * kDay);
        server.now = kOut + kDay;
        Start a(*ahead);
        a.send();
        check("this PC's clock is ahead: it waits as long as the server said", a.seen().again == ahead->seconds + 7200);
        ahead->seconds += 7200, server.says = 0, server.calls = 0, server.now = ahead->seconds;
        Start(*ahead).send();
        check("... and then they go", server.knocks == 2);
        // it was far ahead when that was written, and is right now: the time in the file is more than a day away
        auto back = fresh(kOut + kDay);
        Start(*back).send();
        Consent c;
        read(get(back->mod()), c), c.again = c.seen + 3 * kDay;
        put(back->mod(), written(c)), put(back->temp(), written(c)), server.says = 0, server.calls = 0;
        Start(*back).send();
        check("a time that is more than a day away does not keep them", server.knocks == 2);
    }
    {
        auto pc = fresh(kOut + kDay);
        server.says = 0, pc->running = "2026-12-25_23-00-00";
        for (int h = 13; h < 23; ++h) pc->session(std::to_string(h));
        pc->pause = 100;
        const ULONGLONG from = GetTickCount64();
        Start(*pc).send();
        check("a few in one start, with a pause between them", server.knocks == static_cast<int>(kPerStart) && GetTickCount64() - from >= 100 * (kPerStart - 1));
        pc->pause = 0;
        Start(*pc).send(), Start(*pc).send();
        check("... the rest in the next ones, and the newest ten stay for the player", server.knocks == 12 && pc->count() == 12 && pc->sent() == "13 14 15 16 17 18 19 20 21 22 ", pc->sent());
        pc->running = "2026-12-26_10-00-00", server.says = 4;
        for (int i = 10; i < 40; ++i) put(pc->root / "logs" / ("VINCO_crash_2026-12-25_23-50-" + std::to_string(i) + ".log"), crashReport("23", pc->version));
        Start s(*pc);
        s.send();
        check("very many wait: the oldest are left out", s.seen().waiting == kWaitingMost);
    }
    {
        auto pc = fresh(kOut + kDay);
        server.says = 3;
        Start s(*pc);
        s.send();
        check("no clear answer is not a full server: the next start asks", s.seen().again == 0 && pc->waiting() == "11 12 ");
    }
    server.says = 0, server.way = TAKES;
}

// "Show what would be sent": the file the player reads is the text of the request, byte for byte, and writing it asks no server.
static void shown(const fs::path& work, Server& server) {
    Pc pc(work / "shown", server.address());
    const fs::path folder = pc.root / "mod" / "reports-preview";
    const auto of = [&folder](const char* hour, bool words = false) { return get(folder / ((words ? "explained-2026-12-25_" : "would-send-2026-12-25_") + std::string(hour) + "-00-00" + (words ? ".txt" : ".json"))); };
    server.way = TAKES, server.says = 0, server.refuses = false, server.calls = 0, server.knocks = 0, server.whole = 0, server.now = pc.seconds, server.bodies.clear();
    pc.running = "2026-12-25_09-00-00";
    {
        Start s(pc);
        check("show: no fault yet, nothing is written and no folder stays", s.show() == 0 && !fs::exists(folder) && server.calls == 0);
    }
    pc.session("07"), pc.session("08");
    {
        Start s(pc);
        check("show, before any answer: the last crash, as an example", s.show() == 1 && of("08").find("c0000008") != std::string::npos && format::wrongIn(of("08"), pc.version).empty() && !s.on(), pc.files("reports-preview"));
        const std::string words = of("08", true);
        check("... with the words beside it: what the codes mean, the row's label, and that it is an example", words.compare(0, 10, "An example") == 0 && words.find("Repair") != std::string::npos && words.find("is never sent") != std::string::npos, words);
        check("... no word to any server, no answer changed, nothing kept", server.calls == 0 && s.asks() && !fs::exists(pc.queue()) && get(pc.mod()).find("answer=none\n") != std::string::npos);
        put(folder / "my notes.txt", "mine");
        s.keep({fault(vhfault::Kind::script, "nil", "taxi/main:212")});
        check("... a fault of this session comes first, still stored nowhere, and a file of the player stays", s.show() == 1 && of("09").find("taxi/main:212") != std::string::npos && !fs::exists(folder / "would-send-2026-12-25_08-00-00.json") && !fs::exists(pc.queue()) && get(folder / "my notes.txt") == "mine", pc.files("reports-preview"));
    }
    Start(pc).answer(Answer::yes);  // at 10-00-00
    for (const char* hour : {"11", "12", "13"}) pc.session(hour);
    pc.running = "2026-12-25_14-00-00", server.says = 4, server.again = 3600;
    Start(pc).send();
    Start s(pc);
    check("show, with a yes: what waits", s.show() == 3 && of("12", true).compare(0, 9, "This goes") == 0, pc.files("reports-preview"));
    std::vector<std::string> seen;
    for (const char* hour : {"11", "12", "13"}) seen.push_back(of(hour));
    server.says = 0, pc.seconds += 3600, server.now = pc.seconds;
    Start(pc).send();
    check("... and each request carries the text that was shown, byte for byte", server.bodies == seen);
    check("... as the copy of what was sent says, too", get(pc.root / "mod" / "sent-reports" / "sent-2026-12-25_12-00-00.json") == seen[1]);
    Pc none(work / "shown-none", server.address());
    Setup setup = none.setup();
    setup.shown.clear();
    Reports r;
    r.begin(std::move(setup));
    check("show: without a folder for it nothing is written", r.show() == -1);
}

// Three PCs behind one address, four reports each, and the server takes ten an hour from one sender.
static void oneAddress(const fs::path& work, Server& server) {
    std::vector<std::unique_ptr<Pc>> house;
    for (int i = 0; i < 3; ++i) {
        house.push_back(std::make_unique<Pc>(work / ("house" + std::to_string(i)), server.address()));
        Start(*house.back()).answer(Answer::yes);
        for (const char* t : {"11", "12", "13", "14"}) house.back()->session(t);
        house.back()->running = "2026-12-25_15-00-00";
    }
    server.now = house[0]->seconds, server.says = 0, server.refuses = false, server.way = ONE_SENDER, server.room = 10, server.calls = server.asked = server.knocks = 0;
    for (const auto& pc : house) Start(*pc).send();
    check("three PCs behind one address: ten arrive, the third stops at the first no", house[0]->count() == 4 && house[1]->count() == 4 && house[2]->count() == 2 && server.knocks == 11, house[2]->told);
    for (int i = 0; i < 4; ++i) Start(*house[2]).send();
    check("... that is later and nothing else: not refused, not over, not a full day", Start(*house[2]).on() && house[2]->waiting() == "13 14 " && Start(*house[2]).seen().again == 0, house[2]->told);
    server.room = 10, server.knocks = 0;
    for (const auto& pc : house) Start(*pc).send();
    check("... an hour later the two that were left arrive, and nothing twice", house[2]->count() == 4 && server.knocks == 2, house[2]->told);
    server.way = TAKES;
}

// ---- the real server
struct Node {
    PROCESS_INFORMATION p{};
    HANDLE input = nullptr, output = nullptr;
    std::string released;
    int port = 0;
    explicit Node(const fs::path& script) {
        SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
        HANDLE childIn = nullptr, childOut = nullptr;
        CreatePipe(&childIn, &input, &inherit, 0), CreatePipe(&output, &childOut, &inherit, 0);
        SetHandleInformation(input, HANDLE_FLAG_INHERIT, 0), SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOW s{};
        s.cb = sizeof s, s.dwFlags = STARTF_USESTDHANDLES, s.hStdInput = childIn, s.hStdOutput = childOut, s.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        const std::time_t now = std::time(nullptr);
        std::tm utc{};
        gmtime_s(&utc, &now);
        char opened[32];
        std::strftime(opened, sizeof opened, "%Y-%m-%dT%H:%M:%SZ", &utc);
        released = opened;
        SetEnvironmentVariableA("SWITCH", "on"), SetEnvironmentVariableA("VERSIONS", ("{\"1.0.0-preview-alpha\":{\"opened\":\"" + released + "\"}}").c_str());
        std::wstring line = L"node.exe \"" + script.wstring() + L"\" 0 --exit-with-input";
        const bool runs = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p) != FALSE;
        CloseHandle(childIn), CloseHandle(childOut);
        std::string said;
        char c;
        for (DWORD got = 0; runs && ReadFile(output, &c, 1, &got, nullptr) && got && c != '\n';) said += c;
        if (said.compare(0, 6, "ready ") == 0) port = std::atoi(said.c_str() + 6);
    }
    ~Node() {
        CloseHandle(input), CloseHandle(output);  // its input ends, and so does it
        if (p.hProcess) WaitForSingleObject(p.hProcess, 5000), CloseHandle(p.hProcess), CloseHandle(p.hThread);
    }
};
static void withRealServer(const fs::path& work, const std::string& port, const std::string& released) {
    using vhfault::Kind;
    Pc pc(work / "pc", "http://127.0.0.1:" + port);
    pc.released = released, pc.seconds = std::time(nullptr);
    Start(pc).answer(Answer::yes);
    pc.running = "2026-12-25_13-00-00", pc.session("11");
    {
        Start s(pc);
        std::vector<vhfault::Fault> all;
        vhfault::add(all, fault(Kind::script, "nil", "taxi/main:212")), vhfault::add(all, fault(Kind::guard, "bank", "bank")), vhfault::add(all, fault(Kind::stall, "250", "menu+ff"));
        s.keep(all);
    }
    pc.running = "2026-12-25_14-00-00";
    const std::string kept = get(pc.queue()), answer = get(pc.mod());
    Start(pc).send();
    check("the real server: takes a crash and a session with every other kind of fault", pc.count() == 2 && pc.sent() == "11 13 ", pc.told);
    // the confirmation is lost: the files of before the sending come back
    put(pc.queue(), kept), put(pc.mod(), answer), put(pc.temp(), answer);
    fs::remove(pc.root / "logs" / "VINCO_crash_2026-12-25_11-00-00.log");
    Start(pc).send();
    check("the real server: the same request once more counts as arrived", pc.count() == 1 && pc.waiting().empty(), pc.told);
    // everything at its largest
    pc.session("14"), pc.running = "2026-12-25_15-00-00";
    std::vector<vhfault::Fault> five;
    for (const char* code : {"nil", "call", "type", "args", "memory"}) {
        vhfault::Fault f = fault(Kind::script, code, "speed-records/main:99999");
        f.how.mods = vhfault::ownModsOf({std::begin(vhmods::kOwnMods), std::end(vhmods::kOwnMods)}), f.count = 999, f.stack.assign(12, "windows+ffffffff"), f.trail.assign(30, {"mod-off:speed-records", "long"});
        five.push_back(f);
    }
    put(pc.queue(), vhfault::written({{"2026-12-25_13-30-00", "00112233445566aa", five}}));
    Start(pc).send();
    check("the real server: the largest one", pc.sent().find("14 ") != std::string::npos && pc.count() == 3, pc.told);
    Pc wrong(work / "wrong", pc.address);
    wrong.version = "9.9.9", wrong.released = pc.released, wrong.seconds = pc.seconds;
    Start(wrong).answer(Answer::yes);
    wrong.session("11"), wrong.running = pc.running;
    Start(wrong).send();
    check("the real server: a version that nobody opened is refused", wrong.count() == 0 && wrong.told.find("does not say that it is open") != std::string::npos, wrong.told);
}

// reportsruntest <source> <work folder> [<port> <time of release>]: with the last two only the part with the real server, against one that runs already
// (server/test-reports/runtime_test.mjs). Its reports can be read there.
int main(int argc, char** argv) {
    if (argc == 5) {
        WSADATA d;
        (void)WSAStartup(MAKEWORD(2, 2), &d);
        withRealServer(argv[2], argv[3], argv[4]);
        printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
        return g_fail ? 1 : 0;
    }
    if (argc < 3) return printf("reportsruntest <source> <work folder>\n"), 2;
    const fs::path work = argv[2];
    {
        Server server;
        consent(work, server), sending(work, server), withdrawal(work, server), sevenDays(work, server), noRoom(work, server), shown(work, server), oneAddress(work, server);
    }
    if (const Node node(fs::path(argv[1]) / "server" / "test-reports" / "local.mjs"); node.port) withRealServer(work, std::to_string(node.port), node.released);
    else printf("left out: the real server (Node did not start)\n");
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
