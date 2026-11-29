// SPDX-License-Identifier: GPL-3.0-or-later
#include "ship_vehicle_engine.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float scalar(const VehicleNode& n,const char* key,float fallback){return n.properties.count(key)?n.scalar(key):fallback;}
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
CarEngineSettings settings(const VehicleNode& n) {
    demand(n.type=="engine","Expected original water propeller engine");
    const auto type=canonical(n.properties.at("setenginetype"));
    demand(type=="c_etship"||type=="c_ettorpedo","Expected original ship/torpedo engine");
    demand(n.parent>=0,"Ship engine requires its original parent");
    return CarEngineSettings::fromTemplate(n);
}
}
ShipVehicleEngine::ShipVehicleEngine(const VehicleNode& n):state(settings(n)),noEffectAtSpeed(scalar(n,"setnopropellereffectatspeed",100)) {
    state.configure(n);
    demand(std::isfinite(noEffectAtSpeed)&&noEffectAtSpeed>0,"Invalid original ship propeller slip denominator");
    // Engine ctor0x4116c checks flags&16 and sends message4 while its physics
    // component is still absent. It starts running without an enter push.
    autonomous=canonical(n.properties.at("setenginetype"))=="c_ettorpedo";
    state.running=autonomous;state.feedbackType=autonomous?25:9;
}
void ShipVehicleEngine::update(float dt) {
    state.updateControls(dt);
}
PassiveVehicleForce ShipVehicleEngine::physics(M4 world,V3 velocity,float water,float airZero) {
    PassiveVehicleForce out;out.point=world.columns[3].xyz;
    out.wake=std::fabs(state.rpm)>=.05000000074505806f;
    // 0x4d1cc..0x4d218: strict immersion, DOUBLE .02 threshold, literal +1
    // even for reverse RPM. This path does not calculate force or feedback.
    if(!(out.point.y<water)&&double(std::fabs(state.rpm))>.02){state.rpm=1;return out;}
    demand(std::isfinite(airZero)&&airZero>0,"Invalid original ship air density height");
    auto forward=world.columns[2].xyz;
    float density=1.f-std::clamp(out.point.y/airZero,0.f,1.f);
    float slip=state.rpm-(density*dot(velocity,forward))/noEffectAtSpeed;
    float signedSquare=slip*std::fabs(slip);
    // 0x4d35c fmadd uses double .1, then frsp; a float FMA is different.
    float magnitude=float(std::fma(.1,double(std::fabs(state.rpm)),double(signedSquare)));
    V3 request=forward*magnitude;
    float feedback=dot(request,forward);feedback*=state.currentRatio();feedback/=state.currentTorque();
    float sum=std::fma(state.feedback,state.feedbackCount,feedback);
    state.feedback=(.9900000095367432f*sum)/(state.feedbackCount+1.f);state.feedbackCount+=1.f;
    float force=magnitude*state.currentRatio();out.acceleration=forward*force;out.apply=true;return out;
}
}
