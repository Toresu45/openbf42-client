// SPDX-License-Identifier: GPL-3.0-or-later
// Native presentation checks; no retail runtime. Ticket exhaustion and player
// relocation are explicit fixtures; all models, menu actions and weapons are authored.
static size_t presentationPixelDifference(NSString* a,NSString* b,unsigned tolerance=0) {
    auto x=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:a]];
    auto y=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:b]];
    bf::demand(x&&y&&x.pixelsWide==y.pixelsWide&&x.pixelsHigh==y.pixelsHigh&&x.bitsPerPixel==32&&y.bitsPerPixel==32,"Invalid native presentation images");
    size_t count=0;for(NSInteger row=0;row<x.pixelsHigh;++row)for(NSInteger col=0;col<x.pixelsWide;++col){
        auto p=x.bitmapData+row*x.bytesPerRow+col*4,q=y.bitmapData+row*y.bytesPerRow+col*4;
        count+=unsigned(std::abs(int(p[0])-int(q[0])))>tolerance||
            unsigned(std::abs(int(p[1])-int(q[1])))>tolerance||
            unsigned(std::abs(int(p[2])-int(q[2])))>tolerance;
    }
    return count;
}
static void auditRoundPresentation(Renderer* r,NSString* prefix) {
    r->deploymentTeam=1;[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Round presentation setup failed");
    auto path=[&](const char* s){return [prefix stringByAppendingFormat:@"-%s.png",s];};
    std::vector<bf::M4> initialScenery;for(const auto& object:r->scene.objects)initialScenery.push_back(object.relative);
    for(auto& [key,track]:r->vehicleTracks){(void)key;track.animation->textureOffset={7,9};}
    auto finish=[&]{auto& w=*r->jeepWorld;const auto team=w.playerState().team;
        for(unsigned n=0;n<1000&&w.conquestState()->tickets()[team]>0;++n)w.conquestPlayerDied();
        w.step(*r->physicsPreview,{});[r updateSpawnMenu:0];[r updateRadioMenu:0];
        bf::demand(!w.conquestState()->playing()&&r->spawnMenu.visible,"Round results did not open");};
    auto groups=r->jeepWorld->spawnMenuGroups();auto group=std::find_if(groups.begin(),groups.end(),[](const auto& g){return g.active&&g.team==1;});
    bf::demand(group!=groups.end(),"Round fixture has no original Japanese spawn group");const auto selected=group->id;r->spawnMenu.chosenGroup=selected;
    bf::ConquestControlEvent notice;notice.teamChanged=true;notice.previousTeam=0;notice.team=1;
    r->jeepWorld->conquestControlChanged(r->conquestCatalog.points.front(),notice);
    bf::demand(r->conquestMessages.messages().size()==1,"Native capture callback did not retain original message");
    finish();[r snapshot:path("results") width:1920 height:1080];
    auto action=[&](bf::ConquestRoundAction expected){
        auto frame=[r menuFrame];std::optional<bf::SpawnMenuButton> target;
        for(const auto& b:frame.buttons){auto numbers=r->debriefingNumbers;bf::ConquestRoundAction found=bf::ConquestRoundAction::None;
            if(!r->debriefingProfile.activateButton(b.action,numbers))continue;
            r->debriefingProfile.updateNumbers(numbers,.2f,[&](const auto& f){found=bf::conquestRoundAction(f,true);});
            if(found==expected)target=b;
        }
        bf::demand(bool(target),"Native result action not reachable");
        [r menuClick:bf::V2{target->rectangle[0]+5,target->rectangle[1]+5} button:1];
        auto* old=r->jeepWorld.get();[r updateRadioMenu:.1f];
        bf::demand(r->pendingRoundAction==bf::ConquestRoundAction::None&&r->jeepWorld.get()==old,"Result rebuilt during first fade phase");
        [r updateRadioMenu:.1f];
        bf::demand(r->pendingRoundAction==expected&&r->jeepWorld.get()==old,"Result action must queue until traversal completes");
        [r processRoundAction];
    };
    action(bf::ConquestRoundAction::Replay);
    bf::demand(r->jeepWorld&&r->jeepWorld->frames()==0&&r->jeepWorld->conquestState()->playing()&&r->jeepWorld->playerState().team==1,"Replay did not construct fresh same-team world");
    for(size_t n=0;n<initialScenery.size();++n)for(unsigned c=0;c<4;++c)bf::demand(simd::all(initialScenery[n].columns[c]==r->scene.objects[n].relative.columns[c]),"Replay retained animated scenery pose");
    for(const auto& [key,track]:r->vehicleTracks){(void)key;bf::demand(simd::all(track.animation->textureOffset==bf::V2{0,0}),"Replay retained track texture phase");}
    bf::demand(r->spawnMenu.visible&&r->spawnMenu.chosenGroup==selected&&r->jeepWorld->playerState().requestedGroup==selected&&r->conquestMessages.messages().empty(),"Replay lost selection or retained old messages");
    bf::demand(r->jeepWorld->modelCount()==r->vehicleModels.vehicles.size()&&r->jeepWorld->projectileVisuals().empty()&&r->retainedSoldierDraws.empty(),"Replay retained transient world objects");
    [r snapshot:path("replay") width:1920 height:1080];
    finish();action(bf::ConquestRoundAction::Done);bf::demand(!r->jeepWorld&&!r->physicsPreview,"Done did not stop local world");
    std::cout<<"PASS native_round original_result_art=1 queued_fade_replay=1 fresh_world=1 team_group_retained=1 message_clear=1 native_done_stop=1\n";
}
// Compare only RGB: screenshot alpha is independent of the opaque window.
static size_t cockpitCenterDifference(NSString* reference,NSString* wide) {
    auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:reference]];
    auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:wide]];
    bf::demand(a&&b&&a.pixelsHigh==b.pixelsHigh&&a.bitsPerPixel==32&&b.bitsPerPixel==32&&b.pixelsWide>=a.pixelsWide,"Invalid centered cockpit images");
    const auto offset=(b.pixelsWide-a.pixelsWide)/2;size_t count=0;
    for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
        auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+(x+offset)*4;
        count+=std::abs(int(p[0])-int(q[0]))>2||std::abs(int(p[1])-int(q[1]))>2||std::abs(int(p[2])-int(q[2]))>2;
    }
    return count;
}
static void auditCockpitPresentation(Renderer* r,NSString* prefix) {
    // These are the closed tank/APC cockpits actually placed by Wake's initial
    // authored spawn state; Japanese alternates require a captured spawner.
    for(const std::string name:{"sherman","m3a1"}) {
        [r visitVehicle:name];bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Cockpit native setup failed");
        auto& w=*r->jeepWorld;auto& soldier=*r->physicsPreview;size_t model=0;
        while(model<w.modelCount()&&w.modelDefinition(model).name!=name)++model;
        bf::demand(model<w.modelCount(),"Cockpit authored vehicle missing");
        auto entry=bf::vehicleEntryPoint(w.dynamics(model).graph,0);bf::demand(bool(entry),"Cockpit entry missing");
        soldier.respawn(bf::placementTransform(w.modelWorld(model,*entry).columns[3].xyz,bf::V3{0,0,0}),bf::V3{0,0,0});
        bf::JeepLiveInput enter;enter.use=true;w.step(soldier,enter);bf::demand(w.drivenModel()==model,"Cockpit native entry failed");
        if(!w.firstPersonVehicleCamera())w.selectCamera(bf::VehicleCameraCommand::Cockpit);
        if(w.usesOutsideHud())w.toggleOutsideHud();
        // Exercise an actual turned gun as well as the APC fixed view. No
        // geometry replacement or custom camera can hide the projection defect.
        bf::JeepLiveInput aim;aim.soldier.mouseX=2;
        for(unsigned i=0;i<12;++i){w.step(soldier,aim);w.cameraWorld(1.f/30);}
        [r updateSpawnMenu:0];
        auto path=[&](const char* shape){return [prefix stringByAppendingFormat:@"-%s-%s.png",name.c_str(),shape];};
        [r snapshot:path("4x3") width:1440 height:1080];
        const auto batches=r->cockpitOpaqueBatches+r->cockpitTransparentBatches;bf::demand(batches>0,"Original seated cockpit not submitted");
        const auto tick=w.frames();
        for(const auto& shape:std::array<std::pair<const char*,unsigned>,2>{{{"wide",1920},{"ultrawide",2560}}}) {
            [r snapshot:path(shape.first) width:shape.second height:1080];
            bf::demand(r->cockpitOpaqueBatches+r->cockpitTransparentBatches==batches&&w.frames()==tick,"Snapshot lost cockpit batches or advanced world");
            const auto pixels=cockpitCenterDifference(path("4x3"),path(shape.first));
            // Small rasterization changes are possible at viewport boundaries;
            // a stretched portal/gun mismatch changes tens of thousands of pixels.
            bf::demand(pixels<1440*1080/100,"Widescreen changed original centered cockpit/world proportions");
            auto bitmap=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path(shape.first)]];
            const NSInteger border=(shape.second-1440)/2;
            for(NSInteger y=0;y<bitmap.pixelsHigh;++y)for(NSInteger x=0;x<border;++x)for(NSInteger side:{x,bitmap.pixelsWide-1-x}){
                auto p=bitmap.bitmapData+y*bitmap.bytesPerRow+side*4;
                bf::demand(p[0]==0&&p[1]==0&&p[2]==0,"Armored cockpit side shroud leaked world pixels");
            }
            std::cout<<"cockpit="<<name<<" shape="<<shape.first<<" center_different_pixels="<<pixels<<" black_side_pixels="<<border*2*1080<<'\n';
        }
        [r snapshot:path("ultrawide-repeat") width:2560 height:1080];
        bf::demand(presentationPixelDifference(path("ultrawide"),path("ultrawide-repeat"))==0,"Cockpit snapshots changed without a tick");
        w.selectCamera(bf::VehicleCameraCommand::Chase);[r snapshot:path("chase") width:1920 height:1080];
        bf::demand(r->cockpitOpaqueBatches+r->cockpitTransparentBatches==0,"Cockpit policy leaked into external camera");
        std::cout<<"PASS native_cockpit "<<name<<" batches="<<batches<<" centered_original_proportions=1 shared_world_gun_projection=1 side_shroud=1 external_world_unchanged=1\n";
    }
}
static void auditArtilleryPresentation(Renderer* r,NSString* prefix) {
    r->kitInteraction.selectedKit=0;[r visitVehicle:std::string("defgun")];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native artillery setup failed");
    auto& w=*r->jeepWorld;auto& s=*r->physicsPreview;
    bf::demand(w.soldierInventory()->kit()&&bf::canonical(w.soldierInventory()->kit()->name)=="usmarine_scout","Native artillery selected kit is not authored Scout");
    bf::V3 position={r->extent*.65f,0,r->extent*.59f};position.y=r->terrain.facetedCollisionSurfaceAt(position.x,position.z).height+1;
    s.relocateLiving(bf::placementTransform(position,bf::V3{0,0,0}));
    auto tick=[&](bf::JeepLiveInput input={}){w.update(1.0/30,s,[&](bool){return input;});[r updateSoldierModels];[r updateSpawnMenu:1.f/30];[r updateArtilleryPresentation];
        w.finishCameraFrame(1.f/30);s.finishAnimationFrame();[r finishSoldierModelFrame];w.finishSoldierWeaponFrame(1.f/30);
        if(auto* selection=w.soldierWeaponSelection())selection->update(1.f/30);
        bf::demand(s.stoppedReason().empty()&&!s.dead(),"Artillery native fixture stopped or died");};
    for(unsigned n=0;n<40;++n)tick();bf::JeepLiveInput input;input.seat=5;tick(input);for(unsigned n=0;n<60;++n)tick();
    input={};input.soldier.mouseY=10;tick(input);input={};input.fire=true;tick(input);
    bf::demand(w.scoutCameras().size()==1,"Actual native binocular fire did not place scout camera");
    bf::demand(!r->conquestMessages.messages().empty()&&r->conquestMessages.messages().back().text==bf::menuUTF8(r->lexicon.at("PLAYER_CALLED_FOR_ARTILLERY")),"Original scout placement notification absent");
    bf::demand(r->conquestMessages.radioMessages().size()==1,"Actual scout placement did not produce its separate radio text");
    bf::RadioGridInput grid;grid.worldMapSize={r->terrain.worldSize,r->terrain.worldSize};grid.setupWorldSize=int(r->terrain.worldSize);
    grid.battleAreaEnabled=r->combatAreaSettings.useActiveArea;grid.battleAreaMinimum=r->combatAreaSettings.minimum;grid.battleAreaSize=r->combatAreaSettings.size;
    const auto expected="["+bf::originalRadioCoordinate(w.controlledObjectWorld(s).columns[3].xyz,grid)+"] "+r->localPlayerName+": "+bf::menuUTF8(r->lexicon.at("RADIO_ARTILLERY_SUPPORT"))+"!";
    bf::demand(r->conquestMessages.radioMessages().front().text==expected,"Actual scout radio lacks original local name/controlled-position grid");
    bf::demand(r->scoutMapIcons.empty(),"Infantry incorrectly renders artillery-only map cameras");
    size_t model=0;while(model<w.modelCount()&&w.modelDefinition(model).name!="defgun")++model;bf::demand(model<w.modelCount(),"Wake Defgun missing");
    auto entry=bf::vehicleEntryPoint(w.dynamics(model).graph,0);bf::demand(bool(entry),"Defgun entry missing");
    s.relocateLiving(bf::placementTransform(w.modelWorld(model,*entry).columns[3].xyz,bf::V3{0,0,0}));input={};input.use=true;tick(input);
    bf::demand(w.drivenModel()==model&&w.artilleryCamerasAvailable(),"Native Defgun ArtPos admission failed");
    bf::demand(r->scoutMapIcons.size()==1,"Native artillery map icon not prepared");
    input={};input.altFire=true;tick(input);bf::demand(w.artilleryScopeActive()&&r->artilleryFovSaved,"Native artillery scope callback missing");
    bf::SpawnMenuView hud;hud.numbers=r->artilleryNumbers;hud.numbers["CrossHair/ScopeIndex"]=1;hud.numbers["CrossHair/ShowCrossHair"]=1;
    bf::bindArtilleryCameraHud(hud,w.artillerySelection().timer(),bf::menuUTF8(r->lexicon.at("SCOUT")),r->localPlayerName);
    auto frame=r->artilleryProfile.paint(hud);bool rotated=false,scope=false;
    for(const auto& draw:frame.draws){rotated|=bool(draw.corners);scope|=draw.texture.find("binocular")!=std::string::npos;for(auto n:draw.rectangle)bf::demand(std::isfinite(n),"Nonfinite native artillery geometry");}
    bf::demand(rotated&&scope&&r->artilleryNumbers.at("DirectionBar/ShowDirectionBar")==1,"Native artillery authored direction/scope graph absent");
    auto a=[prefix stringByAppendingString:@"-artillery.png"],b=[prefix stringByAppendingString:@"-artillery-repeat.png"];
    [r snapshot:a width:1920 height:1080];auto numbers=r->artilleryNumbers;auto camera=w.cameraWorld();const auto timer=w.artillerySelection().timer();
    auto scopePixels=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:a]];
    bf::demand(scopePixels.bitsPerPixel==32&&scopePixels.pixelsWide==1920,"Artillery screenshot was not captured");
    for(NSInteger y=0;y<scopePixels.pixelsHigh;y+=7)for(NSInteger x:{NSInteger(2),scopePixels.pixelsWide-3}){
        const auto pixel=scopePixels.bitmapData+y*scopePixels.bytesPerRow+x*4;
        bf::demand(pixel[0]<5&&pixel[1]<5&&pixel[2]<5,"Widescreen artillery mask exposed a world edge");
    }
    r->artilleryNumbers["DirectionBar/ArtPosAngle"]=.785398163f;
    [r snapshot:[prefix stringByAppendingString:@"-artillery-bearing-45.png"] width:1920 height:1080];
    r->artilleryNumbers=numbers;
    [r snapshot:b width:1920 height:1080];bf::demand(numbers==r->artilleryNumbers&&timer==w.artillerySelection().timer()&&presentationPixelDifference(a,b)==0,"Artillery snapshots mutated state");
    tick();const auto prior=w.weaponShots();input={};input.fire=true;tick(input);bf::demand(w.weaponShots()>prior,"Native artillery gun did not fire");
    bf::demand(r->artilleryNumbers.at("DirectionBar/OldDirectionBarX")==numbers.at("DirectionBar/DirectionBarX"),"Native old-shot callback lost prior HUD aim");
    bool changed=false;auto traced=w.cameraWorld();for(unsigned i=0;i<4;++i)changed|=simd::any(camera.columns[i]!=traced.columns[i]);bf::demand(changed,"Native projectile trace camera did not update");
    [r snapshot:[prefix stringByAppendingString:@"-artillery-fired.png"] width:1920 height:1080];
    tick();input={};input.altFire=true;tick(input);bf::demand(!w.artilleryScopeActive()&&!r->artilleryFovSaved,"Native artillery scope did not restore");
    TerrainView* view=[[TerrainView alloc] initWithFrame:NSMakeRect(0,0,1280,900) device:r->device];view.paused=YES;view.renderer=r;[view bindDeploymentControls];r->mouseCaptured=true;
    auto event=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitLine,1,1);bf::demand(event,"Cannot create artillery wheel fixture");[view scrollWheel:[NSEvent eventWithCGEvent:event]];CFRelease(event);
    bf::demand(r->pendingItemScroll!=0,"Native mounted wheel event was dropped");input={};input.nextItem=r->pendingItemScroll>0;input.previousItem=r->pendingItemScroll<0;r->pendingItemScroll=0;tick(input);
    bf::demand(w.artilleryScopeActive(),"Native mounted wheel did not select scout camera");r->mouseCaptured=false;
    bf::demand(r->audioProblem.empty()&&r->particleProblem.empty(),"Native artillery effects/audio failed");
    std::cout<<"PASS native_artillery real_scout_fire=1 Defgun_scope=1 authored_rotated_HUD=1 dt0_stable=1 old_shot=1 projectile_trace=1 mounted_wheel=1\n";
}
static void auditFlagContactPresentation(Renderer* r,NSString* prefix) {
    r->kitInteraction.selectedKit=3;[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Flag native setup failed");
    auto& w=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    bf::demand(bool(r->vehicleAudio),"Native flag audio scene unavailable");
    bf::demand(w.conquestCollisionObjects()==r->conquestCatalog.points.size(),"Native world did not register ControlPoint collision");
    const auto pole=r->conquestCatalog.points.front().position;
    auto place=[&](float x,float z){auto pose=matrix_identity_float4x4;
        pose.columns[0]={0,0,-1,0};pose.columns[2]={1,0,0,0};pose.columns[3]={pole.x+x,pole.y+1,pole.z+z,1};
        soldier.respawn(pose,bf::V3{0,0,0});};
    auto tick=[&](bf::JeepLiveInput input={}){w.update(1.0/30,soldier,[&](bool){return input;});[r updateSoldierModels];[r updateSpawnMenu:1.f/30];
        w.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];w.finishSoldierWeaponFrame(1.f/30);
        r->vehicleAudio->update(1.f/30,w,w.playerCamera(soldier));
        bf::demand(soldier.stoppedReason().empty()&&!soldier.dead(),"Flag contact fixture stopped or died");};
    auto logPose=[&](const char* stage){const auto pose=soldier.state().object.worldTransform();const auto p=pose.columns[3].xyz;const auto f=pose.columns[2].xyz;
        std::cout<<"flag_walk "<<stage<<" pole="<<pole.x<<","<<pole.y<<","<<pole.z<<" relative="<<p.x-pole.x<<","<<p.y-pole.y<<","<<p.z-pole.z<<" forward="<<f.x<<","<<f.y<<","<<f.z<<" vehicle_contacts="<<soldier.vehicleContacts()<<" object_contacts="<<soldier.objectContacts()<<"\n"<<std::flush;};
    place(-2,0);logPose("spawn");for(unsigned n=0;n<40;++n)tick();logPose("settled");
    const auto before=soldier.vehicleContacts();bf::JeepLiveInput move;move.soldier.forward=1;
    bool touchedPole=false,deflectedAtPole=false,crossedBesidePole=false,capturedContact=false;
    for(unsigned n=0;n<60;++n){
        const auto prior=soldier.vehicleContacts();tick(move);const auto d=soldier.state().object.worldPosition()-pole;
        if(soldier.vehicleContacts()>prior){
            bf::demand(std::abs(d.x)<1&&std::abs(d.z)<1,"Flag contact occurred outside the actual pole approach");
            touchedPole=true;deflectedAtPole|=d.x<0&&std::abs(d.z)>.2f;
            if(deflectedAtPole&&!capturedContact){
                r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(pole+bf::V3{5,3,-6},pole+bf::V3{0,2,0}));
                [r snapshot:[prefix stringByAppendingString:@"-walking-contact.png"] width:1280 height:900];r->snapshotCamera.reset();capturedContact=true;
            }
        }
        if(d.x>0&&!crossedBesidePole){
            bf::demand(touchedPole&&std::abs(d.z)>.3f,"Actual soldier crossed through the pole instead of around it");crossedBesidePole=true;
        }
        if(n%10==9)logPose("walking");
    }
    // A narrow pole redirects the recovered vertex response; it is not an
    // infinite wall. Require near-pole contacts and lateral avoidance before
    // allowing forward passage, rather than an invented permanent stop.
    bf::demand(soldier.vehicleContacts()>before&&touchedPole&&deflectedAtPole&&crossedBesidePole&&capturedContact,"Live soldier did not contact and avoid the original pole");
    const auto poleContacts=soldier.vehicleContacts()-before;
    // The same live registry must leave space beside the pole traversable.
    place(-2,2);for(unsigned n=0;n<20;++n)tick();const auto besideContacts=soldier.vehicleContacts();
    for(unsigned n=0;n<60;++n)tick(move);
    bf::demand(soldier.state().object.worldPosition().x>pole.x+.3f&&soldier.vehicleContacts()==besideContacts,"Pole collision inflated into a fence");
    place(-2,0);for(unsigned n=0;n<45;++n)tick();size_t poleImpacts=0;
    size_t allImpacts=0;std::vector<bf::V3> impactPositions;
    auto present=w.weaponEvent;
    struct RestoreEvent {bf::JeepLiveWorld& world;std::function<void(const bf::VehicleWeaponEvent&)> saved;~RestoreEvent(){world.weaponEvent=std::move(saved);}} restore{w,present};
    w.weaponEvent=[&,present](const bf::VehicleWeaponEvent& event){
        if(event.kind==bf::VehicleWeaponEvent::Kind::Impact){auto d=event.world.columns[3].xyz-pole;++allImpacts;if(impactPositions.size()<8)impactPositions.push_back(d);
            if(std::abs(d.x)<.3f&&std::abs(d.z)<.3f&&d.y>.1f&&d.y<6)++poleImpacts;}
        if(present)present(event);
    };
    bf::JeepLiveInput fire;fire.fire=true;const auto shots=w.weaponShots();
    for(unsigned n=0;n<75;++n)tick(fire);w.weaponEvent=present;
    std::cout<<"flag_projectiles shots="<<w.weaponShots()-shots<<" impacts="<<allImpacts<<" pole_impacts="<<poleImpacts<<'\n';
    if(!poleImpacts)for(const auto& d:impactPositions)std::cout<<"flag_impact relative="<<d.x<<","<<d.y<<","<<d.z<<'\n';
    bf::demand(w.weaponShots()>shots&&poleImpacts>0,"Actual soldier projectiles omitted live flag collision");
    r->vehicleAudio->update(.1f,w,w.playerCamera(soldier));r->vehicleAudio->enable(false);
    bf::demand(r->vehicleAudio->renderedFrames()>0,"Native flag audio callback did not render");
    [r snapshot:[prefix stringByAppendingString:@"-projectile.png"] width:1280 height:900];
    bf::demand(r->particleProblem.empty()&&r->audioProblem.empty(),"Native flag impact/audio presentation failed");
    std::cout<<"PASS native_flag_contacts soldier_deflected=1 nearby_clear=1 actual_weapon_shots="<<w.weaponShots()-shots<<" pole_impacts="<<poleImpacts<<" audio_frames="<<r->vehicleAudio->renderedFrames()<<" walking_contacts="<<poleContacts<<" static_objects="<<w.conquestCollisionObjects()<<'\n';
}
