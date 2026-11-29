// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "particle_effects.hpp"
#include "ai_startup.hpp"
namespace bf {
struct ObjectTemplateDeclaration;
struct ObjectProjectileTemplate143 {
    ParticleDistribution lifetime{ParticleDistribution::Uniform,3,0,false};
    int damageType=0,material2=-1,projectileType=-1;
    float gravityModifier=1,explodeNearEnemyDistance=-1,radius=10,minDamage=1;
    float distToStartLoseDamage=0,distToMinDamage=0,proximityFusePrimer=-1;
    float forceOnExplosion=150,yModOnExplosion=1,tracerScaler=0;
    float minDist=2,maxDist=10,minDistAlpha=1,maxDistAlpha=.2f,timeToRemoveTK=-1;
    bool fadeOnDist=false,noFFSound=false,hasCollisionEffect=false,hasOnTimeEffect=false;
    bool invisibleAtEndEffect=false,dieAfterColl=true,dieAtObjectHit=false;
    bool stopAtEndEffect=false,invisible=false,isSticky=false,damageOwner=false;
    bool detonateOnWaterCollision=true,addToProjectileList=false;
    // Original constructor leaves byte+18e unwritten. Do not invent its value.
    std::optional<bool> useMMOnEndEffect;
    std::string startEffectTemplate,endEffectTemplate;
    // Original non-owning, lazy template caches. Setters do not invalidate them.
    mutable const void* materialCache=nullptr;
    mutable const ObjectTemplateDeclaration* startEffectCache=nullptr;
    mutable const ObjectTemplateDeclaration* endEffectCache=nullptr;
};
AiStartupCommandResult applyOriginalProjectileTemplate143(ObjectTemplateDeclaration&,const AiStartupCommand&);
}
