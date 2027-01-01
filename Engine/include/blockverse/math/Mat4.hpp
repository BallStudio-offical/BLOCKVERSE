#pragma once

#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec4.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace blockverse {

// Column-major 4x4 matrix using column vectors and right-handed coordinates.
class Mat4 final {
public:
    constexpr Mat4() = default;

    [[nodiscard]] static constexpr Mat4 identity() noexcept {
        Mat4 result;
        result(0, 0) = 1.0F;
        result(1, 1) = 1.0F;
        result(2, 2) = 1.0F;
        result(3, 3) = 1.0F;
        return result;
    }

    [[nodiscard]] static constexpr Mat4 translation(const Vec3& offset) noexcept {
        Mat4 result = identity();
        result(0, 3) = offset.x;
        result(1, 3) = offset.y;
        result(2, 3) = offset.z;
        return result;
    }

    [[nodiscard]] static constexpr Mat4 scale(const Vec3& factors) noexcept {
        Mat4 result = identity();
        result(0, 0) = factors.x;
        result(1, 1) = factors.y;
        result(2, 2) = factors.z;
        return result;
    }

    [[nodiscard]] static Mat4 rotation(const Quaternion& value) noexcept {
        const Quaternion q = value.normalized();
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;

        Mat4 result = identity();
        result(0, 0) = 1.0F - 2.0F * (yy + zz);
        result(0, 1) = 2.0F * (xy - wz);
        result(0, 2) = 2.0F * (xz + wy);
        result(1, 0) = 2.0F * (xy + wz);
        result(1, 1) = 1.0F - 2.0F * (xx + zz);
        result(1, 2) = 2.0F * (yz - wx);
        result(2, 0) = 2.0F * (xz - wy);
        result(2, 1) = 2.0F * (yz + wx);
        result(2, 2) = 1.0F - 2.0F * (xx + yy);
        return result;
    }

    [[nodiscard]] static Mat4 perspective(
        float verticalFovRadians, float aspectRatio, float nearPlane, float farPlane) {
        if (verticalFovRadians <= 0.0F ||
            verticalFovRadians >= std::numbers::pi_v<float> ||
            aspectRatio <= 0.0F || nearPlane <= 0.0F || farPlane <= nearPlane) {
            throw std::invalid_argument("Invalid perspective projection parameters.");
        }

        const float tangent = std::tan(verticalFovRadians * 0.5F);
        if (std::abs(tangent) <= std::numeric_limits<float>::epsilon()) {
            throw std::invalid_argument("Perspective field of view is too small.");
        }

        Mat4 result;
        result(0, 0) = 1.0F / (aspectRatio * tangent);
        result(1, 1) = 1.0F / tangent;
        result(2, 2) = -(farPlane + nearPlane) / (farPlane - nearPlane);
        result(2, 3) = -(2.0F * farPlane * nearPlane) / (farPlane - nearPlane);
        result(3, 2) = -1.0F;
        return result;
    }

    [[nodiscard]] static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        const Vec3 forward = (target - eye).normalized();
        const Vec3 side = forward.cross(up).normalized();
        if (forward.lengthSquared() <= std::numeric_limits<float>::epsilon() ||
            side.lengthSquared() <= std::numeric_limits<float>::epsilon()) {
            throw std::invalid_argument("Invalid lookAt direction or up vector.");
        }
        const Vec3 correctedUp = side.cross(forward);

        Mat4 result = identity();
        result(0, 0) = side.x;
        result(0, 1) = side.y;
        result(0, 2) = side.z;
        result(0, 3) = -side.dot(eye);
        result(1, 0) = correctedUp.x;
        result(1, 1) = correctedUp.y;
        result(1, 2) = correctedUp.z;
        result(1, 3) = -correctedUp.dot(eye);
        result(2, 0) = -forward.x;
        result(2, 1) = -forward.y;
        result(2, 2) = -forward.z;
        result(2, 3) = forward.dot(eye);
        return result;
    }

    [[nodiscard]] constexpr float& operator()(std::size_t row, std::size_t column) noexcept {
        return elements_[column * 4U + row];
    }

    [[nodiscard]] constexpr float operator()(std::size_t row, std::size_t column) const noexcept {
        return elements_[column * 4U + row];
    }

    [[nodiscard]] constexpr const std::array<float, 16>& data() const noexcept {
        return elements_;
    }

    [[nodiscard]] constexpr Mat4 operator*(const Mat4& rhs) const noexcept {
        Mat4 result;
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                for (std::size_t inner = 0; inner < 4; ++inner) {
                    result(row, column) += (*this)(row, inner) * rhs(inner, column);
                }
            }
        }
        return result;
    }

    [[nodiscard]] constexpr Vec4 operator*(const Vec4& vector) const noexcept {
        return {
            (*this)(0, 0) * vector.x + (*this)(0, 1) * vector.y +
                (*this)(0, 2) * vector.z + (*this)(0, 3) * vector.w,
            (*this)(1, 0) * vector.x + (*this)(1, 1) * vector.y +
                (*this)(1, 2) * vector.z + (*this)(1, 3) * vector.w,
            (*this)(2, 0) * vector.x + (*this)(2, 1) * vector.y +
                (*this)(2, 2) * vector.z + (*this)(2, 3) * vector.w,
            (*this)(3, 0) * vector.x + (*this)(3, 1) * vector.y +
                (*this)(3, 2) * vector.z + (*this)(3, 3) * vector.w
        };
    }

    [[nodiscard]] Vec3 transformPoint(const Vec3& point) const {
        const Vec4 transformed = *this * Vec4{point.x, point.y, point.z, 1.0F};
        if (std::abs(transformed.w) <= std::numeric_limits<float>::epsilon()) {
            throw std::domain_error("Point transformed to an invalid homogeneous coordinate.");
        }
        return {
            transformed.x / transformed.w,
            transformed.y / transformed.w,
            transformed.z / transformed.w
        };
    }

private:
    std::array<float, 16> elements_{};
};

} // namespace blockverse
