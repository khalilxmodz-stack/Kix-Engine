#pragma once
#include "kix/math/Matrix4.hpp"
#include <algorithm>
#include <cmath>

namespace kix {

// A small orbit camera shared by desktop tools and the Android renderer.
class Camera3D {
public:
    Camera3D() = default;
    Camera3D(const Vector3& position, const Vector3& target) noexcept
        : position_(position), target_(target) {}

    const Vector3& position() const noexcept { return position_; }
    const Vector3& target() const noexcept { return target_; }
    void setPosition(const Vector3& value) noexcept { position_ = value; }
    void setTarget(const Vector3& value) noexcept { target_ = value; }
    void lookAt(const Vector3& position, const Vector3& target) noexcept {
        position_ = position;
        target_ = target;
    }

    Matrix4 viewMatrix() const noexcept {
        Vector3 forward = (target_ - position_).normalized();
        if (forward.lengthSquared() < 1.0e-8f) forward = {0.0f, 0.0f, -1.0f};
        Vector3 right = Vector3::cross(forward, up_).normalized();
        if (right.lengthSquared() < 1.0e-8f) right = {1.0f, 0.0f, 0.0f};
        const Vector3 up = Vector3::cross(right, forward).normalized();
        Matrix4 result = Matrix4::identity();
        result.at(0,0)=right.x; result.at(0,1)=right.y; result.at(0,2)=right.z;
        result.at(0,3)=-Vector3::dot(right, position_);
        result.at(1,0)=up.x; result.at(1,1)=up.y; result.at(1,2)=up.z;
        result.at(1,3)=-Vector3::dot(up, position_);
        result.at(2,0)=-forward.x; result.at(2,1)=-forward.y; result.at(2,2)=-forward.z;
        result.at(2,3)=Vector3::dot(forward, position_);
        return result;
    }

    // Angles are radians. Positive X orbits horizontally; positive Y looks upward.
    void orbit(float yawRadians, float pitchRadians) noexcept {
        Vector3 offset = position_ - target_;
        float distance = offset.length();
        if (distance < 0.05f) distance = 0.05f;
        constexpr float pi = 3.1415926535f;
        float yaw = std::atan2(offset.x, offset.z) + yawRadians;
        float pitch = std::asin(std::clamp(offset.y / distance, -1.0f, 1.0f)) + pitchRadians;
        pitch = std::clamp(pitch, -1.48f, 1.48f);
        const float horizontal = std::cos(pitch) * distance;
        offset = {std::sin(yaw) * horizontal, std::sin(pitch) * distance,
                  std::cos(yaw) * horizontal};
        position_ = target_ + offset;
        (void)pi;
    }

    // Positive amount zooms out; negative amount zooms in.
    void zoom(float amount) noexcept {
        Vector3 offset = position_ - target_;
        const float distance = std::clamp(offset.length() * std::exp(amount), 1.25f, 80.0f);
        position_ = target_ + offset.normalized() * distance;
    }

    void pan(float rightAmount, float upAmount) noexcept {
        const Vector3 forward = (target_ - position_).normalized();
        Vector3 right = Vector3::cross(forward, up_).normalized();
        if (right.lengthSquared() < 1.0e-8f) right = {1.0f, 0.0f, 0.0f};
        const Vector3 up = Vector3::cross(right, forward).normalized();
        const Vector3 delta = right * rightAmount + up * upAmount;
        position_ += delta;
        target_ += delta;
    }

private:
    Vector3 position_{0.0f, 2.5f, 8.0f};
    Vector3 target_{0.0f, 0.0f, 0.0f};
    Vector3 up_{0.0f, 1.0f, 0.0f};
};

} // namespace kix
