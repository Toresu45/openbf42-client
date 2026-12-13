// SPDX-License-Identifier: GPL-3.0-or-later
- (void)auditLoadingCursor176:(NSString*)output {
    if(!NSApp.running){
        // Other menu audits render offscreen. Cursor ownership needs AppKit's
        // real activation and window-focus dispatch, including native sheets.
        frontAuditMuted=YES;[self showFrontMenu:nil];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        id delegate=[[NSClassFromString(@"AppDelegate") alloc] init];[delegate setValue:self.window forKey:@"window"];
        NSApp.delegate=delegate;self.window.delegate=delegate;
        __block std::exception_ptr failure;
        dispatch_async(dispatch_get_main_queue(), ^{
            try{[self auditLoadingCursor176:output];}catch(...){failure=std::current_exception();}
            [NSApp stop:nil];
            [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0
                timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:NO];
        });
        [NSApp run];NSApp.delegate=nil;self.window.delegate=nil;
        if(failure)std::rethrow_exception(failure);return;
    }
    using Page=bf::RetailFrontPage;
    frontAuditMuted=YES;[self showFrontMenu:nil];[self musicPlayer].setVolume(0);
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [self.window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    auto pump=[] {
        if(auto* event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:.01]
            inMode:NSDefaultRunLoopMode dequeue:YES])[NSApp sendEvent:event];
    };
    while((!NSApp.isActive||!self.window.isKeyWindow)&&std::chrono::steady_clock::now()<deadline)pump();
    bf::demand(NSApp.isActive&&self.window.isKeyWindow,"Cursor audit requires the actual foreground native window");
    [self setGameFocused:YES];[self centerMouse];[self updateCursorPresentation];
    auto capture=[&](NSString* name,bool pointer){
        [self updateCursorPresentation];
        bf::demand(self.renderer->menuPointerVisible==pointer,"Cursor presentation differs from current menu readiness");
        auto path=[output.stringByDeletingPathExtension stringByAppendingFormat:@"-%@.png",name];
        [self.renderer snapshot:path width:960 height:640];
        bf::demand(self.renderer->menuPointerDraws==(pointer?1u:0u),"Metal painted the wrong number of original cursor sprites");
        if([self menuCursorSurfaceActive])
            bf::demand(NSCursor.currentCursor==[self blankMenuCursor],"Foreground OS cursor was not replaced immediately");
    };
    [self goFront:Page::InstantBattle];capture(@"menu",true);
    frontLoadActive=true;frontLevelReady=false;frontNext=nil;
    [self goFront:Page::Loading];capture(@"local-loading",false);
    auto notice=[NSAlert new];notice.messageText=@"Cursor audit error sheet";
    [notice beginSheetModalForWindow:self.window completionHandler:nil];[self updateCursorPresentation];
    bf::demand(self.window.attachedSheet&&!self.renderer->menuPointerVisible&&NSCursor.currentCursor==NSCursor.arrowCursor,
        "A loading error sheet retained the hidden menu cursor");
    [self.window endSheet:notice.window];
    const auto sheetDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(self.window.attachedSheet&&std::chrono::steady_clock::now()<sheetDeadline)pump();
    bf::demand(!self.window.attachedSheet,"Cursor audit sheet did not finish closing");
    [self.window makeKeyWindow];[self setGameFocused:YES];
    capture(@"sheet-dismissed-loading",false);
    [self setGameFocused:NO];
    bf::demand(NSCursor.currentCursor==NSCursor.arrowCursor&&!self.renderer->menuPointerVisible,"Focus loss retained a hidden OS or visible software cursor");
    [self setGameFocused:YES];capture(@"loading-refocused",false);
    auto escape=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
        windowNumber:self.window.windowNumber context:nil characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
    [self frontKey:escape];bf::demand(frontLoadCancelled,"Escape did not cancel the active local load");
    frontLoadActive=false;[self goFront:Page::InstantBattle];capture(@"cancelled",true);

    // Exercise the shared pre-map multiplayer route without a network socket.
    frontServerConnecting=true;frontJoinAddress="127.0.0.1:17600";
    frontServerCancel=std::make_shared<std::atomic_bool>(false);
    [self goFront:Page::Loading];capture(@"multiplayer-loading",false);
    [self frontKey:escape];
    bf::demand(!frontServerConnecting&&frontPage==Page::Internet,"Escape did not restore the multiplayer browser");
    capture(@"multiplayer-cancelled",true);
    [self goFront:Page::Loading];capture(@"error-pending",false);
    [self goFront:Page::Internet];frontError="Cursor audit load error";[self refreshFront];capture(@"error-return",true);

    // Real installed local loader and readiness callback, not a fabricated world.
    [self goFront:Page::InstantBattle];
    auto level=std::find_if(frontLevels.begin(),frontLevels.end(),[](const auto& value){return bf::canonical(value.directory)=="wake";});
    bf::demand(level!=frontLevels.end(),"Cursor audit requires installed Wake");
    frontSelection=size_t(level-frontLevels.begin());frontCreateLoading=false;cursorAuditHiddenLoadFrames=0;
    [self beginFrontLoadWithBots:1];
    bf::demand([self frontBriefingReady]&&cursorAuditHiddenLoadFrames>2,"Real local loading did not reach a cursor-free loading phase and ready briefing");
    capture(@"briefing-ready",true);[self finishFrontLoad];
    bf::demand(!frontMenu&&self.renderer->spawnMenu.visible,"Ready did not enter deployment");capture(@"deployment",true);
    auto renderer=self.renderer;const auto groups=renderer->jeepWorld->spawnMenuGroups();
    auto group=std::find_if(groups.begin(),groups.end(),[&](const auto& value){return value.active&&value.team==renderer->jeepWorld->playerState().team;});
    bf::demand(group!=groups.end()&&renderer->jeepWorld->chooseSpawnGroup(group->id),"Cursor audit could not choose a local spawn");
    auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;auto& bots=*renderer->wakeRoster;
    const unsigned ticks=unsigned(std::ceil(std::max(0.f,world.playerState().remaining)*30.f))+90u;
    for(unsigned n=0;n<ticks&&!world.playerState().alive&&world.conquestState()->playing();++n){
        world.step(soldier,{});bots.updateDisplayFrame(1.f/30);bots.finishDisplayFrame(1.f/30);
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
    }
    bf::demand(world.playerState().alive,"Cursor audit could not deploy the local player");
    [renderer updateSpawnMenu:0];if(renderer->spawnMenu.visible)[renderer menuEnter];
    [self requestMouseCapture];bf::demand([self isFirstPerson]&&renderer->mouseCaptured&&!renderer->menuPointerVisible,"Normal gameplay did not recapture the pointer");
    [self setGameFocused:NO];bf::demand(!renderer->mouseCaptured&&NSCursor.currentCursor==NSCursor.arrowCursor,"Leaving captured gameplay did not restore the OS pointer");
    [self setGameFocused:YES];[self showFrontMenu:nil];capture(@"gameplay-menu",true);
    std::cout<<"PASS cursor176 foreground OS cursor, Metal sprite, local and multiplayer loading, Escape, error return, focus, "
        <<cursorAuditHiddenLoadFrames<<" real loading callbacks, briefing, deployment and gameplay capture restoration\n";
    [self releaseMouseCapture];[self setGameFocused:NO];[self.window orderOut:nil];
}
