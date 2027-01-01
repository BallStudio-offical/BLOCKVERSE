#pragma once

#include "blockverse/math/Mat4.hpp"
#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec3.hpp"

#include <numbers>

namespace blockverse {

class Camera final {
public:
    Camera() = default;

    Camera(float verticalFovRadians, float aspectRatio, float nearPlane, float farPlane) {
        setPerspective(verticalFovRadians, aspectRatio, nearPlane, farPlane);
    }

    void setPosition(const Vec3& position) noexcept { position_ = position; }
    [[nodiscard]] const Vec3& position() const noexcept { return position_; }

    void setOrientation(const Quaternion& orientation) {
        orientation_ = orientation.normalized();
    }
    [[nodiscard]] const Quaternion& orientation() const noexcept { return orientation_; }

    void setPerspective(float verticalFovRadians, float aspectRatio,
                        float nearPlane, float farPlane) {
        // Validate once here instead of deferring invalid values until rendering.
        (void)Mat4::perspective(verticalFovRadians, aspectRatio, nearPlane, farPlane);
        verticalFovRadians_ = verticalFovRadians;
        aspectRatio_ = aspectRatio;
        nearPlane_ = nearPlane;
        farPlane_ = farPlane;
    }

    [[nodiscard]] float verticalFovRadians() const noexcept { return verticalFovRadians_; }
    [[nodiscard]] float aspectRatio() const noexcept { return aspectRatio_; }
    [[nodiscard]] float nearPlane() const noexcept { return nearPlane_; }
    [[nodiscard]] float farPlane() const noexcept { return farPlane_; }

    [[nodiscard]] Vec3 forward() const {
        return orientation_.rotate({0.0F, 0.0F, -1.0F}).normalized();
    }
    [[nodiscard]] Vec3 right() const {
        return orientation_.rotate({1.0F, 0.0F, 0.0F}).normalized();
    }
    [[nodiscard]] Vec3 up() const {
        return orientation_.rotate({0.0F, 1.0F, 0.0F}).normalized();
    }

    [[nodiscard]] Mat4 viewMatrix() const {
        return Mat4::lookAt(position_, position_ + forward(), up());
    }

    [[nodiscard]] Mat4 projectionMatrix() const {
        return Mat4::perspective(
            verticalFovRadians_, aspectRatio_, nearPlane_, farPlane_);
    }

private:
    Vec3 position_{};
    Quaternion orientation_{};
    float verticalFovRadians_{std::numbers::pi_v<float> / 3.0F};
    float aspectRatio_{16.0F / 9.0F};
    float nearPlane_{0.1F};
    float farPlane_{1000.0F};
};

} // namespace blockverse
