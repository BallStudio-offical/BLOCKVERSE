#pragma once

#include "blockverse/math/Vec3.hpp"

#include <cmath>
#include <limits>

namespace blockverse {
struct Quaternion final {
    float w{1.0F};
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    constexpr Quaternion() = default;
    constexpr Quaternion(float wValue, float xValue, float yValue, float zValue)
        : w(wValue), x(xValue), y(yValue), z(zValue) {}

    [[nodiscard]] static Quaternion identity() noexcept { return {}; }

    [[nodiscard]] static Quaternion fromAxisAngle(const Vec3& axis, float radians) {
        const Vec3 unitAxis = axis.normalized();
        if (unitAxis.lengthSquared() <= std::numeric_limits<float>::epsilon()) {
            return identity();
        }
        const float halfAngle = radians * 0.5F;
        const float sine = std::sin(halfAngle);
        return {std::cos(halfAngle), unitAxis.x * sine, unitAxis.y * sine, unitAxis.z * sine};
    }

    [[nodiscard]] Quaternion normalized() const {
        const float magnitude = std::sqrt(w * w + x * x + y * y + z * z);
        if (magnitude <= std::numeric_limits<float>::epsilon()) {
            return identity();
        }
        return {w / magnitude, x / magnitude, y / magnitude, z / magnitude};
    }

    [[nodiscard]] constexpr Quaternion conjugate() const noexcept {
        return {w, -x, -y, -z};
    }

    [[nodiscard]] constexpr Quaternion operator*(const Quaternion& rhs) const noexcept {
        return {
            w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z,
            w * rhs.x + x * rhs.w + y * rhs.z - z * rhs.y,
            w * rhs.y - x * rhs.z + y * rhs.w + z * rhs.x,
            w * rhs.z + x * rhs.y - y * rhs.x + z * rhs.w
        };
    }

    [[nodiscard]] Vec3 rotate(const Vec3& vector) const {
        const Quaternion unit = normalized();
        const Quaternion pureVector{0.0F, vector.x, vector.y, vector.z};
        const Quaternion result = unit * pureVector * unit.conjugate();
        return {result.x, result.y, result.z};
    }
};
} // namespace blockverse
