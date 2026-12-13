// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the player-facing mouse, replicated seat, audio mixer and Metal draw together.
if(std::getenv("OPENBF42_AUDIT_MOUNTED_FIRE174")){
    const bool focused=renderer->focused,captured=renderer->mouseCaptured;
    const auto savedCamera=renderer->snapshotCamera;
    const auto infantryPose=soldier->worldTransform();
    auto pressPrimary=[&](bool down){
        auto event=[NSEvent mouseEventWithType:down?NSEventTypeLeftMouseDown:NSEventTypeLeftMouseUp location:NSZeroPoint
            modifierFlags:0 timestamp:0 windowNumber:self.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:down?1:0];
        if(down)[self mouseDown:event];else [self mouseUp:event];
    };
    for(const std::string stationName:{"aa_allies","corsair"}){
        bf::ObjectNode* station=nullptr;uint16_t stationId=0;
        for(const auto& [id,node]:world->network().objects()){
            auto* owner=world->simpleOwner(*node);
            if(owner && !node->parent && bf::canonical(owner->definition()->name)==stationName){station=node;stationId=id;break;}
        }
        bf::demand(station,("Fixture needs the server-announced "+stationName).c_str());
        const auto rest=station->worldTransform();
        auto pose=rest;pose.columns[3].xyz=soldier->worldPosition()+bf::V3{0,200,0};
        station->setRootAbsoluteTransformation(pose);
        world->applyEvent(bf::net::ServerSetVehicleEvent{uint8_t(player->identity().id()),stationId,false});
        bf::demand(player->controlState().controlled==station,"Server grant failed to enter gun station");
        auto* seat=world->simpleOwner(*station)->pco();
        bool audible=false;std::set<std::string> targets;
        for(auto* node:seat->weapons)if(auto* gun=world->simpleOwner(*node)->firearm();gun&&gun->source.inputFire==8){
            const auto& projectile=gun->dependencies[2]?gun->dependencies[2]:gun->dependencies[0];
            if(projectile)targets.insert(bf::canonical(projectile->name));
        }
        renderer->focused=true;renderer->mouseCaptured=true;pressPrimary(true);
        std::optional<bf::VehicleProjectileVisual> visible;
        for(unsigned tick=0;tick<75&&!(visible&&audible);++tick){
            [renderer updateRemoteMenu:1.f/30];
            for(auto* node:seat->weapons){
                auto voices=renderer->remoteSounds->audibleSources(*node,0);
                audible|=std::any_of(voices.begin(),voices.end(),[](const auto& voice){return voice.patch==0||voice.patch==5;});
            }
            for(auto& shot:renderer->remoteProjectiles->visuals())if(targets.count(shot.projectile))visible=shot;
        }
        pressPrimary(false);
        bf::demand(audible,(stationName+" mouse fire did not produce a voice in the online game mixer").c_str());
        bf::demand(visible.has_value(),(stationName+" mouse fire did not produce a visible authored round").c_str());
        auto center=visible->world.columns[3].xyz;
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{3,1,-2},center));
        NSString* base=[output.stringByDeletingPathExtension stringByAppendingFormat:@"-%s",stationName.c_str()];
        auto image=[&](NSString* suffix){
            auto path=[base stringByAppendingString:suffix];
            [renderer snapshot:path width:960 height:640 worldOnly:YES];
            return [NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:path]];
        };
        auto on=image(@"-round.png");
        auto projectiles=std::move(renderer->remoteProjectiles);
        auto off=image(@"-background.png");renderer->remoteProjectiles=std::move(projectiles);
        size_t pixels=0;
        for(NSInteger y=0;y<on.pixelsHigh;++y)for(NSInteger x=0;x<on.pixelsWide;++x){
            auto* a=on.bitmapData+y*on.bytesPerRow+x*4;auto* b=off.bitmapData+y*off.bytesPerRow+x*4;
            if(std::abs(a[0]-b[0])+std::abs(a[1]-b[1])+std::abs(a[2]-b[2])>12)++pixels;
        }
        bf::demand(pixels>0,(stationName+" round failed to change any pixels in the game renderer").c_str());
        std::cout<<"Remote station mouse fire: "<<stationName<<" audible=1 projectile="<<visible->projectile<<" Metal pixels="<<pixels<<std::endl;
        world->applyEvent(bf::net::ServerExitVehicleEvent{uint8_t(player->identity().id()),false});
        station->setRootAbsoluteTransformation(rest);soldier->setRootAbsoluteTransformation(infantryPose);
        bf::demand(player->controlState().controlled==soldier,"Server dismount failed to restore infantry");
    }
    renderer->focused=focused;renderer->mouseCaptured=captured;renderer->snapshotCamera=savedCamera;[renderer updateRemoteMenu:0];
}
