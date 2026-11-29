// SPDX-License-Identifier: GPL-3.0-or-later
// Native projection and real local-world dispatch. Relocation, fixed capture
// frame intervals and ticket exhaustion are explicit fixtures, not retail runs.
static void auditConquestHudPresentation(Renderer* r,NSString* prefix) {
    auto path=[&](const char* name){return [prefix stringByAppendingFormat:@"-%s.png",name];};
    auto hasTexture=[](const bf::SpawnMenuFrame& frame,const char* texture){return std::any_of(frame.draws.begin(),frame.draws.end(),[&](const auto& d){return bf::canonical(d.texture)==bf::canonical(texture);});};
    [r visitVehicle:std::string("sherman")];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native tank HUD setup failed");
    {
        auto& w=*r->jeepWorld;auto& s=*r->physicsPreview;size_t model=0;
        while(model<w.modelCount()&&w.modelDefinition(model).name!="sherman")++model;
        bf::demand(model<w.modelCount(),"Native tank HUD authored Sherman absent");
        auto entry=bf::vehicleEntryPoint(w.dynamics(model).graph,0);bf::demand(bool(entry),"Native tank HUD entry absent");
        s.respawn(bf::placementTransform(w.modelWorld(model,*entry).columns[3].xyz,bf::V3{0,0,0}),bf::V3{0,0,0});
        bf::JeepLiveInput input;input.use=true;w.step(s,input);bf::demand(w.drivenModel()==model,"Native tank HUD entry failed");
        [r updateSpawnMenu:0];auto camera=w.playerCamera(s);
        auto initial=[r healthHudWithForward:camera.columns[2].xyz];
        bf::demand(initial.turret.visible&&initial.vehicle.hasTurretIcon,"Authored occupied tank HUD gate absent");
        auto before=r->hudProfile.paint(initial,r->kitProfile,false);
        bf::demand(hasTexture(before,"Ingame/Icon_tank_turn_body_32x32.tga"),"Native tank HUD did not produce original body image");
        [r snapshot:path("tank-straight") width:1920 height:1080];
        input={};input.soldier.mouseX=4;
        for(unsigned n=0;n<20;++n){w.step(s,input);w.cameraWorld(1.f/30);}
        camera=w.playerCamera(s);auto turned=[r healthHudWithForward:camera.columns[2].xyz];
        bf::demand(turned.turret.visible&&std::abs(turned.turret.rotation-initial.turret.rotation)>.01f,"Actual mounted tank input did not rotate HUD relative to hull");
        auto after=r->hudProfile.paint(turned,r->kitProfile,false);bool originalRotatedBody=false;
        for(const auto& d:after.draws)if(bf::canonical(d.texture)=="ingame/icon_tank_turn_body_32x32.tga")originalRotatedBody=bool(d.corners);
        bf::demand(originalRotatedBody,"Native tank HUD body lost original rotation transform");
        [r snapshot:path("tank-turned") width:1920 height:1080];
        w.selectCamera(bf::VehicleCameraCommand::Chase);camera=w.playerCamera(s);
        bf::demand(![r healthHudWithForward:camera.columns[2].xyz].turret.visible,"Tank turret icon escaped original camera mode gate");
        [r snapshot:path("tank-chase") width:1920 height:1080];
        std::cout<<"PASS native_turret actual_mount_input=1 original_body_rotation="<<turned.turret.rotation<<" chase_hidden=1\n";
    }
    [r unloadLocalRound];r->deploymentTeam=1;[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native Conquest HUD setup failed");
    auto& w=*r->jeepWorld;auto& s=*r->physicsPreview;
    w.step(s,{}); // Registers the actual owning soldier before frame dispatch.
    const auto* game=w.conquestState();bf::demand(game&&game->playing(),"Native Conquest not playing");
    size_t point=0;while(point<game->catalog().points.size()&&(game->points()[point].team==1||game->catalog().points[point].unableToChangeTeam))++point;
    bf::demand(point<game->catalog().points.size(),"Native Wake capture point missing");
    const auto& definition=game->catalog().points[point];
    const auto position=definition.position+bf::V3{2,0,0};
    s.respawn(bf::placementTransform(position,bf::V3{0,0,0}),bf::V3{0,0,0});[r updateSpawnMenu:0];
    auto camera=w.playerCamera(s);auto health=[r healthHudWithForward:camera.columns[2].xyz];
    bf::demand(health.nearCapturableFlag,"Native enemy point did not show nearby capture icon");
    bf::demand(hasTexture(r->hudProfile.paint(health,r->kitProfile,false),"Icon_flag.tga"),"Native nearby flag image missing");
    auto mapBefore=r->spawnMapProfile.withConquest(*game);
    bf::demand(mapBefore.controlPoints.at(point).controlPointIndex==point&&mapBefore.controlPoints[point].team==2,"Native map identity/initial team mismatch");
    [r snapshot:path("enemy-point") width:1920 height:1080];
    bool sawNeutral=false;for(unsigned n=0;n<120&&game->points()[point].team!=1;++n){w.finishCameraFrame(.25f);sawNeutral|=game->points()[point].team==0;}
    bf::demand(sawNeutral&&game->points()[point].team==1,"Actual frame capture did not traverse neutral to local ownership");
    auto mapAfter=r->spawnMapProfile.withConquest(*game);
    bf::demand(mapAfter.controlPoints[point].team==1&&mapAfter.controlPoints[point].icon==mapAfter.teams.at(1).controlPointIcon,"Native captured minimap image retained old team");
    health=[r healthHudWithForward:camera.columns[2].xyz];bf::demand(!health.nearCapturableFlag,"Native captured point retained nearby enemy icon");
    const auto id=w.playerState().id;const auto* score=r->personalScores.player(id);
    bf::demand(score&&score->name==r->localPlayerName&&score->current.count[bf::PlayerScoreTotals::Attacks]==1&&score->current.total==2,"Actual capture did not dispatch authored Attack score exactly once");
    [r snapshot:path("captured-point") width:1920 height:1080];
    auto strip=[&]{bf::SpawnMenuView view;view.numbers=r->conquestHudNumbers;view.alive=true;view.shown=r->spawnMenu.visible;
        bf::bindConquestHud(view,*game,r->spawnMapProfile.teams.at(2).teamFlagIcon,r->spawnMapProfile.teams.at(1).teamFlagIcon,r->scoreHudFullscreen,r->conquestFeedback.blink());
        return hasTexture(r->conquestHudProfile.paint(view),"ingame_cpbar_256x16.tga");};
    r->gameplayMap.fullscreen=false;r->spawnMenu.activate(false);[r updateRadioMenu:0];[r updateRadioMenu:0];bf::demand(strip(),"Native compact map lost CP strip");
    r->gameplayMap.toggleFullscreen();[r updateRadioMenu:0];bf::demand(strip(),"CP strip skipped original prior-map update ordering");
    [r updateRadioMenu:0];bf::demand(!strip(),"Expanded map did not hide CP strip");[r updateSpawnMenu:1];
    [r snapshot:path("expanded") width:1920 height:1080];auto numbers=r->conquestHudNumbers;const bool old=r->committedMapFullscreen;
    [r snapshot:path("expanded-repeat") width:1920 height:1080];
    bf::demand(numbers==r->conquestHudNumbers&&old==r->committedMapFullscreen&&presentationPixelDifference(path("expanded"),path("expanded-repeat"))==0,"Native HUD snapshots advanced map bindings");
    r->gameplayMap.toggleFullscreen();[r updateRadioMenu:0];bf::demand(!strip(),"CP strip reappeared before original map commit");[r updateRadioMenu:0];bf::demand(strip(),"Compact map failed to restore CP strip");
    r->spawnMenu.activate(true);[r updateRadioMenu:0];[r updateRadioMenu:0];bf::demand(!strip(),"Forced spawn expansion left CP strip visible");
    r->spawnMenu.activate(false);[r updateSpawnMenu:0];
    // Actual suicide emits TeamKill6 before Death4; original Wake weights -2/0.
    bf::demand(w.suicide(s),"Native score death fixture failed");score=r->personalScores.player(id);
    bf::demand(score->current.count[bf::PlayerScoreTotals::Deaths]==1&&score->current.count[bf::PlayerScoreTotals::TeamKills]==1&&score->current.total==0,"Native suicide/kill score order or authored weights wrong");
    for(unsigned n=0;n<1000&&game->tickets()[1]>0;++n)w.conquestPlayerDied();w.step(s,{});[r updateSpawnMenu:0];[r updateRadioMenu:0];
    bf::demand(!game->playing(),"Native score results fixture did not finish");
    auto result=[r menuFrame];bool name=false,medal=false;
    for(const auto& draw:result.draws){name|=draw.kind==bf::SpawnMenuDraw::Kind::Text&&draw.text==r->localPlayerName;medal|=draw.texture.find("axis_XL_gold")!=std::string::npos;}
    bf::demand(name&&medal,"Actual personal result row/medal was not painted");[r snapshot:path("personal-results") width:1920 height:1080];
    const auto cumulative=score->cumulative.count;r->pendingRoundAction=bf::ConquestRoundAction::Replay;[r processRoundAction];
    score=r->personalScores.player(id);bf::demand(score&&score->current.total==0&&score->current.count==std::array<int32_t,8>{}&&score->cumulative.count==cumulative,"Replay reset wrong personal score lifetime");
    bf::demand(r->audioProblem.empty()&&r->particleProblem.empty(),"Native HUD integration broke audio/effects");
    std::cout<<"PASS native_conquest_hud actual_capture_neutral_owned=1 current_map_identity=1 nearby_flag=1 prior_effective_fullscreen=1 forced_spawn_expansion=1 snapshots_stable=1 actual_attack2_suicide_minus2_death0=1 personal_results=1 replay_current_only_reset=1\n";
}
