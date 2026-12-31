// Your own radio, "What plays on this PC", with the real Windows: menu/features/radio_apps.cpp follows a player that this test starts
// itself (this program once more), presses its media keys, turns its volume down and gives it back, also after the one that turned it
// down was killed. The player's tone is 80 dB below full, nobody hears it. A player of yours is never followed, pressed or changed: the
// test names its own one, and says nothing about others.
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <roapi.h>
#include <systemmediatransportcontrolsinterop.h>
#include <windows.media.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>
#undef small

#include <atomic>
#include <cmath>
#include <fstream>
#include <functional>
#include <string>

#include "../menu/features/radio_apps.h"
#include "../menu/features/radio_play.h"
#include "support/check.h"
#include "support/temp_folder.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "runtimeobject.lib")
#pragma comment(lib, "user32.lib")

using namespace vinco::radio;
namespace fs = std::filesystem;
namespace media = ABI::Windows::Media;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HStringReference;

constexpr float kOwn = 0.73f;  // where the player's slider stands before anybody touches it
static const char* const kId = "radioappstest.exe";
// While the player deletes the note Windows says "access denied" about it, and fs::exists without a place for the error throws.
static bool there(const fs::path& p) { std::error_code e; return fs::exists(p, e) || e; }
static fs::path self() { wchar_t b[1024] = {}; return GetModuleFileNameW(nullptr, b, 1024), fs::path(b); }

// The slider of one process in the volume mixer, read here and not through the code that is tested. Below 0: it has none.
static float slider(DWORD pid, float set = -1.f) {
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> list;
    int n = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) || FAILED(all->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(manager.GetAddressOf()))) || FAILED(manager->GetSessionEnumerator(&list)) || FAILED(list->GetCount(&n)))
        return -1.f;
    for (int i = 0; i < n; ++i) {
        ComPtr<IAudioSessionControl> c;
        ComPtr<IAudioSessionControl2> more;
        ComPtr<ISimpleAudioVolume> volume;
        DWORD of = 0;
        float level = -1.f;
        if (FAILED(list->GetSession(i, &c)) || FAILED(c.As(&more)) || FAILED(more->GetProcessId(&of)) || of != pid || FAILED(c.As(&volume))) continue;
        if (set >= 0.f) volume->SetMasterVolume(set, nullptr);
        if (SUCCEEDED(volume->GetMasterVolume(&level))) return level;
    }
    return -1.f;
}

// ---- the player: "radioappstest player <folder with a tone>"
static int player(const fs::path& folder) {
    RoInitialize(RO_INIT_MULTITHREADED);
    Player::Host h;
    Player sound(h);
    Wish w;
    w.folder = folder, w.volume = 1.f, w.blend = 0.f;
    Mix loud;
    loud.level = 1.f, loud.run = true, loud.fadeMs = 20;
    sound.start(w), sound.aim(loud);
    const HWND window = CreateWindowExW(0, L"STATIC", L"VINCO test player", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
    ComPtr<ISystemMediaTransportControlsInterop> at;
    ComPtr<media::ISystemMediaTransportControls> keys;
    if (FAILED(RoGetActivationFactory(HStringReference(RuntimeClass_Windows_Media_SystemMediaTransportControls).Get(), IID_PPV_ARGS(&at))) || FAILED(at->GetForWindow(window, IID_PPV_ARGS(&keys)))) return 3;
    static std::atomic<int> song{1}, plays{1}, changed{1};
    using Handler = ABI::Windows::Foundation::ITypedEventHandler<media::SystemMediaTransportControls*, media::SystemMediaTransportControlsButtonPressedEventArgs*>;
    EventRegistrationToken token{};
    keys->add_ButtonPressed(Microsoft::WRL::Callback<Handler>([](media::ISystemMediaTransportControls*, media::ISystemMediaTransportControlsButtonPressedEventArgs* e) {
        media::SystemMediaTransportControlsButton b{};
        e->get_Button(&b);
        if (b == media::SystemMediaTransportControlsButton_Play) plays = 1;
        if (b == media::SystemMediaTransportControlsButton_Pause) plays = 0;
        if (b == media::SystemMediaTransportControlsButton_Next) ++song;
        if (b == media::SystemMediaTransportControlsButton_Previous) --song;
        changed = 1;
        return S_OK;
    }).Get(), &token);
    keys->put_IsEnabled(TRUE), keys->put_IsPlayEnabled(TRUE), keys->put_IsPauseEnabled(TRUE), keys->put_IsNextEnabled(TRUE), keys->put_IsPreviousEnabled(TRUE);
    ComPtr<media::ISystemMediaTransportControlsDisplayUpdater> shows;
    ComPtr<media::IMusicDisplayProperties> words;
    keys->get_DisplayUpdater(&shows);
    shows->put_Type(media::MediaPlaybackType_Music);
    shows->get_MusicProperties(&words);
    for (const ULONGLONG end = GetTickCount64() + 60000; GetTickCount64() < end; Sleep(10)) {  // never longer than a minute, whatever happens to the test
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) TranslateMessage(&m), DispatchMessageW(&m);
        if (!changed.exchange(0)) continue;
        words->put_Artist(HStringReference(L"The Quiet\u202E Ones").Get());
        words->put_Title(HStringReference((L"Test song " + std::to_wstring(song.load())).c_str()).Get());
        shows->Update();
        keys->put_PlaybackStatus(plays ? media::MediaPlaybackStatus_Playing : media::MediaPlaybackStatus_Paused);
    }
    return 0;
}
// ---- the one that is killed while it holds the player down: "radioappstest holder <marker>"
static AppsWish down(float part) { AppsWish w; w.id = kId, w.share.part = part; return w; }
static int holder(const fs::path& marker) {
    Apps a({nullptr, marker});
    a.start(down(0.2f));
    Sleep(60000);
    return 0;
}

struct Program {  // in a job: it never lives longer than this test
    PROCESS_INFORMATION p{};
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    Program(const wchar_t* what, const fs::path& with) {
        std::wstring line = L"\"" + self().native() + L"\" " + what + L" \"" + with.native() + L"\"";
        STARTUPINFOW s{sizeof s};
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION rule{};
        rule.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &rule, sizeof rule);
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &s, &p)) AssignProcessToJobObject(job, p.hProcess), ResumeThread(p.hThread);
    }
    ~Program() { end(), CloseHandle(job); }
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
    void end() {
        if (!p.hProcess) return;
        TerminateProcess(p.hProcess, 0), WaitForSingleObject(p.hProcess, 3000);
        CloseHandle(p.hProcess), CloseHandle(p.hThread), p = {};
    }
};
static bool until(const std::function<bool()>& f, unsigned ms = 8000) {
    for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(20)) if (f()) return true;
    return f();
}
static bool is(float a, float b) { return std::fabs(a - b) < 0.004f; }

int wmain(int argc, wchar_t** argv) {
    if (argc == 3 && std::wstring(argv[1]) == L"player") return player(argv[2]);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (argc == 3 && std::wstring(argv[1]) == L"holder") return holder(argv[2]);
    if (!lookOnce().answers) return vtest::skip("radioappstest", "this Windows does not say what plays");
    // One at a time on this computer: the players of two copies of the project have one name in the volume mixer, and turn each other down.
    const HANDLE turn = CreateMutexW(nullptr, FALSE, L"Local\\VINCO-radioappstest");
    if (turn) WaitForSingleObject(turn, 120000);
    const vtest::TempFolder t("radio-apps");
    const fs::path marker = t.path() / "volume.txt", folder = t.path() / "songs";
    fs::create_directories(folder);
    {
        constexpr uint32_t rate = 48000, n = rate * 60;
        std::string b;
        const auto put = [&b](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) b += static_cast<char>(v >> (8 * i)); };
        b += "RIFF", put(36 + n * 2, 4), b += "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(rate, 4), put(rate * 2, 4), put(2, 2), put(16, 2), b += "data", put(n * 2, 4);
        for (uint32_t i = 0; i < n; ++i) put(static_cast<uint32_t>(static_cast<int>(std::lround(3.0 * std::sin(6.283185307 * 440.0 * i / rate)))) & 0xFFFF, 2);
        std::ofstream(folder / "tone.wav", std::ios::binary) << b;
    }
    Program own(L"player", folder);
    const DWORD pid = own.p.dwProcessId;
    if (!until([&] { return slider(pid) >= 0.f; })) return vtest::skip("radioappstest", "no output for sound here");
    slider(pid, kOwn);
    static std::string log;
    Apps a({[](const std::string& s) { log += s + "\n"; }, marker});
    a.start(down(1.f));
    check("the player is found by its name", until([&] { return a.now().id == kId && !a.now().title.empty(); }), [&] { return std::to_string(a.now().apps.size()) + " there"; });
    AppsNow n = a.now();
    check("title and artist, cleaned", n.title == "Test song 1" && n.artist == "The Quiet Ones" && n.plays, n.artist + ": " + n.title);
    check("a name for people", n.name == "radioappstest", n.name);
    check("as long as nothing is turned down nothing is changed or noted", is(slider(pid), kOwn) && !there(marker));
    a.press(Press::next);
    check("next", until([&] { return a.now().title == "Test song 2"; }), a.now().title);
    a.press(Press::back);
    check("back", until([&] { return a.now().title == "Test song 1"; }), a.now().title);
    a.toggle();
    check("pause", until([&] { return !a.now().plays; }));
    a.toggle();
    check("play", until([&] { return a.now().plays; }));

    a.wish(down(0.2f));
    check("turned down to its share", until([&] { return is(slider(pid), kOwn * 0.2f); }), [&] { return std::to_string(slider(pid)); });
    check("noted, without a name", there(marker) && [&] { std::ifstream f(marker); std::string all((std::istreambuf_iterator<char>(f)), {}); return all.find("radioapps") == std::string::npos; }());
    a.wish(down(1.f));
    check("given back exactly", until([&] { return slider(pid) == kOwn && !there(marker); }), [&] { return std::to_string(slider(pid)); });

    AppsWish pause = down(1.f);
    pause.share.pause = true;
    a.wish(pause);
    check("a break pauses it", until([&] { return !a.now().plays && a.now().waits; }));
    a.wish(down(1.f));
    check("and it goes on", until([&] { return a.now().plays; }));

    a.wish(down(0.2f));
    until([&] { return is(slider(pid), kOwn * 0.2f); });
    check("off: over in time, and the volume is there again", a.stop(1500) && slider(pid) == kOwn && !there(marker), std::to_string(slider(pid)));

    {
        Program other(L"holder", marker);
        check("somebody else holds it down", until([&] { return is(slider(pid), kOwn * 0.2f); }), [&] { return std::to_string(slider(pid)); });
    }  // killed
    Sleep(100);
    check("killed: it is still down, and the note is there", is(slider(pid), kOwn * 0.2f) && there(marker));
    Apps next({nullptr, marker});
    check("the next start knows it", next.owes());
    next.repay();
    check("and gives it back exactly", until([&] { return slider(pid) == kOwn && !there(marker) && !next.runs(); }), [&] { return std::to_string(slider(pid)); });
    slider(pid, 1.f);  // as Windows had it before this test
    Sleep(50);
    return vtest::finish("radioappstest");
}
