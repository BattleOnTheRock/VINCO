// The largest spot of a mask (menu/features/small.h). This file is pulled in inside vhmapcheck, where no header may be opened.
}  // namespace vhmapcheck
#include "../features/small.h"
namespace vhmapcheck {
inline Found biggest(const std::vector<uint8_t>& mask, int n, int least) {
    const vinco::MaskSpot s = vinco::largestSpot(mask, n, least);
    return {s.ok, s.dx, s.dy, s.size};
}
