// SPDX-License-Identifier: GPL-3.0-or-later
if(std::getenv("OPENBF42_AUDIT_RADIO_WHEEL191")){
    auto& world=*active->jeepWorld;
    active->spawnMenu.activate(false);active->spawnMenu.visible=false;
    active->focused=true;active->mouseCaptured=true;
    active->gameplayMap.fullscreen=false;
    auto keyboard=[&](bool down){
        auto e=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0 timestamp:0
            windowNumber:self.window.windowNumber context:nil characters:@"q" charactersIgnoringModifiers:@"q" isARepeat:NO keyCode:12];
        if(down)[self keyDown:e];else [self keyUp:e];
    };
    auto motion=[&](int x,int y){
        auto raw=CGEventCreateMouseEvent(nullptr,kCGEventMouseMoved,CGPointZero,kCGMouseButtonLeft);
        CGEventSetIntegerValueField(raw,kCGMouseEventDeltaX,x);CGEventSetIntegerValueField(raw,kCGMouseEventDeltaY,y);
        [self mouseMoved:[NSEvent eventWithCGEvent:raw]];CFRelease(raw);
    };
    auto clickWheel=[&]{
        for(bool down:{true,false}){
            auto e=[NSEvent mouseEventWithType:down?NSEventTypeLeftMouseDown:NSEventTypeLeftMouseUp location:NSZeroPoint modifierFlags:0
                timestamp:0 windowNumber:self.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:down?1:0];
            if(down)[self mouseDown:e];else [self mouseUp:e];
        }
    };
    auto originalBar=[&]{return !active->radioMenuProfile.paint([active radioMenuView]).draws.empty();};
    active->radioControls.updatePlayerVisibility(true);
    bf::demand(!active->radioWheel.enabled&&originalBar(),"Stock radio bar missing with wheel disabled");
    [self toggleRadioWheel:nil];bf::demand(!originalBar(),"Enabling wheel did not hide original buttons");
    auto& wheel=active->radioWheel;
    bf::SoldierPlayerOwner const* target=nullptr;
    for(const auto* bot:world.hostedDamagePlayers){
        if(bot&&bot->player.alive&&bot->player.team!=world.playerState().team&&bot->soldier()&&
           bot->controlledObject()==&bot->soldier()->state().object){target=bot;break;}
    }
    bf::demand(target,"No enemy infantry in live round");
    const auto body=target->soldier()->state().object.worldPosition();
    active->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(body+bf::V3{2,1,-9},body));
    capture(@"wheel-closed");keyboard(true);
    capture(@"wheel-spotted");
    const unsigned expected=target->primarySoldierKitClass==0?21:16;
    bf::demand(wheel.open&&wheel.spot==expected,"Center did not identify live opposing infantry");
    clickWheel();keyboard(false);
    bf::demand(active->radioControls.currentMessage==expected&&!active->conquestMessages.radioMessages().empty(),"Spotted failed to reach hosted radio history");
    // Level aim just beside the soldier. Ensure a reticle miss can still identify the visible unit.
    auto exact=active->radioCamera;
    bool nearCenter=false;
    for(float offset:{.38f,-.38f,.48f,-.48f,.58f,-.58f}){
        const auto aim=body+exact->columns[0].xyz*offset;
        const auto camera=bf::originalRigidInverse(bf::viewMatrix(exact->columns[3].xyz,aim));
        auto* direct=world.weaponProjectiles().nameTagTarget(camera,active->nameTagRanges.aim);
        if(direct && &direct->root()==&target->soldier()->state().object)continue;
        active->radioCamera=camera;
        if([active spottedRadioCall]==expected){nearCenter=true;break;}
    }
    active->radioCamera=exact;
    bf::demand(nearCenter,"Near-center visible enemy missed when reticle fell beside its mesh");
    // Input toward the top selects Roger. No camera or firearm input may leak through.
    keyboard(true);motion(0,-200);
    bf::demand(wheel.sector()==0&&!active->pendingControls.mouseY,"Wheel motion leaked into look");
    capture(@"wheel-command");clickWheel();keyboard(false);
    bf::demand(active->radioControls.currentMessage==1&&!active->primaryMouseHeld&&!active->devicePresses.count("IDButton_0"),
               "Mouse selection failed to send Roger without firing");
    keyboard(true);motion(-160,-160);clickWheel();
    bf::demand(wheel.open&&wheel.page==8,"All calls did not open original categories");
    motion(0,-160);clickWheel();bf::demand(wheel.open&&wheel.page==1,"Replies submenu did not open");
    keyboard(false);bf::demand(!wheel.open&&active->radioControls.currentMessage==1,"Releasing Q sent a command");
    // A physically hidden enemy remains on the roster. Aim through the terrain at its actual position.
    active->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(body-bf::V3{0,20,4},body));
    capture(@"wheel-obstruction-view");keyboard(true);
    bf::demand(wheel.spot==0,"Spotted a soldier through terrain");
    keyboard(false);[self toggleRadioWheel:nil];bf::demand(originalBar(),"Disabling wheel failed to restore original radio bar");
    active->snapshotCamera.reset();
    std::cout<<"PASS radio wheel in live co-op: spotted enemy, rejected terrain, Roger, nested selection, cancellation, hidden and restored stock bar"<<std::endl;
}
