#pragma once
#include "kix/core/SceneDocument.hpp"
#include <array>
#include <string>
struct lua_State;
struct lua_Debug;
namespace kix {
class LuaRuntime {
public:
    LuaRuntime()=default;
    ~LuaRuntime();
    LuaRuntime(const LuaRuntime&)=delete;
    LuaRuntime& operator=(const LuaRuntime&)=delete;
    bool loadScene(const std::string& source,SceneDocument& output,std::string* error=nullptr);
    bool loadScript(const std::string& source,std::string* error=nullptr);
    bool update(float deltaSeconds,SceneDocument& scene,int selectedIndex,float joystickX,float joystickY,bool joystickActive,const std::array<bool,16>& pressed,std::string* error=nullptr);
    static std::string serializeScene(const SceneDocument& scene);
    void reset() noexcept;
private:
    bool createState(std::string* error);
    bool isKeyDown(const std::string& key) const noexcept;
    static LuaRuntime* fromLua(lua_State* state) noexcept;
    static int lMoveSelected(lua_State* state);
    static int lSetSelectedPosition(lua_State* state);
    static int lGetSelectedPosition(lua_State* state);
    static int lSetSelectedTexture(lua_State* state);
    static int lIsKeyDown(lua_State* state);
    static int lLog(lua_State* state);
    static void instructionLimit(lua_State* state,lua_Debug* debug);
    lua_State* state_{nullptr}; SceneDocument* activeScene_{nullptr}; int selectedIndex_{-1};
    std::array<std::string,16> keyNames_{}; std::array<bool,16> pressed_{};
};
} // namespace kix
