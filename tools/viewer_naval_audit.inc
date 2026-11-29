// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual renderer/effect/audio consumers, without running retail.
static void auditNaval(Renderer* renderer,NSString* prefix) {
    auto tick=[&](bf::JeepLiveInput input={}) {
        auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;
        world.update(1.0/30,soldier,[&](bool){return input;});
        [renderer updateSoldierModels];
        renderer->particles->sprites(renderer->snapshotCamera.value_or(world.playerCamera(soldier)));
        if(renderer->vehicleAudio)renderer->vehicleAudio->update(1.f/30,world,world.playerCamera(soldier));
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[renderer finishSoldierModelFrame];
        bf::demand(renderer->particleProblem.empty()&&renderer->particles&&renderer->audioProblem.empty()&&renderer->vehicleAudio,
            "Naval native particle/audio consumer stopped");
        bf::demand(soldier.stoppedReason().empty()&&!soldier.dead(),"Naval native observer died or stopped");
    };
    auto enter=[&](const std::string& name){
        [renderer visitVehicle:name];renderer->focused=true;renderer->mouseCaptured=true;
        bf::demand(renderer->previewProblem.empty()&&renderer->jeepWorld&&renderer->physicsPreview,"Naval setup failed");
        auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;
        auto found=std::find_if(renderer->vehicleModels.vehicles.begin(),renderer->vehicleModels.vehicles.end(),[&](const auto& m){return m.name==name;});
        bf::demand(found!=renderer->vehicleModels.vehicles.end(),"Missing naval audit vehicle");
        size_t model=size_t(found-renderer->vehicleModels.vehicles.begin());
        auto entry=bf::vehicleEntryPoint(world.dynamics(model).graph,0);bf::demand(bool(entry),"Naval entry absent");
        soldier.respawn(world.modelWorld(model,*entry),{0,0,0});bf::JeepLiveInput use;use.use=true;tick(use);
        bf::demand(world.drivenModel()==model,"Naval root entry failed");return model;
    };
    // Find the authored owner and input binding rather than assuming a seat.
    auto fireProjectile=[&](size_t model,const std::string& target){
        auto& world=*renderer->jeepWorld;auto& body=world.dynamics(model);std::optional<size_t> node;
        for(size_t n=0;n<body.graph.model.nodes.size();++n){auto w=renderer->weaponCatalog.weapons.find(body.graph.model.nodes[n].name);
            if(w!=renderer->weaponCatalog.weapons.end()&&w->second.projectile==target){node=n;break;}}
        bf::demand(bool(node),"Naval mounted weapon was not admitted");
        const auto owner=body.graph.modelIndex.controlOwner(*node);bf::demand(bool(owner),"Naval weapon has no control owner");
        const auto positions=bf::vehiclePositions(body.graph);auto position=std::find_if(positions.begin(),positions.end(),[&](const auto& p){return p.owner==*owner;});
        bf::demand(position!=positions.end(),"Naval weapon seat missing");
        if(world.occupiedControlNode()!=owner){bf::JeepLiveInput seat;seat.seat=position->id;tick(seat);}
        bf::demand(world.occupiedControlNode()==owner,"Naval weapon seat selection failed");
        const auto& definition=renderer->weaponCatalog.weapons.at(body.graph.model.nodes[*node].name);
        const auto prior=world.weaponShots();const auto dummies=world.weaponDummyVisuals().size();
        auto present=world.weaponEvent;world.weaponEvent=[&](const bf::VehicleWeaponEvent& event){
            if(int(event.kind)>=int(bf::VehicleWeaponEvent::Kind::ProjectileStart))std::cout<<"NAVAL_EVENT target="<<target<<" kind="<<int(event.kind)<<" owner="<<event.owner<<" effect="<<event.effect
                <<" position="<<event.world.columns[3].x<<'/'<<event.world.columns[3].y<<'/'<<event.world.columns[3].z<<" material="<<event.targetMaterial<<'\n';
            if(present)present(event);
        };
        bf::JeepLiveInput input;input.fire=definition.input=="c_pifire";input.altFire=definition.input=="c_pialtfire";
        for(unsigned i=0;i<30&&world.weaponShots()==prior;++i)tick(input);
        world.weaponEvent=present;
        bf::demand(world.weaponShots()>prior,"Native naval input did not launch projectile");
        bf::demand(world.weaponDummyVisuals().size()<dummies,"Fired naval dummy remained visible");
        const auto visuals=world.projectileVisuals();bf::demand(std::any_of(visuals.begin(),visuals.end(),[&](const auto& p){return p.projectile==target;}),"Naval projectile missing from live visual getter");
        std::cout<<"PASS native_naval_launch projectile="<<target<<" seat="<<position->id<<" dummy_hidden=1\n";
    };
    const auto ship=enter("hatsuzuki");
    fireProjectile(ship,"depthcharge");
    const auto charge=renderer->jeepWorld->projectileVisuals().front().world.columns[3].xyz;
    renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(charge+bf::V3{6,3,-7},charge));
    [renderer snapshot:[prefix stringByAppendingString:@"-depthcharge.png"] width:1280 height:900];
    bf::demand(!renderer->attachedParticleOwners.empty(),"Authored attached ship effects were not bound");
    bf::JeepLiveInput throttle;throttle.landSea.throttle=1;
    for(unsigned i=0;i<180;++i)tick(throttle);
    auto center=renderer->jeepWorld->modelWorld(ship,0).columns[3].xyz;
    renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{90,55,-90},center));
    bf::demand(!renderer->particles->meshes().empty(),"Moving ship emitted no original water meshes");
    auto with=[prefix stringByAppendingString:@"-wake.png"],without=[prefix stringByAppendingString:@"-wake-disabled.png"];
    [renderer snapshot:with width:1280 height:900];
    auto retained=std::move(renderer->particles);[renderer snapshot:without width:1280 height:900];renderer->particles=std::move(retained);
    auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:with]],b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:without]];
    bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Invalid naval wake captures");size_t changed=0;
    for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;changed+=p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2];}
    bf::demand(changed>100,"Ship water meshes did not reach the native renderer");
    std::cout<<"PASS native_ship_wake meshes="<<renderer->particles->meshes().size()<<" changed_pixels="<<changed<<" attached_owners="<<renderer->attachedParticleOwners.size()<<'\n';
    // Explicit audit placement only: launch above clear water, retaining every
    // authored force, weapon and visual property. No asset is modified.
    auto plane=std::find_if(renderer->vehicleModels.vehicles.begin(),renderer->vehicleModels.vehicles.end(),[](const auto& m){return m.name=="sbd-t";});
    bf::demand(plane!=renderer->vehicleModels.vehicles.end(),"SBD-T absent");const auto original=plane->world;
    plane->world.columns[3].xyz={1024,renderer->terrain.waterLevel+50,1024};renderer->snapshotCamera.reset();
    const auto aircraft=enter("sbd-t");fireProjectile(aircraft,"aircrafttorpedo");tick();
    bf::demand(!renderer->jeepWorld->projectileEngineSounds().empty(),"Torpedo engine did not reach native audio producer");
    auto projectile=renderer->jeepWorld->projectileVisuals().front().world.columns[3].xyz;
    renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(projectile+bf::V3{6,2,-7},projectile));
    [renderer snapshot:[prefix stringByAppendingString:@"-torpedo.png"] width:1280 height:900];
    [renderer resetVehicleAudio];bf::demand(renderer->audioProblem.empty(),"Naval audio teardown failed");plane->world=original;
    std::cout<<"PASS native naval presentation/audio callbacks and reset; aircraft fixture placement is explicit, not a retail recording\n";
}
