// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_mesh.hpp"
#include "terrain.hpp"
#include <functional>
namespace bf {
struct PointProjectileFrame {
    simd::float3 position={0,0,0},rootPosition={0,0,0},velocity={0,0,0};
    float seconds=0;
};
struct PointProjectileSweep {simd::float3 start,displacement;};
PointProjectileSweep originalPointProjectileSweep(const PointProjectileFrame&,simd::float3 targetRootLinearVelocity);
bool originalPointProjectileSolidMaterial(uint32_t material);
// PatchTerrain::getDistanceToGeometry with identity matrix, used by point
// response. Reuses HeightMap's original cell walk and one-sided plane tests.
std::optional<CollisionMeshHit> originalPointProjectileTerrainRay(const Terrain&,simd::float3 start,simd::float3 displacement);
// PatchTerrain's false-mode vector query also subtracts the supplied object's
// matrix translation from the final plane-distance gate. Ordinary point
// response supplies identity; scout cameras supply their firing matrix.
std::optional<CollisionMeshHit> originalTerrainVectorRay(const Terrain&,simd::float3 matrixOrigin,
    simd::float3 start,simd::float3 displacement);
struct PointProjectileHit {
    uint64_t target=0; // Caller-owned stable identity; zero denotes terrain/water.
    simd::float3 point={0,0,0},normal={0,0,0},relativeVelocity={0,0,0};
    simd::float3 sourcePosition={0,0,0},targetPosition={0,0,0};
    float squaredDistance=-1,normalDistance=0;
    uint32_t targetMaterial=0;
    uint32_t sourceMaterial=0; // PointResponse emits zero; full geometry uses its vertex material.
    simd::float3 relativePoint() const{return point-sourcePosition;}
};
using PointProjectileFaceQuery=std::function<std::optional<CollisionMeshHit>(
    uint8_t faceLod,simd::float3 start,simd::float3 displacement,uint32_t materialFilter)>;
// One accumulator per PointResponse object. Keep original candidate order:
// equal squared distances retain the earlier accepted candidate. solveImpulse
// delivers one notification and clears selection; it does not move the body.
class PointProjectileContacts {
    float distance_=-1;
    std::optional<PointProjectileHit> hit_;
public:
    // Caller preserves original target selection and owner-soldier exclusion.
    // A soldier target's face-query callback owns its historical-position
    // substitution/restoration; ordinary objects use their current transform.
    void considerObject(const PointProjectileFrame&,uint64_t target,simd::float3 targetPosition,
        simd::float3 targetRootLinearVelocity,const PointProjectileFaceQuery&,
        const std::function<simd::float3(simd::float3)>& targetTangentVelocity);
    // Returns the original setImmersion write: absent when groups&1 skips the
    // whole check, zero initially, positive when a water collision is selected.
    std::optional<float> considerTerrain(const PointProjectileFrame&,const Terrain&,uint32_t collisionGroups);
    const std::optional<PointProjectileHit>& pending() const{return hit_;}
    std::optional<PointProjectileHit> take();
};
}
