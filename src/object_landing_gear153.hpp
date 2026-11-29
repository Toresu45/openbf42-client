// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <string>

namespace bf {
struct AiStartupCommand;
struct ObjectTemplateDeclaration;
struct ObjectConstructionSoundObject;

struct LandingGearThresholds153 {
    float downHeight=30,upHeight=20,downRPM=.65f,upRPM=.85f;
};
struct ObjectLandingGear153 {
    bool retract=false;
    simd::float3 previousAngles{};
};
bool applyOriginalLandingGearProperty153(ObjectTemplateDeclaration&,const std::string& property,const AiStartupCommand&);
ObjectLandingGear153 originalConstructLandingGear153(simd::float3 angles,ObjectConstructionSoundObject*);
}
