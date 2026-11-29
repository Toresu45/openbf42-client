// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedDamageCredit(Renderer* r,size_t enemyIndex,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    auto& local=world.localPlayerOwner();auto& friendBot=roster.bot(1-enemyIndex);
    auto& enemy=roster.bot(enemyIndex);
    auto release=[&](size_t index){
        auto& owner=roster.bot(index);bf::demand(owner.player.alive,"Damage audit needs a deployed soldier");
        if(owner.soldier()->seated()){
            bool exited=false;
            for(unsigned n=0;n<65&&!exited;++n){exited=roster.auditBotVehicleExit(index);if(!exited)step();}
            bf::demand(exited,"Damage audit could not leave initial vehicle");
            for(unsigned n=0;n<31;++n)step();
        }
    };
    if(std::getenv("OPENBF42_AUDIT_VEHICLE_COLLISION_CREDIT")){
        release(enemyIndex);
        auto model=[&](const char* name){
            size_t i=0;while(i<world.modelCount()&&world.modelDefinition(i).name!=name)++i;
            bf::demand(i<world.modelCount(),"Missing Wake impact fixture vehicle");return i;
        };
        const auto planeIndex=model("corsair"),apcIndex=model("m3a1");
        auto& plane=world.dynamics(planeIndex);auto& apc=world.dynamics(apcIndex);
        auto door=bf::vehicleEntryPoint(plane.graph,0);bf::demand(bool(door),"Missing Corsair pilot entry");
        human.state().object.setPhysicsPosition(plane.graph.nodes[*door]->object.worldPosition());
        bf::JeepLiveInput use;use.use=true;step(use);
        bf::demand(world.drivenModel()==planeIndex,"Collision fixture failed to enter pilot station");
        auto score=[&]{return r->personalScores.player(local.player.id)->current.count[bf::PlayerScoreTotals::Kills];};
        auto death=[&]{return r->personalScores.player(enemy.player.id)->current.count[bf::PlayerScoreTotals::Deaths];};
        auto hullMaterial=[&](bf::VehicleDynamics& body){
            for(size_t i=0;i<body.graph.nodes.size();++i)
                if(auto* shape=body.graph.vertices(i,0);shape&&!shape->vertices.empty())return shape->vertices.front().material;
            throw std::runtime_error("Missing actual vehicle contact material");
        };
        // Stage the contact sample at the solver notification boundary. The
        // controller, Armor, damage materials, crew, deaths and scores are live.
        const bf::V3 speed{0,0,90},zero{0,0,0};
        const auto material=hullMaterial(plane);
        const auto peer=reinterpret_cast<uintptr_t>(&plane.graph.nodes.front()->object);
        auto contact=bf::ObjectContact{0,zero,zero,speed,{0,0,1},bf::SoldierCollisionPoints().points()[0].material,material,0};
        auto before=score(),deaths=death();
        enemy.soldier()->obstacleArmor()->setHitpoints(.05f);
        enemy.soldier()->collisionDamage(contact,peer,speed,{&plane,nullptr,speed});
        bf::demand(!enemy.player.alive&&score()==before+1&&death()==deaths+1,
            "Vehicle-to-soldier impact did not credit its actual driver exactly once");
        std::cout<<"PASS vehicle-to-soldier contact credited its pilot and recorded one victim death"<<std::endl;
        for(unsigned n=0;n<1800&&!enemy.player.alive;++n)step();
        release(enemyIndex);
        enemy.soldier()->state().object.setPhysicsPosition(apc.graph.nodes.front()->object.worldPosition());
        bf::demand(roster.auditBotVehicleEntry(enemyIndex,apcIndex),"Collision fixture could not enter the target APC");
        auto* armor=apc.armorFor(0);bf::demand(armor&&!armor->destroyed,"Impact fixture needs an intact occupied hull");
        armor->setHitpoints(.05f);before=score();deaths=death();contact.firstMaterial=hullMaterial(apc);
        apc.collision(0,contact,peer,&plane.armorFor(0)->parameters,{&plane,nullptr,speed});
        bf::demand(armor->destroyed&&!enemy.player.alive&&score()==before+1&&death()==deaths+1,
            "Vehicle-to-vehicle impact lost driver or credited crew twice");
        std::cout<<"PASS occupied Corsair impacts credited its pilot once for a soldier and once for an occupied APC"<<std::endl;
        return;
    }
    release(1-enemyIndex);
    size_t aa=0;while(aa<world.modelCount()&&world.modelDefinition(aa).name!="aa_allies")++aa;
    bf::demand(aa<world.modelCount(),"Damage audit needs the authored AA");
    auto& body=world.dynamics(aa);
    friendBot.soldier()->state().object.setPhysicsPosition(body.graph.nodes.front()->object.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(1-enemyIndex,aa),"Friendly AA fixture failed actual gun entry");
    human.state().object.setPhysicsPosition(body.graph.nodes.front()->object.worldPosition()+bf::V3{0,0,-4});
    auto* target=friendBot.soldier();
    const auto* item=local.hand.inventory->selectedItem();bf::demand(item,"Damage audit needs a held rifle");
    const auto& gun=item->firearms().definition();
    const auto& bullet=r->weaponCatalog.projectiles.at(bf::canonical(gun.projectile));
    const auto before=r->personalScores.player(local.player.id)->current;
    const auto deaths=r->personalScores.player(friendBot.player.id)->current.count[bf::PlayerScoreTotals::Deaths];
    for(unsigned n=0;n<50&&friendBot.player.alive;++n){
        const auto& bones=target->projectileGeometry()->skeleton();
        const auto bone=bones.find("Bip01 Spine2");bf::demand(bone>=0,"Missing AA gunner spine");
        auto torso=bf::originalTransformPoint(target->state().object.worldTransform(),bones.world.at(bone).columns[3].xyz);
        bf::VehicleWeaponShot shot;shot.weapon=gun.name;shot.projectile=gun.projectile;
        shot.world.columns[3].xyz=torso+bf::V3{0,0,-.5f};shot.velocity={0,0,gun.velocity};
        const double time=double(world.frames()+1)/30;
        world.weaponProjectiles().spawn(bullet,shot,&human.state().object,time,time,
            local.hand.weaponOwners.at(local.hand.inventory->selectedIndex()),local.player.id);
        step();
    }
    const auto after=r->personalScores.player(local.player.id)->current;
    bf::demand(!friendBot.player.alive&&local.player.alive&&
        after.count[bf::PlayerScoreTotals::TeamKills]==before.count[bf::PlayerScoreTotals::TeamKills]+1&&
        after.total==before.total+r->personalScores.weights.teamKill&&
        r->personalScores.player(friendBot.player.id)->current.count[bf::PlayerScoreTotals::Deaths]==deaths+1,
        "Friendly AA gunner death lost teamkill ownership");
    for(unsigned n=0;n<10;++n)step();
    std::cout<<"PASS friendly seated AA gunner killed by live rifle, one teamkill, one death and continued server updates"<<std::endl;

    for(unsigned n=0;n<300&&!friendBot.player.alive;++n)step();
    release(1-enemyIndex);
    friendBot.soldier()->state().object.setPhysicsPosition(body.graph.nodes.front()->object.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(1-enemyIndex,aa),"Friendly AA reentry failed");
    human.state().object.setPhysicsPosition(body.graph.nodes.front()->object.worldPosition()+bf::V3{0,0,-30});
    const auto& grenadeGun=local.hand.inventory->items().at(4)->firearms().definition();
    const auto& grenadeProjectile=r->weaponCatalog.projectiles.at(bf::canonical(grenadeGun.projectile));
    const auto hullBefore=r->personalScores.player(local.player.id)->current;
    body.armorFor(0)->setHitpoints(20); // Wounded, above the authored critical threshold.
    for(float dx:{-.2f,0.f,.2f}){
        bf::VehicleWeaponShot shot;shot.weapon=grenadeGun.name;shot.projectile=grenadeGun.projectile;
        shot.world.columns[3].xyz=body.graph.nodes.front()->object.worldPosition()+bf::V3{dx,.5f,0};shot.velocity={0,0,0};
        const double time=double(world.frames()+1)/30;
        world.weaponProjectiles().spawn(grenadeProjectile,shot,&human.state().object,time,time,
            local.hand.weaponOwners.at(4),local.player.id);
    }
    for(unsigned n=0;n<300&&friendBot.player.alive;++n)step();
    const auto hullAfter=r->personalScores.player(local.player.id)->current;
    std::cout<<"AA hull HP "<<body.armorFor(0)->hitpoints<<", alive "<<friendBot.player.alive
        <<", teamkills "<<hullBefore.count[bf::PlayerScoreTotals::TeamKills]<<" -> "<<hullAfter.count[bf::PlayerScoreTotals::TeamKills]<<std::endl;
    bf::demand(body.armorFor(0)->destroyed&&!friendBot.player.alive&&
        hullAfter.count[bf::PlayerScoreTotals::TeamKills]==hullBefore.count[bf::PlayerScoreTotals::TeamKills]+1,
        "Friendly AA hull destruction lost its occupant death/teamkill");
    for(unsigned n=0;n<40;++n)step();
    std::cout<<"PASS friendly occupied AA hull destroyed by real grenade radius damage and server continued through respawn"<<std::endl;

    release(enemyIndex);target=enemy.soldier();
    const bf::V3 spawn={1148.8f,0,761.912f};
    auto position=spawn;position.y=r->terrain.facetedCollisionSurfaceAt(position.x,position.z).height+.8f;
    target->state().object.setPhysicsPosition(position);target->inheritVehicleExitVelocity({0,0,0});
    human.state().object.setPhysicsPosition(position+bf::V3{0,0,-20});
    auto* grenadeItem=local.hand.inventory->items().at(4).get();
    const auto& grenade=grenadeItem->firearms().definition();
    const auto& explosive=r->weaponCatalog.projectiles.at(bf::canonical(grenade.projectile));
    const auto scoreBefore=r->personalScores.player(local.player.id)->current;
    const auto blastBefore=world.blastDamageDeliveries();
    // Only actor position/HP and the launch boundary are controlled fixtures.
    // The authored projectile's fuse, blast query, queue and damage stay live.
    target->damage(target->obstacleArmor()->hitpoints-1);
    bf::VehicleWeaponShot throwShot;throwShot.weapon=grenade.name;throwShot.projectile=grenade.projectile;
    throwShot.world.columns[3].xyz=position+bf::V3{0,1,0};throwShot.velocity={0,0,0};
    const double time=double(world.frames()+1)/30;
    world.weaponProjectiles().spawn(explosive,throwShot,&human.state().object,time,time,
        local.hand.weaponOwners.at(4),local.player.id);
    for(unsigned n=0;n<300&&enemy.player.alive;++n){
        target->state().object.setPhysicsPosition(position);target->inheritVehicleExitVelocity({0,0,0});step();
    }
    const auto& scored=r->personalScores.player(local.player.id)->current;
    std::cout<<"Grenade "<<grenade.name<<" delivered "<<world.blastDamageDeliveries()-blastBefore
        <<" radius records, score "<<scoreBefore.total<<" -> "<<scored.total<<", alive "<<enemy.player.alive<<std::endl;
    bf::demand(!enemy.player.alive&&world.blastDamageDeliveries()>blastBefore&&
        scored.count[bf::PlayerScoreTotals::Kills]==scoreBefore.count[bf::PlayerScoreTotals::Kills]+1&&
        scored.total==scoreBefore.total+r->personalScores.weights.kill+
            (scored.count[bf::PlayerScoreTotals::TeamKills]-scoreBefore.count[bf::PlayerScoreTotals::TeamKills])*r->personalScores.weights.teamKill,"Grenade splash lost the player kill credit");
    std::cout<<"PASS original grenade fuse, radius damage, queued soldier hit and player splash-kill credit"<<std::endl;
    for(unsigned n=0;n<300&&!enemy.player.alive;++n)step();
    release(enemyIndex);target=enemy.soldier();
    size_t jeep=0;while(jeep<world.modelCount()&&world.modelDefinition(jeep).name!="m3a1")++jeep;
    bf::demand(jeep<world.modelCount(),"Chain audit needs original APC");
    auto& wreck=world.dynamics(jeep);auto* armor=wreck.armorFor(0);
    auto wreckPosition=position+bf::V3{0,0,2};wreckPosition.y=position.y+.3f;
    wreck.graph.nodes.front()->object.setPhysicsPosition(wreckPosition);wreck.body.linear.position=wreckPosition;
    armor->setHitpoints(5.f);
    target->state().object.setPhysicsPosition(position);target->inheritVehicleExitVelocity({0,0,0});
    target->damage(target->obstacleArmor()->hitpoints-1);
    const auto chainBefore=r->personalScores.player(local.player.id)->current;
    const auto chainBlast=world.blastDamageDeliveries();
    const bf::VehicleWeaponDefinition* aircraftGun=nullptr;
    for(size_t m=0;m<world.modelCount()&&!aircraftGun;++m)if(world.modelDefinition(m).name=="corsair"){
        auto& graph=world.dynamics(m).graph;
        for(size_t n=0;n<graph.nodes.size();++n)if(auto* f=world.mountedFirearm(graph,n);f&&f->definition().input=="c_pifire"){aircraftGun=&f->definition();break;}
    }
    bf::demand(aircraftGun,"Chain fixture needs the actual registered Corsair gun");
    const auto& aircraftBullet=r->weaponCatalog.projectiles.at(bf::canonical(aircraftGun->projectile));
    bf::VehicleWeaponShot hitJeep;hitJeep.weapon=aircraftGun->name;hitJeep.projectile=aircraftGun->projectile;
    hitJeep.world.columns[3].xyz=wreckPosition+bf::V3{0,.5f,8};hitJeep.velocity={0,0,-aircraftGun->velocity};
    const double chainTime=double(world.frames()+1)/30;
    world.weaponProjectiles().spawn(aircraftBullet,hitJeep,&human.state().object,chainTime,chainTime,
        local.hand.weaponOwners.at(local.hand.inventory->selectedIndex()),local.player.id);
    for(unsigned n=0;n<60&&enemy.player.alive;++n){
        target->state().object.setPhysicsPosition(position);target->inheritVehicleExitVelocity({0,0,0});step();
    }
    const auto& chainScore=r->personalScores.player(local.player.id)->current;
    std::cout<<"Secondary vehicle blast destroyed "<<armor->destroyed<<", records "<<world.blastDamageDeliveries()-chainBlast
        <<", score "<<chainBefore.total<<" -> "<<chainScore.total<<", alive "<<enemy.player.alive<<std::endl;
    bf::demand(armor->destroyed&&!enemy.player.alive&&
        chainScore.count[bf::PlayerScoreTotals::Kills]==chainBefore.count[bf::PlayerScoreTotals::Kills]+1&&
        chainScore.total==chainBefore.total+r->personalScores.weights.kill,
        "Secondary vehicle blast lost original last-player credit");
    std::cout<<"PASS vehicle destruction splash retains last causing player and credits nearby enemy kill"<<std::endl;

}
