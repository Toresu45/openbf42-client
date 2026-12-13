// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "particle_effects.hpp"
#include "ai_startup.hpp"
namespace bf {
struct ObjectTemplateDeclaration;
struct SceneryGeometryTemplate;
// ParticleTemplate0xbdd68. Ordered CON consumers write these actual properties;
// the live constructor samples the shared RNG, never a per-template seed.
struct ObjectParticleParameters {
    ParticleDistribution lifetime{ParticleDistribution::None,10,0,false};
    ParticleDistribution size{ParticleDistribution::None,1,0,false};
    ParticleDistribution gravity{ParticleDistribution::None,1,0,false};
    ParticleDistribution drag{ParticleDistribution::None,0,0,false};
    ParticleCurve sizeOverTime;
};
struct ObjectParticleTemplate140 : ObjectParticleParameters {
    bool hasCollisionPhysics=false; // ParticleTemplate +0x4c, not SimpleObject flags.
    ParticleCurve gravityOverTime,dragOverTime,alphaOverTime;
    simd::float3 sizeModifier={0,0,0};
    mutable std::shared_ptr<const SceneryGeometryTemplate> cachedGeometry;
};
AiStartupCommandResult applyOriginalParticleTemplate140(ObjectTemplateDeclaration&,const AiStartupCommand&);
}
