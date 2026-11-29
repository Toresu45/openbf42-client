// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <vector>
namespace bf {
class AiStrategicRoster;
// SAI::update retains the next phase across CPU-budget yields. Neither the
// original timing origin nor phase18 is an instruction to start a new round.
struct AiStrategicSchedule {
    unsigned phase=18;
    float timingOrigin=-1000.0f; // SAI+1f8, constructor/reset value; update never writes it.
};
struct AiStrategicScheduleProviders {
    // Exact AIMain/IAITimer virtuals: gameTime+8, tickDelta+c, elapsed high-
    // resolution counter seconds+10. Keeping each query
    // distinct matters when the original world/CPU timer advances between calls.
    std::function<double()> time,deltaTime,budgetTime;
    std::function<float()> updateFrequency;
    std::function<void()> updateStrengths;
    // Calls the original SAIMap::update body; this adapter applies updateMap's
    // 0.95 single-precision budget scale. False retains phase1 for next call.
    std::function<bool(float)> updateMap;
    std::function<void()> prepareUpdate;
    std::function<bool()> updateOneStrategicObject;
    std::function<void()> chooseStrategy,modifyTemperatures,updateBotPositions,
        updateDistribution,distributeResources,distributeDefence,distributeAttack,
        distributeArtillery,distributeWithoutAttack;
    std::function<float()> currentStrategyDefenceWeight;
};
// BotInfo+10 accumulates one fresh delta query per occupied stable slot, before
// phase dispatch, including unhandled phase values. Null slots are skipped.
// Missing phase producers reject rather than fabricate a successful update.
void originalAiUpdateStrategicSchedule(AiStrategicSchedule&,float cpuBudget,
    const std::vector<float*>& stableBotElapsed,const AiStrategicScheduleProviders&,
    const AiStrategicRoster* liveRoster=nullptr);
}
