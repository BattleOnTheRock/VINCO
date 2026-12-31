// Tests menu/launch_sound_win.h on Windows itself: this program opens a sound session of its own (it plays nothing) and lets the
// launch screen's code switch it off and on again through Windows' mixer. Every way out has to end with the session loud and the
// marker file gone. Without a sound output (a build server) there is nothing to test, and it says so.
// The decisions alone are tested in escmenutest.cpp.
#include "../menu/launch_sound_win.h"

#include <audioclient.h>

#include <algorithm>
#include <functional>
#include <mutex>

// What came out. The lines begin with PASS or FAIL.
static struct Results {
    int good = 0, bad = 0;
    int exitCode() const { return bad ? 1 : 0; }
} g_results;
static void check(const std::string& what, bool ok, const std::string& detail = {}) {
    ++(ok ? g_results.good : g_results.bad);
    std::string line = (ok ? "PASS  " : "FAIL  ") + what;
    if (!ok && !detail.empty()) line += " [" + detail + "]";
    std::puts(line.c_str());
    std::fflush(stdout);
}
// What the code under test said. Its own thread writes, the test asks.
static class SoundLog {
public:
    void add(const std::string& line) {
        const std::lock_guard<std::mutex> hold(lock_);
        lines_.push_back(line);
    }
    bool says(const std::string& part) const {  // in any line so far
        const std::lock_guard<std::mutex> hold(lock_);
        return std::any_of(lines_.begin(), lines_.end(), [&](const std::string& line) { return line.find(part) != std::string::npos; });
    }

private:
    mutable std::mutex lock_;
    std::vector<std::string> lines_;
} g_log;
static void toLog(const std::string& line) { g_log.add(line); }
static int muted() {
    int n = 0;
    for (const auto& s : vhsound::look().list) n += s.muted;
    return n;
}
static void setAll(bool mute) {
    const auto f = vhsound::look();
    for (const auto& v : f.volumes) v->SetMute(mute ? TRUE : FALSE, nullptr);
}
static bool until(int ms, const std::function<bool()>& good) {
    for (const ULONGLONG from = GetTickCount64(); GetTickCount64() - from < static_cast<ULONGLONG>(ms); Sleep(15)) if (good()) return true;
    return good();
}
static bool say(int page, int ms, const std::function<bool()>& good) {  // as a page does it, round by round
    return until(ms, [&] { vhsound::said(page); return good(); });
}

int main() {
    using namespace vhsound;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return printf("FAIL: COM\n"), 1;
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> output;
    ComPtr<IAudioClient> client;
    WAVEFORMATEX* format = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) || FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, &output)) ||
        FAILED(output->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf()))) || FAILED(client->GetMixFormat(&format)) ||
        FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 2000000, 0, format, nullptr))) {
        printf("SKIP: no sound output on this machine\n");
        return 0;
    }
    CoTaskMemFree(format);
    struct Loud { ~Loud() { setAll(false); } } atTheEnd;  // Windows would remember it for this program
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    const std::filesystem::path marker = std::filesystem::path(temp) / (L"vinco_soundtest_" + std::to_wstring(GetCurrentProcessId()) + L".txt");
    setAll(false);
    const size_t mine = look().list.size();
    check("this program's own session is found, and only its own", mine == 1, std::to_string(mine));
    begin({toLog, nullptr, marker}, true);
    check("no marker, no page: no thread", !g_running);

    const auto silent = [&] { return muted() == 1 && markerThere(); };
    const auto loud = [&] { return muted() == 0 && !markerThere(); };
    check("the launch screen is up: off within a second, the marker is there", say(vhquiet::LAUNCH, 1000, silent));
    check("... read back", say(vhquiet::LAUNCH, 1000, [] { return g_proof.readMuted == 1; }));
    check("... and it stays off from page to page", !say(vhquiet::COVER, 1500, [] { return muted() == 0; }));
    said(vhquiet::NONE);
    check("the page goes: on again within half a second, the marker is gone", until(500, loud));
    check("... and the log says both", until(500, [] { return g_log.says("launch: sound on again after ") && g_proof.stillMuted == 0; }) && g_log.says("launch: sound off, 1 session(s)"));

    say(vhquiet::COVER, 1000, silent);
    check("the row, switched off while the page is up: on again", silent() && (turn(false), say(vhquiet::COVER, 1000, loud)));
    turn(true);
    check("... and on: off again", say(vhquiet::COVER, 1500, silent));
    check("a page that hangs: on again by itself", !until(3500, loud) && until(4000, loud));

    said(vhquiet::NONE);
    check("nothing to do: the thread ends", until(4000, [] { return !g_running; }));
    setAll(true);
    say(vhquiet::LAUNCH, 800, [] { return false; });
    said(vhquiet::NONE);
    until(600, [] { return false; });
    check("muted before we came: it stays muted, and there was no marker", muted() == 1 && !markerThere());

    until(4000, [] { return !g_running; });
    writeMarker({look().list.at(0).name});
    begin({toLog, nullptr, marker}, false);
    check("a marker of the last run: on again without a page and with the row off, and watched on for a while", until(1500, [] { return muted() == 0; }) && markerThere() && g_log.says("the last run ended while the game was muted"));

    begin({toLog, nullptr, marker}, true);
    say(vhquiet::LAUNCH, 1000, silent);
    const bool was = silent();
    shutdown();
    check("the menu is unloaded while the page is up: on again before it returns", was && loud() && !g_running);
    said(vhquiet::LAUNCH);
    Sleep(300);
    check("... and nothing begins anew after that", loud() && !g_running);
    std::error_code ec;
    std::filesystem::remove(marker, ec);
    printf("%d passed, %d failed\n", g_results.good, g_results.bad);
    return g_results.exitCode();
}
