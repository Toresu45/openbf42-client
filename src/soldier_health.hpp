// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_damage.hpp"
#include "animation_state.hpp"
namespace bf {
ArmorParameters loadSoldierArmor(const std::string& commonSoldierData);
struct SoldierImpact {
    V3 velocity={0,0,0},normal={0,1,0};
    uint32_t attackerMaterial=0,defenderMaterial=41;
    float soldierY=0,lastCollisionHeight=0,kitDamping=1;
    // Original own PhysicsNode speeds, when both objects supply one.
    std::optional<V3> attackerVelocity,defenderVelocity;
};
float soldierTerrainDamage(const DamageMaterials&,const ArmorParameters&,const SoldierImpact&);
float soldierObjectDamage(const DamageMaterials&,const ArmorParameters&,const SoldierImpact&);
struct SoldierDamageAnimation {
    std::string lower,upper;
    bool died=false,stopClimbing=false;
};
struct SoldierDamageHit {bool back=false,head=false;};
// handleDamage0xd3e08..d3f7c and0xd4158: SkeletonCollisionMesh retains the
// last successful query, including across later damage events. Do not infer
// this from Armor::lastHitPlace or clear it on an unrelated collision.
SoldierDamageHit soldierDamageHit(V3 worldForward,int lastBone,int headBone,V3 lastWorldDelta);
// handleDamage0xd3d0c. Skeleton hit direction and head identity are explicit.
SoldierDamageAnimation soldierDamageAnimation(bool alreadyDead,bool destroyed,float damage,
    unsigned pose,uint32_t lowerFlags,bool seated,bool parachuting,bool parachuteFall,
    bool explosionAnimation,bool hitFromBack,bool headHit,const AnimationRandom&);
struct SoldierLandingAnimation {std::string lower,upper;};
// BFSoldier::handleCollision0xdee98..0xdf254; the caller excludes projectiles
// and calls this after the original collision/support bookkeeping.
SoldierLandingAnimation soldierExplosionLanding(bool dead,const std::string& currentLower,
    V3 normal,V3 worldForward,bool isAIPlayer);
}
