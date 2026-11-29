// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>
#include <simd/simd.h>
namespace bf {
// BFSoldier::handleUpdate, 0xd5378..0xd5748: alive, unmounted soldier only.
// Run AFTER input and BEFORE physics, with the persistent previous support.
// A terrain-supported prone body queries the normal at its CURRENT position;
// it does not reuse the earlier collision normal or require a contact flag.
// Does not implement input yaw, head/camera rotation, or corpse bone offsets.
simd::float3x3 advanceAliveSoldierOrientation(simd::float3x3 current,uint32_t lowerFlags,
    bool terrainSupport,simd::float3 supportNormal,const std::function<simd::float3()>& terrainNormal);
simd::float3x3 advanceDeadSoldierOrientation(simd::float3x3,simd::float3 support);
// Dead fast-motion branch 0xd6914..0xd6a0c, after explosion state selection.
simd::float3x3 alignDeadSoldierToVelocity(simd::float3x3,simd::float3 velocity,bool backward);
}
