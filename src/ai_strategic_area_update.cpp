// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_area_update.hpp"
#include "ai_strategic_side.hpp"
#include "ai_steering.hpp"
#include "binary.hpp"
#include <cstring>
#pragma STDC FP_CONTRACT OFF

namespace bf {
namespace {
template<class T,class U> T wordAs(U value){
    static_assert(sizeof(T)==4 && sizeof(U)==4);
    T result;
    std::memcpy(&result,&value,sizeof(result));
    return result;
}

void sampleStrategic(AiStrategicAreaSample& state,const AiStrategicAreaObservation& input){
    // The second original call supplies two strategic float/count pairs, but
    // the shared sampler reads six. Preserve the aliases and never synthesize
    // data for stack words unwritten by this invocation.
    std::array<std::optional<float>,6> values,counts;
    for(size_t i=0;i<2;++i){
        values[i]=input.enemyStrategicSample[i];
        counts[i]=static_cast<float>(input.enemyStatusSample[i]);
        values[i+2]=wordAs<float>(int32_t(input.enemyStatusSample[i]));
    }
    if(input.controlPointQueryWords){
        const auto& words=*input.controlPointQueryWords;
        values[4]=words[0];
        values[5]=words[1];
        for(size_t i=0;i<4;++i)counts[i+2]=static_cast<float>(wordAs<int32_t>(words[i]));
    }
    const float divisor=static_cast<float>(state.count)+state.weight;
    const float retained=static_cast<float>(state.count)/divisor,weight=state.weight/divisor;
    auto blend=[&](std::optional<float>& old,const std::optional<float>& sample){
        if(old && sample)old=std::fma(weight,*sample,retained * *old);
        else old.reset();
    };
    for(size_t i=0;i<6;++i){
        blend(state.values[i],values[i]);
        blend(state.counts[i],counts[i]);
    }
}

void finishObservation(AiStrategicAreaRuntime& area,size_t index){
    auto& input=area.sides[index];
    area.battleStatistics[index].sample(input.enemyBattleSample,input.enemyCategorySample);
    sampleStrategic(area.strategicStatistics[index],input);
    const float strength=std::max(1.f,static_cast<float>(input.enemyStrategicStrength));
    const bool owned=input.status==0;
    const float factor=2.f-originalAiSCurve(owned ? area.ownedDefenseInput[index] : input.control);
    const float desired=(owned ? strength : (1.25f*strength))*factor;
    demand(std::isfinite(desired) && desired>=-2147483648.f && double(desired)<2147483648.,
        "Strategic area desired strength outside original fctiwz range");
    input.enemyStrategicStrength=static_cast<int>(desired);
}

void markDirty(AiStrategicAreaRuntime& area,size_t index,const AiStrategicAreaUpdateSources& sources){
    area.dirty[index]=1;
    demand(bool(sources.vehicleGroupCount),"SAI area dirty flag requires current settings vehicle group count");
    auto& groups=area.groupDirty[index];
    if(sources.vehicleGroupCount()==0){
        demand(!groups.empty(),"Unbound original strategic area dirty allocation");
        groups[0]=1;
        return;
    }
    for(int i=0;i<sources.vehicleGroupCount();++i){
        demand(size_t(i)<groups.size(),"Strategic group dirty write exceeds its original allocation");
        groups[size_t(i)]=1;
    }
}

const std::vector<AiStrategicAreaRuntime*>& actualAreas(const AiStrategicAreaUpdateSources& sources){
    demand(bool(sources.strategicAreas),"Missing original strategic-object manager");
    const auto* areas=sources.strategicAreas();
    demand(areas,"Missing original strategic-object manager inventory");
    return *areas;
}
}

namespace {
AiStrategicBotInfo& botInfo(AiStrategicSide& side,int slot){
    auto* info=side.roster().info(slot);
    demand(info && info->bot,"Strategic release reached an unbound stable BotInfo");
    return *info;
}
int botId(AiStrategicBotInfo& record){
    demand(record.bot && record.bot->id,"Strategic release requires the actual stable Bot ID");
    return record.bot->id();
}
void leaveAssignedOrAvailable(AiStrategicSide& side,int id){
    // The retail helper erases the iterator returned by find, including an
    // invalid end on inconsistent membership. Guard rather than free a sentinel.
    demand(side.assignedOrAvailable().erase(id)==1,"Missing strategic assigned/available membership");
}
}

void originalAiFreeAvailableStrategicBots(AiStrategicSide& side,std::set<int>& available){
    for(auto current=available.begin();current!=available.end();){
        const int slot=*current;
        auto& record=botInfo(side,slot);
        const int id=botId(record);
        current=available.erase(current);
        leaveAssignedOrAvailable(side,id);
        side.activeUnits().insert(botId(record));
    }
}

int originalAiReleaseAssignedResources(const AiStrategicAreaRuntime& releasing,int side,
        const AiStrategicAreaUpdateSources& sources){
    demand(bool(sources.publishedSide),"Area release requires the current Main side");
    auto* receiving=sources.publishedSide(side);
    demand(receiving && releasing.objectId,"Area release requires a side and manager-published object ID");
    const int id=*releasing.objectId;
    const auto& manager=actualAreas(sources);
    demand(id>=0 && size_t(id)<manager.size() && manager[size_t(id)],"Unbound released strategic object");
    const int team=receiving->side();
    demand(team==1 || team==2,"Invalid original strategic release team");
    auto& assigned=manager[size_t(id)]->assignedUnits[size_t(team-1)];
    int released=0;
    for(auto it=assigned.begin();it!=assigned.end();){
        const int slot=*it;
        auto& removing=botInfo(*receiving,slot);
        it=assigned.erase(it);
        leaveAssignedOrAvailable(*receiving,botId(removing));
        removing.assignedObject=-1;
        removing.field14=0.f;
        // releaseUnitsFromObject fetches the same stable slot again for free(false).
        auto& freeing=botInfo(*receiving,slot);
        (void)botId(freeing);
        freeing.assignedObject=-1;
        const auto& presentInventory=actualAreas(sources);
        // The lookup is retained even though free(false) does not dereference the result.
        const int present=freeing.presentObject;
        if(present>=0 && size_t(present)<presentInventory.size())(void)presentInventory[size_t(present)];
        receiving->activeUnits().insert(botId(freeing));
        ++released;
    }
    return released;
}

bool AiStrategicSide::updateOneStrategicObject(const AiStrategicAreaUpdateSources& sources){
    demand(!objectUpdateInterrupted_,"SAI object update cannot replay an interrupted partial pass");
    const auto& areas=actualAreas(sources);
    objectUpdateInterrupted_=true;
    if(beginObjectPass_){
        objectStatusChanged_=false;
        beginObjectPass_=false;
        objectPassStorage_=areas.data();
        objectCursor_=0;
        statistics_[0].clear();
        statistics_[1].clear();
    }
    auto at=[&](size_t i)->AiStrategicAreaRuntime&{
        demand(areas.data()==objectPassStorage_ && i<areas.size() && areas[i],
            "SAI area cursor reached missing, reallocated or unsupported inventory");
        return *areas[i];
    };
    auto& current=at(objectCursor_);
    demand(bool(sources.observation),"Missing original area observation inputs");
    const auto observation=sources.observation();
    const bool changed=originalAiObserveStrategicArea(current,side_,observation);
    const auto index=static_cast<size_t>(side_-1);
    finishObservation(current,index);
    objectStatusChanged_=objectStatusChanged_ || changed;
    auto& reread=at(objectCursor_);
    statistics_[reread.tacticalStatus(side_)==0 ? 0 : 1].add(reread.battleStatistics[index]);
    ++objectCursor_;
    const bool done=objectCursor_==areas.size();
    if(done && objectStatusChanged_){
        for(size_t i=0;i<areas.size();++i){
            markDirty(at(i),index,sources);
            originalAiReleaseAssignedResources(at(i),side_,sources);
        }
    }
    if(done)beginObjectPass_=true;
    objectUpdateInterrupted_=false;
    return done;
}
}
