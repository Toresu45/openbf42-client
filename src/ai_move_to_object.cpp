// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_move_to_object.hpp"
#include "ai_path_geometry.hpp"
#include "ai_start_avoidance.hpp"
#include "ai_strategic_radius.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"MoveToObject requires its actual original provider");return f(std::forward<A>(a)...);
}
V3 position(const AiLiveInformation& info){auto p=info.position();return {p[0],p[1],p[2]};}
float square(AiMapPoint a,AiMapPoint b){const float x=a[0]-b[0],z=a[1]-b[1];return std::fma(x,x,z*z);}
uint32_t word(float f){demand(std::isfinite(f)&&double(f)>=INT32_MIN&&double(f)<2147483648.,
    "Native MoveToObject guard: invalid MapPos conversion");return uint32_t(int32_t(f));}
}
AiMoveToObjectFindingPlan::AiMoveToObjectFindingPlan(AiMoveToObjectFindingArguments args,
    AiPathInitialization& initialization,AiPathProgress& progress,AiPathSmoothing& smoothing,
    const AiPathfindingSetup& navigation,AiPathPhysicalProviders physical,
    AiMoveToObjectServices services,const std::function<float()>& random):AiPlanStatement(args.behavior),
    initialization_(initialization),progress_(progress),smoothing_(smoothing),navigation_(navigation),
    physical_(std::move(physical)),services_(std::move(services)),random_(random),pose_(random),arguments_(std::move(args)),
    minimumDistance_(arguments_.minimumDistance){
    demand(bool(arguments_.breakCondition),"MoveToObject lacks original break condition");
    // fcmpo/ble tests !GT, retaining unordered values.
    if(minimumDistance_>arguments_.range)minimumDistance_=arguments_.range;
    const auto* own=call(services_.movement.information);auto target=call(services_.target,arguments_.target);
    if(!own||!target)return;
    initialize();if(valid_)nextPoint();
}
bool AiMoveToObjectFindingPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
void AiMoveToObjectFindingPlan::initialize(){
    const auto& m=services_.movement;const auto* own=call(m.information);
    if(!own){valid_=false;return;}
    auto target=call(services_.target,arguments_.target);if(!target){valid_=false;return;}
    auto targetValid=target->mobileValidPosition;
    if(!targetValid&&!call(target->isPrimary))targetValid=call(target->primaryMobile);
    float tolerance=__FLT_MAX__;
    if(target->radius)tolerance=0x1.19999ap+0f*target->radius();
    demand(call(m.hasMobile,*own),"MoveToObject init requires actual own Mobile");
    const float z=position(*own).z;const float x=position(*own).x;
    AiMapPoint from{x,z};
    auto type=[&]{const int t=call(services_.searchType);demand(t>=0&&size_t(t)<navigation_.vehicles().size(),"Unadmitted MoveToObject navigation type");return t;};
    if(!navigation_.isValidPosition(type(),from)){
        V3 retained{};
        if(!call(services_.ownValidPosition,retained)){valid_=false;return;}
        from={retained.x,retained.z};
    }
    const auto targetPosition=call(target->position);const AiMapPoint to{targetPosition.x,targetPosition.z};
    const float distance=float(std::sqrt(double(square(to,from))));
    auto map=[&]()->const AiCellMap&{const auto vehicle=navigation_.localVehicle(size_t(type()));return vehicle.map->level(vehicle.minimumLevel);};
    if(!(distance>minimumDistance_)){
        const float forwardZ=own->transformation().columns[2].z;
        const float forwardX=own->transformation().columns[2].x;
        (void)std::sqrt(double(std::fma(forwardX,forwardX,forwardZ*forwardZ))); // discarded retail call
        const AiMapPoint back{from[0]+-(forwardX*arguments_.range),from[1]+-(forwardZ*arguments_.range)};
        AiMapPoint clipped{};
        if(originalAiMapTrace(map(),from,back,&clipped)&&minimumDistance_<=float(std::sqrt(double(square(to,clipped)))))goal_={clipped[0],0,clipped[1]};
        else {
            std::vector<AiMapPosition> candidates;
            (void)originalAiStrategicPositionsWithinRadius(navigation_,type(),
                {word(from[0]),0,word(from[1])},arguments_.range,candidates);
            const AiMapPoint toward{to[0]-from[0],to[1]-from[1]};
            const float length=float(std::sqrt(double(std::fma(toward[0],toward[0],toward[1]*toward[1]))));
            if(length<.001f||candidates.empty()){valid_=false;return;}
            const float inverse=1.f/length;
            const AiMapPoint direction{toward[0]*inverse,toward[1]*inverse};
            const float minimumSquared=minimumDistance_*minimumDistance_,denominator=5.f*minimumSquared;
            float best=0;std::optional<AiMapPosition> selected;
            for(const auto& p:candidates){
                const AiMapPoint candidate{float(int32_t(p.x)),float(int32_t(p.z))};
                const float separation=square(to,candidate);
                if(!(separation>minimumSquared))continue;
                const AiMapPoint delta{candidate[0]-from[0],candidate[1]-from[1]};
                const float distance=float(std::sqrt(double(std::fma(delta[0],delta[0],delta[1]*delta[1]))));
                const float scale=1.f/distance;
                const AiMapPoint normalized{delta[0]*scale,delta[1]*scale};
                float weight=separation/denominator;
                if(weight<0)weight=0;else if(weight>1)weight=1;
                const float dot=std::fma(normalized[0],direction[0],normalized[1]*direction[1]);
                const float score=float(std::fabs(double(1.f-dot)))*weight;
                if(score>best){best=score;selected=p;}
            }
            if(!selected){valid_=false;return;}
            goal_={float(int32_t(selected->x)),0,float(int32_t(selected->z))};
        }
    }else if(navigation_.isValidPosition(type(),to))goal_=targetPosition;
    else {
        bool retained=false;
        if(targetValid&&targetValid(goal_))retained=navigation_.isValidPosition(type(),{goal_.x,goal_.z});
        if(!retained||square(to,{goal_.x,goal_.z})>arguments_.range*arguments_.range){
            AiMapPoint found{};
            if(originalAiMapTraceValidPoint(map(),to,from,found)&&square(found,to)<=arguments_.range*arguments_.range)goal_={found[0],0,found[1]};
            else {
                const auto near=originalAiNearStrategicPosition(navigation_,type(),{word(to[0]),0,word(to[1])},random_);
                if(!near||!originalAiMapTraceValidPoint(map(),to,{float(int32_t(near->x)),float(int32_t(near->z))},found)||
                    !(square(found,to)<=arguments_.range*arguments_.range)){valid_=false;return;}
                goal_={found[0],0,found[1]};
            }
        }
    }
    reached_=false;
    if(arguments_.range<tolerance)tolerance=arguments_.range;
    valid_=initialization_.initialize(goal_,arguments_.cacheTwo?2:3,tolerance);
}
void AiMoveToObjectFindingPlan::nextPoint(){
    AiMapPosition p{};valid_=smoothing_.next(reached_,p);
    // Retail copies an unwritten point after failure; valid prevents its use.
    if(valid_)second_={float(int32_t(p.x)),float(int32_t(p.z))};
}
bool AiMoveToObjectFindingPlan::update(AiPlanContext& context){
    if(!call(services_.movement.information)||!call(services_.target,arguments_.target)){valid_=false;return false;}
    if(arguments_.reinitializeCondition&&arguments_.reinitializeCondition(context)){
        if(!reinitializeWasTrue_||originalAiReachedEndOfPath(progress_.active())){reinitializeWasTrue_=true;initialize();}
    }else reinitializeWasTrue_=false;
    if(!valid_)return false;
    const bool result=progress_.update(physical_);nextPoint();return result;
}
bool AiMoveToObjectFindingPlan::fullEntry(AiPlanContext& context,AiPlanFlow& flow,bool tracked,bool wheeled){
    if(arguments_.breakCondition(context)){flow={true,true};return true;}
    flow.done=false;const auto& s=services_.movement;const auto* own=call(s.information);
    if(!own||!call(s.hasMobile,*own)||((tracked||wheeled)&&(own->flags&0x25u)!=0x25u)){flow={false,true};return true;}
    if(wheeled&&!call(services_.target,arguments_.target)){flow={false,true};return true;}
    if(!call(s.physicsEnabled,*own))call(s.enablePhysics,*own);
    auto target=call(services_.target,arguments_.target);if(!target){flow={false,true};return true;}
    auto current=wheeled?V3{}:position(*own);(void)update(context);flow.proceed=valid_;
    if(!valid_){flow.done=true;return true;}
    const auto targetPosition=call(target->position);
    const V3 difference=targetPosition-position(*own);
    (void)std::sqrt(double(std::fma(float(difference.z),float(difference.z),std::fma(float(difference.x),float(difference.x),float(difference.y*difference.y)))));
    if(wheeled)current=position(*own);
    const float x=second_[0]-current.x,z=second_[1]-current.z;
    const float distance=float(std::sqrt(double(std::fma(x,x,z*z))));
    if(distance<progress_.removalDistance(physical_)){
        if(tracked||wheeled){
            AiResetControlsPlan reset(true,false,false,0);originalAiGroundVehicleResetEntry(reset,context,flow);flow.done=false;
        }else{originalAiInfantryResetControls(context.input,true,false,false);flow.proceed=true;}
        return true;
    }
    demand(distance!=0&&std::isfinite(distance),"Native MoveToObject guard: invalid normalized direction");
    const float inverse=1.f/distance;const AiDirection direction{x*inverse,0,z*inverse};
    if(wheeled){
        flow.proceed=call(s.fullCarDrive,*own,std::array<float,2>{direction[0],direction[2]},status_,context.input);
        return true;
    }
    if(tracked){
        flow.proceed=call(s.fullTrackedDrive,*own,std::array<float,2>{direction[0],direction[2]},status_,speedHistory_,context.input,false);
        return true;
    }
    const float speed=call(s.mobileMaximumSpeed,*own);const auto& camera=call(s.cameraWorld);(void)own->transformation();
    AiCameraBasis basis;for(unsigned i=0;i<3;++i){basis.right[i]=camera.columns[0][i];basis.up[i]=camera.columns[1][i];basis.forward[i]=camera.columns[2][i];}
    const auto controls=call(s.controlTemplate,*own);const float yaw=call(s.cameraRelativeYaw,*own);
    const auto steering=originalAiInfantryControlTowardsDirection(direction,basis,yaw,controls,speed,context.input);
    flow.proceed=true;
    const auto p=position(*own);const double time=call(s.time);const float level=call(s.controlLevel),attackers=call(s.attackerStrength);
    call(s.requestSoldierPose,pose_.compute(attackers,level,time,p,s.waterLevel,s.terrainHeight));
    status_=unsigned(steering.turnBeforeMoving);return true;
}
bool AiMoveToObjectFindingPlan::fullBoatEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(arguments_.breakCondition(context)){flow={true,true};return true;}
    const auto& s=services_.movement;
    const auto* own=call(s.information);
    if(!own||(own->flags&5u)!=5u){flow={false,true};return true;}
    auto target=call(services_.target,arguments_.target);
    if(!target){flow={true,true};return true;}
    if(!call(s.physicsEnabled,*own))call(s.enablePhysics,*own);
    (void)own->position();
    update(context);
    if(!valid_){flow={false,true};return true;}
    (void)own->position();
    (void)call(target->position);
    const auto current=own->position();
    const float dx=second_[0]-current[0],dz=second_[1]-current[2];
    const float distance=float(std::sqrt(double(std::fma(dx,dx,dz*dz))));
    flow={true,false};
    if(distance<progress_.removalDistance(physical_)){
        AiResetControlsPlan reset(true,false,false,0);
        originalAiBoatResetEntry(reset,context,flow);
        flow.done=false;
    }else{
        demand(distance>0&&std::isfinite(distance),"BoatMoveToObject requires a finite path direction");
        const float inv=1.f/distance;
        flow.proceed=call(s.fullBoatDrive,*own,std::array<float,2>{dx*inv,dz*inv},status_,speedHistory_,context.input);
    }
    return true;
}
bool originalAiBoatMoveToObjectEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* plan=dynamic_cast<AiMoveToObjectFindingPlan*>(&statement);
    demand(plan,"BoatMoveToObject requires object movement");
    return plan->fullBoatEntry(context,flow);
}
bool originalAiCarMoveToObjectEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* p=dynamic_cast<AiMoveToObjectFindingPlan*>(&statement);demand(p,"CarMoveToObject requires object movement");return p->fullEntry(context,flow,false,true);
}
bool originalAiTrackedMoveToObjectEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* p=dynamic_cast<AiMoveToObjectFindingPlan*>(&statement);demand(p,"TankMoveToObject requires object movement");return p->fullEntry(context,flow,true);
}
bool originalAiInfantryMoveToObjectEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* p=dynamic_cast<AiMoveToObjectFindingPlan*>(&statement);demand(p,"MoveToObject entry requires admitted Finding plan");return p->fullEntry(context,flow,false);
}
}
