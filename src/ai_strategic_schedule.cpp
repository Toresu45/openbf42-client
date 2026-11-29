// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_schedule.hpp"
#include "ai_strategic_roster.hpp"
#include "binary.hpp"
namespace bf {
namespace {
template<class F> void required(const F& f){demand(bool(f),"Missing original SAI phase/timer provider");}
void call(const std::function<void()>& f){required(f);f();}
}
void originalAiUpdateStrategicSchedule(AiStrategicSchedule& s,float budget,
    const std::vector<float*>& slots,const AiStrategicScheduleProviders& p,const AiStrategicRoster* liveRoster){
    required(p.budgetTime);
    const float start=float(p.budgetTime());
    if(liveRoster){
        for(size_t i=0;i<liveRoster->slotCount();++i){
            if(!liveRoster->info(int(i)))continue;
            required(p.deltaTime);
            const double delta=p.deltaTime();
            auto* entry=liveRoster->info(int(i)); // 6226c4 rereads the actual slot after delta.
            demand(entry,"SAI elapsed update dereferences a removed current roster slot");
            entry->elapsed=float(double(entry->elapsed)+delta);
        }
    }else{
        for(float* elapsed:slots)if(elapsed){required(p.deltaTime);*elapsed=float(double(*elapsed)+p.deltaTime());}
    }
    const float limit=.95f*budget;
    // Original bgt admits unordered values; do not rewrite this as <=.
    auto exhausted=[&]{return p.budgetTime()-double(start)>double(limit);};
    unsigned next=s.phase;
    for(;;)switch(next){
    case 18:s.phase=0;[[fallthrough]];
    case 0:s.phase=2;if(exhausted())return;next=2;break;
    case 2:call(p.updateStrengths);s.phase=1;if(exhausted())return;next=1;break;
    case 1:
        required(p.updateMap);if(!p.updateMap(.95f*budget))return;
        s.phase=3;if(exhausted())return;next=3;break;
    case 3:{
        required(p.updateFrequency);const double frequency=p.updateFrequency();
        required(p.time);const float elapsed=float(p.time()-double(s.timingOrigin));
        // Original ble: equality waits, unordered proceeds.
        if(double(elapsed)<=frequency)return;
        call(p.prepareUpdate);s.phase=5;if(exhausted())return;next=5;break;
    }
    case 5:{
        const float deadline=limit+start;bool complete=false;
        // Unlike the bgt gates above, this loop uses ordered <=.
        while(p.budgetTime()<=double(deadline)){
            required(p.updateOneStrategicObject);
            if(p.updateOneStrategicObject()){complete=true;break;}
        }
        if(!complete)return;
        s.phase=6;if(exhausted())return;next=6;break;
    }
    case 6:call(p.chooseStrategy);s.phase=7;if(exhausted())return;next=7;break;
    case 7:call(p.modifyTemperatures);s.phase=8;if(exhausted())return;next=8;break;
    case 8:call(p.updateBotPositions);s.phase=9;if(exhausted())return;next=9;break;
    case 9:call(p.updateDistribution);s.phase=10;if(exhausted())return;next=10;break;
    case 10:
        call(p.distributeResources);required(p.currentStrategyDefenceWeight);
        s.phase=p.currentStrategyDefenceWeight()==0?14:11;
        if(exhausted())return;
        // Assembly falls into defence even when it stored phase14. That phase
        // only dispatches after a yield/reentry; do not "fix" the retail path.
        next=11;break;
    case 11:call(p.distributeDefence);s.phase=12;if(exhausted())return;next=12;break;
    case 12:call(p.distributeAttack);s.phase=13;if(exhausted())return;next=13;break;
    case 13:call(p.distributeArtillery);s.phase=18;(void)p.budgetTime();return;
    case 14:call(p.distributeWithoutAttack);s.phase=18;(void)p.budgetTime();return;
    default:return; // original jump table has no work for4,15,16,17 or >18.
    }
}
}
