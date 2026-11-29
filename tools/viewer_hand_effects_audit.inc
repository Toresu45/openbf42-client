// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual presentation callbacks in one uninterrupted world:
// soldier muzzle/terrain impact first, then a mounted weapon's timed explosion.
static void auditHandEffects(Renderer* renderer,NSString* prefix) {
    renderer->kitInteraction.selectedKit=3;
    [renderer togglePhysicsPreview];
    bf::demand(renderer->previewProblem.empty()&&renderer->physicsPreview&&renderer->jeepWorld,"Hand effects fixture failed to initialize");
    renderer->vehicleAudio.reset();
    auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;
    // Move the audit participant without replacing the life that owns its kit.
    auto relocate=[&](bf::V3 position){
        auto& frame=const_cast<bf::RootSoldierFrame&>(soldier.state());
        frame.physics.position=position;frame.physics.velocity={0,0,0};frame.physics.acceleration={0,0,0};
        frame.object.setPhysicsPosition(position);
    };
    bf::V3 origin={renderer->extent*.65f,0,renderer->extent*.59f};
    origin.y=renderer->terrain.facetedCollisionSurfaceAt(origin.x,origin.z).height+1;
    bf::demand(renderer->scene.canOccupy(origin,.35f,1.8f),"Effects fixture inland point is obstructed");
    relocate(origin);
    auto tick=[&](bf::JeepLiveInput input={}) {
        world.update(1.0/30,soldier,[&](bool){return input;});[renderer updateSoldierModels];
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[renderer finishSoldierModelFrame];
        bf::demand(renderer->particleProblem.empty()&&renderer->particles,
            ("Particle system stopped after weapon input: "+renderer->particleProblem).c_str());
        renderer->particles->sprites(renderer->snapshotCamera.value_or(world.playerCamera(soldier)));
        bf::demand(soldier.stoppedReason().empty()&&!soldier.dead(),"Effects fixture soldier stopped or died");
    };
    auto capture=[&](NSString* name) {
        [renderer updateSpawnMenu:1];
        auto path=[prefix stringByAppendingFormat:@"-%@.png",name];
        auto without=[prefix stringByAppendingFormat:@"-%@-no-particles.png",name];
        [renderer snapshot:path width:1280 height:900];
        auto saved=std::move(renderer->particles);
        [renderer snapshot:without width:1280 height:900];
        renderer->particles=std::move(saved);
        auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path]];
        auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:without]];
        bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Invalid effect comparison images");
        size_t changed=0;
        for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
            auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;
            changed+=p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2];
        }
        std::cout<<"effect="<<name.UTF8String<<" particles="<<renderer->particles->activeParticles()<<" rendered_pixels="<<changed<<'\n';
        bf::demand(changed>100,"Weapon effects did not reach the native renderer");
    };
    for(unsigned n=0;n<90;++n)tick();
    auto present=world.weaponEvent;std::optional<bf::V3> impact,burst;size_t handMuzzles=0,mountedMuzzles=0;
    world.weaponEvent=[&](const bf::VehicleWeaponEvent& event){
        using Kind=bf::VehicleWeaponEvent::Kind;
        if(event.kind==Kind::Muzzle){
            const auto expected=world.driving()?bf::WeaponEffectParent::Kind::Vehicle:bf::WeaponEffectParent::Kind::Soldier;
            bf::demand(event.emitterParent.kind==expected,"Muzzle lost its physical ancestor");
            if(world.driving())bf::demand(event.emitterParent.model==world.drivenModel(),"Mounted muzzle has the wrong vehicle ancestor");
            (world.driving()?mountedMuzzles:handMuzzles)++;
        }
        if(event.kind==Kind::Impact)impact=event.world.columns[3].xyz;
        if(event.kind==Kind::EndEffect)burst=event.world.columns[3].xyz;
        present(event);
    };
    bf::JeepLiveInput input;input.soldier.mouseY=18;tick(input);
    input={};input.fire=true;tick(input);
    capture(@"hand-muzzle");
    {
        const auto before=renderer->particles->meshes();
        auto flash=std::find_if(before.begin(),before.end(),[](const auto& m){return m.firstPersonFov>0;});
        bf::demand(flash!=before.end(),"Local hand fixture lacks its original muzzle mesh");
        auto& object=const_cast<bf::ObjectNode&>(soldier.state().object);
        const auto origin=object.worldPosition();const auto frames=soldier.frames();const auto visualFrames=soldier.visualFrames();
        object.setPhysicsPosition(origin+bf::V3{4,0,0});
        [renderer snapshot:[prefix stringByAppendingString:@"-hand-muzzle-parent-moved.png"] width:1280 height:900];
        const auto after=renderer->particles->meshes();
        auto moved=std::find_if(after.begin(),after.end(),[](const auto& m){return m.firstPersonFov>0;});
        bf::demand(moved!=after.end()&&simd_distance(moved->world.columns[3].xyz-flash->world.columns[3].xyz,bf::V3{4,0,0})<.0001f,
            "Local muzzle retained a previous parent pose between updates");
        bf::demand(soldier.frames()==frames&&soldier.visualFrames()==visualFrames,"Local muzzle pose refresh advanced gameplay or animation");
        object.setPhysicsPosition(origin);
        std::cout<<"PASS local native muzzle follows current parent between normal updates without advancing clocks\n";
    }
    for(unsigned n=0;n<20&&!impact;++n)tick();
    bf::demand(handMuzzles&&impact&&world.projectileImpacts(),"Hand muzzle or actual terrain hit missing");
    renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(*impact+bf::V3{2,1,-3},*impact));
    for(unsigned n=0;n<3;++n)tick();
    capture(@"hand-impact");
    renderer->snapshotCamera.reset();
    auto model=std::find_if(renderer->vehicleModels.vehicles.begin(),renderer->vehicleModels.vehicles.end(),[](const auto& m){return m.name=="aa_allies";});
    bf::demand(model!=renderer->vehicleModels.vehicles.end(),"Missing mounted explosion fixture");
    const size_t index=size_t(model-renderer->vehicleModels.vehicles.begin());auto& body=world.dynamics(index);
    const auto entry=bf::vehicleEntryPoint(body.graph,0);bf::demand(bool(entry),"Missing mounted fixture entry");
    relocate(world.modelWorld(index,*entry).columns[3].xyz);input={};input.use=true;tick(input);
    bf::demand(world.drivenModel()==index,"Mounted fixture failed entry");
    const auto barrel=body.graph.model.find("aa_allies_gunbarrel");
    for(unsigned n=0;n<90&&world.modelWorld(index,barrel).columns[2].y<.9f;++n){input={};input.soldier.mouseY=-1;tick(input);}
    tick();const auto before=world.vehicleExplosions();burst.reset();
    input={};input.fire=true;tick(input);
    for(unsigned n=0;n<60&&world.vehicleExplosions()==before;++n)tick();
    bf::demand(mountedMuzzles&&burst&&world.vehicleExplosions()==before+1,"Mounted timed explosion missing after soldier fire");
    renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(*burst+bf::V3{20,5,-40},*burst));
    for(unsigned n=0;n<10;++n)tick();
    capture(@"mounted-explosion");
    world.weaponEvent=present;
    std::cout<<"PASS continuous viewer particle lifecycle: hand_muzzles="<<handMuzzles<<" impacts="<<world.projectileImpacts()
        <<" mounted_muzzles="<<mountedMuzzles<<" timed_explosions="<<world.vehicleExplosions()-before<<'\n';
}
