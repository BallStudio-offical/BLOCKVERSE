#pragma once

#include <cmath>
#include <limits>

namespace blockverse {

struct Vec3 final {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    constexpr Vec3() = default;
    constexpr Vec3(float xValue, float yValue, float zValue)
        : x(xValue), y(yValue), z(zValue) {}

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& rhs) const {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator-(const Vec3& rhs) const {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator*(float scalar) const {
        return {x * scalar, y * scalar, z * scalar};
    }
    [[nodiscard]] constexpr Vec3 operator/(float scalar) const {
        return {x / scalar, y / scalar, z / scalar};
    }
    [[nodiscard]] constexpr float dot(const Vec3& rhs) const {
        return x * rhs.x + y * rhs.y + z * rhs.z;
    }
    [[nodiscard]] constexpr Vec3 cross(const Vec3& rhs) const {
        return {
            y * rhs.z - z * rhs.y,
            z * rhs.x - x * rhs.z,
            x * rhs.y - y * rhs.x
        };
    }
    [[nodiscard]] constexpr float lengthSquared() const {
        return dot(*this);
    }
    [[nodiscard]] float length() const {
        return std::sqrt(lengthSquared());
    }
    [[nodiscard]] Vec3 normalized() const {
        const float magnitude = length();
        if (magnitude <= std::numeric_limits<float>::epsilon()) {
            return {};
        }
        return *this / magnitude;
    }
    [[nodiscard]] constexpr bool operator==(const Vec3& rhs) const {
        return x == rhs.x && y == rhs.y && z == rhs.z;
    }
    [[nodiscard]] constexpr bool operator!=(const Vec3& rhs) const {
        return !(*this == rhs);
    }
};

} // namespace blockverse
