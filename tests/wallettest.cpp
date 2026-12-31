// Wallet-cash checks (no game needed): pool slot logic, liveness, amount clamp, byte signatures.
#include "../menu/game/first_bytes.h"
#include "../menu/wallet_inventory.h"

#include <iostream>

namespace {
int g_failures = 0;
int g_checks = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        ++g_checks;                                                                    \
        if (!(cond)) {                                                                 \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond << '\n'; \
            ++g_failures;                                                              \
        }                                                                              \
    } while (0)
}  // namespace

int main() {
    using namespace vhwallet;
    PedPool pool;
    pool.base = 0x0000000200000000ull;
    pool.stride = 0x1A0;
    pool.count = 256;
    pool.flags = 0x0000000210000000ull;
    pool.mask = 0x80000000u;

    CHECK(pedSlot(pool.base, pool) == 0);
    CHECK(pedSlot(pool.base + 5 * 0x1A0, pool) == 5);
    CHECK(pedSlot(pool.base + 255 * 0x1A0, pool) == 255);
    CHECK(pedSlot(pool.base + 256 * 0x1A0, pool) == -1);   // past the last slot
    CHECK(pedSlot(pool.base + 5 * 0x1A0 + 8, pool) == -1); // inside a slot, not its start
    CHECK(pedSlot(pool.base - 0x1A0, pool) == -1);
    CHECK(pedSlot(0, pool) == -1);
    PedPool broken = pool;
    broken.stride = 0;
    CHECK(pedSlot(pool.base, broken) == -1);
    broken = pool;
    broken.flags = 0x100;
    CHECK(pedSlot(pool.base, broken) == -1);

    CHECK(slotAlive(0x80000001u, 0x80000000u));
    CHECK(!slotAlive(0x00000001u, 0x80000000u));
    CHECK(slotAlive(0x12345678u, 0));  // the table accepts every slot when the mask is 0

    CHECK(clampAmount(-5) == 0 && clampAmount(0) == 0 && clampAmount(1000) == 1000);
    CHECK(clampAmount(10000000) == 10000000 && clampAmount(10000001) == kMaxAmount);

    CHECK(plausiblePointer(0x10000) && !plausiblePointer(0xFFFF) && !plausiblePointer(0xFFFF800000000000ull));

    const std::uint8_t code[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    CHECK(bytesMatch(code, sizeof(code), code, sizeof(code)));
    CHECK(!bytesMatch(code, sizeof(code) - 1, code, sizeof(code)));  // short read
    std::uint8_t changed[sizeof(code)];
    std::memcpy(changed, code, sizeof(code));
    changed[3] ^= 1;
    CHECK(!bytesMatch(changed, sizeof(changed), code, sizeof(code)));
    CHECK(!bytesMatch(nullptr, 0, code, sizeof(code)));

    // The first bytes of the add function hold the way to kRvaTxnNone: 15 bytes behind its start plus the distance in bytes 11 to 14.
    const vinco::image::Row* const add = vinco::image::rowOf(static_cast<std::uint32_t>(kRvaInvAddItems));
    CHECK(add != nullptr);
    std::uint32_t disp = 0;
    std::memcpy(&disp, add->build[0].first.byte + 11, 4);
    CHECK(kRvaInvAddItems + 15 + disp == kRvaTxnNone);

    // The weapon request, byte by byte: four numbers of ours, everything else 0.
    WeaponRequest request;
    request.weapon = 0x11223344u, request.ammo = 100;
    CHECK(sizeof(request) == 0x90 && reinterpret_cast<std::uintptr_t>(&request) % 16 == 0);
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(&request);
    const auto at = [&](std::size_t place) { std::uint32_t v; std::memcpy(&v, bytes + place, 4); return v; };
    CHECK(at(0x28) == 1 && at(0x2C) == 1 && at(0x64) == 0x11223344u && at(0x70) == kWeaponReason && at(0x74) == 100 && at(0x78) == kWeaponSlotKey);
    bool empty = true;
    for (std::size_t i = 0; i < sizeof(request); i += 4)
        if (i != 0x28 && i != 0x2C && i != 0x64 && i != 0x70 && i != 0x74 && i != 0x78) empty = empty && at(i) == 0;
    CHECK(empty);

    // Topping up: what is missing up to five. A count that cannot be read (-1) is not "none": nothing is given then.
    CHECK(missingUpTo(0, 5) == 5);
    CHECK(missingUpTo(3, 5) == 2);
    CHECK(missingUpTo(5, 5) == 0);
    CHECK(missingUpTo(9, 5) == 0);
    CHECK(missingUpTo(-1, 5) == 0);

    if (g_failures) {
        std::cerr << "wallettest FAILED: " << g_failures << " of " << g_checks << " checks\n";
        return 1;
    }
    std::cout << "wallettest PASS (" << g_checks << " checks): ped-pool slot, liveness, amount clamp, code bytes, "
                 "TXN_NONE reference, weapon request\n";
    return 0;
}
