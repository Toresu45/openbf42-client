// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
namespace bf {
// Recovered arithmetic from ResponsePhysics::addFriction (retail Mac executable).
// NOT a complete solver: call only with original contact/material/scheduling inputs.
struct ContactLimits { float sticking,sliding; };
ContactLimits soldierContactLimits(float normalY,float materialFriction,float simulationFps);
float contactMaterialAverage(float first,float second);
simd::float3 soldierContactSlip(simd::float3 contactVelocity,simd::float3 surfaceSpeed,
    simd::float3 contactNormal,float gravity,float simulationFps);
struct ContactCorrection {simd::float3 deltaVelocity;bool sticking;};
// The ordinary non-wheel/non-directional branch; caller handles contact flags.
ContactCorrection limitSoldierContact(simd::float3 requestedCorrection,ContactLimits limits,bool wasSticking);
}
