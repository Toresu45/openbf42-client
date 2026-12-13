// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_actor_world143.hpp"
#include "object_firearm_life151.hpp"
#include "object_soldier151.hpp"
#include "player.hpp"
#include "player_construction.hpp"
#include "player_render_view.hpp"
#include "soldier_stance.hpp"
#include "hand_repair.hpp"

namespace bf {
void ObjectFirearmLife151::beginPrediction(const ObjectTemplateDeclaration& object,const AnimationRandom& random){
    if(!predicted){
        auto fire=source.fire;
        fire.name=canonical(object.name);fire.authoredName=object.name;
        fire.projectile=dependencies[0]?dependencies[0]->name:"";
        fire.tracer=dependencies[2]?dependencies[2]->name:"";
        fire.barrelEffect=dependencies[4]?dependencies[4]->name:"";
        predicted=std::make_unique<HandWeaponState>(source.hand,std::move(fire),projectileRandom,tracerCountdown);
        predicted->deviationInputs_=initialDeviationInputs;
        predicted->firearms().deviation_=deviation;
        if(soundObject&&object.sound&&!object.sound->filenames().empty()){
            const auto& names=object.sound->filenames();
            predictedSound=std::make_unique<VehicleWeaponSoundState>(std::vector<std::string>(names.begin(),names.end()),random);
        }
    }
    // setNetUpdate and fireFinished both address the same active magazine on retail.
    // Import its latest value on each phase, including corrections between inputs.
    auto& state=predicted->firearms();
    if(state.magazines_!=magazines)state.magazines_=magazines;
    state.setFakeFire(fakeFire);
    // The actual enableHandItem already applied the holstered tool's elapsed recharge.
    if(!predicted->enabled())predicted->enableWithCurrentMagazine();
}
void ObjectFirearmLife151::updateHandDeviation(const HandWeaponDeviationInput& input){
    if(predicted){
        predicted->updateDeviation(input);
        deviation=predicted->firearms().deviation();
    }else{
        // A selected linked or resource item still receives HandFireArms::updateDeviation.
        // A firearm has no local shot accumulator before its first predicted firing cycle.
        float fireDeviation=0;
        deviation=initialDeviationInputs.update(source.hand,source.fire,input,fireDeviation,0);
    }
}
void ObjectFirearmLife151::publishPrediction(){
    const auto& state=predicted->firearms();
    if(magazines!=state.magazineAmmo())magazines=state.magazineAmmo();
    const auto current=predicted->animationInput();
    fireRemaining=current.fireTime;reloadRemaining=current.reload;ejectRemaining=current.eject;
    overheatRemaining=current.overheat;delayedFirePending=current.pending;fireDelay=current.delay;
    primaryLatched=current.primaryLatched;alternateLatched=current.alternateLatched;
    deviation=state.deviation();tracerCountdown=state.tracerCountdown_;
    for(size_t i=0;i<dummies.size()&&i<state.dummyVisibility().size();++i){
        dummies[i]->updateFlags(state.dummyVisibility()[i]?2:0,state.dummyVisibility()[i]?0:2);
        if(state.dummyDisabled()[i])dummies[i]->updateFlags(1);
    }
}
void ObjectFirearmLife151::presentSound(const std::vector<GameplaySoundEvent>& events)const{
    if(!soundObject)return;
    for(const auto& event:events){
        if(event.stop&&event.patches.empty()){if(soundObject->stop)soundObject->stop();break;}
        const auto& play=event.stop?soundObject->stopPatch:soundObject->playPatch;
        if(play)for(unsigned patch:event.patches)play(0,patch);
    }
}
namespace {
ObjectNode* selectedWeapon(const ObjectSoldierLife151& soldier){
    return soldier.field3c8<soldier.inventory.size()?soldier.inventory[soldier.field3c8]:nullptr;
}
// Message 8/9 select upper-body proxy states. The current item supplies the
// actual authored clip when AnimationInstance advances that proxy.
void poseAction(ObjectSoldierLife151& soldier,const ObjectTemplateDeclaration& definition,bool reload){
    auto& lower=soldier.stateMachines[0];auto& upper=soldier.stateMachines[1];
    if(!lower||!upper||!definition.soldierSkeleton||!definition.soldierSkeleton->animations)return;
    const bool prone=lower->flags()&0x40;
    if(reload&&prone&&!soldier.firstPerson&&lower->phase!=0)return;
    const auto name=reload?(prone?"Ub_LieReload":"Ub_StandReload"):(prone?"Ub_LieEjectClip":"Ub_StandEjectClip");
    const int index=definition.soldierSkeleton->animations->find(name);
    if(index>=0)upper->setCurrent(index);
}
void reloadWeapon(ObjectFirearmLife151& gun,ObjectSoldierLife151& soldier,const ObjectTemplateDeclaration& body,bool local){
    if(soldier.dead||(soldier.stateMachines[0]&&(soldier.stateMachines[0]->flags()&2)))return;
    if(gun.predicted->reload(local)&&gun.soundObject&&gun.soundObject->playPatch)gun.soundObject->playPatch(0,1);
    if(gun.predicted->firearms().reloadRemaining()==gun.source.fire.reloadTime)poseAction(soldier,body,true);
}
VehicleWeaponFireContext fireContext(RemoteActorWorld143& actors,ObjectFirearmLife151& gun,ObjectSoldierLife151& soldier,
    ObjectNode& bodyNode,const ObjectTemplateDeclaration& body,uint32_t number,const M4* camera,bool localHuman){
    VehicleWeaponFireContext result;
    result.inputIndex=number;result.localHumanPlayer=localHuman;
    if(camera)result.cameraObjectWorld=*camera;
    result.beforeProjectiles=[&gun,&soldier,camera,localHuman](const std::string&){
        if(localHuman&&camera&&gun.source.fireCameraShakeStateId>0&&soldier.explicitCameraShake)
            soldier.explicitCameraShake->setCurrent(gun.source.fireCameraShakeStateId);
    };
    const auto* control=actors.directPlayerControl(bodyNode);
    const auto* player=control?static_cast<const PlayerConstruction*>(control->player):nullptr;
    if(const auto& send=actors.owner(*selectedWeapon(soldier))->projectileServices().localShot)
        result.realizeProjectiles=[&gun,player,send](const std::vector<VehicleWeaponShot>& shots){
            for(const auto& shot:shots){
                // createProjectile 0xea24c..0xea3ac: ordinary templates are
                // client-constructed. A network declaration uses the server pool.
                const auto& selected=gun.dependencies[shot.tracer?2:0];
                if(selected&&selected->projectile&&selected->networkableInfo.empty())send(shot,player?std::optional<int>{player->identity().id()}:std::nullopt);
            }
        };
    result.forwardReloadMessage=[&gun,&soldier,&body,localHuman]{reloadWeapon(gun,soldier,body,localHuman);};
    result.fireChildren=[&actors,&soldier]{if(auto* weapon=selectedWeapon(soldier))actors.startWeaponEffects(*weapon);};
    result.startBarrelEffect=[&actors,&gun](const VehicleWeaponShot& shot){
        if(shot.barrel<0||size_t(shot.barrel)>=gun.barrels.size())return;
        if(auto* emitter=actors.owner(*gun.barrels[size_t(shot.barrel)])){
            const auto d=emitter->definition();
            if(d->effect||d->emitter)emitter->startEffect();
        }
    };
    return result;
}
bool predictedHand(const ObjectFirearmLife151* gun){
    return gun&&gun->enabled&&!gun->linked&&!gun->magazines.empty()&&
        (gun->source.fire.magazineType==0||gun->source.fire.magazineType==1)&&
        gun->source.inputFire==8&&(gun->source.fire.magazines>0||gun->source.fire.magazines==-1)&&
        (gun->source.fire.magazineSize>0||gun->source.fire.magazineSize==-1);
}
}
bool RemoteActorWorld143::useResourceTool(ObjectNode& node,const ObjectTemplateDeclaration& item){
    auto* user=owner(node);
    auto& life=*user->soldier();
    const bool medical=life.medPack.get()==&item;
    const auto* player=static_cast<const PlayerConstruction*>(user->pco()->player);
    if(!player)return false;
    const auto& data=*user->definition()->soldierSkeleton;
    const auto origin=node.worldPosition();
    GridResults candidates;
    if(medical){
        const SoldierHealingParameters heal{data.healDistance,data.healFactor,data.selfHealFactor};
        queryCollisionSphereGrid(world_->collisionBinary().root(),world_->collisionQuad(),
            {CollisionCandidateRequest::Kind::Sphere,origin,{},heal.distance,ObjectNode::rootFlag},candidates);
        auto patient=[](ObjectSimpleOwner136& object){
            return SoldierHealingTarget{reinterpret_cast<uintptr_t>(&object.object()),object.definition()->id(),
                object.object().worldPosition(),object.directArmorState(),[](float){}};
        };
        std::vector<SoldierHealingTarget> patients;
        for(const auto* hit:candidates){
            auto* target=groundCollisionOwner(*hit->owner);
            if(target&&target->definition()==user->definition()&&target!=user)patients.push_back(patient(*target));
        }
        // SimpleObject::handleDamage(negative) calls Armor::heal. On the
        // client its server-interface query fails; useMedPack still reads HP.
        float fraction=0;
        if(!originalUseMedPack(heal,patient(*user),patients,&fraction))return false;
        life.recovery.healed(fraction);
        return true;
    }
    const SoldierRepairParameters repair{data.repairDistance,data.disarmMinesDistance,data.repairFactor};
    RepairUser engineer;
    engineer.hasPlayer=true;engineer.hasGameServer=false;engineer.position=origin;
    engineer.identity=reinterpret_cast<uintptr_t>(&node);engineer.team=player->team();
    engineer.pose=life.stateMachines[0]?soldierPose(life.stateMachines[0]->flags()):0;
    // Crouching routes to projectile disarm, which has a separate reset and refund lifecycle.
    if(engineer.pose==1)return false;
    queryCollisionSphereGrid(world_->collisionBinary().root(),world_->collisionQuad(),repairCandidateRequest(repair,origin),candidates);
    std::vector<RepairTarget> targets;targets.reserve(candidates.size());
    std::vector<const RepairTarget*> ordered;
    for(const auto* hit:candidates){
        auto& object=*hit->owner;auto* target=groundCollisionOwner(object);
        if(!target||!target->directArmorState()||target->soldier())continue;
        auto& record=targets.emplace_back();
        record.identity=reinterpret_cast<uintptr_t>(&object);record.position=object.worldPosition();
        record.radius=object.boundingRadius(traversal_);record.armor=target->directArmorState();
        for(auto* ancestor=&object;ancestor;ancestor=ancestor->parent){
            auto* parent=groundCollisionOwner(*ancestor);
            if(!parent||!parent->pco())continue;
            const auto& pco=parent->definition()->pco;
            record.control=RepairControl{parent->pco()->team,pco?std::optional<int>{pco->vehicleCategory}:std::nullopt};
            break;
        }
        ordered.push_back(&record);
    }
    const auto result=originalUseRepairPack(repair,engineer,ordered);
    if(result.repairedFraction)life.recovery.repaired(*result.repairedFraction);
    return bool(result);
}
void RemoteActorWorld143::predictInfantryWeapon(ObjectNode& node,const AiPlayerInput& input,uint32_t number,const M4* camera,const PlayerRenderView* view,bool localHuman){
    auto* actor=owner(node);auto& soldier=*actor->soldier();
    auto* item=selectedWeapon(soldier);auto* held=item?owner(*item):nullptr;
    auto* gun=held?held->firearm():nullptr;
    const bool permitted=!soldier.dead&&!(soldier.stateMachines[0]&&(soldier.stateMachines[0]->flags()&2));
    if(permitted&&(input.get(8)>.5f||input.get(23)>.5f||input.get(24)>.5f))soldier.recovery.beginMessage();
    if(!predictedHand(gun))return;
    gun->beginPrediction(*held->definition(),soldier.animationRandom);
    if(!gun->predicted->enabled())return;
    if(view&&!gun->sight){
        auto& sight=gun->sight.emplace();
        sight.fieldOfView=view->fieldOfView();
        sight.handOffsetTarget=gun->source.hand.cameraPosition;
        gun->predicted->bindZoom(&sight);
    }
    auto& hand=*gun->predicted;auto& state=hand.firearms();
    const auto pose=item->worldTransform();
    bool primary=permitted&&input.get(8)>.5f;
    const auto& equipped=held->definition();
    if(primary&&(soldier.medPack==equipped||soldier.repairPack==equipped)){
        // The soldier compares template identity before forwarding to the firearm.
        primary=forwardRepairPackMessage(state.ammo(),state.definition().reloadTime,[&]{return useResourceTool(node,*equipped);});
    }
    const float priorFire=state.fireRemaining(),priorHeat=state.overheatRemaining();
    if(gun->source.fire.magazineType==1){
        if(primary){
            if(state.ammo()>0&&gun->predictedSound)gun->presentSound(gun->predictedSound->observeInput(true,priorFire,priorHeat,true,0,pose));
            hand.consumeResource();
        }
        if(permitted&&(input.get(23)>.5f||input.get(24)>.5f))soldier.recovery.beginMessage();
        gun->publishPrediction();
        return;
    }
    const uint32_t priorSerial=state.fireSerial();
    auto context=fireContext(*this,*gun,soldier,node,*actor->definition(),number,camera,localHuman);
    const auto* physics=actor->dynamicPhysics();
    if(primary&&(!gun->source.fire.fireInCameraDof||camera))
        hand.fire(true,true,pose,physics?physics->linear.velocity:V3{},Player::gravity,simulationFps_,&context);
    if(gun->predictedSound)gun->presentSound(gun->predictedSound->observeInput(primary&&state.reloadRemaining()<=0,
        priorFire,priorHeat,state.fireSerial()!=priorSerial,0,pose));
    if(permitted&&input.get(24)>.5f)reloadWeapon(*gun,soldier,*actor->definition(),true);
    // Heat-driven alternate fire queues a release in ordinary update.
    if(permitted&&input.get(23)>.5f&&(gun->sight||state.definition().velocityDependentOnHeat))hand.alternateFire(true,true,&context);
    gun->publishPrediction();
}
void RemoteActorWorld143::updateInfantryDeviation(ObjectNode& node,const AiPlayerInput& input,GroundInput before){
    auto& life=*owner(node)->soldier();
    auto* item=selectedWeapon(life); // Selection can change earlier in this numbered input.
    if(!item||item->templateClass!=0x9497||!life.stateMachines[0])return;
    const auto flags=life.stateMachines[0]->flags();
    // The client currently represents climbing through the received lower-body state.
    const bool jumpingWithoutLadder=before.jumpAction!=0&&!((before.priorPoseFlags|flags)&0x10);
    owner(*item)->firearm()->updateHandDeviation({input.get(3),input.get(0),input.get(4),input.get(5),
        soldierPose(flags),jumpingWithoutLadder});
}
void RemoteActorWorld143::advanceInfantryWeapon(ObjectNode& node,uint32_t number,const M4* camera,float seconds,bool localHuman){
    auto* actor=owner(node);auto& soldier=*actor->soldier();auto* item=selectedWeapon(soldier);
    auto* held=item?owner(*item):nullptr;auto* gun=held?held->firearm():nullptr;
    soldier.recovery.update(seconds,node.parent!=nullptr);
    if(!predictedHand(gun)||!gun->predicted||!gun->predicted->enabled())return;
    auto& state=gun->predicted->firearms();const auto pose=item->worldTransform();const auto def=actor->definition();
    auto context=fireContext(*this,*gun,soldier,node,*def,number,camera,localHuman);
    VehicleWeaponUpdateCallbacks updates;
    updates.forwardReloadMessage=[&]{reloadWeapon(*gun,soldier,*def,false);};
    updates.selectBestLoadedWeapon=[&]{
        // FireArms 0xe6cec/0xe6dd8 finishes the round before querying the
        // immediate BFSoldier parent. Selection must see that live zero ammo,
        // rather than the previously published network/presentation value.
        gun->publishPrediction();
        if(item->parent==&node)selectBestLoadedWeapon(node);
    };
    updates.fire=[&](bool released){
        const auto* physical=actor->dynamicPhysics();const auto serial=state.fireSerial();
        const auto priorFire=state.fireRemaining(),priorHeat=state.overheatRemaining();
        if(!state.definition().fireInCameraDof||camera)state.fireFromUpdate(pose,physical?physical->linear.velocity:V3{},Player::gravity,simulationFps_,&context);
        if(gun->predictedSound)gun->presentSound(gun->predictedSound->observeInput(false,priorFire,priorHeat,state.fireSerial()!=serial,0,pose));
        if(released&&soldier.stateMachines[1]&&soldier.stateMachines[0]&&def->soldierSkeleton->animations){
            const int target=def->soldierSkeleton->animations->find((soldier.stateMachines[0]->flags()&0x40)?"Ub_LieFire":"Ub_StandFire");
            if(target>=0)soldier.stateMachines[1]->setCurrent(target);
        }
    };
    auto eject=[&]{
        if(soldier.dead||(soldier.stateMachines[0]&&(soldier.stateMachines[0]->flags()&2)))return;
        if(state.ejectClip()&&gun->soundObject&&gun->soundObject->playPatch)gun->soundObject->playPatch(0,6);
        if(state.ejectRemaining()==state.definition().ejectClipTime)poseAction(soldier,*def,false);
    };
    gun->predicted->update(seconds,simulationFps_,eject,&updates);
    gun->publishPrediction();
    if(gun->predictedSound)gun->presentSound(gun->predictedSound->update(seconds,simulationFps_,state.ammo(),0,pose));
}
}
