// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_sense.hpp"
#include "ai_object_sight_sample.hpp"
#include "ai_real_positions.hpp"
#include <set>
namespace bf {
class AiServerPlacedSpawnWorld;
class AiServerVehiclePositions;
class AiLiveInformationWorld;
class AiKnownInformationWorld;
class AiVehicleSenseObjects {
    struct Body {
        AiSenseObject object;
        AiSenseObjectUnit unit;
        AiSenseTargetUnit targetUnit;
        V3 currentPosition{};
    };
    AiServerPlacedSpawnWorld& placed_;
    AiLiveInformationWorld& live_;
    std::set<ObjectNode*> controlObjects_;
    std::function<const AiSenseObject*(ObjectNode&)> soldierObject_;
    std::function<const AiSenseTargetInformation*(ObjectNode&,int)> related_;
    ObjectNode* occupier(ObjectNode&)const;
    std::map<ObjectNode*,Body> bodies_;
    std::map<const void*,AiRealPositions::Position*> identities_;
    AiObjectSightSampleBindings meshes_;
    AiObjectSightSampleWorkspace workspace_;
public:
    AiVehicleSenseObjects(AiServerPlacedSpawnWorld&,AiLiveInformationWorld&);
    ObjectNode* controlAncestor(ObjectNode*)const;
    void bindOccupants(std::function<const AiSenseObject*(ObjectNode&)>,
        std::function<const AiSenseTargetInformation*(ObjectNode&,int)>);
    void remove(VehicleCollisionGraph&);
    void bind(VehicleCollisionGraph&,AiServerVehiclePositions&);
    const AiSenseObject* object(ObjectNode&)const;
    const AiRealPositions::Position* identity(const void*)const;
    void target(AiSenseTargetInformation&,ObjectNode&,AiKnownInformationWorld&,uint32_t)const;
    void sample(const AiSenseTargetInformation&,V3 eye,CollisionTraversalContext&,const std::function<float()>& uniform,AiSoldierSensePoint&);
};
// updateMemory's non-soldier branch, once the camera and target are resolved.
AiSoldierVisionResult originalAiRecheckObjectVision(const AiSenseTargetInformation&,const AiSpottedObject&,
    const AiVisionFrustum&,V3 eye,const std::function<std::optional<int>()>& targetLod,
    std::array<ObjectNode*,3>& exclusions,int observerSide,const AiSenseTargetServices&);
}
