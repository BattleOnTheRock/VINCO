// The file: H.264 or HEVC and AAC in an MP4, by Media Foundation, on the graphics card where it can. While it grows it is called .part and, in H.264, is
// made of pieces that stand for themselves; at its end it becomes an ordinary MP4 and gets its name (whole.h).
#pragma once
#include "base.h"
#include "whole.h"

#include <codecapi.h>

namespace rec {

struct Form {
    int w = 0, h = 0, fps = 60;
    bool hevc = false, sound = true;
    int mbit = 0;  // 0: by size and rate
    int rate() const { return (mbit ? mbit : std::clamp(static_cast<int>(int64_t{w} * h * fps * (hevc ? 9 : 14) / 100 / 1'000'000), 6, 160)) * 1'000'000; }
};

inline ComPtr<IMFMediaType> videoType(const Form& f, const GUID& kind) {
    ComPtr<IMFMediaType> t;
    must(MFCreateMediaType(&t), "media type");
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), t->SetGUID(MF_MT_SUBTYPE, kind);
    t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    MFSetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, static_cast<UINT32>(f.w), static_cast<UINT32>(f.h));
    MFSetAttributeRatio(t.Get(), MF_MT_FRAME_RATE, static_cast<UINT32>(f.fps), 1), MFSetAttributeRatio(t.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709), t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
    t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709), t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    return t;
}
inline ComPtr<IMFMediaType> soundType(const GUID& kind) {  // 48 kHz, two channels
    ComPtr<IMFMediaType> t;
    must(MFCreateMediaType(&t), "media type");
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), t->SetGUID(MF_MT_SUBTYPE, kind);
    t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000), t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2), t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    if (kind == MFAudioFormat_PCM) t->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4), t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 192000), t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
    else t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
    return t;
}

// A .part gets its name. It never takes the place of a film that is there.
inline path named(const path& part) {
    const path want = path(part).replace_extension();
    path to = want;
    for (int i = 2; i < 1000; ++i) {
        if (MoveFileExW(part.c_str(), to.c_str(), 0)) return to;
        if (const DWORD why = GetLastError(); why != ERROR_ALREADY_EXISTS && why != ERROR_FILE_EXISTS) break;
        to = want.parent_path() / (want.stem().wstring() + L"-" + std::to_wstring(i) + want.extension().wstring());
    }
    return part;
}

class Movie {
public:
    // Not every card has every encoder, not every encoder takes every size (H.264 often ends at 4096 across), and some have no more room beside a stream.
    // So: what was asked for, then the other kind, then what was asked for by the processor.
    Movie(Device& d, const path& file, const Form& f) : form(f), file_(file), part_(path(file) += L".part") {
        std::string why;
        for (const bool card : {true, false}) for (const bool other : {false, true}) for (const bool pieces : {true, false}) {
            form.hevc = f.hevc != other;
            if (pieces && form.hevc) continue;  // Windows writes H.264 in pieces only: an HEVC film is lost when the program dies
            try {
                open(d, card, pieces);
                if (!card || hardware_) return;
                why = "no encoder of the graphics card takes this";  // Windows took its own without a word
            } catch (const Trouble& t) { if (why.empty()) why = t.what(); }
            writer_.Reset(), pool_.Reset();
            std::error_code none;
            std::filesystem::remove(part_, none);
        }
        throw Trouble(why);
    }
    ~Movie() { if (writer_) try { close(); } catch (const std::exception&) {} }

private:
    void open(Device& d, bool card, bool pieces) {
        const Form& f = form;
        ComPtr<IMFAttributes> how;
        must(MFCreateAttributes(&how, 4), "attributes");
        how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, card), how->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
        how->SetUnknown(MF_SINK_WRITER_D3D_MANAGER, d.manager.Get()), how->SetGUID(MF_TRANSCODE_CONTAINERTYPE, pieces ? MFTranscodeContainerType_FMPEG4 : MFTranscodeContainerType_MPEG4);
        must(MFCreateSinkWriterFromURL(part_.c_str(), nullptr, how.Get(), &writer_), "the file cannot be made");
        const auto to = videoType(f, f.hevc ? MFVideoFormat_HEVC : MFVideoFormat_H264);
        to->SetUINT32(MF_MT_AVG_BITRATE, static_cast<UINT32>(f.rate()));
        to->SetUINT32(MF_MT_MPEG2_PROFILE, f.hevc ? static_cast<UINT32>(eAVEncH265VProfile_Main_420_8) : static_cast<UINT32>(eAVEncH264VProfile_High));
        must(writer_->AddStream(to.Get(), &video_), "no encoder for this kind of film");
        const auto from = videoType(f, MFVideoFormat_NV12);
        ComPtr<IMFAttributes> encoder;
        MFCreateAttributes(&encoder, 4);
        encoder->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_PeakConstrainedVBR);
        encoder->SetUINT32(CODECAPI_AVEncCommonMeanBitRate, static_cast<UINT32>(f.rate())), encoder->SetUINT32(CODECAPI_AVEncCommonMaxBitRate, static_cast<UINT32>(f.rate() / 2 * 3));
        encoder->SetUINT32(CODECAPI_AVEncMPVGOPSize, static_cast<UINT32>(f.fps));
        if (FAILED(writer_->SetInputMediaType(video_, from.Get(), encoder.Get()))) must(writer_->SetInputMediaType(video_, from.Get(), nullptr), "the encoder does not take the picture");
        if (f.sound) {
            must(writer_->AddStream(soundType(MFAudioFormat_AAC).Get(), &sound_), "no encoder for the sound");
            must(writer_->SetInputMediaType(sound_, soundType(MFAudioFormat_PCM).Get(), nullptr), "the encoder does not take the sound");
        }
        ComPtr<IMFAttributes> memory;
        MFCreateAttributes(&memory, 2);
        memory->SetUINT32(MF_SA_D3D11_BINDFLAGS, D3D11_BIND_RENDER_TARGET), memory->SetUINT32(MF_SA_D3D11_USAGE, D3D11_USAGE_DEFAULT);
        must(MFCreateVideoSampleAllocatorEx(IID_PPV_ARGS(&pool_)), "picture memory");
        must(pool_->SetDirectXManager(d.manager.Get()), "picture memory");
        must(pool_->InitializeSampleAllocatorEx(4, 32, memory.Get(), from.Get()), "no memory for pictures of this size");
        must(writer_->BeginWriting(), "the file cannot be begun");
        hardware_ = [&] {
            ComPtr<IMFSinkWriterEx> more;
            GUID kind{};
            ComPtr<IMFTransform> t;
            if (FAILED(writer_.As(&more)) || FAILED(more->GetTransformForStream(video_, 0, &kind, &t))) return false;
            ComPtr<IMFAttributes> a;
            UINT32 async = 0;
            return SUCCEEDED(t->GetAttributes(&a)) && SUCCEEDED(a->GetUINT32(MF_TRANSFORM_ASYNC, &async)) && async;  // those of the graphics cards are, that of Windows is not
        }();
    }

public:
    // A free picture of the pool; null: the encoder is behind.
    ComPtr<IMFSample> room(int wait) {
        ComPtr<IMFSample> s;
        for (;; --wait) {
            const HRESULT hr = pool_->AllocateSample(&s);
            if (SUCCEEDED(hr)) return s;
            if (hr != MF_E_SAMPLEALLOCATOR_EMPTY) must(hr, "picture memory");
            if (wait <= 0) return nullptr;
            Sleep(1);
        }
    }
    static void draw(Painter& p, IMFSample* s, uint32_t number) {
        ComPtr<IMFMediaBuffer> b;
        ComPtr<IMFDXGIBuffer> on;
        ComPtr<ID3D11Texture2D> t;
        UINT slice = 0;
        must(s->GetBufferByIndex(0, &b), "picture"), must(b.As(&on), "picture"), must(on->GetResource(IID_PPV_ARGS(&t)), "picture"), on->GetSubresourceIndex(&slice);
        p.finish(t.Get(), slice, number);
        DWORD most = 0;
        b->GetMaxLength(&most), b->SetCurrentLength(most);
    }
    int64_t timeOf(int64_t frame) const { return frame * kSecond / form.fps; }
    void video(IMFSample* s, int64_t frame) {
        s->SetSampleTime(timeOf(frame)), s->SetSampleDuration(timeOf(frame + 1) - timeOf(frame));
        must(writer_->WriteSample(video_, s), "a picture cannot be written");
        ++frames;
    }
    void sound(const int16_t* pairs, size_t count) {  // goes on where the last ended; null: silence
        while (count && form.sound) {
            const size_t part = std::min<size_t>(count, 4800);
            ComPtr<IMFMediaBuffer> b;
            ComPtr<IMFSample> s;
            BYTE* at = nullptr;
            const DWORD bytes = static_cast<DWORD>(part * 4);
            must(MFCreateMemoryBuffer(bytes, &b), "sound memory"), must(b->Lock(&at, nullptr, nullptr), "sound memory");
            if (pairs) std::memcpy(at, pairs, bytes), pairs += part * 2; else std::memset(at, 0, bytes);
            b->Unlock(), b->SetCurrentLength(bytes);
            must(MFCreateSample(&s), "sound"), s->AddBuffer(b.Get());
            const auto when = [](int64_t n) { return n * kSecond / 48000; };
            s->SetSampleTime(when(heard)), s->SetSampleDuration(when(heard + static_cast<int64_t>(part)) - when(heard));
            must(writer_->WriteSample(sound_, s.Get()), "the sound cannot be written");
            heard += static_cast<int64_t>(part), count -= part;
        }
    }
    void close() {
        const HRESULT hr = frames ? writer_->Finalize() : E_ABORT;
        writer_.Reset(), pool_.Reset();
        if (!frames) { std::error_code none; std::filesystem::remove(part_, none); return; }
        const whole::Is is = whole::make(part_).is;  // also when the end could not be written: what is there is a film
        if (is == whole::Is::empty || (FAILED(hr) && is == whole::Is::broken)) must(FAILED(hr) ? hr : E_FAIL, "the end of the file cannot be written");
        if (is != whole::Is::made && is != whole::Is::already) say("  the film stays in pieces: most programs can play it, not all can cut it");
        file_ = named(part_);
        must(hr, "the end of the file cannot be written");
    }
    void drop() {  // half a film that nobody wants
        writer_.Reset(), pool_.Reset();
        std::error_code none;
        std::filesystem::remove(part_, none);
    }
    bool hardware() const { return hardware_; }
    const path& file() const { return file_; }
    Form form;  // as it became: the kind may be another than the one asked for
    int64_t frames = 0, heard = 0;  // pictures, and pairs of samples

private:
    path file_, part_;
    ComPtr<IMFSinkWriter> writer_;
    ComPtr<IMFVideoSampleAllocatorEx> pool_;
    DWORD video_ = 0, sound_ = 0;
    bool hardware_ = false;
};
}  // namespace rec
