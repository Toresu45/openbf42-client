// SPDX-License-Identifier: GPL-3.0-or-later
#include "jeep_live.hpp"
namespace bf {
ArtillerySelection::Context JeepLiveWorld::artilleryContext()const{
    ArtillerySelection::Context context;context.team=player.team;
    context.activeCamera=driving();
    if(driving()){
        const auto& node=occupiedDynamics().graph.model.nodes[*occupiedControlNode()];
        context.artilleryPosition=node.properties.count("artpos")&&node.scalar("artpos")!=0;
    }
    context.playerTeam=[this](int id)->std::optional<int>{if(id==player.id)return player.team;return {};};
    return context;
}
bool JeepLiveWorld::artilleryCamerasAvailable()const{return artillerySelection_.available(scoutCameras(),artilleryContext());}
bool JeepLiveWorld::artilleryScopeActive()const{return driving()&&occupiedCamera().viewMode()==VehicleCameraMode::Target;}
void JeepLiveWorld::toggleScoutCamera(const ScoutCamera* camera){
    if(!artilleryContext().artilleryPosition)return;
    if(camera){
        if(occupiedCamera().beginScoutView(camera->placement.world)){
            activeScoutCamera=camera->identity;if(artilleryScopeChanged)artilleryScopeChanged(true);
        }
    }else if(activeScoutCamera){
        occupiedCamera().endScoutView();activeScoutCamera=0;artillerySelection_.disableSelecting();
        if(artilleryScopeChanged)artilleryScopeChanged(false);
    }
}
void JeepLiveWorld::filterArtilleryInput(JeepLiveInput& input){
    const auto cameras=scoutCameras();const auto context=artilleryContext();
    auto apply=[this](const ScoutCamera* camera){toggleScoutCamera(camera);};
    if(artillerySelection_.available(cameras,context)){
        if(input.nextItem)artillerySelection_.cycle(false,cameras,context,apply);
        if(input.previousItem)artillerySelection_.cycle(true,cameras,context,apply);
        input.nextItem=input.previousItem=false;
    }
    // Setup places existing weapon-chooser confirmation between camera
    // browsing and alternate-edge selection. A stale chooser may consume it.
    filterSoldierSelectionInput(input);
    if(input.fire&&artilleryAimRecorded)artilleryAimRecorded();
    artillerySelection_.input(false,false,input.altFire,cameras,context,apply);
}
std::optional<ArtilleryHudInput> JeepLiveWorld::artilleryHudInput() const {
    // BfMenu::updateHud requires nonzero scope index plus actual view17.
    // The local artillery adapter's successful beginScoutView supplies scope1.
    if(!artilleryScopeActive()||!activeScoutCamera)return {};
    auto& graph=occupiedDynamics().graph;const auto control=*occupiedControlNode();ObjectNode* weapon=nullptr;
    // PlayerControlObject::collectWeapons: authored order; another PCO and
    // every weapon class terminate traversal. The HUD uses list element0.
    std::function<void(ObjectNode*)> visit=[&](ObjectNode* object){
        if(weapon||object->templateClass==0x9493)return;
        const auto& type=graph.model.nodes[graph.index(*object)].type;
        if(type=="firearms"||type=="handfirearms"||type=="firearmsbundle"){weapon=object;return;}
        if(type=="playercontrolobject")return;
        for(auto* child=object->firstChild;child;child=child->sibling)visit(child);
    };
    auto& object=graph.nodes[control]->object;
    for(auto* child=object.firstChild;child;child=child->sibling)visit(child);
    if(!weapon)return {};
    ArtilleryHudInput out;out.weapon=weapon->worldTransform();out.controlled=object.worldTransform();
    out.camera=cameraObjectWorld();out.root=object.root().worldTransform();
    const auto& definition=graph.model.nodes[control];
    auto scalar=[&](const char* key,float fallback){return definition.properties.count(key)?definition.scalar(key):fallback;};
    // PlayerControlObjectTemplate ctor159074: X/Above/Below=100;
    // Rotate/Min/Max=0. Above is deliberately not read by updateHud.
    out.xScale=scalar("dirbarxscale",100);out.yScaleBelow=scalar("dirbaryscalebelow",100);
    out.yMin=scalar("dirbaryscalemin",0);out.yMax=scalar("dirbaryscalemax",0);out.rotate=scalar("dirbarrotate",0);
    // getCurrentMarker initializes its result to null and stores a pointer
    // only on ID equality (0x41a2c0/0x41a308). Pseudocode's reused loop
    // temporary must not be mistaken for a last-entry fallback.
    for(const auto& camera:scoutCameras())if(camera.identity==artillerySelection_.selected()){out.marker=camera.placement;break;}
    return out;
}
void JeepLiveWorld::updateArtilleryHud(){
    if(!artilleryContext().artilleryPosition)return;
    artillerySelection_.updateTimer(scoutCameras(),[this](const ScoutCamera* camera){toggleScoutCamera(camera);});
}
void JeepLiveWorld::removeScoutCamera(uint64_t id){
    // Game::checkIfLocalPlayersArtCameraIsRemoved: current artillery PCO,
    // current view17, and the actual activated ID all have to match.
    if(id==activeScoutCamera&&artilleryScopeActive())toggleScoutCamera(nullptr);
}
void JeepLiveWorld::setCameraTrace(size_t model,size_t owner,uint64_t projectile){
    // FireArms::fireBarrel walks every camera of its nearest PCO, not merely
    // the currently rendered camera. Last barrel in the same input wins.
    auto update=[&](auto& values){for(auto& item:values)if(item->modelIndex==model)
        for(auto& position:item->positions)if(position.definition.owner==owner)position.camera.setTraceObject(projectile);};
    update(jeeps);update(planes);update(mounts);
}
}
