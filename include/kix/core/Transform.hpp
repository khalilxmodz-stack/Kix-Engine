#pragma once
#include "kix/math/Matrix4.hpp"
namespace kix {
class Transform {
public:
    const Vector3& position() const noexcept{return position_;}
    const Quaternion& rotation() const noexcept{return rotation_;}
    const Vector3& scale() const noexcept{return scale_;}
    void setPosition(const Vector3& v) noexcept{position_=v;}
    void setRotation(const Quaternion& q) noexcept{rotation_=q.normalized();}
    void setEulerRadians(const Vector3& r){rotation_=Quaternion::fromEulerRadians(r);}
    void setScale(const Vector3& v) noexcept{scale_=v;}
    Matrix4 localMatrix() const noexcept {
        return Matrix4::translation(position_)*Matrix4::rotation(rotation_)*Matrix4::scaling(scale_);
    }
private:
    Vector3 position_{};
    Quaternion rotation_{};
    Vector3 scale_{1.0f,1.0f,1.0f};
};
} // namespace kix
