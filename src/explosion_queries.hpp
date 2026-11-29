// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "terrain.hpp"
#include "object_line_query.hpp"
namespace bf {
// HeightMap::intersectRay input/output are in raw height-sample coordinates.
// This is the original one-sided, cell-traversed ray; it is not an arbitrary
// two-sided segment intersection. Exposed for arithmetic/edge-case tests.
std::optional<simd::float3> originalHeightMapRay(const Terrain&,simd::float3 start,simd::float3 end,simd::float3 direction);
// checkForHitOnSoldier retains the original explosion position in its matrix
// translation even when it reverses a descending sample ray.
bool originalExplosionTerrainBlocked(const Terrain&,simd::float3 explosionPosition,simd::float3 start,simd::float3 direction);
}
