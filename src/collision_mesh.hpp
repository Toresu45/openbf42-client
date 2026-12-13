// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "binary.hpp"
#include <simd/simd.h>
#include <array>
#include <optional>

namespace bf {
struct CollisionVertex {
    simd::float3 position;
    uint16_t material;
    // The original reader swaps the material but leaves these bytes untouched.
    std::array<uint8_t,2> opaque;
};
struct CollisionFace {std::array<uint16_t,3> vertices;uint16_t material;};
struct CollisionBspFace {
    simd::float3 normal;
    uint32_t storedQueryStamp;
    std::array<uint32_t,3> vertices;
    uint32_t material;
};
struct CollisionBspNode {
    simd::float3 planePoint,planeNormal;
    std::vector<uint32_t> faces;
    std::array<int32_t,2> children={-1,-1};
};
struct CollisionMeshData {
    std::vector<CollisionVertex> vertices;
    std::vector<CollisionFace> faces;
    // Keep the serialized BSP face list and node order. Rebuilding from render
    // triangles could change both contact materials and equal-distance ties.
    std::vector<CollisionBspFace> bspFaces;
    std::vector<CollisionBspNode> bspNodes;
    uint32_t declaredFaceReferences=0,declaredChildNodes=0;
    simd::float3 minimum={0,0,0},maximum={0,0,0};
};
// SimpleCollisionMesh v5, including signature. A zero signature denotes empty
// geometry. Bounds/resource checks are native loader safeguards.
CollisionMeshData readCollisionMesh(Reader& input,size_t end);
struct CollisionMeshHit {
    simd::float3 point,normal;
    float normalDistance,segmentDistance;
    uint32_t material,face;
};
// Shared original Bsp::query and checkFaceAndEdgeCollision primitives. Portal
// meshes use the same calls but different scalar selection/vertex admission.
// No AABB or material filtering is performed by these two primitives.
std::vector<uint32_t> collisionBspCandidates(const CollisionMeshData&,simd::float3 start,simd::float3 end);
std::optional<CollisionMeshHit> collisionBspFaceHit(const CollisionMeshData&,uint32_t face,simd::float3 start,simd::float3 end);
// Recovered query AFTER inverse-transform/optional geometry-scale conversion.
// Inputs and outputs are mesh-local. Transform resolution is caller-owned.
// Material zero filters material 90, matching the original in/out parameter.
std::optional<CollisionMeshHit> queryCollisionMeshLocal(const CollisionMeshData&,
    simd::float3 start,simd::float3 direction,uint32_t materialFilter=1);
}
