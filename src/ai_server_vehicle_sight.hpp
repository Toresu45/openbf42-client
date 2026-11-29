// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_vision.hpp"
namespace bf {
class AiServerPlacedSpawnWorld;
class AiLiveInformationWorld;
class AiTemplateRegistry;
class AiSightCollisionBindings;
class QuadSphereGrid;
class BinSphereGrid;
class VehicleCollisionGraph;
struct GridObject;
// Checks the actual placed world until its vehicles have observer-side Known
// components. The projected ObjectSpawner snapshot does not retain when each
// root entered ObjectManager relative to grid initialization.
class AiServerVehicleSight {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    AiServerVehicleSight(AiServerPlacedSpawnWorld&,AiLiveInformationWorld&,const AiTemplateRegistry&);
    ~AiServerVehicleSight();
    struct Candidate {std::string name;ObjectNode* root=nullptr;bool beforeGridInit=false,afterGridInit=false;};
    struct Registration {ObjectNode* root;bool gridInitialized;};
    std::vector<Registration> establishedOrder(std::function<bool(ObjectNode&)>)const;
    // Apply at the original insertion point, before registering younger
    // actors. The spatial owners and mesh bindings must outlive this adapter.
    void bindOrdered(QuadSphereGrid&,BinSphereGrid&,const std::vector<Registration>&,AiSightCollisionBindings&);
    void add(VehicleCollisionGraph&);
    void remove(VehicleCollisionGraph&);
    void refresh(VehicleCollisionGraph&); // ObjectManager spatial phase, in mover registration order.
    VehicleCollisionGraph* lookup(const GridObject&) const;
    VehicleCollisionGraph* lookup(const ObjectNode&) const;
    std::vector<Candidate> candidates(const AiVisionFrustum&,int observerSide,V3 observer,float rangeSquared);
    void requireBoundCandidates(const AiVisionFrustum&,int observerSide,V3 observer,float rangeSquared);
    void requireBoundSegment(V3 start,V3 end,const std::array<ObjectNode*,3>& exclusions);
};
}
