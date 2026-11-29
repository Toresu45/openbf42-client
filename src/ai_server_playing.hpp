// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_construction.hpp"
#include "ai_lod_manager.hpp"
#include "ai_environment_runtime.hpp"
#include "server_player_phases.hpp"
namespace bf {
// BFEnvironment::giveDamage dispatches this operation through IGameServer.
// The hit object is the current equipment's AIObject::getObject result.
struct AiServerDamageHit {
    ObjectNode* target;
    float amount;
    int32_t attackerPlayer,attackerSide,thirdInteger;
    std::array<float,3> position;
    int32_t argumentAfterPosition;
    bool firstFlag,lastFlag;
};
struct AiServerDamageReceiver {std::function<void(const AiServerDamageHit&)> giveDamage;};
struct AiServerDamageGame {std::function<const AiServerDamageReceiver*()> queryServer;};
struct AiServerBotDamageServices {
    const AiEnvironmentGlobals* environment=nullptr;
    std::function<const AiInformationHandles*()> information;
    std::function<AiBotMainOwner*(uint32_t)> registeredBot;
    std::function<const AiServerDamageGame*()> publishedGame;
    std::function<ObjectNode*(void* information)> informationObject;
};
void originalAiRegisterBotDamage(AiBotRuntime&,float amount,uint32_t victimSlot,uint32_t attackerSlot);
void originalAiUpdateBotDamages(AiBotRuntime&,const AiServerBotDamageServices&);

struct AiServerPlayingServices {
    std::function<AiStrategicScheduleProviders(AiStrategicSide&)> strategicForSide;
    AiBotObjectMapServices objects;
    AiServerBotDamageServices damages;
    AiSoundDispatchServices hearing;
    std::function<AiLodManager*()> publishedLod;
    const AiLodBotServices* lodBots=nullptr;
    std::function<AiRadioRuntime*()> publishedRadio;
    std::function<AiBotCapacitySettings*()> publishedSettings;
    const AiSoundEffectsServices* effectServices=nullptr;
    AiRenderResources* renderResources=nullptr;
    AiMainAttachedCameraServices attachedCamera;
};
// GameServer::updateAI always returns zero. Null Main and an unset original
// initialized byte skip both operations. The Playing gate belongs to the
// enclosing originalServerPlayerFrame and precedes per-player input.
int originalServerUpdateAI(const AiMainGlobals&,float frameDelta,const AiServerPlayingServices&);
void originalBindServerPlayingAI(ServerPlayerPhaseCalls&,const AiMainGlobals&,const AiServerPlayingServices&);
}
