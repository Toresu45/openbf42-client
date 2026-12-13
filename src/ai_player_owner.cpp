// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_player_owner.hpp"
#include "player_ownership.hpp"

namespace bf {
void AiPlayerSharedState::initialize(){
    if(!identity_)identity_=std::make_unique<simd::float4x4>(matrix_identity_float4x4);
}
const simd::float4x4& AiPlayerSharedState::identity()const{
    demand(bool(identity_),"AIPlayer shared identity has not been constructed");return *identity_;
}
AiPlayerOwner::AiPlayerOwner(AiPlayerSharedState& shared,SoldierPlayerOwner* player):
    shared_(shared),player_(player){shared_.initialize();}
SoldierPlayerOwner& AiPlayerOwner::requirePlayer()const{
    demand(player_,"Native guard: original AIPlayer dereferences its unbound BFPlayer");return *player_;
}
int AiPlayerOwner::getId()const{return requirePlayer().player.id;}
bool AiPlayerOwner::getIsAlive()const{return requirePlayer().player.alive;}
int AiPlayerOwner::getSide()const{return requirePlayer().player.team;}
void AiPlayerOwner::setSide(int side,const AiPlayerSideServices& services){
    auto& player=requirePlayer();
    if(player.player.team!=side)player.player.requestedGroup=0;
    player.player.team=side;
    demand(bool(services.localPlayer),"BFPlayer setTeam requires the actual local-player query");
    if(services.localPlayer()==&player){
        demand(bool(services.checkLanguageSoundDirectory),"Local BFPlayer setTeam requires actual BfMenu language-directory update");
        services.checkLanguageSoundDirectory();
    }
}
int AiPlayerOwner::getSpawnGroup()const{return requirePlayer().player.requestedGroup;}
void AiPlayerOwner::setSpawnGroup(int group){requirePlayer().player.requestedGroup=group;}
int AiPlayerOwner::getSpawnKit()const{
    const auto& player=requirePlayer();
    demand(player.requestedKit.has_value(),"AIPlayer spawn-kit field lacks an established native producer");return *player.requestedKit;
}
void AiPlayerOwner::setSpawnKit(int kit){requirePlayer().requestedKit=kit;}
int AiPlayerOwner::getInputId(const std::function<int(SoldierPlayerOwner&)>& get)const{
    auto& player=requirePlayer();demand(bool(get),"AIPlayer requires actual BFPlayer input ID, not player ID");return get(player);
}
std::string AiPlayerOwner::getName(const std::function<std::string(SoldierPlayerOwner&)>& get)const{
    auto& player=requirePlayer();demand(bool(get),"AIPlayer requires actual BFPlayer name getter");return get(player);
}
void AiPlayerOwner::setName(const std::string& name,const std::function<void(SoldierPlayerOwner&,const std::string&)>& set){
    auto& player=requirePlayer();demand(bool(set),"AIPlayer requires actual BFPlayer name setter");set(player,name);
}
simd::float4x4 AiPlayerOwner::getCameraTransformation(const AiPlayerCameraServices& services)const{
    auto& player=requirePlayer();demand(bool(services.selectedCamera),"AIPlayer requires actual selected-camera query");
    const auto camera=services.selectedCamera(player);
    if(!camera)return shared_.identity();
    demand(bool(camera->objectTransformation),"Selected AIPlayer camera requires its actual IObject transformation");
    return camera->objectTransformation();
}
void AiPlayerOwner::getCameraLookAtTransformation(simd::float4x4& out,const AiPlayerCameraServices& services)const{
    auto& player=requirePlayer();demand(bool(services.selectedCamera),"AIPlayer requires actual selected-camera query");
    const auto camera=services.selectedCamera(player);
    if(!camera){out=shared_.identity();return;}
    demand(bool(camera->lookAtTransformation),"Selected AIPlayer camera requires actual look-at consumer");
    camera->lookAtTransformation(0.f,out);
}
const void* AiPlayerOwner::getSoldier(const AiPlayerAssociationServices& services)const{
    auto& player=requirePlayer();auto* actor=player.soldier();
    ObjectNode* object=services.defaultObject?services.defaultObject(player):(actor?&actor->state().object:nullptr);
    demand(object,"Native guard: original AIPlayer dereferences its absent default-vehicle IObject");
    demand(bool(services.objectAi),"AIPlayer requires actual soldier IAIObject component query");
    const auto ai=services.objectAi(*object);
    demand(ai.has_value(),"AIPlayer soldier IAIObject association is unresolved");return *ai;
}
const void* AiPlayerOwner::getCurrentVehicle(const AiPlayerAssociationServices& services)const{
    auto* object=requirePlayer().controlledObject();
    demand(object,"Native guard: original AIPlayer dereferences its absent controlled IObject");
    demand(bool(services.objectAi),"AIPlayer requires actual controlled IAIObject component query");
    const auto ai=services.objectAi(*object);
    demand(ai.has_value(),"AIPlayer controlled IAIObject association is unresolved");return *ai;
}
void AiPlayerOwner::addInput(const AiPlayerInput& input,const AiPlayerActionServices& services){
    // AIPlayer builds its stack payload before reading player/action ownership.
    auto action=originalAiAction(input);
    auto& player=requirePlayer();
    demand(bool(services.actionBuffer),"AIPlayer requires this BFPlayer's actual ActionBuffer");
    services.actionBuffer(player).pushBack(std::move(action));
}
}
