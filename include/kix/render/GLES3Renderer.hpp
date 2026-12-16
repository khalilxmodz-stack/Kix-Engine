#pragma once
#include "kix/script/KixScript.hpp"
#include "kix/math/Matrix4.hpp"
#include <string>
namespace kix {
class GLES3Renderer {
public:
    GLES3Renderer()=default;
    ~GLES3Renderer()=default;
    GLES3Renderer(const GLES3Renderer&)=delete;
    GLES3Renderer& operator=(const GLES3Renderer&)=delete;
    bool initialize(std::string* error=nullptr);
    void resize(int width,int height);
    void draw(const SceneDocument& scene,float elapsedSeconds);
    void shutdown() noexcept;
private:
    unsigned int program_{0},vertexArray_{0},vertexBuffer_{0},indexBuffer_{0};
    int mvpLocation_{-1},tintLocation_{-1};
    Matrix4 projection_{Matrix4::identity()};
    int width_{1},height_{1};
};
} // namespace kix
