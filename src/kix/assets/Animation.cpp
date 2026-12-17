#include "kix/assets/ModelImporter.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace kix {
namespace {

void sampleChannel(const ImportedAnimationChannel& channel,float time,float* output) noexcept {
    const std::size_t components=channel.components;
    const std::size_t count=channel.times.size();
    if(count==0U||channel.values.empty()) return;
    if(count==1U||time<=channel.times.front()) {
        const std::size_t offset=channel.interpolation==AnimationInterpolation::CubicSpline?components:0U;
        for(std::size_t c=0;c<components;++c) output[c]=channel.values[offset+c];
        return;
    }
    if(time>=channel.times.back()) {
        const std::size_t stride=components*(channel.interpolation==AnimationInterpolation::CubicSpline?3U:1U);
        const std::size_t offset=(count-1U)*stride+
            (channel.interpolation==AnimationInterpolation::CubicSpline?components:0U);
        for(std::size_t c=0;c<components;++c) output[c]=channel.values[offset+c];
        return;
    }
    const auto upper=std::upper_bound(channel.times.begin(),channel.times.end(),time);
    const std::size_t next=static_cast<std::size_t>(upper-channel.times.begin());
    const std::size_t previous=next-1U;
    const float start=channel.times[previous],end=channel.times[next];
    const float duration=std::max(1.0e-7f,end-start);
    const float t=std::clamp((time-start)/duration,0.0f,1.0f);
    if(channel.interpolation==AnimationInterpolation::Step) {
        const std::size_t offset=previous*components;
        for(std::size_t c=0;c<components;++c) output[c]=channel.values[offset+c];
        return;
    }
    if(channel.interpolation==AnimationInterpolation::CubicSpline) {
        const std::size_t stride=components*3U;
        const std::size_t outTangent=previous*stride+2U*components;
        const std::size_t value0=previous*stride+components;
        const std::size_t inTangent=next*stride;
        const std::size_t value1=next*stride+components;
        const float t2=t*t,t3=t2*t;
        const float h00=2.0f*t3-3.0f*t2+1.0f;
        const float h10=t3-2.0f*t2+t;
        const float h01=-2.0f*t3+3.0f*t2;
        const float h11=t3-t2;
        for(std::size_t c=0;c<components;++c) {
            output[c]=h00*channel.values[value0+c]+h10*duration*channel.values[outTangent+c]+
                      h01*channel.values[value1+c]+h11*duration*channel.values[inTangent+c];
        }
        return;
    }
    if(channel.target==AnimationTarget::Rotation&&components==4U) {
        const std::size_t offset0=previous*4U,offset1=next*4U;
        const Quaternion a{channel.values[offset0],channel.values[offset0+1U],
                           channel.values[offset0+2U],channel.values[offset0+3U]};
        const Quaternion b{channel.values[offset1],channel.values[offset1+1U],
                           channel.values[offset1+2U],channel.values[offset1+3U]};
        const Quaternion q=Quaternion::slerp(a,b,t);
        output[0]=q.x;output[1]=q.y;output[2]=q.z;output[3]=q.w;
        return;
    }
    const std::size_t offset0=previous*components,offset1=next*components;
    for(std::size_t c=0;c<components;++c)
        output[c]=channel.values[offset0+c]+(channel.values[offset1+c]-channel.values[offset0+c])*t;
}

} // namespace

bool evaluateAnimationPose(const ImportedModel& model,std::size_t animationIndex,
                           float timeSeconds,bool loop,std::vector<Matrix4>& worldMatrices) noexcept {
    if(!std::isfinite(timeSeconds)||model.nodes.size()>65535U) return false;
    const ImportedAnimation* animation=nullptr;
    if(animationIndex<model.animations.size()) animation=&model.animations[animationIndex];
    if(animationIndex>=model.animations.size()&&!model.animations.empty()) return false;

    std::vector<Vector3> translations,scales;
    std::vector<Quaternion> rotations;
    std::vector<bool> animated;
    translations.reserve(model.nodes.size());scales.reserve(model.nodes.size());
    rotations.reserve(model.nodes.size());animated.assign(model.nodes.size(),false);
    for(const auto& node:model.nodes) {
        translations.push_back(node.translation);
        rotations.push_back(node.rotation.normalized());
        scales.push_back(node.scale);
    }

    float sampleTime=std::max(0.0f,timeSeconds);
    if(animation&&animation->duration>1.0e-7f&&loop) {
        sampleTime=std::fmod(sampleTime,animation->duration);
        if(sampleTime<0.0f) sampleTime+=animation->duration;
    } else if(animation) {
        sampleTime=std::clamp(sampleTime,0.0f,animation->duration);
    }

    if(animation) for(const auto& channel:animation->channels) {
        if(channel.nodeIndex>=model.nodes.size()||channel.components<3U||
           (channel.target==AnimationTarget::Rotation&&channel.components!=4U)) continue;
        float values[4]{};
        sampleChannel(channel,sampleTime,values);
        const std::size_t index=channel.nodeIndex;
        if(channel.target==AnimationTarget::Translation)
            translations[index]={values[0],values[1],values[2]};
        else if(channel.target==AnimationTarget::Scale)
            scales[index]={values[0],values[1],values[2]};
        else
            rotations[index]=Quaternion{values[0],values[1],values[2],values[3]}.normalized();
        animated[index]=true;
    }

    std::vector<Matrix4> localMatrices(model.nodes.size(),Matrix4::identity());
    for(std::size_t i=0;i<model.nodes.size();++i) {
        const auto& node=model.nodes[i];
        if(node.hasMatrix&&!animated[i]) localMatrices[i]=node.matrix;
        else localMatrices[i]=Matrix4::translation(translations[i])*
                              Matrix4::rotation(rotations[i])*
                              Matrix4::scaling(scales[i]);
    }

    worldMatrices.assign(model.nodes.size(),Matrix4::identity());
    std::vector<std::uint8_t> visited(model.nodes.size(),0U);
    std::function<bool(std::size_t)> resolve=[&](std::size_t index) {
        if(visited[index]==2U) return true;
        if(visited[index]==1U) return false;
        visited[index]=1U;
        const int parent=model.nodes[index].parentIndex;
        if(parent>=0) {
            if(static_cast<std::size_t>(parent)>=model.nodes.size()||
               !resolve(static_cast<std::size_t>(parent))) return false;
            worldMatrices[index]=worldMatrices[static_cast<std::size_t>(parent)]*localMatrices[index];
        } else worldMatrices[index]=localMatrices[index];
        visited[index]=2U;
        return true;
    };
    for(std::size_t i=0;i<model.nodes.size();++i) if(!resolve(i)) return false;
    return true;
}

} // namespace kix
