#include "pads.h"

#include <algorithm>

#include "blocks.h"  // age()

namespace vinco::input {

// ---- merging ----------------------------------------------------------------------------------------------------------------------

namespace {

struct Stick {
    SHORT x, y;
    // The square of the way from the middle. In 64 bits: both axes at -32768 make 2^31.
    int64_t strength() const { return int64_t{x} * x + int64_t{y} * y; }
};

// Always a whole stick, never one axis of each. Equally far: the first.
Stick stronger(Stick first, Stick second) { return second.strength() > first.strength() ? second : first; }

}  // namespace

void mergePad(XINPUT_GAMEPAD& all, const XINPUT_GAMEPAD& one) {
    const Stick left = stronger({all.sThumbLX, all.sThumbLY}, {one.sThumbLX, one.sThumbLY});
    const Stick right = stronger({all.sThumbRX, all.sThumbRY}, {one.sThumbRX, one.sThumbRY});
    all.sThumbLX = left.x, all.sThumbLY = left.y;
    all.sThumbRX = right.x, all.sThumbRY = right.y;
    all.bLeftTrigger = std::max(all.bLeftTrigger, one.bLeftTrigger);
    all.bRightTrigger = std::max(all.bRightTrigger, one.bRightTrigger);
    all.wButtons |= one.wButtons;
}

uint8_t triggersPressed(const XINPUT_GAMEPAD& pad) {
    return static_cast<uint8_t>((pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? kLeftTrigger : 0) |
                                (pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? kRightTrigger : 0));
}

// ---- XInput -----------------------------------------------------------------------------------------------------------------------

bool XInputPlaces::due(int place, uint64_t now) const {
    if (place < 0 || place >= kCount) return false;
    const Place& it = places_[place];
    if (!it.asked || it.there) return true;
    if (age(it.at, now) < 2000 || age(emptyAskedAt_, now) < 500) return false;
    for (int i = 0; i < kCount; ++i)  // the one that waits longest first, or slow ticks would never reach the last
        if (i != place && places_[i].asked && !places_[i].there && places_[i].at < it.at) return false;
    return true;
}

void XInputPlaces::answered(int place, bool there, uint64_t now) {
    if (place < 0 || place >= kCount) return;
    places_[place] = {true, there, now};
    if (!there) emptyAskedAt_ = now;
}

// ---- SDL --------------------------------------------------------------------------------------------------------------------------

uint16_t sdlButtonBit(int button) {
    static constexpr uint16_t kBits[kSdlButtons] = {
        XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_BACK, 0 /* guide */, XINPUT_GAMEPAD_START,
        XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
        XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT};
    return button >= 0 && button < kSdlButtons ? kBits[button] : uint16_t{0};
}

void SdlPads::clear(Place& place) {
    place.buttons.store(0, std::memory_order_relaxed);
    for (auto& axis : place.axes) axis.store(0, std::memory_order_relaxed);
}

// The place of this pad, null when all eight are in use.
SdlPads::Place* SdlPads::find(void* pad, uint64_t now) {
    if (!pad) return nullptr;
    Place* mine = nullptr;
    for (Place& place : places_)
        if (place.pad.load(std::memory_order_acquire) == pad) { mine = &place; break; }
    if (!mine && !(mine = take(pad, now))) return nullptr;
    const uint64_t seen = mine->seen.load(std::memory_order_relaxed);
    if (seen != now) {
        if (age(seen, now) >= kGoneAfter) clear(*mine);  // it was away: a button that was down then is not down now
        mine->seen.store(now, std::memory_order_release);
    }
    return mine;
}

SdlPads::Place* SdlPads::take(void* pad, uint64_t now) {
    bool taken = false;
    for (const bool used : {false, true}) {  // first the empty places, then those whose pad has not been read for long
        for (Place& place : places_) {
            void* was = place.pad.load();
            if (was == beingMade() || (was && (!used || age(place.seen.load(std::memory_order_relaxed), now) < kFreeAfter))) continue;
            if (!place.pad.compare_exchange_strong(was, beingMade())) continue;
            clear(place);
            place.seen.store(now, std::memory_order_relaxed);
            place.pad.store(pad);
            taken = true;
            break;
        }
        if (taken) break;
    }
    if (!taken) return nullptr;
    // Two threads may have brought the same new pad. Whoever comes second sees both places; the first of them stays for everybody.
    Place* first = nullptr;
    for (Place& place : places_) {
        void* holds = place.pad.load();
        if (holds != pad) continue;
        if (!first) first = &place;
        else place.pad.compare_exchange_strong(holds, nullptr);
    }
    return first;
}

void SdlPads::button(void* pad, int button, bool down, uint64_t now) {
    Place* place = find(pad, now);
    const uint32_t bit = sdlButtonBit(button);
    if (!place || !bit || ((place->buttons.load(std::memory_order_relaxed) & bit) != 0) == down) return;  // mostly nothing has changed
    if (down) place->buttons.fetch_or(bit, std::memory_order_relaxed);
    else place->buttons.fetch_and(~bit, std::memory_order_relaxed);
}

void SdlPads::axis(void* pad, int axis, int16_t value, uint64_t now) {
    Place* place = find(pad, now);
    if (place && axis >= 0 && axis < kSdlAxes) place->axes[axis].store(value, std::memory_order_relaxed);
}

uint32_t SdlPads::merge(XINPUT_GAMEPAD& all, uint64_t now) const {
    uint32_t there = 0;
    for (int i = 0; i < kCount; ++i) {
        const Place& place = places_[i];
        const void* pad = place.pad.load(std::memory_order_acquire);
        if (!pad || pad == this || age(place.seen.load(std::memory_order_acquire), now) >= kGoneAfter) continue;
        const auto axis = [&](int number) { return place.axes[number].load(std::memory_order_relaxed); };
        const auto turned = [&](int number) { return static_cast<SHORT>(std::min(-axis(number), 32767)); };  // SDL: down is positive
        const auto trigger = [&](int number) { return static_cast<BYTE>(std::max<int>(axis(number), 0) / 128); };
        XINPUT_GAMEPAD one{};
        one.wButtons = static_cast<WORD>(place.buttons.load(std::memory_order_relaxed));
        one.sThumbLX = axis(0), one.sThumbLY = turned(1), one.sThumbRX = axis(2), one.sThumbRY = turned(3);
        one.bLeftTrigger = trigger(4), one.bRightTrigger = trigger(5);
        mergePad(all, one);
        there |= 1u << i;
    }
    return there;
}

bool SdlWatch::due(uint64_t now) {
    if (looked_ && age(lookedAt_, now) < kEvery) return false;
    looked_ = true, lookedAt_ = now;
    return true;
}

SdlWatch::Step SdlWatch::found(const void* module, const Heads& heads) {
    if (!module) return gone_ = true, Step::nothing;
    // Both heads as they were before our detours: fresh bytes. Any other change is somebody's detour on top of ours, which still calls us;
    // setting ours on top of that one would make a circle.
    const bool fresh = placed_ && heads == before_;
    if (module == module_ && !gone_ && !fresh) return Step::nothing;
    const Step step = module_ ? Step::anew : Step::place;
    module_ = module, before_ = heads, gone_ = false, placed_ = false;
    return step;
}

}  // namespace vinco::input
