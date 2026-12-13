// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_pool.hpp"
#include "ai_bot_construction.hpp"
namespace bf {
AiRetainedBotPool::AiRetainedBotPool(AiBotRuntime& runtime,AiPlayerSharedState& players,
    AiRetainedBotPoolSources sources):runtime_(runtime){
    demand(runtime.registeredCount()==0,"Retained BotManager construction requires an unpopulated actual registered vector");
    demand(bool(sources.maximumBots),"Retained BotManager construction requires the actual max-bot settings getter");
    // Original getter result is compared as unsigned capacity before the
    // signed loop below. In particular the default -1 fails reserve first.
    runtime.reserveRegisteredSlots(uint32_t(sources.maximumBots()));
    for(int32_t id=0;id<sources.maximumBots();++id){
        auto player=std::make_unique<AiPlayerOwner>(players);
        demand(bool(sources.behaviorCount),"Retained BotManager construction reached an unresolved behavior-count getter");
        auto bot=originalUnboundAiBotMain(std::move(player),uint32_t(id),sources.behaviorCount,sources.aiTime,sources.botBehaviorByte);
        entries_.push_back(std::move(bot));
    }
    playerBotIds_.assign(256,-1);
}
void AiRetainedBotPool::publishPlayerBot(uint32_t playerId,uint32_t botId){
    if(playerBotIds_.size()<playerId){
        demand(playerId<=0x3fffffffu,"Original player-to-bot vector allocation exceeds its four-byte element maximum");
        playerBotIds_.resize(playerId,-1);
    }
    demand(playerId<playerBotIds_.size(),"Original player-to-bot map store is outside resize-to-ID allocation");
    playerBotIds_[playerId]=int32_t(botId);
}
AiRetainedBotPool::~AiRetainedBotPool()=default;
const AiBotMainOwner* AiRetainedBotPool::front()const{return entries_.empty()?nullptr:entries_.front().get();}
const AiBotMainOwner& AiRetainedBotPool::at(size_t index)const{
    demand(index<entries_.size(),"Unassigned BotManager pool index out of range");
    auto item=entries_.begin();std::advance(item,index);return **item;
}
}
