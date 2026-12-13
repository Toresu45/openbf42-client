// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_parachute.hpp"
#include "binary.hpp"
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
SoldierParachuteSettings SoldierParachuteSettings::load(const std::string& source) {
    SoldierParachuteSettings out;unsigned seen=0;bool block=false,child=false;std::istringstream lines(source);std::string line;
    while(std::getline(lines,line)) {
        std::istringstream in(line);std::string key;in>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}if(block||key=="rem")continue;
        if(key=="objecttemplate.addtemplate"){std::string name;in>>name;child|=name=="Parachute";}
        float* value=nullptr;
        if(key=="objecttemplate.drag"){value=&out.normalDrag;seen|=1;}
        if(key=="objecttemplate.setparachutedrag"){value=&out.openDrag;seen|=2;}
        if(key=="objecttemplate.setparachutespeed"){value=&out.forwardAcceleration;seen|=4;}
        if(value){std::string extra;demand(bool(in>>*value)&&!(in>>extra)&&std::isfinite(*value),"Invalid soldier parachute property");}
    }
    // BFSoldier construction searches the child name "Parachute" (0xcc220..0xcc268).
    demand(seen==7&&child&&out.normalDrag>=0&&out.openDrag>=0,"Missing resolved soldier parachute settings/child");
    return out;
}
bool soldierStartsParachuteFall(bool open,bool falling,bool inhibited,float vy,float height) {
    demand(std::isfinite(vy)&&std::isfinite(height),"Invalid soldier fall sample");
    return !open&&!falling&&!inhibited&&vy< -8.f&&height>10.f;
}
bool soldierDeploysParachute(bool requested,bool dead,bool falling){return requested&&!dead&&falling;}
bool soldierParachuteLanding(float vy){demand(std::isfinite(vy),"Invalid parachute landing speed");return std::fabs(vy)<2.f;}
std::optional<simd::float3> soldierParachuteAcceleration(const SoldierParachuteSettings& settings,
    bool open,bool falling,simd::float3 forward,std::optional<simd::float3> camera) {
    if(!open&&(!falling||!camera))return {};
    auto acceleration=(open?forward:*camera)*settings.forwardAcceleration;
    if(!open&&acceleration.y>0)acceleration.y=0;
    return acceleration;
}
}
