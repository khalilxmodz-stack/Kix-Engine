#pragma once
#include "kix/core/SceneDocument.hpp"
#include "kix/math/Matrix4.hpp"
#include "kix/assets/ModelImporter.hpp"
#include <array>
#include <string>
#include <unordered_map>
namespace kix {
class GLES3Renderer {
public:
    GLES3Renderer()=default;
    ~GLES3Renderer()=default;
    GLES3Renderer(const GLES3Renderer&)=delete;
    GLES3Renderer& operator=(const GLES3Renderer&)=delete;
    bool initialize(std::string* error=nullptr);
    bool loadTexturePPM(const std::string& name,const std::string& ppmSource,std::string* error=nullptr);
    bool loadModel(const std::string& name,const ImportedModel& model,std::string* error=nullptr);
    void resize(int width,int height);
    void setVehicleMotion(float steeringAngle,const std::array<float,4>& suspensionLength,
                          const std::array<float,4>& wheelSpinRadians,
                          float wheelRadius,float suspensionRestLength,float wheelScale) noexcept;
    void setRuntimeMode(bool enabled) noexcept { runtimeMode_=enabled; }
    int runControlAt(float x,float y) const noexcept;
    int mapPickerIndexAt(float x,float y) const noexcept;
    void drawMapPickerUI();
    void draw(const SceneDocument& scene,float elapsedSeconds);
    void drawEditorUI(const SceneDocument& scene,int selectedIndex,int activeAxis,
                      bool moveMode,bool running,bool colorPaletteMode,
                      bool steerLeftPressed,bool steerRightPressed,
                      bool throttlePressed,bool brakePressed,
                      bool draggingPrimitive,int primitiveType,float pointerX,float pointerY,float fps,float carScale,
                      int vehicleGear,float engineRpm);
    int editorActionAt(float x,float y) const noexcept;
    int pickObject(const SceneDocument& scene,float elapsedSeconds,float x,float y) const noexcept;
    int pickGizmoAxis(const SceneDocument& scene,int selectedIndex,float x,float y) const noexcept;
    void dragObjectAlongAxis(SceneDocument& scene,int selectedIndex,int axis,
                             float previousX,float previousY,float currentX,float currentY) const noexcept;
    Vector3 screenToGround(const SceneDocument& scene,float x,float y) const noexcept;
    int leftPanelWidth() const noexcept { return runtimeMode_?0:160; }
    int rightPanelWidth() const noexcept;
    int toolbarHeight() const noexcept { return 50; }
    int viewportTop() const noexcept { return runtimeMode_?0:toolbarHeight(); }
    void shutdown() noexcept;
private:
    struct GpuMesh { unsigned int vao{0},vertexBuffer{0},indexBuffer{0}; int indexCount{0}; };
    struct GpuModelPrimitive {
        GpuMesh mesh; Material material{}; int textureIndex{-1};
        int nodeIndex{-1},skinIndex{-1};
        int vehicleWheelIndex{-1};
        Vector3 vehicleWheelCenter{};
        bool vehicleSteeringWheel{false};
    };
    struct GpuModel {
        std::vector<GpuModelPrimitive> primitives;
        std::vector<unsigned int> textures;
        ImportedModel rig;
    };
    bool uploadMesh(GpuMesh& target,const Mesh& mesh);
    void uploadSkinPalette(const std::vector<Matrix4>* palette);
    void shutdownMesh(GpuMesh& mesh) noexcept;
    bool createEnvironmentMap(std::string* error);
    bool createReflectionProbe(std::string* error);
    void captureReflectionProbe(const SceneDocument& scene,float elapsedSeconds);
    bool createShadowMap(std::string* error);
    void renderShadowMap(const SceneDocument& scene,float elapsedSeconds);
    void drawGround(const SceneDocument& scene);
    void drawSkybox(const SceneDocument& scene);
    void drawTransformGizmo(const SceneDocument& scene,int selectedIndex,int activeAxis);
    bool worldToScreen(const SceneDocument& scene,const Vector3& point,float& x,float& y) const noexcept;
    unsigned int program_{0};
    unsigned int skyboxProgram_{0};
    unsigned int uiProgram_{0},uiVertexArray_{0},uiVertexBuffer_{0};
    unsigned int gridProgram_{0},gridVertexArray_{0},gridVertexBuffer_{0};
    unsigned int shadowProgram_{0},shadowFramebuffer_{0},shadowTexture_{0},environmentCube_{0};
    unsigned int reflectionCube_{0},reflectionFramebuffer_{0},reflectionDepthBuffer_{0};
    unsigned int jointPaletteTexture_{0};
    int gridViewProjectionLocation_{-1};
    int skyboxViewProjectionLocation_{-1},skyboxEnvironmentLocation_{-1};
    int albedoTextureLocation_{-1},hasTextureLocation_{-1};
    int skinEnabledLocation_{-1},jointCountLocation_{-1},jointPaletteLocation_{-1};
    int shadowModelLocation_{-1},shadowViewProjectionLocation_{-1};
    int lightViewProjectionLocation_{-1},shadowMapLocation_{-1},environmentMapLocation_{-1};
    int shadowsEnabledLocation_{-1};
    std::array<GpuMesh,4> meshes_{};
    std::unordered_map<std::string,unsigned int> textures_;
    std::unordered_map<std::string,GpuModel> models_;
    int mvpLocation_{-1},modelLocation_{-1},colorLocation_{-1};
    int roughnessLocation_{-1},metallicLocation_{-1},cameraLocation_{-1};
    Matrix4 projection_{Matrix4::identity()};
    int width_{1},height_{1};
    bool shadowsReady_{false};
    bool reflectionReady_{false};
    bool runtimeMode_{false};
    std::array<float,4> vehicleWheelSpinRadians_{{0.0f,0.0f,0.0f,0.0f}};
    float vehicleSteeringAngle_{0.0f};
    std::array<float,4> vehicleSuspensionCompression_{{0.0f,0.0f,0.0f,0.0f}};
    float vehicleWheelRadius_{0.72f};
    float vehicleSuspensionRestLength_{0.48f};
    int reflectionFace_{0};
    Vector3 reflectionProbePosition_{};
    static constexpr int shadowResolution_=1024;
    static constexpr int reflectionResolution_=128;
};
} // namespace kix
