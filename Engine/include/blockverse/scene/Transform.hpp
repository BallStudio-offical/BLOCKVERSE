#pragma once

#include "blockverse/math/Vec3.hpp"

namespace blockverse {

struct Transform final {
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0F, 1.0F, 1.0F};
};

} // namespace blockverse
