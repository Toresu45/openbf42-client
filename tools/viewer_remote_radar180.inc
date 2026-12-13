// SPDX-License-Identifier: GPL-3.0-or-later
// Included in the opt-in UDP deployment audit after the server granted a live soldier.
if(std::getenv("OPENBF42_AUDIT_RADAR180")){
    bf::demand(waitFor([&]{return renderer->spawnMap.expansion<.01f;}),"Deployment minimap did not close");
    const auto& objects=world->network().objects();
    const auto ship=std::find_if(objects.begin(),objects.end(),[&](const auto& entry){
        auto* part=world->simpleOwner(*entry.second);
        return part&&!entry.second->parent&&bf::canonical(part->definition()->name)=="hatsuzuki";
    });
    bf::demand(ship!=objects.end(),"Wake naval audit needs the announced destroyer");
    auto& level=*renderer->remoteLevel;
    const auto localId=uint8_t(player->identity().id());
    // Place the observer off the deployed soldier's shoreline, inside the visible map area.
    const auto originalHull=ship->second->worldTransform();
    auto shipPosition=soldier->worldPosition();shipPosition.z-=50;shipPosition.y=originalHull.columns[3].y;
    const bf::trackfixture::AudioMotion arriving{shipPosition,bf::V3{0,0,0}};
    bf::trackfixture::drive(*world,ship->first,2048,2048,nullptr,0,{},&arriving);
    world->applyEvent(bf::net::ServerSetVehicleEvent{localId,ship->first,false});
    auto* sensor=bf::vehicleSeatSonar(*ship->second,*level.constructionServices().common.traversal);
    bf::demand(sensor,"Occupied Wake destroyer has no sonar child");
    const auto surface=sensor->worldPosition();
    constexpr uint16_t targetId=50990;
    bf::demand(!objects.count(targetId),"Naval audit ID already in use");
    bf::net::ServerCreateObjectEvent::Transform received;
    received.position={surface.x+30,surface.y-5,surface.z+38};
    world->applyEvent(bf::net::ServerCreateObjectEvent{world->simpleOwner(*ship->second)->definition()->id(),targetId,received});
    const bf::trackfixture::AudioMotion active{bf::V3{received.position[0],received.position[1],received.position[2]},bf::V3{0,0,0}};
    bf::trackfixture::drive(*world,targetId,2048,2048,nullptr,0,{},&active);
    level.worldObjects().drainGrid();
    const auto savedMap=renderer->gameplayMap;
    const auto local=world->localMapPlayer();
    renderer->gameplayMap.update(renderer->spawnMap,0,local.pose.columns[3].xyz,local.pose.columns[2].xyz,true,false,renderer->staticMinimap);
    for(unsigned i=0;i<255&&renderer->radarMapFrame.contacts.empty();++i)[renderer updateArtilleryPresentation];
    bf::demand(renderer->radarMapFrame.enabled&&!renderer->radarMapFrame.contacts.empty(),"No radar contact under the actual Wake sweep");
    auto image=[&](NSString* suffix){
        NSString* path=[output.stringByDeletingPathExtension stringByAppendingString:suffix];
        [renderer snapshot:path width:1280 height:900];
        return [NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:path]];
    };
    auto contacts=image(@"-sonar-contact.png");
    renderer->radarMapFrame.contacts.clear();
    auto empty=image(@"-sonar-no-contact.png");
    size_t pixels=0;
    for(NSInteger y=0;y<contacts.pixelsHigh;++y)for(NSInteger x=0;x<contacts.pixelsWide;++x){
        const auto* a=contacts.bitmapData+y*contacts.bytesPerRow+4*x;
        const auto* b=empty.bitmapData+y*empty.bytesPerRow+4*x;
        if(std::abs(int(a[0])-b[0])+std::abs(int(a[1])-b[1])+std::abs(int(a[2])-b[2])>12)++pixels;
    }
    bf::demand(pixels>0,"Detected sonar contact did not change any native minimap pixels");
    std::cout<<"Remote Wake destroyer sonar contact changed "<<pixels<<" Metal pixels"<<std::endl;
    world->applyEvent(bf::net::ServerDestroyObjectEvent{targetId});world->finishObjectUpdate();
    world->applyEvent(bf::net::ServerExitVehicleEvent{localId,false});
    ship->second->setRootAbsoluteTransformation(originalHull);
    renderer->gameplayMap=savedMap;
    [renderer updateArtilleryPresentation];
    bf::demand(!renderer->radarMapFrame.enabled,"Destroyer sonar remained on after dismount");
}
