// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>
#include <memory>
#include <set>
namespace bf {
// SAIMap conditional arrays, not EnemyStatistics' six combat categories.
// The caller must supply the actual completed map-update arrays for this side.
struct AiStrategyValues:std::array<float,48> {
    // SAIMap's fast threshold is unwritten unless the console sets it.
    // Other state lanes remain usable even when a fast-unit contribution is unknown.
    bool fastAttackDefined=true;
    float conditionalValue(size_t index)const;
};
struct AiStrategyCondition {
    enum Kind {Constant,Homogeneous,Heterogeneous} kind=Constant;
    int comparison=0,form=0,side=0,conditional=0,otherConditional=0,strength=0;
    float target=0,constant=0;
    bool abort=false;
    float compare(float,float)const;
    float evaluate(const AiStrategyValues& friendly,const AiStrategyValues& enemy)const;
};
struct AiStrategyPrerequisite {
    std::vector<std::pair<std::shared_ptr<AiStrategyCondition>,float>> conditions;
    float evaluate(const AiStrategyValues&,const AiStrategyValues&,bool alreadyActive)const;
};
struct AiTemperatureTreeModifiers;
struct AiStrategy {
    AiStrategy();
    std::shared_ptr<AiTemperatureTreeModifiers> tree;
    std::array<std::array<float,27>,3> objectModifiers;
    std::vector<int32_t> specificObjectModifiers;
    float aggression=.5f;
    std::optional<uint32_t> numberOfAttacks,numberOfDefences; // Setter-produced words.
    float objectModifier(int id)const;
    std::string name;
    float prerequisiteWeight=1,timeLimit=1e9f;
    std::shared_ptr<AiStrategyPrerequisite> prerequisite;
    std::set<const AiStrategy*> requiredPrevious,prohibitedPrevious;
    float calculate(const AiStrategyValues&,const AiStrategyValues&,const AiStrategy* previous)const;
};
// Original Wake strategy declarations. Commands without concrete consumers
// still report Unsupported, including general tree and specific-area setters.
class AiStrategyRegistry {
    std::map<std::string,std::shared_ptr<AiStrategyCondition>> conditions_;
    std::map<std::string,std::shared_ptr<AiStrategyPrerequisite>> prerequisites_;
    std::map<std::string,std::shared_ptr<AiStrategy>> strategies_;
    std::shared_ptr<AiStrategyCondition> condition_;
    std::shared_ptr<AiStrategyPrerequisite> prerequisite_;
    std::shared_ptr<AiStrategy> strategy_;
    std::array<std::shared_ptr<AiStrategy>,2> forced_{};
    bool debug_=false;
public:
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    bool debugEnabled()const{return debug_;}
    const AiStrategy* forcedStrategy(int side)const;
    void forceStrategy(const std::string&,int side);
    std::shared_ptr<AiStrategy> strategy(const std::string&)const;
    std::shared_ptr<AiStrategyCondition> condition(const std::string&)const;
    size_t strategyCount()const{return strategies_.size();}
};
struct AiStrategyContainer {
    std::shared_ptr<AiStrategy> strategy;
    float weight=0,nextWeight=0,started=0;
    int32_t repeats=1;
};
struct AiStrategyChoiceServices {
    std::function<double()> time;
    std::function<float()> sharedUniform;
    // Required original changeStrategy effects, in order: apply temperature
    // tree modifiers, visit strategic objects in manager order, clear their
    // assigned units then free attacker and defender BotInfo sets. This service must
    // perform those real operations before the caller records time/repeats.
    // No default/no-op implementation is supplied or admitted in the viewer.
    std::function<void(const AiStrategy&)> changeAssignments;
};
class AiStrategyChoice {
    std::vector<AiStrategyContainer> entries_;
    size_t current_=0;
    bool change(size_t,const AiStrategyChoiceServices&);
public:
    void add(std::shared_ptr<AiStrategy>); // original addStrategy resets cursor to first
    const auto& entries()const{return entries_;}
    size_t currentIndex()const{return current_;}
    const AiStrategy& current()const;
    // Original chooseStrategy0x623d44. Returns whether a container changed,
    // not whether a new lottery was drawn. Forced choice still evaluates its
    // prerequisite and visits every matching registered container.
    bool choose(const AiStrategyValues&,const AiStrategyValues&,
        const AiStrategyChoiceServices&,const AiStrategy* forced=nullptr);
};
}
