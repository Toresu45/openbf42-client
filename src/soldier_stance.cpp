// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_stance.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
unsigned soldierPose(uint32_t flags){return flags&0x20?1:flags&0x40?2:0;}
const char* soldierCrouchState(float input,uint32_t flags,uint16_t support,bool mounted,bool fall) {
    demand(std::isfinite(input),"Invalid crouch input");
    if(mounted||(support&0x10)||fall||input==0)return nullptr;
    if(!(flags&0x78))return "Lb_StandToCrouch";
    return flags&0x40?"Lb_LieToCrouch":nullptr;
}
const char* soldierProneState(float input,uint32_t flags,uint16_t support,bool mounted,bool fall,float forward,float scale) {
    demand(std::isfinite(input)&&std::isfinite(forward)&&std::isfinite(scale),"Invalid prone input");
    if(mounted||(support&0x10)||fall||input==0)return nullptr;
    if(flags&0x20)return "Lb_CrouchToLie";
    if(flags&0x40)return "Lb_LieToStand";
    if(flags&0x18)return nullptr;
    return forward*scale>0?"Lb_RunStandToLie":"Lb_StandToLie";
}
SoldierPoseCameras SoldierPoseCameras::load(const std::string& script) {
    SoldierPoseCameras out{};unsigned seen=0;bool block=false;std::istringstream lines(script);std::string line;
    while(std::getline(lines,line)) {
        std::istringstream tokens(line);std::string key;tokens>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}
        if(block||key=="rem"||key!="objecttemplate.setposecamerapos")continue;
        std::string pose,vector,extra;demand(bool(tokens>>pose>>vector)&&!(tokens>>extra),"Unresolved soldier pose camera");pose=canonical(pose);
        int index=pose=="c_bfsoldierstanding"?0:pose=="c_bfsoldiercrouching"?1:pose=="c_bfsoldierlying"?2:-1;
        demand(index>=0,"Unknown soldier camera pose");
        std::replace(vector.begin(),vector.end(),'/',' ');std::istringstream values(vector);float x,y,z;
        demand(bool(values>>x>>y>>z)&&!(values>>extra)&&std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z),"Invalid soldier pose camera vector");
        out.positions[index]={x,y,z};seen|=1u<<index;
    }
    demand(!block&&seen==7,"Incomplete soldier pose cameras");return out;
}
simd::float3 advanceSoldierPoseCamera(simd::float3 current,simd::float3 target) {
    for(unsigned i=0;i<3;++i) {
        demand(std::isfinite(current[i])&&std::isfinite(target[i]),"Invalid soldier camera offset");
        float difference=target[i]-current[i];float increment=difference*.5f;current[i]+=increment;
    }
    return current;
}
}
