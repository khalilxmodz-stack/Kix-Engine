#include "kix/script/LuaRuntime.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>
namespace kix {
namespace {
void setError(std::string* error,lua_State* state,const char* fallback) {
    if(!error)return;
    const char* value=state?lua_tostring(state,-1):nullptr;
    *error=value?value:fallback;
}
void openLib(lua_State* state,const char* name,lua_CFunction fn) {
    luaL_requiref(state,name,fn,1);lua_pop(state,1);
}
bool readNumber(lua_State* L,int table,const char* key,float& value) {
    table=lua_absindex(L,table);lua_getfield(L,table,key);
    bool ok=true;
    if(lua_isnumber(L,-1)) {
        const float v=static_cast<float>(lua_tonumber(L,-1));
        if(std::isfinite(v))value=v;else ok=false;
    }
    lua_pop(L,1);return ok;
}
std::string readString(lua_State* L,int table,const char* key,const std::string& fallback={}) {
    table=lua_absindex(L,table);lua_getfield(L,table,key);
    std::string out=fallback;
    if(lua_isstring(L,-1)){const char* s=lua_tostring(L,-1);if(s)out=s;}
    lua_pop(L,1);return out;
}
bool readBool(lua_State* L,int table,const char* key,bool fallback) {
    table=lua_absindex(L,table);lua_getfield(L,table,key);
    const bool out=lua_isnil(L,-1)?fallback:lua_toboolean(L,-1)!=0;
    lua_pop(L,1);return out;
}
Vector3 readVector(lua_State* L,int table,const char* key,const Vector3& fallback) {
    table=lua_absindex(L,table);lua_getfield(L,table,key);
    Vector3 out=fallback;
    if(lua_istable(L,-1)) {
        readNumber(L,-1,"x",out.x);readNumber(L,-1,"y",out.y);readNumber(L,-1,"z",out.z);
    }
    lua_pop(L,1);return out;
}
const char* typeName(PrimitiveType type) {
    switch(type){case PrimitiveType::Sphere:return "sphere";case PrimitiveType::Plane:return "plane";
        case PrimitiveType::Cylinder:return "cylinder";default:return "cube";}
}
PrimitiveType parseType(const std::string& name) {
    if(name=="sphere")return PrimitiveType::Sphere;
    if(name=="plane")return PrimitiveType::Plane;
    if(name=="cylinder")return PrimitiveType::Cylinder;
    return PrimitiveType::Cube;
}
std::string quote(const std::string& value) {
    std::string out="\"";
    for(char c:value) {
        if(c=='\\'||c=='"'){out.push_back('\\');out.push_back(c);}
        else if(c=='\n')out+="\\n";
        else if(c=='\r')out+="\\r";
        else out.push_back(c);
    }
    out.push_back('"');return out;
}
void writeVector(std::ostringstream& out,const Vector3& v) {
    out<<"{x="<<v.x<<", y="<<v.y<<", z="<<v.z<<"}";
}
}
LuaRuntime::~LuaRuntime(){reset();}
void LuaRuntime::reset() noexcept {
    if(state_)lua_close(state_);
    state_=nullptr;activeScene_=nullptr;selectedIndex_=-1;pressed_.fill(false);keyNames_.fill({});
}
LuaRuntime* LuaRuntime::fromLua(lua_State* state) noexcept {
    return static_cast<LuaRuntime*>(lua_touserdata(state,lua_upvalueindex(1)));
}
bool LuaRuntime::createState(std::string* error) {
    if(state_)return true;
    state_=luaL_newstate();
    if(!state_){if(error)*error="Could not allocate Lua VM";return false;}
    // Deliberately omit io/os/package/debug and other filesystem/process libraries.
    openLib(state_,LUA_GNAME,luaopen_base);
    openLib(state_,LUA_TABLIBNAME,luaopen_table);
    openLib(state_,LUA_STRLIBNAME,luaopen_string);
    openLib(state_,LUA_MATHLIBNAME,luaopen_math);
    openLib(state_,LUA_UTF8LIBNAME,luaopen_utf8);
    const char* blocked[]={"dofile","loadfile","load","collectgarbage"};
    for(const char* key:blocked){lua_pushnil(state_);lua_setglobal(state_,key);}

    lua_newtable(state_);
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lMoveSelected,1);lua_setfield(state_,-2,"move_selected");
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lSetSelectedPosition,1);lua_setfield(state_,-2,"set_selected_position");
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lGetSelectedPosition,1);lua_setfield(state_,-2,"get_selected_position");
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lSetSelectedTexture,1);lua_setfield(state_,-2,"set_selected_texture");
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lLog,1);lua_setfield(state_,-2,"log");
    lua_setglobal(state_,"Kix");

    lua_newtable(state_);
    lua_pushlightuserdata(state_,this);lua_pushcclosure(state_,lIsKeyDown,1);lua_setfield(state_,-2,"is_down");
    lua_setglobal(state_,"Input");
    lua_newtable(state_);
    lua_newtable(state_);
    lua_pushnumber(state_,0);lua_setfield(state_,-2,"x");
    lua_pushnumber(state_,0);lua_setfield(state_,-2,"y");
    lua_pushboolean(state_,0);lua_setfield(state_,-2,"active");
    lua_pushnumber(state_,0);lua_setfield(state_,-2,"magnitude");
    lua_setfield(state_,-2,"left");lua_setglobal(state_,"Joystick");
    if(error) error->clear();
    return true;
}
bool LuaRuntime::loadScene(const std::string& source,SceneDocument& output,std::string* error) {
    if(!createState(error))return false;
    if(source.size()>1024U*1024U){if(error)*error="scene.lua exceeds 1 MiB";return false;}
    if(luaL_loadbuffer(state_,source.data(),source.size(),"scene.lua")!=LUA_OK){
        setError(error,state_,"Lua failed to compile scene.lua");lua_pop(state_,1);return false;
    }
    lua_sethook(state_,instructionLimit,LUA_MASKCOUNT,200000);
    const int status=lua_pcall(state_,0,0,0);
    lua_sethook(state_,nullptr,0,0);
    if(status!=LUA_OK){setError(error,state_,"scene.lua execution failed");lua_pop(state_,1);return false;}
    lua_getglobal(state_,"scene");
    if(!lua_istable(state_,-1)){if(error)*error="scene.lua must define global table 'scene'";lua_pop(state_,1);return false;}
    const int root=lua_absindex(state_,-1);
    SceneDocument parsed;
    parsed.name=readString(state_,root,"name","Main");
    parsed.skyboxEnabled=readBool(state_,root,"skybox",true);
    lua_getfield(state_,root,"camera");
    if(lua_istable(state_,-1)){
        parsed.camera.setPosition(readVector(state_,-1,"position",parsed.camera.position()));
        parsed.camera.setTarget(readVector(state_,-1,"target",parsed.camera.target()));
    }
    lua_pop(state_,1);

    lua_getfield(state_,root,"objects");
    if(lua_istable(state_,-1)){
        const int objects=lua_absindex(state_,-1);
        const std::size_t count=std::min<std::size_t>(lua_rawlen(state_,objects),512U);
        parsed.objects.reserve(count);
        for(std::size_t i=1;i<=count;++i){
            lua_rawgeti(state_,objects,static_cast<lua_Integer>(i));
            if(lua_istable(state_,-1)){
                SceneObjectSpec object;
                object.type=parseType(readString(state_,-1,"type","cube"));
                object.name=readString(state_,-1,"name","Object "+std::to_string(i));
                object.position=readVector(state_,-1,"position",object.position);
                object.rotationDegrees=readVector(state_,-1,"rotation",object.rotationDegrees);
                object.scale=readVector(state_,-1,"scale",object.scale);
                object.material.baseColor=readVector(state_,-1,"color",object.material.baseColor);
                readNumber(state_,-1,"roughness",object.material.roughness);
                readNumber(state_,-1,"metallic",object.material.metallic);
                object.movePerSecond=readVector(state_,-1,"velocity",object.movePerSecond);
                object.rotatePerSecondDegrees=readVector(state_,-1,"rotation_speed",object.rotatePerSecondDegrees);
                object.spin=readBool(state_,-1,"spin",false);
                object.collisionEnabled=readBool(state_,-1,"collision",false);
                object.textureName=readString(state_,-1,"texture",{});
                object.scale.x=std::clamp(object.scale.x,0.01f,100.0f);
                object.scale.y=std::clamp(object.scale.y,0.01f,100.0f);
                object.scale.z=std::clamp(object.scale.z,0.01f,100.0f);
                object.material.roughness=std::clamp(object.material.roughness,0.0f,1.0f);
                object.material.metallic=std::clamp(object.material.metallic,0.0f,1.0f);
                object.material.baseColor.x=std::clamp(object.material.baseColor.x,0.0f,1.0f);
                object.material.baseColor.y=std::clamp(object.material.baseColor.y,0.0f,1.0f);
                object.material.baseColor.z=std::clamp(object.material.baseColor.z,0.0f,1.0f);
                parsed.objects.push_back(std::move(object));
            }
            lua_pop(state_,1);
        }
    }
    lua_pop(state_,1);
    lua_getfield(state_,root,"keymap");
    if(lua_istable(state_,-1)){
        const int map=lua_absindex(state_,-1);
        const std::size_t count=std::min<std::size_t>(lua_rawlen(state_,map),parsed.keyMap.size());
        for(std::size_t i=0;i<count;++i){
            lua_rawgeti(state_,map,static_cast<lua_Integer>(i+1));
            if(lua_istable(state_,-1)){
                parsed.keyMap[i].keyName=readString(state_,-1,"key",parsed.keyMap[i].keyName);
                readNumber(state_,-1,"x",parsed.keyMap[i].x);readNumber(state_,-1,"y",parsed.keyMap[i].y);
                parsed.keyMap[i].x=std::clamp(parsed.keyMap[i].x,0.0f,1.0f);
                parsed.keyMap[i].y=std::clamp(parsed.keyMap[i].y,0.0f,1.0f);
            }
            lua_pop(state_,1);
        }
    }
    lua_pop(state_,1);lua_pop(state_,1);
    if(parsed.objects.empty()){if(error)*error="scene.lua must contain at least one object";return false;}
    output=std::move(parsed);if(error) error->clear();
    return true;
}
bool LuaRuntime::loadScript(const std::string& source,std::string* error) {
    if(!createState(error))return false;
    if(source.size()>512U*1024U){if(error)*error="main.lua exceeds 512 KiB";return false;}
    lua_pushnil(state_);lua_setglobal(state_,"update");
    if(luaL_loadbuffer(state_,source.data(),source.size(),"main.lua")!=LUA_OK){
        setError(error,state_,"Lua failed to compile main.lua");lua_pop(state_,1);return false;
    }
    lua_sethook(state_,instructionLimit,LUA_MASKCOUNT,200000);
    const int status=lua_pcall(state_,0,0,0);
    lua_sethook(state_,nullptr,0,0);
    if(status!=LUA_OK){setError(error,state_,"main.lua initialisation failed");lua_pop(state_,1);return false;}
    if(error) error->clear();
    return true;
}
bool LuaRuntime::isKeyDown(const std::string& key) const noexcept {
    for(std::size_t i=0;i<keyNames_.size();++i)if(keyNames_[i]==key&&pressed_[i])return true;
    return false;
}
bool LuaRuntime::update(float dt,SceneDocument& scene,int selectedIndex,float joyX,float joyY,
                        bool joyActive,const std::array<bool,16>& pressed,std::string* error) {
    if(!createState(error))return false;
    activeScene_=&scene;selectedIndex_=selectedIndex;pressed_=pressed;
    for(std::size_t i=0;i<keyNames_.size();++i)keyNames_[i]=scene.keyMap[i].keyName;
    lua_newtable(state_);lua_newtable(state_);
    lua_pushnumber(state_,std::clamp(joyX,-1.0f,1.0f));lua_setfield(state_,-2,"x");
    lua_pushnumber(state_,std::clamp(joyY,-1.0f,1.0f));lua_setfield(state_,-2,"y");
    lua_pushboolean(state_,joyActive);lua_setfield(state_,-2,"active");
    lua_pushnumber(state_,std::clamp(std::sqrt(joyX*joyX+joyY*joyY),0.0f,1.0f));lua_setfield(state_,-2,"magnitude");
    lua_setfield(state_,-2,"left");lua_setglobal(state_,"Joystick");
    lua_newtable(state_);
    for(std::size_t i=0;i<keyNames_.size();++i)if(!keyNames_[i].empty()){
        lua_pushboolean(state_,pressed_[i]);lua_setfield(state_,-2,keyNames_[i].c_str());
    }
    lua_setglobal(state_,"Keys");
    lua_getglobal(state_,"update");
    if(!lua_isfunction(state_,-1)){lua_pop(state_,1);activeScene_=nullptr;if(error) error->clear();
    return true;}
    lua_pushnumber(state_,std::clamp(dt,0.0f,0.1f));
    lua_sethook(state_,instructionLimit,LUA_MASKCOUNT,100000);
    const int status=lua_pcall(state_,1,0,0);
    lua_sethook(state_,nullptr,0,0);activeScene_=nullptr;
    if(status!=LUA_OK){setError(error,state_,"Lua update() failed");lua_pop(state_,1);return false;}
    if(error) error->clear();
    return true;
}
void LuaRuntime::instructionLimit(lua_State* state,lua_Debug*){luaL_error(state,"Lua instruction budget exceeded");}
int LuaRuntime::lMoveSelected(lua_State* L){
    LuaRuntime* self=fromLua(L);
    if(!self||!self->activeScene_||self->selectedIndex_<0||self->selectedIndex_>=static_cast<int>(self->activeScene_->objects.size()))return 0;
    const float x=static_cast<float>(luaL_checknumber(L,1)),y=static_cast<float>(luaL_checknumber(L,2)),z=static_cast<float>(luaL_checknumber(L,3));
    const Vector3 f=(self->activeScene_->camera.target()-self->activeScene_->camera.position()).normalized();
    Vector3 forward{f.x,0,f.z};forward=forward.normalized();if(forward.lengthSquared()<1e-6f)forward={0,0,-1};
    Vector3 right=Vector3::cross(forward,{0,1,0}).normalized();if(right.lengthSquared()<1e-6f)right={1,0,0};
    self->activeScene_->objects[static_cast<std::size_t>(self->selectedIndex_)].position+=right*x+Vector3{0,y,0}+forward*z;
    return 0;
}
int LuaRuntime::lSetSelectedPosition(lua_State* L){
    LuaRuntime* self=fromLua(L);
    if(self&&self->activeScene_&&self->selectedIndex_>=0&&self->selectedIndex_<static_cast<int>(self->activeScene_->objects.size())){
        auto& p=self->activeScene_->objects[static_cast<std::size_t>(self->selectedIndex_)].position;
        p={static_cast<float>(luaL_checknumber(L,1)),static_cast<float>(luaL_checknumber(L,2)),static_cast<float>(luaL_checknumber(L,3))};
    }return 0;
}
int LuaRuntime::lGetSelectedPosition(lua_State* L){
    LuaRuntime* self=fromLua(L);
    if(!self||!self->activeScene_||self->selectedIndex_<0||self->selectedIndex_>=static_cast<int>(self->activeScene_->objects.size())){lua_pushnil(L);return 1;}
    const auto& p=self->activeScene_->objects[static_cast<std::size_t>(self->selectedIndex_)].position;
    lua_pushnumber(L,p.x);lua_pushnumber(L,p.y);lua_pushnumber(L,p.z);return 3;
}
int LuaRuntime::lSetSelectedTexture(lua_State* L){
    LuaRuntime* self=fromLua(L);
    if(!self||!self->activeScene_||self->selectedIndex_<0||self->selectedIndex_>=static_cast<int>(self->activeScene_->objects.size()))return 0;
    const char* name=luaL_checkstring(L,1);
    self->activeScene_->objects[static_cast<std::size_t>(self->selectedIndex_)].textureName=name?std::string(name).substr(0,64):std::string{};
    return 0;
}
int LuaRuntime::lIsKeyDown(lua_State* L){
    LuaRuntime* self=fromLua(L);const char* name=luaL_checkstring(L,1);
    lua_pushboolean(L,self&&name&&self->isKeyDown(name));return 1;
}
int LuaRuntime::lLog(lua_State* L){const char* msg=lua_tostring(L,1);if(msg)std::clog<<"[Kix Lua] "<<msg<<'\n';return 0;}
std::string LuaRuntime::serializeScene(const SceneDocument& scene){
    std::ostringstream out;out<<std::fixed<<std::setprecision(4);
    out<<"-- Kix Engine Lua scene.\nscene = {\n  name = "<<quote(scene.name)<<",\n";
    out<<"  skybox = "<<(scene.skyboxEnabled?"true":"false")<<",\n  camera = {position = ";
    writeVector(out,scene.camera.position());out<<", target = ";writeVector(out,scene.camera.target());out<<"},\n  keymap = {\n";
    for(const auto& key:scene.keyMap)out<<"    {key="<<quote(key.keyName)<<", x="<<key.x<<", y="<<key.y<<"},\n";
    out<<"  },\n  objects = {\n";
    for(const auto& o:scene.objects){
        out<<"    {type="<<quote(typeName(o.type))<<", name="<<quote(o.name)<<", position=";writeVector(out,o.position);
        out<<", rotation=";writeVector(out,o.rotationDegrees);out<<", scale=";writeVector(out,o.scale);
        out<<", color=";writeVector(out,o.material.baseColor);
        out<<", roughness="<<o.material.roughness<<", metallic="<<o.material.metallic<<", velocity=";writeVector(out,o.movePerSecond);
        out<<", rotation_speed=";writeVector(out,o.rotatePerSecondDegrees);
        out<<", spin="<<(o.spin?"true":"false")<<", collision="<<(o.collisionEnabled?"true":"false")
           <<", texture="<<quote(o.textureName)<<"},\n";
    }
    out<<"  }\n}\n";return out.str();
}
} // namespace kix
