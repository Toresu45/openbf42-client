// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_path_planner.hpp"
#include "ai_path_geometry.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiPathPlanner::AiPathPlanner(AiPathProgress& progress,AiPathfindingSetup& setup,AiAStarPool& pool,AiPathPlannerProviders providers,std::vector<AiLocalRestriction>* borrowedRestrictions,bool* borrowedObstacleFlag)
    :progress_(progress),setup_(setup),pool_(pool),providers_(std::move(providers)),restrictions(borrowedRestrictions?*borrowedRestrictions:ownedRestrictions_),
     obstaclesChanged(borrowedObstacleFlag?*borrowedObstacleFlag:ownedObstaclesChanged_){}
size_t AiPathPlanner::searchType()const{
    demand(bool(providers_.searchType),"Path planner requires actual Mobile search-type provider");
    const auto type=providers_.searchType();demand(type<setup_.vehicles().size(),"Native path guard: invalid Mobile search type");return type;
}
AiPathPlanningResult AiPathPlanner::strategic(){
    auto& path=progress_.active();bool resume=true;
    if(progress_.resource==-1){
        const auto vehicle=setup_.localVehicle(searchType());
        if(originalAiSameStrategicArea(*vehicle.strategicMap,path.encodedStart.value(),path.encodedGoal.value())){
            path.phase=AiBotPathPhase::Local;return {true,false,false};
        }
        if(!pool_.require(progress_.resource))return {true,false,true};
        resume=false;
    }
    const auto type=searchType();
    const auto result=setup_.strategicSearch(progress_.resource,type,path.encodedStart.value(),path.encodedGoal.value(),.01f,path.searchBudget.value(),providers_.clock,resume);
    if(result==AiSearchResult::Failed){path.phase=AiBotPathPhase::Failed;pool_.release(progress_.resource);return {};}
    if(result==AiSearchResult::Pending)return {true,true,false};
    for(auto point:pool_.resource(progress_.resource).consumePath())path.pushBack(point);
    pool_.release(progress_.resource);
    if(!path.strategic.empty())path.strategic.pop_front();
    if(path.strategic.size()==1)path.strategic.pop_front();
    path.phase=AiBotPathPhase::Local;return {true,false,false};
}
AiPathPlanningResult AiPathPlanner::local(){
    auto& path=progress_.active();const auto type=searchType();bool resume=true;
    if(progress_.resource==-1){
        if(path.local.size()>=setup_.vehicles()[type].smoothing)return {true,false,false};
        if(!pool_.require(progress_.resource))return {true,false,true};
        resume=false;obstaclesChanged=false;path.flags&=~4u;
    }
    if(!resume){
        if(path.strategic.empty()){path.segmentTolerance=path.targetTolerance;path.segmentGoal=path.target;}
        else{
            demand(bool(providers_.uniform),"Strategic local continuation requires shared ref2::Rand");
            const float draw=providers_.uniform();demand(std::isfinite(draw),"Native path guard: nonfinite shared random value");
            path.segmentTolerance=std::fma(14.f,draw,10.f);
            for(const auto& circle:restrictions)if(path.segmentTolerance<circle.radius)path.segmentTolerance=circle.radius;
            path.segmentTolerance.value()+=1.f;
            const auto vehicle=setup_.localVehicle(type);
            path.segmentGoal=originalAiStrategicPosition(*vehicle.strategicMap,path.strategic.front());
        }
    }
    demand(!path.local.empty(),"Native path guard: initialized local path has no starting point");
    // Passing back() by reference is deliberate: restricted initialization can
    // project that already buffered start before cloning its query.
    const auto result=setup_.restrictedLocalSearch(progress_.resource,searchType(),path.local.back(),path.segmentGoal.value(),
        path.segmentTolerance.value(),restrictions,providers_.terrain,path.searchBudget.value(),providers_.clock,resume);
    if(result==AiSearchResult::Failed){path.phase=AiBotPathPhase::Failed;pool_.release(progress_.resource);return {};}
    if(result==AiSearchResult::Pending)return {true,true,false};
    for(auto point:pool_.resource(progress_.resource).consumePath())path.pushBack(point);
    if(path.strategic.empty()&&path.targetTolerance!=0){
        // Retail performs two sqrt calls but discards their results. They do
        // not reject an accepted path or change its endpoint/tolerance.
        const auto last=path.local.back();const float x=float(int32_t(last.x)),z=float(int32_t(last.z));
        const float dx=x-float(int32_t(path.target.value().x)),dz=z-float(int32_t(path.target.value().z));
        volatile double discarded=std::sqrt(double(std::fma(dx,dx,float(dz*dz))));
        const float ox=x-path.targetXZ[0],oz=z-path.targetXZ[1];discarded=std::sqrt(double(std::fma(ox,ox,float(oz*oz))));(void)discarded;
    }
    pool_.release(progress_.resource);
    if(path.strategic.empty())path.phase=AiBotPathPhase::Ready;
    else{path.completedStrategicPoint=path.strategic.front();path.flags|=2u;path.strategic.pop_front();}
    newIntermediatePoint=true;return {true,false,false};
}
AiPathPlanningResult AiPathPlanner::update(double budget){
    demand(bool(providers_.updatePotentialObstacles),"Path planner requires original obstacle update producer");
    providers_.updatePotentialObstacles();progress_.active().searchBudget=budget;
    switch(progress_.active().phase){
    case AiBotPathPhase::Strategic:return strategic();
    case AiBotPathPhase::Local:return local();
    case AiBotPathPhase::Ready:
        if(progress_.activeCache==4&&originalAiReachedEndOfPath(progress_.active())){
            demand(progress_.previousCache.has_value(),"Temporary path cache has no original predecessor");progress_.setActiveCache(*progress_.previousCache);
        }return {true,false,false};
    case AiBotPathPhase::Failed:
        if(progress_.activeCache==4){demand(progress_.previousCache.has_value(),"Temporary path cache has no original predecessor");progress_.setActiveCache(*progress_.previousCache);progress_.active().phase=AiBotPathPhase::Failed;}
        return {};
    }return {};
}
}
