// SPDX-License-Identifier: GPL-3.0-or-later
// Actual joined-world services. Relocation and kit choice are explicit fixtures;
// authored components, selection, rendering and projectile flight remain live.
static void auditVisualComponents120(Renderer* r,NSString* prefix){
    bf::demand(r->jeepWorld&&r->physicsPreview,"Visual audit requires joined native Conquest");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto step=[&](bf::JeepLiveInput input={}){
        soldier.setFirstPersonAnimation(!soldier.dead()&&(!world.driving()||world.firstPersonVehicleCamera()));
        world.step(soldier,input);soldier.visualUpdate(1.f/30);
        [r updateSoldierModels];[r updateRetainedSoldiers:1.f/30];[r updateConquestFlags:1.f/30];
        if(r->wakeRoster){r->wakeRoster->updateDisplayFrame(1.f/30);[r updateWakeRosterVisuals];}
        [r updateSpawnMenu:1.f/30];world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        for(auto& draw:r->retainedSoldierDraws)draw->soldier->finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
        if(r->wakeRoster)r->wakeRoster->finishDisplayFrame(1.f/30);
        bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());
    };
    for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==world.playerState().team&&world.chooseSpawnGroup(group.id))break;
    for(unsigned n=0;n<900&&!world.playerState().alive;++n)step();
    bf::demand(world.playerState().alive&&!world.driving(),"Visual audit failed living on-foot deployment");
    [r updateSpawnMenu:0];r->spawnMenu.activate(false);
    auto capture=[&](const char* label){if(!prefix)return;const auto tick=world.frames();
        [r snapshot:[prefix stringByAppendingFormat:@"-%s.png",label] width:1920 height:1080];
        bf::demand(world.frames()==tick&&r->previewProblem.empty(),"Visual capture advanced or stopped world");};
    if(const char* requested=std::getenv("OPENBF42_AUDIT_COCKPIT")){
        const auto name=bf::canonical(requested);size_t vehicle=0;
        while(vehicle<world.modelCount()&&world.modelDefinition(vehicle).name!=name)++vehicle;
        bf::demand(vehicle<world.modelCount(),"Requested cockpit vehicle not spawned");auto& graph=world.dynamics(vehicle).graph;
        std::optional<size_t> owner;size_t meshCount=0;
        for(size_t n=0;n<graph.model.nodes.size();++n)if(!graph.model.nodes[n].seatedMesh.empty()){
            const auto& node=graph.model.nodes[n];owner=graph.modelIndex.controlOwner(n);
            bf::demand(r->vehicleBatches.count(node.seatedMesh)&&!r->vehicleBatches.at(node.seatedMesh).empty(),"Authored cockpit missing native draw batches");++meshCount;
        }
        bf::demand(owner&&meshCount,"Requested vehicle has no authored loaded cockpit");const auto entry=bf::vehicleEntryPoint(graph,*owner);
        bf::demand(bool(entry),"Requested cockpit owner lacks original entry point");soldier.state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
        bf::JeepLiveInput input;input.use=true;step(input);for(unsigned n=0;n<3;++n)step();
        bf::demand(world.drivenModel()==vehicle&&world.occupiedControlNode()==owner&&world.firstPersonVehicleCamera()&&!world.usesOutsideHud(),"Original Use did not select requested inside cockpit");
        capture("cockpit");std::cout<<"PASS native actual "<<name<<" cockpit entry, PCO selection and authored mesh batches="<<meshCount<<'\n';
        for(unsigned n=0;n<35;++n)step(); // Original server toggle interval is one second.
        input={};input.use=true;step(input);bf::demand(!world.driving(),"Cockpit audit failed normal exit");
    }
    const char* selected=std::getenv("OPENBF42_AUDIT_HANDHELD");const std::string wanted=selected?bf::canonical(selected):"smaw";
    std::string kitName;int slot=-1;
    for(const auto& [number,slotKit]:r->kitProfile.teams.at(world.playerState().team)){
        (void)number;const auto& kit=r->soldierInventoryCatalog.kits.at(bf::canonical(slotKit.objectTemplate));
        for(const auto& [index,item]:kit.items)if(bf::canonical(item)==wanted){kitName=kit.name;slot=index;}
    }
    bf::demand(slot>=1&&!kitName.empty(),"Current faction has no authored kit with requested launcher");
    // Stay near the authored entry, on a clear terrain point outside the hull.
    auto at=soldier.state().object.worldPosition();bool placed=false;
    for(float radius:{20.f,40.f,80.f}){if(placed)break;for(bf::V3 delta:{bf::V3{radius,0,0},bf::V3{-radius,0,0},bf::V3{0,0,radius},bf::V3{0,0,-radius}}){
        auto candidate=at+delta;candidate.y=r->terrain.facetedCollisionSurfaceAt(candidate.x,candidate.z).height+1;
        if(candidate.y<=r->terrain.waterLevel+1||!r->scene.canOccupy(candidate,.35f,1.8f))continue;
        auto& frame=const_cast<bf::RootSoldierFrame&>(soldier.state());frame.physics.position=candidate;frame.physics.velocity={0,0,0};frame.physics.acceleration={0,0,0};frame.object.setPhysicsPosition(candidate);placed=true;break;
    }}
    bf::demand(placed,"No clear native launcher observation point near authored entry");world.chooseSoldierKit(kitName);
    for(unsigned n=0;n<90;++n)step();bf::JeepLiveInput input;input.seat=slot;step(input);for(unsigned n=0;n<90;++n)step();
    auto* inventory=world.soldierInventory();bf::demand(inventory&&bf::canonical(inventory->itemName())==wanted&&inventory->selectedItem()->enabled(),"Original numbered item selection failed launcher equip");
    const auto held=r->handheldModels.find(wanted);bf::demand(held!=r->handheldModels.end()&&!held->second->geometry.empty(),"Equipped launcher model not available");
    capture("launcher-held");const auto shots=world.weaponShots();input={};input.fire=true;step(input);
    bf::demand(world.weaponShots()==shots+1,"Actual equipped launcher failed original fire input");
    const auto projectileName=inventory->selectedItem()->firearms().definition().projectile;const auto visuals=world.projectileVisuals();
    const auto visual=std::find_if(visuals.begin(),visuals.end(),[&](const auto& v){return v.projectile==projectileName;});
    bf::demand(visual!=visuals.end(),"Fired launcher projectile lacks live visual instance");const auto& projectile=r->weaponCatalog.projectiles.at(projectileName);
    bf::demand(!projectile.invisible&&std::any_of(projectile.model.nodes.begin(),projectile.model.nodes.end(),[&](const auto& node){return !node.mesh.empty()&&r->vehicleBatches.count(node.mesh);}),"Authored flying projectile geometry missing native batches");
    const auto prior=r->snapshotCamera;const auto target=visual->world.columns[3].xyz;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(target+bf::V3{2,.7f,-2},target));capture("launcher-projectile");r->snapshotCamera=prior;
    std::cout<<"PASS native actual "<<wanted<<" authored kit/numbered equip, held model, Fire and visible projectile "<<projectileName<<'\n';
}
