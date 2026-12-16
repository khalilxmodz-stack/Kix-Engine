#include "kix/script/KixScript.hpp"
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace kix {
namespace {
bool tokenize(const std::string& line,std::vector<std::string>& tokens,std::string& reason) {
    for(std::size_t i=0;i<line.size();) {
        while(i<line.size()&&(line[i]==' '||line[i]=='\t'||line[i]=='\r')) ++i;
        if(i>=line.size()||line[i]=='#') break;
        std::string token;
        if(line[i]=='"') {
            ++i; bool closed=false;
            while(i<line.size()) {
                const char ch=line[i++];
                if(ch=='"') { closed=true; break; }
                if(ch=='\\'&&i<line.size()&&(line[i]=='"'||line[i]=='\\')) token.push_back(line[i++]);
                else token.push_back(ch);
            }
            if(!closed) { reason="missing closing quote"; return false; }
        } else {
            while(i<line.size()&&line[i]!=' '&&line[i]!='\t'&&line[i]!='\r'&&line[i]!='#')
                token.push_back(line[i++]);
        }
        if(!token.empty()) tokens.push_back(std::move(token));
        if(i<line.size()&&line[i]=='#') break;
    }
    return true;
}
bool number(const std::string& token,float& value) {
    char* end=nullptr; value=std::strtof(token.c_str(),&end);
    return end!=token.c_str()&&*end=='\0'&&std::isfinite(value);
}
bool vector3(const std::vector<std::string>& t,std::size_t start,Vector3& out) {
    return t.size()==start+3&&number(t[start],out.x)&&number(t[start+1],out.y)&&number(t[start+2],out.z);
}
bool pair2(const std::vector<std::string>& t,std::size_t start,float& a,float& b) {
    return t.size()==start+2&&number(t[start],a)&&number(t[start+1],b);
}
const char* typeName(PrimitiveType type) {
    switch(type) {
        case PrimitiveType::Sphere: return "sphere";
        case PrimitiveType::Plane: return "plane";
        case PrimitiveType::Cylinder: return "cylinder";
        default: return "cube";
    }
}
std::string quote(const std::string& input) {
    std::string result="\"";
    for(char c:input) { if(c=='"'||c=='\\') result.push_back('\\'); result.push_back(c); }
    result.push_back('"'); return result;
}
void writeVector(std::ostringstream& out,const char* command,const Vector3& v) {
    out<<command<<' '<<v.x<<' '<<v.y<<' '<<v.z<<'\n';
}
}

bool KixScript::parse(const std::string& source,SceneDocument& output,std::string* error) {
    SceneDocument parsed;
    bool haveScene=false,inObject=false,inInputScript=false;
    SceneObjectSpec current;
    std::istringstream input(source);
    std::string line;
    std::size_t lineNumber=0;
    const auto fail=[&](const std::string& message) {
        if(error) *error="Line "+std::to_string(lineNumber)+": "+message;
        return false;
    };

    while(std::getline(input,line)) {
        ++lineNumber;
        if(inInputScript) {
            std::string marker=line;
            const auto first=marker.find_first_not_of(" \t\r");
            const auto last=marker.find_last_not_of(" \t\r");
            marker=(first==std::string::npos)?std::string{}:marker.substr(first,last-first+1);
            if(marker=="end_input_script") inInputScript=false;
            else { parsed.inputScript+=line; parsed.inputScript.push_back('\n'); }
            continue;
        }
        std::vector<std::string> t; std::string reason;
        if(!tokenize(line,t,reason)) return fail(reason);
        if(t.empty()) continue;
        const std::string& command=t[0];

        if(command=="scene") {
            if(haveScene||inObject||t.size()!=2) return fail("use scene <name> once, before objects");
            parsed.name=t[1]; haveScene=true;
        } else if(command=="input_script") {
            if(!haveScene||inObject||t.size()!=1) return fail("input_script belongs at scene level");
            inInputScript=true;
        } else if(command=="keymap") {
            if(!haveScene||inObject||t.size()!=5) return fail("use keymap <slot 0-15> <KEY_NAME> <x> <y>");
            char* end=nullptr;
            const long slot=std::strtol(t[1].c_str(),&end,10);
            float x=0.0f,y=0.0f;
            if(end==t[1].c_str()||*end!='\0'||slot<0||slot>=16||
               !number(t[3],x)||!number(t[4],y)||x<0.0f||x>1.0f||y<0.0f||y>1.0f)
                return fail("keymap slot or normalized position is invalid");
            parsed.keyMap[static_cast<std::size_t>(slot)]={t[2],x,y};
        } else if(command=="camera_position"||command=="camera_target") {
            if(!haveScene||inObject) return fail("camera settings belong between scene and objects");
            Vector3 value;
            if(!vector3(t,1,value)) return fail(command+" needs three numbers");
            if(command=="camera_position") parsed.camera.setPosition(value);
            else parsed.camera.setTarget(value);
        } else if(command=="cube"||command=="sphere"||command=="plane"||command=="cylinder") {
            if(!haveScene||inObject||t.size()!=2) return fail("use a shape name inside a scene");
            current=SceneObjectSpec{};
            current.name=t[1];
            if(command=="sphere") current.type=PrimitiveType::Sphere;
            else if(command=="plane") current.type=PrimitiveType::Plane;
            else if(command=="cylinder") current.type=PrimitiveType::Cylinder;
            inObject=true;
        } else if(command=="end") {
            if(!inObject||t.size()!=1) return fail("end closes the current object");
            parsed.objects.push_back(current);
            if(current.type==PrimitiveType::Cube) parsed.cubes.push_back(current);
            inObject=false;
        } else {
            if(!inObject) return fail("object properties must appear between shape and end");
            if(command=="position") {
                if(!vector3(t,1,current.position)) return fail("position needs three numbers");
            } else if(command=="rotation") {
                if(!vector3(t,1,current.rotationDegrees)) return fail("rotation needs three numbers in degrees");
            } else if(command=="scale") {
                if(!vector3(t,1,current.scale)) return fail("scale needs three numbers");
                if(std::abs(current.scale.x)<1.0e-6f||std::abs(current.scale.y)<1.0e-6f||
                   std::abs(current.scale.z)<1.0e-6f) return fail("scale values cannot be zero");
            } else if(command=="color") {
                if(!vector3(t,1,current.material.baseColor)) return fail("color needs red green blue values");
                const auto& c=current.material.baseColor;
                if(c.x<0||c.x>1||c.y<0||c.y>1||c.z<0||c.z>1)
                    return fail("color values must be between 0 and 1");
            } else if(command=="material") {
                if(!pair2(t,1,current.material.roughness,current.material.metallic))
                    return fail("material needs roughness and metallic values");
                if(current.material.roughness<0||current.material.roughness>1||
                   current.material.metallic<0||current.material.metallic>1)
                    return fail("material values must be between 0 and 1");
            } else if(command=="move") {
                if(!vector3(t,1,current.movePerSecond)) return fail("move needs X Y Z units per second");
            } else if(command=="rotate_speed") {
                if(!vector3(t,1,current.rotatePerSecondDegrees))
                    return fail("rotate_speed needs X Y Z degrees per second");
            } else if(command=="spin") {
                if(t.size()!=2||(t[1]!="true"&&t[1]!="false")) return fail("spin must be true or false");
                current.spin=t[1]=="true";
            } else if(command=="collision") {
                if(t.size()!=2||(t[1]!="true"&&t[1]!="false"))
                    return fail("collision must be true or false");
                current.collisionEnabled=t[1]=="true";
            } else return fail("unknown command: "+command);
        }
    }
    if(!haveScene) return fail("scene declaration is missing");
    if(inInputScript) return fail("input_script is missing end_input_script");
    if(inObject) return fail("object is missing end");
    if(parsed.objects.empty()) return fail("add at least one shape");
    output=std::move(parsed);
    if(error) error->clear();
    return true;
}

std::string KixScript::serialize(const SceneDocument& scene) {
    std::ostringstream out;
    out<<std::fixed<<std::setprecision(4);
    out<<"# KixScript 0.7 scene saved by Kix Mobile Editor\n";
    out<<"scene "<<quote(scene.name)<<"\n";
    writeVector(out,"camera_position",scene.camera.position());
    writeVector(out,"camera_target",scene.camera.target());
    for(std::size_t i=0;i<scene.keyMap.size();++i) {
        const auto& key=scene.keyMap[i];
        out<<"keymap "<<i<<' '<<key.keyName<<' '<<key.x<<' '<<key.y<<'\n';
    }
    if(!scene.inputScript.empty())
        out<<"input_script\n"<<scene.inputScript
           <<(scene.inputScript.back()=='\n'?"":"\n")<<"end_input_script\n";
    const auto& objects=scene.objects;
    if(objects.empty()) {
        for(const auto& object:scene.cubes) {
            out<<typeName(object.type)<<' '<<quote(object.name)<<'\n';
            writeVector(out,"position",object.position);
            writeVector(out,"rotation",object.rotationDegrees);
            writeVector(out,"scale",object.scale);
            writeVector(out,"color",object.material.baseColor);
            out<<"material "<<object.material.roughness<<' '<<object.material.metallic<<'\n';
            writeVector(out,"move",object.movePerSecond);
            writeVector(out,"rotate_speed",object.rotatePerSecondDegrees);
            out<<"spin "<<(object.spin?"true":"false")<<"\n";
            out<<"collision "<<(object.collisionEnabled?"true":"false")<<"\nend\n";
        }
    } else {
        for(const auto& object:objects) {
            out<<typeName(object.type)<<' '<<quote(object.name)<<'\n';
            writeVector(out,"position",object.position);
            writeVector(out,"rotation",object.rotationDegrees);
            writeVector(out,"scale",object.scale);
            writeVector(out,"color",object.material.baseColor);
            out<<"material "<<object.material.roughness<<' '<<object.material.metallic<<'\n';
            writeVector(out,"move",object.movePerSecond);
            writeVector(out,"rotate_speed",object.rotatePerSecondDegrees);
            out<<"spin "<<(object.spin?"true":"false")<<"\n";
            out<<"collision "<<(object.collisionEnabled?"true":"false")<<"\nend\n";
        }
    }
    return out.str();
}


void KixScript::runInputScript(SceneDocument& scene,int selectedIndex,
                               const std::array<bool,16>& pressed,
                               std::unordered_map<std::string,float>& variables) {
    if(scene.inputScript.empty()||selectedIndex<0||
       selectedIndex>=static_cast<int>(scene.objects.size())) return;
    auto& object=scene.objects[static_cast<std::size_t>(selectedIndex)];
    const auto trim=[](const std::string& value) {
        const auto first=value.find_first_not_of(" \t\r");
        if(first==std::string::npos) return std::string{};
        const auto last=value.find_last_not_of(" \t\r");
        return value.substr(first,last-first+1);
    };
    const auto valueOf=[&](const std::string& expression,float& value) {
        const std::string token=trim(expression);
        if(number(token,value)) return true;
        const auto found=variables.find(token);
        if(found==variables.end()) return false;
        value=found->second;
        return std::isfinite(value);
    };
    std::istringstream input(scene.inputScript);
    std::string line;
    bool conditional=false,condition=false;
    std::size_t conditionIndent=0;
    while(std::getline(input,line)) {
        std::size_t indent=0;
        while(indent<line.size()&&(line[indent]==' '||line[indent]=='\t')) ++indent;
        const std::string statement=trim(line);
        if(statement.empty()||statement[0]=='#') continue;
        if(statement.rfind("if key.map(",0)==0&&statement.back()==':') {
            const auto close=statement.find(')',11);
            if(close==std::string::npos) { conditional=false; condition=false; continue; }
            const std::string keyName=trim(statement.substr(11,close-11));
            condition=false;
            for(std::size_t key=0;key<scene.keyMap.size();++key)
                if(pressed[key]&&scene.keyMap[key].keyName==keyName) { condition=true; break; }
            conditional=true;
            conditionIndent=indent;
            continue;
        }
        if(statement=="end_if") { conditional=false; condition=false; continue; }
        if(conditional&&indent<=conditionIndent) { conditional=false; condition=true; }
        if(conditional&&!condition) continue;
        std::size_t opPos=statement.find("+=");
        std::string op="+=";
        if(opPos==std::string::npos) { opPos=statement.find("-="); op="-="; }
        if(opPos==std::string::npos) { opPos=statement.find('='); op="="; }
        if(opPos==std::string::npos) continue;
        const std::string target=trim(statement.substr(0,opPos));
        const std::string expression=trim(statement.substr(opPos+op.size()));
        float amount=0.0f;
        if(target.empty()||!valueOf(expression,amount)) continue;
        float* component=nullptr;
        if(target=="x") component=&object.position.x;
        else if(target=="y") component=&object.position.y;
        else if(target=="z") component=&object.position.z;
        if(component) {
            if(op=="+=") *component+=amount;
            else if(op=="-=") *component-=amount;
            else *component=amount;
        } else {
            float& variable=variables[target];
            if(op=="+=") variable+=amount;
            else if(op=="-=") variable-=amount;
            else variable=amount;
        }
    }
}

} // namespace kix
