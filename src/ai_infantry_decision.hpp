// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_decisions.hpp"
#include "ai_infantry_fire_internal.hpp"
#include "ai_infantry_fire_selection.hpp"
namespace bf {
struct AiInfantryFireDecisionServices {
    AiFireTargetServices urgency;
    // Resolve the requested generation, target Physical and this bot's Spotted
    // record before entering createPlan. False runs the retail expired branch.
    std::function<bool(uint32_t)> bindTarget;
    AiInfantryFireSelectionServices* selection=nullptr;
    AiInfantryFireInternalServices* internal=nullptr;
    std::function<const char*(uint32_t,int)> unavailableTargetPlan={};
};
std::shared_ptr<AiDecisionBehavior> originalAiInfantryFireBehavior(const AiBehaviorDeclaration&,AiInfantryFireDecisionServices);
}
