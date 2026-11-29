// SPDX-License-Identifier: GPL-3.0-or-later
// Original placed vehicles, normal entry/seat input and complete native frames.
// Only relocation to a real entry point and scripted player input are fixtures.
static void auditVehicle122(Renderer* r,NSString* prefix){
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    const auto name=bf::canonical(std::getenv("OPENBF42_AUDIT_VEHICLE122"));
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!=name)++model;
    bf::demand(model<world.modelCount(),"Requested actual vehicle absent");
    auto step=[&](bf::JeepLiveInput input={}){
        soldier.setFirstPersonAnimation(!soldier.dead()&&(!world.driving()||world.firstPersonVehicleCamera()));
        world.step(soldier,input);soldier.visualUpdate(1.f/30);
        [r updateSoldierModels];[r updateRetainedSoldiers:1.f/30];[r updateConquestFlags:1.f/30];
        [r updateSpawnMenu:1.f/30];world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        for(auto& draw:r->retainedSoldierDraws)draw->soldier->finishAnimationFrame();
        world.finishSoldierWeaponFrame(1.f/30);
        if(r->vehicleAudio)r->vehicleAudio->update(1.f/30,world,world.playerCamera(soldier));
        bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());
    };
    [r updateSpawnMenu:0];r->spawnMenu.activate(false);
    auto& graph=world.dynamics(model).graph;const auto positions=bf::vehiclePositions(graph);
    bf::demand(!positions.empty(),"Requested vehicle has no positions");
    const auto entry=bf::vehicleEntryPoint(graph,positions.front().owner);bf::demand(bool(entry),"Missing vehicle entry");
    for(unsigned frame=0;frame<90;++frame)step();
    soldier.state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
    bf::JeepLiveInput input;input.use=true;step(input);
    bf::demand(world.drivenModel()==model,"Actual Use selected another vehicle");
    const bool viewsOnly=std::getenv("OPENBF42_AUDIT_SEAT_VIEWS177");
    const auto defaultFov=r->vehicleViewSettings.fieldOfView;
    const auto start=world.frames();
    for(const auto& seat:positions){
        input={};input.seat=seat.id+1;step(input);step();step();
        bf::demand(world.occupiedControlNode()==seat.owner,"Actual numbered seat selection failed");
        std::cout<<"VEHICLE122 seat="<<seat.id<<" owner="<<graph.model.nodes[seat.owner].name<<std::endl;
        if(viewsOnly){
            [r snapshot:[prefix stringByAppendingFormat:@"-seat%d.png",seat.id] width:1280 height:720];
            const auto authored=world.dynamics(model).cameraStates.at(seat.camera).enclosingPcoFov.value_or(0);
            bf::demand(r->renderViewFieldOfView==(authored?authored:defaultFov),"Seat drew with the wrong field of view");
            std::cout<<"Seat draw "<<seat.id<<" fov="<<r->renderViewFieldOfView<<std::endl;
            continue;
        }
        // Look away from the entry wall before testing both firing channels.
        input={};input.soldier.mouseX=.3f;input.landSea.lookX=.3f;
        for(unsigned frame=0;frame<8;++frame)step(input);
        for(bool alternate:{false,true}){
            const auto before=world.weaponShots();input={};input.fire=!alternate;input.altFire=alternate;
            for(unsigned frame=0;frame<180&&world.playerState().alive;++frame){
                step(input);
                if(frame%30==0){[r snapshot:[prefix stringByAppendingFormat:@"-seat%d-%s.png",seat.id,alternate?"alternate":"primary"] width:1280 height:720];
                    bf::demand(r->previewProblem.empty(),r->previewProblem.c_str());}
            }
            std::cout<<"VEHICLE122 fire="<<(alternate?"alternate":"primary")<<" shots="<<world.weaponShots()-before
                <<" alive="<<world.playerState().alive<<" frame="<<world.frames()<<std::endl;
            bf::demand(world.playerState().alive,"Vehicle audit died before completing fire sequence");step();
        }
    }
    if(viewsOnly){
        input={};input.use=true;step(input);step();
        [r snapshot:[prefix stringByAppendingString:@"-on-foot.png"] width:1280 height:720];
        bf::demand(!world.driving()&&r->renderViewFieldOfView==defaultFov,"Leaving the vehicle did not restore the soldier's view");
        std::cout<<"PASS rendered "<<positions.size()<<" station views and exit for "<<name<<std::endl;return;
    }
    bf::demand(world.frames()>start+300,"Vehicle audit did not advance complete frames");
    std::cout<<"PASS vehicle122 "<<name<<" all "<<positions.size()<<" seats, primary/alternate fire, audio/particles/HUD and continued frames\n";
}
