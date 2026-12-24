// VINCO: the detours in front of the functions with which the game and its layer ask for keys, mouse, pointer and pads.
// The functions for the plugins and the core stand in inner.h, the rules in blocks.h and pads.h.
#pragma once
#include <windows.h>
#include <xinput.h>

#include <cstdint>

namespace vinco::input {

// What stands behind our detours. Set to the functions themselves until prepare() puts the way past our detour there, so our own code can
// ask at any moment, and also when a detour was refused. Null: not there (XInput, SDL).
struct Originals {
    decltype(&::GetAsyncKeyState) asyncKey = ::GetAsyncKeyState;
    decltype(&::GetKeyState) key = ::GetKeyState;
    decltype(&::PeekMessageW) peekW = ::PeekMessageW;
    decltype(&::PeekMessageA) peekA = ::PeekMessageA;
    decltype(&::GetMessageW) getW = ::GetMessageW;
    decltype(&::GetMessageA) getA = ::GetMessageA;
    decltype(&::GetRawInputData) rawData = ::GetRawInputData;
    decltype(&::GetRawInputBuffer) rawBuffer = ::GetRawInputBuffer;
    decltype(&::GetCursorPos) where = ::GetCursorPos;
    decltype(&::SetCursorPos) move = ::SetCursorPos;
    decltype(&::ClipCursor) clip = ::ClipCursor;
    decltype(&::ShowCursor) show = ::ShowCursor;
    DWORD(WINAPI* pad)(DWORD, XINPUT_STATE*) = nullptr;
    // SDL's own signatures, from its public header
    bool(__cdecl* sdlButton)(void* pad, int button) = nullptr;
    int16_t(__cdecl* sdlAxis)(void* pad, int axis) = nullptr;
};

}  // namespace vinco::input
