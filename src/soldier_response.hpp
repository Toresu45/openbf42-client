// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_contact.hpp"
#include <cstdint>
#include <functional>
namespace bf {
struct ContactMaterial {float friction=1,elasticity=0,resistance=0.01f;};
// Ordinary root-soldier subset of ResponsePhysics state. Contact generation,
// parent bodies and node dispatch are deliberately outside this component.
struct SoldierResponse {
    explicit SoldierResponse(uint8_t permanentGrip);
    uint32_t count=0;
    uint8_t permanentGrip,flags=0;
    simd::float3 meanNormal={0,0,0},meanPoint={0,0,0},meanVelocity={0,0,0};
    simd::float3 supportNormal={0,0,0},surfaceSpeed={0,0,0};
    simd::float3 penetrationCorrection={0,0,0},normalVelocityCorrection={0,0,0};
    ContactMaterial material={1,0,0}; // ResponsePhysics constructor differs from Material.
    // Isolated contact fixtures only, before impulse accumulation. Live soldiers
    // use SoldierSupport::collision
    // so the persistent normal and contact flags survive response cleanup.
    void considerSupport(simd::float3 normal);
    void accumulate(simd::float3 point,simd::float3 velocity,simd::float3 normal,
                    ContactMaterial first,ContactMaterial second,float penetration=0);
    struct ImpulseResult {
        bool applied=false;
        simd::float3 positionDelta={0,0,0},accelerationAtBodyOrigin={0,0,0};
    };
    // Original root BFSoldier branch: position correction precedes acceleration
    // at the corrected body origin. Run before frictionResponse.
    // Optional original node operations execute before accumulator cleanup.
    // These operations may inspect response state but must not mutate it.
    ImpulseResult solveRootSoldierImpulse(float simulationFps,
        const std::function<void(simd::float3)>& correctPosition={},
        const std::function<void(simd::float3)>& addAcceleration={});
    struct Result {
        bool applied=false,requestWake=false;
        simd::float3 frictionAcceleration={0,0,0},resistanceAcceleration={0,0,0};
    };
    // Ordinary root soldier branch only; produces arguments for original node
    // methods. Does not perform node dispatch, scheduling or body motion.
    struct FrictionCalls {
        std::function<void(simd::float3)> friction,resistance;
        std::function<void()> wake;
    };
    Result frictionResponse(float gravity,float simulationFps,int rootSleepiness,const FrictionCalls& calls={});
};
}
