// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "server_player_creation.hpp"
#include "player_render_view.hpp"
#include "player_control_transition.hpp"
namespace bf {
// Actual shared owners and late-read associations for the admitted FreeCamera
// branch. Allocation must retain the real object in the shared world BEFORE
// construct() publishes responses. This is not a successful object stub.
struct ServerAiPlayerFactorySources {
    ServerPlayerPreparationSources preparation;
    ObjectTemplateRegistry* templates=nullptr;
    RespawnClock* respawn=nullptr;
    std::function<PlayerNetworkRegistration*()> networkManager;
    PlayerNetworkGameBinding game;
    ObjectNetworkRegistrationServices objectNetwork;
    PlayerNetworkServerClients* clients=nullptr;
    std::function<ObjectFreeCameraOwner*(std::shared_ptr<const ObjectTemplateDeclaration>)> allocateCamera;
    ObjectNode** activeObject=nullptr;
    PlayerControlServices controls;
    ServerPlayerPublicationServices publication;
};
// One original createUnspawnedAIPlayer call, retaining its allocated view and
// exact identity retry state. advance() returns false ONLY for a pending real
// factory retry. Other admission guards preserve earlier mutations and make
// the operation non-resumable rather than replaying camera/network side effects.
class ServerUnspawnedAiPlayer {
    ServerPlayerCreationRecords& records_;
    ServerAiPlayerFactorySources& sources_;
    std::unique_ptr<PlayerRenderView> view_;
    std::unique_ptr<ServerPlayerIdentityCreation> identity_;
    PlayerConstruction* player_=nullptr;
    int team_;
    int32_t result_=-1;
    bool complete_=false,failed_=false;
    void finishCaller(int32_t outerResult);
public:
    ServerUnspawnedAiPlayer(ServerPlayerCreationRecords&,ServerAiPlayerFactorySources&,
        PlayerRenderViewSharedState&,const PlayerRenderViewSources&,const std::string&,int team);
    bool advance();
    bool complete()const{return complete_;}
    bool failed()const{return failed_;}
    int32_t result()const;
    PlayerRenderView& view()const{return *view_;}
    PlayerConstruction* player()const{return player_;}
};
// Native lifetime owner. Entries survive after successful publication and after
// later admission failures, since BFPlayer borrows the exact supplied view.
// Complete original player/view teardown remains separate from scope cleanup.
class ServerUnspawnedAiPlayers {
    ServerPlayerCreationRecords& records_;
    ServerAiPlayerFactorySources sources_;
    PlayerRenderViewSharedState& render_;
    PlayerRenderViewSources viewSources_;
    std::vector<std::unique_ptr<ServerUnspawnedAiPlayer>> calls_;
public:
    ServerUnspawnedAiPlayers(ServerPlayerCreationRecords&,ServerAiPlayerFactorySources,
        PlayerRenderViewSharedState&,PlayerRenderViewSources);
    // Retained calls borrow sources_ by address for their entire lifetime.
    ServerUnspawnedAiPlayers(const ServerUnspawnedAiPlayers&)=delete;
    ServerUnspawnedAiPlayers& operator=(const ServerUnspawnedAiPlayers&)=delete;
    ServerUnspawnedAiPlayers(ServerUnspawnedAiPlayers&&)=delete;
    ServerUnspawnedAiPlayers& operator=(ServerUnspawnedAiPlayers&&)=delete;
    ServerUnspawnedAiPlayer& begin(const std::string&,int team);
    const auto& calls()const{return calls_;}
};
}
