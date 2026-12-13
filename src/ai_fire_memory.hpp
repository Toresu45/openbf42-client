// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_spawn_selection.hpp"
#include <list>
namespace bf {
// FireObject0x675a3c retains both original world points, copies all six combat
// strengths, and stores the supplied float timestamp/decay. No clock invention.
struct AiFireObject {
    bool amplified=false;
    AiSpawnWorldPosition first{},second{};
    std::array<float,6> strength{};
    float time=0,decay=0;
};
class AiIncomingFireMemory {
    struct Record {AiFireObject fire;uint32_t attacker;};
    std::list<Record> incoming_;
    std::map<uint32_t,Record*> attackers_;
    float total_=0,againstSelf_=0,attackerStrength_=0;
public:
    AiIncomingFireMemory()=default;
    AiIncomingFireMemory(const AiIncomingFireMemory&)=delete;
    AiIncomingFireMemory& operator=(const AiIncomingFireMemory&)=delete;
    // Original event_projectile appends, preserving repeated attacker IDs.
    // Caller must supply a real FireObject producer; this does not infer shots
    // from damage, proximity, projectile-passed-point or player input.
    void eventProjectile(AiFireObject,uint32_t attackerInformation);
    // Exact updateMemory tail0x6feb24..6fef20, after sensing/classification.
    // nullopt is actual absent Physical, not an unavailable provider. Timer is
    // queried separately for every original virtual+8 call, not snapshotted.
    void update(const std::function<std::optional<int>()>& currentPhysicalStrengthType,
        const std::function<double()>& aiTime);
    bool isAttacking(uint32_t attacker,float& lastTime)const;
    float incomingTotal()const{return total_;}
    float incomingAgainstSelf()const{return againstSelf_;}
    float attackerStrength()const{return attackerStrength_;}
    void clearIncoming(){
        // The index borrows the FireObjects in this list. Its stale retail
        // pointers cannot be used after reset deletes those objects.
        attackers_.clear();incoming_.clear();total_=againstSelf_=0;
    }
    size_t incomingCount()const{return incoming_.size();}
    size_t attackerCount()const{return attackers_.size();}
    // BotMain+0x14c and +0x168, consumed separately by BBScout. Snapshot
    // borrowed pointers preserve original list/ordered-map iteration; callers
    // may not update/remove memory while consuming them.
    std::vector<const AiFireObject*> incoming()const;
    std::vector<std::pair<uint32_t,const AiFireObject*>> attackers()const;
};
}
