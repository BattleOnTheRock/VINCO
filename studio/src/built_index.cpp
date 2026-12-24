// The real index. In a file of its own, so that tests can bring another one.
#include <iterator>

#include "model_index.h"

namespace studio {
namespace {
#include "../data/model_index.inc"
}  // namespace

const Index& builtIndex() {
    static constexpr Index index{kFiles, static_cast<int>(std::size(kFiles)), kVehicles, static_cast<int>(std::size(kVehicles)),
                                 kItems, static_cast<int>(std::size(kItems)), kParts, static_cast<int>(std::size(kParts))};
    return index;
}

}  // namespace studio
