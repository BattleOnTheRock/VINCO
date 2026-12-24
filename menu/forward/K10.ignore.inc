// The menu's names for "police / everyone ignores you". The work is in menu/features/people.cpp.
}  // namespace
#include "../features/people.h"
#include "../host.h"
namespace {
constexpr uint64_t kIgnoreEveryone = vinco::people::kIgnoreEveryone, kIgnorePolice = vinco::people::kIgnorePolice;
void setIgnore(uint64_t native, const Ped& p, bool on) { vinco::people::ignored(native, p, on); }
