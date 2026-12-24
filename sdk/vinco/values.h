// VINCO: the values the game's natives take and give, as our code and plugins use them. Needs nothing of Windows.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

using Any = uint64_t;   // one cell of a native, as it is
using Hash = uint32_t;
typedef int BOOL;       // the same as in windows.h, which may come before or after

// Both take two cells. Packed to 1 on purpose: a structure that holds one behind a smaller member keeps its size. So a plain local of
// these types lies at a multiple of 16 by luck only: a native that writes through a pointer gets an Out<T> (below).
#pragma pack(push, 1)
struct Entity {  // a person, vehicle or thing; both numbers 0: none
    uint64_t a = 0, b = 0;
    constexpr bool valid() const { return (a | b) != 0; }
    friend constexpr bool operator==(const Entity& l, const Entity& r) { return l.a == r.a && l.b == r.b; }
    friend constexpr bool operator!=(const Entity& l, const Entity& r) { return !(l == r); }
};
struct Vector3 {  // x and y share the first cell, z has the second one to itself
    float x = 0, y = 0, z = 0, _w = 0;
};
#pragma pack(pop)
using Ped = Entity;
using Vehicle = Entity;
using Object = Entity;

static_assert(sizeof(Entity) == 16 && sizeof(Vector3) == 16, "both are two cells of a native");
static_assert(alignof(Entity) == 1 && alignof(Vector3) == 1, "the packing of our saved and shared structures");
static_assert(std::is_aggregate_v<Entity> && std::is_aggregate_v<Vector3>, "Entity{a, b} and Vector3{x, y, z} are written everywhere");
static_assert(std::is_trivially_copyable_v<Entity> && std::is_trivially_copyable_v<Vector3>, "they are copied as bytes");

// The target of a native that writes through a pointer. The game stores whole 16-byte values there and faults when the address is no
// multiple of 16, also where only a number is wanted. Zero at the start, or a first value for natives that read it, too:
//   Out<Vector3> at;              GET_...(p, at.cell());            use(at.value());
//   Out<Entity> who(ped);         ENTITY::DELETE_ENTITY(who.cell());    who.value() is none afterwards
// It has to live until the native has returned.
template <class T>
struct Out {
    static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> && !std::is_array_v<T>, "the game writes plain values");

    Out() = default;
    explicit Out(const T& first) { std::memcpy(bytes_, &first, sizeof(T)); }
    Any cell() { return static_cast<Any>(reinterpret_cast<uintptr_t>(bytes_)); }  // the argument
    T value() const {
        if constexpr (std::is_same_v<T, bool>) {
            return bytes_[0] != 0;
        } else {
            T v{};
            std::memcpy(&v, bytes_, sizeof(T));
            return v;
        }
    }

private:
    alignas(16) unsigned char bytes_[(sizeof(T) + 15) / 16 * 16] = {};
};
