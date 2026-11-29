// SPDX-License-Identifier: GPL-3.0-or-later
static void auditAaReload(Renderer* r,NSString* prefix) {
    r->kitInteraction.selectedKit=2;[r togglePhysicsPreview];
    bf::demand(r->physicsPreview&&r->jeepWorld&&r->previewProblem.empty(),"AA/reload native setup failed");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto pose=soldier.state().object.worldTransform();bf::V3 origin={r->extent*.65f,0,r->extent*.59f};
    origin.y=r->terrain.facetedCollisionSurfaceAt(origin.x,origin.z).height+1;
    pose.columns[3].xyz=origin;soldier.respawn(pose,{0,0,0});
    auto tick=[&](bf::JeepLiveInput input={}) {
        world.update(1.0/30,soldier,[&](bool){return input;});[r updateSoldierModels];
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];world.finishSoldierWeaponFrame(1.f/30);
        bf::demand(r->particleProblem.empty()&&r->particles&&r->previewProblem.empty(),"Native effects stopped");
        r->particles->sprites(r->snapshotCamera.value_or(world.playerCamera(soldier)));
        bf::demand(soldier.stoppedReason().empty()&&!soldier.dead(),"Native AA/reload fixture soldier stopped or died");
    };
    for(unsigned n=0;n<60;++n)tick();
    auto* item=world.soldierInventory()->selectedItem();
    bf::demand(item&&item->firearms().definition().autoReload&&item->firearms().ammo()==1,"Native launcher fixture has wrong kit");
    auto found=r->handheldModels.find(bf::canonical(item->definition().name));
    bf::demand(found!=r->handheldModels.end(),"Native launcher model missing");
    bf::JeepLiveInput aim;aim.soldier.mouseY=-20;tick(aim);
    auto original=found->second->transforms;auto shots=world.weaponShots();bf::JeepLiveInput fire;fire.fire=true;tick(fire);
    bool reload=false,moving=false;
    for(unsigned n=0;n<90;++n) {
        tick();
        reload|=soldier.upperAnimation()->name().find("StandReload")!=std::string::npos;
        for(size_t node=0;node<original.size();++node)for(unsigned axis=0;axis<4;++axis)
            moving|=simd::length(original[node].columns[axis]-found->second->transforms[node].columns[axis])>.001f;
        if(n==45){[r updateSpawnMenu:0];[r snapshot:[prefix stringByAppendingString:@"-bazooka-reload.png"] width:1280 height:900];}
    }
    bf::demand(reload&&moving&&world.weaponShots()==shots+1,"Automatic launcher reload did not animate through native callbacks");
    for(unsigned n=0;n<120;++n)tick();
    bf::demand(item->firearms().ammo()==1&&item->firearms().magazineCount()==5,"Native launcher reload did not finish once");
    // Wake places the Allied AA. The Flak variant is covered separately by
    // the unchanged authored-effect test; do not invent a Wake placement.
    for(const std::string name:{"aa_allies"}) {
        auto model=std::find_if(r->vehicleModels.vehicles.begin(),r->vehicleModels.vehicles.end(),[&](const auto& m){return m.name==name;});
        bf::demand(model!=r->vehicleModels.vehicles.end(),"Native AA fixture missing");
        const size_t index=size_t(model-r->vehicleModels.vehicles.begin());auto& body=world.dynamics(index);
        auto* armor=body.armorFor(0);bf::demand(armor&&!armor->destroyed,"Native AA fixture already destroyed");
        const auto center=body.graph.nodes.front()->object.worldPosition();
        const auto before=r->particles->activeObjects();armor->damage(armor->hitpoints+1);tick();
        bf::demand(r->particles->activeObjects()==before+4,"Real Armor destruction did not emit four AA parts");
        auto first=r->particles->meshes();for(unsigned n=0;n<5;++n)tick();auto later=r->particles->meshes();
        bool displaced=false;for(size_t n=0;n<std::min(first.size(),later.size());++n)
            displaced|=simd::length(first[n].world.columns[3].xyz-later[n].world.columns[3].xyz)>.1f;
        bf::demand(displaced,"Emitted AA parts did not reach the live physics phase");
        r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{9,5,-12},center+bf::V3{0,2,0}));
        [r snapshot:[prefix stringByAppendingFormat:@"-%s-breakup.png",name.c_str()] width:1280 height:900];r->snapshotCamera.reset();
        for(unsigned n=0;n<305;++n)tick();
        bf::demand(r->particles->activeObjects()==0,"Detached AA parts did not expire");
    }
    bf::demand(r->audioProblem.empty(),"Native AA/reload audio failed");
    std::cout<<"PASS native_aa_reload automatic_launcher_animation=1 weapon_parts=1 Wake_AA=1 real_armor_effects=1 four_parts=1 movement_and_expiry=1\n";
}
