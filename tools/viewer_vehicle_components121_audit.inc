// SPDX-License-Identifier: GPL-3.0-or-later
// Actual authored vehicles, shared live frames, real Use and numbered station
// selection. Only human relocation and observation cameras are fixtures.
static void auditVehicleComponents121(Renderer* r,NSString* prefix){
    bf::demand(r->jeepWorld&&r->physicsPreview,"Vehicle component audit requires joined world");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    const auto wanted=bf::canonical(std::getenv("OPENBF42_AUDIT_VEHICLE_COMPONENTS"));
    auto step=[&](bf::JeepLiveInput input={}){
        world.step(soldier,input);soldier.visualUpdate(1.f/30);
        [r updateSoldierModels];[r updateRetainedSoldiers:1.f/30];[r updateConquestFlags:1.f/30];
        if(r->wakeRoster){r->wakeRoster->updateDisplayFrame(1.f/30);[r updateWakeRosterVisuals];}
        [r updateSpawnMenu:1.f/30];world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        for(auto& draw:r->retainedSoldierDraws)draw->soldier->finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
        if(r->wakeRoster)r->wakeRoster->finishDisplayFrame(1.f/30);
        bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());
    };
    [r updateSpawnMenu:0];r->spawnMenu.activate(false);
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!=wanted)++model;
    bf::demand(model<world.modelCount(),"Actual requested vehicle missing");
    const auto wantedTeam=world.modelDefinition(model).team;
    if(wantedTeam&&wantedTeam!=unsigned(world.playerState().team)){
        bf::demand(world.changeTeam(soldier,int(wantedTeam)),"Actual vehicle team change failed");
        const auto groups=world.spawnMenuGroups();const auto group=std::find_if(groups.begin(),groups.end(),[&](const auto& g){return g.active&&g.team==int(wantedTeam);});
        bf::demand(group!=groups.end()&&world.chooseSpawnGroup(group->id),"Requested vehicle team lacks a spawn");
        for(unsigned frames=0;!world.playerState().alive&&frames<900;++frames)step();
        bf::demand(world.playerState().alive,"Requested vehicle team did not redeploy");
        r->spawnMenu.activate(false);
    }
    auto& body=world.dynamics(model);auto& graph=body.graph;
    for(unsigned n=0;n<180;++n)step();
    auto capture=[&](const char* name){if(!prefix)return;const auto frames=world.frames();
        [r snapshot:[prefix stringByAppendingFormat:@"-%s.png",name] width:1920 height:1080];
        bf::demand(frames==world.frames()&&r->previewProblem.empty(),"Vehicle capture changed or stopped simulation");};
    auto exterior=[&]{const auto root=graph.nodes.front()->object.worldTransform();
        const float radius=graph.nodes.front()->object.boundingRadius(graph.context);
        const auto eye=bf::originalTransformPoint(root,{-1.5f*radius,.15f*radius,1.7f*radius});
        r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(eye,root.columns[3].xyz));};
    exterior();capture("exterior");r->snapshotCamera.reset();
    for(size_t n=0;n<graph.model.nodes.size();++n)if(graph.model.nodes[n].type=="spring"){
        auto& object=graph.nodes[n]->object;float low=INFINITY;
        if(const auto* vertices=graph.vertices(n))for(const auto& p:vertices->vertices){const auto at=bf::originalTransformPoint(object.worldTransform(),p.position);
            low=std::min(low,at.y-r->terrain.facetedCollisionSurfaceAt(at.x,at.z).height);}
        std::cout<<"LIVE_GEAR "<<graph.model.nodes[n].name<<" ground_clearance="<<low<<'\n';
    }
    const auto entry=bf::vehicleEntryPoint(graph,0);bf::demand(bool(entry),"Actual vehicle has no driver entry");
    soldier.state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());bf::JeepLiveInput input;input.use=true;step(input);
    bf::demand(world.drivenModel()==model,"Use selected another vehicle");
    const int position=std::getenv("OPENBF42_AUDIT_VEHICLE_POSITION")?std::stoi(std::getenv("OPENBF42_AUDIT_VEHICLE_POSITION")):1;
    auto positions=bf::vehiclePositions(graph);auto gunner=std::find_if(positions.begin(),positions.end(),[&](const auto& p){return p.id==position;});
    bf::demand(gunner!=positions.end(),"Actual vehicle lacks requested station");input={};input.seat=gunner->id+1;step(input);
    bf::demand(world.occupiedControlNode()==gunner->owner,"Numbered gunner selection failed");
    std::vector<std::pair<size_t,bf::M4>> previous;
    for(size_t n=0;n<graph.model.nodes.size();++n)if(graph.model.nodes[n].type=="rotationalbundle"&&graph.modelIndex.controlOwner(n)==gunner->owner)
        previous.push_back({n,graph.nodes[n]->object.relativeTransform()});
    bf::demand(!previous.empty(),"Gunner lacks authored rotating components");
    input={};input.landSea.lookX=.5f;input.landSea.lookY=.25f;input.soldier.mouseX=.5f;input.soldier.mouseY=.25f;
    for(unsigned n=0;n<12;++n)step(input);
    bool changed=false;for(const auto& [n,before]:previous)for(unsigned c=0;c<3;++c)changed|=simd::any(before.columns[c]!=graph.nodes[n]->object.relativeTransform().columns[c]);
    bf::demand(changed,"Gunner input did not update authored turret pose");capture("gunner");exterior();capture("aimed-exterior");r->snapshotCamera.reset();
    bool attributed=false;auto& projectiles=world.weaponProjectiles();auto saved=projectiles.aiFired;
    projectiles.aiFired=[&](const auto& projectile){
        if(saved)saved(projectile);
        if(projectile.firingPlayer==world.playerState().id){
            bf::demand(projectile.damageTemplate==graph.model.nodes.front().authoredName,"Mounted projectile lost original-case root damage attribution");attributed=true;
        }
    };
    const auto shots=world.weaponShots();input={};input.fire=true;
    try{step(input);}catch(...){projectiles.aiFired=std::move(saved);throw;}
    projectiles.aiFired=std::move(saved);
    bf::demand(world.weaponShots()>shots,"Actual gunner weapon failed fire input");
    bf::demand(attributed,"Actual gunner launch lacked the synchronous projectile event");
    std::cout<<"PASS native vehicle121 root="<<wanted<<" position="<<position<<" exterior/gear, numbered gunner, shared turret pose, actual fire\n";
}
