#pragma once

namespace blockverse {
struct Vec4 final {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float w{0.0F};

    constexpr Vec4() = default;
    constexpr Vec4(float xValue, float yValue, float zValue, float wValue)
        : x(xValue), y(yValue), z(zValue), w(wValue) {}

    [[nodiscard]] constexpr Vec4 operator+(const Vec4& rhs) const {
        return {x + rhs.x, y + rhs.y, z + rhs.z, w + rhs.w};
    }
    [[nodiscard]] constexpr Vec4 operator*(float scalar) const {
        return {x * scalar, y * scalar, z * scalar, w * scalar};
    }
};
} // namespace blockverse
