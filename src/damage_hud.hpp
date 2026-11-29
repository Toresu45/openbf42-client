// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
namespace bf {
struct DamageHudEvent {unsigned direction=0;float alpha=0;};
inline void bindDamageHudEvent(std::map<std::string,float>& numbers,const DamageHudEvent& hit){
    numbers["HitFromDir/HitFromDir"]=float(hit.direction);
    numbers["HitFromDir/HitFromDirAlpha"]=hit.alpha;
}
// GameServer::_giveDamage0x3f1c60..c90 and0x3f2420..26ac. The point is
// the original world damage position, including desertion's literal origin.
inline DamageHudEvent originalDamageHudEvent(M4 object,V3 point,float amount,float maximum){
    auto dot=[](V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));};
    V3 direction=point-object.columns[3].xyz;
    const float length=float(std::sqrt(double(dot(direction,direction))));
    if(length<std::numeric_limits<float>::epsilon())direction={0,0,1};
    else direction*=1.f/length;
    const float forward=dot(direction,object.columns[2].xyz),right=dot(direction,object.columns[0].xyz);
    unsigned sector=0;
    if(double(forward)<=.9238){
        if(double(forward)>.3826)sector=right<0?7:1;
        else if(double(forward)>-.3826)sector=right<0?6:2;
        else if(double(forward)>-.9238)sector=right<0?5:3;
        else sector=4;
    }
    return {sector+1,std::clamp(amount/maximum,0.f,.75f)};
}
}
