#pragma once
#include "kix/math/Vector3.hpp"
#include <cmath>
#include <algorithm>
#include <stdexcept>
namespace kix {
struct Quaternion {
    float x{0.0f},y{0.0f},z{0.0f},w{1.0f};
    constexpr Quaternion() noexcept = default;
    constexpr Quaternion(float xv,float yv,float zv,float wv) noexcept:x(xv),y(yv),z(zv),w(wv){}
    static Quaternion identity() noexcept { return {}; }
    static Quaternion fromAxisAngle(const Vector3& axis,float radians) {
        const Vector3 a=axis.normalized();
        if(a.lengthSquared()<=1.0e-8f) throw std::invalid_argument("Quaternion axis must not be zero");
        const float half=radians*0.5f,s=std::sin(half);
        return {a.x*s,a.y*s,a.z*s,std::cos(half)};
    }
    static Quaternion fromEulerRadians(const Vector3& r) {
        const auto qx=fromAxisAngle({1,0,0},r.x);
        const auto qy=fromAxisAngle({0,1,0},r.y);
        const auto qz=fromAxisAngle({0,0,1},r.z);
        return (qz*qy*qx).normalized();
    }
    static Quaternion slerp(const Quaternion& from,const Quaternion& to,float t) noexcept {
        Quaternion a=from.normalized(),b=to.normalized();
        float cosine=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
        if(cosine<0.0f) { b={-b.x,-b.y,-b.z,-b.w}; cosine=-cosine; }
        t=std::clamp(t,0.0f,1.0f);
        if(cosine>0.9995f)
            return Quaternion{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,
                              a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t}.normalized();
        const float angle=std::acos(std::clamp(cosine,-1.0f,1.0f));
        const float sine=std::sin(angle);
        const float wa=std::sin((1.0f-t)*angle)/sine,wb=std::sin(t*angle)/sine;
        return Quaternion{a.x*wa+b.x*wb,a.y*wa+b.y*wb,
                          a.z*wa+b.z*wb,a.w*wa+b.w*wb}.normalized();
    }
    float lengthSquared() const noexcept { return x*x+y*y+z*z+w*w; }
    Quaternion normalized() const noexcept {
        const float m=std::sqrt(lengthSquared());
        return m<=1.0e-8f ? identity() : Quaternion{x/m,y/m,z/m,w/m};
    }
    Quaternion operator*(const Quaternion& r) const noexcept {
        return {w*r.x+x*r.w+y*r.z-z*r.y,w*r.y-x*r.z+y*r.w+z*r.x,
                w*r.z+x*r.y-y*r.x+z*r.w,w*r.w-x*r.x-y*r.y-z*r.z};
    }
    Vector3 rotate(const Vector3& v) const noexcept {
        const auto q=normalized(); const Vector3 u{q.x,q.y,q.z};
        const Vector3 t=2.0f*Vector3::cross(u,v);
        return v+q.w*t+Vector3::cross(u,t);
    }
};
} // namespace kix
