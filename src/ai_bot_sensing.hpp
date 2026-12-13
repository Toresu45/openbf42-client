// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
#include <map>
namespace bf {
// Only fields initialized/consumed by the recovered sighting and revisit paths.
// Other SpottedObject combat estimates remain optional until their producers.
simd::float3 originalAiVisionWorldPoint(const simd::float4x4&,simd::float3);
struct AiSpottedObject {
    uint32_t information=UINT32_MAX;
    simd::float3 localPoint{};
    uint32_t pointIndex=UINT32_MAX;
    bool lost=false;
    std::optional<float> lostTime;
    simd::float3 worldPoint{};
    bool field28=false;
    std::array<float,8> estimates{},previousEstimates{};
    // Retail +0x30 is distinct from pointIndex(+0x10). Its producer/default
    // is established by BBPFireInfantery createPlan, not by sighting. BBFire
    // reads it only when field28(+0x28) is true. Preserve unwritten state until
    // that original combat initialization runs.
    std::optional<int32_t> field30;
    // +2c is incremented by NotifyBot; established alongside +30 by the
    // original combat initialization, never implicitly by the sight event.
    std::optional<int32_t> notificationCount;
};
struct AiVisionInformation {
    uint32_t handle=UINT32_MAX;
    std::function<void(double)> setTime;
    std::function<simd::float4x4()> actualObjectWorld;
};
struct AiVisionEventServices {
    std::function<double()> aiTime;
    std::function<int()> botSide;
    // Original firstChild/nextChild then getInformation(side) and generation
    // lookup. A genuinely absent/invalid result terminates the child loop.
    std::function<const AiVisionInformation*(uint32_t& cursor,int side)> firstChild,nextChild;
};
// updateMemory's successful revisit is distinct from event_SpottedEnemyObject:
// it always replaces the remembered sample, including an already-visible one.
struct AiVisionRevisitBot {
    const void* identity=nullptr;
    std::function<void(const AiVisionInformation&,simd::float3,uint32_t)> spotted;
};
struct AiVisionRevisitServices {
    std::function<double()> aiTime;
    const void* observerIdentity=nullptr;
    std::function<bool(const AiVisionInformation&)> isPrimary;
    // Observer's secondary branch: actual parent AIObject/getInformation(side)/generation
    // resolution. Required only when isPrimary returns false; null rejects the
    // original subsequently dereferenced, unavailable primary Information.
    std::function<const AiVisionInformation*(const AiVisionInformation&,int)> parentInformation;
    std::function<int()> botSide;
    // Actual BotManager::getBot(AIObject). A genuinely absent bot returns null.
    std::function<std::optional<AiVisionRevisitBot>(const AiVisionInformation&)> botForInformation;
    // Enumerate the observer's resolved primary children, with observer-side
    // Information lookup. Absent/invalid child Information ends the loop.
    std::function<const AiVisionInformation*(const AiVisionInformation&,uint32_t&,int)> firstChild,nextChild;
};
struct AiVisionMemoryPassServices {
    // IAITimer virtual+10; distinct from the observation clock at+8.
    std::function<double()> budgetTime;
    // Resolve observer and snapshot camera/exclusions once, only for a
    // nonempty queue. The retained frustum comes from the original sense phase.
    std::function<void()> begin;
    // Resolve the actual Information generation and AIObject first. False
    // means either is absent and removes this record. True requires performing
    // its actual sight check and successfulRevisit/lostVisibility operation;
    // it is not permission to replace an unavailable provider with success.
    std::function<bool(AiSpottedObject&)> visit;
};
struct AiVisionMemoryPassResult {size_t visited=0,invalid=0;};
// Resolve generation once, then retain that Information for both getSide calls.
struct AiVisionSideInformation {std::function<int()> side;};
class AiBotVisionMemory {
    using Queue=std::multimap<float,std::unique_ptr<AiSpottedObject>>;
    Queue queue_;
    std::map<uint32_t,Queue::iterator> byHandle_;
    Queue::iterator next_;
    size_t spottedEnemyCount_=0; // BotMain+dc, rebuilt by classification
    void erase(Queue::iterator);
    void requeue(Queue::iterator,const std::function<double()>&);
public:
    AiBotVisionMemory():next_(queue_.end()){}
    AiBotVisionMemory(const AiBotVisionMemory&)=delete;
    void clearSpotted(){
        byHandle_.clear();queue_.clear();next_=queue_.end();spottedEnemyCount_=0;
    }
    // Caller must already have the original successful visibility result.
    // This does not infer seeing a target from range, damage or a live handle.
    void spotted(const AiVisionInformation&,simd::float3 localPoint,uint32_t pointIndex,const AiVisionEventServices&);
    // Caller must supply an established successful original visibility sample.
    // The pre-ray producer already owns any retained pointIndex write (random
    // samples write even on failure). notificationPointIndex is the original
    // local scratch passed to other bots, not an unconditional record write.
    // Not a full sense/updateMemory scheduler or a first-sighting operation.
    void successfulRevisit(const AiVisionInformation& observer,const AiVisionInformation& target,simd::float3 localPoint,
        simd::float3 worldPoint,uint32_t notificationPointIndex,const AiVisionRevisitServices&);
    const AiSpottedObject* find(uint32_t)const;
    AiSpottedObject* find(uint32_t);
    void notifyTarget(uint32_t,int32_t increment);
    size_t size()const{return byHandle_.size();}
    size_t spottedEnemyCount()const{return spottedEnemyCount_;}
    std::vector<uint32_t> revisitOrder()const;
    // updateMemory0x6fdc98..0x6fe980, after hearing and before classification.
    // Preserve the saved queue-node address comparison, not a count snapshot
    // or a Spotted/handle identity. No arbitrary visit cap is introduced.
    AiVisionMemoryPassResult revisitBudgeted(const double& budget,const AiVisionMemoryPassServices&);
    // Exact post-visibility branch of updateMemory. Actual frustum/collision
    // tests and hierarchy propagation belong to the caller and remain required.
    // targetAlive is IObject flags bit25, not BFPlayer.alive or health>0.
    void lostVisibility(uint32_t,bool targetAlive,const std::function<double()>& aiTime);
    // Original classification after the budgeted revisit pass. Invalid
    // handles are skipped here, not removed; same-side records are removed.
    struct Classified {std::vector<const AiSpottedObject*> enemies,neutral;};
    Classified classify(const std::function<int()>& botSide,
        const std::function<std::optional<AiVisionSideInformation>(uint32_t)>& resolve);
};
}
