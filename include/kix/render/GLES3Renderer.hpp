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
    void drawEditorUI(const SceneDocument& scene,int selectedIndex,int activeAxis,
                      bool moveMode,bool draggingPrimitive,int primitiveType,
                      float pointerX,float pointerY);
    int editorActionAt(float x,float y) const noexcept;
    int pickObject(const SceneDocument& scene,float elapsedSeconds,float x,float y) const noexcept;
    Vector3 screenToGround(const SceneDocument& scene,float x,float y) const noexcept;
    int leftPanelWidth() const noexcept { return 142; }
    int rightPanelWidth() const noexcept;
    int toolbarHeight() const noexcept { return 42; }
    int viewportTop() const noexcept { return toolbarHeight(); }
    void shutdown() noexcept;

private:
    struct GpuMesh { unsigned int vao{0},vertexBuffer{0},indexBuffer{0}; int indexCount{0}; };
    bool uploadMesh(GpuMesh& target,const Mesh& mesh);
    void shutdownMesh(GpuMesh& mesh) noexcept;
    void drawGroundAndGrid(const SceneDocument& scene);
    bool worldToScreen(const SceneDocument& scene,const Vector3& point,float& x,float& y) const noexcept;

    unsigned int program_{0};
    unsigned int uiProgram_{0},uiVertexArray_{0},uiVertexBuffer_{0};
    unsigned int gridProgram_{0},gridVertexArray_{0},gridVertexBuffer_{0};
    int gridViewProjectionLocation_{-1};
    std::array<GpuMesh,4> meshes_{};
    int mvpLocation_{-1},modelLocation_{-1},colorLocation_{-1};
    int roughnessLocation_{-1},metallicLocation_{-1},cameraLocation_{-1};
    Matrix4 projection_{Matrix4::identity()};
    int width_{1},height_{1};
};

} // namespace kix
