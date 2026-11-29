// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_response.hpp"
#include <functional>
namespace bf {
// BFSoldier's persistent contact state, distinct from ResponsePhysics' means,
// which are cleared by frictionResponse. Ordinary, non-damaging land contacts
// only: the caller must resolve the earlier damage/climbing callback branches.
struct SoldierSupport {
    simd::float3 normal={0,1,0};
    bool terrain=false;
    float airborneTime=0;
    uint16_t flags=0;
    bool obstacleContact=false; // BFSoldier +0x5a8, consumed by the following movement input.
    bool hasContact() const {return (flags&0x40)!=0;}
    void collision(SoldierResponse&,simd::float3 normal,bool otherIsTerrain,uint32_t otherMaterial);
    // Input tail, before the next collision phase. Does NOT reset the normal.
    void finishInput(float dt);
};
// The pre-transition jump gate. The sound getter is evaluated only when pose
// and contact permit it, even if action is zero. An unmounted soldier reads
// upper sound first and only falls back to lower when it is zero.
float soldierJumpAction(float action,uint32_t lowerAnimationFlags,const SoldierSupport&,
    const std::function<int()>& getSoundTrigger);
int soldierSoundTrigger(bool mounted,const std::function<int()>& upper,const std::function<int()>& lower);
// 0xd8910..0xd8acc: acceleration at the body origin, NOT a velocity assignment
// or mass-scaled impulse. Caller supplies the request after animation/movement.
simd::float3 soldierJumpAcceleration(simd::float3 requestedSpeed,simd::float3 supportNormal,float simulationFps);
}
