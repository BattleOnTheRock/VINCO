// See own_loudness.h. Everything is opened and let go again within the call, so no thread and no object of Windows stays behind.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <algorithm>

#include "own_loudness.h"

#pragma comment(lib, "ole32.lib")

namespace vinco {
namespace {
using Microsoft::WRL::ComPtr;
float ask() {
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    int count = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices))) ||
        FAILED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device)) ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(&sessions)) || FAILED(sessions->GetCount(&count)))
        return -1.f;
    float most = -1.f;
    for (int i = 0; i < count; ++i) {
        ComPtr<IAudioSessionControl> one;
        ComPtr<IAudioSessionControl2> who;
        ComPtr<IAudioMeterInformation> meter;
        DWORD process = 0;
        float peak = 0.f;
        if (FAILED(sessions->GetSession(i, &one)) || FAILED(one.As(&who)) || FAILED(who->GetProcessId(&process)) || process != GetCurrentProcessId()) continue;
        if (SUCCEEDED(one.As(&meter)) && SUCCEEDED(meter->GetPeakValue(&peak))) most = std::max(most, peak);
    }
    return most;
}
}  // namespace

float ownLoudness() {
    const HRESULT began = CoInitializeEx(nullptr, COINIT_MULTITHREADED);  // a thread that has begun already, in either way, serves as well
    const float loud = ask();
    if (SUCCEEDED(began)) CoUninitialize();
    return loud;
}
}  // namespace vinco
