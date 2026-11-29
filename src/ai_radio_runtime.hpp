// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_morale.hpp"
#include "ai_bot_decisions.hpp"
#include "ai_main_clock.hpp"
#include <array>
namespace bf {
class SoldierPlayerOwner;
// Original stream extractor, including unknown->0 and the retail Ship/Unit
// spelling alias. This is not the UI's separate message descriptor table.
unsigned originalAiRadioMessage(const std::string&);
struct AiRadioSubscription {
    std::optional<bool> enabled;
    std::optional<float> decay,gain;
};
class AiRadioRuntime {
    std::array<AiRadioSubscription,60> subscriptions_;
    std::vector<std::array<float,60>> strengths_;
    double lastUpdate_=0;
    void checkMessage(unsigned)const;
    void checkCount(int)const;
public:
    // AISettings::setMaxNBots constructs the shared instance before ai.init.
    explicit AiRadioRuntime(int actualMaximumBots);
    size_t capacity()const{return strengths_.size();}
    double lastUpdateTime()const{return lastUpdate_;}
    const AiRadioSubscription& subscription(unsigned)const;
    void setLastUpdateTime(double);
    void subscribe(unsigned);
    void subscribe(unsigned,float duration);
    void subscribe(unsigned,float duration,float gain);
    float strength(unsigned message,unsigned stableBotIndex)const;
    void receive(unsigned message,float strength,unsigned stableBotIndex);
    void receiveBroadcast(unsigned message,unsigned stableBotIndex);
    // Reads actual settings count before time; time is queried again only if
    // the half-second update executes. Neither reset nor subscribe resets time.
    bool update(const std::function<int()>& actualMaximumBots,const std::function<double()>& gameTime);
    bool update(int actualMaximumBots,const AiMainClock&);
    bool reset(int actualMaximumBots);
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
// Binds the actual manager entries to independently owned BFPlayers. No new
// soldier, bot ID, Information pool or alternate recipient list is created.
class AiRadioRecipients {
    AiBotRuntime& manager_;
    const AiLiveInformationWorld& information_;
    std::map<AiBotRuntimeEntry*,SoldierPlayerOwner*> players_;
public:
    AiRadioRecipients(AiBotRuntime&,const AiLiveInformationWorld&);
    void bindPlayer(unsigned stableBotIndex,SoldierPlayerOwner&);
    void send(AiRadioRuntime&,unsigned message,int side,int senderPlayerId,
        const std::array<float,3>& position,float radius,bool broadcast)const;
};
struct AiBotOrder {
    std::shared_ptr<const std::vector<float>> modifiers;
    uint8_t behavior=0;
};
// Original manager creation path: all-one weights, named Idle behavior.
AiBotOrder originalAiIdleOrder(const AiBehaviorRegistry&);
class AiBotOrderState {
    AiBotMorale& morale_;
    std::optional<uint8_t> behavior_;
    std::vector<uint32_t> targets_,otherTargets_;
public:
    explicit AiBotOrderState(AiBotMorale& morale):morale_(morale){}
    bool receive(const AiBotOrder&);
    bool receive(const AiBotOrder&,const std::vector<uint32_t>&);
    void clearOrderedTargets(){targets_.clear();behavior_=UINT8_MAX;}
    bool isOrderedBehavior(uint8_t)const;
    bool isOrderedObject(uint32_t,uint8_t)const;
    const std::vector<uint32_t>& targets(uint8_t)const;
};
}
