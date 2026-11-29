// SPDX-License-Identifier: GPL-3.0-or-later
#include "jeep_live.hpp"
#include "hand_repair.hpp"
#include "ai_server_spawn_selection.hpp"
namespace bf {
namespace {
int category(const VehicleNode& node) {
    const auto found=node.properties.find("setvehiclecategory");
    if(found==node.properties.end())return 0; // Template constructor.
    // Original case-sensitive stream parser0xf5a58, including unknown3.
    const auto& value=found->second;
    if(value=="VCLand"||value=="Land")return 0;
    if(value=="VCSea"||value=="Sea")return 1;
    if(value=="VCAir"||value=="Air")return 2;
    return 3;
}
}
RepairResult JeepLiveWorld::useSoldierRepairPack(SoldierPreview& soldier,const SoldierRepairParameters& parameters) {
    // This public adapter represents the existing on-foot message consumer,
    // not a way around player/lifetime/vehicle-control readiness.
    if(!lifecycle||!player.alive||soldier.dead()||soldier.removed()||driving()||soldier.seated())return {};
    return useOwnedRepairPack(soldier,parameters,player,soldierInventory());
}
RepairResult JeepLiveWorld::useOwnedRepairPack(SoldierPreview& soldier,const SoldierRepairParameters& parameters,
        const RespawnPlayer& owner,const SoldierInventory* inventory) {
    if(!owner.alive||soldier.dead()||soldier.removed()||soldier.seated())return {};
    RepairUser user;user.identity=reinterpret_cast<uintptr_t>(&soldier.state().object);
    user.position=soldier.state().object.worldPosition();user.team=owner.team;user.pose=soldier.pose();user.hasPlayer=true;
    configureRepairUser(user,inventory);
    std::vector<RepairTarget> targets;
    collisions.anyRootCandidate(repairCandidateRequest(parameters,user.position),[&](VehicleDynamics& body) {
        if(body.removed())return false;
        auto& graph=body.graph;auto& root=graph.nodes.front()->object;
        RepairTarget target;target.identity=reinterpret_cast<uintptr_t>(&root);
        target.soldierTemplate=root.templateClass==0x9493;
        target.position=root.worldPosition();target.radius=root.boundingRadius(graph.context);
        // Full-body explosives are already in this same root grid. Enrich
        // their descriptors in place; appending a separate projectile list
        // would change the original first-eligible disarm selection.
        describeRepairProjectile(target,root);
        // Original asks the queried object itself for Armor; it does not
        // select a nested gun's Armor or search descendants for damage.
        if(auto found=body.armor.find(0);found!=body.armor.end())target.armor=&found->second;
        if(auto owner=graph.modelIndex.controlOwner(0)) {
            const auto& spawn=graph.model.spawnPlacement;
            int team=spawn&&spawn->teamOnVehicle?int(graph.model.team):0;
            if(hostedPlacements&&graph.model.nodes[*owner].type=="playercontrolobject")
                team=hostedPlacements->pcoTeam(graph.nodes[*owner]->object);
            target.control=RepairControl{team,category(graph.model.nodes[*owner])};
        }
        targets.push_back(std::move(target));
        return false; // Repair's partial order requires the complete query.
    });
    std::vector<const RepairTarget*> ordered;ordered.reserve(targets.size());
    for(const auto& target:targets)ordered.push_back(&target);
    return originalUseRepairPack(parameters,user,ordered);
}
}
