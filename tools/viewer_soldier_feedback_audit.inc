// SPDX-License-Identifier: GPL-3.0-or-later
// Native presentation check. Fixed observer poses below are explicit fixtures,
// not recordings of the retail executable or changes to the authored map.
static void auditSoldierFeedback(Renderer* r,NSString* prefix) {
    r->kitInteraction.selectedKit=4;[r togglePhysicsPreview];
    bf::demand(r->previewProblem.empty()&&r->jeepWorld&&r->physicsPreview&&r->vehicleAudio,"Soldier feedback setup failed");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto pin=[&](bf::V3 position){auto& f=const_cast<bf::RootSoldierFrame&>(soldier.state());
        f.physics.position=position;f.physics.velocity={0,0,0};f.physics.acceleration={0,0,0};f.object.setPhysicsPosition(position);};
    bf::V3 inland={r->extent*.65f,0,r->extent*.59f};inland.y=r->terrain.facetedCollisionSurfaceAt(inland.x,inland.z).height+1;
    auto pose=soldier.state().object.worldTransform();pose.columns[3].xyz=inland;soldier.respawn(pose,{0,0,0});[r configureSoldierSounds];
    bf::GameplaySoundBank bank;std::set<std::string> rifleScripts;
    for(const auto& [name,weapon]:r->weaponCatalog.weapons){(void)name;
        for(const auto& script:weapon.soundScripts)bank.load(*r->modelAssets,script,"");}
    bf::GameplaySoundScene mirror(std::move(bank),[]{return 32767u;});double energy=0;unsigned shotSounds=0;
    auto liveSound=world.weaponSound;
    world.weaponSound=[&](const bf::GameplaySoundEvent& event){if(liveSound)liveSound(event);
        if(rifleScripts.count(bf::canonical(event.performance))){mirror.event(event);if(!event.stop&&event.patches==std::vector<unsigned>{0}){
            ++shotSounds;std::cout<<"rifle_event="<<event.performance<<" distance="<<simd::length(event.position-world.playerCamera(soldier).columns[3].xyz)<<'\n';}}};
    auto tick=[&](bf::JeepLiveInput input={}){
        world.update(1.0/30,soldier,[&](bool){return input;});[r updateSoldierModels];
        const auto camera=world.playerCamera(soldier);r->vehicleAudio->update(1.f/30,world,camera);
        mirror.update(1.f/30,camera);std::vector<float> pcm(2940);mirror.mix(pcm.data(),1470,44100);
        for(float x:pcm){bf::demand(std::isfinite(x),"Native rifle generated nonfinite samples");energy+=double(x)*x;}
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        world.finishSoldierWeaponFrame(1.f/30);
        bf::demand(!soldier.dead()&&soldier.stoppedReason().empty()&&r->audioProblem.empty()&&r->particleProblem.empty(),"Native feedback consumer stopped");
    };
    tick(); // Establish the owning soldier pose before a fixture kit change.
    for(const auto& [team,kits]:r->kitProfile.teams){(void)team;world.chooseSoldierKit(kits.at(4).objectTemplate);
        for(unsigned n=0;n<70;++n){pin(inland);tick();}
        rifleScripts.clear();
        for(const auto& script:world.soldierInventory()->selectedItem()->firearms().definition().soundScripts)
            rifleScripts.insert(bf::canonical(script));
        bf::demand(!rifleScripts.empty(),"Engineer has no authored firing sound");
        std::cout<<"rifle_ready item="<<world.soldierInventory()->itemName()<<" upper="<<soldier.upperAnimation()->name()
            <<" model="<<r->handheldModels.count(bf::canonical(world.soldierInventory()->itemName()))
            <<" first_person="<<soldier.firstPersonAnimation()<<" sampled="<<r->soldierModels.at(world.playerState().team).model->hasSampledPose()
            <<" lower="<<soldier.lowerAnimation()->name()<<'\n';
        auto shots=world.weaponShots();auto sounds=shotSounds;
        for(unsigned n=0;n<3;++n){auto before=energy;auto priorShots=world.weaponShots();bf::JeepLiveInput fire;fire.fire=true;
            // A display sample need not contain a server tick. Retain the
            // button through the next admitted input sample, as Cocoa does.
            for(unsigned sample=0;sample<3&&world.weaponShots()==priorShots;++sample)tick(fire);
            for(unsigned wait=0;wait<40;++wait){pin(inland);tick();}
            std::cout<<"rifle_round="<<n<<" kit="<<kits.at(4).objectTemplate<<" shots="<<world.weaponShots()-shots<<" sounds="<<shotSounds-sounds<<" energy="<<energy-before<<'\n';
            bf::demand(energy>before,"Actual rendered engineer weapon pose produced a silent shot");}
        bf::demand(world.weaponShots()-shots==3&&shotSounds-sounds==3,"Native engineer fire/sound mismatch");
        std::cout<<"PASS native_engineer_rifle kit="<<kits.at(4).objectTemplate<<" shots=3 sounds=3 PCM_energy="<<energy<<'\n';
    }
    world.weaponSound=liveSound;
    world.chooseSoldierKit(r->kitProfile.teams.at(world.playerState().team).at(1).objectTemplate);
    for(unsigned n=0;n<70;++n){pin(inland);tick();}
    const bf::SupplyDepotPlacement* medic=nullptr;const bf::SupplyDepotPlacement* ammo=nullptr;
    for(const auto& supply:r->scene.supplies)if(supply.definition.workOnSoldiers){
        if(!medic&&supply.definition.healthRate==4&&supply.definition.ammunition.empty())medic=&supply;
        if(!ammo&&!supply.definition.ammunition.empty())ammo=&supply;}
    bf::demand(medic&&ammo,"Native static supply fixtures absent");
    soldier.damage(15);const float wounded=soldier.obstacleArmor()->hitpoints;
    for(unsigned n=0;n<20;++n){pin(medic->world.columns[3].xyz);tick();}
    bf::demand(world.supplyHud().heal&&soldier.obstacleArmor()->hitpoints>wounded,"Native medicine cabinet healing/icon missing");
    r->spawnMenu.visible=false;[r snapshot:[prefix stringByAppendingString:@"-healing.png"] width:1280 height:900];
    std::cout<<"PASS native_healing hp="<<soldier.obstacleArmor()->hitpoints<<" icon=1 audio_active=1\n";
    auto* gun=world.soldierInventory()->selectedItem();bf::demand(gun,"Native supply has no primary weapon");
    auto full=gun->firearms().totalAmmo();
    auto consumeReserve=[&]{bf::JeepLiveInput fire;fire.fire=true;
        for(unsigned sample=0;sample<3&&gun->firearms().totalAmmo()==full;++sample){pin(inland);tick(fire);}
        for(unsigned n=0;n<30;++n){pin(inland);tick();}
        // Original multi-magazine resupply replaces reserves; it does not
        // top up the active partially spent Thompson magazine.
        bf::JeepLiveInput reload;reload.reload=true;for(unsigned n=0;n<3;++n){pin(inland);tick(reload);}
        for(unsigned n=0;n<unsigned(30*gun->firearms().definition().reloadTime)+10;++n){pin(inland);tick();}
        bf::demand(gun->firearms().totalAmmo()<full&&gun->firearms().reloadRemaining()<=0,"Native supply fixture did not consume reserve ammo");
    };
    consumeReserve();
    for(unsigned n=0;n<90;++n){pin(ammo->world.columns[3].xyz);tick();}
    bf::demand(world.supplyHud().ammo&&gun->firearms().totalAmmo()==full,"Native ammo box refill/icon missing");
    [r snapshot:[prefix stringByAppendingString:@"-ammo.png"] width:1280 height:900];
    std::cout<<"PASS native_ammunition total="<<full<<" icon=1 audio_active=1\n";
    // Verify the same presentation consumer sees a real ship-attached depot.
    bool found=false;
    for(size_t model=0;model<r->vehicleModels.vehicles.size()&&!found;++model){const auto& vehicle=r->vehicleModels.vehicles[model];
        if(vehicle.name!="hatsuzuki")continue;
        for(size_t node=0;node<vehicle.nodes.size();++node)if(const auto& supply=vehicle.nodes[node].supply;supply&&supply->workOnSoldiers&&!supply->ammunition.empty()){
            consumeReserve();
            for(unsigned n=0;n<90;++n){pin(world.modelWorld(model,node).columns[3].xyz);tick();}
            bf::demand(world.supplyHud().ammo&&gun->firearms().totalAmmo()==full,"Native ship supply failed");
            [r snapshot:[prefix stringByAppendingString:@"-ship-ammo.png"] width:1280 height:900];found=true;break;}}
    bf::demand(found&&r->vehicleAudio->renderedFrames()>0,"Ship supply or native audio callback absent");
    std::cout<<"PASS native soldier feedback: actual weapon poses audible, cabinet/box/ship grants and original HUD assets, native audio frames="<<r->vehicleAudio->renderedFrames()<<'\n';
}
