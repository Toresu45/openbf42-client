// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_fire_memory.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
void AiIncomingFireMemory::eventProjectile(AiFireObject fire,uint32_t attacker){incoming_.push_back({std::move(fire),attacker});}
void AiIncomingFireMemory::update(const std::function<std::optional<int>()>& physical,const std::function<double()>& time){
    demand(bool(physical)&&bool(time),"Missing original incoming-fire Physical/time providers");
    total_=againstSelf_=0;
    const auto actual=physical();const int category=actual.value_or(0);demand(category>=0&&category<6,"Native guard: incoming-fire Physical category outside original six entries");
    const float quotient=60.f/float(incoming_.size());const float shortLifetime=5.f>=quotient?quotient:5.f;
    const auto strength=[&](const AiFireObject& fire,size_t n){const float age=float(time()-double(fire.time));return fire.strength[n]/std::fma(fire.decay,age,1.f);};
    for(auto it=incoming_.begin();it!=incoming_.end();){auto& record=*it;const float scale=record.fire.amplified?10.f:1.f;
        for(size_t n=0;n<6;++n)total_=std::fma(scale,strength(record.fire,n),total_);
        if(actual)againstSelf_=std::fma(scale,strength(record.fire,size_t(category)),againstSelf_);
        const float age=float(time()-double(record.fire.time));
        if(!(age<=shortLifetime)){
            const auto prior=attackers_.find(record.attacker);
            if(prior==attackers_.end()||prior->second!=&record){it=incoming_.erase(it);continue;}
        }else {
            const auto result=attackers_.emplace(record.attacker,&record);
            if(!result.second&&!(result.first->second->fire.time>=record.fire.time))result.first->second=&record;
        }
        ++it;
    }
    attackerStrength_=0;
    const float duration=300.f/float(attackers_.size());const float lifetime=10.f>=duration?10.f:duration;
    for(auto it=attackers_.begin();it!=attackers_.end();){const auto& fire=it->second->fire;const float age=float(time()-double(fire.time));
        if(age>=lifetime){it=attackers_.erase(it);continue;}
        attackerStrength_+=strength(fire,size_t(category));++it;
    }
}
bool AiIncomingFireMemory::isAttacking(uint32_t attacker,float& lastTime)const{const auto it=attackers_.find(attacker);if(it==attackers_.end()){lastTime=-1000.f;return false;}lastTime=it->second->fire.time;return true;}
std::vector<const AiFireObject*> AiIncomingFireMemory::incoming()const{
    std::vector<const AiFireObject*> out;out.reserve(incoming_.size());for(const auto& entry:incoming_)out.push_back(&entry.fire);return out;
}
std::vector<std::pair<uint32_t,const AiFireObject*>> AiIncomingFireMemory::attackers()const{
    std::vector<std::pair<uint32_t,const AiFireObject*>> out;out.reserve(attackers_.size());for(const auto& [handle,entry]:attackers_)out.emplace_back(handle,&entry->fire);return out;
}
}
