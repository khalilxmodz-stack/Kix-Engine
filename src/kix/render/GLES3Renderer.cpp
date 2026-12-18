#include "kix/render/GLES3Renderer.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <climits>
#include <string>
#include <vector>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace kix {
namespace {
GLuint compileShader(GLenum type,const char* source,std::string* error) {
    const GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=GL_FALSE;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(ok==GL_FALSE) {
        GLint size=0;
        glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&size);
        std::string log(static_cast<std::size_t>(size>1?size:1),'\0');
        glGetShaderInfoLog(shader,size,nullptr,log.data());
        if(error) *error=log;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
GLuint linkProgram(const char* vertexSource,const char* fragmentSource,std::string* error) {
    const GLuint vertex=compileShader(GL_VERTEX_SHADER,vertexSource,error);
    if(!vertex) return 0;
    const GLuint fragment=compileShader(GL_FRAGMENT_SHADER,fragmentSource,error);
    if(!fragment) { glDeleteShader(vertex); return 0; }
    const GLuint program=glCreateProgram();
    glAttachShader(program,vertex);
    glAttachShader(program,fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked=GL_FALSE;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(linked==GL_FALSE) {
        GLint size=0;
        glGetProgramiv(program,GL_INFO_LOG_LENGTH,&size);
        std::string log(static_cast<std::size_t>(size>1?size:1),'\0');
        glGetProgramInfoLog(program,size,nullptr,log.data());
        if(error) *error=log;
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

Matrix4 makeLookAt(const Vector3& eye,const Vector3& target,const Vector3& upHint={0,1,0}) {
    Vector3 f=(target-eye).normalized(); if(f.lengthSquared()<1.0e-8f)f={0,0,-1};
    Vector3 r=Vector3::cross(f,upHint).normalized();
    if(r.lengthSquared()<1.0e-8f) {
        const Vector3 fallback=std::abs(f.y)<0.9f?Vector3{0,1,0}:Vector3{0,0,1};
        r=Vector3::cross(f,fallback).normalized();
    }
    const Vector3 u=Vector3::cross(r,f).normalized(); Matrix4 m=Matrix4::identity();
    m.at(0,0)=r.x;m.at(0,1)=r.y;m.at(0,2)=r.z;m.at(0,3)=-Vector3::dot(r,eye);
    m.at(1,0)=u.x;m.at(1,1)=u.y;m.at(1,2)=u.z;m.at(1,3)=-Vector3::dot(u,eye);
    m.at(2,0)=-f.x;m.at(2,1)=-f.y;m.at(2,2)=-f.z;m.at(2,3)=Vector3::dot(f,eye);
    return m;
}
Matrix4 makeOrtho(float l,float r,float b,float t,float n,float f) {
    Matrix4 m=Matrix4::identity();m.at(0,0)=2/(r-l);m.at(1,1)=2/(t-b);m.at(2,2)=-2/(f-n);
    m.at(0,3)=-(r+l)/(r-l);m.at(1,3)=-(t+b)/(t-b);m.at(2,3)=-(f+n)/(f-n);return m;
}
Matrix4 lightVP(const SceneDocument& s) {
    const Vector3 center{s.camera.target().x,0.0f,s.camera.target().z};
    const Vector3 direction=Vector3{0.48f,0.82f,0.31f}.normalized();
    return makeOrtho(-24,24,-24,24,0.1f,90.0f)*makeLookAt(center+direction*38.0f,center);
}
Matrix4 modelFor(const SceneObjectSpec& o,float time) {
    Vector3 degrees=o.rotationDegrees+o.rotatePerSecondDegrees*time;
    if(o.spin&&o.rotatePerSecondDegrees.lengthSquared()<1.0e-8f)degrees.y+=time*45.0f;
    const Quaternion q=Quaternion::fromEulerRadians(degrees*(3.1415926535f/180.0f));
    return Matrix4::translation(o.position+o.movePerSecond*time)*Matrix4::rotation(q)*Matrix4::scaling(o.scale);
}

struct UiVertex { float x,y,r,g,b,a; };
struct GridVertex { float x,y,z,r,g,b; };
using Glyph=std::array<std::uint8_t,7>;
Glyph glyph(char c) {
    switch(c) {
        case 'A': return {14,17,17,31,17,17,17};
        case 'B': return {30,17,17,30,17,17,30};
        case 'C': return {14,17,16,16,16,17,14};
        case 'D': return {30,17,17,17,17,17,30};
        case 'E': return {31,16,16,30,16,16,31};
        case 'F': return {31,16,16,30,16,16,16};
        case 'G': return {14,17,16,23,17,17,15};
        case 'H': return {17,17,17,31,17,17,17};
        case 'I': return {14,4,4,4,4,4,14};
        case 'J': return {7,2,2,2,18,18,12};
        case 'K': return {17,18,20,24,20,18,17};
        case 'L': return {16,16,16,16,16,16,31};
        case 'M': return {17,27,21,21,17,17,17};
        case 'N': return {17,25,21,19,17,17,17};
        case 'O': return {14,17,17,17,17,17,14};
        case 'P': return {30,17,17,30,16,16,16};
        case 'Q': return {14,17,17,17,21,18,13};
        case 'R': return {30,17,17,30,20,18,17};
        case 'S': return {15,16,16,14,1,1,30};
        case 'T': return {31,4,4,4,4,4,4};
        case 'U': return {17,17,17,17,17,17,14};
        case 'V': return {17,17,17,17,17,10,4};
        case 'W': return {17,17,17,21,21,21,10};
        case 'X': return {17,17,10,4,10,17,17};
        case 'Y': return {17,17,10,4,4,4,4};
        case 'Z': return {31,1,2,4,8,16,31};
        case '0': return {14,17,19,21,25,17,14};
        case '1': return {4,12,4,4,4,4,14};
        case '2': return {14,17,1,2,4,8,31};
        case '3': return {30,1,1,14,1,1,30};
        case '4': return {2,6,10,18,31,2,2};
        case '5': return {31,16,16,30,1,1,30};
        case '6': return {14,16,16,30,17,17,14};
        case '7': return {31,1,2,4,8,8,8};
        case '8': return {14,17,17,14,17,17,14};
        case '9': return {14,17,17,15,1,1,14};
        case ':': return {0,4,4,0,4,4,0};
        case '-': return {0,0,0,31,0,0,0};
        case '.': return {0,0,0,0,0,12,12};
        case '<': return {8,4,2,1,2,4,8};
        case '>': return {2,4,8,16,8,4,2};
        default: return {0,0,0,0,0,0,0};
    }
}
std::string upper(std::string value) {
    for(char& c:value) if(c>='a'&&c<='z') c=static_cast<char>(c-'a'+'A');
    return value;
}
void addRect(std::vector<UiVertex>& out,float x,float y,float w,float h,
             float r,float g,float b,float a,int screenWidth,int screenHeight) {
    if(w<=0.0f||h<=0.0f) return;
    const float left=2.0f*x/static_cast<float>(screenWidth)-1.0f;
    const float right=2.0f*(x+w)/static_cast<float>(screenWidth)-1.0f;
    const float top=1.0f-2.0f*y/static_cast<float>(screenHeight);
    const float bottom=1.0f-2.0f*(y+h)/static_cast<float>(screenHeight);
    const UiVertex tl{left,top,r,g,b,a},tr{right,top,r,g,b,a};
    const UiVertex br{right,bottom,r,g,b,a},bl{left,bottom,r,g,b,a};
    out.insert(out.end(),{tl,bl,br,tl,br,tr});
}
void addCircle(std::vector<UiVertex>& out,float cx,float cy,float radius,
               float r,float g,float b,float a,int screenWidth,int screenHeight) {
    constexpr int segments=28;
    const auto vertex=[&](float x,float y) {
        return UiVertex{2.0f*x/static_cast<float>(screenWidth)-1.0f,
                        1.0f-2.0f*y/static_cast<float>(screenHeight),r,g,b,a};
    };
    const UiVertex center=vertex(cx,cy);
    for(int i=0;i<segments;++i) {
        const float a0=6.28318530718f*static_cast<float>(i)/segments;
        const float a1=6.28318530718f*static_cast<float>(i+1)/segments;
        out.push_back(center);
        out.push_back(vertex(cx+std::cos(a0)*radius,cy+std::sin(a0)*radius));
        out.push_back(vertex(cx+std::cos(a1)*radius,cy+std::sin(a1)*radius));
    }
}
void addText(std::vector<UiVertex>& out,const std::string& value,float x,float y,
             float scale,float r,float g,float b,int screenWidth,int screenHeight) {
    float cursor=x;
    for(char c:upper(value)) {
        const Glyph rows=glyph(c);
        for(int row=0;row<7;++row) {
            for(int col=0;col<5;++col) {
                if((rows[static_cast<std::size_t>(row)]&(1U<<(4-col)))!=0) {
                    addRect(out,cursor+static_cast<float>(col)*scale,
                            y+static_cast<float>(row)*scale,scale,scale,r,g,b,1.0f,
                            screenWidth,screenHeight);
                }
            }
        }
        cursor+=6.0f*scale;
    }
}
std::string vectorLabel(const char* prefix,const Vector3& value) {
    char text[80]{};
    std::snprintf(text,sizeof(text),"%s %.1f %.1f %.1f",prefix,
                  static_cast<double>(value.x),static_cast<double>(value.y),static_cast<double>(value.z));
    return text;
}
const char* typeLabel(int type) {
    switch(type) {
        case 1: return "SPHERE";
        case 2: return "PLANE";
        case 3: return "CYLINDER";
        default: return "CUBE";
    }
}
}

int GLES3Renderer::rightPanelWidth() const noexcept {
    return runtimeMode_?0:std::min(230,std::max(184,width_/3));
}

bool GLES3Renderer::uploadMesh(GpuMesh& target,const Mesh& mesh) {
    if(!mesh.valid()||mesh.indices.size()>static_cast<std::size_t>(INT_MAX)) return false;
    std::vector<float> vertexData;
    constexpr std::size_t floatsPerVertex=16U;
    vertexData.reserve(mesh.vertices.size()*floatsPerVertex);
    for(const Vertex& vertex:mesh.vertices) {
        vertexData.insert(vertexData.end(),{vertex.position.x,vertex.position.y,vertex.position.z,
                                             vertex.normal.x,vertex.normal.y,vertex.normal.z,vertex.u,vertex.v,
                                             vertex.joints[0],vertex.joints[1],vertex.joints[2],vertex.joints[3],
                                             vertex.weights[0],vertex.weights[1],vertex.weights[2],vertex.weights[3]});
    }
    glGenVertexArrays(1,&target.vao);
    glBindVertexArray(target.vao);
    glGenBuffers(1,&target.vertexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER,target.vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertexData.size()*sizeof(float)),
                 vertexData.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&target.indexBuffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,target.indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.indices.size()*sizeof(std::uint32_t)),
                 mesh.indices.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    const GLsizei stride=static_cast<GLsizei>(floatsPerVertex*sizeof(float));
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride,nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(3U*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(6U*sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(8U*sizeof(float)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(12U*sizeof(float)));
    glBindVertexArray(0);
    target.indexCount=static_cast<int>(mesh.indices.size());
    return glGetError()==GL_NO_ERROR;
}
void GLES3Renderer::uploadSkinPalette(const std::vector<Matrix4>* palette) {
    const bool enabled=palette&&!palette->empty()&&palette->size()<=256U&&jointPaletteTexture_!=0;
    glUniform1i(skinEnabledLocation_,enabled?1:0);
    if(!enabled) { glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,0);return; }
    std::vector<float> pixels(palette->size()*16U);
    for(std::size_t joint=0;joint<palette->size();++joint) {
        for(int column=0;column<4;++column) for(int row=0;row<4;++row)
            pixels[joint*16U+static_cast<std::size_t>(column)*4U+static_cast<std::size_t>(row)]=
                (*palette)[joint].at(row,column);
    }
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D,jointPaletteTexture_);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,4,static_cast<GLsizei>(palette->size()),
                    GL_RGBA,GL_FLOAT,pixels.data());
    glUniform1i(jointPaletteLocation_,3);
    glUniform1i(jointCountLocation_,static_cast<GLint>(palette->size()));
}
void GLES3Renderer::shutdownMesh(GpuMesh& mesh) noexcept {
    if(mesh.indexBuffer) glDeleteBuffers(1,&mesh.indexBuffer);
    if(mesh.vertexBuffer) glDeleteBuffers(1,&mesh.vertexBuffer);
    if(mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
    mesh=GpuMesh{};
}

bool GLES3Renderer::createEnvironmentMap(std::string* error) {
    constexpr int size=128;glGenTextures(1,&environmentCube_);glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);
    const Vector3 sun=Vector3{0.48f,0.82f,0.31f}.normalized();
    for(int face=0;face<6;++face) {
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size*size*4));
        for(int y=0;y<size;++y)for(int x=0;x<size;++x) {
            const float u=2.0f*(static_cast<float>(x)+0.5f)/size-1.0f;
            const float v=2.0f*(static_cast<float>(y)+0.5f)/size-1.0f;Vector3 d;
            switch(face){case 0:d={1,-v,-u};break;case 1:d={-1,-v,u};break;case 2:d={u,1,v};break;
                case 3:d={u,-1,-v};break;case 4:d={u,-v,1};break;default:d={-u,-v,-1};break;}
            d=d.normalized();std::array<float,3> color{};
            if(d.y>=0.0f) {
                const float h=std::clamp(d.y,0.0f,1.0f);
                color={0.16f+0.48f*h,0.24f+0.54f*h,0.37f+0.59f*h};
            } else {
                const float g=std::clamp(1.0f+d.y,0.0f,1.0f);
                color={0.12f+0.24f*g,0.13f+0.25f*g,0.15f+0.28f*g};
            }
            const float sunGlow=std::pow(std::max(Vector3::dot(d,sun),0.0f),220.0f)*2.8f;
            const float keyPanel=std::pow(std::max(Vector3::dot(d,Vector3{-0.62f,0.54f,0.57f}.normalized()),0.0f),46.0f)*2.2f;
            const float fillPanel=std::pow(std::max(Vector3::dot(d,Vector3{0.70f,0.34f,-0.62f}.normalized()),0.0f),34.0f)*1.55f;
            const float rimPanel=std::pow(std::max(Vector3::dot(d,Vector3{0.04f,0.18f,0.98f}.normalized()),0.0f),64.0f)*1.8f;
            const float horizon=std::pow(std::max(0.0f,1.0f-std::abs(d.y+0.04f)*7.0f),5.0f)*0.12f;
            color[0]+=sunGlow+keyPanel*1.0f+fillPanel*0.92f+rimPanel*0.72f+horizon;
            color[1]+=sunGlow*0.86f+keyPanel*0.96f+fillPanel*0.98f+rimPanel*0.84f+horizon;
            color[2]+=sunGlow*0.68f+keyPanel*0.90f+fillPanel*1.08f+rimPanel*1.0f+horizon;
            const std::size_t i=static_cast<std::size_t>((y*size+x)*4);
            for(int k=0;k<3;++k)pixels[i+static_cast<std::size_t>(k)]=static_cast<std::uint8_t>(std::clamp(color[static_cast<std::size_t>(k)]*255.0f,0.0f,255.0f));
            pixels[i+3]=255;
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+static_cast<GLenum>(face),0,GL_RGBA,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);glBindTexture(GL_TEXTURE_CUBE_MAP,0);
    if(!environmentCube_||glGetError()!=GL_NO_ERROR){if(error)*error="Could not create environment cubemap";return false;}
    return true;
}
bool GLES3Renderer::loadTexturePPM(const std::string& name,const std::string& source,std::string* error) {
    if(name.empty()||source.empty()||source.size()>4U*1024U*1024U) {
        if(error)*error="Invalid texture source";return false;
    }
    std::istringstream input(source);
    auto token=[&]() {
        std::string value;
        while(input>>value) {
            if(!value.empty()&&value[0]=='#') { std::string comment;std::getline(input,comment);continue; }
            return value;
        }
        return std::string{};
    };
    if(token()!="P3") { if(error)*error="Texture must be ASCII PPM (P3)";return false; }
    int w=0,h=0,maxv=0;
    try { w=std::stoi(token());h=std::stoi(token());maxv=std::stoi(token()); }
    catch(...) { if(error)*error="Invalid PPM header";return false; }
    if(w<1||h<1||w>2048||h>2048||maxv<1||maxv>255) { if(error)*error="Unsupported PPM dimensions";return false; }
    const std::size_t count=static_cast<std::size_t>(w)*static_cast<std::size_t>(h);
    if(count>4U*1024U*1024U) { if(error)*error="Texture is too large";return false; }
    std::vector<std::uint8_t> rgb(count*3U);
    try {
        for(auto& channel:rgb) {
            const int value=std::stoi(token());
            if(value<0||value>maxv) throw std::out_of_range("ppm pixel");
            channel=static_cast<std::uint8_t>(value*255/maxv);
        }
    } catch(...) { if(error)*error="Incomplete PPM pixels";return false; }
    GLuint texture=0;glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D);
    const GLenum err=glGetError();glBindTexture(GL_TEXTURE_2D,0);
    if(!texture||err!=GL_NO_ERROR) { if(texture)glDeleteTextures(1,&texture);if(error)*error="OpenGL texture upload failed";return false; }
    const auto old=textures_.find(name);
    if(old!=textures_.end())glDeleteTextures(1,&old->second);
    textures_[name]=texture;
    if(error)error->clear();
    return true;
}

bool GLES3Renderer::loadModel(const std::string& name,const ImportedModel& model,std::string* error) {
    if(name.empty()||model.primitives.empty()) {
        if(error)*error="Model key and at least one triangle primitive are required";
        return false;
    }
    GpuModel candidate;
    candidate.textures.assign(model.images.size(),0U);
    std::vector<bool> usedImages(model.images.size(),false);
    for(const ImportedMaterial& material:model.materials) {
        if(material.baseColorImage>=0&&
           static_cast<std::size_t>(material.baseColorImage)<usedImages.size())
            usedImages[static_cast<std::size_t>(material.baseColorImage)]=true;
    }

    // Only upload images actually used by base-colour materials. A glTF can carry
    // many normal/roughness maps that this renderer does not sample yet.
    for(std::size_t imageIndex=0;imageIndex<model.images.size();++imageIndex) {
        if(!usedImages[imageIndex])continue;
        const ImportedImage& image=model.images[imageIndex];
        if(image.width<=0||image.height<=0||
           image.rgba.size()!=static_cast<std::size_t>(image.width)*
                              static_cast<std::size_t>(image.height)*4U)continue;
        GLuint texture=0;
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,
                     GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glGenerateMipmap(GL_TEXTURE_2D);
        const GLenum textureError=glGetError();
        if(!texture||textureError!=GL_NO_ERROR) {
            if(texture)glDeleteTextures(1,&texture);
            // A failed optional texture must not make the whole car disappear.
            glBindTexture(GL_TEXTURE_2D,0);
            continue;
        }
        candidate.textures[imageIndex]=texture;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT,4);
    candidate.primitives.reserve(model.primitives.size());
    std::size_t skippedPrimitives=0;
    for(std::size_t i=0;i<model.primitives.size();++i) {
        const ImportedPrimitive& primitive=model.primitives[i];
        GpuModelPrimitive gpu;
        if(!uploadMesh(gpu.mesh,primitive.mesh)) {
            shutdownMesh(gpu.mesh);
            ++skippedPrimitives;
            while(glGetError()!=GL_NO_ERROR) {}
            continue;
        }
        if(primitive.materialIndex<model.materials.size()) {
            const auto& material=model.materials[primitive.materialIndex];
            gpu.material=material.material;
            if(material.baseColorImage>=0&&
               static_cast<std::size_t>(material.baseColorImage)<candidate.textures.size())
                gpu.textureIndex=material.baseColorImage;
        }
        gpu.nodeIndex=primitive.nodeIndex;
        gpu.skinIndex=primitive.skinIndex;
        gpu.vehicleWheelIndex=primitive.vehicleWheelIndex;
        gpu.vehicleWheelCenter=primitive.vehicleWheelCenter;
        gpu.vehicleSteeringWheel=primitive.vehicleSteeringWheel;
        candidate.primitives.push_back(std::move(gpu));
    }
    if(candidate.primitives.empty()) {
        for(auto id:candidate.textures)if(id)glDeleteTextures(1,&id);
        if(error)*error="Every imported mesh failed to upload to OpenGL";
        return false;
    }
    candidate.rig.modelTransform=model.modelTransform;
    candidate.rig.modelTransform=model.modelTransform;
    candidate.rig.nodes=model.nodes;
    candidate.rig.skins=model.skins;
    candidate.rig.animations=model.animations;
    const std::size_t uploadedImages=static_cast<std::size_t>(std::count_if(
        candidate.textures.begin(),candidate.textures.end(),[](GLuint texture){return texture!=0U;}));
    std::fprintf(stderr,"KIX_GPU_MODEL_READY: name=%s primitives=%zu/%zu textures=%zu/%zu skipped=%zu\\n",
                 name.c_str(),candidate.primitives.size(),model.primitives.size(),
                 uploadedImages,model.images.size(),skippedPrimitives);
    const auto old=models_.find(name);
    if(old!=models_.end()) {
        for(auto& primitive:old->second.primitives)shutdownMesh(primitive.mesh);
        for(auto id:old->second.textures)if(id)glDeleteTextures(1,&id);
        models_.erase(old);
    }
    models_.emplace(name,std::move(candidate));
    if(error)error->clear();
    return true;
}

bool GLES3Renderer::createReflectionProbe(std::string* error) {
    glGenTextures(1,&reflectionCube_);
    glBindTexture(GL_TEXTURE_CUBE_MAP,reflectionCube_);
    for(int face=0;face<6;++face) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+static_cast<GLenum>(face),0,GL_RGBA8,
                     reflectionResolution_,reflectionResolution_,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&reflectionFramebuffer_);
    glGenRenderbuffers(1,&reflectionDepthBuffer_);
    glBindRenderbuffer(GL_RENDERBUFFER,reflectionDepthBuffer_);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,reflectionResolution_,reflectionResolution_);
    glBindFramebuffer(GL_FRAMEBUFFER,reflectionFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_CUBE_MAP_POSITIVE_X,
                            reflectionCube_,0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,reflectionDepthBuffer_);
    const GLenum draw=GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1,&draw);
    const GLenum status=glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glBindRenderbuffer(GL_RENDERBUFFER,0);
    glBindTexture(GL_TEXTURE_CUBE_MAP,0);
    if(status!=GL_FRAMEBUFFER_COMPLETE||!reflectionCube_||!reflectionFramebuffer_||!reflectionDepthBuffer_) {
        if(error)*error="Dynamic reflection probe framebuffer unavailable: "+std::to_string(status);
        if(reflectionDepthBuffer_)glDeleteRenderbuffers(1,&reflectionDepthBuffer_);
        if(reflectionFramebuffer_)glDeleteFramebuffers(1,&reflectionFramebuffer_);
        if(reflectionCube_)glDeleteTextures(1,&reflectionCube_);
        reflectionDepthBuffer_=reflectionFramebuffer_=reflectionCube_=0;
        return false;
    }
    if(error)error->clear();
    return true;
}

void GLES3Renderer::captureReflectionProbe(const SceneDocument& scene,float elapsedSeconds) {
    if(!reflectionCube_||!reflectionFramebuffer_||!reflectionDepthBuffer_)return;
    const SceneObjectSpec* reflective=nullptr;
    for(const auto& object:scene.objects) {
        if(object.vehicleEnabled) { reflective=&object;break; }
    }
    if(!reflective)return;

    static const std::array<Vector3,6> directions={{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}
    }};
    static const std::array<Vector3,6> upVectors={{
        {0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}
    }};
    if(reflectionFace_==0)reflectionProbePosition_=reflective->position+Vector3{0,0.30f,0};

    const Matrix4 view=makeLookAt(reflectionProbePosition_,
                                  reflectionProbePosition_+directions[static_cast<std::size_t>(reflectionFace_)],
                                  upVectors[static_cast<std::size_t>(reflectionFace_)]);
    const Matrix4 probeProjection=Matrix4::perspective(1.57079632679f,1.0f,0.08f,85.0f);
    glBindFramebuffer(GL_FRAMEBUFFER,reflectionFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_CUBE_MAP_POSITIVE_X+static_cast<GLenum>(reflectionFace_),reflectionCube_,0);
    const GLenum draw=GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1,&draw);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        reflectionReady_=false;
        reflectionFace_=0;
        return;
    }
    glViewport(0,0,reflectionResolution_,reflectionResolution_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClearColor(0.08f,0.10f,0.13f,1.0f);
    glClearDepthf(1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    if(scene.skyboxEnabled&&skyboxProgram_&&meshes_[0].vao) {
        Matrix4 skyView=view;
        skyView.at(0,3)=0.0f;skyView.at(1,3)=0.0f;skyView.at(2,3)=0.0f;
        const Matrix4 vp=probeProjection*skyView;
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glUseProgram(skyboxProgram_);
        glUniformMatrix4fv(skyboxViewProjectionLocation_,1,GL_FALSE,vp.data());
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);
        glUniform1i(skyboxEnvironmentLocation_,1);
        glBindVertexArray(meshes_[0].vao);
        glDrawElements(GL_TRIANGLES,meshes_[0].indexCount,GL_UNSIGNED_INT,nullptr);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
    }

    glUseProgram(program_);
    glUniform3f(cameraLocation_,reflectionProbePosition_.x,reflectionProbePosition_.y,reflectionProbePosition_.z);
    const Matrix4 light=lightVP(scene);
    glUniformMatrix4fv(lightViewProjectionLocation_,1,GL_FALSE,light.data());
    glUniform1i(shadowsEnabledLocation_,shadowsReady_?1:0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,shadowTexture_);
    glUniform1i(shadowMapLocation_,0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);
    glUniform1i(environmentMapLocation_,1);
    glUniform1i(hasTextureLocation_,0);
    glUniform1i(albedoTextureLocation_,2);

    // Capture the static world around the vehicle, but never sample the probe while
    // writing it and never reflect the vehicle into its own cubemap.
    const auto drawPart=[&](const GpuMesh& mesh,const Material& material,GLuint texture,
                            const Matrix4& model) {
        if(!mesh.vao)return;
        const Matrix4 mvp=probeProjection*view*model;
        glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mvp.data());
        glUniformMatrix4fv(modelLocation_,1,GL_FALSE,model.data());
        glUniform3f(colorLocation_,material.baseColor.x,material.baseColor.y,material.baseColor.z);
        glUniform1f(roughnessLocation_,material.roughness);
        glUniform1f(metallicLocation_,material.metallic);
        glUniform1i(hasTextureLocation_,texture?1:0);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,texture);
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES,mesh.indexCount,GL_UNSIGNED_INT,nullptr);
    };

    // A broad ground receiver makes nearby scenery readable in the vehicle paint.
    const Matrix4 groundModel=Matrix4::translation({reflectionProbePosition_.x,-1.0f,reflectionProbePosition_.z})*
                              Matrix4::scaling({500.0f,1.0f,500.0f});
    Material groundMaterial;
    groundMaterial.baseColor={0.56f,0.62f,0.67f};
    groundMaterial.roughness=0.35f;
    groundMaterial.metallic=0.05f;
    drawPart(meshes_[2],groundMaterial,0,groundModel);

    for(const auto& object:scene.objects) {
        if(object.vehicleEnabled)continue;
        const Matrix4 model=modelFor(object,elapsedSeconds);
        const auto imported=models_.find(object.modelPath);
        if(!object.modelPath.empty()&&imported!=models_.end()) {
            for(const auto& primitive:imported->second.primitives) {
                GLuint texture=0;
                if(primitive.textureIndex>=0&&
                   static_cast<std::size_t>(primitive.textureIndex)<imported->second.textures.size())
                    texture=imported->second.textures[static_cast<std::size_t>(primitive.textureIndex)];
                drawPart(primitive.mesh,primitive.material,texture,model);
            }
        } else {
            const std::size_t meshIndex=static_cast<std::size_t>(object.type);
            if(meshIndex>=meshes_.size())continue;
            GLuint texture=0;
            if(!object.textureName.empty()) {
                const auto found=textures_.find(object.textureName);
                if(found!=textures_.end())texture=found->second;
            }
            drawPart(meshes_[meshIndex],object.material,texture,model);
        }
    }

    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glViewport(0,0,width_,height_);
    glDepthFunc(GL_LEQUAL);
    if(++reflectionFace_>=6) {
        reflectionFace_=0;
        glBindTexture(GL_TEXTURE_CUBE_MAP,reflectionCube_);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        glBindTexture(GL_TEXTURE_CUBE_MAP,0);
        reflectionReady_=true;
    }
}

bool GLES3Renderer::createShadowMap(std::string* error) {
    static const char* vs="#version 300 es\nlayout(location=0) in vec3 aPosition;uniform mat4 uModel;uniform mat4 uLightViewProjection;void main(){gl_Position=uLightViewProjection*uModel*vec4(aPosition,1.0);}\n";
    static const char* fs="#version 300 es\nprecision highp float;void main(){}\n";
    shadowProgram_=linkProgram(vs,fs,error);if(!shadowProgram_)return false;
    shadowModelLocation_=glGetUniformLocation(shadowProgram_,"uModel");
    shadowViewProjectionLocation_=glGetUniformLocation(shadowProgram_,"uLightViewProjection");
    glGenTextures(1,&shadowTexture_);glBindTexture(GL_TEXTURE_2D,shadowTexture_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,shadowResolution_,shadowResolution_,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&shadowFramebuffer_);glBindFramebuffer(GL_FRAMEBUFFER,shadowFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTexture_,0);
    const GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
    const GLenum status=glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindTexture(GL_TEXTURE_2D,0);
    if(status!=GL_FRAMEBUFFER_COMPLETE){if(error)*error="Shadow framebuffer incomplete: "+std::to_string(status);return false;}
    shadowsReady_=true;return true;
}
bool GLES3Renderer::initialize(std::string* error) {
    static const char* vertexSource=
        "#version 300 es\nlayout(location=0) in vec3 aPosition;layout(location=1) in vec3 aNormal;layout(location=2) in vec2 aUV;"
        "layout(location=3) in vec4 aJoints;layout(location=4) in vec4 aWeights;"
        "uniform mat4 uMvp;uniform mat4 uModel;uniform mat4 uLightViewProjection;"
        "uniform sampler2D uJointPalette;uniform int uJointCount;uniform int uSkinEnabled;"
        "out vec3 vWorldPosition;out vec3 vWorldNormal;out vec4 vLightPosition;out vec2 vUV;"
        "mat4 jointMatrix(int index){return mat4(texelFetch(uJointPalette,ivec2(0,index),0),"
        "texelFetch(uJointPalette,ivec2(1,index),0),texelFetch(uJointPalette,ivec2(2,index),0),"
        "texelFetch(uJointPalette,ivec2(3,index),0));}"
        "void main(){vec4 localPosition=vec4(aPosition,1.0);vec3 localNormal=aNormal;"
        "if(uSkinEnabled!=0){mat4 skin=mat4(0.0);float total=0.0;"
        "for(int i=0;i<4;++i){int j=int(aJoints[i]+0.5);float w=aWeights[i];"
        "if(w>0.0&&j>=0&&j<uJointCount){skin+=jointMatrix(j)*w;total+=w;}}"
        "if(total>0.0001){skin/=total;localPosition=skin*localPosition;localNormal=mat3(skin)*localNormal;}}"
        "vec4 world=uModel*localPosition;vWorldPosition=world.xyz;vUV=aUV;"
        "vWorldNormal=normalize(mat3(transpose(inverse(uModel)))*localNormal);vLightPosition=uLightViewProjection*world;"
        "gl_Position=uMvp*localPosition;}\n";
    static const char* fragmentSource=
        "#version 300 es\nprecision highp float;in vec3 vWorldPosition;in vec3 vWorldNormal;in vec4 vLightPosition;in vec2 vUV;"
        "uniform vec3 uColor;uniform vec3 uCameraPosition;uniform float uRoughness;uniform float uMetallic;uniform sampler2D uAlbedoTexture;uniform int uHasTexture;"
        "uniform sampler2D uShadowMap;uniform samplerCube uEnvironment;uniform int uShadowsEnabled;"
        "out vec4 outColor;const float PI=3.14159265359;"
        "vec3 fresnelSchlick(float c,vec3 f0){return f0+(1.0-f0)*pow(clamp(1.0-c,0.0,1.0),5.0);}"
        "float distributionGGX(vec3 N,vec3 H,float r){float a=r*r,a2=a*a,n=max(dot(N,H),0.0);float d=n*n*(a2-1.0)+1.0;return a2/max(PI*d*d,0.0001);}"
        "float geometrySchlick(float n,float r){float k=(r+1.0)*(r+1.0)/8.0;return n/max(n*(1.0-k)+k,0.0001);}"
        "float shadowVisibility(vec3 N,vec3 L){if(uShadowsEnabled==0)return 1.0;vec3 p=vLightPosition.xyz/max(vLightPosition.w,0.0001);p=p*0.5+0.5;"
        "if(p.z<0.0||p.z>1.0||p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0)return 1.0;"
        "float bias=max(0.0018*(1.0-dot(N,L)),0.00045);vec2 texel=1.0/vec2(textureSize(uShadowMap,0));float visible=0.0;"
        "for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y){float closest=texture(uShadowMap,p.xy+vec2(float(x),float(y))*texel).r;visible+=(p.z-bias<=closest)?1.0:0.0;}return visible/9.0;}"
        "void main(){vec3 N=normalize(vWorldNormal),V=normalize(uCameraPosition-vWorldPosition),L=normalize(vec3(0.48,0.82,0.31)),H=normalize(V+L);"
        "float r=clamp(uRoughness,0.045,1.0),m=clamp(uMetallic,0.0,1.0),nl=max(dot(N,L),0.0),nv=max(dot(N,V),0.001);vec3 albedo=uColor;if(uHasTexture!=0)albedo*=texture(uAlbedoTexture,vUV*4.0).rgb;"
        "vec3 f0=mix(vec3(0.04),albedo,m),F=fresnelSchlick(max(dot(H,V),0.0),f0);"
        "float D=distributionGGX(N,H,r),G=geometrySchlick(nv,r)*geometrySchlick(nl,r);"
        "vec3 spec=(D*G*F)/max(4.0*nv*nl,0.001),kd=(1.0-F)*(1.0-m);"
        "float visibility=shadowVisibility(N,L);vec3 direct=(kd*albedo/PI+spec)*vec3(3.25,3.05,2.82)*nl*mix(0.18,1.0,visibility);"
        "vec3 diffuseEnv=textureLod(uEnvironment,N,5.0).rgb*albedo*(1.0-m)*0.42;"
        "float skyWeight=clamp(N.y*0.5+0.5,0.0,1.0);"
        "vec3 hemi=mix(vec3(0.095,0.105,0.125),vec3(0.34,0.43,0.58),skyWeight);"
        "vec3 ambient=albedo*hemi*(1.0-m)*mix(0.72,1.0,1.0-r);"
        "vec3 groundBounce=albedo*vec3(0.10,0.075,0.055)*(1.0-m)*max(-N.y,0.0);"
        "vec3 reflected=reflect(-V,N),envSpec=textureLod(uEnvironment,reflected,r*5.5).rgb*fresnelSchlick(nv,f0)*(1.0-r*0.68);"
        "vec3 clearcoat=textureLod(uEnvironment,reflected,max(r*2.5,0.0)).rgb*fresnelSchlick(nv,vec3(0.04))*0.30*(1.0-r*0.45);"
        "vec3 color=direct+diffuseEnv+ambient+groundBounce+envSpec*mix(0.90,2.15,m)+clearcoat;color=color/(color+vec3(1.0));"
        "color=pow(max(color,vec3(0.0)),vec3(1.0/2.2));outColor=vec4(color,1.0);}\n";
    program_=linkProgram(vertexSource,fragmentSource,error);
    if(!program_) return false;
    mvpLocation_=glGetUniformLocation(program_,"uMvp");
    modelLocation_=glGetUniformLocation(program_,"uModel");
    colorLocation_=glGetUniformLocation(program_,"uColor");
    roughnessLocation_=glGetUniformLocation(program_,"uRoughness");
    metallicLocation_=glGetUniformLocation(program_,"uMetallic");
    cameraLocation_=glGetUniformLocation(program_,"uCameraPosition");
    lightViewProjectionLocation_=glGetUniformLocation(program_,"uLightViewProjection");
    shadowMapLocation_=glGetUniformLocation(program_,"uShadowMap");
    environmentMapLocation_=glGetUniformLocation(program_,"uEnvironment");
    shadowsEnabledLocation_=glGetUniformLocation(program_,"uShadowsEnabled");
    albedoTextureLocation_=glGetUniformLocation(program_,"uAlbedoTexture");
    hasTextureLocation_=glGetUniformLocation(program_,"uHasTexture");
    skinEnabledLocation_=glGetUniformLocation(program_,"uSkinEnabled");
    jointCountLocation_=glGetUniformLocation(program_,"uJointCount");
    jointPaletteLocation_=glGetUniformLocation(program_,"uJointPalette");
    glGenTextures(1,&jointPaletteTexture_);
    glBindTexture(GL_TEXTURE_2D,jointPaletteTexture_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,4,256,0,GL_RGBA,GL_FLOAT,nullptr);
    glBindTexture(GL_TEXTURE_2D,0);

    const std::array<Mesh,4> sourceMeshes={
        MeshFactory::cube(),MeshFactory::sphere(),MeshFactory::plane(),MeshFactory::cylinder()
    };
    for(std::size_t i=0;i<sourceMeshes.size();++i) {
        if(!uploadMesh(meshes_[i],sourceMeshes[i])) {
            if(error) *error="Could not upload primitive mesh to OpenGL";
            shutdown(); return false;
        }
    }

    if(!createEnvironmentMap(error)) { shutdown(); return false; }
    if(!createReflectionProbe(error)) {
        if(error)error->clear();
    }
    static const char* skyboxVS =
        "#version 300 es\nlayout(location=0) in vec3 aPosition;uniform mat4 uViewProjection;out vec3 vDirection;"
        "void main(){vDirection=aPosition;vec4 p=uViewProjection*vec4(aPosition,1.0);gl_Position=p.xyww;}\n";
    static const char* skyboxFS =
        "#version 300 es\nprecision highp float;in vec3 vDirection;uniform samplerCube uEnvironment;out vec4 outColor;"
        "void main(){outColor=vec4(texture(uEnvironment,normalize(vDirection)).rgb,1.0);}\n";
    // The skybox is a visual enhancement, not a prerequisite for rendering the editor.
    // Keep the scene renderer usable on devices where this optional shader fails.
    skyboxProgram_=linkProgram(skyboxVS,skyboxFS,error);
    if(skyboxProgram_) {
        skyboxViewProjectionLocation_=glGetUniformLocation(skyboxProgram_,"uViewProjection");
        skyboxEnvironmentLocation_=glGetUniformLocation(skyboxProgram_,"uEnvironment");
    } else if(error) {
        error->clear();
    }

    // Shadows are optional too: an unsupported depth framebuffer must not blank the editor.
    if(!createShadowMap(error)) {
        if(shadowFramebuffer_) glDeleteFramebuffers(1,&shadowFramebuffer_);
        if(shadowTexture_) glDeleteTextures(1,&shadowTexture_);
        if(shadowProgram_) glDeleteProgram(shadowProgram_);
        shadowFramebuffer_=shadowTexture_=shadowProgram_=0;
        shadowsReady_=false;
        if(error) error->clear();
    }
    static const char* uiVertex=
        "#version 300 es\n"
        "layout(location=0) in vec2 aPosition;layout(location=1) in vec4 aColor;"
        "out vec4 vColor;void main(){gl_Position=vec4(aPosition,0.0,1.0);vColor=aColor;}\n";
    static const char* uiFragment=
        "#version 300 es\n"
        "precision mediump float;in vec4 vColor;out vec4 outColor;void main(){outColor=vColor;}\n";
    uiProgram_=linkProgram(uiVertex,uiFragment,error);
    if(!uiProgram_) { shutdown(); return false; }
    glGenVertexArrays(1,&uiVertexArray_);
    glBindVertexArray(uiVertexArray_);
    glGenBuffers(1,&uiVertexBuffer_);
    glBindBuffer(GL_ARRAY_BUFFER,uiVertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,0,nullptr,GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),
                          reinterpret_cast<void*>(2U*sizeof(float)));
    glBindVertexArray(0);

    static const char* gridVertex=
        "#version 300 es\nlayout(location=0) in vec3 aPosition;layout(location=1) in vec3 aColor;"
        "uniform mat4 uViewProjection;out vec3 vColor;"
        "void main(){gl_Position=uViewProjection*vec4(aPosition,1.0);vColor=aColor;}\n";
    static const char* gridFragment=
        "#version 300 es\nprecision mediump float;in vec3 vColor;out vec4 outColor;"
        "void main(){outColor=vec4(vColor,1.0);}\n";
    gridProgram_=linkProgram(gridVertex,gridFragment,error);
    if(!gridProgram_) { shutdown(); return false; }
    gridViewProjectionLocation_=glGetUniformLocation(gridProgram_,"uViewProjection");
    glGenVertexArrays(1,&gridVertexArray_);
    glBindVertexArray(gridVertexArray_);
    glGenBuffers(1,&gridVertexBuffer_);
    glBindBuffer(GL_ARRAY_BUFFER,gridVertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,0,nullptr,GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),
                          reinterpret_cast<void*>(3U*sizeof(float)));
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    const GLenum initializationError=glGetError();
    if(initializationError!=GL_NO_ERROR) {
        if(error) *error="OpenGL ES renderer initialization failed with error "+
                         std::to_string(static_cast<unsigned int>(initializationError));
        shutdown();
        return false;
    }
    if(error) error->clear();
    return true;
}

void GLES3Renderer::setVehicleMotion(float steeringAngle,
                                     const std::array<float,4>& suspensionLength,
                                     const std::array<float,4>& wheelSpinRadians,
                                     float wheelRadius,float suspensionRestLength,float wheelScale) noexcept {
    if(!std::isfinite(steeringAngle)||!std::isfinite(wheelRadius)||
       !std::isfinite(suspensionRestLength)||!std::isfinite(wheelScale))return;
    const float safeScale=std::clamp(wheelScale,0.25f,3.0f);
    for(std::size_t i=0;i<vehicleWheelSpinRadians_.size();++i)
        if(std::isfinite(wheelSpinRadians[i]))
            vehicleWheelSpinRadians_[i]=std::remainder(wheelSpinRadians[i],6.28318530718f);
    vehicleSteeringAngle_=std::clamp(steeringAngle,-0.62f,0.62f);
    vehicleWheelRadius_=std::clamp(wheelRadius/safeScale,0.12f,0.90f);
    vehicleSuspensionRestLength_=std::clamp(suspensionRestLength/safeScale,0.05f,1.0f);
    for(std::size_t i=0;i<vehicleSuspensionCompression_.size();++i)
        vehicleSuspensionCompression_[i]=std::clamp(suspensionLength[i]/safeScale,0.0f,0.75f);
}

void GLES3Renderer::resize(int width,int height) {
    width_=width>0?width:1;
    height_=height>0?height:1;
    const int viewWidth=std::max(1,width_-leftPanelWidth()-rightPanelWidth());
    const int viewHeight=std::max(1,height_-viewportTop());
    projection_=Matrix4::perspective(1.04719755f,static_cast<float>(viewWidth)/static_cast<float>(viewHeight),0.1f,250.0f);
}

void GLES3Renderer::drawGround(const SceneDocument& scene) {
    const Matrix4 model=Matrix4::translation({scene.camera.target().x,-1.0f,scene.camera.target().z})*Matrix4::scaling({500.0f,1.0f,500.0f});
    const Matrix4 mvp=projection_*scene.camera.viewMatrix()*model,light=lightVP(scene);
    glUseProgram(program_);glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mvp.data());
    glUniformMatrix4fv(modelLocation_,1,GL_FALSE,model.data());
    glUniformMatrix4fv(lightViewProjectionLocation_,1,GL_FALSE,light.data());
    glUniform3f(cameraLocation_,scene.camera.position().x,scene.camera.position().y,scene.camera.position().z);
    glUniform3f(colorLocation_,0.56f,0.62f,0.67f);glUniform1f(roughnessLocation_,0.28f);glUniform1f(metallicLocation_,0.18f);
    glUniform1i(shadowsEnabledLocation_,shadowsReady_?1:0);
    glUniform1i(hasTextureLocation_,0);glUniform1i(albedoTextureLocation_,2);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,shadowTexture_);glUniform1i(shadowMapLocation_,0);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);glUniform1i(environmentMapLocation_,1);
    glBindVertexArray(meshes_[2].vao);glDrawElements(GL_TRIANGLES,meshes_[2].indexCount,GL_UNSIGNED_INT,nullptr);
    glBindVertexArray(0);glUseProgram(0);glActiveTexture(GL_TEXTURE0);
}
void GLES3Renderer::drawSkybox(const SceneDocument& scene) {
    if(!scene.skyboxEnabled||!skyboxProgram_||!environmentCube_||!meshes_[0].vao)return;
    Matrix4 view=scene.camera.viewMatrix();
    view.at(0,3)=0.0f;view.at(1,3)=0.0f;view.at(2,3)=0.0f;
    const Matrix4 vp=projection_*view;
    glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glUseProgram(skyboxProgram_);
    glUniformMatrix4fv(skyboxViewProjectionLocation_,1,GL_FALSE,vp.data());
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);
    glUniform1i(skyboxEnvironmentLocation_,1);glBindVertexArray(meshes_[0].vao);
    glDrawElements(GL_TRIANGLES,meshes_[0].indexCount,GL_UNSIGNED_INT,nullptr);
    glBindVertexArray(0);glUseProgram(0);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glActiveTexture(GL_TEXTURE0);
}
void GLES3Renderer::renderShadowMap(const SceneDocument& scene,float elapsedSeconds) {
    if(!shadowsReady_||!shadowFramebuffer_)return;
    const Matrix4 light=lightVP(scene);glBindFramebuffer(GL_FRAMEBUFFER,shadowFramebuffer_);
    glViewport(0,0,shadowResolution_,shadowResolution_);glClearDepthf(1.0f);glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.0f,4.0f);
    glUseProgram(shadowProgram_);glUniformMatrix4fv(shadowViewProjectionLocation_,1,GL_FALSE,light.data());
    const auto renderMesh=[&](const GpuMesh& mesh,const Matrix4& model){
        if(!mesh.vao)return;
        glUniformMatrix4fv(shadowModelLocation_,1,GL_FALSE,model.data());
        glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.indexCount,GL_UNSIGNED_INT,nullptr);
    };
    for(const auto& object:scene.objects) {
        const Matrix4 objectModel=modelFor(object,elapsedSeconds);
        const auto found=models_.find(object.modelPath);
        if(!object.modelPath.empty()&&found!=models_.end()) {
            const GpuModel& gpu=found->second;
            std::vector<Matrix4> nodeWorld;
            const bool poseReady=evaluateAnimationPose(gpu.rig,0U,elapsedSeconds,true,nodeWorld);
            for(const auto& primitive:gpu.primitives) {
                const Matrix4 node=primitive.nodeIndex>=0&&poseReady&&
                    static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()
                    ?nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]:Matrix4::identity();
                Matrix4 model=objectModel*gpu.rig.modelTransform;
                if(primitive.vehicleWheelIndex>=0) {
                    const float steer=primitive.vehicleSteeringWheel?vehicleSteeringAngle_:0.0f;
                    const Matrix4 wheelAnimation=
                        Matrix4::translation(primitive.vehicleWheelCenter)*
                        Matrix4::rotation(Quaternion::fromEulerRadians({0.0f,steer,0.0f}))*
                        Matrix4::rotation(Quaternion::fromEulerRadians({vehicleWheelSpinRadians_[static_cast<std::size_t>(std::clamp(primitive.vehicleWheelIndex,0,3))],0.0f,0.0f}))*
                        Matrix4::translation(-primitive.vehicleWheelCenter);
                    model=model*wheelAnimation*node;
                } else model=model*node;
                renderMesh(primitive.mesh,model);
            }
        } else {
            const std::size_t i=static_cast<std::size_t>(object.type);
            if(i<meshes_.size())renderMesh(meshes_[i],objectModel);
        }
    }
    glBindVertexArray(0);glUseProgram(0);glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,0);
}
void GLES3Renderer::draw(const SceneDocument& scene,float elapsedSeconds) {
    glViewport(0,0,width_,height_);glClearColor(0.58f,0.72f,0.86f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    renderShadowMap(scene,elapsedSeconds);
    captureReflectionProbe(scene,elapsedSeconds);
    const int viewX=leftPanelWidth(),viewWidth=std::max(1,width_-leftPanelWidth()-rightPanelWidth());
    const int viewHeight=std::max(1,height_-viewportTop());glViewport(viewX,0,viewWidth,viewHeight);glEnable(GL_DEPTH_TEST);
    const Matrix4 view=scene.camera.viewMatrix();drawSkybox(scene);drawGround(scene);glUseProgram(program_);
    glUniform3f(cameraLocation_,scene.camera.position().x,scene.camera.position().y,scene.camera.position().z);
    const Matrix4 light=lightVP(scene);glUniformMatrix4fv(lightViewProjectionLocation_,1,GL_FALSE,light.data());
    glUniform1i(shadowsEnabledLocation_,shadowsReady_?1:0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,shadowTexture_);glUniform1i(shadowMapLocation_,0);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_CUBE_MAP,environmentCube_);glUniform1i(environmentMapLocation_,1);
    const auto drawPart=[&](const GpuMesh& mesh,const Material& material,GLuint texture,
                             const Matrix4& model,const Matrix4& mvp,const std::vector<Matrix4>* palette) {
        if(!mesh.vao)return;
        glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mvp.data());
        glUniformMatrix4fv(modelLocation_,1,GL_FALSE,model.data());
        glUniform3f(colorLocation_,material.baseColor.x,material.baseColor.y,material.baseColor.z);
        glUniform1f(roughnessLocation_,material.roughness);
        glUniform1f(metallicLocation_,material.metallic);
        glUniform1i(hasTextureLocation_,texture?1:0);
        glUniform1i(albedoTextureLocation_,2);
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,texture);
        uploadSkinPalette(palette);
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES,mesh.indexCount,GL_UNSIGNED_INT,nullptr);
    };
    for(const auto& object:scene.objects) {
        const GLuint objectEnvironment=(object.vehicleEnabled&&reflectionReady_)?reflectionCube_:environmentCube_;
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_CUBE_MAP,objectEnvironment);
        const Matrix4 objectModel=modelFor(object,elapsedSeconds);
        const auto imported=models_.find(object.modelPath);
        if(!object.modelPath.empty()&&imported!=models_.end()) {
            const GpuModel& gpu=imported->second;
            std::vector<Matrix4> nodeWorld;
            const bool poseReady=evaluateAnimationPose(gpu.rig,0U,elapsedSeconds,true,nodeWorld);
            for(const auto& primitive:gpu.primitives) {
                GLuint texture=0;
                if(primitive.textureIndex>=0&&
                   static_cast<std::size_t>(primitive.textureIndex)<gpu.textures.size())
                    texture=gpu.textures[static_cast<std::size_t>(primitive.textureIndex)];
                Matrix4 model=objectModel*gpu.rig.modelTransform;
                const std::vector<Matrix4>* palette=nullptr;
                std::vector<Matrix4> skinPalette;
                if(primitive.skinIndex>=0&&poseReady&&primitive.nodeIndex>=0&&
                   static_cast<std::size_t>(primitive.skinIndex)<gpu.rig.skins.size()&&
                   static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()) {
                    const ImportedSkin& skin=gpu.rig.skins[static_cast<std::size_t>(primitive.skinIndex)];
                    const Matrix4 meshNodeWorld=nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)];
                    Matrix4 inverseMesh;
                    if(meshNodeWorld.inverse(inverseMesh)) {
                        model=objectModel*gpu.rig.modelTransform*meshNodeWorld;
                        skinPalette.reserve(skin.joints.size());
                        for(std::size_t joint=0;joint<skin.joints.size();++joint) {
                            const std::uint32_t nodeIndex=skin.joints[joint];
                            if(nodeIndex>=nodeWorld.size()) { skinPalette.clear();break; }
                            const Matrix4 inverseBind=joint<skin.inverseBindMatrices.size()?
                                skin.inverseBindMatrices[joint]:Matrix4::identity();
                            skinPalette.push_back(inverseMesh*nodeWorld[nodeIndex]*inverseBind);
                        }
                        if(skinPalette.size()==skin.joints.size()&&!skinPalette.empty())palette=&skinPalette;
                    }
                }
                if(primitive.skinIndex<0&&primitive.nodeIndex>=0&&poseReady&&
                   static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size())
                    model=objectModel*gpu.rig.modelTransform*
                          nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)];
                if(primitive.vehicleWheelIndex>=0) {
                    const float steer=primitive.vehicleSteeringWheel?vehicleSteeringAngle_:0.0f;
                    const Matrix4 wheelAnimation=
                        Matrix4::translation(primitive.vehicleWheelCenter)*
                        Matrix4::rotation(Quaternion::fromEulerRadians({0.0f,steer,0.0f}))*
                        Matrix4::rotation(Quaternion::fromEulerRadians({vehicleWheelSpinRadians_[static_cast<std::size_t>(std::clamp(primitive.vehicleWheelIndex,0,3))],0.0f,0.0f}))*
                        Matrix4::translation(-primitive.vehicleWheelCenter);
                    const Matrix4 node=primitive.nodeIndex>=0&&poseReady&&
                        static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()
                        ?nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]:Matrix4::identity();
                    model=objectModel*gpu.rig.modelTransform*wheelAnimation*node;
                }
                const Matrix4 mvp=projection_*view*model;
                drawPart(primitive.mesh,primitive.material,texture,model,mvp,palette);
            }
        } else {
            if(object.vehicleEnabled) {
                Material paint;paint.baseColor={0.80f,0.20f,0.055f};paint.roughness=0.19f;paint.metallic=0.64f;
                Material glass;glass.baseColor={0.035f,0.075f,0.11f};glass.roughness=0.12f;glass.metallic=0.30f;
                Material rubber;rubber.baseColor={0.018f,0.022f,0.028f};rubber.roughness=0.96f;rubber.metallic=0.0f;
                const auto drawFallbackPart=[&](std::size_t meshIndex,const Material& material,
                                                const Vector3& position,const Vector3& scale,
                                                const Quaternion& rotation=Quaternion{}) {
                    if(meshIndex>=meshes_.size())return;
                    const Matrix4 model=objectModel*Matrix4::translation(position)*
                                        Matrix4::rotation(rotation)*Matrix4::scaling(scale);
                    drawPart(meshes_[meshIndex],material,0,model,projection_*view*model,nullptr);
                };
                Material trim;trim.baseColor={0.055f,0.075f,0.095f};trim.roughness=0.62f;trim.metallic=0.32f;
                glass.baseColor={0.025f,0.055f,0.075f};glass.roughness=0.10f;glass.metallic=0.24f;
                rubber.baseColor={0.012f,0.015f,0.020f};rubber.roughness=0.98f;rubber.metallic=0.0f;
                Material rim;rim.baseColor={0.42f,0.49f,0.56f};rim.roughness=0.26f;rim.metallic=0.88f;
                Material headlamp;headlamp.baseColor={0.92f,0.95f,1.0f};headlamp.roughness=0.16f;headlamp.metallic=0.12f;
                Material tailLamp;tailLamp.baseColor={0.85f,0.035f,0.025f};tailLamp.roughness=0.22f;tailLamp.metallic=0.08f;
                // A complete truck built only from engine-generated cubes and cylinders.
                drawFallbackPart(0,paint,{0.0f,0.27f,0.0f},{1.16f,0.30f,2.18f});
                drawFallbackPart(0,paint,{0.0f,0.60f,-1.42f},{1.12f,0.18f,0.72f});
                drawFallbackPart(0,paint,{0.0f,0.63f,1.43f},{1.08f,0.17f,0.62f});
                drawFallbackPart(0,paint,{0.0f,0.91f,-0.18f},{0.88f,0.43f,0.96f});
                drawFallbackPart(0,glass,{0.0f,1.00f,-0.70f},{0.73f,0.27f,0.035f});
                drawFallbackPart(0,glass,{-0.895f,1.00f,-0.18f},{0.025f,0.27f,0.62f});
                drawFallbackPart(0,glass,{0.895f,1.00f,-0.18f},{0.025f,0.27f,0.62f});
                drawFallbackPart(0,trim,{0.0f,0.49f,-2.23f},{1.17f,0.16f,0.12f});
                drawFallbackPart(0,trim,{0.0f,0.48f,2.23f},{1.12f,0.15f,0.12f});
                drawFallbackPart(0,trim,{0.0f,0.55f,-2.205f},{0.46f,0.17f,0.035f});
                // Front grille, recovery winch, skid plate and bull bar.
                drawFallbackPart(0,trim,{0.0f,0.70f,-2.17f},{0.48f,0.22f,0.045f});
                drawFallbackPart(0,headlamp,{0.0f,0.56f,-2.27f},{0.22f,0.075f,0.055f});
                drawFallbackPart(0,trim,{0.0f,0.32f,-2.35f},{1.30f,0.10f,0.16f});
                drawFallbackPart(0,trim,{0.0f,0.18f,-2.22f},{1.12f,0.08f,0.22f});
                for(int grilleBar=0;grilleBar<7;++grilleBar) {
                    const float gx=-0.36f+static_cast<float>(grilleBar)*0.12f;
                    drawFallbackPart(0,rim,{gx,0.70f,-2.225f},{0.018f,0.18f,0.018f});
                }
                // Roof rack and reinforced roll-cage pillars.
                drawFallbackPart(0,trim,{0.0f,1.40f,-0.18f},{0.94f,0.075f,1.03f});
                drawFallbackPart(0,trim,{-0.79f,1.22f,-0.62f},{0.055f,0.34f,0.06f});
                drawFallbackPart(0,trim,{0.79f,1.22f,-0.62f},{0.055f,0.34f,0.06f});
                drawFallbackPart(0,trim,{-0.79f,1.22f,0.48f},{0.055f,0.34f,0.06f});
                drawFallbackPart(0,trim,{0.79f,1.22f,0.48f},{0.055f,0.34f,0.06f});
                drawFallbackPart(0,trim,{0.0f,1.39f,0.48f},{0.80f,0.045f,0.045f});
                // Door armor, side steps, mirrors and flared wheel arches.
                for(float side:{-1.0f,1.0f}) {
                    drawFallbackPart(0,trim,{side*1.12f,0.05f,0.12f},{0.13f,0.09f,1.12f});
                    drawFallbackPart(0,trim,{side*0.92f,0.91f,0.10f},{0.035f,0.025f,0.20f});
                    drawFallbackPart(0,trim,{side*1.02f,1.12f,-0.54f},{0.18f,0.055f,0.12f});
                    drawFallbackPart(0,glass,{side*1.12f,1.13f,-0.54f},{0.06f,0.095f,0.11f});
                    for(float zArch:{-1.64f,1.64f})
                        drawFallbackPart(0,paint,{side*1.18f,-0.02f,zArch},{0.22f,0.13f,0.76f});
                }
                // Hood cooling vents, raised louvers and windshield wipers.
                for(float side:{-1.0f,1.0f}) {
                    drawFallbackPart(0,trim,{side*0.43f,0.805f,-1.48f},{0.22f,0.025f,0.34f});
                    for(int louver=0;louver<3;++louver)
                        drawFallbackPart(0,rim,{side*0.43f,0.824f,-1.59f+static_cast<float>(louver)*0.105f},
                                         {0.17f,0.012f,0.018f});
                    drawFallbackPart(0,trim,{side*0.31f,1.245f,-0.755f},{0.36f,0.018f,0.035f});
                    drawFallbackPart(0,trim,{side*1.17f,0.57f,0.10f},{0.055f,0.045f,0.22f});
                }
                drawFallbackPart(0,trim,{0.0f,0.405f,-2.315f},{0.50f,0.16f,0.028f});
                drawFallbackPart(0,headlamp,{0.0f,0.405f,-2.334f},{0.39f,0.095f,0.012f});
                drawFallbackPart(0,trim,{0.0f,0.48f,2.305f},{0.52f,0.16f,0.025f});
                drawFallbackPart(0,tailLamp,{0.0f,0.48f,2.323f},{0.42f,0.085f,0.012f});
                // Roof-mounted LED bar, five spot lamps and a flexible radio aerial.
                drawFallbackPart(0,trim,{0.0f,1.52f,-0.24f},{0.76f,0.045f,0.075f});
                for(int lamp=0;lamp<5;++lamp) {
                    const float lx=-0.60f+static_cast<float>(lamp)*0.30f;
                    drawFallbackPart(1,headlamp,{lx,1.57f,-0.24f},{0.095f,0.075f,0.065f});
                }
                drawFallbackPart(3,trim,{0.93f,1.49f,0.36f},{0.025f,0.18f,0.025f});
                // A side-mounted snorkel, exhaust outlet and reinforced side-step grips.
                drawFallbackPart(3,trim,{-1.13f,0.67f,-1.05f},{0.055f,0.36f,0.055f});
                drawFallbackPart(3,rim,{-1.13f,1.04f,-1.05f},{0.085f,0.065f,0.085f});
                drawFallbackPart(3,trim,{1.12f,0.30f,1.62f},{0.075f,0.28f,0.075f});
                for(float side:{-1.0f,1.0f}) {
                    for(int grip=0;grip<4;++grip)
                        drawFallbackPart(0,rim,{side*1.16f,0.105f,-0.38f+static_cast<float>(grip)*0.28f},
                                         {0.035f,0.018f,0.09f});
                    for(int bolt=0;bolt<4;++bolt) {
                        const float bz=-0.72f+static_cast<float>(bolt)*0.52f;
                        drawFallbackPart(1,rim,{side*1.205f,0.12f,bz},{0.035f,0.035f,0.035f});
                    }
                }
                // Rear spare tyre mount and strengthened bumper.
                drawFallbackPart(0,trim,{0.0f,0.77f,2.24f},{0.72f,0.10f,0.10f});
                drawFallbackPart(0,trim,{0.0f,0.20f,2.34f},{1.20f,0.10f,0.18f});
                for(float side:{-0.82f,0.82f}) {
                    drawFallbackPart(0,headlamp,{side,0.69f,-2.18f},{0.17f,0.10f,0.035f});
                    drawFallbackPart(0,tailLamp,{side,0.61f,2.18f},{0.15f,0.10f,0.035f});
                }
                drawFallbackPart(3,rubber,{0.0f,0.91f,2.30f},{0.38f,0.14f,0.38f},
                                 Quaternion::fromEulerRadians({1.57079632679f,0.0f,0.0f}));
                drawFallbackPart(3,rim,{0.0f,0.91f,2.40f},{0.22f,0.055f,0.22f},
                                 Quaternion::fromEulerRadians({1.57079632679f,0.0f,0.0f}));
                const float tireRadius=vehicleWheelRadius_,tireWidth=0.29f;
                for(std::size_t wheel=0;wheel<4;++wheel) {
                    const float side=(wheel%2U==0U)?-1.0f:1.0f;
                    const float xSide=side*1.30f,zSide=(wheel<2U)?-1.64f:1.64f;
                    const float wheelY=-0.50f-vehicleSuspensionRestLength_+
                                       vehicleSuspensionCompression_[wheel];
                    float steer=0.0f;
                    if(wheel<2U&&std::abs(vehicleSteeringAngle_)>0.001f) {
                        constexpr float wheelbase=3.28f,halfTrack=1.30f;
                        const float turnRadius=std::max(1.75f,wheelbase/std::tan(std::abs(vehicleSteeringAngle_)));
                        const bool leftTurn=vehicleSteeringAngle_>0.0f;
                        const bool inner=(wheel==0U&&leftTurn)||(wheel==1U&&!leftTurn);
                        steer=std::copysign(std::atan(wheelbase/
                            std::max(0.25f,turnRadius+(inner?-halfTrack:halfTrack))),vehicleSteeringAngle_);
                    }
                    // Rotate each front wheel by its own Ackermann steering angle.
                    const Quaternion wheelRotation=
                        Quaternion::fromEulerRadians({0.0f,steer,0.0f})*
                        Quaternion::fromEulerRadians({0.0f,0.0f,1.57079632679f})*
                        Quaternion::fromEulerRadians({0.0f,vehicleWheelSpinRadians_[wheel],0.0f});
                    drawFallbackPart(3,rubber,{xSide,wheelY,zSide},{tireRadius,tireWidth,tireRadius},wheelRotation);
                    drawFallbackPart(3,rim,{xSide+side*tireWidth*0.56f,wheelY,zSide},
                                     {tireRadius*0.58f,0.055f,tireRadius*0.58f},wheelRotation);
                    drawFallbackPart(3,rubber,{xSide+side*tireWidth*0.70f,wheelY,zSide},
                                     {tireRadius*0.73f,0.026f,tireRadius*0.73f},wheelRotation);
                    drawFallbackPart(3,rim,{xSide+side*tireWidth*0.66f,wheelY,zSide},
                                     {tireRadius*0.43f,0.035f,tireRadius*0.43f},wheelRotation);
                    drawFallbackPart(1,trim,{xSide+side*tireWidth*0.78f,wheelY,zSide},
                                     {tireRadius*0.17f,tireRadius*0.17f,tireRadius*0.17f});
                    for(int spoke=0;spoke<5;++spoke) {
                        const float angle=static_cast<float>(spoke)*1.2566370614f;
                        const Vector3 offset=wheelRotation.rotate({0.0f,std::cos(angle)*tireRadius*0.28f,std::sin(angle)*tireRadius*0.28f});
                        const Quaternion spokeRotation=wheelRotation*Quaternion::fromEulerRadians({0.0f,angle,0.0f});
                        drawFallbackPart(0,rim,{xSide+side*tireWidth*0.73f,wheelY+offset.y,zSide+offset.z},
                                         {0.035f,0.045f,tireRadius*0.37f},spokeRotation);
                    }
                    for(int lug=0;lug<5;++lug) {
                        const float angle=static_cast<float>(lug)*1.2566370614f;
                        const Vector3 offset=wheelRotation.rotate({0.0f,std::cos(angle)*tireRadius*0.42f,std::sin(angle)*tireRadius*0.42f});
                        drawFallbackPart(1,headlamp,{xSide+side*tireWidth*0.81f,wheelY+offset.y,zSide+offset.z},{0.035f,0.035f,0.035f});
                    }
                    drawFallbackPart(3,trim,{xSide+side*tireWidth*0.72f,wheelY,zSide},
                                     {tireRadius*0.15f,0.065f,tireRadius*0.15f},wheelRotation);
                    for(int tread=0;tread<10;++tread) {
                        const float angle=static_cast<float>(tread)*0.6283185307f;
                        const Vector3 radial{0.0f,std::cos(angle)*(tireRadius+0.008f),
                                                  std::sin(angle)*(tireRadius+0.008f)};
                        const Vector3 treadPosition=Vector3{xSide,wheelY,zSide}+wheelRotation.rotate(radial);
                        const Quaternion treadRotation=wheelRotation*
                            Quaternion::fromEulerRadians({angle,0.0f,0.0f});
                        drawFallbackPart(0,rubber,treadPosition,
                                         {tireWidth*0.92f,0.080f,0.13f},treadRotation);
                        for(float shoulder:{-1.0f,1.0f}) {
                            const Vector3 shoulderPosition=treadPosition+
                                wheelRotation.rotate({shoulder*tireWidth*0.43f,0.0f,0.0f});
                            drawFallbackPart(0,rubber,shoulderPosition,
                                {tireWidth*0.30f,0.065f,0.105f},treadRotation);
                        }
                    }
                }
            } else {
                const Matrix4 mvp=projection_*view*objectModel;
                const std::size_t i=static_cast<std::size_t>(object.type);
                if(i>=meshes_.size())continue;
                GLuint texture=0;
                if(!object.textureName.empty()) {
                    const auto found=textures_.find(object.textureName);
                    if(found!=textures_.end())texture=found->second;
                }
                drawPart(meshes_[i],object.material,texture,objectModel,mvp,nullptr);
            }
        }
    }
    glBindVertexArray(0);glUseProgram(0);glActiveTexture(GL_TEXTURE0);glViewport(0,0,width_,height_);
}

bool GLES3Renderer::worldToScreen(const SceneDocument& scene,const Vector3& point,float& x,float& y) const noexcept {
    const int left=leftPanelWidth();
    const int top=viewportTop();
    const int viewWidth=std::max(1,width_-leftPanelWidth()-rightPanelWidth());
    const int viewHeight=std::max(1,height_-top);
    const Vector3 ndc=(projection_*scene.camera.viewMatrix()).transformPoint(point);
    if(ndc.z<-1.0f||ndc.z>1.0f||!std::isfinite(ndc.x)||!std::isfinite(ndc.y)) return false;
    x=static_cast<float>(left)+(ndc.x+1.0f)*0.5f*static_cast<float>(viewWidth);
    y=static_cast<float>(top)+(1.0f-ndc.y)*0.5f*static_cast<float>(viewHeight);
    return x>=static_cast<float>(left)&&x<static_cast<float>(width_-rightPanelWidth())&&
           y>=static_cast<float>(top)&&y<static_cast<float>(height_);
}

int GLES3Renderer::pickObject(const SceneDocument& scene,float elapsedSeconds,float x,float y) const noexcept {
    float bestDistance=1.0e9f;
    int best=-1;
    for(std::size_t i=0;i<scene.objects.size();++i) {
        const auto& object=scene.objects[i];
        float sx=0.0f,sy=0.0f;
        const Vector3 pos=object.position+object.movePerSecond*elapsedSeconds;
        if(!worldToScreen(scene,pos,sx,sy)) continue;
        const float dx=x-sx,dy=y-sy;
        const float radius=std::clamp(std::max({object.scale.x,object.scale.y,object.scale.z})*25.0f,30.0f,92.0f);
        const float distance=std::sqrt(dx*dx+dy*dy);
        if(distance<radius&&distance<bestDistance) { bestDistance=distance; best=static_cast<int>(i); }
    }
    return best;
}

Vector3 GLES3Renderer::screenToGround(const SceneDocument& scene,float x,float y) const noexcept {
    const float viewWidth=static_cast<float>(std::max(1,width_-leftPanelWidth()-rightPanelWidth()));
    const float viewHeight=static_cast<float>(std::max(1,height_-viewportTop()));
    const float nx=2.0f*(x-static_cast<float>(leftPanelWidth()))/viewWidth-1.0f;
    const float ny=1.0f-2.0f*(y-static_cast<float>(viewportTop()))/viewHeight;
    const Vector3 forward=(scene.camera.target()-scene.camera.position()).normalized();
    Vector3 flatForward{forward.x,0.0f,forward.z};
    flatForward=flatForward.normalized();
    if(flatForward.lengthSquared()<1.0e-6f) flatForward={0,0,-1};
    Vector3 right=Vector3::cross(flatForward,{0,1,0}).normalized();
    const float zoom=std::max(4.0f,(scene.camera.target()-scene.camera.position()).length());
    return {scene.camera.target().x+right.x*nx*zoom+flatForward.x*ny*zoom,
            0.0f,
            scene.camera.target().z+right.z*nx*zoom+flatForward.z*ny*zoom};
}

int GLES3Renderer::editorActionAt(float x,float y) const noexcept {
    if(runtimeMode_)return y<48.0f&&x>=static_cast<float>(width_-92)?3:-1;
    if(y<static_cast<float>(toolbarHeight())&&x>=static_cast<float>(width_-214)) {
        if(x<static_cast<float>(width_-148))return 2;
        if(x<static_cast<float>(width_-82))return 1;
        return 3;
    }
    if(y<static_cast<float>(toolbarHeight())) return -1;
    if(x<static_cast<float>(leftPanelWidth())) {
        if(y>=80.0f&&y<166.0f) {
            const int col=x<static_cast<float>(leftPanelWidth())*0.5f?0:1;
            const int row=y<125.0f?0:1;
            return 10+row*2+col;
        }
        if(y>=208.0f&&y<static_cast<float>(height_-54)) {
            const int index=static_cast<int>((y-208.0f)/31.0f);
            return index>=0?50+index:-1;
        }
        if(y>=static_cast<float>(height_-48)) return 80; // RENAME
        return -1;
    }
    const float rightX=static_cast<float>(width_-rightPanelWidth());
    if(x>=rightX) {
        if(y>=78.0f&&y<104.0f) return 80;
        if(y>=108.0f&&y<136.0f) {
            const int axis=static_cast<int>((x-rightX-12.0f)/52.0f);
            return axis>=0&&axis<3?150+axis:-1;
        }
        const int row=-1;
        (void)row;
        if(y>=159.0f&&y<188.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/6.0f));
            return cell>=0&&cell<6?100+cell:-1;
        }
        if(y>=218.0f&&y<247.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/6.0f));
            return cell>=0&&cell<6?110+cell:-1;
        }
        if(y>=276.0f&&y<305.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/6.0f));
            return cell>=0&&cell<6?120+cell:-1;
        }
        if(y>=334.0f&&y<363.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/2.0f));
            return cell>=0&&cell<2?130+cell:-1;
        }
        if(y>=382.0f&&y<411.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/2.0f));
            return cell>=0&&cell<2?132+cell:-1;
        }
        if(y>=430.0f&&y<457.0f) {
            const int cell=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-16.0f)/6.0f));
            return cell>=0&&cell<6?140+cell:-1;
        }
        if(y>=463.0f&&y<491.0f) return 160;
        if(y>=496.0f&&y<524.0f) return 161;
        if(y>=532.0f&&y<590.0f) {
            const int col=static_cast<int>((x-rightX-8.0f)/((rightPanelWidth()-24.0f)/4.0f));
            const int row=static_cast<int>((y-532.0f)/31.0f);
            return col>=0&&col<4&&row>=0&&row<2?170+row*4+col:-1;
        }
        if(y>=598.0f&&y<632.0f) return 162;
        if(y>=638.0f&&y<672.0f) return 163;
    }
    return -1;
}

int GLES3Renderer::mapPickerIndexAt(float x,float y) const noexcept {
    const float w=static_cast<float>(width_),h=static_cast<float>(height_);
    const int columns=width_<620?2:3,rows=6/columns;
    const float margin=std::max(12.0f,w*0.025f),gap=10.0f,top=72.0f,bottom=28.0f;
    const float cardW=(w-margin*2.0f-gap*static_cast<float>(columns-1))/static_cast<float>(columns);
    const float cardH=(h-top-bottom-gap*static_cast<float>(rows-1))/static_cast<float>(rows);
    if(x<margin||y<top||y>=h-bottom||cardW<=0.0f||cardH<=0.0f)return -1;
    const int column=static_cast<int>((x-margin)/(cardW+gap));
    const int row=static_cast<int>((y-top)/(cardH+gap));
    if(column<0||column>=columns||row<0||row>=rows)return -1;
    const float localX=x-(margin+static_cast<float>(column)*(cardW+gap));
    const float localY=y-(top+static_cast<float>(row)*(cardH+gap));
    return localX<cardW&&localY<cardH?row*columns+column:-1;
}

void GLES3Renderer::drawMapPickerUI() {
    if(!uiProgram_||!uiVertexArray_)return;
    const float w=static_cast<float>(width_),h=static_cast<float>(height_);
    std::vector<UiVertex> ui;ui.reserve(6000);
    addRect(ui,0,0,w,h,0.018f,0.027f,0.040f,0.98f,width_,height_);
    const std::string heading="SELECT A MAP";const float titleScale=std::clamp(w*0.00155f,1.05f,1.45f);
    addText(ui,heading,(w-static_cast<float>(heading.size())*6.0f*titleScale)*0.5f,22.0f,
            titleScale,0.88f,0.94f,1.0f,width_,height_);
    const std::array<std::string,6> names={{"1 CANYON RUN","2 ALPINE PASS","3 DESERT DUNES",
        "4 VOLCANO RIM","5 FOREST TRAIL","6 GLACIER RUN"}};
    const std::array<std::string,6> descriptions={{"CANYON JUMPS AND CLIFFS","HIGH SUMMIT CLIMBS",
        "SOFT SAND AND DUNE HOPS","DARK ROCK AND STEEP RAMPS","NARROW FOREST RIDGES","ICE AND BLUE MOUNTAIN ROADS"}};
    const std::array<std::array<float,3>,6> accents={{{{0.95f,0.43f,0.18f}},{{0.38f,0.72f,0.96f}},
        {{0.91f,0.72f,0.30f}},{{0.91f,0.25f,0.16f}},{{0.29f,0.72f,0.42f}},{{0.35f,0.82f,0.91f}}}};
    const int columns=width_<620?2:3,rows=6/columns;
    const float margin=std::max(12.0f,w*0.025f),gap=10.0f,top=72.0f,bottom=28.0f;
    const float cardW=(w-margin*2.0f-gap*static_cast<float>(columns-1))/static_cast<float>(columns);
    const float cardH=(h-top-bottom-gap*static_cast<float>(rows-1))/static_cast<float>(rows);
    for(int i=0;i<6;++i) {
        const float x=margin+static_cast<float>(i%columns)*(cardW+gap);
        const float y=top+static_cast<float>(i/columns)*(cardH+gap);
        const auto& c=accents[static_cast<std::size_t>(i)];
        addRect(ui,x,y,cardW,cardH,0.065f,0.085f,0.112f,0.98f,width_,height_);
        addRect(ui,x,y,4.0f,cardH,c[0],c[1],c[2],1.0f,width_,height_);
        addText(ui,names[static_cast<std::size_t>(i)],x+13.0f,y+17.0f,1.0f,0.94f,0.97f,1.0f,width_,height_);
        addText(ui,descriptions[static_cast<std::size_t>(i)],x+13.0f,y+39.0f,0.67f,0.66f,0.76f,0.85f,width_,height_);
        const float mx=x+cardW-61.0f,my=y+cardH-40.0f;
        addRect(ui,mx,my,48.0f,26.0f,0.035f,0.050f,0.065f,1.0f,width_,height_);
        if(i==0){addRect(ui,mx+6,my+8,8,12,c[0],c[1],c[2],1,width_,height_);addRect(ui,mx+20,my+4,8,17,0.60f,0.34f,0.20f,1,width_,height_);addRect(ui,mx+34,my+8,8,12,c[0],c[1],c[2],1,width_,height_);}
        else if(i==1){addRect(ui,mx+5,my+17,38,3,c[0],c[1],c[2],1,width_,height_);addRect(ui,mx+10,my+11,28,3,c[0],c[1],c[2],1,width_,height_);addRect(ui,mx+16,my+5,16,3,c[0],c[1],c[2],1,width_,height_);}
        else if(i==2){addCircle(ui,mx+12,my+18,6,c[0],c[1],c[2],1,width_,height_);addCircle(ui,mx+27,my+13,8,c[0],c[1],c[2],1,width_,height_);addCircle(ui,mx+40,my+19,5,c[0],c[1],c[2],1,width_,height_);}
        else if(i==3){addCircle(ui,mx+24,my+15,11,0.38f,0.13f,0.10f,1,width_,height_);addCircle(ui,mx+24,my+15,6,c[0],c[1],c[2],1,width_,height_);}
        else if(i==4){for(int tree=0;tree<4;++tree){const float tx=mx+8.0f+static_cast<float>(tree)*11.0f;addRect(ui,tx,my+14,3,8,0.34f,0.22f,0.12f,1,width_,height_);addCircle(ui,tx+1.5f,my+10,5,c[0],c[1],c[2],1,width_,height_);}}
        else {addRect(ui,mx+6,my+5,36,3,c[0],c[1],c[2],1,width_,height_);addRect(ui,mx+11,my+11,26,3,c[0],c[1],c[2],1,width_,height_);addRect(ui,mx+17,my+17,14,3,c[0],c[1],c[2],1,width_,height_);}
        addRect(ui,x+cardW-64.0f,y+8.0f,50.0f,3.0f,c[0],c[1],c[2],0.8f,width_,height_);
    }
    const std::string footer="TAP A MAP TO START DRIVING";const float footerScale=0.70f;
    addText(ui,footer,(w-static_cast<float>(footer.size())*6.0f*footerScale)*0.5f,h-17.0f,
            footerScale,0.68f,0.80f,0.91f,width_,height_);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(uiProgram_);glBindVertexArray(uiVertexArray_);glBindBuffer(GL_ARRAY_BUFFER,uiVertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(ui.size()*sizeof(UiVertex)),ui.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(ui.size()));
    glBindVertexArray(0);glUseProgram(0);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
}

int GLES3Renderer::runControlAt(float x,float y) const noexcept {
    if(!runtimeMode_)return -1;
    const float width=static_cast<float>(width_);
    const float cy=static_cast<float>(height_)-100.0f;
    const float radius=std::clamp(width*0.085f,30.0f,42.0f);
    const float steerRadius=std::clamp(width*0.075f,28.0f,38.0f);
    const float brakeX=width-146.0f,gasX=width-62.0f;
    const float leftX=72.0f,rightX=158.0f;
    const auto inside=[&](float cx,float r) {
        const float dx=x-cx,dy=y-cy;
        return dx*dx+dy*dy<=r*r*1.45f;
    };
    if(y>=52.0f&&y<=104.0f&&x>=58.0f&&x<=width-48.0f)return 4;
    if(inside(brakeX,radius))return 0;
    if(inside(gasX,radius))return 1;
    if(inside(leftX,steerRadius))return 2;
    if(inside(rightX,steerRadius))return 3;
    return -1;
}

void GLES3Renderer::drawEditorUI(const SceneDocument& scene,int selectedIndex,int activeAxis,
                                 bool moveMode,bool running,bool colorPaletteMode,
                                 bool steerLeftPressed,bool steerRightPressed,
                                 bool throttlePressed,bool brakePressed,
                                 bool draggingPrimitive,int primitiveType,float pointerX,float pointerY,float fps,float carScale,
                                 int vehicleGear,float engineRpm) {
    if(!uiProgram_||!uiVertexArray_) return;
    if(running) {
        std::vector<UiVertex> controls;
        controls.reserve(1200);
        const float w=static_cast<float>(width_),h=static_cast<float>(height_);
        addRect(controls,0.0f,0.0f,w,48.0f,0.035f,0.045f,0.060f,0.72f,width_,height_);
        addText(controls,"KIX DRIVE",14.0f,19.0f,1.1f,0.62f,0.82f,1.0f,width_,height_);
        char fpsLabel[24]{};
        std::snprintf(fpsLabel,sizeof(fpsLabel),"FPS %.0f",static_cast<double>(std::max(0.0f,fps)));
        addText(controls,fpsLabel,112.0f,19.0f,1.0f,0.45f,0.92f,0.66f,width_,height_);
        char gearLabel[20]{},rpmLabel[24]{};
        std::snprintf(gearLabel,sizeof(gearLabel),"GEAR %d",std::clamp(vehicleGear,1,6));
        std::snprintf(rpmLabel,sizeof(rpmLabel),"RPM %.0f",
                      static_cast<double>(std::clamp(engineRpm,0.0f,10000.0f)));
        addText(controls,gearLabel,190.0f,19.0f,0.95f,0.98f,0.72f,0.30f,width_,height_);
        addText(controls,rpmLabel,260.0f,19.0f,0.88f,0.76f,0.86f,0.96f,width_,height_);
        const float sliderLeft=62.0f,sliderRight=std::max(sliderLeft+20.0f,w-72.0f);
        const float sliderT=std::clamp((carScale-0.65f)/0.95f,0.0f,1.0f);
        const float sliderY=78.0f,sliderWidth=sliderRight-sliderLeft;
        addText(controls,"SIZE",14.0f,75.0f,0.85f,0.86f,0.91f,1.0f,width_,height_);
        addRect(controls,sliderLeft,sliderY-3.0f,sliderWidth,6.0f,0.20f,0.25f,0.31f,0.94f,width_,height_);
        addRect(controls,sliderLeft,sliderY-3.0f,sliderWidth*sliderT,6.0f,0.16f,0.66f,0.92f,0.98f,width_,height_);
        addCircle(controls,sliderLeft+sliderWidth*sliderT,sliderY,9.0f,0.92f,0.96f,1.0f,1.0f,width_,height_);
        char sizeLabel[20]{};
        std::snprintf(sizeLabel,sizeof(sizeLabel),"%.2fX",static_cast<double>(carScale));
        addText(controls,sizeLabel,std::max(sliderLeft+sliderWidth-34.0f,sliderLeft),96.0f,0.72f,
                0.72f,0.88f,1.0f,width_,height_);
        addRect(controls,w-86.0f,6.0f,78.0f,36.0f,0.52f,0.13f,0.11f,0.96f,width_,height_);
        addText(controls,"EDIT",w-70.0f,20.0f,1.0f,1.0f,1.0f,1.0f,width_,height_);
        const float cy=h-100.0f;
        const float steerRadius=std::clamp(w*0.075f,28.0f,38.0f);
        const float leftX=72.0f,rightX=158.0f;
        addCircle(controls,leftX,cy,steerRadius,steerLeftPressed?0.16f:0.075f,
                  steerLeftPressed?0.48f:0.12f,steerLeftPressed?0.82f:0.18f,0.90f,width_,height_);
        addCircle(controls,rightX,cy,steerRadius,steerRightPressed?0.16f:0.075f,
                  steerRightPressed?0.48f:0.12f,steerRightPressed?0.82f:0.18f,0.90f,width_,height_);
        addText(controls,"<",leftX-5.0f,cy-6.0f,1.8f,1.0f,1.0f,1.0f,width_,height_);
        addText(controls,">",rightX-5.0f,cy-6.0f,1.8f,1.0f,1.0f,1.0f,width_,height_);
        addText(controls,"LEFT",leftX-16.0f,cy+52.0f,0.70f,0.88f,0.93f,1.0f,width_,height_);
        addText(controls,"RIGHT",rightX-23.0f,cy+52.0f,0.70f,0.88f,0.93f,1.0f,width_,height_);
        const float radius=std::clamp(w*0.085f,30.0f,42.0f);
        const float brakeX=w-146.0f,gasX=w-62.0f;
        addCircle(controls,brakeX,cy,radius,brakePressed?0.62f:0.27f,brakePressed?0.16f:0.20f,0.15f,0.88f,width_,height_);
        addText(controls,"BRAKE",brakeX-24.0f,cy+3.0f,0.70f,1.0f,1.0f,1.0f,width_,height_);
        addCircle(controls,gasX,cy,radius,0.12f,throttlePressed?0.62f:0.36f,throttlePressed?0.33f:0.22f,0.90f,width_,height_);
        addText(controls,"ACCEL",gasX-19.0f,cy+3.0f,0.72f,1.0f,1.0f,1.0f,width_,height_);
        glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(uiProgram_);glBindVertexArray(uiVertexArray_);glBindBuffer(GL_ARRAY_BUFFER,uiVertexBuffer_);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(controls.size()*sizeof(UiVertex)),controls.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(controls.size()));
        glBindVertexArray(0);glUseProgram(0);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
        return;
    }
    const SceneObjectSpec* selected=(selectedIndex>=0&&selectedIndex<static_cast<int>(scene.objects.size()))
        ?&scene.objects[static_cast<std::size_t>(selectedIndex)]:nullptr;
    if(selected)drawTransformGizmo(scene,selectedIndex,activeAxis);
    std::vector<UiVertex> v;
    v.reserve(18000);
    const float left=static_cast<float>(leftPanelWidth());
    const float right=static_cast<float>(width_-rightPanelWidth());
    const float rightW=static_cast<float>(rightPanelWidth());

    // Docked editor chrome: no bottom toolbar or bottom Inspector strip.
    addRect(v,0,0,static_cast<float>(width_),static_cast<float>(toolbarHeight()),0.075f,0.090f,0.12f,1.0f,width_,height_);
    addText(v,"KIX",12.0f,14.0f,1.8f,0.42f,0.78f,1.0f,width_,height_);
    addText(v,"3D WORLD EDITOR",52.0f,15.0f,1.1f,0.86f,0.91f,0.98f,width_,height_);
    addRect(v,static_cast<float>(width_-211),5.0f,60.0f,40.0f,moveMode?0.12f:0.11f,moveMode?0.42f:0.16f,moveMode?0.34f:0.22f,1.0f,width_,height_);
    addText(v,"MOVE",static_cast<float>(width_-201),21.0f,1.05f,1,1,1,width_,height_);
    addRect(v,static_cast<float>(width_-145),5.0f,60.0f,40.0f,0.12f,0.30f,0.22f,1.0f,width_,height_);
    addText(v,"SAVE",static_cast<float>(width_-135),21.0f,1.05f,1,1,1,width_,height_);
    addRect(v,static_cast<float>(width_-79),5.0f,72.0f,40.0f,running?0.48f:0.16f,running?0.18f:0.40f,running?0.12f:0.28f,1.0f,width_,height_);
    addText(v,running?"STOP":"RUN",static_cast<float>(width_-65),21.0f,1.05f,1,1,1,width_,height_);

    // Left asset dock and scene hierarchy.
    addRect(v,0.0f,50.0f,left,static_cast<float>(height_-50),0.070f,0.085f,0.11f,0.99f,width_,height_);
    addText(v,"ASSETS",10.0f,55.0f,1.15f,0.58f,0.80f,0.98f,width_,height_);
    const float tileW=(left-22.0f)/2.0f;
    const std::array<std::string,4> assetNames={"CUBE","SPHERE","PLANE","CYLINDER"};
    for(int i=0;i<4;++i) {
        const float x=8.0f+static_cast<float>(i%2)*(tileW+6.0f);
        const float y=82.0f+static_cast<float>(i/2)*45.0f;
        addRect(v,x,y,tileW,38.0f,0.13f,0.16f,0.21f,1.0f,width_,height_);
        addText(v,assetNames[static_cast<std::size_t>(i)],x+5.0f,y+16.0f,0.95f,
                0.92f,0.95f,0.98f,width_,height_);
    }
    addRect(v,0.0f,177.0f,left,1.0f,0.19f,0.24f,0.29f,1.0f,width_,height_);
    addText(v,"SCENE",10.0f,190.0f,1.2f,0.58f,0.80f,0.98f,width_,height_);
    const int maxRows=std::max(0,(height_-265)/31);
    for(int i=0;i<static_cast<int>(scene.objects.size())&&i<maxRows;++i) {
        const float y=208.0f+static_cast<float>(i)*31.0f;
        const bool active=i==selectedIndex;
        addRect(v,5.0f,y, left-10.0f,28.0f,
                active?0.12f:0.085f,active?0.28f:0.105f,active?0.34f:0.13f,1.0f,width_,height_);
        std::string name=upper(scene.objects[static_cast<std::size_t>(i)].name);
        if(name.size()>16U) name.resize(16U);
        addText(v,name,11.0f,y+9.0f,0.98f,active?1.0f:0.78f,active?1.0f:0.84f,1.0f,width_,height_);
    }
    addRect(v,7.0f,static_cast<float>(height_-43),left-14.0f,34.0f,0.14f,0.18f,0.24f,1.0f,width_,height_);
    addText(v,"RENAME SELECTED",12.0f,static_cast<float>(height_-30),0.82f,0.95f,0.96f,1.0f,width_,height_);

    // Right Inspector dock.
    addRect(v,right,50.0f,rightW,static_cast<float>(height_-50),0.075f,0.09f,0.12f,0.99f,width_,height_);
    addRect(v,right,50.0f,rightW,1.0f,0.22f,0.28f,0.34f,1.0f,width_,height_);
    addText(v,"INSPECTOR",right+10.0f,55.0f,1.1f,0.58f,0.80f,0.98f,width_,height_);
    if(selected) {
        addRect(v,right+8.0f,76.0f,rightW-16.0f,25.0f,0.12f,0.15f,0.20f,1.0f,width_,height_);
        std::string name=upper(selected->name);
        if(name.size()>20U) name.resize(20U);
        addText(v,name,right+14.0f,85.0f,0.9f,0.95f,0.97f,1.0f,width_,height_);
        addText(v,"AXIS",right+10.0f,117.0f,0.85f,0.68f,0.78f,0.87f,width_,height_);
        for(int i=0;i<3;++i) {
            const float x=right+48.0f+static_cast<float>(i)*52.0f;
            const bool active=i==activeAxis;
            addRect(v,x,108.0f,44.0f,27.0f,active?0.12f:0.12f,active?0.38f:0.16f,active?0.34f:0.22f,1.0f,width_,height_);
            addText(v,std::string(1,static_cast<char>('X'+i)),x+17.0f,118.0f,1.0f,1,1,1,width_,height_);
        }
        const auto propertyRow=[&](float labelY,float buttonY,const std::string& label,
                                   const std::vector<std::string>& buttons,int colorMode) {
            addText(v,label,right+9.0f,labelY,0.82f,0.76f,0.84f,0.94f,width_,height_);
            const float cellW=(rightW-16.0f)/static_cast<float>(buttons.size());
            for(std::size_t i=0;i<buttons.size();++i) {
                const float bx=right+8.0f+static_cast<float>(i)*cellW;
                addRect(v,bx,buttonY,cellW-2.0f,30.0f,0.13f,0.17f,0.22f,1.0f,width_,height_);
                const float scale=std::min(0.92f,(cellW-5.0f)/(static_cast<float>(buttons[i].size())*6.0f));
                const float textW=static_cast<float>(buttons[i].size())*6.0f*scale;
                addText(v,buttons[i],bx+(cellW-2.0f-textW)*0.5f,buttonY+11.0f,scale,
                        colorMode==1?0.95f:0.88f,0.94f,1.0f,width_,height_);
            }
        };
        propertyRow(143.0f,159.0f,vectorLabel("POSITION",selected->position),{"X-","X+","Y-","Y+","Z-","Z+"},0);
        propertyRow(202.0f,218.0f,vectorLabel("ROT",selected->rotationDegrees),{"X-","X+","Y-","Y+","Z-","Z+"},0);
        propertyRow(260.0f,276.0f,vectorLabel("SCALE",selected->scale),{"X-","X+","Y-","Y+","Z-","Z+"},0);
        char text[64]{};
        std::snprintf(text,sizeof(text),"ROUGHNESS %.2f",static_cast<double>(selected->material.roughness));
        propertyRow(318.0f,334.0f,text,{"-","+"},0);
        std::snprintf(text,sizeof(text),"METALLIC %.2f",static_cast<double>(selected->material.metallic));
        propertyRow(366.0f,382.0f,text,{"-","+"},0);
        std::snprintf(text,sizeof(text),"COLOR %.1f %.1f %.1f",
                      static_cast<double>(selected->material.baseColor.x),
                      static_cast<double>(selected->material.baseColor.y),
                      static_cast<double>(selected->material.baseColor.z));
        propertyRow(414.0f,430.0f,text,{"R-","R+","G-","G+","B-","B+"},1);
        addRect(v,right+8.0f,463.0f,rightW-16.0f,27.0f,
                selected->collisionEnabled?0.13f:0.12f,selected->collisionEnabled?0.36f:0.17f,
                selected->collisionEnabled?0.25f:0.22f,1.0f,width_,height_);
        addText(v,selected->collisionEnabled?"ACTIVE COLLISION: ON":"ACTIVE COLLISION: OFF",
                right+13.0f,472.0f,0.80f,1.0f,1.0f,1.0f,width_,height_);
        addRect(v,right+8.0f,496.0f,rightW-16.0f,27.0f,0.18f,0.23f,0.31f,1.0f,width_,height_);
        addText(v,"COLOR PICKER",right+13.0f,505.0f,0.86f,1.0f,1.0f,1.0f,width_,height_);
        if(colorPaletteMode) {
            const std::array<std::array<float,3>,8> palette={{
                {{1.0f,0.20f,0.16f}},{{0.98f,0.52f,0.13f}},{{1.0f,0.86f,0.18f}},{{0.22f,0.82f,0.32f}},
                {{0.14f,0.62f,0.98f}},{{0.28f,0.34f,0.98f}},{{0.72f,0.30f,0.92f}},{{0.90f,0.93f,0.98f}}
            }};
            const float swatchW=(rightW-24.0f)/4.0f;
            for(int i=0;i<8;++i) {
                const float sx=right+8.0f+static_cast<float>(i%4)*swatchW;
                const float sy=532.0f+static_cast<float>(i/4)*31.0f;
                const auto& color=palette[static_cast<std::size_t>(i)];
                addRect(v,sx,sy,swatchW-3.0f,26.0f,color[0],color[1],color[2],1.0f,width_,height_);
            }
        }
    } else {
        addText(v,"SELECT AN OBJECT",right+12.0f,94.0f,0.98f,0.78f,0.85f,0.92f,width_,height_);
        addText(v,"TAP A SHAPE OR",right+12.0f,119.0f,0.98f,0.78f,0.85f,0.92f,width_,height_);
        addText(v,"DRAG FROM ASSETS",right+12.0f,139.0f,0.98f,0.78f,0.85f,0.92f,width_,height_);
    }
            addRect(v,right+8.0f,598.0f,rightW-16.0f,32.0f,0.15f,0.20f,0.27f,1.0f,width_,height_);
        const std::string textureLabel=!selected?"TEXTURE SELECT OBJECT":(selected->textureName.empty()?"TEXTURE NONE":std::string("TEXTURE ")+upper(selected->textureName));
        addText(v,textureLabel,right+13.0f,608.0f,0.92f,1.0f,1.0f,1.0f,width_,height_);

    addRect(v,right+8.0f,638.0f,rightW-16.0f,32.0f,0.15f,0.20f,0.27f,1.0f,width_,height_);
    addText(v,scene.skyboxEnabled?"SKYBOX ON":"SKYBOX OFF",right+13.0f,648.0f,0.95f,1,1,1,width_,height_);

    // Coordinates stay near selection; axis arrows are real world-space lines.
    if(selected) {
        const Vector3 pos=selected->position;float sx=0,sy=0;
        if(worldToScreen(scene,pos,sx,sy)) {
            addRect(v,sx+12.0f,sy-34.0f,116.0f,27.0f,0.025f,0.045f,0.065f,0.88f,width_,height_);
            char xyz[112]{};std::snprintf(xyz,sizeof(xyz),"X%.1f Y%.1f Z%.1f",
                static_cast<double>(pos.x),static_cast<double>(pos.y),static_cast<double>(pos.z));
            addText(v,xyz,sx+17.0f,sy-25.0f,0.9f,1,1,1,width_,height_);
        }
    }
    if(draggingPrimitive) {
        addRect(v,pointerX-42.0f,pointerY-17.0f,92.0f,26.0f,0.10f,0.23f,0.32f,0.94f,width_,height_);
        addText(v,std::string("DROP ")+typeLabel(primitiveType),pointerX-36.0f,pointerY-8.0f,
                0.9f,1.0f,1.0f,1.0f,width_,height_);
    }
    if(moveMode) addText(v,"MOVE MODE",left+12.0f,static_cast<float>(height_-17),
                         0.85f,0.95f,0.85f,0.45f,width_,height_);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(uiProgram_);
    glBindVertexArray(uiVertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER,uiVertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(v.size()*sizeof(UiVertex)),v.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(v.size()));
    glBindVertexArray(0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void GLES3Renderer::drawTransformGizmo(const SceneDocument& scene,int selectedIndex,int activeAxis) {
    if(selectedIndex<0||selectedIndex>=static_cast<int>(scene.objects.size())||!gridProgram_)return;
    const Vector3 origin=scene.objects[static_cast<std::size_t>(selectedIndex)].position;
    const float len=std::clamp((scene.camera.position()-scene.camera.target()).length()*0.22f,1.55f,3.20f);
    const std::array<Vector3,3> dirs={Vector3{1,0,0},Vector3{0,1,0},Vector3{0,0,1}};
    const std::array<std::array<float,3>,3> colors={std::array<float,3>{0.98f,0.18f,0.16f},
        std::array<float,3>{0.16f,0.92f,0.28f},std::array<float,3>{0.18f,0.48f,1.0f}};
    std::vector<GridVertex> data;data.reserve(18);
    for(int axis=0;axis<3;++axis){const Vector3 d=dirs[static_cast<std::size_t>(axis)],tip=origin+d*len;
        const Vector3 side=(axis==1?Vector3{1,0,0}:Vector3{0,1,0})*(len*0.10f),back=d*(len*0.20f);
        auto color=colors[static_cast<std::size_t>(axis)];if(activeAxis==axis)color={1.0f,1.0f,0.78f};
        const auto add=[&](const Vector3& p){data.push_back({p.x,p.y,p.z,color[0],color[1],color[2]});};
        add(origin);add(tip);add(tip);add(tip-back+side);add(tip);add(tip-back-side);}
    glViewport(leftPanelWidth(),0,std::max(1,width_-leftPanelWidth()-rightPanelWidth()),std::max(1,height_-viewportTop()));
    glEnable(GL_DEPTH_TEST);glUseProgram(gridProgram_);const Matrix4 vp=projection_*scene.camera.viewMatrix();
    glUniformMatrix4fv(gridViewProjectionLocation_,1,GL_FALSE,vp.data());glBindVertexArray(gridVertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER,gridVertexBuffer_);glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(data.size()*sizeof(GridVertex)),data.data(),GL_STREAM_DRAW);
    glLineWidth(4.0f);glDrawArrays(GL_LINES,0,static_cast<GLsizei>(data.size()));
    glBindVertexArray(0);glUseProgram(0);glViewport(0,0,width_,height_);
}
int GLES3Renderer::pickGizmoAxis(const SceneDocument& scene,int selectedIndex,float x,float y) const noexcept {
    if(selectedIndex<0||selectedIndex>=static_cast<int>(scene.objects.size()))return -1;
    const Vector3 origin=scene.objects[static_cast<std::size_t>(selectedIndex)].position;
    const float len=std::clamp((scene.camera.position()-scene.camera.target()).length()*0.22f,1.55f,3.20f);
    float sx=0,sy=0;if(!worldToScreen(scene,origin,sx,sy))return -1;
    const std::array<Vector3,3> dirs={Vector3{1,0,0},Vector3{0,1,0},Vector3{0,0,1}};
    float best=54.0f;int hit=-1;
    for(int axis=0;axis<3;++axis) {
        float ex=0,ey=0;
        if(!worldToScreen(scene,origin+dirs[static_cast<std::size_t>(axis)]*len,ex,ey)) continue;
        const float vx=ex-sx,vy=ey-sy,den=vx*vx+vy*vy;
        if(den<1.0f) continue;
        // Ignore the first segment next to the object origin to avoid accidental drags.
        const float t=std::clamp(((x-sx)*vx+(y-sy)*vy)/den,0.16f,1.0f);
        const float dx=x-(sx+t*vx),dy=y-(sy+t*vy);
        const float lineDistance=std::sqrt(dx*dx+dy*dy);
        const float tipDx=x-ex,tipDy=y-ey;
        const float tipDistance=std::sqrt(tipDx*tipDx+tipDy*tipDy);
        const float distance=std::min(lineDistance,tipDistance*0.82f);
        if(distance<best) { best=distance;hit=axis; }
    }
    return hit;
}
void GLES3Renderer::dragObjectAlongAxis(SceneDocument& scene,int selectedIndex,int axis,float px,float py,float x,float y) const noexcept {
    if(selectedIndex<0||selectedIndex>=static_cast<int>(scene.objects.size())||axis<0||axis>2)return;
    auto& object=scene.objects[static_cast<std::size_t>(selectedIndex)];
    const Vector3 direction=axis==0?Vector3{1,0,0}:(axis==1?Vector3{0,1,0}:Vector3{0,0,1});
    float sx=0,sy=0,ex=0,ey=0;
    if(!worldToScreen(scene,object.position,sx,sy)||
       !worldToScreen(scene,object.position+direction*2.0f,ex,ey)) return;
    const float vx=ex-sx,vy=ey-sy,den=vx*vx+vy*vy;
    float amount=0.0f;
    if(den>=0.08f) amount=std::clamp(((x-px)*vx+(y-py)*vy)/den*2.0f,-2.5f,2.5f);
    else amount=(axis==1?-(y-py):(x-px))*0.008f;
    object.position+=direction*amount;
}

void GLES3Renderer::shutdown() noexcept {
    for(auto& mesh:meshes_) shutdownMesh(mesh);
    if(jointPaletteTexture_)glDeleteTextures(1,&jointPaletteTexture_);
    jointPaletteTexture_=0;
    for(auto& model:models_) {
        for(auto& primitive:model.second.primitives)shutdownMesh(primitive.mesh);
        for(auto texture:model.second.textures)if(texture)glDeleteTextures(1,&texture);
    }
    models_.clear();
    for(auto& item:textures_)if(item.second)glDeleteTextures(1,&item.second);
    textures_.clear();
    if(skyboxProgram_)glDeleteProgram(skyboxProgram_);
    skyboxProgram_=0;skyboxViewProjectionLocation_=skyboxEnvironmentLocation_=-1;
    albedoTextureLocation_=hasTextureLocation_=-1;
    skinEnabledLocation_=jointCountLocation_=jointPaletteLocation_=-1;
    if(shadowTexture_)glDeleteTextures(1,&shadowTexture_);
    if(shadowFramebuffer_)glDeleteFramebuffers(1,&shadowFramebuffer_);
    if(environmentCube_)glDeleteTextures(1,&environmentCube_);
    if(reflectionCube_)glDeleteTextures(1,&reflectionCube_);
    if(reflectionFramebuffer_)glDeleteFramebuffers(1,&reflectionFramebuffer_);
    if(reflectionDepthBuffer_)glDeleteRenderbuffers(1,&reflectionDepthBuffer_);
    reflectionCube_=reflectionFramebuffer_=reflectionDepthBuffer_=0;
    reflectionReady_=false;reflectionFace_=0;
    if(shadowProgram_)glDeleteProgram(shadowProgram_);
    shadowTexture_=shadowFramebuffer_=environmentCube_=shadowProgram_=0;
    shadowsReady_=false;
    if(gridVertexBuffer_) glDeleteBuffers(1,&gridVertexBuffer_);
    if(gridVertexArray_) glDeleteVertexArrays(1,&gridVertexArray_);
    if(gridProgram_) glDeleteProgram(gridProgram_);
    if(uiVertexBuffer_) glDeleteBuffers(1,&uiVertexBuffer_);
    if(uiVertexArray_) glDeleteVertexArrays(1,&uiVertexArray_);
    if(uiProgram_) glDeleteProgram(uiProgram_);
    if(program_) glDeleteProgram(program_);
    gridVertexBuffer_=gridVertexArray_=gridProgram_=0;
    uiVertexBuffer_=uiVertexArray_=uiProgram_=program_=0;
    mvpLocation_=modelLocation_=colorLocation_=-1;
    roughnessLocation_=metallicLocation_=cameraLocation_=-1;
    gridViewProjectionLocation_=-1;
    shadowModelLocation_=shadowViewProjectionLocation_=lightViewProjectionLocation_=-1;
    shadowMapLocation_=environmentMapLocation_=shadowsEnabledLocation_=-1;
}

} // namespace kix
