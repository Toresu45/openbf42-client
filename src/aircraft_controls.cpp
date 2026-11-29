// SPDX-License-Identifier: GPL-3.0-or-later
#include "aircraft_controls.hpp"
#include "collision_transform.hpp"
#include "soldier_look.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float scalar(const VehicleNode& n,const char* key,float fallback){return n.properties.count(key)?n.scalar(key):fallback;}
V3 vector(const VehicleNode& n,const char* key,V3 fallback){return n.properties.count(key)?n.vector(key):fallback;}
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
CarEngineSettings engineSettings(const VehicleNode& n) {
    const auto type=canonical(n.properties.at("setenginetype"));
    demand(n.type=="engine"&&(type=="c_etplane"||type=="c_etrocket"),"Expected original air propeller engine");
    return CarEngineSettings::fromTemplate(n);
}
}
AircraftEngine::AircraftEngine(const VehicleNode& n):state(engineSettings(n)),noEffectAtSpeed(scalar(n,"setnopropellereffectatspeed",100)) {
    state.configure(n);
    demand(noEffectAtSpeed>0,"Invalid original propeller slip denominator");
    autonomous=canonical(n.properties.at("setenginetype"))=="c_etrocket";
    state.running=autonomous;state.feedbackType=autonomous?17:1;
}
void AircraftEngine::input(const VehicleTurretInput& controls,bool occupied,bool disabled,float seconds) {
    state.setOccupied(occupied,disabled);
    state.sampleInput(controls);
    state.updateControls(seconds);
}
void AircraftEngine::updateAutonomous(float seconds) {
    demand(autonomous,"Expected autonomous rocket engine");
    state.updateControls(seconds);
}
PassiveVehicleForce AircraftEngine::physics(M4 world,V3 velocity,float water,float airZero) {
    PassiveVehicleForce out;out.point=world.columns[3].xyz;
    out.wake=std::fabs(state.rpm)>=.05000000074505806f;
    // 0x4d198..0x4d1c8: submerging a plane propeller clears RPM and force.
    if(out.point.y<water){state.rpm=0;return out;}
    demand(airZero>0,"Invalid original air density height");
    auto forward=world.columns[2].xyz;float density=1.f-std::clamp(out.point.y/airZero,0.f,1.f);
    float slip=state.rpm-(density*dot(velocity,forward))/noEffectAtSpeed;
    float signedSquare=slip*std::fabs(slip);
    // PPC fmadd is double, then frsp; using an fma with float 0.1 is different.
    float magnitude=float(std::fma(.1,double(std::fabs(state.rpm)),double(signedSquare)));
    V3 request=forward*magnitude;
    float feedback=dot(request,forward);feedback*=state.currentRatio();feedback/=state.currentTorque();
    float sum=std::fma(state.feedback,state.feedbackCount,feedback);
    state.feedback=(.9900000095367432f*sum)/(state.feedbackCount+1.f);state.feedbackCount+=1.f;
    float force=magnitude*state.currentRatio();out.acceleration=forward*force;out.apply=true;return out;
}
float AircraftInput::value(const std::string& binding) const {
    auto key=canonical(binding);if(key=="c_pithrottle")return throttle;if(key=="c_piyaw")return yaw;
    if(key=="c_pipitch")return pitch;if(key=="c_piroll")return roll;
    if(key=="c_pinone"||key.empty())return 0;
    throw std::runtime_error("Unrecovered aircraft control binding: "+binding);
}
AircraftControlSample sampleAircraftControls(const AircraftControlKeys& keys,float dx,float dy,float dt,float sensitivity,bool invert) {
    // Original default button rise/fall=.001s; at the established 30Hz sample
    // rate this reaches the key target in one sample. Preserve positive priority.
    demand(dt==1.f/30,"Aircraft key helper requires original fixed 30 Hz input interval");
    auto axis=[](bool positive,bool negative){return positive?1.f:(negative?-1.f:0.f);};
    float mouseX=soldierMouseAxis(dx,dt,sensitivity,false),mouseY=soldierMouseAxis(dy,dt,sensitivity,invert);
    auto combine=[](float primary,float alternate){return std::fabs(primary)<std::fabs(alternate)?alternate:primary;};
    AircraftControlSample out;out.freeLook=keys.freeLook;out.flight.throttle=axis(keys.forward,keys.back);
    // BFPlayer::handleInput0x547e2c zeros all three flight rotation channels for
    // Shift/free look; the camera receives both original mouse channels instead.
    if(keys.freeLook){out.lookX=mouseX;out.lookY=mouseY;}
    else {out.flight.yaw=axis(keys.right,keys.left);out.flight.pitch=combine(mouseY,axis(keys.arrowUp,keys.arrowDown));
        out.flight.roll=combine(mouseX,axis(keys.arrowRight,keys.arrowLeft));}
    return out;
}
AircraftRotation AircraftRotation::load(const VehicleNode& n) {
    AircraftRotation out;out.authored=n.relative;out.pivot=vector(n,"setpivotposition",V3{0,0,0});out.automaticReset=scalar(n,"setautomaticreset",0)!=0;
    out.lesserYawAtSpeed=originalLesserYawAtSpeed(n);
    for(unsigned i=0;i<3;++i)out.axes[i]=RateVehicleAxis::fromTemplate(n,i);return out;
}
M4 AircraftRotation::update(V3 input,float seconds,std::optional<V3> rootVelocity) {
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid aircraft rotation interval");
    if(firstUpdate)publish();
    if(std::any_of(axes.begin(),axes.end(),[](const auto& a){return a.maxSpeed!=0;}))
        applyOriginalLesserYaw(axes[0].angle,lesserYawAtSpeed,rootVelocity);
    const auto before=angles();
    allClipped=true;
    for(unsigned i=0;i<3;++i){
        auto& axis=axes[i];
        if(axis.maxSpeed==0||(axis.acceleration==0&&axis.constantRotation==0))continue;
        const float unclipped=automaticReset?axis.updateResetting(input[i],seconds):axis.update(input[i],seconds);
        if((axis.minimum==0&&axis.maximum==0)||(unclipped>=axis.minimum&&unclipped<=axis.maximum))allClipped=false;
    }
    const bool rotated=simd::any(before!=angles());changed=firstUpdate||rotated;firstUpdate=false;
    if(rotated)publish();return published;
}
void AircraftRotation::publish(){
    published=originalMatrixMultiply(originalMatrixMultiply(placementTransform(pivot,V3{0,0,0}),
        placementTransform(V3{0,0,0},angles())),authored);
}
AircraftLandingGear AircraftLandingGear::load(const VehicleNode& n) {
    demand(n.type=="landinggear","Expected original LandingGear");AircraftLandingGear out;out.rotation=AircraftRotation::load(n);
    out.downHeight=scalar(n,"setgeardownheight",out.downHeight);out.upHeight=scalar(n,"setgearupheight",out.upHeight);
    out.downRPM=scalar(n,"setgeardownengineinput",out.downRPM);out.upRPM=scalar(n,"setgearupengineinput",out.upRPM);return out;
}
M4 AircraftLandingGear::update(float height,float rpm,float seconds,std::optional<V3> rootVelocity,std::optional<bool> manualRetract) {
    // 0x42964..0x429a8 are two ordered independent conditions, not else-if.
    if(height<downHeight&&rpm<=downRPM)retract=false;
    if(height>upHeight&&rpm>=upRPM)retract=true;
    if(manualRetract)retract=*manualRetract;
    float input=retract?1.f:-1.f;return rotation.update(V3{input,input,input},seconds,rootVelocity);
}
}
