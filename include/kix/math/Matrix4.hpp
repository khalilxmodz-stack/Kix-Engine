#pragma once
#include "kix/math/Quaternion.hpp"
#include <cmath>
#include <stdexcept>
namespace kix {
class Matrix4 {
public:
    Matrix4() noexcept : values_{} {}
    static Matrix4 identity() noexcept {
        Matrix4 r;r.at(0,0)=r.at(1,1)=r.at(2,2)=r.at(3,3)=1.0f;return r;
    }
    static Matrix4 translation(const Vector3& v) noexcept {
        Matrix4 r=identity();r.at(0,3)=v.x;r.at(1,3)=v.y;r.at(2,3)=v.z;return r;
    }
    static Matrix4 scaling(const Vector3& v) noexcept {
        Matrix4 r=identity();r.at(0,0)=v.x;r.at(1,1)=v.y;r.at(2,2)=v.z;return r;
    }
    static Matrix4 rotation(const Quaternion& value) noexcept {
        const auto q=value.normalized();
        const float xx=q.x*q.x,yy=q.y*q.y,zz=q.z*q.z,xy=q.x*q.y,xz=q.x*q.z,yz=q.y*q.z;
        const float wx=q.w*q.x,wy=q.w*q.y,wz=q.w*q.z;
        Matrix4 r=identity();
        r.at(0,0)=1-2*(yy+zz);r.at(0,1)=2*(xy-wz);r.at(0,2)=2*(xz+wy);
        r.at(1,0)=2*(xy+wz);r.at(1,1)=1-2*(xx+zz);r.at(1,2)=2*(yz-wx);
        r.at(2,0)=2*(xz-wy);r.at(2,1)=2*(yz+wx);r.at(2,2)=1-2*(xx+yy);
        return r;
    }
    static Matrix4 perspective(float fov,float aspect,float nearPlane,float farPlane) {
        if(fov<=0||fov>=3.14159265f||aspect<=0||nearPlane<=0||farPlane<=nearPlane)
            throw std::invalid_argument("Invalid perspective projection parameters");
        const float f=1.0f/std::tan(fov*0.5f);Matrix4 r;
        r.at(0,0)=f/aspect;r.at(1,1)=f;r.at(2,2)=(farPlane+nearPlane)/(nearPlane-farPlane);
        r.at(2,3)=(2*farPlane*nearPlane)/(nearPlane-farPlane);r.at(3,2)=-1;return r;
    }
    float& at(int row,int col) noexcept{return values_[static_cast<unsigned int>(col*4+row)];}
    float at(int row,int col) const noexcept{return values_[static_cast<unsigned int>(col*4+row)];}
    const float* data() const noexcept{return values_;}
    float* data() noexcept{return values_;}
    Matrix4 operator*(const Matrix4& r) const noexcept {
        Matrix4 out;
        for(int row=0;row<4;++row)for(int col=0;col<4;++col)
            for(int k=0;k<4;++k)out.at(row,col)+=at(row,k)*r.at(k,col);
        return out;
    }
    Vector3 transformPoint(const Vector3& p) const noexcept {
        const float x=at(0,0)*p.x+at(0,1)*p.y+at(0,2)*p.z+at(0,3);
        const float y=at(1,0)*p.x+at(1,1)*p.y+at(1,2)*p.z+at(1,3);
        const float z=at(2,0)*p.x+at(2,1)*p.y+at(2,2)*p.z+at(2,3);
        const float w=at(3,0)*p.x+at(3,1)*p.y+at(3,2)*p.z+at(3,3);
        return (std::abs(w)<=1.0e-8f||std::abs(w-1.0f)<=1.0e-8f)?Vector3{x,y,z}:Vector3{x/w,y/w,z/w};
    }
    Vector3 transformDirection(const Vector3& v) const noexcept {
        return {at(0,0)*v.x+at(0,1)*v.y+at(0,2)*v.z,
                at(1,0)*v.x+at(1,1)*v.y+at(1,2)*v.z,
                at(2,0)*v.x+at(2,1)*v.y+at(2,2)*v.z};
    }
private:
    float values_[16];
};
} // namespace kix
