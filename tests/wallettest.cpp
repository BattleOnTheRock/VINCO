// Wallet-cash checks (no game needed): pool slot logic, liveness, amount clamp, byte signatures.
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

    const std::uint8_t code[] = {0x4D, 0x85, 0xC9, 0x0F, 0x8F, 0xA7, 0x7E, 0xCC, 0x01,
                                 0x8B, 0x05, 0x41, 0x04, 0x94, 0x09, 0x89, 0x02, 0xC3};
    CHECK(bytesMatch(code, sizeof(code), kInvAddItemsBytes, sizeof(kInvAddItemsBytes)));
    CHECK(!bytesMatch(code, sizeof(code) - 1, kInvAddItemsBytes, sizeof(kInvAddItemsBytes)));  // short read
    std::uint8_t changed[sizeof(code)];
    std::memcpy(changed, code, sizeof(code));
    changed[3] ^= 1;
    CHECK(!bytesMatch(changed, sizeof(changed), kInvAddItemsBytes, sizeof(kInvAddItemsBytes)));
    CHECK(!bytesMatch(nullptr, 0, kInvGetBytes, sizeof(kInvGetBytes)));

    // The add function's RIP-relative load must point at kRvaTxnNone: 0x11FC930 + 15 + 0x09940441.
    const std::uint32_t disp = kInvAddItemsBytes[11] | (kInvAddItemsBytes[12] << 8) | (kInvAddItemsBytes[13] << 16) |
                               (static_cast<std::uint32_t>(kInvAddItemsBytes[14]) << 24);
    CHECK(kRvaInvAddItems + 15 + disp == kRvaTxnNone);

    if (g_failures) {
        std::cerr << "wallettest FAILED: " << g_failures << " of " << g_checks << " checks\n";
        return 1;
    }
    std::cout << "wallettest PASS (" << g_checks << " checks): ped-pool slot, liveness, amount clamp, code bytes, "
                 "TXN_NONE reference\n";
    return 0;
}
