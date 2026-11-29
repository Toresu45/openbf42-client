// SPDX-License-Identifier: GPL-3.0-or-later
// Real damage callback/menu/Metal path. Observer relocation and the excluded
// rectangle below are explicit fixtures; original health/damage/timing remain.
static void captureDamageHud(Renderer* r,NSString* prefix,const char* label,unsigned width=1280,unsigned height=900) {
    auto& world=*r->jeepWorld;
    const auto values=r->damageHudNumbers;const auto direction=values.at("HitFromDir/HitFromDir");
    const auto alpha=values.at("HitFromDir/HitFromDirAlpha");
    bf::demand(direction>0&&alpha>0,"Damage event did not reach the live menu bindings");
    bf::SpawnMenuView state;state.alive=world.playerState().alive;state.shown=false;state.numbers=values;
    const auto frame=r->damageHudProfile.paint(state);
    for(const auto& draw:frame.draws)std::cout<<"damage_draw="<<draw.sourceOffset<<" rect="<<draw.rectangle[0]<<','<<draw.rectangle[1]<<','<<draw.rectangle[2]<<','<<draw.rectangle[3]
        <<" rgba="<<draw.rgba[0]<<','<<draw.rgba[1]<<','<<draw.rgba[2]<<','<<draw.rgba[3]<<" texture="<<draw.texture<<'\n';
    const auto before=world.frames();const auto hp=r->physicsPreview->obstacleArmor()->hitpoints;
    NSString* on=[prefix stringByAppendingFormat:@"-%s.png",label];
    NSString* off=[prefix stringByAppendingFormat:@"-%s-no-damage.png",label];
    [r snapshot:on width:width height:height];
    r->damageHudNumbers["HitFromDir/HitFromDir"]=0;
    [r snapshot:off width:width height:height];r->damageHudNumbers=values;
    auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:on]];
    auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:off]];
    bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Damage comparison images unavailable");
    size_t changed=0,red=0;double intensity=0;
    std::array<size_t,4> redEdges{};
    for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
        const auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;
        const int dr=int(p[0])-q[0],dg=int(p[1])-q[1],db=int(p[2])-q[2];
        const bool redder=dr>dg&&dr>db;
        changed+=dr||dg||db;red+=redder;intensity+=dr-.5*(dg+db);
        if(redder){
            if(x==0)++redEdges[0];
            if(x==a.pixelsWide-1)++redEdges[1];
            if(y==0)++redEdges[2];
            if(y==a.pixelsHigh-1)++redEdges[3];
        }
    }
    std::cout<<"damage_case="<<label<<" direction="<<direction<<" alpha="<<alpha<<" draws="<<frame.draws.size()
        <<" changed_pixels="<<changed<<" red_pixels="<<red<<" red_intensity="<<intensity
        <<" red_edges="<<redEdges[0]<<','<<redEdges[1]<<','<<redEdges[2]<<','<<redEdges[3]<<std::endl;
    bf::demand(world.frames()==before&&r->physicsPreview->obstacleArmor()->hitpoints==hp&&r->damageHudNumbers==values,
        "Read-only damage captures mutated simulation or timeout state");
    bf::demand(changed>10000&&red>10000&&intensity>10000,"Authoritative damage did not produce visible red HUD pixels");
    bf::demand(redEdges[0]>height/4&&redEdges[1]>height/4&&redEdges[2]>width/4&&redEdges[3]>width/4,
        "Damage screen tint missed an outer edge of the drawable");
}
static void auditDamageHud(Renderer* r,NSString* prefix) {
    if(!r->jeepWorld)[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Damage HUD world failed to initialize");
    r->vehicleAudio.reset();
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    bf::demand(world.playerState().alive&&!soldier.dead()&&!world.driving(),"Damage fixture requires deployed infantry");
    const auto tick=[&]{r->damageHudProfile.updateNumbers(r->damageHudNumbers,1.f/30,{});world.step(soldier,{});[r updateSpawnMenu:1.f/30];
        soldier.visualUpdate(1.f/30);[r updateSoldierModels];world.finishCameraFrame(1.f/30);
        soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        bf::demand(soldier.stoppedReason().empty()&&!soldier.dead(),"Damage fixture stopped or died");};
    bf::V3 inland={r->extent*.65f,0,r->extent*.59f};
    inland.y=r->terrain.facetedCollisionSurfaceAt(inland.x,inland.z).height+1;
    soldier.state().object.setPhysicsPosition(inland);for(unsigned i=0;i<45;++i)tick();
    r->spawnMenu.activate(false);[r updateSpawnMenu:0];
    const auto hp=soldier.obstacleArmor()->hitpoints;
    const auto point=soldier.state().object.worldPosition()+soldier.state().object.worldTransform().columns[0].xyz*10;
    world.damageSoldier(soldier,5,point,{});[r updateSpawnMenu:1.f/30];
    bf::demand(soldier.obstacleArmor()->hitpoints==hp-5,"Actual damage handler did not lower health");
    captureDamageHud(r,prefix,"direct");
    for(unsigned i=0;i<10;++i)tick();
    bf::demand(r->damageHudNumbers.at("HitFromDir/HitFromDir")==0,"Original damage timeout failed in live client");
    const auto original=world.combatAreaSettings();auto excluded=original;
    excluded.applyScript("game.setActiveCombatArea 0 0 1 1\n");world.configureCombatArea(excluded);
    const auto before=soldier.obstacleArmor()->hitpoints;unsigned ticks=0;
    while(soldier.obstacleArmor()->hitpoints==before&&ticks++<1200)tick();
    bf::demand(soldier.obstacleArmor()->hitpoints<before,"Actual combat-area grace period never delivered damage");
    captureDamageHud(r,prefix,"combat-area");
    // Real updateMovement entry with a deliberately late display frame. The
    // original menu timeout runs before this frame's newly simulated damage.
    // Running it afterward erased the whole new injury before the first paint.
    r->focused=true;r->previous=std::chrono::steady_clock::now()-std::chrono::milliseconds(250);
    const auto delayedHP=soldier.obstacleArmor()->hitpoints;[r updateMovement];
    bf::demand(r->previewProblem.empty()&&soldier.obstacleArmor()->hitpoints<delayedHP,"Late-frame fixture did not deliver actual combat-area damage");
    captureDamageHud(r,prefix,"combat-area-late-frame");world.configureCombatArea(original);
    world.damageSoldier(soldier,soldier.obstacleArmor()->maxHitpoints*2,point,{});
    world.step(soldier,{});[r updateSpawnMenu:1.f/30];
    bf::demand(soldier.dead()&&!world.playerState().alive,"Lethal hit did not reach the death camera");
    captureDamageHud(r,prefix,"death-wide",1600,900);
    captureDamageHud(r,prefix,"death-tall",720,900);
    std::cout<<"PASS original authoritative damage and combat-area events, actual menu/Metal red pixels, authored expiry and immutable captures\n";
}
