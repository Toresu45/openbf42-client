// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_firing_state.hpp"
#include "ai_bot_sensing.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
constexpr float epsilon=0x1p-23f,epsilonSquared=0x1p-46f;
float square3(V3 p){return std::fma(p.z,p.z,std::fma(p.x,p.x,p.y*p.y));}
simd::float2 normalize2(simd::float2 p){
    const float square=std::fma(p.x,p.x,p.y*p.y);
    if(!(std::fabs(square-1.f)<epsilon)){
        // Raw bge admits ordered equality, not unordered.
        if(std::fabs(square)>=epsilonSquared)p*=1.f/float(std::sqrt(double(square)));
        else p={0,0};
    }return p;
}
V3 normalize3(V3 p){
    const float square=square3(p);
    if(!(std::fabs(square-1.f)<epsilon)){
        if(std::fabs(square)>=epsilon)p*=1.f/float(std::sqrt(double(square)));
        else p={0,0,0};
    }return p;
}
}
AiBotFireCorrection::AiBotFireCorrection(AiBotProjectileMemory& memory):projectile(memory){
    // BotMain ctor6f8c1c..6f8c6c, including zero Vec3 constructors8153c4.
    projectile.field05=true;projectile.field50=false;projectile.projectile.before={};
    projectile.projectile.after={};projectile.projectile.target={};
}
void originalAiRemoveTrackedBotProjectile(AiBotTrackedProjectile& tracked){tracked.active=false;tracked.passed=false;}
void originalAiSetFiringTarget(AiBotFiringState& state,AiBotFireCorrection& data,uint32_t target,const AiBotFiringServices& services){
    if(state.target==target)return;
    demand(services.time&&services.resolveObject&&services.removeTrackedProjectile,"Firing target lacks original timer/generation/projectile services");
    state.target=target;state.targetTime=float(services.time());
    data.projectile.field05=true;data.field04=true;data.firing=true;data.field48=-1.f;
    data.correction={0,0,0};data.targetObject=services.resolveObject(target);
    data.projectile.field50=false;services.removeTrackedProjectile();
}
const V3& originalAiEventFiring(AiBotFiringState& state,AiBotFireCorrection& data,bool& track,uint32_t projectileId,V3 position,const std::function<double()>& time){
    demand(bool(time),"Original firing event requires AI timer");state.lastFireTime=float(time());
    track=data.projectile.field05&&!data.projectile.field50;
    if(track){data.projectile.field05=false;data.projectileId=projectileId;data.firing=true;data.field48=-1.f;data.firePosition=position;}
    else data.firing=false;
    return data.predicted;
}
void originalAiShotContact(AiBotFireCorrection& data,AiBotProjectileSlots& slots,unsigned bot,uint32_t id,
    ObjectNode* hit,V3 point,bool objectHit,const std::function<double()>& time){
    // event_shotHit 6ffa9c compares the hit object before checking the projectile ID.
    if(objectHit&&hit&&data.targetObject&&*data.targetObject==hit){
        data.field04=true;data.projectile.field05=true;data.projectile.field50=false;return;
    }
    if(data.projectileId!=id)return;
    // event_shotMissed 6ffafc copies the retained slot even when it has not passed.
    const auto& shot=slots.slot(bot);
    auto pointArray=[](V3 v){return std::array<float,3>{v.x,v.y,v.z};};
    data.lastMiss=point;data.field48=float(time());data.field04=false;
    data.projectile.projectile={pointArray(shot.before),pointArray(shot.after),pointArray(shot.target),slots.maximumHeight(bot)};
    data.projectile.field05=true;data.projectile.field50=true;data.projectile.field51=slots.passedPoint(bot);
    slots.remove(bot);
}
void originalAiShotTimeout(AiBotFireCorrection& data,AiBotProjectileSlots& slots,unsigned bot,uint32_t id){
    if(data.projectileId==id)slots.remove(bot);
}
V3 originalAiCorrectAim(AiBotFireCorrection& data,float lastFireTime,const std::function<double()>& time){
    auto& memory=data.projectile;
    if(!memory.field50){
        demand(bool(time),"Aim correction requires actual AI timer");
        const float elapsed=float(time()-double(lastFireTime));
        // Original ble skips the decay; unordered therefore takes decay.
        if(!(elapsed<=10.f))data.correction*=0.99f;
        return data.correction;
    }
    const auto& shot=memory.projectile;
    const V3 target{shot.target[0],shot.target[1],shot.target[2]};
    if(!memory.field51){
        const float x=shot.before[0]-target.x,z=shot.before[2]-target.z;
        const float distance=float(std::sqrt(double(x*x+z*z)));
        data.correction.y=std::fma(.1f,distance,data.correction.y);
    }else{
        const V3 after=V3{shot.after[0],shot.after[1],shot.after[2]}-data.firePosition;
        const V3 intended=target-data.firePosition;
        const auto planar=normalize2(simd::float2{intended.x,intended.z});
        const float sine=std::fma(planar.x,after.z,-(planar.y*after.x));
        const float cosine=std::fma(planar.x,after.x,planar.y*after.z);
        const auto rotation=normalize2(simd::float2{cosine,sine});
        const float targetLength=float(std::sqrt(double(square3(intended))));
        const float scale=(1.f/std::fma(rotation.x,1.f,rotation.y*0.f))*targetLength;
        const V3 scaled=normalize3(after)*scale;
        const V3 projected=scaled+data.firePosition;
        const V3 error=target-projected;
        data.correction+=error*.8f;
    }
    memory.field50=false;return data.correction;
}
void originalAiRecordAim(AiBotFireCorrection& data,V3 direction,std::optional<V3> predicted){
    demand(data.firing.has_value(),"Unwritten original FireCorrectionData firing byte");
    if(!*data.firing)return;
    data.direction=direction;
    // Direct fallback has a valid direction but the solver wrote no impact point.
    // Leave this bot's retained prediction alone until the next successful solve.
    if(predicted)data.predicted=*predicted;
}
void originalAiInitializeFireObservation(AiSpottedObject& record){
    if(!record.field28){record.field30=0;record.notificationCount=0;record.field28=true;}
}
}
