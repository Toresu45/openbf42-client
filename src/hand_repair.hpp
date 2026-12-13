// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_damage.hpp"
#include "object_selection.hpp"

namespace bf {
struct SoldierRepairParameters {
    float distance=0,disarmDistance=0,factor=0;
    // Projection of the three authored CommonSoldierData commands. Requires
    // all three; omitted constructor defaults have not been recovered here.
    static SoldierRepairParameters load(const std::string&);
};
struct RepairControl {
    int team=0;
    // Original VehicleCategory: Land=0, Sea=1, Air=2, Other=3.
    // Absent means the PCO has no template, so the sea-only check is skipped.
    std::optional<int> category;
};
struct RepairTarget {
    uint64_t identity=0,templateIdentity=0;
    bool soldierTemplate=false; // CID_BFSoldierTemplate, not instance template ID.
    simd::float3 position={0,0,0};
    float radius=0; // Live getBoundingRadius, not a visual-mesh estimate.
    ArmorState* armor=nullptr;
    const RepairTarget* parent=nullptr;
    std::optional<RepairControl> control;
    // Projectile::resetProjectile lifecycle; must remove all applicable
    // simulation/grid/visual bindings, not merely mark a mesh invisible.
    std::function<void()> resetProjectile;
};
struct RepairInventoryItem {
    bool handFireArmsTemplate=false;
    std::optional<uint64_t> projectileTemplateIdentity;
    // FireArms::reloadAmmo(unsigned), NOT Reload or a raw ammo increment.
    std::function<void(unsigned)> reloadAmmo;
};
struct RepairUser {
    uint64_t identity=0;
    simd::float3 position={0,0,0};
    int team=0;
    unsigned pose=0; // BFSoldier::getPose: standing0, crouching1, prone2.
    bool hasPlayer=false;
    // IDs cached by BFSoldierTemplate::init from the original named lookups.
    // Keeping IDs supplied by the caller preserves replacement templates.
    std::optional<uint64_t> explosiveTemplateIdentity,mineTemplateIdentity;
    std::function<std::optional<RepairInventoryItem>(unsigned)> item;
    bool hasGameServer=true; // Armor::heal requires IGameServer before modifying health.
};
struct RepairResult {
    enum class Kind { None,Repaired,Disarmed } kind=Kind::None;
    uint64_t target=0;
    std::optional<float> repairedFraction;
    // Retail repair telemetry uses the last enumerated candidate, which can
    // differ from the selected Armor owner. No telemetry is emitted here.
    uint64_t telemetryTarget=0;
    explicit operator bool() const{return kind!=Kind::None;}
};
// Pass this request to the existing original ObjectManager sphere query:
// BinTree then QuadTree, original order, no sorting or deduplication.
CollisionCandidateRequest repairCandidateRequest(const SoldierRepairParameters&,simd::float3 position);
// Candidates must already be root-flag-filtered query results. Descriptors and
// parent links remain valid for the call; the graph must be acyclic. This is
// one original useRepairPack call, with no dt/rate multiplier or aim ray.
RepairResult originalUseRepairPack(const SoldierRepairParameters&,const RepairUser&,
    const std::vector<const RepairTarget*>& sphereCandidates);
// BFSoldier::sendMessage repair branch. The caller invokes this only for the
// selected cached RepairPack's primary fire message, before item forwarding.
// True forwards the message into the existing magType1 resource path.
bool forwardRepairPackMessage(int ammo,float reloadTime,const std::function<bool()>& use);
}
