// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_model.hpp"
#include "object_selection.hpp"
#include "object_graph.hpp"
namespace bf {
// SonarObjectTemplate and getSensedObjects0x15ec0c. The caller enumerates the
// original root sphere grid in its existing order, and resolves the candidate's
// own Armor interface (not its ancestor's Armor). Map/team/display gates belong
// to the HUD consumer.
struct VehicleSonar {
    float radius=50;
    bool scanForEnemySonars=false,radarMode=false;
    static VehicleSonar load(const VehicleNode&);
    CollisionCandidateRequest candidateRequest(V3 sonarPosition) const;
    std::optional<float> sense(V3 sonarPosition,V3 candidatePosition,bool ownArmor) const;
};
struct VehicleSonarState {
    const VehicleSonar* definition=nullptr;
    float timeUntilEnemyScan=0,timeUntilPing=0;
    std::function<void(float)> registeredUpdate;
    using EchoVisitor=std::function<void(V3)>;
    void update(V3 source,float seconds,const std::function<void(const EchoVisitor&)>& scan,
        const std::function<void(std::optional<float>)>& play);
};
// findSonarObject (15e740) includes nested PCOs and walks children before siblings.
ObjectNode* firstObjectSonar(ObjectNode&,const CollisionTraversalContext&);
struct HostedSonar {
    size_t model=0,node=0;
    VehicleSonar definition;
    VehicleSonarState state;
    float modifier=0;
};
// internalFindFirstChildOfCID0x8082fc: self, siblings, children. An enabled
// excluded PCO terminates that recursive branch, including its siblings.
ObjectNode* firstStationChild(ObjectNode& control,const CollisionTraversalContext&,uint32_t templateClass);
ObjectNode* vehicleSeatSonar(ObjectNode& control,const CollisionTraversalContext&);
struct VehicleRadarTarget {uint32_t id=0;V3 position{};};
struct VehicleRadarInput {
    bool enabled=false;
    uint32_t controlledId=0;
    V3 controlledPosition{};
    std::vector<VehicleRadarTarget> sensed;
    // ObjectManager resolution is independent of the current sensor range.
    std::function<std::optional<V3>(uint32_t)> registeredPosition;
};
class JeepLiveWorld;
VehicleRadarInput vehicleRadarInput(JeepLiveWorld&);
}
