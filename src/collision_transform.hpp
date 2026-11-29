// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_mesh.hpp"
namespace bf {
// Column storage, matching Mat4's memory layout. Explicit single-precision
// multiply/add order from the retail code; these are not generic SIMD products.
simd::float3 originalTransformDirection(const simd::float4x4&,simd::float3);
simd::float3 originalTransformPoint(const simd::float4x4&,simd::float3);
// BaseMatrix4::setInverse transposes the 3x3 even if it contains scale.
simd::float4x4 originalRigidInverse(const simd::float4x4&);
// Original mult(first,second) corresponds to second * first in column notation.
simd::float4x4 originalMatrixMultiply(const simd::float4x4& first,const simd::float4x4& second);
simd::float4x4 treeCollisionTransform(const simd::float4x4& object,simd::float3 scale);

// SimpleCollisionMesh world query, false boolean branch. Optional scale models
// StandardMesh's scoped g_scaled/g_scale state without mutable process globals.
// Normal is multiplied by scale, not inverse-transposed or normalized. Both
// distances remain LOCAL. TreeMesh passes its cached scaled matrix and no scale.
std::optional<CollisionMeshHit> queryCollisionMeshWorld(const CollisionMeshData&,
    const simd::float4x4&,simd::float3 start,simd::float3 direction,
    uint32_t materialFilter=1,std::optional<simd::float3> geometryScale=std::nullopt);

// ResponsePhysics::getVertexCollision's final selection, also called FIRST by
// getFaceCollision on cache hits. Count and request are truncated to low bytes.
// No setter call when count's low byte is zero; shared template state survives.
bool selectResponseCollisionLod(uint32_t count,uint32_t request,uint32_t& sharedSelection);
uint8_t objectFaceCollisionLod(float sourceRootRadius,bool sourceIsSoldier);
// A selected empty entry does not fall back to entry zero. Out-of-range state
// is rejected as a native safeguard rather than reading outside the vector.
const CollisionMeshData* selectedCollisionMesh(const std::vector<CollisionMeshData>&,uint32_t selection);
}
