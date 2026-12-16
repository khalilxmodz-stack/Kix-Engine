#include <android/asset_manager.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <time.h>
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
    timespec start{};
};
std::string readAsset(AAssetManager* manager,const char* name){
    AAsset* asset=AAssetManager_open(manager,name,AASSET_MODE_BUFFER);
    if(!asset)return {};
    const off_t length=AAsset_getLength(asset);
    std::string content(static_cast<std::size_t>(length),'\0');
    const int bytes=AAsset_read(asset,content.data(),static_cast<std::size_t>(length));
    AAsset_close(asset);
    if(bytes<0)return {};
    content.resize(static_cast<std::size_t>(bytes));return content;
}
void releaseGraphics(AppState& state){
    if(state.display!=EGL_NO_DISPLAY){
        eglMakeCurrent(state.display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if(state.rendererReady){state.renderer.shutdown();state.rendererReady=false;}
        if(state.context!=EGL_NO_CONTEXT)eglDestroyContext(state.display,state.context);
        if(state.surface!=EGL_NO_SURFACE)eglDestroySurface(state.display,state.surface);
        eglTerminate(state.display);
    }
    state.display=EGL_NO_DISPLAY;state.context=EGL_NO_CONTEXT;state.surface=EGL_NO_SURFACE;
}
bool initializeGraphics(android_app* app,AppState& state){
    if(state.display!=EGL_NO_DISPLAY)return true;
    state.display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(state.display==EGL_NO_DISPLAY||!eglInitialize(state.display,nullptr,nullptr)){
        KIX_LOGE("Could not initialize EGL");releaseGraphics(state);return false;
    }
    const EGLint configAttributes[]={
        EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE
    };
    EGLConfig config{};EGLint configCount=0;
    if(!eglChooseConfig(state.display,configAttributes,&config,1,&configCount)||configCount<1){
        KIX_LOGE("No EGL config supports OpenGL ES 3");releaseGraphics(state);return false;
    }
    const EGLint contextAttributes[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    state.context=eglCreateContext(state.display,config,EGL_NO_CONTEXT,contextAttributes);
    state.surface=eglCreateWindowSurface(state.display,config,app->window,nullptr);
    if(state.context==EGL_NO_CONTEXT||state.surface==EGL_NO_SURFACE||
       !eglMakeCurrent(state.display,state.surface,state.surface,state.context)){
        KIX_LOGE("Could not create EGL window/context");releaseGraphics(state);return false;
    }
    EGLint width=1,height=1;
    eglQuerySurface(state.display,state.surface,EGL_WIDTH,&width);
    eglQuerySurface(state.display,state.surface,EGL_HEIGHT,&height);
    std::string error;
    if(!state.renderer.initialize(&error)){
        KIX_LOGE("Renderer initialization failed: %s",error.c_str());releaseGraphics(state);return false;
    }
    state.rendererReady=true;state.renderer.resize(width,height);clock_gettime(CLOCK_MONOTONIC,&state.start);
    KIX_LOGI("OpenGL ES 3.0 renderer initialized (%d x %d)",width,height);return true;
}
void handleCommand(android_app* app,int32_t command){
    auto* state=static_cast<AppState*>(app->userData);
    if(!state)return;
    if(command==APP_CMD_INIT_WINDOW){
        if(app->window)initializeGraphics(app,*state);
    }else if(command==APP_CMD_TERM_WINDOW){
        releaseGraphics(*state);
    }else if(command==APP_CMD_WINDOW_RESIZED){
        if(state->display!=EGL_NO_DISPLAY&&state->surface!=EGL_NO_SURFACE){
            EGLint w=1,h=1;eglQuerySurface(state->display,state->surface,EGL_WIDTH,&w);
            eglQuerySurface(state->display,state->surface,EGL_HEIGHT,&h);state->renderer.resize(w,h);
        }
    }
}
float elapsed(const timespec& start){
    timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
    return static_cast<float>(now.tv_sec-start.tv_sec)+
           static_cast<float>(now.tv_nsec-start.tv_nsec)*1.0e-9f;
}
}

void android_main(android_app* app){
    app_dummy();AppState state;
    const std::string source=readAsset(app->activity->assetManager,"main.kix");
    std::string error;
    if(!kix::KixScript::parse(source,state.scene,&error)){
        KIX_LOGE("Could not parse main.kix: %s",error.c_str());
        state.scene=kix::SceneDocument{};
        state.scene.cubes.push_back(kix::CubeSpec{});
        state.scene.cubes.front().spin=true;
    }
    app->userData=&state;app->onAppCmd=handleCommand;
    while(!app->destroyRequested){
        int events=0;android_poll_source* sourceEvent=nullptr;
        while(ALooper_pollAll(state.display==EGL_NO_DISPLAY?-1:0,nullptr,&events,
                              reinterpret_cast<void**>(&sourceEvent))>=0){
            if(sourceEvent)sourceEvent->process(app,sourceEvent);
            if(app->destroyRequested)break;
        }
        if(app->destroyRequested)break;
        if(state.rendererReady&&state.display!=EGL_NO_DISPLAY){
            state.renderer.draw(state.scene,elapsed(state.start));
            if(!eglSwapBuffers(state.display,state.surface)){
                KIX_LOGE("eglSwapBuffers failed: 0x%x",eglGetError());
            }
        }
    }
    releaseGraphics(state);
}
