// SPDX-License-Identifier: GPL-3.0-or-later
#include "server_ai_player_factory.hpp"
#include "player_manager.hpp"
#include "object_free_camera_owner.hpp"
#include "free_camera_networkable.hpp"
namespace bf {
ServerUnspawnedAiPlayer::ServerUnspawnedAiPlayer(ServerPlayerCreationRecords& records,
    ServerAiPlayerFactorySources& sources,PlayerRenderViewSharedState& shared,
    const PlayerRenderViewSources& viewSources,const std::string& name,int team)
    :records_(records),sources_(sources),team_(team){
    view_=originalCreateUnspawnedPlayerRenderView(shared,viewSources);
    // Outer creation snapshots requested ID before the inner capacity gate.
    const auto requested=records_.requestedId();
    identity_=std::make_unique<ServerPlayerIdentityCreation>(sources_.preparation.playerManager,
        records_.humanCount(),records_.maximumPlayers(),name,requested);
}
int32_t ServerUnspawnedAiPlayer::result()const{
    demand(complete_,"Unspawned AI player creation has not completed");return result_;
}
void ServerUnspawnedAiPlayer::finishCaller(int32_t outerResult){
    //3ed398..3ed3bc: even outer -1 reaches lookup/remote. Preserve that unsafe
    // boundary; do not invent an early success/failure return or remove a player.
    demand(bool(sources_.preparation.playerManager),"Unspawned caller requires actual current PlayerManager");
    auto* manager=sources_.preparation.playerManager();
    demand(manager,"Native guard: unspawned caller dereferences absent PlayerManager");
    auto* returned=manager->findId(outerResult);
    demand(returned,"Native guard: unspawned caller dereferences absent returned player");
    returned->setIsRemote(true);result_=outerResult;complete_=true;
}
bool ServerUnspawnedAiPlayer::advance(){
    demand(!failed_,"Partially published unspawned AI creation cannot be replayed");
    if(complete_)return true;
    try{
        player_=identity_->advance();
        if(!player_){if(identity_->pending())return false;finishCaller(-1);return true;}
        demand(sources_.templates,"Server AI creation requires actual template owner");
        auto definition=originalPrepareCreatedServerPlayer(*player_,*sources_.templates,sources_.respawn,team_,sources_.preparation);
        if(!definition){finishCaller(-1);return true;}
        demand(bool(sources_.networkManager),"Server AI creation requires actual NetworkManager association");
        auto* network=sources_.networkManager();demand(network,"Native guard: player registration dereferences absent NetworkManager");
        const uint16_t networkId=network->addPlayerNetworkable(*player_,sources_.game);
        demand(bool(sources_.allocateCamera),"Server AI creation requires actual retained camera allocation");
        auto* camera=sources_.allocateCamera(std::move(definition));
        demand(camera,"Native guard: server player creation dereferences failed camera result");
        // Nonzero AI byte uses the caller's literal zero position directly;
        // Setup's before-spawn camera position is only read for non-AI players.
        originalCreateServerFreeCamera(*camera,simd::float3{0,0,0},simd::float3{0,0,0},uint32_t(networkId)+1u,true,
            sources_.networkManager,sources_.game,sources_.objectNetwork,sources_.clients,sources_.activeObject);
        originalAssignCreatedServerPlayerCamera(*player_,*camera,identity_->creationName(),sources_.controls);
        records_.finishInnerPlayerCreation(*player_,1);
        finishCaller(records_.publishCreatedPlayer(*player_,1,view_.get(),sources_.publication));
        return true;
    }catch(...){failed_=true;throw;}
}
ServerUnspawnedAiPlayers::ServerUnspawnedAiPlayers(ServerPlayerCreationRecords& records,
    ServerAiPlayerFactorySources sources,PlayerRenderViewSharedState& render,PlayerRenderViewSources viewSources)
    :records_(records),sources_(std::move(sources)),render_(render),viewSources_(std::move(viewSources)){}
ServerUnspawnedAiPlayer& ServerUnspawnedAiPlayers::begin(const std::string& name,int team){
    auto call=std::make_unique<ServerUnspawnedAiPlayer>(records_,sources_,render_,viewSources_,name,team);
    auto& result=*call;calls_.push_back(std::move(call));return result;
}
}
