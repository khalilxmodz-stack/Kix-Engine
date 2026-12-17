#pragma once
#include <cmath>
#include <stdexcept>
namespace kix {
struct Vector3 {
    float x{0.0f}, y{0.0f}, z{0.0f};
    constexpr Vector3() noexcept = default;
    constexpr Vector3(float xv, float yv, float zv) noexcept : x(xv), y(yv), z(zv) {}
    constexpr Vector3 operator+(const Vector3& r) const noexcept { return {x+r.x,y+r.y,z+r.z}; }
    constexpr Vector3 operator-(const Vector3& r) const noexcept { return {x-r.x,y-r.y,z-r.z}; }
    constexpr Vector3 operator-() const noexcept { return {-x,-y,-z}; }
    constexpr Vector3 operator*(float s) const noexcept { return {x*s,y*s,z*s}; }
    Vector3 operator/(float s) const {
        if (std::abs(s)<=1.0e-8f) throw std::invalid_argument("Vector3 division by zero");
        return {x/s,y/s,z/s};
    }
    constexpr Vector3& operator+=(const Vector3& r) noexcept { x+=r.x;y+=r.y;z+=r.z;return *this; }
    constexpr Vector3& operator-=(const Vector3& r) noexcept { x-=r.x;y-=r.y;z-=r.z;return *this; }
    constexpr float lengthSquared() const noexcept { return x*x+y*y+z*z; }
    float length() const noexcept { return std::sqrt(lengthSquared()); }
    Vector3 normalized() const noexcept {
        const float m=length(); return m<=1.0e-8f ? Vector3{} : Vector3{x/m,y/m,z/m};
    }
    static constexpr float dot(const Vector3& a,const Vector3& b) noexcept { return a.x*b.x+a.y*b.y+a.z*b.z; }
    static constexpr Vector3 cross(const Vector3& a,const Vector3& b) noexcept {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
};
constexpr Vector3 operator*(float s,const Vector3& v) noexcept { return v*s; }
} // namespace kix
