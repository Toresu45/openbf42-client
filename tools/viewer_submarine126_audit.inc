// SPDX-License-Identifier: GPL-3.0-or-later
// Actual retained vehicle/menu/Metal integration. Deep HUD states below are
// explicitly staged physics-consumer values, not a retail trajectory recording.
static void auditSubmarineHud126(Renderer* r,NSString* prefix){
    if(!r->jeepWorld)[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Submarine HUD world missing");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    r->vehicleAudio.reset();
    std::optional<size_t> selected;
    for(size_t i=0;i<world.modelCount();++i){
        const auto* state=world.dynamics(i).submarineState(0);
        if(state&&state->settings.position&&int(world.modelDefinition(i).team)==world.playerState().team){selected=i;break;}
    }
    bf::demand(selected.has_value(),"Actual map has no same-team submarine for HUD audit");
    auto& body=world.dynamics(*selected);const auto* state=body.submarineState(0);
    const auto entry=bf::vehicleEntryPoint(body.graph,0);bf::demand(entry.has_value(),"Submarine entry missing");
    soldier.state().object.setPhysicsPosition(body.graph.nodes[*entry]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;world.step(soldier,use);
    bf::demand(world.drivenModel()==selected,"Ordinary submarine entry failed");
    r->spawnMenu.activate(false);r->gameplayMap.fullscreen=false;
    const auto originalDepth=body.parameters.immersion;
    auto capture=[&](const char* label){
        bf::SpawnMenuView view;view.shown=false;view.alive=true;view.numbers=r->submarineHudNumbers;
        const auto frame=r->submarineHudProfile.paint(view);
        bf::demand(!frame.draws.empty(),"Submarine menu has no authored draws");
        const auto ticks=world.frames();
        [r snapshot:[prefix stringByAppendingFormat:@"-%s.png",label] width:1280 height:900];
        bf::demand(world.frames()==ticks,"Submarine HUD capture advanced simulation");
        std::cout<<"SUBMARINE_HUD label="<<label<<" draws="<<frame.draws.size()<<" periscope="<<r->submarineHud.periscope
            <<" depth_panel="<<r->submarineHud.showDepthHud<<" map="<<r->gameplayMap.fullscreen<<'\n';
    };
    body.parameters.immersion=state->settings.periscopeMaximum-1;
    [r updateSpawnMenu:0];bf::demand(r->submarineHud.periscope,"Surface periscope missing");capture("periscope");
    body.parameters.immersion=state->settings.periscopeMaximum+2;
    for(unsigned i=0;i<90;++i)[r updateSpawnMenu:1.f/30];
    bf::demand(!r->submarineHud.periscope&&r->submarineHud.showDepthHud,"Deep submarine panel transition missing");
    bf::demand(r->gameplayMap.fullscreen,"Original depth-panel completion did not open map");capture("depth");
    body.parameters.immersion=state->settings.periscopeMaximum-1;
    [r updateSpawnMenu:1.f/30];
    bf::demand(r->submarineHud.periscope&&!r->submarineHud.showDepthHud&&!r->gameplayMap.fullscreen,"Submarine ascent did not restore periscope/map state");
    capture("return");
    body.parameters.immersion=state->settings.periscopeMaximum+2;
    for(unsigned i=0;i<90;++i)[r updateSpawnMenu:1.f/30];
    bf::demand(r->gameplayMap.fullscreen,"Death fixture did not reach the deep map");
    world.damageSoldier(soldier,soldier.obstacleArmor()->hitpoints+1,soldier.state().object.worldPosition(),{});
    [r updateSpawnMenu:1.f/30];
    bf::demand(!world.playerState().alive&&!r->gameplayMap.fullscreen&&!r->submarineHud.periscope,
        "Original death transition did not clear submarine fullscreen/periscope state");
    body.parameters.immersion=originalDepth;
    std::cout<<"PASS actual submarine entry, original HUD/art, depth transition/action, ascent, death map reset and immutable Metal captures; explicit deep-state fixture\n";
}
