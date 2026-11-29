// SPDX-License-Identifier: GPL-3.0-or-later
if(std::getenv("OPENBF42_AUDIT_TERRAIN177"))auditTerrainDraws(renderer,output);
if(std::getenv("OPENBF42_AUDIT_ACCURACY175")){
    const bool captured=renderer->mouseCaptured,focused=renderer->focused;
    renderer->mouseCaptured=true;renderer->focused=true;
    auto keyEvent=[&](unsigned short code,NSString* characters,bool down){
        auto key=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0
            timestamp:0 windowNumber:self.window.windowNumber context:nil characters:characters charactersIgnoringModifiers:characters isARepeat:NO keyCode:code];
        if(down)[self keyDown:key];else [self keyUp:key];
    };
    auto step=[&](unsigned ticks){for(unsigned i=0;i<ticks;++i)[renderer updateRemoteMenu:1.f/30];};
    auto extent=[&](NSString* label){
        auto path=[output.stringByDeletingPathExtension stringByAppendingString:label];
        [renderer snapshot:path width:1280 height:900];return checkReticle(path,bf::CrosshairType::Crosshair);
    };
    step(25);
    const auto idle=renderer->remoteHud.crosshairDeviation;
    bf::demand(idle.has_value(),"Selected rifle lacks a baseline crosshair deviation");
    const int settledSize=extent(@"-rifle-settled.png");
    keyEvent(13,@"w",true);step(12);
    const auto running=renderer->remoteHud.crosshairDeviation;
    keyEvent(13,@"w",false);
    bf::demand(running&&*running>*idle,"Moving on foot did not widen the multiplayer rifle's actual deviation");
    const int runningSize=extent(@"-rifle-moving.png");
    step(90);
    const auto rested=renderer->remoteHud.crosshairDeviation;
    const int restoredSize=extent(@"-rifle-restored.png");
    bf::demand(rested&&*rested==*idle&&runningSize>settledSize&&restoredSize==settledSize,
        "Deployed rifle reticle failed to open while moving and return to its original width at rest");
    std::cout<<"Remote rifle: idle/moving/restored deviation "<<*idle<<"/"<<*running<<"/"<<*rested
        <<" rendered extent "<<settledSize<<"/"<<runningSize<<"/"<<restoredSize<<" pixels"<<std::endl;
    const auto startHeight=soldier->worldPosition().y;
    keyEvent(49,@" ",true);step(1);keyEvent(49,@" ",false);step(3);
    const auto jump=renderer->remoteHud.crosshairDeviation;
    const auto rise=soldier->worldPosition().y-startHeight;
    const int jumpSize=extent(@"-rifle-jump.png");
    std::cout<<"Remote rifle jump: rise "<<rise<<" metres, deviation "<<jump.value_or(-1)<<" extent "<<jumpSize<<std::endl;
    bf::demand(rise>0&&jump&&*jump>*idle&&jumpSize>settledSize,"A supported jump failed to open the deployed rifle reticle");
    step(100);
    renderer->mouseCaptured=captured;renderer->focused=focused;
}
if(std::getenv("OPENBF42_AUDIT_THROW175")){
    const bool captured=renderer->mouseCaptured,focused=renderer->focused;
    renderer->mouseCaptured=true;renderer->focused=true;
    const auto* life=world->soldierLife(*soldier);
    const auto previous=life->field3c8;
    auto find=std::find_if(life->weapons.begin(),life->weapons.end(),[&](auto* item){
        const auto* gun=world->simpleOwner(*item)->firearm();
        return gun&&gun->handHeld&&!gun->linked&&gun->source.fire.magazineType==0&&
            gun->source.fire.fireDelay>0&&gun->source.fire.hideDuringFireTime>0&&gun->source.inputFire==8;
    });
    bf::demand(find!=life->weapons.end(),"Deployed kit needs an authored delayed throw");
    auto* thrown=*find;auto& gun=*world->simpleOwner(*thrown)->firearm();
    const int slot=gun.source.hand.itemIndex;
    bf::demand(slot>=1&&slot<=6,"Last-round gameplay fixture needs a bound inventory slot");
    constexpr unsigned short codes[]={18,19,20,21,23,22};
    NSString* digit=[NSString stringWithFormat:@"%d",slot];
    for(bool down:{true,false}){
        auto key=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0
            timestamp:0 windowNumber:self.window.windowNumber context:nil characters:digit charactersIgnoringModifiers:digit isARepeat:NO keyCode:codes[slot-1]];
        if(down)[self keyDown:key];else [self keyUp:key];
    }
    bf::demand(waitFor([&]{return renderer->remoteInfantryView.weapon==thrown&&!renderer->remoteHud.selectingWeapon;}),
        "The equipped grenade never appeared in first person");
    unsigned corrections=0;
    for(const auto& [_,descriptor]:world->network().descriptors())for(const auto& group:descriptor->properties())for(const auto& ref:group){
        auto* property=dynamic_cast<bf::FirearmNetworkable151*>(ref.vehiclePart());
        if(!property||ref.associatedObject()!=thrown)continue;
        bf::net::NetworkBitWriter data(16);data.writeUnsigned(3,2);
        for(int maximum:{gun.source.fire.magazineSize,gun.source.fire.magazines}){
            unsigned width=0;while(((uint64_t(1)<<width)-1)<uint32_t(maximum)+2u)++width;
            data.writeUnsigned(2,width); // signed network count + 1, one round and one magazine
        }
        bf::net::NetworkBitReader packet(data.bytes().data(),data.bytes().size(),data.bitSize());
        property->receive(packet,0,true);++corrections;
    }
    bf::demand(corrections==1&&gun.predicted&&gun.magazines.front()==1,"Grenade did not receive its last server round");
    const auto before=gun.predicted->firearms().fireSerial();
    auto primary=[&](bool down){
        auto event=[NSEvent mouseEventWithType:down?NSEventTypeLeftMouseDown:NSEventTypeLeftMouseUp location:NSZeroPoint
            modifierFlags:0 timestamp:0 windowNumber:self.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:down?1:0];
        if(down)[self mouseDown:event];else [self mouseUp:event];
    };
    primary(true);[renderer updateRemoteMenu:1.f/30];primary(false);
    bf::demand(waitFor([&]{return gun.predicted->firearms().fireSerial()>before&&life->field3c8!=unsigned(slot)&&
        renderer->remoteInfantryView.weapon==life->inventory.at(life->field3c8);}),
        "Throwing the final grenade failed to return the deployed player to a loaded weapon");
    std::cout<<"Remote last grenade thrown; original kit selected "<<renderer->remoteHud.soldierAmmo.templateName<<std::endl;
    bf::demand(life->field3c8==previous,"Installed engineer did not reselect the rifle");
    renderer->mouseCaptured=captured;renderer->focused=focused;
}
if(std::getenv("OPENBF42_AUDIT_CLIPPING175")){
    const auto save=renderer->snapshotCamera;
    const auto eye=soldier->worldPosition();
    auto compare=[&](NSString* suffix,bf::V3 from,bf::V3 toward){
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(from,toward));
        auto draw=[&](NSString* state){
            auto path=[[output.stringByDeletingPathExtension stringByAppendingString:suffix] stringByAppendingString:state];
            [renderer snapshot:path width:960 height:640 worldOnly:YES];
            return [NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:path]];
        };
        renderer->auditDisableRigidCulling=true;auto before=draw(@"-all.png");
        const auto available=renderer->rigidBatchesDrawn;
        renderer->auditDisableRigidCulling=false;auto after=draw(@"-clipped.png");
        const auto submitted=renderer->rigidBatchesDrawn,removed=renderer->rigidBatchesCulled;
        bf::demand(before&&after&&before.bytesPerRow==after.bytesPerRow&&before.pixelsHigh==after.pixelsHigh&&
            std::memcmp(before.bitmapData,after.bitmapData,before.bytesPerRow*before.pixelsHigh)==0,
            "Withholding offscreen rigid draws changed visible pixels");
        bf::demand(removed>0&&submitted+removed==available,"No offscreen rigid geometry eliminated by the renderer");
        std::cout<<"Remote rigid draws "<<suffix.UTF8String<<": "<<submitted<<"/"<<available<<" submitted; same image"<<std::endl;
    };
    compare(@"-ground",eye+bf::V3{0,2,0},eye+bf::V3{12,2,6});
    compare(@"-airfield",eye+bf::V3{0,120,-90},eye+bf::V3{32,0,0});
    renderer->snapshotCamera=save;
}
if(std::getenv("OPENBF42_AUDIT_FLIGHT175")){
    uint16_t id=0;bf::ObjectNode* plane=nullptr;
    for(const auto& [number,object]:world->network().objects()){
        auto* owner=world->simpleOwner(*object);
        if(owner&&!object->parent&&bf::canonical(owner->definition()->name)=="corsair"){id=number;plane=object;break;}
    }
    bf::demand(plane,"Airborne gameplay fixture needs a server-announced Corsair");
    auto savedSoldier=soldier->worldTransform(),parked=plane->worldTransform();
    const bool focus=renderer->focused,capture=renderer->mouseCaptured;
    renderer->focused=true;renderer->mouseCaptured=true;
    world->applyEvent(bf::net::ServerSetVehicleEvent{uint8_t(player->identity().id()),id,false});
    bf::demand(player->controlState().controlled==plane,"Server seat grant did not select the pilot");
    bf::net::NetworkGhostBatch release;release.simulationFrame=450;
    release.records.push_back({bf::net::NetworkGhostRecord::Action::Deactivate,id,false,{}});
    world->applyGhosts(release);
    [renderer updateRemoteMenu:1.f/30];
    const auto& actions=player->identity().actions().queuedActions();
    bf::demand(!actions.empty()&&actions.back().index,"Pilot has no numbered input to confirm");
    bf::V3 start={renderer->extent*.37f,renderer->sea+300.f,renderer->extent*.38f};
    const auto forward=parked.columns[2].xyz;
    bf::flightfixture::correct(*world,id,release.simulationFrame,*actions.back().index,start,forward*55.f);
    // Render actual game frames for ~1s with one sparse authoritative sample.
    // Compare camera progress within a tick as well as motion of the fixed body.
    std::unique_ptr<bf::flightfixture176::Traffic> traffic;
    if(std::getenv("OPENBF42_AUDIT_TRAFFIC176"))
        traffic=std::make_unique<bf::flightfixture176::Traffic>(*world,*plane,id,*soldier,
            bf::V3(savedSoldier.columns[3].xyz),renderer->terrain,std::stoul(kitTemplate));
    auto motion=[&](int dx,int dy){
        auto raw=CGEventCreateMouseEvent(nullptr,kCGEventMouseMoved,CGPointZero,kCGMouseButtonLeft);
        CGEventSetIntegerValueField(raw,kCGMouseEventDeltaX,dx);
        CGEventSetIntegerValueField(raw,kCGMouseEventDeltaY,dy);
        auto event=[NSEvent eventWithCGEvent:raw];
        bf::demand(event.deltaX==dx&&event.deltaY==dy,"Fixture did not produce the requested native mouse motion");
        [self mouseMoved:event];CFRelease(raw);
    };
    auto sampleView=[&](const char* name){
        std::optional<bf::M4> previous;
        bf::V3 previousHull{};
        unsigned between=0,smooth=0,frames=0,fixed=0;
        const auto first=plane->worldPosition();
        const auto initialPose=plane->worldTransform();
        std::optional<uint32_t> lastInput;
        float maxRotation=0;
        const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(1250);
        while(frontServerConnecting&&std::chrono::steady_clock::now()<until){
            advance();bf::M4 camera;
            if(traffic){
                const auto sequence=player->identity().actions().nextIndex().value()-1;
                traffic->observe(sequence);
                if(lastInput!=sequence){
                    // Keep steering with real AppKit reports during the delayed updates.
                    motion((sequence/12)%2?5:-5,-1);lastInput=sequence;
                }
                maxRotation=std::max(maxRotation,bf::flightfixture176::maxAngle(initialPose,plane->worldTransform()));
            }
            bf::demand(world->cameraTransform(camera,0,true),"Aircraft lost its camera between server samples");
            auto hull=plane->worldPosition();
            if(previous){
                if(simd_equal(hull,previousHull)){
                    ++between;if(simd_distance(camera.columns[3].xyz,previous->columns[3].xyz)>.0001f)++smooth;
                }else ++fixed;
            }
            previous=camera;previousHull=hull;++frames;
        }
        const auto distance=simd_dot(previousHull-first,forward);
        std::cout<<"Remote Corsair "<<name<<": "<<frames<<" frames, "<<fixed<<" changing hull samples, "<<smooth<<"/"<<between
            <<" changing between-tick views, forward distance "<<distance<<", peak rotation "<<maxRotation<<" degrees"<<std::endl;
        if(traffic)bf::demand(maxRotation>.2f,"Pilot did not turn during the full-room delayed corrections");
        bf::demand(frontServerConnecting&&fixed>=8&&distance>15.f,"Pilot hull froze between authoritative flight updates");
        bf::demand(between>=6&&smooth*4>=between*3,"Aircraft camera froze between fixed simulation updates");
        return previous->columns[3].xyz;
    };
    if(std::getenv("OPENBF42_AUDIT_MOUSE176")){
        auto& queue=player->identity().actions();
        auto verify=[&](unsigned count,int dx,int dy){
            const auto first=queue.nextIndex().value();
            motion(dx,dy);[renderer updateRemoteMenu:double(count)/30.0];
            const auto& cfg=renderer->airViewSettings;
            const float mouseSeconds=float(double(count)/30.0);
            const auto expected=bf::originalAiPlayerAction(renderer->gameplayBindings.sample("Air",
                renderer->deviceHeld,{},bf::soldierMouseAxis(float(dx),mouseSeconds,cfg.mouseSensitivity,false),
                bf::soldierMouseAxis(float(dy),mouseSeconds,cfg.mouseSensitivity,cfg.invert)));
            bf::demand(queue.nextIndex().value()-first==count,"Input batch did not produce the scheduled pilot frames");
            unsigned seen=0;
            for(const auto& action:queue.queuedActions()){
                if(!action.index||int32_t(*action.index-first)<0)continue;
                if(action.payload.axes!=expected.axes)
                    std::cout<<"Pilot mouse input "<<*action.index<<": axis values "
                        <<action.payload.axes[1]<<"/"<<action.payload.axes[2]<<" expected "
                        <<expected.axes[1]<<"/"<<expected.axes[2]<<std::endl;
                bf::demand(action.payload.axes==expected.axes,"Pilot mouse rate changed when several inputs were due together");
                ++seen;
            }
            bf::demand(seen==count,"Missing numbered native pilot samples");
        };
        // Generate a real acquisition report explicitly so the following
        // motion checks do not depend on a physical mouse moving during QA.
        ignoreAcquireMotion=YES;motion(48,32);
        bf::demand(simd_equal(renderer->remoteMouseDelta,bf::V2{}),"Cursor acquisition moved the pilot controls");
        verify(1,2,-3);verify(3,6,-9);verify(1,0,0);
        const auto first=queue.nextIndex().value();
        renderer->previous=std::chrono::steady_clock::now()-std::chrono::milliseconds(410);
        [renderer updateMovement];
        bf::demand(queue.nextIndex().value()-first==1,"Stalled frame replayed obsolete vehicle controls");
        std::cout<<"Remote pilot mouse: identical axes for single and three-tick batches, then neutral; 410ms stall resynchronized to one input"<<std::endl;
    }
    sampleView("cockpit");
    [renderer snapshot:[output.stringByDeletingPathExtension stringByAppendingString:@"-flying.png"] width:1280 height:900];
    auto cycle=[&](bool down){
        auto event=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0
            timestamp:0 windowNumber:self.window.windowNumber context:nil characters:@"c" charactersIgnoringModifiers:@"c" isARepeat:NO keyCode:8];
        if(down)[self keyDown:event];else [self keyUp:event];
    };
    auto* camera=world->simpleOwner(*player->controlState().selectedCamera)->camera();
    for(int i=0;i<2&&camera->viewMode==3;++i){
        cycle(true);[renderer updateRemoteMenu:1.f/30];cycle(false);[renderer updateRemoteMenu:1.f/30];
    }
    bf::demand(camera->viewMode==12,"Cycling the pilot camera did not select the authored chase view");
    const auto chaseEye=sampleView("chase");
    if(traffic&&std::getenv("OPENBF42_AUDIT_MESH_POSES178")){
        // Use identical live objects and render time for both traversals.
        auto benchmark=[&]{
            std::vector<std::pair<bf::ObjectNode*,bf::M4>> reference;
            world->visitMeshes([&](auto& object,const auto&){reference.emplace_back(&object,world->displayTransform(object));},true);
            size_t index=0;
            world->visitDisplayedMeshes([&](auto& object,const auto&,const bf::M4& pose){
                bf::demand(index<reference.size()&&reference[index].first==&object&&simd_equal(pose,reference[index].second),
                    "Shared ancestor changed a displayed mesh pose or its draw order");
                ++index;
            });
            bf::demand(index==reference.size()&&index>100,"Full-room mesh benchmark lacks the visible population");
            auto elapsed=[&](bool reuse){
                volatile float sum=0;
                const auto begin=std::chrono::steady_clock::now();
                for(int n=0;n<24;++n){
                    if(reuse)world->visitDisplayedMeshes([&](auto&,const auto&,const bf::M4& pose){sum+=pose.columns[3].x;});
                    else world->visitMeshes([&](auto& obj,const auto&){sum+=world->displayTransform(obj).columns[3].x;},true);
                }
                return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count()/24.;
            };
            std::array<double,7> direct{},cached{};
            for(unsigned i=0;i<direct.size();++i){
                if(i%2){cached[i]=elapsed(true);direct[i]=elapsed(false);}
                else {direct[i]=elapsed(false);cached[i]=elapsed(true);}
            }
            std::sort(direct.begin(),direct.end());std::sort(cached.begin(),cached.end());
            std::cout<<"Remote visible meshes: "<<index<<" identical poses and draw order, median traversal "
                <<direct[3]<<" -> "<<cached[3]<<" us"<<std::endl;
        };
        benchmark();
    }
    if(traffic){
        std::cout<<"Remote full room: 64 players, "<<traffic->deliveries<<" pilot corrections delayed by three inputs; largest hull correction "
            <<traffic->maxHullCorrection<<" metres, "<<traffic->maxCorrectionInTicks<<" ticks of flight"<<std::endl;
        bf::demand(traffic->maxCorrectionInTicks<.5f,"A delayed correction jumped more than half a tick of uninterrupted flight");
        bf::demand(traffic->deliveries>=15,"Full-room session received too few delayed pilot updates");
        traffic->leave();
    }
    bf::demand(simd_distance(chaseEye,plane->worldPosition())>5.f,"Chase camera failed to follow behind the plane");
    [renderer snapshot:[output.stringByDeletingPathExtension stringByAppendingString:@"-chase.png"] width:1280 height:900];
    world->applyEvent(bf::net::ServerExitVehicleEvent{uint8_t(player->identity().id()),false});
    plane->setRootAbsoluteTransformation(parked);soldier->setRootAbsoluteTransformation(savedSoldier);
    renderer->focused=focus;renderer->mouseCaptured=capture;[renderer updateRemoteMenu:0];
}
