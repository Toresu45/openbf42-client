// SPDX-License-Identifier: GPL-3.0-or-later
#include "passive_vehicle_forces.hpp"
#include "collision_transform.hpp"
#include "vehicle_turret.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float scalar(const VehicleNode& n,const char* key,float fallback) {
    return n.properties.count(key)?n.scalar(key):fallback;
}
V3 vector(const VehicleNode& n,const char* key,V3 fallback) {
    return n.properties.count(key)?n.vector(key):fallback;
}
float originalDot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float originalLength(V3 a){return float(std::sqrt(double(originalDot(a,a))));}
M4 rotatePitch(float degrees) {
    // setRotateXDeg<float>, 0x807060: degrees converted in single precision,
    // then clamped radians and double libm calls, rounded back to float.
    float angle=std::clamp(degrees*.01745329238474369f,-1000.f,1000.f);
    float s=float(std::sin(double(angle))),c=float(std::cos(double(angle)));
    M4 m=matrix_identity_float4x4;m.columns[1].y=c;m.columns[1].z=s;
    m.columns[2].y=-s;m.columns[2].z=c;return m;
}
M4 wingBasis(float angle,M4 authored,M4 parent) {
    return originalMatrixMultiply(originalMatrixMultiply(rotatePitch(angle),authored),parent);
}
float density(float y,float zeroAt) {
    demand(zeroAt>0&&std::isfinite(zeroAt),"Invalid original air density height");
    return 1.f-std::clamp(y/zeroAt,0.f,1.f);
}
float armorFraction(float numerator,float denominator,float minimum) {
    // An inactive object returns radius zero. PPC ble/bge here test !GT/!LT,
    // respectively, so infinities clamp and an unordered 0/0 survives.
    float fraction=numerator/denominator;
    if(fraction>1.f)return 1.f;
    if(fraction<minimum)return minimum;
    return fraction;
}
}
float originalWingLift(V3 velocity,V3 normal,float liftScale) {
    // calculateLift 0x4e86c..0x4ea6c. Keep the stall boundary and the separate
    // linear normal component; removing lift above 45 degrees entirely is wrong.
    float speed=originalLength(velocity);if(speed==0)return 0;
    V3 direction=velocity*(1.f/speed);float normalSpeed=originalDot(direction,normal),shape=0;
    if(normalSpeed!=0) {
        float angle=float(std::asin(double(std::clamp(normalSpeed,-1.f,1.f))));
        angle*=57.2957763671875f;
        if(std::fabs(angle)<45.f) {
            float numerator=angle*(angle>=0?45.f-angle:45.f+angle);
            shape=float(double(numerator)/506.25);
        }
    }
    shape*=.75f;
    float coefficient=float(std::fma(.25,double(normalSpeed),double(shape)));
    float result=coefficient*speed;result*=speed;result*=liftScale;
    return .0024999999441206455f*result;
}
PassiveVehicleWing PassiveVehicleWing::load(const VehicleNode& n) {
    demand(n.type=="wing","Expected original Wing node");PassiveVehicleWing s;
    s.wingLift=scalar(n,"setwinglift",1);s.flapLift=scalar(n,"setflaplift",.1f);
    s.authoredWingLift=s.wingLift;s.authoredFlapLift=s.flapLift;
    s.pitchOffset=scalar(n,"setpitchoffset",0);s.positionOffset=vector(n,"setpositionoffset",V3{0,0,0});
    s.regulated=n.properties.count("setregulatetolift");s.regulateToLift=scalar(n,"setregulatetolift",4.909999847412109f);
    s.wingToRegulatorRatio=scalar(n,"setwingtoregulatorratio",1);
    s.automaticReset=scalar(n,"setautomaticreset",0)!=0;
    s.rememberExcessInput=scalar(n,"rememberexcessinput",scalar(n,"setrememberexcessinput",0))!=0;
    s.pitch=RateVehicleAxis::fromTemplate(n,1);
    // Wing retains its own accumulator; the shared axis receives its already
    // sampled result exactly once below.
    s.pitch.rememberExcessInput=false;
    demand(s.wingLift+s.flapLift!=0,"Original wing has zero combined lift");
    return s;
}
void PassiveVehicleWing::critical(V3 own,V3 root,float radius,V3 lastHitPlace) {
    // Wing::handleMessage 0x51988..0x51a4c, guarded by Armor::isSendingMessage.
    float factor=armorFraction((own.x-root.x)+radius,2.f*radius,.1f);
    if(lastHitPlace.x<0)factor=1.f-factor;
    wingLift=authoredWingLift*factor;flapLift=authoredFlapLift*factor;
}
void PassiveVehicleWing::restoreLift(){wingLift=authoredWingLift;flapLift=authoredFlapLift;}
M4 PassiveVehicleWing::inputUpdate(M4 parent,M4 authored,float seconds,float playerInput) {
    float input=regulated?regulatorInput:playerInput;
    // calculateAndClipAngle runs unconditionally for pitch, unlike ordinary
    // RotationalBundle's maxSpeed dispatch gate. Tail wings use remembered
    // excess input; with no player it remains zero, but retain the real branch.
    if(pitch.acceleration!=0||pitch.constantRotation!=0) {
        input=originalVehicleAxisInput(input,rememberExcessInput,excessInput);
        if(automaticReset)pitch.updateResetting(input,seconds);
        else pitch.update(input,seconds);
    }
    float effective=(flapLift*pitch.angle)/(wingLift+flapLift)-pitchOffset;
    forceBasis=wingBasis(effective,authored,parent);forceBasis.columns[3].xyz=V3{0,0,0};
    return originalMatrixMultiply(rotatePitch(pitch.angle),authored);
}
PassiveVehicleForce PassiveVehicleWing::physics(M4 root,M4 parent,M4 authored,V3 relativePosition,
    V3 rootVelocity,V3 rootAngularVelocity,float gravity,float waterLevel,V3 wind,float airZero) {
    // 0x4eb9c..0x4ec5c: intentionally top-fix ROOT rotation plus immediate
    // parent translation, rather than a generic node-world transform.
    PassiveVehicleForce out;out.point=originalTransformDirection(root,relativePosition+positionOffset)+parent.columns[3].xyz;
    V3 velocity=rootTangentSpeed(out.point,root.columns[3].xyz,rootVelocity,rootAngularVelocity);
    bool underwater=out.point.y<waterLevel;if(!underwater)velocity-=wind;
    float scale=((wingLift+flapLift)*gravity)/-9.819999694824219f;
    float lift=originalWingLift(velocity,forceBasis.columns[1].xyz,scale);
    float force=underwater?lift*10.f:lift*density(out.point.y,airZero);
    force=std::clamp(force,-200.f,200.f);
    out.acceleration=originalTransformDirection(forceBasis,V3{0,-force,0});out.apply=true;
    if(regulated) {
        V3 aligned=root.columns[2].xyz*originalLength(velocity);
        float blended=originalWingLift(aligned,forceBasis.columns[1].xyz,scale);
        auto neutral=wingBasis(-pitchOffset,authored,parent);
        float neutralLift=originalWingLift(aligned,neutral.columns[1].xyz,scale);
        blended=std::fma(wingToRegulatorRatio,neutralLift,blended);
        float next=(-(blended+regulateToLift)*gravity)/-9.819999694824219f;
        regulatorInput=std::clamp(next,-1.f,1.f);
    }
    return out;
}
PassiveVehicleFloater PassiveVehicleFloater::load(const VehicleNode& n) {
    demand(n.type=="floatingbundle","Expected original FloatingBundle node");PassiveVehicleFloater s;
    s.hullHeight=scalar(n,"sethullheight",1);s.maxLift=scalar(n,"setfloatmaxlift",10);
    s.minLift=scalar(n,"setfloatminlift",10);
    // The retail script writer emits setSinkingSpeedMod, but the reader has
    // no such method. Maps retain the constructor's sinking multiplier.
    s.pitch=RateVehicleAxis::fromTemplate(n,1);
    s.automaticReset=scalar(n,"setautomaticreset",0)!=0;
    if(auto binding=n.properties.find("setinputtopitch");binding!=n.properties.end())s.pitchBinding=binding->second;
    if(s.pitch.maxSpeed>0)VehicleTurretInput{}.value(s.pitchBinding);
    demand(s.hullHeight>0,"Invalid original floating hull height");return s;
}
void PassiveVehicleFloater::input(const VehicleTurretInput& input,bool critical) {
    // FloatingBundle vtable +0x90 inherits RotationalBundle::handlePlayerInput
    // 0x192dc4, including the double .2 critical multiplier and float rounding.
    if(pitch.maxSpeed<=0)return;
    const float value=input.value(pitchBinding);demand(std::isfinite(value),"Invalid floating input");
    sampledPitch=critical?float(.2*double(value)):value;
}
void PassiveVehicleFloater::normalUpdate(float seconds,bool parented) {
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid floating normal interval");
    // 0x42110..0x42148: unlike the base RotationalBundle, the dispatch gate
    // is STRICTLY positive pitch maxSpeed. No flag4 gate or pose publication.
    // This override also retains its sampled input across control messages.
    if(parented&&pitch.maxSpeed>0){
        if(automaticReset)pitch.updateResetting(sampledPitch,seconds);
        else pitch.update(sampledPitch,seconds);
        waterHeightControl=-pitch.angle;
    }
}
void PassiveVehicleFloater::startSinking(V3 root,V3 own,float radius) {
    float diagonal=(own.x-root.x)+(own.z-root.z);
    float fraction=armorFraction(std::fma(2.f,radius,diagonal),4.f*radius,0.f);
    sinkingStep=(.05000000074505806f*(.10000000149011612f+fraction))*sinkingSpeedModifier;
}
PassiveVehicleForce PassiveVehicleFloater::physics(V3 own,float water,int sleepiness,
    const std::function<std::optional<GeometryBounds>()>& parentGeometry,float drag,float mass,float verticalSpeed,float gravity) {
    PassiveVehicleForce out;out.point=own;
    out.wake=waterHeightControl!=0||sinkingStep!=0;
    if(sinkingStep!=0)sinkingOffset+=sinkingStep;
    if(sleepiness<=0&&!out.wake)return out;
    // PhysicsFloatingBundle 0x4d8e8..0x4d9b8. The blend is a depth in metres,
    // clamped before the normalized immersion gets its separate -1 clamp.
    float normalized=(sinkingOffset+((own.y-hullHeight)-water))/hullHeight;
    float blend=std::clamp(std::fma(-normalized,hullHeight,waterHeightControl),0.f,1.f);
    if(normalized>=0)return out;normalized=std::max(normalized,-1.f);
    float lift=std::fma(blend,maxLift,(1.f-blend)*minLift);lift*=-normalized;
    lift*=gravity;lift/= -9.819999694824219f;
    const auto bounds=parentGeometry();
    if(!bounds)return out; // 0x4db4c: diagnostic, no parent force.
    demand(mass>0,"Invalid original floating parent mass");
    float factor=std::fma(25.f,normalized,1.f-normalized);factor*=100.f;
    float area=(bounds->maximum.x-bounds->minimum.x)*(bounds->maximum.z-bounds->minimum.z);
    float dragAcceleration=(area*factor)*drag;dragAcceleration/=mass;dragAcceleration*=verticalSpeed;
    out.acceleration={0,dragAcceleration+lift,0};out.apply=true;return out;
}
PassivePropeller PassivePropeller::load(const VehicleNode& n) {
    demand(n.type=="engine","Expected original Engine node");
    auto it=n.properties.find("setenginetype");demand(it!=n.properties.end(),"Missing original propeller engine type");
    auto type=canonical(it->second);demand(type=="c_etplane"||type=="c_etship","Expected original plane or ship propeller");
    PassivePropeller s;s.waterPropeller=type=="c_etship";
    s.noEffectAtSpeed=scalar(n,"setnopropellereffectatspeed",100);s.differential=scalar(n,"setdifferential",10);
    s.gears=CarEngineSettings::gearCount(n);
    demand(s.noEffectAtSpeed>0,"Invalid propeller no-effect speed");
    for(const auto& [key,value]:n.properties)if(key.find("ratiocurve")!=std::string::npos)
        throw std::runtime_error("Unresolved original propeller ratio override");
    return s;
}
PassiveVehicleForce PassivePropeller::physics(M4 world,V3 rootVelocity,float water,float airZero) const {
    PassiveVehicleForce out;out.point=world.columns[3].xyz;
    if(!waterPropeller&&out.point.y<water)return out;
    auto forward=world.columns[2].xyz;
    float slip=-(density(out.point.y,airZero)*originalDot(rootVelocity,forward)/noEffectAtSpeed);
    float magnitude=slip*std::fabs(slip);
    const auto curve=CarEngine::ratioCurve();float index=(1.f/float(gears))*100.f;
    unsigned i=unsigned(index);float fraction=index-float(i);
    float denominator=std::fma(1.f-fraction,curve[i],fraction*(i<100?curve[i+1]:0));
    magnitude*=(3.5f*differential)/denominator;
    out.acceleration=forward*magnitude;out.apply=true;return out;
}
}
