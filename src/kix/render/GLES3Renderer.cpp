#include "kix/render/GLES3Renderer.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kix {
namespace {
GLuint compileShader(GLenum type,const char* source,std::string* error) {
    const GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=GL_FALSE;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(ok==GL_FALSE) {
        GLint size=0; glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&size);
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
        GLint size=0; glGetProgramiv(program,GL_INFO_LOG_LENGTH,&size);
        std::string log(static_cast<std::size_t>(size>1?size:1),'\0');
        glGetProgramInfoLog(program,size,nullptr,log.data());
        if(error) *error=log;
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

struct UiVertex { float x,y,r,g,b,a; };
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
        default: return {0,0,0,0,0,0,0};
    }
}
void addRect(std::vector<UiVertex>& out,float x,float y,float w,float h,
             float r,float g,float b,float a,int screenWidth,int screenHeight) {
    const float left=2.0f*x/static_cast<float>(screenWidth)-1.0f;
    const float right=2.0f*(x+w)/static_cast<float>(screenWidth)-1.0f;
    const float top=1.0f-2.0f*y/static_cast<float>(screenHeight);
    const float bottom=1.0f-2.0f*(y+h)/static_cast<float>(screenHeight);
    const UiVertex tl{left,top,r,g,b,a},tr{right,top,r,g,b,a};
    const UiVertex br{right,bottom,r,g,b,a},bl{left,bottom,r,g,b,a};
    out.insert(out.end(),{tl,bl,br,tl,br,tr});
}
void addText(std::vector<UiVertex>& out,const std::string& value,float x,float y,
             float scale,float r,float g,float b,int screenWidth,int screenHeight) {
    float cursor=x;
    for(char c:value) {
        const Glyph rows=glyph(c);
        for(int row=0;row<7;++row) {
            for(int col=0;col<5;++col) {
                if((rows[static_cast<std::size_t>(row)]&(1U<<(4-col)))!=0)
                    addRect(out,cursor+static_cast<float>(col)*scale,
                            y+static_cast<float>(row)*scale,scale,scale,r,g,b,1.0f,
                            screenWidth,screenHeight);
            }
        }
        cursor+=6.0f*scale;
    }
}
}

bool GLES3Renderer::uploadMesh(GpuMesh& target,const Mesh& mesh) {
    if(!mesh.valid()||mesh.indices.size()>static_cast<std::size_t>(INT32_MAX)) return false;
    std::vector<float> vertexData;
    vertexData.reserve(mesh.vertices.size()*6U);
    for(const Vertex& vertex:mesh.vertices) {
        vertexData.insert(vertexData.end(),{vertex.position.x,vertex.position.y,vertex.position.z,
                                             vertex.normal.x,vertex.normal.y,vertex.normal.z});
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
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*static_cast<GLsizei>(sizeof(float)),
                          reinterpret_cast<void*>(3U*sizeof(float)));
    glBindVertexArray(0);
    target.indexCount=static_cast<int>(mesh.indices.size());
    return glGetError()==GL_NO_ERROR;
}

void GLES3Renderer::shutdownMesh(GpuMesh& mesh) noexcept {
    if(mesh.indexBuffer) glDeleteBuffers(1,&mesh.indexBuffer);
    if(mesh.vertexBuffer) glDeleteBuffers(1,&mesh.vertexBuffer);
    if(mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
    mesh=GpuMesh{};
}

bool GLES3Renderer::initialize(std::string* error) {
    static const char* vertexSource=
        "#version 300 es\n"
        "layout(location=0) in vec3 aPosition; layout(location=1) in vec3 aNormal;\n"
        "uniform mat4 uMvp; uniform mat4 uModel;\n"
        "out vec3 vWorldPosition; out vec3 vWorldNormal;\n"
        "void main(){ vec4 world=uModel*vec4(aPosition,1.0);"
        "vWorldPosition=world.xyz;"
        "vWorldNormal=mat3(transpose(inverse(uModel)))*aNormal;"
        "gl_Position=uMvp*vec4(aPosition,1.0); }\n";
    static const char* fragmentSource=
        "#version 300 es\n"
        "precision highp float; in vec3 vWorldPosition; in vec3 vWorldNormal;\n"
        "uniform vec3 uColor; uniform vec3 uCameraPosition;"
        "uniform float uRoughness; uniform float uMetallic; out vec4 outColor;\n"
        "void main(){ vec3 N=normalize(vWorldNormal);"
        "vec3 L=normalize(vec3(0.45,0.82,0.36));"
        "vec3 V=normalize(uCameraPosition-vWorldPosition);"
        "vec3 H=normalize(L+V); float ndl=max(dot(N,L),0.0);"
        "float shine=mix(96.0,5.0,clamp(uRoughness,0.0,1.0));"
        "vec3 f0=mix(vec3(0.04),uColor,clamp(uMetallic,0.0,1.0));"
        "float spec=pow(max(dot(N,H),0.0),shine)*mix(0.22,1.0,uMetallic);"
        "vec3 diffuse=uColor*(1.0-uMetallic)*(0.18+0.82*ndl);"
        "vec3 result=diffuse+f0*spec;"
        "outColor=vec4(result,1.0); }\n";
    program_=linkProgram(vertexSource,fragmentSource,error);
    if(!program_) return false;
    mvpLocation_=glGetUniformLocation(program_,"uMvp");
    modelLocation_=glGetUniformLocation(program_,"uModel");
    colorLocation_=glGetUniformLocation(program_,"uColor");
    roughnessLocation_=glGetUniformLocation(program_,"uRoughness");
    metallicLocation_=glGetUniformLocation(program_,"uMetallic");
    cameraLocation_=glGetUniformLocation(program_,"uCameraPosition");

    const std::array<Mesh,4> sourceMeshes={
        MeshFactory::cube(),MeshFactory::sphere(),MeshFactory::plane(),MeshFactory::cylinder()
    };
    for(std::size_t i=0;i<sourceMeshes.size();++i) {
        if(!uploadMesh(meshes_[i],sourceMeshes[i])) {
            if(error) *error="Could not upload primitive mesh to OpenGL";
            shutdown();
            return false;
        }
    }

    static const char* uiVertex=
        "#version 300 es\n"
        "layout(location=0) in vec2 aPosition; layout(location=1) in vec4 aColor;"
        "out vec4 vColor; void main(){ gl_Position=vec4(aPosition,0.0,1.0); vColor=aColor; }\n";
    static const char* uiFragment=
        "#version 300 es\n"
        "precision mediump float; in vec4 vColor; out vec4 outColor;"
        "void main(){ outColor=vColor; }\n";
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

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    if(error) error->clear();
    return glGetError()==GL_NO_ERROR;
}

void GLES3Renderer::resize(int width,int height) {
    width_=width>0?width:1;
    height_=height>0?height:1;
    glViewport(0,0,width_,height_);
    projection_=Matrix4::perspective(1.04719755f,static_cast<float>(width_)/static_cast<float>(height_),0.1f,150.0f);
}

void GLES3Renderer::draw(const SceneDocument& scene,float elapsedSeconds) {
    glViewport(0,0,width_,height_);
    glClearColor(0.025f,0.040f,0.070f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(!program_) return;
    glUseProgram(program_);
    const Matrix4 view=scene.camera.viewMatrix();
    const Vector3 cameraPosition=scene.camera.position();
    glUniform3f(cameraLocation_,cameraPosition.x,cameraPosition.y,cameraPosition.z);
    const auto drawObject=[&](const SceneObjectSpec& object) {
        const std::size_t meshIndex=static_cast<std::size_t>(object.type);
        if(meshIndex>=meshes_.size()||meshes_[meshIndex].vao==0) return;
        Vector3 rotationDegrees=object.rotationDegrees+object.rotatePerSecondDegrees*elapsedSeconds;
        if(object.spin&&object.rotatePerSecondDegrees.lengthSquared()<1.0e-8f)
            rotationDegrees.y+=elapsedSeconds*45.0f;
        const Vector3 rotationRadians=rotationDegrees*(3.1415926535f/180.0f);
        const Quaternion rotation=Quaternion::fromEulerRadians(rotationRadians);
        const Vector3 position=object.position+object.movePerSecond*elapsedSeconds;
        const Matrix4 model=Matrix4::translation(position)*Matrix4::rotation(rotation)*Matrix4::scaling(object.scale);
        const Matrix4 mvp=projection_*view*model;
        glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mvp.data());
        glUniformMatrix4fv(modelLocation_,1,GL_FALSE,model.data());
        glUniform3f(colorLocation_,object.material.baseColor.x,object.material.baseColor.y,object.material.baseColor.z);
        glUniform1f(roughnessLocation_,object.material.roughness);
        glUniform1f(metallicLocation_,object.material.metallic);
        glBindVertexArray(meshes_[meshIndex].vao);
        glDrawElements(GL_TRIANGLES,meshes_[meshIndex].indexCount,GL_UNSIGNED_INT,nullptr);
    };
    if(!scene.objects.empty()) {
        for(const auto& object:scene.objects) drawObject(object);
    } else {
        for(const auto& object:scene.cubes) drawObject(object);
    }
    glBindVertexArray(0);
    glUseProgram(0);
}

int GLES3Renderer::editorButtonAt(float x,float y) const noexcept {
    if(y<0.0f||y>static_cast<float>(toolbarHeight())||width_<=0) return -1;
    const int index=static_cast<int>(x/(static_cast<float>(width_)/7.0f));
    return index>=0&&index<7?index:-1;
}

void GLES3Renderer::drawEditorUI(int selectedIndex,bool moveMode,const std::string& selectedName) {
    if(!uiProgram_||!uiVertexArray_) return;
    std::vector<UiVertex> vertices;
    vertices.reserve(6000);
    addRect(vertices,0,0,static_cast<float>(width_),static_cast<float>(toolbarHeight()),
            0.025f,0.035f,0.060f,0.96f,width_,height_);
    static const std::array<std::string,7> labels={"CUBE","SPHERE","PLANE","CYL","NEXT","MOVE","SAVE"};
    const float buttonWidth=static_cast<float>(width_)/7.0f;
    for(int i=0;i<7;++i) {
        const bool active=(i==5&&moveMode);
        const bool addButton=(i<=3);
        const float pad=4.0f;
        const float x=static_cast<float>(i)*buttonWidth+pad;
        const float y=6.0f;
        addRect(vertices,x,y,buttonWidth-2.0f*pad,46.0f,
                active?0.10f:(addButton?0.075f:0.09f),
                active?0.35f:(addButton?0.12f:0.16f),
                active?0.28f:(addButton?0.20f:0.24f),1.0f,width_,height_);
        const std::string& label=labels[static_cast<std::size_t>(i)];
        const float scale=std::min(2.0f,(buttonWidth-12.0f)/(static_cast<float>(label.size())*6.0f));
        const float textWidth=static_cast<float>(label.size())*6.0f*scale;
        addText(vertices,label,x+(buttonWidth-2.0f*pad-textWidth)*0.5f,
                y+(46.0f-7.0f*scale)*0.5f,scale,0.90f,0.96f,1.0f,width_,height_);
    }
    addRect(vertices,0,55.0f,static_cast<float>(width_),13.0f,0.035f,0.055f,0.085f,0.98f,width_,height_);
    std::string status="OBJECT "+std::to_string(std::max(0,selectedIndex+1))+" : "+selectedName;
    if(status.size()>28U) status.resize(28U);
    addText(vertices,status,8.0f,58.0f,1.0f,0.55f,0.80f,0.95f,width_,height_);
    addText(vertices,moveMode?"DRAG TO MOVE":"DRAG TO ORBIT",static_cast<float>(width_)-150.0f,
            58.0f,1.0f,0.68f,0.90f,0.72f,width_,height_);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(uiProgram_);
    glBindVertexArray(uiVertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER,uiVertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(UiVertex)),
                 vertices.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(vertices.size()));
    glBindVertexArray(0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void GLES3Renderer::shutdown() noexcept {
    for(auto& mesh:meshes_) shutdownMesh(mesh);
    if(uiVertexBuffer_) glDeleteBuffers(1,&uiVertexBuffer_);
    if(uiVertexArray_) glDeleteVertexArrays(1,&uiVertexArray_);
    if(uiProgram_) glDeleteProgram(uiProgram_);
    if(program_) glDeleteProgram(program_);
    uiVertexBuffer_=uiVertexArray_=uiProgram_=program_=0;
    mvpLocation_=modelLocation_=colorLocation_=-1;
    roughnessLocation_=metallicLocation_=cameraLocation_=uiResolutionLocation_=-1;
}

} // namespace kix
