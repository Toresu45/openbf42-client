// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_collision.hpp"
#include <optional>
namespace bf {
enum class SwimTransition {None,Enter,Leave};
struct SoldierSwimUpdate {
    SwimTransition transition=SwimTransition::None;
    std::optional<float> bodyY;
};
// Unmounted BFSoldier::updateSwimming, called for alive and dead soldiers.
// Alive camera height is sampled AFTER pose-camera blending; both run before
// physics. No velocity/buoyancy is invented.
SoldierSwimUpdate updateSoldierSwimming(uint32_t lowerFlags,float globalWater,
    float localWater,float bodyY,float cameraY);
// Terrain collision's water tail uses the minimum of the FIRST FIVE points,
// even when the terrain broad phase skipped all ground contacts.
float soldierImmersion(const SoldierCollisionPoints&,simd::float3x3 rotation,
    simd::float3 position,float waterY);
}
