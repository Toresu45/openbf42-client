// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_waypoints.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
float AiEmptyWaypoints::urgency(V3 position,const AiWaypointServices&){changed_=true;position_=position;return 0;}
AiWaypointList& AiBotWaypoints::require()const{demand(bool(current_),"Original bot has no admitted WaypointList");return *current_;}
void AiBotWaypoints::replace(std::unique_ptr<AiWaypointList> next){
    // Original setWaypoints deletes before publishing the new pointer.
    current_.reset();current_=std::move(next);
}
AiObstacleGoal AiBotWaypoints::obstacleGoal(){return {
    [this](bool value){require().setError(value);},[this]{return require().error();},
    [this](V3& out){return require().goalPoint(out);},[this]{return require().radius();}};}
namespace {
unsigned sideIndex(int side){demand(side==1||side==2,"Native guard: waypoint strategic side outside original two-entry array");return unsigned(side-1);}
float extent(const AiStrategicAreaSpatial& a,unsigned side,unsigned axis){return 2.f*(a.sidePosition[side][axis]-a.corner[axis]);}
float admittedRadius(float radius){return 5.f>=radius?5.f:radius;}
}
bool originalAiStrategicAreaContains(const AiStrategicAreaSpatial& a,V3 p){
    // Preserve ordered PPC branches, including unordered rejection on Z.
    if(p.x<a.corner[0]||!(p.z>=a.corner[1]))return false;
    const float x=a.sidePosition[0][0]+(a.sidePosition[0][0]-a.corner[0]);
    const float z=a.sidePosition[0][1]+(a.sidePosition[0][1]-a.corner[1]);
    return !(p.x>x)&&p.z<=z;
}
AiSpawnPosition originalAiStrategicAreaRandomPosition(const AiStrategicAreaSpatial& a,
    int side,float scale,const std::function<float()>& uniform){
    demand(bool(uniform),"Missing original shared random producer for strategic waypoint");const auto n=sideIndex(side);
    const float randomX=uniform();const float halfX=.5f*extent(a,n,0);
    const float x=std::fma(scale,randomX*extent(a,n,0),-halfX);
    const float randomZ=uniform();const float halfZ=.5f*extent(a,n,1);
    const float z=std::fma(scale,randomZ*extent(a,n,1),-halfZ);
    return {a.sidePosition[n][0]+x,a.sidePosition[n][1]+z};
}
AiMoveToWaypoints::AiMoveToWaypoints(float radius,uint32_t word,const std::vector<V3>& points,int finalObject)
    :radius_(admittedRadius(radius)),constructorWord_(word){
    for(const auto p:points)points_.push_back({p,-1});
    if(!points_.empty())points_.back().strategicObject=finalObject;
}
AiMoveToWaypoints::AiMoveToWaypoints(float radius,uint32_t word,const std::vector<AiMoveToWaypoint>& points)
    :points_(points.begin(),points.end()),radius_(admittedRadius(radius)),constructorWord_(word){}
bool AiMoveToWaypoints::goalPoint(V3& out)const{if(points_.empty())return false;out=points_.front().position;return true;}
void AiMoveToWaypoints::removeFirst(){points_.pop_front();changed_=true;error_=false;}
float AiMoveToWaypoints::urgency(V3 position,const AiWaypointServices& p){
    if(points_.empty()){completed_=true;return 0;}
    demand(bool(p.maximumPathPositionRemovalDistance),"Missing original waypoint path-removal distance");
    const float radius=std::ceil(radius_)+p.maximumPathPositionRemovalDistance();const float radiusSquared=radius*radius;
    const float x=position.x-points_.front().position.x,z=position.z-points_.front().position.z;
    float distanceSquared=x*x+z*z;
    const bool last=points_.size()==1;
    if(!(distanceSquared>=radiusSquared)){
        if(last){completed_=true;error_=false;return 0;}
        removeFirst();return 1;
    }
    demand(bool(p.area),"Missing original strategic-area resolver for waypoint");
    const auto area=p.area(points_.front().strategicObject);
    if(area)demand(area->spatial,"Missing original waypoint area spatial state");
    auto getSide=[&]{demand(bool(p.side),"Missing original waypoint bot side");const int side=p.side();sideIndex(side);return side;};
    auto randomize=[&]{const auto point=originalAiStrategicAreaRandomPosition(*area->spatial,getSide(),.9f,p.sharedUniform);
        points_.front().position.x=point[0];points_.front().position.z=point[1];error_=false;};
    if(!last){
        if(area){if(originalAiStrategicAreaContains(*area->spatial,position))removeFirst();else if(error_)randomize();}
        else if(error_)removeFirst();
        return 1;
    }
    float factor;
    if(area){
        demand(bool(area->tacticalStatus),"Missing original waypoint tactical status");
        if(area->tacticalStatus(getSide())!=0)factor=2;
        else if(originalAiStrategicAreaContains(*area->spatial,position)){factor=0;distanceSquared=0;}
        else {const auto n=sideIndex(getSide());const float r=area->spatial->extentRadius[n];distanceSquared-=r*r;factor=1;}
        if(error_)randomize();
    }else factor=error_?0.f:1.f;
    completed_=!(distanceSquared>=2.f*radiusSquared);
    const float quotient=distanceSquared/(4.f*radiusSquared);
    const float limited=1.f>=quotient?quotient:1.f;
    const float floored=limited>=.1f?limited:.1f;
    return floored*factor;
}
AiObstacleGoal AiMoveToWaypoints::obstacleGoal(){return {
    [this](bool value){setError(value);},[this]{return error();},
    [this](V3& out){return goalPoint(out);},[this]{return radius();}};}
bool originalAiBapConditionFalse(){return false;}
std::optional<AiMoveToFindingArguments> originalAiFreshWaypointMoveArguments(
    const AiMoveToWaypoints& waypoint,float speed,int32_t controls,int behavior){
    if(waypoint.error())return {};
    AiMoveToFindingArguments args;if(!waypoint.goalPoint(args.target))return {};
    args.property44=speed;args.property48=speed;args.tolerance=waypoint.radius();
    args.controls=uint64_t(int64_t(controls));args.behavior=behavior;args.cacheZero=true;
    args.breakCondition=originalAiBapConditionFalse;return args;
}
}
