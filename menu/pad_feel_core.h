// The light bar and the triggers of a DualSense: which colour and which resistance for what goes on. Only rules; tests/padfeeltest.cpp tries them.
#pragma once
#include "../sdk/vinco/hook.h"

#include <algorithm>
#include <cstdint>

namespace vinco::padfeel {

struct Wish {  // what the player has set
    bool light = false, triggers = false;
    bool wanted = true, hurt = true, empty = true;  // the light: red and blue, red. The trigger: soft without a round
    uint32_t colour = 0x32DCA0;                     // 0xRRGGBB
    int brightness = 50, pedals = 50, gun = 50;     // percent; 0 for the two triggers: free
};
struct Now {  // what goes on
    bool playing = true;   // you steer your own person: no menu of the game, no film, no loading
    int stars = 0;
    float health = 1;      // 0 to 1
    bool driving = false;  // at the wheel
    bool armed = false;    // a gun with a magazine in your hand
    int rounds = -1;       // in it; -1: not known
};

constexpr uint64_t kBlink = 500;  // ms a colour
constexpr float kHurt = 0.3f;

inline uint8_t part(int percent, int of = 255) { return static_cast<uint8_t>(std::clamp(percent, 0, 100) * of / 100); }

inline VincoPadFeel choose(const Wish& wish, const Now& now, uint64_t ms) {
    VincoPadFeel f{};
    if (!now.playing) return f;
    if (wish.light) {
        const uint32_t c = wish.wanted && now.stars > 0 ? (ms / kBlink % 2 ? 0x0000FFu : 0xFF0000u) : wish.hurt && now.health <= kHurt ? 0xFF0000u : wish.colour;
        const auto shade = [&](int shift) { return static_cast<uint8_t>((static_cast<int>(c >> shift & 0xFF) * std::clamp(wish.brightness, 0, 100) + 50) / 100); };
        f.light = 1, f.red = shade(16), f.green = shade(8), f.blue = shade(0);
    }
    if (!wish.triggers) return f;
    f.triggers = 1;
    if (now.driving) {
        if (wish.pedals > 0) f.left = VINCO_TRIGGER_WEIGHT, f.right = VINCO_TRIGGER_WEIGHT, f.leftStrength = part(wish.pedals), f.rightStrength = part(wish.pedals, 150);  // a brake is harder
    } else if (now.armed && wish.gun > 0) {
        const bool soft = wish.empty && now.rounds == 0;
        f.right = static_cast<uint8_t>(soft ? VINCO_TRIGGER_WEIGHT : VINCO_TRIGGER_CLICK), f.rightStrength = soft ? 40 : part(wish.gun);
    }
    return f;
}

enum class Why { cannot, none, other, works, half, refused, layer };
inline Why why(const VincoPadState& s, bool possible) {
    if (!possible) return Why::cannot;
    if (s.wired + s.wireless == 0) return s.others ? Why::other : Why::none;
    const auto bad = [](int state) { return state < 0; };
    if (bad(s.light) && bad(s.triggers)) return s.light == VINCO_PAD_TAKEN && s.triggers == VINCO_PAD_TAKEN ? Why::layer : Why::refused;
    return bad(s.light) || bad(s.triggers) ? Why::half : Why::works;
}

}  // namespace vinco::padfeel
