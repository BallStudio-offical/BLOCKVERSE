#pragma once

#include "blockverse/math/Mat4.hpp"
#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec3.hpp"

namespace blockverse {

// Rotation is stored as XYZ Euler angles in radians.
struct Transform final {
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0F, 1.0F, 1.0F};

    // Model matrix order: Translation * Z rotation * Y rotation * X rotation * Scale.
    [[nodiscard]] Mat4 matrix() const {
        const Quaternion rotateX =
            Quaternion::fromAxisAngle({1.0F, 0.0F, 0.0F}, rotation.x);
        const Quaternion rotateY =
            Quaternion::fromAxisAngle({0.0F, 1.0F, 0.0F}, rotation.y);
        const Quaternion rotateZ =
            Quaternion::fromAxisAngle({0.0F, 0.0F, 1.0F}, rotation.z);
        const Quaternion orientation = rotateZ * rotateY * rotateX;

        return Mat4::translation(position) *
               Mat4::rotation(orientation) *
               Mat4::scale(scale);
    }
};

} // namespace blockverse
