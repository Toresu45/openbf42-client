// SPDX-License-Identifier: GPL-3.0-or-later
// Included in remote_game_world.cpp to share the established object and camera owners.
ArtillerySelection::Context RemoteGameWorld::artilleryContext()const{
    ArtillerySelection::Context context;
    const auto* local=localPlayer();if(!local)return context;
    context.team=local->team();
    const auto& control=local->controlState();
    const auto* owner=control.controlled?simpleOwner(*control.controlled):nullptr;
    context.artilleryPosition=owner&&owner->definition()->pco&&owner->definition()->pco->artilleryPosition;
    context.activeCamera=control.selectedCamera&&simpleOwner(*control.selectedCamera)&&simpleOwner(*control.selectedCamera)->camera();
    context.playerTeam=[this](int id)->std::optional<int>{
        if(id>=0&&id<=255)if(auto* owner=player(uint8_t(id)))return owner->team();
        return {};
    };
    return context;
}
const ArtillerySelection& RemoteGameWorld::artillerySelection()const{return impl_->scoutSelection;}
std::vector<ScoutCamera> RemoteGameWorld::scoutCameras()const{
    std::vector<ScoutCamera> result;
    if(impl_->scoutList.empty())return result;
    const double now=impl_->settings.worldTime();
    for(const auto& marker:impl_->scoutList){
        const auto* owner=simpleOwner(*marker.object);
        const auto* life=owner->projectile();
        result.push_back({uint64_t(marker.networkId)+1,life->firingPlayer.value(),int(life->team.value()),
            {marker.object->worldTransform(),life->targetPosition.value()},originalScoutCameraTime(owner->sampleProjectileLifetime(),marker.activated,now)});
    }
    return result;
}
std::string RemoteGameWorld::selectedScoutName()const{
    for(const auto& marker:impl_->scoutList)if(uint64_t(marker.networkId)+1==impl_->scoutSelection.selected()){
        const auto id=simpleOwner(*marker.object)->projectile()->firingPlayer.value();
        if(id>=0&&id<=255)if(auto* scout=player(uint8_t(id)))return menuByteStringUTF8(scout->identity().name());
    }
    return {};
}
bool RemoteGameWorld::scoutViewActive()const{
    auto* local=localPlayer();if(!impl_->activeScout||!local)return false;
    auto* camera=local->controlState().selectedCamera;
    auto* owner=camera?simpleOwner(*camera):nullptr;
    return owner&&owner->camera()&&owner->camera()->viewMode==17;
}
void RemoteGameWorld::toggleScoutCamera(const ScoutCamera* marker,const std::function<void(net::EncodedStartupReply)>& send){
    if(!artilleryContext().artilleryPosition)return;
    auto* local=localPlayer();auto* node=local->controlState().selectedCamera;
    auto* owner=node?simpleOwner(*node):nullptr;auto* camera=owner?owner->camera():nullptr;
    auto* view=local->renderView();
    if(!camera||!view)return;
    if(!marker){
        if(!scoutViewActive())return;
        impl_->actors->stationViewMode(*node,impl_->oldScoutMode,false)();
        view->setFieldOfView(impl_->oldScoutFov);
        camera->externalTransform=matrix_identity_float4x4;
        impl_->activeScout=0;impl_->scoutSelection.disableSelecting();
        return;
    }
    camera->externalTransform=marker->placement.world;
    if(camera->viewMode!=17){
        impl_->oldScoutMode=camera->viewMode;impl_->oldScoutFov=view->fieldOfView();
    }
    if(!camera->definition->externTrace||simd_all(camera->externalTransform.columns[3].xyz==V3{0,0,0}))return;
    impl_->actors->stationViewMode(*node,17,false)();
    if(camera->viewMode!=17)return;
    impl_->activeScout=marker->identity;
    if(send)send(net::serializeScoutCameraRequest(local->identity().id(),uint16_t(marker->identity-1)));
}
void RemoteGameWorld::scoutMarker(ObjectNode& object,uint16_t id,bool placed){
    auto& list=impl_->scoutList;
    auto found=std::find_if(list.begin(),list.end(),[&](const auto& marker){return marker.object==&object;});
    float activated=0;
    if(found!=list.end()){
        activated=found->activated;list.erase(found);
        if(impl_->activeScout==uint64_t(id)+1)toggleScoutCamera(nullptr,{});
    }else if(placed){
        demand(bool(impl_->settings.worldTime),"Scout projectile requires the current world clock");
        activated=float(impl_->settings.worldTime());
    }
    if(placed){
        list.insert(list.begin(),{&object,id,activated});
        auto* local=localPlayer();
        if(local&&simpleOwner(object)->projectile()->firingPlayer==local->identity().id()&&impl_->settings.localScoutPlaced)
            impl_->settings.localScoutPlaced(local->identity().id(),local->team());
    }
}
void RemoteGameWorld::filterArtilleryInput(AiPlayerInput& input,const std::function<void(net::EncodedStartupReply)>& send){
    auto& selection=impl_->scoutSelection;
    const auto context=impl_->scoutList.empty()?ArtillerySelection::Context{}:artilleryContext();
    if(!context.artilleryPosition){
        selection.input(false,false,input.test(23),{},context,{});return;
    }
    const auto cameras=scoutCameras();
    if(selection.input(input.test(46),input.test(47),input.test(23),cameras,context,
        [&](const ScoutCamera* marker){toggleScoutCamera(marker,send);})){
        for(unsigned i:{46u,47u}){input.enabled&=~(uint64_t{1}<<i);input.values[i]=0;}
    }
}
void RemoteGameWorld::updateArtilleryTimer(){
    if(impl_->scoutList.empty()&&!impl_->scoutSelection.showing())return;
    if(artilleryContext().artilleryPosition)impl_->scoutSelection.updateTimer(scoutCameras(),
        [this](const ScoutCamera* marker){toggleScoutCamera(marker,{});});
}
std::optional<ArtilleryHudInput> RemoteGameWorld::artilleryHudInput()const{
    if(!scoutViewActive())return {};
    auto* station=localPlayer()->controlState().controlled;
    auto* owner=station?simpleOwner(*station):nullptr;
    if(!owner||!owner->pco()||owner->pco()->weapons.empty())return {};
    ArtilleryHudInput out;
    out.weapon=owner->pco()->weapons.front()->worldTransform();out.controlled=station->worldTransform();
    if(!cameraTransform(out.camera))return {};
    out.root=station->root().worldTransform();
    const auto& d=*owner->definition()->pco;
    out.xScale=d.dirBarXScale;out.yScaleBelow=d.dirBarYScaleBelow;out.yMin=d.dirBarYScaleMin;out.yMax=d.dirBarYScaleMax;out.rotate=d.dirBarRotate;
    for(const auto& marker:impl_->scoutList)if(uint64_t(marker.networkId)+1==impl_->scoutSelection.selected()){
        out.marker=ScoutCameraPlacement{marker.object->worldTransform(),simpleOwner(*marker.object)->projectile()->targetPosition.value()};break;
    }
    return out;
}
