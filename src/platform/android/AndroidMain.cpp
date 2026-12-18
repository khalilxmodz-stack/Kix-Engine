#include <android/asset_manager.h>
#include <android/input.h>
#include <jni.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <time.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <cmath>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <kix/render/GLES3Renderer.hpp>
#include <kix/assets/ModelImporter.hpp>
#include <kix/physics/PhysicsWorld.hpp>
#include <kix/math/Quaternion.hpp>
#include <kix/script/LuaRuntime.hpp>
#include <kix/core/LegacySceneImporter.hpp>
#include "VehicleAudio.hpp"

#define KIX_LOG_TAG "KixEngine"
#define KIX_LOGE(...) __android_log_print(ANDROID_LOG_ERROR,KIX_LOG_TAG,__VA_ARGS__)
#define KIX_LOGI(...) __android_log_print(ANDROID_LOG_INFO,KIX_LOG_TAG,__VA_ARGS__)
#define KIX_LOGW(...) __android_log_print(ANDROID_LOG_WARN,KIX_LOG_TAG,__VA_ARGS__)

namespace {
struct AppState {
    EGLDisplay display{EGL_NO_DISPLAY};
    EGLSurface surface{EGL_NO_SURFACE};
    EGLContext context{EGL_NO_CONTEXT};
    kix::GLES3Renderer renderer;
    kix::SceneDocument scene;
    kix::LuaRuntime lua;
    kix::VehicleDynamics vehicle;
    kix::VehicleState vehicleState;
    VehicleAudio audio;
    bool rendererReady{false};
    bool firstFrameLogged{false};
    bool moveMode{false};
    bool running{false};
    bool mapPickerVisible{false};
    int selectedMapIndex{0};
    std::vector<kix::SceneObjectId> trafficBodyIds,trafficRoofIds;
    std::vector<float> trafficProgress,trafficSpeeds;
    float cameraShake{0.0f},cameraShakePhase{0.0f};
    bool colorPaletteMode{false};
    bool luaScriptFailed{false};
    int steerLeftPointerId{-1};
    int steerRightPointerId{-1};
    int throttlePointerId{-1};
    int brakePointerId{-1};
    int carScalePointerId{-1};
    int cameraPointerId{-1};
    bool runtimeCameraDragging{false};
    float chaseCameraYaw{0.0f};
    float chaseCameraPitch{0.42f};
    float chaseCameraDistance{9.5f};
    bool steerLeftPressed{false};
    bool steerRightPressed{false};
    bool throttlePressed{false};
    bool brakePressed{false};
    float steeringInput{0.0f};
    std::vector<float> npcImpactHold;
    int draggingAxis{-1};
    float lastFrameTime{0.0f};
    float smoothedFps{0.0f};
    std::vector<kix::Vector3> velocities;
    bool touchActive{false};
    bool draggingPrimitive{false};
    bool nameEditing{false};
    float lastX{0.0f},lastY{0.0f};
    float downX{0.0f},downY{0.0f};
    float pointerX{0.0f},pointerY{0.0f};
    float pinchDistance{0.0f};
    int pressedAction{-1};
    int draggedPrimitiveType{-1};
    int selectedIndex{-1};
    int activeAxis{0};
    timespec start{};
    std::string savePath;
    std::string scriptPath;
    std::string mainScript;
};

std::string readAsset(AAssetManager* manager,const char* name) {
    AAsset* asset=AAssetManager_open(manager,name,AASSET_MODE_BUFFER);
    if(!asset) return {};
    const off_t length=AAsset_getLength(asset);
    std::string content(static_cast<std::size_t>(length),'\0');
    const int bytes=AAsset_read(asset,content.data(),static_cast<std::size_t>(length));
    AAsset_close(asset);
    if(bytes<0) return {};
    content.resize(static_cast<std::size_t>(bytes));
    return content;
}
std::string readFile(const std::string& path) {
    std::ifstream input(path,std::ios::binary);
    if(!input) return {};
    std::ostringstream content;
    content<<input.rdbuf();
    return content.str();
}
bool saveScene(const AppState& state) {
    if(state.savePath.empty()) return false;
    const std::string temporary=state.savePath+".tmp";
    {
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        if(!output) return false;
        const std::string source=kix::LuaRuntime::serializeScene(state.scene);
        output.write(source.data(),static_cast<std::streamsize>(source.size()));
        output.flush();
        if(!output.good()) {
            output.close();
            std::remove(temporary.c_str());
            return false;
        }
    }
    if(std::rename(temporary.c_str(),state.savePath.c_str())!=0) {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}
void updateSteeringInput(AppState& state) noexcept {
    state.steeringInput=(state.steerRightPressed?1.0f:0.0f)-
                        (state.steerLeftPressed?1.0f:0.0f);
}
float currentVehicleScale(const AppState& state) noexcept {
    for(const auto& object:state.scene.objects)
        if(object.vehicleEnabled)return std::clamp(object.scale.x,0.65f,1.60f);
    return 1.0f;
}
void updateVehicleScaleFromTouch(AppState& state,float x,float screenWidth) noexcept {
    const float left=62.0f,right=std::max(left+20.0f,screenWidth-72.0f);
    const float t=std::clamp((x-left)/(right-left),0.0f,1.0f);
    const float scale=0.65f+t*0.95f;
    bool changed=false;
    for(auto& object:state.scene.objects)if(object.vehicleEnabled) {
        object.scale={scale,scale,scale};
        changed=true;
    }
    if(changed)state.vehicleState.suspensionInitialized=false;
}


const std::array<kix::Vector3,12>& cityTrafficPath() noexcept {
 static const std::array<kix::Vector3,12> path={{
  {-180,0,130},{-165,0,165},{-130,0,180},{130,0,180},
  {165,0,165},{180,0,130},{180,0,-130},{165,0,-165},
  {130,0,-180},{-130,0,-180},{-165,0,-165},{-180,0,-130}
 }};
 return path;
}
float cityTrafficPathLength() noexcept {
 const auto& path=cityTrafficPath();float total=0.0f;
 for(std::size_t i=0;i<path.size();++i)total+=(path[(i+1U)%path.size()]-path[i]).length();
 return total;
}
void initializeCityTraffic(AppState& state) {
 state.trafficBodyIds.clear();state.trafficRoofIds.clear();
 state.trafficProgress.clear();state.trafficSpeeds.clear();
 for(const auto& object:state.scene.objects) {
  if(object.name.rfind("CITY TRAFFIC BODY ",0)==0)state.trafficBodyIds.push_back(object.id);
  else if(object.name.rfind("CITY TRAFFIC ROOF ",0)==0)state.trafficRoofIds.push_back(object.id);
 }
 const std::size_t count=std::min(state.trafficBodyIds.size(),state.trafficRoofIds.size());
 state.trafficBodyIds.resize(count);state.trafficRoofIds.resize(count);
 const float length=cityTrafficPathLength();
 for(std::size_t i=0;i<count;++i) {
  state.trafficProgress.push_back(length*static_cast<float>(i)/static_cast<float>(count));
  state.trafficSpeeds.push_back(5.2f+static_cast<float>(i%4U)*0.55f);
 }
}
void updateCityTraffic(AppState& state,float deltaSeconds) noexcept {
 const auto& path=cityTrafficPath();const float length=cityTrafficPathLength();
 if(length<=0.0f||state.trafficBodyIds.empty())return;
 const float dt=std::clamp(deltaSeconds,0.0f,0.05f);
 if(state.velocities.size()<state.scene.objects.size())state.velocities.resize(state.scene.objects.size());
 for(std::size_t car=0;car<state.trafficBodyIds.size();++car) {
  const float speed=state.trafficSpeeds[car];
  float distance=std::fmod(state.trafficProgress[car]+speed*dt,length);
  if(distance<0.0f)distance+=length;
  state.trafficProgress[car]=distance;
  kix::Vector3 start=path[0],end=path[1];float segmentLength=0.0f;
  for(std::size_t i=0;i<path.size();++i) {
   const kix::Vector3 a=path[i],b=path[(i+1U)%path.size()];
   const float current=(b-a).length();
   if(distance<=current){start=a;end=b;segmentLength=current;break;}
   distance-=current;
  }
  const kix::Vector3 direction=(end-start).normalized();
  const float fraction=segmentLength>1.0e-4f?std::clamp(distance/segmentLength,0.0f,1.0f):0.0f;
  const kix::Vector3 position=start+(end-start)*fraction;
  const float yaw=std::atan2(-direction.x,-direction.z)*57.2957795f;
  if(auto* body=state.scene.findObject(state.trafficBodyIds[car])) {
   body->position={position.x,0.55f,position.z};body->rotationDegrees={0.0f,yaw,0.0f};
   const auto it=std::find_if(state.scene.objects.begin(),state.scene.objects.end(),
    [&](const kix::SceneObjectSpec& object){return object.id==body->id;});
   if(it!=state.scene.objects.end())state.velocities[static_cast<std::size_t>(it-state.scene.objects.begin())]=direction*speed;
  }
  if(auto* roof=state.scene.findObject(state.trafficRoofIds[car])) {
   roof->position={position.x,1.10f,position.z};roof->rotationDegrees={0.0f,yaw,0.0f};
  }
 }
}

void configureGiantTruck(AppState& state) noexcept {
    kix::VehicleConfig config;
    config.mass=2400.0f;config.wheelRadius=0.72f;
    config.suspensionRestLength=0.48f;config.suspensionTravel=0.42f;
    config.springStrength=24500.0f;config.damperStrength=6800.0f;
    config.antiRollStrength=7600.0f;config.bumpStopStrength=82000.0f;
    config.tireFriction=1.42f;config.corneringStiffness=7.8f;
    config.engineForce=28500.0f;config.brakeForce=38500.0f;
    config.handbrakeGrip=0.22f;config.maxSteerRadians=0.46f;config.steeringResponse=6.8f;
    config.uprightStrength=9.2f;config.uprightDamping=5.8f;config.maxBodyTiltDegrees=38.0f;
    config.maxSpeed=42.0f;config.aerodynamicDrag=0.39f;config.rollingResistance=72.0f;
    config.downforceCoefficient=0.78f;config.raycastStartOffset=0.12f;
    config.wheelOffsets={{
        {-1.30f,-0.50f,-1.64f},{1.30f,-0.50f,-1.64f},
        {-1.30f,-0.50f,1.64f},{1.30f,-0.50f,1.64f}}};
    state.vehicle=kix::VehicleDynamics(config);
    state.vehicleState.wheelRadius=config.wheelRadius;
    state.vehicleState.suspensionRestLength=config.suspensionRestLength;
    state.vehicleState.wheelScale=1.0f;
    for(auto& object:state.scene.objects)if(object.vehicleEnabled) {
        object.colliderHalfExtents={1.28f,0.60f,2.12f};
        object.rigidBody.type=kix::RigidBodyType::Dynamic;
        object.rigidBody.shape=kix::CollisionShape::Box;
        object.rigidBody.mass=config.mass;object.rigidBody.friction=1.28f;
        object.rigidBody.restitution=0.0f;object.rigidBody.linearDamping=0.055f;
        object.rigidBody.angularDamping=0.22f;object.rigidBody.useGravity=true;
        object.rigidBody.continuousCollision=true;object.rigidBody.ccdMotionThreshold=0.10f;
    }
}

bool copyBundledAssetTree(AAssetManager* manager,const std::string& assetDirectory,
                          const std::string& destination,std::size_t& copiedFiles) {
    if(!manager)return false;
    std::error_code filesystemError;
    std::filesystem::create_directories(destination,filesystemError);
    if(filesystemError)return false;
    AAssetDir* directory=AAssetManager_openDir(manager,assetDirectory.c_str());
    if(!directory)return false;
    bool success=true;
    while(const char* entryName=AAssetDir_getNextFileName(directory)) {
        const std::string name(entryName);
        const std::string assetPath=assetDirectory+"/"+name;
        const std::filesystem::path outputPath=std::filesystem::path(destination)/name;
        AAsset* asset=AAssetManager_open(manager,assetPath.c_str(),AASSET_MODE_STREAMING);
        if(asset) {
            const off64_t length=AAsset_getLength64(asset);
            bool needsCopy=true;
            filesystemError.clear();
            if(std::filesystem::exists(outputPath,filesystemError)&&!filesystemError) {
                const auto existing=std::filesystem::file_size(outputPath,filesystemError);
                needsCopy=filesystemError||existing!=static_cast<std::uintmax_t>(length);
            }
            if(needsCopy) {
                filesystemError.clear();
                std::filesystem::create_directories(outputPath.parent_path(),filesystemError);
                std::ofstream output(outputPath,std::ios::binary|std::ios::trunc);
                if(filesystemError||!output||length<0)success=false;
                else {
                    std::array<char,64U*1024U> buffer{};
                    off64_t remaining=length;
                    while(remaining>0) {
                        const std::size_t requested=static_cast<std::size_t>(
                            std::min<off64_t>(remaining,static_cast<off64_t>(buffer.size())));
                        const int bytes=AAsset_read(asset,buffer.data(),requested);
                        if(bytes<=0){success=false;break;}
                        output.write(buffer.data(),bytes);
                        if(!output.good()){success=false;break;}
                        remaining-=bytes;
                    }
                    output.flush();
                    if(!output.good())success=false;
                    else ++copiedFiles;
                }
            }
            AAsset_close(asset);
        } else {
            if(!copyBundledAssetTree(manager,assetPath,outputPath.string(),copiedFiles))
                success=false;
        }
    }
    AAssetDir_close(directory);
    return success;
}

bool copyBundledAssetFile(AAssetManager* manager,const std::string& assetPath,
                          const std::string& outputPath,std::size_t& copiedFiles) {
    AAsset* asset=AAssetManager_open(manager,assetPath.c_str(),AASSET_MODE_STREAMING);
    if(!asset)return false;
    const off64_t length=AAsset_getLength64(asset);
    std::error_code ec;
    std::filesystem::path destination(outputPath);
    std::filesystem::create_directories(destination.parent_path(),ec);
    if(ec||length<0){AAsset_close(asset);return false;}
    bool needsCopy=true;
    if(std::filesystem::exists(destination,ec)&&!ec) {
        const auto existing=std::filesystem::file_size(destination,ec);
        needsCopy=ec||existing!=static_cast<std::uintmax_t>(length);
    }
    if(!needsCopy){AAsset_close(asset);return true;}
    const std::string temporary=outputPath+".tmp";
    std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
    if(!output){AAsset_close(asset);return false;}
    std::array<char,64U*1024U> buffer{};
    off64_t remaining=length;
    bool ok=true;
    while(remaining>0) {
        const std::size_t requested=static_cast<std::size_t>(
            std::min<off64_t>(remaining,static_cast<off64_t>(buffer.size())));
        const int bytes=AAsset_read(asset,buffer.data(),requested);
        if(bytes<=0){ok=false;break;}
        output.write(buffer.data(),bytes);
        if(!output.good()){ok=false;break;}
        remaining-=bytes;
    }
    output.flush();
    if(!output.good())ok=false;
    output.close();
    AAsset_close(asset);
    if(!ok){std::remove(temporary.c_str());return false;}
    std::filesystem::rename(temporary,destination,ec);
    if(ec){std::filesystem::remove(temporary);return false;}
    ++copiedFiles;
    return true;
}

void installBundledModels(android_app* app) {
    if(!app||!app->activity||!app->activity->assetManager)return;
    const char* external=app->activity->externalDataPath;
    const char* internal=app->activity->internalDataPath;
    const std::string root=external&&*external?external:(internal?internal:"");
    if(root.empty())return;
    std::size_t copied=0;
    const std::string manifest=readAsset(app->activity->assetManager,"bomb/asset_manifest.txt");
    bool ok=!manifest.empty();
    if(ok) {
        std::istringstream entries(manifest);
        std::string relativePath;
        while(std::getline(entries,relativePath)) {
            if(relativePath.empty())continue;
            const std::filesystem::path relative(relativePath);
            if(relative.is_absolute()||relativePath.find("..")!=std::string::npos) {
                ok=false;continue;
            }
            const std::string assetPath="bomb/"+relative.generic_string();
            const std::string outputPath=root+"/models/bomb/"+relative.generic_string();
            if(!copyBundledAssetFile(app->activity->assetManager,assetPath,outputPath,copied))
                ok=false;
        }
    } else {
        // Compatibility fallback for debug runs before the asset manifest is generated.
        ok=copyBundledAssetTree(app->activity->assetManager,"bomb",
                                root+"/models/bomb",copied);
    }
    KIX_LOGI("KIX_BUNDLED_MODELS: copied=%zu status=%s manifest=%s",
             copied,ok?"ready":"incomplete",manifest.empty()?"missing":"ok");
}

void loadTextureAssets(android_app* app,AppState& state) {
    const std::array<std::pair<const char*,const char*>,2> samples={{
        {"checker","textures/checker.ppm"},{"stone","textures/stone.ppm"}
    }};
    for(const auto& item:samples) {
        const std::string source=readAsset(app->activity->assetManager,item.second);
        if(source.empty()) {
            KIX_LOGW("Texture asset missing: %s",item.second);
            continue;
        }
        std::string error;
        if(!state.renderer.loadTexturePPM(item.first,source,&error))
            KIX_LOGE("Texture load failed (%s): %s",item.first,error.c_str());
    }
}


std::vector<kix::Matrix4> buildImportedNodeWorld(const kix::ImportedModel& model) {
    std::vector<kix::Matrix4> world(model.nodes.size(),kix::Matrix4::identity());
    std::vector<unsigned char> state(model.nodes.size(),0);
    std::function<void(std::size_t)> visit=[&](std::size_t index) {
        if(index>=model.nodes.size()||state[index]==2)return;
        if(state[index]==1)return;
        state[index]=1;
        const auto& node=model.nodes[index];
        if(node.parentIndex>=0&&static_cast<std::size_t>(node.parentIndex)<model.nodes.size()) {
            const std::size_t parent=static_cast<std::size_t>(node.parentIndex);
            visit(parent);
            world[index]=world[parent]*node.matrix;
        } else world[index]=node.matrix;
        state[index]=2;
    };
    for(std::size_t i=0;i<model.nodes.size();++i)visit(i);
    return world;
}

void loadSceneModels(android_app* app,AppState& state) {
    // Older app installs persisted scene.lua under internalDataPath. Those scenes still
    // point at models/kixEngine/, while this release installs the same assets under models/bomb/.
    bool migratedModelPaths=false;
    bool migratedVehicleAsset=false;
    for(auto& object:state.scene.objects) {
        std::size_t position=object.modelPath.find("kixEngine/");
        while(position!=std::string::npos) {
            object.modelPath.replace(position,std::string("kixEngine/").size(),"bomb/");
            migratedModelPaths=true;
            position=object.modelPath.find("kixEngine/",position+std::string("bomb/").size());
        }
        if(object.vehicleEnabled&&!object.modelPath.empty()) {
            object.modelPath.clear();
            if(object.name=="BMW M3 Touring")object.name="Giant Offroad Truck";
            object.colliderHalfExtents={1.28f,0.60f,2.12f};
            object.rigidBody.mass=2400.0f;object.rigidBody.friction=1.28f;
            object.rigidBody.restitution=0.0f;object.rigidBody.linearDamping=0.055f;
            object.rigidBody.angularDamping=0.22f;object.rigidBody.continuousCollision=true;
            object.rigidBody.ccdMotionThreshold=0.10f;
            object.position.y=std::max(object.position.y,1.58f);
            migratedVehicleAsset=true;
        }
    }
    if(migratedModelPaths||migratedVehicleAsset) {
        if(saveScene(state)) {
            if(migratedVehicleAsset)
                KIX_LOGI("KIX_VEHICLE_ASSET_MIGRATED: updated Offroad car chassis and collider");
            else KIX_LOGI("KIX_SCENE_MODEL_PATHS_MIGRATED: kixEngine -> bomb");
        } else KIX_LOGE("KIX_SCENE_MODEL_PATH_MIGRATION_SAVE_FAILED");
    }
    const char* external=app->activity->externalDataPath;
    const char* internal=app->activity->internalDataPath;
    const std::string root=external&&*external?external:(internal?internal:"");
    if(!root.empty())mkdir((root+"/models").c_str(),0775);
    for(const auto& object:state.scene.objects) {
        if(object.modelPath.empty())continue;
        std::string filePath=object.modelPath;
        if(filePath.front()!='/') {
            if(filePath.rfind("models/",0)==0)filePath=root+"/"+filePath;
            else filePath=root+"/models/"+filePath;
        }
        std::error_code modelPathError;
        const bool modelFileExists=std::filesystem::is_regular_file(filePath,modelPathError);
        KIX_LOGI("MODEL_IMPORT_BEGIN: key=%s path=%s exists=%s",
                 object.modelPath.c_str(),filePath.c_str(),modelFileExists?"yes":"no");
        kix::ImportedModel model;
        std::string error;
        if(!kix::ModelImporter::load(filePath,model,&error)) {
            KIX_LOGE("MODEL_IMPORT_FAILED (%s): %s",filePath.c_str(),error.c_str());
            if(object.vehicleEnabled)KIX_LOGW("KIX_VEHICLE_FALLBACK_ACTIVE: procedural car replaces missing import");
            continue;
        }
        if(object.vehicleEnabled) {
            KIX_LOGI("KIX_VEHICLE_IMPORT_STATS: primitives=%zu images=%zu",
                     model.primitives.size(),model.images.size());
            std::array<kix::Vector3,4> wheelCenters{};
            std::array<bool,4> wheelFound{};
            for(const auto& primitive:model.primitives) {
                if(primitive.vehicleWheelIndex<0||primitive.vehicleWheelIndex>=4)continue;
                const std::size_t index=static_cast<std::size_t>(primitive.vehicleWheelIndex);
                if(!wheelFound[index]) {
                    wheelCenters[index]=primitive.vehicleWheelCenter;
                    wheelFound[index]=true;
                }
            }
            if(std::all_of(wheelFound.begin(),wheelFound.end(),[](bool found){return found;})) {
                // Order pivots as front-left, front-right, rear-left, rear-right.
                std::sort(wheelCenters.begin(),wheelCenters.end(),[](const kix::Vector3& a,
                                                                       const kix::Vector3& b) {
                    if(std::abs(a.z-b.z)>0.05f)return a.z<b.z;
                    return a.x<b.x;
                });
                kix::VehicleConfig vehicleConfig;
                vehicleConfig.wheelOffsets=wheelCenters;
                vehicleConfig.wheelRadius=0.40f;
                state.vehicle=kix::VehicleDynamics(vehicleConfig);
                state.vehicleState.suspensionInitialized=false;
                KIX_LOGI("KIX_VEHICLE_WHEEL_PIVOTS_READY: front=(%.2f,%.2f,%.2f) rear=(%.2f,%.2f,%.2f)",
                         wheelCenters[0].x,wheelCenters[0].y,wheelCenters[0].z,
                         wheelCenters[2].x,wheelCenters[2].y,wheelCenters[2].z);
            } else KIX_LOGW("KIX_VEHICLE_WHEEL_PIVOTS_MISSING: using fallback physics offsets");
        }
        if(!state.renderer.loadModel(object.modelPath,model,&error)) {
            KIX_LOGE("MODEL_UPLOAD_FAILED (%s): %s",filePath.c_str(),error.c_str());
            if(object.vehicleEnabled)KIX_LOGW("KIX_VEHICLE_FALLBACK_ACTIVE: procedural car replaces failed GPU upload");
            continue;
        }
        if(object.collisionEnabled&&object.rigidBody.type==kix::RigidBodyType::Static&&
           object.rigidBody.shape==kix::CollisionShape::TriangleMesh) {
            kix::Mesh combined;
            const std::vector<kix::Matrix4> nodeWorld=buildImportedNodeWorld(model);
            for(const auto& primitive:model.primitives) {
                if(primitive.skinIndex>=0) continue;
                if(combined.vertices.size()+primitive.mesh.vertices.size()>1000000U) {
                    KIX_LOGE("CITY_COLLIDER_TOO_LARGE: %s",filePath.c_str());
                    combined.vertices.clear();combined.indices.clear();break;
                }
                const std::uint32_t base=static_cast<std::uint32_t>(combined.vertices.size());
                const kix::Matrix4 nodeTransform=primitive.nodeIndex>=0&&
                    static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()?
                    nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]:kix::Matrix4::identity();
                for(const auto& sourceVertex:primitive.mesh.vertices) {
                    kix::Vertex vertex=sourceVertex;
                    vertex.position=nodeTransform.transformPoint(sourceVertex.position);
                    combined.vertices.push_back(vertex);
                }
                for(std::uint32_t index:primitive.mesh.indices) combined.indices.push_back(base+index);
            }
            if(combined.valid()) {
                auto cooked=kix::PhysicsWorld::buildTriangleMesh(combined);
                if(cooked) {
                    if(auto* live=state.scene.findObject(object.id)) {
                        live->collisionMesh=std::move(cooked);
                        KIX_LOGI("CITY_BVH_READY: object=%s triangles=%zu",
                                 object.name.c_str(),combined.indices.size()/3U);
                    }
                } else KIX_LOGE("CITY_BVH_COOK_FAILED: %s",filePath.c_str());
            } else KIX_LOGE("CITY_BVH_EMPTY: object=%s",object.name.c_str());
        }
        const std::size_t decodedImages=static_cast<std::size_t>(std::count_if(
            model.images.begin(),model.images.end(),[](const kix::ImportedImage& image) {
                return image.width>0&&image.height>0&&!image.rgba.empty();
            }));
        const std::size_t texturedMaterials=static_cast<std::size_t>(std::count_if(
            model.materials.begin(),model.materials.end(),[](const kix::ImportedMaterial& material) {
                return material.baseColorImage>=0;
            }));
        KIX_LOGI("MODEL_READY: key=%s primitives=%zu images=%zu decoded=%zu texturedMaterials=%zu",
                 object.modelPath.c_str(),model.primitives.size(),model.images.size(),
                 decodedImages,texturedMaterials);
        if(texturedMaterials>0&&decodedImages==0)
            KIX_LOGE("MODEL_HAS_TEXTURE_REFERENCES_BUT_NO_DECODED_IMAGES: %s",filePath.c_str());
    }
}
bool selectOffroadMap(android_app* app,AppState& state,int mapIndex) {
    static constexpr std::array<const char*,6> mapAssets={{
        "maps/map_01_canyon.lua","maps/map_02_alpine.lua","maps/map_03_desert.lua",
        "maps/map_04_volcano.lua","maps/map_05_forest.lua","maps/map_06_glacier.lua"}};
    if(!app||mapIndex<0||mapIndex>=static_cast<int>(mapAssets.size()))return false;
    const std::string source=readAsset(app->activity->assetManager,mapAssets[static_cast<std::size_t>(mapIndex)]);
    if(source.empty()){KIX_LOGE("MAP_ASSET_MISSING: %s",mapAssets[static_cast<std::size_t>(mapIndex)]);return false;}
    kix::SceneDocument selectedScene;std::string error;
    if(!state.lua.loadScene(source,selectedScene,&error)) {
        KIX_LOGE("MAP_LOAD_FAILED (%s): %s",mapAssets[static_cast<std::size_t>(mapIndex)],error.c_str());return false;
    }
    if(std::none_of(selectedScene.objects.begin(),selectedScene.objects.end(),
                    [](const kix::SceneObjectSpec& object){return object.vehicleEnabled;})) {
        KIX_LOGE("MAP_HAS_NO_VEHICLE: %s",mapAssets[static_cast<std::size_t>(mapIndex)]);return false;
    }
    state.scene=std::move(selectedScene);state.vehicleState=kix::VehicleState{};configureGiantTruck(state);
    state.velocities.assign(state.scene.objects.size(),kix::Vector3{});
    state.npcImpactHold.assign(state.scene.objects.size(),0.0f);
    state.selectedIndex=-1;state.selectedMapIndex=mapIndex;state.moveMode=false;state.colorPaletteMode=false;
    state.running=true;state.mapPickerVisible=false;
    state.steerLeftPointerId=-1;state.steerRightPointerId=-1;state.throttlePointerId=-1;
    state.brakePointerId=-1;state.carScalePointerId=-1;
    state.steerLeftPressed=false;state.steerRightPressed=false;state.throttlePressed=false;state.brakePressed=false;
    state.steeringInput=0.0f;state.cameraPointerId=-1;state.runtimeCameraDragging=false;state.pinchDistance=0.0f;
    state.chaseCameraYaw=0.0f;state.chaseCameraPitch=0.42f;state.chaseCameraDistance=9.5f;state.lastFrameTime=0.0f;
    loadSceneModels(app,state);state.renderer.setRuntimeMode(true);
    if(!saveScene(state))KIX_LOGW("MAP_SAVE_FAILED: selected map will still run this session");
    KIX_LOGI("MAP_SELECTED: index=%d name=%s objects=%zu",mapIndex,state.scene.name.c_str(),
             static_cast<std::size_t>(state.scene.objects.size()));
    return true;
}

float pointerDistance(const AInputEvent* event) {
    if(AMotionEvent_getPointerCount(event)<2) return 0.0f;
    const float dx=AMotionEvent_getX(event,0)-AMotionEvent_getX(event,1);
    const float dy=AMotionEvent_getY(event,0)-AMotionEvent_getY(event,1);
    return std::sqrt(dx*dx+dy*dy);
}
kix::SceneObjectSpec* selectedObject(AppState& state) {
    if(state.selectedIndex<0||state.selectedIndex>=static_cast<int>(state.scene.objects.size()))
        return nullptr;
    return &state.scene.objects[static_cast<std::size_t>(state.selectedIndex)];
}
void selectObject(AppState& state,int index) {
    if(index>=0&&index<static_cast<int>(state.scene.objects.size()))
        state.selectedIndex=index;
}
char keyToAscii(int keyCode,int metaState) {
    const bool shift=(metaState&AMETA_SHIFT_ON)!=0;
    if(keyCode>=AKEYCODE_A&&keyCode<=AKEYCODE_Z) {
        const char letter=static_cast<char>('a'+(keyCode-AKEYCODE_A));
        return shift?static_cast<char>(letter-'a'+'A'):letter;
    }
    if(keyCode==AKEYCODE_SPACE) return ' ';
    if(keyCode==AKEYCODE_0) return '0';
    if(keyCode>=AKEYCODE_1&&keyCode<=AKEYCODE_9)
        return static_cast<char>('1'+(keyCode-AKEYCODE_1));
    if(keyCode==AKEYCODE_MINUS) return shift?'_':'-';
    if(keyCode==AKEYCODE_PERIOD) return shift?'>':'.';
    if(keyCode==AKEYCODE_COMMA) return shift?'<':',';
    return '\0';
}
void addPrimitive(AppState& state,int primitiveType,const kix::Vector3& position) {
    kix::SceneObjectSpec object;
    object.scale={1.65f,1.65f,1.65f};
    object.type=static_cast<kix::PrimitiveType>(std::clamp(primitiveType,0,3));
    const std::size_t number=state.scene.objects.size()+1U;
    const char* baseName=primitiveType==1?"Sphere":(primitiveType==2?"Plane":
                        (primitiveType==3?"Cylinder":"Cube"));
    object.name=std::string(baseName)+" "+std::to_string(number);
    object.position=position;
    if(object.type==kix::PrimitiveType::Plane) {
        object.scale={2.25f,1.0f,2.25f};
        object.material.baseColor={0.27f,0.57f,0.36f};
    } else if(object.type==kix::PrimitiveType::Sphere) {
        object.scale={1.60f,1.60f,1.60f};
        object.material.baseColor={0.30f,0.68f,0.98f};
        object.material.roughness=0.24f;
    } else if(object.type==kix::PrimitiveType::Cylinder) {
        object.scale={1.10f,1.70f,1.10f};
        object.material.baseColor={0.96f,0.56f,0.20f};
    } else {
        object.material.baseColor={0.95f,0.35f,0.31f};
    }
    if(!state.scene.addObject(std::move(object))) {
        KIX_LOGE("Could not assign a unique scene object id");
        return;
    }
    state.velocities.resize(state.scene.objects.size());
    state.selectedIndex=static_cast<int>(state.scene.objects.size())-1;
}
void adjustSelected(AppState& state,int action) {
    auto* object=selectedObject(state);
    if(action>=150&&action<=152) {
        state.activeAxis=action-150;
        return;
    }
    if(!object) return;
    constexpr float positionStep=0.1f;
    constexpr float rotationStep=5.0f;
    constexpr float scaleStep=0.1f;
    if(action>=100&&action<=105) {
        const int axis=(action-100)/2;
        const float delta=((action-100)%2==0)?-positionStep:positionStep;
        if(axis==0) object->position.x+=delta;
        else if(axis==1) object->position.y+=delta;
        else object->position.z+=delta;
    } else if(action>=110&&action<=115) {
        const int axis=(action-110)/2;
        const float delta=((action-110)%2==0)?-rotationStep:rotationStep;
        if(axis==0) object->rotationDegrees.x+=delta;
        else if(axis==1) object->rotationDegrees.y+=delta;
        else object->rotationDegrees.z+=delta;
    } else if(action>=120&&action<=125) {
        const int axis=(action-120)/2;
        const float delta=((action-120)%2==0)?-scaleStep:scaleStep;
        if(axis==0) object->scale.x=std::clamp(object->scale.x+delta,0.05f,50.0f);
        else if(axis==1) object->scale.y=std::clamp(object->scale.y+delta,0.05f,50.0f);
        else object->scale.z=std::clamp(object->scale.z+delta,0.05f,50.0f);
    } else if(action>=130&&action<=133) {
        const float delta=(action%2==0)?-0.05f:0.05f;
        if(action<132) object->material.roughness=std::clamp(object->material.roughness+delta,0.0f,1.0f);
        else object->material.metallic=std::clamp(object->material.metallic+delta,0.0f,1.0f);
    } else if(action>=140&&action<=145) {
        const int channel=(action-140)/2;
        const float delta=((action-140)%2==0)?-0.05f:0.05f;
        if(channel==0) object->material.baseColor.x=std::clamp(object->material.baseColor.x+delta,0.0f,1.0f);
        else if(channel==1) object->material.baseColor.y=std::clamp(object->material.baseColor.y+delta,0.0f,1.0f);
        else object->material.baseColor.z=std::clamp(object->material.baseColor.z+delta,0.0f,1.0f);
    }
}
void renameSelected(AppState& state) {
    if(!selectedObject(state)) return;
    state.nameEditing=true;
}
void handleEditorAction(android_app* app,AppState& state,int action) {
    if(action>=10&&action<=13) {
        const int type=action-10;
        const int width=ANativeWindow_getWidth(app->window);
        const int height=ANativeWindow_getHeight(app->window);
        const float px=static_cast<float>(width-state.renderer.rightPanelWidth()-state.renderer.leftPanelWidth())*0.5f+
                       static_cast<float>(state.renderer.leftPanelWidth());
        const float py=static_cast<float>(height)*0.5f;
        addPrimitive(state,type,state.renderer.screenToGround(state.scene,px,py));
        return;
    }
    if(action>=50&&action<100) {
        selectObject(state,action-50);
        return;
    }
    if(action==80) {
        renameSelected(state);
        ANativeActivity_showSoftInput(app->activity,ANATIVEACTIVITY_SHOW_SOFT_INPUT_IMPLICIT);
        return;
    }
    if(action==1) {
        if(saveScene(state)) KIX_LOGI("Scene saved");
        else KIX_LOGE("Could not save scene");
        return;
    }
    if(action==2) {
        state.moveMode=!state.moveMode;
        return;
    }
    if(action==3) {
        state.running=!state.running;
        state.mapPickerVisible=false;
        state.renderer.setRuntimeMode(state.running);
        if(state.running)state.moveMode=false;
        state.velocities.assign(state.scene.objects.size(),kix::Vector3{});
        state.npcImpactHold.assign(state.scene.objects.size(),0.0f);
        state.steerLeftPointerId=-1;state.steerRightPointerId=-1;
        state.throttlePointerId=-1;state.brakePointerId=-1;state.carScalePointerId=-1;
        state.steerLeftPressed=false;state.steerRightPressed=false;
        state.throttlePressed=false;state.brakePressed=false;
        state.steeringInput=0.0f;
        state.vehicleState=kix::VehicleState{};
        state.vehicleState.wheelRadius=0.72f;state.vehicleState.suspensionRestLength=0.48f;
        state.vehicleState.wheelScale=1.0f;
        state.cameraPointerId=-1;state.runtimeCameraDragging=false;
        state.chaseCameraYaw=0.0f;state.chaseCameraPitch=0.42f;state.chaseCameraDistance=9.5f;
        state.lastFrameTime=0.0f;
        KIX_LOGI(state.running?"Scene simulation started":"Scene simulation stopped");
        return;
    }
    if(action==160) {
        if(auto* object=selectedObject(state)) {
            object->collisionEnabled=!object->collisionEnabled;
            saveScene(state);
        }
        return;
    }
    if(action==161) {
        if(selectedObject(state)) state.colorPaletteMode=!state.colorPaletteMode;
        return;
    }
    if(action==162) {
        if(auto* object=selectedObject(state)) {
            if(object->textureName.empty()) object->textureName="checker";
            else if(object->textureName=="checker") object->textureName="stone";
            else object->textureName.clear();
            saveScene(state);
        }
        return;
    }
    if(action==163) {
        state.scene.skyboxEnabled=!state.scene.skyboxEnabled;
        saveScene(state);
        return;
    }
    if(action>=170&&action<=177) {
        if(auto* object=selectedObject(state)) {
            static const std::array<kix::Vector3,8> palette={{
                {1.0f,0.20f,0.16f},{0.98f,0.52f,0.13f},{1.0f,0.86f,0.18f},{0.22f,0.82f,0.32f},
                {0.14f,0.62f,0.98f},{0.28f,0.34f,0.98f},{0.72f,0.30f,0.92f},{0.90f,0.93f,0.98f}
            }};
            object->material.baseColor=palette[static_cast<std::size_t>(action-170)];
            state.colorPaletteMode=false;
            saveScene(state);
        }
        return;
    }
    if(action>=100) adjustSelected(state,action);
}
int32_t onInput(android_app* app,AInputEvent* event) {
    auto* state=static_cast<AppState*>(app->userData);
    if(!state||!event)return 0;
    if(AInputEvent_getType(event)==AINPUT_EVENT_TYPE_KEY) {
        if(!state->nameEditing)return 0;
        const int keyAction=AKeyEvent_getAction(event);
        if(keyAction!=AKEY_EVENT_ACTION_UP)return 0;
        auto* object=selectedObject(*state);
        if(!object){state->nameEditing=false;return 0;}
        const int key=AKeyEvent_getKeyCode(event);
        if(key==AKEYCODE_ENTER||key==AKEYCODE_NUMPAD_ENTER) {
            state->nameEditing=false;
            ANativeActivity_hideSoftInput(app->activity,ANATIVEACTIVITY_HIDE_SOFT_INPUT_NOT_ALWAYS);
            saveScene(*state);return 1;
        }
        if(key==AKEYCODE_DEL||key==AKEYCODE_FORWARD_DEL) {
            if(!object->name.empty())object->name.pop_back();
            return 1;
        }
        const char character=keyToAscii(key,AKeyEvent_getMetaState(event));
        if(character!='\0'&&object->name.size()<28U)object->name.push_back(character);
        return 1;
    }
    if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION||!state->rendererReady)return 0;
    const int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    const std::size_t pointerCount=AMotionEvent_getPointerCount(event);
    const int pointerIndex=(AMotionEvent_getAction(event)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    const float x=AMotionEvent_getX(event,0),y=AMotionEvent_getY(event,0);
    const int screenWidth=ANativeWindow_getWidth(app->window);
    if(state->mapPickerVisible) {
        if(action==AMOTION_EVENT_ACTION_UP) {
            const int selectedMap=state->renderer.mapPickerIndexAt(x,y);
            if(selectedMap>=0)selectOffroadMap(app,*state,selectedMap);
        }
        return 1;
    }
    const float viewLeft=static_cast<float>(state->renderer.leftPanelWidth());
    const float viewRight=static_cast<float>(screenWidth-state->renderer.rightPanelWidth());
    const auto releaseRunPointer=[&](int id) {
        if(id==state->throttlePointerId){state->throttlePointerId=-1;state->throttlePressed=false;}
        if(id==state->brakePointerId){state->brakePointerId=-1;state->brakePressed=false;}
        if(id==state->steerLeftPointerId){state->steerLeftPointerId=-1;state->steerLeftPressed=false;}
        if(id==state->steerRightPointerId){state->steerRightPointerId=-1;state->steerRightPressed=false;}
        if(id==state->carScalePointerId) {
            state->carScalePointerId=-1;
            saveScene(*state);
        }
        updateSteeringInput(*state);
    };
    const auto claimRunPointer=[&](int index)->bool {
        if(index<0||static_cast<std::size_t>(index)>=pointerCount)return false;
        const float px=AMotionEvent_getX(event,index),py=AMotionEvent_getY(event,index);
        const int id=AMotionEvent_getPointerId(event,index);
        const int control=state->renderer.runControlAt(px,py);
        if(control==0&&state->brakePointerId<0) {
            state->brakePointerId=id;state->brakePressed=true;return true;
        }
        if(control==1&&state->throttlePointerId<0) {
            state->throttlePointerId=id;state->throttlePressed=true;return true;
        }
        if(control==2&&state->steerLeftPointerId<0) {
            state->steerLeftPointerId=id;state->steerLeftPressed=true;
            updateSteeringInput(*state);return true;
        }
        if(control==3&&state->steerRightPointerId<0) {
            state->steerRightPointerId=id;state->steerRightPressed=true;
            updateSteeringInput(*state);return true;
        }
        if(control==4&&state->carScalePointerId<0) {
            state->carScalePointerId=id;
            updateVehicleScaleFromTouch(*state,px,static_cast<float>(screenWidth));
            return true;
        }
        return false;
    };
    if(action==AMOTION_EVENT_ACTION_DOWN) {
        state->touchActive=true;
        state->lastX=state->downX=state->pointerX=x;
        state->lastY=state->downY=state->pointerY=y;
        state->draggingAxis=-1;state->pressedAction=-1;
        if(state->running) {
            if(claimRunPointer(0)){state->touchActive=false;return 1;}
            state->cameraPointerId=AMotionEvent_getPointerId(event,0);
            state->runtimeCameraDragging=true;
            state->pressedAction=state->renderer.editorActionAt(x,y);
            state->pinchDistance=0.0f;
            return 1;
        }
        state->pressedAction=state->renderer.editorActionAt(x,y);
        const bool viewportTouch=x>=viewLeft&&x<viewRight&&
                                 y>=static_cast<float>(state->renderer.viewportTop());
        if(viewportTouch&&selectedObject(*state)) {
            state->draggingAxis=state->renderer.pickGizmoAxis(state->scene,state->selectedIndex,x,y);
            if(state->draggingAxis>=0) {
                state->activeAxis=state->draggingAxis;state->pressedAction=-1;
            }
        }
        state->draggingPrimitive=state->pressedAction>=10&&state->pressedAction<=13;
        state->draggedPrimitiveType=state->draggingPrimitive?state->pressedAction-10:-1;
        state->pinchDistance=pointerDistance(event);
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_POINTER_DOWN) {
        if(state->running) {
            if(!claimRunPointer(pointerIndex))state->pinchDistance=pointerDistance(event);
            return 1;
        }
        state->pinchDistance=pointerDistance(event);return 1;
    }
    if(action==AMOTION_EVENT_ACTION_MOVE) {
        if(state->running) {
            for(std::size_t i=0;i<pointerCount;++i) {
                if(AMotionEvent_getPointerId(event,static_cast<int>(i))==state->carScalePointerId) {
                    updateVehicleScaleFromTouch(*state,AMotionEvent_getX(event,static_cast<int>(i)),
                                                static_cast<float>(screenWidth));
                    break;
                }
            }
            if(state->runtimeCameraDragging) {
                if(pointerCount>=2U&&state->pinchDistance>0.0f) {
                    const float distance=pointerDistance(event);
                    if(distance>0.0f)state->chaseCameraDistance=std::clamp(
                        state->chaseCameraDistance+(state->pinchDistance-distance)*0.012f,6.0f,15.0f);
                    state->pinchDistance=distance;
                    for(std::size_t i=0;i<pointerCount;++i)if(
                        AMotionEvent_getPointerId(event,static_cast<int>(i))==state->cameraPointerId) {
                        state->lastX=AMotionEvent_getX(event,static_cast<int>(i));
                        state->lastY=AMotionEvent_getY(event,static_cast<int>(i));break;
                    }
                } else {
                    for(std::size_t i=0;i<pointerCount;++i) {
                        if(AMotionEvent_getPointerId(event,static_cast<int>(i))!=state->cameraPointerId)continue;
                        const float cameraX=AMotionEvent_getX(event,static_cast<int>(i));
                        const float cameraY=AMotionEvent_getY(event,static_cast<int>(i));
                        const float dx=cameraX-state->lastX,dy=cameraY-state->lastY;
                        state->chaseCameraYaw=std::clamp(state->chaseCameraYaw-dx*0.0065f,-1.08f,1.08f);
                        state->chaseCameraPitch=std::clamp(state->chaseCameraPitch-dy*0.0055f,0.20f,0.92f);
                        state->lastX=cameraX;state->lastY=cameraY;break;
                    }
                }
            }
            return 1;
        }
        if(!state->touchActive)return 0;
        state->pointerX=x;state->pointerY=y;
        if(pointerCount>=2U) {
            const float distance=pointerDistance(event);
            if(state->pinchDistance>0.0f&&distance>0.0f)
                state->scene.camera.zoom((state->pinchDistance-distance)*0.003f);
            state->pinchDistance=distance;
        } else if(state->draggingPrimitive) {
            // The ghost preview follows the finger. The object is created on drop.
        } else if(state->draggingAxis>=0) {
            state->renderer.dragObjectAlongAxis(state->scene,state->selectedIndex,state->draggingAxis,
                                                state->lastX,state->lastY,x,y);
        } else {
            const float dx=x-state->lastX,dy=y-state->lastY;
            const bool inViewport=state->downX>=viewLeft&&state->downX<viewRight&&
                                  state->downY>=static_cast<float>(state->renderer.viewportTop());
            if(inViewport) {
                if(state->moveMode) {
                    if(auto* object=selectedObject(*state)) {
                        const float amount=0.012f;
                        if(state->activeAxis==0)object->position.x+=dx*amount;
                        else if(state->activeAxis==1)object->position.y-=dy*amount;
                        else object->position.z+=dx*amount;
                    }
                } else state->scene.camera.orbit(-dx*0.008f,-dy*0.008f);
            }
        }
        state->lastX=x;state->lastY=y;return 1;
    }
    if(action==AMOTION_EVENT_ACTION_POINTER_UP) {
        if(state->running) {
            if(pointerIndex>=0&&static_cast<std::size_t>(pointerIndex)<pointerCount) {
                const int liftedId=AMotionEvent_getPointerId(event,pointerIndex);
                releaseRunPointer(liftedId);
                if(liftedId==state->cameraPointerId) {
                    state->cameraPointerId=-1;state->runtimeCameraDragging=false;
                }
            }
            state->pinchDistance=0.0f;return 1;
        }
        state->pinchDistance=0.0f;return 1;
    }
    if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_CANCEL) {
        const int pointerId=AMotionEvent_getPointerId(event,0);
        if(state->running) {
            if(action==AMOTION_EVENT_ACTION_UP) {
                releaseRunPointer(pointerId);
                if(state->pressedAction==3&&std::abs(x-state->downX)<18.0f&&
                   std::abs(y-state->downY)<18.0f)handleEditorAction(app,*state,3);
            } else {
                state->steerLeftPointerId=-1;state->steerRightPointerId=-1;
                state->throttlePointerId=-1;state->brakePointerId=-1;state->carScalePointerId=-1;
                state->steerLeftPressed=false;state->steerRightPressed=false;
                state->throttlePressed=false;state->brakePressed=false;
                updateSteeringInput(*state);
            }
            state->cameraPointerId=-1;state->runtimeCameraDragging=false;state->pinchDistance=0.0f;
            state->touchActive=false;state->pressedAction=-1;return 1;
        }
        if(action==AMOTION_EVENT_ACTION_UP) {
            if(state->draggingPrimitive&&x>=viewLeft&&x<viewRight&&
               y>=static_cast<float>(state->renderer.viewportTop())) {
                addPrimitive(*state,state->draggedPrimitiveType,state->renderer.screenToGround(state->scene,x,y));
            } else if(state->pressedAction>=0&&std::abs(x-state->downX)<18.0f&&
                      std::abs(y-state->downY)<18.0f) {
                handleEditorAction(app,*state,state->pressedAction);
            } else if(state->pressedAction<0&&state->draggingAxis<0&&state->downX>=viewLeft&&
                      state->downX<viewRight&&state->downY>=static_cast<float>(state->renderer.viewportTop())) {
                const int picked=state->renderer.pickObject(state->scene,0.0f,x,y);
                if(picked>=0)selectObject(*state,picked);
            }
        }
        state->touchActive=false;state->pressedAction=-1;
        state->draggingPrimitive=false;state->draggedPrimitiveType=-1;
        state->draggingAxis=-1;state->pinchDistance=0.0f;return 1;
    }
    return 0;
}

void applyImmersiveMode(android_app* app) {
    if(!app||!app->activity) return;
    // Use the NativeActivity window API; never mutate Java Views from the native looper thread.
    ANativeActivity_setWindowFlags(app->activity,0x00000400U,0U);
}

void releaseGraphics(AppState& state) {
    if(state.display!=EGL_NO_DISPLAY) {
        eglMakeCurrent(state.display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if(state.rendererReady) { state.renderer.shutdown(); state.rendererReady=false; }
        if(state.context!=EGL_NO_CONTEXT) eglDestroyContext(state.display,state.context);
        if(state.surface!=EGL_NO_SURFACE) eglDestroySurface(state.display,state.surface);
        eglTerminate(state.display);
    }
    state.display=EGL_NO_DISPLAY;
    state.context=EGL_NO_CONTEXT;
    state.surface=EGL_NO_SURFACE;
}
bool initializeGraphics(android_app* app,AppState& state) {
    if(state.display!=EGL_NO_DISPLAY) return true;
    state.display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(state.display==EGL_NO_DISPLAY||!eglInitialize(state.display,nullptr,nullptr)) {
        KIX_LOGE("EGL_INIT_FAILED: display=%p error=0x%x",state.display,eglGetError());
        releaseGraphics(state); return false;
    }
    const EGLint configAttributes[]={
        EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE
    };
    EGLConfig config{}; EGLint configCount=0;
    if(!eglChooseConfig(state.display,configAttributes,&config,1,&configCount)||configCount<1) {
        KIX_LOGE("EGL_CONFIG_RGBA8_FAILED: trying RGB565 fallback");
        const EGLint fallbackAttributes[]={
            EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
            EGL_RED_SIZE,5,EGL_GREEN_SIZE,6,EGL_BLUE_SIZE,5,EGL_ALPHA_SIZE,0,
            EGL_DEPTH_SIZE,16,EGL_NONE
        };
        if(!eglChooseConfig(state.display,fallbackAttributes,&config,1,&configCount)||configCount<1) {
            KIX_LOGE("EGL_CONFIG_ES3_FAILED: error=0x%x",eglGetError());
            releaseGraphics(state); return false;
        }
    }
    const EGLint contextAttributes[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    state.context=eglCreateContext(state.display,config,EGL_NO_CONTEXT,contextAttributes);
    state.surface=eglCreateWindowSurface(state.display,config,app->window,nullptr);
    if(state.context==EGL_NO_CONTEXT||state.surface==EGL_NO_SURFACE||
       !eglMakeCurrent(state.display,state.surface,state.surface,state.context)) {
        KIX_LOGE("EGL_CONTEXT_OR_SURFACE_FAILED: context=%p surface=%p error=0x%x",
                state.context,state.surface,eglGetError());
        releaseGraphics(state); return false;
    }
    eglSwapInterval(state.display,1);
    applyImmersiveMode(app);
    EGLint width=1,height=1;
    eglQuerySurface(state.display,state.surface,EGL_WIDTH,&width);
    eglQuerySurface(state.display,state.surface,EGL_HEIGHT,&height);
    std::string error;
    KIX_LOGI("KIX_STARTUP_STAGE: EGL ready; initializing GLES3 renderer");
    if(!state.renderer.initialize(&error)) {
        KIX_LOGE("KIX_RENDERER_INIT_FAILED: %s (glError=0x%x)",error.c_str(),glGetError());
        state.renderer.shutdown();
        releaseGraphics(state); return false;
    }
    state.rendererReady=true;
    loadTextureAssets(app,state);
    const bool needsImportedAssets=std::any_of(state.scene.objects.begin(),state.scene.objects.end(),
        [](const kix::SceneObjectSpec& object){return !object.vehicleEnabled&&!object.modelPath.empty();});
    if(needsImportedAssets)installBundledModels(app);
    loadSceneModels(app,state);
    state.renderer.resize(width,height);
    clock_gettime(CLOCK_MONOTONIC,&state.start);
    KIX_LOGI("KIX_STARTUP_READY: editor initialized (%d x %d), objects=%zu",
             width,height,static_cast<std::size_t>(state.scene.objects.size()));
    return true;
}
void handleCommand(android_app* app,int32_t command) {
    auto* state=static_cast<AppState*>(app->userData);
    if(!state) return;
    if(command==APP_CMD_INIT_WINDOW) {
        if(app->window) initializeGraphics(app,*state);
    } else if(command==APP_CMD_TERM_WINDOW) {
        releaseGraphics(*state);
    } else if(command==APP_CMD_WINDOW_RESIZED) {
        if(state->display!=EGL_NO_DISPLAY&&state->surface!=EGL_NO_SURFACE) {
            EGLint width=1,height=1;
            eglQuerySurface(state->display,state->surface,EGL_WIDTH,&width);
            eglQuerySurface(state->display,state->surface,EGL_HEIGHT,&height);
            state->renderer.resize(width,height);
        }
    } else if(command==APP_CMD_GAINED_FOCUS) {
        if(state->display==EGL_NO_DISPLAY&&app->window) initializeGraphics(app,*state);
        else applyImmersiveMode(app);
    } else if(command==APP_CMD_SAVE_STATE||command==APP_CMD_PAUSE) {
        if(!state->savePath.empty()) saveScene(*state);
    }
}
float elapsed(const timespec& start) {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC,&now);
    return static_cast<float>(now.tv_sec-start.tv_sec)+
           static_cast<float>(now.tv_nsec-start.tv_nsec)*1.0e-9f;
}
}

void android_main(android_app* app) {
    KIX_LOGI("KIX_STARTUP_STAGE: android_main entered");
    struct sigaction crashAction{};
    crashAction.sa_handler=[](int signalNumber) {
        KIX_LOGE("KIX_NATIVE_CRASH: signal=%d",signalNumber);
        _exit(128+signalNumber);
    };
    sigemptyset(&crashAction.sa_mask);
    crashAction.sa_flags=SA_RESETHAND;
    sigaction(SIGSEGV,&crashAction,nullptr);
    sigaction(SIGABRT,&crashAction,nullptr);
    sigaction(SIGBUS,&crashAction,nullptr);
    sigaction(SIGILL,&crashAction,nullptr);
    AppState state;
    state.savePath=std::string(app->activity->internalDataPath)+"/scene.lua";
    state.scriptPath=std::string(app->activity->internalDataPath)+"/main.lua";
    std::string source=readFile(state.savePath);
    std::string error;
    bool loadedScene=false;
    bool migratedLegacy=false;
    if(source.empty()) {
        const std::string oldScene=readFile(std::string(app->activity->internalDataPath)+"/main.kix");
        if(!oldScene.empty()) {
            migratedLegacy=kix::LegacySceneImporter::import07Scene(oldScene,state.scene,&error);
            if(!migratedLegacy) KIX_LOGE("Legacy scene migration failed: %s",error.c_str());
        }
        if(!migratedLegacy) source=readAsset(app->activity->assetManager,"city.lua");
    }
    if(migratedLegacy) loadedScene=true;
    else loadedScene=state.lua.loadScene(source,state.scene,&error);
    // Upgrade known bundled demo/off-road saves to the city; keep user-authored scenes intact.
    const bool oldBundledScene=state.scene.name=="Kix City Drive"||
        state.scene.name=="Kix Vehicle Test Track"||state.scene.name=="Kix Offroad Pro Test Track"||
        state.scene.name=="Kix Offroad Pro Test Track v2"||state.scene.name=="Kix Canyon Run"||
        state.scene.name=="Kix Alpine Summit"||state.scene.name=="Kix Desert Dunes"||
        state.scene.name=="Kix Volcano Rim"||state.scene.name=="Kix Forest Trail"||
        state.scene.name=="Kix Glacier Run";
    if(loadedScene&&oldBundledScene) {
        float savedCarScale=1.0f;
        for(const auto& object:state.scene.objects)if(object.vehicleEnabled) {
            savedCarScale=std::clamp(object.scale.x,0.65f,1.60f);break;
        }
        const std::string citySource=readAsset(app->activity->assetManager,"city.lua");
        kix::SceneDocument cityScene;std::string migrationError;
        if(!citySource.empty()&&state.lua.loadScene(citySource,cityScene,&migrationError)) {
            for(auto& object:cityScene.objects)if(object.vehicleEnabled) {
                object.scale={savedCarScale,savedCarScale,savedCarScale};break;
            }
            state.scene=std::move(cityScene);
            if(saveScene(state))KIX_LOGI("KIX_CITY_WORLD_MIGRATED: objects=%zu",
                static_cast<std::size_t>(state.scene.objects.size()));
            else KIX_LOGE("KIX_CITY_WORLD_MIGRATION_SAVE_FAILED");
        } else KIX_LOGE("KIX_CITY_WORLD_MIGRATION_FAILED: %s",migrationError.c_str());
    }
    if(!loadedScene) {
        KIX_LOGE("Could not load scene.lua: %s",error.c_str());
        state.scene=kix::SceneDocument{};
        kix::SceneObjectSpec cube;cube.name="First Cube";cube.spin=true;
        if(!state.scene.addObject(std::move(cube)))
            KIX_LOGE("Could not create fallback scene object");
    }
    configureGiantTruck(state);
    if(migratedLegacy) {
        KIX_LOGI("Migrated previous main.kix scene to scene.lua");
        saveScene(state);
    }
    state.mainScript=readFile(state.scriptPath);
    if(state.mainScript.empty()) state.mainScript=readAsset(app->activity->assetManager,"main.lua");
    if(!state.lua.loadScript(state.mainScript,&error)) {
        KIX_LOGE("Could not load main.lua: %s",error.c_str());
        state.luaScriptFailed=true;
    }
    KIX_LOGI("KIX_STARTUP_STAGE: Lua scene loaded=%d objects=%zu scriptBytes=%zu",
             loadedScene?1:0,static_cast<std::size_t>(state.scene.objects.size()),
             static_cast<std::size_t>(state.mainScript.size()));
    if(!state.audio.initialize())KIX_LOGW("KIX_VEHICLE_AUDIO_UNAVAILABLE: OpenSL ES initialization failed");
    state.selectedIndex=state.scene.objects.empty()?-1:0;
    state.velocities.resize(state.scene.objects.size());
    initializeCityTraffic(state);
    state.running=(state.scene.name=="Kix Metro City");
    state.mapPickerVisible=false;
    if(state.running)state.renderer.setRuntimeMode(true);
    app->userData=&state;
    app->onAppCmd=handleCommand;
    app->onInputEvent=onInput;

    while(!app->destroyRequested) {
        int events=0;
        android_poll_source* sourceEvent=nullptr;
        while(ALooper_pollOnce(state.display==EGL_NO_DISPLAY?-1:0,nullptr,&events,
                               reinterpret_cast<void**>(&sourceEvent))>=0) {
            if(sourceEvent) sourceEvent->process(app,sourceEvent);
            if(app->destroyRequested) break;
        }
        if(app->destroyRequested) break;
        if(state.rendererReady&&state.display!=EGL_NO_DISPLAY) {
            timespec frameStarted{};
            clock_gettime(CLOCK_MONOTONIC,&frameStarted);
            const float now=elapsed(state.start);
            const float delta=state.lastFrameTime>0.0f?std::clamp(now-state.lastFrameTime,0.0f,0.1f):0.0f;
            state.lastFrameTime=now;
            if(delta>0.0001f) {
                const float instantFps=1.0f/delta;
                state.smoothedFps=state.smoothedFps>0.0f
                    ? state.smoothedFps*0.88f+instantFps*0.12f : instantFps;
            }
            if(state.running) {
                updateCityTraffic(state,delta);
                // VehicleDynamics integrates the player chassis; PhysicsWorld resolves its
                // contacts with barriers and other bodies after wheel forces are applied.
                for(std::size_t i=0;i<state.scene.objects.size();++i) {
                    auto& object=state.scene.objects[i];
                    if(!object.vehicleEnabled)continue;
                    state.vehicleState.linearVelocity=state.velocities.size()>i?state.velocities[i]:kix::Vector3{};
                    state.vehicleState.angularVelocity=object.rigidBody.angularVelocity;
                    kix::VehicleInput input;
                    input.throttle=state.throttlePressed?1.0f:0.0f;
                    input.steering=std::clamp(-state.steeringInput,-1.0f,1.0f);
                    input.brake=state.brakePressed?1.0f:0.0f;
                    input.handbrake=0.0f;
                    if(!state.vehicle.step(state.scene,object.id,input,state.vehicleState,delta,-1.0f))
                        KIX_LOGE("VEHICLE_STEP_FAILED: object=%s",object.name.c_str());
                    if(state.velocities.size()<state.scene.objects.size())
                        state.velocities.resize(state.scene.objects.size());
                    state.velocities[i]=state.vehicleState.linearVelocity;
                }
                const std::vector<kix::Vector3> previousVelocities=state.velocities;
                kix::PhysicsWorld::step(state.scene,state.velocities,delta,-1.0f);
                for(std::size_t i=0;i<state.scene.objects.size();++i)if(state.scene.objects[i].vehicleEnabled) {
                    const kix::Vector3 before=i<previousVelocities.size()?previousVelocities[i]:kix::Vector3{};
                    const kix::Vector3 after=i<state.velocities.size()?state.velocities[i]:kix::Vector3{};
                    const float impactSpeed=(after-before).length();
                    if(impactSpeed>1.8f)
                        state.cameraShake=std::clamp(std::max(state.cameraShake,(impactSpeed-1.0f)*0.035f),0.0f,0.24f);
                    state.audio.update(state.vehicleState.engineRpm,state.vehicleState.tireSlip,
                        state.throttlePressed?1.0f:0.0f,impactSpeed>2.5f?std::clamp(impactSpeed*0.055f,0.0f,1.0f):0.0f);
                }
                if(state.npcImpactHold.size()<state.scene.objects.size())
                    state.npcImpactHold.resize(state.scene.objects.size(),0.0f);
                for(std::size_t i=0;i<state.scene.objects.size();++i) {
                    auto& npc=state.scene.objects[i];
                    if(!npc.npcEnabled)continue;
                    const kix::Vector3 before=i<previousVelocities.size()?previousVelocities[i]:kix::Vector3{};
                    const kix::Vector3 after=i<state.velocities.size()?state.velocities[i]:kix::Vector3{};
                    const kix::Vector3 impactDelta=after-before;
                    const float impactSpeed=impactDelta.length();
                    if(impactSpeed>0.95f) {
                        state.npcImpactHold[i]=std::clamp(0.70f+impactSpeed*0.22f,0.8f,4.0f);
                        kix::Vector3 pushDirection{impactDelta.x,0.0f,impactDelta.z};
                        if(pushDirection.lengthSquared()>1.0e-4f) {
                            pushDirection=pushDirection.normalized();
                            const kix::Vector3 toppleAxis=kix::Vector3::cross(
                                kix::Vector3{0.0f,1.0f,0.0f},pushDirection).normalized();
                            const float fallImpulse=std::clamp((impactSpeed-0.7f)*0.42f,0.25f,5.5f);
                            npc.rigidBody.angularVelocity+=toppleAxis*fallImpulse;
                            npc.rigidBody.angularDamping=std::clamp(0.72f-impactSpeed*0.025f,0.24f,0.70f);
                        }
                    } else {
                        state.npcImpactHold[i]=std::max(0.0f,state.npcImpactHold[i]-delta);
                    }
                    // Fast impacts cause a stronger directional fall; recovery starts only
                    // after the impact-dependent knockdown period has elapsed.
                    if(state.npcImpactHold[i]<=0.0f) {
                        const kix::Quaternion orientation=kix::Quaternion::fromEulerRadians(
                            npc.rotationDegrees*(3.1415926535f/180.0f));
                        const kix::Vector3 currentUp=orientation.rotate({0.0f,1.0f,0.0f}).normalized();
                        const kix::Vector3 tilt=kix::Vector3::cross(currentUp,{0.0f,1.0f,0.0f});
                        npc.rigidBody.angularVelocity.x+=(tilt.x*7.0f-npc.rigidBody.angularVelocity.x*2.2f)*delta;
                        npc.rigidBody.angularVelocity.z+=(tilt.z*7.0f-npc.rigidBody.angularVelocity.z*2.2f)*delta;
                        npc.rigidBody.angularDamping=0.72f;
                    }
                }

                state.audio.update(state.vehicleState.engineRpm,state.vehicleState.tireSlip,
                    state.throttlePressed?1.0f:0.0f,state.cameraShake>0.08f?state.cameraShake*2.5f:0.0f);
                for(const auto& vehicleObject:state.scene.objects) {
                    if(!vehicleObject.vehicleEnabled)continue;
                    const kix::Quaternion orientation=kix::Quaternion::fromEulerRadians(
                        vehicleObject.rotationDegrees*(3.1415926535f/180.0f));
                    const float horizontal=std::cos(state.chaseCameraPitch)*state.chaseCameraDistance;
                    const kix::Vector3 cameraOffset{
                        std::sin(state.chaseCameraYaw)*horizontal,
                        std::sin(state.chaseCameraPitch)*state.chaseCameraDistance,
                        std::cos(state.chaseCameraPitch)*horizontal};
                    const kix::Vector3 desiredPosition=vehicleObject.position+orientation.rotate(cameraOffset);
                    const kix::Vector3 desiredTarget=vehicleObject.position+
                        orientation.rotate({0.0f,0.72f,-1.55f});
                    const float speed=state.vehicleState.linearVelocity.length();
                    const kix::Vector3 velocityLead=state.vehicleState.linearVelocity*
                        std::clamp(speed*0.055f,0.0f,0.22f);
                    state.cameraShake=std::max(0.0f,state.cameraShake-delta*2.8f);
                    state.cameraShakePhase+=delta*(34.0f+speed*1.4f);
                    const float shake=state.cameraShake;
                    const kix::Vector3 shakeOffset{
                        std::sin(state.cameraShakePhase*1.13f)*shake,
                        std::sin(state.cameraShakePhase*1.71f)*shake*0.55f,
                        std::cos(state.cameraShakePhase*0.91f)*shake*0.35f};
                    const float follow=1.0f-std::exp(-5.6f*delta);
                    const kix::Vector3 smartPosition=desiredPosition+shakeOffset;
                    const kix::Vector3 smartTarget=desiredTarget+velocityLead+shakeOffset*0.35f;
                    state.scene.camera.setPosition(state.scene.camera.position()+
                        (smartPosition-state.scene.camera.position())*follow);
                    state.scene.camera.setTarget(state.scene.camera.target()+
                        (smartTarget-state.scene.camera.target())*follow);
                    break;
                }
                for(std::size_t i=0;i<state.scene.objects.size();++i) {
                    if(state.scene.objects[i].vehicleEnabled) {
                        state.vehicleState.linearVelocity=state.velocities[i];
                        state.vehicleState.angularVelocity=state.scene.objects[i].rigidBody.angularVelocity;
                    }
                }
            }
            if(state.running&&!state.luaScriptFailed) {
                std::string luaError;
                if(!state.lua.update(delta,state.scene,state.selectedIndex,state.steeringInput,0.0f,
                                     (state.steerLeftPressed||state.steerRightPressed),state.throttlePressed?1.0f:0.0f,
                                     state.brakePressed?1.0f:0.0f,&luaError)) {
                    KIX_LOGE("KIX_LUA_RUNTIME_ERROR: %s",luaError.c_str());
                    state.luaScriptFailed=true;
                }
            }
            float vehicleSteering=0.0f;
            if(state.running) {
                for(const auto& vehicleObject:state.scene.objects)if(vehicleObject.vehicleEnabled) {
                    const kix::Quaternion orientation=kix::Quaternion::fromEulerRadians(
                        vehicleObject.rotationDegrees*(3.1415926535f/180.0f));
                    const kix::Vector3 forward=orientation.rotate({0.0f,0.0f,-1.0f});
                    vehicleSteering=state.vehicleState.steeringAngle;
                    break;
                }
            }
            state.renderer.setVehicleMotion(vehicleSteering,state.vehicleState.suspensionLength,
                state.vehicleState.wheelSpinRadians,state.vehicleState.wheelRadius,
                state.vehicleState.suspensionRestLength,state.vehicleState.wheelScale);
            if(!state.firstFrameLogged) KIX_LOGI("KIX_FIRST_FRAME_BEGIN");
            state.renderer.setRuntimeMode(state.running);
            state.renderer.draw(state.scene,now);
            if(state.mapPickerVisible)state.renderer.drawMapPickerUI();
            else state.renderer.drawEditorUI(state.scene,state.selectedIndex,state.activeAxis,state.moveMode,
                                              state.running,state.colorPaletteMode,
                                              state.steerLeftPressed,state.steerRightPressed,
                                              state.throttlePressed,state.brakePressed,
                                              state.draggingPrimitive,state.draggedPrimitiveType,
                                              state.pointerX,state.pointerY,state.smoothedFps,
                                              currentVehicleScale(state),state.vehicleState.gear,
                                              state.vehicleState.engineRpm);
            if(!state.firstFrameLogged) {
                KIX_LOGI("KIX_FIRST_FRAME_RENDERED");
                state.firstFrameLogged=true;
            }
            if(!eglSwapBuffers(state.display,state.surface)) {
                const EGLint swapError=eglGetError();
                KIX_LOGE("EGL_SWAP_FAILED: 0x%x",swapError);
                if(swapError==EGL_CONTEXT_LOST) {
                    KIX_LOGE("EGL_CONTEXT_LOST: releasing graphics for clean reinitialization");
                    releaseGraphics(state);
                }
            }
            // Cap the editor at 60 FPS on devices whose EGL swap is not VSYNC-paced.
            timespec frameFinished{};
            clock_gettime(CLOCK_MONOTONIC,&frameFinished);
            long long elapsedNs=(static_cast<long long>(frameFinished.tv_sec)-frameStarted.tv_sec)*1000000000LL+
                                static_cast<long long>(frameFinished.tv_nsec)-frameStarted.tv_nsec;
            constexpr long long targetFrameNs=16666667LL;
            if(elapsedNs<targetFrameNs) {
                const long long remaining=targetFrameNs-elapsedNs;
                const timespec framePause{static_cast<time_t>(remaining/1000000000LL),
                                          static_cast<long>(remaining%1000000000LL)};
                nanosleep(&framePause,nullptr);
            }
        }
    }
    if(!state.savePath.empty()) saveScene(state);
    state.audio.shutdown();
    releaseGraphics(state);
}
