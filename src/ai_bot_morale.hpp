// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <algorithm>
#include <cstdint>
#include <memory>
namespace bf {
// An allocation may exist before calculateMods writes it. Values are exposed
// only after their actual producer; zeroed native backing is not evidence.
class AiBotWeightArray {
    std::vector<float> values_;
    std::vector<bool> known_;
public:
    AiBotWeightArray()=default;
    explicit AiBotWeightArray(std::vector<float> values):values_(std::move(values)),known_(values_.size(),true){}
    void resize(size_t n){values_.resize(n);known_.resize(n,false);}
    size_t size()const{return values_.size();}
    bool empty()const{return values_.empty();}
    bool allUnknown()const{return std::none_of(known_.begin(),known_.end(),[](bool x){return x;});}
    std::optional<float> operator[](size_t i)const{return known_.at(i)?std::optional<float>(values_.at(i)):std::nullopt;}
    float get(size_t)const;
    void set(size_t,float);
    const std::vector<float>& values()const;
};
struct AiBotMoralState {
    float morale=.5f,sensitivity=1;
    uint8_t mode=0xff;
    bool takingOrders=false,ordersExpired=false;
    std::shared_ptr<const std::vector<float>> orders,modifiers;
    const AiBotWeightArray* temporaryOrders=nullptr;
};
struct AiMoralMode {
    float probability=0;
    std::shared_ptr<const std::vector<float>> modifiers;
    bool takingOrders=false;
};
// These definitions correspond to BotMoral/ BotMoralAdmin. Custom console
// construction is not recovered; public definitions permit discriminating
// component tests without claiming custom-mod startup admission.
struct AiMoralBand {
    std::vector<AiMoralMode> modes;
    std::optional<uint16_t> selected;
    const AiMoralMode& select(const std::function<float()>& sharedUniform);
};
struct AiMoralAdmin {
    std::vector<float> thresholds;
    std::vector<std::shared_ptr<AiMoralBand>> bands;
};
class AiMoralRegistry {
    std::function<int()> behaviorCount_;
    std::map<std::string,std::shared_ptr<AiMoralAdmin>> named_;
    std::map<int,std::shared_ptr<AiMoralAdmin>> standard_;
public:
    explicit AiMoralRegistry(std::function<int()> behaviorCount):behaviorCount_(std::move(behaviorCount)){}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    std::shared_ptr<AiMoralAdmin> find(const std::string&);
    std::shared_ptr<AiMoralAdmin> standard(int side)const;
};
class AiBotMorale {
    std::shared_ptr<const std::vector<float>> basic_,personality_;
    std::shared_ptr<AiMoralAdmin> admin_;
    std::function<float()> random_;
    std::unique_ptr<AiBotWeightArray> ownedWeights_;
    std::unique_ptr<AiBotMoralState> ownedState_;
    AiBotWeightArray& weights_;
    AiBotMoralState& state_;
    std::function<uint8_t()> count_;
public:
    // Initial .5 and sensitivity 1 are BotManager addBot/addUnspawnedBot inputs.
    // sharedUniform must use the actual global DICE stream in live composition.
    AiBotMorale(std::shared_ptr<const std::vector<float>> basic,
        std::shared_ptr<const std::vector<float>> personality,
        std::shared_ptr<AiMoralAdmin>,std::function<float()> sharedUniform,
        float initial=.5f,float sensitivity=1.f);
    // Original BotMain field binding: writes the supplied one true weight
    // allocation/state. Constructor does not evaluate or invent initial orders.
    AiBotMorale(std::shared_ptr<const std::vector<float>> basic,
        std::shared_ptr<const std::vector<float>> personality,
        std::shared_ptr<AiMoralAdmin>,std::function<float()> sharedUniform,
        AiBotWeightArray&,AiBotMoralState&,std::function<uint8_t()> behaviorByte);
    // Called at the original constructor's admin phase. Same-band evaluation
    // does not draw random numbers or recalculate output weights.
    bool evaluate();
    bool update(float actualMoralDelta);
    void calculate();
    // Only receiveOrder's modifier/takingOrders/calculateMods suboperation.
    // Full order identity/target-list replacement is the caller's responsibility.
    bool receiveOrderWeights(std::shared_ptr<const std::vector<float>>);
    // Full BotMain receiveOrder phase: weights pointer, identity/target-list
    // replacement, then recalculation. Refused orders do not invoke targets.
    bool receiveOrderWeightsAndTargets(std::shared_ptr<const std::vector<float>>,
        const std::function<void()>& replaceTargets);
    const std::vector<float>& weights()const;
    float morale()const{return state_.morale;}
    uint8_t mode()const{return state_.mode;}
    bool takingOrders()const{return state_.takingOrders;}
    const AiBotWeightArray& weightStorage()const{return weights_;}
    const AiBotMoralState& state()const{return state_;}
};
}
