// VINCO: calls a native of the game in one line, from a script:   const auto at = vh::invoke<Vector3>(0x6C660BB25792A0F9ull, ped, FALSE);
// natives.h has all of them with their names and types. After a call vinco::lastCall says how it ended (calls.h): when it is not
// VINCO_CALL_DONE the answer is zero. A native that writes through a pointer gets an Out<T> (values.h).
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "calls.h"

namespace vh {
namespace detail {

template <class T>
constexpr int cellsFor() {
    static_assert(std::is_trivially_copyable_v<T>, "a native takes and gives numbers, addresses, Entity and Vector3 (a text: its c_str())");
    static_assert(sizeof(T) <= 16, "one value of a native has at most two cells");
    return sizeof(T) <= 8 ? 1 : 2;
}

// The bytes of the value at the low end; what they do not fill stays zero, as the cells were.
template <class T>
inline void put(uint64_t* cells, const T& value) {
    if constexpr (std::is_same_v<T, bool>) cells[0] = value ? 1 : 0;
    else if constexpr (std::is_null_pointer_v<T>) cells[0] = 0;
    else std::memcpy(cells, &value, sizeof(T));
}

}  // namespace detail

template <class R, class... A>
inline R invoke(uint64_t id, A... args) {
    constexpr int count = (0 + ... + detail::cellsFor<A>());
    uint64_t cells[count > 0 ? count : 1] = {}, result[16] = {};
    [[maybe_unused]] int at = 0;
    ((detail::put(cells + at, args), at += detail::cellsFor<A>()), ...);
    vinco::detail::call(id, cells, count, result);
    if constexpr (std::is_same_v<R, bool>) {
        return (result[0] & 0xFF) != 0;  // the game fills only the lowest byte
    } else if constexpr (!std::is_void_v<R>) {
        static_assert(detail::cellsFor<R>() <= 2);
        R answer{};
        std::memcpy(&answer, result, sizeof(R));
        return answer;
    }
}

// One argument between nativeInit and nativeCall (calls.h).
template <class T>
inline void push(T value) {
    uint64_t cells[detail::cellsFor<T>()] = {};
    detail::put(cells, value);
    for (const uint64_t cell : cells) nativePush64(cell);
}

}  // namespace vh
