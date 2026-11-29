// SPDX-License-Identifier: GPL-3.0-or-later
#include "submarine_systems.hpp"
#include "collision_transform.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float originalDot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
}
SubmarineSettings SubmarineSettings::load(const VehicleNode& node){
    SubmarineSettings out;
    for(const auto* key:{"subpos","setsubpos"})if(node.properties.count(key))out.position=node.scalar(key)!=0;
    if(auto value=node.properties.find("submarinedata");value!=node.properties.end()){
        std::istringstream input(value->second);std::string extra;
        demand(bool(input>>out.oxygenUsage>>out.oxygenFill>>out.oxygenDamage>>out.periscopeMinimum
            >>out.periscopeMaximum>>out.maximumDepth>>out.depthDamage)&&!(input>>extra),"Invalid original submarineData tuple");
        for(float v:{out.oxygenUsage,out.oxygenFill,out.oxygenDamage,out.periscopeMinimum,
                out.periscopeMaximum,out.maximumDepth,out.depthDamage})
            demand(std::isfinite(v),"Nonfinite original submarineData value");
    }
    if(node.properties.count("setsubmarinehuddepthmodifier"))out.hudDepthModifier=node.scalar("setsubmarinehuddepthmodifier");
    if(node.properties.count("setsubmarinehuddirmodifier"))out.hudDirectionModifier=node.scalar("setsubmarinehuddirmodifier");
    return out;
}
void VehicleSubmarine::frame(float seconds,bool parented,std::optional<float> physicsDepth,bool server,
        const std::function<void(float)>& hullDamage,const std::function<void(float)>& attachedSoldierDamage,
        const std::function<void(float)>& beforeDepth){
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid submarine frame interval");
    if(parented)return; // 0x1587a0..0x1587bc: before accumulating time.
    elapsed+=seconds;
    if(!(elapsed>=.5f))return;
    if(server&&beforeDepth)beforeDepth(elapsed);
    if(settings.maximumDepth>0&&physicsDepth){
        const float current=*physicsDepth;
        demand(std::isfinite(current),"Invalid original submarine physics depth");
        if(current>settings.maximumDepth&&server){
            demand(bool(hullDamage),"Submarine maximum depth needs GameServer damage");
            hullDamage(settings.depthDamage*elapsed);
        }
        if(current>settings.periscopeMaximum){
            oxygen=-std::fma(elapsed,settings.oxygenUsage,-oxygen); // fnmsubs, including signed zero.
            if(oxygen<0){
                oxygen=0;
                if(server){demand(bool(attachedSoldierDamage),"Submarine oxygen needs attached soldier damage");
                    attachedSoldierDamage(settings.oxygenDamage*elapsed);}
            }
        }else{
            oxygen=std::fma(elapsed,settings.oxygenFill,oxygen);
            if(oxygen>1)oxygen=1;
        }
    }
    elapsed=0; // No remainder or catch-up loop, 0x158ec0..0x158ec8.
}
bool SubmarineHud::update(const VehicleSubmarine& state,float current,float wanted,const M4& world,
        V3 view,float terrain,float water){
    const auto& settings=state.settings;
    const auto forward=world.columns[2].xyz,right=world.columns[0].xyz;
    const float horizontal=std::fma(forward.z,forward.z,std::fma(forward.x,forward.x,forward.y*0.f));
    float ratio=forward.y/horizontal;
    if(ratio>1)ratio=1;else if(ratio< -1)ratio=-1;
    diveAngle=float(std::asin(double(ratio)));
    directionAngle=-float(std::atan2(double(-originalDot(view,right)),double(originalDot(view,forward))));
    shown=true;waterDepth=water-terrain;seabedDepth=int(waterDepth);
    const float maximum=settings.maximumDepth==-1?float(seabedDepth):settings.maximumDepth;
    periscope=current<=settings.periscopeMaximum;
    bool leaveFullscreen=false;
    if(current>settings.periscopeMaximum){
        if(!showDepthHud)firstHiddenDepth=current;
        showDepthHud=true;
    }else if(showDepthHud&&firstHiddenDepth-current>.5f){showDepthHud=false;leaveFullscreen=true;}
    wantedDepth=float(std::min(double(wanted),.75*double(seabedDepth)));
    maximumDepth=(maximum>float(seabedDepth)?9999.f:maximum)-settings.hudDepthModifier;
    depth=current-settings.hudDepthModifier;if(depth<0)depth=0;
    directionAngle-=settings.hudDirectionModifier;
    oxygen=int(state.oxygen*100.f);
    return leaveFullscreen;
}
std::map<std::string,float> SubmarineHud::numbers()const{
    return {{"Submarine/ShowSubmarine",shown},{"Submarine/ShowPeriscope",periscope},
        {"Submarine/DiveAngle",diveAngle},{"Submarine/DirectionAngle",directionAngle},
        {"Submarine/Depth",depth},{"Submarine/MaxDepth",maximumDepth},{"Submarine/WaterDepth",waterDepth},
        {"Submarine/WantedDepth",wantedDepth},{"Submarine/MaximumDepth",float(seabedDepth)},
        {"Submarine/Oxygen",float(oxygen)},{"Submarine/ShowDepthHud",showDepthHud}};
}
}
