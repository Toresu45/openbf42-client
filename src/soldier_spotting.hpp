// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_geometry.hpp"
#include "object_grid.hpp"
namespace bf {
struct Terrain;
ObjectNode* originalNameTagTarget(const simd::float4x4& camera,float range,const Terrain&,
    CollisionTraversalContext&,const std::function<void(simd::float3,simd::float3,GridSegmentResults&)>& gather,
    const ObjectNode* observer=nullptr,bool* unobstructed=nullptr);
struct ScoutCameraPlacement {
    simd::float4x4 world=matrix_identity_float4x4;
    simd::float3 target={0,0,0};
};
struct ScoutCamera {
    uint64_t identity=0;
    int player=0,team=0;
    ScoutCameraPlacement placement;
    float remainingSeconds=0; // Filled by the world-time snapshot accessor.
};
struct ScoutCameraQueries {
    // ObjectManager intersectLine with ObjectFlagPredicator(0x200), and
    // PatchTerrain's existing false-mode vector collider respectively.
    std::function<std::optional<simd::float3>(simd::float3,simd::float3)> objects,terrain;
};
// Pure placeScoutCamera query/matrix portion, after projectile activation and
// initial fire-matrix assignment. A miss does not undo that activation.
std::optional<ScoutCameraPlacement> originalScoutCameraPlacement(
    const simd::float4x4& fireWorld,const ScoutCameraQueries&);
// ObjectManager's non-root-only closest-hit branch. Supply the actual sorted
// quad-then-binary segment results. This expands original sibling/child order
// and preserves strict nearest/tie selection and the original radius shortcut.
std::optional<simd::float3> originalScoutObjectIntersection(
    simd::float3 start,simd::float3 delta,const GridSegmentResults&,CollisionTraversalContext&);
struct FlaggedObjectIntersection {ObjectNode* object=nullptr;simd::float3 point={0,0,0};};
// Same ObjectManager query also used by Nametags::getPlayerInScoop. Preserve
// the actual hit-object identity, rather than searching by nearby position.
std::optional<FlaggedObjectIntersection> originalFlaggedObjectIntersection(
    simd::float3 start,simd::float3 delta,const GridSegmentResults&,CollisionTraversalContext&);
}
