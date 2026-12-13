// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_information_grid.hpp"
#include "ai_strategic_area.hpp"
#include "ai_enemy_statistics.hpp"
#include <set>
namespace bf {
// Typed view of actual, generation-validated Information. Missing Unit or
// secondary providers never silently become empty/zero estimates.
struct AiAreaInformation {
    uint32_t types=0,flags=0;
    float temperature=0;
    std::function<float()> security;
    std::function<int()> side,physicalStrengthType;
    std::function<bool()> occupied;
    std::function<const std::array<float,6>&()> battleStrength;
    std::function<const std::array<float,2>&()> strategicStrength;
    std::function<uint32_t(int&,int)> firstSecondary,nextSecondary;
};
struct AiStrategicAreaObservation {
    int status=2,assignedStrength=0,enemyStrategicStrength=0;
    int friendlyCount=0,enemyCount=0;
    float temperature=0,nonUnitTemperature=0,control=0,friendlyStrength=0,enemyStrength=0;
    std::array<float,6> enemyBattleSample{};
    std::array<int,6> enemyCategorySample{};
    std::array<float,2> enemyStrategicSample{};
    std::array<int,2> enemyStatusSample{};
    // The only four intervening PPC stack words initialized by this call.
    // Present exactly when the CP query executed, whether or not it found one.
    std::optional<std::array<float,4>> controlPointQueryWords;
};
struct AiStrategicAreaSample {
    float weight=1.f;
    int32_t count=0;
    std::array<std::optional<float>,6> values,counts;
    AiStrategicAreaSample(){values.fill(0.f);counts.fill(0.f);}
};
struct AiStrategicAreaRuntime {
    AiStrategicAreaSpatial spatial;
    uint32_t objectTypeFlags=0;
    int controlPointId=-1;
    // isAttack (+e8/+e9) also selects the first assigned-strength channel.
    std::array<bool,2> firstAssignedStrength{true,true},takeable{true,true};
    std::array<std::set<int>,2> presentUnits;
    std::array<AiStrategicAreaObservation,2> sides;
    // Strategic-object base +44/+50 sets, distinct from presentUnits.
    std::array<std::set<int>,2> assignedUnits,availableAttackers,availableDefenders;
    float additionalTemperature=0.f; // +1a8
    std::optional<int> objectId; // +ec, assigned by the object manager
    // Area +120 and +12c are independently authored collections. This typed
    // projection supports lists whose entries have actual area state.
    std::vector<const AiStrategicAreaRuntime*> neighbours,neighbouringObjects;
    std::array<AiEnemyStatistics,2> battleStatistics;
    std::array<AiStrategicAreaSample,2> strategicStatistics;
    std::array<float,2> ownedDefenseInput{}; // Object C2 +b0/+b4
    std::array<uint8_t,2> dirty{1,1};
    std::array<std::vector<uint8_t>,2> groupDirty;
    explicit AiStrategicAreaRuntime(AiStrategicAreaSpatial);
    AiStrategicAreaRuntime(AiStrategicAreaSpatial,int actualVehicleGroupCount);
    float control(int side)const;
    int tacticalStatus(int side)const;
};
struct AiStrategicAreaServices {
    const AiInformationHandles& handles;
    std::function<AiAreaInformation(void*)> information;
    std::function<AiInformationGrid&(int,bool)> grid;
    // nullopt = original BotManager did not find this stable bot ID.
    std::function<std::optional<uint32_t>(int)> currentEquipment;
    std::function<bool(int)> friendly,enemy;
    std::function<int(AiSpawnPosition,AiSpawnPosition)> controlPointAt;
    std::function<int(int)> controlPointTeam;
};
// AIStrategicArea::update0x61a1c8..61acb0, through the status-change result.
// This is the actual control producer, not the whole SAI update: the later
// EnemyStatistics sampling and desired-unit postprocessing remain separate.
// Invoke in the original per-area phase5, before chooseStrategy; output samples
// retain the original tail's inputs, with no invented statistics continuation.
bool originalAiObserveStrategicArea(AiStrategicAreaRuntime&,int side,const AiStrategicAreaServices&);
// BFEnvironment::getControl(area,side): a missing area returns original zero.
float originalAiAreaControl(const AiStrategicAreaRuntime*,int side);
}
