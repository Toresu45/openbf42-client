// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_fire_memory.hpp"
#include "scene.hpp"
namespace bf {
struct AiEncounterWorld;
struct ObjectNode;
class SoldierPlayerOwner;
// The three FireObject producers inside AICollisionHandler.
enum class AiFireObservation { Shot,DirectHit,IndirectHit };
bool originalAiFireWithinRange(AiFireObservation,V3 listener,V3 shooter,V3 projectile);
AiFireObject originalAiProjectileFireObject(AiFireObservation,V3 shooter,V3 projectile,
    const std::array<float,6>& battle,float time);
struct AiSpottedObject;
void originalAiForecastProjectile(AiSpottedObject&,unsigned weaponSlot,const std::array<int,6>&,int targetClass);
void originalAiConfirmProjectileDamage(AiSpottedObject&,unsigned weaponSlot,const std::array<int,6>&,int targetClass);
struct AiProjectileObservedUnit {uint32_t handle;std::array<float,6> battle;};
using AiProjectileObserverUnit=std::function<std::optional<AiProjectileObservedUnit>(ObjectNode&,int)>;
void originalAiObserveProjectile(AiIncomingFireMemory&,SoldierPlayerOwner& recipient,SoldierPlayerOwner& source,
    AiFireObservation,V3 projectile,ObjectNode* listener,ObjectNode* controlled,const AiProjectileObserverUnit&,const std::function<double()>&);
void originalAiObserveInfantryProjectile(AiEncounterWorld&,AiIncomingFireMemory&,SoldierPlayerOwner& recipient,
    SoldierPlayerOwner& source,AiFireObservation,V3 projectilePosition);
}
