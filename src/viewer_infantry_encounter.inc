// SPDX-License-Identifier: GPL-3.0-or-later
// Renderer methods. ServerSoldierActors retains the animation instances and the
// CPU-skinned mesh used by the projectile collision provider.
- (void)configureEncounterVisuals {
    for(size_t i=0;i<encounterDraws.size();++i){
        auto& draw=encounterDraws[i];
        const auto& body=infantryEncounter->body(i);
        if(const auto* hands=infantryEncounter->firstPerson(i))for(const auto& part:hands->parts)
            draw.hands.push_back([self soldierBuffers:part.geometry.mesh name:part.definition.mesh]);
        for(const auto& part:body.parts)
            draw.parts.push_back([self soldierBuffers:part.geometry.mesh name:part.definition.mesh]);
        if(body.face)draw.face=[self soldierBuffers:body.face->geometry.mesh name:body.face->definition.mesh];
    }
    // The two independent worlds can issue the same projectile or hand identity.
    // Keep one stable presentation identity for its effects, sound and stop messages.
    auto owner=[renderer=(__bridge void*)self](uint64_t id){
        auto* r=(__bridge Renderer*)renderer;
        auto [it,created]=r->encounterEffectOwners.try_emplace(id,0);
        if(created)it->second=(uint64_t(3)<<60)|++r->weaponEffectSerial;
        return it->second;
    };
    infantryEncounter->weaponEvent=[renderer=(__bridge void*)self,owner](bf::VehicleWeaponEvent event){
        event.owner=owner(event.owner);
        [(__bridge Renderer*)renderer presentWeaponEvent:event encounter:YES];
    };
    infantryEncounter->weaponSound=[renderer=(__bridge void*)self,owner](bf::GameplaySoundEvent event){
        auto* r=(__bridge Renderer*)renderer;
        if(!r->vehicleAudio)return;
        event.owner=owner(event.owner);
        try{r->vehicleAudio->sound(event);}
        catch(const std::exception& e){r->audioProblem=e.what();r->vehicleAudio.reset();}
    };
    [self updateEncounterVisuals];
}
- (void)clearEncounterVisuals {
    if(infantryEncounter){
        infantryEncounter->weaponEvent={};infantryEncounter->weaponSound={};
    }
    encounterDraws={};encounterEffectOwners.clear();
    encounterDrawnBodies=encounterDrawnWeapons=encounterDrawnHands=0;
}
- (void)updateEncounterVisuals {
    if(!infantryEncounter)return;
    for(size_t i=0;i<encounterDraws.size();++i){
        const auto& owner=infantryEncounter->actor(i);
        const auto* actor=owner.soldier();
        if(!actor||actor->removed())continue;
        const auto& body=infantryEncounter->body(i);
        const auto& pose=body.body.skeleton();
        auto& draw=encounterDraws[i];
        const auto* inventory=owner.hand.inventory.get();
        const auto* kit=inventory?inventory->kit():nullptr;
        const std::string name=kit?kit->name:std::string{};
        const bool changed=draw.kitName!=name;
        if(changed){
            draw.kit=kit?std::make_unique<bf::SoldierKitVisualModel>(*modelAssets,*kit):nullptr;
            draw.kitName=name;
        }
        if(draw.visualFrame==actor->visualFrames()&&!changed)continue;
        draw.visualFrame=actor->visualFrames();
        if(const auto* hands=infantryEncounter->firstPerson(i))if(hands->hasSampledPose()&&!actor->dead())
            for(size_t p=0;p<draw.hands.size();++p)
                [self updateSoldierBuffers:draw.hands[p] mesh:hands->parts[p].geometry.mesh];
        for(size_t p=0;p<draw.parts.size();++p)
            [self updateSoldierBuffers:draw.parts[p] mesh:body.parts[p].geometry.mesh];
        if(body.face)[self updateSoldierBuffers:draw.face mesh:body.face->geometry.mesh];
        if(draw.kit)draw.kit->update(pose,inventory);
    }
}
