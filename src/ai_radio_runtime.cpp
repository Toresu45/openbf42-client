// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_radio_runtime.hpp"
#include "player_ownership.hpp"
#include <algorithm>
#include <cmath>
#include <cctype>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original AIRadio requires its actual runtime provider");return f(std::forward<A>(a)...);
}
float scalar(const std::string& s){size_t used=0;const float f=std::stof(s,&used);demand(used==s.size(),"Invalid radio scalar");return f;}
}
unsigned originalAiRadioMessage(const std::string& name){
    static const std::pair<const char*,unsigned> names[]={
        {"RMRoger",1},{"RMNegative",2},{"RMPickup",8},{"RMReinforcement",9},
        {"RMAntitankSupport",10},{"RMNavalSupport",11},{"RMAirSupport",12},{"RMArtilleryReady",13},
        {"RMArtillerySupport",59},{"RMArmorSpotted",15},{"RMInfantrySpotted",16},{"RMUnitSpotted",17},
        {"RMShipSpotted",17},{"RMSubmarineSpotted",19},{"RMAirplaneSpotted",20},{"RMScoutSpotted",21},
        {"RMControlPoint1",22},{"RMControlPoint2",23},{"RMControlPoint3",24},{"RMControlPoint4",25},
        {"RMControlPoint5",26},{"RMControlPoint6",27},{"RMControlPoint7",28},{"RMControlPointAuto",50},
        {"RMLocalDefending",29},{"RMLocalAttacking",30},{"RMLocalRoger",31},{"RMLocalNegative",32},
        {"RMLocalWait",36},{"RMLocalGo",49},{"RMLocalFollowMe",48},{"RMLocalStickTogether",47},
        {"RMLocalGetIn",51},{"RMLocalFireInHole",39},{"RMLocalTakeCover",41},{"RMLocalCheckYourSix",52},
        {"RMLocalAbandonShip",53},{"RMLocalBailOut",42},{"RMLocalCoverMe",43},{"RMLocalHoldPosition",44},
        {"RMLocalYouTakePoint",45},{"RMLocalFallBack",46},{"RMLocalHoldFire",38},{"RMLocalFire",37},
        {"RMLocalMedic",40},{"RMLocalNeedRepairs",54},{"RMNumberOfRadioMessages",60}};
    for(const auto& item:names)if(name==item.first)return item.second;return 0;
}
AiRadioRuntime::AiRadioRuntime(int count){
    demand(count>=0&&count<=65536,"Native AIRadio allocation guard");strengths_.resize(size_t(count));
    // Retail writes the shared flags within the per-bot loop. Zero bots leaves
    // those bytes unwritten; optional storage preserves that admission boundary.
    if(count)for(auto& item:subscriptions_)item.enabled=false;
}
void AiRadioRuntime::checkMessage(unsigned message)const{demand(message<subscriptions_.size(),"Native AIRadio message-array guard");}
void AiRadioRuntime::checkCount(int count)const{demand(count>=0&&size_t(count)<=strengths_.size(),"Original AIRadio settings exceed its allocation");}
const AiRadioSubscription& AiRadioRuntime::subscription(unsigned m)const{checkMessage(m);return subscriptions_[m];}
void AiRadioRuntime::setLastUpdateTime(double value){lastUpdate_=value;}
void AiRadioRuntime::subscribe(unsigned m){checkMessage(m);subscriptions_[m]={true,.1f,.5f};}
void AiRadioRuntime::subscribe(unsigned m,float duration){subscribe(m,duration,.5f);}
void AiRadioRuntime::subscribe(unsigned m,float duration,float gain){checkMessage(m);subscriptions_[m]={true,float(1.f/duration),gain};}
float AiRadioRuntime::strength(unsigned m,unsigned bot)const{checkMessage(m);demand(bot<strengths_.size(),"Native AIRadio bot-index guard");return strengths_[bot][m];}
void AiRadioRuntime::receive(unsigned m,float input,unsigned bot){
    const float old=strength(m,bot);const auto& s=subscriptions_[m];demand(s.gain.has_value(),"Original AIRadio gain not initialized by subscription");
    const float residual=float(1.f-old),scaled=float(input*residual);
    strengths_[bot][m]=std::fma(*s.gain,scaled,old);
}
void AiRadioRuntime::receiveBroadcast(unsigned m,unsigned bot){
    const float old=strength(m,bot);const auto& s=subscriptions_[m];demand(s.gain.has_value(),"Original AIRadio gain not initialized by subscription");
    strengths_[bot][m]=std::fma(*s.gain,float(1.f-old),old);
}
bool AiRadioRuntime::update(const std::function<int()>& count,const std::function<double()>& time){
    const int n=call(count);checkCount(n);const float delta=float(call(time)-lastUpdate_);
    if(delta<.5f)return false;
    for(unsigned m=0;m<subscriptions_.size();++m){const auto& s=subscriptions_[m];
        demand(s.enabled.has_value(),"Original AIRadio subscription flag is unwritten");if(!*s.enabled)continue;
        demand(s.decay.has_value(),"Original AIRadio subscribed decay unavailable");
        for(int b=0;b<n;++b){float value=-std::fma(delta,*s.decay,-strengths_[size_t(b)][m]);
            // PPC bge after compare(0,value) takes the zero path for unordered.
            if(!(0.f<value))value=0;strengths_[size_t(b)][m]=value;
        }
    }
    lastUpdate_=call(time);return true;
}
bool AiRadioRuntime::update(int count,const AiMainClock& clock){return update([count]{return count;},[&]{return clock.gameTime();});}
bool AiRadioRuntime::reset(int count){checkCount(count);for(int b=0;b<count;++b){for(auto& s:subscriptions_)s.enabled=false;strengths_[size_t(b)].fill(0);}return true;}
AiStartupCommandResult AiRadioRuntime::dispatch(const AiStartupCommand& command){
    std::string name=command.name;for(char& c:name)c=char(std::tolower(static_cast<unsigned char>(c)));
    if(name!="airadio.subscribetomessage")return {};
    try{const auto& a=command.args;demand(a.size()>=1&&a.size()<=3,"Original radio subscription arguments");const unsigned m=originalAiRadioMessage(a[0]);
        if(a.size()==1)subscribe(m);else if(a.size()==2)subscribe(m,scalar(a[1]));else subscribe(m,scalar(a[1]),scalar(a[2]));
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
AiRadioRecipients::AiRadioRecipients(AiBotRuntime& manager,const AiLiveInformationWorld& information):manager_(manager),information_(information){}
void AiRadioRecipients::bindPlayer(unsigned index,SoldierPlayerOwner& player){
    auto* entry=manager_.registeredEntry(index);demand(entry&&player.bot,"Original AIRadio requires a real registered AI player");
    const auto old=players_.find(entry);demand(old==players_.end()||old->second==&player,"AIRadio player rebinding requires original manager reactivation");players_[entry]=&player;
}
void AiRadioRecipients::send(AiRadioRuntime& radio,unsigned message,int side,int sender,const std::array<float,3>& position,float radius,bool broadcast)const{
    const auto& channel=radio.subscription(message);demand(channel.enabled.has_value(),"Original AIRadio subscription flag is unwritten");if(!*channel.enabled)return;
    for(unsigned i=0;i<manager_.registeredCount();++i){auto* bot=manager_.botAt(i);if(!bot)continue;
        if(call(bot->side)!=side||call(bot->isDead))continue;
        auto player=players_.find(bot);demand(player!=players_.end(),"Original AIRadio recipient lacks actual BFPlayer binding");
        if(player->second->player.id==sender)continue;
        if(broadcast){radio.receiveBroadcast(message,i);continue;}
        const auto* equipment=call(bot->currentEquipment);const auto* info=information_.identify(equipment);if(!info)continue;
        const auto p=info->position();const float y=p[1]-position[1],z=p[2]-position[2],x=p[0]-position[0];
        const float square=std::fma(z,z,std::fma(x,x,float(y*y)));const float distance=float(std::sqrt(double(square)));
        // The original is radius/distance, with no clamp or zero-distance guard.
        if(distance<=radius)radio.receive(message,float(radius/distance),i);
    }
}
AiBotOrder originalAiIdleOrder(const AiBehaviorRegistry& registry){
    const int count=registry.behaviorCount();demand(count>=0&&count<=256,"Original Idle order requires registered behavior count");
    return {std::make_shared<const std::vector<float>>(size_t(count),1.f),uint8_t(registry.behavior("Idle"))};
}
bool AiBotOrderState::receive(const AiBotOrder& order){
    return morale_.receiveOrderWeightsAndTargets(order.modifiers,[&]{behavior_=order.behavior;targets_.clear();});
}
bool AiBotOrderState::receive(const AiBotOrder& order,const std::vector<uint32_t>& targets){
    return morale_.receiveOrderWeightsAndTargets(order.modifiers,[&]{behavior_=order.behavior;targets_.clear();targets_.insert(targets_.end(),targets.begin(),targets.end());});
}
bool AiBotOrderState::isOrderedBehavior(uint8_t behavior)const{demand(behavior_.has_value(),"Original BotMain order behavior has not been written by receiveOrder");return *behavior_==behavior;}
const std::vector<uint32_t>& AiBotOrderState::targets(uint8_t behavior)const{return isOrderedBehavior(behavior)?targets_:otherTargets_;}
bool AiBotOrderState::isOrderedObject(uint32_t object,uint8_t behavior)const{
    if(!morale_.takingOrders()||targets_.empty())return false;
    return isOrderedBehavior(behavior)&&std::find(targets_.begin(),targets_.end(),object)!=targets_.end();
}
}
