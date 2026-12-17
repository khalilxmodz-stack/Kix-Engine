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
#include <cmath>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <kix/render/GLES3Renderer.hpp>
#include <kix/assets/ModelImporter.hpp>
#include <kix/physics/PhysicsWorld.hpp>
#include <kix/script/LuaRuntime.hpp>
#include <kix/core/LegacySceneImporter.hpp>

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
    bool rendererReady{false};
    bool firstFrameLogged{false};
    bool moveMode{false};
    bool running{false};
    bool keyMapMode{false};
    bool colorPaletteMode{false};
    int selectedKeyMapButton{0};
    int draggingKeyMapButton{-1};
    int pendingKeyMapLetter{-1};
    int activeVirtualButton{-1};
    std::array<bool,16> virtualButtonDown{};
    std::array<bool,16> hardwareButtonDown{};
    bool luaScriptFailed{false};
    bool joystickActive{false};
    int joystickPointerId{-1};
    float joystickX{0.0f},joystickY{0.0f};
    int draggingAxis{-1};
    float lastFrameTime{0.0f};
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
void updateJoystick(AppState& state,float x,float y,int screenHeight) {
    const float centerX=static_cast<float>(state.renderer.leftPanelWidth())+78.0f;
    const float centerY=static_cast<float>(screenHeight)-105.0f;
    float dx=(x-centerX)/45.0f;
    float dy=(centerY-y)/45.0f;
    const float magnitude=std::sqrt(dx*dx+dy*dy);
    if(magnitude>1.0f){dx/=magnitude;dy/=magnitude;}
    state.joystickX=std::clamp(dx,-1.0f,1.0f);
    state.joystickY=std::clamp(dy,-1.0f,1.0f);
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

void loadSceneModels(android_app* app,AppState& state) {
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
        kix::ImportedModel model;
        std::string error;
        if(!kix::ModelImporter::load(filePath,model,&error)) {
            KIX_LOGE("MODEL_IMPORT_FAILED (%s): %s",filePath.c_str(),error.c_str());
            continue;
        }
        if(!state.renderer.loadModel(object.modelPath,model,&error)) {
            KIX_LOGE("MODEL_UPLOAD_FAILED (%s): %s",filePath.c_str(),error.c_str());
            continue;
        }
        if(object.collisionEnabled&&object.rigidBody.type==kix::RigidBodyType::Static&&
           object.rigidBody.shape==kix::CollisionShape::TriangleMesh) {
            kix::Mesh combined;
            for(const auto& primitive:model.primitives) {
                if(primitive.skinIndex>=0) continue;
                if(combined.vertices.size()+primitive.mesh.vertices.size()>1000000U) {
                    KIX_LOGE("CITY_COLLIDER_TOO_LARGE: %s",filePath.c_str());
                    combined.vertices.clear();combined.indices.clear();break;
                }
                const std::uint32_t base=static_cast<std::uint32_t>(combined.vertices.size());
                combined.vertices.insert(combined.vertices.end(),primitive.mesh.vertices.begin(),primitive.mesh.vertices.end());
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
        KIX_LOGI("MODEL_READY: key=%s primitives=%zu textures=%zu",
                 object.modelPath.c_str(),model.primitives.size(),model.images.size());
    }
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
std::string keyNameForAndroidCode(int keyCode) {
    if(keyCode>=AKEYCODE_A&&keyCode<=AKEYCODE_Z)
        return std::string("KEY_")+static_cast<char>('A'+(keyCode-AKEYCODE_A));
    if(keyCode==AKEYCODE_SPACE) return "KEY_SPACE";
    if(keyCode==AKEYCODE_ENTER) return "KEY_ENTER";
    if(keyCode==AKEYCODE_DPAD_UP) return "KEY_UP";
    if(keyCode==AKEYCODE_DPAD_DOWN) return "KEY_DOWN";
    if(keyCode==AKEYCODE_DPAD_LEFT) return "KEY_LEFT";
    if(keyCode==AKEYCODE_DPAD_RIGHT) return "KEY_RIGHT";
    return {};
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
        if(state.running) {
            state.keyMapMode=false;
            state.moveMode=false;
        }
        state.velocities.assign(state.scene.objects.size(),kix::Vector3{});
        state.vehicleState=kix::VehicleState{};
        state.lastFrameTime=0.0f;
        KIX_LOGI(state.running?"Scene simulation started":"Scene simulation stopped");
        return;
    }
    if(action==4) {
        state.keyMapMode=!state.keyMapMode;
        state.colorPaletteMode=false;
        if(state.keyMapMode&&state.selectedKeyMapButton<0) state.selectedKeyMapButton=0;
        saveScene(state);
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
    if(!state||!event) return 0;
    if(AInputEvent_getType(event)==AINPUT_EVENT_TYPE_KEY) {
        const int keyCode=AKeyEvent_getKeyCode(event);
        const int keyAction=AKeyEvent_getAction(event);
        if(!state->nameEditing) {
            const std::string keyName=keyNameForAndroidCode(keyCode);
            if(!keyName.empty()&&(keyAction==AKEY_EVENT_ACTION_DOWN||keyAction==AKEY_EVENT_ACTION_UP)) {
                const bool pressed=keyAction==AKEY_EVENT_ACTION_DOWN;
                bool mapped=false;
                for(std::size_t i=0;i<state->scene.keyMap.size();++i) {
                    if(state->scene.keyMap[i].keyName==keyName) {
                        state->hardwareButtonDown[i]=pressed;
                        mapped=true;
                    }
                }
                if(mapped) return 1;
            }
            return 0;
        }
        if(keyAction!=AKEY_EVENT_ACTION_UP) return 0;
        auto* object=selectedObject(*state);
        if(!object) { state->nameEditing=false; return 0; }
        const int key=AKeyEvent_getKeyCode(event);
        if(key==AKEYCODE_ENTER||key==AKEYCODE_NUMPAD_ENTER) {
            state->nameEditing=false;
            ANativeActivity_hideSoftInput(app->activity,ANATIVEACTIVITY_HIDE_SOFT_INPUT_NOT_ALWAYS);
            saveScene(*state);
            return 1;
        }
        if(key==AKEYCODE_DEL||key==AKEYCODE_FORWARD_DEL) {
            if(!object->name.empty()) object->name.pop_back();
            return 1;
        }
        const char character=keyToAscii(key,AKeyEvent_getMetaState(event));
        if(character!='\0'&&object->name.size()<28U)
            object->name.push_back(character);
        return 1;
    }
    if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION||!state->rendererReady) return 0;
    const int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    const float x=AMotionEvent_getX(event,0);
    const float y=AMotionEvent_getY(event,0);
    const std::size_t pointerCount=AMotionEvent_getPointerCount(event);
    const float viewLeft=static_cast<float>(state->renderer.leftPanelWidth());
    const float viewRight=static_cast<float>(ANativeWindow_getWidth(app->window)-state->renderer.rightPanelWidth());

    if(action==AMOTION_EVENT_ACTION_DOWN) {
        state->touchActive=true;
        state->draggingAxis=-1;
        state->lastX=state->downX=state->pointerX=x;
        state->lastY=state->downY=state->pointerY=y;
        state->pressedAction=state->renderer.editorActionAt(x,y);
        state->draggingKeyMapButton=-1;
        state->pendingKeyMapLetter=-1;
        state->activeVirtualButton=-1;
        if(state->keyMapMode) {
            const int letter=state->renderer.keyMapLetterAt(x,y);
            if(letter>=0&&state->selectedKeyMapButton>=0) {
                state->pendingKeyMapLetter=letter;
                state->pressedAction=-1;
                state->pinchDistance=pointerDistance(event);
                return 1;
            }
            const int slot=state->renderer.keyMapButtonAt(state->scene,x,y);
            if(slot>=0) {
                state->selectedKeyMapButton=slot;
                state->draggingKeyMapButton=slot;
                state->pressedAction=-1;
                state->pinchDistance=pointerDistance(event);
                return 1;
            }
        } else if(state->running) {
            const int slot=state->renderer.keyMapButtonAt(state->scene,x,y);
            if(slot>=0) {
                state->activeVirtualButton=slot;
                state->virtualButtonDown[static_cast<std::size_t>(slot)]=true;
                state->pressedAction=-1;
                state->pinchDistance=pointerDistance(event);
                return 1;
            }
        }
        const bool viewportTouch=x>=viewLeft&&x<viewRight&&y>=static_cast<float>(state->renderer.viewportTop());
        if(state->running&&viewportTouch) {
            const float centerX=viewLeft+78.0f;
            const float centerY=static_cast<float>(ANativeWindow_getHeight(app->window))-105.0f;
            const float jx=x-centerX,jy=y-centerY;
            if(jx*jx+jy*jy<=82.0f*82.0f) {
                state->joystickActive=true;
                state->joystickPointerId=AMotionEvent_getPointerId(event,0);
                updateJoystick(*state,x,y,ANativeWindow_getHeight(app->window));
                state->pressedAction=-1;
                state->pinchDistance=0.0f;
                return 1;
            }
        }
        // Direct world-axis handles work even when MOVE mode is not toggled.
        if(viewportTouch&&selectedObject(*state)) {
            state->draggingAxis=state->renderer.pickGizmoAxis(state->scene,state->selectedIndex,x,y);
            if(state->draggingAxis>=0) {
                state->activeAxis=state->draggingAxis;
                state->pressedAction=-1;
            }
        }
        state->draggingPrimitive=state->pressedAction>=10&&state->pressedAction<=13;
        state->draggedPrimitiveType=state->draggingPrimitive?state->pressedAction-10:-1;
        state->pinchDistance=pointerDistance(event);
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_POINTER_DOWN) {
        state->pinchDistance=pointerDistance(event);
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_MOVE&&state->touchActive) {
        state->pointerX=x;
        state->pointerY=y;
        if(state->draggingKeyMapButton>=0) {
            state->renderer.moveKeyMapButton(state->scene,state->draggingKeyMapButton,x,y);
            return 1;
        }
        if(state->activeVirtualButton>=0) return 1;
        if(state->joystickActive) {
            updateJoystick(*state,x,y,ANativeWindow_getHeight(app->window));
            state->lastX=x;
            state->lastY=y;
            return 1;
        }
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
            const float dx=x-state->lastX;
            const float dy=y-state->lastY;
            const bool inViewport=state->downX>=viewLeft&&state->downX<viewRight&&
                                  state->downY>=static_cast<float>(state->renderer.viewportTop());
            if(inViewport) {
                if(state->moveMode) {
                    if(auto* object=selectedObject(*state)) {
                        const float amount=0.012f;
                        if(state->activeAxis==0) object->position.x+=dx*amount;
                        else if(state->activeAxis==1) object->position.y-=dy*amount;
                        else object->position.z+=dx*amount;
                    }
                } else {
                    state->scene.camera.orbit(-dx*0.008f,-dy*0.008f);
                }
            }
        }
        state->lastX=x;
        state->lastY=y;
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_POINTER_UP) {
        const int pointerIndex=(AMotionEvent_getAction(event)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        if(state->joystickPointerId>=0&&AMotionEvent_getPointerId(event,pointerIndex)==state->joystickPointerId) {
            state->joystickActive=false;
            state->joystickPointerId=-1;
            state->joystickX=state->joystickY=0.0f;
        }
        state->pinchDistance=0.0f;
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_CANCEL) {
        if(action==AMOTION_EVENT_ACTION_UP) {
            if(state->activeVirtualButton>=0) {
                state->virtualButtonDown[static_cast<std::size_t>(state->activeVirtualButton)]=false;
                state->activeVirtualButton=-1;
                state->touchActive=false;
                state->pinchDistance=0.0f;
                return 1;
            }
            if(state->draggingKeyMapButton>=0) {
                saveScene(*state);
                state->draggingKeyMapButton=-1;
                state->touchActive=false;
                state->pinchDistance=0.0f;
                return 1;
            }
            if(state->pendingKeyMapLetter>=0&&state->selectedKeyMapButton>=0) {
                auto& key=state->scene.keyMap[static_cast<std::size_t>(state->selectedKeyMapButton)];
                key.keyName=std::string("KEY_")+static_cast<char>('A'+state->pendingKeyMapLetter);
                saveScene(*state);
                state->pendingKeyMapLetter=-1;
                state->touchActive=false;
                state->pinchDistance=0.0f;
                return 1;
            }
            if(state->draggingPrimitive) {
                if(x>=viewLeft&&x<viewRight&&y>=static_cast<float>(state->renderer.viewportTop())) {
                    const kix::Vector3 position=state->renderer.screenToGround(state->scene,x,y);
                    addPrimitive(*state,state->draggedPrimitiveType,position);
                }
            } else if(state->pressedAction>=0&&std::abs(x-state->downX)<18.0f&&
                      std::abs(y-state->downY)<18.0f) {
                handleEditorAction(app,*state,state->pressedAction);
            } else if(state->pressedAction<0&&state->draggingAxis<0&&state->downX>=viewLeft&&
                      state->downX<viewRight&&state->downY>=static_cast<float>(state->renderer.viewportTop())) {
                const int picked=state->renderer.pickObject(state->scene,0.0f,x,y);
                if(picked>=0) selectObject(*state,picked);
            }
        }
        state->touchActive=false;
        state->joystickActive=false;
        state->joystickPointerId=-1;
        state->joystickX=state->joystickY=0.0f;
        state->pressedAction=-1;
        if(state->activeVirtualButton>=0)
            state->virtualButtonDown[static_cast<std::size_t>(state->activeVirtualButton)]=false;
        state->activeVirtualButton=-1;
        state->draggingKeyMapButton=-1;
        state->pendingKeyMapLetter=-1;
        state->draggingPrimitive=false;
        state->draggedPrimitiveType=-1;
        state->draggingAxis=-1;
        state->pinchDistance=0.0f;
        return 1;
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
        if(!migratedLegacy) source=readAsset(app->activity->assetManager,"scene.lua");
    }
    if(migratedLegacy) loadedScene=true;
    else loadedScene=state.lua.loadScene(source,state.scene,&error);
    if(!loadedScene) {
        KIX_LOGE("Could not load scene.lua: %s",error.c_str());
        state.scene=kix::SceneDocument{};
        kix::SceneObjectSpec cube;cube.name="First Cube";cube.spin=true;
        if(!state.scene.addObject(std::move(cube)))
            KIX_LOGE("Could not create fallback scene object");
    }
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
    state.selectedIndex=state.scene.objects.empty()?-1:0;
    state.velocities.resize(state.scene.objects.size());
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
            std::array<bool,16> mappedKeys{};
            for(std::size_t i=0;i<mappedKeys.size();++i)
                mappedKeys[i]=state.virtualButtonDown[i]||state.hardwareButtonDown[i];
            if(state.running) {
                // VehicleDynamics integrates the player chassis; PhysicsWorld resolves its
                // contacts with barriers and other bodies after wheel forces are applied.
                for(std::size_t i=0;i<state.scene.objects.size();++i) {
                    auto& object=state.scene.objects[i];
                    if(!object.vehicleEnabled)continue;
                    state.vehicleState.linearVelocity=state.velocities.size()>i?state.velocities[i]:kix::Vector3{};
                    state.vehicleState.angularVelocity=object.rigidBody.angularVelocity;
                    kix::VehicleInput input;
                    input.throttle=std::clamp(state.joystickY+(mappedKeys[0]?1.0f:0.0f)-
                                              (mappedKeys[2]?1.0f:0.0f),-1.0f,1.0f);
                    input.steering=std::clamp(state.joystickX+(mappedKeys[3]?1.0f:0.0f)-
                                              (mappedKeys[1]?1.0f:0.0f),-1.0f,1.0f);
                    input.handbrake=mappedKeys[4]?1.0f:0.0f;
                    input.brake=mappedKeys[5]?1.0f:0.0f;
                    if(!state.vehicle.step(state.scene,object.id,input,state.vehicleState,delta,-1.0f))
                        KIX_LOGE("VEHICLE_STEP_FAILED: object=%s",object.name.c_str());
                    if(state.velocities.size()<state.scene.objects.size())
                        state.velocities.resize(state.scene.objects.size());
                    state.velocities[i]=state.vehicleState.linearVelocity;
                }
                kix::PhysicsWorld::step(state.scene,state.velocities,delta,-1.0f);
                for(std::size_t i=0;i<state.scene.objects.size();++i) {
                    if(state.scene.objects[i].vehicleEnabled) {
                        state.vehicleState.linearVelocity=state.velocities[i];
                        state.vehicleState.angularVelocity=state.scene.objects[i].rigidBody.angularVelocity;
                    }
                }
            }
            if(state.running&&!state.luaScriptFailed) {
                std::string luaError;
                if(!state.lua.update(delta,state.scene,state.selectedIndex,state.joystickX,state.joystickY,
                                     state.joystickActive,mappedKeys,&luaError)) {
                    KIX_LOGE("KIX_LUA_RUNTIME_ERROR: %s",luaError.c_str());
                    state.luaScriptFailed=true;
                }
            }
            if(!state.firstFrameLogged) KIX_LOGI("KIX_FIRST_FRAME_BEGIN");
            state.renderer.draw(state.scene,now);
            state.renderer.drawEditorUI(state.scene,state.selectedIndex,state.activeAxis,state.moveMode,
                                         state.running,state.keyMapMode,state.colorPaletteMode,
                                         state.selectedKeyMapButton,mappedKeys,
                                         state.joystickX,state.joystickY,state.joystickActive,
                                         state.draggingPrimitive,state.draggedPrimitiveType,
                                         state.pointerX,state.pointerY);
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
    releaseGraphics(state);
}
