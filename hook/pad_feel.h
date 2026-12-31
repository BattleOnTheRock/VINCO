// The light bar and the triggers of a DualSense (padFeel in the table). Everything goes through the SDL of the game's layer, so that the pad
// has one writer: SDL. In testing: nobody has tried it on a pad yet. What SDL and the pad do with it is known from their public
// description only, and is marked with (d) here.
//
// * The light: SDL_SetGamepadLED. SDL puts it into the same report as the vibration that runs (d), so the two do not disturb each other.
// * The triggers: SDL has no call of its own for them, only one for a whole report of the pad (SDL_SendGamepadEffect). A report without a
//   vibration may end the one that runs (d). So it is never sent while one runs, and SDL's lock is held from the look until it is sent: a vibration
//   that begins in this moment waits for the lock and comes after it. For that the calls of the layer for a vibration are listened to.
// * When the layer sets the light or sends such reports itself, it goes first: its light is remembered for later, and after a few times ours stays away.
//
// The rules, tried by tests/padfeeltest.cpp with a pretended SDL; pad_feel.cpp has the thread and the detours.
#pragma once
#include <vinco/hook.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>

namespace vinco::feel {

constexpr int kReport = 47;  // bytes of the pad's report without its head (d)
using Report = std::array<uint8_t, kReport>;

// Eleven bytes for one trigger (d): the kind, then for the kinds with zones which of the ten zones of its way count, two bytes, and how strong.
inline void triggerBytes(uint8_t* out, int kind, int strength) {
    std::memset(out, 0, 11);
    out[0] = 0x05;  // free
    if (kind == VINCO_TRIGGER_FREE || strength <= 0) return;
    const uint32_t force = static_cast<uint32_t>(strength > 255 ? 255 : strength) * 7 / 255;  // 0 to 7: eight steps
    if (kind == VINCO_TRIGGER_CLICK) {  // it gives way in the middle, as a gun's
        out[0] = 0x25;
        const uint16_t zones = 1u << 3 | 1u << 5;  // from where to where
        out[1] = static_cast<uint8_t>(zones), out[2] = static_cast<uint8_t>(zones >> 8), out[3] = static_cast<uint8_t>(force);
    } else if (kind == VINCO_TRIGGER_WEIGHT) {  // the same resistance from the second zone to the end
        out[0] = 0x21;
        uint32_t forces = 0;
        for (int zone = 1; zone < 10; ++zone) forces |= force << (3 * zone);
        const uint16_t zones = 0x3FE;
        out[1] = static_cast<uint8_t>(zones), out[2] = static_cast<uint8_t>(zones >> 8);
        for (int i = 0; i < 4; ++i) out[3 + i] = static_cast<uint8_t>(forces >> (8 * i));
    }
}
inline Report triggerReport(const VincoPadFeel& want) {
    Report r{};
    r[0] = 0x04 | 0x08;  // only the two triggers are meant; everything else stays as it is
    triggerBytes(&r[10], want.triggers ? want.right : VINCO_TRIGGER_FREE, want.rightStrength);
    triggerBytes(&r[21], want.triggers ? want.left : VINCO_TRIGGER_FREE, want.leftStrength);
    return r;
}

// Whether a pad vibrates. began() before the layer's call goes on to SDL, ended() after one that stops it. Any thread; all pads as one.
class Vibration {
public:
    void began(uint32_t ms, uint64_t now) { until_ = ms ? now + (ms > 0xFFFF ? 0xFFFF : ms) + 60 : ~uint64_t{0}, ++count_; }  // 0: until it is told to stop
    void ended(uint64_t now) { until_ = now; }
    bool runs(uint64_t now) const { return now < until_.load(); }
    int count() const { return count_.load(); }

private:
    std::atomic<uint64_t> until_{0};
    std::atomic<int> count_{0};
};

struct Pad { uint32_t id = 0; void* pad = nullptr; bool dualSense = false, wired = false; int player = -1; };
struct Sdl {  // what is asked of SDL; every call between lock and unlock
    virtual void lock() = 0;
    virtual void unlock() = 0;
    virtual int pads(Pad* out, int most) = 0;  // those the layer has open
    virtual bool light(void* pad, uint8_t r, uint8_t g, uint8_t b) = 0;
    virtual bool send(void* pad, const Report& report) = 0;
protected:
    ~Sdl() = default;
};

// The colour SDL gives a pad by the number of its player when nobody sets one (d). Only when the layer was not seen setting its own.
inline uint32_t playersColour(int player) {
    constexpr uint32_t kColours[] = {0x000040, 0x400000, 0x004000, 0x200020, 0x020100, 0x000101, 0x010101};
    return kColours[player < 0 ? 0 : player % 7];
}

class Feel {
public:
    static constexpr uint64_t kLook = 1000, kLightEvery = 200, kTriggersEvery = 60, kAgain = 3000;  // ms
    static constexpr int kLayersMost = 8;

    Vibration vibration;
    // The layer's own calls, from its threads.
    void layerLit(uint32_t rgb) { layersLight_ = rgb | 0x1000000u, ++layersLit_; }
    void layerSent() { ++layersSent_; }

    // One thread. Null: nothing is wanted, everything goes back to as it was. True: there is still something to give back, or to do.
    bool step(Sdl& sdl, const VincoPadFeel* want, uint64_t now) {
        const bool any = want && (want->light || want->triggers);
        if (!any && known_.empty()) return state_ = {}, false;
        sdl.lock();
        if (now >= lookAt_) look(sdl, now);
        const int lit = layersLit_;
        if (lit != seenLit_) {  // the layer has set its light over ours
            seenLit_ = lit;
            for (auto& [id, one] : known_) one.colour = kNone;
        }
        VincoPadState s = {};
        s.others = others_, s.vibrations = vibration.count();
        bool left = false;
        for (auto& [id, one] : known_) {
            ++(one.pad.wired ? s.wired : s.wireless);
            s.light = lightStep(sdl, one, any && want->light ? want : nullptr, now);
            s.triggers = triggerStep(sdl, one, any && want->triggers ? want : nullptr, now);
            left = left || one.lit || one.stiff;
        }
        sdl.unlock();
        s.sent = sent_;
        state_ = s;
        if (!any && !left) known_.clear(), lookAt_ = 0;
        return any || left;
    }
    VincoPadState state() const { return state_; }

private:
    static constexpr uint32_t kNone = ~0u;
    struct One {
        Pad pad;
        bool lit = false, stiff = false;  // it has our light; its triggers are not free
        uint32_t colour = kNone;          // what we have sent last
        Report report{};
        uint64_t lightAt = 0, triggersAt = 0;
        bool told = false;                // the triggers were sent once. At first also "free": a game that was killed may have left them stiff
        bool noLight = false, noTriggers = false;  // SDL said no last time
    };
    void look(Sdl& sdl, uint64_t now) {
        lookAt_ = now + kLook;
        Pad there[8];
        const int count = sdl.pads(there, 8);
        others_ = 0;
        std::map<uint32_t, One> next;
        for (int i = 0; i < count; ++i) {
            if (!there[i].dualSense) { ++others_; continue; }
            const auto was = known_.find(there[i].id);  // a pad that was away has a new number: it begins anew, and is free by itself (d)
            One one = was == known_.end() ? One{} : was->second;
            if (one.pad.pad && one.pad.pad != there[i].pad) one = {};  // the layer opened it anew
            one.pad = there[i];
            next.emplace(there[i].id, one);
        }
        known_.swap(next);
    }
    int lightStep(Sdl& sdl, One& one, const VincoPadFeel* want, uint64_t now) {
        const bool taken = layersLit_ >= kLayersMost;
        if (taken) return one.lit = false, want ? VINCO_PAD_TAKEN : VINCO_PAD_IDLE;  // its next one is the right one again
        if (!want && !one.lit) return VINCO_PAD_IDLE;
        const uint32_t before = layersLight_ ? layersLight_ & 0xFFFFFF : playersColour(one.pad.player);
        const uint32_t to = want ? static_cast<uint32_t>(want->red) << 16 | static_cast<uint32_t>(want->green) << 8 | want->blue : before;
        if (want && to == one.colour) return VINCO_PAD_WORKS;
        if (now - one.lightAt < (one.noLight ? kAgain : kLightEvery) && one.lightAt) return one.noLight ? VINCO_PAD_REFUSED : VINCO_PAD_WORKS;
        one.lightAt = now, ++sent_;
        one.noLight = !sdl.light(one.pad.pad, static_cast<uint8_t>(to >> 16), static_cast<uint8_t>(to >> 8), static_cast<uint8_t>(to));
        if (!want) return one.lit = false, one.colour = kNone, VINCO_PAD_IDLE;  // also after a no: there is nothing more to be done
        if (one.noLight) return VINCO_PAD_REFUSED;
        one.lit = true, one.colour = to;
        return VINCO_PAD_WORKS;
    }
    int triggerStep(Sdl& sdl, One& one, const VincoPadFeel* want, uint64_t now) {
        if (layersSent_) return one.stiff = false, want ? VINCO_PAD_TAKEN : VINCO_PAD_IDLE;
        if (!want && !one.stiff) return VINCO_PAD_IDLE;
        const Report to = triggerReport(want ? *want : VincoPadFeel{});
        if (want && one.told && to == one.report) return VINCO_PAD_WORKS;
        if (now - one.triggersAt < (one.noTriggers ? kAgain : kTriggersEvery) && one.triggersAt) return one.noTriggers ? VINCO_PAD_REFUSED : VINCO_PAD_WAITS;
        if (vibration.runs(now)) return VINCO_PAD_WAITS;
        one.triggersAt = now, ++sent_;
        one.noTriggers = !sdl.send(one.pad.pad, to);
        if (!want) return one.stiff = one.told = false, VINCO_PAD_IDLE;
        if (one.noTriggers) return VINCO_PAD_REFUSED;
        one.told = true, one.stiff = to != triggerReport(VincoPadFeel{}), one.report = to;
        return VINCO_PAD_WORKS;
    }

    std::map<uint32_t, One> known_;
    uint64_t lookAt_ = 0;
    int others_ = 0, seenLit_ = 0;
    uint32_t sent_ = 0;
    std::atomic<uint32_t> layersLight_{0};  // 0: not seen
    std::atomic<int> layersLit_{0}, layersSent_{0};
    VincoPadState state_ = {};
};

}  // namespace vinco::feel
