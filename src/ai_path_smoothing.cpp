// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_path_smoothing.hpp"
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf { namespace {
int32_t word(float f){
    demand(std::isfinite(f)&&double(f)>=double(INT32_MIN)&&double(f)<2147483648.,"Native smoothing guard: invalid MapPos conversion");return int32_t(f);
}
bool same(AiMapPosition a,AiMapPosition b){return a.x==b.x&&a.layer==b.layer&&a.z==b.z;}
bool valid(const AiCellMap& map,AiMapPosition p){
    const auto& l=map.layout();return p.x<(1u<<l.worldXBits)&&p.z<(1u<<l.worldZBits)&&map.pixel(p.x,p.z)==0;
}
AiMapPoint point(AiMapPosition p){return {float(int32_t(p.x)),float(int32_t(p.z))};}
void increment(std::array<uint32_t,2>& counters){++counters[1];++counters[0];}
}
bool originalAiSmoothingCorridorBlocked(AiMapPoint center,AiMapPoint goal,const std::vector<AiLocalRestriction>& circles){
    const float dx=goal[0]-center[0],dz=goal[1]-center[1];
    const float length=float(std::sqrt(double(std::fma(dx,dx,float(dz*dz)))));
    demand(std::isfinite(length),"Native smoothing guard: nonfinite corridor");
    if(length<1.f)return false;
    const float inverse=1.f/length,nx=dx*inverse,nz=dz*inverse,negativeX=-nx;
    const float alongOrigin=std::fma(nx,center[0],float(nz*center[1]));
    const float acrossOrigin=-std::fma(nz,center[0],float(negativeX*center[1]));
    for(const auto& c:circles){
        demand(std::isfinite(c.x)&&std::isfinite(c.z)&&std::isfinite(c.radius),"Native smoothing guard: nonfinite restriction");
        const float negativeAlong=-std::fma(nx,c.x,float(nz*c.z));
        const float across=acrossOrigin+std::fma(nz,c.x,float(negativeX*c.z));
        if(float(std::fabs(double(across)))>=c.radius)continue;
        const float along=-(negativeAlong+alongOrigin);
        if(along>-c.radius&&along<float(length+c.radius))return true;
    }
    return false;
}
AiPathSmoothing::AiPathSmoothing(AiPathProgress& progress,AiPathPlanner& planner,const AiPathfindingSetup& setup,
                               AiAStarPool& pool,AiPathSmoothingState& state,AiPathSmoothingProviders providers)
    :progress_(progress),planner_(planner),setup_(setup),pool_(pool),state_(state),providers_(std::move(providers)){}
bool AiPathSmoothing::next(bool& reachedEnd,AiMapPosition& output){
    reachedEnd=false;
    if(progress_.active().phase==AiBotPathPhase::Failed)return false;
    if(state_.bypassState){
        auto& path=progress_.active();path.advanceOffset=0;reachedEnd=originalAiReachedEndOfPath(path);
        demand(!path.local.empty(),"Native smoothing guard: bypassed path has no point");output=path.local.front();return true;
    }
    demand(bool(providers_.avoidanceCount),"Path smoothing requires actual retained avoidance-list count");
    if(progress_.active().phase!=AiBotPathPhase::Strategic&&providers_.avoidanceCount()&&(progress_.active().flags&4u)){
        demand(bool(providers_.resolveAvoidStartingPoint),"Changed avoidance requires original starting-point resolver");
        auto starts=providers_.resolveAvoidStartingPoint();
        if(!starts){progress_.active().phase=AiBotPathPhase::Failed;return false;}
        auto& path=progress_.active();
        if(path.phase==AiBotPathPhase::Ready)path.phase=AiBotPathPhase::Local;
        else if(path.phase==AiBotPathPhase::Local&&(path.flags&2u)&&
                (path.strategic.empty()||!same(path.strategic.front(),path.completedStrategicPoint.value())))
            path.strategic.push_front(path.completedStrategicPoint.value());
        path.local.clear();for(auto p:*starts)path.local.push_back({uint32_t(word(p.x)),0,uint32_t(word(p.z))});
        planner_.obstaclesChanged=false;path.flags&=~4u;
        if(progress_.resource!=-1)pool_.release(progress_.resource);
    }
    demand(bool(providers_.searchType)&&bool(providers_.physical.position),"Path smoothing requires live Mobile type and Information position");
    const auto type=providers_.searchType();demand(type<setup_.vehicles().size(),"Native smoothing guard: invalid Mobile search type");
    const auto position=providers_.physical.position();AiMapPoint center{0,0};
    if(providers_.avoidanceCount()){
        demand(providers_.physical.smallestRadius&&providers_.physical.sphereLocalOffset&&providers_.physical.transformation,
               "Avoidance smoothing requires actual Physical sphere and Information transformation");
        (void)providers_.physical.smallestRadius(); // original discarded call precedes offset
        const auto offset=providers_.physical.sphereLocalOffset();const auto& matrix=providers_.physical.transformation();
        V3 rotated;for(unsigned i=0;i<3;++i)rotated[i]=std::fma(matrix.columns[2][i],offset.z,
            std::fma(matrix.columns[0][i],offset.x,float(matrix.columns[1][i]*offset.y)));
        const auto current=providers_.physical.position();center={rotated.x+current.x,rotated.z+current.z};
    }
    auto& path=progress_.active();planner_.newIntermediatePoint=false;path.advanceOffset=0;
    const int32_t x=word(position.x),z=word(position.z);const AiMapPosition current{uint32_t(x),uint32_t(word(position.y)),uint32_t(z)};
    const auto vehicle=setup_.localVehicle(type);const auto& minimum=vehicle.map->level(vehicle.minimumLevel);
    bool continuation=false;
    if(valid(minimum,current)){
        const auto count=std::min(path.local.size(),size_t(setup_.vehicles()[type].smoothing));
        demand(count<=size_t(INT32_MAX),"Native smoothing guard: oversized local queue");int32_t selected=int32_t(count)-1;
        for(;selected>=0;--selected){
            const auto target=point(path.local[size_t(selected)]);
            const auto& map=vehicle.map->level(setup_.vehicles()[type].smoothingLevel);
            if(!originalAiMapTrace(map,{position.x,position.z},target))continue;
            if(providers_.avoidanceCount()&&originalAiSmoothingCorridorBlocked(center,target,planner_.restrictions))continue;
            path.advanceOffset=selected;break;
        }
        if(selected<0&&progress_.resource==-1){increment(state_.failureCounters);continuation=true;}
    }
    state_.lastPosition={x,z};
    if(uint32_t(path.advanceOffset)>=path.local.size()){path.advanceOffset=0;planner_.newIntermediatePoint=true;}
    demand(!path.local.empty(),"Native smoothing guard: admitted path has no local point");output=path.local[size_t(path.advanceOffset)];
    const float dx=position.x-path.targetXZ[0],dz=position.z-path.targetXZ[1];const float distanceSquared=std::fma(dx,dx,float(dz*dz));
    if(!continuation&&progress_.resource==-1){
        demand(providers_.physical.transformation&&providers_.rotationalSpeed&&providers_.speedMagnitude,
               "Path smoothing requires actual current-equipment transformation and Mobile motion");
        (void)providers_.physical.transformation();const float turnY=providers_.rotationalSpeed().y;
        const float speed=providers_.speedMagnitude(),removal=progress_.removalDistance(providers_.physical);
        if(float(removal*removal)<=distanceSquared||(speed>=1.f&&turnY>=.1f))state_.failureCounters={0,0};
        else increment(state_.failureCounters);
        continuation=state_.failureCounters[0]>150u;
    }
    if(continuation)path.flags|=1u;else path.flags&=~1u;
    if(state_.failureCounters[0]>400u){path.phase=AiBotPathPhase::Failed;if(progress_.resource!=-1)pool_.release(progress_.resource);return false;}
    reachedEnd=originalAiReachedEndOfPath(path);return true;
}
}
