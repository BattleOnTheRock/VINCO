// All pads as one: what XInput says about its four places, and what the layer hears from SDL about the pads it reads itself.
// Only rules, tried by tests/inputtest.cpp. The clock (GetTickCount64) comes from the caller; hook/input.cpp asks the pads.
#pragma once
#include <windows.h>
#include <xinput.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace vinco::input {

// ---- merging ----------------------------------------------------------------------------------------------------------------------

// Adds one more pad to `all`: buttons of all pads together, each trigger from the pad that presses it most, each stick as a whole from the
// pad that pushes it furthest from the middle. Equally far: the pad that was added first.
void mergePad(XINPUT_GAMEPAD& all, const XINPUT_GAMEPAD& one);

enum : uint8_t { kLeftTrigger = 1, kRightTrigger = 2 };
uint8_t triggersPressed(const XINPUT_GAMEPAD& pad);  // above 30 of 255

// ---- XInput -----------------------------------------------------------------------------------------------------------------------

// When to ask which of the four places. An empty one costs about 1 ms: again after 2 s, and only one empty one every half second.
// Tick thread only.
class XInputPlaces {
public:
    static constexpr int kCount = XUSER_MAX_COUNT;
    bool due(int place, uint64_t now) const;
    void answered(int place, bool there, uint64_t now);

private:
    struct Place { bool asked = false, there = false; uint64_t at = 0; };
    std::array<Place, kCount> places_{};
    uint64_t emptyAskedAt_ = 0;
};

// ---- SDL --------------------------------------------------------------------------------------------------------------------------

constexpr int kSdlButtons = 15, kSdlAxes = 6;  // SDL_GamepadButton up to the d-pad, SDL_GamepadAxis
uint16_t sdlButtonBit(int button);             // as an XINPUT_GAMEPAD_... bit; 0: none (guide, paddles, touch pad)

// The answers the layer got from SDL. We never ask SDL ourselves: its calls take a lock that the layer may hold for long.
// Written by the layer's threads, about 25,000 times a second for one pad, read by ours; no lock.
class SdlPads {
public:
    static constexpr int kCount = 8;
    static constexpr uint64_t kGoneAfter = 1000, kFreeAfter = 5000;  // ms without a reading

    void button(void* pad, int button, bool down, uint64_t now);  // SDL's numbers and answers
    void axis(void* pad, int axis, int16_t value, uint64_t now);
    uint32_t merge(XINPUT_GAMEPAD& all, uint64_t now) const;      // adds every pad that is there; one bit for each of their places

private:
    struct Place {
        std::atomic<void*> pad{nullptr};
        std::atomic<uint64_t> seen{0};
        std::atomic<uint32_t> buttons{0};
        std::array<std::atomic<int16_t>, kSdlAxes> axes{};
    };
    Place* find(void* pad, uint64_t now);
    Place* take(void* pad, uint64_t now);
    static void clear(Place& place);
    void* beingMade() { return this; }  // stands in a place while it is made ready for a new pad

    std::array<Place, kCount> places_{};
};

// Whether SDL3.dll has come. The layer loads it long after our start and may load it anew.
class SdlWatch {
public:
    enum class Step {
        nothing,
        place,  // the first time: prepare the two detours, commit
        anew    // another module, or the same one loaded again: forget() both old targets, then as above
    };
    // The first 8 bytes at the two places the detours write to. The layer can unload SDL and load it again at the same address between
    // two looks; only these bytes tell. Read them while the module is held (GetModuleHandleExW counts it, FreeLibrary afterwards).
    struct Heads {
        uint64_t button = 0, axis = 0;
        bool operator==(const Heads& other) const { return button == other.button && axis == other.axis; }
    };
    static constexpr uint64_t kEvery = 2000;  // ms
    bool due(uint64_t now);                   // time to look
    Step found(const void* module, const Heads& heads);  // null: not there, or its heads cannot be read
    void placed() { placed_ = true; }  // both detours are committed. Not after a failure, or it would be tried anew at every look

private:
    const void* module_ = nullptr;
    Heads before_;  // without our detours
    bool gone_ = false, placed_ = false, looked_ = false;
    uint64_t lookedAt_ = 0;
};

// Which pads came and went, for the log. Bits: 0 to 3 XInput, from 4 on SDL.
class PadNews {
public:
    template <class Tell> void now(uint32_t there, Tell tell) {  // tell(bool came, bool sdl, int number from 1)
        const uint32_t changed = there ^ was_;
        for (int bit = 0; bit < XInputPlaces::kCount + SdlPads::kCount; ++bit) {
            const bool sdl = bit >= XInputPlaces::kCount;
            if (changed >> bit & 1) tell((there >> bit & 1) != 0, sdl, sdl ? bit - XInputPlaces::kCount + 1 : bit + 1);
        }
        was_ = there;
    }

private:
    uint32_t was_ = 0;
};

}  // namespace vinco::input
