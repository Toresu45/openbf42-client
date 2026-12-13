// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_strategic_map.hpp"
#include "ai_strategic_side.hpp"
#include "ai_strategic_distribution.hpp"
#include "ai_strategic_settings.hpp"
#include "ai_strategic_area_update.hpp"
namespace bf {
class AiStrategicAreaRegistry;
struct AiStrategicTurnWorld {
    std::function<const AiStrategicAreaRegistry*()> areaManager;
    std::function<int()> maximumBots,strategicStrengthCount;
    AiStrategicOrderSources orders;
    AiStrategicMapUpdateSources map;
    AiStrategicStateSources state;
    std::function<const AiStrategyRegistry*()> strategies;
    std::function<float()> sharedUniform;
    std::function<AiStrategicAreaUpdateSources(AiStrategicSide&)> areaUpdate;
    std::function<const AiStrategicInformation*(void*)> unit;
    std::function<const AiStrategicTurnSettings*()> settings;
    const AiKitRegistry* kits = nullptr;
    AiSpawnSelectionScratch* sharedSpawnScratch = nullptr;
    AiStrategicRosterProviders roster;
    std::function<AiSpawnEnvironment(AiStrategicSide&)> spawnEnvironment;
};
// The server adds the selected SAI's captured timer. Later phase services can
// be supplied by their individual owners as they become available.
AiStrategicScheduleProviders originalAiStrategicTurn(AiStrategicSide&, const AiStrategicTurnWorld&);
}
