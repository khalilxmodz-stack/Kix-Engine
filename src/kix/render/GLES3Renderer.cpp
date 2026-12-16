#include "kix/render/GLES3Renderer.hpp"
#include <GLES3/gl3.h>
#include <cmath>
#include <string>
namespace kix {
namespace {
GLuint compileShader(GLenum type,const char* source,std::string* error){
    const GLuint shader=glCreateShader(type);glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);
    GLint ok=GL_FALSE;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(ok==GL_FALSE){
        GLint size=0;glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&size);
        std::string log(static_cast<std::size_t>(size>1?size:1),'\0');
        glGetShaderInfoLog(shader,size,nullptr,log.data());if(error)*error=log;
        glDeleteShader(shader);return 0;
    }
    return shader;
}
}
bool GLES3Renderer::initialize(std::string* error){
    static const char* vertexSource=
        "#version 300 es\n"
        "layout(location=0) in vec3 aPosition;\n"
        "layout(location=1) in vec3 aFaceColor;\n"
        "uniform mat4 uMvp; out vec3 vFaceColor;\n"
        "void main(){ gl_Position=uMvp*vec4(aPosition,1.0); vFaceColor=aFaceColor; }\n";
    static const char* fragmentSource=
        "#version 300 es\n"
        "precision mediump float; in vec3 vFaceColor; uniform vec3 uTint; out vec4 outColor;\n"
        "void main(){ outColor=vec4(vFaceColor*uTint,1.0); }\n";
    const GLuint vertex=compileShader(GL_VERTEX_SHADER,vertexSource,error);
    if(!vertex)return false;
    const GLuint fragment=compileShader(GL_FRAGMENT_SHADER,fragmentSource,error);
    if(!fragment){glDeleteShader(vertex);return false;}
    program_=glCreateProgram();glAttachShader(program_,vertex);glAttachShader(program_,fragment);
    glLinkProgram(program_);glDeleteShader(vertex);glDeleteShader(fragment);
    GLint linked=GL_FALSE;glGetProgramiv(program_,GL_LINK_STATUS,&linked);
    if(linked==GL_FALSE){
        GLint size=0;glGetProgramiv(program_,GL_INFO_LOG_LENGTH,&size);
        std::string log(static_cast<std::size_t>(size>1?size:1),'\0');
        glGetProgramInfoLog(program_,size,nullptr,log.data());if(error)*error=log;
        shutdown();return false;
    }
    mvpLocation_=glGetUniformLocation(program_,"uMvp");
    tintLocation_=glGetUniformLocation(program_,"uTint");

    // Six independently shaded faces: 24 vertices and 36 triangle indices.
    static const GLfloat vertices[]={
        -1,-1, 1, 1.00f,0.42f,0.34f,  1,-1, 1, 1.00f,0.42f,0.34f,
         1, 1, 1, 1.00f,0.42f,0.34f, -1, 1, 1, 1.00f,0.42f,0.34f,
         1,-1,-1, 0.35f,0.75f,1.00f, -1,-1,-1, 0.35f,0.75f,1.00f,
        -1, 1,-1, 0.35f,0.75f,1.00f,  1, 1,-1, 0.35f,0.75f,1.00f,
        -1,-1,-1, 0.48f,0.92f,0.58f, -1,-1, 1, 0.48f,0.92f,0.58f,
        -1, 1, 1, 0.48f,0.92f,0.58f, -1, 1,-1, 0.48f,0.92f,0.58f,
         1,-1, 1, 1.00f,0.78f,0.32f,  1,-1,-1, 1.00f,0.78f,0.32f,
         1, 1,-1, 1.00f,0.78f,0.32f,  1, 1, 1, 1.00f,0.78f,0.32f,
        -1, 1, 1, 0.78f,0.52f,1.00f,  1, 1, 1, 0.78f,0.52f,1.00f,
         1, 1,-1, 0.78f,0.52f,1.00f, -1, 1,-1, 0.78f,0.52f,1.00f,
        -1,-1,-1, 0.36f,0.48f,0.88f,  1,-1,-1, 0.36f,0.48f,0.88f,
         1,-1, 1, 0.36f,0.48f,0.88f, -1,-1, 1, 0.36f,0.48f,0.88f
    };
    static const GLushort indices[]={
         0,1,2,0,2,3, 4,5,6,4,6,7, 8,9,10,8,10,11,
        12,13,14,12,14,15, 16,17,18,16,18,19, 20,21,22,20,22,23
    };
    glGenVertexArrays(1,&vertexArray_);glBindVertexArray(vertexArray_);
    glGenBuffers(1,&vertexBuffer_);glBindBuffer(GL_ARRAY_BUFFER,vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_STATIC_DRAW);
    glGenBuffers(1,&indexBuffer_);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(indices),indices,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(GLfloat),nullptr);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(GLfloat),
                                                        reinterpret_cast<void*>(3*sizeof(GLfloat)));
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);
    if(error)error->clear();return true;
}
void GLES3Renderer::resize(int width,int height){
    width_=width>0?width:1;height_=height>0?height:1;
    glViewport(0,0,width_,height_);
    projection_=Matrix4::perspective(1.04719755f,static_cast<float>(width_)/static_cast<float>(height_),0.1f,100.0f);
}
void GLES3Renderer::draw(const SceneDocument& scene,float elapsedSeconds){
    glViewport(0,0,width_,height_);
    glClearColor(0.035f,0.055f,0.095f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(!program_||!vertexArray_)return;
    glUseProgram(program_);glBindVertexArray(vertexArray_);
    const Matrix4 view=Matrix4::translation({0.0f,0.0f,-5.0f});
    for(const CubeSpec& cube:scene.cubes){
        const Vector3 radians=cube.rotationDegrees*(3.1415926535f/180.0f);
        Quaternion rotation=Quaternion::fromEulerRadians(radians);
        if(cube.spin){
            const Quaternion spin=Quaternion::fromAxisAngle({0.0f,1.0f,0.0f},elapsedSeconds*0.85f);
            rotation=spin*rotation;
        }
        const Matrix4 model=Matrix4::translation(cube.position)*Matrix4::rotation(rotation)*Matrix4::scaling(cube.scale);
        const Matrix4 mvp=projection_*view*model;
        glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mvp.data());
        glUniform3f(tintLocation_,cube.color.x,cube.color.y,cube.color.z);
        glDrawElements(GL_TRIANGLES,36,GL_UNSIGNED_SHORT,nullptr);
    }
    glBindVertexArray(0);glUseProgram(0);
}
void GLES3Renderer::shutdown() noexcept{
    if(indexBuffer_)glDeleteBuffers(1,&indexBuffer_);
    if(vertexBuffer_)glDeleteBuffers(1,&vertexBuffer_);
    if(vertexArray_)glDeleteVertexArrays(1,&vertexArray_);
    if(program_)glDeleteProgram(program_);
    program_=vertexArray_=vertexBuffer_=indexBuffer_=0;
    mvpLocation_=tintLocation_=-1;
}
} // namespace kix
