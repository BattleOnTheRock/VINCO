// Test reports, the pure part (menu/test_reports.h): the answer's file, what two files say together, the seven days, which sessions go, the
// address and what counts as a confirmation. No network, no folder. What is sent: faultstest.cpp.
#include <cstdio>
#include <string>

#include "../menu/test_reports.h"

using namespace vhreports;
static int g_pass = 0, g_fail = 0;
static void check(const std::string& what, bool ok, const std::string& note = "") {
    ok ? ++g_pass : ++g_fail;
    if (!ok) printf("FAIL: %s%s%s\n", what.c_str(), note.empty() ? "" : ": ", note.c_str());
}

static const std::string kHere = "guid-1|c:\\users\\ann", kThere = "guid-2|c:\\users\\ann";
static Consent made(Answer a, const std::string& when = "2026-12-25_10-00-00", const std::string& local = kHere, Channel channel = Channel::preview, int text = kText) {
    Consent c;
    c.answer = a, c.text = text, c.channel = channel, c.when = c.from = when, c.salt = "5a17", c.pc = pcMark(c.salt, local);
    return c;
}
static File file(const Consent& c) { return {File::there, written(c)}; }
static const File kNone;

static void answers() {
    Consent c = made(Answer::yes), r;
    c.sent = 7;
    const std::string text = written(c);
    check("file: read as written", read(text, r) && written(r) == text && r.sent == 7);
    bool any = false;
    for (size_t n = 0; n < text.size(); ++n) any |= read(text.substr(0, n), r);
    check("file: cut off anywhere it counts for nothing", !any);
    std::string other = written(made(Answer::no));
    other.replace(other.find("answer=no"), 9, "answer=yes");
    check("file: a no made into a yes by hand counts for nothing", !read(other, r) && r.answer == Answer::none);
    check("file: the values of this PC are not in it", text.find("guid") == std::string::npos && text.find("users") == std::string::npos);

    const auto of = [](const File& mod, const File& temp, Channel ch = Channel::preview, const std::string& local = kHere, int t = kText) { return decide(mod, temp, local, ch, t); };
    const auto asked = [](const Decision& d) { return d.ask && !d.on; };
    const auto silent = [](const Decision& d) { return !d.ask && !d.on; };
    const File yes = file(made(Answer::yes)), no = file(made(Answer::no)), never = file(made(Answer::never)), broken{File::there, "answer=yes\n"}, held{File::held, ""};
    check("none: asked", asked(of(kNone, kNone)));
    check("yes in the mod folder", of(yes, kNone).on && !of(yes, kNone).ask && !of(yes, kNone).copyBack);
    check("yes only in %temp%: counts and is copied back", of(kNone, yes).on && of(kNone, yes).copyBack);
    check("no: asked again at the next start, from either place", asked(of(no, no)) && asked(of(kNone, no)));
    check("the mod folder comes first", asked(of(no, yes)));
    const File later = file(made(Answer::no, "2026-12-26_10-00-00")), laterNever = file(made(Answer::never, "2026-12-26_10-00-00")), laterYes = file(made(Answer::yes, "2026-12-26_10-00-00"));
    check("a newer no in %temp% ends an older yes (an old copy of the mod folder)", asked(of(yes, later)) && of(yes, later).copyBack);
    check("a newer yes in %temp% does not end a no", asked(of(no, laterYes)) && silent(of(never, laterYes)));
    check("damaged: no consent, asked, and a yes in %temp% does not help", asked(of(broken, kNone)) && asked(of(broken, yes)) && asked(of(kNone, broken)));
    check("held by another program: neither asked nor sent", silent(of(held, yes)) && silent(of(yes, held)));
    check("another PC: no consent, asked", asked(of(yes, kNone, Channel::preview, kThere)) && asked(of(kNone, yes, Channel::preview, kThere)));
    check("the mod folder of a friend: the own answer in %temp% counts", of(file(made(Answer::yes, "2026-12-25_10-00-00", kThere)), yes).on);
    check("Windows does not say which PC this is: no yes counts", !of(yes, yes, Channel::preview, "").on);
    check("an older text: asked anew", asked(of(yes, yes, Channel::preview, kHere, kText + 1)));

    // "Don't ask again"
    check("never: not asked, nothing sent", silent(of(never, never)));
    check("never: one of the two files is enough", silent(of(never, kNone)) && silent(of(kNone, never)) && of(kNone, never).copyBack && silent(of(broken, never)));
    check("never: a changed text does not ask", silent(of(never, never, Channel::preview, kHere, kText + 5)));
    check("never: said later than a yes", silent(of(yes, laterNever)));
    check("never: a yes from the settings replaces it", of(laterYes, never).on);
    check("never: copied to another PC it does not count there", asked(of(never, kNone, Channel::preview, kThere)) && asked(of(kNone, never, Channel::preview, kThere)));
    check("never: read as written", read(never.text, r) && r.answer == Answer::never);

    // a finished release
    const File here = file(made(Answer::yes, "2026-12-25_10-00-00", kHere, Channel::finished));
    for (const File& f : {kNone, yes, no, never, broken}) check("finished: off and never asked, whatever a preview left", silent(of(f, f, Channel::finished)));
    check("finished: on when it was switched on there", of(here, here, Channel::finished).on);
    check("finished: an older text does not count, and nobody is asked", silent(of(here, here, Channel::finished, kHere, kText + 1)));

    Consent two = made(Answer::yes);
    two.sent = 3;
    check("what was sent is known from either place", of(yes, file(two)).consent.sent == 3 && of(file(two), yes).consent.sent == 3);
    // The file of text 1 had a list of logs, with the hash and the receipt of each.
    std::string old = written(made(Answer::yes, "2026-12-25_10-00-00", kHere, Channel::preview, 1));
    old = old.substr(0, old.size() - 71) + "log=2026-12-25_11-00-00 sent 1800000000 " + std::string(64, 'a') + " " + std::string(32, 'b') + " 0\n";
    old += "check=" + sha256(old) + "\n";
    check("the file of text 1 is read without an error, and its yes counts as none", read(old, r) && r.answer == Answer::yes && r.text == 1 && asked(of({File::there, old}, {File::there, old})) && kText == 2);
    check("... its never still holds", silent(of(file(made(Answer::never, "2026-12-25_10-00-00", kHere, Channel::preview, 1)), kNone)));
}

// The first of the two locks. All times are UTC seconds; no zone and no summer time is asked anywhere.
static void sevenDays() {
    check("time: known ones", utcSeconds("2026-12-25T18:00:00Z") == 1798221600 && utcSeconds("2027-01-01T00:00:00Z") == 1798761600 && utcSeconds("2028-02-29T23:59:59Z") == 1835481599 && utcSeconds("2028-03-01T00:00:00Z") == 1835481600);
    for (const char* bad : {"", "2026-12-25", "2026-12-25 18:00:00", "2026-12-25T18:00:00", "2026-12-25T18:00:00+01:00", "2027-02-29T00:00:00Z", "2026-13-01T00:00:00Z", "2026-00-01T00:00:00Z", "2026-12-25T24:00:00Z", "1970-01-01T00:00:00Z", "2026-12-25T18:00:00Z ", "x026-12-25T18:00:00Z"})
        check(std::string("time: not one: ") + bad, utcSeconds(bad) == -1 && lockAt(bad, 1798221600, 0) == Lock::noTime);
    const std::string out = "2027-03-26T18:00:00Z";  // the clocks change in these seven days: 168 hours all the same
    const long long at = utcSeconds(out);
    check("seven days are 168 hours", kOpenFor == 168 * 3600);
    check("a second before the release, at it", lockAt(out, at - 1, 0) == Lock::clock && lockAt(out, at, 0) == Lock::open);
    check("a second before the end, at it, long after", lockAt(out, at + kOpenFor - 1, 0) == Lock::open && lockAt(out, at + kOpenFor, 0) == Lock::over && lockAt(out, at + 9 * kOpenFor, 0) == Lock::over);
    check("a clock that is a little slow does not lock, and gets no day more by it", lockAt(out, at + 100, at + 100 + kSlack) == Lock::open && lockAt(out, at + kOpenFor - 5, at + kOpenFor) == Lock::over);
    check("the clock was put back: locked, and over stays over", lockAt(out, at + 100, at + 101 + kSlack) == Lock::clock && lockAt(out, at + 100, at + kOpenFor) == Lock::over && lockAt(out, 0, at + kOpenFor) == Lock::over);
    check("the name of a version", versionId("1.0.0", "Preview Alpha") == "1.0.0-preview-alpha" && versionId("1.1.0", "") == "1.1.0");

    const std::string v = "1.0.0-preview-alpha";
    long long now = 0;
    const auto says = [&](int status, const std::string& t) { return now = 0, verdict(status, t, v, now); };
    check("the server's yes", says(200, "{\"ok\":true,\"version\":\"" + v + "\",\"open\":true,\"now\":1798221600}") == Says::open && now == 1798221600);
    check("over", says(200, "{\"ok\":true,\"version\":\"" + v + "\",\"open\":false,\"why\":\"over\",\"now\":1}") == Says::over && says(403, "{\"ok\":true,\"version\":\"" + v + "\",\"open\":false,\"why\":\"over\",\"now\":1}") == Says::over);
    for (const std::string& t : std::vector<std::string>{std::string(), std::string("<html>open</html>"), std::string("{\"ok\":true}"), "{\"ok\":true,\"version\":\"1.1.0\",\"open\":true,\"now\":5}", "{\"ok\":true,\"version\":\"" + v + "\",\"open\":true}",
                                 "{\"ok\":true,\"version\":\"" + v + "\",\"open\":\"yes\",\"now\":5}", "{\"ok\":true,\"version\":\"" + v + "\",\"open\":false,\"why\":\"closed\",\"now\":5}", "{\"ok\":true,\"version\":\"1.1.0\",\"open\":false,\"why\":\"over\",\"now\":5}"})
        check("no clear yes: " + t, says(200, t) == Says::nothing);
    check("a yes with another status is none", says(403, "{\"ok\":true,\"version\":\"" + v + "\",\"open\":true,\"now\":5}") == Says::nothing && says(500, "{\"ok\":true,\"version\":\"" + v + "\",\"open\":true,\"now\":5}") == Says::nothing);

    long long again = 0;
    const std::string full = "{\"ok\":true,\"version\":\"" + v + "\",\"open\":false,\"why\":\"full_today\",\"now\":100,\"again_at\":";
    check("full for today, as an answer to the question and to a report", verdict(200, full + "200}", v, now, &again) == Says::full && now == 100 && again == 200 && verdict(507, full + "300}", v, now, &again) == Says::full && again == 300);
    check("full without a time, or with one that has passed, or for another version, is no clear word", says(507, full + "100}") == Says::nothing && says(507, full + "\"x\"}") == Says::nothing && verdict(507, full + "200}", "1.1.0", now) == Says::nothing && says(403, full + "200}") == Says::nothing);
    Consent w = made(Answer::yes), back;
    w.again = 1000;
    check("until when the server is not asked is in the file", read(written(w), back) && back.again == 1000);
    check("waiting: until then, and a day at most", waits(w, 999) && !waits(w, 1000) && !waits(w, 999 - kWaitMost));

    Consent c = made(Answer::yes), r;
    c.seen = 1798221600, c.version = v, setOver(c, "0.9.0"), setOver(c, "0.9.0");
    check("the file keeps the time, the version and what is over", read(written(c), r) && r.seen == c.seen && r.version == v && r.over == std::vector<std::string>{"0.9.0"});
    Consent t = made(Answer::yes);
    t.seen = c.seen + 5, t.version = "1.1.0", setOver(t, "0.8.0");
    const Decision both = decide(file(c), file(t), kHere, Channel::preview);
    check("both files together: the later time, and all that is over", both.consent.seen == t.seen && both.consent.version == "1.1.0" && isOver(both.consent, "0.9.0") && isOver(both.consent, "0.8.0"));
    Consent none = made(Answer::none);
    none.seen = 7;
    const Decision d = decide(file(none), kNone, kHere, Channel::preview);
    check("a file without an answer: asked, and it knows the time", d.ask && !d.on && d.consent.seen == 7 && decide(file(none), file(made(Answer::yes)), kHere, Channel::preview).on);
    std::string text = written(c);
    text.replace(text.find("over=0.9.0\n"), 11, "");
    check("a line taken out by hand: the whole file counts for nothing", !read(text, r));
}

static void sessions() {
    check("names", sessionOf("VINCOHook_2026-12-25_03-20-11.log") == "2026-12-25_03-20-11" && sessionOf("VINCO_crash_2026-12-25_03-20-11.log").empty() &&
                       sessionOf("VINCOHook_2026-12-25_03-20-1x.log").empty() && sessionOf("VINCOHook_2026-12-25_03-20-11.log.part").empty() && sessionOf("").empty());
    check("the files for the player", stampIn("sent-2026-12-25_03-20-11.json", "sent-", ".json") == "2026-12-25_03-20-11" && stampIn("sent-2026-12-25_03-20-11.txt", "sent-", ".json").empty() && stampIn("my notes.json", "sent-", ".json").empty() && stampIn("", "sent-", ".json").empty());
    const Consent c = made(Answer::yes);  // at 10-00-00
    const std::string running = "2026-12-25_14-00-00";
    const auto goes = [&](const char* time, const std::string& now) { return counts(c, std::string("2026-12-25_") + time, now); };
    check("only sessions begun after the yes, never a later one than this", !goes("09-00-00", running) && !goes("10-00-00", running) && goes("10-00-01", running) && goes("14-00-00", running) && !goes("15-00-00", running));
    check("the running session is not known: none", !goes("11-00-00", "") && !counts(Consent{}, "2026-12-25_11-00-00", running));
}

static void report() {
    check("SHA-256", sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" && sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" &&
                         sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" &&
                         sha256(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    check("no address in this version: nothing can be sent", std::string(kAddress).empty() ? !address(kAddress).good : address(kAddress).good && address(kAddress).secure);
    const Address a = address("https://reports.example.org/in/");
    check("address: https", a.good && a.secure && a.host == "reports.example.org" && a.folder == "/in" && a.port == 443 && address("https://a.example:8443").port == 8443);
    for (const char* bad : {"", "http://reports.example.org", "http://127.0.0.1:80", "https://", "https://localhost", "https://a.b\r\nX: y", "https://a.b/?x", "https://u@a.b", "https://a.example:0", "ftp://a.example", "reports.example.org"})
        check(std::string("address: refused: ") + bad, !address(bad).good);
    check("address: this PC only in a test", address("http://127.0.0.1:8080", true).good && address("http://127.0.0.1:8080", true).port == 8080 && !address("http://127.0.0.1.evil.example:80", true).good &&
                                                 !address("http://192.168.0.1:80", true).good);

    const std::string good = "{\"ok\":true}\n";
    check("confirmed", taken(201, good) && taken(200, good));
    check("not confirmed: another status, half an answer, some page", !taken(302, good) && !taken(500, good) && !taken(200, "{\"ok\":") && !taken(200, "{\"ok\":false}") && !taken(200, "<html>ok</html>") && !taken(200, ""));
    const std::string no = "{\"ok\":false,\"why\":\"x\"}";
    check("refused is one report only", refusedIt(400, no) && refusedIt(413, no) && !refusedIt(0, no) && !refusedIt(429, no) && !refusedIt(500, no) && !refusedIt(503, no) && !refusedIt(401, no) && !refusedIt(404, no));
    for (const std::string& page : {std::string(), std::string("<!DOCTYPE html><title>Error 1027</title>"), std::string("error code: 1027"), std::string("{\"success\":false,\"errors\":[]}")}) {
        long long now = 0;
        for (const int status : {200, 403, 404, 413, 415, 422, 429, 503})
            check("a page of the provider is never sent, refused or over: " + std::to_string(status) + " " + page, !refusedIt(status, page) && !taken(status, page) && verdict(status, page, "1.0.0", now) == Says::nothing);
    }
    check("400 is for good, whoever says it", refusedIt(400, "") && refusedIt(400, "<html></html>"));
}

int main() {
    answers(), sevenDays(), sessions(), report();
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
