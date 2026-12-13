// SPDX-License-Identifier: GPL-3.0-or-later
#include "projectile_damage.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
V3 normalized(V3 value){float square=dot(value,value);constexpr float epsilon=std::numeric_limits<float>::epsilon();
    if(std::fabs(square-1)<epsilon)return value;
    if(std::fabs(square)<epsilon)return {0,0,0};
    return value*(1.f/float(std::sqrt(double(square))));
}
}
ProjectileContactKinematics originalProjectileContactKinematics(V3 velocity,V3 normal){
    return {std::fabs(dot(normalized(velocity),normalized(normal))),float(std::sqrt(double(dot(velocity,velocity))))};
}
ProjectileImpactPlan originalProjectileImpact(const VehicleProjectileDefinition& definition,
    const DamageMaterials& materials,const ProjectileImpactInputs& input){
    ProjectileImpactPlan out;
    out.point=input.projectileRootPosition+input.relativePoint;
    out.damageOrigin=input.launchPosition;out.normal=input.normal;
    const auto contact=originalProjectileContactKinematics(input.velocity,input.normal);
    out.absoluteCosine=contact.absoluteCosine;out.speed=contact.speed;
    out.effectSelectionAngle=input.objectHit?out.absoluteCosine:1.f;
    const auto* armor=input.objectHit?input.targetArmor:nullptr;
    if(armor&&!armor->destroyed){
        // Only the live-Armor branch compares the two root objects.
        if(input.sameRoot)return out;
        float angle=std::clamp(1.5707963705062866f*out.absoluteCosine,-1000.f,1000.f);
        float factor=std::fma(float(std::sin(double(angle))),1.f-armor->parameters.angleMod,armor->parameters.angleMod);
        float modified=factor*materials.damageMod(input.attackerMaterial,input.targetMaterial);
        out.directDamage=originalProjectileDamage(definition,materials,input.launchPosition,out.point,input.attackerMaterial)*modified;
        out.giveDirectDamage=out.directDamage>.01f;
    }
    // The primary material's visual/audio impact is independent of
    // ProjectileTemplate::hasCollisionEffect (which gates the radial damage).
    out.collisionEffect=true;
    if(definition.damageType==1&&definition.collisionEffect){
        demand(std::isfinite(definition.radius)&&double(definition.radius)>=double(INT32_MIN)&&double(definition.radius)<=double(INT32_MAX),"Invalid original projectile explosion radius");
        ExplosionParameters blast;
        // Separate fmuls/fadds; the supplied normal is deliberately unnormalized.
        for(unsigned axis=0;axis<3;++axis){float offset=input.normal[axis]*.1f;blast.position[axis]=out.point[axis]+offset;}
        blast.radius=float(int32_t(definition.radius));
        blast.damage=materials.damageFor(uint32_t(definition.secondaryMaterial));
        blast.force=definition.force;blast.yModifier=definition.yModifier;
        out.blast=blast;out.blastMaterial=uint32_t(definition.secondaryMaterial);out.blastExcludedArmor=armor;
    }
    return out;
}
}
