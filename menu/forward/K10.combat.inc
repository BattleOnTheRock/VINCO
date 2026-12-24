// The models of the guards and the empty hands under the names riot.inc and release_rows.inc use. The tables themselves:
// features/people.rules.h.
#pragma once
#include "../features/people.rules.h"

namespace vhguard {
inline constexpr auto& kGuardModels = vinco::people::guards::kModels;
inline constexpr uint32_t kUnarmedKey = vinco::people::kUnarmed;
}  // namespace vhguard
