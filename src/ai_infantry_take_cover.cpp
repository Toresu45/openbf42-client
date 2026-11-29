// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_take_cover.hpp"
#include "ai_infantry_fire_plan.hpp"
#include "ai_cover_runtime.hpp"
#include "ai_cover_selection.hpp"
#include "collision_transform.hpp"
#include <limits>
#include "ai_plan_combiners.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"Missing original infantry TakeCover provider");return f(std::forward<A>(a)...);
}
V3 position(const AiFireTargetInformation& i){
    demand(bool(i.real)!=bool(i.known),"TakeCover requires one actual Real/Known generation");
    const auto p=i.real?i.real->position():i.known->position();return {p[0],p[1],p[2]};
}
const ObjectNode* object(const AiFireTargetInformation& i){
    demand(bool(i.real)!=bool(i.known),"TakeCover requires one actual Real/Known generation");
    return i.real?i.real->object:&i.known->object();
}
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
float square(V3 v){return dot(v,v);}
}
AiMapPoint originalAiTakeCoverPortalDestination(const AiCoverObject& cover,const M4& transform,V3 danger,
    const AiPathfindingSetup& navigation,int searchType){
    const V3 local=originalTransformPoint(originalRigidInverse(transform),danger);
    float best=-std::numeric_limits<float>::max();uint32_t selected=0,index=0;
    for(;index<cover.portalCount();++index){
        demand(index<cover.shared().cachedPortalCount(),"Instance portal lacks a center/normal in its shared Cover template");
        V3 direction=local-cover.portalCenter(index);const float n=square(direction);
        if(!(std::fabs(n-1.f)<0x1p-23f)){
            if(std::fabs(n)<0x1p-23f)direction={0,0,0};
            else direction*=1.f/float(std::sqrt(double(n)));
        }
        const float distance=dot(cover.portalNormal(index),direction);
        if(distance>best){selected=index;best=distance;}
    }
    const V3 center=originalTransformPoint(transform,cover.portalCenter(selected));
    const V3 normal=originalTransformDirection(transform,cover.portalNormal(selected));
    AiMapPoint projection{},destination{};
    // 0x6b6b88: this is an absolute endpoint, even far from the map origin.
    if(!originalAiCoverTraceValidPoint(navigation,searchType,{center.x,center.z},
        {-2.f*normal.x,-2.f*normal.z},projection))return destination;
    const V3 perpendicular{normal.z,0,-normal.x};
    const bool right=(-dot(perpendicular,center)+dot(perpendicular,danger))>0.f;
    // Retail passes its post-loop cursor (0x6b6c5c/6cfc). A shared cache
    // initialized by another mesh can contain that entry. Otherwise retail
    // reads allocator residue. Use this portal's authored width on that side.
    const uint32_t extentIndex=index<cover.shared().cachedPortalCount()?index:selected;
    const float extent=right?cover.portalXZExtentR(extentIndex):cover.portalXZExtentL(extentIndex);
    const V3 goal=center+(perpendicular*2.f)*extent;
    const auto vehicle=navigation.localVehicle(size_t(searchType));
    (void)originalAiMapTrace(vehicle.map->level(vehicle.minimumLevel),projection,{goal.x,goal.z},&destination);
    return destination;
}
namespace {
int32_t integer(float f){
    demand(std::isfinite(f)&&double(f)>=INT32_MIN&&double(f)<2147483648.,"Native TakeCover guard: invalid original map-coordinate conversion");return int32_t(f);
}
std::optional<V3> targetPosition(uint32_t h,const AiTakeCoverResolve& resolve){
    const auto* target=call(resolve,h);if(!target)return {};return position(*target);
}
void clear(const AiInfantryTakeCoverPlanServices& s){if(s.clearDebugger)s.clearDebugger();call(s.clearContext);}
}
void originalAiInfantryTakeCoverInitialize(AiInfantryTakeCoverGeneratorState& s,V3 danger,std::optional<V3> cover,uint32_t handle){
    s.cover=handle;s.coverPosition=cover;s.dangerPosition=danger;s.dangerIsObject=false;s.initiated=true;
}
void originalAiInfantryTakeCoverInitialize(AiInfantryTakeCoverGeneratorState& s,uint32_t danger,std::optional<V3> cover,uint32_t handle,const AiTakeCoverResolve& resolve){
    s.cover=handle;s.coverPosition=cover;s.danger=danger;s.dangerIsObject=true;
    const auto p=targetPosition(danger,resolve);if(!p){s.initiated=false;return;}
    s.dangerPosition=*p;s.initiated=true;
}
AiTakeCoverInfoPlan::AiTakeCoverInfoPlan(V3 p,std::shared_ptr<AiPlanStatement> c,int b):
    AiPlanStatement(b),dangerIsObject(false),danger(UINT32_MAX),dangerPosition(p),child(std::move(c)){
    demand(bool(child),"Original TakeCover info wrapper requires its child");
}
AiTakeCoverInfoPlan::AiTakeCoverInfoPlan(uint32_t h,const AiTakeCoverResolve& resolve,std::shared_ptr<AiPlanStatement> c,int b):
    AiPlanStatement(b),dangerIsObject(true),danger(h),dangerPosition(targetPosition(h,resolve)),child(std::move(c)){
    demand(bool(child),"Original TakeCover info wrapper requires its child");
}
bool AiTakeCoverInfoPlan::executeDefault(AiPlanContext& c,AiPlanFlow& f){return c.interpreter.execute(*child,c,f);}
AiTakeCoverSearchRectangle originalAiTakeCoverSearchRectangle(V3 own,V3 danger){
    const V3 direction=danger-own;float x=direction.x,z=direction.z;
    const float n=std::fma(x,x,float(z*z));
    // These are the raw PPC !LT branches; NaN eventually reaches the explicit
    // native integer-conversion boundary instead of undefined C++ conversion.
    if(!(std::abs(float(n-1.f))<0x1p-23f)){
        if(std::abs(n)<0x1p-46f)x=z=0;
        else{const float scale=1.f/float(std::sqrt(double(n)));x*=scale;z*=scale;}
    }
    const int32_t px=integer(own.x),pz=integer(own.z);AiTakeCoverSearchRectangle r{px,pz,px,pz};
    if(std::abs(x)>0x1.6a09e6p-1f){
        r.lowZ=integer(float(pz)-50.f);r.highZ=integer(float(pz)+50.f);
        if(x>=0)r.lowX=integer(float(px)-100.f);else r.highX=integer(float(px)+100.f);
    }else{
        r.lowX=integer(float(px)-50.f);r.highX=integer(float(px)+50.f);
        if(z>=0)r.lowZ=integer(float(pz)-100.f);
        if(!(z>=0))r.highX=integer(float(r.highX)+100.f);
    }
    return r;
}
V3 originalAiTakeCoverTerrainDestination(V3 own,V3 danger,int type,const AiPathfindingSetup& navigation,
    const AiWorldMapSettings& settings,const std::function<float(float,float)>& terrain){
    auto r=originalAiTakeCoverSearchRectangle(own,danger);float lowest=call(terrain,float(own.x),float(own.z));
    if(r.lowX<0)r.lowX=0;if(r.lowZ<0)r.lowZ=0;
    if(float(r.highX)>settings.x)r.highX=integer(settings.x);
    if(float(r.highZ)>settings.z)r.highZ=integer(settings.z);
    V3 result=own;
    // Widen iteration only to avoid C++ signed overflow at an invalid huge map
    // boundary. Coordinates admitted to original MapPos remain int32 values.
    for(int64_t z=r.lowZ;z<r.highZ;z+=4)for(int64_t x=r.lowX;x<r.highX;x+=4){
        const float px=float(x),pz=float(z);if(!navigation.isValidPosition(type,{px,pz}))continue;
        const float height=call(terrain,px,pz);
        if(height<lowest){lowest=height;result={px,height,pz};}
        // VectorTraits3::clip0x82231c is exactly blr on this retail executable.
    }
    return result;
}
std::shared_ptr<AiPlanStatement> originalAiInfantryTakeCoverPlan(AiInfantryTakeCoverGeneratorState& state,
    int behavior,AiBotPlanState& bot,const AiInfantryTakeCoverPlanServices& s){
    const auto& aim=s.conditions.aim;
    if(!state.initiated){clear(s);bot.plan.reset();return {};}
    if(!bot.invalid){
        demand(bool(bot.plan),"Original TakeCover hasPlan with no current plan");
        if(bot.plan->behaviorId==behavior&&bot.plan->id()==14&&bot.plan->infoType()==6){
            const auto* prior=dynamic_cast<const AiTakeCoverInfoPlan*>(bot.plan.get());demand(prior,"Unsupported original TakeCover info wrapper");
            if(state.dangerIsObject&&prior->dangerIsObject){
                const auto* next=call(aim.resolve,state.danger);const auto* old=call(aim.resolve,prior->danger);
                if(next&&old&&object(*next)==object(*old)){
                    demand(prior->dangerPosition.has_value(),"Native TakeCover guard: original object wrapper has no initialized position");
                    if(square(position(*old)-*prior->dangerPosition)<1.f)return bot.plan;
                }
            }else if(!state.dangerIsObject&&!prior->dangerIsObject){
                demand(prior->dangerPosition.has_value(),"Original fixed TakeCover wrapper lost its position");
                if(square(state.dangerPosition-*prior->dangerPosition)<9.f)return bot.plan;
            }
        }
    }
    // Rebuild releases the old plan BEFORE debugger/context. Cancellation
    // above deliberately clears context first, matching the original split.
    bot.plan.reset();clear(s);
    demand(s.look.information,"TakeCover requires actual Information manager");
    const auto* own=s.look.information->lookup(call(s.look.currentHandle));if(!own)return {};
    demand(s.look.control&&aim.mobile,"TakeCover requires actual Control/Mobile owners");
    if(!s.look.control->hasInformation(*own)||!aim.mobile->hasInformation(*own))return {};
    const auto cover=call(s.resolveCover,state.cover);
    if(cover&&(!cover->physical||!cover->cover))return {};
    V3 danger=state.dangerPosition;
    if(state.dangerIsObject){const auto p=targetPosition(state.danger,aim.resolve);if(!p)return {};danger=*p;}
    demand(s.navigation,"TakeCover requires loaded original navigation");
    const auto p=own->position();const V3 ownPosition{p[0],p[1],p[2]};
    V3 destination;float selectedRadius=0;
    if(cover){
        demand(cover->runtime,"Selected TakeCover requires actual Cover runtime; no terrain fallback admitted");
        const auto* selected=call(aim.resolve,state.cover);
        demand(selected&&object(*selected)==&cover->runtime->owner(),
            "Selected TakeCover runtime does not match the actual Information generation");
        demand((selected->real?selected->real->handle:selected->knownHandle)==state.cover,
            "Selected TakeCover resolver returned a different Information generation");
        const int type=aim.mobile->searchType(own->handle);
        demand(type>=0,"Native selected-Cover guard: trace has no -1 search-type fallback");
        AiMapPoint projected{};
        if(cover->runtime->portalCount()){
            const auto& transform=selected->real?selected->real->transformation():selected->known->transformation();
            projected=originalAiTakeCoverPortalDestination(*cover->runtime,transform,danger,*s.navigation,type);
        }else{
            auto target=call(s.coverSampleTarget,state.cover);
            demand(call(target.object)==&cover->runtime->owner(),"Selected Cover sampler lost actual AIObject owner");
            demand(s.sampleTraversal&&s.sampleBindings&&s.sampleWorkspace,
                "Selected Cover requires actual shared Environment geometry sampler");
            AiObjectSightSamplePoint sample;
            originalAiObjectSightSample(target,V3{0,0,0},*s.sampleTraversal,*s.sampleBindings,
                *s.sampleWorkspace,s.sharedUniform,sample);
            const auto vehicle=s.navigation->localVehicle(size_t(type));
            demand(vehicle.map,"Selected Cover requires loaded minimum-level navigation map");
            // 0x6b6e98/0x6b6ea0 read the saved selector point (+0x10), not
            // ownPosition. Only this branch consumes those possibly unwritten words.
            demand(state.coverPosition.has_value(),"Native selected-Cover guard: original trace consumes an unwritten cover position");
            // 0x6b6eec ignores trace's boolean and copies its output regardless.
            (void)originalAiMapTrace(vehicle.map->level(vehicle.minimumLevel),
                {state.coverPosition->x,state.coverPosition->z},{sample.world.x,sample.world.z},&projected);
        }
        destination={projected[0],0,projected[1]};
        const float speed=aim.mobile->maximumSpeed(own->handle);
        selectedRadius=speed<4.f?4.f:.5f*speed; // This is not max(4,speed/2).
        const auto discardedPosition=own->position();
        (void)float(std::sqrt(double(square(danger-V3{discardedPosition[0],discardedPosition[1],discardedPosition[2]}))));
    }else{
        demand(s.worldMapSettings,"TakeCover terrain search requires original world-map settings");
        destination=originalAiTakeCoverTerrainDestination(ownPosition,danger,aim.mobile->searchType(own->handle),
            *s.navigation,*s.worldMapSettings,s.terrainHeight);
    }
    const auto never=[](AiPlanContext&){return false;};const auto always=[](AiPlanContext&){return true;};
    auto serial=std::make_shared<AiSerialPlan>(behavior);std::shared_ptr<AiPlanStatement> look;
    AiPlanCondition aligned;
    const auto lookMask=[&]{return uint64_t(int64_t(originalAiFireLookControls(s.look.control->property(own->handle))));};
    if(state.dangerIsObject){
        auto item=std::make_shared<AiLookAtObjectPlan>(aim,state.danger,0x1.becde6p-3f,never,lookMask(),behavior);
        aligned=originalAiLookDeviationCondition(item,0x1.adb7e4p+9f,true,s.conditions);look=item;
    }else{
        V3 origin=ownPosition;if(cover){const auto v=own->position();origin={v[0],v[1],v[2]};}
        auto item=std::make_shared<AiLookInDirectionPlan>(s.look,danger-origin,12.5f,never,lookMask(),behavior);
        aligned=originalAiLookDirectionDeviation(item,0x1.66193ep+9f,true);look=item;
    }
    serial->append(std::make_shared<AiWhilePlan>(originalAiNotCondition(aligned),look,behavior));
    if(cover){
        auto reset=std::make_shared<AiResetControlsPlan>(true,false,true,behavior);
        auto movingTogether=std::make_shared<AiParallelPlan>(behavior,false);
        AiMoveToSoldierPose dynamicPose(1,3,5,2,0,5,s.sharedUniform);
        auto pose=std::make_shared<AiWaypointPosePlan>(behavior,std::move(dynamicPose),s.pose,false);
        demand(s.pathProgress,"Selected Cover requires actual BotMain path progress");
        AiMoveToFindingArguments args;args.target=destination;
        args.property44=aim.mobile->maximumSpeed(own->handle);args.property48=aim.mobile->maximumSpeed(own->handle);
        args.tolerance=0;args.controls=uint64_t(int64_t(originalAiWaypointDriveControls(s.look.control->property(own->handle))));
        args.behavior=behavior;args.cacheZero=false;
        const float radiusSquared=selectedRadius*selectedRadius;
        args.breakCondition=[destination,radiusSquared,progress=s.pathProgress,information=s.look.information,current=s.look.currentHandle]{
            // Original Or(False, And(EndOfPath, PositionXZ)) preserves this
            // short circuit, including no position read before path completion.
            if(!originalAiReachedEndOfPath(progress->active()))return false;
            const auto* i=information->lookup(call(current));if(!i)return true;
            const auto p=i->position();const float x=p[0]-destination.x,z=p[2]-destination.z;
            return std::fma(x,x,float(z*z))<=radiusSquared;
        };
        auto movement=call(s.createMovement,std::move(args));demand(bool(movement),"Selected Cover movement allocation failed");
        movingTogether->append(pose);movingTogether->append(movement);
        auto choosePose=std::make_shared<AiParallelPlan>(behavior,false);
        const auto line=[&](int pose){return state.dangerIsObject?
            originalAiLineOfFireCondition(state.danger,false,pose,s.conditions):
            originalAiLineOfFireCondition(danger,false,pose,s.conditions);};
        auto standingExposed=line(1);
        auto stand=std::make_shared<AiWaypointPosePlan>(behavior,1,true,s.pose,s.sharedUniform);
        auto crouchingExposed=line(2);
        auto crouch=std::make_shared<AiWaypointPosePlan>(behavior,2,true,s.pose,s.sharedUniform);
        auto prone=std::make_shared<AiWaypointPosePlan>(behavior,3,true,s.pose,s.sharedUniform);
        auto lower=std::make_shared<AiIfPlan>(crouchingExposed,prone,crouch,behavior,false);
        choosePose->append(std::make_shared<AiIfPlan>(standingExposed,lower,stand,behavior,false));
        auto exposed=state.dangerIsObject?originalAiLineOfFireCondition(state.danger,false,s.conditions):
            originalAiLineOfFireCondition(danger,false,s.conditions);
        if(state.dangerIsObject)look=std::make_shared<AiLookAtObjectPlan>(aim,state.danger,.01f,never,lookMask(),behavior);
        else{const auto v=own->position();look=std::make_shared<AiLookInDirectionPlan>(s.look,danger-V3{v[0],v[1],v[2]},.01f,never,lookMask(),behavior);}
        serial->append(reset);serial->append(movingTogether);serial->append(choosePose);
        serial->append(std::make_shared<AiWhilePlan>(originalAiNotCondition(exposed),look,behavior));
        if(state.dangerIsObject)return std::make_shared<AiTakeCoverInfoPlan>(state.danger,aim.resolve,serial,behavior);
        return std::make_shared<AiTakeCoverInfoPlan>(danger,serial,behavior);
    }
    auto before=std::make_shared<AiWaypointPosePlan>(behavior,3,true,s.pose,s.sharedUniform);
    AiMoveToFindingArguments args;args.target=destination;
    args.property44=aim.mobile->maximumSpeed(own->handle);args.property48=aim.mobile->maximumSpeed(own->handle);
    args.tolerance=0;args.controls=uint64_t(int64_t(originalAiWaypointDriveControls(s.look.control->property(own->handle))));
    args.behavior=behavior;args.cacheZero=false;
    // BAPConPosition(Vector3,4) has only an own-position getter; its condition
    // needs no fabricated interpreter/context when called by MoveToFinding.
    args.breakCondition=[destination,information=s.look.information,current=s.look.currentHandle]{
        const auto* i=information->lookup(call(current));if(!i)return true;
        const auto p=i->position();return square(V3{p[0],p[1],p[2]}-destination)<=16.f;
    };
    auto movement=call(s.createMovement,std::move(args));demand(bool(movement),"Original TakeCover movement allocation failed");
    auto reset=std::make_shared<AiResetControlsPlan>(true,false,false,behavior);
    auto after=std::make_shared<AiWaypointPosePlan>(behavior,3,true,s.pose,s.sharedUniform);
    if(state.dangerIsObject)look=std::make_shared<AiLookAtObjectPlan>(aim,state.danger,.01f,never,lookMask(),behavior);
    else look=std::make_shared<AiLookInDirectionPlan>(s.look,danger-ownPosition,.01f,never,lookMask(),behavior);
    serial->append(before);serial->append(movement);serial->append(reset);serial->append(after);
    serial->append(std::make_shared<AiWhilePlan>(always,look,behavior));
    if(state.dangerIsObject)return std::make_shared<AiTakeCoverInfoPlan>(state.danger,aim.resolve,serial,behavior);
    return std::make_shared<AiTakeCoverInfoPlan>(danger,serial,behavior);
}
}
