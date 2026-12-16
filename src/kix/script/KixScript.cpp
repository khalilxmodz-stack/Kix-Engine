#include "kix/script/KixScript.hpp"
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
namespace kix {
namespace {
bool tokenize(const std::string& line,std::vector<std::string>& tokens,std::string& reason){
    for(std::size_t i=0;i<line.size();){
        while(i<line.size()&&(line[i]==' '||line[i]=='\t'||line[i]=='\r'))++i;
        if(i>=line.size()||line[i]=='#')break;
        std::string token;
        if(line[i]=='"'){
            ++i;bool closed=false;
            while(i<line.size()){
                const char ch=line[i++];
                if(ch=='"'){closed=true;break;}
                if(ch=='\\'&&i<line.size()&&(line[i]=='"'||line[i]=='\\'))token.push_back(line[i++]);
                else token.push_back(ch);
            }
            if(!closed){reason="missing closing quote";return false;}
        }else{
            while(i<line.size()&&line[i]!=' '&&line[i]!='\t'&&line[i]!='\r'&&line[i]!='#')
                token.push_back(line[i++]);
        }
        if(!token.empty())tokens.push_back(std::move(token));
        if(i<line.size()&&line[i]=='#')break;
    }
    return true;
}
bool number(const std::string& token,float& value){
    char* end=nullptr;value=std::strtof(token.c_str(),&end);
    return end!=token.c_str()&&*end=='\0'&&std::isfinite(value);
}
bool vector3(const std::vector<std::string>& t,std::size_t start,Vector3& out){
    return t.size()==start+3&&number(t[start],out.x)&&number(t[start+1],out.y)&&number(t[start+2],out.z);
}
}
bool KixScript::parse(const std::string& source,SceneDocument& output,std::string* error){
    SceneDocument parsed;bool haveScene=false,inCube=false;CubeSpec current;
    std::istringstream input(source);std::string line;std::size_t lineNumber=0;
    const auto fail=[&](const std::string& message){
        if(error)*error="Line "+std::to_string(lineNumber)+": "+message;
        return false;
    };
    while(std::getline(input,line)){
        ++lineNumber;std::vector<std::string> t;std::string reason;
        if(!tokenize(line,t,reason))return fail(reason);
        if(t.empty())continue;
        const std::string& command=t[0];
        if(command=="scene"){
            if(haveScene||inCube||t.size()!=2)return fail("use scene <name> once, before cubes");
            parsed.name=t[1];haveScene=true;
        }else if(command=="cube"){
            if(!haveScene||inCube||t.size()!=2)return fail("use cube <name> inside a scene");
            current=CubeSpec{};current.name=t[1];inCube=true;
        }else if(command=="end"){
            if(!inCube||t.size()!=1)return fail("end closes the current cube");
            parsed.cubes.push_back(current);inCube=false;
        }else{
            if(!inCube)return fail("cube properties must appear between cube and end");
            if(command=="position"){
                if(!vector3(t,1,current.position))return fail("position needs three numbers");
            }else if(command=="rotation"){
                if(!vector3(t,1,current.rotationDegrees))return fail("rotation needs three numbers in degrees");
            }else if(command=="scale"){
                if(!vector3(t,1,current.scale))return fail("scale needs three numbers");
                if(std::abs(current.scale.x)<1.0e-6f||std::abs(current.scale.y)<1.0e-6f||
                   std::abs(current.scale.z)<1.0e-6f)return fail("scale values cannot be zero");
            }else if(command=="color"){
                if(!vector3(t,1,current.color))return fail("color needs red green blue values");
                if(current.color.x<0||current.color.x>1||current.color.y<0||current.color.y>1||
                   current.color.z<0||current.color.z>1)return fail("color values must be between 0 and 1");
            }else if(command=="spin"){
                if(t.size()!=2||(t[1]!="true"&&t[1]!="false"))return fail("spin must be true or false");
                current.spin=t[1]=="true";
            }else return fail("unknown command: "+command);
        }
    }
    if(!haveScene)return fail("scene declaration is missing");
    if(inCube)return fail("cube is missing end");
    if(parsed.cubes.empty())return fail("add at least one cube");
    output=std::move(parsed);if(error)error->clear();return true;
}
} // namespace kix
