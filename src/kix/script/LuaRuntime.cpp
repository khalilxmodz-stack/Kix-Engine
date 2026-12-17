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
#include <limits>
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
    table=lua_absindex(L,table);
    lua_getfield(L,table,key);
    if(lua_isnil(L,-1)) { lua_pop(L,1); return true; }
    if(!lua_isnumber(L,-1)) { lua_pop(L,1); return false; }
    const float parsed=static_cast<float>(lua_tonumber(L,-1));
    lua_pop(L,1);
    if(!std::isfinite(parsed)) return false;
    value=parsed;
    return true;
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
bool readVector(lua_State* L,int table,const char* key,Vector3& value) {
    table=lua_absindex(L,table);
    lua_getfield(L,table,key);
    if(lua_isnil(L,-1)) { lua_pop(L,1); return true; }
    if(!lua_istable(L,-1)) { lua_pop(L,1); return false; }
    Vector3 parsed=value;
    const bool valid=readNumber(L,-1,"x",parsed.x)&&
                     readNumber(L,-1,"y",parsed.y)&&
                     readNumber(L,-1,"z",parsed.z);
    lua_pop(L,1);
    if(valid) value=parsed;
    return valid;
}
bool readObjectId(lua_State* L,int table,const char* key,SceneObjectId& value,bool allowZero) {
    table=lua_absindex(L,table);
    lua_getfield(L,table,key);
    if(lua_isnil(L,-1)) { lua_pop(L,1); return true; }
    if(!lua_isinteger(L,-1)) { lua_pop(L,1); return false; }
    const lua_Integer parsed=lua_tointeger(L,-1);
    lua_pop(L,1);
    const lua_Integer minimum=allowZero?0:1;
    const lua_Integer maximum=static_cast<lua_Integer>(std::numeric_limits<SceneObjectId>::max());
    if(parsed<minimum||parsed>maximum) return false;
    value=static_cast<SceneObjectId>(parsed);
    return true;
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
const char* bodyTypeName(RigidBodyType type) {
    switch(type) {
        case RigidBodyType::Static: return "static";
        case RigidBodyType::Kinematic: return "kinematic";
        default: return "dynamic";
    }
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
    if(!createState(error)) return false;
    lua_settop(state_,0);
    const auto fail=[&](const char* message) {
        if(error) *error=message;
        lua_settop(state_,0);
        return false;
    };
    if(source.size()>1024U*1024U) return fail("scene.lua exceeds 1 MiB");
    if(luaL_loadbuffer(state_,source.data(),source.size(),"scene.lua")!=LUA_OK) {
        setError(error,state_,"Lua failed to compile scene.lua");
        lua_settop(state_,0);
        return false;
    }
    lua_sethook(state_,instructionLimit,LUA_MASKCOUNT,200000);
    const int status=lua_pcall(state_,0,0,0);
    lua_sethook(state_,nullptr,0,0);
    if(status!=LUA_OK) {
        setError(error,state_,"scene.lua execution failed");
        lua_settop(state_,0);
        return false;
    }

    lua_getglobal(state_,"scene");
    if(!lua_istable(state_,-1)) return fail("scene.lua must define global table 'scene'");
    const int root=lua_absindex(state_,-1);
    SceneDocument parsed;
    parsed.name=readString(state_,root,"name","Main");
    parsed.skyboxEnabled=readBool(state_,root,"skybox",true);

    lua_getfield(state_,root,"camera");
    if(!lua_isnil(state_,-1)&&!lua_istable(state_,-1))
        return fail("scene.camera must be a table");
    if(lua_istable(state_,-1)) {
        Vector3 position=parsed.camera.position();
        Vector3 target=parsed.camera.target();
        if(!readVector(state_,-1,"position",position))
            return fail("scene.camera.position contains an invalid number or type");
        if(!readVector(state_,-1,"target",target))
            return fail("scene.camera.target contains an invalid number or type");
        parsed.camera.setPosition(position);
        parsed.camera.setTarget(target);
    }
    lua_pop(state_,1);

    lua_getfield(state_,root,"objects");
    if(!lua_isnil(state_,-1)&&!lua_istable(state_,-1))
        return fail("scene.objects must be an array");
    if(lua_istable(state_,-1)) {
        const int objects=lua_absindex(state_,-1);
        const std::size_t count=lua_rawlen(state_,objects);
        if(count>512U) return fail("scene.lua exceeds the 512 object limit");
        for(std::size_t i=1;i<=count;++i) {
            lua_rawgeti(state_,objects,static_cast<lua_Integer>(i));
            if(!lua_istable(state_,-1))
                return fail("every scene.objects entry must be a table");
            SceneObjectSpec object;
            object.type=parseType(readString(state_,-1,"type","cube"));
            object.name=readString(state_,-1,"name","Object "+std::to_string(i));
            if(!readObjectId(state_,-1,"id",object.id,false))
                return fail("scene object id must be a positive 32-bit integer");
            if(!readObjectId(state_,-1,"parent",object.parentId,true))
                return fail("scene object parent must be a non-negative 32-bit integer");
            if(!readVector(state_,-1,"position",object.position))
                return fail("scene object position contains an invalid number or type");
            if(!readVector(state_,-1,"rotation",object.rotationDegrees))
                return fail("scene object rotation contains an invalid number or type");
            if(!readVector(state_,-1,"scale",object.scale))
                return fail("scene object scale contains an invalid number or type");
            if(!readVector(state_,-1,"color",object.material.baseColor))
                return fail("scene object color contains an invalid number or type");
            if(!readNumber(state_,-1,"roughness",object.material.roughness))
                return fail("scene object roughness must be finite");
            if(!readNumber(state_,-1,"metallic",object.material.metallic))
                return fail("scene object metallic must be finite");
            if(!readVector(state_,-1,"velocity",object.movePerSecond))
                return fail("scene object velocity contains an invalid number or type");
            if(!readVector(state_,-1,"rotation_speed",object.rotatePerSecondDegrees))
                return fail("scene object rotation_speed contains an invalid number or type");
            object.spin=readBool(state_,-1,"spin",false);
            object.collisionEnabled=readBool(state_,-1,"collision",false);
            object.vehicleEnabled=readBool(state_,-1,"vehicle",false);
            object.textureName=readString(state_,-1,"texture",{});
            object.modelPath=readString(state_,-1,"model",{});
            if(object.modelPath.size()>1024U) return fail("scene object model path exceeds 1024 bytes");
            lua_getfield(state_,-1,"body");
            if(!lua_isnil(state_,-1)&&!lua_istable(state_,-1))
                return fail("scene object body must be a table");
            if(lua_istable(state_,-1)) {
                const std::string bodyType=readString(state_,-1,"type","dynamic");
                if(bodyType=="static") object.rigidBody.type=RigidBodyType::Static;
                else if(bodyType=="dynamic") object.rigidBody.type=RigidBodyType::Dynamic;
                else if(bodyType=="kinematic") object.rigidBody.type=RigidBodyType::Kinematic;
                else return fail("scene object body.type must be static, dynamic or kinematic");
                const std::string shape=readString(state_,-1,"shape","box");
                if(shape=="box") object.rigidBody.shape=CollisionShape::Box;
                else if(shape=="sphere") object.rigidBody.shape=CollisionShape::Sphere;
                else if(shape=="capsule") object.rigidBody.shape=CollisionShape::Capsule;
                else if(shape=="plane") object.rigidBody.shape=CollisionShape::Plane;
                else if(shape=="triangle_mesh") object.rigidBody.shape=CollisionShape::TriangleMesh;
                else return fail("scene object body.shape must be box, sphere, capsule, plane or triangle_mesh");
                if(!readNumber(state_,-1,"radius",object.rigidBody.colliderRadius) ||
                   !readNumber(state_,-1,"height",object.rigidBody.colliderHeight) ||
                   !readNumber(state_,-1,"angular_damping",object.rigidBody.angularDamping) ||
                   !readVector(state_,-1,"angular_velocity",object.rigidBody.angularVelocity) ||
                   !readNumber(state_,-1,"mass",object.rigidBody.mass) ||
                   !readNumber(state_,-1,"friction",object.rigidBody.friction) ||
                   !readNumber(state_,-1,"restitution",object.rigidBody.restitution) ||
                   !readNumber(state_,-1,"linear_damping",object.rigidBody.linearDamping) ||
                   !readNumber(state_,-1,"gravity_scale",object.rigidBody.gravityScale) ||
                   !readNumber(state_,-1,"ccd_threshold",object.rigidBody.ccdMotionThreshold))
                    return fail("scene object body values must be finite numbers");
                object.rigidBody.useGravity=readBool(state_,-1,"use_gravity",true);
                object.rigidBody.continuousCollision=readBool(state_,-1,"continuous_collision",true);
                if(object.rigidBody.shape==CollisionShape::TriangleMesh&&object.rigidBody.type!=RigidBodyType::Static)
                    return fail("triangle_mesh colliders must use a static body");
            }
            lua_pop(state_,1);
            object.scale.x=std::clamp(object.scale.x,0.01f,100.0f);
            object.scale.y=std::clamp(object.scale.y,0.01f,100.0f);
            object.scale.z=std::clamp(object.scale.z,0.01f,100.0f);
            object.material.roughness=std::clamp(object.material.roughness,0.0f,1.0f);
            object.material.metallic=std::clamp(object.material.metallic,0.0f,1.0f);
            object.rigidBody.mass=std::clamp(object.rigidBody.mass,0.01f,1000000.0f);
            object.rigidBody.friction=std::clamp(object.rigidBody.friction,0.0f,2.0f);
            object.rigidBody.restitution=std::clamp(object.rigidBody.restitution,0.0f,1.0f);
            object.rigidBody.linearDamping=std::clamp(object.rigidBody.linearDamping,0.0f,20.0f);
            object.rigidBody.angularDamping=std::clamp(object.rigidBody.angularDamping,0.0f,20.0f);
            object.rigidBody.colliderRadius=std::clamp(object.rigidBody.colliderRadius,0.01f,20.0f);
            object.rigidBody.colliderHeight=std::clamp(object.rigidBody.colliderHeight,object.rigidBody.colliderRadius*2.0f,100.0f);
            object.rigidBody.gravityScale=std::clamp(object.rigidBody.gravityScale,0.0f,4.0f);
            object.rigidBody.ccdMotionThreshold=std::clamp(object.rigidBody.ccdMotionThreshold,0.01f,5.0f);
            object.material.baseColor.x=std::clamp(object.material.baseColor.x,0.0f,1.0f);
            object.material.baseColor.y=std::clamp(object.material.baseColor.y,0.0f,1.0f);
            object.material.baseColor.z=std::clamp(object.material.baseColor.z,0.0f,1.0f);
            if(!parsed.addObject(std::move(object)))
                return fail("scene.lua contains a duplicate object id");
            lua_pop(state_,1);
        }
    }
    lua_pop(state_,1);

    lua_getfield(state_,root,"keymap");
    if(!lua_isnil(state_,-1)&&!lua_istable(state_,-1))
        return fail("scene.keymap must be an array");
    if(lua_istable(state_,-1)) {
        const int map=lua_absindex(state_,-1);
        const std::size_t count=std::min<std::size_t>(lua_rawlen(state_,map),parsed.keyMap.size());
        for(std::size_t i=0;i<count;++i) {
            lua_rawgeti(state_,map,static_cast<lua_Integer>(i+1));
            if(!lua_istable(state_,-1))
                return fail("every scene.keymap entry must be a table");
            parsed.keyMap[i].keyName=readString(state_,-1,"key",parsed.keyMap[i].keyName);
            if(!readNumber(state_,-1,"x",parsed.keyMap[i].x)||
               !readNumber(state_,-1,"y",parsed.keyMap[i].y))
                return fail("scene.keymap coordinates must be finite numbers");
            parsed.keyMap[i].x=std::clamp(parsed.keyMap[i].x,0.0f,1.0f);
            parsed.keyMap[i].y=std::clamp(parsed.keyMap[i].y,0.0f,1.0f);
            lua_pop(state_,1);
        }
    }
    lua_pop(state_,1);
    lua_pop(state_,1);

    if(parsed.objects.empty()) return fail("scene.lua must contain at least one object");
    if(!parsed.hasValidHierarchy()) return fail("scene.lua contains an invalid object parent hierarchy");
    output=std::move(parsed);
    if(error) error->clear();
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
        out<<"    {id="<<o.id<<", parent="<<o.parentId<<", type="<<quote(typeName(o.type))<<", name="<<quote(o.name)<<", position=";writeVector(out,o.position);
        out<<", rotation=";writeVector(out,o.rotationDegrees);out<<", scale=";writeVector(out,o.scale);
        out<<", color=";writeVector(out,o.material.baseColor);
        out<<", roughness="<<o.material.roughness<<", metallic="<<o.material.metallic<<", velocity=";writeVector(out,o.movePerSecond);
        out<<", rotation_speed=";writeVector(out,o.rotatePerSecondDegrees);
        out<<", spin="<<(o.spin?"true":"false")<<", collision="<<(o.collisionEnabled?"true":"false")
           <<", vehicle="<<(o.vehicleEnabled?"true":"false")
           <<", texture="<<quote(o.textureName)<<", model="<<quote(o.modelPath)
           <<", body={type="<<quote(bodyTypeName(o.rigidBody.type))
           <<", mass="<<o.rigidBody.mass<<", friction="<<o.rigidBody.friction
           <<", restitution="<<o.rigidBody.restitution<<", linear_damping="<<o.rigidBody.linearDamping
           <<", gravity_scale="<<o.rigidBody.gravityScale
           <<", shape="<<quote(o.rigidBody.shape==CollisionShape::Sphere?"sphere":
                 (o.rigidBody.shape==CollisionShape::Capsule?"capsule":
                 (o.rigidBody.shape==CollisionShape::Plane?"plane":
                 (o.rigidBody.shape==CollisionShape::TriangleMesh?"triangle_mesh":"box"))))
           <<", radius="<<o.rigidBody.colliderRadius<<", height="<<o.rigidBody.colliderHeight
           <<", angular_damping="<<o.rigidBody.angularDamping<<", angular_velocity=";writeVector(out,o.rigidBody.angularVelocity);
        out<<", use_gravity="<<(o.rigidBody.useGravity?"true":"false")
           <<", continuous_collision="<<(o.rigidBody.continuousCollision?"true":"false")
           <<", ccd_threshold="<<o.rigidBody.ccdMotionThreshold<<"}},\n";
    }
    out<<"  }\n}\n";return out.str();
}
} // namespace kix
