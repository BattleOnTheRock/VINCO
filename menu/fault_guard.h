// Where the menu switches something off by itself, or finds something that was not put back: one line there, guard(Guard::uniforms), and the
// fault reports know of it (faults.inc). The list is closed; its names, what FORMAT.md calls the code of a guard, stand in fault_steps.h (kGuards).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace vhfault {

// Noted from anywhere and from any thread with one line, guard(Guard::uniforms); the menu's tick collects them (faults.inc).
enum class Guard { menuScript, leftBehind, characterHeight, uniforms, customizeWeapon, guardsStand, throwPeople, training, impactEffect, wideView, weather, rearCamera, gameTexts, bank, garage, saveBuilder, ownRadio,
                   gameMap, carParts, ownLook, foreignPlugin, launchScreen, mapNames, count };
inline std::atomic<uint32_t> g_guards[static_cast<size_t>(Guard::count)];
inline void guard(Guard which) { ++g_guards[static_cast<size_t>(which)]; }

}  // namespace vhfault
