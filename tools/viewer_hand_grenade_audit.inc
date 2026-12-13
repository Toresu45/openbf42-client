// SPDX-License-Identifier: GPL-3.0-or-later
// Native Cocoa input -> live weapon -> Metal presentation. Fixture-only
// component subtraction measures actual rendered pixels without changing game
// data, advancing clocks between paired captures or synthesizing an explosion.
static void auditHandGrenade(Renderer* renderer,NSString* prefix) {
    renderer->kitInteraction.selectedKit=3;
    [renderer togglePhysicsPreview];
    bf::demand(renderer->previewProblem.empty()&&renderer->physicsPreview&&renderer->jeepWorld,
        "Grenade viewer fixture failed to initialize");
    bf::demand(renderer->vehicleAudio&&renderer->audioProblem.empty(),"Grenade audit requires working native audio");
    auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;
    bf::V3 origin={renderer->extent*.65f,0,renderer->extent*.59f};
    origin.y=renderer->terrain.facetedCollisionSurfaceAt(origin.x,origin.z).height+1;
    bf::demand(renderer->scene.canOccupy(origin,.35f,1.8f),"Grenade fixture origin is obstructed");
    auto position=[&](bf::V3 p){
        auto pose=soldier.state().object.worldTransform();pose.columns[3].xyz=p;
        soldier.respawn(pose,{0,0,0});
        if(auto* inventory=world.soldierInventory())soldier.setActiveItemAnimation(inventory->itemName());
    };
    position(origin);
    // Keep the observing soldier away from the measured blast after completing
    // the held-weapon captures. This teleport belongs only to the audit.
    std::optional<bf::V3> refuge;
    for(float distance:{40.f,60.f,80.f})for(float dz:{0.f,20.f,-20.f}){
        bf::V3 candidate=origin+bf::V3{distance,0,dz};
        candidate.y=renderer->terrain.facetedCollisionSurfaceAt(candidate.x,candidate.z).height+1;
        if(!refuge&&candidate.y>renderer->sea+2&&renderer->scene.canOccupy(candidate,.35f,1.8f))refuge=candidate;
    }
    bf::demand(bool(refuge),"Grenade audit has no clear observer refuge");
    TerrainView* view=[[TerrainView alloc] initWithFrame:NSMakeRect(0,0,1280,900) device:renderer->device];
    view.paused=YES;view.renderer=renderer;renderer->mouseCaptured=true;renderer->focused=true;
    auto key=[&](unsigned short code,NSString* character){
        auto e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
            windowNumber:0 context:nil characters:character charactersIgnoringModifiers:character isARepeat:NO keyCode:code];
        [view keyDown:e];
    };
    auto mouse=[&](bool down,bool alternate){
        // AppKit's convenience factory leaves buttonNumber at zero even for a
        // synthetic right-mouse type. Preserve the actual native button field.
        auto type=alternate?(down?kCGEventRightMouseDown:kCGEventRightMouseUp):
            (down?kCGEventLeftMouseDown:kCGEventLeftMouseUp);
        auto native=CGEventCreateMouseEvent(nullptr,type,CGPointZero,alternate?kCGMouseButtonRight:kCGMouseButtonLeft);
        bf::demand(native!=nullptr,"Cannot create native grenade mouse event");
        auto e=[NSEvent eventWithCGEvent:native];CFRelease(native);
        bf::demand(e&&e.buttonNumber==(alternate?1:0),"Native grenade event has the wrong mouse button");
        if(alternate){if(down)[view rightMouseDown:e];else [view rightMouseUp:e];}
        else {if(down)[view mouseDown:e];else [view mouseUp:e];}
    };
    auto frame=[&](unsigned count=1){
        for(unsigned n=0;n<count;++n){
            renderer->previous=std::chrono::steady_clock::now()-std::chrono::microseconds(33334);
            [renderer updateMovement];[renderer updateSoldierModels];
            world.finishCameraFrame(renderer->cameraFrameSeconds);soldier.finishAnimationFrame();[renderer finishSoldierModelFrame];
            bf::demand(renderer->previewProblem.empty()&&soldier.stoppedReason().empty()&&!soldier.dead(),
                ("Grenade native frame failed: "+renderer->previewProblem+" "+soldier.stoppedReason()).c_str());
            bf::demand(renderer->particles&&renderer->particleProblem.empty(),
                ("Grenade native particles failed: "+renderer->particleProblem).c_str());
            bf::demand(renderer->vehicleAudio&&renderer->audioProblem.empty(),
                ("Grenade native audio failed: "+renderer->audioProblem).c_str());
            renderer->particles->sprites(renderer->snapshotCamera.value_or(world.playerCamera(soldier)));
        }
    };
    auto path=[&](const std::string& name){return [prefix stringByAppendingFormat:@"-%s.png",name.c_str()];};
    auto difference=[&](NSString* actual,NSString* removed){
        auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:actual]];
        auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:removed]];
        bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32&&a.pixelsWide==b.pixelsWide&&a.pixelsHigh==b.pixelsHigh,
            "Invalid grenade audit image pair");
        size_t pixels=0;
        for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
            auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;
            pixels+=p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2];
        }
        return pixels;
    };
    auto heldPixels=[&](const std::string& label){
        auto* inventory=world.soldierInventory();bf::demand(inventory&&inventory->selectedItem(),"Grenade item vanished");
        auto found=renderer->handheldModels.find(bf::canonical(inventory->itemName()));
        bf::demand(found!=renderer->handheldModels.end()&&!found->second->geometry.empty(),"Authored held grenade model missing");
        const auto serial=soldier.visualFrames();const float phase=soldier.upperAnimation()->phase;
        [renderer snapshot:path(label) width:1280 height:900];
        auto saved=std::move(found->second->geometry);
        [renderer snapshot:path(label+"-no-held-weapon") width:1280 height:900];
        found->second->geometry=std::move(saved);
        bf::demand(soldier.visualFrames()==serial&&soldier.upperAnimation()->phase==phase,"Paired grenade captures advanced animation");
        return difference(path(label),path(label+"-no-held-weapon"));
    };
    struct Result {
        std::string input,effect;
        size_t held=0,hidden=0,returned=0,projectile=0,explosion=0,starts=0,ends=0,stops=0;
        size_t weaponSounds=0,effectSounds=0,explosionEmitters=0,audioFrames=0;
        uint32_t launchFrames=0;
        float strength=1;
        uint32_t effectMaterial=UINT32_MAX;
    };
    Result* active=nullptr;std::optional<bf::V3> burst;
    auto present=world.weaponEvent;auto sound=world.weaponSound;
    world.weaponEvent=[&](const bf::VehicleWeaponEvent& e){
        const auto emitters=renderer->particles?renderer->particles->activeEmitters():0;
        if(active){
            using Kind=bf::VehicleWeaponEvent::Kind;
            if(e.kind==Kind::ProjectileStart)++active->starts;
            if(e.kind==Kind::ProjectileStop)++active->stops;
            if(e.kind==Kind::EndEffect){
                ++active->ends;burst=e.world.columns[3].xyz;active->effectMaterial=e.targetMaterial;
                bf::demand(e.attackerMaterial==205&&e.effectSelectionAngle==1,"Grenade bypassed material end-effect dispatch");
                active->effect=renderer->effectSounds.collisionTemplate(e.attackerMaterial,e.targetMaterial,e.effectSelectionAngle);
                bf::demand(!active->effect.empty(),"Grenade material matrix selected no explosion");
                active->effectSounds+=renderer->effectSounds.effect(active->effect).size();
            }
        }
        if(present)present(e);
        if(active&&e.kind==bf::VehicleWeaponEvent::Kind::EndEffect){
            const auto after=renderer->particles?renderer->particles->activeEmitters():0;
            std::cout<<"GRENADE_EFFECT input="<<active->input<<" template="<<active->effect
                <<" target_material="<<active->effectMaterial<<" emitters_before="<<emitters
                <<" emitters_after="<<after<<" sound_requests="<<active->effectSounds<<'\n';
            bf::demand(after>emitters,"Material explosion did not create original particle emitters");
            active->explosionEmitters+=after-emitters;
        }
    };
    world.weaponSound=[&](const bf::GameplaySoundEvent& e){
        if(active&&!e.stop)++active->weaponSounds;
        if(sound)sound(e);
    };
    struct Cleanup {std::function<void()> apply;~Cleanup(){apply();}};
    Cleanup cleanup{[&]{world.weaponEvent=present;world.weaponSound=sound;
        renderer->mouseCaptured=false;view.renderer=nil;}};
    frame(70);key(21,@"4");frame(60);
    bf::demand(world.soldierInventory()->selectedIndex()==4,"Native number4 failed to equip grenade");
    std::vector<Result> results;
    for(bool alternate:{false,true}){
        results.emplace_back();active=&results.back();active->input=alternate?"alternate":"primary";
        burst.reset();renderer->snapshotCamera.reset();position(origin);frame(40);
        const std::string label=active->input;
        auto* item=world.soldierInventory()->selectedItem();
        bf::demand(item&&item->definition().itemIndex==4&&item->firearms().hideRemaining()==0,"Grenade not ready for native input audit");
        active->held=heldPixels(label+"-held");bf::demand(active->held>0,"Held grenade contributed no rendered pixels");
        const auto shots=world.weaponShots(),audioStart=renderer->vehicleAudio->renderedFrames();
        mouse(true,alternate);
        if(alternate){
            frame(20);active->strength=item->firearms().heat();
            std::cout<<"GRENADE_CHARGE heat="<<active->strength<<" shots_before="<<shots
                <<" shots_after="<<world.weaponShots()<<" delayed="<<item->firearms().delayedFirePending()
                <<" primary_held="<<renderer->primaryMouseHeld<<" alternate_held="<<renderer->alternateMouseHeld<<'\n';
            bf::demand(active->strength>0&&active->strength<1&&world.weaponShots()==shots&&!item->firearms().delayedFirePending(),
                "Native alternate hold failed to charge without launching");
        }else frame();
        mouse(false,alternate);
        const auto pressedFrame=world.frames()-(alternate?0:1);
        for(unsigned n=0;n<40&&world.weaponShots()==shots;++n)frame();
        active->launchFrames=world.frames()-pressedFrame;
        bf::demand(world.weaponShots()==shots+1&&item->firearms().hideRemaining()>0,"Native mouse throw failed delayed launch/hide");
        active->hidden=heldPixels(label+"-hidden");bf::demand(active->hidden==0,"Thrown grenade remained visible in the hand");
        auto visuals=world.projectileVisuals();bf::demand(visuals.size()==1,"Grenade audit requires one launched projectile");
        const auto& projectile=renderer->weaponCatalog.projectiles.at(visuals.front().projectile);
        const auto center=visuals.front().world.columns[3].xyz;
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{.6f,.3f,-.8f},center));
        [renderer snapshot:path(label+"-projectile") width:1280 height:900];
        std::map<std::string,std::vector<NSUInteger>> counts;
        for(const auto& node:projectile.model.nodes)if(!node.mesh.empty()&&!counts.count(node.mesh))
            for(auto& batch:renderer->vehicleBatches.at(node.mesh)){counts[node.mesh].push_back(batch.count);batch.count=0;}
        [renderer snapshot:path(label+"-no-projectile") width:1280 height:900];
        for(const auto& [mesh,list]:counts)for(size_t i=0;i<list.size();++i)renderer->vehicleBatches.at(mesh)[i].count=list[i];
        active->projectile=difference(path(label+"-projectile"),path(label+"-no-projectile"));
        bf::demand(active->projectile>0,"Launched grenade contributed no rendered pixels");
        renderer->snapshotCamera.reset();frame(40);
        bf::demand(item->firearms().hideRemaining()==0,"Held grenade hide timer did not expire");
        active->returned=heldPixels(label+"-returned");bf::demand(active->returned>0,"Held grenade did not return after the throw");
        position(*refuge);
        for(unsigned n=0;n<100&&!burst;++n)frame();
        bf::demand(burst&&active->ends==1,"Native grenade failed to reach its material explosion");
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(*burst+bf::V3{3,2,-6},*burst));
        frame(3);
        [renderer snapshot:path(label+"-explosion") width:1280 height:900];
        auto particles=std::move(renderer->particles);
        [renderer snapshot:path(label+"-no-explosion") width:1280 height:900];
        renderer->particles=std::move(particles);
        active->explosion=difference(path(label+"-explosion"),path(label+"-no-explosion"));
        bf::demand(active->explosion>0&&active->effectSounds>0,"Grenade explosion has no visible particles or authored sound request");
        frame(15);
        active->audioFrames=renderer->vehicleAudio->renderedFrames()-audioStart;
        bf::demand(active->audioFrames>0&&active->starts==1&&active->stops==1,"Native grenade audio output or projectile reset failed");
        renderer->snapshotCamera.reset();
    }
    active=nullptr;
    std::ofstream json(std::string(prefix.UTF8String)+".json");
    bf::demand(bool(json),"Cannot write grenade audit counters");
    json<<"{\"audit\":\"native_hand_grenade\",\"slot\":4,\"native_audio_enabled\":true,\"throws\":[";
    for(size_t n=0;n<results.size();++n){
        const auto& r=results[n];if(n)json<<',';
        json<<"{\"input\":\""<<r.input<<"\",\"strength\":"<<r.strength<<",\"launch_frames\":"<<r.launchFrames
            <<",\"held_pixels\":"<<r.held<<",\"hidden_pixels\":"<<r.hidden<<",\"returned_pixels\":"<<r.returned
            <<",\"projectile_pixels\":"<<r.projectile<<",\"explosion_pixels\":"<<r.explosion
            <<",\"projectile_starts\":"<<r.starts<<",\"material_explosions\":"<<r.ends<<",\"projectile_stops\":"<<r.stops
            <<",\"weapon_sound_requests\":"<<r.weaponSounds<<",\"explosion_sound_requests\":"<<r.effectSounds
            <<",\"explosion_emitters\":"<<r.explosionEmitters<<",\"native_audio_frames\":"<<r.audioFrames
            <<",\"effect_template\":\""<<r.effect<<"\",\"effect_target_material\":"<<r.effectMaterial<<'}';
        std::cout<<"GRENADE_AUDIT input="<<r.input<<" strength="<<r.strength<<" launch_frames="<<r.launchFrames
            <<" held_pixels="<<r.held<<" hidden_pixels="<<r.hidden<<" returned_pixels="<<r.returned
            <<" projectile_pixels="<<r.projectile<<" explosion_pixels="<<r.explosion
            <<" explosion_sound_requests="<<r.effectSounds<<" native_audio_frames="<<r.audioFrames<<'\n';
    }
    json<<"],\"pass\":true}\n";
    std::cout<<"PASS native grenade Cocoa slot4/primary/alternate, held hide/return, projectile and material-explosion GPU pixels, native audio enabled\n";
}
