#include "kix/physics/PhysicsWorld.hpp"
#include <algorithm>
#include <cmath>
namespace kix {
void PhysicsWorld::step(SceneDocument& scene,std::vector<Vector3>& velocities,
                        float deltaSeconds,float groundY) noexcept {
    if(scene.objects.empty()||!std::isfinite(deltaSeconds)||deltaSeconds<=0.0f) return;
    if(velocities.size()<scene.objects.size()) velocities.resize(scene.objects.size());
    const float frame=std::clamp(deltaSeconds,0.0f,0.1f);
    constexpr float fixedStep=1.0f/60.0f;
    const int steps=std::max(1,static_cast<int>(std::ceil(frame/fixedStep)));
    const float dt=frame/static_cast<float>(steps);
    for(int step=0;step<steps;++step) {
        for(std::size_t i=0;i<scene.objects.size();++i) {
            auto& object=scene.objects[i];
            auto& velocity=velocities[i];
            if(object.type==PrimitiveType::Plane) { velocity={}; continue; }
            const float halfHeight=std::max(0.05f,std::abs(object.scale.y));
            const float restingY=groundY+halfHeight;
            if(object.position.y<restingY) {
                object.position.y=restingY;
                if(velocity.y<0.0f) velocity.y=0.0f;
            }
            velocity.y-=9.81f*dt;
            object.position.y+=velocity.y*dt;
            if(object.position.y-halfHeight<=groundY) {
                object.position.y=restingY;
                velocity.y=velocity.y<-0.4f?-velocity.y*0.10f:0.0f;
                velocity.x*=0.92f;
                velocity.z*=0.92f;
                if(std::abs(velocity.y)<0.25f) velocity.y=0.0f;
            }
        }
        // Optional pairwise AABB contacts. Both objects must explicitly enable collision.
        for(std::size_t a=0;a<scene.objects.size();++a) {
            auto& first=scene.objects[a];
            if(!first.collisionEnabled||first.type==PrimitiveType::Plane) continue;
            for(std::size_t b=a+1;b<scene.objects.size();++b) {
                auto& second=scene.objects[b];
                if(!second.collisionEnabled||second.type==PrimitiveType::Plane) continue;
                const Vector3 firstHalf{std::max(0.05f,std::abs(first.scale.x)),
                                        std::max(0.05f,std::abs(first.scale.y)),
                                        std::max(0.05f,std::abs(first.scale.z))};
                const Vector3 secondHalf{std::max(0.05f,std::abs(second.scale.x)),
                                         std::max(0.05f,std::abs(second.scale.y)),
                                         std::max(0.05f,std::abs(second.scale.z))};
                const float dx=second.position.x-first.position.x;
                const float dy=second.position.y-first.position.y;
                const float dz=second.position.z-first.position.z;
                const float overlapX=firstHalf.x+secondHalf.x-std::abs(dx);
                const float overlapY=firstHalf.y+secondHalf.y-std::abs(dy);
                const float overlapZ=firstHalf.z+secondHalf.z-std::abs(dz);
                if(overlapX<=0.0f||overlapY<=0.0f||overlapZ<=0.0f) continue;
                const float signX=dx>=0.0f?1.0f:-1.0f;
                const float signY=dy>=0.0f?1.0f:-1.0f;
                const float signZ=dz>=0.0f?1.0f:-1.0f;
                if(overlapY<=overlapX&&overlapY<=overlapZ) {
                    const float correction=overlapY*0.5f;
                    first.position.y-=signY*correction;
                    second.position.y+=signY*correction;
                    if(velocities[a].y*signY>0.0f) velocities[a].y=0.0f;
                    if(velocities[b].y*signY<0.0f) velocities[b].y=0.0f;
                } else if(overlapX<=overlapZ) {
                    const float correction=overlapX*0.5f;
                    first.position.x-=signX*correction;
                    second.position.x+=signX*correction;
                    velocities[a].x=0.0f; velocities[b].x=0.0f;
                } else {
                    const float correction=overlapZ*0.5f;
                    first.position.z-=signZ*correction;
                    second.position.z+=signZ*correction;
                    velocities[a].z=0.0f; velocities[b].z=0.0f;
                }
            }
        }
    }
}
} // namespace kix
