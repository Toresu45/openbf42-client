// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_full_boat.hpp"
#include "ai_infantry_avoid.hpp"
#include "ai_vehicle_mobile.hpp"
#include "ai_waypoint_orders.hpp"
#include "ai_vehicle_control.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
constexpr float radians2=0.03490658476948738f,radians15=0.2617993950843811f,
    radians30=0.5235987901687622f,radians50=0.8726646304130554f,halfPi=1.5707963705062866f;
float sign(float n){return n>0?1.f:(n<0?-1.f:0.f);}
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
void set(AiPlayerInput& input,unsigned id,float value){if(input.admits(id))input.values[id]=value;}
float logResponse(float value){
    return sign(value)*float(std::log10(double(std::fma(9.f,std::fabs(value),1.f))));
}
float speedFraction(int32_t level,int32_t minimum,float angle){
    if(level<=minimum){
        if(angle>radians30)return .3f;
        if(angle>radians15)return .4f;
        return angle>radians2?.5f:.4f;
    }
    if(level==minimum+1){
        if(angle>radians50)return .4f;
        return angle>radians15?.6f:1.f;
    }
    if(angle>radians50)return .6f;
    return angle>radians30?.8f:1.f;
}
std::array<float,2> normalized(std::array<float,2> v){
    const float n=std::fma(v[0],v[0],v[1]*v[1]);
    constexpr float epsilon=std::numeric_limits<float>::epsilon();
    if(std::fabs(n-1.f)>=epsilon){
        if(n<epsilon*epsilon)return {};
        const float scale=1.f/float(std::sqrt(double(n)));
        v={v[0]*scale,v[1]*scale};
    }
    return v;
}
std::array<float,2> rightOf(std::array<float,2> facing){return normalized({facing[1],-facing[0]});}
void pivot(float alignment,float lateral,float forwardSpeed,AiPlayerInput& input){
    set(input,0,0);
    const auto oldThrottle=input.get(3);
    if(alignment>.996f){
        const float speed=std::fabs(forwardSpeed);
        if(speed>1.f)set(input,3,-sign(forwardSpeed));
        else set(input,3,speed>.03f?-logResponse(forwardSpeed):0.f);
    }else{
        float throttle=oldThrottle;
        if(std::fabs(forwardSpeed)>3.f)throttle=-sign(forwardSpeed);
        else if(std::fabs(oldThrottle)!=1.f)throttle=sign(forwardSpeed);
        set(input,3,throttle);
        set(input,0,sign(forwardSpeed)*sign(lateral));
    }
}
}
void originalAiFullBoatSpeedControl(const AiLiveInformation& info,const AiObjectMobile& mobile,
        const AiVehicleControl& control,const AiPathfindingSetup& navigation,const std::function<void()>& release,
        std::array<float,2> direction,AiBoatActionDecision decision,float requestedSpeed,unsigned status,
        AiBoatSpeedHistory& history,AiPlayerInput& input){
    const auto h=info.handle;
    const float speed=mobile.speedMagnitude(h);
    (void)mobile.speed(h);
    const auto angular=mobile.rotationalSpeed(h);
    const float yawRate=dot(angular,info.transformation().columns[1].xyz);
    const auto forward=info.transformation().columns[2].xyz;
    const std::array<float,2> facing{float(forward.x),float(forward.z)};
    const auto right=rightOf(facing);
    const int type=mobile.property(h).vehicleNumber;
    const auto vehicle=navigation.localVehicle(size_t(type));
    auto point=info.position();
    int32_t level=int32_t(vehicle.minimumLevel);
    if(navigation.isValidPosition(type,{point[0],point[2]})){
        point=info.position(); // getLevel(Pos3) truncates a temporary MapPos, rounded to the cell by getLandLevel.
        AiMapPosition pos{uint32_t(int32_t(point[0])),0,uint32_t(int32_t(point[2]))};
        level=vehicle.landLevel(pos);
    }
    const float angle=std::fabs(decision.steeringAngle);
    demand(bool(release),"Full boat movement requires the original spawner release");
    release();
    if(decision.speedSign==0.f||(status==0&&angle>radians30)){
        const float ahead=std::fma(facing[0],direction[0],facing[1]*direction[1]);
        const float lateral=std::fma(right[0],direction[0],right[1]*direction[1]);
        const auto velocity=mobile.speed(h); // The original resamples live motion after release.
        pivot(ahead,lateral,dot(velocity,info.transformation().columns[2].xyz),input);
        return;
    }
    const float limit=mobile.property(h).maxSpeed*speedFraction(level,int32_t(vehicle.minimumLevel),angle);
    const float target=std::min(requestedSpeed,limit)*decision.speedSign;
    // simpleReg overwrites this value using both errors, independently rounded by PPC fsubs.
    (void)input.get(control.property(h).controls[0]);
    const float throttle=std::clamp(float(target-speed)-float(history.previousSpeed-speed),-1.f,1.f);
    const float turn=decision.speedSign==decision.referenceSign?decision.steeringAngle:-decision.steeringAngle;
    const float sine=float(std::sin(double(std::clamp(turn,-halfPi,halfPi))));
    const float steer=std::clamp(std::fma(-.1f,std::clamp(yawRate,-1.f,1.f),sine),-1.f,1.f);
    history.previousFacing=facing;
    history.previousSpeed=speed;
    set(input,0,logResponse(steer));
    set(input,3,throttle);
}
namespace {
using Point=std::array<float,2>;
Point delta(Point a,Point b){return {a[0]-b[0],a[1]-b[1]};}
float dot2(Point a,Point b){return std::fma(a[0],b[0],a[1]*b[1]);}
struct BoatRay {Point end;float length;};
// CommonControls at 62dfa8 limits a ray against each remembered Physical sphere.
// An overlap is traversable only when moving towards the nearer exit.
std::optional<BoatRay> clearance(Point start,Point end,float ownRadius,const AiBoatObstacles& obstacles){
    const auto vector=delta(end,start);
    float distance=float(std::sqrt(double(dot2(vector,vector))));
    if(distance<ownRadius)return {};
    const float inverse=1.f/distance;
    const Point direction{vector[0]*inverse,vector[1]*inverse};
    std::vector<uint32_t> handles;obstacles.enumerate(handles);
    for(auto handle:handles){
        demand(bool(obstacles.lookup),"Full boat clearance lost its obstacle Information provider");
        const auto obstacle=obstacles.lookup(handle);
        if(!obstacle)continue;
        const auto offset=delta(start,obstacle->position);
        const float b=2.f*dot2(offset,direction);
        const float c=-std::fma(obstacle->radius,obstacle->radius,-dot2(offset,offset));
        const float discriminant=std::fma(b,b,-(4.f*c));
        if(discriminant<=0)continue;
        const float root=float(std::sqrt(double(discriminant)));
        const float exit=.5f*(-b+root),entry=.5f*(-b-root);
        if(exit<=0||entry>=distance)continue;
        if(entry<0){
            if(exit>=std::fabs(entry))return {};
        }else if(entry!=std::min(exit,distance)){
            distance=entry;
            if(distance<ownRadius)return {};
        }
    }
    return BoatRay{{start[0]+direction[0]*distance,start[1]+direction[1]*distance},distance};
}
AiAvoidBox manoeuvreBox(const AiLiveInformation& i,const AiObjectMobile& mobile,const AiPathfindingSetup& nav,Point& p){
    const int type=mobile.property(i.handle).vehicleNumber;
    if(!nav.isValidPosition(type,p)){
        V3 last;
        if(!mobile.validPosition(i.handle,last))return {};
        p={last.x,last.z};
    }
    return originalAiAvoidNavigationBox(nav,type,p);
}
float angleFromRight(Point right,Point to){
    return halfPi-float(std::acos(double(std::clamp(dot2(right,to),-1.f,1.f))));
}
}
std::optional<AiBoatActionDecision> originalAiVehicleActionDecision(const AiLiveInformation& info,const AiObjectMobile& mobile,
        const AiObjectPhysical& physical,const AiPathfindingSetup& navigation,const AiBoatObstacles& obstacles,Point dir,unsigned& status){
    if(!mobile.hasInformation(info)||!physical.hasInformation(info))return {};
    (void)physical.radius(info.handle);
    auto position=info.position();const Point origin{position[0],position[2]};
    const auto forward=info.transformation().columns[2].xyz;
    const Point facing{forward.x,forward.z},right=rightOf(facing);
    demand(bool(obstacles.enumerate),"Full boat action decision requires the driver's potential obstacles");
    std::vector<uint32_t> handles;obstacles.enumerate(handles); // Common prefix enumerates even before deciding to trace a ray.
    const bool directed=dot2(dir,dir)!=0;
    const float alignment=directed?dot2(facing,dir):1.f;
    const float angle=directed?angleFromRight(right,dir):1.f;
    const float speed=mobile.speedMagnitude(info.handle);
    const auto velocity=mobile.speed(info.handle);
    const float travel=sign(dot(velocity,info.transformation().columns[2].xyz));
    AiBoatActionDecision decision{0,angle,travel};
    if(status==0&&alignment>=0)decision.speedSign=1.f;
    else if(status==0||(status>=2&&status<=9)){
        const float turnRadius=mobile.property(info.handle).turnRadius;
        auto searchOrigin=origin;
        const auto box=manoeuvreBox(info,mobile,navigation,searchOrigin);
        auto ray=[&](Point direction)->std::optional<BoatRay>{
            if(!box.valid)return {};
            const auto edge=originalAiBoxIntersection(box.low,box.high,searchOrigin,direction);
            if(!edge)return {};
            return clearance(origin,*edge,physical.radius(info.handle),obstacles);
        };
        const float aftAngle=alignment<0?std::fma(2.f*halfPi,sign(angle),-angle):angle;
        decision.steeringAngle=aftAngle;
        if(status==0){
            const auto ahead=ray(facing);
            if(ahead&&ahead->length>turnRadius)status=9;
            else if(!ahead||std::fabs(angle)<=1.2566370964050293f||
                    .5f*turnRadius>std::min(box.high[0]-box.low[0],box.high[1]-box.low[1]))status=8;
            else{
                const auto offset=delta(ahead->end,box.center);
                if(dot2(offset,delta(origin,box.center))<=0)status=dot2(facing,dir)>0?6:7;
                else{
                    const auto toLeft=delta(Point{box.center[0]+offset[0],box.center[1]-offset[1]},origin);
                    const auto toRight=delta(Point{box.center[0]-offset[0],box.center[1]+offset[1]},origin);
                    status=std::fabs(dot2(toLeft,right))<std::fabs(dot2(toRight,right))?2:4;
                }
            }
        }else if(status==8){
            const auto ahead=ray(facing),behind=ray({-facing[0],-facing[1]});
            if((alignment>0&&std::fabs(angle)<radians30)||!box.valid||
                    (ahead?ahead->length:0.f)>=turnRadius||
                    (behind?behind->length:0.f)<=1.1f*physical.radius(info.handle))status=0;
            else{decision.speedSign=-1.f;decision.steeringAngle=-angle;}
        }else if(status==9){
            const float multiplier=travel==0?1.f:travel;
            const auto ahead=ray({facing[0]*multiplier,facing[1]*multiplier});
            if(ahead&&ahead->length>=turnRadius)decision.speedSign=1.f;
            else status=0;
        }else{
            const auto traced=ray(directed?dir:facing);
            if(!traced)status=0;
            else{
                const Point offset=delta(traced->end,box.center);
                const auto path=delta(traced->end,origin);
                const float distance=float(std::sqrt(double(dot2(path,path))));
                const float halfTurn=.5f*turnRadius;
                auto room=[&](float square){return std::min(square,halfTurn*halfTurn)+distance*distance;};
                const float braking=1.f+travel*speed;
                const bool aligned=alignment>0&&std::fabs(angle)<radians30;
                if(status==2||status==4){
                    const Point target=status==2?Point{box.center[0]+offset[0],box.center[1]-offset[1]}:
                        Point{box.center[0]-offset[0],box.center[1]+offset[1]};
                    // 62ea00 subtracts the forward axis, then divides by squared length.
                    // Vec2::clip at 8223bc delegates to the empty 8223ec body.
                    auto aim=delta(target,facing);
                    const float square=dot2(aim,aim),inverse=1.f/square,available=room(square);
                    aim={aim[0]*inverse,aim[1]*inverse};
                    const auto diagonal=delta(box.high,box.center);
                    if(dot2(aim,facing)<0||dot2(diagonal,diagonal)>available||braking*braking>available)++status;
                    else if(aligned)status=0;
                    else{decision.speedSign=1;decision.steeringAngle=angleFromRight(right,aim);}
                }else if(status==3||status==5){
                    const auto extent=delta(box.high,box.low);
                    const Point center{.5f*extent[0]+box.low[0],.5f*extent[1]+box.low[1]};
                    const auto outward=normalized(delta(traced->end,center));
                    const auto offsetFromBoat=delta(delta(center,outward),origin);
                    const float available=room(dot2(offsetFromBoat,offsetFromBoat));
                    if(available<dot2(extent,extent)||available<braking*braking||aligned)status=0;
                    else{decision.speedSign=-1;decision.steeringAngle=-angleFromRight(right,outward);}
                }else{
                    const float x=(status==6?-.707099974155426f:.707099974155426f)*offset[0],z=.707099974155426f*offset[1];
                    const Point target{box.center[0]-(x-z),box.center[1]-(x+z)};
                    const auto aim=delta(target,origin);
                    if(dot2(aim,facing)>0||room(dot2(aim,aim))<braking*braking||aligned)status=0;
                    else{decision.speedSign=-1;decision.steeringAngle=angleFromRight(right,normalized(aim));}
                }
            }
        }
    }
    return decision;
}
bool originalAiFullBoatCommand(const AiLiveInformation& info,const AiObjectMobile& mobile,const AiObjectPhysical& physical,
        const AiVehicleControl& control,const AiPathfindingSetup& navigation,const std::function<void()>& release,
        const AiBoatObstacles& obstacles,Point dir,unsigned& status,AiBoatSpeedHistory& history,AiPlayerInput& input){
    const auto decision=originalAiVehicleActionDecision(info,mobile,physical,navigation,obstacles,dir,status);
    if(!decision)return false;
    originalAiFullBoatSpeedControl(info,mobile,control,navigation,release,dir,*decision,1.e9f,status,history,input);
    return true;
}
namespace {
template<class F,class... A> decltype(auto) read(const F& s,A&&... a){
    demand(bool(s),"Full boat movement lacks its original runtime provider");return s(std::forward<A>(a)...);
}
template<class Break,class Point,class Radius,class End>
bool fullPoint(AiPlanContext& c,AiPlanFlow& f,const AiMoveToServices& s,unsigned& status,AiBoatSpeedHistory& history,
        Break shouldBreak,Point nextPoint,Radius radius,End reachedEnd,bool tracked=false,bool emergency=false,bool wheeled=false){
    if(shouldBreak()){f.proceed=f.done=true;return true;}
    f.done=false;
    auto* info=read(s.information);
    if(!info||(info->flags&5u)!=5u){f.proceed=false;f.done=true;return true;}
    if(!read(s.physicsEnabled,*info))read(s.enablePhysics,*info);
    if((info->flags&0x24u)!=0x24u){f.proceed=false;f.done=true;return true;}
    const auto before=tracked?info->position():AiDirection{};
    const auto next=nextPoint(f.proceed);
    if(!f.proceed){f.done=true;return true;}
    const auto pos=tracked?before:info->position();
    const float dx=next[0]-pos[0],dz=next[1]-pos[2];
    const float distance=float(std::sqrt(double(std::fma(dx,dx,dz*dz))));
    if(distance<radius()){
        AiResetControlsPlan reset(true,false,false,0);
        if(tracked||wheeled)originalAiGroundVehicleResetEntry(reset,c,f);else originalAiBoatResetEntry(reset,c,f);
        if(f.done)f.done=reachedEnd();
    }else{
        demand(distance!=0&&std::isfinite(distance),"Full boat move cannot normalize the route segment");
        const float inverse=1.f/distance;
        const std::array<float,2> direction{dx*inverse,dz*inverse};
        f.proceed=wheeled?read(s.fullCarDrive,*info,direction,status,c.input):
            tracked?read(s.fullTrackedDrive,*info,direction,status,history,c.input,emergency):
            read(s.fullBoatDrive,*info,direction,status,history,c.input);
    }
    return true;
}
}
bool AiMoveToFindingPlan::fullVehicleEntry(AiPlanContext& c,AiPlanFlow& f,bool tracked,bool wheeled){
    return fullPoint(c,f,services_,status_,boatSpeed_,[this]{return read(arguments_.breakCondition);},
        [this](bool& valid){update();valid=valid_;return second_;},
        [this]{return progress_.removalDistance(physical_);},[this]{return originalAiReachedEndOfPath(progress_.active());},tracked,false,wheeled);
}
bool AiMoveToDirectPlan::fullVehicleEntry(AiPlanContext& c,AiPlanFlow& f,bool tracked,bool wheeled){
    return fullPoint(c,f,services_,status_,boatSpeed_,[&]{return read(arguments_.breakCondition,c);},
        [this](bool& valid){valid=true;return std::array<float,2>{arguments_.target.x,arguments_.target.z};},
        []{return .1f;},[this]{return read(reachedEndOfPath_);},tracked,arguments_.emergency,wheeled);
}
static bool vehiclePoint(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f,bool tracked,bool wheeled=false){
    if(auto* finding=dynamic_cast<AiMoveToFindingPlan*>(&s))return finding->fullVehicleEntry(c,f,tracked,wheeled);
    auto* direct=dynamic_cast<AiMoveToDirectPlan*>(&s);
    demand(direct,"Vehicle MoveTo requires a point movement statement");
    return direct->fullVehicleEntry(c,f,tracked,wheeled);
}
bool originalAiFullBoatPointEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){return vehiclePoint(s,c,f,false);}
bool originalAiFullCarPointEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){return vehiclePoint(s,c,f,false,true);}
bool originalAiFullTrackedPointEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){return vehiclePoint(s,c,f,true);}
}
