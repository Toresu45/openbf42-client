// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_decision.hpp"
namespace bf {
struct AiEncounterWorld;
class SoldierPlayerOwner;
class AiInfantryTargetContext;
class AiInfantryPracticeRows {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    AiInfantryPracticeRows(AiEncounterWorld&,SoldierPlayerOwner&,AiInfantryTargetContext&,
        AiFireTargetServices&,AiBotPlanState&,bool& updateEquipment);
    ~AiInfantryPracticeRows();
    std::shared_ptr<AiDecisionBehavior> behavior(const AiBehaviorDeclaration&);
};
}
