// What the game would not put on a car stays known by model (menu/features/part_memory.h).
#include <cstdio>

#include "../menu/features/part_memory.h"

int main() {
    int bad = 0, checks = 0;
    const auto check = [&](bool ok, const char* what) {
        ++checks;
        if (!ok) ++bad, std::printf("FAIL: %s\n", what);
    };
    using vinco::partmemory::Refused;
    constexpr uint64_t car = 0x9F174535F0776A5Bull, other = 0x7F6580222551992Eull;
    Refused r;
    check(r.add(car, 7) && !r.add(car, 7) && r.add(car, 0xFFFFFFF0u) && r.add(other, 7), "kept once for each model");
    check(!r.add(0, 7) && !r.add(car, 0), "nothing without a model or a part");
    check(r.holds(car, 7) && !r.holds(other, 0xFFFFFFF0u) && r.count(car) == 2 && r.count(other) == 1, "asked by model");
    Refused again;
    again.read(textcore::Lines::of(r.text()));
    check(again.text() == r.text() && again.count(car) == 2, "written and read");
    again.read(textcore::Lines::of("# note\nnonsense\n0x1\n0x1\tx\n0x1\t0x1FFFFFFFF\n0x1\t0x2\tmore\n\n"));
    check(again.count(1) == 1 && again.holds(1, 2), "a damaged file: the good lines count");
    check(r.remove(car, 7) && !r.remove(car, 7) && r.count(car) == 1, "it went on after all");
    check(r.forget(car) && !r.forget(car) && r.count(car) == 0 && r.count(other) == 1, "offered again, for this model only");
    for (uint32_t n = 1; n <= Refused::kMost + 5; ++n) r.add(car, n);
    check(r.count(car) == Refused::kMost && !r.holds(car, 1) && r.holds(car, Refused::kMost + 5) && r.count(other) == 0, "the oldest go when there are too many");
    std::printf("partmemorytest: %s (%d checks, %d failed)\n", bad ? "FAIL" : "PASS", checks, bad);
    return bad ? 1 : 0;
}
