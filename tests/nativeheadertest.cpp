// The three lists that tools/native_lists.py makes, compiled as they are. natives.h is a copy beside the made-up invoke.h (tests/cmake/T0.cmake),
// so that this test shows which cells go out for each kind of argument.
#define VC_EXTRALEAN
#include <windows.h>

#include "natives.h"
#include "../menu/luanatives.h"

#include <cstdio>
#include <iterator>
#include <string>

struct Row { uint64_t id; const char* name; const char* params; const char* ret; const char* sure; };
static const Row kTable[] = {
#include "../hook/native_table.inc"
};

static int g_failed = 0;
#define CHECK(x) ((x) ? void() : (++g_failed, void(std::printf("FAILED line %d: %s\n", __LINE__, #x))))
using Cells = std::vector<uint64_t>;

template <class Rows> static const auto* find(const Rows& rows, const char* name) {
    size_t from = 0, to = std::size(rows);
    while (from < to) {
        const size_t mid = (from + to) / 2;
        const int c = std::strcmp(rows[mid].name, name);
        if (!c) return &rows[mid];
        (c < 0 ? from : to) = c < 0 ? mid + 1 : mid;
    }
    return static_cast<decltype(&rows[0])>(nullptr);
}

int main() {
    // Each kind of argument and result through a function of natives.h.
    const Entity car{0x1111111111111111ull, 0x2222222222222222ull};
    g_answer[0] = 0xAABBCCDD11223344ull;
    g_answer[1] = 5;
    static_assert(std::is_same_v<decltype(ENTITY::GET_ENTITY_MODEL(car)), uint64_t>);
    CHECK(ENTITY::GET_ENTITY_MODEL(car) == 0xAABBCCDD11223344ull);
    CHECK(g_asked.id == 0x6DEF2C9A2589560Cull && g_asked.cells == Cells({car.a, car.b}));
    static_assert(std::is_same_v<decltype(ENTITY::GET_ENTITY_COORDS(car, 1)), Vector3>);
    ENTITY::GET_ENTITY_COORDS(car, 1);
    CHECK(g_asked.id == 0x6C660BB25792A0F9ull && g_asked.cells == Cells({car.a, car.b, 1}));
    ENTITY::GET_ENTITY_SPEED_VECTOR(car, 0);
    CHECK(g_asked.id == 0x95BE623A0D24F67Eull && g_asked.cells == Cells({car.a, car.b, 0}));
    PATHFIND::GET_STREET_NAME_AT_COORD(Vector3{1.f, 2.f, 3.f, 0.f}, 7, 8);
    CHECK(g_asked.id == 0x4B3E1B3FD14BEF8Dull && g_asked.cells == Cells({0x400000003F800000ull, 0x40400000ull, 7, 8}));
    static_assert(std::is_same_v<decltype(PLAYER::PLAYER_PED_ID()), Entity>);
    CHECK(PLAYER::PLAYER_PED_ID().b == 5 && g_asked.cells.empty());
    static_assert(std::is_same_v<decltype(ENTITY::DOES_ENTITY_EXIST(car)), BOOL>);
    g_answer[0] = 0xAAAAAA00ull;  // of a yes or no the game fills only the lowest byte
    CHECK(ENTITY::DOES_ENTITY_EXIST(car) == FALSE);
    g_answer[0] = 0xAAAAAA02ull;
    CHECK(ENTITY::DOES_ENTITY_EXIST(car) == TRUE);

    // The list for the mods: sorted, each name is found, the two that end the game are not there.
    CHECK(std::size(kNativeRows) == 7051);
    for (size_t i = 0; i < std::size(kNativeRows); ++i) {
        const NativeRow& r = kNativeRows[i];
        if (i && std::strcmp(kNativeRows[i - 1].name, r.name) >= 0) CHECK(!"sorted by the bytes of the name");
        if (find(kNativeRows, r.name) != &r || !r.id || !std::strchr("vEVihfba", r.kinds[0])) CHECK(!"each row is good and found");
    }
    const NativeRow* model = find(kNativeRows, "ENTITY::GET_ENTITY_MODEL");
    CHECK(model && model->id == 0x6DEF2C9A2589560Cull && std::string(model->kinds) == "aE");
    CHECK(!find(kNativeRows, "DEBUG::VI_CRASH_NOW_INT") && !find(kNativeRows, "DEBUG::VI_CRASH_NOW_STRING") && !find(kNativeRows, "ENTITY::"));

    // The hook's table.
    CHECK(std::size(kTable) == 6829);
    for (const Row& r : kTable)
        if (find(kTable, r.name) != &r || !r.id || !*r.sure) CHECK(!"each row of the hook's table is good and found");
    const Row* speed = find(kTable, "GET_ENTITY_SPEED_VECTOR");
    CHECK(speed && std::string(speed->params) == "eb" && std::string(speed->ret) == "v");
    std::printf("nativeheadertest: %s\n", g_failed ? "FAIL" : "PASS");
    return g_failed ? 1 : 0;
}
