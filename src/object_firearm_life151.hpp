// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_firearms151.hpp"
#include "vehicle_weapon_audio.hpp"
namespace bf {
struct ObjectSimpleServices136;
struct ObjectFirearmLife151 {
    const ObjectFireArmsTemplate151& source;
    std::deque<int> magazines;
    std::array<std::shared_ptr<const ObjectTemplateDeclaration>,5> dependencies;
    std::vector<ObjectNode*> dummies,barrels;
    ObjectFirearmLife151* linked=nullptr;
    ObjectNode* secondary=nullptr;
    int initialAmmo=0,team=1,ownerId=-1,itemType=-1;
    uint32_t tracerCountdown=0;
    float fireDelay=0,firePeriod=0,deviation=0,constructedAt=0;
    bool handHeld=false,emptyMagazine=false,loadedMagazine=true;
    bool enabled=false,fakeFire=false; // HandFireArms +2c0, FireArms +29d.
    bool primaryLatched=false,alternateLatched=false;
    bool messageLocked=false,delayedFirePending=false,localHumanOrigin=false; // +204, +29c, +2a4.
    float reloadRemaining=0,ejectRemaining=0,fireRemaining=0,overheatRemaining=0,disabledAt=0;
    std::optional<WeaponZoomView> sight;
    std::unique_ptr<HandWeaponState> predicted;
    std::unique_ptr<VehicleWeaponState> mountedPrediction;
    std::optional<uint32_t> lastMountedInput;
    V3 mountedRestTranslation={0,0,0};
    AnimationRandom mountedSoundRandom;
    std::function<void(float)> updateMountedPrediction;
    std::unique_ptr<VehicleWeaponSoundState> predictedSound;
    std::shared_ptr<ObjectConstructionSoundObject> soundObject;
    ParticleRandom* projectileRandom=nullptr;
    HandWeaponDeviationState initialDeviationInputs;
    void updateHandDeviation(const HandWeaponDeviationInput&);
    void beginPrediction(const ObjectTemplateDeclaration&,const AnimationRandom&);
    void publishPrediction();
    void beginMountedPrediction(const ObjectTemplateDeclaration&);
    void publishMountedPrediction();
    void presentSound(const std::vector<GameplaySoundEvent>&)const;
    ObjectFirearmLife151& timerOwner();
    int totalAmmo()const;
    explicit ObjectFirearmLife151(const ObjectFireArmsTemplate151& definition):source(definition){}
    void construct(bool hand,const ObjectSimpleServices136&,const std::shared_ptr<ObjectConstructionSoundObject>&);
    void initialize(ObjectNode&,const ObjectSimpleServices136&);
};
}
