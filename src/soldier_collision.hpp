// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <array>
#include <cstdint>

namespace bf {
struct SoldierCollisionPoint { simd::float3 position; uint16_t material; };
// Fixed point representation from SkeletonCollisionMeshTemplate's constructor.
// This is separate from animated bone hit detection and the viewer's spheres.
class SoldierCollisionPoints {
public:
    SoldierCollisionPoints();
    static constexpr unsigned terrainPointCount=5;
    const std::array<SoldierCollisionPoint,17>& points() const {return points_;}
    simd::float3 offset() const {return offset_;}
    // Returns whether the original squared-displacement gate accepted a change.
    // The caller must supply the original animation-derived offset.
    bool setOffset(simd::float3 offset);
private:
    simd::float3 offset_={0,0,0};
    std::array<SoldierCollisionPoint,17> points_;
};
}
