// SPDX-License-Identifier: GPL-3.0-or-later
// Definitions for RemoteActorWorld143, included by its soldier movement adapter.
void RemoteActorWorld143::contactLadder(ObjectNode& soldier,const ObjectSimpleOwner136& target,uint32_t material){
    if(material<192||material>195||!soldierIdentities_)return;
    auto* identity=target.identity();auto* local=owner(soldier);
    if(!identity||!local||!local->identity())return;
    if(ladder_.soldierId!=local->identity()->id)ladder_={};
    if(ladder_.targetId)return;
    ladder_.soldierId=local->identity()->id;ladder_.targetId=identity->id;ladder_.material=material;
}

std::shared_ptr<const RemoteLadderHistory178> RemoteActorWorld143::captureLadder(ObjectSimpleOwner136& actor)const{
    if(!actor.identity()||actor.identity()->id!=ladder_.soldierId||(!ladder_.targetId&&!ladder_.sampled))return {};
    return std::make_shared<RemoteLadderHistory178>(RemoteLadderHistory178{ladder_,actor.soldier()->stateMachines});
}
void RemoteActorWorld143::restoreLadder(ObjectSimpleOwner136& actor,const RemoteLadderHistory178* sample){
    const auto current=ladder_;
    ladder_=sample?sample->selection:RemoteLadderSelection178{};
    auto& life=*actor.soldier();
    if(sample)life.stateMachines=sample->animations;
    else if(current.excludes&&life.stateMachines[0]&&(life.stateMachines[0]->flags()&16)){
        const auto& states=*actor.definition()->soldierSkeleton->animations;
        life.stateMachines[0]->reset(states.find("Lb_Stand"));
        if(life.stateMachines[1])life.stateMachines[1]->reset(states.find("Ub_StandAim"));
    }
    if(auto* response=actor.dynamicResponse()){
        if(ladder_.excludes)response->addToCollisionGroup(4);
        else if(current.excludes)response->removeFromCollisionGroup(4);
    }
}
void RemoteActorWorld143::clearLocalLadder(){
    if(ladder_.excludes&&soldierIdentities_)if(auto* node=soldierIdentities_->registeredObject(ladder_.soldierId))
        if(auto* local=owner(*node);local&&local->soldier()){
            restoreLadder(*local,nullptr);
            if(local->dynamicPhysics())local->dynamicPhysics()->gravityModifier=1;
        }
    ladder_={};
}
RemoteActorWorld143::GroundInput RemoteActorWorld143::prepareLadderInput(ObjectNode& node,const Terrain* terrain,
        AiPlayerInput& input,const RemoteLadderPose178* recorded){
    auto* local=owner(node);auto& life=*local->soldier();
    if(!local->identity()||ladder_.soldierId!=local->identity()->id)ladder_={};
    ladder_.sampled.reset();
    if(!terrain||!ladder_.targetId||!life.stateMachines[0]||!life.stateMachines[1])return groundInput(node,input);
    const auto originalFlags=life.stateMachines[0]->flags();
    auto* target=soldierIdentities_?soldierIdentities_->registeredObject(ladder_.targetId):nullptr;
    auto& source=ladder_;
    SoldierLadderGeometry geometry;
    for(auto* ancestor=target;ancestor;ancestor=ancestor->parent){
        if((ancestor->flags&1)||ancestor->destroyed){target=nullptr;break;}
    }
    auto bounds=target?remoteVehiclePhysicsBounds175(*target,traversal_):std::nullopt;
    if(bounds){
        geometry.bounds=*bounds;
        geometry.world=recorded&&recorded->targetId==source.targetId?recorded->transform:target->worldTransform();
        source.sampled=RemoteLadderPose178{source.targetId,geometry.world};
    }else geometry.valid=false;
    SoldierLadder ladder{&geometry,source.material,source.lateral,source.excludes};
    const auto old=node.worldTransform();
    const auto result=ladder.input(old,old.columns[2].xyz,input.get(3),input.test(9),life.verticalLook,
        life.stateMachines[0]->name(),[&](float x,float z){return terrain->facetedCollisionSurfaceAt(x,z).height;});
    if(!ladder.target)source.targetId=0;
    source.material=ladder.contactMaterial;source.lateral=ladder.lateral;source.excludes=ladder.excludesLadders;
    if(result.poseWritten){
        node.setRootAbsoluteTransformation(result.world);
        local->dynamicPhysics()->linear.position=node.worldPosition();
    }
    auto& states=*local->definition()->soldierSkeleton->animations;
    if(result.entered){
        life.stateMachines[0]->setCurrent(states.find("Lb_ClimbLadder1"));
        life.stateMachines[1]->setCurrent(states.find("Ub_ClimbLadder1"));
        life.horizontalLook=0;
        local->dynamicResponse()->addToCollisionGroup(4);
    }
    if(result.exited||result.invalidated){
        life.stateMachines[0]->reset(states.find("Lb_Stand"));life.stateMachines[1]->reset(states.find("Ub_StandAim"));
        local->dynamicResponse()->removeFromCollisionGroup(4);
        if(result.exited)local->dynamicPhysics()->linear.acceleration.y-=100;
    }
    input.values[3]=result.throttle;
    input.values[9]=result.jump?1.f:0.f;
    auto before=groundInput(node,input,originalFlags);
    if(ladder.target&&!source.material)before.ladderForward=result.forward;
    before.leftLadder=result.exited||result.invalidated;
    return before;
}
