// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_fire_plan.hpp"
#include "ai_infantry_fire_target.hpp"
#include "ai_physical_runtime.hpp"
#include "ai_soldier_vision.hpp"
#include "ai_cover_selection.hpp"
#include "soldier_stance.hpp"
namespace bf {
class AiServerVehiclePositions;
// Ordered IWeapon views. Null entries retain their original slot; ammunition
// is read at its original branch, not snapshotted before template filtering.
struct AiFireSelectionWeapon {
    const AiWeaponTemplate* definition=nullptr;
    std::function<int()> ammunition;
};
std::vector<AiFireSelectionWeapon> originalAiFireSelectionWeapons(AiSoldierArmament&,uint32_t own);
std::vector<AiFireSelectionWeapon> originalAiFireSelectionWeapons(AiServerVehiclePositions&,uint32_t own);
// 0x695998..0x695a80: require both the occupied object's Information and
// a sight record from this bot before substituting its transport.
uint32_t originalAiSelectOccupiedFireTarget(const AiFireTargetInformation&,const AiUnitProperty*,int side,
    const std::function<bool(uint32_t)>& registered,const std::function<bool(uint32_t)>& spotted);
int originalAiChooseFireWeapon(const std::vector<AiFireSelectionWeapon>&,
    int preferred,float distance,int strengthType,bool directOnly,bool healing);
int originalAiChooseThrownWeapon(const std::vector<AiFireSelectionWeapon>&,
    float distance,int strengthType);
// Remaining BBPFireInfantery::Data fields. Mode/phase/time18/interval1c stay
// in the EXISTING generator state: no second copy can drift from init().
struct AiInfantryFireSelectionHistory {
    std::optional<float> lastTime; // constructor leaves +00 unwritten
    std::deque<int> completedModes; // newest first, original list insert(begin)
    V3 coverDirection{}; // +20, doorway movement direction
    V3 targetPosition{}; // +2c, constructor zero
    V3 retreatPosition{}; // +38, most recent minimum-range movement point
    std::optional<int32_t> shotsAtStart; // +44, constructor unwritten
    uint32_t coverTarget=UINT32_MAX;int coverPoint=-1;
    std::optional<float> burstTime; // +50, constructor unwritten
};
enum class AiFireSelectionAction {KeepCurrent,ClearCurrent,BuildInternal};
struct AiInfantryFireSelectionServices {
    // The hosted binder selects the target and its sight record before the
    // target LOD query. Keep the initial Info for the visibility exclusions.
    const AiLiveInformation* own=nullptr;
    const AiFireTargetInformation* target=nullptr;
    const AiFireTargetInformation* replacedTarget=nullptr;
    const AiPathfindingSetup* navigation=nullptr;
    AiSoldierMobile* mobile=nullptr;
    AiSoldierArmament* armament=nullptr;
    AiServerVehiclePositions* station=nullptr;
    std::function<uint16_t(const VehicleWeaponDefinition&)> mountedShotsFired;
    AiSoldierControl* control=nullptr;
    AiSoldierPhysical* physical=nullptr;
    const SoldierPoseCameras* ownPoseCameras=nullptr;
    AiSpottedObject* spotted=nullptr;
    std::function<std::optional<int>()> targetLod;
    // AIPlayer's real camera and original per-object uint16 shot counter.
    // These are not renderer position or current magazine-round substitutes.
    std::function<V3()> cameraPosition;
    std::function<V3(const AiFireWeapon&)> weaponPosition;
    std::function<bool(const AiFireWeapon&,V3,V3,const std::array<ObjectNode*,3>&)> indirectLine;
    std::function<const AiCoverSelectionInformation*(uint32_t)> coverInformation;
    std::function<uint32_t(uint32_t)> sector;
    std::function<uint16_t(const AiHandWeapon&)> shotsFired;
    std::function<double()> time;
    std::function<float()> sharedUniform,botRadius;
    AiSoldierVisionServices environment;
    std::function<std::optional<int>()> currentPlanBehavior;
};
// Asymmetric original rebuild predicate0x698a90..698d80. In particular an
// arbitrary count change, pose change or true->false flag is not a rebuild.
bool originalAiInfantryFireStateChanged(const AiInfantryFiringState& before,
    const AiInfantryFiringState& after,std::optional<int> currentBehavior,
    int behavior,std::optional<float> primaryMinimumRange);
// Recovered mode0..7 lifecycle: primary and thrown weapons, doorway/remembered
// point throws, lost-target approach and entering/leaving Cover. Uses actual
// sector/portal/navigation providers, original shared RNG order, finite-shot
// history/cooldown, and FiringState publication.
// Returns the original caller action; does not install or register a plan.
AiFireSelectionAction originalAiSelectInfantryPrimaryFireState(
    AiInfantryFireGeneratorState&,AiInfantryFireSelectionHistory&,int behavior,
    const AiInfantryFireSelectionServices&);
}
