#pragma once
#include "kix/script/KixScript.hpp"
#include "kix/math/Matrix4.hpp"
#include <array>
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
    void drawEditorUI(const SceneObjectSpec* selected,int selectedIndex,bool moveMode,
                      bool inspectorVisible,int activeAxis);
    int editorActionAt(float x,float y,bool inspectorVisible) const noexcept;
    int toolbarHeight() const noexcept { return 68; }
    int inspectorPanelTop() const noexcept;
    void shutdown() noexcept;

private:
    struct GpuMesh { unsigned int vao{0},vertexBuffer{0},indexBuffer{0}; int indexCount{0}; };
    bool uploadMesh(GpuMesh& target,const Mesh& mesh);
    void shutdownMesh(GpuMesh& mesh) noexcept;

    unsigned int program_{0};
    unsigned int uiProgram_{0},uiVertexArray_{0},uiVertexBuffer_{0};
    std::array<GpuMesh,4> meshes_{};
    int mvpLocation_{-1},modelLocation_{-1},colorLocation_{-1};
    int roughnessLocation_{-1},metallicLocation_{-1},cameraLocation_{-1};
    Matrix4 projection_{Matrix4::identity()};
    int width_{1},height_{1};
};

} // namespace kix
