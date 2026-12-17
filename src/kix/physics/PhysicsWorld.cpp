#include "kix/physics/PhysicsWorld.hpp"
#include "kix/math/Quaternion.hpp"
#include <algorithm>
#include <array>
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
    return o.rigidBody.shape==CollisionShape::Plane||o.type==PrimitiveType::Plane;
}
Vector3 half(const SceneObjectSpec& o) noexcept {
    return {std::max(0.01f,std::abs(o.scale.x)),std::max(0.01f,std::abs(o.scale.y)),
            std::max(0.01f,std::abs(o.scale.z))};
}
Vector3 up(const SceneObjectSpec& o) noexcept { return rotationOf(o).rotate({0,1,0}).normalized(); }
float radius(const SceneObjectSpec& o) noexcept {
    return o.rigidBody.colliderRadius*std::max(std::abs(o.scale.x),std::abs(o.scale.z));
}
float segment(const SceneObjectSpec& o) noexcept {
    const float r=radius(o);
    return std::max(0.0f,std::max(o.rigidBody.colliderHeight*std::abs(o.scale.y),2.0f*r)*0.5f-r);
}
Vector3 basis(const SceneObjectSpec& o,int i) noexcept { return rotationOf(o).rotate(axis(i)).normalized(); }
float invMass(const SceneObjectSpec& o) noexcept {
    return plane(o)||o.rigidBody.type!=RigidBodyType::Dynamic?0.0f:1.0f/std::max(0.01f,o.rigidBody.mass);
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
Aabb bounds(const SceneObjectSpec& o) noexcept {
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
bool contact(const SceneObjectSpec& a,const SceneObjectSpec& b,Contact& c) noexcept {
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
        const float e=std::min(std::clamp(a.rigidBody.restitution,0.0f,1.0f),std::clamp(b.rigidBody.restitution,0.0f,1.0f));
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
    const float correction=c.depth/sum;
    a.position-=c.normal*(correction*ia);b.position+=c.normal*(correction*ib);
}
bool controllerBlocked(const SceneDocument& scene,const SceneObjectSpec& player,const Vector3& p,
                       float r,float h) noexcept {
    SceneObjectSpec probe=player;probe.position=p;probe.rigidBody.shape=CollisionShape::Capsule;
    probe.rigidBody.colliderRadius=r;probe.rigidBody.colliderHeight=h;
    for(const auto& o:scene.objects){if(o.id==player.id||!o.collisionEnabled||o.rigidBody.type==RigidBodyType::Dynamic)continue;
        Contact c;if(contact(probe,o,c)&&c.depth>0.002f)return true;}
    return false;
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
        if(valid&&candidate>=best&&candidate<=p.y+snap){best=candidate;found=true;}}
    if(found)p.y=best+halfHeight;return found;
}
struct Entry{std::size_t index;Aabb box;};
} // namespace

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
            if(o.rigidBody.useGravity)v.y-=9.81f*std::clamp(o.rigidBody.gravityScale,0.0f,4.0f)*dt;
            v=v*std::exp(-std::clamp(o.rigidBody.linearDamping,0.0f,20.0f)*dt);
            o.rigidBody.angularVelocity=o.rigidBody.angularVelocity*std::exp(-std::clamp(o.rigidBody.angularDamping,0.0f,20.0f)*dt);
            o.position+=v*dt;integrateRotation(o,dt);
            const float floor=groundY+planeSupport(o,{0,1,0});
            if(o.position.y<floor){o.position.y=floor;if(v.y<0){v.y=-v.y*std::clamp(o.rigidBody.restitution,0.0f,1.0f);
                if(std::abs(v.y)<0.35f)v.y=0;const float slide=std::max(0.0f,1.0f-std::clamp(o.rigidBody.friction,0.0f,2.0f)*4.0f*dt);
                v.x*=slide;v.z*=slide;o.rigidBody.angularVelocity.x*=slide;o.rigidBody.angularVelocity.z*=slide;}}}
        std::vector<Entry> entries;entries.reserve(scene.objects.size());
        for(std::size_t i=0;i<scene.objects.size();++i)if(scene.objects[i].collisionEnabled&&!plane(scene.objects[i]))entries.push_back({i,bounds(scene.objects[i])});
        std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.box.lo.x<b.box.lo.x;});
        for(std::size_t i=0;i<entries.size();++i){auto& a=scene.objects[entries[i].index];
            for(std::size_t j=i+1;j<entries.size();++j){if(entries[j].box.lo.x>entries[i].box.hi.x)break;
                auto& b=scene.objects[entries[j].index];if(invMass(a)+invMass(b)<=0||!overlaps(entries[i].box,entries[j].box))continue;
                Contact c;if(contact(a,b,c))resolve(a,b,velocities[entries[i].index],velocities[entries[j].index],c);}}
        for(std::size_t i=0;i<scene.objects.size();++i){auto& body=scene.objects[i];if(!body.collisionEnabled||plane(body)||invMass(body)<=0)continue;
            for(auto& p:scene.objects){if(!p.collisionEnabled||!plane(p))continue;Contact c;Vector3 staticVelocity{};
                if(contact(body,p,c))resolve(body,p,velocities[i],staticVelocity,c);}}
        for(std::size_t i=0;i<scene.objects.size();++i){auto& o=scene.objects[i];if(invMass(o)<=0||o.vehicleEnabled)continue;
            const float floor=groundY+planeSupport(o,{0,1,0});if(o.position.y<floor){o.position.y=floor;if(velocities[i].y<0)velocities[i].y=0;}}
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
    config_.tireFriction=std::clamp(c.tireFriction,0.3f,2.5f);
}
bool VehicleDynamics::step(SceneDocument& scene,SceneObjectId id,const VehicleInput& input,VehicleState& state,
                           float delta,float groundY) const noexcept{
    SceneObjectSpec* body=scene.findObject(id);if(!body||!std::isfinite(delta)||delta<=0||!std::isfinite(groundY))return false;
    const float dt=std::clamp(delta,0.0f,0.05f);
    const float throttle=std::clamp(input.throttle,-1.0f,1.0f),brake=std::clamp(input.brake,0.0f,1.0f);
    const float hand=std::clamp(input.handbrake,0.0f,1.0f),steer=std::clamp(input.steering,-1.0f,1.0f);
    state.steeringAngle+=(steer*config_.maxSteerRadians-state.steeringAngle)*(1.0f-std::exp(-config_.steeringResponse*dt));
    body->rigidBody.type=RigidBodyType::Dynamic;body->rigidBody.mass=config_.mass;body->vehicleEnabled=true;
    const Quaternion q=rotationOf(*body);Vector3 total{0,-9.81f*config_.mass,0},torque{};
    std::array<float,4> compress{};std::array<Vector3,4> arms{},forward{},right{};
    for(std::size_t i=0;i<4;++i){arms[i]=q.rotate(config_.wheelOffsets[i]);const Vector3 wheel=body->position+arms[i];
        const float distance=wheel.y-config_.wheelRadius-groundY;
        compress[i]=std::clamp(config_.suspensionRestLength-distance,0.0f,config_.suspensionTravel);
        const float rate=(compress[i]-state.suspensionLength[i])/std::max(dt,1e-4f);
        state.suspensionLength[i]=compress[i];state.suspensionVelocity[i]=rate;
        const float spring=std::max(0.0f,config_.springStrength*compress[i]+config_.damperStrength*rate);
        total.y+=spring;torque+=Vector3::cross(arms[i],{0,spring,0});
        const float steerAngle=i<2?state.steeringAngle:0;
        forward[i]=q.rotate({-std::sin(steerAngle),0,-std::cos(steerAngle)}).normalized();
        right[i]=q.rotate({std::cos(steerAngle),0,-std::sin(steerAngle)}).normalized();}
    for(int axle=0;axle<2;++axle){const std::size_t l=static_cast<std::size_t>(axle*2),r=l+1;
        const float anti=(compress[l]-compress[r])*config_.antiRollStrength;
        torque+=Vector3::cross(arms[l],{0,-anti,0});torque+=Vector3::cross(arms[r],{0,anti,0});}
    for(std::size_t i=0;i<4;++i){const Vector3 pointVelocity=state.linearVelocity+Vector3::cross(state.angularVelocity,arms[i]);
        const float longitudinal=Vector3::dot(pointVelocity,forward[i]),lateral=Vector3::dot(pointVelocity,right[i]);
        const bool driven=i>=2;float drive=driven?throttle*config_.engineForce*0.5f:0;
        if(brake>0||hand>0){const float amount=config_.brakeForce*brake*0.25f+(driven?config_.brakeForce*hand*0.45f:0);
            drive-=std::clamp(longitudinal*config_.mass*0.9f,-amount,amount);}
        const float grip=config_.tireFriction*(driven?1.0f-hand*(1.0f-config_.handbrakeGrip):1.0f);
        const float normal=std::max(0.0f,config_.springStrength*compress[i]+config_.damperStrength*state.suspensionVelocity[i]);
        const float limit=grip*normal;float side=std::clamp(-lateral*config_.corneringStiffness*config_.mass*0.25f,-limit,limit);
        drive=std::clamp(drive,-limit,limit);const float combined=std::sqrt(side*side+drive*drive);
        if(combined>limit&&combined>eps){side*=limit/combined;drive*=limit/combined;}
        const Vector3 f=forward[i]*drive+right[i]*side;total+=f;torque+=Vector3::cross(arms[i],f);}
    state.linearVelocity+=total*(dt/config_.mass);state.angularVelocity+=torque*(dt/(config_.mass*0.72f));
    state.linearVelocity=state.linearVelocity*std::exp(-0.025f*dt);state.angularVelocity=state.angularVelocity*std::exp(-0.08f*dt);
    body->position+=state.linearVelocity*dt;body->rotationDegrees+=state.angularVelocity*(dt*rad);
    const float minY=groundY+config_.wheelRadius+config_.suspensionRestLength-config_.suspensionTravel+0.12f;
    if(body->position.y<minY){body->position.y=minY;if(state.linearVelocity.y<0)state.linearVelocity.y=0;}
    body->rigidBody.angularVelocity=state.angularVelocity;return true;
}
} // namespace kix
