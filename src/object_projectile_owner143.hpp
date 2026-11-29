// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_projectile_template143.hpp"
#include "object_graph.hpp"
namespace bf {
struct VehicleWeaponEvent;
struct VehicleWeaponShot;
struct ObjectProjectileConstructionServices143 {
    // Actual persistent MaterialManager/template registry lookups. Missing IDs
    // return null; this callback must not substitute an empty manager.
    std::function<const void*(uint32_t)> getMaterial;
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>(const std::string&)> findTemplate;
    std::function<void(const VehicleWeaponEvent&)> present;
    std::function<float()> waterLevel;
    std::function<void(ObjectNode&,uint16_t,bool)> scoutMarker;
    std::function<std::optional<uint64_t>(const VehicleWeaponShot&,std::optional<int> firingPlayer)> localShot;
    std::function<std::optional<simd::float3>(uint64_t)> localProjectilePosition;
};
struct ObjectProjectileConstruction143 {
    bool active=false,ended=false;
    std::optional<uint8_t> detonated; // Unwritten until launch or detonation.
    std::optional<int32_t> firingPlayer;
    std::optional<uint32_t> team;
    std::optional<simd::float3> targetPosition;
    ObjectNode* object150=nullptr;
};
ObjectProjectileConstruction143 originalConstructProjectileTail143(ObjectNode&,const ObjectProjectileTemplate143&,
    uint32_t material,const ObjectProjectileConstructionServices143&,const std::function<void(float)>& setGravity);
}
