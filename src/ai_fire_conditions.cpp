// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_fire_conditions.hpp"
#include "ai_server_vehicle_positions.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"Missing original combat-condition provider");return f(std::forward<A>(a)...);
}
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
float length(V3 p){return float(std::sqrt(double(dot(p,p))));}
const AiLiveInformation* own(const AiAimServices& s){
    demand(s.information,"Combat condition requires actual Information manager");return s.information->lookup(call(s.currentHandle));
}
V3 position(const AiFireTargetInformation& info){
    demand(bool(info.real)!=bool(info.known),"Combat target requires one actual Real/Known generation");
    const auto p=info.real?info.real->position():info.known->position();return {p[0],p[1],p[2]};
}
const M4& transformation(const AiFireTargetInformation& info){
    demand(bool(info.real)!=bool(info.known),"Combat target requires one actual Real/Known generation");
    return info.real?info.real->transformation():info.known->transformation();
}
AiConditionPlayer player(const AiFireConditionServices& s){
    const auto p=call(s.player);demand(p.has_value(),"Native guard: missing original AIPlayer");return *p;
}
V3 localPoint(const M4& m,V3 p){V3 out;
    for(unsigned i=0;i<3;++i){const float y=m.columns[1][i]*p.y;
        const float xy=std::fma(float(m.columns[0][i]),float(p.x),y);
        const float xyz=std::fma(float(m.columns[2][i]),float(p.z),xy);out[i]=m.columns[3][i]+xyz;}
    return out;
}
simd::float4 transformPlane(simd::float4 plane,const M4& matrix){
    const V3 normal=originalTransformDirection(matrix,plane.xyz);
    const V3 point=originalTransformPoint(matrix,(-plane.xyz)*plane.w);
    return {normal.x,normal.y,normal.z,-dot(normal,point)};
}
std::array<simd::float4,6> localFrustum(uint32_t types,float far){
    const float angle=(types&0x00800000u)?0x1.921fb6p+0f:0x1.0c1524p+1f;
    const float half=.5f*angle,sine=float(std::sin(double(half))),cosine=float(std::cos(double(half)));
    return {{{-cosine,0,-sine,-0.f},{cosine,0,-sine,-0.f},
        {0,cosine,-sine,-0.f},{0,-cosine,-sine,-0.f},{0,0,-1,.01f},{0,0,1,-far}}};
}
float lookCosine(float angle){
    // Recovered clamp branches, including unordered input selecting zero.
    float a=0;if(a<=angle){a=0x1.921fb6p+1f;if(a>=angle)a=angle;}
    if(!(a<=1000.f))a=1000.f;else if(!(a>=-1000.f))a=-1000.f;
    return float(std::cos(double(a)));
}
AiPlanCondition positionLineOfFire(V3 target,bool flag,std::optional<int> pose,AiFireConditionServices s){
    (void)flag; // Constructor byte+15 is not read by original evaluate.
    return [target,pose,s=std::move(s)](AiPlanContext&){
        const auto* current=own(s.aim);if(!current)return false;
        V3 start;
        if(!pose){const auto p=player(s);start=call(p.cameraTransformation).columns[3].xyz;}
        else{
            // Retail asks the own AIObject for its authored pose-camera offset,
            // then transforms it with own Information. Control is only our
            // concrete owner/identity bridge; its current camera is not used.
            demand(s.aim.control&&s.aim.control->hasInformation(*current),
                "Fixed LineOfFire requires actual own Soldier pose-camera owner");
            const V3 relative=s.aim.control->poseCameraPosition(current->handle,*pose);
            start=localPoint(current->transformation(),relative);
        }
        demand(current->object,"Fixed LineOfFire lost own AI object's runtime root");
        const auto identity=call(s.objectAiIdentity,*current->object);
        demand(identity,"Fixed LineOfFire requires actual own AI identity");
        const std::vector<AiSightIdentity> excluded{identity};
        const bool coarse=call(s.lod)!=0;
        demand(s.sight,"Fixed LineOfFire requires actual Environment sight owner");
        return !s.sight->collideLine(start,target,excluded,coarse,.75f,true);
    };
}
}
AiPlanCondition originalAiLineOfFireCondition(uint32_t target,bool flag,AiFireConditionServices s){
    // +c starts true, +d stores flag; neither is read by this evaluate method.
    (void)flag;
    return [target,s=std::move(s)](AiPlanContext&){
        const auto* current=own(s.aim);const auto* other=call(s.aim.resolve,target);
        if(!current||!other)return false;
        const auto* spotted=call(s.aim.spotted,target);return spotted&&!spotted->lost;
    };
}
AiPlanCondition originalAiLineOfFireCondition(uint32_t target,bool flag,int pose,AiFireConditionServices s){
    (void)pose;return originalAiLineOfFireCondition(target,flag,std::move(s));
}
AiPlanCondition originalAiLineOfFireCondition(V3 target,bool flag,AiFireConditionServices s){
    return positionLineOfFire(target,flag,{},std::move(s));
}
AiPlanCondition originalAiLineOfFireCondition(V3 target,bool flag,int pose,AiFireConditionServices s){
    return positionLineOfFire(target,flag,pose,std::move(s));
}
AiPlanCondition originalAiInsideFrustumCondition(uint32_t target,int type,AiFireConditionServices s){
    struct State{bool initialize=true;std::array<simd::float4,6> local{};};
    auto state=std::make_shared<State>();
    return [target,type,s=std::move(s),state](AiPlanContext&){
        const auto* other=call(s.aim.resolve,target);if(!other)return false;
        const auto* current=own(s.aim);if(!current)return false;
        if(type!=0)return false; // Retail only implements TransformType0.
        if(state->initialize){
            state->initialize=false;
            try{const auto p=player(s);state->local=localFrustum(current->types,call(p.viewDistance));}
            catch(...){state->initialize=true;throw;} // Native failure must not cache invented planes.
        }
        const auto p=player(s);const M4 camera=call(p.cameraTransformation);
        std::array<simd::float4,6> planes;
        for(unsigned i=0;i<6;++i)planes[i]=transformPlane(state->local[i],camera);
        const V3 targetPosition=position(*other);const float radius=call(s.objectRadius,target);
        // First five branches use ordered <= (ble); the final mfcr sequence
        // returns !GT, which admits unordered only at that last comparison.
        for(unsigned i=0;i<5;++i)if(!(planes[i].w+dot(planes[i].xyz,targetPosition)<=radius))return false;
        return !(planes[5].w+dot(planes[5].xyz,targetPosition)>radius);
    };
}
AiPlanCondition originalAiLookDeviationCondition(std::shared_ptr<AiLookAtObjectPlan> look,
    float angle,bool horizontal,AiFireConditionServices s){
    demand(bool(look),"LookDeviation requires actual retained LookAtObject");const float limit=lookCosine(angle);
    return [look=std::move(look),horizontal,s=std::move(s),limit](AiPlanContext&){
        if(!own(s.aim))return false;
        // BAPALookAtObject::getLookDirection reads its retained bot, which can
        // differ from the bot evaluating this condition. Keep those providers.
        const auto& producer=look->services();const auto* target=call(producer.resolve,look->target);
        if(!target)return false;
        const auto* current=own(producer);demand(current,"Native guard: LookAtObject lost own generation");
        const V3 targetPosition=position(*target);const auto p=current->position();
        V3 direction=targetPosition-V3{p[0],p[1],p[2]};if(horizontal)direction.y=0;
        const float distance=length(direction),minimum=horizontal?.0001f:.001f;
        if(!(distance>=minimum))return false;
        direction*=1.f/distance;
        if(!call(s.player))return false; // Original first getAIPlayer null check.
        const auto actual=player(s);V3 forward=call(actual.cameraTransformation).columns[2].xyz;
        if(horizontal){forward.y=0;const float size=length(forward);if(!(size>=.0001f))return false;forward*=1.f/size;}
        return dot(forward,direction)>=limit;
    };
}
AiTankTurnToPlan::AiTankTurnToPlan(uint32_t target,float tolerance,uint64_t controls,int behavior,AiFireConditionServices s)
    :AiPlanStatement(behavior),target_(target),controls_(controls),tolerance_(tolerance),services_(std::move(s)){}
AiTankTurnToPlan::AiTankTurnToPlan(V3 direction,float tolerance,uint64_t controls,int behavior,AiFireConditionServices s)
    :AiPlanStatement(behavior),direction_(direction),controls_(controls),tolerance_(tolerance),services_(std::move(s)){}
bool AiTankTurnToPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
bool AiTankTurnToPlan::executeEntry(AiPlanContext& c,AiPlanFlow& flow){
    const auto* current=own(services_.aim);
    if(!current){flow={false,true};return true;}
    auto& station=*services_.aim.station;
    auto& physical=station.physical(*current->object);
    if(!physical.objectPhysicsEnabled())physical.enablePhysics(current->handle,current->side);
    if((current->flags&(1u|4u|32u))!=(1u|4u|32u)){flow={false,true};return true;}
    V3 direction=direction_;
    if(target_){
        const auto* target=call(services_.aim.resolve,*target_);
        if(!target){flow={false,true};return true;}
        const auto source=current->position();
        direction=position(*target)-V3{source[0],source[1],source[2]};
    }
    auto normal=[](V3 p){
        p.y=0;const float square=std::fma(float(p.x),float(p.x),float(p.z*p.z));
        if(std::fabs(square-1.f)>=0x1p-23f){
            if(std::fabs(square)<0x1p-46f)return V3{};
            p*=1.f/float(std::sqrt(double(square)));
        }
        return p;
    };
    const V3 desired=normal(direction);
    const auto& matrix=current->transformation();
    const auto forward=normal(matrix.columns[2].xyz),right=normal(matrix.columns[0].xyz);
    constexpr float halfPi=0x1.921fb6p+0f;
    float angle=std::clamp(float(std::acos(double(std::clamp(dot(desired,right),-1.f,1.f))))-halfPi,-halfPi,halfPi);
    if(dot(desired,forward)<0.f)angle=angle==0?2.f*halfPi:std::fma(halfPi,angle>0?1.f:-1.f,angle);
    if(std::fabs(angle)<=tolerance_){
        for(unsigned input:{0u,2u,1u,3u})if(c.input.admits(input))c.input.values[input]=0.f;
    }else{
        const auto& bindings=station.control(*current->object).property(current->handle).controls;
        const auto speed=station.mobile().speed(current->handle);
        const float horizontal=float(std::sqrt(double(std::fma(float(speed.x),float(speed.x),float(speed.z*speed.z)))));
        if(c.input.admits(bindings[1]))c.input.values[bindings[1]]=angle>0?-1.f:1.f;
        if(c.input.admits(bindings[0]))c.input.values[bindings[0]]=horizontal<=std::min(1.f,.3f*(angle*angle))?1.f:.4f;
    }
    flow={true,false};return true;
}
bool originalAiTankTurnToEntry(AiPlanStatement& statement,AiPlanContext& c,AiPlanFlow& flow){
    auto* turn=dynamic_cast<AiTankTurnToPlan*>(&statement);demand(turn,"TankTurnTo requires the active turn statement");
    return turn->executeEntry(c,flow);
}
AiMountedAimSolution::AiMountedAimSolution(uint32_t current,uint32_t target,int behavior,AiFireConditionServices s)
    :AiPlanStatement(behavior),current_(current),target_(target),services_(std::move(s)){}
bool AiMountedAimSolution::executeDefault(AiPlanContext&,AiPlanFlow& flow){
    const auto& s=services_;
    const auto* current=s.aim.information->lookup(current_);
    if(!current||!(current->flags&32u)||!(current->flags&16u)){flow={false,true};return true;}
    auto active=s.aim.station->activeFirearm(current_);
    const auto* target=active?call(s.aim.resolve,target_):nullptr;
    if(!target){flow={false,true};return true;}
    const auto* owner=call(s.primaryInformation,current_,call(s.side));
    const auto& d=active->definition;
    aimer_.speed=d.exitVelocity;aimer_.drag=d.drag;aimer_.gravity=call(s.aim.gravity)*d.gravityModifier;
    const auto* seen=call(s.aim.spotted,target_);
    const auto p=seen&&!seen->lost?localPoint(transformation(*target),seen->localPoint):position(*target);
    const auto* primary=call(s.primaryInformation,target_,call(s.side));
    const double time=call(s.aim.time);
    const auto targetVelocity=primary&&primary->mobile?call(primary->mobile->velocity):V3{};
    const auto velocity=owner&&owner->mobile?call(owner->mobile->velocity):V3{};
    aimer_.addTargetSample(p-active->transformation.columns[3].xyz,targetVelocity-velocity,time);
    V3 predicted{};direction={};
    valid=aimer_.firingDirection(float(double(.1f)+time),.5f,d.indirect,direction,predicted,nullptr);
    flow={true,false};return true;
}
AiPlanCondition AiMountedAimSolution::validate(bool yaw,bool pitch){
    return [this,yaw,pitch](AiPlanContext&){
        if(!valid)return false;
        const auto* current=services_.aim.information->lookup(current_);
        demand(current,"Tank firing solution lost its controlled station");
        return services_.aim.station->control(*current->object).validateDirection(current_,direction,yaw,pitch);
    };
}
AiValidAimingCondition::AiValidAimingCondition(uint32_t target,AiFireConditionServices s,
    std::function<bool()> valid,std::function<V3()> direction):target_(target),services_(std::move(s)),
    validVariable_(std::move(valid)),directionVariable_(std::move(direction)){}
bool AiValidAimingCondition::internal(V3& out){
    if(validVariable_&&directionVariable_){out=directionVariable_();return validVariable_();}
    const auto& s=services_;const auto* current=own(s.aim);if(!current)return false;
    if(!s.aim.control||!s.aim.control->hasInformation(current->handle))return false;
    if(!s.aim.armament||!s.aim.armament->hasInformation(*current))return false;
    const int slot=s.aim.armament->activeWeapon(current->handle);
    const auto weapon=s.aim.armament->weapon(current->handle,slot);if(!weapon)return false;
    const auto* target=call(s.aim.resolve,target_);if(!target)return false;
    const auto* ownPrimary=call(s.primaryInformation,current->handle,call(s.side));
    demand(ownPrimary,"Native guard: ValidAiming primary Information is absent");
    const auto& definition=weapon->definition();aimer_.drag=definition.drag;aimer_.speed=definition.exitVelocity;
    aimer_.gravity=call(s.aim.gravity)*definition.gravityModifier;
    const auto* spotted=call(s.aim.spotted,target_);
    const V3 targetPosition=spotted&&!spotted->lost?localPoint(transformation(*target),spotted->localPoint):position(*target);
    const auto* targetPrimary=call(s.primaryInformation,target_,call(s.side));
    demand(targetPrimary,"Native guard: ValidAiming target primary Information is absent");
    // Weapon+38 gives the weapon firing transform directly. This condition
    // does not add AimAtObject's projectilePosition/correction offsets.
    const M4 weaponWorld=s.aim.armament->fireTransformation(current->handle,slot);
    const V3 relative=targetPosition-weaponWorld.columns[3].xyz;
    const V3 targetVelocity=targetPrimary->mobile?call(targetPrimary->mobile->velocity):V3{0,0,0};
    const V3 ownVelocity=ownPrimary->mobile?call(ownPrimary->mobile->velocity):V3{0,0,0};
    aimer_.addTargetSample(relative,targetVelocity-ownVelocity,call(s.aim.time));
    V3 direction={0,0,0},predicted={0,0,0};
    const float queryTime=float(double(.1f)+call(s.aim.time));
    // Retail internalAiming never copies these local solver outputs to `out`.
    // evaluate's zero vector therefore survives this branch. Do not repair it.
    return aimer_.firingDirection(queryTime,.5f,definition.indirect,direction,predicted,nullptr);
}
bool AiValidAimingCondition::evaluate(){
    V3 direction={0,0,0};if(!internal(direction))return false;
    const auto* current=own(services_.aim);
    demand(current&&services_.aim.control&&services_.aim.control->hasInformation(current->handle),
        "Native guard: ValidAiming validation lost actual Control");
    return services_.aim.control->validateDirection(current->handle,direction);
}
AiPlanCondition originalAiValidAimingCondition(uint32_t target,AiFireConditionServices s,
    std::function<bool()> valid,std::function<V3()> direction){
    auto state=std::make_shared<AiValidAimingCondition>(target,std::move(s),std::move(valid),std::move(direction));
    return [state](AiPlanContext&){return state->evaluate();};
}
}
