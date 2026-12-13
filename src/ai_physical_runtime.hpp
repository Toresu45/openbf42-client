// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
#include "geometry_bounds.hpp"
namespace bf {
class SoldierPreview;
class AiSoldierMobile;
// Mutable AITemplatePhysical cache belongs to the original shared plugin
// declaration, not to each respawn/player. Initialization is first-object only.
struct AiPhysicalTemplateState {
    std::shared_ptr<const AiTemplatePlugin> declaration;
    float maximumHealth=0,mass=0,volume=0,armour=0,radius=0;
    bool initialized=false;
    explicit AiPhysicalTemplateState(std::shared_ptr<const AiTemplatePlugin>);
};
struct AiPhysicalGeometry {GeometryBounds bounds;float radius=0;};
// SkeletonCollisionMeshTemplate constructor -> computeBoundingValues, using
// the existing recovered 17 template vertices. Instance offset is separate.
AiPhysicalGeometry originalAiSoldierPhysicalGeometry();
// Real SoldierPreview-backed Physical slot and own-side IPIPhysicalReal. The
// other four Soldier plugins, AI grid and BotMain are deliberately not filled.
// Requires the actor's configured actual health and SkeletonCollisionMesh.
// Actor, shared declaration, AI environment and timer must outlive its records.
class AiSoldierPhysical {
    struct Impl;
    std::shared_ptr<Impl> impl;
public:
    AiSoldierPhysical(SoldierPreview&,std::shared_ptr<AiPhysicalTemplateState>);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&,std::function<double()> aiTime);
    bool initialized()const;
    // AIObjectPhysical::init copies this before first template initialization.
    // Kept separate from InformationReal's live normalized health getter.
    std::optional<float> healthAtObjectInit()const;
    size_t informationCount()const;
    bool hasInformation(uint32_t handle)const;
    // Handles are local to an Information world; numeric equality alone does
    // not bind another plugin to this exact actor/generation/world record.
    bool hasInformation(const AiLiveInformation&)const;
    // Original object Physical node consumers0x65c02c..65c1b8, admitted
    // through a matching actual Soldier Information. The constructed Soldier
    // has a concrete PhysicsNode; generic objects with no node are outside
    // this owner. Side comparison precedes any node read/write. Negative
    // counters are asleep, and disable writes -1 rather than Object flags.
    bool hasPhysicsEnabled(uint32_t)const;
    bool enablePhysics(uint32_t,int side);
    bool disablePhysics(uint32_t,int side);
    float health(uint32_t handle)const;
    // AIObjectPhysical::isTouchingLand: active Response cache or sleeping
    // navigation query. The latter deliberately leaves the point untouched.
    bool touchingLand(uint32_t,const AiSoldierMobile&,simd::float3& point)const;
    float maximumHealth(uint32_t handle)const;
    int strengthType(uint32_t handle)const;
    float mass(uint32_t handle)const;
    float volume(uint32_t handle)const;
    // Template vertex radius around the object origin (IPI virtual+0x28).
    float radius(uint32_t handle)const;
    // Path following uses these separate IPI virtual+0x2c/+0x30 getters:
    // AABB center and radius of its enclosing sphere, not origin radius.
    simd::float3 sphereLocalOffset(uint32_t handle)const;
    float smallestRadius(uint32_t handle)const;
    float modifier(uint32_t handle); // getMod reads AI timer then refreshes.
    GeometryBounds localBounds(uint32_t handle)const;
};
}
