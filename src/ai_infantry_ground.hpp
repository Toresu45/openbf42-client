// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_medium_soldier.hpp"
namespace bf {
class AiBotMainOwner;
class AiServerSoldierWorld;
struct Terrain;
struct AiLiveInformation;
const std::vector<uint32_t>& originalAiObjectsBelow(AiBotMainOwner&,AiServerSoldierWorld&,const AiLiveInformation&,const std::function<float()>& radius);
const std::vector<uint32_t>& originalAiInfantryObjectsBelow(AiBotMainOwner&,AiServerSoldierWorld&,const AiLiveInformation&);
// BotMain::getObjectsPotentiallyBelowBot followed by BFEnvironment's
// infantry branch of getPathfindingHeightAndNormal, at the proposed X/Z.
AiMediumSoldierGround originalAiEquipmentPathGround(AiBotMainOwner&,AiServerSoldierWorld&,const Terrain&,
    const AiLiveInformation&,float fallStep,const std::function<float()>& radius,float x,float z);
AiMediumSoldierGround originalAiInfantryPathGround(AiBotMainOwner&,AiServerSoldierWorld&,const Terrain&,
    const AiLiveInformation&,float x,float z);
}
