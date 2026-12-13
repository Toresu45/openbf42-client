// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_take_cover.hpp"
#include "ai_infantry_scout_behavior.hpp"
#include "ai_cover_selection.hpp"
#include "ai_strategic_runtime.hpp"
namespace bf {
// Real/observed Known data. Position, confidence, Mobile and battle strength
// retain their observed Known snapshots. The original Unit occupancy and
// inherited Armament last-fired getters deliberately query the actual object;
// null last-fired weapon is an actual empty slot.
struct AiTakeCoverInformation:AiFireTargetInformation {
    std::function<bool()> unitIsOccupied;
    std::function<const AiWeaponTemplate*()> lastFiredWeapon;
    std::function<uint32_t()> sector;
};
inline const AiWeaponTemplate* originalAiWeaponDefinition(const std::shared_ptr<AiHandWeapon>& weapon){
    return weapon?&weapon->definition():nullptr;
}
struct AiTakeCoverDanger {
    enum Kind {None,Fire,Information} kind=None;
    const AiFireObject* fire=nullptr;
    uint32_t information=UINT32_MAX;
};
struct AiInfantryTakeCoverBehaviorState {
    bool changed=true;float urgency=0;
    uint32_t cover=UINT32_MAX;
    AiTakeCoverDanger danger;
    AiInfantryTakeCoverGeneratorState generator;
};
// Actual AIStrategicArea ownership/adjacency projection. A null assigned area
// means no strategic object; other object types retain their exact getType().
struct AiTakeCoverStrategicObject {
    int type=0;
    const AiStrategicAreaRuntime* area=nullptr;
    std::vector<const AiTakeCoverStrategicObject*> neighbors;
};
using AiTakeCoverStrategicAreas=std::map<const AiStrategicAreaRuntime*,AiTakeCoverStrategicObject>;
void bindAiTakeCoverStrategicAreas(AiTakeCoverStrategicAreas&,const std::vector<AiStrategicAreaRuntime*>&);
std::optional<AiSpawnPosition> originalAiTakeCoverStrategicDanger(
    const AiTakeCoverStrategicObject*,const std::function<int()>& side);
struct AiInfantryTakeCoverBehaviorServices {
    std::function<const AiTakeCoverInformation*()> current;
    std::function<const AiTakeCoverInformation*(uint32_t)> resolve;
    // Sector Information may be scenery, not a Soldier. Resolve via the same
    // shared original generation manager and actual Cover Information owner.
    std::function<const AiFireTargetInformation*(uint32_t)> resolveSector;
    const AiIncomingFireMemory* incoming=nullptr;
    const AiBotHearingMemory* hearing=nullptr;
    std::function<const std::vector<const AiSpottedObject*>&()> enemies;
    std::function<int()> side;
    std::function<double()> time;
    std::function<bool(uint8_t)> isOrderedBehavior;
    std::function<bool()> isTakingOrders;
    std::function<const std::vector<uint32_t>&(uint8_t)> orderList;
    std::function<bool(uint32_t,uint8_t)> isOrderedObject;
    std::function<float()> orderedMemoryFactor;
    std::function<float(unsigned)> radioValue;
    const AiCoverSelectionServices* selection=nullptr;
    AiSightQueryWorld* sight=nullptr;
    std::function<AiSightIdentity(const AiFireTargetInformation&)> objectAiIdentity;
    std::function<int()> lod;
    std::function<bool()> strategicEnabled;
    std::function<const AiTakeCoverStrategicObject*()> assignedStrategicObject;
    std::function<float(float,float)> terrainHeight;
};
// Internal BBTakeCoverInfantry::unInit, distinct from inherited base reset.
void originalAiInfantryTakeCoverUninitialize(AiInfantryTakeCoverBehaviorState&);
float originalAiInfantryTakeCoverUrgency(AiInfantryTakeCoverBehaviorState&,uint8_t behavior,
    bool reevaluate,float weight,const AiInfantryTakeCoverBehaviorServices&);
std::shared_ptr<AiDecisionBehavior> originalAiInfantryTakeCoverBehavior(
    const AiBehaviorDeclaration&,AiInfantryTakeCoverBehaviorServices,
    AiInfantryTakeCoverPlanServices,AiInfantryTakeCoverBehaviorState initial={});
}
