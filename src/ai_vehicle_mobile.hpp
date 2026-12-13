// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_object_physical.hpp"
#include "ai_mobile_runtime.hpp"
#include "vehicle_graph.hpp"
namespace bf {
class AiServerPlacedSpawnWorld;
// Original FIFO walk, starting with the AI owner's object. EffectBundle and
// BFSoldier prune their child lists. An Engine terminates the whole search.
ObjectNode* originalAiVehicleEngine(VehicleCollisionGraph&,ObjectNode&);
// The actual root PhysicsNode also exists when no Mobile AI plugin is authored;
// hasMobilePhysics selects dynamic versus original StaticPhysicsNode behavior.
AiObjectPhysicsNode originalAiVehicleRootPhysics(AiServerPlacedSpawnWorld&,VehicleCollisionGraph&,
    std::function<uint8_t()> framesBeforeSleep={});
class AiVehicleMotionPlugins {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    // Only the actual root generation (dynamic or StaticPhysicsNode).
    // Physical's first-object cache
    // belongs to the shared declaration. The placement world, navigation and
    // input objects must stay alive through Information and object retirement.
    AiVehicleMotionPlugins(AiServerPlacedSpawnWorld&,VehicleCollisionGraph&,const AiTemplateDefinition&,
        std::shared_ptr<AiPhysicalTemplateState>,const AiPathfindingSetup&,std::function<uint8_t()> framesBeforeSleep={});
    ~AiVehicleMotionPlugins();
    AiVehicleMotionPlugins(const AiVehicleMotionPlugins&)=delete;
    AiObjectPhysical& physical();
    AiObjectMobile& mobile();
};
}
