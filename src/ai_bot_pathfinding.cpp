// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_pathfinding.hpp"
#include "binary.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {template<class F>void require(const F& f,const char* message){demand(bool(f),message);}}
void originalAiBindPathPlanner(AiBotRuntimeEntry& entry,AiPathPlanner& planner){
    entry.updatePathfinding=[&planner](const double& budget,bool& pending,bool* busy){
        pending=false;if(busy)*busy=false;
        const auto result=planner.update(budget);
        pending=result.pending;if(busy)*busy=result.busy;return result.accepted;
    };
}
void AiBotPathfinding::action(AiBotObjectMap& objects,const AiBotScheduleConfig& config,double budget,
    const std::function<double()>& clock){
    require(clock,"Missing original BotManager pathfinding CPU clock");
    const double deadline=budget+clock();
    // Original drains admissions even when the enclosing budget has expired.
    while(!objects.pathfindingHeap().empty()){
        auto& entry=*objects.popPathfinding();const double began=clock();
        require(entry.currentEquipment,"Missing original pathfinding equipment lookup");
        const auto* equipment=entry.currentEquipment();
        if(!equipment||!(equipment->flags&4u))continue;
        require(entry.updatePathfinding,"Missing original BotMain pathfinding update");
        bool pending=false,busy=false;const double zeroBudget=0.;
        if(entry.updatePathfinding(zeroBudget,pending,&busy)){
            if(pending){
                entry.pathfindingRunTime=clock()-began;entry.field14=true;
                pending_.push_back(&entry);entry.pathfindingPriority=0;continue;
            }
            if(busy){
                entry.pathfindingStalled=true;
                require(entry.lod,"Missing original pathfinding LOD getter");
                const int lod=entry.lod();
                if(lod>=0&&lod<3)entry.pathfindingPriority+=config.lodTicks[unsigned(lod)];
                continue;
            }
        }
        entry.pathfindingPriority=0;entry.field14=false;
    }
    if(pending_.empty())return;
    double remaining=deadline-clock();
    // fcmpo/blt: unordered does not take the early-return branch.
    if(remaining<0.)return;
    for(auto it=pending_.begin();it!=pending_.end();){
        auto& entry=**it;
        require(entry.isDead,"Missing original pending-path death getter");
        if(entry.isDead()){
            it=pending_.erase(it);entry.field14=false;entry.pathfindingPriority=0;continue;
        }
        const double began=clock();
        require(entry.updatePathfinding,"Missing original retained BotMain pathfinding update");
        bool pending=false;
        const bool accepted=entry.updatePathfinding(remaining,pending,nullptr);
        entry.pathfindingRunTime+=clock()-began;
        if(accepted&&pending){++it;continue;}
        entry.lastPathfindingSucceeded=accepted;
        entry.pathfindingPriority=0;entry.field14=false;it=pending_.erase(it);
        const double now=clock();
        if(deadline<now)return;
        remaining=deadline-now;
    }
}
}
