// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "particle_effects.hpp"
#include "ai_startup.hpp"
namespace bf {
struct ObjectTemplateDeclaration;
struct ObjectEffectTemplate141 {
    ParticleDistribution lifetime{ParticleDistribution::None,1,0,false};
    float minimumDepth=-1,maximumDepth=-1;
    mutable float lodDistance=501;
    std::vector<uint32_t> workOnMaterials;
};
struct ObjectEmitterTemplate141 {
    bool alwaysStart=false;
    bool serverOnly=false;
    bool looping=false;
    float intensityAtSpeed=0;
    float lodDistance=300;
    bool addEmitterSpeed=false;
    bool moveToWaterSurface=false;
    bool useCameraOrientation=false,hasOverDamage=false,noPhysics=false,addChild=false;
    bool showInFirstPerson=false,showInThirdPerson=false;
    float emitterSpeedScale=1,startProbability=1;
    ParticleDistribution delay{ParticleDistribution::None,0,0,false};
    ParticleDistribution lifetime{ParticleDistribution::None,10,0,false};
    ParticleDistribution intensity{ParticleDistribution::None,1,0,false};
    ParticleDistribution startRotation{ParticleDistribution::None,1,0,false};
    std::array<ParticleDistribution,3> relativePosition{},positionalSpeed{}; // DOF/up/right.
    std::array<ParticleDistribution,3> rotationalSpeed{{
        {ParticleDistribution::None,1,0,false},{ParticleDistribution::None,1,0,false},{ParticleDistribution::None,1,0,false}}};
    ParticleCurve intensityOverTime;
};
AiStartupCommandResult applyOriginalEffectTemplate141(ObjectTemplateDeclaration&,const AiStartupCommand&);
}
