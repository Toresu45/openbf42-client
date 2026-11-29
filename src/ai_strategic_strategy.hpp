// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_strategic_area_update.hpp"
#include "ai_strategy.hpp"

namespace bf {
class AiMainClock;
struct AiStrategicStrategySources {
    std::function<const AiStrategyRegistry*()> publishedStrategies;
    std::function<const AiMainClock*()> publishedTimer;
    std::function<float()> sharedUniform;
    const AiStrategicAreaUpdateSources* areaWorld=nullptr;
};
}
