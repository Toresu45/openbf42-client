// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "conquest.hpp"
#include "soldier_lifecycle.hpp"
#include <memory>
namespace bf {
class AiEncounterFire;
struct Terrain;
class AiPathfindingSetup;
// A staged beachhead practice start. The flag and its capture rules are the
// live Co-op level's control point. The scenario selects the objective.
class AiInfantryObjective {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    AiInfantryObjective(Vfs&,const Terrain&,const AiPathfindingSetup&,const SoldierSpawnCatalog&,size_t maximumBots);
    ~AiInfantryObjective();
    AiInfantryObjective(const AiInfantryObjective&)=delete;
    ConquestState& game();
    const ConquestState& game()const;
    size_t pointIndex()const;
    const M4& spawn(size_t actor)const;
    V3 orderPosition()const;
    void issueOrder(AiEncounterFire&,const std::function<float()>& sharedUniform)const;
    std::vector<ConquestControlEvent> advance(float dt,const std::vector<ConquestPlayer>&);
};
}
