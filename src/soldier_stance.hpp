// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <simd/simd.h>
namespace bf {
// BFSoldier::getPose, 0xdf270: crouch has precedence if both bits are set.
unsigned soldierPose(uint32_t lowerFlags);
// Lower-body selection at 0xd7cb4..0xd7e24. Caller supplies flags sampled
// BEFORE transitions and the earlier fall/mounted gates. Release is handled
// by the CON transitions, not by this selector. Upper/weapon routing is separate.
const char* soldierCrouchState(float input,uint32_t lowerFlags,uint16_t supportFlags,
    bool mounted,bool specialFallState);
// 0xd7e24..0xd80c0, after the crouch selector. Flags are still sampled BEFORE
// either selection; forwardScale is read from the CURRENT lower state after
// crouch selection. forwardInput is the physical axis, not the animation filter.
const char* soldierProneState(float input,uint32_t lowerFlags,uint16_t supportFlags,
    bool mounted,bool specialFallState,float forwardInput,float forwardScale);
struct SoldierPoseCameras {
    std::array<simd::float3,3> positions;
    // Offsets from the body origin, directly from CommonSoldierData.inc.
    static SoldierPoseCameras load(const std::string&);
};
// Ordinary camera-child branch of handleUpdate, 0xd6118..0xd61e8.
// One application per simulation update, before positional integration.
simd::float3 advanceSoldierPoseCamera(simd::float3 current,simd::float3 target);
}
