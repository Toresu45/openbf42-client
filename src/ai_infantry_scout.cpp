// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_scout.hpp"
#include "ai_vehicle_control.hpp"
#include "ai_infantry_fire_plan.hpp"
#include "ai_fire_conditions.hpp"
#include "ai_plan_combiners.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Missing original infantry Scout provider");return f(std::forward<A>(a)...);
}
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
V3 normalize(V3 v){
    const float square=dot(v,v);
    if(std::abs(float(square-1.f))<0x1p-23f)return v;
    // PPC bge is !CR.LT: unordered follows the square-root path.
    if(std::abs(square)<0x1p-23f)return {};
    return v*float(1.f/float(std::sqrt(double(square))));
}
const AiLiveInformation* own(const AiLookDirectionServices& s){
    demand(s.information,"Look direction requires the actual Information manager");
    return s.information->lookup(call(s.currentHandle));
}
const AiControlProperty& lookControl(const AiLookDirectionServices& s,const AiLiveInformation& info){
    if(s.vehicleControl){
        demand(s.vehicleControl->hasInformation(info),"Look lost the selected vehicle Control");
        return s.vehicleControl->property(info.handle);
    }
    demand(s.control&&s.control->hasInformation(info),"Look lost the selected soldier Control");
    return s.control->property(info.handle);
}
AiCameraBasis basis(const M4& camera){
    AiCameraBasis b;for(unsigned i=0;i<3;++i){b.right[i]=camera.columns[0][i];b.up[i]=camera.columns[1][i];b.forward[i]=camera.columns[2][i];}return b;
}
class ScoutInterrupt final:public AiPlanStatement {
    bool& scouting_;
public:
    // Retail's inline BAPICScout constructor leaves its unused behavior word
    // unwritten. Native storage initializes this unused field, never reads it
    // to select behavior; the enclosing info wrapper owns the actual ID.
    explicit ScoutInterrupt(bool& actual):AiPlanStatement(0),scouting_(actual){}
    unsigned id()const override{return 26;}
    bool executeDefault(AiPlanContext&,AiPlanFlow& flow)override{scouting_=true;flow={true,true};return true;}
};
}
AiDirectionalLookPlan::AiDirectionalLookPlan(AiLookDirectionServices s,float tol,AiPlanCondition condition,
        uint64_t mask,int behavior):AiPlanStatement(behavior),services_(std::move(s)),controls_(mask),
        tolerance(tol),stop(std::move(condition)){
    demand(bool(stop),"Original Look requires its stop condition");
}
AiLookInDirectionPlan::AiLookInDirectionPlan(AiLookDirectionServices s,V3 d,float tol,
        AiPlanCondition condition,uint64_t mask,int behavior):
    AiDirectionalLookPlan(std::move(s),tol,std::move(condition),mask,behavior),direction(d){}
namespace {
class BoatLookAhead final:public AiDirectionalLookPlan {
    uint32_t equipment_;
    std::optional<V3> lookDirection()const override{
        const auto* retained=services().information->lookup(equipment_);
        if(!retained)return {};
        return retained->transformation().columns[2].xyz;
    }
public:
    BoatLookAhead(AiLookDirectionServices s,uint64_t mask,int behavior):
        AiDirectionalLookPlan(std::move(s),0x1.657184p-4f,[](AiPlanContext&){return false;},mask,behavior),
        equipment_(call(services().currentHandle)){}
};
}
std::shared_ptr<AiDirectionalLookPlan> originalAiBoatLookAhead(AiLookDirectionServices s,uint64_t controls,int behavior){
    return std::make_shared<BoatLookAhead>(std::move(s),controls,behavior);
}
bool AiDirectionalLookPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
bool AiDirectionalLookPlan::executeEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(stop(context)){flow={true,true};yawError=0x1.921fb6p+1f;return true;}
    flow.done=false;const auto* info=own(services_);
    if(!info){flow={false,true};yawError=0x1.921fb6p+1f;return true;}
    const auto desired=lookDirection();
    if(!desired){flow={false,false};yawError=0x1.921fb6p+1f;return true;}
    const V3 d=normalize(*desired);flow.proceed=true;
    const auto camera=call(services_.playerCamera);demand(camera.has_value(),"Original Look entry dereferences an absent AIPlayer");
    const auto& control=lookControl(services_,*info);
    const V3 relative=services_.vehicleControl?services_.vehicleControl->cameraRelativeRotation(info->handle):
        services_.control->cameraRelativeRotation(info->handle);
    AiMouseLookErrors errors;
    originalAiMouseLookForMovement({d.x,d.y,d.z},basis(*camera),relative.x,
        control.infantry(),tolerance,errors,context.input);
    yawError=errors.yaw;
    const auto after=call(services_.playerCamera);demand(after.has_value(),"Original Look entry lost AIPlayer camera");
    previousCameraForward=after->columns[2].xyz;return true;
}
AiPlanCondition originalAiLookDirectionDeviation(std::shared_ptr<AiLookInDirectionPlan> look,float angle,bool horizontal){
    demand(bool(look),"LookDeviation requires its actual retained Look statement");
    // The raw PPC ble/bge test inverted GT/LT bits, retaining unordered.
    if(angle<0)angle=0;else if(angle>0x1.921fb6p+1f)angle=0x1.921fb6p+1f;
    if(angle>1000)angle=1000;else if(angle<-1000)angle=-1000;
    const float cosine=float(std::cos(double(angle)));
    return [look=std::move(look),cosine,horizontal](AiPlanContext&){
        const auto& s=look->services();if(!own(s))return false;
        V3 d=look->direction;if(horizontal)d.y=0;
        const float length=float(std::sqrt(double(dot(d,d))));
        if(length<(horizontal?1e-4f:.001f))return false;
        d*=float(1.f/length);
        if(!call(s.playerCamera))return false;
        const auto camera=call(s.playerCamera);demand(camera.has_value(),"LookDeviation lost AIPlayer between original getters");
        V3 forward=camera->columns[2].xyz;
        if(horizontal){forward.y=0;const float n=float(std::sqrt(double(dot(forward,forward))));if(n<1e-4f)return false;forward*=float(1.f/n);}
        return dot(forward,d)>=cosine;
    };
}
AiSensePlan::AiSensePlan(AiPlanCondition when,AiPlanCondition stop,float& inverse,int behavior):
    AiPlanStatement(behavior),when_(std::move(when)),stop_(std::move(stop)),inverseAttention_(inverse){
    demand(bool(when_)&&bool(stop_),"Original Sense requires both real conditions");
}
bool AiSensePlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
bool AiSensePlan::executeEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(stop_(context)){flow={true,true};return true;}
    if(when_(context)){inverseAttention_=0;flow={true,true};return true;}
    flow={true,false};return true;
}
void originalAiInfantryScoutInitialize(AiInfantryScoutGeneratorState& state,V3 d){state.direction=normalize(d);state.initiated=true;}
AiScoutInfoPlan::AiScoutInfoPlan(V3 d,std::shared_ptr<AiPlanStatement> inner,int behavior):
    AiPlanStatement(behavior),direction(d),child(std::move(inner)){demand(bool(child),"Scout info wrapper requires actual child");}
bool AiScoutInfoPlan::executeDefault(AiPlanContext& c,AiPlanFlow& f){return c.interpreter.execute(*child,c,f);}
std::shared_ptr<AiPlanStatement> originalAiInfantryScoutPlan(AiInfantryScoutGeneratorState& state,
    int behavior,AiBotPlanState& bot,float& attention,const AiInfantryScoutPlanServices& s){
    if(!state.initiated){if(s.clearDebugger)s.clearDebugger();call(s.clearContext);bot.plan.reset();return {};}
    if(s.look.vehicleControl)call(s.resetScoutControls);
    if(!bot.invalid){demand(bool(bot.plan),"Original Scout hasPlan with no current plan");
        if(bot.plan->behaviorId==behavior&&bot.plan->id()==14&&bot.plan->infoType()==5){
            const auto* prior=dynamic_cast<const AiScoutInfoPlan*>(bot.plan.get());demand(prior,"Unknown original Scout wrapper representation");
            if(dot(prior->direction,state.direction)>.95f)return bot.plan;
        }
    }
    if(s.clearDebugger)s.clearDebugger();bot.plan.reset();call(s.clearContext);
    const auto* info=own(s.look);demand(info,"Scout requires the actual current Information");
    const auto& controls=lookControl(s.look,*info);
    std::shared_ptr<AiParallelPlan> fixed;
    std::shared_ptr<AiSerialPlan> infantry;
    if(s.look.vehicleControl){
        fixed=std::make_shared<AiParallelPlan>(behavior);
        fixed->append(std::make_shared<AiResetControlsPlan>(true,false,false,behavior));
    }else{
        infantry=std::make_shared<AiSerialPlan>(behavior);
        infantry->append(std::make_shared<AiResetControlsPlan>(true,false,true,behavior));
    }
    auto parallel=std::make_shared<AiParallelPlan>(behavior);
    parallel->append(std::make_shared<ScoutInterrupt>(bot.field23c));
    const uint64_t mask=uint64_t(int64_t(originalAiFireLookControls(controls)));
    const auto never=[](AiPlanContext&){return false;};
    auto look=std::make_shared<AiLookInDirectionPlan>(s.look,state.direction,0,never,mask,behavior);
    parallel->append(look);
    parallel->append(std::make_shared<AiSensePlan>(originalAiLookDirectionDeviation(look,0x1.657184p-3f,true),never,attention,behavior));
    if(fixed){
        if(call(s.turnableMount)){
            demand(s.station,"Turnable Scout requires the active vehicle station");
            // BBPScout keeps a true validity variable and a copy of the scan
            // direction. Reevaluate yaw against the current equipment each tick.
            const V3 direction=state.direction;
            auto validYaw=[view=s.look,direction](AiPlanContext&){
                const auto* current=own(view);demand(current,"Scout yaw condition lost current Information");
                return view.vehicleControl->validateDirection(current->handle,direction,true,false);
            };
            AiFireConditionServices turnServices;
            turnServices.aim.information=s.look.information;
            turnServices.aim.currentHandle=s.look.currentHandle;
            turnServices.aim.station=s.station;
            const uint64_t drive=uint64_t(int64_t(originalAiWaypointDriveControls(controls)));
            auto turn=std::make_shared<AiTankTurnToPlan>(direction,0x1.657184p-4f,drive,behavior,std::move(turnServices));
            fixed->append(std::make_shared<AiIfPlan>(std::move(validYaw),parallel,turn,behavior,true));
        }else fixed->append(parallel);
        return std::make_shared<AiScoutInfoPlan>(state.direction,fixed,behavior);
    }
    const float random=call(s.sharedUniform);demand(std::isfinite(random)&&random>=0&&random<=1,"Invalid original Scout shared RNG value");
    const int threshold=int(std::fma(9.f,random,1.f));
    AiMoveToSoldierPose pose(1,3,float(threshold),2,0,5,s.sharedUniform);
    parallel->append(std::make_shared<AiWaypointPosePlan>(behavior,std::move(pose),s.pose,true));
    infantry->append(parallel);
    return std::make_shared<AiScoutInfoPlan>(state.direction,infantry,behavior);
}
bool originalAiInfantryLookEntry(AiPlanStatement& p,AiPlanContext& c,AiPlanFlow& f){
    if(auto* direction=dynamic_cast<AiDirectionalLookPlan*>(&p))return direction->executeEntry(c,f);
    auto* object=dynamic_cast<AiLookAtObjectPlan*>(&p);demand(object,"Original Look entry received unsupported statement");return object->executeEntry(c,f);
}
bool originalAiSensePlanEntry(AiPlanStatement& p,AiPlanContext& c,AiPlanFlow& f){auto* sense=dynamic_cast<AiSensePlan*>(&p);demand(sense,"Original Sense entry received unsupported statement");return sense->executeEntry(c,f);}
}
