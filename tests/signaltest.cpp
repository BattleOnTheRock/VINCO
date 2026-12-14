// Signal recorder (menu/signal_recorder.h): master switch, source filter, bounded history and
// pending queue, file writing and rotation. Writes only into a fresh temp directory.
#include "../menu/signal_recorder.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {
int g_failures = 0;
void expect(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        printf("FAIL: %s\n", what);
    }
}

std::string readAll(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}
size_t lines(const std::string& text) {
    size_t n = 0;
    for (char c : text) n += c == '\n';
    return n;
}

vhsignals::Options testOptions() {
    vhsignals::Options o;
    o.clock = [] { return std::string("12:00:00.000"); };
    return o;
}

std::filesystem::path freshDir(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / name;
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir);
    return dir;
}

void testSanitize() {
    using vhsignals::sanitize;
    expect(sanitize("a\tb\nc\r", 100) == "a b c ", "control characters become spaces");
    expect(sanitize("abcdefghij", 6) == "abc...", "long text cut with ellipsis");
    // "\xC3\xA4" is one character: never cut in the middle.
    expect(sanitize("ab\xC3\xA4\xC3\xA4\xC3\xA4xyz", 7) == "ab\xC3\xA4...", "whole character kept");
    expect(sanitize("ab\xC3\xA4\xC3\xA4\xC3\xA4xyz", 6) == "ab...", "cut on a UTF-8 boundary");
    expect(vhsignals::Recorder::SourceList(vhsignals::kMenu | vhsignals::kFaults) == "MENU, FAULT", "source list");
    expect(vhsignals::Recorder::SourceList(0) == "none", "empty source list");
}

void testMasterAndSources() {
    const auto dir = freshDir("vh_signaltest_master");
    {
        vhsignals::Recorder r(testOptions());
        r.SetDirectory(dir);
        expect(!r.Enabled(), "master OFF by default");
        expect((r.Sources() & vhsignals::kNatives) == 0, "native tracing is opt-in");
        expect(!r.Record(vhsignals::kMenu, "ignored"), "nothing recorded while OFF");
        expect(r.Recent(10).empty(), "no history while OFF");
        expect(!std::filesystem::exists(dir / vhsignals::Recorder::kFileName), "no file while OFF");

        r.SetEnabled(true);
        r.SetSources(vhsignals::kMenu | vhsignals::kFaults);
        expect(r.Record(vhsignals::kMenu, "menu opened"), "menu source recorded");
        expect(!r.Record(vhsignals::kDiscovery, "scan"), "switched-off source filtered");
        expect(r.Record(vhsignals::kFaults, "fault\x01x"), "fault recorded");
        const auto recent = r.Recent(10);
        expect(recent.size() == 3 && recent[0].source == vhsignals::kRecorder, "ON note + two events, oldest first");
        expect(recent.size() == 3 && recent[2].text == "fault x" && recent[2].seq > recent[1].seq, "sanitised, ordered");
        r.Flush(true);
        const std::string text = readAll(dir / vhsignals::Recorder::kFileName);
        expect(text.find("[12:00:00.000] MENU   menu opened\n") != std::string::npos, "line format");
        expect(text.find("scan") == std::string::npos, "filtered event not written");
        r.SetEnabled(false);
        expect(!r.Record(vhsignals::kMenu, "after off"), "OFF again drops");
        r.Flush(true);
        const auto stats = r.GetStats();
        expect(stats.filtered >= 3 && stats.written == 4 && stats.writeErrors == 0, "stats");
    }
    // Destructor joined the worker: the file is complete and closed.
    const std::string text = readAll(dir / vhsignals::Recorder::kFileName);
    expect(lines(text) == 4 && text.find("recording OFF") != std::string::npos, "OFF note written before stop");
    std::filesystem::remove_all(dir);
}

void testBounds() {
    vhsignals::Options o = testOptions();
    o.historyBytes = 2000;
    o.pendingBytes = 1000;
    vhsignals::Recorder r(o);  // no directory: the worker cannot write, pending must stay bounded
    r.SetEnabled(true);
    for (int i = 0; i < 200; ++i) r.Record(vhsignals::kMenu, "event " + std::to_string(i));
    const auto stats = r.GetStats();
    expect(stats.historyBytes <= 2000 && stats.historyEvents > 10, "history bounded by bytes");
    expect(r.Recent(1).back().text == "event 199", "newest kept");
    expect(r.Recent(1000).front().text != "event 0", "oldest evicted");
    expect(stats.pendingBytes <= 1000 + 64, "pending bounded");
    expect(stats.droppedPending > 0, "dropped events counted");
    r.Stop();
    expect(!r.Enabled(), "stop ends recording");
}

void testRotation() {
    const auto dir = freshDir("vh_signaltest_rotate");
    vhsignals::Options o = testOptions();
    o.rotateBytes = 4096;
    vhsignals::Recorder r(o);
    r.SetDirectory(dir);
    r.SetEnabled(true);
    const std::string payload(100, 'x');
    for (int i = 0; i < 120; ++i) r.Record(vhsignals::kDiscovery, payload);  // ~14 KB in total
    r.Flush(true);
    r.Stop();
    const auto current = dir / vhsignals::Recorder::kFileName, old = dir / vhsignals::Recorder::kOldFileName;
    expect(std::filesystem::exists(old), "rotated file kept");
    expect(std::filesystem::file_size(current) <= 4096 && std::filesystem::file_size(old) <= 4096,
           "no file larger than the rotation size");
    expect(r.GetStats().rotations >= 2, "rotated more than once");
    int others = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) others += entry.path() != current && entry.path() != old;
    expect(others == 0, "exactly one old file is kept");
    std::filesystem::remove_all(dir);
}
}  // namespace

int main() {
    testSanitize();
    testMasterAndSources();
    testBounds();
    testRotation();
    if (g_failures) {
        printf("signaltest FAIL (%d)\n", g_failures);
        return 1;
    }
    printf("signaltest PASS: master/source filter, sanitising, bounded history and pending, file format, rotation\n");
    return 0;
}
