// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_vehicle_positions.hpp"
#include "ai_infantry_fire_internal.hpp"
#include "ai_plan_combiners.hpp"
#include "ai_fire_away_navigation.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"Missing original internal Fire-plan provider");return f(std::forward<A>(a)...);
}
uint64_t mask(int32_t value){return uint64_t(int64_t(value));}
std::shared_ptr<AiPlanStatement> mobileMode1(const AiInfantryFiringState& state,
    int behavior,const AiInfantryFireInternalServices& s,const std::shared_ptr<AiFireWeapon>& weapon,
    uint32_t ownHandle,bool lineOfFireFlag){
    const auto& f=s.final;const auto& control=f.control->property(ownHandle);
    demand(s.mobile&&s.mobile->hasInformation(ownHandle),"Internal Fire movement requires actual own Mobile");
    std::vector<AiPlanCondition> ready;
    ready.push_back(originalAiObjectDistanceCondition(state.target,.9f*weapon->definition().maximumRange,
        true,false,f.objects,f.fire.currentHandle));
    if(state.weapon!=-1&&state.count!=0)ready.push_back(originalAiValidAimingCondition(state.target,s.conditions));
    if(state.flags24[1])ready.push_back(originalAiLineOfFireCondition(state.target,lineOfFireFlag,s.conditions));
    auto shared=originalAiSharedCondition(originalAiAndCondition(std::move(ready)));
    auto approach=std::make_shared<AiParallelPlan>(behavior);
    // The admitted HandFireArms hasAutoReload getter is false. A multi-
    // magazine weapon keeps reloading while its movement serial executes.
    if(!weapon->firearm().definition().autoReload&&weapon->magazines()!=1){
        auto empty=originalAiWeaponMagazineCondition([weapon]{return weapon;},[]{return 0;},false);
        auto reload=std::make_shared<AiFireTriggerPlan>(24,false,[](AiPlanContext&){return true;},
            [](AiPlanContext&){return false;},AiFireCondition{},0x1000000,behavior);
        auto reset=std::make_shared<AiResetControlsPlan>(24u,behavior);
        approach->append(std::make_shared<AiIfPlan>(std::move(empty),reload,reset,behavior,true));
    }
    auto moveThenLook=std::make_shared<AiSerialPlan>(behavior);
    auto timeout=originalAiTimeCondition(3.f,true,true,s.time);
    auto outside=originalAiNotCondition(originalAiInsideFrustumCondition(state.target,0,s.conditions));
    AiMoveToObjectFindingArguments args;
    args.target=state.target;args.range=.9f*weapon->definition().maximumRange;
    args.property44=s.mobile->maximumSpeed(ownHandle);
    args.property48=.5f*s.mobile->maximumSpeed(ownHandle);
    args.breakCondition=originalAiAndCondition({std::move(timeout),std::move(outside)});
    args.controls=mask(originalAiWaypointDriveControls(control));args.behavior=behavior;args.cacheTwo=false;
    args.reinitializeCondition=originalAiNotCondition(shared.reader);
    args.minimumDistance=1.1f*weapon->definition().minimumRange;
    auto movement=call(s.createMoveToObject,std::move(args));
    demand(bool(movement),"Original internal Fire requires its concrete MoveToObjectFinding statement");
    auto look=std::dynamic_pointer_cast<AiLookAtObjectPlan>(call(f.createLook,state.target,
        mask(originalAiFireAimControls(control)),behavior));
    demand(look&&look->target==state.target&&look->tolerance==0,
        "Original internal Fire requires concrete zero-tolerance LookAtObject");
    auto deviation=originalAiLookDeviationCondition(look,0x1.0c1524p-1f,false,s.conditions);
    moveThenLook->append(std::move(movement));
    moveThenLook->append(std::make_shared<AiIfPlan>(originalAiNotCondition(std::move(deviation)),look,nullptr,behavior,true));
    approach->append(std::move(moveThenLook));
    auto fire=std::make_shared<AiParallelPlan>(behavior);
    fire->append(std::make_shared<AiResetControlsPlan>(true,false,false,behavior));
    if(state.weapon!=-1&&state.count!=0)fire->append(originalAiInfantryCreateFirePlan(state,behavior,f));
    return std::make_shared<AiIfPlan>(originalAiNotCondition(shared.evaluate),approach,fire,behavior,true);
}
// BBPFireInfantery::createPlanInternal 0x699ca8..0x69b1b8. The two
// independent streams write hull drive and turret controls in that order.
class RetreatEnd final:public AiPlanStatement {
public:
    using AiPlanStatement::AiPlanStatement;
    unsigned id()const override{return 2;}
    bool executeDefault(AiPlanContext&,AiPlanFlow& f)override{f={false,true};return true;}
};
std::shared_ptr<AiPlanStatement> mobileTurret(const AiInfantryFiringState& state,int behavior,
        const AiInfantryFireInternalServices& s,const AiFireWeapon& weapon,uint32_t handle,bool coarse){
    const auto& f=s.final;auto& station=*f.fire.station;
    auto* own=f.fire.information->lookup(handle);
    const auto& controls=station.control(*own->object).property(handle);
    const auto drive=mask(originalAiWaypointDriveControls(controls));
    const auto look=mask(originalAiFireAimControls(controls));
    const auto& d=weapon.definition();
    const float range=.9f*d.maximumRange;
    const float speed=station.mobile().property(handle).maxSpeed;
    auto wrapped=std::make_shared<AiParallelPlan>(behavior);
    auto solution=std::make_shared<AiMountedAimSolution>(handle,state.target,behavior,s.conditions);
    wrapped->append(solution);
    const bool turnable=station.mobile().property(handle).isTurnable;
    std::vector<AiPlanCondition> gates{originalAiObjectDistanceCondition(state.target,d.minimumRange,range,true,false,f.objects,f.fire.currentHandle)};
    if(state.weapon!=-1&&state.count!=0)gates.push_back(solution->validate(!turnable,true));
    gates.push_back(originalAiLineOfFireCondition(state.target,coarse,s.conditions));
    auto ready=originalAiSharedCondition(originalAiAndCondition(std::move(gates)));
    AiMoveToObjectFindingArguments approach;
    approach.target=state.target;approach.range=range;approach.property44=speed;approach.property48=.5f*speed;
    approach.breakCondition=[](AiPlanContext&){return false;};approach.controls=drive;approach.behavior=behavior;
    approach.reinitializeCondition=originalAiNotCondition(ready.reader);approach.minimumDistance=float(1.1*double(d.minimumRange));
    auto chase=call(s.createMoveToObject,std::move(approach));
    AiMoveToFindingArguments retreat;
    retreat.target=state.movementPoint;retreat.property44=speed;retreat.property48=speed;retreat.controls=drive;retreat.behavior=behavior;
    retreat.breakCondition=[]{return false;};
    auto withdraw=call(s.createMoveToPoint,std::move(retreat));
    const float limit=std::fma(1.5f,d.minimumRange,1.f);
    auto pointDistance=[point=state.movementPoint,objects=f.objects,target=state.target,limit](AiPlanContext&){
        const auto other=call(objects,target);if(!other)return true;
        const auto p=other->mobileEstimate?other->mobileEstimate():call(other->position);
        const auto delta=p-point;const float d2=std::fma(float(delta.z),float(delta.z),std::fma(float(delta.x),float(delta.x),float(delta.y*delta.y)));
        return d2>=0.f&&d2<=limit*limit;
    };
    auto nearRetreat=std::make_shared<AiIfPlan>(pointDistance,std::make_shared<RetreatEnd>(behavior),withdraw,behavior,true);
    auto within=originalAiObjectDistanceCondition(state.target,originalAiInfantryAwayRange(d),true,false,f.objects,f.fire.currentHandle);
    auto reposition=std::make_shared<AiIfPlan>(std::move(within),nearRetreat,chase,behavior,true);
    auto branches=std::make_shared<AiParallelPlan>(behavior,false);
    branches->append(std::make_shared<AiIfPlan>(ready.evaluate,std::make_shared<AiResetControlsPlan>(true,false,false,behavior),reposition,behavior,true));
    std::shared_ptr<AiPlanStatement> fire;
    if(state.weapon!=-1&&state.count!=0)fire=originalAiInfantryCreateFirePlan(state,behavior,f);
    auto watch=std::make_shared<AiLookAtObjectPlan>(s.conditions.aim,state.target,0.0872664675f,[](AiPlanContext&){return false;},look,behavior);
    if(turnable){
        // 0x69acd8 loads the raw driveTurnControl input at +54 and
        // sign-extends it as the controls argument, without shifting a bit.
        auto align=call(f.createTurnTo,state.target,0.0872664601f,mask(int32_t(controls.controls[1])),behavior);
        fire=std::make_shared<AiIfPlan>(solution->validate(true,false),fire,align,behavior,true);
    }
    branches->append(std::make_shared<AiIfPlan>(originalAiNotCondition(ready.reader),watch,fire,behavior,true));
    wrapped->append(branches);return wrapped;
}

}
AiInfantryFireInfoPlan::AiInfantryFireInfoPlan(uint32_t h,std::optional<bool> a,bool b,int type,
    std::shared_ptr<AiPlanStatement> inner,int behavior):AiPlanStatement(behavior),
    target(h),flag24(a),flag25(b),weaponType(type),child(std::move(inner)){
    demand(bool(child),"Original Fire information wrapper needs its child");
}
bool AiInfantryFireInfoPlan::executeDefault(AiPlanContext& c,AiPlanFlow& f){return c.interpreter.execute(*child,c,f);}
float originalAiInfantryAwayRange(const AiWeaponTemplate& weapon){
    const float difference=weapon.maximumRange-weapon.minimumRange;
    const float half=.5f*difference;
    // PPC bge selects half on equality/unordered; retain that ordering.
    const float offset=!(50.f<half)?half:50.f;
    return offset+weapon.minimumRange;
}
std::shared_ptr<AiInfantryFireInfoPlan> originalAiInfantryCreatePlanInternal(
    AiInfantryFiringState& state,std::optional<bool> generatorFlag14,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryFireInternalServices& s,bool lineOfFireFlag){
    const auto& f=s.final;
    demand(f.fire.information&&(f.fire.station||(f.fire.armament&&f.control))&&f.ownTemplate,
        "Internal Fire requires actual Information/Armament/Control/template");
    if(s.clearDebugger)s.clearDebugger();call(s.clearContext);
    call(s.setHadPrecisionTime,float(call(s.time)));current.reset();
    const auto handle=call(f.fire.currentHandle);const auto* own=f.fire.information->lookup(handle);
    if(!own||!(own->flags&1)||(!f.fire.station&&(!f.fire.armament->hasInformation(*own)||!f.control->hasInformation(handle))))return {};
    const bool mobile=(own->flags&4)!=0;
    const auto& controls=f.fire.station?f.fire.station->control(*own->object).property(handle):f.control->property(handle);
    (void)originalAiFireAimControls(controls);(void)originalAiWaypointDriveControls(controls);
    const auto p=own->position();
    const auto target=call(f.objects,state.target);
    if(!target||!target->health)return {};
    demand(state.weapon!=-1,"Original internal Fire dereferences absent weapon before its later sentinel branch");
    std::shared_ptr<AiFireWeapon> weapon=f.fire.station?f.fire.station->fireWeapon(handle,state.weapon):f.fire.armament->weapon(handle,state.weapon);
    demand(bool(weapon),"Original internal Fire dereferences absent slot");
    if(f.fire.station)f.fire.station->selectFireWeapon(handle,state.weapon,call(s.side));
    else f.fire.armament->setActiveWeapon(handle,state.weapon,call(s.side));
    const auto awayRange=originalAiInfantryAwayRange(weapon->definition());
    if(mobile){
        const float y=p[1]-state.movementPoint.y,x=p[0]-state.movementPoint.x,z=p[2]-state.movementPoint.z;
        const float distance=std::fma(z,z,std::fma(x,x,float(y*y)));
        if(distance<25.f){
            demand(s.navigation&&(f.fire.station||(s.mobile&&s.mobile->hasInformation(handle))),
                "Internal Fire away point requires actual own Mobile/navigation");
            const auto searchType=f.fire.station?f.fire.station->mobile().property(handle).vehicleNumber:s.mobile->searchType(handle);
            const auto targetPosition=call(target->position);
            state.movementPoint=originalAiInfantryAwayPosition(*s.navigation,searchType,
                V3{p[0],p[1],p[2]},targetPosition,awayRange);
        }
        demand(f.fire.station||!(state.flags14[0]&&state.flags14[2]),"Unadmitted original Fire disjoint-control branch");
    }
    auto serial=std::make_shared<AiSerialPlan>(behavior);
    serial->append(std::make_shared<AiResetControlsPlan>(true,false,true,behavior));
    demand(weapon->definition().activationInput.has_value(),"Original weapon activation input unavailable");
    if(*weapon->definition().activationInput!=55)serial->append(std::make_shared<AiChangeWeaponPlan>(f.fire,state.weapon,behavior));
    // Admitted actual HandFireArms hasAutoReload is false. Special weapon
    // branches are still rejected by the existing ordinary final tree.
    if(!weapon->firearm().definition().autoReload&&weapon->magazines()!=1){
        auto empty=originalAiWeaponMagazineCondition([weapon]{return weapon;},[]{return 0;},false);
        auto reload=std::make_shared<AiFireTriggerPlan>(24,false,[](AiPlanContext&){return true;},
            [](AiPlanContext&){return false;},AiFireCondition{},0x1000000,behavior);
        serial->append(std::make_shared<AiIfPlan>(std::move(empty),reload,nullptr,behavior,false));
    }
    if(mobile&&state.flags14[0]&&state.flags14[2])serial->append(mobileTurret(state,behavior,s,*weapon,handle,lineOfFireFlag));
    else if(mobile&&state.flags14[0])serial->append(mobileMode1(state,behavior,s,weapon,handle,lineOfFireFlag));
    else if(mobile&&state.flags14[3]){
        // 0x69c4ec..0x69c78c: reach the selected firing point before
        // entering the ordinary final trigger tree. BAPConPosition is XZ.
        demand(f.fire.station||(s.mobile&&s.mobile->hasInformation(handle)),
            "Firing-point approach requires its actual Mobile Information");
        const float speed=f.fire.station?f.fire.station->mobile().property(handle).maxSpeed:
            s.mobile->maximumSpeed(handle);
        AiMoveToFindingArguments args;
        args.target=state.movementPoint;args.property44=speed;args.property48=.5f*speed;
        args.tolerance=0;args.cacheZero=false;args.controls=mask(originalAiWaypointDriveControls(controls));args.behavior=behavior;
        args.breakCondition=originalAiPositionXZ({state.movementPoint.x,state.movementPoint.z},.5f*state.value34,
            [information=f.fire.information,currentHandle=f.fire.currentHandle]()->std::optional<V3>{
                const auto* current=information->lookup(call(currentHandle));if(!current)return {};
                const auto p=current->position();return V3{p[0],p[1],p[2]};
            });
        auto movement=call(s.createMoveToPoint,std::move(args));
        demand(bool(movement),"Original firing-point approach requires its MoveToFinding statement");
        serial->append(std::move(movement));
        if(state.weapon!=-1&&state.count!=0)serial->append(originalAiInfantryCreateFirePlan(state,behavior,f));
    }
    else{
        if(state.count==0)return {};
        serial->append(originalAiInfantryCreateFirePlan(state,behavior,f));
    }
    // Admitted WeaponFireArm::getId returns0; do not confuse it with slot.
    return std::make_shared<AiInfantryFireInfoPlan>(state.target,generatorFlag14,state.flags14[1],0,serial,behavior);
}
}
