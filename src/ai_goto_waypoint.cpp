// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_goto_waypoint.hpp"
#include "ai_bot_runtime.hpp"
#include "ai_infantry_avoid.hpp"
#include "ai_infantry_fire_plan.hpp"
#include "ai_plan_combiners.hpp"
#include "ai_plan_conditions.hpp"
#include <cstring>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original GotoWaypoint requires its actual provider");return f(std::forward<A>(a)...);
}
V3 position(const AiLiveInformation& info){const auto p=info.position();return {p[0],p[1],p[2]};}
float moveRadioMultiplier(const AiGotoWaypointUrgencyServices& services){
    float multiplier=1.f+call(services.radioStrength,0x31u);
    multiplier*=1.f-call(services.radioStrength,0x2cu);
    multiplier*=1.f-call(services.radioStrength,0x24u);
    return multiplier;
}
void clear(const AiGotoWaypointPlanServices& services){if(services.clearDebugger)services.clearDebugger();call(services.clearContext);}
}
float originalAiGotoWaypointUrgency(AiGotoWaypointState& state,AiWaypointList& waypoints,
    uint8_t behavior,bool reevaluate,float weight,const AiGotoWaypointUrgencyServices& services){
    if(!reevaluate){state.changed=false;if(!state.initiated)state.urgency=0;call(services.addToMoveInclination,state.urgency);return state.urgency;}
    const float multiplier=moveRadioMultiplier(services);
    const auto* info=call(services.information);
    const bool ordered=call(services.isOrderedBehavior,behavior)&&call(services.isTakingOrders);
    float orderedFactor=1;if(ordered)orderedFactor=call(services.orderedMemoryFactor);
    demand(info,"Native GotoWaypoint guard: stale current equipment Information");
    state.urgency=waypoints.urgency(position(*info),services.waypoints);
    if(ordered)state.urgency=orderedFactor*state.urgency;
    state.urgency*=float(multiplier*weight);
    // PPC unordered branches join the positive path; do not change to >0.
    if(state.urgency<=0){state.changed=state.initiated;state.initiated=false;state.urgency=0;return 0;}
    state.changed=waypoints.changed();state.initiated=true;
    call(services.addToMoveInclination,state.urgency);return state.urgency;
}
void originalAiFixedSeatMoveInclination(float& retained,bool& changed,AiBotWaypoints& waypoints,
        uint8_t behavior,bool reevaluate,float weight,const AiGotoWaypointUrgencyServices& services,
        const std::function<bool()>& outsideOrderedArea){
    if(!reevaluate){changed=false;call(services.addToMoveInclination,retained);return;}
    const float radio=moveRadioMultiplier(services);
    const auto* info=call(services.information);
    if(call(outsideOrderedArea)){
        demand(info,"Fixed movement lost the controlled equipment generation");
        retained=waypoints.require().urgency(position(*info),services.waypoints);
    }
    if(call(services.isOrderedBehavior,behavior)&&call(services.isTakingOrders))
        retained*=call(services.orderedMemoryFactor);
    retained*=float(radio*weight);
    if(retained<=0){changed=false;return;}
    changed=waypoints.require().changed();
    call(services.addToMoveInclination,retained);
}
int32_t originalAiWaypointDriveControls(const AiControlProperty& control){
    const auto bit=[](unsigned shift){shift&=63;return shift<32?uint32_t(1)<<shift:0u;};
    const uint32_t word=bit(control.controls[0])|bit(control.controls[1]);int32_t result;
    std::memcpy(&result,&word,sizeof(result));return result;
}
unsigned originalAiObjectSoldierPose(bool isSoldierTemplate,int bodyPose){return isSoldierTemplate&&bodyPose>=0&&bodyPose<3?unsigned(bodyPose+1):0;}
void AiSerialPlan::append(std::shared_ptr<AiPlanStatement> child){demand(bool(child),"Original serial plan requires a child");children_.push_back(std::move(child));cursor_=0;}
uint64_t AiSerialPlan::controls()const{demand(cursor_<children_.size(),"Native guard: empty original serial controls query");return children_[cursor_]->controls();}
bool AiSerialPlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){
    if(cursor_==children_.size()){flow.proceed=flow.done=true;cursor_=0;return true;}
    context.interpreter.execute(*children_[cursor_],context,flow);
    if(waitForChild){if(flow.done){++cursor_;if(cursor_==children_.size()){flow.done=true;cursor_=0;}else flow.done=false;}}
    else {++cursor_;if(flow.done||cursor_==children_.size()){flow.done=true;cursor_=0;}}
    return true;
}
AiWaypointInfoPlan::AiWaypointInfoPlan(V3 point,std::shared_ptr<AiPlanStatement> inner,int behavior):AiPlanStatement(behavior),target(point),child(std::move(inner)){
    demand(bool(child),"Original MoveTo information wrapper requires a child");
}
uint64_t AiWaypointInfoPlan::controls()const{return child->controls();}
bool AiWaypointInfoPlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){return context.interpreter.execute(*child,context,flow);}
AiWaypointPosePlan::AiWaypointPosePlan(int behavior,AiWaypointPoseServices services,const std::function<float()>& random):
    AiWaypointPosePlan(behavior,1,true,std::move(services),random){}
AiWaypointPosePlan::AiWaypointPosePlan(int behavior,unsigned desired,bool finishWhenReached,
    AiWaypointPoseServices services,const std::function<float()>& random):
    AiPlanStatement(behavior),pose_(desired,desired,2.f,desired,0.f,5.f,random),
    services_(std::move(services)),finishWhenReached_(finishWhenReached){}
AiWaypointPosePlan::AiWaypointPosePlan(int behavior,AiMoveToSoldierPose pose,
    AiWaypointPoseServices services,bool finishWhenReached):AiPlanStatement(behavior),
    pose_(std::move(pose)),services_(std::move(services)),finishWhenReached_(finishWhenReached){}
bool AiWaypointPosePlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow.proceed=false;flow.done=true;return false;}
bool AiWaypointPosePlan::infantryEntry(AiPlanFlow& flow){
    const auto& s=services_.movement;const auto* info=call(s.information);
    if(!info){flow.proceed=flow.done=false;return false;}
    const auto p=position(*info);const double time=call(s.time);
    const float control=call(s.controlLevel),attackers=call(s.attackerStrength);
    const unsigned desired=pose_.compute(attackers,control,time,p,s.waterLevel,s.terrainHeight);
    (void)info->position();const auto current=call(services_.currentPose,*info);
    flow.proceed=true;const bool reached=int(desired)==current;flow.done=reached&&finishWhenReached_;
    // Both factories supply True as run condition. Goto has no completion
    // condition; Fire supplies False, so reaching its pose stays unfinished.
    if(!reached)call(s.requestSoldierPose,desired);
    return true;
}
bool originalAiWaypointPoseEntry(AiPlanStatement& statement,AiPlanContext&,AiPlanFlow& flow){
    auto* pose=dynamic_cast<AiWaypointPosePlan*>(&statement);demand(pose,"Wrong original SoldierPose entry statement");return pose->infantryEntry(flow);
}
std::shared_ptr<AiPlanStatement> originalAiGotoWaypointSoldierPlan(AiGotoWaypointState& state,
    AiMoveToWaypoints& waypoints,int behavior,bool hasPlan,std::shared_ptr<AiPlanStatement>& current,
    const AiGotoWaypointPlanServices& services){
    if(!state.initiated){clear(services);current.reset();return {};}
    const auto* info=call(services.information);
    bool replacement=false;
    if(hasPlan){
        demand(bool(current),"Native guard: original hasPlan with null plan");
        if(current->behaviorId==behavior){
            if(!waypoints.changed()||waypoints.error())return current;
            waypoints.clearChanged();replacement=current->infoType()==1;
        }
    }
    if(!replacement){current.reset();clear(services);if(waypoints.error())return {};}
    demand(info,"Native GotoWaypoint guard: missing current equipment Information");
    const int32_t drive=originalAiWaypointDriveControls(call(services.controlProperty,*info));
    (void)call(services.physicalRadius,*info); // Original obtains this even for ID1.
    const float speed=call(services.mobileMaximumSpeed,*info);
    V3 goal;if(!waypoints.goalPoint(goal))return {};
    if(replacement){
        const auto* previous=dynamic_cast<const AiWaypointInfoPlan*>(current.get());
        demand(previous,"Native guard: unsupported original MoveTo info wrapper");
        const float z=previous->target.z-goal.z,x=previous->target.x-goal.x;
        const float radius=4.f*speed;
        if(float(float(x*x)+float(z*z))<=float(radius*radius))return current;
        current.reset();clear(services);
    }
    AiMoveToFindingArguments arguments;
    arguments.target=goal;arguments.property44=arguments.property48=speed;
    arguments.tolerance=waypoints.radius();arguments.controls=uint64_t(int64_t(drive));
    arguments.behavior=behavior;arguments.cacheZero=true;arguments.breakCondition=originalAiBapConditionFalse;
    auto movement=call(services.createMovement,std::move(arguments));
    demand(bool(movement),"Native guard: original movement allocation failed");
    auto pose=std::make_shared<AiWaypointPosePlan>(behavior,services.pose,services.sharedUniform);
    auto serial=std::make_shared<AiSerialPlan>(behavior);serial->append(pose);serial->append(movement);
    return std::make_shared<AiWaypointInfoPlan>(goal,serial,behavior);
}
std::shared_ptr<AiPlanStatement> originalAiGotoWaypoint2dPlan(AiGotoWaypointState& state,
        AiWaypointList& points,int behavior,AiBotPlanState& bot,const AiGotoWaypointPlanServices& s){
    if(!state.initiated){clear(s);bot.plan.reset();return {};}
    const auto* info=call(s.information);demand(info,"Ground vehicle lost its current equipment");
    const auto driveYaw=call(s.controlProperty,*info).controls[1];
    const bool separateLook=driveYaw!=call(s.controlProperty,*info).controls[5];
    bool replacing=false;
    if(!bot.invalid){
        demand(bool(bot.plan),"Ground vehicle has a valid plan without a statement");
        if(bot.plan->behaviorId==behavior){
            if(!points.changed()||points.error())return bot.plan;
            points.clearChanged();replacing=bot.plan->infoType()==1;
        }
    }
    auto clearPlan=[&]{bot.plan.reset();clear(s);};
    if(!replacing){clearPlan();if(points.error())return {};}
    const auto mask=uint64_t(int64_t(originalAiWaypointDriveControls(call(s.controlProperty,*info))));
    (void)call(s.physicalRadius,*info);
    const float speed=call(s.mobileMaximumSpeed,*info);
    if(points.id()!=1){
        demand(points.id()!=0&&points.id()!=2,"Ground vehicle object and patrol waypoints require their distinct plans");
        return {}; // Other IDs fall through the switch.
    }
    V3 goal;
    if(!points.goalPoint(goal))return {};
    if(replacing){
        const auto* old=dynamic_cast<const AiWaypointInfoPlan*>(bot.plan.get());
        demand(old,"Ground vehicle lost its MoveTo wrapper");
        // 69ff5c and 69ff78 both read the stored X, as do the two
        // loads from stack+50. This is the opposite reuse branch to infantry.
        const float dx=old->target.x-goal.x;
        const float threshold=4.f*speed;
        if(dx*dx+dx*dx>threshold*threshold)return bot.plan;
        clearPlan();
    }else if(!points.goalPoint(goal))return {};
    std::shared_ptr<AiPlanStatement> look;
    if(separateLook)look=call(s.createBoatLookAhead,uint64_t(int64_t(originalAiFireLookControls(call(s.controlProperty,*info)))),behavior);
    AiMoveToFindingArguments move;
    move.target=goal;move.property44=move.property48=speed;move.controls=mask;move.behavior=behavior;
    move.cacheZero=true;move.tolerance=.5f*points.radius();
    if(replacing)move.breakCondition=originalAiBapConditionFalse;
    else move.breakCondition=originalAiPositionXZ({goal.x,goal.z},1.f,
        [get=s.information]()->std::optional<V3>{const auto* own=get();return own?std::optional<V3>(position(*own)):std::nullopt;});
    std::shared_ptr<AiPlanStatement> action=call(s.createMovement,std::move(move));
    demand(bool(action),"Ground vehicle movement allocation failed");
    if(look){
        auto parallel=std::make_shared<AiParallelPlan>(behavior,false);
        parallel->append(action);parallel->append(look);action=std::move(parallel);
    }
    return std::make_shared<AiWaypointInfoPlan>(goal,std::move(action),behavior);
}
std::shared_ptr<AiPlanStatement> originalAiGotoWaypointBoatPlan(AiGotoWaypointState& state,
        AiWaypointList& points,int behavior,AiBotPlanState& bot,const AiGotoWaypointPlanServices& s){
    if(!state.initiated){clear(s);bot.plan.reset();return {};}
    const auto* info=call(s.information);demand(info,"Boat movement lost its equipment");
    const auto& controls=call(s.controlProperty,*info);
    const bool separateLook=controls.controls[1]!=controls.controls[5];
    if(!bot.invalid){
        demand(bool(bot.plan),"Boat reports a valid plan without a statement");
        if(bot.plan->behaviorId==behavior&&!points.changed())return bot.plan;
    }
    points.clearChanged();bot.plan.reset();clear(s);
    if(points.error())return {};
    const auto mask=originalAiWaypointDriveControls(controls);
    (void)call(s.physicalRadius,*info);
    const float speed=call(s.mobileMaximumSpeed,*info);
    const auto type=points.id();
    const bool landing=type==3||type==4;
    if(type!=1&&!landing)throw std::runtime_error("Boat movement requires the original generator for waypoint type "+
        std::to_string(type));
    V3 goal;
    if(!points.goalPoint(goal))return {};
    // A beach goal can consume the shared RNG. The two distinct virtual calls
    // at 0x6a3f48 and 0x6a3f70 must both succeed; the second overwrites the first.
    if(landing&&!points.goalPoint(goal))return {};
    const auto* beach=dynamic_cast<const AiBeachWaypoints*>(&points);
    demand(!landing||beach,"Boat landing requires its original landing-zone waypoint");
    auto lookAhead=[&]{
        const auto& property=call(s.controlProperty,*info);
        return call(s.createBoatLookAhead,uint64_t(int64_t(originalAiFireLookControls(property))),behavior);
    };
    const auto drive=uint64_t(int64_t(mask));
    if(landing&&beach->insideLandingZone()){
        auto serial=std::make_shared<AiSerialPlan>(behavior);
        auto both=std::make_shared<AiParallelPlan>(behavior,false);
        const auto never=[](AiPlanContext&){return false;};
        const auto always=[](AiPlanContext&){return true;};
        both->append(call(s.createBoatDirect,AiMoveToDirectArguments{goal,speed,speed,drive,behavior,never,false}));
        if(separateLook)both->append(lookAhead());
        both->append(std::make_shared<AiFireTriggerPlan>(1,true,always,never,never,2,behavior));
        auto loop=std::make_shared<AiWhilePlan>(always,both,behavior);
        loop->waitForChild=false;serial->append(loop);
        return std::make_shared<AiWaypointInfoPlan>(beach->landingZoneCentre(),serial,behavior);
    }
    // LookAhead is constructed before Finding (which can initialize a path),
    // but Finding executes first in their parallel container.
    const auto look=separateLook?lookAhead():nullptr;
    AiMoveToFindingArguments a;a.target=goal;a.property44=a.property48=speed;
    a.tolerance=points.radius();a.controls=drive;a.behavior=behavior;
    a.cacheZero=true;a.breakCondition=originalAiBapConditionFalse;
    auto move=call(s.createMovement,std::move(a));demand(bool(move),"Boat movement allocation failed");
    if(!separateLook)return std::make_shared<AiWaypointInfoPlan>(goal,move,behavior);
    auto both=std::make_shared<AiParallelPlan>(behavior,false);both->append(move);both->append(look);
    return std::make_shared<AiWaypointInfoPlan>(goal,both,behavior);
}
}
