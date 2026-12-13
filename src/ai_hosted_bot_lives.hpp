// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_server_soldiers.hpp"
#include "ai_strategic_area_registry.hpp"
#include "object_free_camera_owner.hpp"
namespace bf {
// The server retains the old soldier across BFPlayer control transfer and an
// eventual respawn. A retained body runs ordinary object phases exactly once.
class AiHostedBotLives {
    AiServerSoldiers& world_;
    PlayerManager& players_;
    RespawnClock& respawn_;
    ConquestState& conquest_;
    const PlayerControlServices& controls_;
    const AiStrategicAreaRegistry& areas_;
    std::function<AiRegisteredBot&(int)> registered_;
    std::function<AiStrategicSide*(int)> side_;
    std::function<ObjectFreeCameraOwner&(ObjectNode&)> camera_;
    AiServerPlacedSpawnWorld& placed_;
    std::vector<std::unique_ptr<SoldierPreview>> previous_;
    std::vector<SoldierPreview*> ordinary_;
    void retire(SoldierPreview&);
    void destroyExpired(SoldierPreview&);
public:
    void killed(SoldierPlayerOwner&,bool endGame=false);
    AiHostedBotLives(AiServerSoldiers&,PlayerManager&,RespawnClock&,ConquestState&,
        const PlayerControlServices&,const AiStrategicAreaRegistry&,decltype(registered_),decltype(side_),
        decltype(camera_),AiServerPlacedSpawnWorld&);
    ~AiHostedBotLives();
    void observe(SoldierPlayerOwner&);
    void clearRoundPlayer(SoldierPlayerOwner&);
    void teleport(SoldierPlayerOwner&,const AiSpawnEnvironment&,const std::function<void()>& serverTransfer);
    void retain(SoldierPlayerOwner&,std::unique_ptr<SoldierPreview>);
    std::vector<SoldierPreview*> retained()const;
    void normal(double gameTime);
    void integrate();
    void collide();
};
}
