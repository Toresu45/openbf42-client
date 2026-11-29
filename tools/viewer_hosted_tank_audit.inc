// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedTank(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;
    size_t slot=0;while(slot<roster.botCount()&&roster.bot(slot).player.team!=2)++slot;
    bf::demand(slot<roster.botCount(),"Tank audit requires an Allied bot");
    auto& player=roster.bot(slot);
    size_t id=0;while(id<world.modelCount()&&world.modelDefinition(id).name!="sherman")++id;
    bf::demand(id<world.modelCount(),"Wake has no Sherman");
    auto& body=world.dynamics(id);auto& graph=body.graph;auto& root=graph.nodes.front()->object;
    const auto position=bf::vehiclePositions(graph).front();
    bf::demand(position.owner==0&&position.seatless,"Sherman driver must have a protected attachment");
    auto* actor=player.soldier();bf::demand(actor&&player.player.alive,"Tank audit requires a deployed soldier");
    if(player.controlledObject()!=&root){
        bf::demand(!actor->seated(),"Allied bot is already controlling other hardware");
        const auto door=bf::vehicleEntryPoint(graph,0);bf::demand(bool(door),"Sherman has no driver door");
        actor->state().object.setPhysicsPosition(graph.nodes[*door]->object.worldPosition());
        for(unsigned n=0;n<90&&!actor->seated()&&player.player.alive;++n)step();
        if(player.controlledObject()!=&root){
            bf::demand(!actor->seated(),"Bot chose another vehicle in the tank fixture");
            actor->state().object.setPhysicsPosition(graph.nodes[*door]->object.worldPosition());
            bf::demand(roster.auditBotVehicleEntry(slot,id),"Sherman admission failed");
            std::cout<<"Tank audit staged entry through the normal server transfer"<<std::endl;
        }else std::cout<<"Tank audit observed a bot choosing and entering the Sherman"<<std::endl;
    }
    bf::demand(player.controlledObject()==&root&&actor->state().object.parent==&root&&(actor->state().object.flags&1u),
        "Protected soldier was not disabled under the actual driver PCO");
    const auto from=root.worldPosition();float mediumTravel=0;bool throttle=false,moved=false;
    for(unsigned n=0;n<2400&&player.controlledObject()==&root&&player.player.alive;++n){
        const auto previous=root.worldPosition();const bool sleeping=body.body.sleeping();step();
        const auto diff=root.worldPosition()-previous;
        const auto observation=roster.botObservation(slot);
        if(observation.planBehavior==1||observation.changingEquipment){
            throttle|=std::fabs(player.aiInput.get(3))>.1f;
            if(sleeping&&body.body.sleeping())mediumTravel+=std::hypot(float(diff.x),float(diff.z));
        }
        auto distance=root.worldPosition()-from;
        const float travel=std::hypot(float(distance.x),float(distance.z));
        if(travel>3&&(throttle||mediumTravel>3)&&player.controlledObject()==&root){
            std::cout<<"Sherman drove "<<travel<<" m using "<<(throttle?"Full driver input":"Medium pose updates")<<" in "<<n+1<<" updates"<<std::endl;
            moved=true;break;
        }
    }
    bf::demand(moved,"Sherman did not drive under its own movement plan");
    // Drive one authored grenade through the hosted blast queue while the AI
    // owns the protected station. Controlled placement avoids a ray that
    // happens to hit the hull masking a missing disabled-occupant check.
    auto& local=world.localPlayerOwner();
    auto& grenades=local.hand.inventory->items().at(4)->firearms();
    const auto& grenadeGun=grenades.definition();
    const auto& projectile=r->weaponCatalog.projectiles.at(bf::canonical(grenadeGun.projectile));
    const auto weaponOwner=local.hand.weaponOwners.at(4);
    const auto soldierHp=actor->obstacleArmor()->hitpoints;
    const auto hullHp=body.armorFor(0)->hitpoints;
    bf::VehicleWeaponShot shot;shot.weapon=grenadeGun.name;shot.projectile=projectile.name;
    shot.world.columns[3].xyz=root.worldPosition()+bf::V3{0,.25f,0};
    const double now=double(world.frames())/30;
    world.weaponProjectiles().spawn(projectile,shot,&r->physicsPreview->state().object,now,now,weaponOwner,local.player.id);
    world.weaponProjectiles().detonateWeaponPool(weaponOwner);
    step();
    bf::demand(body.armorFor(0)->hitpoints<hullHp&&player.player.alive&&player.controlledObject()==&root&&
        actor->obstacleArmor()->hitpoints==soldierHp,"Grenade did not damage the tank independently of its protected bot driver");
    const auto originalGeneration=actor->worldGridObjectId();
    // Reproduce a protected driver's death inside a live hull contact. The
    // remaining phase must handle the removal of the seat's soldier.
    auto nearby=root.worldPosition()+bf::V3{12,0,0};
    nearby.y=r->terrain.facetedCollisionSurfaceAt(nearby.x,nearby.z).height+.1f;
    r->physicsPreview->state().object.setPhysicsPosition(nearby);
    bool hitDuringContact=false;
    const auto originalContacts=body.soldierContacts;
    body.soldierContacts=[&](size_t node,float dt){
        originalContacts(node,dt);
        if(graph.modelIndex.controlOwner(node)==0&&!hitDuringContact&&actor->seated()){
            hitDuringContact=true;
            actor->damageAt(actor->obstacleArmor()->hitpoints+100,actor->state().object.worldPosition());
        }
    };
    try{
        for(unsigned n=0;n<300&&!hitDuringContact&&actor->seated();++n)step();
    }catch(...){body.soldierContacts=originalContacts;throw;}
    body.soldierContacts=originalContacts;
    bf::demand(hitDuringContact,"Tank audit missed the controlled hull collision phase");
    bf::demand(!player.player.alive&&!actor->seated()&&actor->state().object.destroyed&&actor->removed()&&
        player.controlledObject()!=&root,"Protected death did not release control and queue the soldier");
    for(unsigned i=0;i<4&&!actor->objectDestructionComplete();++i)step();
    bf::demand(actor->objectDestructionComplete()&&!body.armorFor(0)->destroyed,"Soldier removal failed or killed the tank");
    for(unsigned i=0;i<900&&!player.player.alive&&world.conquestState()->playing();++i)step();
    bf::demand(player.player.alive&&player.soldier()&&player.soldier()->worldGridObjectId()!=originalGeneration,
        "Bot failed to respawn after protected station death");
    std::cout<<"PASS hosted Sherman driver, protected death, deferred retirement, surviving tank and bot respawn"<<std::endl;
}

template<class Step> static void auditHostedShipCrew(Renderer* r,size_t botIndex,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& gunner=roster.bot(botIndex);
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!="hatsuzuki")++model;
    bf::demand(model<world.modelCount(),"Wake has no Hatsuzuki");
    auto& graph=world.dynamics(model).graph;
    const auto positions=bf::vehiclePositions(graph);
    auto seat=std::find_if(positions.begin(),positions.end(),[&](const auto& p){
        return graph.model.nodes.at(p.owner).name=="hatsuzukirearpco";
    });
    bf::demand(seat!=positions.end(),"Hatsuzuki has no rear cannon station");
    const auto entry=bf::vehicleEntryPoint(graph,seat->owner);
    bf::demand(bool(entry),"Hatsuzuki rear cannon has no authored door");
    auto& pco=graph.nodes[seat->owner]->object;
    if(gunner.soldier()->seated())bf::demand(roster.auditBotVehicleExit(botIndex),"Could not leave ship-launched craft");
    for(unsigned i=0;i<31;++i)step(); // Original toggle cooldown after this staging exit.
    // validateBFEntryPoint checks the requested AI object's origin. On this
    // destroyer the physical hatch is aft while the controlling PCO is at
    // the ship origin. The human's nearest-entry search follows the hatch.
    gunner.soldier()->state().object.setPhysicsPosition(pco.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(botIndex,model,seat->owner),"Rear cannon seat was rejected");
    bf::demand(gunner.controlledObject()==&pco&&gunner.soldier()->seated(),"Rear cannon transfer failed");
    bool observing=false;
    for(unsigned i=0;i<120&&gunner.controlledObject()==&pco;++i){
        step();
        observing|=roster.botObservation(botIndex).planBehavior>=0;
    }
    bf::demand(observing&&gunner.player.alive,"Rear cannon had no active gunner plan");
    std::cout<<"PASS hosted Hatsuzuki rear cannon entry, registered view and nested gunner updates"<<std::endl;
}
