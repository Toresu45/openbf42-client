// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "gameplay_audio.hpp"
namespace bf {
// FireArms sound producer, independent of projectile count and sample names.
// One state belongs to one live FireArms node. Authored sound scripts retain
// their original order: FireArms selects performance zero, not every script.
class VehicleWeaponSoundState {
    std::vector<std::string> performances;
    AnimationRandom random;
    float elapsed=0,distantElapsed=0,distantInterval=1;
    bool fireMessage=false,stopped=true;
    GameplaySoundEvent event(uint64_t,M4,std::vector<unsigned>,bool stop=false) const;
public:
    VehicleWeaponSoundState(std::vector<std::string>,const AnimationRandom&);
    // Call once per input sample alongside VehicleWeaponState::trigger, using
    // the two timer values from BEFORE that trigger. successfulCycle is one
    // boolean (!shots.empty()), regardless of the number of fired barrels.
    // Heat/empty-ammo Fire attempts clear the latch; held input during a normal
    // firing cooldown sets it. No input leaves the latch for update to consume.
    std::vector<GameplaySoundEvent> observeInput(bool held,float fireRemainingBefore,
        float overheatRemainingBefore,bool successfulCycle,uint64_t owner,M4 weaponWorld);
    // Call after the weapon's ordinary update, using its updated active-mag
    // ammo. The strict OLD elapsed > 1/fps test precedes timer accumulation.
    std::vector<GameplaySoundEvent> update(float seconds,float simulationFps,
        int ammo,uint64_t owner,M4 weaponWorld,bool magazineExists=true);
    // Explicit owner removal/shutdown releases every authored performance.
    // Normal seat exit simply supplies no input and keeps update running, so
    // the original stop5 + play2/3 release path still controls its timing.
    std::vector<GameplaySoundEvent> stop(uint64_t owner,M4 weaponWorld);
};
}
