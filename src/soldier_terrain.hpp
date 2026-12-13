// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "terrain.hpp"
#include "soldier_collision.hpp"
#include "collision_mesh.hpp"
#include <functional>
#include <optional>

namespace bf {
struct TerrainBroadPhaseGeometry {
    simd::float3 minimum,maximum;
    // Third column of the geometry transform selected by checkVsTerrain;
    // attached geometry may use a different transform from the body vertices.
    simd::float3 forward;
};
enum class TerrainPointGate { CheckVertices, DisabledCollisionGroup, NoVertices, AboveBroadPhase };
// Original prelude, after geometry resolution. This gates land point checks;
// AboveBroadPhase does NOT authorize skipping the later water pass.
TerrainPointGate soldierTerrainPointGate(uint32_t collisionGroups,bool hasVertexGeometry,
    unsigned geometryVertexCount,simd::float3 objectPosition,
    const std::optional<TerrainBroadPhaseGeometry>&,
    const std::function<float(float,float)>& heightAt);
// ResponsePhysics counts land contacts after impulseOn, even when the low-speed
// gate skipped handleCollision. Water does not contribute an intersection.
struct TerrainIntersectionMean {
    unsigned count=0;
    simd::float3 point{};
    void add(simd::float3);
};
struct SoldierTerrainContact {
    unsigned vertex;
    simd::float3 worldPoint,relativePoint,velocity,normal;
    float penetration;
    unsigned bodyMaterial,terrainMaterial;
    bool invokesCollisionCallback;
};
// The faceted-terrain vertex loop only (0x3d108..0x3d418). Caller must establish
// the original eligibility/broad-phase gates. Water handling is outside this
// loop. Speed comes from the original node's tangent-speed query, not a guessed
// velocity model. Each contact is delivered before the next vertex is queried.
unsigned visitSoldierTerrainContacts(const Terrain&,const SoldierCollisionPoints&,
    simd::float3x3 rotation,simd::float3 objectPosition,
    const std::function<simd::float3(simd::float3)>& tangentSpeedAt,
    const std::function<void(const SoldierTerrainContact&)>& accept);
// Ordinary non-soldier branch of the same loop. It uses the selected original
// mesh vertices, including per-vertex material, with no soldier point override.
unsigned visitVehicleTerrainContacts(const Terrain&,const std::vector<CollisionVertex>&,
    simd::float3x3 rotation,simd::float3 objectPosition,
    const std::function<simd::float3(simd::float3)>& tangentSpeedAt,
    const std::function<void(const SoldierTerrainContact&)>& accept);

struct VehicleTerrainResult {
    unsigned contacts=0;
    float immersion=0;
};
// ResponsePhysics checks solid terrain conditionally, but always samples
// immersion from the same transformed vertices once geometry is selected.
VehicleTerrainResult visitVehicleTerrainAndWater(const Terrain&,const std::vector<CollisionVertex>&,
    simd::float3x3 rotation,simd::float3 position,TerrainPointGate,
    const std::function<simd::float3(simd::float3)>& tangentSpeedAt,
    const std::function<void(const SoldierTerrainContact&)>& accept);

}
