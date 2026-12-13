// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_free_camera.hpp"
#include <sstream>
namespace bf {
namespace {
std::string trim(std::string value){const auto first=value.find_first_not_of(" \t\r");if(first==std::string::npos)return {};return value.substr(first,value.find_last_not_of(" \t\r")-first+1);}
void finitePose(const M4& pose){for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)
    demand(std::isfinite(pose.columns[c][r]),"FreeCamera identity requires an explicit finite original pose");}
}
PlayerFreeCameraDefinition PlayerFreeCameraDefinition::load(Vfs& assets,const std::string& source,const std::string& name){return parse(source,assets.text(source),name);}
PlayerFreeCameraDefinition PlayerFreeCameraDefinition::parse(const std::string& source,const std::string& text,const std::string& name){
    demand(!source.empty()&&!name.empty(),"FreeCamera declaration requires source and template identity");
    PlayerFreeCameraDefinition out;out.name_=name;out.source_=source;
    std::istringstream input(text);std::string line;size_t number=0;bool block=false,selected=false,found=false;
    auto reject=[&](const std::string& message){throw std::runtime_error(source+":"+std::to_string(number)+": "+message);};
    while(std::getline(input,line)){
        ++number;std::istringstream words(line);std::string command,args;words>>command;command=canonical(command);
        if(command=="beginrem"){block=true;continue;}if(command=="endrem"){block=false;continue;}
        if(block||command.empty()||command=="rem")continue;
        std::getline(words,args);args=trim(args);
        if(command=="objecttemplate.create"){
            std::istringstream create(args);std::string type,declared,extra;
            if(!(create>>type>>declared)||(create>>extra))reject("Invalid FreeCamera declaration");
            selected=canonical(declared)==canonical(name);
            if(selected){if(found)reject("FreeCamera redefinition needs the original ordered template runtime");
                if(canonical(type)!="freecamera")reject("Requested player camera is not a FreeCamera");found=true;out.name_=declared;}
            continue;
        }
        // These commands could change the selected declaration through another
        // script or template; they cannot be ignored even outside our section.
        if(command=="run"||command=="include"||command=="objecttemplate.active"||command=="objecttemplate.createcopy")
            reject("Player camera requires the original script/template dispatch for "+command);
        if(command!="objecttemplate.networkableinfo"&&command!="objecttemplate.name")
            reject("Unsupported player camera script command: "+command);
        if(!selected)continue;
        if(command=="objecttemplate.networkableinfo"){
            std::istringstream value(args);std::string extra;if(!(value>>out.networkable_)||(value>>extra))reject("Invalid camera networkable declaration");
        }else if(command=="objecttemplate.name"){
            if(args!=out.name_)reject("Camera rename needs the original template name registry");
        }
    }
    if(block)reject("Unterminated camera comment block");
    if(!found)reject("Requested FreeCamera template was not declared");
    return out;
}
PlayerFreeCamera::PlayerFreeCamera(PlayerFreeCameraDefinition definition,const M4& placement):definition_(std::move(definition)){
    finitePose(placement);
    // Structural root/absolute bits only; these are not advertised as the
    // complete constructor/init/manager registration flags of a FreeCamera.
    object_.flags=ObjectNode::rootFlag|ObjectNode::absoluteMode;
    object_.world=placement;object_.relative=placement;
}
void PlayerFreeCamera::validateDeath(const M4& controlled,V3 velocity){
    finitePose(controlled);demand(std::isfinite(velocity.x)&&std::isfinite(velocity.y)&&std::isfinite(velocity.z),"FreeCamera death requires actual finite controlled velocity");
    const auto p=controlled.columns[3].xyz;
    demand(p.x!=0||p.y!=0||p.z!=0,"FreeCamera origin/spectator fallback needs actual follow-player and team-camera services");
}
void PlayerFreeCamera::beginDeath(const M4& controlled,V3 velocity){
    validateDeath(controlled,velocity);
    // Existing recovered killPlayer placement and setDeathCamera snapshot;
    // preSpawn fallback is excluded by the explicit admission above.
    death_.begin(controlled,velocity,{0,0,0});
    object_.world=death_.objectTransformation();object_.relative=object_.world;
}
}
