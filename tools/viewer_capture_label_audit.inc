// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit aerial relocation/hold fixture; original entry, control-point
// timing, capture callback, message layout and renderer execute unchanged.
static void auditAerialCaptureLabel(Renderer* r,NSString* prefix){
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    bf::demand(world.playerState().alive&&!world.driving(),"Capture audit requires deployed on-foot human");
    auto plane=std::find_if(world.planes.begin(),world.planes.end(),[&](const auto& p){
        return int(world.modelDefinition(p->modelIndex).team)==world.playerState().team&&bool(bf::vehicleEntryPoint(p->physics.graph,0));
    });
    bf::demand(plane!=world.planes.end(),"Capture audit has no friendly authored aircraft");
    const auto model=(*plane)->modelIndex;auto& body=world.dynamics(model);auto& root=*body.graph.nodes.front();
    auto entry=bf::vehicleEntryPoint(body.graph,0);
    soldier.state().object.setPhysicsPosition(body.graph.nodes[*entry]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;world.step(soldier,use);world.finishCameraFrame(1.f/30);
    soldier.finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
    bf::demand(world.drivenModel()==model,"Capture audit could not enter friendly plane");
    const auto* game=world.conquestState();size_t flag=0;
    while(flag<game->catalog().points.size()){
        const auto& p=game->catalog().points[flag];
        if(!p.unableToChangeTeam&&!r->lexicon.find(p.label)&&game->points()[flag].team!=world.playerState().team&&
            p.position.y>r->terrain.facetedCollisionSurfaceAt(p.position.x,p.position.z).height+10)break;
        ++flag;
    }
    bf::demand(flag<game->catalog().points.size(),"Capture audit has no aerial literal-label objective");
    const auto& point=game->catalog().points[flag];r->conquestMessages.clear();r->spawnMenu.activate(false);
    auto tick=[&]{
        root.object.setPhysicsPosition(point.position);body.body.linear.position=point.position;
        body.body.linear.velocity={0,0,0};body.body.angular.velocity={0,0,0};
        world.step(soldier,{});soldier.visualUpdate(1.f/30);[r updateSoldierModels];[r updateSpawnMenu:1.f/30];
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];world.finishSoldierWeaponFrame(1.f/30);
        bf::demand(world.playerState().alive&&world.drivenModel()==model&&game->playing(),"Aerial capture fixture lost living controlled aircraft or round");
    };
    unsigned frames=0;const unsigned budget=unsigned(std::ceil((point.getTime+point.loseTime+5)*30));
    while(game->points()[flag].team!=world.playerState().team&&frames++<budget)tick();
    bf::demand(game->points()[flag].team==world.playerState().team&&!r->conquestMessages.messages().empty(),"Actual aerial capture did not emit its message");
    const auto expected="["+bf::menuUTF8(r->lexicon.at(point.label))+"] ";
    bf::demand(r->conquestMessages.messages().back().text.rfind(expected,0)==0,"Aerial flag label fallback lost authored bytes");
    bf::demand(bool(r->vehicleAudio),"Aerial capture has no audio owner");
    // GameplaySoundScene advances its positive-gain voices at 15 Hz.
    r->vehicleAudio->update(1.f/15,world,world.playerCamera(soldier));
    const auto sounds=r->vehicleAudio->audibleGameplaySources();
    bf::demand(std::any_of(sounds.begin(),sounds.end(),[](const auto& source){
        return source.patch==0&&source.performance.find("bf1942/game/gameplay.ssc")==0;
    }),"Aerial capture omitted the installed capture voice");
    [r updateConquestFlags:0];[r updateSpawnMenu:0];
    [r snapshot:[prefix stringByAppendingString:@"-aerial-capture.png"] width:1920 height:1080];
    for(unsigned n=0;n<90;++n)tick();
    std::cout<<"PASS actual "<<r->terrain.name<<" aircraft="<<world.modelDefinition(model).name<<" captured="<<point.label
        <<" capture_frames="<<frames<<" native HUD rendered and 90 subsequent full frames; explicit relocation/hold fixture\n";
}
