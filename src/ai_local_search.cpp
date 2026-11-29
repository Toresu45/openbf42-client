// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_local_search.hpp"
#include "ai_navigation_layer.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
uint32_t bits(float f){uint32_t u;std::memcpy(&u,&f,4);return u;}
float height(uint32_t u){float f;std::memcpy(&f,&u,4);return f;}
uint32_t sizeAt(uint32_t level){return 1u<<level;}
uint32_t maskAt(uint32_t level){return ~(sizeAt(level)-1u);}
bool axis(uint32_t n,int32_t lo,int32_t hi){return lo==hi||(int64_t(n)>=lo&&int64_t(n)<hi);}
int32_t integral(float f){demand(std::isfinite(f)&&double(f)>=INT32_MIN&&double(f)<2147483648.,"Native AI guard: local cost outside signed range");return int32_t(f);}
bool valid(const AiLocalSearchVehicle& v,AiMapPosition p){const auto& layout=v.map->level(v.minimumLevel).layout();return p.x<(1u<<layout.worldXBits)&&p.z<(1u<<layout.worldZBits);}
bool contains(const AiLocalOctagon& c,AiMapPosition p){
    const auto x=std::abs(int64_t(c.x)-p.x),z=std::abs(int64_t(c.z)-p.z);
    demand(x<=INT32_MAX&&z<=INT32_MAX&&x+z<=INT32_MAX,"Native AI guard: restriction distance outside original signed range");
    return x<c.radius&&z<c.radius&&x+z<c.diagonal;
}
}
AiLocalSearchVehicle AiLocalSearchVehicle::original(const AiLocalMap& map,uint32_t minimum){
    AiLocalSearchVehicle out{&map,minimum,map.definition.lastLevel,{}};
    for(uint32_t n=0;n<=out.maximumLevel;++n)out.levelCosts.push_back(out.maximumLevel-n);
    return out;
}
void AiLocalSearchVehicle::setLevelCosts(const std::vector<uint32_t>& values){
    std::copy_n(values.begin(),std::min(values.size(),levelCosts.size()),levelCosts.begin());
}
AiLocalSearch::AiLocalSearch(AiLocalSearchVehicle vehicle,AiLocalTerrain terrain,AiMapPosition start,AiMapPosition goal,float tolerance)
    :vehicle_(std::move(vehicle)),terrain_(std::move(terrain)),start_(start),goal_(goal),originalGoal_(goal){
    demand(vehicle_.map&&vehicle_.minimumLevel>=vehicle_.map->definition.firstLevel&&vehicle_.minimumLevel<=vehicle_.maximumLevel&&
        vehicle_.maximumLevel<=vehicle_.map->definition.lastLevel&&vehicle_.maximumLevel<31&&vehicle_.levelCosts.size()>vehicle_.maximumLevel,
        "Native AI guard: invalid original local vehicle snapshot");
    demand(bool(terrain_.height)&&bool(terrain_.heightAndNormal),"Local search requires both original terrain query providers");
    demand(valid(vehicle_,start)&&valid(vehicle_,goal),"Native AI guard: local endpoint outside world");
    demand(maximumNeighbors()<=256,"Native AI guard: local levels exceed original AStar scratch capacity");
    tolerance_=integral(float(std::floor(double(tolerance))));
    diagonalTolerance_=integral(float(std::floor(double(float(1.4142099618911743f*tolerance)))));
}
AiLocalSearch AiLocalSearch::strategic(AiLocalSearchVehicle vehicle,AiLocalTerrain terrain,AiMapPosition start,AiMapPosition goal,AiSearchBounds bounds){
    AiLocalSearch out(std::move(vehicle),std::move(terrain),start,goal,0);
    out.tolerance_=out.diagonalTolerance_=2;out.bounds_=bounds;out.bounded_=true;
    demand(out.vehicle_.strategicMap,"Strategic local initialization requires original strategic layer producer");
    out.strategicGoalLayer_=originalAiStrategicLayer(*out.vehicle_.strategicMap,out.vehicle_.map->level(out.vehicle_.minimumLevel),goal);return out;
}
std::optional<AiLocalSearch> AiLocalSearch::restricted(AiLocalSearchVehicle vehicle,AiLocalTerrain terrain,
    AiMapPosition& start,AiMapPosition goal,float tolerance,const std::vector<AiLocalRestriction>& circles,AiLocalProjectionTrace* trace){
    if(trace)*trace={};AiLocalSearch out(std::move(vehicle),std::move(terrain),start,goal,tolerance);bool enclosed=false;
    for(const auto& circle:circles){
        const auto x=integral(float(circle.x+.5f)),z=integral(float(circle.z+.5f));
        const float reduced=float(circle.radius-tolerance);
        const auto reducedRadius=integral(float(std::floor(double(reduced))));
        if(reducedRadius>0){const auto diagonal=integral(float(std::floor(double(float(1.4142099618911743f*reduced)))));
            if(contains({x,z,reducedRadius,diagonal},goal))return {};}
        out.restrictions_.push_back({x,z,integral(float(std::floor(double(circle.radius)))),
            integral(float(std::floor(double(float(1.4142099618911743f*circle.radius)))))});
        if(!enclosed&&contains(out.restrictions_.back(),start))enclosed=true;
    }
    if(enclosed){if(trace)trace->requested=true;if(out.resolveStart(circles,trace)){start=out.start_;if(trace)trace->succeeded=true;}}
    return out;
}
bool AiLocalSearch::restricts(AiMapPosition p)const{
    for(const auto& c:restrictions_)if(contains(c,p))return true;return false;
}
bool AiLocalSearch::resolveStart(const std::vector<AiLocalRestriction>& circles,AiLocalProjectionTrace* trace){
    const auto& map=vehicle_.map->level(vehicle_.minimumLevel);const auto& layout=map.layout();
    const uint32_t step=sizeAt(vehicle_.minimumLevel),mask=~(step-1),width=1u<<layout.worldXBits,depth=1u<<layout.worldZBits;
    uint32_t loX=start_.x&mask,hiX=loX,loZ=start_.z&mask,hiZ=loZ,flags=0,ring=0;
    std::vector<std::array<float,2>> offsets;offsets.reserve(circles.size());
    for(const auto& c:circles)offsets.push_back({float(float(start_.x)-c.x),float(float(start_.z)-c.z)});
    std::vector<AiMapPosition> candidates;
    auto insert=[&](uint32_t x,uint32_t z){
        if(trace)++trace->mapQueries;AiMapPosition p{x,0,z};
        if(map.pixel(x,z)==0&&!restricts(p)){candidates.push_back(p);if(trace)trace->candidates.push_back(p);}
    };
    auto crosses=[&](AiMapPosition p){
        const float deltaX=float(float(p.x)-float(start_.x)),deltaZ=float(float(p.z)-float(start_.z));
        const float distance=float(std::sqrt(double(std::fma(deltaX,deltaX,float(deltaZ*deltaZ)))));
        demand(std::isfinite(distance)&&distance>0,"Native AI guard: invalid start-projection ray");
        const float inverse=1.f/distance,dx=deltaX*inverse,dz=deltaZ*inverse;
        for(size_t n=0;n<circles.size();++n){
            const auto [x,z]=offsets[n];const auto radius=circles[n].radius;
            const float lengthSquared=std::fma(x,x,float(z*z));
            const float dot=std::fma(x,dx,float(z*dz));
            // fnmsubs: -(radius*radius-lengthSquared), with ONE rounding.
            const float c=-std::fma(radius,radius,-lengthSquared),b=2.f*dot;
            const float discriminant=std::fma(b,b,-float(4.f*c));
            if(discriminant<=0)continue;
            const float root=float(std::sqrt(double(discriminant)));
            const float far=float(.5*double(float(-b+root)));if(far<=0)continue;
            const float near=float(.5*double(float(-b-root)));
            if(((near>=0&&near<=distance)||(far>=0&&far<=distance))&&(near>=0||-near<far))return true;
        }return false;
    };
    // Test AFTER each complete expanded ring. Corners intentionally occur
    // twice; list insertion and closest-distance ties retain the first one.
    while(candidates.empty()&&flags!=15&&ring<100){
        if(loX<step)flags|=1;else loX-=step;
        if(loZ<step)flags|=2;else loZ-=step;
        if(hiX+step>=width)flags|=4;else hiX+=step;
        if(hiZ+step>=depth)flags|=8;else hiZ+=step;
        if(!(flags&1))for(uint32_t z=loZ;z<=hiZ;z+=step)insert(loX,z);
        if(!(flags&4))for(uint32_t z=loZ;z<=hiZ;z+=step)insert(hiX,z);
        if(!(flags&2))for(uint32_t x=loX;x<=hiX;x+=step)insert(x,loZ);
        if(!(flags&8))for(uint32_t x=loX;x<=hiX;x+=step)insert(x,hiZ);
        candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](auto p){
            if(!crosses(p))return false;if(trace)trace->rayRejected.push_back(p);return true;}),candidates.end());
        ++ring;
    }
    if(trace){trace->rings=ring;trace->boundaryMask=flags;trace->survivors=candidates;}
    if(candidates.empty())return false;
    uint64_t best=UINT32_MAX;AiMapPosition chosen{};
    for(auto p:candidates){const auto distance=uint64_t(std::abs(int64_t(p.x)-start_.x)+std::abs(int64_t(p.z)-start_.z));
        if(distance<best){best=distance;chosen=p;}}
    start_=chosen;return true;
}
std::unique_ptr<AiAStarQuery> AiLocalSearch::clone()const{return std::make_unique<AiLocalSearch>(*this);}
size_t AiLocalSearch::maximumNeighbors()const{return size_t(1u<<(vehicle_.maximumLevel-vehicle_.minimumLevel))*4;}
int32_t AiLocalSearchVehicle::landLevel(AiMapPosition& p)const{
    for(int32_t level=int32_t(maximumLevel);level>=int32_t(minimumLevel);--level){
        if(map->level(uint32_t(level)).pixel(p.x,p.z)!=0)continue;
        const auto half=level?sizeAt(uint32_t(level)-1):0u,mask=maskAt(uint32_t(level));
        p={half+(p.x&mask),0,half+(p.z&mask)};return level;
    }return -1;
}
AiSearchPoint AiLocalSearch::initializeGoal(){
    if(goalLevel_<0){goalLevel_=vehicle_.landLevel(goal_);if(goalLevel_==-1)goalLevel_=int32_t(vehicle_.minimumLevel);
        const auto mask=maskAt(uint32_t(goalLevel_));goalCell_={goal_.x&mask,0,goal_.z&mask};}
    goal_.layer=bits(terrain_.height(float(goal_.x),float(goal_.z)));return {goal_,goalLevel_,0};
}
AiSearchPoint AiLocalSearch::initializeStart(){
    if(startLevel_<0)startLevel_=vehicle_.landLevel(start_);
    start_.layer=bits(terrain_.height(float(start_.x),float(start_.z)));return {start_,startLevel_,estimate(start_)};
}
int32_t AiLocalSearch::estimate(AiMapPosition p)const{
    const auto dy=integral(float(std::round(double(std::abs(float(height(goal_.layer)-height(p.layer)))))));
    const auto dx=std::abs(int64_t(goal_.x)-p.x),dz=std::abs(int64_t(goal_.z)-p.z);
    // 0x64c6c0 is fmadds, unlike the separate products in edge costs.
    return integral(float(std::fma(3.f,float(dy),float(dx))+float(dz)));
}
bool AiLocalSearch::reached(AiSearchPoint& point)const{
    const auto& p=point.position;
    if(point.data!=0){demand(point.data>=0&&point.data<31,"Native AI guard: invalid local goal level");const auto mask=maskAt(uint32_t(point.data));
        if(goalCell_.x==(p.x&mask)&&goalCell_.z==(p.z&mask)){point.position=originalGoal_;return true;}}
    const auto dx=std::abs(int64_t(p.x)-originalGoal_.x),dz=std::abs(int64_t(p.z)-originalGoal_.z);
    return dx<=tolerance_&&dz<=tolerance_&&dx+dz<=diagonalTolerance_;
}
bool AiLocalSearch::append(const AiSearchPoint& from,uint32_t level,int dx,int dz,std::vector<AiSearchSuccessor>& out,bool* restricted)const{
    const auto step=sizeAt(level),half=level?step/2:0,mask=maskAt(level);
    AiMapPosition p{(from.position.x&mask)+half+uint32_t(dx)*step,0,(from.position.z&mask)+half+uint32_t(dz)*step};
    if(!valid(vehicle_,p)||vehicle_.map->level(level).pixel(p.x,p.z)!=0)return false;
    if(bounded_&&(!axis(p.x,bounds_.minX,bounds_.maxX)||!axis(p.z,bounds_.minZ,bounds_.maxZ)))return false;
    if(restricts(p)){if(restricted)*restricted=true;return false;}
    const auto terrain=terrain_.heightAndNormal(float(p.x),float(p.z));p.layer=bits(terrain.height);
    const float slope=1.f-std::abs(terrain.normalY),dy=std::abs(float(height(from.position.layer)-terrain.height));
    const float slopeCost=7.f*float(slope*slope),heightCost=3.f*dy;
    const auto extra=integral(float(std::round(double(float(16.f*float(slopeCost+heightCost))))));
    const uint32_t cost=uint32_t(extra)+((step+vehicle_.levelCosts[level])<<4);
    out.push_back({{p,int32_t(level),int32_t(uint32_t(estimate(p))<<4)},float(cost)});
    demand(out.size()<=maximumNeighbors(),"Native AI guard: original local neighbor bound exceeded");return true;
}
void AiLocalSearch::split(const AiSearchPoint& from,int dx,int dz,std::vector<AiSearchSuccessor>& out)const{
    const auto level=uint32_t(from.data);if(level==vehicle_.minimumLevel)return;
    const auto mask=maskAt(level),half=sizeAt(level-1);
    // The two ordered subcells on the departing edge. These temporary nodes
    // really have raw Y=0 in retail, including subsequent terrain cost reads.
    AiSearchPoint child{{(from.position.x&mask)+(dx>0?half:0),0,(from.position.z&mask)+(dz>0?half:0)},int32_t(level-1),0};
    lower(child,dx,dz,out);
    child.position.x=(from.position.x&mask)+((dx>0||dz!=0)?half:0);
    child.position.z=(from.position.z&mask)+((dz>0||dx!=0)?half:0);
    lower(child,dx,dz,out);
}
void AiLocalSearch::lower(const AiSearchPoint& from,int dx,int dz,std::vector<AiSearchSuccessor>& out)const{
    if(!append(from,uint32_t(from.data),dx,dz,out))split(from,dx,dz,out);
}
void AiLocalSearch::direction(const AiSearchPoint& from,int dx,int dz,std::vector<AiSearchSuccessor>& out)const{
    const auto current=uint32_t(from.data),size=sizeAt(current),mask=maskAt(current);
    const auto x=from.position.x&mask,z=from.position.z&mask;
    for(uint32_t level=vehicle_.maximumLevel;level>current;--level){
        const auto large=sizeAt(level),largeMask=maskAt(level);
        if(dx>0&&x!=(from.position.x&largeMask)+large-size)continue;
        if(dx<0&&x!=(from.position.x&largeMask))continue;
        if(dz>0&&z!=(from.position.z&largeMask)+large-size)continue;
        if(dz<0&&z!=(from.position.z&largeMask))continue;
        bool rejectedByRestriction=false;
        if(append(from,level,dx,dz,out,&rejectedByRestriction))return;
        // 0x8d7058 jumps to current-level fallback, rather than trying the
        // remaining larger levels as world/map/bounds rejection does.
        if(rejectedByRestriction)break;
    }
    if(!append(from,current,dx,dz,out))split(from,dx,dz,out);
}
std::vector<AiSearchSuccessor> AiLocalSearch::successors(const AiSearchPoint& from)const{
    std::vector<AiSearchSuccessor> out;if(startLevel_<0||goalLevel_<0)return out;
    demand(from.data>=int32_t(vehicle_.minimumLevel)&&from.data<=int32_t(vehicle_.maximumLevel),"Native AI guard: local node level outside vehicle range");
    direction(from,0,1,out);direction(from,1,0,out);direction(from,0,-1,out);direction(from,-1,0,out);return out;
}
}
