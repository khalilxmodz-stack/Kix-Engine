#include "kix/render/Mesh.hpp"
#include <algorithm>
#include <cmath>
namespace kix {
namespace {
constexpr float pi=3.14159265358979323846f;
void addFace(Mesh& m,const Vector3& n,const Vector3& a,const Vector3& b,const Vector3& c,const Vector3& d){
    const std::uint32_t base=static_cast<std::uint32_t>(m.vertices.size());
    m.vertices.push_back({a,n,0,0});m.vertices.push_back({b,n,1,0});
    m.vertices.push_back({c,n,1,1});m.vertices.push_back({d,n,0,1});
    m.indices.insert(m.indices.end(),{base,base+1,base+2,base,base+2,base+3});
}
}
Mesh MeshFactory::cube(){
    Mesh m;m.vertices.reserve(24);m.indices.reserve(36);
    addFace(m,{0,0,1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1});
    addFace(m,{0,0,-1},{1,-1,-1},{-1,-1,-1},{-1,1,-1},{1,1,-1});
    addFace(m,{-1,0,0},{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1});
    addFace(m,{1,0,0},{1,-1,1},{1,-1,-1},{1,1,-1},{1,1,1});
    addFace(m,{0,1,0},{-1,1,1},{1,1,1},{1,1,-1},{-1,1,-1});
    addFace(m,{0,-1,0},{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1});return m;
}
Mesh MeshFactory::sphere(unsigned int slices,unsigned int stacks){
    slices=std::clamp(slices,3U,256U);stacks=std::clamp(stacks,2U,256U);
    Mesh m;m.vertices.reserve(static_cast<std::size_t>(slices+1U)*(stacks+1U));m.indices.reserve(static_cast<std::size_t>(slices)*stacks*6U);
    for(unsigned int y=0;y<=stacks;++y){
        const float v=static_cast<float>(y)/static_cast<float>(stacks),phi=v*pi;
        for(unsigned int x=0;x<=slices;++x){
            const float u=static_cast<float>(x)/static_cast<float>(slices),theta=u*2.0f*pi;
            const Vector3 n{std::sin(phi)*std::cos(theta),std::cos(phi),std::sin(phi)*std::sin(theta)};
            m.vertices.push_back({n,n,u,v});
        }
    }
    for(unsigned int y=0;y<stacks;++y)for(unsigned int x=0;x<slices;++x){
        const std::uint32_t a=y*(slices+1U)+x,b=a+slices+1U;
        m.indices.insert(m.indices.end(),{a,b,a+1U,a+1U,b,b+1U});
    }return m;
}
Mesh MeshFactory::plane(){
    Mesh m;m.vertices={{{-1,0,-1},{0,1,0},0,0},{{-1,0,1},{0,1,0},0,1},
                       {{1,0,1},{0,1,0},1,1},{{1,0,-1},{0,1,0},1,0}};
    m.indices={0,1,2,0,2,3};return m;
}
Mesh MeshFactory::cylinder(unsigned int segments){
    segments=std::clamp(segments,3U,256U);Mesh m;
    m.vertices.reserve(static_cast<std::size_t>(segments+1U)*4U+2U);m.indices.reserve(static_cast<std::size_t>(segments)*12U);
    for(unsigned int i=0;i<=segments;++i){
        const float a=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments),x=std::cos(a),z=std::sin(a),u=static_cast<float>(i)/static_cast<float>(segments);
        const Vector3 n{x,0,z};m.vertices.push_back({{x,-1,z},n,u,0});m.vertices.push_back({{x,1,z},n,u,1});
    }
    for(unsigned int i=0;i<segments;++i){const std::uint32_t b=i*2U,t=b+1U,nb=b+2U,nt=b+3U;m.indices.insert(m.indices.end(),{b,t,nt,b,nt,nb});}
    const std::uint32_t tc=static_cast<std::uint32_t>(m.vertices.size());m.vertices.push_back({{0,1,0},{0,1,0},.5f,.5f});
    const std::uint32_t tr=static_cast<std::uint32_t>(m.vertices.size());
    for(unsigned int i=0;i<segments;++i){const float a=2*pi*static_cast<float>(i)/static_cast<float>(segments);m.vertices.push_back({{std::cos(a),1,std::sin(a)},{0,1,0},.5f+.5f*std::cos(a),.5f+.5f*std::sin(a)});}
    const std::uint32_t bc=static_cast<std::uint32_t>(m.vertices.size());m.vertices.push_back({{0,-1,0},{0,-1,0},.5f,.5f});
    const std::uint32_t br=static_cast<std::uint32_t>(m.vertices.size());
    for(unsigned int i=0;i<segments;++i){const float a=2*pi*static_cast<float>(i)/static_cast<float>(segments);m.vertices.push_back({{std::cos(a),-1,std::sin(a)},{0,-1,0},.5f+.5f*std::cos(a),.5f+.5f*std::sin(a)});}
    for(unsigned int i=0;i<segments;++i){const std::uint32_t n=(i+1U)%segments;m.indices.insert(m.indices.end(),{tc,tr+n,tr+i,bc,br+i,br+n});}
    return m;
}
Mesh MeshFactory::cone(unsigned int segments){
    segments=std::clamp(segments,3U,64U);
    Mesh m;
    m.vertices.reserve(static_cast<std::size_t>(segments)*3U+1U);
    m.indices.reserve(static_cast<std::size_t>(segments)*6U);
    const Vector3 apex{0.0f,1.0f,0.0f};
    for(unsigned int i=0;i<segments;++i) {
        const float a0=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments);
        const float a1=2.0f*pi*static_cast<float>(i+1U)/static_cast<float>(segments);
        const Vector3 p0{std::cos(a0),-1.0f,std::sin(a0)};
        const Vector3 p1{std::cos(a1),-1.0f,std::sin(a1)};
        const Vector3 normal=Vector3::cross(apex-p0,p1-p0).normalized();
        const std::uint32_t base=static_cast<std::uint32_t>(m.vertices.size());
        const float u0=static_cast<float>(i)/static_cast<float>(segments);
        const float u1=static_cast<float>(i+1U)/static_cast<float>(segments);
        m.vertices.push_back({p0,normal,u0,0.0f});
        m.vertices.push_back({apex,normal,(u0+u1)*0.5f,1.0f});
        m.vertices.push_back({p1,normal,u1,0.0f});
        m.indices.insert(m.indices.end(),{base,base+1U,base+2U});
    }
    const std::uint32_t center=static_cast<std::uint32_t>(m.vertices.size());
    m.vertices.push_back({{0.0f,-1.0f,0.0f},{0.0f,-1.0f,0.0f},0.5f,0.5f});
    const std::uint32_t ring=static_cast<std::uint32_t>(m.vertices.size());
    for(unsigned int i=0;i<segments;++i) {
        const float angle=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments);
        m.vertices.push_back({{std::cos(angle),-1.0f,std::sin(angle)},{0.0f,-1.0f,0.0f},
                              0.5f+0.5f*std::cos(angle),0.5f+0.5f*std::sin(angle)});
    }
    for(unsigned int i=0;i<segments;++i) {
        const std::uint32_t next=(i+1U)%segments;
        m.indices.insert(m.indices.end(),{center,ring+next,ring+i});
    }
    return m;
}
} // namespace kix
