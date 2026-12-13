// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_move_to.hpp"
#include <cmath>
#include <limits>
namespace bf {namespace {
template<class F,class... A> auto invoke(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original MoveTo requires its actual service provider");return f(std::forward<A>(a)...);
}
V3 location(const AiLiveInformation& info){const auto p=info.position();return {p[0],p[1],p[2]};}
float uniform(const std::function<float()>& f){const float value=invoke(f);demand(std::isfinite(value)&&value>=0&&value<=1,"Native MoveTo guard: invalid shared random value");return value;}
int32_t integer(float f){demand(std::isfinite(f)&&double(f)>=INT32_MIN&&double(f)<2147483648.,"Native MoveTo guard: invalid MapPos conversion");return int32_t(f);}
}
AiMoveToSoldierPose::AiMoveToSoldierPose(const std::function<float()>& random):
    AiMoveToSoldierPose(1,3,std::fma(14.f,uniform(random),1.f),2,0,10,random){
    // MoveTo draws before constructing its SoldierPose component; that
    // component draws again. Preserve both shared-stream consumers/order.
}
AiMoveToSoldierPose::AiMoveToSoldierPose(unsigned normal,unsigned attacked,float threshold,
    unsigned unsafe,float control,float period,const std::function<float()>& random):
    normal_(normal),attacked_(attacked),unsafe_(unsafe),current_(normal),
    attackerThreshold_(std::fma(float(5.f*threshold),uniform(random),threshold)),period_(period){
    controlThreshold_=control< -1.f?-1.f:control>1.f?1.f:control;
}
unsigned AiMoveToSoldierPose::compute(float attackers,float control,double time,V3 p,
    const std::function<float(float,float)>& water,const std::function<float(float,float)>& terrain){
    // PPC bge/ble test !LT/!GT, including unordered comparisons.
    if(float(time-double(lastTime_))<period_)return current_;
    lastTime_=float(time);
    if(attackers>attackerThreshold_)current_=attacked_;
    else current_=control<controlThreshold_?unsafe_:normal_;
    const float waterHeight=invoke(water,float(p.x),float(p.z)),groundHeight=invoke(terrain,float(p.x),float(p.z));
    const float depth=waterHeight-groundHeight;
    if(depth>.4f)current_=1;
    else if(depth>0&&current_==3)current_=2;
    return current_;
}
const AiLiveInformation& AiMoveToFindingPlan::requiredInformation()const{
    const auto* info=invoke(services_.information);demand(info,"Native MoveTo guard: missing current Information");return *info;
}
AiMoveToFindingPlan::AiMoveToFindingPlan(AiMoveToFindingArguments args,AiPathInitialization& initialization,
    AiPathProgress& progress,AiPathSmoothing& smoothing,AiPathPhysicalProviders physical,
    AiMoveToServices services,const std::function<float()>& random):AiPlanStatement(args.behavior),
    initialization_(initialization),progress_(progress),smoothing_(smoothing),physical_(std::move(physical)),
    services_(std::move(services)),pose_(random),arguments_(std::move(args)){
    demand(bool(arguments_.breakCondition),"MoveTo requires original BAPCondition");
    const auto& info=requiredInformation();demand(invoke(services_.hasMobile,info),"Native MoveTo guard: constructor has no Mobile");
    absoluteTolerance_=arguments_.tolerance<0?-arguments_.tolerance:arguments_.tolerance;
    invoke(services_.observeMobileTemplate,info);(void)info.position();
    valid_=initialization_.initialize(arguments_.target,arguments_.cacheZero?0:1,arguments_.tolerance);
    if(valid_)nextPoint(false);
}
unsigned AiMoveToFindingPlan::id()const{return 7;}
bool AiMoveToFindingPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow.proceed=false;flow.done=true;return false;}
void AiMoveToFindingPlan::nextPoint(bool fractionalGoal){
    AiMapPosition point{};valid_=smoothing_.next(reached_,point);
    // Retail copies uninitialized output after a failed smoothing call. Its
    // valid byte prevents entry from consuming that data. Keep the last native
    // point instead, without treating absent output as a successful point.
    if(!valid_)return;
    second_={float(int32_t(point.x)),float(int32_t(point.z))};
    if(fractionalGoal&&absoluteTolerance_==0&&originalAiReachedEndOfPath(progress_.active())){
        const auto desired=progress_.active().targetXZ;
        if(integer(desired[0])==int32_t(point.x)&&integer(desired[1])==int32_t(point.z))second_=desired;
    }
}
bool AiMoveToFindingPlan::update(){
    const bool result=progress_.update(physical_);(void)requiredInformation().position();nextPoint(true);return result;
}
bool AiMoveToFindingPlan::infantryEntry(AiPlayerInput& input,AiPlanFlow& flow){
    if(invoke(arguments_.breakCondition)){flow.done=true;flow.proceed=true;return true;}
    flow.done=false;const auto* info=invoke(services_.information);
    if(!info||!invoke(services_.hasMobile,*info)){flow.done=true;flow.proceed=false;return true;}
    if(!invoke(services_.physicsEnabled,*info))invoke(services_.enablePhysics,*info);
    const auto current=location(*info);(void)info->transformation();
    (void)update();flow.proceed=valid_;
    if(!flow.proceed){flow.done=true;return true;}
    const float x=second_[0]-current.x,z=second_[1]-current.z;
    const float distance=float(std::sqrt(double(std::fma(x,x,float(z*z)))));
    const float removal=progress_.removalDistance(physical_);
    if(distance<removal){originalAiInfantryResetControls(input,true,false,false);flow.proceed=true;flow.done=originalAiReachedEndOfPath(progress_.active());return true;}
    demand(distance!=0&&std::isfinite(distance),"Native MoveTo guard: invalid normalized direction");
    const float inverse=1.f/distance;const AiDirection direction{x*inverse,0,z*inverse};
    const float speed=invoke(services_.mobileMaximumSpeed,*info);const auto& matrix=invoke(services_.cameraWorld);
    (void)info->transformation(); // original reads it for debug-rendered lines
    AiCameraBasis camera;for(unsigned i=0;i<3;++i){camera.right[i]=matrix.columns[0][i];camera.up[i]=matrix.columns[1][i];camera.forward[i]=matrix.columns[2][i];}
    const auto control=invoke(services_.controlTemplate,*info);const float relative=invoke(services_.cameraRelativeYaw,*info);
    const auto steering=originalAiInfantryControlTowardsDirection(direction,camera,relative,control,speed,input);
    flow.proceed=true;
    const auto position=location(*info);const double time=invoke(services_.time);
    const float controlLevel=invoke(services_.controlLevel),attackers=invoke(services_.attackerStrength);
    const auto pose=pose_.compute(attackers,controlLevel,time,position,services_.waterLevel,services_.terrainHeight);
    invoke(services_.requestSoldierPose,pose);status_=unsigned(steering.turnBeforeMoving);return true;
}
bool originalAiInfantryMoveToEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* plan=dynamic_cast<AiMoveToFindingPlan*>(&statement);demand(plan,"MoveTo entry requires admitted BAPAMoveToFinding");return plan->infantryEntry(context.input,flow);
}
}
