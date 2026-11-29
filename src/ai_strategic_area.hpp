// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_spawn_selection.hpp"
namespace bf {
// The startup spatial/temperature projection of AIStrategicArea. Later area
// update/strategy producers must update this state; it is not a fixed map label.
struct AiStrategicAreaSpatial {
    AiSpawnPosition corner{};
    std::array<AiSpawnPosition,2> sidePosition{};
    std::array<float,2> extentRadius{},temperature{};
    float basicTemperature=0,vehicleSearchRadius=0;
};
AiStrategicAreaSpatial originalAiStrategicAreaSpatial(AiSpawnPosition firstCorner,
    AiSpawnPosition secondCorner,float basicTemperature);
float originalAiStrategicAreaGravity(const AiStrategicAreaSpatial&,AiSpawnWorldPosition,int side);
struct AiStrategicGravityProvider {
    int objectId=-1;
    std::function<float(AiSpawnWorldPosition,int)> gravity;
};
// Manager insertion order, ordered <= skips from initial -1; NaN selects. Base
// AIStrategicObject gravity is zero; preserve those entries when present.
std::optional<int> originalAiClosestStrategicObject(const std::vector<AiStrategicGravityProvider>&,
    AiSpawnWorldPosition,int side);
}
