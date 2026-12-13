// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_sensing.hpp"
#include "ai_spotted_counter.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
simd::float3 originalAiVisionWorldPoint(const simd::float4x4& m,simd::float3 p){simd::float3 out;
    for(unsigned n=0;n<3;++n){float v=m.columns[1][n]*p.y;v=std::fma(m.columns[0][n],p.x,v);v=std::fma(m.columns[2][n],p.z,v);out[n]=m.columns[3][n]+v;}return out;
}
namespace {
float time(const std::function<double()>& clock){demand(bool(clock),"Vision memory requires original AI timer");const float out=float(clock());demand(std::isfinite(out),"Native guard: nonfinite vision queue time");return out;}
}
void AiBotVisionMemory::erase(Queue::iterator i){if(next_==i)++next_;byHandle_.erase(i->second->information);queue_.erase(i);}
void AiBotVisionMemory::requeue(Queue::iterator old,const std::function<double()>& clock){
    const auto handle=old->second->information;const float previousTime=old->first;
    const auto restoreBefore=std::next(old);const bool atCursor=next_==old;if(atCursor)++next_;
    auto retained=std::move(old->second);queue_.erase(old);
    // Retail frees/reallocates the timestamp node. Extract/reinsert would
    // guarantee node-address reuse, changing the budgeted pass's stop test.
    try{const float stamp=time(clock);byHandle_.at(handle)=queue_.emplace(stamp,std::move(retained));}
    catch(...){
        // Native failure containment: preserve ownership after an invalid
        // timer/provider. Completed observations/notifications stay completed.
        if(retained){try{auto restored=queue_.emplace_hint(restoreBefore,previousTime,std::move(retained));
            byHandle_.at(handle)=restored;if(atCursor)next_=restored;}
            catch(...){byHandle_.erase(handle);throw;}}
        else byHandle_.erase(handle);
        throw;
    }
}
void AiBotVisionMemory::spotted(const AiVisionInformation& target,simd::float3 local,uint32_t pointIndex,const AiVisionEventServices& p){
    demand(target.setTime&&target.actualObjectWorld&&p.aiTime&&p.botSide&&p.firstChild&&p.nextChild,"Spotted event requires actual Information/hierarchy services");
    const double observed=p.aiTime();demand(std::isfinite(observed),"Native guard: nonfinite sighting time");target.setTime(observed);
    uint32_t cursor=UINT32_MAX;const auto* child=p.firstChild(cursor,p.botSide());
    while(child){demand(bool(child->setTime),"Spotted child lacks original Information update");child->setTime(observed);child=p.nextChild(cursor,p.botSide());}
    auto found=byHandle_.find(target.handle);
    if(found!=byHandle_.end()&&!found->second->second->lost)return;
    std::unique_ptr<AiSpottedObject> record;
    if(found==byHandle_.end()){record=std::make_unique<AiSpottedObject>();record->information=target.handle;}
    else {auto i=found->second;record=std::move(i->second);if(next_==i)++next_;queue_.erase(i);}
    record->localPoint=local;record->pointIndex=pointIndex;record->lost=false;
    record->worldPoint=originalAiVisionWorldPoint(target.actualObjectWorld(),local);
    const float now=time(p.aiTime);auto placed=queue_.emplace(now,std::move(record));byHandle_[target.handle]=placed;
}
void AiBotVisionMemory::successfulRevisit(const AiVisionInformation& observer,const AiVisionInformation& target,simd::float3 local,
    simd::float3 world,uint32_t notificationPointIndex,const AiVisionRevisitServices& p){
    demand(target.setTime&&p.aiTime&&p.observerIdentity&&p.isPrimary&&p.botSide&&p.botForInformation&&p.firstChild&&p.nextChild,
        "Successful vision revisit lacks actual observation/hierarchy/notification services");
    auto found=byHandle_.find(target.handle);demand(found!=byHandle_.end(),"Successful vision revisit has no retained sighting");
    auto* record=found->second->second.get();
    // 0x6fe4fc..0x6fe564: target setTime precedes all retained sample writes.
    const double observed=p.aiTime();demand(std::isfinite(observed),"Native guard: nonfinite vision revisit time");
    target.setTime(observed);record->lost=false;record->localPoint=local;record->worldPoint=world;
    // r15 is the observing bot's Information; r16 is the seen target.
    // 0x6fe568 resolves the OBSERVER primary and its cooperating child bots.
    const AiVisionInformation* primary=&observer;
    if(!p.isPrimary(observer)){
        demand(bool(p.parentInformation),"Vision revisit lacks actual secondary-parent Information resolver");
        primary=p.parentInformation(observer,p.botSide());
        demand(primary,"Vision revisit reached unavailable original primary Information");
    }
    auto notify=[&](const AiVisionInformation& recipient){
        const auto bot=p.botForInformation(recipient);if(!bot)return;
        demand(bot->identity,"Vision revisit BotManager returned an absent bot identity");
        if(bot->identity==p.observerIdentity)return;
        demand(bool(bot->spotted),"Vision revisit lacks actual other-bot sighting event");
        bot->spotted(target,local,notificationPointIndex);
    };
    notify(*primary);
    uint32_t cursor=UINT32_MAX;const auto* child=p.firstChild(*primary,cursor,p.botSide());
    while(child){notify(*child);child=p.nextChild(*primary,cursor,p.botSide());}
    // The queue node changes, but the sighting identity and old lostTime remain.
    // Keep the native cursor off the erased node just as other memory mutations.
    found=byHandle_.find(target.handle);
    demand(found!=byHandle_.end()&&found->second->second.get()==record,"Vision revisit notification removed its retained sighting");
    requeue(found->second,p.aiTime);
}
const AiSpottedObject* AiBotVisionMemory::find(uint32_t h)const{auto i=byHandle_.find(h);return i==byHandle_.end()?nullptr:i->second->second.get();}
AiSpottedObject* AiBotVisionMemory::find(uint32_t h){auto i=byHandle_.find(h);return i==byHandle_.end()?nullptr:i->second->second.get();}
void AiBotVisionMemory::notifyTarget(uint32_t h,int32_t increment){
    auto* record=find(h);if(!record)return;
    addSpottedCounter(record->notificationCount,increment);
}
std::vector<uint32_t> AiBotVisionMemory::revisitOrder()const{std::vector<uint32_t> out;for(const auto& [stamp,item]:queue_){(void)stamp;out.push_back(item->information);}return out;}
AiVisionMemoryPassResult AiBotVisionMemory::revisitBudgeted(const double& budget,const AiVisionMemoryPassServices& p){
    demand(bool(p.budgetTime),"Vision memory pass lacks original performance timer");
    const double started=p.budgetTime();demand(std::isfinite(started),"Native vision guard: nonfinite performance timer");
    AiVisionMemoryPassResult result;if(queue_.empty())return result;
    demand(bool(p.begin)&&bool(p.visit),"Vision memory pass lacks actual observer/target providers");p.begin();
    const double available=budget;demand(std::isfinite(available),"Native vision guard: nonfinite memory budget");
    // Integer address tokens preserve the original pointer comparison without
    // retaining/dereferencing a C++ iterator after its node has been erased.
    auto token=[&](Queue::iterator i)->uintptr_t{return i==queue_.end()?0:reinterpret_cast<uintptr_t>(std::addressof(*i));};
    const uintptr_t first=token(next_);
    for(;;){
        if(next_==queue_.end())next_=queue_.begin();
        auto current=next_++;auto* record=current->second.get();const auto handle=record->information;
        ++result.visited;
        if(!p.visit(*record)){
            const auto retained=byHandle_.find(handle);
            demand(retained!=byHandle_.end()&&retained->second==current&&retained->second->second.get()==record,
                "Invalid vision target callback changed its retained queue node");
            erase(current);++result.invalid;
        }
        const double finished=p.budgetTime();demand(std::isfinite(finished),"Native vision guard: nonfinite performance timer");
        if(token(next_)==first||!(finished-started<available)||queue_.empty())break;
    }
    return result;
}
void AiBotVisionMemory::lostVisibility(uint32_t handle,bool alive,const std::function<double()>& timer){
    demand(bool(timer),"Vision loss requires original AI timer");
    auto found=byHandle_.find(handle);demand(found!=byHandle_.end(),"Visibility result has no original sighting record");auto i=found->second;auto& record=*i->second;
    if(!record.lost){record.lost=true;record.lostTime=time(timer);}
    else {demand(record.lostTime.has_value(),"Lost vision record lacks original timestamp");const float elapsed=float(double(timer())-double(*record.lostTime));if(60.f<elapsed||!alive){erase(i);return;}}
    requeue(i,timer);
}
AiBotVisionMemory::Classified AiBotVisionMemory::classify(const std::function<int()>& botSide,
    const std::function<std::optional<AiVisionSideInformation>(uint32_t)>& resolve){
    demand(bool(resolve)&&bool(botSide),"Vision classification requires actual Information/side providers");Classified out;
    spottedEnemyCount_=0;
    for(auto i=queue_.begin();i!=queue_.end();){const auto current=i++;const auto information=resolve(current->second->information);if(!information)continue;
        demand(bool(information->side),"Resolved vision Information lacks getSide");
        const int side=information->side(); // getSide before BotMain side read
        if(side==botSide()){erase(current);next_=i;continue;}
        // The original calls getSide again on the SAME resolved Information.
        if(information->side()==0)out.neutral.push_back(current->second.get());
        else{
            out.enemies.push_back(current->second.get());
            ++spottedEnemyCount_;
        }
    }
    return out;
}
}
