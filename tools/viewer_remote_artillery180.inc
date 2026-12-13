// SPDX-License-Identifier: GPL-3.0-or-later
// The loopback peer has completed deployment with the full installed map object database.
if(std::getenv("OPENBF42_AUDIT_REMOTE_ARTILLERY180")){
    auto* local=world->localPlayer();
    const auto player=uint8_t(local->identity().id());
    auto& objects=world->network().objects();
    auto original=std::find_if(objects.begin(),objects.end(),[&](const auto& p){return p.second==local->controlState().controlled;});
    bf::demand(original!=objects.end(),"Local artillery fixture requires a registered controlled object");
    const auto oldId=original->first;
    auto gun=std::find_if(objects.begin(),objects.end(),[&](const auto& pair){
        auto* owner=world->simpleOwner(*pair.second);
        return owner&&owner->definition()->pco&&owner->definition()->pco->artilleryPosition&&
            owner->pco()->selectedCamera();
    });
    bf::demand(gun!=objects.end(),"Wake has no registered artillery position");
    auto spy=renderer->remoteLevel->runtime().objects().find("BinocularsProjectile");
    constexpr uint16_t id=56829;
    bf::demand(spy&&spy->projectile&&spy->projectile->damageType==3&&!objects.count(id),"Missing installed binocular projectile");
    const auto eye=gun->second->worldPosition()+bf::V3{20,32,30};
    const auto target=eye+bf::V3{0,-15,45};
    world->applyEvent(bf::net::ServerCreateObjectEvent{spy->id(),id,bf::net::ServerCreateObjectEvent::Transform{{eye.x,eye.y,eye.z},{0,0,0}}});
    unsigned sequence=1;
    const auto receipt=[&](int team){
        bf::receiveScoutMarkerFixture180(*world,id,sequence++,eye,target,player,team);
    };
    receipt(local->team());
    auto markers=world->scoutCameras();
    bf::demand(markers.size()==1&&markers[0].team==local->team()&&markers[0].player==player&&
        simd_distance(markers[0].placement.target,target)<.01f&&markers[0].remainingSeconds>115&&markers[0].remainingSeconds<=120,"Incorrect received spot position, owner or timer");
    [renderer updateArtilleryPresentation];
    bf::demand(renderer->scoutMapIcons.empty(),"Infantry should not see artillery camera map icons");
    world->applyEvent(bf::net::ServerSetVehicleEvent{player,gun->first,false});
    // The preceding respawn leaves the deployment map partway through its
    // authored closing transition. Capture the ordinary gunner minimap.
    bf::demand(waitFor([&]{return !renderer->spawnMenu.visible&&renderer->spawnMap.expansion<.005f;},4),
        "Gunner minimap did not finish closing after respawn");
    [renderer updateRemoteMenu:1.f/30];
    [renderer updateArtilleryPresentation];
    bf::demand(renderer->scoutMapIcons.size()==1,"Entering artillery failed to expose the team's camera icon");
    const auto withMarker=[output.stringByDeletingPathExtension stringByAppendingString:@"-scout-map.png"];
    const auto withoutMarker=[output.stringByDeletingPathExtension stringByAppendingString:@"-scout-map-hidden.png"];
    [renderer snapshot:withMarker width:1280 height:900];
    auto icons=std::move(renderer->scoutMapIcons);renderer->scoutMapIcons.clear();
    [renderer snapshot:withoutMarker width:1280 height:900];
    renderer->scoutMapIcons=std::move(icons);
    auto* a=[NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:withMarker]];
    auto* b=[NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:withoutMarker]];
    bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Scout marker readback is unavailable");
    unsigned changed=0;
    for(int y=0;y<900;++y)for(int x=0;x<1280;++x)
        if(memcmp(a.bitmapData+y*a.bytesPerRow+x*4,b.bitmapData+y*b.bytesPerRow+x*4,4)!=0)++changed;
    bf::demand(changed>0,"Scout camera marker changed no pixels in the multiplayer minimap");
    std::cout<<"Remote scout marker changed "<<changed<<" map pixels"<<std::endl;
    const auto saved=local->controlState().selectedCamera;
    const auto mode=world->simpleOwner(*saved)->camera()->viewMode;
    unsigned requests=0;
    const auto select=[&](unsigned action){
        bf::AiPlayerInput sample;if(action){sample.enabled=uint64_t{1}<<action;sample.values[action]=1;}
        world->filterArtilleryInput(sample,[&](bf::net::EncodedStartupReply event){
            bf::net::NetworkBitReader bits(event.bytes.data(),event.bytes.size(),event.bitCount);
            bf::demand(event.bitCount==31&&bits.readUnsigned(7)==0x26&&bits.readUnsigned(8)==player&&bits.readUnsigned(16)==id,
                "Scout camera request differs from original event 0x26");
            bf::demand(renderer->remoteBridge->submit(renderer->remoteGeneration,std::move(event)),"Could not queue artillery camera request");++requests;
        });
    };
    select(23);select(23);
    bf::demand(world->scoutViewActive()&&world->artilleryHudInput()&&requests==1,"Held alternate fire did not switch once into the received camera");
    bf::M4 gunView;
    bf::demand(world->cameraTransform(gunView,1.f/30,true)&&simd_distance(gunView.columns[3].xyz,eye)<.02f,
        "Scout view did not move to the received projectile position");
    [renderer updateArtilleryPresentation];
    [renderer snapshot:[output.stringByDeletingPathExtension stringByAppendingString:@"-scout-artillery.png"] width:1280 height:900];
    bf::AiPlayerInput firing;firing.enabled=uint64_t{1}<<8;firing.values[8]=1;
    auto& actions=local->identity().actions();
    bf::demand(renderer->remoteBridge->storePlayerInput(renderer->remoteGeneration,actions,firing),"Defgun input was not numbered");
    world->applyLocalStationInput(bf::originalServerActionInput(actions.queuedActions().back().payload),1.f/30);
    const auto* activeCamera=world->simpleOwner(*saved)->camera();
    bf::demand(activeCamera->localTraceProjectile.has_value(),"Defgun camera did not select the actual locally emitted shell");
    const auto shell=renderer->remoteProjectiles->objectPosition(*activeCamera->localTraceProjectile);
    bf::demand(shell.has_value(),"Defgun camera lookup did not find its emitted shell");
    const auto look=activeCamera->viewHistory->targetLook;
    bf::demand(world->cameraTransform(gunView,1.f/30,true)&&simd_distance(gunView.columns[3].xyz,eye)<.02f,"Following the shell moved the spotting camera");
    bf::demand(simd_distance(activeCamera->viewHistory->targetLook,look+(*shell-look)*.1f)<.002f,
        "Spot camera failed to follow the actual launched shell at the original smoothing rate");
    [renderer snapshot:[output.stringByDeletingPathExtension stringByAppendingString:@"-scout-shell.png"] width:1280 height:900];
    select(0);select(23);
    bf::demand(!world->scoutViewActive()&&world->simpleOwner(*saved)->camera()->viewMode==mode,"Scope exit lost original gun camera");
    select(0);select(46);
    bf::demand(world->scoutViewActive()&&requests==2,"NextItem did not browse the spot");
    // A repeated active update moves the same object to the front. Original
    // removal closes its active scope even when the pool ID is immediately reused.
    receipt(local->team());
    bf::demand(!world->scoutViewActive()&&world->scoutCameras().size()==1,"Republished spot retained a stale scope or duplicate marker");
    world->checkProjectileMessages(121.f);
    bf::demand(world->scoutCameras().empty(),"Scout expiry retained the original 120-second camera");
    receipt(local->team());
    world->applyEvent(bf::net::ServerDestroyObjectEvent{id});world->finishObjectUpdate();
    bf::demand(!world->scoutViewActive()&&world->scoutCameras().empty(),"Destroying the spot left a stale active view");
    world->applyEvent(bf::net::ServerSetVehicleEvent{player,oldId,false});
    // Allow the regular socket owner to transmit the final reliable requests.
    const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(180);
    bf::demand(waitFor([&]{return std::chrono::steady_clock::now()>=until;}),"Local peer could not finish camera requests");
    [renderer updateArtilleryPresentation];
    std::cout<<"Remote scout ghost: team camera marker, alternate and wheel, original 31-bit requests, scope, restoration and removal"<<std::endl;
}
