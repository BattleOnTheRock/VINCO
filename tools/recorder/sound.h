// The sound of one program and of what it started, and of nobody else: Windows' own loopback for a process (Windows 10 2004 and later).
#pragma once
#include "base.h"

#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <mmdeviceapi.h>
#include <wrl/implements.h>

#include <atomic>
#include <deque>
#include <mutex>
#include <thread>

namespace rec {

class GameSound {
public:
    struct Piece { int64_t at = 0; std::vector<int16_t> pairs; };  // when its first sample was, and left, right, left ...
    explicit GameSound(DWORD process) {
        ready_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        thread_ = std::thread([this, process] { listen(process); });
    }
    ~GameSound() {
        stop_ = true, SetEvent(ready_);
        if (thread_.joinable()) thread_.join();
        CloseHandle(ready_);
    }
    std::deque<Piece> all() {
        std::lock_guard<std::mutex> lock(gate_);
        return std::exchange(pieces_, {});
    }
    int state() const { return state_; }  // 0 not yet, 1 listens, -1 not possible
    std::string why() { std::lock_guard<std::mutex> lock(gate_); return why_; }

private:
    struct Answer : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, Microsoft::WRL::FtmBase, IActivateAudioInterfaceCompletionHandler> {
        HANDLE came = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        AUDIOCLIENT_ACTIVATION_PARAMS asked{};  // Windows may read it as long as it has this
        ~Answer() override { CloseHandle(came); }
        STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*) override { return SetEvent(came), S_OK; }
    };
    // The sound may go away while it films: the headphones are pulled out, the sound of Windows starts anew. Then it is asked for again, until the film ends;
    // the clock of the pieces says how long the gap was.
    void listen(DWORD process) {
        const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        while (!stop_) {
            try { hear(process); } catch (const std::exception& e) {
                std::lock_guard<std::mutex> lock(gate_);
                why_ = e.what();
                if (state_ != 1) state_ = -1;  // it never was there; once it was, it stays: the film has it
            }
            for (int i = 0; i < 20 && !stop_; ++i) Sleep(50);
        }
        if (com) CoUninitialize();
    }
    void hear(DWORD process) {
        const auto answer = Microsoft::WRL::Make<Answer>();
        auto& p = answer->asked;
        p.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
        p.ProcessLoopbackParams = {process, PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE};
        PROPVARIANT v{};
        v.vt = VT_BLOB, v.blob.cbSize = sizeof p, v.blob.pBlobData = reinterpret_cast<BYTE*>(&p);
        ComPtr<IActivateAudioInterfaceAsyncOperation> asks;
        must(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, answer.Get(), &asks), "Windows does not give the sound of one program");
        for (int i = 0; WaitForSingleObject(answer->came, 50) != WAIT_OBJECT_0; ++i) if (stop_ || i == 100) throw Trouble("Windows does not answer about the sound");
        HRESULT hr = E_FAIL;
        ComPtr<IUnknown> got;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioCaptureClient> from;
        must(asks->GetActivateResult(&hr, &got), "the sound of the program"), must(hr, "the sound of the program"), must(got.As(&client), "the sound of the program");
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
        must(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 2'000'000, 0, &f, nullptr), "the sound of the program does not begin");
        must(client->SetEventHandle(ready_), "sound event"), must(client->GetService(IID_PPV_ARGS(&from)), "sound service"), must(client->Start(), "the sound does not start");
        state_ = 1;
        while (!stop_) {
            WaitForSingleObject(ready_, 100);
            UINT32 next = 0;
            while (!stop_) {
                must(from->GetNextPacketSize(&next), "the sound of the program is gone");
                if (!next) break;
                BYTE* data = nullptr;
                UINT32 count = 0;
                DWORD flags = 0;
                UINT64 place = 0, clock = 0;
                must(from->GetBuffer(&data, &count, &flags, &place, &clock), "the sound of the program is gone");
                Piece piece;
                // The clock of the packet, unless Windows gives none: then what just came ends now.
                piece.at = clock && !(flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) ? static_cast<int64_t>(clock) : now() - int64_t{count} * kSecond / 48000;
                piece.pairs.assign(size_t{count} * 2, 0);
                if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) std::memcpy(piece.pairs.data(), data, size_t{count} * 4);
                from->ReleaseBuffer(count);
                std::lock_guard<std::mutex> lock(gate_);
                pieces_.push_back(std::move(piece));
                while (pieces_.size() > 3000) pieces_.pop_front();  // half a minute when nobody asks
            }
        }
        client->Stop();
    }
    HANDLE ready_ = nullptr;
    std::atomic<bool> stop_{false};
    std::atomic<int> state_{0};
    std::mutex gate_;
    std::deque<Piece> pieces_;
    std::string why_;
    std::thread thread_;
};
}  // namespace rec
