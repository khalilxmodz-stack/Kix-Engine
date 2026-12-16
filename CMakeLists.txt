cmake_minimum_required(VERSION 3.16)
project(KixEngine VERSION 0.7.1 LANGUAGES C CXX)

option(KIX_BUILD_TESTS "Build Kix Engine tests" ON)
option(KIX_BUILD_EXAMPLES "Build Kix Engine examples" ON)
option(KIX_BUILD_ANDROID_APP "Build the Android NativeActivity and GLES3 renderer" OFF)

add_library(kix_core STATIC
    src/kix/core/Engine.cpp
    src/kix/core/Node.cpp
    src/kix/core/Scene.cpp
    src/kix/physics/PhysicsWorld.cpp
    src/kix/script/KixScript.cpp
    src/kix/render/Mesh.cpp
)
add_library(Kix::Core ALIAS kix_core)
target_include_directories(kix_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(kix_core PUBLIC cxx_std_17)
set_target_properties(kix_core PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(kix_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(kix_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(KIX_BUILD_EXAMPLES)
    add_executable(kix_basic_scene examples/basic_scene.cpp)
    target_link_libraries(kix_basic_scene PRIVATE Kix::Core)
endif()

if(KIX_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_executable(kix_tests tests/engine_tests.cpp)
    target_link_libraries(kix_tests PRIVATE Kix::Core)
    add_test(NAME kix_core_tests COMMAND kix_tests)
endif()

if(ANDROID AND KIX_BUILD_ANDROID_APP)
    set(KIX_NATIVE_APP_GLUE "${ANDROID_NDK}/sources/android/native_app_glue")
    if(NOT EXISTS "${KIX_NATIVE_APP_GLUE}/android_native_app_glue.c")
        message(FATAL_ERROR "Android NDK native_app_glue was not found")
    endif()

    add_library(android_native_app_glue STATIC
        "${KIX_NATIVE_APP_GLUE}/android_native_app_glue.c"
    )
    target_include_directories(android_native_app_glue PUBLIC "${KIX_NATIVE_APP_GLUE}")

    find_library(KIX_ANDROID_LIB android REQUIRED)
    find_library(KIX_LOG_LIB log REQUIRED)
    find_library(KIX_EGL_LIB EGL REQUIRED)
    find_library(KIX_GLES3_LIB GLESv3 REQUIRED)

    add_library(kix_gles3 STATIC src/kix/render/GLES3Renderer.cpp)
    target_include_directories(kix_gles3 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_compile_features(kix_gles3 PUBLIC cxx_std_17)
    target_link_libraries(kix_gles3 PUBLIC Kix::Core ${KIX_GLES3_LIB})

    add_library(kix_android SHARED src/platform/android/AndroidMain.cpp)
    target_include_directories(kix_android PRIVATE "${KIX_NATIVE_APP_GLUE}")
    target_compile_features(kix_android PRIVATE cxx_std_17)
    target_link_libraries(kix_android PRIVATE
        Kix::Core
        kix_gles3
        android_native_app_glue
        ${KIX_ANDROID_LIB}
        ${KIX_LOG_LIB}
        ${KIX_EGL_LIB}
        ${KIX_GLES3_LIB}
    )
    target_link_options(kix_android PRIVATE "-u" "ANativeActivity_onCreate")
    set_target_properties(kix_android PROPERTIES OUTPUT_NAME "kix_android")
endif()
