#include "kix/physics/PhysicsWorld.hpp"
#include "kix/math/Quaternion.hpp"
#include <algorithm>
#include <array>
#include <numeric>
#include <memory>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace kix {
namespace {
constexpr float pi=3.14159265358979323846f,deg=pi/180.0f,rad=180.0f/pi,eps=1.0e-5f;
Quaternion rotationOf(const SceneObjectSpec& o) noexcept {
    return Quaternion::fromEulerRadians(o.rotationDegrees*deg);
}
Vector3 axis(int i) noexcept { return i==0?Vector3{1,0,0}:(i==1?Vector3{0,1,0}:Vector3{0,0,1}); }
Vector3 absolute(const Vector3& v) noexcept { return {std::abs(v.x),std::abs(v.y),std::abs(v.z)}; }
Vector3 clampPoint(const Vector3& p,const Vector3& h) noexcept {
    return {std::clamp(p.x,-h.x,h.x),std::clamp(p.y,-h.y,h.y),std::clamp(p.z,-h.z,h.z)};
}
bool plane(const SceneObjectSpec& o) noexcept {
    if(o.rigidBody.shape==CollisionShape::TriangleMesh)return false;
    return o.rigidBody.shape==CollisionShape::Plane||o.type==PrimitiveType::Plane;
}
Vector3 half(const SceneObjectSpec& o) noexcept {
    if(o.colliderHalfExtents.x>0.0f&&o.colliderHalfExtents.y>0.0f&&o.colliderHalfExtents.z>0.0f) {
        if(o.vehicleEnabled)
            return {o.colliderHalfExtents.x*std::abs(o.scale.x),
                    o.colliderHalfExtents.y*std::abs(o.scale.y),
                    o.colliderHalfExtents.z*std::abs(o.scale.z)};
        return {o.colliderHalfExtents.x,o.colliderHalfExtents.y,o.colliderHalfExtents.z};
    }
    return {std::max(0.01f,std::abs(o.scale.x)),std::max(0.01f,std::abs(o.scale.y)),
            std::max(0.01f,std::abs(o.scale.z))};
}
Vector3 up(const SceneObjectSpec& o) noexcept { return rotationOf(o).rotate({0,1,0}).normalized(); }
float radius(const SceneObjectSpec& o) noexcept {
    const float horizontal=std::max(std::abs(o.scale.x),std::abs(o.scale.z));
    const float scale=o.rigidBody.shape==CollisionShape::Sphere?
        std::max(horizontal,std::abs(o.scale.y)):horizontal;
    return o.rigidBody.colliderRadius*scale;
}
float segment(const SceneObjectSpec& o) noexcept {
    const float r=radius(o);
    return std::max(0.0f,std::max(o.rigidBody.colliderHeight*std::abs(o.scale.y),2.0f*r)*0.5f-r);
}
Vector3 basis(const SceneObjectSpec& o,int i) noexcept { return rotationOf(o).rotate(axis(i)).normalized(); }
float invMass(const SceneObjectSpec& o) noexcept {
    return plane(o)||o.rigidBody.shape==CollisionShape::TriangleMesh||
           o.rigidBody.type!=RigidBodyType::Dynamic?0.0f:1.0f/std::max(0.01f,o.rigidBody.mass);
}
Vector3 invInertia(const SceneObjectSpec& o,const Vector3& torque) noexcept {
    if(invMass(o)<=0)return {};
    const Vector3 h=half(o);const float m=o.rigidBody.mass;
    const Vector3 inertia{std::max(0.0001f,m*(h.y*h.y+h.z*h.z)/3.0f),
                          std::max(0.0001f,m*(h.x*h.x+h.z*h.z)/3.0f),
                          std::max(0.0001f,m*(h.x*h.x+h.y*h.y)/3.0f)};
    const Quaternion q=rotationOf(o),inv{-q.x,-q.y,-q.z,q.w};
    const Vector3 t=inv.rotate(torque);
    return q.rotate({t.x/inertia.x,t.y/inertia.y,t.z/inertia.z});
}
void integrateRotation(SceneObjectSpec& o,float dt) noexcept {
    if(invMass(o)>0)o.rotationDegrees+=o.rigidBody.angularVelocity*(dt*rad);
}
Vector3 support(const SceneObjectSpec& o,const Vector3& d) noexcept {
    const Vector3 n=d.normalized();
    if(o.rigidBody.shape==CollisionShape::Sphere)return o.position+n*radius(o);
    if(o.rigidBody.shape==CollisionShape::Capsule){
        const Vector3 u=up(o);
        return o.position+u*(Vector3::dot(u,n)>=0?segment(o):-segment(o))+n*radius(o);
    }
    const Vector3 h=half(o);Vector3 p=o.position;
    for(int i=0;i<3;++i){const Vector3 a=basis(o,i);const float e=i==0?h.x:(i==1?h.y:h.z);
        p+=a*(Vector3::dot(d,a)>=0?e:-e);}
    return p;
}
struct Aabb{Vector3 lo{},hi{};};
bool aabbOverlaps(const Aabb& a,const Aabb& b) noexcept {
    return a.lo.x<=b.hi.x&&a.hi.x>=b.lo.x&&a.lo.y<=b.hi.y&&a.hi.y>=b.lo.y&&
           a.lo.z<=b.hi.z&&a.hi.z>=b.lo.z;
}
Vector3 meshLocalToWorld(const SceneObjectSpec& mesh,const Vector3& p) noexcept {
    return mesh.position+rotationOf(mesh).rotate({p.x*mesh.scale.x,p.y*mesh.scale.y,p.z*mesh.scale.z});
}
Vector3 meshWorldToLocal(const SceneObjectSpec& mesh,const Vector3& p) noexcept {
    const Quaternion q=rotationOf(mesh),inverse{-q.x,-q.y,-q.z,q.w};
    const Vector3 v=inverse.rotate(p-mesh.position);
    return {v.x/std::max(0.0001f,std::abs(mesh.scale.x))*(mesh.scale.x<0?-1.0f:1.0f),
            v.y/std::max(0.0001f,std::abs(mesh.scale.y))*(mesh.scale.y<0?-1.0f:1.0f),
            v.z/std::max(0.0001f,std::abs(mesh.scale.z))*(mesh.scale.z<0?-1.0f:1.0f)};
}
Aabb transformedAabb(const SceneObjectSpec& object,const Aabb& local) noexcept {
    Aabb world{{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),std::numeric_limits<float>::max()},
               {-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()}};
    for(int mask=0;mask<8;++mask) {
        const Vector3 p{(mask&1)?local.hi.x:local.lo.x,(mask&2)?local.hi.y:local.lo.y,
                        (mask&4)?local.hi.z:local.lo.z};
        const Vector3 w=meshLocalToWorld(object,p);
        world.lo.x=std::min(world.lo.x,w.x);world.lo.y=std::min(world.lo.y,w.y);world.lo.z=std::min(world.lo.z,w.z);
        world.hi.x=std::max(world.hi.x,w.x);world.hi.y=std::max(world.hi.y,w.y);world.hi.z=std::max(world.hi.z,w.z);
    }
    return world;
}
Aabb worldAabbToMeshLocal(const SceneObjectSpec& mesh,const Aabb& world) noexcept {
    Aabb local{{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),std::numeric_limits<float>::max()},
               {-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()}};
    for(int mask=0;mask<8;++mask) {
        const Vector3 p{(mask&1)?world.hi.x:world.lo.x,(mask&2)?world.hi.y:world.lo.y,
                        (mask&4)?world.hi.z:world.lo.z};
        const Vector3 v=meshWorldToLocal(mesh,p);
        local.lo.x=std::min(local.lo.x,v.x);local.lo.y=std::min(local.lo.y,v.y);local.lo.z=std::min(local.lo.z,v.z);
        local.hi.x=std::max(local.hi.x,v.x);local.hi.y=std::max(local.hi.y,v.y);local.hi.z=std::max(local.hi.z,v.z);
    }
    return local;
}
Aabb bounds(const SceneObjectSpec& o) noexcept {
    if(o.rigidBody.shape==CollisionShape::TriangleMesh&&o.collisionMesh&&!o.collisionMesh->bvh.empty()) {
        const auto& root=o.collisionMesh->bvh.front();
        return transformedAabb(o,{root.minimum,root.maximum});
    }
    if(o.rigidBody.shape==CollisionShape::Sphere){const float r=radius(o);const Vector3 e{r,r,r};return{o.position-e,o.position+e};}
    if(o.rigidBody.shape==CollisionShape::Capsule){
        const Vector3 e=absolute(up(o))*segment(o)+Vector3{radius(o),radius(o),radius(o)};
        return{o.position-e,o.position+e};}
    const Vector3 h=half(o),e=absolute(basis(o,0))*h.x+absolute(basis(o,1))*h.y+absolute(basis(o,2))*h.z;
    return{o.position-e,o.position+e};
}
bool overlaps(const Aabb& a,const Aabb& b) noexcept {
    return a.lo.x<=b.hi.x&&a.hi.x>=b.lo.x&&a.lo.y<=b.hi.y&&a.hi.y>=b.lo.y&&
           a.lo.z<=b.hi.z&&a.hi.z>=b.lo.z;
}
struct Contact{Vector3 normal{},point{};float depth{0};};
bool sphereSphere(const SceneObjectSpec& a,const SceneObjectSpec& b,Contact& c) noexcept {
    const Vector3 d=b.position-a.position;const float sum=radius(a)+radius(b),d2=d.lengthSquared();
    if(d2>=sum*sum)return false;const float dist=std::sqrt(std::max(0.0f,d2));
    c.normal=dist>eps?d/dist:Vector3{0,1,0};c.depth=sum-dist;
    c.point=a.position+c.normal*(radius(a)-c.depth*0.5f);return true;
}
bool sphereBox(const SceneObjectSpec& s,const SceneObjectSpec& b,Contact& c) noexcept {
    const Quaternion q=rotationOf(b),inv{-q.x,-q.y,-q.z,q.w};
    const Vector3 local=inv.rotate(s.position-b.position),h=half(b),closest=clampPoint(local,h);
    Vector3 d=closest-local;const float r=radius(s),d2=d.lengthSquared();
    if(d2>=r*r)return false;const float dist=std::sqrt(std::max(0.0f,d2));
    if(dist<=eps){const Vector3 g{h.x-std::abs(local.x),h.y-std::abs(local.y),h.z-std::abs(local.z)};
        if(g.x<=g.y&&g.x<=g.z){d={local.x>=0?1.0f:-1.0f,0,0};c.depth=r+g.x;}
        else if(g.y<=g.z){d={0,local.y>=0?1.0f:-1.0f,0};c.depth=r+g.y;}
        else{d={0,0,local.z>=0?1.0f:-1.0f};c.depth=r+g.z;}}
    else c.depth=r-dist;
    c.normal=q.rotate(d.normalized());c.point=b.position+q.rotate(closest);return true;
}
bool boxBox(const SceneObjectSpec& a,const SceneObjectSpec& b,Contact& c) noexcept {
    const Vector3 ha=half(a),hb=half(b);
    const std::array<Vector3,3>A{{basis(a,0),basis(a,1),basis(a,2)}},B{{basis(b,0),basis(b,1),basis(b,2)}};
    const float ea[3]={ha.x,ha.y,ha.z},eb[3]={hb.x,hb.y,hb.z};
    float R[3][3]{},AR[3][3]{};
    for(int i=0;i<3;++i)for(int j=0;j<3;++j){R[i][j]=Vector3::dot(A[i],B[j]);AR[i][j]=std::abs(R[i][j])+1e-5f;}
    const Vector3 d=b.position-a.position;
    const float t[3]={Vector3::dot(d,A[0]),Vector3::dot(d,A[1]),Vector3::dot(d,A[2])};
    float best=std::numeric_limits<float>::max();Vector3 normal{};
    const auto test=[&](Vector3 n,float overlap){if(overlap<=0)return false;
        if(overlap<best){best=overlap;normal=Vector3::dot(d,n)>=0?n:-n;}return true;};
    for(int i=0;i<3;++i){float rb=0;for(int j=0;j<3;++j)rb+=eb[j]*AR[i][j];
        if(!test(A[i],ea[i]+rb-std::abs(t[i])))return false;}
    for(int j=0;j<3;++j){float ra=0;for(int i=0;i<3;++i)ra+=ea[i]*AR[i][j];
        const float p=std::abs(t[0]*R[0][j]+t[1]*R[1][j]+t[2]*R[2][j]);
        if(!test(B[j],ra+eb[j]-p))return false;}
    for(int i=0;i<3;++i)for(int j=0;j<3;++j){
        const int i1=(i+1)%3,i2=(i+2)%3,j1=(j+1)%3,j2=(j+2)%3;
        const float ra=ea[i1]*AR[i2][j]+ea[i2]*AR[i1][j],rb=eb[j1]*AR[i][j2]+eb[j2]*AR[i][j1];
        const float p=std::abs(t[i2]*R[i1][j]-t[i1]*R[i2][j]);const Vector3 n=Vector3::cross(A[i],B[j]);
        if(n.lengthSquared()>1e-8f&&!test(n.normalized(),ra+rb-p))return false;}
    c.normal=normal;c.depth=best;
    const float ra=Vector3::dot(support(a,normal)-a.position,normal);
    const float rb=Vector3::dot(support(b,-normal)-b.position,-normal);
    c.point=(a.position+b.position)*0.5f+normal*((ra-rb)*0.5f);
    return true;
}
void segmentClosest(const Vector3& p1,const Vector3& q1,const Vector3& p2,const Vector3& q2,
                    Vector3& c1,Vector3& c2) noexcept {
    const Vector3 d1=q1-p1,d2=q2-p2,r=p1-p2;const float a=Vector3::dot(d1,d1),e=Vector3::dot(d2,d2),f=Vector3::dot(d2,r);
    float s=0,t=0;
    if(a<=eps&&e<=eps){c1=p1;c2=p2;return;}
    if(a<=eps)t=std::clamp(f/e,0.0f,1.0f);
    else{const float cc=Vector3::dot(d1,r);
        if(e<=eps)s=std::clamp(-cc/a,0.0f,1.0f);
        else{const float b=Vector3::dot(d1,d2),den=a*e-b*b;
            if(std::abs(den)>eps)s=std::clamp((b*f-cc*e)/den,0.0f,1.0f);
            t=(b*s+f)/e;if(t<0){t=0;s=std::clamp(-cc/a,0.0f,1.0f);}
            else if(t>1){t=1;s=std::clamp((b-cc)/a,0.0f,1.0f);}}}
    c1=p1+d1*s;c2=p2+d2*t;
}
void capEnds(const SceneObjectSpec& o,Vector3& a,Vector3& b) noexcept {
    const Vector3 v=up(o)*segment(o);a=o.position-v;b=o.position+v;
}
bool capsuleCapsule(const SceneObjectSpec& a,const SceneObjectSpec& b,Contact& c) noexcept {
    Vector3 a0,a1,b0,b1,p,q;capEnds(a,a0,a1);capEnds(b,b0,b1);segmentClosest(a0,a1,b0,b1,p,q);
    const Vector3 d=q-p;const float sum=radius(a)+radius(b),d2=d.lengthSquared();if(d2>=sum*sum)return false;
    const float dist=std::sqrt(std::max(0.0f,d2));c.normal=dist>eps?d/dist:Vector3{0,1,0};
    c.depth=sum-dist;c.point=p+c.normal*(radius(a)-c.depth*0.5f);return true;
}
bool capsuleSphere(const SceneObjectSpec& cap,const SceneObjectSpec& sph,Contact& c) noexcept {
    Vector3 a,b;capEnds(cap,a,b);const Vector3 ab=b-a;const float den=ab.lengthSquared();
    const float t=den>eps?std::clamp(Vector3::dot(sph.position-a,ab)/den,0.0f,1.0f):0;
    const Vector3 p=a+ab*t,d=sph.position-p;const float sum=radius(cap)+radius(sph),d2=d.lengthSquared();
    if(d2>=sum*sum)return false;const float dist=std::sqrt(std::max(0.0f,d2));
    c.normal=dist>eps?d/dist:Vector3{0,1,0};c.depth=sum-dist;c.point=p+c.normal*(radius(cap)-c.depth*0.5f);return true;
}
bool capsuleBox(const SceneObjectSpec& cap,const SceneObjectSpec& box,Contact& c) noexcept {
    Vector3 a,b;capEnds(cap,a,b);const Quaternion q=rotationOf(box),inv{-q.x,-q.y,-q.z,q.w};
    const Vector3 la=inv.rotate(a-box.position),lb=inv.rotate(b-box.position),h=half(box);
    const auto nearest=[&](float t){const Vector3 p=la+(lb-la)*t;return std::pair<Vector3,Vector3>{p,clampPoint(p,h)};};
    float lo=0,hi=1;for(int i=0;i<26;++i){const float m1=(2*lo+hi)/3,m2=(lo+2*hi)/3;
        const auto p=nearest(m1),r=nearest(m2);
        if((p.first-p.second).lengthSquared()<(r.first-r.second).lengthSquared())hi=m2;else lo=m1;}
    const auto pair=nearest((lo+hi)*0.5f);Vector3 d=pair.second-pair.first;
    const float r=radius(cap),d2=d.lengthSquared();if(d2>=r*r)return false;const float dist=std::sqrt(std::max(0.0f,d2));
    if(dist<=eps){const Vector3 g{h.x-std::abs(pair.first.x),h.y-std::abs(pair.first.y),h.z-std::abs(pair.first.z)};
        if(g.x<=g.y&&g.x<=g.z){d={pair.first.x>=0?1.0f:-1.0f,0,0};c.depth=r+g.x;}
        else if(g.y<=g.z){d={0,pair.first.y>=0?1.0f:-1.0f,0};c.depth=r+g.y;}
        else{d={0,0,pair.first.z>=0?1.0f:-1.0f};c.depth=r+g.z;}}
    else c.depth=r-dist;
    c.normal=q.rotate(d.normalized());c.point=box.position+q.rotate(pair.second);return true;
}
float planeSupport(const SceneObjectSpec& o,const Vector3& n) noexcept {
    if(o.rigidBody.shape==CollisionShape::Sphere)return radius(o);
    if(o.rigidBody.shape==CollisionShape::Capsule)return radius(o)+segment(o)*std::abs(Vector3::dot(up(o),n));
    const Vector3 h=half(o);return std::abs(Vector3::dot(basis(o,0),n))*h.x+
        std::abs(Vector3::dot(basis(o,1),n))*h.y+std::abs(Vector3::dot(basis(o,2),n))*h.z;
}
bool shapePlane(const SceneObjectSpec& s,const SceneObjectSpec& p,Contact& c) noexcept {
    const Vector3 n=rotationOf(p).rotate({0,1,0}).normalized();
    const float d=Vector3::dot(s.position-p.position,n)-planeSupport(s,n);if(d>=0)return false;
    c.normal=-n;c.depth=-d;c.point=s.position-n*planeSupport(s,n);return true;
}
bool triangleAabb(const CollisionMeshData& mesh,std::uint32_t triangle,Aabb& out) noexcept {
    const std::size_t offset=static_cast<std::size_t>(triangle)*3U;
    if(offset+2U>=mesh.indices.size())return false;
    const Vector3 a=mesh.vertices[mesh.indices[offset]],b=mesh.vertices[mesh.indices[offset+1U]],
                  c=mesh.vertices[mesh.indices[offset+2U]];
    out.lo={std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y}),std::min({a.z,b.z,c.z})};
    out.hi={std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y}),std::max({a.z,b.z,c.z})};
    return true;
}
Vector3 closestPointTriangle(const Vector3& p,const Vector3& a,const Vector3& b,const Vector3& c) noexcept {
    const Vector3 ab=b-a,ac=c-a,ap=p-a;
    const float d1=Vector3::dot(ab,ap),d2=Vector3::dot(ac,ap);
    if(d1<=0.0f&&d2<=0.0f)return a;
    const Vector3 bp=p-b;const float d3=Vector3::dot(ab,bp),d4=Vector3::dot(ac,bp);
    if(d3>=0.0f&&d4<=d3)return b;
    const float vc=d1*d4-d3*d2;
    if(vc<=0.0f&&d1>=0.0f&&d3<=0.0f)return a+ab*(d1/(d1-d3));
    const Vector3 cp=p-c;const float d5=Vector3::dot(ab,cp),d6=Vector3::dot(ac,cp);
    if(d6>=0.0f&&d5<=d6)return c;
    const float vb=d5*d2-d1*d6;
    if(vb<=0.0f&&d2>=0.0f&&d6<=0.0f)return a+ac*(d2/(d2-d6));
    const float va=d3*d6-d5*d4;
    if(va<=0.0f&&(d4-d3)>=0.0f&&(d5-d6)>=0.0f)
        return b+(c-b)*((d4-d3)/((d4-d3)+(d5-d6)));
    const float denom=1.0f/std::max(1.0e-12f,va+vb+vc);
    return a+ab*(vb*denom)+ac*(vc*denom);
}
void queryTriangleBvh(const CollisionMeshData& mesh,const Aabb& query,std::vector<std::uint32_t>& result) {
    result.clear();
    if(mesh.bvh.empty())return;
    std::vector<std::uint32_t> stack{0U};
    while(!stack.empty()) {
        const std::uint32_t index=stack.back();stack.pop_back();
        if(index>=mesh.bvh.size())continue;
        const CollisionBvhNode& node=mesh.bvh[index];
        if(!aabbOverlaps({node.minimum,node.maximum},query))continue;
        if(node.triangleCount>0U) {
            for(std::uint32_t i=0;i<node.triangleCount;++i) {
                const std::size_t at=static_cast<std::size_t>(node.firstTriangle)+i;
                if(at<mesh.triangleOrder.size())result.push_back(mesh.triangleOrder[at]);
            }
        } else {
            stack.push_back(node.left);stack.push_back(node.right);
        }
    }
}
bool closestSegmentTriangle(const Vector3& p0,const Vector3& p1,const Vector3& a,const Vector3& b,const Vector3& c,
                            Vector3& onSegment,Vector3& onTriangle) noexcept {
    float best=std::numeric_limits<float>::max();
    const auto test=[&](const Vector3& s,const Vector3& t) {
        const float d=(s-t).lengthSquared();
        if(d<best){best=d;onSegment=s;onTriangle=t;}
    };
    const Vector3 direction=p1-p0,normal=Vector3::cross(b-a,c-a);
    const float normalLength=normal.length();
    if(normalLength>eps) {
        const Vector3 n=normal/normalLength;
        const float denominator=Vector3::dot(direction,n);
        if(std::abs(denominator)>eps) {
            const float t=Vector3::dot(a-p0,n)/denominator;
            if(t>=0.0f&&t<=1.0f) {
                const Vector3 p=p0+direction*t;
                const Vector3 q=closestPointTriangle(p,a,b,c);
                if((p-q).lengthSquared()<1.0e-8f){onSegment=p;onTriangle=q;return true;}
            }
        }
    }
    test(p0,closestPointTriangle(p0,a,b,c));
    test(p1,closestPointTriangle(p1,a,b,c));
    Vector3 s,t;
    segmentClosest(p0,p1,a,b,s,t);test(s,t);
    segmentClosest(p0,p1,b,c,s,t);test(s,t);
    segmentClosest(p0,p1,c,a,s,t);test(s,t);
    return best<std::numeric_limits<float>::max();
}
bool boxTriangle(const SceneObjectSpec& box,const Vector3& aWorld,const Vector3& bWorld,
                 const Vector3& cWorld,Contact& contactOut) noexcept {
    const Quaternion q=rotationOf(box),inverse{-q.x,-q.y,-q.z,q.w};
    const Vector3 a=inverse.rotate(aWorld-box.position),b=inverse.rotate(bWorld-box.position),
                  c=inverse.rotate(cWorld-box.position),h=half(box);
    const std::array<Vector3,3> edges{{b-a,c-b,a-c}};
    const std::array<Vector3,3> boxAxes{{{1,0,0},{0,1,0},{0,0,1}}};
    std::array<Vector3,13> axes{};std::size_t count=0;
    axes[count++]={1,0,0};axes[count++]={0,1,0};axes[count++]={0,0,1};
    axes[count++]=Vector3::cross(edges[0],edges[1]);
    for(const auto& e:edges)for(const auto& axisValue:boxAxes)
        axes[count++]=Vector3::cross(e,axisValue);
    float best=std::numeric_limits<float>::max();Vector3 bestAxis{};
    const Vector3 centroid=(a+b+c)/3.0f;
    for(const Vector3& raw:axes) {
        const float length=raw.length();if(length<1.0e-6f)continue;
        Vector3 axisValue=raw/length;
        const float radiusBox=h.x*std::abs(axisValue.x)+h.y*std::abs(axisValue.y)+h.z*std::abs(axisValue.z);
        const float pa=Vector3::dot(a,axisValue),pb=Vector3::dot(b,axisValue),pc=Vector3::dot(c,axisValue);
        const float triangleMin=std::min({pa,pb,pc}),triangleMax=std::max({pa,pb,pc});
        const float overlap=std::min(radiusBox-triangleMin,triangleMax+radiusBox);
        if(overlap<=0.0f)return false;
        if(overlap<best) {
            best=overlap;
            if(Vector3::dot(centroid,axisValue)<0.0f)axisValue=-axisValue;
            bestAxis=axisValue;
        }
    }
    contactOut.normal=q.rotate(bestAxis).normalized();
    contactOut.depth=best;
    contactOut.point=closestPointTriangle({},a,b,c);
    contactOut.point=box.position+q.rotate(contactOut.point);
    return true;
}
bool shapeTriangleContact(const SceneObjectSpec& shape,const Vector3& a,const Vector3& b,
                          const Vector3& c,Contact& result) noexcept {
    if(shape.rigidBody.shape==CollisionShape::Box) return boxTriangle(shape,a,b,c,result);
    Vector3 s0=shape.position,s1=shape.position;
    if(shape.rigidBody.shape==CollisionShape::Capsule)capEnds(shape,s0,s1);
    Vector3 onShape,onTriangle;
    if(!closestSegmentTriangle(s0,s1,a,b,c,onShape,onTriangle))return false;
    const Vector3 difference=onTriangle-onShape;
    const float distanceSquared=difference.lengthSquared();
    const float r=shape.rigidBody.shape==CollisionShape::Sphere||shape.rigidBody.shape==CollisionShape::Capsule?
        radius(shape):std::max({std::abs(shape.scale.x),std::abs(shape.scale.y),std::abs(shape.scale.z)})*0.5f;
    if(distanceSquared>=r*r)return false;
    const float distance=std::sqrt(std::max(0.0f,distanceSquared));
    Vector3 normal;
    if(distance>eps)normal=difference/distance;
    else {
        normal=Vector3::cross(b-a,c-a).normalized();
        if(Vector3::dot((a+b+c)/3.0f-shape.position,normal)<0.0f)normal=-normal;
    }
    result.normal=normal;
    result.depth=r-distance;
    result.point=onTriangle;
    return true;
}
bool triangleMeshContact(const SceneObjectSpec& shape,const SceneObjectSpec& meshObject,Contact& result) noexcept {
    if(!meshObject.collisionMesh||meshObject.collisionMesh->bvh.empty()||
       shape.rigidBody.shape==CollisionShape::TriangleMesh)return false;
    const Aabb worldQuery=bounds(shape);
    const Aabb localQuery=worldAabbToMeshLocal(meshObject,worldQuery);
    std::vector<std::uint32_t> candidates;
    queryTriangleBvh(*meshObject.collisionMesh,localQuery,candidates);
    bool found=false;float deepest=0.0f;
    const auto& mesh=*meshObject.collisionMesh;
    for(std::uint32_t triangle:candidates) {
        const std::size_t offset=static_cast<std::size_t>(triangle)*3U;
        if(offset+2U>=mesh.indices.size())continue;
        const Vector3 a=meshLocalToWorld(meshObject,mesh.vertices[mesh.indices[offset]]);
        const Vector3 b=meshLocalToWorld(meshObject,mesh.vertices[mesh.indices[offset+1U]]);
        const Vector3 c=meshLocalToWorld(meshObject,mesh.vertices[mesh.indices[offset+2U]]);
        Contact contactValue;
        if(shapeTriangleContact(shape,a,b,c,contactValue)&&contactValue.depth>deepest) {
            result=contactValue;deepest=contactValue.depth;found=true;
        }
    }
    return found;
}
bool contact(const SceneObjectSpec& a,const SceneObjectSpec& b,Contact& c) noexcept {
    const bool aMesh=a.rigidBody.shape==CollisionShape::TriangleMesh;
    const bool bMesh=b.rigidBody.shape==CollisionShape::TriangleMesh;
    if(aMesh&&bMesh)return false;
    if(bMesh)return triangleMeshContact(a,b,c);
    if(aMesh){if(!triangleMeshContact(b,a,c))return false;c.normal=-c.normal;return true;}
    const bool ap=plane(a),bp=plane(b);if(ap&&bp)return false;
    if(bp)return shapePlane(a,b,c);
    if(ap){Contact r;if(!shapePlane(b,a,r))return false;c.normal=-r.normal;c.depth=r.depth;c.point=r.point;return true;}
    const auto x=a.rigidBody.shape,y=b.rigidBody.shape;
    if(x==CollisionShape::Sphere&&y==CollisionShape::Sphere)return sphereSphere(a,b,c);
    if(x==CollisionShape::Sphere&&y==CollisionShape::Box)return sphereBox(a,b,c);
    if(x==CollisionShape::Box&&y==CollisionShape::Sphere){if(!sphereBox(b,a,c))return false;c.normal=-c.normal;return true;}
    if(x==CollisionShape::Capsule&&y==CollisionShape::Capsule)return capsuleCapsule(a,b,c);
    if(x==CollisionShape::Capsule&&y==CollisionShape::Sphere)return capsuleSphere(a,b,c);
    if(x==CollisionShape::Sphere&&y==CollisionShape::Capsule){if(!capsuleSphere(b,a,c))return false;c.normal=-c.normal;return true;}
    if(x==CollisionShape::Capsule&&y==CollisionShape::Box)return capsuleBox(a,b,c);
    if(x==CollisionShape::Box&&y==CollisionShape::Capsule){if(!capsuleBox(b,a,c))return false;c.normal=-c.normal;return true;}
    return boxBox(a,b,c);
}
Vector3 atPointVelocity(const SceneObjectSpec& o,const Vector3& p,const Vector3& v) noexcept {
    return v+Vector3::cross(o.rigidBody.angularVelocity,p-o.position);
}
void impulse(SceneObjectSpec& o,Vector3& v,const Vector3& j,const Vector3& r) noexcept {
    if(invMass(o)<=0)return;v+=j*invMass(o);o.rigidBody.angularVelocity+=invInertia(o,Vector3::cross(r,j));
}
void resolve(SceneObjectSpec& a,SceneObjectSpec& b,Vector3& va,Vector3& vb,const Contact& c) noexcept {
    const float ia=invMass(a),ib=invMass(b),sum=ia+ib;if(sum<=0)return;
    const Vector3 ra=c.point-a.position,rb=c.point-b.position;
    const Vector3 rel=atPointVelocity(b,c.point,vb)-atPointVelocity(a,c.point,va);
    const float vn=Vector3::dot(rel,c.normal);
    const Vector3 raN=Vector3::cross(ra,c.normal),rbN=Vector3::cross(rb,c.normal);
    const float angular=Vector3::dot(c.normal,Vector3::cross(invInertia(a,raN),ra))+
                        Vector3::dot(c.normal,Vector3::cross(invInertia(b,rbN),rb));
    const float denom=sum+angular;float jn=0;
    if(vn<0&&denom>eps){
        const bool vehicleImpact=a.vehicleEnabled||b.vehicleEnabled;
        const float e=vehicleImpact
            ?std::clamp(std::max(a.rigidBody.restitution,b.rigidBody.restitution),0.0f,0.08f)
            :std::min(std::clamp(a.rigidBody.restitution,0.0f,1.0f),
                      std::clamp(b.rigidBody.restitution,0.0f,1.0f));
        jn=-(1+e)*vn/denom;const Vector3 j=c.normal*jn;impulse(a,va,-j,ra);impulse(b,vb,j,rb);
        const Vector3 after=atPointVelocity(b,c.point,vb)-atPointVelocity(a,c.point,va);
        Vector3 tangent=after-c.normal*Vector3::dot(after,c.normal);const float tl=tangent.length();
        if(tl>eps){tangent=tangent/tl;const Vector3 rat=Vector3::cross(ra,tangent),rbt=Vector3::cross(rb,tangent);
            const float dt=sum+Vector3::dot(tangent,Vector3::cross(invInertia(a,rat),ra))+
                           Vector3::dot(tangent,Vector3::cross(invInertia(b,rbt),rb));
            if(dt>eps){float jt=-Vector3::dot(after,tangent)/dt;
                const float mu=std::sqrt(std::clamp(a.rigidBody.friction,0.0f,2.0f)*std::clamp(b.rigidBody.friction,0.0f,2.0f));
                jt=std::clamp(jt,-jn*mu,jn*mu);const Vector3 jf=tangent*jt;
                impulse(a,va,-jf,ra);impulse(b,vb,jf,rb);}}
    }
    const bool vehicleContact=a.vehicleEnabled||b.vehicleEnabled;
    const float correction=vehicleContact
        ?std::min(std::max(0.0f,c.depth-0.008f)*0.72f,0.18f)/sum
        :c.depth/sum;
    a.position-=c.normal*(correction*ia);b.position+=c.normal*(correction*ib);
}
float bodySweepRadius(const SceneObjectSpec& body) noexcept {
    if(body.rigidBody.shape==CollisionShape::Sphere)return radius(body);
    if(body.rigidBody.shape==CollisionShape::Capsule)return radius(body)+segment(body);
    return half(body).length();
}
bool sweepSphereSphere(const Vector3& start,const Vector3& delta,float movingRadius,
                       const SceneObjectSpec& target,float& toi,Vector3& outward) noexcept {
    const float sum=movingRadius+radius(target);
    const Vector3 offset=start-target.position;
    const float a=Vector3::dot(delta,delta),b=Vector3::dot(offset,delta);
    const float c=Vector3::dot(offset,offset)-sum*sum;
    if(c<=0.0f||a<1.0e-10f)return false;
    const float discriminant=b*b-a*c;
    if(discriminant<0.0f)return false;
    const float t=(-b-std::sqrt(discriminant))/a;
    if(t<0.0f||t>1.0f)return false;
    toi=t;outward=(start+delta*t-target.position).normalized();
    return outward.lengthSquared()>0.5f;
}
bool sweepSphereBox(const Vector3& start,const Vector3& delta,float movingRadius,
                    const SceneObjectSpec& target,float& toi,Vector3& outward) noexcept {
    const Quaternion q=rotationOf(target),inverse{-q.x,-q.y,-q.z,q.w};
    const Vector3 localStart=inverse.rotate(start-target.position),localDelta=inverse.rotate(delta);
    const Vector3 h=half(target)+Vector3{movingRadius,movingRadius,movingRadius};
    float enter=0.0f,leave=1.0f;Vector3 hitNormal{};
    const float origins[3]={localStart.x,localStart.y,localStart.z};
    const float directions[3]={localDelta.x,localDelta.y,localDelta.z};
    const float extents[3]={h.x,h.y,h.z};
    for(int axisIndex=0;axisIndex<3;++axisIndex) {
        const float origin=origins[axisIndex],direction=directions[axisIndex],extent=extents[axisIndex];
        if(std::abs(direction)<1.0e-8f) {
            if(origin<-extent||origin>extent)return false;
            continue;
        }
        float nearValue=(-extent-origin)/direction,farValue=(extent-origin)/direction;
        Vector3 nearNormal=axis(axisIndex)*(direction>0.0f?-1.0f:1.0f);
        if(nearValue>farValue)std::swap(nearValue,farValue);
        if(nearValue>enter){enter=nearValue;hitNormal=nearNormal;}
        leave=std::min(leave,farValue);
        if(enter>leave)return false;
    }
    if(enter<0.0f||enter>1.0f||hitNormal.lengthSquared()<0.5f)return false;
    toi=enter;outward=q.rotate(hitNormal).normalized();
    return true;
}
bool sweepSpherePlane(const Vector3& start,const Vector3& delta,float movingRadius,
                      const SceneObjectSpec& target,float& toi,Vector3& outward) noexcept {
    const Vector3 n=rotationOf(target).rotate({0,1,0}).normalized();
    const float initial=Vector3::dot(start-target.position,n);
    const float travel=Vector3::dot(delta,n);
    const float sign=initial>=0.0f?1.0f:-1.0f;
    const float distance=initial*sign-movingRadius;
    if(distance<=0.0f||travel*sign>=-1.0e-8f)return false;
    const float t=distance/(-travel*sign);
    if(t<0.0f||t>1.0f)return false;
    toi=t;outward=n*sign;
    return true;
}
bool sweepSphereTriangle(const Vector3& start,const Vector3& delta,float movingRadius,
                         const Vector3& a,const Vector3& b,const Vector3& c,
                         float& toi,Vector3& outward) noexcept {
    float t=0.0f;
    const Vector3 triangleNormal=Vector3::cross(b-a,c-a).normalized();
    for(int iteration=0;iteration<24;++iteration) {
        const Vector3 centre=start+delta*t;
        const Vector3 closest=closestPointTriangle(centre,a,b,c);
        const Vector3 separation=centre-closest;
        const float distance=separation.length();
        if(distance<=movingRadius+0.0005f) {
            outward=distance>eps?separation/distance:triangleNormal;
            if(Vector3::dot(delta,outward)>0.0f)outward=-outward;
            toi=t;
            return true;
        }
        if(distance<eps)return false;
        const Vector3 direction=separation/distance;
        const float closing=-Vector3::dot(delta,direction);
        if(closing<=1.0e-7f)return false;
        const float advance=(distance-movingRadius)/closing;
        if(!std::isfinite(advance)||advance<=1.0e-7f)return false;
        t+=advance;
        if(t>1.0f)return false;
    }
    return false;
}
bool sweepSphereMesh(const Vector3& start,const Vector3& delta,float movingRadius,
                     const SceneObjectSpec& target,float& toi,Vector3& outward) {
    if(!target.collisionMesh||target.collisionMesh->bvh.empty())return false;
    const Vector3 end=start+delta;
    const Vector3 r{movingRadius,movingRadius,movingRadius};
    const Aabb swept{{std::min(start.x,end.x)-r.x,std::min(start.y,end.y)-r.y,std::min(start.z,end.z)-r.z},
                     {std::max(start.x,end.x)+r.x,std::max(start.y,end.y)+r.y,std::max(start.z,end.z)+r.z}};
    const Aabb localQuery=worldAabbToMeshLocal(target,swept);
    std::vector<std::uint32_t> candidates;
    queryTriangleBvh(*target.collisionMesh,localQuery,candidates);
    bool found=false;float earliest=1.0f;Vector3 bestNormal{};
    const auto& mesh=*target.collisionMesh;
    for(std::uint32_t triangle:candidates) {
        const std::size_t offset=static_cast<std::size_t>(triangle)*3U;
        if(offset+2U>=mesh.indices.size())continue;
        const Vector3 a=meshLocalToWorld(target,mesh.vertices[mesh.indices[offset]]);
        const Vector3 b=meshLocalToWorld(target,mesh.vertices[mesh.indices[offset+1U]]);
        const Vector3 c=meshLocalToWorld(target,mesh.vertices[mesh.indices[offset+2U]]);
        float candidate=1.0f;Vector3 normal{};
        if(sweepSphereTriangle(start,delta,movingRadius,a,b,c,candidate,normal)&&candidate<earliest) {
            earliest=candidate;bestNormal=normal;found=true;
        }
    }
    if(found){toi=earliest;outward=bestNormal;}
    return found;
}
bool sweepAgainstStatic(const Vector3& start,const Vector3& delta,float movingRadius,
                        const SceneObjectSpec& target,float& toi,Vector3& outward) {
    if(plane(target))return sweepSpherePlane(start,delta,movingRadius,target,toi,outward);
    if(target.rigidBody.shape==CollisionShape::TriangleMesh)
        return sweepSphereMesh(start,delta,movingRadius,target,toi,outward);
    if(target.rigidBody.shape==CollisionShape::Sphere)
        return sweepSphereSphere(start,delta,movingRadius,target,toi,outward);
    if(target.rigidBody.shape==CollisionShape::Capsule) {
        SceneObjectSpec expanded=target;
        expanded.rigidBody.shape=CollisionShape::Sphere;
        expanded.rigidBody.colliderRadius=radius(target)+segment(target);
        expanded.scale={1,1,1};
        return sweepSphereSphere(start,delta,movingRadius,expanded,toi,outward);
    }
    return sweepSphereBox(start,delta,movingRadius,target,toi,outward);
}
void continuousCollisionMove(SceneDocument& scene,SceneObjectSpec& moving,const Vector3& start,
                             const Vector3& end,Vector3& velocity) {
    if(!moving.collisionEnabled||!moving.rigidBody.continuousCollision||invMass(moving)<=0.0f)return;
    const Vector3 delta=end-start;
    const Vector3 extents=half(moving);
    // Sweep five compact spheres placed at chassis corners and centre.
    const float sweepRadius=moving.vehicleEnabled
        ?std::max(extents.x*0.72f,extents.y+0.10f)
        :bodySweepRadius(moving);
    const float travel=delta.length();
    const float threshold=std::max(moving.rigidBody.ccdMotionThreshold,
                                   sweepRadius*(moving.vehicleEnabled?0.10f:0.30f));
    if(travel<threshold||sweepRadius<=0.0f)return;
    const Quaternion orientation=rotationOf(moving);
    const float probeX=extents.x*0.28f,probeZ=extents.z*0.60f;
    const std::array<Vector3,5> localProbes={{
        {-probeX,0.0f,-probeZ},{probeX,0.0f,-probeZ},
        {-probeX,0.0f,probeZ},{probeX,0.0f,probeZ},{0.0f,0.0f,0.0f}}};
    const int probeCount=moving.vehicleEnabled?5:1;
    float earliest=1.0f;Vector3 hitOutward{},hitProbeStart{};
    SceneObjectSpec* hitObject=nullptr;
    for(int probeIndex=0;probeIndex<probeCount;++probeIndex) {
        const Vector3 probeStart=start+orientation.rotate(
            moving.vehicleEnabled?localProbes[static_cast<std::size_t>(probeIndex)]:Vector3{});
        for(auto& target:scene.objects) {
            if(target.id==moving.id||!target.collisionEnabled||invMass(target)>0.0f)continue;
            if(moving.vehicleEnabled&&target.rigidBody.type==RigidBodyType::Static&&
               target.rigidBody.shape==CollisionShape::Box) {
                const Vector3 roadHalf=half(target);
                if(roadHalf.y<=0.34f&&up(target).y>=0.20f)continue;
            }
            float toi=1.0f;Vector3 outward{};
            if(sweepAgainstStatic(probeStart,delta,sweepRadius,target,toi,outward)&&toi<earliest) {
                earliest=toi;hitOutward=outward;hitObject=&target;hitProbeStart=probeStart;
            }
        }
    }
    if(!hitObject)return;
    const float safeTime=std::max(0.0f,earliest-0.0005f/std::max(travel,0.0005f));
    moving.position=start+delta*safeTime;
    Contact impact;impact.normal=-hitOutward;
    impact.point=hitProbeStart+delta*earliest-hitOutward*sweepRadius;impact.depth=0.0f;
    Vector3 targetVelocity=hitObject->rigidBody.type==RigidBodyType::Kinematic?
        hitObject->movePerSecond:Vector3{};
    resolve(moving,*hitObject,velocity,targetVelocity,impact);
}
bool controllerBlocked(const SceneDocument& scene,const SceneObjectSpec& player,const Vector3& p,
                       float r,float h) noexcept {
    SceneObjectSpec probe=player;probe.position=p;probe.rigidBody.shape=CollisionShape::Capsule;
    probe.rigidBody.colliderRadius=r;probe.rigidBody.colliderHeight=h;
    for(const auto& o:scene.objects){if(o.id==player.id||!o.collisionEnabled||o.rigidBody.type==RigidBodyType::Dynamic)continue;
        Contact c;if(contact(probe,o,c)&&c.depth>0.002f)return true;}
    return false;
}
bool pointInsideTriangle(const Vector3& p,const Vector3& a,const Vector3& b,const Vector3& c) noexcept {
    const Vector3 v0=b-a,v1=c-a,v2=p-a;
    const float d00=Vector3::dot(v0,v0),d01=Vector3::dot(v0,v1),d11=Vector3::dot(v1,v1);
    const float d20=Vector3::dot(v2,v0),d21=Vector3::dot(v2,v1);
    const float denominator=d00*d11-d01*d01;
    if(std::abs(denominator)<1.0e-9f)return false;
    const float v=(d11*d20-d01*d21)/denominator;
    const float w=(d00*d21-d01*d20)/denominator;
    return v>=-1.0e-4f&&w>=-1.0e-4f&&v+w<=1.0001f;
}
bool floorSupport(const SceneDocument& scene,const SceneObjectSpec& player,Vector3& p,float groundY,
                  float halfHeight,float snap,float slopeCos) noexcept {
    bool found=p.y-halfHeight<=groundY+snap;float best=found?groundY:-std::numeric_limits<float>::max();
    for(const auto& o:scene.objects){if(o.id==player.id||!o.collisionEnabled||o.rigidBody.type==RigidBodyType::Dynamic)continue;
        float candidate=0;bool valid=false;
        if(plane(o)){const Vector3 n=rotationOf(o).rotate({0,1,0}).normalized();if(n.y<slopeCos)continue;
            const float d=Vector3::dot(p-o.position,n)-halfHeight*n.y;
            if(d<=snap&&d>=-snap){candidate=p.y-d/std::max(n.y,0.1f);valid=true;}}
        else if(o.rigidBody.shape==CollisionShape::Box){const Vector3 h=half(o);candidate=o.position.y+h.y;
            valid=std::abs(p.x-o.position.x)<=h.x+0.02f&&std::abs(p.z-o.position.z)<=h.z+0.02f&&
                  candidate<=p.y-halfHeight+snap&&candidate>=best;}
        else if(o.rigidBody.shape==CollisionShape::TriangleMesh&&o.collisionMesh&&!o.collisionMesh->bvh.empty()) {
            const float r=std::max(0.1f,player.rigidBody.colliderRadius);
            const Aabb worldQuery{{p.x-r,p.y-halfHeight-snap-r,p.z-r},
                                  {p.x+r,p.y-halfHeight+snap+r,p.z+r}};
            const Aabb localQuery=worldAabbToMeshLocal(o,worldQuery);
            std::vector<std::uint32_t> candidates;
            queryTriangleBvh(*o.collisionMesh,localQuery,candidates);
            for(std::uint32_t triangle:candidates) {
                const std::size_t at=static_cast<std::size_t>(triangle)*3U;
                if(at+2U>=o.collisionMesh->indices.size())continue;
                const auto& data=*o.collisionMesh;
                const Vector3 a=meshLocalToWorld(o,data.vertices[data.indices[at]]);
                const Vector3 b=meshLocalToWorld(o,data.vertices[data.indices[at+1U]]);
                const Vector3 c=meshLocalToWorld(o,data.vertices[data.indices[at+2U]]);
                Vector3 n=Vector3::cross(b-a,c-a).normalized();
                if(n.y<0.0f)n=-n;
                if(n.y<slopeCos||std::abs(n.y)<1.0e-5f)continue;
                const float y=a.y-(n.x*(p.x-a.x)+n.z*(p.z-a.z))/n.y;
                const Vector3 point{p.x,y,p.z};
                if(!pointInsideTriangle(point,a,b,c))continue;
                if(y<=p.y-halfHeight+snap&&y>=best&&y>=p.y-halfHeight-snap) {
                    candidate=valid?std::max(candidate,y):y;valid=true;
                }
            }
        }
        if(valid&&candidate>=best&&candidate<=p.y+snap){best=candidate;found=true;}}
    if(found)p.y=best+halfHeight;return found;
}
std::uint32_t buildTriangleBvh(CollisionMeshData& mesh,std::uint32_t first,std::uint32_t count) {
    const std::uint32_t nodeIndex=static_cast<std::uint32_t>(mesh.bvh.size());
    mesh.bvh.emplace_back();
    Aabb boundsValue{{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),std::numeric_limits<float>::max()},
                     {-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()}};
    Aabb centroids=boundsValue;
    for(std::uint32_t i=0;i<count;++i) {
        Aabb triangle{};
        if(!triangleAabb(mesh,mesh.triangleOrder[first+i],triangle))continue;
        boundsValue.lo.x=std::min(boundsValue.lo.x,triangle.lo.x);
        boundsValue.lo.y=std::min(boundsValue.lo.y,triangle.lo.y);
        boundsValue.lo.z=std::min(boundsValue.lo.z,triangle.lo.z);
        boundsValue.hi.x=std::max(boundsValue.hi.x,triangle.hi.x);
        boundsValue.hi.y=std::max(boundsValue.hi.y,triangle.hi.y);
        boundsValue.hi.z=std::max(boundsValue.hi.z,triangle.hi.z);
        const Vector3 centre=(triangle.lo+triangle.hi)*0.5f;
        centroids.lo.x=std::min(centroids.lo.x,centre.x);centroids.lo.y=std::min(centroids.lo.y,centre.y);
        centroids.lo.z=std::min(centroids.lo.z,centre.z);centroids.hi.x=std::max(centroids.hi.x,centre.x);
        centroids.hi.y=std::max(centroids.hi.y,centre.y);centroids.hi.z=std::max(centroids.hi.z,centre.z);
    }
    CollisionBvhNode node;
    node.minimum=boundsValue.lo;node.maximum=boundsValue.hi;
    if(count<=8U) {
        node.firstTriangle=first;node.triangleCount=count;
        mesh.bvh[nodeIndex]=node;
        return nodeIndex;
    }
    const Vector3 span=centroids.hi-centroids.lo;
    const int axisIndex=span.x>=span.y&&span.x>=span.z?0:(span.y>=span.z?1:2);
    const std::uint32_t middle=first+count/2U;
    const auto coordinate=[&](std::uint32_t triangle) {
        Aabb tri{};triangleAabb(mesh,triangle,tri);
        const Vector3 centre=(tri.lo+tri.hi)*0.5f;
        return axisIndex==0?centre.x:(axisIndex==1?centre.y:centre.z);
    };
    std::nth_element(mesh.triangleOrder.begin()+first,mesh.triangleOrder.begin()+middle,
                     mesh.triangleOrder.begin()+first+count,
                     [&](std::uint32_t a,std::uint32_t b){return coordinate(a)<coordinate(b);});
    const std::uint32_t left=buildTriangleBvh(mesh,first,middle-first);
    const std::uint32_t right=buildTriangleBvh(mesh,middle,first+count-middle);
    node.left=left;node.right=right;
    mesh.bvh[nodeIndex]=node;
    return nodeIndex;
}
struct Entry{std::size_t index;Aabb box;};
} // namespace

std::shared_ptr<const CollisionMeshData> PhysicsWorld::buildTriangleMesh(const Mesh& mesh) {
    if(!mesh.valid()||mesh.indices.size()<3U||mesh.vertices.size()>1000000U||
       mesh.indices.size()/3U>300000U)return {};
    auto data=std::make_shared<CollisionMeshData>();
    data->vertices.reserve(mesh.vertices.size());
    for(const Vertex& vertex:mesh.vertices) {
        if(!std::isfinite(vertex.position.x)||!std::isfinite(vertex.position.y)||!std::isfinite(vertex.position.z))return {};
        data->vertices.push_back(vertex.position);
    }
    const std::size_t triangleIndexCount=mesh.indices.size()-mesh.indices.size()%3U;
    data->indices.assign(mesh.indices.begin(),mesh.indices.begin()+static_cast<std::ptrdiff_t>(triangleIndexCount));
    for(std::uint32_t index:data->indices)if(index>=data->vertices.size())return {};
    const std::uint32_t triangleCount=static_cast<std::uint32_t>(data->indices.size()/3U);
    if(triangleCount==0U)return {};
    data->triangleOrder.resize(triangleCount);
    std::iota(data->triangleOrder.begin(),data->triangleOrder.end(),0U);
    data->bvh.reserve(static_cast<std::size_t>(triangleCount/4U)+8U);
    buildTriangleBvh(*data,0U,triangleCount);
    return data;
}


bool PhysicsWorld::raycastStatic(const SceneDocument& scene,const Vector3& origin,const Vector3& direction,
                                 float maxDistance,RaycastHit& hit,float groundY,float minimumNormalY) noexcept {
    const float directionLength=direction.length();
    if(!std::isfinite(directionLength)||directionLength<1.0e-6f||
       !std::isfinite(maxDistance)||maxDistance<=0.0f)return false;
    const Vector3 dir=direction/directionLength;
    float nearest=maxDistance;
    bool found=false;
    RaycastHit best{};
    const auto accept=[&](float distance,const Vector3& point,const Vector3& normal,SceneObjectId objectId) {
        if(!std::isfinite(distance)||distance<0.0f||distance>nearest)return;
        const float n2=normal.lengthSquared();
        if(n2<1.0e-8f)return;
        const Vector3 orientedNormal=normal/std::sqrt(n2);
        // Suspension rays must not mistake a ramp's end face or underside for a drivable surface.
        // Rejected hits do not hide lower valid surfaces.
        if(orientedNormal.y<minimumNormalY)return;
        nearest=distance;found=true;best.point=point;best.normal=orientedNormal;
        best.distance=distance;best.objectId=objectId;
    };
    // The flat plane is only a fallback where no city/prop surface is hit.
    if(std::isfinite(groundY)&&std::abs(dir.y)>1.0e-7f) {
        const float distance=(groundY-origin.y)/dir.y;
        if(distance>=0.0f&&distance<=nearest)
            accept(distance,origin+dir*distance,{0.0f,dir.y<0.0f?1.0f:-1.0f,0.0f},invalidSceneObjectId);
    }
    for(const auto& object:scene.objects) {
        if(!object.collisionEnabled||object.rigidBody.type!=RigidBodyType::Static)continue;
        if(object.rigidBody.shape==CollisionShape::TriangleMesh&&object.collisionMesh&&
           !object.collisionMesh->bvh.empty()) {
            const Vector3 localStart=meshWorldToLocal(object,origin);
            const Vector3 localEnd=meshWorldToLocal(object,origin+dir*nearest);
            const Vector3 lo{std::min(localStart.x,localEnd.x)-0.03f,
                             std::min(localStart.y,localEnd.y)-0.03f,
                             std::min(localStart.z,localEnd.z)-0.03f};
            const Vector3 hi{std::max(localStart.x,localEnd.x)+0.03f,
                             std::max(localStart.y,localEnd.y)+0.03f,
                             std::max(localStart.z,localEnd.z)+0.03f};
            std::vector<std::uint32_t> candidates;
            queryTriangleBvh(*object.collisionMesh,{lo,hi},candidates);
            const auto& mesh=*object.collisionMesh;
            for(std::uint32_t triangle:candidates) {
                const std::size_t at=static_cast<std::size_t>(triangle)*3U;
                if(at+2U>=mesh.indices.size())continue;
                const Vector3 a=meshLocalToWorld(object,mesh.vertices[mesh.indices[at]]);
                const Vector3 b=meshLocalToWorld(object,mesh.vertices[mesh.indices[at+1U]]);
                const Vector3 c=meshLocalToWorld(object,mesh.vertices[mesh.indices[at+2U]]);
                const Vector3 edge1=b-a,edge2=c-a;
                const Vector3 hvec=Vector3::cross(dir,edge2);
                const float determinant=Vector3::dot(edge1,hvec);
                if(std::abs(determinant)<1.0e-8f)continue;
                const float inverse=1.0f/determinant;
                const Vector3 fromA=origin-a;
                const float u=Vector3::dot(fromA,hvec)*inverse;
                if(u<0.0f||u>1.0f)continue;
                const Vector3 q=Vector3::cross(fromA,edge1);
                const float v=Vector3::dot(dir,q)*inverse;
                if(v<0.0f||u+v>1.0f)continue;
                const float distance=Vector3::dot(edge2,q)*inverse;
                if(distance<0.0f||distance>nearest)continue;
                Vector3 normal=Vector3::cross(edge1,edge2).normalized();
                if(Vector3::dot(normal,dir)>0.0f)normal=-normal;
                accept(distance,origin+dir*distance,normal,object.id);
            }
        } else if(plane(object)) {
            Vector3 normal=rotationOf(object).rotate({0.0f,1.0f,0.0f}).normalized();
            const float denominator=Vector3::dot(dir,normal);
            if(std::abs(denominator)<1.0e-7f)continue;
            const float distance=Vector3::dot(object.position-origin,normal)/denominator;
            if(distance>=0.0f&&distance<=nearest) {
                if(denominator>0.0f)normal=-normal;
                accept(distance,origin+dir*distance,normal,object.id);
            }
        } else if(object.rigidBody.shape==CollisionShape::Box) {
            const Quaternion q=rotationOf(object),inverse{-q.x,-q.y,-q.z,q.w};
            const Vector3 localOrigin=inverse.rotate(origin-object.position);
            const Vector3 localDirection=inverse.rotate(dir),extent=half(object);
            const float origins[3]={localOrigin.x,localOrigin.y,localOrigin.z};
            const float directions[3]={localDirection.x,localDirection.y,localDirection.z};
            const float extents[3]={extent.x,extent.y,extent.z};
            float enter=0.0f,leave=nearest;Vector3 localNormal{};
            bool intersects=true;
            for(int axisIndex=0;axisIndex<3;++axisIndex) {
                const float d=directions[axisIndex],o=origins[axisIndex],e=extents[axisIndex];
                if(std::abs(d)<1.0e-8f) { if(o<-e||o>e){intersects=false;break;} continue; }
                float first=(-e-o)/d,second=(e-o)/d;
                float sign=-1.0f;
                if(first>second){std::swap(first,second);sign=1.0f;}
                if(first>enter) {
                    enter=first;localNormal=axisIndex==0?Vector3{sign,0,0}:
                        (axisIndex==1?Vector3{0,sign,0}:Vector3{0,0,sign});
                }
                leave=std::min(leave,second);
                if(enter>leave){intersects=false;break;}
            }
            if(intersects&&leave>=0.0f) {
                const float distance=enter>=0.0f?enter:leave;
                Vector3 normal=q.rotate(localNormal).normalized();
                if(enter<0.0f)normal=q.rotate(-localNormal).normalized();
                accept(distance,origin+dir*distance,normal,object.id);
            }
        }
    }
    if(found)hit=best;
    return found;
}

void PhysicsWorld::step(SceneDocument& scene,std::vector<Vector3>& velocities,float delta,float groundY) noexcept {
    if(scene.objects.empty()||!std::isfinite(delta)||!std::isfinite(groundY)||delta<=0)return;
    velocities.resize(scene.objects.size());const float frame=std::clamp(delta,0.0f,0.13333334f);
    constexpr float fixed=1.0f/60.0f;const int count=std::clamp(static_cast<int>(std::ceil(frame/fixed)),1,8);
    const float dt=frame/count;
    for(int sub=0;sub<count;++sub){
        for(std::size_t i=0;i<scene.objects.size();++i){auto& o=scene.objects[i];auto& v=velocities[i];
            if(o.vehicleEnabled)continue; // VehicleDynamics owns chassis integration; contacts still run below.
            if(o.rigidBody.type==RigidBodyType::Static||plane(o)){if(o.rigidBody.type==RigidBodyType::Static)v={};continue;}
            if(o.rigidBody.type==RigidBodyType::Kinematic){o.position+=o.movePerSecond*dt;integrateRotation(o,dt);continue;}
            const Vector3 previousPosition=o.position;
            if(o.rigidBody.useGravity)v.y-=9.81f*std::clamp(o.rigidBody.gravityScale,0.0f,4.0f)*dt;
            v=v*std::exp(-std::clamp(o.rigidBody.linearDamping,0.0f,20.0f)*dt);
            o.rigidBody.angularVelocity=o.rigidBody.angularVelocity*std::exp(-std::clamp(o.rigidBody.angularDamping,0.0f,20.0f)*dt);
            o.position+=v*dt;integrateRotation(o,dt);
            const float floor=groundY+planeSupport(o,{0,1,0});
            if(o.position.y<floor){o.position.y=floor;if(v.y<0){v.y=-v.y*std::clamp(o.rigidBody.restitution,0.0f,1.0f);
                if(std::abs(v.y)<0.35f)v.y=0;const float slide=std::max(0.0f,1.0f-std::clamp(o.rigidBody.friction,0.0f,2.0f)*4.0f*dt);
                v.x*=slide;v.z*=slide;o.rigidBody.angularVelocity.x*=slide;o.rigidBody.angularVelocity.z*=slide;}}
            continuousCollisionMove(scene,o,previousPosition,o.position,v);
        }
        // Multiple sequential-impulse passes settle compound contacts and ramp seams
        // without one large positional correction launching the chassis.
        for(int iteration=0;iteration<4;++iteration) {
            std::vector<Entry> entries;entries.reserve(scene.objects.size());
            for(std::size_t i=0;i<scene.objects.size();++i)
                if(scene.objects[i].collisionEnabled&&!plane(scene.objects[i]))
                    entries.push_back({i,bounds(scene.objects[i])});
            std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.box.lo.x<b.box.lo.x;});
            for(std::size_t i=0;i<entries.size();++i) {
                auto& a=scene.objects[entries[i].index];
                const Aabb currentA=bounds(a);
                for(std::size_t j=i+1;j<entries.size();++j) {
                    if(entries[j].box.lo.x>currentA.hi.x)break;
                    auto& b=scene.objects[entries[j].index];
                    if(invMass(a)+invMass(b)<=0||!overlaps(currentA,bounds(b)))continue;
                    Contact c;if(!contact(a,b,c))continue;
                    // Thin road slabs only collide through their top or bottom face.
                    // Their end/side SAT contacts at ramp joins are not physical walls.
                    const auto walkableSlab=[](const SceneObjectSpec& object) {
                        return object.rigidBody.type==RigidBodyType::Static&&
                               object.rigidBody.shape==CollisionShape::Box&&
                               half(object).y<=0.34f&&up(object).y>=0.20f;
                    };
                    const SceneObjectSpec* slab=nullptr;
                    const SceneObjectSpec* vehicle=nullptr;
                    Vector3 vehicleOutward{};
                    if(a.vehicleEnabled&&walkableSlab(b)) {
                        slab=&b;vehicle=&a;vehicleOutward=-c.normal;
                    } else if(b.vehicleEnabled&&walkableSlab(a)) {
                        slab=&a;vehicle=&b;vehicleOutward=c.normal;
                    }
                    if(slab&&vehicle) {
                        const Vector3 surfaceUp=up(*slab);
                        const float sideOfSurface=Vector3::dot(vehicle->position-slab->position,surfaceUp);
                        const float alignment=Vector3::dot(vehicleOutward,surfaceUp)*
                                              (sideOfSurface>=0.0f?1.0f:-1.0f);
                        if(alignment<0.20f)continue;
                    }
                    resolve(a,b,velocities[entries[i].index],velocities[entries[j].index],c);
                }
            }
            for(std::size_t i=0;i<scene.objects.size();++i) {
                auto& body=scene.objects[i];
                if(!body.collisionEnabled||plane(body)||invMass(body)<=0)continue;
                for(auto& surface:scene.objects) {
                    if(!surface.collisionEnabled||!plane(surface))continue;
                    Contact c;Vector3 staticVelocity{};
                    if(contact(body,surface,c))resolve(body,surface,velocities[i],staticVelocity,c);
                }
            }
            for(std::size_t i=0;i<scene.objects.size();++i) {
                auto& object=scene.objects[i];
                if(invMass(object)<=0||object.vehicleEnabled)continue;
                const float floor=groundY+planeSupport(object,{0,1,0});
                if(object.position.y<floor) {
                    object.position.y=floor;
                    if(velocities[i].y<0)velocities[i].y=0;
                }
            }
        }
    }
}
CharacterController::CharacterController(CharacterControllerConfig c) noexcept:config_(c){
    config_.radius=std::clamp(c.radius,0.1f,1.5f);config_.height=std::clamp(c.height,config_.radius*2,4.0f);
    config_.moveSpeed=std::clamp(c.moveSpeed,0.1f,30.0f);config_.jumpSpeed=std::clamp(c.jumpSpeed,0.1f,20.0f);
    config_.gravity=std::clamp(c.gravity,1.0f,50.0f);config_.stepHeight=std::clamp(c.stepHeight,0.0f,1.0f);
    config_.maxSlopeDegrees=std::clamp(c.maxSlopeDegrees,0.0f,80.0f);
    config_.groundSnapDistance=std::clamp(c.groundSnapDistance,0.01f,0.5f);
}
void CharacterController::reset() noexcept{velocity_={};grounded_=false;jumpRequested_=false;}
bool CharacterController::move(SceneDocument& scene,SceneObjectId id,const Vector3& direction,float delta,float groundY) noexcept{
    SceneObjectSpec* player=scene.findObject(id);if(!player||!std::isfinite(delta)||delta<=0||
       !std::isfinite(direction.x)||!std::isfinite(direction.y)||!std::isfinite(direction.z))return false;
    player->rigidBody.type=RigidBodyType::Kinematic;player->rigidBody.shape=CollisionShape::Capsule;
    player->rigidBody.colliderRadius=config_.radius;player->rigidBody.colliderHeight=config_.height;
    const float frame=std::clamp(delta,0.0f,0.1f),fixed=1.0f/60.0f;
    const int count=std::clamp(static_cast<int>(std::ceil(frame/fixed)),1,6);const float dt=frame/count;
    Vector3 wish{direction.x,0,direction.z};if(wish.length()>1)wish=wish.normalized();
    velocity_.x=wish.x*config_.moveSpeed;velocity_.z=wish.z*config_.moveSpeed;
    const float halfHeight=config_.height*0.5f,slopeCos=std::cos(config_.maxSlopeDegrees*deg);
    for(int s=0;s<count;++s){const Vector3 start=player->position;
        if(jumpRequested_&&grounded_){velocity_.y=config_.jumpSpeed;grounded_=false;}jumpRequested_=false;
        if(!grounded_)velocity_.y-=config_.gravity*dt;else if(velocity_.y<0)velocity_.y=0;
        const Vector3 movement{velocity_.x*dt,0,velocity_.z*dt},target=player->position+movement;
        if(controllerBlocked(scene,*player,target,config_.radius,config_.height)){
            bool stepped=false;
            if(grounded_&&config_.stepHeight>0){Vector3 raised=player->position+Vector3{0,config_.stepHeight,0};
                if(!controllerBlocked(scene,*player,raised,config_.radius,config_.height)){
                    const Vector3 advanced=raised+movement;
                    if(!controllerBlocked(scene,*player,advanced,config_.radius,config_.height)){
                        float top=groundY;for(const auto& o:scene.objects){if(o.id==id||!o.collisionEnabled||plane(o)||
                            o.rigidBody.type==RigidBodyType::Dynamic||o.rigidBody.shape!=CollisionShape::Box)continue;
                            const Vector3 h=half(o);if(std::abs(advanced.x-o.position.x)<h.x+config_.radius&&
                            std::abs(advanced.z-o.position.z)<h.z+config_.radius)top=std::max(top,o.position.y+h.y);}
                        Vector3 landed=advanced;landed.y=top+halfHeight;
                        if(landed.y-player->position.y<=config_.stepHeight+0.01f&&
                           !controllerBlocked(scene,*player,landed,config_.radius,config_.height)){
                            player->position=landed;stepped=true;grounded_=true;velocity_.y=0;}}}}
            if(!stepped){const Vector3 x=player->position+Vector3{movement.x,0,0},z=player->position+Vector3{0,0,movement.z};
                if(!controllerBlocked(scene,*player,x,config_.radius,config_.height))player->position.x=x.x;
                if(!controllerBlocked(scene,*player,z,config_.radius,config_.height))player->position.z=z.z;}
        }else player->position=target;
        player->position.y+=velocity_.y*dt;grounded_=false;Vector3 floor=player->position;
        if(velocity_.y<=0&&floorSupport(scene,*player,floor,groundY,halfHeight,config_.groundSnapDistance,slopeCos)){
            player->position=floor;velocity_.y=0;grounded_=true;}
        if(controllerBlocked(scene,*player,player->position,config_.radius,config_.height)){
            player->position=start;if(velocity_.y<0)velocity_.y=0;}}
    return true;
}
VehicleDynamics::VehicleDynamics(VehicleConfig c) noexcept:config_(c){
    config_.mass=std::clamp(c.mass,100.0f,10000.0f);config_.wheelRadius=std::clamp(c.wheelRadius,0.12f,0.8f);
    config_.suspensionRestLength=std::clamp(c.suspensionRestLength,0.08f,0.8f);
    config_.suspensionTravel=std::clamp(c.suspensionTravel,0.05f,0.5f);
    config_.springStrength=std::clamp(c.springStrength,5000.0f,100000.0f);
    config_.damperStrength=std::clamp(c.damperStrength,200.0f,18000.0f);
    config_.antiRollStrength=std::clamp(c.antiRollStrength,2000.0f,30000.0f);
    config_.bumpStopStrength=std::clamp(c.bumpStopStrength,20000.0f,500000.0f);
    config_.uprightStrength=std::clamp(c.uprightStrength,1.0f,35.0f);
    config_.uprightDamping=std::clamp(c.uprightDamping,0.1f,18.0f);
    config_.maxBodyTiltDegrees=std::clamp(c.maxBodyTiltDegrees,12.0f,45.0f);
    config_.tireFriction=std::clamp(c.tireFriction,0.3f,2.5f);
    config_.corneringStiffness=std::clamp(c.corneringStiffness,1.0f,14.0f);
    config_.engineForce=std::clamp(c.engineForce,1000.0f,30000.0f);
    config_.brakeForce=std::clamp(c.brakeForce,1000.0f,40000.0f);
    config_.maxSteerRadians=std::clamp(c.maxSteerRadians,0.15f,0.85f);
    config_.steeringResponse=std::clamp(c.steeringResponse,1.0f,18.0f);
    config_.maxSpeed=std::clamp(c.maxSpeed,8.0f,90.0f);
    config_.aerodynamicDrag=std::clamp(c.aerodynamicDrag,0.02f,2.0f);
    config_.rollingResistance=std::clamp(c.rollingResistance,0.0f,500.0f);
    config_.downforceCoefficient=std::clamp(c.downforceCoefficient,0.0f,8.0f);
    for(float& ratio:config_.forwardGearRatios)ratio=std::clamp(ratio,0.20f,6.0f);
    for(std::size_t i=1;i<config_.forwardGearRatios.size();++i)
        config_.forwardGearRatios[i]=std::min(config_.forwardGearRatios[i],config_.forwardGearRatios[i-1]);
    config_.finalDriveRatio=std::clamp(c.finalDriveRatio,1.0f,8.0f);
    config_.idleRpm=std::clamp(c.idleRpm,500.0f,1500.0f);
    config_.redlineRpm=std::clamp(c.redlineRpm,config_.idleRpm+500.0f,9000.0f);
    config_.upshiftRpm=std::clamp(c.upshiftRpm,config_.idleRpm+200.0f,config_.redlineRpm);
    config_.downshiftRpm=std::clamp(c.downshiftRpm,config_.idleRpm,config_.upshiftRpm-100.0f);
    config_.shiftDuration=std::clamp(c.shiftDuration,0.05f,0.80f);
}
bool VehicleDynamics::step(SceneDocument& scene,SceneObjectId id,const VehicleInput& input,VehicleState& state,
                           float delta,float groundY) const noexcept{
    SceneObjectSpec* body=scene.findObject(id);if(!body||!std::isfinite(delta)||delta<=0||!std::isfinite(groundY))return false;
    const float dt=std::clamp(delta,0.0f,0.05f);
    const float throttle=std::clamp(input.throttle,-1.0f,1.0f),brake=std::clamp(input.brake,0.0f,1.0f);
    const float hand=std::clamp(input.handbrake,0.0f,1.0f),steer=std::clamp(input.steering,-1.0f,1.0f);
    body->rigidBody.type=RigidBodyType::Dynamic;body->rigidBody.mass=config_.mass;body->vehicleEnabled=true;
    const Quaternion q=rotationOf(*body);
    const Vector3 chassisUp=q.rotate({0,1,0}).normalized();
    const Vector3 chassisForward=q.rotate({0,0,-1}).normalized();
    const Vector3 planarVelocity=state.linearVelocity-
        chassisUp*Vector3::dot(state.linearVelocity,chassisUp);
    const float speed=planarVelocity.length();
    const float forwardSpeed=Vector3::dot(state.linearVelocity,chassisForward);
    const float steeringFade=1.0f-0.60f*std::clamp(speed/config_.maxSpeed,0.0f,1.0f);
    const float targetSteering=steer*config_.maxSteerRadians*steeringFade;
    state.steeringAngle+=(targetSteering-state.steeringAngle)*
        (1.0f-std::exp(-config_.steeringResponse*dt));
    const Vector3 bodyScale{std::clamp(std::abs(body->scale.x),0.25f,3.0f),
                            std::clamp(std::abs(body->scale.y),0.25f,3.0f),
                            std::clamp(std::abs(body->scale.z),0.25f,3.0f)};
    // Wheel and suspension dimensions follow the horizontal vehicle scale.
    // Using the chassis height here makes small/low-profile collider shapes lose
    // ground contact even when the car's wheelbase and track remain full-sized.
    const float wheelScale=std::clamp(std::sqrt(bodyScale.x*bodyScale.z),0.25f,3.0f);
    const float wheelRadius=config_.wheelRadius*wheelScale;
    const float suspensionRest=config_.suspensionRestLength*wheelScale;
    const float suspensionTravel=config_.suspensionTravel*wheelScale;
    const float rayStart=config_.raycastStartOffset*wheelScale;
    state.wheelRadius=wheelRadius;
    state.suspensionRestLength=suspensionRest;
    state.wheelScale=wheelScale;
    const Vector3 rayDirection=-chassisUp;
    Vector3 total{0,-9.81f*config_.mass,0},torque{};
    std::array<float,4> compress{},normalLoad{};
    std::array<Vector3,4> arms{},forward{},right{},contactNormals{};
    std::array<RaycastHit,4> wheelHits{};
    std::array<bool,4> grounded{};
    state.tireSlip=0.0f;
    for(std::size_t i=0;i<4;++i) {
        const Vector3 localWheelOffset{config_.wheelOffsets[i].x*bodyScale.x,
                                       config_.wheelOffsets[i].y*bodyScale.y,
                                       config_.wheelOffsets[i].z*bodyScale.z};
        arms[i]=q.rotate(localWheelOffset);
        const Vector3 wheelOrigin=body->position+arms[i]+chassisUp*rayStart;
        const float rayLength=rayStart+wheelRadius+suspensionRest+suspensionTravel;
        grounded[i]=PhysicsWorld::raycastStatic(scene,wheelOrigin,rayDirection,rayLength,
                                                wheelHits[i],groundY,0.55f);
        state.wheelGrounded[i]=grounded[i];
        if(!grounded[i])state.wheelAngularSpeed[i]=-forwardSpeed/std::max(wheelRadius,0.12f);
        float suspensionDistance=suspensionRest+suspensionTravel;
        if(grounded[i])suspensionDistance=wheelHits[i].distance-rayStart-wheelRadius;
        compress[i]=grounded[i]?std::clamp(suspensionRest-suspensionDistance,
                                           0.0f,suspensionTravel):0.0f;
        const float rate=state.suspensionInitialized?
            (compress[i]-state.suspensionLength[i])/std::max(dt,1.0e-4f):0.0f;
        state.suspensionLength[i]=compress[i];
        state.suspensionVelocity[i]=rate;
        contactNormals[i]=grounded[i]?wheelHits[i].normal:chassisUp;
        if(!grounded[i])continue;
        const float travelSafe=std::max(suspensionTravel,0.08f);
        const float compressionRatio=std::clamp(compress[i]/travelSafe,0.0f,1.0f);
        const float progressiveSpring=1.0f+0.85f*compressionRatio*compressionRatio;
        const float bumpRatio=std::max(0.0f,(compressionRatio-0.82f)/0.18f);
        const float bumpStop=config_.bumpStopStrength*bumpRatio*bumpRatio*travelSafe*0.035f;
        // Compression velocity pushes the chassis away from the wheel;
        // rebound velocity pulls it back. A negative sign here pumps energy
        // into the chassis every time the spring extends.
        const float spring=std::clamp(
            config_.springStrength*compress[i]*progressiveSpring+
                config_.damperStrength*rate+bumpStop,
            0.0f,config_.mass*9.81f*0.82f);
        normalLoad[i]=spring;
        const Vector3 springForce=contactNormals[i]*spring;
        total+=springForce;
        torque+=Vector3::cross(wheelHits[i].point-body->position,springForce);
        float steerAngle=0.0f;
        if(i<2U&&std::abs(state.steeringAngle)>0.001f) {
            constexpr float wheelbase=3.28f,halfTrack=1.30f;
            const float turnRadius=std::max(1.75f,wheelbase/std::tan(std::abs(state.steeringAngle)));
            const bool turningLeft=state.steeringAngle>0.0f;
            const bool innerWheel=(i==0U&&turningLeft)||(i==1U&&!turningLeft);
            const float denominator=turnRadius+(innerWheel?-halfTrack:halfTrack);
            steerAngle=std::copysign(std::atan(wheelbase/std::max(0.25f,denominator)),
                                      state.steeringAngle);
        }
        Vector3 f=q.rotate({-std::sin(steerAngle),0.0f,-std::cos(steerAngle)});
        f=(f-contactNormals[i]*Vector3::dot(f,contactNormals[i])).normalized();
        if(f.lengthSquared()<1.0e-6f)f=q.rotate({0.0f,0.0f,-1.0f}).normalized();
        forward[i]=f;
        right[i]=Vector3::cross(forward[i],contactNormals[i]).normalized();
    }
    state.suspensionInitialized=true;
    for(int axle=0;axle<2;++axle) {
        const std::size_t leftIndex=static_cast<std::size_t>(axle*2),rightIndex=leftIndex+1U;
        if(!grounded[leftIndex]||!grounded[rightIndex])continue;
        const float antiLimit=config_.mass*9.81f*0.20f;
        const float anti=std::clamp((compress[leftIndex]-compress[rightIndex])*config_.antiRollStrength,
                                    -antiLimit,antiLimit);
        const Vector3 leftForce=contactNormals[leftIndex]*(-anti);
        const Vector3 rightForce=contactNormals[rightIndex]*anti;
        normalLoad[leftIndex]=std::max(0.0f,normalLoad[leftIndex]-anti);
        normalLoad[rightIndex]=std::max(0.0f,normalLoad[rightIndex]+anti);
        total+=leftForce+rightForce;
        torque+=Vector3::cross(arms[leftIndex],leftForce)+Vector3::cross(arms[rightIndex],rightForce);
    }
    const int groundedCount=static_cast<int>(std::count(grounded.begin(),grounded.end(),true));
    if(speed>0.01f) {
        total-=planarVelocity.normalized()*config_.rollingResistance;
        total-=planarVelocity*(speed*config_.aerodynamicDrag);
        const float downforce=std::min(speed*speed*config_.downforceCoefficient,
                                       config_.mass*9.81f*0.65f);
        if(groundedCount>0) {
            total-=chassisUp*downforce;
            const float wheelShare=downforce/static_cast<float>(groundedCount);
            for(std::size_t i=0;i<4;++i)if(grounded[i])normalLoad[i]+=wheelShare;
        }
    }
    constexpr float pi=3.14159265358979323846f;
    state.shiftTimer=std::max(0.0f,state.shiftTimer-dt);
    int selectedGear=std::clamp(state.gear,1,6);
    const float wheelRpm=std::abs(forwardSpeed)*60.0f/(2.0f*pi*std::max(wheelRadius,0.12f));
    const float currentRpm=wheelRpm*
        config_.forwardGearRatios[static_cast<std::size_t>(selectedGear-1)]*config_.finalDriveRatio;
    if(state.shiftTimer<=0.0f&&throttle>0.08f&&selectedGear<6&&currentRpm>=config_.upshiftRpm) {
        ++selectedGear;state.shiftTimer=config_.shiftDuration;
    } else if(state.shiftTimer<=0.0f&&selectedGear>1&&currentRpm<config_.downshiftRpm) {
        --selectedGear;state.shiftTimer=config_.shiftDuration*0.85f;
    }
    state.gear=selectedGear;
    const float gearRatio=config_.forwardGearRatios[static_cast<std::size_t>(selectedGear-1)];
    state.engineRpm=std::clamp(std::max(config_.idleRpm,wheelRpm*gearRatio*config_.finalDriveRatio),
                               config_.idleRpm,config_.redlineRpm);
    const float rpmDelta=(state.engineRpm-3400.0f)/2800.0f;
    const float torqueCurve=std::clamp(1.0f-0.16f*rpmDelta*rpmDelta,0.72f,1.05f);
    const float shiftTorqueCut=state.shiftTimer>0.0f?0.58f:1.0f;
    const float engineWheelForce=config_.engineForce*
        (gearRatio/config_.forwardGearRatios.front())*torqueCurve*shiftTorqueCut;
    const float directionSpeed=forwardSpeed*(throttle>=0.0f?1.0f:-1.0f);
    const float driveFade=std::clamp((config_.maxSpeed-directionSpeed)/
                                     std::max(config_.maxSpeed*0.22f,0.01f),0.0f,1.0f);
    for(std::size_t i=0;i<4;++i) {
        if(!grounded[i])continue;
        const Vector3 arm=wheelHits[i].point-body->position;
        const Vector3 pointVelocity=state.linearVelocity+Vector3::cross(state.angularVelocity,arm);
        const float longitudinal=Vector3::dot(pointVelocity,forward[i]);
        const float lateral=Vector3::dot(pointVelocity,right[i]);
        // Permanent four-wheel drive improves climbing and loose-surface traction.
        const bool driven=true;
        float drive=throttle*engineWheelForce*0.25f*driveFade;
        if(brake>0.0f||hand>0.0f) {
            const float amount=config_.brakeForce*brake*0.25f+
                               (i>=2U?config_.brakeForce*hand*0.55f:0.0f);
            drive-=std::clamp(longitudinal*config_.mass*0.9f,-amount,amount);
        }
        float surfaceFriction=1.0f;
        if(const SceneObjectSpec* surface=scene.findObject(wheelHits[i].objectId))
            surfaceFriction=std::clamp(surface->rigidBody.friction,0.05f,1.8f);
        const float grip=config_.tireFriction*surfaceFriction*
            (driven?1.0f-hand*(1.0f-config_.handbrakeGrip):1.0f);
        const float normal=normalLoad[i];
        const float limit=grip*normal;
        // Non-linear slip-angle response: lateral grip builds progressively, then saturates as the tyre slides.
        const float slipAngle=std::atan2(lateral,std::max(std::abs(longitudinal),2.2f));
        state.wheelAngularSpeed[i]=-longitudinal/std::max(wheelRadius,0.12f);
        state.tireSlip=std::max(state.tireSlip,std::clamp(std::abs(slipAngle),0.0f,1.0f));
        float side=-limit*std::sin(1.30f*std::atan(
            std::max(1.0f,config_.corneringStiffness*0.55f)*slipAngle));
        drive=std::clamp(drive,-limit,limit);
        const float combined=std::sqrt(side*side+drive*drive);
        if(combined>limit&&combined>eps){side*=limit/combined;drive*=limit/combined;}
        const Vector3 force=forward[i]*drive+right[i]*side;
        total+=force;
        torque+=Vector3::cross(arm,force);
    }
    state.linearVelocity+=total*(dt/config_.mass);
    state.angularVelocity+=invInertia(*body,torque)*dt;

    // Four-wheel support alignment and a damped upright spring prevent steering
    // impulses from rolling the chassis over on flat or mildly banked test roads.
    Vector3 supportUp{};
    for(std::size_t i=0;i<4;++i)if(grounded[i])supportUp+=contactNormals[i];
    if(supportUp.lengthSquared()>1.0e-6f) {
        supportUp=supportUp.normalized();
        const Vector3 worldUp{0.0f,1.0f,0.0f};
        if(Vector3::dot(supportUp,worldUp)<0.55f)supportUp=worldUp;
        const Vector3 tiltError=Vector3::cross(chassisUp,supportUp);
        const float yawRate=Vector3::dot(state.angularVelocity,supportUp);
        const Vector3 yawVelocity=supportUp*yawRate;
        const Vector3 tiltVelocity=state.angularVelocity-yawVelocity;
        state.angularVelocity=yawVelocity+
            tiltVelocity*std::exp(-config_.uprightDamping*dt)+
            tiltError*(config_.uprightStrength*dt);
    }
    state.linearVelocity=state.linearVelocity*std::exp(-0.045f*dt);
    state.angularVelocity=state.angularVelocity*std::exp((groundedCount>0?-0.16f:-0.28f)*dt);
    const float angularSpeed=state.angularVelocity.length();
    if(angularSpeed>5.5f)state.angularVelocity=state.angularVelocity*(5.5f/angularSpeed);
    const Vector3 previousPosition=body->position;
    for(std::size_t wheel=0;wheel<4;++wheel) {
        if(!state.wheelGrounded[wheel])state.wheelAngularSpeed[wheel]*=std::exp(-0.65f*dt);
        state.wheelSpinRadians[wheel]=std::remainder(
            state.wheelSpinRadians[wheel]+state.wheelAngularSpeed[wheel]*dt,2.0f*pi);
    }
    body->rigidBody.angularVelocity=state.angularVelocity;
    body->position+=state.linearVelocity*dt;
    continuousCollisionMove(scene,*body,previousPosition,body->position,state.linearVelocity);
    state.angularVelocity=body->rigidBody.angularVelocity;
    body->rotationDegrees+=state.angularVelocity*(dt*rad);
    const float maxTilt=config_.maxBodyTiltDegrees;
    if(body->rotationDegrees.x>maxTilt) {
        body->rotationDegrees.x=maxTilt;
        if(state.angularVelocity.x>0.0f)state.angularVelocity.x=0.0f;
    } else if(body->rotationDegrees.x<-maxTilt) {
        body->rotationDegrees.x=-maxTilt;
        if(state.angularVelocity.x<0.0f)state.angularVelocity.x=0.0f;
    }
    if(body->rotationDegrees.z>maxTilt) {
        body->rotationDegrees.z=maxTilt;
        if(state.angularVelocity.z>0.0f)state.angularVelocity.z=0.0f;
    } else if(body->rotationDegrees.z<-maxTilt) {
        body->rotationDegrees.z=-maxTilt;
        if(state.angularVelocity.z<0.0f)state.angularVelocity.z=0.0f;
    }
    body->rigidBody.angularVelocity=state.angularVelocity;
    return true;
}
} // namespace kix
