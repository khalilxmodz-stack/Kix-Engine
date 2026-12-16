#include "kix/core/LegacySceneImporter.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>
namespace kix {
namespace {
bool readVector(std::istringstream& row,Vector3& value){
    return static_cast<bool>(row>>value.x>>value.y>>value.z)&&std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);
}
}
bool LegacySceneImporter::import07Scene(const std::string& source,SceneDocument& output,std::string* error){
    SceneDocument parsed;std::istringstream input(source);std::string line;
    bool sceneSeen=false,inObject=false,skipInput=false;SceneObjectSpec object;std::size_t lineNumber=0;
    while(std::getline(input,line)){
        ++lineNumber;std::istringstream row(line);std::string command;
        if(!(row>>command)||command[0]=='#')continue;
        if(skipInput){if(command=="end_input_script")skipInput=false;continue;}
        if(command=="input_script"){skipInput=true;continue;}
        if(command=="scene"){
            if(!(row>>std::quoted(parsed.name)))parsed.name="Imported Scene";
            sceneSeen=true;
        }else if(command=="camera_position"){
            Vector3 v;if(!readVector(row,v))goto invalid;parsed.camera.setPosition(v);
        }else if(command=="camera_target"){
            Vector3 v;if(!readVector(row,v))goto invalid;parsed.camera.setTarget(v);
        }else if(command=="keymap"){
            int slot=-1;std::string key;float x=0,y=0;
            if(!(row>>slot>>key>>x>>y)||slot<0||slot>=16||!std::isfinite(x)||!std::isfinite(y))goto invalid;
            parsed.keyMap[static_cast<std::size_t>(slot)]={key,std::clamp(x,0.0f,1.0f),std::clamp(y,0.0f,1.0f)};
        }else if(command=="cube"||command=="sphere"||command=="plane"||command=="cylinder"){
            if(inObject) goto invalid;
            object=SceneObjectSpec{};
            if(command=="sphere")object.type=PrimitiveType::Sphere;
            else if(command=="plane")object.type=PrimitiveType::Plane;
            else if(command=="cylinder")object.type=PrimitiveType::Cylinder;
            if(!(row>>std::quoted(object.name))){row.clear();row.str(line.substr(command.size()));row>>object.name;}
            inObject=true;
        }else if(command=="end"){
            if(!inObject) goto invalid;
            if(!parsed.addObject(std::move(object))) goto invalid;
            if(parsed.objects.size()>512U) goto invalid;
            inObject=false;
        }else if(inObject){
            if(command=="position"){if(!readVector(row,object.position))goto invalid;}
            else if(command=="rotation"){if(!readVector(row,object.rotationDegrees))goto invalid;}
            else if(command=="scale"){if(!readVector(row,object.scale))goto invalid;}
            else if(command=="color"){if(!readVector(row,object.material.baseColor))goto invalid;}
            else if(command=="move"){if(!readVector(row,object.movePerSecond))goto invalid;}
            else if(command=="rotate_speed"){if(!readVector(row,object.rotatePerSecondDegrees))goto invalid;}
            else if(command=="material"){if(!(row>>object.material.roughness>>object.material.metallic))goto invalid;}
            else if(command=="spin"||command=="collision"){
                std::string value;if(!(row>>value))goto invalid;
                if(command=="spin")object.spin=value=="true";else object.collisionEnabled=value=="true";
            }
        }
    }
    if(inObject||!sceneSeen||parsed.objects.empty())goto invalid;
    output=std::move(parsed);if(error)error->clear();return true;
invalid:
    if(error)*error="Legacy scene import failed near line "+std::to_string(lineNumber);
    return false;
}
} // namespace kix
