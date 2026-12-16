#include <android/asset_manager.h>
#include <android/input.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <time.h>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <kix/render/GLES3Renderer.hpp>

#define KIX_LOG_TAG "KixEngine"
#define KIX_LOGE(...) __android_log_print(ANDROID_LOG_ERROR,KIX_LOG_TAG,__VA_ARGS__)
#define KIX_LOGI(...) __android_log_print(ANDROID_LOG_INFO,KIX_LOG_TAG,__VA_ARGS__)

namespace {
struct AppState {
    EGLDisplay display{EGL_NO_DISPLAY};
    EGLSurface surface{EGL_NO_SURFACE};
    EGLContext context{EGL_NO_CONTEXT};
    kix::GLES3Renderer renderer;
    kix::SceneDocument scene;
    bool rendererReady{false};
    bool moveMode{false};
    bool inspectorVisible{true};
    bool touchActive{false};
    float lastX{0.0f},lastY{0.0f};
    float downX{0.0f},downY{0.0f};
    float pinchDistance{0.0f};
    int pressedAction{-1};
    int selectedIndex{-1};
    int activeAxis{0};
    timespec start{};
    std::string savePath;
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
        const std::string source=kix::KixScript::serialize(state.scene);
        output.write(source.data(),static_cast<std::streamsize>(source.size()));
        output.flush();
        if(!output.good()) {
            output.close();
            std::remove(temporary.c_str());
            return false;
        }
    }
    // POSIX rename replaces the destination atomically on Android/Linux.
    if(std::rename(temporary.c_str(),state.savePath.c_str())!=0) {
        std::remove(temporary.c_str());
        return false;
    }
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
void selectNext(AppState& state) {
    if(state.scene.objects.empty()) { state.selectedIndex=-1; return; }
    state.selectedIndex=(state.selectedIndex+1)%static_cast<int>(state.scene.objects.size());
}
void addPrimitive(AppState& state,kix::PrimitiveType type,const char* baseName) {
    kix::SceneObjectSpec object;
    object.type=type;
    const std::size_t number=state.scene.objects.size()+1U;
    object.name=std::string(baseName)+" "+std::to_string(number);
    const float x=static_cast<float>(static_cast<int>(number%3U)-1)*1.65f;
    const float z=-static_cast<float>((number-1U)/3U)*1.5f;
    object.position={x,0.0f,z};
    if(type==kix::PrimitiveType::Plane) {
        object.scale={1.35f,1.0f,1.35f};
        object.material.baseColor={0.25f,0.55f,0.32f};
    } else if(type==kix::PrimitiveType::Sphere) {
        object.material.baseColor={0.30f,0.68f,0.98f};
        object.material.roughness=0.28f;
    } else if(type==kix::PrimitiveType::Cylinder) {
        object.material.baseColor={0.95f,0.57f,0.20f};
    } else {
        object.material.baseColor={0.95f,0.34f,0.31f};
    }
    state.scene.objects.push_back(object);
    state.selectedIndex=static_cast<int>(state.scene.objects.size())-1;
}

float clampUnit(float value) { return std::clamp(value,0.0f,1.0f); }
void adjustSelected(AppState& state,int action) {
    kix::SceneObjectSpec* object=selectedObject(state);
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
        if(action<132) object->material.roughness=clampUnit(object->material.roughness+delta);
        else object->material.metallic=clampUnit(object->material.metallic+delta);
    } else if(action>=140&&action<=145) {
        const int channel=(action-140)/2;
        const float delta=((action-140)%2==0)?-0.05f:0.05f;
        if(channel==0) object->material.baseColor.x=clampUnit(object->material.baseColor.x+delta);
        else if(channel==1) object->material.baseColor.y=clampUnit(object->material.baseColor.y+delta);
        else object->material.baseColor.z=clampUnit(object->material.baseColor.z+delta);
    }
}
void handleEditorAction(AppState& state,int action) {
    switch(action) {
        case 0: addPrimitive(state,kix::PrimitiveType::Cube,"Cube"); break;
        case 1: addPrimitive(state,kix::PrimitiveType::Sphere,"Sphere"); break;
        case 2: addPrimitive(state,kix::PrimitiveType::Plane,"Plane"); break;
        case 3: addPrimitive(state,kix::PrimitiveType::Cylinder,"Cylinder"); break;
        case 4: selectNext(state); break;
        case 5: state.moveMode=!state.moveMode; break;
        case 6: state.inspectorVisible=!state.inspectorVisible; break;
        case 7:
            if(saveScene(state)) KIX_LOGI("Scene saved to %s",state.savePath.c_str());
            else KIX_LOGE("Could not save scene to %s",state.savePath.c_str());
            break;
        default: adjustSelected(state,action); break;
    }
}

int32_t onInput(android_app* app,AInputEvent* event) {
    auto* state=static_cast<AppState*>(app->userData);
    if(!state||AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION||!state->rendererReady) return 0;
    const int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    const float x=AMotionEvent_getX(event,0);
    const float y=AMotionEvent_getY(event,0);
    const std::size_t pointerCount=AMotionEvent_getPointerCount(event);

    if(action==AMOTION_EVENT_ACTION_DOWN) {
        state->touchActive=true;
        state->lastX=state->downX=x;
        state->lastY=state->downY=y;
        state->pressedAction=state->renderer.editorActionAt(x,y,state->inspectorVisible);
        state->pinchDistance=pointerDistance(event);
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_POINTER_DOWN) {
        state->pinchDistance=pointerDistance(event);
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_MOVE&&state->touchActive) {
        if(pointerCount>=2U) {
            const float distance=pointerDistance(event);
            if(state->pinchDistance>0.0f&&distance>0.0f)
                state->scene.camera.zoom((state->pinchDistance-distance)*0.003f);
            state->pinchDistance=distance;
        } else {
            const float dx=x-state->lastX;
            const float dy=y-state->lastY;
            const bool inInspector=state->inspectorVisible&&
                state->downY>=static_cast<float>(state->renderer.inspectorPanelTop());
            const bool inToolbar=state->downY<=static_cast<float>(state->renderer.toolbarHeight());
            if(!inInspector&&!inToolbar) {
                if(state->moveMode) {
                    if(auto* object=selectedObject(*state)) {
                        const float amount=0.010f;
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
        state->pinchDistance=0.0f;
        return 1;
    }
    if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_CANCEL) {
        if(action==AMOTION_EVENT_ACTION_UP&&state->pressedAction>=0&&
           std::abs(x-state->downX)<18.0f&&std::abs(y-state->downY)<18.0f) {
            handleEditorAction(*state,state->pressedAction);
        }
        state->touchActive=false;
        state->pressedAction=-1;
        state->pinchDistance=0.0f;
        return 1;
    }
    return 0;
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
        KIX_LOGE("Could not initialize EGL"); releaseGraphics(state); return false;
    }
    const EGLint configAttributes[]={
        EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE
    };
    EGLConfig config{}; EGLint configCount=0;
    if(!eglChooseConfig(state.display,configAttributes,&config,1,&configCount)||configCount<1) {
        KIX_LOGE("No EGL config supports OpenGL ES 3"); releaseGraphics(state); return false;
    }
    const EGLint contextAttributes[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    state.context=eglCreateContext(state.display,config,EGL_NO_CONTEXT,contextAttributes);
    state.surface=eglCreateWindowSurface(state.display,config,app->window,nullptr);
    if(state.context==EGL_NO_CONTEXT||state.surface==EGL_NO_SURFACE||
       !eglMakeCurrent(state.display,state.surface,state.surface,state.context)) {
        KIX_LOGE("Could not create EGL window/context"); releaseGraphics(state); return false;
    }
    EGLint width=1,height=1;
    eglQuerySurface(state.display,state.surface,EGL_WIDTH,&width);
    eglQuerySurface(state.display,state.surface,EGL_HEIGHT,&height);
    std::string error;
    if(!state.renderer.initialize(&error)) {
        KIX_LOGE("Renderer initialization failed: %s",error.c_str());
        releaseGraphics(state);
        return false;
    }
    state.rendererReady=true;
    state.renderer.resize(width,height);
    clock_gettime(CLOCK_MONOTONIC,&state.start);
    KIX_LOGI("OpenGL ES 3.0 scene editor initialized (%d x %d)",width,height);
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
    AppState state;
    state.savePath=std::string(app->activity->internalDataPath)+"/main.kix";
    std::string source=readFile(state.savePath);
    if(source.empty()) source=readAsset(app->activity->assetManager,"main.kix");
    std::string error;
    if(!kix::KixScript::parse(source,state.scene,&error)) {
        KIX_LOGE("Could not parse main.kix: %s",error.c_str());
        state.scene=kix::SceneDocument{};
        kix::SceneObjectSpec cube;
        cube.name="First Cube";
        cube.spin=true;
        state.scene.objects.push_back(cube);
    }
    state.selectedIndex=state.scene.objects.empty()?-1:0;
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
            state.renderer.draw(state.scene,elapsed(state.start));
            state.renderer.drawEditorUI(selectedObject(state),state.selectedIndex,state.moveMode,
                                         state.inspectorVisible,state.activeAxis);
            if(!eglSwapBuffers(state.display,state.surface))
                KIX_LOGE("eglSwapBuffers failed: 0x%x",eglGetError());
        }
    }
    if(!state.savePath.empty()) saveScene(state);
    releaseGraphics(state);
}
