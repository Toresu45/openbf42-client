// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include "ai_player_owner.hpp"
#include <list>
namespace bf {
class AiBotMainOwner;
struct AiRetainedBotPoolSources {
    // Original IAISettings virtual+8 and +c. Constructor loop tests and
    // concrete component constructors retain separate live getter calls.
    std::function<int32_t()> maximumBots,behaviorCount;
    // The real already-published IAITimer virtual+8, read inside BotMain.
    std::function<double()> aiTime;
    // Separately published BotMain::mu8NBehaviours, not a third virtual+c read.
    std::function<uint8_t()> botBehaviorByte;
};
// The +0x24 unassigned BotMain list and final +0x60 player-ID map constructor
// subgroup. It does not register bots, publish Main or own active/dead queues.
class AiRetainedBotPool {
    AiBotRuntime& runtime_;
    std::list<std::unique_ptr<AiBotMainOwner>> entries_;
    std::vector<int32_t> playerBotIds_;
public:
    AiRetainedBotPool(AiBotRuntime&,AiPlayerSharedState&,AiRetainedBotPoolSources);
    ~AiRetainedBotPool();
    AiRetainedBotPool(const AiRetainedBotPool&)=delete;
    AiRetainedBotPool& operator=(const AiRetainedBotPool&)=delete;
    AiBotRuntime& runtime()const{return runtime_;}
    size_t size()const{return entries_.size();}
    const AiBotMainOwner* front()const;
    const AiBotMainOwner& at(size_t)const;
    const auto& playerBotIds()const{return playerBotIds_;}
    //7163bc..716440. Preserves the original resize-to-ID (not ID+1) and
    // rejects its out-of-range store rather than silently fixing the boundary.
    void publishPlayerBot(uint32_t playerId,uint32_t botId);
    // No generic take/recycle/reset operation: addBot's real admission and
    // rebinding phases must precede removal. addUnspawnedBot never takes here.
};
}
