// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_known_information.hpp"
namespace bf {
// Object factory order and Information type are deliberately separate. bind
// calls the existing concrete Known component's bind(), including publishPlugin.
struct AiKnownOwnedPlugin {
    unsigned slot=6;
    std::function<void(AiKnownInformationServices&)> bind;
    std::function<void()> destroy;
};
struct AiKnownInformationProviders {
    std::array<std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t)>,6> plugins;
    // SecondaryReal gets its primary's side handle before factory traversal and
    // again for each present linked slot (Cover/Physical). The instance still
    // belongs to the secondary parent and is destroyed with that generation.
    std::array<std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t,uint32_t)>,2> linked;
    std::function<double()> time;
    std::function<void(int,bool,uint32_t)> addToGrid,removeFromGrid,addAndUpdateGrid;
    // PrimaryReal destructor uses safeRemoveInfo(handle,NULL) for other sides:
    // absent entry succeeds; an existing entry is removed without a predicate.
    std::function<void(int,bool,uint32_t)> safeRemoveFromGrid;
};
// One shared global pool, with per-object/per-observer lazy caches. The live
// world must outlive this owner. Actual live.removeObject also invokes this
// owner's combined ascending-side teardown before releasing the source object.
// Destroying this owner alone removes its Known records and detaches the hook.
// SecondaryReal uses its registered primary for linked Cover/Physical.
// Neutral observer Known and lazy own-side-zero Real records are supported,
// with the same required actual factories/grid/timer services as other sides.
class AiKnownInformationWorld {
    struct Binding;
    AiLiveInformationWorld& live_;
    std::function<int()> numberOfSides_;
    std::map<ObjectNode*,std::unique_ptr<Binding>> objects_;
    std::map<uint32_t,AiKnownInformation*> known_;
    void attach(ObjectNode&,ObjectNode* primary,AiKnownInformationProviders);
    void eraseInformation(Binding&,int,bool safe);
    void removeCombined(ObjectNode&,const std::function<void()>& removeOwn);
public:
    AiKnownInformationWorld(AiLiveInformationWorld&,std::function<int()> numberOfSides);
    ~AiKnownInformationWorld();
    AiKnownInformationWorld(const AiKnownInformationWorld&)=delete;
    AiKnownInformationWorld& operator=(const AiKnownInformationWorld&)=delete;
    void attachPrimary(ObjectNode&,AiKnownInformationProviders);
    void attachSecondary(ObjectNode&,ObjectNode& primary,AiKnownInformationProviders);
    uint32_t getInformation(ObjectNode&,int observerSide);
    AiKnownInformation* lookup(uint32_t)const;
    AiKnownInformation* identify(const void*)const;
    const AiInformationHandles& handles()const{return live_.handles();}
    void setTime(uint32_t,double);
    void setTime(uint32_t,double,float security);
    // Only observer-side Known deletion; own Real deletion has a separate
    // original lifecycle and is not silently treated as Known.
    bool deleteInformation(ObjectNode&,int observerSide);
    // Neutral Real with no own record; may already have Known observers.
    bool setInitialRealSide(ObjectNode&,int side,const std::function<AiUnitRuntime*()>&);
    bool setRealSide(ObjectNode&,int,const std::function<AiUnitRuntime*()>&);
    bool removeObject(ObjectNode&);
    void clear();
    size_t size()const{return known_.size();}
};
}
