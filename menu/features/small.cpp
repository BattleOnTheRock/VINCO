#include "small.h"
#include <atomic>
#include <cstdio>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../file_core.h"
#include "../host.h"
#include "../shown_text.h"

namespace vinco {

// ---- Money ------------------------------------------------------------------------------------------------------------
namespace {
std::string dollars(int64_t v, const char* plus) {
    const uint64_t amount = v < 0 ? 0u - static_cast<uint64_t>(v) : static_cast<uint64_t>(v);
    return (v < 0 ? "-$" : v > 0 ? std::string(plus) + "$" : "$") + vhshown::grouped(amount, ',');
}
}  // namespace

std::string moneyText(int64_t v) { return v == -1 ? "$ ?" : dollars(v, ""); }
std::string moneyChange(int64_t v) { return dollars(v, "+"); }
std::string moneyRounded(double v) {
    if (!std::isfinite(v)) return "$ ?";
    constexpr double kMost = 9.0e18;  // the largest that surely fits into 64 bits
    return dollars(static_cast<int64_t>(std::llround(std::clamp(v, -kMost, kMost))), "");
}

// ---- Angles -----------------------------------------------------------------------------------------------------------
Vector3 forwardOf(Vector3 r) {
    const float level = std::cos(r.x);
    return Vector3{-std::sin(r.z) * level, std::cos(r.z) * level, std::sin(r.x), 0.f};
}
float shortTurn(float degrees) {
    if (!std::isfinite(degrees)) return 0.f;
    const float a = std::remainder(degrees, 360.f);  // -180 to 180, both possible
    return a <= -180.f ? 180.f : a;
}

// ---- Texts ------------------------------------------------------------------------------------------------------------
std::string shorten(const std::string& text, std::size_t letters) {
    const auto inside = [&](std::size_t at) { return (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80; };
    std::size_t count = 0, cut = 0;  // cut: where the last letter that may stay beside the ellipsis ends
    for (std::size_t at = 0; at < text.size();) {
        if (count + 1 == letters) cut = at;
        if (++count > letters) {
            while (cut > 0 && text[cut - 1] == ' ') --cut;
            return letters ? text.substr(0, cut) + "\xE2\x80\xA6" : std::string();
        }
        for (++at; at < text.size() && inside(at);) ++at;
    }
    return text;
}

// ---- Ending the game --------------------------------------------------------------------------------------------------
void* gameWindowOf(const std::vector<TopWindow>& all) {
    const TopWindow* best = nullptr;
    for (const TopWindow& w : all)
        if (w.visible && !w.owned && w.area > 0 && w.kind != L"ConsoleWindowClass" && w.kind != kOverlayClass && (!best || w.area > best->area)) best = &w;
    return best ? best->handle : nullptr;
}

namespace {
BOOL CALLBACK takeWindow(HWND window, LPARAM list) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId()) return TRUE;
    TopWindow w;
    RECT r{};
    wchar_t kind[128] = L"";
    GetWindowRect(window, &r);
    GetClassNameW(window, kind, 128);
    w.handle = window;
    w.area = static_cast<int64_t>(r.right - r.left) * (r.bottom - r.top);
    w.visible = IsWindowVisible(window) != FALSE;
    w.owned = GetWindow(window, GW_OWNER) != nullptr;
    w.kind = kind;
    reinterpret_cast<std::vector<TopWindow>*>(list)->push_back(std::move(w));
    return TRUE;
}
// Not ExitProcess: that one waits for locks which the game's threads may hold for ever at this moment.
// But first the files that the player was told are saved: that takes a few milliseconds, unless the disk is very busy.
void endNow() {
    constexpr unsigned kLongestWrite = 10000;
    if (!filecore::finish(kLongestWrite)) host::logLine("VINCO: quit: the disk has not taken every file of the menu after ten seconds");
    TerminateProcess(GetCurrentProcess(), 0);
}
bool g_closing = false;             // script thread
std::atomic<bool> g_saving{false};  // as the last tick saw it: only the script thread may ask the game
constexpr DWORD kLongestSave = 30000;
DWORD WINAPI endLater(void* patience) {
    Sleep(static_cast<DWORD>(reinterpret_cast<uintptr_t>(patience)));
    if (g_saving) host::logLine("VINCO: quit: the game is saving - it may finish that");
    for (DWORD waited = 0; g_saving && waited < kLongestSave; waited += 50) Sleep(50);
    host::logLine(g_saving ? "VINCO: quit: the game still saves after half a minute - ended" : "VINCO: quit: the game still runs - ended");
    endNow();
    return 0;
}
}  // namespace

void tickQuit() {
    if (g_closing) g_saving = host::gameIsSaving();
}

Answer quitGame(uint32_t patience, void (*before)()) {
    if (g_closing) return {Outcome::busy, 0, "The game is closing."};
    if (host::gameIsSaving()) return {Outcome::refused, 0, "The game is saving - quit again in a few seconds."};
    if (before) before();
    std::vector<TopWindow> all;
    EnumWindows(takeWindow, reinterpret_cast<LPARAM>(&all));
    const HWND window = static_cast<HWND>(gameWindowOf(all));
    host::logLine(window ? "VINCO: quit: the game's window is asked to close" : "VINCO: quit: no window found - the game is ended");
    if (!window) {
        endNow();
        return {Outcome::failed, 0, {}};
    }
    g_closing = true;
    // The thread below runs in this DLL: it must not be unloaded any more.
    HMODULE own = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&endLater), &own);
    if (const HANDLE thread = CreateThread(nullptr, 0, endLater, reinterpret_cast<void*>(static_cast<uintptr_t>(patience)), 0, nullptr)) CloseHandle(thread);
    PostMessageW(window, WM_CLOSE, 0, 0);
    return {Outcome::waiting, 0, {}};
}

// ---- The map's fog ----------------------------------------------------------------------------------------------------
FogCall FogSwitch::tick(bool on, uint64_t now) {
    if (!on) return std::exchange(hidden, false) ? FogCall::giveBack : FogCall::none;
    if (hidden && now < next) return FogCall::none;
    hidden = true, next = now + 2000;
    return FogCall::hide;
}
void tickMapFog(bool hide, uint64_t now) {
    static FogSwitch fog;
    const FogCall call = fog.tick(hide, now);
    if (call != FogCall::none) vh::invoke<void>(0x1B95E258670B3C14ull, call == FogCall::hide ? TRUE : FALSE);  // SET_MINIMAP_HIDE_FOW
}

}  // namespace vinco
