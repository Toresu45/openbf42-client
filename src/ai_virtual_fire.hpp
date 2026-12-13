// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <cstdint>
#include <functional>
namespace bf {
simd::float3 originalAiVirtualHitPoint(simd::float3 shooter,simd::float3 target,float radius);
class AiBotRuntime;
struct AiWeaponTemplate;
struct AiInformationUnitState;
struct AiSpottedObject;
struct AiVirtualShotTarget {
    const AiInformationUnitState* unit;
    int strengthType;
    uint32_t informationTypes,botSlot;
    std::function<float()> maxHealth;
};
// EntryInfoWrapper 0x63abd4..0x63aef0. Called only for a ready, triggered
// virtual shot. A hit queues damage on the victim's manager slot. Hit/miss
// effect and collision dispatch follow this phase separately in retail.
bool originalAiRegisterVirtualShot(AiBotRuntime&,uint32_t shooterSlot,int shooterStrengthType,
    const AiWeaponTemplate&,unsigned activeWeaponSlot,const AiVirtualShotTarget&,AiSpottedObject*,
    const std::function<float()>& sharedUniform,const std::function<float()>& botSkill);
}
