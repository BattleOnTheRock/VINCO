// The game's sound while our launch screen or loading page is up: the Windows side of launch_sound.h (2026-12-22).
// Only sessions of this very process are looked at, through Windows' own mixer (Core Audio); nothing of the game is touched.
// A thread of its own does it: the pages only say "still here" (said), so that a page that hangs cannot leave the game
// silent, and neither the game's threads nor the one that draws ever wait for the sound service. The thread runs only while
// there is something to do: a page is up, or a session still has to be switched on again.
//
// The marker file holds no names, only numbers made from them: a session's name has the path of the game in it.
// Log lines: "launch: sound off, N session(s)", "launch: sound on again after N ms, N session(s)".
// Apart from the menu, so that tests/soundtest.cpp can try it on a session of its own.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#undef small  // rpcndr.h makes it "char", and the menu has variables of that name
#undef hyper

#include <atomic>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "launch_files.h"
#include "launch_sound.h"

#pragma comment(lib, "ole32.lib")

namespace vhsound {
using Microsoft::WRL::ComPtr;
struct Host {
    void (*log)(const std::string&) = nullptr;
    bool (*front)() = nullptr;  // the game is the window in front
    std::filesystem::path marker;
};
inline Host g_host;  // set once by begin(), before any thread
inline std::atomic<bool> g_on{true}, g_stop{false}, g_running{false}, g_ready{false};
inline std::atomic<int> g_page{vhquiet::NONE};
inline std::atomic<uint64_t> g_saidAt{0};
inline const std::unique_ptr<void, decltype(&CloseHandle)> g_wake(CreateEventW(nullptr, FALSE, FALSE, nullptr), &CloseHandle);
// What was read back from Windows, for the release test.
struct Proof {
    std::atomic<int> found{0};       // sessions of the game when the page went, or now
    std::atomic<int> muted{0};       // switched off by us in this silence
    std::atomic<int> readMuted{0};   // of those: read back as muted in the round after
    std::atomic<int> stillMuted{-1};  // of ours when it was over: 0; -1 it is not over yet
    std::atomic<int> silentMs{0};    // how long
    std::atomic<int> times{0};       // silences so far
};
inline Proof g_proof;

inline std::string numberOf(const wchar_t* name) {  // FNV-1a
    uint64_t h = 14695981039346656037ull;
    for (; name && *name; ++name) h = (h ^ static_cast<uint16_t>(*name)) * 1099511628211ull;
    char b[24];
    snprintf(b, sizeof(b), "%016llX", static_cast<unsigned long long>(h));
    return b;
}
struct Found {
    std::vector<vhquiet::Session> list;
    std::vector<ComPtr<ISimpleAudioVolume>> volumes;
};
// Every sound session of this process on every output that is switched on. COM is ready on the calling thread.
inline Found look() {
    Found out;
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDeviceCollection> outputs;
    UINT n = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) ||
        FAILED(all->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &outputs)) || FAILED(outputs->GetCount(&n)))
        return out;
    for (UINT i = 0; i < n; ++i) {
        ComPtr<IMMDevice> device;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        int count = 0;
        if (FAILED(outputs->Item(i, &device)) || FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(manager.GetAddressOf()))) ||
            FAILED(manager->GetSessionEnumerator(&sessions)) || FAILED(sessions->GetCount(&count)))
            continue;
        for (int k = 0; k < count; ++k) {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> more;
            ComPtr<ISimpleAudioVolume> volume;
            DWORD pid = 0;
            BOOL muted = FALSE;
            if (FAILED(sessions->GetSession(k, &control)) || FAILED(control.As(&more)) || more->GetProcessId(&pid) != S_OK || pid != GetCurrentProcessId() ||
                FAILED(control.As(&volume)) || FAILED(volume->GetMute(&muted)))
                continue;
            LPWSTR id = nullptr, name = nullptr;
            const bool known = SUCCEEDED(more->GetSessionInstanceIdentifier(&id)) && SUCCEEDED(more->GetSessionIdentifier(&name)) && id && name;
            if (known) out.list.push_back({numberOf(id), numberOf(name), muted != FALSE}), out.volumes.push_back(volume);
            CoTaskMemFree(id), CoTaskMemFree(name);
        }
    }
    return out;
}
inline void set(const Found& f, const std::vector<std::string>& ids, bool mute) {
    for (const std::string& id : ids)
        for (size_t i = 0; i < f.list.size(); ++i)
            if (f.list[i].id == id) f.volumes[i]->SetMute(mute ? TRUE : FALSE, nullptr);
}
inline std::vector<std::string> readMarker() {
    std::vector<std::string> names;
    for (const std::string& l : vhlaunchfiles::readLines(g_host.marker))
        if (l.size() >= 16 && l[0] != '#') names.push_back(l.substr(0, 16));
    return names;
}
inline bool writeMarker(const std::vector<std::string>& names) {
    std::string text = "# The menu has muted the game while it loads. This file goes when the sound is on again. If it is still here at the\n"
                       "# next start (the game ended in between), the sound is switched on first.\n";
    for (const std::string& n : names) text += n + "\n";
    return vhlaunchfiles::writeWhole(g_host.marker, text);
}
inline bool markerThere() {
    std::error_code ec;
    return !g_host.marker.empty() && std::filesystem::exists(g_host.marker, ec);
}
inline void logTo(const std::string& what) { if (g_host.log) g_host.log("launch: " + what); }

inline void run() {
    vhquiet::Quiet q;
    const std::vector<std::string> left = readMarker();
    q.left(left);
    std::vector<std::string> written = left;
    if (!left.empty()) logTo("sound: the last run ended while the game was muted, it is switched on again");
    const ULONGLONG from = GetTickCount64();
    ULONGLONG silentFrom = 0, idleFrom = 0, stopFrom = 0, wantFrom = 0;
    HWND window = nullptr;
    bool toldNone = false, wasSilent = false;
    size_t toldCount = 0;
    int faults = 0;
    while (true) {
        DWORD next = 250;
        try {
            vhquiet::Signs s;
            s.now = GetTickCount64(), s.on = g_on, s.page = g_page, s.saidAt = g_saidAt, s.stop = g_stop;
            s.front = !g_host.front || g_host.front();
            if (s.front && g_host.front) if (const HWND w = GetForegroundWindow()) window = w;
            s.window = !window || IsWindow(window);
            const Found f = look();
            const vhquiet::Do d = q.step(s, f.list);
            const bool want = q.wants(s);
            std::vector<std::string> quiet = d.quiet;
            if (!d.unmark && q.pending() && (!quiet.empty() || q.names() != written)) {
                if (writeMarker(q.names())) {
                    written = q.names();
                } else if (!quiet.empty()) {  // without it a game that ends now would stay silent for good
                    q.notMuted(quiet), quiet.clear();
                    logTo("sound: left on, VINCO_Silent.txt could not be written");
                }
            }
            set(f, d.loud, false), set(f, quiet, true);
            if (d.unmark) {
                for (int i = 0; i < 5 && markerThere() && !DeleteFileW(g_host.marker.c_str()); ++i) Sleep(20);
                written.clear();
            }
            // what came of it
            int muted = 0;
            for (const auto& x : f.list) muted += x.muted;
            g_proof.found = static_cast<int>(f.list.size());
            if (want) {
                if (!wantFrom) wantFrom = s.now;
                if (!silentFrom && q.count()) silentFrom = s.now, toldCount = 0, wasSilent = true, g_proof.muted = 0, g_proof.readMuted = 0, g_proof.stillMuted = -1, g_proof.silentMs = 0, ++g_proof.times;
                if (q.count() > toldCount) toldCount = q.count(), g_proof.muted = static_cast<int>(toldCount), logTo("sound off, " + std::to_string(toldCount) + " session(s)");
                if (quiet.empty() && q.count()) g_proof.readMuted = std::min(muted, static_cast<int>(q.count()));
                if (!toldNone && f.list.empty() && s.now - wantFrom > 8000) toldNone = true, logTo("sound: no session of the game was found after 8 s, looking on");
            } else {
                wantFrom = 0;
                if (wasSilent && !d.loud.empty() && !g_proof.silentMs) g_proof.silentMs = static_cast<int>(s.now - silentFrom);
                if (wasSilent && !q.count()) {
                    if (d.loud.empty() && !g_proof.silentMs) g_proof.silentMs = static_cast<int>(s.now - silentFrom);
                    g_proof.stillMuted = 0, wasSilent = false, silentFrom = 0;
                    logTo("sound on again after " + std::to_string(g_proof.silentMs.load()) + " ms, " + std::to_string(toldCount) + " session(s), because " + (q.why.empty() ? "it is over" : q.why));
                }
            }
            if (!d.loud.empty() || !quiet.empty()) next = 60;  // read it back soon
            else if (!want && q.pending() && s.now - from > 60000) next = 5000;
            if (g_stop) {
                if (!stopFrom) stopFrom = s.now;
                if (!q.pending() || s.now - stopFrom > 1200) return;
                next = 60;
            }
            if (want || q.pending()) idleFrom = 0;
            else if (!idleFrom) idleFrom = s.now;
            if (idleFrom && s.now - idleFrom > 2000) return;
            if (!want && q.onlyLeft() && s.now - from > 600000) return logTo("sound: the muted session of the last run did not come back, the next start tries again");
        } catch (const std::exception& e) {
            if (++faults == 1) logTo(std::string("sound: ") + e.what());
            if (faults > 100 && g_stop) return;
        }
        if (g_wake) WaitForSingleObject(g_wake.get(), next);
        else Sleep(next);
    }
}
inline DWORD WINAPI soundThread(LPVOID) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&soundThread), &self);
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(co)) run(), CoUninitialize();
    else logTo("sound: Windows' mixer cannot be reached");
    g_running = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
inline void wake() {
    if (g_wake) SetEvent(g_wake.get());
}
inline void needThread() {
    if (!g_ready || g_stop || g_running.exchange(true)) return;
    if (const HANDLE t = CreateThread(nullptr, 0, soundThread, nullptr, 0, nullptr)) CloseHandle(t);
    else g_running = false;
}
// Once, before the first page. A marker of the last run is put right at once, also when no page comes and with the row off.
inline void begin(Host host, bool on) {
    g_host = std::move(host), g_on = on, g_ready = true;
    if (markerThere()) needThread();
}
// The page that is up says so in every round; NONE when it goes. Any thread, never waits.
inline void said(int page) {
    const int before = g_page.exchange(page);
    if (page != vhquiet::NONE) {
        g_saidAt = GetTickCount64();
        if (g_on) needThread();
    }
    if (page != before) wake();
}
inline void turn(bool on) { g_on = on, wake(); }  // the row: works at once
inline void shutdown() {  // the plugin goes: loud first
    g_stop = true, wake();
    for (int i = 0; i < 150 && g_running; ++i) Sleep(10);
}
}  // namespace vhsound
