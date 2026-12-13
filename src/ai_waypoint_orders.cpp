// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_waypoint_orders.hpp"
#include "binary.hpp"
#include "ai_strategic_area_registry.hpp"
#include <limits>
#pragma STDC FP_CONTRACT OFF
#include <cmath>
namespace bf {
namespace {
unsigned sideIndex(int side){demand(side==1||side==2,"Native guard: strategic-order side outside original array");return unsigned(side-1);}
}
AiStrategicOrderPositions::AiStrategicOrderPositions(size_t count,AiSpawnPosition center):values_(count,center){}
AiSpawnPosition AiStrategicOrderPositions::get(const AiStrategicAreaSpatial& a,int type,int side,size_t count)const{
    if(type>=0&&uint32_t(type)<count){demand(size_t(type)<values_.size(),"Native guard: original strategic order-position array no longer matches admitted navigation count");return values_[size_t(type)];}
    return a.sidePosition[sideIndex(side)];
}
bool originalAiLandingZoneUser(uint32_t mask,int type){const auto shift=uint32_t(type)&63u;return shift<32&&(mask&(uint32_t(1)<<shift));}
AiOrderStrategicObject originalAiOrderArea(int id,const AiStrategicAreaSpatial& a,uint32_t users,
    const AiStrategicOrderPositions& positions,const std::function<size_t()>& count,const std::function<float()>& uniform){
    AiOrderStrategicObject out;out.id=id;out.type=0;
    out.landingZoneUser=[users](int type){return originalAiLandingZoneUser(users,type);};
    out.position=[&a](int side){return a.sidePosition[sideIndex(side)];};
    out.orderPosition=[&a,&positions,count](int type,int side){demand(bool(count),"Missing original navigation vehicle count");return positions.get(a,type,side,count());};
    out.randomPosition=[&a,uniform](int side,float scale){return originalAiStrategicAreaRandomPosition(a,side,scale,uniform);};
    out.radius=[&a](int side){return a.extentRadius[sideIndex(side)];};return out;
}
namespace {
class AltitudeWaypoints final:public AiAltitudeRoute {
    std::deque<V3> points_;
    float radius_;
    float previousDistanceSquared_=1.e9f;
public:
    AltitudeWaypoints(std::deque<V3> points,float radius,float altitude):AiAltitudeRoute(altitude),points_(std::move(points)),radius_(radius){}
    unsigned id()const override{return 6;}
    float radius()const override{return radius_;}
    bool goalPoint(V3& out)const override{
        if(points_.empty())return false;
        out=points_.front();return true;
    }
    float urgency(V3 position,const AiWaypointServices&)override{
        if(error_)return 0;
        if(points_.empty()){completed_=true;return 0;}
        const V3 delta=position-points_.front();
        const float horizontal=delta.x*delta.x+delta.z*delta.z;
        const float vertical=delta.y*delta.y;
        const float horizontalLimit=radius_*radius_;
        constexpr float verticalLimit=120.f*120.f;
        const bool nearXZ=horizontal<horizontalLimit;
        const float fraction=(horizontal+vertical)/(horizontalLimit+verticalLimit);
        if(points_.size()==1)return nearXZ&&vertical<verticalLimit?fraction:1.f;
        // Intermediate goals also drop once the aircraft starts moving away.
        if((nearXZ&&vertical<verticalLimit)||previousDistanceSquared_<horizontal){
            points_.pop_front();changed_=true;
        }
        previousDistanceSquared_=horizontal;
        // 707978 compares the vertical operands in reverse on this branch.
        return nearXZ&&verticalLimit<vertical?fraction:1.f;
    }
};
}
std::unique_ptr<AiWaypointList> originalAiAirStrategicOrder(const AiOrderStrategicObject& origin,int side,
        const std::vector<const AiOrderStrategicObject*>& path,const std::function<float(float,float)>& height){
    demand(origin.radius&&height,"Air order requires the origin radius and terrain");
    std::deque<V3> points;
    float radius=1;
    auto append=[&](const AiOrderStrategicObject& area){
        demand(bool(area.position),"Air route member lacks its side position");
        const auto p=area.position(side);
        points.push_back(V3{p[0],height(p[0],p[1])+75.f,p[1]});
        radius=std::min(40.f,origin.radius(side));
    };
    if(path.empty())append(origin);
    else{
        for(size_t i=path.size()>1?1:0;i<path.size();++i){
            demand(path[i],"Missing strategic air route member");
            append(*path[i]);
        }
    }
    return std::make_unique<AltitudeWaypoints>(std::move(points),radius,50.f);
}
std::unique_ptr<AiMoveToWaypoints> originalAiFixedStrategicOrder(const AiOrderStrategicObject& origin,int side,
        const std::vector<const AiOrderStrategicObject*>& path,const std::function<float(float,float)>& terrainHeight){
    demand(bool(terrainHeight),"Fixed-position order requires the environment height query");
    std::vector<AiMoveToWaypoint> points;
    float radius=1;
    auto append=[&](const AiOrderStrategicObject& object,int id){
        demand(object.randomPosition&&object.radius,"Fixed-position order lacks a strategic object");
        const auto p=object.randomPosition(side,.8f);
        points.push_back({V3{p[0],terrainHeight(p[0],p[1])+25.f,p[1]},id});
        radius=.25f*object.radius(side);
    };
    if(path.size()<=1){
        demand(path.empty()||path.front(),"Missing fixed-position route member");
        const auto& selected=path.empty()?origin:*path.front();
        demand(bool(selected.position),"Fixed-position order lacks the side's position getter");
        (void)selected.position(side);
        append(selected,origin.id);
    }else{
        // Start at begin()->next. Each remaining record keeps its own area ID.
        for(size_t i=1;i<path.size();++i){
            demand(path[i],"Missing fixed-position route member");
            append(*path[i],path[i]->id);
        }
    }
    return std::make_unique<AiMoveToWaypoints>(radius,2,points);
}
std::optional<AiSpawnPosition> originalAiBoxIntersection(AiSpawnPosition lo,AiSpawnPosition hi,
        AiSpawnPosition origin,AiSpawnPosition direction){
    if(origin[0]<lo[0]||origin[0]>hi[0]||origin[1]<lo[1]||origin[1]>hi[1])return {};
    const float dx=direction[0],dz=direction[1];
    const float w=hi[0]-lo[0],h=hi[1]-lo[1];
    if(w==0||h==0)return origin;
    auto line=[&](AiSpawnPosition p){return std::fma(dz,p[0],-dx*p[1]);};
    const float c=line(origin),low=line(lo)-c,high=line(hi)-c;
    if(dz!=0){
        const float u=(dz>0?high:-low)/(w*dz);
        if(u>=0&&u<=1)return dz>0?AiSpawnPosition{std::fma(-w,u,hi[0]),hi[1]}:
                                     AiSpawnPosition{std::fma(w,u,lo[0]),lo[1]};
    }
    if(dx!=0){
        const float u=(dx>0?high:-low)/(h*-dx);
        if(u>=0&&u<=1)return dx>0?AiSpawnPosition{hi[0],std::fma(-h,u,hi[1])}:
                                     AiSpawnPosition{lo[0],std::fma(h,u,lo[1])};
    }
    return {};
}
namespace {
float landingDistanceSquared(const AiLandingZone& zone,V3 p){
    const auto& lo=zone.minimum;const auto& hi=zone.maximum;
    if(p.x>=lo[0]&&p.x<=hi[0]&&p.z>=lo[1]&&p.z<=hi[1])return 0;
    AiSpawnPosition centre{.5f*(lo[0]+hi[0]),.5f*(lo[1]+hi[1])};
    float dx=p.x-centre[0],dz=p.z-centre[1];
    const float length=std::fma(dx,dx,dz*dz);
    constexpr float epsilon=std::numeric_limits<float>::epsilon();
    if(std::fabs(length-1.f)>=epsilon){
        const float scale=std::fabs(length)>=epsilon*epsilon?1.f/std::sqrt(length):0;
        dx*=scale;dz*=scale;
    }
    const auto edge=originalAiBoxIntersection(lo,hi,centre,{dx,dz}).value_or(AiSpawnPosition{});
    const float x=p.x-edge[0],z=p.z-edge[1];
    return std::fma(x,x,z*z);
}
class BeachWaypoints final:public AiBeachWaypoints {
    const AiLandingZone* zone_;
    bool routed_,inside_=false;
    int searchType_;
    float routeRadius_;
    std::deque<AiMoveToWaypoint> prefix_;
    std::function<float()> random_;
    std::function<bool(int,AiSpawnPosition)> valid_;
    AiSpawnPosition pointOnSide(int direction,float inset)const{
        demand(direction>=0&&direction<4,"Undefined original landing direction");
        demand(bool(random_),"Landing position needs the shared game RNG");
        auto lo=zone_->minimum,hi=zone_->maximum;
        const size_t axis=size_t(direction&1);
        const float fixed=direction<2?lo[axis]+inset:hi[axis]-inset;
        lo[axis]=hi[axis]=fixed;
        const float x=std::fma(hi[0]-lo[0],random_(),lo[0]);
        return {x,std::fma(hi[1]-lo[1],random_(),lo[1])};
    }
public:
    BeachWaypoints(const AiLandingZone* zone,bool routed,const AiGroundOrderResult& result,
            std::function<float()> random,std::function<bool(int,AiSpawnPosition)> valid):
        zone_(zone),routed_(routed),searchType_(result.searchType),routeRadius_(std::max(5.f,result.landingRadius)),
        prefix_(result.precedingPoints.begin(),result.precedingPoints.end()),random_(std::move(random)),valid_(std::move(valid)){}
    unsigned id()const override{return routed_?4:3;}
    bool insideLandingZone()const override{return inside_;}
    V3 landingZoneCentre()const override{
        demand(zone_,"Beach waypoint has no attached zone");
        return {float(zone_->minimum[0]+zone_->maximum[0])*.5f,0,float(zone_->minimum[1]+zone_->maximum[1])*.5f};
    }
    float radius()const override{return routed_?routeRadius_:10.f;}
    bool goalPoint(V3& out)const override{
        if(!prefix_.empty()){out=prefix_.front().position;return true;}
        demand(zone_,"Beach waypoint has no attached zone");
        if(inside_){
            const auto p=pointOnSide(zone_->direction,0);out=V3{p[0],0,p[1]};return true;
        }
        demand(bool(valid_),"Landing approach needs the navigation validity query");
        const int direction=(zone_->direction+2)%4;
        auto p=pointOnSide(direction,10);
        for(int n=0;n<20;++n){
            if(valid_(searchType_,p)){out=V3{p[0],0,p[1]};return true;}
            p=pointOnSide(direction,10);
        }
        out=V3{p[0],0,p[1]};return false; // The unscreened 21st point is still returned.
    }
    float urgency(V3 p,const AiWaypointServices& s)override{
        if(!routed_&&error_)return 0;
        if(!prefix_.empty()){
            auto& first=prefix_.front();
            demand(bool(s.maximumPathPositionRemovalDistance),"Missing routed landing removal distance");
            const float removal=std::ceil(routeRadius_)+s.maximumPathPositionRemovalDistance();
            const float dx=p.x-first.position.x,dz=p.z-first.position.z;
            bool remove=!(dx*dx+dz*dz>=removal*removal);
            if(!remove){
                demand(bool(s.area),"Missing routed landing area resolver");
                auto area=s.area(first.strategicObject);
                if(area){
                    demand(area->spatial,"Landing waypoint lacks area bounds");
                    remove=originalAiStrategicAreaContains(*area->spatial,p);
                    if(!remove&&error_){
                        demand(bool(s.side),"Landing waypoint requires its bot's side");
                        auto point=originalAiStrategicAreaRandomPosition(*area->spatial,s.side(),.9f,s.sharedUniform);
                        first.position.x=point[0];first.position.z=point[1];error_=false;
                    }
                }else remove=error_;
            }
            if(remove){prefix_.pop_front();changed_=true;error_=false;}
        }
        if(prefix_.empty()){
            demand(zone_,"Beach waypoint has no attached zone");
            const float distance=landingDistanceSquared(*zone_,p);
            const bool inside=routed_?distance<10.f:distance==0;
            changed_=inside_!=inside;inside_=inside;
        }
        return 1;
    }
};
}
std::unique_ptr<AiWaypointList> originalAiBeachLandingOrder(const AiGroundOrderResult& result,bool routed,
        const std::vector<const AiLandingZone*>& attached,V3 position,const AiLandingZone*& botZone,
        std::function<float()> random,std::function<bool(int,AiSpawnPosition)> valid){
    demand(result.kind==AiStrategicOrderKind::RequiresLandingZone,"Invalid landing order branch");
    const AiLandingZone* zone=nullptr;
    float best=1.e9f;
    for(auto* candidate:attached){
        demand(candidate,"Null attached landing zone");
        const float distance=landingDistanceSquared(*candidate,position);
        if(!(distance>=best)){best=distance;zone=candidate;}
    }
    auto list=std::make_unique<BeachWaypoints>(zone,routed,result,std::move(random),std::move(valid));
    botZone=zone;return list;
}
AiGroundOrderResult originalAiGroundStrategicOrder(const AiOrderStrategicObject& origin,int side,
    const std::vector<const AiOrderStrategicObject*>& path,const AiGroundOrderServices& p){
    demand(bool(p.currentEquipment),"Missing original strategic-order current equipment");
    const auto* info=p.currentEquipment();demand(info,"Native guard: expired strategic-order equipment generation");
    AiGroundOrderResult out;
    if(!(info->flags&4u)){out.kind=AiStrategicOrderKind::RequiresNonMobileOrder;return out;}
    if(info->types&0x10u){out.kind=AiStrategicOrderKind::RequiresAirOrder;return out;}
    // orderNormalBot repeats BotManager/current Information lookup.
    info=p.currentEquipment();demand(info,"Native guard: expired normal-order equipment generation");
    demand(bool(p.physicalRadius),"Missing original strategic-order Physical radius");const float clearance=2.f*p.physicalRadius(*info);
    demand(bool(p.mobileSearchType),"Missing original strategic-order Mobile template");const int type=p.mobileSearchType(*info);out.searchType=type;
    demand(bool(p.unitEquipmentType),"Missing original strategic-order Unit template");const int equipment=p.unitEquipmentType(*info);
    float radius=1;
    auto landing=[&](const AiOrderStrategicObject& object,bool testType){
        if(testType&&object.type!=0)return false;
        demand(bool(object.landingZoneUser),"Missing original area's landing-zone-user predicate");return object.landingZoneUser(equipment);
    };
    auto sample=[&](const AiOrderStrategicObject& object,const AiOrderStrategicObject& fallback){
        demand(bool(object.randomPosition),"Missing original strategic random-position provider");
        demand(bool(p.validPosition),"Missing original navigation valid-position provider");
        auto point=object.randomPosition(side,.8f);
        for(unsigned failures=0;;){
            if(p.validPosition(type,point))return point;
            point=object.randomPosition(side,.8f);
            if(++failures==20){demand(bool(fallback.orderPosition),"Missing original strategic order-position provider");return fallback.orderPosition(type,side);}
        }
    };
    auto append=[&](const AiOrderStrategicObject& object,const AiOrderStrategicObject& fallback,int id){
        const auto point=sample(object,fallback);demand(bool(p.terrainHeight),"Missing original BFEnvironment getHeight provider");
        const float y=25.f+p.terrainHeight(point[0],point[1]);out.precedingPoints.push_back({V3{point[0],y,point[1]},id});
        demand(bool(object.radius),"Missing original strategic-object side radius");radius=std::fma(.25f,object.radius(side),clearance);
    };
    if(path.empty()){
        if(landing(origin,false)){out.kind=AiStrategicOrderKind::RequiresLandingZone;out.landingObject=origin.id;out.landingRadius=clearance;return out;}
        demand(bool(origin.position),"Missing original strategic position getter");(void)origin.position(side);
        append(origin,origin,origin.id);
    }else if(path.size()==1){
        demand(path[0],"Native guard: null original strategic path member");const auto& object=*path[0];
        if(landing(object,true)){out.kind=AiStrategicOrderKind::RequiresLandingZone;out.landingObject=object.id;out.landingRadius=clearance;return out;}
        // Retail stores the calling/origin area ID here, not the sole path ID.
        append(object,object,origin.id);
    }else{
        for(size_t n=0;n<path.size();++n){
            demand(path[n],"Native guard: null original strategic path member");const auto& object=*path[n];
            if(landing(object,true)){out.kind=AiStrategicOrderKind::RequiresLandingZone;out.landingObject=object.id;out.landingRadius=radius;return out;}
            if(n==0)continue;
            demand(bool(object.orderPosition),"Missing original discarded strategic order-position getter");
            (void)object.orderPosition(equipment,side); // Equipment type, not navigation type.
            append(object,origin,object.id);
        }
    }
    out.waypoints=std::make_unique<AiMoveToWaypoints>(radius,2,out.precedingPoints);return out;
}
}
