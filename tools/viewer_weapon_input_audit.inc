// SPDX-License-Identifier: GPL-3.0-or-later
// Included after TerrainView's implementation so this regression reaches the
// actual Cocoa handlers and live renderer sampling path, without posting OS
// input, hiding/warping the user's cursor, or running the retail executable.
static void auditWeaponInput(Renderer* renderer,NSString* output) {
    renderer->kitInteraction.selectedKit=3;
    [renderer togglePhysicsPreview];
    bf::demand(renderer->previewProblem.empty()&&renderer->physicsPreview&&renderer->jeepWorld,"Weapon input fixture failed to initialize");
    // The development teleport beside the shore accumulates damage during a
    // long stationary fixture. Keep the input test on clear inland ground.
    auto pose=renderer->physicsPreview->state().object.worldTransform();
    bf::V3 origin={renderer->extent*.65f,0,renderer->extent*.59f};
    origin.y=renderer->terrain.facetedCollisionSurfaceAt(origin.x,origin.z).height+1;
    bf::demand(renderer->scene.canOccupy(origin,.35f,1.8f),"Input fixture inland point is obstructed");
    pose.columns[3].xyz=origin;renderer->physicsPreview->respawn(pose,{0,0,0});
    renderer->vehicleAudio.reset();
    TerrainView* view=[[TerrainView alloc] initWithFrame:NSMakeRect(0,0,1280,900) device:renderer->device];
    view.paused=YES;view.renderer=renderer;
    renderer->mouseCaptured=true;renderer->focused=true;
    auto key=[&](unsigned short code,NSString* character,bool repeat=false) {
        return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
            windowNumber:0 context:nil characters:character charactersIgnoringModifiers:character isARepeat:repeat keyCode:code];
    };
    auto press=[&](unsigned short code,NSString* character,bool repeat=false){[view keyDown:key(code,character,repeat)];};
    auto wheel=[&](int delta) {
        auto cg=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitLine,1,delta);
        bf::demand(cg,"Cannot create native scroll fixture");
        auto e=[NSEvent eventWithCGEvent:cg];CFRelease(cg);[view scrollWheel:e];
    };
    auto mouse=[&](bool down,bool alternate) {
        auto type=alternate?(down?kCGEventRightMouseDown:kCGEventRightMouseUp):
            (down?kCGEventLeftMouseDown:kCGEventLeftMouseUp);
        auto cg=CGEventCreateMouseEvent(nullptr,type,CGPointZero,alternate?kCGMouseButtonRight:kCGMouseButtonLeft);
        bf::demand(cg!=nullptr,"Cannot create native weapon mouse event");
        auto e=[NSEvent eventWithCGEvent:cg];CFRelease(cg);
        bf::demand(e&&e.buttonNumber==(alternate?1:0),"Native weapon event has the wrong mouse button");
        if(alternate){if(down)[view rightMouseDown:e];else [view rightMouseUp:e];}
        else {if(down)[view mouseDown:e];else [view mouseUp:e];}
    };
    auto frame=[&](unsigned count=1) {
        for(unsigned n=0;n<count;++n) {
            renderer->previous=std::chrono::steady_clock::now()-std::chrono::microseconds(33334);
            [renderer updateMovement];[renderer updateSoldierModels];
            renderer->jeepWorld->finishCameraFrame(renderer->cameraFrameSeconds);
            renderer->physicsPreview->finishAnimationFrame();
            [renderer finishSoldierModelFrame];
            bf::demand(renderer->particleProblem.empty()&&renderer->particles,"Native input fixture disabled world particles");
            const auto& stopped=renderer->physicsPreview->stoppedReason();
            if(!renderer->previewProblem.empty()||!stopped.empty()||renderer->physicsPreview->dead())
                throw std::runtime_error("Native input fixture tick "+std::to_string(renderer->jeepWorld->frames())+
                    ": "+renderer->previewProblem+" "+stopped+" dead="+std::to_string(renderer->physicsPreview->dead())+
                    " item="+renderer->jeepWorld->soldierInventory()->itemName());
        }
    };
    frame(70);
    auto* retainedWorld=renderer->jeepWorld.get();auto* retainedSoldier=renderer->physicsPreview.get();
    for(const auto& retired:std::vector<std::pair<unsigned short,NSString*>>{{48,@"\t"},{9,@"v"},{35,@"p"}}) {
        press(retired.first,retired.second);
        bf::demand(renderer->jeepWorld.get()==retainedWorld&&renderer->physicsPreview.get()==retainedSoldier&&!renderer->walking,
            "Retired prototype shortcut changed the live game");
    }
    auto index=[&]{return renderer->jeepWorld->soldierInventory()->selectedIndex();};
    auto selection=[&]()->const bf::WeaponSelection&{return *renderer->jeepWorld->soldierWeaponSelection();};
    bf::demand(index()==3,"Authored medic primary was not equipped");
    press(19,@"2");frame(3);bf::demand(index()==2,"Cocoa number2 did not reach soldier inventory");
    press(18,@"1",true);frame(3);bf::demand(index()==2,"Repeated Cocoa number changed item");
    press(18,@"1");frame(3);bf::demand(index()==1,"Cocoa number1 did not reach soldier inventory");
    press(20,@"3");press(19,@"2");frame(3);bf::demand(index()==2,"Lowest queued number selection did not win");
    press(20,@"3");frame(70);bf::demand(index()==3&&!selection().visible,"Primary/direct-selector timeout did not settle");
    const int beforeWheel=selection().selected;
    wheel(30);frame();
    bf::demand(index()==3&&selection().selected==(beforeWheel<selection().count?beforeWheel+1:1)&&selection().visible&&!selection().directSelection,"Cocoa wheel magnitude incorrectly equipped or skipped an authored slot");
    // selectItem's close branch retains the previous highlight. Reach slot4
    // through actual wheel events rather than assuming it equals current+1.
    for(int n=0;n<selection().count&&selection().selected!=4;++n){wheel(1);frame();}
    bf::demand(selection().selected==4,"Cocoa wheel could not highlight authored slot4");
    [renderer snapshot:output width:1280 height:900];
    const auto phase=renderer->physicsPreview->upperAnimation()->phase,elapsed=selection().elapsed;
    [renderer snapshot:[output stringByAppendingString:@".repeat.png"] width:1920 height:1080];
    bf::demand(selection().elapsed==elapsed&&renderer->physicsPreview->upperAnimation()->phase==phase,"Snapshot encode advanced selector or animation");
    wheel(-1);frame();wheel(-1);frame();
    bf::demand(selection().selected==2&&index()==3,"Cocoa negative wheel did not browse backward");
    const auto shots=renderer->jeepWorld->weaponShots();
    mouse(true,true);frame();mouse(false,true);
    bf::demand(index()==2&&!selection().visible&&renderer->jeepWorld->weaponShots()==shots,"Native alternate confirmation fired or failed to equip pistol");
    frame(60);
    wheel(1);wheel(-1);frame();bf::demand(!selection().visible,"Opposite wheel events in one device sample did not cancel");
    press(20,@"3");frame(60);mouse(true,false);frame(8);mouse(false,false);frame(20);
    auto* gun=renderer->jeepWorld->soldierInventory()->selectedItem();
    bf::demand(gun&&gun->firearms().ammo()<30,"Native primary mouse event did not fire");
    auto* soldier=renderer->physicsPreview.get();
    press(15,@"r");frame();
    bf::demand(renderer->physicsPreview.get()==soldier&&gun->firearms().reloadRemaining()>0,"On-foot R reset the viewer or failed to reload");
    press(15,@"r",true);frame();bf::demand(renderer->physicsPreview.get()==soldier,"Repeated R reset the viewer");
    frame(160);bf::demand(gun->firearms().ammo()==30,"Native R reload did not refill magazine");
    press(25,@"9");bf::demand(renderer->pendingControls.parachute&&renderer->pendingSeat==0,"On-foot9 lost parachute mapping");frame();
    renderer->spawnMenu.visible=true;press(18,@"1");wheel(1);
    bf::demand(!renderer->pendingSeat&&!renderer->pendingItemScroll,"Spawn menu leaked weapon input");
    renderer->spawnMenu.visible=false;
    press(19,@"2");wheel(1);[view clearHeldInput];
    bf::demand(!renderer->pendingSeat&&!renderer->pendingItemScroll,"Focus/input clear retained queued weapon events");
    // Drop a spent medic kit by equipping another authored kit, then exercise
    // the real G handler. Pickup must transfer the retained item, not refill it.
    mouse(true,false);frame(8);mouse(false,false);frame(30);
    const auto oldKit=renderer->jeepWorld->soldierInventory()->kit()->name;
    gun=renderer->jeepWorld->soldierInventory()->selectedItem();const int oldAmmo=gun->firearms().ammo();
    bf::demand(oldAmmo<30,"Pickup fixture did not spend ammunition");
    renderer->jeepWorld->chooseSoldierKit(renderer->kitProfile.teams.at(renderer->jeepWorld->playerState().team).at(4).objectTemplate);
    frame(3);bf::demand(!renderer->jeepWorld->droppedSoldierKits().empty(),"Native kit swap did not expose its world model");
    press(5,@"g");frame(3);[view keyUp:key(5,@"g")];
    bf::demand(renderer->jeepWorld->soldierInventory()->kit()->name==oldKit&&
        renderer->jeepWorld->soldierInventory()->selectedItem()==gun&&gun->firearms().ammo()==oldAmmo,
        "Cocoa G did not preserve the dropped kit's actual weapon and ammunition");
    press(5,@"g");[view clearHeldInput];bf::demand(!renderer->keys.count(5),"Focus clear retained held pickup input");
    press(38,@"j");renderer->vehicleAudio.reset();renderer->mouseCaptured=true;frame(70);
    auto& world=*renderer->jeepWorld;auto& jeep=*world.jeeps.front();
    auto emptyMarkers=[renderer mapVehicles];bf::demand(emptyMarkers.size()>10,"Live minimap omitted empty vehicle inventory");
    size_t admitted=0;bf::GameplayMapPlayer mapPlayer;mapPlayer.hasControlObject=true;
    mapPlayer.pose=renderer->physicsPreview->state().object.worldTransform();mapPlayer.vehicleViewDistance=renderer->fog.viewDistance;
    for(const auto& marker:emptyMarkers)admitted+=bf::originalEmptyVehicleMapAdmission(mapPlayer,marker);
    bf::demand(admitted>0,"Empty vehicles near J shortcut were not admitted to the minimap");

    renderer->physicsPreview->respawn(world.modelWorld(jeep.modelIndex,jeep.physics.graph.model.find("willyentry")),{0,0,0});
    press(14,@"e");frame();[view keyUp:key(14,@"e")];bf::demand(world.driving(),"Cocoa E did not enter vehicle fixture");
    press(19,@"2");frame();bf::demand(world.seatNumber()==2,"Cocoa number2 did not retain vehicle seat switching");
    size_t occupied=0;for(const auto& marker:[renderer mapVehicles])if(marker.occupied){++occupied;bf::demand(!bf::originalEmptyVehicleMapAdmission(mapPlayer,marker),"Occupied jeep duplicated its empty minimap marker");}
    bf::demand(occupied==1,"Live occupied minimap marker binding was lost");
    auto mode=world.vehicleCameraMode();press(8,@"c");bf::demand(world.vehicleCameraMode()!=mode,"Cocoa C lost mounted camera cycle");
    auto distance=renderer->distance;wheel(1);
    bf::demand(renderer->distance!=distance&&!renderer->pendingItemScroll,"Mounted wheel lost overview behavior");
    renderer->mouseCaptured=false;view.renderer=nil;
    std::cout<<"PASS native Cocoa weapon input: numbers1/2/3 and priority/repeat, wheel browse/polarity/magnitude/cancel, original selector GPU snapshots, alternate confirm, primary fire, R/repeat reload, parachute9, menu/focus reset, G kit pickup with retained weapon/ammo, E/seat2/cameraC/mounted wheel\n";
}
