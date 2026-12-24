// menu/late_writer.cpp and what the menu's files make of it (file_core.h, kept_file.h, settings_file.h, launch_files.h). No game.
// The disk of this test is a slow one: each flush takes 400 ms, as when another program copies something large. So what must not wait is seen
// not to wait, and what happens meanwhile happens at a known moment.
#include "../menu/launch_files.h"
#include "../menu/late_writer.h"
#include "../menu/settings_file.h"

#include "../hook/detour.h"
#include "support/check.h"
#include "support/temp_folder.h"

#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace vinco {
void say(const char*, ...) {}  // what hook/detour.cpp needs
}

namespace {

constexpr DWORD kFlush = 400;
std::atomic<int> g_flushes{0};
void* g_flushKept = nullptr;
BOOL WINAPI slow(HANDLE file) { return Sleep(kFlush), ++g_flushes, reinterpret_cast<decltype(&::FlushFileBuffers)>(g_flushKept)(file); }
bool slowDisk() {
    vinco::Place p{};
    p.name = "FlushFileBuffers", p.target = reinterpret_cast<void*>(&::FlushFileBuffers), p.replacement = reinterpret_cast<void*>(&slow), p.original = &g_flushKept;
    if (!vinco::detours().prepare(p)) return false;
    vinco::detours().wish(p.target, true);
    return vinco::detours().commit() == 0;
}

std::mutex g_saidLock;
std::string g_log, g_told;
void log(const std::string& line) {
    const std::lock_guard<std::mutex> hold(g_saidLock);
    (g_log += line) += '\n';
}
void tell(const std::string& text) {
    const std::lock_guard<std::mutex> hold(g_saidLock);
    (g_told += text) += '\n';
}
bool said(const std::string& which, const std::string& part) {
    const std::lock_guard<std::mutex> hold(g_saidLock);
    return which.find(part) != std::string::npos;
}

template <class F> bool until(F holds, ULONGLONG ms = 20'000) {
    for (const ULONGLONG end = GetTickCount64() + ms; !holds(); Sleep(2))
        if (GetTickCount64() > end) return false;
    return true;
}
template <class F> ULONGLONG took(F work) {
    const ULONGLONG from = GetTickCount64();
    work();
    return GetTickCount64() - from;
}
std::string whole(const fs::path& path) {
    std::string text;
    return filecore::readWhole(path, text) == filecore::Read::done ? text : "(not read)";
}
HANDLE hold(const fs::path& path, DWORD share) { return CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, share, nullptr, OPEN_EXISTING, 0, nullptr); }
bool partLeft(const fs::path& folder) {
    for (const auto& file : fs::directory_iterator(folder))
        if (file.path().extension() == L".part") return true;
    return false;
}

void without(const vtest::TempFolder& folder) {
    const fs::path file = folder.path() / "early.ini";
    check("without the thread the text is on the disk when the call comes back", filecore::writeSoon(file, "a") && folder.read("early.ini") == "a" && !partLeft(folder.path()));
    filecore::settle(), filecore::settle(file);
    check("without the thread: no folder, no file", !filecore::writeSoon(folder.path() / "no" / "a.ini", "a"));
}

void writing(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("Stats.ini", "old"), other = folder.path() / L"Zeug \u00FC.ini";
    bool good = false;
    const ULONGLONG waited = took([&] { good = filecore::writeSoon(file, "one") && filecore::writeSoon(other, "x"); });
    check("the caller goes on at once", good && waited < kFlush / 2, std::to_string(waited) + " ms");
    check("... the disk still has the old text, whoever reads through us gets the new one", folder.read("Stats.ini") == "old" && whole(file) == "one" && whole(other) == "x" && !fs::exists(other));
    check("... under each spelling of the name", whole(folder.path() / "sub" / ".." / "STATS.ini") == "one");
    std::string text;
    check("... and a text larger than wanted is too large", filecore::readWhole(file, text, 2) == filecore::Read::tooBig && text.empty());
    filecore::settle();
    check("settle(): both are on the disk, and nothing beside them", folder.read("Stats.ini") == "one" && folder.read(other.filename()) == "x" && !partLeft(folder.path()));

    const int before = g_flushes;
    filecore::writeSoon(file, "two"), until([&] { return partLeft(folder.path()); });  // the thread is at it
    for (int i = 0; i < 50; ++i) filecore::writeSoon(file, "text " + std::to_string(i));
    check("the newest text counts at once", whole(file) == "text 49");
    filecore::settle(file);
    check("... and those between it and the one under way cost nothing", folder.read("Stats.ini") == "text 49" && g_flushes == before + 2, std::to_string(g_flushes - before) + " flushes");

    filecore::writeSoon(file, "soon");
    check("a write that waits for the disk comes after the ones before it", filecore::writeWhole(file, "last") && folder.read("Stats.ini") == "last" && whole(file) == "last");
    filecore::settle();
    check("... and stays the last one", folder.read("Stats.ini") == "last");
    check("an empty text is a text", filecore::writeSoon(file, "") && whole(file).empty() && (filecore::settle(), fs::file_size(file) == 0));
}

void refused(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("Held.ini", "his");
    const HANDLE other = hold(file, FILE_SHARE_READ);
    check("a held file: no, at once, and the old text counts", !filecore::writeSoon(file, "mine") && whole(file) == "his");
    CloseHandle(other);
    check("no folder: no, and none is made", !filecore::writeSoon(folder.path() / "new" / "a.ini", "x") && !fs::exists(folder.path() / "new"));
    fs::create_directory(folder.path() / "sub");
    check("a folder is no file", !filecore::writeSoon(folder.path() / "sub", "x") && !filecore::writeSoon({}, "x"));
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_READONLY);
    check("a write-protected file stays", !filecore::writeSoon(file, "mine"));
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL);
    filecore::settle();
    check("nothing of it came later", folder.read("Held.ini") == "his" && !partLeft(folder.path()));
}

void later(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("Late.ini", "old");
    filecore::writeSoon(file, "new");
    until([&] { return partLeft(folder.path()); });
    HANDLE other = hold(file, FILE_SHARE_READ | FILE_SHARE_WRITE);
    check("held only after the text was taken: the text counts all the same", other != INVALID_HANDLE_VALUE && whole(file) == "new");
    check("... the log and the player hear of it after some seconds", until([] { return said(g_told, "Late.ini cannot be saved just now") && said(g_log, "Late.ini cannot be written: "); }) && folder.read("Late.ini") == "old");
    const ULONGLONG waited = took([] { filecore::settle(); });
    check("... nobody waits for it", waited < kFlush * 5, std::to_string(waited) + " ms");
    CloseHandle(other);
    check("... and when it is free it is written", until([&] { return folder.read("Late.ini") == "new"; }) && until([] { return said(g_log, "Late.ini could be written now"); }) && !partLeft(folder.path()));
    filecore::writeSoon(folder.path() / "first.ini", "2"), filecore::writeSoon(folder.path() / "gone.ini", "x");
    filecore::forget(folder.path() / "gone.ini");
    filecore::settle();
    check("a text that is no longer wanted is not written", !fs::exists(folder.path() / "gone.ini") && folder.read("first.ini") == "2");

    filecore::writeSoon(file, "mine");
    until([&] { return partLeft(folder.path()); });
    other = hold(file, FILE_SHARE_READ | FILE_SHARE_WRITE);
    until([&] { return !partLeft(folder.path()); });  // the first try is over
    DWORD n = 0;
    Sleep(20), WriteFile(other, "his", 3, &n, nullptr), CloseHandle(other);
    check("what somebody else writes meanwhile stays", until([] { return said(g_log, "Late.ini: another program has written it meanwhile"); }) && folder.read("Late.ini") == "his" && whole(file) == "his");
}

// What the player takes away stays away, also when its last text could not be written until then.
void forgotten(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("Unlock.ini", "old");
    filecore::writeSoon(file, "unlock=1");
    until([&] { return partLeft(folder.path()); });
    const HANDLE other = hold(file, FILE_SHARE_READ | FILE_SHARE_WRITE);
    until([&] { return !partLeft(folder.path()); });  // the first try is over, the next ones wait
    CloseHandle(other);
    filecore::forget(file);
    std::error_code e;
    fs::remove(file, e);
    Sleep(kFlush * 3);
    check("a file that was taken away does not come back", !fs::exists(file) && !partLeft(folder.path()) && whole(file) == "(not read)");
}

void settings(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("VINCO_Settings.ini", "toggle\tPLAYER\tGod mode\t0\n");
    vhsettings::File kept;
    kept.read(file);
    const auto quiet = [&] { return !kept.behind(file) && !kept.due(file, 1000) && !kept.due(file, 9000); };
    check("settings: written without waiting", took([&] { check("settings: they may be written", kept.write(file, "toggle\tPLAYER\tGod mode\t1\n")); }) < kFlush / 2);
    check("settings: our own write is nobody else's: not while it is on its way", quiet() && kept.write(file, "toggle\tPLAYER\tGod mode\t0\n") && quiet());
    filecore::settle();
    check("settings: ... nor when it is there", folder.read("VINCO_Settings.ini") == "toggle\tPLAYER\tGod mode\t0\n" && quiet() && quiet());
    Sleep(20), folder.put("VINCO_Settings.ini", "toggle\tPLAYER\tGod mode\t1\n");
    check("settings: what the player writes himself is read, not written over", kept.behind(file) && !kept.write(file, "x") && !kept.due(file, 20'000) && kept.due(file, 20'600));

    KeptFile pins;
    pins.read(folder.path() / "VINCO_Pins.ini");
    check("a kept file goes the same way", took([&] { pins.write(folder.path() / "VINCO_Pins.ini", "a\n"); }) < kFlush / 2 && whole(folder.path() / "VINCO_Pins.ini") == "a\n");
    const fs::path launch = folder.put("VINCO_Launch.ini", "\xEF\xBB\xBF# mine\r\nlang=de\r\n\r\nshow=1");
    ULONGLONG waited = took([&] {
        check("the launch file: each change sees the one before it", vhlaunchfiles::changeIni(launch, {{"lang", "es"}}) == vhlaunchfiles::WRITTEN && vhlaunchfiles::changeIni(launch, {{"calm", "1"}}) == vhlaunchfiles::WRITTEN &&
                                                                          vhlaunchfiles::changeIni(launch, {{"lang", "es"}}) == vhlaunchfiles::UNCHANGED && vhlaunchfiles::readIni(launch).at("lang") == "es");
    });
    check("... without waiting", waited < kFlush / 2, std::to_string(waited) + " ms");
    filecore::settle();
    check("... and every line is there", folder.read("VINCO_Launch.ini") == "# mine\nlang=es\n\nshow=1\ncalm=1\n", folder.read("VINCO_Launch.ini"));
}

// At the end another program holds the file for a moment, as a virus scanner does: the text comes all the same.
// Let go 100 ms after the flush of a certain try, which is then in vain; the next one has its own flush before it.
void heldAtTheEnd(const vtest::TempFolder& folder, const char* what, int inVain, bool quits) {
    const fs::path file = folder.put("Scanned.ini", "old");
    check("the thread begins once more", until([] { return vhwriter::start({log, tell}); }));
    filecore::writeSoon(folder.path() / "first.ini", what), Sleep(100), filecore::settle();
    const int before = g_flushes;
    filecore::writeSoon(file, "new");
    until([&] { return partLeft(folder.path()); });
    const HANDLE other = hold(file, FILE_SHARE_READ | FILE_SHARE_WRITE);
    if (inVain > 1) until([&] { return g_flushes > before; }), until([&] { return !partLeft(folder.path()); });
    std::thread scanner([&] { until([&] { return g_flushes >= before + inVain; }), Sleep(100), CloseHandle(other); });
    const bool over = quits ? filecore::finish(20'000) : vhwriter::stop();
    const std::string there = folder.read("Scanned.ini");
    scanner.join();
    check(std::string("held at the end: ") + what, other != INVALID_HANDLE_VALUE && over && there == "new" && !partLeft(folder.path()), there);
    if (quits) check("... and what comes after it is written at once", filecore::g_behind && filecore::writeSoon(file, "after") && folder.read("Scanned.ini") == "after");
    check("... nothing more is left to do", vhwriter::stop());
}

// The end of the release test: the file of the widgets is held just when it is written (kept_file.h, CopyBeside).
void copyBeside(const vtest::TempFolder& folder) {
    const fs::path file = folder.put("Places.ini", "of the test"), copy = folder.path() / "Places.before-test.ini";
    KeptFile kept;
    CopyBeside beside;
    kept.read(file), beside.make(copy, "mine");
    const int before = g_flushes;
    kept.write(file, "mine"), until([&] { return partLeft(folder.path()); });
    const HANDLE other = hold(file, FILE_SHARE_READ | FILE_SHARE_WRITE);
    filecore::settle(file);
    beside.mayGo(), beside.tick(kept, file, "mine", copy, 1000);
    check("copy: written in vain: it stays", other != INVALID_HANDLE_VALUE && g_flushes > before && beside.goes() && folder.read("Places.before-test.ini") == "mine" && folder.read("Places.ini") == "of the test");
    CloseHandle(other);
    check("copy: ... until the thread has written the file", until([&] { return beside.tick(kept, file, "mine", copy, GetTickCount64()), !beside.goes(); }) && folder.read("Places.ini") == "mine" && !fs::exists(copy));
}

void ending(const vtest::TempFolder& folder) {
    for (int i = 0; i < 3; ++i) filecore::writeSoon(folder.path() / ("End" + std::to_string(i) + ".ini"), std::to_string(i));
    const fs::path stuck = folder.put("Stuck.ini", "old");
    filecore::writeSoon(stuck, "new"), filecore::writeSoon(folder.path() / "Last.ini", "last");
    const HANDLE other = hold(stuck, FILE_SHARE_READ | FILE_SHARE_WRITE);
    check("the end waits until everything is on the disk", vhwriter::stop() && folder.read("End0.ini") == "0" && folder.read("End2.ini") == "2" && folder.read("Last.ini") == "last");
    check("... what cannot be written is in the log, and the old file is whole", said(g_log, "Stuck.ini could not be written, the old one stays") && folder.read("Stuck.ini") == "old" && !partLeft(folder.path()));
    CloseHandle(other);
    check("... afterwards whoever writes does it himself", !filecore::g_behind && filecore::writeSoon(stuck, "after") && folder.read("Stuck.ini") == "after");
    check("a second end is nothing", vhwriter::stop());
}

}  // namespace

int main() {
    const vtest::TempFolder folder("latewritertest");
    if (!check("(the slow disk)", slowDisk())) return vtest::finish("latewritertest");
    without(folder);
    check("the thread begins", vhwriter::start({log, tell}) && filecore::g_behind);
    filecore::writeSoon(folder.path() / "first.ini", "1"), Sleep(100);  // from here on it is there
    writing(folder), refused(folder), later(folder), forgotten(folder), settings(folder), copyBeside(folder);
    check("a short end: it says that it is not over", (filecore::writeSoon(folder.path() / "long.ini", "1"), until([&] { return partLeft(folder.path()); }), !vhwriter::stop(20)) && !filecore::g_behind);
    check("... and the text comes all the same", until([&] { return folder.read("long.ini") == "1"; }));
    check("the thread begins again", until([] { return vhwriter::start({log, tell}); }));
    Sleep(100);
    ending(folder);
    heldAtTheEnd(folder, "during the write", 1, false), heldAtTheEnd(folder, "after a try in vain", 2, false), heldAtTheEnd(folder, "when the game is ended", 1, true);
    return vtest::finish("latewritertest");
}
