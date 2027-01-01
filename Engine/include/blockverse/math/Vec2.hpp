#pragma once

#include <cmath>

namespace blockverse {
struct Vec2 final {
    float x{0.0F};
    float y{0.0F};

    constexpr Vec2() = default;
    constexpr Vec2(float xValue, float yValue) : x(xValue), y(yValue) {}

    [[nodiscard]] constexpr Vec2 operator+(const Vec2& rhs) const {
        return {x + rhs.x, y + rhs.y};
    }
    [[nodiscard]] constexpr Vec2 operator-(const Vec2& rhs) const {
        return {x - rhs.x, y - rhs.y};
    }
    [[nodiscard]] constexpr Vec2 operator*(float scalar) const {
        return {x * scalar, y * scalar};
    }
    [[nodiscard]] constexpr float dot(const Vec2& rhs) const {
        return x * rhs.x + y * rhs.y;
    }
    [[nodiscard]] float length() const { return std::sqrt(dot(*this)); }
};
} // namespace blockverse
