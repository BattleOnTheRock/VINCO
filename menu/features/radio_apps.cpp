// See radio_apps.h.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <appmodel.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <roapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <windows.media.control.h>
#include <wrl/client.h>
#undef small  // rpcndr.h makes it "char"

#include <atomic>
#include <map>
#include <mutex>
#include <optional>

#include "../file_core.h"
#include "../text_core.h"
#include "radio_apps.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace vinco::radio {
namespace {
using Microsoft::WRL::ComPtr;
namespace control = ABI::Windows::Media::Control;
namespace foundation = ABI::Windows::Foundation;

constexpr PROPERTYKEY kTarget = {{0xB9B4B3FC, 0x2B51, 0x4A42, {0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25}}, 2};  // System.Link.TargetParsingPath

struct HandleEnd { void operator()(HANDLE h) const { CloseHandle(h); } };
using Handle = std::unique_ptr<void, HandleEnd>;

std::string numberOf(const wchar_t* name) {  // FNV-1a: the note holds no names, they have the player's folders in them
    uint64_t h = 14695981039346656037ull;
    for (; name && *name; ++name) h = (h ^ static_cast<uint16_t>(*name)) * 1099511628211ull;
    char b[24];
    snprintf(b, sizeof b, "%016llX", static_cast<unsigned long long>(h));
    return b;
}
bool sameWord(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
std::wstring lastPart(const std::wstring& path) { return path.substr(path.find_last_of(L"\\/") + 1); }

// The few functions of the Windows Runtime, looked up when they are needed.
struct Runtime {
    HMODULE at = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    decltype(&::RoGetActivationFactory) factory = nullptr;
    decltype(&::WindowsCreateString) make = nullptr;
    decltype(&::WindowsDeleteString) drop = nullptr;
    decltype(&::WindowsGetStringRawBuffer) raw = nullptr;
    Runtime() {
        const auto take = [this](auto& f, const char* name) { f = at ? reinterpret_cast<std::decay_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(at, name))) : nullptr; };
        take(factory, "RoGetActivationFactory"), take(make, "WindowsCreateString"), take(drop, "WindowsDeleteString"), take(raw, "WindowsGetStringRawBuffer");
    }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    ~Runtime() { if (at) FreeLibrary(at); }
    bool ok() const { return factory && make && drop && raw; }
    std::wstring text(HSTRING s) const {  // and lets go of it
        UINT32 n = 0;
        const wchar_t* const p = s ? raw(s, &n) : nullptr;
        std::wstring out = p ? std::wstring(p, (std::min)(n, 2000u)) : std::wstring();
        if (s) drop(s);
        return out;
    }
};

class ThisPc : public System {
public:
    explicit ThisPc(std::filesystem::path marker) : marker_(std::move(marker)) {}
    bool apps(std::vector<App>& out) override {
        if (!manager()) return false;
        sessions_.clear();
        ComPtr<control::IGlobalSystemMediaTransportControlsSession> current;
        (void)manager_->GetCurrentSession(&current);
        std::wstring now;
        if (HSTRING s = nullptr; current && SUCCEEDED(current->get_SourceAppUserModelId(&s))) now = ro_.text(s);
        ComPtr<foundation::Collections::IVectorView<control::GlobalSystemMediaTransportControlsSession*>> all;
        unsigned n = 0;
        if (FAILED(manager_->GetSessions(&all)) || FAILED(all->get_Size(&n))) return manager_.Reset(), false;
        for (unsigned i = 0; i < (std::min)(n, 20u); ++i) {
            ComPtr<control::IGlobalSystemMediaTransportControlsSession> one;
            HSTRING s = nullptr;
            if (FAILED(all->GetAt(i, &one)) || FAILED(one->get_SourceAppUserModelId(&s))) continue;
            const std::wstring id = ro_.text(s);
            const std::string key = textcore::fromWide(id);
            if (key.empty() || sessions_.count(key)) continue;  // two windows of one program are one
            App a;
            a.id = key, a.name = known(id).name, a.current = id == now;
            ComPtr<control::IGlobalSystemMediaTransportControlsSessionPlaybackInfo> info;
            ComPtr<control::IGlobalSystemMediaTransportControlsSessionPlaybackControls> can;
            control::GlobalSystemMediaTransportControlsSessionPlaybackStatus status{};
            if (SUCCEEDED(one->GetPlaybackInfo(&info)) && info) {
                if (SUCCEEDED(info->get_PlaybackStatus(&status))) a.plays = status == control::GlobalSystemMediaTransportControlsSessionPlaybackStatus_Playing;
                boolean yes = FALSE;
                if (SUCCEEDED(info->get_Controls(&can)) && can) {
                    a.canNext = SUCCEEDED(can->get_IsNextEnabled(&yes)) && yes;
                    a.canBack = SUCCEEDED(can->get_IsPreviousEnabled(&yes)) && yes;
                    a.canPause = SUCCEEDED(can->get_IsPauseEnabled(&yes)) && yes;
                }
            }
            sessions_[key] = one;
            out.push_back(std::move(a));
        }
        return true;
    }
    void song(const std::string& id, std::string& artist, std::string& title) override {
        const auto it = sessions_.find(id);
        if (it == sessions_.end()) return;
        ComPtr<foundation::IAsyncOperation<control::GlobalSystemMediaTransportControlsSessionMediaProperties*>> ask;
        ComPtr<control::IGlobalSystemMediaTransportControlsSessionMediaProperties> p;
        if (FAILED(it->second->TryGetMediaPropertiesAsync(&ask)) || !over(ask.Get(), 700) || FAILED(ask->GetResults(&p)) || !p) return;
        HSTRING s = nullptr;
        if (SUCCEEDED(p->get_Title(&s))) title = textcore::fromWide(ro_.text(s));
        s = nullptr;
        if (SUCCEEDED(p->get_Artist(&s))) artist = textcore::fromWide(ro_.text(s));
    }
    bool press(const std::string& id, Press what) override {
        const auto it = sessions_.find(id);
        if (it == sessions_.end()) return false;
        ComPtr<foundation::IAsyncOperation<bool>> ask;
        control::IGlobalSystemMediaTransportControlsSession* const s = it->second.Get();
        const HRESULT hr = what == Press::play ? s->TryPlayAsync(&ask) : what == Press::pause ? s->TryPauseAsync(&ask) : what == Press::next ? s->TrySkipNextAsync(&ask) : s->TrySkipPreviousAsync(&ask);
        boolean good = FALSE;
        return SUCCEEDED(hr) && over(ask.Get(), 900) && SUCCEEDED(ask->GetResults(&good)) && good;
    }
    std::vector<Slider> sliders(const std::string& id) override {
        std::vector<Slider> out;
        volumes_.clear();
        const auto app = known_.find(id);
        ComPtr<IMMDeviceEnumerator> all;
        ComPtr<IMMDeviceCollection> outputs;
        UINT n = 0;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) || FAILED(all->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &outputs)) ||
            FAILED(outputs->GetCount(&n)))
            return out;
        for (UINT i = 0; i < n; ++i) {
            ComPtr<IMMDevice> device;
            ComPtr<IAudioSessionManager2> manager;
            ComPtr<IAudioSessionEnumerator> list;
            int count = 0;
            if (FAILED(outputs->Item(i, &device)) || FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(manager.GetAddressOf()))) ||
                FAILED(manager->GetSessionEnumerator(&list)) || FAILED(list->GetCount(&count)))
                continue;
            for (int k = 0; k < count; ++k) {
                ComPtr<IAudioSessionControl> c;
                ComPtr<IAudioSessionControl2> more;
                ComPtr<ISimpleAudioVolume> volume;
                DWORD pid = 0;
                Slider s;
                if (FAILED(list->GetSession(k, &c)) || FAILED(c.As(&more)) || more->IsSystemSoundsSession() == S_OK || FAILED(more->GetProcessId(&pid)) || !pid || pid == GetCurrentProcessId() ||
                    FAILED(c.As(&volume)) || FAILED(volume->GetMasterVolume(&s.level)))
                    continue;
                LPWSTR one = nullptr, name = nullptr;
                const bool good = SUCCEEDED(more->GetSessionInstanceIdentifier(&one)) && SUCCEEDED(more->GetSessionIdentifier(&name)) && one && name;
                if (good) s.id = numberOf(one), s.name = numberOf(name), s.mine = app != known_.end() && belongs(pid, app->second), out.push_back(std::move(s)), volumes_.push_back(volume);
                CoTaskMemFree(one), CoTaskMemFree(name);
            }
        }
        return out;
    }
    void set(std::size_t slider, float level) override {
        if (slider < volumes_.size()) (void)volumes_[slider]->SetMasterVolume(std::clamp(level, 0.f, 1.f), nullptr);
    }
    bool note(const std::vector<std::string>& lines) override {
        std::error_code ec;
        if (lines.empty()) return !std::filesystem::exists(marker_, ec) || std::filesystem::remove(marker_, ec);
        std::string text = "# The menu's radio has turned these programs down for the game: a number made from the name, its own volume, the lowest one it got.\n"
                           "# This file goes when they have their volume again. If it is still here at the next start, that is done first.\n";
        for (const std::string& l : lines) text += l + "\n";
        return filecore::writeWhole(marker_, text);
    }

private:
    struct Known { std::string name; std::wstring family; std::vector<std::wstring> programs; };
    template <class Operation> static bool over(Operation* ask, unsigned most) {
        ComPtr<IAsyncInfo> info;
        if (!ask || FAILED(ask->QueryInterface(IID_PPV_ARGS(&info)))) return false;
        for (const ULONGLONG until = GetTickCount64() + most;; Sleep(5)) {
            AsyncStatus s = AsyncStatus::Started;
            if (FAILED(info->get_Status(&s))) return false;
            if (s != AsyncStatus::Started) return s == AsyncStatus::Completed;
            if (GetTickCount64() >= until) return info->Cancel(), false;
        }
    }
    bool manager() {
        if (manager_) return true;
        if (!ro_.ok()) return false;
        HSTRING name = nullptr;
        ComPtr<control::IGlobalSystemMediaTransportControlsSessionManagerStatics> make;
        ComPtr<foundation::IAsyncOperation<control::GlobalSystemMediaTransportControlsSessionManager*>> ask;
        const std::wstring cls = RuntimeClass_Windows_Media_Control_GlobalSystemMediaTransportControlsSessionManager;
        if (FAILED(ro_.make(cls.c_str(), static_cast<UINT32>(cls.size()), &name))) return false;
        const HRESULT hr = ro_.factory(name, IID_PPV_ARGS(&make));
        ro_.drop(name);
        return SUCCEEDED(hr) && SUCCEEDED(make->RequestAsync(&ask)) && over(ask.Get(), 2500) && SUCCEEDED(ask->GetResults(&manager_)) && manager_;
    }
    // What Windows' list of programs says about one: its name, and which file it starts.
    const Known& known(const std::wstring& id) {
        const std::string key = textcore::fromWide(id);
        if (const auto it = known_.find(key); it != known_.end()) return it->second;
        if (known_.size() > 100) known_.clear();
        Known k;
        const std::wstring last = lastPart(id);
        const std::size_t cut = id.find(L'!');
        if (cut != std::wstring::npos) k.family = id.substr(0, cut);
        const bool program = last.size() > 4 && sameWord(last.substr(last.size() - 4), L".exe");
        k.programs.push_back(program ? last : last + L".exe");
        ComPtr<IShellItem2> item;
        if (id.size() < 200 && id.find(L"..") == std::wstring::npos && SUCCEEDED(SHCreateItemFromParsingName((L"shell:AppsFolder\\" + id).c_str(), nullptr, IID_PPV_ARGS(&item)))) {
            LPWSTR s = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &s)) && s) k.name = cleanName(textcore::fromWide({s, wcsnlen(s, 200)}), 40);
            CoTaskMemFree(s), s = nullptr;
            if (SUCCEEDED(item->GetString(kTarget, &s)) && s) k.programs.push_back(lastPart(s));
            CoTaskMemFree(s);
        }
        if (k.name.empty()) k.name = cleanName(textcore::fromWide(program ? last.substr(0, last.size() - 4) : last), 40);
        if (k.name.empty()) k.name = "?";
        return known_[key] = std::move(k);
    }
    static bool belongs(DWORD pid, const Known& k) {
        const Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
        if (!p) return false;
        wchar_t b[1024];
        if (!k.family.empty()) {
            UINT32 n = static_cast<UINT32>(std::size(b));
            return GetPackageFamilyName(p.get(), &n, b) == ERROR_SUCCESS && sameWord(b, k.family);
        }
        DWORD n = static_cast<DWORD>(std::size(b));
        if (!QueryFullProcessImageNameW(p.get(), 0, b, &n)) return false;
        const std::wstring file = lastPart(b);
        return std::any_of(k.programs.begin(), k.programs.end(), [&](const std::wstring& x) { return sameWord(x, file); });
    }

    Runtime ro_;
    std::filesystem::path marker_;
    ComPtr<control::IGlobalSystemMediaTransportControlsSessionManager> manager_;
    std::map<std::string, ComPtr<control::IGlobalSystemMediaTransportControlsSession>> sessions_;
    std::map<std::string, Known> known_;
    std::vector<ComPtr<ISimpleAudioVolume>> volumes_;
};
std::vector<std::string> notedIn(const std::filesystem::path& marker) {
    std::vector<std::string> out;
    std::string text;
    if (filecore::readWhole(marker, text, 64 * 1024) != filecore::Read::done) return out;
    textcore::Lines lines = textcore::Lines::of(std::move(text));
    for (std::string_view l; out.size() < 100 && lines.next(l);) out.emplace_back(l);
    return out;
}
}  // namespace

struct Apps::Inside {
    Host host;
    mutable std::mutex lock;  // for the four below
    AppsWish wish;
    AppsNow now;
    std::vector<Press> presses;
    bool toggle = false;
    unsigned patience = 4000;  // how long a program that has gone is waited for when it ends
    std::atomic<bool> runs{true};
    const Handle wake{CreateEventW(nullptr, FALSE, FALSE, nullptr)};

    void loop() {
        ThisPc windows(host.marker);
        Watcher watcher(windows, notedIn(host.marker));
        ULONGLONG endFrom = 0;
        bool told = false;
        std::string of;
        while (true) {
            AppsWish w;
            {
                const std::lock_guard<std::mutex> hold(lock);
                w = wish;
                for (const Press p : std::exchange(presses, {})) watcher.press(p);
                if (std::exchange(toggle, false)) watcher.toggle();
            }
            const ULONGLONG t = GetTickCount64();
            const unsigned next = watcher.round(w, t);
            if (w.on && !watcher.now.answers && !std::exchange(told, true)) log("Windows does not say what plays on this PC");
            if (watcher.now.id != of) {
                of = watcher.now.id;
                log(of.empty() ? "nothing plays on this PC" : "a program on this PC is followed");  // which one is nobody's business
            }
            {
                const std::lock_guard<std::mutex> hold(lock);
                now = watcher.now;
            }
            if (w.on) endFrom = 0;
            else {
                if (!endFrom) endFrom = t;
                if (watcher.done()) return log("every volume is as it was");
                if (t - endFrom > patience) return log("a program that was turned down is not there any more: its volume is given back at the next start");
            }
            WaitForSingleObject(wake.get(), endFrom && t - endFrom > 10000 ? 5000 : next);
        }
    }
    void log(const std::string& s) const { if (host.log) host.log("radio: " + s); }
    static DWORD WINAPI thread(LPVOID p) {
        HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&kTarget), &self);
        {
            const std::unique_ptr<std::shared_ptr<Inside>> in(static_cast<std::shared_ptr<Inside>*>(p));
            const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            try {
                (*in)->loop();
            } catch (const std::exception& e) {
                (*in)->log(std::string("what plays on this PC: stopped: ") + e.what());
            } catch (...) {
                (*in)->log("what plays on this PC: stopped by a fault");
            }
            if (SUCCEEDED(co)) CoUninitialize();
            (*in)->runs = false;
        }
        if (self) FreeLibraryAndExitThread(self, 0);
        return 0;
    }
};

bool Apps::owes() const {
    std::error_code ec;
    return std::filesystem::exists(host_.marker, ec);
}
void Apps::begin(const AppsWish& w, unsigned patience) {
    in_ = std::make_shared<Inside>();
    in_->host = host_, in_->wish = w, in_->patience = patience;
    auto own = std::make_unique<std::shared_ptr<Inside>>(in_);
    const HANDLE t = CreateThread(nullptr, 0, &Inside::thread, own.get(), 0, nullptr);
    if (!t) return in_.reset();
    (void)own.release();
    CloseHandle(t);
}
void Apps::start(const AppsWish& w) { runs() ? wish(w) : begin(w, 4000); }
void Apps::repay() {
    AppsWish w;
    w.on = false;
    if (!runs() && owes()) begin(w, 600000);
}
bool Apps::stop(unsigned most) {
    if (!in_) return true;
    {
        const std::lock_guard<std::mutex> hold(in_->lock);
        in_->wish.on = false, in_->wish.hurry = most > 0;
    }
    SetEvent(in_->wake.get());
    for (const ULONGLONG until = GetTickCount64() + most; in_->runs && GetTickCount64() < until;) Sleep(5);
    return !in_->runs;
}
bool Apps::runs() const { return in_ && in_->runs; }
void Apps::wish(const AppsWish& w) {
    if (!in_) return;
    bool other;
    {
        const std::lock_guard<std::mutex> hold(in_->lock);
        other = in_->wish.id != w.id || in_->wish.on != w.on || in_->wish.share.part != w.share.part || in_->wish.share.pause != w.share.pause;
        in_->wish = w;
    }
    if (other) SetEvent(in_->wake.get());
}
void Apps::press(Press p) {
    if (!in_) return;
    { const std::lock_guard<std::mutex> hold(in_->lock); if (in_->presses.size() < 8) in_->presses.push_back(p); }
    SetEvent(in_->wake.get());
}
void Apps::toggle() {
    if (!in_) return;
    { const std::lock_guard<std::mutex> hold(in_->lock); in_->toggle = !in_->toggle; }
    SetEvent(in_->wake.get());
}
AppsNow Apps::now() const {
    if (!in_) return {};
    const std::lock_guard<std::mutex> hold(in_->lock);
    return in_->now;
}
AppsLook lookOnce() {
    AppsLook l;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        ThisPc w({});
        std::vector<App> all;
        l.answers = w.apps(all), l.apps = static_cast<int>(all.size()), l.sliders = static_cast<int>(w.sliders({}).size());
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return l;
}
std::filesystem::path musicFolder() {
    PWSTR at = nullptr;
    std::filesystem::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, KF_FLAG_DONT_VERIFY, nullptr, &at)) && at) out = at;
    CoTaskMemFree(at);
    return out;
}
void showFolder(const std::filesystem::path& folder) { ShellExecuteW(nullptr, L"explore", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }

}  // namespace vinco::radio
