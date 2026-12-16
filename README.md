# Kix Engine

Kix Engine is an open-source 3D game-engine project written in **C++17**. Its first milestone is a portable runtime core that can be built on desktop systems and Android ARM devices.

> **Status: early foundation (0.1.0).** This is not yet a complete game engine. Rendering, physics, asset importing, and the visual editor are planned milestones and are not implemented yet.

## Implemented foundation

- Vector, quaternion, and 4×4 matrix mathematics.
- 3D transforms: position, rotation, scale, and local/world matrices.
- Hierarchical scene graph with parent and child nodes.
- Scene creation, active-scene selection, and frame updates.
- CMake build system and automated C++ tests.
- CI builds for Windows, Linux, Android ARM64, and Android ARM32.

## Build on desktop

Requirements: CMake 3.16+ and a C++17 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Run the example with `./build/kix_basic_scene`. On Windows, it is normally at `build/Release/kix_basic_scene.exe`.

## Build for Android with the NDK

```sh
cmake -S . -B build-android \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-24 \
  -DKIX_BUILD_TESTS=OFF -DKIX_BUILD_EXAMPLES=OFF
cmake --build build-android --parallel
```

Set `ANDROID_ABI=armeabi-v7a` for 32-bit ARM.

## Basic usage

```cpp
#include <kix/Kix.hpp>
#include <memory>
int main() {
    kix::Engine engine;
    kix::Scene& scene = engine.createScene("Main");
    auto box = std::make_unique<kix::Node>("Box");
    box->transform().setPosition({0.0f, 1.0f, 0.0f});
    scene.root().addChild(std::move(box));
    engine.update(1.0f / 60.0f);
}
```

## Roadmap

Core runtime → rendering backend → cameras and assets → physics → Android host and input → editor and advanced graphics. See [docs/ROADMAP.md](docs/ROADMAP.md) for feature status.
