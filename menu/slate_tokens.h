// The Slate look's colours and measures (2026-12-22): dark slate, matt surfaces, a quiet mint, a warm off-white.
// One place for them and nothing else in here, so the launch screen (menu/launch_ui.h), its preview tool and its test
// can all use the same numbers. The menu's own looks and skins are in menu/theme.h.
#pragma once
#include <cstdint>

namespace vhslate {
// colours as 0xRRGGBB
constexpr uint32_t kBg = 0x20262B;       // the ground everything lies on
constexpr uint32_t kBar = 0x1B2125;      // top bar and footer: a little deeper than the ground
constexpr uint32_t kSurface = 0x2B3439;  // panels and cards
constexpr uint32_t kRaised = 0x30393E;   // a card under the pointer, raised groups
constexpr uint32_t kTint = 0x33454A;     // a chosen card: the raised surface with a little mint in it
constexpr uint32_t kLine = 0x424B4F;     // fine outlines and dividers
constexpr uint32_t kLineHot = 0x5B676B;  // an outline under the pointer
constexpr uint32_t kText = 0xE9EFED;     // headlines and main texts
constexpr uint32_t kText2 = 0xAAB5B1;    // help texts
constexpr uint32_t kText3 = 0x7F8B88;    // quiet marks and things that are switched off
constexpr uint32_t kMint = 0x8BD3C5;     // focus, choice, the main action
constexpr uint32_t kMintHot = 0xA5DFD3;  // the main action under the pointer
constexpr uint32_t kMintDim = 0x55817B;  // mint held back: steps that are done
constexpr uint32_t kInk = 0x12302A;      // text on mint
constexpr uint32_t kAmber = 0xD9B36C;    // notes: no alarm
constexpr uint32_t kRed = 0xD98C84;      // real errors
// measures in screen heights
constexpr float kRadiusCard = 0.012f;    // cards and panels
constexpr float kRadiusButton = 0.008f;  // buttons, ticks, small marks
constexpr float kHair = 0.0014f;         // outlines and dividers
constexpr float kFocus = 0.0026f;        // the keyboard focus' ring
constexpr float kButton = 0.062f;        // the height of a button in the action row
}  // namespace vhslate
