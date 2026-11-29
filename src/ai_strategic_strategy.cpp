// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_strategy.hpp"
#include "ai_strategic_side.hpp"
#include "ai_strategic_map.hpp"
#include "binary.hpp"
#pragma STDC FP_CONTRACT OFF

namespace bf {
namespace {
const std::vector<AiStrategicAreaRuntime*>& inventory(const AiStrategicAreaUpdateSources& sources){
    demand(bool(sources.strategicAreas),"Strategy needs the published object manager");
    const auto* inventory=sources.strategicAreas();
    demand(inventory,"Missing strategic object inventory");
    return *inventory;
}
}

void AiStrategicSide::chooseStrategy(const AiStrategicStrategySources& sources){
    auto manager=[&]{
        demand(bool(sources.publishedStrategies),"Strategy choice needs the published strategy manager");
        const auto* value=sources.publishedStrategies();
        demand(value,"Strategy manager lookup reached null");
        return value;
    };
    (void)manager()->debugEnabled();
    const AiStrategy* forced=manager()->forcedStrategy(side_);
    AiStrategyChoiceServices choice;
    choice.time=[&]{
        demand(bool(sources.publishedTimer),"Strategy choice needs the published game clock");
        const auto* clock=sources.publishedTimer();
        demand(clock,"Missing published strategy timer");
        return clock->gameTime();
    };
    choice.sharedUniform=sources.sharedUniform;
    choice.changeAssignments=[&](const AiStrategy& strategy){
        map_->setModifiers(strategy.tree.get());
        demand(sources.areaWorld,"Strategy change needs its actual area world");
        const auto& areas=inventory(*sources.areaWorld);
        const auto* storage=areas.data();
        for(size_t i=0;i<areas.size();++i){
            demand(areas.data()==storage && areas[i],"Strategy change reached invalidated or unbound area");
            originalAiReleaseAssignedResources(*areas[i],side_,*sources.areaWorld);
            demand(areas.data()==storage && i<areas.size() && areas[i],"Area invalidated during strategy resource release");
            const size_t index=static_cast<size_t>(side_-1); // forcedStrategy checked this side.
            originalAiFreeAvailableStrategicBots(*this,areas[i]->availableAttackers[index]);
            demand(areas.data()==storage && i<areas.size() && areas[i],"Area invalidated during attacker release");
            originalAiFreeAvailableStrategicBots(*this,areas[i]->availableDefenders[index]);
        }
    };
    strategies_.choose(map_->friendlyStates(),map_->enemyStates(),choice,forced);
}

void AiStrategicSide::modifyTemperatures(const AiStrategicAreaUpdateSources& sources){
    const auto& areas=inventory(sources);
    const auto* storage=areas.data();
    for(size_t i=0;i<areas.size();++i){
        demand(areas.data()==storage && areas[i],"Temperature pass reached an invalidated or unsupported area");
        auto& area=*areas[i];
        const auto& strategy=strategies_.current();
        const int status=area.tacticalStatus(side_);
        demand(status>=0 && status<3,"Area temperature status exceeds original modifier table");
        const size_t sideIndex=static_cast<size_t>(side_-1);
        auto& state=area.sides[sideIndex];
        const auto& modifiers=strategy.objectModifiers[size_t(status)];
        auto apply=[&](float weight){
            state.temperature*=weight;
            state.nonUnitTemperature*=weight;
        };
        for(size_t type=0;type<21;++type)
            if(area.objectTypeFlags & (1u<<type))apply(modifiers[type]);
        if(status==0){
            bool front=false;
            for(const auto* neighbour:area.neighbours){
                demand(neighbour,"Missing actual strategic area neighbour");
                if(neighbour->tacticalStatus(side_)==1){front=true;break;}
            }
            apply(modifiers[front ? 22 : 23]);
        }else{
            apply(modifiers[status==1 ? 24 : 26]);
        }
        demand(area.objectId.has_value(),"Strategy area lacks its manager-published ID");
        state.temperature*=strategy.objectModifier(*area.objectId);
        state.nonUnitTemperature*=strategy.objectModifier(*area.objectId);
        state.temperature+=area.additionalTemperature;
        state.nonUnitTemperature+=area.additionalTemperature;
        area.spatial.temperature[sideIndex]=state.temperature;
        (void)inventory(sources); // updateTemperature's final manager lookup, before returning temperature.
    }
}
}
