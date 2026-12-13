// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_tracked_drive.hpp"
#include "ai_vehicle_mobile.hpp"
#include "ai_vehicle_control.hpp"
#include "ai_steering.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF

namespace bf {
namespace {
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
float sign(float x){return x>0.f?1.f:(x<0.f?-1.f:0.f);}
}
void originalAiTrackedSteering(const M4& world,V3 velocity,V3 angular,float minimumX,float maximumX,
        const AiControlProperty& controls,float maxSpeed,AiBoatActionDecision decision,bool emergency,
        const std::function<V3(float,float)>& normal,const std::function<V3()>& stoppedNormal,AiPlayerInput& input){
    const float speed=float(std::sqrt(double(std::fma(float(velocity.x),float(velocity.x),float(velocity.z*velocity.z)))));
    const float angle=decision.speedSign!=0&&decision.referenceSign!=decision.speedSign?decision.steeringAngle:-decision.steeringAngle;
    auto write=[&](size_t binding,float value){
        const auto id=controls.controls[binding];
        if(input.admits(id))input.values[id]=value;
    };
    // The original compares radians against 60 degrees for an emergency Direct
    // statement and 30 for a normal Direct or Finding statement.
    const float absolute=std::fabs(angle);
    if(decision.speedSign==0||absolute>(emergency?60.f:30.f)*.01745329238474369f){
        write(1,-sign(angle));
        write(0,speed>2.f?0.f:decision.speedSign==0?1.f:decision.speedSign);
        return;
    }
    const auto origin=world.columns[3].xyz,right=world.columns[0].xyz;
    float roughness=0;
    for(float width:{minimumX,maximumX}){
        const float x=origin.x+right.x*width,z=origin.z+right.z*width;
        auto previous=normal(x,z);
        float greatest=0;
        // Each outer probe starts at one side of the Physical bounding box.
        // f27 starts at zero and increases by the stored float 0.05.
        const float inv=speed==0?0:1.f/speed;
        const float endX=x+(velocity.x*inv)*20.f,endZ=z+(velocity.z*inv)*20.f;
        for(float t=0;t<=1.f;t+=.05f){
            // A stationary hull produces 0/0 in the PPC velocity normalization.
            // Its terrain conversion and triangle choice select one fixed facet.
            const auto next=speed==0?stoppedNormal():
                normal(std::fma(x,1.f-t,endX*t),std::fma(z,1.f-t,endZ*t));
            const float degrees=57.2957763671875f*float(std::acos(double(std::clamp(dot(previous,next),0.f,1.f))));
            greatest=std::max(greatest,degrees);
            previous=next;
        }
        roughness+=greatest;
    }
    const float correction=std::clamp(dot(world.columns[1].xyz,angular)/std::fma(30.f,absolute,1.f),-10.f,10.f);
    const float turn=std::clamp(-angle-correction,-1.f,1.f);
    const float factor=originalAiSCurve(controls.scalars.at("maxspeedbumpinessfalloff")*roughness);
    const float cap=std::max(2.f,20.f*(1.f-factor))/std::fma(10.f,std::fabs(dot(world.columns[2].xyz,angular)),1.f);
    const float difference=std::min(maxSpeed,cap)*decision.speedSign-speed;
    const float brake=std::clamp(speed/std::fma(30.f,std::fabs(difference),1.f),-10.f,10.f);
    write(1,turn);
    write(0,std::clamp(2.f*(difference-brake),-1.f,1.f));
}
bool originalAiFullTrackedCommand(const AiLiveInformation& info,const AiObjectMobile& mobile,const AiObjectPhysical& physical,
        const AiVehicleControl& control,const AiPathfindingSetup& navigation,const AiBoatObstacles& obstacles,
        std::array<float,2> direction,unsigned& status,AiBoatSpeedHistory& history,AiPlayerInput& input,bool emergency,
        const std::function<V3(float,float)>& normal,const std::function<V3()>& stoppedNormal){
    const auto decision=originalAiVehicleActionDecision(info,mobile,physical,navigation,obstacles,direction,status);
    if(!decision)return false;
    const auto h=info.handle;
    const auto box=physical.localBounds(h);
    originalAiTrackedSteering(info.transformation(),mobile.speed(h),mobile.rotationalSpeed(h),box.minimum.x,box.maximum.x,
        control.property(h),mobile.property(h).maxSpeed,*decision,emergency,normal,stoppedNormal,input);
    const auto facing=info.transformation().columns[2].xyz;
    const float length2=std::fma(float(facing.x),float(facing.x),float(facing.z*facing.z));
    constexpr float epsilon=std::numeric_limits<float>::epsilon();
    float inverse=1;
    if(std::fabs(length2-1.f)>=epsilon)inverse=length2<epsilon*epsilon?0.f:1.f/float(std::sqrt(double(length2)));
    history.previousFacing={facing.x*inverse,facing.z*inverse};history.previousSpeed=mobile.speedMagnitude(h);
    return true;
}
}
