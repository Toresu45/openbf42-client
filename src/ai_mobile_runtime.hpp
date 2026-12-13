// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
#include "ai_pathfinding_setup.hpp"
namespace bf {
class SoldierPreview;
// Required original component/manager boundary. PortalManager::mobileServices
// binds concrete registrations; callers must not replace authored components
// with an always-false query to make initialization succeed.
using AiMobilePortalCallback=std::function<void(unsigned,uint32_t)>;
struct AiMobilePortalServices {
    std::function<bool(ObjectNode&)> hasComponent;
    std::function<void(unsigned,ObjectNode&,const AiMobilePortalCallback&)> subscribe;
    std::function<void(unsigned,ObjectNode&,const AiMobilePortalCallback&)> unsubscribe;
    std::function<ObjectNode*(ObjectNode&)> sector;
};
// Actual AIObjectMobile (object/template slot2) and own-side IPIMobileReal
// (Information type2). Other Soldier plugins and portal-sector lookup are not
// synthesized. Actor/map/portal providers must outlive this object and records.
class AiObjectMobile {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    // The object, its selected PhysicsNode vectors and the graph must outlive
    // this component. Engine lookup runs at the end of object initialization.
    AiObjectMobile(ObjectNode&,const simd::float3& velocity,const simd::float3& angularVelocity,
        std::function<ObjectNode*()> findEngine,std::shared_ptr<const AiTemplatePlugin>,const AiPathfindingSetup&);
    ObjectNode* engine()const;
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&,std::function<double()> aiTime,AiMobilePortalServices);
    bool initialized()const;
    size_t informationCount()const;
    bool hasInformation(uint32_t)const;
    bool hasInformation(const AiLiveInformation&)const;
    // AIObjectMobile reads carry the original object lifetime, independent of Real handles.
    const AiMobileProperty& objectProperty()const;
    simd::float3 objectSpeed(bool angular=false)const;
    bool objectPositionValid()const;
    bool objectLastValidPosition(simd::float3&)const;
    std::optional<uint32_t> objectPortal()const;
    float objectSoundSphereRadius()const;
    uint32_t objectSector(int side,const std::function<std::optional<uint32_t>(ObjectNode&,int)>&)const;
    bool currentPositionValid(uint32_t)const;
    const AiMobileProperty& property(uint32_t)const;
    int searchType(uint32_t)const;
    float maximumSpeed(uint32_t)const;
    simd::float3 speed(uint32_t)const;
    simd::float3 rotationalSpeed(uint32_t)const;
    float speedMagnitude(uint32_t)const;
    float soundSphereRadius(uint32_t)const;
    bool validPosition(uint32_t,simd::float3& output)const;
    void setValidPosition(simd::float3);
    simd::float3 positionEstimate(uint32_t)const;
    simd::float3 positionEstimate(uint32_t,float targetTime)const;
    void refresh(uint32_t); // no-argument setTime reads timer; float overload empty.
    // Constructor does not initialize the original portal word. This optional
    // becomes known only after a real event; leave events store UINT32_MAX.
    std::optional<uint32_t> lastPassedPortal(uint32_t)const;
    // IPIMobileReal::getSector. Missing Passing/sector/AI component yields
    // UINT32_MAX. A real sector requires its AI component/getInformation(side)
    // provider; own-side primary Information is not a substitute for sector AI.
    uint32_t sector(uint32_t,const std::function<std::optional<uint32_t>(ObjectNode&,int side)>& information={})const;
    uint32_t sectorForSide(uint32_t,int side,const std::function<std::optional<uint32_t>(ObjectNode&,int)>& information={})const;
    // Actual AI object removal, after Information removal and while IObject is
    // still alive. Preserves the original counterintuitive !component branch.
    // Retained callbacks use weak lifetime guards, never a freed actor pointer.
    void releaseObject();
};
class AiSoldierMobile : public AiObjectMobile {
public:
    AiSoldierMobile(SoldierPreview&,std::shared_ptr<const AiTemplatePlugin>,const AiPathfindingSetup&);
};
}
