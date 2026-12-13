// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_actor_world143.hpp"
#include "object_firearm_life151.hpp"
#include "object_soldier151.hpp"
#include "player_construction.hpp"
#include "player.hpp"
#include "vehicle_physics.hpp"

namespace bf {
void ObjectFirearmLife151::beginMountedPrediction(const ObjectTemplateDeclaration& object){
    if(!mountedPrediction){
        auto fire=source.fire;
        fire.name=canonical(object.name);fire.authoredName=object.name;
        fire.projectile=dependencies[0]?dependencies[0]->name:"";
        fire.tracer=dependencies[2]?dependencies[2]->name:"";
        fire.barrelEffect=dependencies[4]?dependencies[4]->name:"";
        mountedPrediction=std::make_unique<VehicleWeaponState>(std::move(fire),ParticleRandom::initialSeed,
            projectileRandom,tracerCountdown);
        if(soundObject&&object.sound&&!object.sound->filenames().empty()){
            const auto& names=object.sound->filenames();
            predictedSound=std::make_unique<VehicleWeaponSoundState>(std::vector<std::string>(names.begin(),names.end()),mountedSoundRandom);
        }
    }
    // The network receiver and fireFinished address the same live magazine.
    // Import a correction before either the input or ordinary update phase.
    if(mountedPrediction->magazines_!=magazines)mountedPrediction->magazines_=magazines;
    mountedPrediction->setFakeFire(fakeFire);
}
void ObjectFirearmLife151::publishMountedPrediction(){
    const auto& state=*mountedPrediction;
    magazines=state.magazineAmmo();deviation=state.deviation();tracerCountdown=state.tracerCountdown_;
    fireRemaining=state.fireRemaining();reloadRemaining=state.reloadRemaining();ejectRemaining=state.ejectRemaining();
    overheatRemaining=state.overheatRemaining();fireDelay=state.fireDelayRemaining();delayedFirePending=state.delayedFirePending();
    for(size_t i=0;i<dummies.size()&&i<state.dummyVisibility().size();++i){
        dummies[i]->updateFlags(state.dummyVisibility()[i]?2:0,state.dummyVisibility()[i]?0:2);
        if(state.dummyDisabled()[i])dummies[i]->updateFlags(1);
    }
}
namespace {
bool ordinaryMounted(const ObjectFirearmLife151* gun){
    // These are capability checks, not retail gates. Linked magazines,
    // guided/scout controls and delayed item selection need their own owners.
    return gun&&!gun->handHeld&&!gun->linked&&!gun->messageLocked&&!gun->magazines.empty()&&
        !gun->source.autoFire&&gun->source.fire.magazineType==0&&
        (gun->source.inputFire==8||gun->source.inputFire==23)&&
        !gun->source.fire.velocityDependentOnHeat&&gun->source.fire.fireDelay==0&&
        !gun->source.fire.destroyVehicleWhenNoAmmo&&
        (!gun->dependencies[0]||!gun->dependencies[0]->pco);
}
V3 rootSpeed(RemoteActorWorld143& actors,ObjectNode& node){
    if(auto* root=actors.owner(node.root())){
        if(auto* physics=root->dynamicPhysics())return physics->linear.velocity;
        if(auto* physics=root->pointPhysics())return physics->linear.velocity;
    }
    return {};
}
void reload(ObjectFirearmLife151& gun,bool local){
    const auto serial=gun.mountedPrediction->reloadSerial();
    gun.mountedPrediction->reload(local);
    if(gun.mountedPrediction->reloadSerial()!=serial&&gun.soundObject&&gun.soundObject->playPatch)
        gun.soundObject->playPatch(0,1);
}
VehicleWeaponFireContext mountedContext(RemoteActorWorld143& actors,ObjectNode& weapon,ObjectNode& station,uint32_t inputIndex){
    auto& gun=*actors.owner(weapon)->firearm();
    auto* pco=actors.owner(station)->pco();
    auto* player=pco&&pco->field118?static_cast<PlayerConstruction*>(pco->player):nullptr;
    VehicleWeaponFireContext context;context.inputIndex=inputIndex;
    context.localHumanPlayer=player&&!player->isRemote();
    if(player&&player->controlState().selectedCamera)context.cameraObjectWorld=player->controlState().selectedCamera->worldTransform();
    context.projectileSourceTemplate=actors.definitionFor(station.root())->name;
    context.beforeProjectiles=[&actors,&gun,player](const std::string&){
        if(!player||player->isRemote()||!player->controlState().selectedCamera||gun.source.fireCameraShakeStateId<=0)return;
        auto* soldier=player->identity().defaultVehicle();auto* owner=soldier?actors.owner(*soldier):nullptr;
        if(auto* life=owner?owner->soldier():nullptr;life&&life->explicitCameraShake)
            life->explicitCameraShake->setCurrent(gun.source.fireCameraShakeStateId);
    };
    if(const auto& send=actors.owner(weapon)->projectileServices().localShot)
        context.realizeProjectiles=[&gun,&actors,&station,player,send](const std::vector<VehicleWeaponShot>& shots){
            for(const auto& shot:shots){
                // createProjectile 0xea24c..0xea3ac: the client constructs
                // ordinary projectiles; networked pooled objects stay server-owned.
                const auto& target=gun.dependencies[shot.tracer?2:0];
                if(target&&target->projectile&&target->networkableInfo.empty()){
                    if(auto id=send(shot,player?std::optional<int>{player->identity().id()}:std::nullopt))if(const auto* pco=actors.directPlayerControl(station)){
                        for(auto* camera:pco->cameras)if(auto* view=actors.owner(*camera)->camera())view->localTraceProjectile=id;
                    }
                }
            }
        };
    context.startBarrelEffect=[&actors,&gun](const VehicleWeaponShot& shot){
        if(shot.barrel<0||size_t(shot.barrel)>=gun.barrels.size())return;
        if(auto* child=actors.owner(*gun.barrels[size_t(shot.barrel)])){
            const auto definition=child->definition();
            if(definition->effect||definition->emitter)child->startEffect();
        }
    };
    context.fireChildren=[&actors,&weapon]{actors.startWeaponEffects(weapon);};
    context.forwardReloadMessage=[&gun]{reload(gun,true);};
    return context;
}
}
void RemoteActorWorld143::startWeaponEffects(ObjectNode& weapon){
    for(auto* part=child(weapon);part;part=part->sibling){
        auto* holder=owner(*part);
        if(!holder||holder->pco()||holder->firearm())continue;
        const auto definition=holder->definition();
        if(definition->effect||definition->emitter)holder->startEffect();
        else startWeaponEffects(*part);
    }
}
void RemoteActorWorld143::predictStationWeapons(ObjectNode& station,const AiPlayerInput& input,uint32_t number,bool replicatedTriggers){
    auto* stationOwner=owner(station);auto* pco=stationOwner?stationOwner->pco():nullptr;
    if(!pco||!pco->field118||!pco->player||(station.flags&1))return;
    // PCO's collected vector stops at another PCO or a weapon (0x15a59c).
    for(auto* node:pco->weapons){
        auto* composite=owner(*node);auto* gun=composite?composite->firearm():nullptr;
        if(!ordinaryMounted(gun)||(node->flags&1))continue;
        if(!replicatedTriggers){
            if(gun->lastMountedInput&&int32_t(number-*gun->lastMountedInput)<=0)continue;
            gun->lastMountedInput=number;
        }
        if(!gun->mountedPrediction){
            gun->mountedRestTranslation=node->relativeTransform().columns[3].xyz;
            gun->updateMountedPrediction=[this,node](float seconds){advanceStationWeapon(*node,seconds);};
        }
        gun->beginMountedPrediction(*composite->definition());
        node->updateFlags(0x1000);
        auto& state=*gun->mountedPrediction;const auto pose=node->worldTransform();
        auto context=mountedContext(*this,*node,station,number);
        context.applyFiringAcceleration=[this,node,pose,&state]{
            const auto& d=state.definition();if(d.firingAcceleration<=0)return;
            auto* root=owner(node->root());auto* physics=root?root->dynamicPhysics():nullptr;if(!physics)return;
            physics->sleepiness=framesBeforeSleep_();
            VehicleRotation rotation;rotation.acceleration=physics->rotationalAcceleration;
            rotation.centerOfMassOffset=physics->centerOfMassOffset;
            rotation.addAcceleration(physics->linear,pose.columns[3].xyz-node->root().worldPosition(),originalWeaponFiringAcceleration(d,pose));
            physics->rotationalAcceleration=rotation.acceleration;
        };
        const auto serial=state.fireSerial();const float priorFire=state.fireRemaining(),priorHeat=state.overheatRemaining();
        // predictPlayerTriggers 0x403ab8/0x403b30/0x403b8c: primary, reload,
        // alternate. Replay never reaches this once-per-number input path.
        const bool launchPose=!state.definition().fireInCameraDof||context.cameraObjectWorld.has_value();
        if(input.test(8)&&launchPose)state.triggerMessage(false,pose,rootSpeed(*this,station),Player::gravity,simulationFps_,&context);
        if(input.test(24))reload(*gun,true);
        if(input.test(23)&&launchPose)state.triggerMessage(true,pose,rootSpeed(*this,station),Player::gravity,simulationFps_,&context);
        const bool held=input.test(unsigned(gun->source.inputFire));
        if(gun->predictedSound)gun->presentSound(gun->predictedSound->observeInput(held&&state.reloadRemaining()<=0,
            priorFire,priorHeat,state.fireSerial()!=serial,0,pose));
        // PCO::handlePlayerInput updates weapon deviation before its child controls.
        if(!replicatedTriggers)state.updateInputDeviation();
        gun->publishMountedPrediction();
    }
}
void RemoteActorWorld143::advanceStationWeapon(ObjectNode& node,float seconds){
    auto* composite=owner(node);auto* gun=composite?composite->firearm():nullptr;
    if(!gun||!gun->mountedPrediction||gun->magazines.empty())return;
    gun->beginMountedPrediction(*composite->definition());
    auto& state=*gun->mountedPrediction;
    VehicleWeaponUpdateCallbacks updates;updates.forwardReloadMessage=[gun]{reload(*gun,false);};
    state.update(seconds,simulationFps_,[gun]{
        if(gun->mountedPrediction->ejectClip()&&gun->soundObject&&gun->soundObject->playPatch)gun->soundObject->playPatch(0,6);
    },&updates);
    if(state.definition().recoilSpeed>0){
        node.relative=state.recoilTransform(node.relativeTransform(),gun->mountedRestTranslation);
        node.updatePoseFlags(0x00500020);
    }
    gun->publishMountedPrediction();
    if(gun->predictedSound)gun->presentSound(gun->predictedSound->update(seconds,simulationFps_,state.ammo(),0,node.worldTransform()));
}
}
