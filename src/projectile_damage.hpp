// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_weapons.hpp"
#include "explosion.hpp"
namespace bf {
// GameServer::handleCollisionForProjectile (0x3fabc8). The collision producer
// supplies its unscaled velocity/normal and relative point; neither a response
// impulse nor the projectile's end-of-step position substitutes for these.
struct ProjectileImpactInputs {
    V3 projectileRootPosition={0,0,0},relativePoint={0,0,0};
    V3 launchPosition={0,0,0},velocity={0,0,0},normal={0,1,0};
    uint32_t attackerMaterial=UINT32_MAX,targetMaterial=UINT32_MAX;
    bool objectHit=false,sameRoot=false;
    // Nearest Armor walking up from the contacted node, not always root Armor.
    const ArmorState* targetArmor=nullptr;
};
struct ProjectileImpactPlan {
    V3 point={0,0,0},damageOrigin={0,0,0},normal={0,1,0};
    float absoluteCosine=0,speed=0,effectSelectionAngle=0;
    bool collisionEffect=false,giveDirectDamage=false;
    float directDamage=0;
    std::optional<ExplosionParameters> blast;
    uint32_t blastMaterial=UINT32_MAX;
    // Match the Armor pointer, not the object/root, when gathering blast targets.
    // This remains set even when the direct amount does not exceed 0.01.
    const ArmorState* blastExcludedArmor=nullptr;
};
// Shared contact kinematics. The network client selects the material effect
// using the absolute contact cosine for both object and terrain hits.
struct ProjectileContactKinematics {float absoluteCosine,speed;};
ProjectileContactKinematics originalProjectileContactKinematics(V3 velocity,V3 normal);
// Call only after Projectile::handleCollision requests server notification.
// Order: selected material FX, direct giveDamage (using damageOrigin), blast.
// Direct amount precedes GameServer::calcDamage policy. Blast acceleration is
// immediate; existing ExplosionDamageQueue defers blast HP. Projectile reset
// follows this entire notification. This function does not mutate Armor.
ProjectileImpactPlan originalProjectileImpact(const VehicleProjectileDefinition&,
    const DamageMaterials&,const ProjectileImpactInputs&);
}
