// SPDX-License-Identifier: GPL-3.0-or-later
#include "emitted_object_world.hpp"
// Placement/observer fixture only: existing occupied-player alt-fire,
// projectile world, effect callbacks, terrain contacts and Metal draws run.
static void auditCluster134(Renderer* r,NSString* prefix){
    [r createPhysicsWorldAwaitingSpawn:NO];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),("Cluster setup failed: "+r->previewProblem).c_str());
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto tick=[&](bf::JeepLiveInput input={}){world.update(1./30,soldier,[&](bool){return input;});[r updateSoldierModels];
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        bf::demand(r->particles&&r->particleProblem.empty(),("Cluster particle update failed: "+r->particleProblem).c_str());
        (void)r->particles->sprites(r->snapshotCamera.value_or(world.playerCamera(soldier)));
        bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());};
    tick();size_t model=0;for(;model<world.modelCount()&&world.modelDefinition(model).name!="a10_c";++model){}
    bf::demand(model<world.modelCount(),"Installed map has no A10 cluster variant");auto& body=world.dynamics(model);
    const auto entry=bf::vehicleEntryPoint(body.graph,0);bf::demand(entry.has_value(),"Authored A10 cluster entry missing");
    auto& frame=const_cast<bf::RootSoldierFrame&>(soldier.state());const auto location=world.modelWorld(model,*entry).columns[3].xyz;
    frame.object.setPhysicsPosition(location);frame.physics.position=location;frame.physics.velocity={0,0,0};frame.physics.acceleration={0,0,0};
    bf::JeepLiveInput input;input.use=true;tick(input);bf::demand(world.drivenModel()==model,"Actual entry selected another vehicle");
    auto raised=body.graph.nodes.front()->object.worldPosition()+bf::V3{0,120,0};auto& root=body.graph.nodes.front()->object;
    root.world=bf::placementTransform(raised,bf::V3{0,0,0});root.updatePoseFlags(0x00500020);
    body.body.linear={};body.body.linear.position=raised;body.body.angular={};body.body.sleepiness=100;
    soldier.refreshVehicleSeat();const auto before=world.weaponShots();
    auto original=world.weaponEvent;size_t ended=0,impacts=0;
    world.weaponEvent=[&](const bf::VehicleWeaponEvent& event){
        if(event.kind==bf::VehicleWeaponEvent::Kind::EndEffect&&event.effect=="e_cbu87emission")++ended;
        if(event.kind==bf::VehicleWeaponEvent::Kind::Impact&&event.attackerMaterial==853)++impacts;
        if(original)original(event);
    };
    input={};input.altFire=true;tick(input);
    bf::demand(world.weaponShots()-before==15,"Actual occupied alt-fire did not deliver one canister plus14 bomblets");
    for(unsigned n=0;n<4;++n)tick();
    const auto visuals=world.projectileVisuals();const auto shell=std::find_if(visuals.begin(),visuals.end(),[](const auto& v){return v.projectile=="cbu87dummyprj";});
    bf::demand(shell!=visuals.end(),"Visible cluster canister did not reach renderer");const auto shellPosition=shell->world.columns[3].xyz;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(shellPosition+bf::V3{4,2,-5},shellPosition));
    [r updateSpawnMenu:1];[r snapshot:[prefix stringByAppendingString:@"-canister.png"] width:1280 height:720];
    std::vector<bf::ParticleMeshVisual> bomblets;
    for(unsigned n=0;n<24;++n){tick();bomblets.clear();for(const auto& mesh:r->particles->meshes())
        if(mesh.mesh.find("bomb_cbu87/cbu87bomb_m1.sm")!=std::string::npos)bomblets.push_back(mesh);}
    bf::demand(!bomblets.empty(),"Delayed authored cluster meshes never appeared");bf::V3 center{0,0,0};
    for(const auto& mesh:bomblets)center+=mesh.world.columns[3].xyz;center/=float(bomblets.size());
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{4,2,-7},center));[r updateSpawnMenu:1];
    auto path=[prefix stringByAppendingString:@"-bomblets.png"],absent=[prefix stringByAppendingString:@"-no-particles.png"];
    [r snapshot:path width:1280 height:720];auto particles=std::move(r->particles);[r snapshot:absent width:1280 height:720];r->particles=std::move(particles);
    const auto pixels=presentationPixelDifference(path,absent,1);bf::demand(pixels>5,"Authored bomblet meshes are not visible in Metal");
    for(unsigned n=0;n<240&&impacts<14;++n)tick();world.weaponEvent=original;
    bf::demand(ended==1&&impacts==14,"Live cluster canister expiry or damaging terrain impacts incomplete");
    std::cout<<"PASS CLUSTER134 occupied_shots=15 timed_canisters="<<ended<<" damaging_impacts="<<impacts
        <<" visible_bomblets="<<bomblets.size()<<" changed_pixels="<<pixels<<'\n';
    // Build135: discarded ordinary SimpleObjects must reach their actual
    // serialized terrain contacts, independently of the damaging bomblets.
    auto debris=r->particles->emittedObjectWorld().lock();bf::demand(bool(debris),"Missing emitted-object world");
    std::vector<bf::VehicleDynamics*> casings;size_t casingContacts=0;
    for(unsigned n=0;n<180;++n){
        casings.clear();casingContacts=0;bool allTouched=true;
        for(auto* part:debris->responseBodies())if(part->graph.model.name=="cbu87shell_m1"){
            casings.push_back(part);casingContacts+=part->contactCount;allTouched&=part->contactCount>0;}
        if(casings.size()==3&&allTouched)break;tick();
    }
    bf::demand(casings.size()==3&&std::all_of(casings.begin(),casings.end(),[](auto* p){return p->contactCount>0;}),
        "Discarded cluster casing pieces never completed their actual terrain contact path");
    const auto groundPosition=casings.front()->graph.nodes.front()->object.worldPosition();
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(groundPosition+bf::V3{3,2,-4},groundPosition));[r updateSpawnMenu:1];
    auto casingPath=[prefix stringByAppendingString:@"-casing-ground.png"],casingAbsent=[prefix stringByAppendingString:@"-casing-no-particles.png"];
    [r snapshot:casingPath width:1280 height:720];particles=std::move(r->particles);[r snapshot:casingAbsent width:1280 height:720];r->particles=std::move(particles);
    const auto casingPixels=presentationPixelDifference(casingPath,casingAbsent,1);
    bf::demand(casingPixels>5,"Ground-contact casing is not visible in Metal");
    std::cout<<"PASS CASING135 live_pieces="<<casings.size()<<" terrain_contacts="<<casingContacts<<" changed_pixels="<<casingPixels<<'\n';
}
