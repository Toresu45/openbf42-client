// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_playing.hpp"
#include "ai_bot_construction.hpp"
#include "ai_strategic_side.hpp"

namespace bf {
namespace {
AiMainClock& currentTimer(const AiMainGlobals& globals){
    demand(globals.timer&&globals.timer->owner,"Server AI requires the original published IAITimer");
    return globals.timer->owner->clock();
}

// Original BFEnvironment::giveDamage, 0x6743f0. The method doesn't read this
// after virtual dispatch. Its Game interface lookup precedes both null gates.
void environmentGiveDamage(AiEnvironmentRuntime&,void* information,AiBotMainOwner* attacker,
    float amount,const AiServerBotDamageServices& services){
    demand(bool(services.publishedGame),"BFEnvironment damage needs the published Game lookup");
    const auto* game=services.publishedGame();
    if(!game)return;
    demand(bool(game->queryServer),"BFEnvironment damage needs Game::queryInterface(IGameServer)");
    const auto* server=game->queryServer();
    if(!server||!information||!attacker)return;
    const int32_t side=attacker->side;
    const int32_t player=attacker->player().getId();
    demand(bool(services.informationObject),"BFEnvironment damage needs the Information's actual AIObject/IObject");
    auto* target=services.informationObject(information);
    demand(bool(server->giveDamage),"BFEnvironment damage reached unbound IGameServer::giveDamage");
    server->giveDamage({target,amount,player,side,-1,{0.f,0.f,0.f},-1,false,true});
}
}

void originalAiRegisterBotDamage(AiBotRuntime& runtime,float amount,uint32_t victim,uint32_t attacker){
    auto* entry=runtime.botAt(victim);
    entry->pendingDamage=float(entry->pendingDamage+amount);
    // The source is overwritten even for a zero or negative contribution.
    runtime.botAt(victim)->damageSourceSlot=attacker;
}

void originalAiUpdateBotDamages(AiBotRuntime& runtime,const AiServerBotDamageServices& services){
    demand(services.environment,"BotManager damage needs the original environment publication slot");
    auto* environment=services.environment->active; // 0x718abc, before the first end check
    for(uint32_t slot=0;slot<runtime.registeredCount();++slot){
        auto* entry=runtime.botAt(slot);
        demand(bool(entry->isDead),"BotManager damage needs the registered bot's isDead method");
        if(!entry->isDead()&&entry->pendingDamage>0.f){
            demand(bool(services.registeredBot),"BotManager damage needs its actual BotInfo/BotMain association");
            auto* victim=services.registeredBot(slot);
            demand(victim,"BotManager damage encountered an absent victim BotMain");
            const uint32_t equipment=victim->currentEquipment;
            demand(bool(services.information),"BotManager damage requires the published Information manager");
            const auto* handles=services.information();
            demand(handles,"BotManager damage requires the actual Information handle pool");
            void* information=handles->lookup(equipment);
            demand(environment,"BotManager damage dereferences an absent captured BFEnvironment");
            demand(entry->damageSourceSlot.has_value(),"BotManager damage reached an unwritten attacker slot");
            const auto source=*entry->damageSourceSlot;
            (void)runtime.botAt(source); // guard original unchecked stable-slot read
            auto* attacker=services.registeredBot(source);
            environmentGiveDamage(*environment,information,attacker,entry->pendingDamage,services);
        }
        // This write follows the delivery. An interrupted dispatch must retain
        // the current amount. Dead, negative, unordered and zero entries clear.
        runtime.botAt(slot)->pendingDamage=0.f;
    }
}

int originalServerUpdateAI(const AiMainGlobals& globals,float dt,const AiServerPlayingServices& s){
    auto* captured=globals.main;
    if(!captured)return 0;
    demand(captured->owner,"Published IAIMain lacks its original adjusted owner");
    auto& main=*captured->owner;
    if(!main.initialization().originalInitializedByte())return 0;
    auto& clock=main.clock();
    clock.tick(dt);

    auto& manager=main.bots();
    auto& runtime=manager.runtime();
    AiBotRuntimeProviders bots;
    bots.capturePlanClock=[&]{return &currentTimer(globals);};
    bots.deltaTime=[&]{return currentTimer(globals).timeIncrease();};
    bots.budgetTime=[&]{return currentTimer(globals).updateTime();};
    bots.botSkill=[&]{return main.turnSettings().botSkill;};
    bots.buildObjectMap=[&]{manager.objectMap().rebuild(runtime,s.objects);};
    bots.updateDamages=[&]{originalAiUpdateBotDamages(runtime,s.damages);};
    bots.pathfinding=[&](double budget){
        auto& timer=currentTimer(globals); // actionPathfinding retains this IAITimer
        manager.paths().action(manager.objectMap(),runtime.config,budget,[&timer]{return timer.updateTime();});
    };
    bots.hearing=[&](double budget){
        auto sources=s.hearing;
        sources.cpuTime=bots.budgetTime;
        sources.aiTime=[&]{return currentTimer(globals).gameTime();};
        sources.activeBots=[&]() -> const std::list<unsigned>& {return runtime.active();};
        originalAiDispatchSounds(runtime.hearing,budget,sources);
    };

    AiMainActionSources prefix;
    const std::vector<float*> noSnapshot;
    std::optional<AiMainStrategicSide> selected;
    AiStrategicScheduleProviders phases;
    prefix.selectStrategicSide=[&](uint32_t cursor) -> AiMainStrategicSide* {
        auto* side=main.strategicSide(cursor+1u);
        if(!side)return nullptr;
        demand(bool(s.strategicForSide),"Server AI requires the selected side's strategic world");
        phases=s.strategicForSide(*side);
        auto& timer=currentTimer(globals); // SAI::update retains r28 throughout this call.
        phases.time=[&timer]{return timer.gameTime();};
        phases.deltaTime=[&timer]{return timer.timeIncrease();};
        phases.budgetTime=[&timer]{return timer.updateTime();};
        phases.updateFrequency=[&main]{return main.turnSettings().updateFrequency;};
        selected.emplace(AiMainStrategicSide{side->schedule(),noSnapshot,phases,&side->roster()});
        return &*selected;
    };
    prefix.numberOfSides=[&main]{return uint32_t(main.numberOfSides());};
    prefix.projectileSlots=&main.collision().projectiles();
    prefix.botManager=&runtime;
    prefix.botProviders=&bots;

    AiMainTailServices tail;
    tail.currentDebugRenderer=[&]{return main.debug().actualState();};
    if(s.renderResources)tail.debugResources=s.renderResources->debugBindings();
    tail.publishedGameTime=[&]{return currentTimer(globals).gameTime();};
    tail.attachedCamera=s.attachedCamera;
    AiMainContinuationSources continuation;
    continuation.publishedLod=s.publishedLod;
    continuation.lodBots=s.lodBots;
    continuation.publishedRadio=s.publishedRadio;
    continuation.publishedSettings=s.publishedSettings;
    continuation.publishedTimer=[&]{return &currentTimer(globals);};
    continuation.effects=&main.effects();
    continuation.effectsServices=s.effectServices;
    continuation.tail=&main.tailState();
    continuation.tailServices=&tail;
    (void)originalAiMainAction(main.actionState(),clock,prefix,continuation);
    return 0;
}

void originalBindServerPlayingAI(ServerPlayerPhaseCalls& frame,const AiMainGlobals& globals,
    const AiServerPlayingServices& services){
    frame.updateAI=[&globals,&services](float dt){(void)originalServerUpdateAI(globals,dt,services);};
}
}
