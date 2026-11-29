// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_medium_boat.hpp"
#include "ai_infantry_avoid.hpp"
#include "ai_move_to_object.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... Args> decltype(auto) read(const F& provider,Args&&... args){
    demand(bool(provider),"Medium boat movement lacks its original runtime provider");
    return provider(std::forward<Args>(args)...);
}
constexpr float epsilon=std::numeric_limits<float>::epsilon();
float length2(V3 v){return std::fma(float(v.z),float(v.z),std::fma(float(v.x),float(v.x),float(v.y*v.y)));}
V3 normalized(V3 v,float n,float zeroCutoff){
    if(std::fabs(n-1.f)<epsilon)return v;
    if(std::fabs(n)<zeroCutoff)return V3{0,0,0};
    return v*(1.f/float(std::sqrt(double(n))));
}
V3 normalized(V3 v){return normalized(v,length2(v),epsilon);}
V3 crossed(V3 a,V3 b){
    return {std::fma(a.y,b.z,-float(a.z*b.y)),std::fma(a.z,b.x,-float(a.x*b.z)),std::fma(a.x,b.y,-float(a.y*b.x))};
}
float sign(float v){return v>0.f?1.f:(v<0.f?-1.f:0.f);}
V3 rotated(V3 v,float radians){
    const double angle=std::clamp(radians,-1000.f,1000.f);
    const float c=float(std::cos(angle)),s=float(std::sin(angle));
    return {std::fma(c,float(v.x),-float(s*v.z)),0,std::fma(s,float(v.x),float(c*v.z))};
}
struct MediumHeading {float speed,step;V3 forward;};
MediumHeading mediumHeading(const M4& transform,const AiMobileProperty& mobile,float speedFactor,float upY,float dx,float dz,
        V3 desired,double dt){
    const float fx=transform.columns[2].x,fz=transform.columns[2].z;
    const V3 old=normalized(V3{fx,0,fz},std::fma(fx,fx,fz*fz),epsilon*epsilon);
    const float dot=std::fma(float(old.x),dx,float(old.z*dz));
    const float right=std::fma(float(old.z),dx,float(-old.x*dz));
    constexpr float halfPi=1.5707963705062866f,pi=3.1415927410125732f;
    float angle=float(std::acos(double(std::clamp(right,-1.f,1.f))))-halfPi;
    if(dot<0.f)angle=std::fma(pi,sign(angle),-angle);
    const float speed=mobile.maxSpeed*(speedFactor*(upY*std::max(.2f,dot)));
    const float step=float(dt*speed);
    const float turn=std::max(.003926991019397974f,step/std::max(1.f,mobile.turnRadius));
    const V3 forward=(turn<6.2831854820251465f&&std::fabs(angle)>turn)?rotated(old,turn*sign(angle)):desired;
    return {speed,step,forward};
}
void followGround(const AiMoveToServices& s,const AiLiveInformation& info,const AiMobileProperty& mobile,
        V3& position,V3& forward,V3& up,V3& side){
    const float previousY=info.position()[1];
    const auto ground=read(s.medium.ground,float(position.x),float(position.z));
    position.y=previousY>ground.height&&previousY-ground.height>2.f*ground.fallStep?
        previousY-ground.fallStep:ground.height+mobile.lodHeight;
    up=ground.normal;side=normalized(crossed(up,forward));forward=normalized(crossed(side,up));
}

}
bool originalAiMediumBoatMovePoint(AiPlanContext& context,AiPlanFlow& flow,const AiMoveToServices& s,unsigned& status,
        bool usesPathfinding,const std::function<bool()>& shouldBreak,
        const std::function<std::array<float,2>(bool&)>& updateAndReadPoint,
        const std::function<float()>& removalDistance,const std::function<bool()>& reachedEnd,bool groundVehicle){
    if(read(shouldBreak)){flow.proceed=flow.done=true;return true;}
    flow.done=false;
    const auto* info=read(s.information);
    if(!info){flow.proceed=false;flow.done=true;return true;}
    const auto& m=s.medium;const auto& boat=s.mediumBoat;
    if(read(s.physicsEnabled,*info))read(m.disablePhysics,*info);
    AiPlanFlow resetFlow;AiResetControlsPlan reset(true,false,false,0);
    if(groundVehicle)originalAiGroundVehicleResetEntry(reset,context,resetFlow);else originalAiBoatResetEntry(reset,context,resetFlow);
    auto p=read(m.objectPosition,*info);const std::array<float,2> previous{p.x,p.z};
    const auto point=read(updateAndReadPoint,flow.proceed);
    if(!flow.proceed){flow.done=true;return true;}
    const float x=point[0]-p.x,z=point[1]-p.z;
    const float distance=float(std::sqrt(double(std::fma(x,x,float(z*z)))));
    if(distance<read(removalDistance)){flow.done=read(reachedEnd);return true;}
    if(!groundVehicle)read(boat.releaseFromSpawner,*info);
    const auto& mobile=read(m.mobileProperty,*info);
    const auto transform=read(m.objectTransform,*info);
    demand(distance!=0&&std::isfinite(distance),"Medium vehicle cannot normalize a zero-length movement segment");
    const float inverse=1.f/distance,dx=x*inverse,dz=z*inverse;
    const double dt=read(m.timeIncrease);
    auto [speed,step,forward]=mediumHeading(transform,mobile,groundVehicle?.6f:.9f,transform.columns[1].y,dx,dz,V3{x,0,z},dt);
    if(distance>=step){
        p.x=std::fma(speed,float(dt*dx),float(p.x));p.z=std::fma(speed,float(dt*dz),float(p.z));
    }else if(distance>.5f){p.x+=x;p.z+=z;}
    else{p.x=std::fma(.5f,float(transform.columns[2].x),float(p.x));p.z=std::fma(.5f,float(transform.columns[2].z),float(p.z));}
    forward=normalized(forward);
    if(!groundVehicle&&usesPathfinding&&!read(boat.validPosition,mobile.vehicleNumber,previous)&&
            !read(boat.validPosition,mobile.vehicleNumber,std::array<float,2>{p.x,p.z}))return true;
    V3 up,side;
    if(groundVehicle){
        followGround(s,*info,mobile,p,forward,up,side);
    }else{
        const float ground=read(boat.groundHeightAndNormal,float(p.x),float(p.z),up);
        const float water=read(s.waterLevel,float(p.x),float(p.z));
        if(water-mobile.lodHeight>ground){
            p.y=water+mobile.lodHeight;up=V3{0,1,0};side=crossed(up,forward);
        }else{
            p.y=std::fma(.5f,read(boat.physicalHeight,*info),ground);
            side=normalized(crossed(up,forward));forward=normalized(crossed(side,up));
        }
    }
    M4 pose=read(m.objectTransform,*info); // Original rereads all four homogeneous components.
    pose.columns[0].xyz=side;pose.columns[1].xyz=up;pose.columns[2].xyz=forward;pose.columns[3].xyz=p;
    read(m.setTransform,*info,pose);status=0;return true;
}
bool AiMoveToFindingPlan::mediumBoatEntry(AiPlanContext& c,AiPlanFlow& f,bool groundVehicle){
    return originalAiMediumBoatMovePoint(c,f,services_,status_,true,arguments_.breakCondition,
        [this](bool& valid){update();valid=valid_;return second_;},
        [this]{return progress_.removalDistance(physical_);},
        [this]{return originalAiReachedEndOfPath(progress_.active());},groundVehicle);
}
// EntryMoveToObjectMedium resolves the target after the physics/reset call and
// samples its own Information after updating the path. A stale target succeeds.
bool AiMoveToObjectFindingPlan::mediumVehicleEntry(AiPlanContext& c,AiPlanFlow& flow,bool boat){
    if(arguments_.breakCondition(c)){flow={true,true};return true;}
    flow.done=false;
    const auto& s=services_.movement;const auto* info=read(s.information);
    if(!info){flow={false,true};return true;}
    const auto& m=s.medium;
    if(read(s.physicsEnabled,*info))read(m.disablePhysics,*info);
    if(!boat){
        AiResetControlsPlan reset(true,false,false,0);AiPlanFlow ignored;
        originalAiGroundVehicleResetEntry(reset,c,ignored);
    }
    const auto target=read(services_.target,arguments_.target);
    if(!target){flow={true,true};return true;}
    (void)update(c);flow.proceed=valid_;
    if(!valid_){flow.done=true;return true;}
    const float z=info->position()[2],x=info->position()[0];
    (void)read(target->position);(void)info->position();
    const float deltaX=second_[0]-x,deltaZ=second_[1]-z;
    const float distance=float(std::sqrt(double(std::fma(deltaX,deltaX,deltaZ*deltaZ))));
    if(distance<progress_.removalDistance(physical_))return true;
    demand(distance!=0&&std::isfinite(distance),"Medium vehicle object entry cannot normalize its segment");
    auto pose=read(m.objectTransform,*info);
    const double dt=read(m.timeIncrease);
    const float inv=1.f/distance,dx=deltaX/distance,dz=deltaZ/distance;
    const auto& mobile=read(m.mobileProperty,*info);
    // The medium boat object entry reads its zero-initialized terrain normal
    // for the speed multiplier, before the terrain query populates it.
    auto [speed,step,forward]=mediumHeading(pose,mobile,.6f,boat?0.f:float(pose.columns[1].y),deltaX*inv,deltaZ*inv,V3{dx,0,dz},dt);
    auto p=read(m.objectPosition,*info);
    if(distance>=step){
        p.x=std::fma(speed,float(dt*dx),float(p.x));p.z=std::fma(speed,float(dt*dz),float(p.z));
    }else{p.x+=deltaX;p.z+=deltaZ;}
    V3 up,side;
    if(boat){
        const float ground=read(s.mediumBoat.groundHeightAndNormal,float(p.x),float(p.z),up);
        const float water=read(s.waterLevel,float(p.x),float(p.z));
        const V3 previousForward=pose.columns[2].xyz;
        if(water-mobile.lodHeight>ground){
            p.y=water+mobile.lodHeight;up={0,1,0};side=crossed(up,previousForward);
        }else{
            p.y=std::fma(.5f,read(s.mediumBoat.physicalHeight,*info),ground);
            side=normalized(crossed(up,previousForward));forward=normalized(crossed(side,up));
        }
    }else followGround(s,*info,mobile,p,forward,up,side);
    pose.columns[0].xyz=side;pose.columns[1].xyz=up;pose.columns[2].xyz=forward;pose.columns[3].xyz=p;
    read(m.setTransform,*info,pose);status_=0;return true;
}
bool originalAiMediumGroundObjectEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){
    auto* p=dynamic_cast<AiMoveToObjectFindingPlan*>(&s);demand(p,"MoveToObjectMedium requires object movement");return p->mediumVehicleEntry(c,f,false);
}
bool originalAiMediumBoatObjectEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* plan=dynamic_cast<AiMoveToObjectFindingPlan*>(&statement);
    demand(plan,"MoveToObjectMediumBoat requires object movement");
    return plan->mediumVehicleEntry(context,flow,true);
}
static bool vehiclePoint(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f,bool groundVehicle){
    if(auto* finding=dynamic_cast<AiMoveToFindingPlan*>(&s))return finding->mediumBoatEntry(c,f,groundVehicle);
    auto* direct=dynamic_cast<AiMoveToDirectPlan*>(&s);
    demand(direct,"MoveToMediumBoat requires a point movement statement");return direct->mediumBoatEntry(c,f,groundVehicle);
}
bool originalAiMediumBoatPointEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){return vehiclePoint(s,c,f,false);}
bool originalAiMediumGroundVehiclePointEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){return vehiclePoint(s,c,f,true);}
}
