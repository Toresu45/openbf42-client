// SPDX-License-Identifier: GPL-3.0-or-later
// One normal join, with menu and input events. All object and kit identities come from this match.
- (void)checkInfantrySession:(const bf::net::Endpoint&)target {
    singleMatchCheck=YES;
    [self showStartupMenu];
    [self goFront:bf::RetailFrontPage::Multiplayer];
    [self goFront:bf::RetailFrontPage::Internet];
    [self cancelFrontDiscovery];
    if(target.host=="127.0.0.1"){
        auto keys=std::make_shared<bf::net::SessionAuthCredentials>();
        keys->set(bf::net::AuthCredentialKind::Battlefield1942,"synthetic-loopback-key");
        frontServerCredentials=std::move(keys);
    }else{
        [self loadRememberedNetworkKeys];
        bf::demand(bool(frontServerCredentials),"No saved login available");
    }
    [self beginFrontServerConnection:target];
    const auto generation=frontServerGeneration;
    const auto bridge=frontRemoteBridge;
    using Clock=std::chrono::steady_clock;
    auto wait=[&](const std::string& stage,const auto& condition,unsigned seconds){
        const auto end=Clock::now()+std::chrono::seconds(seconds);
        while(frontServerConnecting&&Clock::now()<end){
            if(condition())return;
            [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.012]];
            [self draw];
        }
        auto reason=bridge?bridge->error(generation):std::string{};
        if(reason.empty()&&frontRemoteLoad)reason=frontRemoteLoad->error;
        if(reason.empty())reason=frontServerNotice.empty()?frontServerStatus:frontServerNotice;
        throw std::runtime_error(stage+" ("+reason+")");
    };
    auto center=[](const auto& button){const auto& r=button.rectangle;return bf::V2{r[0]+r[2]*.5f,r[1]+r[3]*.5f};};
    try{
        wait("waiting for briefing and player", [&]{return [self frontBriefingReady];},120);
        std::cout<<"Match: map loaded "<<frontRemoteContent->levelName<<std::endl;
        auto briefing=std::find_if(frontLayout.buttons.begin(),frontLayout.buttons.end(),[](const auto& button){
            return button.action=="InfoMenu/DeActivateInfoMenu"&&button.rectangle[2]>0&&button.rectangle[3]>0;
        });
        bf::demand(briefing!=frontLayout.buttons.end(),"No briefing Continue button");
        [self clickFront:center(*briefing)];
        auto renderer=self.renderer;
        bf::demand(renderer->remoteLevel&&renderer->spawnMenu.visible&&renderer->spawnMap.panelReady()&&
            renderer->remoteLevel->deploymentStateReady(),"Ready did not immediately open a prepared deployment screen");
        auto world=renderer->remoteLevel->remoteWorld();
        auto player=world->localPlayer();
        auto click=[&](const auto& predicate){
            const auto frame=[renderer menuFrame];
            const auto it=std::find_if(frame.buttons.begin(),frame.buttons.end(),predicate);
            bf::demand(it!=frame.buttons.end(),"Requested deployment button is unavailable");
            [renderer menuClick:center(*it) button:1];
        };
        auto deploy=[&](int slot){
            wait("waiting for deployment map",[&]{return renderer->spawnMenu.visible&&renderer->spawnMap.panelReady();},45);
            if(!renderer->kitProfile.teams.count(renderer->remoteLevel->menuPlayer().team)){
                click([](const auto& row){return row.selectedTeam>0;});
                wait("waiting for team assignment",[&]{return renderer->kitProfile.teams.count(renderer->remoteLevel->menuPlayer().team)>0;},10);
            }
            const auto team=renderer->remoteLevel->menuPlayer().team;
            const auto kit=renderer->kitProfile.teams.at(team).at(slot).objectTemplate;
            // Team affiliation can precede the first spawn-manager sample. On Midway
            // even carrier groups initially have a map position of (0,0).
            size_t liveSamples=0,eligible=0;int chosen=0;
            try{
                wait("waiting for a selectable friendly marker",[&]{
                    liveSamples=renderer->remoteLevel->spawnPoints().networkState().samples;
                    if(!liveSamples)return false;
                    eligible=0;
                    for(const auto& group:renderer->remoteLevel->spawnGroups()){
                        if(!group.active||group.team!=team||!group.id)continue;
                        ++eligible;
                        const auto point=bf::originalGameplayMapMarker(renderer->spawnMap,renderer->gameplayMap,group.position,true,false);
                        if(!renderer->spawnMap.screenToMap(point))continue;
                        [renderer menuClick:point button:1];
                        if(renderer->spawnMenu.chosenGroup==group.id){chosen=group.id;return true;}
                    }
                    return false;
                },40);
            }catch(...){
                std::cout<<"Match: deployment state team "<<team<<", spawn manager samples "<<liveSamples
                    <<", active friendly groups "<<eligible<<std::endl;
                throw;
            }
            std::cout<<"Match: clicked spawn group "<<chosen<<" for team "<<team<<std::endl;
            click([&](const auto& row){return row.selectedKit==slot;});
            click([](const auto& row){return row.action=="Kit/DoneSpawnInterface";});
            std::cout<<"Match: requested "<<kit<<std::endl;
            wait("waiting for server to deploy "+kit,[&]{return player->alive()&&world->controlMap()==bf::RemoteControlMap::Infantry&&
                renderer->remoteHud.hasSoldierWeapon&&renderer->remoteHud.heldKit;},90);
            const auto& hud=renderer->remoteHud;
            std::cout<<"Match: deployed "<<hud.heldKit->objectTemplate<<" holding "<<hud.soldierAmmo.templateName<<std::endl;
            bf::demand(hud.heldKit->objectTemplate==kit,"Server-equipped kit differs from the class clicked");
        };
        deploy(4);
        if(target.host=="127.0.0.1"&&std::getenv("OPENBF42_TEST_MOVEMENT_DIR")){
            auto menu=[self gameMenu];auto item=[menu itemWithTitle:@"Mark Online Movement Issue"];
            bf::demand(item&&[self validateMenuItem:item],"Movement recording is unavailable after local deployment");
            [menu performActionForItemAtIndex:[menu indexOfItem:item]];
        }
        const auto body=player->identity().defaultVehicle();
        if(target.host=="127.0.0.1")if(const char* directory=std::getenv("OPENBF42_CHECK_REMOTE_SOLDIER_DRAW")){
            const bf::ObjectTemplateDeclaration* soldierType=nullptr;
            world->visitObjects([&](auto& node,const auto& type){if(&node==body)soldierType=&type;});
            bf::demand(soldierType&&soldierType->soldierSkeleton,"Missing deployed soldier template for remote render check");
            const auto& states=*soldierType->soldierSkeleton->animations;
            const int run=states.find("Lb_RunForward");bf::demand(run>=0,"Installed soldier has no running animation");
            unsigned width=0;while((uint64_t(1)<<width)<=states.states.size())++width;
            const auto origin=body->worldPosition()+bf::V3{0,20,0};
            const auto savedCamera=renderer->snapshotCamera;
            renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(origin+bf::V3{0,1,-6},origin+bf::V3{0,1,0}));
            auto capture=[&](const char* name){
                auto file=std::filesystem::path(directory)/name;[renderer snapshot:[NSString stringWithUTF8String:file.c_str()] width:800 height:600];
            };
            capture("empty.png");
            constexpr uint16_t peerId=62400;
            bf::demand(!world->network().objects().count(peerId),"Fixture peer ID is already occupied");
            world->applyEvent(bf::net::ServerCreateObjectEvent{soldierType->id(),peerId,bf::net::ServerCreateObjectEvent::Transform{
                {origin.x-1,origin.y,origin.z},{0,90,0}}});
            auto motion=[&](unsigned tick,float x,bool first){
                bf::net::NetworkBitWriter bits(32);bits.writeUnsigned(0x21,14);bits.writeBool(false);bits.writeUnsigned(0,2);
                for(float value:{x,origin.y,origin.z}){uint32_t raw;std::memcpy(&raw,&value,sizeof raw);bits.writeUnsigned(raw,32);}
                bits.writeUnsigned(run,width);
                bf::net::NetworkGhostBatch batch;batch.simulationFrame=tick;
                batch.records.push_back({bf::net::NetworkGhostRecord::Action::Update,peerId,first,{bits.bytes(),bits.bitSize()}});
                world->applyGhosts(batch);
            };
            motion(90,origin.x-1,true);motion(96,origin.x+1,false);
            [renderer prepareRemoteModels];
            for(unsigned i=0;i<3;++i){
                world->predict(3100.f+float(i)*100);
                renderer->remoteInfantryView=world->updateLocalInfantryView(1.f/30);
                capture(std::array<const char*,3>{"left.png","middle.png","right.png"}[i]);
            }
            world->applyEvent(bf::net::ServerDestroyObjectEvent{peerId});world->finishObjectUpdate();
            renderer->snapshotCamera=savedCamera;
        }
        const bf::SoldierNetworkable151* component=nullptr;
        for(const auto& [id,object]:world->network().objects())if(object==body)
            component=world->network().descriptors().at(id)->rootNetworkable().soldier();
        bf::demand(component,"Missing server soldier control sample");
        auto key=[&](unsigned short code,NSString* characters,bool down){
            auto event=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0 timestamp:0
                windowNumber:self.window.windowNumber context:nil characters:characters charactersIgnoringModifiers:characters isARepeat:NO keyCode:code];
            if(down)[self keyDown:event];else [self keyUp:event];
        };
        auto pace=[&](double duration){auto start=Clock::now();wait("playing infantry",[&]{return std::chrono::duration<double>(Clock::now()-start).count()>=duration;},unsigned(duration)+5);};
        renderer->focused=true;renderer->mouseCaptured=true;
        const auto original=component->controlBaseline().position;
        const auto oldAck=world->lastConfirmedInput();
        std::vector<double> intervals;
        size_t intermediateFrames=0,stationarySimulationFrames=0;
        std::optional<bf::V3> previousBody,previousEye;
        bool heardLocalFootstep=false;
        auto last=Clock::now();const auto started=last;
        key(13,@"w",true);
        wait("walking in first person",[&]{
            auto now=Clock::now();
            if(target.host=="127.0.0.1"&&renderer->remoteSounds&&player->alive()&&player->identity().defaultVehicle()==body){
                if(!renderer->remoteSounds->audibleSources(*body,2).empty())heardLocalFootstep=true;
            }
            if(now-last>std::chrono::milliseconds(1)){
                intervals.push_back(std::chrono::duration<double,std::milli>(now-last).count());
                bf::M4 camera;
                if(player->alive()&&player->identity().defaultVehicle()==body&&world->cameraTransform(camera,0,true)){
                    const auto pos=body->worldPosition(),eye=camera.columns[3].xyz;
                    if(previousBody&&previousEye&&simd_distance(pos,*previousBody)<.00001f){
                        ++stationarySimulationFrames;
                        if(simd_distance(eye,*previousEye)>.00001f)++intermediateFrames;
                    }
                    previousBody=pos;previousEye=eye;
                }
            }
            last=now;return std::chrono::duration<double>(now-started).count()>=1.2;
        },8);
        key(13,@"w",false);
        if(target.host=="127.0.0.1"){
            bf::demand(heardLocalFootstep,"The deployed player made no audible footsteps while walking");
            std::cout<<"Match: deployed player produced audible running footsteps"<<std::endl;
        }
        if(!intervals.empty()){
            std::sort(intervals.begin(),intervals.end());
            std::cout<<"Match: walking frame interval median "<<intervals[intervals.size()/2]<<" ms, p95 "
                <<intervals[(intervals.size()-1)*95/100]<<" ms, samples "<<intervals.size()<<", eye advanced between ticks "<<intermediateFrames<<"/"<<stationarySimulationFrames<<std::endl;
        }
        wait("waiting for acknowledged walking",[&]{
            return player->alive()&&player->identity().defaultVehicle()==body&&world->lastConfirmedInput()!=oldAck&&
                component->controlBaseline().position!=original;
        },8);
        std::cout<<"Match: server confirmed walking"<<std::endl;
        auto fire=[&](bool down){
            auto event=[NSEvent mouseEventWithType:down?NSEventTypeLeftMouseDown:NSEventTypeLeftMouseUp location:NSZeroPoint
                modifierFlags:0 timestamp:0 windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:down?1:0];
            if(down)[self mouseDown:event];else [self mouseUp:event];
        };
        if(player->alive()){
            [renderer menuEnter];
            wait("opening live deployment menu",[&]{return renderer->spawnMenu.visible&&renderer->spawnMap.panelReady();},8);
            click([](const auto& row){return row.action=="Suicide/Suicide";});
        }
        wait("waiting for server-confirmed death",[&]{return !player->alive();},15);
        deploy(1);
        renderer->focused=true;renderer->mouseCaptured=true;
        const int full=renderer->remoteHud.soldierAmmo.currentAmmo;
        fire(true);pace(.18);fire(false);pace(.7);
        const int fired=renderer->remoteHud.soldierAmmo.currentAmmo;
        key(15,@"r",true);pace(.14);key(15,@"r",false);pace(5);
        const int loaded=renderer->remoteHud.soldierAmmo.currentAmmo;
        std::cout<<"Match: ammo before fire / after fire / after reload "<<full<<" / "<<fired<<" / "<<loaded<<std::endl;
        bf::demand(fired<full&&loaded>fired,"Fire and reload did not both change the displayed magazine");
        std::cout<<"Match: completed two infantry lives"<<std::endl;
        if(target.host=="127.0.0.1"&&std::getenv("OPENBF42_AUDIT_FRAME_FAILURE172")){
            // Exercise both sides of the actual display callback, including encoder cleanup.
            const bool drawing=std::string_view(std::getenv("OPENBF42_AUDIT_FRAME_FAILURE172"))=="drawing";
            const std::string expected=drawing?"Remote drawing failed: Invalid water view range":
                "Remote simulation failed: Invalid water animation time";
            if(drawing)renderer->startupWorldFieldOfView=3.2f;
            else renderer->previous=Clock::now()+std::chrono::seconds(2);
            [renderer drawInMTKView:self];
            bf::demand(!bridge->isOpen(generation)&&bridge->error(generation).find(expected)!=std::string::npos,
                "Display callback lost the failure or left the session running");
            [renderer drawInMTKView:self];
            const auto end=Clock::now()+std::chrono::seconds(5);
            while(frontServerConnecting&&Clock::now()<end)
                [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.012]];
            bf::demand(frontMenu&&frontPage==bf::RetailFrontPage::Internet&&!frontServerConnecting&&
                frontServerNotice.find(expected)!=std::string::npos,
                "A failed multiplayer frame did not return to the server browser with its cause");
            std::cout<<"Match: display callback returned to the server browser with its cause"<<std::endl;
        }
    }catch(...){
        [self cancelFrontServerWork];
        if(frontConnectionWorker)dispatch_group_wait(frontConnectionWorker,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC));
        throw;
    }
    [self cancelFrontServerWork];
    if(frontConnectionWorker)dispatch_group_wait(frontConnectionWorker,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC));
}
