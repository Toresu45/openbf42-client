// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/vehicle_registered_weapons.hpp"
// Controlled observer/placement fixture; actual occupied weapon input,
// projectile collision and shared effect callbacks remain connected.
static void auditProjectileEffects122(Renderer* r,const std::string& vehicle,const std::string& weapon,NSString* prefix){
    [r createPhysicsWorldAwaitingSpawn:NO];bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),("Projectile effects setup failed: "+r->previewProblem).c_str());
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;world.update(1./30,soldier,[](bool){return bf::JeepLiveInput{};});world.finishCameraFrame(1.f/30);size_t model=0;
    for(;model<world.modelCount()&&world.modelDefinition(model).name!=vehicle;++model){}
    if(model==world.modelCount()){for(size_t i=0;i<world.modelCount();++i)std::cout<<"AVAILABLE_VEHICLE "<<world.modelDefinition(i).name<<'\n';}
    bf::demand(model<world.modelCount(),"Requested authored vehicle missing");auto& body=world.dynamics(model);
    auto positions=bf::vehiclePositions(body.graph);std::optional<bf::VehiclePosition> selected;
    for(const auto& position:positions)bf::forEachMountedWeapon(body.graph,position.owner,[&](size_t node,const auto&){if(body.graph.model.nodes[node].name==weapon)selected=position;});
    bf::demand(selected.has_value(),"Requested weapon has no authored occupied position");
    auto tick=[&](bf::JeepLiveInput input={}){world.update(1./30,soldier,[&](bool){return input;});[r updateSoldierModels];world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        bf::demand(r->particles&&r->particleProblem.empty(),("Projectile particles stopped: "+r->particleProblem).c_str());
        r->particles->sprites(r->snapshotCamera.value_or(world.playerCamera(soldier)));bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());};
    for(unsigned n=0;n<60;++n)tick();
    auto entry=bf::vehicleEntryPoint(body.graph,selected->owner);bf::demand(entry.has_value(),"Selected station lacks entrypoint");
    auto& frame=const_cast<bf::RootSoldierFrame&>(soldier.state());auto location=world.modelWorld(model,*entry).columns[3].xyz;
    frame.object.setPhysicsPosition(location);frame.physics.position=location;frame.physics.velocity={0,0,0};frame.physics.acceleration={0,0,0};
    bf::JeepLiveInput input;input.use=true;tick(input);bf::demand(world.drivenModel()==model,"Actual entry selected another vehicle");
    if(world.occupiedControlNode()!=selected->owner){input={};input.seat=selected->id;tick(input);}
    bf::demand(world.occupiedControlNode()==selected->owner,"Actual seat controls did not select the weapon station");
    // Raise the complete physical vehicle for a clear projectile observation.
    // This fixture does not modify authored weapon/particle/flight values.
    auto raised=body.graph.nodes.front()->object.worldPosition()+bf::V3{0,60,0};auto& root=body.graph.nodes.front()->object;
    root.world=bf::placementTransform(raised,bf::V3{0,30,0});root.updatePoseFlags(0x00500020);body.body.linear.position=raised;body.body.linear.velocity={0,0,0};
    auto original=world.weaponEvent;size_t starts=0,impacts=0;std::optional<bf::V3> impact;std::set<std::string> startNames;
    world.weaponEvent=[&](const bf::VehicleWeaponEvent& event){if(event.kind==bf::VehicleWeaponEvent::Kind::ProjectileStart&&!event.effect.empty()){++starts;startNames.insert(event.effect);}
        if(event.kind==bf::VehicleWeaponEvent::Kind::Impact){++impacts;impact=event.world.columns[3].xyz;}original(event);};
    input={};const auto& fireInput=r->weaponCatalog.weapons.at(weapon).input;bf::demand(fireInput=="c_pifire"||fireInput=="c_pialtfire","Fixture requires a primary or alternate authored fire input");
    input.fire=fireInput=="c_pifire";input.altFire=fireInput=="c_pialtfire";const auto before=world.weaponShots();tick(input);bf::demand(world.weaponShots()>before,"Occupied weapon input did not fire");
    auto capture=[&](const char* suffix){[r updateSpawnMenu:1];auto path=[prefix stringByAppendingFormat:@"-%s.png",suffix];auto absent=[prefix stringByAppendingFormat:@"-%s-no-particles.png",suffix];
        [r snapshot:path width:1280 height:720];auto particles=std::move(r->particles);[r snapshot:absent width:1280 height:720];r->particles=std::move(particles);
        auto pixels=presentationPixelDifference(path,absent,1);std::cout<<"PROJECTILE_GPU "<<suffix<<" particles="<<r->particles->activeParticles()<<" pixels="<<pixels<<'\n';bf::demand(pixels>30,"Projectile effect is not visible in Metal");};
    for(unsigned n=0;n<5;++n)tick();auto visuals=world.projectileVisuals();bf::demand(!visuals.empty(),"Projectile expired before trail observation");auto p=visuals.front().world.columns[3].xyz;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(p+bf::V3{12,8,-25},p-bf::V3{0,0,10}));capture("trail");
    for(unsigned n=0;n<600&&!impact;++n)tick();bf::demand(impact.has_value(),"Actual projectile did not collide during effect fixture");
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(*impact+bf::V3{20,8,-25},*impact+bf::V3{0,3,0}));for(unsigned n=0;n<3;++n)tick();capture("impact");
    world.weaponEvent=original;std::cout<<"PASS actual "<<vehicle<<" weapon="<<weapon<<" start_events="<<starts<<" impacts="<<impacts<<" effects=";for(const auto& name:startNames)std::cout<<name<<',';std::cout<<'\n';
}
