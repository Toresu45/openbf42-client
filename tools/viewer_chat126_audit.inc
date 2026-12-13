// SPDX-License-Identifier: GPL-3.0-or-later
// Native events are delivered directly to the port's actual view handlers.
// No OS events, original executable, real network recipient or bot reply.
static void auditIngameChat126(TerrainView* view,NSString* prefix) {
    auto* r=view.renderer;if(!r->jeepWorld)[r togglePhysicsPreview];
    bf::demand(r->physicsPreview&&r->jeepWorld&&r->previewProblem.empty(),"Chat fixture requires a loaded native world");
    bf::demand(r->gameMod.has_value(),"Chat fixture lacks active mod controls");
    [view bindDeploymentControls];
    r->chatControls=bf::ChatControls::load(*r->gameMod,"Default"); // Explicit default-key fixture.
    bf::demand(bool(r->vehicleAudio),"Native chat sound owner missing");r->mouseCaptured=true;r->focused=true;r->spawnMenu.activate(false);r->ingameChat.cancel();
    bf::V3 inland={r->extent*.65f,0,r->extent*.59f};inland.y=r->terrain.facetedCollisionSurfaceAt(inland.x,inland.z).height+1;
    r->physicsPreview->state().object.setPhysicsPosition(inland);[r updateSpawnMenu:0];
    bf::demand(!r->physicsPreview->dead()&&!r->jeepWorld->driving(),"Chat fixture requires living infantry");
    auto event=[&](unsigned short code,NSString* text){return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
        windowNumber:0 context:nil characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:code];};
    auto key=[&](unsigned short code,NSString* text){[view keyDown:event(code,text)];};
    auto path=[&](const char* label){return [prefix stringByAppendingFormat:@"-%s.png",label];};
    auto tick=[&]{r->previous=std::chrono::steady_clock::now()-std::chrono::microseconds(33334);
        [r updateMovement];[r updateSoldierModels];r->jeepWorld->finishCameraFrame(r->cameraFrameSeconds);
        r->physicsPreview->finishAnimationFrame();[r finishSoldierModelFrame];
        bf::demand(r->previewProblem.empty()&&!r->physicsPreview->dead(),"Chat input tick stopped the native world");};
    std::vector<bf::ChatMessage> delivered;
    r->chatMessagePublished=[&](const bf::ChatMessage& message){delivered.push_back(message);};
    r->conquestMessages.clear();const auto initialFrames=r->jeepWorld->frames();const auto initialShots=r->jeepWorld->weaponShots();
    const auto selected=r->jeepWorld->soldierInventory()->selectedIndex();
    key(40,@"k");bf::demand(r->ingameChat.channel()==bf::ChatChannel::All&&r->ingameChat.text().empty(),"K did not open global chat or entered its opening key");
    for(const auto& e:std::vector<std::pair<unsigned short,NSString*>>{{19,@"2"},{15,@"r"},{14,@"e"},{48,@"\t"}})key(e.first,e.second);
    auto cg=CGEventCreateMouseEvent(nullptr,kCGEventLeftMouseDown,CGPointZero,kCGMouseButtonLeft);
    bf::demand(cg,"Chat mouse fixture allocation failed");[view mouseDown:[NSEvent eventWithCGEvent:cg]];CFRelease(cg);
    bf::demand(r->ingameChat.text()=="2re"&&!r->scoreboardHeld&&!r->pendingSeat&&!r->pendingReload&&!r->primaryMouseHeld,
        "Typing/Tab/mouse leaked into weapon, seat, scoreboard or fire controls");
    for(unsigned n=0;n<15;++n)tick();
    bf::demand(r->jeepWorld->frames()>initialFrames&&r->jeepWorld->weaponShots()==initialShots&&
        r->jeepWorld->soldierInventory()->selectedIndex()==selected,"Chat paused simulation or changed the soldier's weapon");
    const auto frames=r->jeepWorld->frames();auto retained=r->ingameChat;
    [r snapshot:path("global-edit") width:1280 height:900];r->ingameChat.cancel();[r snapshot:path("no-edit") width:1280 height:900];r->ingameChat=retained;
    auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path("global-edit")]];
    auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path("no-edit")]];
    bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Chat GPU comparison images missing");size_t changed=0;
    for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){const auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;
        if(p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2])++changed;}
    bf::demand(changed>100&&r->jeepWorld->frames()==frames,"Chat edit invisible or snapshot advanced world simulation");
    key(36,@"\r");bf::demand(delivered.size()==1&&delivered[0].channel==bf::ChatChannel::All&&delivered[0].text=="2re"&&!r->ingameChat.active()&&!r->spawnMenu.visible,
        "Enter failed to send global chat or opened the spawn interface");
    bf::demand(r->conquestMessages.radioMessages().back().text==bf::originalChatText(delivered.back(),r->lexicon),"Global chat failed original HUD delivery");
    r->vehicleAudio->update(1.f/30,*r->jeepWorld,r->jeepWorld->playerCamera(*r->physicsPreview));
    const auto audio=r->vehicleAudio->audibleGameplaySources();
    bf::demand(std::any_of(audio.begin(),audio.end(),[](const auto& source){
        return source.patch==5&&source.recording.find("radiomess.wav")!=std::string::npos;
    }),"Local chat echo did not play the installed radio crackle");
    [r snapshot:path("global-sent") width:1280 height:900];
    key(37,@"l");key(17,@"t");key(14,@"e");key(0,@"a");key(46,@"m");
    bf::demand(r->ingameChat.channel()==bf::ChatChannel::Team,"L did not open team chat");[r snapshot:path("team-edit") width:1920 height:1080];
    key(36,@"\r");bf::demand(delivered.size()==2&&delivered.back().channel==bf::ChatChannel::Team&&delivered.back().text=="team",
        "Team chat failed to publish its actual channel");
    const int own=delivered.back().sender.team;
    bf::demand(bf::originalChatVisibleTo(delivered.back(),own)&&!bf::originalChatVisibleTo(delivered.back(),3-own),"Team chat delivery leaked to the opposing team");
    [r snapshot:path("team-sent") width:1920 height:1080];
    key(40,@"k");key(36,@"\r");bf::demand(delivered.size()==2,"Empty chat generated a message");
    key(37,@"l");key(0,@"a");key(53,@"\x1b");
    bf::demand(!r->ingameChat.active()&&delivered.size()==2&&r->frontFrame.has_value(),"Escape failed to cancel chat and open the existing game menu");
    r->chatMessagePublished={};
    std::cout<<"PASS native_chat K/L actual key handlers, original global/team labels/colors, edit_pixels="<<changed
        <<" world_updates="<<r->jeepWorld->frames()-initialFrames<<" action_suppression=1 submit_once=1 team_filter=1 escape_menu=1 read_only_captures=1\n";
}
