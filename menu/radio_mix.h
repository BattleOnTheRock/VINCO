// Your own radio station: two songs become one stream (2026-12-24). Nothing of Windows in here; tests/radiotest.cpp listens to it.
//
// Two threads meet in a Mixer and never wait for each other. The one that reads files fills a deck (EMPTY, fill, READY) and goes on filling it
// while it plays. The one that feeds the sound card calls render(), which alone decides when a deck starts, blends over and is empty again.
// A song that comes too late leaves silence, never a loop or a crackle.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vinco::radio {

constexpr int kRate = 48000;  // what we mix in; Windows fits it to the sound card
struct Frame { float l = 0.f, r = 0.f; };

// One thread writes, one reads.
class Ring {
public:
    void open(std::size_t frames) { data_.assign(frames, {}), read_ = write_ = 0; }
    void clear() { read_ = write_.load(); }  // only while nobody reads
    std::size_t ready() const { return static_cast<std::size_t>(write_.load(std::memory_order_acquire) - read_.load(std::memory_order_relaxed)); }
    std::size_t room() const { return data_.size() - static_cast<std::size_t>(write_.load(std::memory_order_relaxed) - read_.load(std::memory_order_acquire)); }
    std::size_t write(const Frame* from, std::size_t n) {
        n = (std::min)(n, room());
        const uint64_t at = write_.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < n; ++i) data_[static_cast<std::size_t>((at + i) % data_.size())] = from[i];
        write_.store(at + n, std::memory_order_release);
        return n;
    }
    bool take(Frame& f) {
        const uint64_t at = read_.load(std::memory_order_relaxed);
        if (at == write_.load(std::memory_order_acquire)) return false;
        f = data_[static_cast<std::size_t>(at % data_.size())];
        read_.store(at + 1, std::memory_order_release);
        return true;
    }

private:
    std::vector<Frame> data_;
    std::atomic<uint64_t> read_{0}, write_{0};
};

// Any rate and any number of channels to our two at 48,000: every new value is worked out from 16 old ones on each side (a sinc under a
// Blackman window), so that nothing is heard that was not in the song.
class Resampler {
public:
    void begin(int rate, int channels) {
        rate_ = std::clamp(rate, 4000, 384000), channels_ = (std::max)(1, channels);
        step_ = static_cast<double>(rate_) / kRate, narrow_ = (std::max)(1.0, step_);
        half_ = static_cast<int>(std::ceil(kZeros * narrow_));
        in_.assign(static_cast<std::size_t>(half_), {});  // silence before the first value
        at_ = half_;
    }
    void push(const float* samples, std::size_t frames, std::vector<Frame>& out) {
        for (std::size_t i = 0; i < frames; ++i) {
            const Frame f = two(samples + i * static_cast<std::size_t>(channels_));
            if (rate_ == kRate) out.push_back(f);
            else in_.push_back(f);
        }
        if (rate_ != kRate) work(out);
    }
    void finish(std::vector<Frame>& out) {  // the last few values
        if (rate_ == kRate) return;
        in_.insert(in_.end(), static_cast<std::size_t>(half_), {});
        work(out);
    }

private:
    static constexpr int kZeros = 16, kFine = 512;
    static float finite(float v) { return std::isfinite(v) ? std::clamp(v, -4.f, 4.f) : 0.f; }
    // left, right, middle, bass, then the ones at the back and the sides in turn
    Frame two(const float* s) const {
        if (channels_ == 1) return {finite(s[0]), finite(s[0])};
        Frame f{finite(s[0]), finite(s[1])};
        if (channels_ > 2) f.l += 0.7071f * finite(s[2]), f.r += 0.7071f * finite(s[2]);
        for (int c = 4; c < (std::min)(channels_, 8); ++c) (c % 2 ? f.r : f.l) += 0.7071f * finite(s[c]);
        if (channels_ > 2) f.l *= 0.6f, f.r *= 0.6f;
        return f;
    }
    static const std::vector<float>& shape() {
        static const std::vector<float> table = [] {
            constexpr double kPi = 3.14159265358979323846;
            std::vector<float> t(static_cast<std::size_t>(kZeros * kFine) + 2, 0.f);
            for (int i = 0; i < kZeros * kFine; ++i) {
                const double x = static_cast<double>(i) / kFine, w = x / kZeros;
                t[static_cast<std::size_t>(i)] = static_cast<float>((i ? std::sin(kPi * x) / (kPi * x) : 1.0) * (0.42 + 0.5 * std::cos(kPi * w) + 0.08 * std::cos(2 * kPi * w)));
            }
            return t;
        }();
        return table;
    }
    void work(std::vector<Frame>& out) {
        const std::vector<float>& table = shape();
        for (; at_ + half_ < static_cast<double>(in_.size()); at_ += step_) {
            const auto mid = static_cast<std::ptrdiff_t>(at_);
            double l = 0, r = 0;
            for (std::ptrdiff_t i = (std::max)(std::ptrdiff_t{0}, mid - half_ + 1); i <= mid + half_ && i < static_cast<std::ptrdiff_t>(in_.size()); ++i) {
                const double x = std::fabs(static_cast<double>(i) - at_) / narrow_ * kFine;
                const auto k = static_cast<std::size_t>(x);
                if (k >= static_cast<std::size_t>(kZeros * kFine)) continue;
                const double w = table[k] + (table[k + 1] - table[k]) * (x - static_cast<double>(k));
                l += w * in_[static_cast<std::size_t>(i)].l, r += w * in_[static_cast<std::size_t>(i)].r;
            }
            out.push_back({static_cast<float>(l / narrow_), static_cast<float>(r / narrow_)});
        }
        const std::ptrdiff_t gone = static_cast<std::ptrdiff_t>(at_) - half_ - 1;
        if (gone > 8192) in_.erase(in_.begin(), in_.begin() + gone), at_ -= static_cast<double>(gone);
    }
    int rate_ = kRate, channels_ = 2, half_ = 0;
    double step_ = 1.0, narrow_ = 1.0, at_ = 0.0;
    std::vector<Frame> in_;
};

class Mixer {
public:
    enum State { EMPTY, READY, PLAYING, LEAVING };  // EMPTY: it belongs to the thread that fills
    struct Deck {
        Ring ring;
        std::atomic<int> state{EMPTY};
        std::atomic<bool> ended{false};      // everything of the song is in the ring
        std::atomic<uint64_t> played{0};     // frames of it that were heard
        std::atomic<bool> alone{false};      // it comes and goes without a long blend: an announcement
    };
    static constexpr int kSecondsAhead = 14;  // room of a deck: more than the longest blend
    Deck deck[2];

    explicit Mixer(int seconds = kSecondsAhead) {
        for (Deck& d : deck) d.ring.open(static_cast<std::size_t>(seconds) * kRate);
    }

    // ---- the thread that fills, and the script
    void blend(float seconds) { cross_ = std::clamp(seconds, 0.f, 12.f); }
    void volume(float v) { volume_ = std::clamp(v, 0.f, 1.f); }
    void aim(float level, float muffle, bool run, int fadeMs) { level_ = level, muffle_ = muffle, fadeMs_ = (std::max)(20, fadeMs), run_ = run; }
    void hurry() { hurry_ = true; }  // over to the deck that is READY now, not at the end of the song
    void fill(int d, bool alone) { deck[d].ring.clear(), deck[d].played = 0, deck[d].ended = false, deck[d].alone = alone; }  // an EMPTY one
    void ready(int d) { deck[d].state = READY; }
    bool takeBack(int d) {  // a deck that is READY and not wanted any more; false: it plays already
        int is = READY;
        return deck[d].state.compare_exchange_strong(is, EMPTY);
    }
    void drop() { drop_ = true; }    // everything goes: soft, and both decks are EMPTY afterwards
    bool dropped() const { return !drop_; }
    bool still() const { return still_; }  // it has gone quiet and nothing moves
    int gaps() const { return gaps_; }      // how often a song came too late
    float bar(int i) const { return bars_[i & 3]; }
    float peak() const { return peak_; }    // of what went out last

    // ---- the thread of the sound card
    // N frames. False: nothing of it is to be heard, and nothing moved.
    bool render(Frame* out, std::size_t n) {
        const bool run = run_ && !drop_;
        const float goal = run ? level_.load() : 0.f;
        const float step = 1.f / (static_cast<float>(drop_ ? 40 : fadeMs_.load()) * (kRate / 1000.f));
        const float loud = volume_, muffled = muffle_;
        if (!run && now_ <= 0.f) {
            if (drop_) {
                for (Deck& d : deck) d.state = EMPTY;
                here_ = -1, fade_ = 0, hurry_ = false, drop_ = false;
            }
            still_ = true, peak_ = 0.f;
            for (auto& b : bars_) b = 0.f;
            std::fill(out, out + n, Frame{});
            return false;
        }
        still_ = false;
        float most = 0.f, band[4] = {};
        for (std::size_t i = 0; i < n; ++i) {
            now_ = now_ < goal ? (std::min)(goal, now_ + step) : (std::max)(goal, now_ - step);
            loud_ += std::clamp(loud - loud_, -kSoft, kSoft), dull_ += std::clamp(muffled - dull_, -kSoft / 3, kSoft / 3);
            Frame f = next();
            for (int c = 0; c < 2; ++c) {  // through a closed door: what is above 500 Hz goes, twice over
                float& x = c ? f.r : f.l;
                low_[c][0] += kDoor * (x - low_[c][0]), low_[c][1] += kDoor * (low_[c][0] - low_[c][1]);
                x += dull_ * (low_[c][1] * 1.25f - x);
            }
            const float middle = (f.l + f.r) * 0.5f;
            for (int b = 0; b < 3; ++b) split_[b] += kBand[b] * (middle - split_[b]);
            const float parts[4] = {split_[0], split_[1] - split_[0], split_[2] - split_[1], middle - split_[2]};
            for (int b = 0; b < 4; ++b) band[b] = (std::max)(band[b], std::fabs(parts[b]));
            const float gain = now_ * loud_;
            out[i] = {soft(f.l * gain), soft(f.r * gain)};
            most = (std::max)(most, (std::max)(std::fabs(out[i].l), std::fabs(out[i].r)));
        }
        const float fall = std::exp(-static_cast<float>(n) / (0.22f * kRate));  // bars rise at once and sink in a fifth of a second
        for (int b = 0; b < 4; ++b) bars_[b] = (std::max)((std::min)(1.f, std::sqrt(band[b]) * kLift[b]), bars_[b] * fall);
        peak_ = most;
        return true;
    }

private:
    static constexpr float kSoft = 1.f / (0.06f * kRate);
    static constexpr float kDoor = 0.0634f;                       // 500 Hz
    static constexpr float kBand[3] = {0.0194f, 0.1226f, 0.4075f};  // 150, 1,000 and 4,000 Hz
    static constexpr float kLift[4] = {1.05f, 1.15f, 1.5f, 1.9f};
    static float soft(float v) {  // straight up to 0.8, then ever flatter: two songs at once cannot crackle
        const float a = std::fabs(v);
        if (a <= 0.8f) return v;
        const float o = 0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f);
        return v < 0 ? -o : o;
    }
    int waiting() const { return deck[0].state == READY ? 0 : deck[1].state == READY ? 1 : -1; }
    bool start(int d) {  // false: the other thread took it back just now
        int is = READY;
        if (d < 0 || !deck[d].state.compare_exchange_strong(is, PLAYING)) return false;
        return here_ = d, in_ = 0, true;
    }
    Frame next() {
        if (here_ < 0) {
            if (!start(waiting())) return {};
            hurry_ = false;
        }
        Deck* d = &deck[here_];
        if (!fade_) {
            const std::size_t rest = d->ring.ready();
            const bool end = d->ended;
            const int r = waiting();
            const bool short_ = d->alone || (r >= 0 && deck[r].alone);
            const auto wish = static_cast<std::size_t>((short_ ? (std::min)(0.4f, cross_.load()) : cross_.load()) * kRate);
            if (r >= 0 && hurry_) {
                fade_ = (std::max)(std::size_t{480}, (std::min)({rest, static_cast<std::size_t>(0.7f * kRate), (std::max)(wish, static_cast<std::size_t>(0.25f * kRate))}));
            } else if (r >= 0 && end && rest && rest <= wish) fade_ = rest;
            if (const int old = here_; fade_ && !start(r)) {
                fade_ = 0;
            } else if (fade_) {
                over_ = fade_, from_ = old, hurry_ = false, in_ = kIn;  // its beginning comes with the blend
                deck[old].state = LEAVING;
                d = &deck[here_];
            } else if (end && !rest) {  // at the end without a blend: the next one follows without a gap
                d->state = EMPTY, here_ = -1;
                if (!start(r)) return {};
                d = &deck[here_];
            }
        }
        Frame f;
        if (d->ring.take(f)) {
            d->played.fetch_add(1, std::memory_order_relaxed), dry_ = false;
        } else if (!d->ended && !dry_) dry_ = true, ++gaps_;
        if (in_ < kIn) {
            const float g = static_cast<float>(++in_) / kIn;
            f.l *= g, f.r *= g;
        }
        if (fade_) {
            const float t = static_cast<float>(over_ - fade_) / static_cast<float>(over_), a = std::sin(t * 1.5707963f), b = std::cos(t * 1.5707963f);
            Frame old;
            deck[from_].ring.take(old);
            f.l = f.l * a + old.l * b, f.r = f.r * a + old.r * b;
            if (--fade_ == 0) deck[from_].state = EMPTY;
        }
        return f;
    }

    static constexpr int kIn = 960;  // 20 ms
    std::atomic<float> level_{0.f}, muffle_{0.f}, volume_{0.6f}, cross_{4.f}, peak_{0.f};
    std::atomic<int> fadeMs_{400}, gaps_{0};
    std::atomic<bool> run_{false}, hurry_{false}, drop_{false}, still_{true};
    std::atomic<float> bars_[4]{};
    // only of render()
    int here_ = -1, from_ = 0, in_ = kIn;
    std::size_t fade_ = 0, over_ = 1;
    float now_ = 0.f, loud_ = 0.f, dull_ = 0.f, low_[2][2] = {}, split_[3] = {};
    bool dry_ = false;
};

// Your choice from 1 to 100 as the ear takes it: half way sounds half as loud.
inline float earVolume(int percent) {
    const float v = static_cast<float>(std::clamp(percent, 0, 100)) / 100.f;
    return v * v;
}

}  // namespace vinco::radio
