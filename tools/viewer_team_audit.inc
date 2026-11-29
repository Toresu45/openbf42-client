// SPDX-License-Identifier: GPL-3.0-or-later
static void auditTeamSelection(Renderer* r,NSString* prefix) {
    [r startDeployment];bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native team deployment failed");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto tick=[&]{
        [r updateRadioMenu:1.f/30];
        world.update(1.0/30,soldier,[](bool){return bf::JeepLiveInput{};});
        [r updateSoldierModels];[r updateSpawnMenu:1.f/30];
        [r finishMenuFrame];world.finishCameraFrame(1.f/30);
        soldier.finishAnimationFrame();[r finishSoldierModelFrame];world.finishSoldierWeaponFrame(1.f/30);
        bf::demand(soldier.stoppedReason().empty()&&r->previewProblem.empty(),"Team audit world stopped");
    };
    for(unsigned i=0;i<45;++i)tick();
    bf::demand(r->spawnMenu.visible&&!r->radioControls.showIcons&&r->radioMenuProfile.paint([r radioMenuView]).draws.empty(),"Radio still paints on settled spawn screen");
    auto selectTeam=[&](int team){
        const auto menu=[r menuFrame];auto target=std::find_if(menu.buttons.begin(),menu.buttons.end(),[&](const auto& b){return b.selectedTeam==team;});
        bf::demand(target!=menu.buttons.end(),"Original team tab not available");
        [r menuClick:bf::V2{target->rectangle[0]+5,target->rectangle[1]+5} button:1];
        bf::demand(world.playerState().team==team,"Original team click did not reach world");
    };
    selectTeam(1);
    auto menu=[r menuFrame];bool flag=false;
    for(const auto& d:menu.draws)flag|=d.texture==r->kitProfile.soldiers.at(1).teamFlag;
    bf::demand(flag&&!world.playerState().alive&&r->spawnMenu.teamChanges==1,"Japanese tab/flag or pending-change state failed");
    [r snapshot:[prefix stringByAppendingString:@"-japanese-menu.png"] width:1280 height:900];
    const auto samplesBefore=r->spawnMenu.teamChanges;
    [r snapshot:[prefix stringByAppendingString:@"-japanese-menu-repeat.png"] width:1280 height:900];
    bf::demand(samplesBefore==r->spawnMenu.teamChanges&&!r->radioControls.showIcons,"Snapshot mutated menu state");
    for(int kit=0;kit<5;++kit) {
        if(world.playerState().alive) {
            [r menuEnter];bf::demand(world.suicide(soldier),"Japanese kit fixture failed to die");[r updateSpawnMenu:0];
        }
        if(!r->spawnMenu.visible)[r menuEnter];
        for(unsigned i=0;i<30;++i)tick();
        auto frame=[r menuFrame];auto row=std::find_if(frame.buttons.begin(),frame.buttons.end(),[&](const auto& b){return b.selectedKit==kit;});
        bf::demand(row!=frame.buttons.end(),"Japanese authored kit row missing");
        [r menuClick:bf::V2{row->rectangle[0]+5,row->rectangle[1]+5} button:1];
        auto groups=world.spawnMenuGroups();auto group=std::find_if(groups.begin(),groups.end(),[](const auto& g){return g.team==1&&g.active;});
        bf::demand(group!=groups.end(),"Japanese authored spawn group missing");
        auto pos=r->spawnMap.mapToScreen(r->spawnMap.worldToMap(group->position));[r menuClick:pos button:1];[r menuEnter];
        for(unsigned i=0;i<120&&!world.playerState().alive;++i)tick();
        bf::demand(world.playerState().alive&&r->soldierVisualTeam==1&&r->spawnMenu.teamChanges==0,"Japanese fresh soldier or change-count reset failed");
        auto* inventory=world.soldierInventory();
        bf::demand(inventory&&inventory->kit()&&bf::canonical(inventory->kit()->name)==r->kitProfile.teams.at(1).at(kit).objectTemplate,"Japanese spawn used another team's kit");
        bf::demand(r->soldierBody.model->definition.radioLanguage=="Japanese"&&r->radioPerformances.at(1).find("japanese")!=std::string::npos,"Japanese soldier/voice language not selected");
        for(unsigned i=0;i<20;++i)tick();
        if(kit==1){
            // All five actual Japanese spawn paths are exercised above/below.
            // Use clear inland ground for the body capture so a ship wall
            // cannot occlude an external inspection camera.
            auto pose=soldier.state().object.worldTransform();bf::V3 point={r->extent*.65f,0,r->extent*.59f};
            point.y=r->terrain.facetedCollisionSurfaceAt(point.x,point.z).height+1;pose.columns[3].xyz=point;
            soldier.respawn(pose,{0,0,0});soldier.setFirstPersonAnimation(false);for(unsigned n=0;n<10;++n)tick();
            bf::demand(r->soldierBody.active,"Japanese external body was not sampled");
            const auto center=soldier.state().object.worldPosition()+bf::V3{0,1,0};
            r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{3,1,3},center));
            [r snapshot:[prefix stringByAppendingString:@"-japanese-soldier.png"] width:1280 height:900];r->snapshotCamera.reset();}
    }
    [r menuEnter];for(unsigned i=0;i<30;++i)tick();
    const auto priorFrames=world.frames();selectTeam(2);
    bf::demand(!world.playerState().alive&&soldier.dead()&&world.frames()==priorFrames&&r->soldierVisualTeam==1,"Living switch failed kill path or changed old corpse identity");
    bf::demand(r->audioProblem.empty(),"Japanese team sound cache failed");
    std::cout<<"PASS native_team_selection original_tabs=2 japanese_kits=5 soldier_and_voice=Japanese retained_old_identity=1 radio_hidden_on_spawn=1 persistent_world=1\n";
}
